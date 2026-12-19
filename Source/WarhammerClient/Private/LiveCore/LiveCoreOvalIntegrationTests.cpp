#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreOvalIntegration
{
using namespace Warhammer::LiveCore;
using Presentation = ELiveCoreDecisionPresentation;

// prepare_p3_oval.py stops at A's first Movement choice and independently
// checks both players' unchanged projections after this read-only test.
class FOvalSessionCheck final : public IAutomationLatentCommand
{
public:
    FOvalSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Session(FLiveCoreSession::Create()), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (Step == EStep::Start)
        {
            Step = EStep::OpenA;
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Timed out reading the disposable oval inspection game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::RefreshA;
        if (!CanInspect(State) || !Session->CanBeginPlayerHandoff() || State.bCanReconcile ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
            State.Deployment || State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted)
        { return Finish(TEXT("Expected A's pending Movement unit choice without a command or draft.")); }
        if (const TCHAR* Error = CheckModels(State, bA)) { return Finish(Error); }
        if (State.Objectives.Num() != 6 ||
            !CheckMarker(State, TEXT("purge-the-foe-vs-purge-the-foe-layout-3-central-north"), FVector(23.7, 35.75, 0)) ||
            !CheckMarker(State, TEXT("purge-the-foe-vs-purge-the-foe-layout-3-central-south"), FVector(20.3, 24.25, 0)))
        { return Finish(TEXT("Expected both public central markers with distinct identities and poses.")); }

        if (Step == EStep::OpenA || Step == EStep::OpenB)
        {
            // Establish a separate baseline in each viewer's own namespace.
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Step = bA ? EStep::RefreshA : EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || CanInspect(State) || !State.Options.IsEmpty() || !State.RequestId.IsEmpty() ||
                State.DecisionPresentation != Presentation::Unavailable)
            { return Finish(TEXT("Refresh retained stale inspection or decision controls.")); }
            return false;
        }
        if (!State.RequestId.Equals(Request, ESearchCase::CaseSensitive) ||
            State.ProjectionRevision != Revision || State.ProjectionVersion <= Delivery)
        { return Finish(TEXT("Expected a new delivery of the same player's unchanged Movement choice.")); }
        if (!bA) { return Finish(nullptr); }

        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || State.bBusy || CanInspect(State) ||
            !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.Models.IsEmpty() ||
            !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty() || !State.Options.IsEmpty() ||
            !State.RequestId.IsEmpty() || !State.RequestType.IsEmpty() || State.Deployment ||
            State.DecisionPresentation != Presentation::Unavailable)
        { return Finish(TEXT("Expected a private handoff to B with A's view cleared.")); }
        Step = EStep::OpenB;
        Session->ContinuePlayerHandoff();
        return false;
    }

