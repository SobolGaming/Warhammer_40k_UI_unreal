#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreFuryIntegration
{
using Presentation = ELiveCoreDecisionPresentation;

class FFurySessionCheck final : public IAutomationLatentCommand
{
public:
    FFurySessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& State = Session->GetState();
                if (Step == EStep::NextB && Receipt < 0 && State.bBusy && State.bLastCommandHasOutcome)
                { Receipt = State.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Goaded to Fury check timed out. Discard the disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::NextA;
        const bool bAfter = Step == EStep::NextB || Step == EStep::NextA;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(bAfter ? TEXT("select_triggered_movement") : TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / shooting"), ESearchCase::CaseSensitive) ||
            !CheckBoard(State) || !State.PublicPoints || State.Deployment || State.RangerReaction ||
            State.BattleFocus || State.Shooting || State.Melee || State.CurrentDecline())
        { return Finish(TEXT("Expected a shooting reaction, five Rangers, one Forgefiend and no prior controls.")); }
        const auto& Points = State.PublicPoints.GetValue();
        if (Points.CommandA != 1 || Points.CommandB != (bAfter ? 0 : 1) ||
            Points.VictoryA != 0 || Points.VictoryB != 0)
        { return Finish(TEXT("Unexpected balance change.")); }
        if (Step != EStep::NextB && (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected command outcome.")); }
        if (bA)
        {
            if (State.FuryReaction || !State.Options.IsEmpty() || State.DecisionPresentation != Presentation::OtherActor)
            { return Finish(TEXT("The turn owner received reaction controls.")); }
            return bAfter ? Finish(nullptr) : Handoff(State, EStep::OpenB);
        }
        if (!State.FuryReaction || State.Options.Num() != 2 || State.DecisionPresentation != Presentation::FiniteOptions ||
            !State.FuryReaction->UnitId.Equals(TEXT("vehicles-b:forgefiend-1"), ESearchCase::CaseSensitive) ||
            !State.FuryReaction->OpponentId.Equals(TEXT("rangers-a:rangers-1"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Missing the targeted defender or opponent.")); }
        // An attack can already have wounded the Forgefiend. Neither Refresh nor
        // spending CP may change a pose or that viewer's current wounds.
        if (Step == EStep::OpenB) { OpeningB = State.Models; }
        for (const auto& Model : OpeningB)
        {
            const auto* Now = State.Models.FindByPredicate([&](const auto& Entry) { return Exact(Entry.Id, Model.Id); });
            if (!Now || !Exact(Now->PlacedUnitId, Model.PlacedUnitId) || Now->PositionInches != Model.PositionInches ||
                Now->FacingDegrees != Model.FacingDegrees || !Now->Wounds || !Model.Wounds ||
                Now->Wounds->Remaining != Model.Wounds->Remaining || Now->Wounds->Starting != Model.Wounds->Starting)
            { return Finish(TEXT("B's model identity, position or wounds changed.")); }
        }
        const auto& Offer = State.FuryReaction.GetValue();
        if (bAfter)
        {
            if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Revision ||
                State.RequestId.Equals(Request, ESearchCase::CaseSensitive) || Offer.Cost != 0 ||
                Offer.DistanceInches < 1 || Offer.DistanceInches > 6 ||
                !Issued(State, TEXT("Choose target"), TEXT("surge:vehicles-b:forgefiend-1:target:rangers-a:rangers-1")) ||
                !Issued(State, TEXT("Decline Surge"), TEXT("decline_triggered_movement")))
            { return Finish(TEXT("Expected one committed payment and the new choice of Surge target.")); }
            Test->AddInfo(FString::Printf(TEXT("B spent 1 CP. Surge up to %d inches remains unanswered."), Offer.DistanceInches));
            return Handoff(State, EStep::NextA);
        }
        const auto* Action = Issued(State, TEXT("Goaded to Fury"), TEXT("use-stratagem:goaded-to-fury:target:vehicles-b:forgefiend-1"));
        const auto* Decline = Issued(State, TEXT("Decline stratagem"), TEXT("decline_stratagem_window"));
        if (Offer.Cost != 1 || Offer.DistanceInches != 0 || !Action || !Decline)
        { return Finish(TEXT("Expected the 1 CP offer with no distance yet.")); }
        if (Step == EStep::OpenB)
        {
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Choose = Action->Id;
            Skip = Decline->Id;
            Step = EStep::RefreshB;
            Session->Refresh();
        }
        else
        {
            if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != Revision ||
                !State.RequestId.Equals(Request, ESearchCase::CaseSensitive) ||
                !Action->Id.Equals(Choose, ESearchCase::CaseSensitive) ||
                !Decline->Id.Equals(Skip, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Reaction changed on refresh.")); }
            Step = EStep::NextB;
            Session->SelectOfferedOption(Choose);
        }
        if (!State.bBusy || State.FuryReaction || State.PublicPoints || !State.Options.IsEmpty() ||
            !State.RequestId.IsEmpty() || State.DecisionPresentation != Presentation::Unavailable || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Busy state retained the reaction.")); }
        return false;
    }

private:
    enum class EStep { OpenA, OpenB, RefreshB, NextB, NextA };

    static const FLiveCoreOption* Issued(const FLiveCoreState& State, const TCHAR* Label, const TCHAR* OptionId)
    {
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            const auto& Item = State.Options[Index];
            if (Item.bAvailable && Item.Id.Equals(OptionId, ESearchCase::CaseSensitive) &&
                State.FiniteOptionLabel(Index).Equals(Label, ESearchCase::CaseSensitive)) { return &Item; }
        }
        return nullptr;
    }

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
                if (!Exact(Model.PlacedUnitId, TEXT("rangers-a:rangers-1")) || Model.RadiusInches <= 0 || Model.FacingDegrees != 0 ||
                    Expected.RemoveSingle(Model.PositionInches) != 1) { return false; }
            }
            else if (Exact(Model.OwnerPlayerId, TEXT("player-b")) && Exact(Model.PlacedUnitId, TEXT("vehicles-b:forgefiend-1")) &&
                Exact(Model.Id, TEXT("vehicles-b:forgefiend-1:000002638:forgefiend:001")) && Model.Ellipse &&
                Model.PositionInches == FVector(41, 58, 0) && Model.FacingDegrees == 180) { ++Targets; }
            else { return false; }
        }
        return Targets == 1 && Expected.IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        OpeningB.Reset();
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.Models.IsEmpty() ||
            !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.RequestId.IsEmpty() ||
            State.FuryReaction || !State.Options.IsEmpty() || !State.PublicArmyRosters.IsEmpty() ||
            State.PublicPoints.IsSet() || !Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty())
        { return Finish(TEXT("The privacy screen retained a player's display.")); }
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
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FString Request, Choose, Skip;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 Receipt = -1;
    TArray<FLiveCoreModel> OpeningB;
    EStep Step = EStep::OpenA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFuryRealTest,
    "Warhammer.LiveCore.Shooting.FurySession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFuryRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4FURY_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4fury-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Goaded to Fury session on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFuryIntegration::FFurySessionCheck(this, Id));
    return true;
}
#endif
