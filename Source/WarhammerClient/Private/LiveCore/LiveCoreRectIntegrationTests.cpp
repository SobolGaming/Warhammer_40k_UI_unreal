#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p3_rect.py creates and independently verifies the read-only game.
class FRectSessionCheck final : public IAutomationLatentCommand
{
public:
    FRectSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Hull inspection timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        using namespace Warhammer::LiveCore;
        const bool bViewerA = Step != EStep::OtherViewer;
        if (!CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.RequestId.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bViewerA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / shooting"), ESearchCase::CaseSensitive) ||
            State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome || State.Deployment.IsSet() ||
            State.Models.Num() != 2 || State.UnplacedModelCount != 0)
        { return Finish(TEXT("Expected a verified two-vehicle Shooting view without a submission.")); }

        if (const TCHAR* Failure = CheckSupport(State, true, bViewerA)) { return Finish(Failure); }
        if (const TCHAR* Failure = CheckSupport(State, false, false)) { return Finish(Failure); }
        if (!bViewerA)
        {
            if (!State.Options.IsEmpty() || State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor)
            { return Finish(TEXT("Unexpected Shooting controls for B.")); }
            return Finish(nullptr);
        }
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2)
        { return Finish(TEXT("Missing shooter and completion options.")); }
        if (Step == EStep::Open)
        {
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Step = EStep::Refresh;
            Session->Refresh();
            if (!State.bBusy || CanInspect(State) || !State.Options.IsEmpty())
            { return Finish(TEXT("Refresh retained inspection controls.")); }
            return false;
        }
        if (!Request.Equals(State.RequestId, ESearchCase::CaseSensitive) || State.ProjectionRevision != Revision ||
            State.ProjectionVersion <= Delivery)
        { return Finish(TEXT("Refresh did not return the same offer in a fresh view.")); }
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.ViewerPlayerId.IsEmpty() ||
            !State.RequestId.IsEmpty() || !State.Models.IsEmpty() || !State.Options.IsEmpty() || CanInspect(State))
        { return Finish(TEXT("Former viewer data survived handoff.")); }
        Step = EStep::OtherViewer;
        Session->ContinuePlayerHandoff();
        return false;
    }

private:
    static const TCHAR* CheckSupport(const FLiveCoreState& State, bool bOwnerA, bool bCanFocus)
    {
        using namespace Warhammer::LiveCore;
        const FString Owner = bOwnerA ? TEXT("player-a") : TEXT("player-b");
        const int32 Index = State.Models.IndexOfByPredicate([&](const FLiveCoreModel& Model)
        { return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive); });
        if (Index == INDEX_NONE) { return TEXT("Missing placed vehicle for one player."); }
        const auto& Model = State.Models[Index];
        if (!Model.Rectangle.IsSet() || Model.RadiusInches != 0.0 || Model.Rectangle->LengthInches != 7.5 ||
            Model.Rectangle->WidthInches != 5.0 || Model.Rectangle->RotationDegrees != 0.0)
        { return TEXT("Incorrect support dimensions or local angle."); }
        const FVector Position(bOwnerA ? 6.6 : 40.0, 57.4, 0.0);
        if (!Model.PositionInches.Equals(Position, 1.e-6) || Model.FacingDegrees != (bOwnerA ? 0.0 : 180.0))
        { return TEXT("Incorrect vehicle position or facing."); }
        const FVector Top = DisplayPoint(Position, State.BoardBoundsInches.GetCenter()) + FVector(0, 0, 50);
        if (PickModel(State, Top + FVector(9, 6, 0), FVector::DownVector) != Index)
        { return TEXT("Missed an interior vehicle corner."); }
        if (PickModel(State, Top + FVector(0, 7, 0), FVector::DownVector) != INDEX_NONE)
        { return TEXT("Hit a vehicle beyond its short edge."); }
        if (!ModelSummary(State, Index).Contains(TEXT("7.500 x 5.000")))
        { return TEXT("Inspector omitted support dimensions."); }

        const int32 Focus = FocusForModel(State, Index);
        if (!bCanFocus) { return Focus == INDEX_NONE ? nullptr : TEXT("Unexpected focus for another actor or model."); }
        if (!State.Options.IsValidIndex(Focus)) { return TEXT("No shooter focus for A's vehicle."); }
        if (!State.Options[Focus].Id.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive))
        { return TEXT("Focus selected a different unit."); }
        const auto Members = FocusMembers(State, Focus);
        if (Members.Num() != 1 || Members[0] != Index) { return TEXT("Focus returned unexpected model indices."); }
        return nullptr;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    enum class EStep { Open, Refresh, OtherViewer };
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Open;
    FString Request;
    int64 Revision = -1;
    uint64 Delivery = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectRealTest,
    "Warhammer.LiveCore.Inspection.RectSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRectRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P3RECT_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a fresh disposable two-vehicle game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FRectSessionCheck(this, Id));
    return true;
}
#endif
