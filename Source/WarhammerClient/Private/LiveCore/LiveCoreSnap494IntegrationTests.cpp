#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreShootingReview.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

struct FLiveCoreSnap494TestAccess
{
    int32 Posts = 0;
    int32 ProjectionsAfterPost = 0;
    bool bUnexpected = false;

    void Observe(FLiveCoreSession& Client, const FString& Id)
    {
        const FString Base = TEXT("/sessions/") + Id;
        Client.RequestObserverForTests = [this, Base](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            if (bAdmin) { bUnexpected = true; }
            if (bMutation)
            {
                ++Posts;
                if (Verb != TEXT("POST") || Path != Base + TEXT("/commands")) { bUnexpected = true; }
            }
            else if (Verb != TEXT("GET") || (Path != Base && Path != Base + TEXT("/projection"))) { bUnexpected = true; }
            else if (Posts && Path == Base + TEXT("/projection")) { ++ProjectionsAfterPost; }
        };
    }
};

namespace LiveCoreSnap494Integration
{
using Presentation = ELiveCoreDecisionPresentation;
constexpr TCHAR PlayerA[] = TEXT("player-a");
constexpr TCHAR PlayerB[] = TEXT("player-b");
constexpr TCHAR Declare[] = TEXT("submit_shooting_declaration");

class FSnapCheck final : public IAutomationLatentCommand
{
public:
    FSnapCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                Review.Cancel();
                const auto& State = Session->GetState();
                // Capture the actual POST status before the projection GET replaces it.
                if (Step == EStep::ResultB && ReceiptStatus < 0 && State.bBusy && State.bLastCommandHasOutcome)
                {
                    ReceiptStatus = State.LastHttpStatus;
                    ReceiptRevision = State.SessionRevision;
                }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerB);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Snap check timed out. Discard this disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::WaitA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultB || Step == EStep::ResultA;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) || !Warhammer::LiveCore::CanInspect(State) ||
            State.bCanReconcile || State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) ||
            State.RequestId.IsEmpty() || State.RequestType.IsEmpty() || !State.PublicPoints ||
            State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 0 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0)
        { return Finish(TEXT("Expected the current player projection, one prior Overwatch payment and only the intended command.")); }

        if (bAfter) { return Result(State, bA); }
        if (!Exact(State.Phase, TEXT("battle / movement")) || !Exact(State.RequestType, Declare) ||
            State.Models.Num() != 10 || State.UnplacedModelCount != 4 || State.Overwatch || State.Counteroffensive ||
            State.Melee || State.Deployment || !State.Options.IsEmpty() || State.bLastCommandHasOutcome || State.AcceptedActionCount)
        { return Finish(TEXT("Expected the unanswered out-of-phase declaration immediately after Fire Overwatch.")); }
        if (Previous && (Review.Confirm(*Session) || Stale.Confirm(*Session) ||
            Session->SubmitShooting(*Previous, {PreviousIndex}) || Requests.Posts || State.bBusy))
        { return Finish(TEXT("An old review or rifle remained usable after refresh or handoff.")); }
        if (bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Shooting)
            { return Finish(TEXT("A must wait without receiving B's shooting controls.")); }
            RevisionA = State.ProjectionRevision;
            RequestA = State.RequestId;
            return Handoff(State, PlayerB, EStep::ReturnB);
        }

        const auto Current = State.Shooting;
        int32 Chosen = INDEX_NONE, Other = INDEX_NONE, Unavailable = INDEX_NONE;
        if (!Inventory(State, Chosen, Other, Unavailable))
        { return Finish(TEXT("Expected five Scout rifles, four eligible for Snap, including B's Scout at (1, 17).")); }
        if (Previous && (Current == Previous || Current->Revision != Previous->Revision ||
            !Exact(Current->RequestId, Previous->RequestId) || !Exact(Current->SourceRequestId, Previous->SourceRequestId) ||
            !Exact(Current->SourceResultId, Previous->SourceResultId) || !Exact(Current->VisibilityKey, Previous->VisibilityKey) ||
            !Exact(Current->Weapons[Chosen].WeaponId, Previous->Weapons[PreviousIndex].WeaponId) ||
            !Exact(Current->Weapons[Chosen].AttackerModelId, Previous->Weapons[PreviousIndex].AttackerModelId) ||
            (Step == EStep::RefreshedB && Current->ProjectionVersion <= Previous->ProjectionVersion)))
        { return Finish(TEXT("Expected a fresh delivery of the same B request and physical rifle.")); }
        if (Step == EStep::OpenB)
        {
            constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
            if (Review.Begin(Current, {}) || Review.Begin(Current, {}, Hold) || Review.Begin(Current, {Chosen, Other}) ||
                Review.Begin(Current, {Unavailable}) || Session->SubmitShooting(*Current) ||
                Session->SubmitShooting(*Current, {}) || Session->SubmitShooting(*Current, {}, Hold) ||
                Session->SubmitShooting(*Current, {Chosen, Other}) || Session->SubmitShooting(*Current, {Unavailable}) ||
                !Review.Begin(Current, {Chosen}))
            { return Finish(TEXT("Expected only one deliberately chosen eligible rifle to reach review.")); }
            Review.Cancel();
            if (Review.Confirm(*Session) || State.Shooting != Current || Requests.Posts || State.bBusy || State.AcceptedActionCount)
            { return Finish(TEXT("Invalid selections or cancellation disturbed B's declaration.")); }
        }
        if (!Review.Begin(Current, {Chosen}) || !Review.Matches(Current) || Review.Holding() ||
            !Review.Includes(Chosen) || Review.Includes(Other) || Requests.Posts)
        { return Finish(TEXT("Could not review the selected physical rifle independently.")); }
        Previous = Current;
        PreviousIndex = Chosen;
        Stale = Review;
        if (Step == EStep::OpenB)
        {
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained a declaration or sent a command.")); }
            return false;
        }
        if (Step == EStep::RefreshedB) { return Handoff(State, PlayerA, EStep::WaitA); }

        Step = EStep::ResultB;
        if (!Review.Confirm(*Session) || !State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff() ||
            Session->CanRefresh() || Review.Confirm(*Session) || Stale.Confirm(*Session) ||
            Session->SubmitShooting(*Current, {Chosen}) || Requests.Posts != 1)
        { return Finish(TEXT("Expected one locked Snap dispatch with duplicate confirmation blocked.")); }
        return false;
    }

