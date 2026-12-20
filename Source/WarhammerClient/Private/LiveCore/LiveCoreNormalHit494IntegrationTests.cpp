#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Preparation and the two viewer histories bind the first pool to the Scout at
// (1, 39). The projected hit offer identifies the affected squad and die.
class FNormalHitCheck final : public IAutomationLatentCommand
{
public:
    FNormalHitCheck(FAutomationTestBase* InTest, FString InId, bool bInSecond)
        : Test(InTest), Id(MoveTemp(InId)), bSecond(bInSecond), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Normal hit check timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (!Requests.CurrentNormal(State, Id, bA, bAfter) || !Exact(State.RequestType, TEXT("use_stratagem")) ||
            State.Shooting || State.WeaponGroups || State.OverwatchArmour || State.ScoutAllocation ||
            State.SaveRoll || State.HitRoll || State.WoundRoll || !State.Models.ContainsByPredicate([](const FLiveCoreModel& Model)
            {
                return Exact(Model.OwnerPlayerId, PlayerA) && Exact(Model.PlacedUnitId, TEXT("army-alpha:scout-redeploy-unit")) &&
                    Model.PositionInches.Equals(FVector(1, 39, 0), 1.e-6);
            }))
        { return Finish(TEXT("Expected the Scout at (1, 39), Shooting, 1 CP each and only the intended command.")); }
        // Compare requests and revisions within each player's own projection stream.
        if (bAfter && (State.ProjectionRevision <= (bA ? RevisionA : RevisionB) ||
            Exact(State.RequestId, bA ? RequestA : RequestB)))
        { return Finish(TEXT("The same viewer must see a new request after the decline.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.ScoutAttackRoll || !State.Options.IsEmpty())
            { return Finish(TEXT("B must wait without A's hit die or actions.")); }
            if (bAfter)
            {
                Test->AddInfo(bSecond
                    ? TEXT("A kept the second hit die once. Both players retain 1 CP. The next die is unanswered.")
                    : TEXT("A kept the first hit die once. Both players retain 1 CP. The second die is unanswered."));
                return Finish(nullptr);
            }
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        // The history verifier checks exactly which attack produced the
        // wound or whether Core advanced to the other rifle after two misses.
        if (!State.ScoutAttackRoll) { return Finish(TEXT("Missing Scout attack die.")); }
        const auto& Current = State.ScoutAttackRoll.GetValue();
        const bool bFollowing = bSecond && bAfter;
        const bool bExpected = bFollowing
            ? Current.Attack == 1 || (Current.bWound && Current.Attack == 2)
            : !Current.bWound && Current.Attack == (bSecond || bAfter ? 2 : 1);
        if (!bExpected || !RollChoices(State))
        { return Finish(TEXT("Expected A's current die with Keep die and Command Re-roll (1 CP).")); }
        const auto& Hit = State.ScoutAttackRoll.GetValue();
        if (Step == EStep::OpenA)
        {
            Game = Hit.GameId;
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Face = Hit.Die;
            Decline = Hit.DeclineId;
            Reroll = Hit.RerollId;
            FirstOption = State.Options[0].Id;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the hit offer or sent a command.")); }
            return false;
        }
        if (!Exact(Hit.GameId, Game)) { return Finish(TEXT("The game changed during the hit check.")); }
        if (bAfter)
        {
            // Faces and option IDs may repeat. Check the attack and new request.
            if (State.ProjectionVersion <= DeliveryA)
            { return Finish(TEXT("Expected a fresh projection after the committed decline.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        if (!Exact(State.RequestId, RequestA) || State.ProjectionRevision != RevisionA || Hit.Die != Face ||
            !Exact(Hit.DeclineId, Decline) || !Exact(Hit.RerollId, Reroll) || !Exact(State.Options[0].Id, FirstOption))
        { return Finish(TEXT("A's hit die or choices changed before submission.")); }
        if (Step == EStep::RefreshedA)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }

        DeliveryA = State.ProjectionVersion;
        Step = EStep::ResultA;
        Session->SelectOfferedOption(Decline);
        if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked dispatch with the old die and actions cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshedA, WaitB, ReturnA, ResultA, ResultB };

    static bool RollChoices(const FLiveCoreState& State)
    {
        if (!State.ScoutAttackRoll || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2)
        { return false; }
        const auto& Hit = State.ScoutAttackRoll.GetValue();
        if (Hit.GameId.IsEmpty() || !Exact(Hit.RequestId, State.RequestId) || Hit.Revision != State.ProjectionRevision ||
            Hit.Die < 1 || Hit.Die > 6 || Hit.Cost != 1 ||
            !Exact(Hit.TargetId, TEXT("army-alpha:scout-redeploy-unit")) ||
            Hit.DeclineId.IsEmpty() || Hit.RerollId.IsEmpty() || Exact(Hit.DeclineId, Hit.RerollId)) { return false; }
        const int32 Keep = State.Options.IndexOfByPredicate([&Hit](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Hit.DeclineId); });
        const int32 Pay = State.Options.IndexOfByPredicate([&Hit](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Hit.RerollId); });
        return Keep != INDEX_NONE && Pay != INDEX_NONE && Exact(State.FiniteOptionLabel(Keep), TEXT("Keep die")) &&
            Exact(State.FiniteOptionLabel(Pay), TEXT("Command Re-roll (1 CP)"));
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.bLastCommandHasOutcome || State.AcceptedActionCount != 0 ||
            Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("Handoff exposed the outgoing view or changed the submission count.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    bool bSecond;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FString Game, RequestA, RequestB, Decline, Reroll, FirstOption;
    int64 RevisionA = -1, RevisionB = -1;
    uint64 DeliveryA = 0;
    int32 Face = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalHit494RealTest,
    "Warhammer.LiveCore.Shooting.NormalHit494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreNormalHit494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, NormalHitGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FNormalHitCheck(this, Id, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondHit494RealTest,
    "Warhammer.LiveCore.Shooting.SecondHit494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSecondHit494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, SecondHitGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FNormalHitCheck(this, Id, true));
    return true;
}
#endif
