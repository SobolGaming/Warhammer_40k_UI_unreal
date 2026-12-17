#include "LiveCore/LiveCoreDeploymentDraft.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentFieldsTest,
    "Warhammer.LiveCore.Unit.Deployment.DecimalInput", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FLiveCoreDeploymentFieldsTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FDeploymentDraft Draft;
    FLiveCoreDeploymentRequest Offer;
    for (const TCHAR* Bad : {TEXT(""), TEXT("-"), TEXT("."), TEXT("nan"), TEXT("1..5"), TEXT("3in"), TEXT("1,5"),
        TEXT("5e2"), TEXT("1000001"), TEXT("-1000001"), TEXT("1111111111111111111111111")})
    {
        TestFalse(TEXT("Malformed coordinate"), Draft.Review(Offer, Bad, TEXT("7"), TEXT("0")));
        TestFalse(TEXT("No frozen offer"), Draft.Offer.IsSet());
        TestFalse(TEXT("Visible input diagnostic"), Draft.Error.IsEmpty());
    }
    TestFalse(TEXT("Y required"), Draft.Review(Offer, TEXT("1"), TEXT(""), TEXT("0")));
    TestFalse(TEXT("Negative angle"), Draft.Review(Offer, TEXT("1"), TEXT("1"), TEXT("-1")));
    TestFalse(TEXT("Full turn"), Draft.Review(Offer, TEXT("1"), TEXT("1"), TEXT("360")));
    TestTrue(TEXT("No rule or board snapping"), Draft.Review(Offer, TEXT(" -1.123456789 "), TEXT(".25"), TEXT("359.99")));
    TestTrue(TEXT("Pose precision"), Draft.PositionInches.X == -1.123456789 && Draft.PositionInches.Y == 0.25 &&
        Draft.FacingDegrees == 359.99 && Draft.Error.IsEmpty());
    TestFalse(TEXT("Review frozen"), Draft.Review(Offer, TEXT("2"), TEXT("3"), TEXT("4")));
    Draft.Edit();
    TestTrue(TEXT("Back to edit"), !Draft.Offer.IsSet() && Draft.X == TEXT("-1.123456789"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentDraftTest,
    "Warhammer.LiveCore.Unit.Deployment.DraftLifetime", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FLiveCoreDeploymentDraftTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("draft-session");
    FLiveCoreDeploymentRequest Offer;
    Offer.PlayerId = State.ViewerPlayerId;
    Offer.SessionId = State.SessionId;
    Offer.Revision = 29;
    Offer.ModelId = TEXT("model");
    FDeploymentDraft Draft;
    TestTrue(TEXT("Review"), Draft.Review(Offer, TEXT("20"), TEXT("10"), TEXT("0")));
    FDeploymentDraft Refresh = Draft;
    State.bBusy = true;
    Refresh.OnSessionChanged(State);
    TestTrue(TEXT("Refresh removes preview"), Refresh.X.IsEmpty() && !Refresh.Offer.IsSet());
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    Draft.OnSessionChanged(State);
    State.bBusy = false;
    State.bUnknown = true;
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Unknown stays locked"), Draft.Stage == FDeploymentDraft::EStage::Submitted);
    State.bUnknown = false;
    State.Deployment = Offer;
    FDeploymentDraft Retry = Draft;
    Retry.OnSessionChanged(State);
    TestTrue(TEXT("Same offer restores only editing"), Retry.Stage == FDeploymentDraft::EStage::Editing &&
        Retry.X == TEXT("20") && Retry.Y == TEXT("10") && !Retry.Offer.IsSet());
    FDeploymentDraft Changed = Draft;
    State.Deployment->Revision++;
    Changed.OnSessionChanged(State);
    TestTrue(TEXT("Revision change clears values"), Changed.X.IsEmpty());
    State.Deployment = Offer;
    State.bHandoffPending = true;
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Handoff clears values"), Draft.X.IsEmpty() && !Draft.Offer.IsSet());
    return true;
}
#endif
