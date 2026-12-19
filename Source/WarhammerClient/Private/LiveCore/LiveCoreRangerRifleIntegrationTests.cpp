#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreShootingReview.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreRangerRifleIntegration
{
using Presentation = ELiveCoreDecisionPresentation;
constexpr TCHAR Rangers[] = TEXT("rangers-a:rangers-1");
constexpr TCHAR Forgefiend[] = TEXT("vehicles-b:forgefiend-1");

class FRangerRifleCheck final : public IAutomationLatentCommand
{
public:
    FRangerRifleCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                Review.Cancel();
                const auto& State = Session->GetState();
                if (Step == EStep::ResultA && Receipt < 0 && State.bBusy && State.bLastCommandHasOutcome)
                { Receipt = State.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Rifle declaration timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bB = Step == EStep::OpenB;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bB ? TEXT("player-b") : TEXT("player-a")) ||
            State.SessionRevision != State.ProjectionRevision || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, TEXT("battle / shooting")) || !CheckBoard(State))
        { return Finish(TEXT("Expected the authenticated post-move board with five Rangers and one Forgefiend.")); }
        if (Step == EStep::ResultA) { return CheckResult(State); }
        if (State.AcceptedActionCount || State.bLastCommandHasOutcome || State.bLastCommandAccepted ||
            State.bLastCommandCommitted || !Exact(State.RequestType, TEXT("submit_shooting_declaration")) ||
            State.Deployment || State.Melee || State.CurrentDecline() || !State.Options.IsEmpty() ||
            State.AttackCount || State.AttackDice || State.WeaponGroups)
        { return Finish(TEXT("Expected a pending declaration and zero local actions.")); }
        if (bB)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Shooting ||
                Session->SubmitShooting(*Refreshed) || Review.Confirm(*Session))
            { return Finish(TEXT("B received A's declaration or could fire a shot.")); }
            return Handoff(State, EStep::ReturnA);
        }
        if (!CheckOffer(State)) { return Finish(TEXT("Expected ten distinct copies with just the front Ranger's long rifle available.")); }
        const auto Current = State.Shooting;
        const TArray<int32> Selection{Current->EligibleIndex};
        if (Step == EStep::OpenA)
        {
            Original = Current;
            const int32 Other = Current->EligibleIndex == 0 ? 1 : 0;
            if (Session->SubmitShooting(*Current, {Other}) || Session->SubmitShooting(*Current, {}) ||
                !Review.Begin(Current, Selection) || !Review.Matches(Current))
            { return Finish(TEXT("Invalid copy dispatched or could not review the only shot.")); }
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || Review.Matches(Current))
            { return Finish(TEXT("Refresh retained the declaration or its review.")); }
            return false;
        }

        // These are both A's snapshots. The B handoff has its own namespace.
        if (Current == Original || !SameOffer(*Current, *Original) || Session->SubmitShooting(*Original) ||
            Review.Confirm(*Session))
        { return Finish(TEXT("Unexpected change to A's pending declaration or stale review accepted.")); }
        if (Step == EStep::RefreshA)
        {
            if (Current->ProjectionVersion <= Original->ProjectionVersion || !Review.Begin(Current, Selection))
            { return Finish(TEXT("Could not review a fresh delivery of the same request.")); }
            Refreshed = Current;
            return Handoff(State, EStep::OpenB);
        }

        if (Current == Refreshed || Session->SubmitShooting(*Refreshed) || !Review.Begin(Current, Selection) ||
            Review.Holding() || !Review.Matches(Current) || !Review.Includes(Current->EligibleIndex))
        { return Finish(TEXT("Could not review the fresh post-handoff rifle.")); }
        Review.Cancel();
        if (Review.Matches(Current) || Review.Confirm(*Session) || State.Shooting != Current ||
            State.AcceptedActionCount || State.bBusy || State.bLastCommandHasOutcome || !State.Error.IsEmpty())
        { return Finish(TEXT("Cancelling the review disturbed the declaration.")); }
        if (!Review.Begin(Current, Selection)) { return Finish(TEXT("Could not review again.")); }
        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !Cleared(State) || Review.Matches(Current) ||
            Review.Confirm(*Session) || Session->SubmitShooting(*Current))
        { return Finish(TEXT("Expected one dispatch with review cleared and a second dispatch blocked.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, OpenB, ReturnA, ResultA };

    static bool Exact(const FString& Left, const FString& Right)
    { return Left.Equals(Right, ESearchCase::CaseSensitive); }

    static bool CheckBoard(const FLiveCoreState& State)
    {
        if (State.Models.Num() != 6 || State.UnplacedModelCount != 0) { return false; }
        TArray<FVector> Expected{FVector(3.75, 58, 0), FVector(1.25, 58, 0), FVector(1.25, 56, 0),
            FVector(1.25, 54, 0), FVector(1.25, 52, 0)};
        int32 Targets = 0;
        for (const auto& Model : State.Models)
        {
            if (Exact(Model.OwnerPlayerId, TEXT("player-a")))
            {
                if (!Exact(Model.PlacedUnitId, Rangers) || Model.RadiusInches <= 0 || Model.FacingDegrees != 0 ||
                    Expected.RemoveSingle(Model.PositionInches) != 1) { return false; }
            }
            else if (Exact(Model.OwnerPlayerId, TEXT("player-b")) && Exact(Model.PlacedUnitId, Forgefiend) &&
                Model.Ellipse && Model.PositionInches == FVector(41, 58, 0) && Model.FacingDegrees == 180) { ++Targets; }
            else { return false; }
        }
        return Targets == 1 && Expected.IsEmpty();
    }

    static bool CheckOffer(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::Shooting || !State.Shooting) { return false; }
        const auto& Offer = *State.Shooting;
        if (!Offer.bRangerRifle || !Exact(Offer.SessionId, State.SessionId) || !Exact(Offer.ViewerId, State.ViewerPlayerId) ||
            !Exact(Offer.RequestId, State.RequestId) || Offer.Revision != State.ProjectionRevision ||
            Offer.ProjectionVersion != State.ProjectionVersion || Offer.SourceRequestId.IsEmpty() ||
            Offer.SourceResultId.IsEmpty() || Offer.VisibilityKey.IsEmpty() || Offer.Round != 1 ||
            !Exact(Offer.UnitId, Rangers) || !Exact(Offer.TargetUnitId, Forgefiend) || Offer.Weapons.Num() != 10 ||
            Offer.EligibleCount != 1 || !Offer.Weapons.IsValidIndex(Offer.EligibleIndex)) { return false; }
        TSet<FString> Copies, Rifles, Pistols;
        for (int32 Index = 0; Index < Offer.Weapons.Num(); ++Index)
        {
            const auto& Shot = Offer.Weapons[Index];
            const bool bRifle = Exact(Shot.ProfileId, TEXT("000000592:long-rifle:standard"));
            auto& Members = bRifle ? Rifles : Pistols;
            if (!Exact(Shot.WargearId, bRifle ? TEXT("000000592:long-rifle") : TEXT("000000592:shuriken-pistol")) ||
                !Exact(Shot.WeaponName, bRifle ? TEXT("Long rifle") : TEXT("Shuriken pistol")) ||
                !Exact(Shot.ProfileId, Shot.WargearId + TEXT(":standard")) || Shot.WeaponId.TrimStartAndEnd().IsEmpty() ||
                Copies.Contains(Shot.WeaponId) || Members.Contains(Shot.AttackerModelId) ||
                !Offer.WeaponLabel(Index).StartsWith(Shot.AttackerModelId + TEXT("\n"), ESearchCase::CaseSensitive))
            { return false; }
            if (Index == Offer.EligibleIndex)
            {
                if (!bRifle || !Exact(Shot.AttackerModelId, Offer.AttackerModelId) || !Shot.UnavailableReason.IsEmpty())
                { return false; }
            }
            else if (!Exact(Shot.UnavailableReason, TEXT("out_of_range"))) { return false; }
            Copies.Add(Shot.WeaponId);
            Members.Add(Shot.AttackerModelId);
        }
        for (const auto& Model : State.Models)
        {
            if (Exact(Model.PlacedUnitId, Forgefiend))
            {
                if (!Exact(Model.Id, Offer.TargetModelId)) { return false; }
                continue;
            }
            const auto* Rifle = Rifles.Find(Model.Id);
            const auto* Pistol = Pistols.Find(Model.Id);
            if (!Rifle || !Pistol || !Exact(*Rifle, Model.Id) || !Exact(*Pistol, Model.Id) ||
                (Model.PositionInches.X == 3.75) != Exact(Model.Id, Offer.AttackerModelId)) { return false; }
        }
        return true;
    }

    static bool SameOffer(const FLiveCoreShootingOffer& Current, const FLiveCoreShootingOffer& Before)
    {
        if (!Exact(Current.RequestId, Before.RequestId) || Current.Revision != Before.Revision ||
            !Exact(Current.SourceRequestId, Before.SourceRequestId) || !Exact(Current.SourceResultId, Before.SourceResultId) ||
            !Exact(Current.VisibilityKey, Before.VisibilityKey) || !Exact(Current.TargetModelId, Before.TargetModelId) ||
            Current.EligibleIndex != Before.EligibleIndex) { return false; }
        for (int32 Index = 0; Index < Current.Weapons.Num(); ++Index)
        {
            const auto& A = Current.Weapons[Index];
            const auto& B = Before.Weapons[Index];
            if (!Exact(A.AttackerModelId, B.AttackerModelId) || !Exact(A.WeaponId, B.WeaponId) ||
                !Exact(A.ProfileId, B.ProfileId)) { return false; }
        }
        return true;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && !State.Shooting &&
            State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() &&
            !State.Deployment && !State.Melee && !State.CurrentDecline();
    }

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) ||
            !Exact(State.HandoffTargetPlayerId, Next == EStep::OpenB ? TEXT("player-b") : TEXT("player-a")) ||
            !State.Models.IsEmpty() || !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() ||
            !State.PublicArmyRosters.IsEmpty() || State.PublicPoints || State.DeploymentZones ||
            Review.Matches(Refreshed) || Review.Confirm(*Session))
        { return Finish(TEXT("An outgoing viewer's data or review survived the privacy curtain.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Original->Revision ||
            Exact(State.RequestId, Original->RequestId) || State.Shooting || State.Deployment || State.Melee || State.CurrentDecline())
        { return Finish(TEXT("Expected one accepted HTTP 200 rifle declaration at a newer revision.")); }
        if (!Exact(State.RequestType, TEXT("use_stratagem")) || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.Options.Num() != 2 || !State.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
            { return Option.bAvailable && Exact(Option.Id, TEXT("decline_stratagem_window")); }) ||
            !State.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
            { return Option.bAvailable && Exact(Option.Id, TEXT("use-stratagem:command-reroll:target:rangers-a:rangers-1")); }))
        { return Finish(TEXT("Expected the first unanswered Command Re-roll decision for the Rangers.")); }
        Test->AddInfo(TEXT("One Ranger fired one long rifle. The next decision remains unanswered."));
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
    FLiveCoreShootingReview Review;
    EStep Step = EStep::OpenA;
    int32 Receipt = -1;
    TSharedPtr<const FLiveCoreShootingOffer> Original;
    TSharedPtr<const FLiveCoreShootingOffer> Refreshed;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerRifleRealTest,
    "Warhammer.LiveCore.Shooting.RangerRifleSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRangerRifleRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5RIFLE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5rifle-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Ranger rifle game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreRangerRifleIntegration::FRangerRifleCheck(this, Id));
    return true;
}
#endif