private:
    enum class EStep { OpenB, RefreshedB, WaitA, ReturnB, ResultB, ResultA };

    static bool Exact(const FString& Left, const FString& Right)
    { return Left.Equals(Right, ESearchCase::CaseSensitive); }

    static bool Inventory(const FLiveCoreState& State, int32& Chosen, int32& Other, int32& Unavailable)
    {
        if (State.DecisionPresentation != Presentation::Shooting || !State.Shooting) { return false; }
        const auto& Offer = *State.Shooting;
        if (!Offer.bOverwatchSnap || Offer.bRangerRifle || Offer.Round != 1 || Offer.EligibleLimit() != 4 ||
            Offer.EligibleCount != 4 || Offer.EligibleIndex != INDEX_NONE || Offer.Weapons.Num() != 5 ||
            !Exact(Offer.SessionId, State.SessionId) || !Exact(TEXT("session-") + Offer.SnapGameId, State.SessionId) ||
            !Exact(Offer.ViewerId, PlayerB) || !Exact(Offer.RequestId, State.RequestId) ||
            Offer.Revision != State.ProjectionRevision || Offer.ProjectionVersion != State.ProjectionVersion ||
            Offer.SourceRequestId.IsEmpty() || Offer.SourceResultId.IsEmpty() || Offer.VisibilityKey.IsEmpty() ||
            !Exact(Offer.UnitId, TEXT("army-beta:scout-redeploy-unit")) ||
            !Exact(Offer.TargetUnitId, TEXT("army-alpha:scout-redeploy-unit"))) { return false; }
        TSet<FString> Copies, Bearers;
        for (int32 Index = 0; Index < Offer.Weapons.Num(); ++Index)
        {
            const auto& Shot = Offer.Weapons[Index];
            const auto* Model = State.Models.FindByPredicate([&Shot](const FLiveCoreModel& Row)
            { return Exact(Row.Id, Shot.AttackerModelId); });
            if (!Model || !Exact(Model->OwnerPlayerId, PlayerB) || !Exact(Model->PlacedUnitId, Offer.UnitId) ||
                Model->Id.IsEmpty() || Bearers.Contains(Model->Id) || Shot.WeaponId.IsEmpty() || Copies.Contains(Shot.WeaponId) ||
                !Exact(Shot.WargearId, TEXT("core-bolt-rifle")) || !Exact(Shot.ProfileId, TEXT("core-bolt-rifle:standard")))
            { return false; }
            Copies.Add(Shot.WeaponId);
            Bearers.Add(Model->Id);
            // The prepared position identifies a bearer only. Core supplies eligibility.
            if (!Shot.UnavailableReason.IsEmpty())
            {
                if (Unavailable != INDEX_NONE || !Exact(Shot.UnavailableReason, TEXT("out_of_range"))) { return false; }
                Unavailable = Index;
            }
            else if (Model->PositionInches == FVector(1, 17, 0))
            {
                if (Chosen != INDEX_NONE) { return false; }
                Chosen = Index;
            }
            else { Other = Index; }
        }
        return Chosen != INDEX_NONE && Other != INDEX_NONE && Unavailable != INDEX_NONE;
    }

    bool Cleared(const FLiveCoreState& State) const
    {
        return State.DecisionPresentation == Presentation::Unavailable && !State.Shooting && !State.PublicPoints &&
            State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() &&
            !Review.Matches(Previous) && !Review.Includes(PreviousIndex);
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Exact(State.HandoffTargetPlayerId, Target) ||
            !Cleared(State) || !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() ||
            !State.Models.IsEmpty() || !State.PublicArmyRosters.IsEmpty() || Stale.Confirm(*Session))
        { return Finish(TEXT("Handoff retained the outgoing view or review.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, bool bA)
    {
        // Core may stop inside the attack or resume Shooting. Only compare revisions within one viewer.
        const bool bWaiting = State.DecisionPresentation == Presentation::OtherActor;
        if (ReceiptStatus != 200 || Requests.ProjectionsAfterPost != (bA ? 2 : 1) ||
            State.ProjectionRevision <= (bA ? RevisionA : Previous->Revision) ||
            Exact(State.RequestId, bA ? RequestA : Previous->RequestId) || Exact(State.RequestType, Declare) ||
            State.Shooting || State.DecisionPresentation == Presentation::UnsupportedActor ||
            (bWaiting && !State.Options.IsEmpty()) || Stale.Confirm(*Session) || Requests.Posts != 1)
        { return Finish(TEXT("Expected a fresh unanswered decision after one accepted Snap declaration.")); }
        if (Exact(State.RequestType, TEXT("select_shooting_unit")) &&
            (!Exact(State.Phase, TEXT("battle / shooting")) ||
                (bA ? State.DecisionPresentation != Presentation::FiniteOptions || State.Options.IsEmpty() : !bWaiting)))
        { return Finish(TEXT("When Shooting resumes, A must have the unit choice and B must wait.")); }
        if (!bA)
        {
            if (!State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != 1 || ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= Previous->ProjectionVersion)
            { return Finish(TEXT("Expected B's committed HTTP 200 receipt and matching refreshed projection.")); }
            NextType = State.RequestType;
            NextPhase = State.Phase;
            bBWaiting = bWaiting;
            return Handoff(State, PlayerA, EStep::ResultA);
        }
        if (State.bLastCommandHasOutcome || State.AcceptedActionCount || !Exact(State.RequestType, NextType) ||
            !Exact(State.Phase, NextPhase) || bWaiting == bBWaiting)
        { return Finish(TEXT("The two player views disagree about the next decision or its actor.")); }
        Test->AddInfo(TEXT("B confirmed one Snap rifle. Both views refreshed and the next decision remains unanswered."));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    FLiveCoreShootingReview Review, Stale;
    TSharedPtr<const FLiveCoreShootingOffer> Previous;
    int32 PreviousIndex = INDEX_NONE;
    int64 RevisionA = -1, ReceiptRevision = -1;
    int32 ReceiptStatus = -1;
    FString RequestA, NextType, NextPhase;
    bool bBWaiting = false;
    EStep Step = EStep::OpenB;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSnap494RealTest,
    "Warhammer.LiveCore.Shooting.OverwatchSnap494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSnap494RealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5SNAP494_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5owuse494-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Select Core 49.4.0 and prepare a disposable game after paid Overwatch on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreSnap494Integration::FSnapCheck(this, Id));
    return true;
}
#endif
