#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreMeleeIntegration
{
// The independent verifier checks the issued selections, both viewer histories and CP ledgers.
class FMeleeSessionCheck final : public IAutomationLatentCommand
{
public:
    FMeleeSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("melee declaration timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("The declaration is unresolved.")); }
        const TCHAR* Viewer = Step == EStep::OpenA ? TEXT("player-a") : TEXT("player-b");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected the current player's validated projection and pending decision.")); }

        const auto* Fighter = Vehicle(State, TEXT("player-b"), 29.25, 180.0);
        const auto* Target = Vehicle(State, TEXT("player-a"), 21.5, 0.0);
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 || !Fighter || !Target ||
            Fighter->Id.Equals(Target->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected both vehicles at their post-Pile In poses.")); }
        if (State.Impact.IsSet() || State.FightStart.IsSet() || State.ShockOutcome.IsSet() ||
            State.Deployment.IsSet() || State.ChargeRoll.IsSet() || State.ChargeTarget.IsSet() ||
            State.ChargeOutcome.IsSet() || State.AttackCount.IsSet() || State.AttackOutcome.IsSet())
        { return Finish(TEXT("Unexpected movement controls, roll or attack summary.")); }
        if (Step == EStep::RefreshedB || Step == EStep::ReceiptB)
        {
            if (!Fighter->Id.Equals(FighterId, ESearchCase::CaseSensitive) ||
                !Target->Id.Equals(TargetId, ESearchCase::CaseSensitive))
            { return Finish(TEXT("A vehicle identity changed in B's view.")); }
        }
        if (Step == EStep::ReceiptB) { return CheckFight(State); }
        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("submit_melee_declaration"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a pending melee declaration with no command submitted.")); }
        if (Step == EStep::OpenA)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || State.FightStratagem.IsSet() || State.Melee)
            { return Finish(TEXT("A received B's melee declaration offer.")); }
            if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) ||
                !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
                !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.Models.IsEmpty() ||
                !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty())
            { return Finish(TEXT("Expected a private handoff to B.")); }
            Step = EStep::FirstB;
            Session->ContinuePlayerHandoff();
            return false;
        }

        const auto Offer = State.Melee;
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Melee || !Offer || !State.Options.IsEmpty() ||
            State.FightStratagem.IsSet() || Offer->Profiles.Num() != 2 ||
            !Offer->AttackerModelId.Equals(Fighter->Id, ESearchCase::CaseSensitive) ||
            !Offer->TargetModelId.Equals(Target->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected exactly two profiles for B attacking A.")); }
        const int32 Strike = Offer->Profiles.IndexOfByPredicate([](const FLiveCoreMeleeProfile& Profile)
        { return Profile.WeaponName.Equals(TEXT("Great cleaver of Khorne - strike"), ESearchCase::CaseSensitive); });
        if (Strike == INDEX_NONE || Offer->Profiles[Strike].Attacks != 7 || Offer->Profiles[1 - Strike].Attacks != 19 ||
            !Offer->Profiles[1 - Strike].WeaponName.Equals(TEXT("Great cleaver of Khorne - sweep"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the two effective melee profiles.")); }
        if (Step == EStep::FirstB)
        {
            FighterId = Fighter->Id;
            TargetId = Target->Id;
            RequestId = State.RequestId;
            Previous = Offer;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained the melee offer.")); }
            return false;
        }
        if (!Previous || State.ProjectionVersion <= Delivery || State.ProjectionRevision != Revision ||
            !State.RequestId.Equals(RequestId, ESearchCase::CaseSensitive) ||
            !Offer->WeaponId.Equals(Previous->WeaponId, ESearchCase::CaseSensitive) ||
            !Offer->SourceResultId.Equals(Previous->SourceResultId, ESearchCase::CaseSensitive) ||
            !Offer->SourceRequestId.Equals(Previous->SourceRequestId, ESearchCase::CaseSensitive) ||
            Session->SubmitMelee(*Previous, Strike) || Session->SubmitMelee(*Offer, INDEX_NONE))
        { return Finish(TEXT("Refresh changed the declaration or allowed a stale or invalid confirmation.")); }

        // Capture the POST status before the projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        Step = EStep::ReceiptB;
        if (!Session->SubmitMelee(*Offer, Strike))
        { return Finish(TEXT("Strike did not dispatch.")); }
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained melee declaration.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReceiptB };

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, const TCHAR* Owner, double X, double Facing)
    {
        return State.Models.FindByPredicate([=](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive) && !Model.Id.IsEmpty() &&
                Model.Rectangle.IsSet() && Model.PositionInches.Equals(FVector(X, 57.46, 0.0), 1.e-9) &&
                Model.FacingDegrees == Facing;
        });
    }

    static const FLiveCoreOption* Offered(const FLiveCoreState& State, const TCHAR* Label)
    {
        return State.Options.FindByPredicate([Label](const FLiveCoreOption& Item)
        { return Item.bAvailable && !Item.Id.IsEmpty() && Item.Label.Equals(Label, ESearchCase::CaseSensitive); });
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.FightStratagem.IsSet() && !State.Melee;
    }

    bool CheckFight(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected one accepted and committed HTTP 200 declaration.")); }
        if (State.ProjectionRevision <= Revision || State.RequestId.Equals(RequestId, ESearchCase::CaseSensitive) ||
            State.FightStratagem.IsSet() || !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            State.Melee || !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the next stratagem with the old melee offer cleared.")); }
        // The independent verifier authenticates both histories and identifies the exact window.
        // If A has a defensive choice, B must wait with no options or activation controls.
        const bool bWaiting = State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            State.Options.IsEmpty() && !State.HitRoll.IsSet();
        const bool bFirstHit = State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.HitRoll.IsSet() && State.Options.Num() == 2 && Offered(State, TEXT("Decline Stratagem Window")) &&
            Offered(State, TEXT("Command Re-roll"));
        if (!bWaiting && !bFirstHit) { return Finish(TEXT("Expected A's defense or B's first hit offer.")); }
        Test->AddInfo(bWaiting ? TEXT("Waiting for A's defense.") : TEXT("B has a hit re-roll offer."));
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
    EStep Step = EStep::OpenA;
    FString FighterId, TargetId, RequestId;
    TSharedPtr<const FLiveCoreMeleeOffer> Previous;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMeleeRealTest,
    "Warhammer.LiveCore.Fight.MeleeSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreMeleeRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5MELEE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable melee declaration game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreMeleeIntegration::FMeleeSessionCheck(this, Id));
    return true;
}
#endif