private:
    static bool CheckMarker(const FLiveCoreState& State, const FString& MarkerId, const FVector& Inches)
    {
        const FVector Origin = DisplayPoint(Inches, State.BoardBoundsInches.GetCenter()) + FVector(0, 0, 50.0);
        const int32 Index = PickObjective(State, Origin, FVector::DownVector);
        if (!State.Objectives.IsValidIndex(Index)) { return false; }
        const auto& Marker = State.Objectives[Index];
        FBoardHover Hover;
        Hover.Update(State, INDEX_NONE, Index);
        const FString Text = Hover.Details(State);
        return Marker.Id.Equals(MarkerId, ESearchCase::CaseSensitive) &&
            Marker.Role.Equals(TEXT("central"), ESearchCase::CaseSensitive) &&
            Marker.PositionInches.Equals(Inches, 1.e-9) && FMath::IsNearlyEqual(2.0 * Marker.RadiusInches, 40.0 / 25.4, 1.e-9) &&
            Text.Contains(MarkerId, ESearchCase::CaseSensitive) && Text.Contains(TEXT("Role   central")) &&
            Text.Contains(TEXT("1.575")) && Text.Contains(FString::Printf(TEXT("X %.3f   Y %.3f   Z 0.000"), Inches.X, Inches.Y));
    }

    static const TCHAR* CheckModels(const FLiveCoreState& State, bool bA)
    {
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0)
        { return TEXT("Expected exactly two placed models."); }
        const int32 ForgeIndex = State.Models.IndexOfByPredicate([](const FLiveCoreModel& Model)
        { return Model.Id.Equals(TEXT("vehicles-a:forgefiend-1:000002638:forgefiend:001"), ESearchCase::CaseSensitive); });
        const int32 LordIndex = State.Models.IndexOfByPredicate([](const FLiveCoreModel& Model)
        {
            return Model.Id.Equals(TEXT("vehicles-b:khorne-lord-of-skulls:000002642:khorne-lord-of-skulls:001"),
                ESearchCase::CaseSensitive);
        });
        if (ForgeIndex == INDEX_NONE || LordIndex == INDEX_NONE) { return TEXT("Unexpected model identities."); }

        const auto& Forge = State.Models[ForgeIndex];
        if (!Forge.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
            !Forge.PlacedUnitId.Equals(TEXT("vehicles-a:forgefiend-1"), ESearchCase::CaseSensitive) ||
            !Forge.PositionInches.Equals(FVector(11.5, 58.0, 0.0), 1.e-12) || Forge.FacingDegrees != 0.0 ||
            Forge.RadiusInches != 0.0 || Forge.Rectangle || !Forge.Ellipse ||
            !FMath::IsNearlyEqual(Forge.Ellipse->LengthInches, 120.0 / 25.4, 1.e-12) ||
            !FMath::IsNearlyEqual(Forge.Ellipse->WidthInches, 92.0 / 25.4, 1.e-12) ||
            Forge.Ellipse->RotationDegrees != 0.0)
        { return TEXT("Expected A's Forgefiend with its full 120 x 92 mm elliptical support and original pose."); }

        const auto& Lord = State.Models[LordIndex];
        if (!Lord.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !Lord.PlacedUnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Lord.PositionInches.Equals(FVector(40.0, 57.4, 0.0), 1.e-12) || Lord.FacingDegrees != 180.0 ||
            Lord.RadiusInches != 0.0 || Lord.Ellipse || !Lord.Rectangle ||
            Lord.Rectangle->LengthInches != 7.5 || Lord.Rectangle->WidthInches != 5.0 ||
            Lord.Rectangle->RotationDegrees != 0.0)
        { return TEXT("Expected B's Lord of Skulls with its 7.5 x 5 inch rectangular support and original pose."); }
        if (!ModelSummary(State, ForgeIndex).Contains(TEXT("4.724 x 3.622")) ||
            !ModelSummary(State, LordIndex).Contains(TEXT("7.500 x 5.000")))
        { return TEXT("Inspector omitted or changed the public support dimensions in inches."); }

        if (FocusForModel(State, LordIndex) != INDEX_NONE) { return TEXT("Unexpected Movement focus for B's model."); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
                FocusForModel(State, ForgeIndex) != INDEX_NONE)
            { return TEXT("B must wait without A's Movement controls or focus."); }
            return nullptr;
        }
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !State.Options[0].Id.Equals(Forge.PlacedUnitId, ESearchCase::CaseSensitive) ||
            FocusForModel(State, ForgeIndex) != 0)
        { return TEXT("A's only Movement option must focus the Forgefiend."); }
        const auto Members = FocusMembers(State, 0);
        if (Members.Num() != 1 || Members[0] != ForgeIndex) { return TEXT("Incorrect Movement option membership."); }
        return nullptr;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    enum class EStep { Start, OpenA, RefreshA, OpenB, RefreshB };
    FAutomationTestBase* Test;
    FString Id;
    TSharedRef<FLiveCoreSession> Session;
    double Started;
    EStep Step = EStep::Start;
    FString Request;
    int64 Revision = -1;
    uint64 Delivery = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalRealTest,
    "Warhammer.LiveCore.Inspection.OvalSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOvalRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P3OVAL_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3oval-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable oval inspection game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreOvalIntegration::FOvalSessionCheck(this, Id));
    return true;
}
#endif
