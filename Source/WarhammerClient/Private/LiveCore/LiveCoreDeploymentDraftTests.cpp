#include "LiveCore/LiveCoreDeploymentDraft.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
constexpr EAutomationTestFlags DraftFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

FLiveCoreDeploymentRequest DraftOffer()
{
    FLiveCoreDeploymentRequest Offer;
    Offer.PlayerId = TEXT("player-b");
    Offer.SessionId = TEXT("draft-session");
    Offer.Revision = 29;
    Offer.Members = {{TEXT("third"), 1.125}, {TEXT("First"), 0.5}, {TEXT("second"), 1.25},
        {TEXT("fifth"), 0.75}, {TEXT("fourth"), 0.625}};
    return Offer;
}

TArray<Warhammer::LiveCore::FDeploymentRow> DraftInputs()
{
    return {
        {TEXT("third"), TEXT("3"), TEXT("3"), TEXT("180")},
        {TEXT("First"), TEXT("3"), TEXT("4.8"), TEXT("10")},
        {TEXT("second"), TEXT("3"), TEXT("6.6"), TEXT("0")},
        {TEXT("fifth"), TEXT("4.8"), TEXT("3"), TEXT("90")},
        {TEXT("fourth"), TEXT("4.8"), TEXT("45"), TEXT("123.456789")}
    };
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentFieldsTest,
    "Warhammer.LiveCore.Unit.Deployment.DecimalInput", DraftFlags)
bool FLiveCoreDeploymentFieldsTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FDeploymentDraft Draft;
    FLiveCoreDeploymentRequest Offer;
    Offer.Members.Add(FLiveCoreDeploymentMember{TEXT("model"), 0.5});
    auto Review = [&](const TCHAR* X, const TCHAR* Y, const TCHAR* Facing)
    {
        return Draft.Review(Offer, {{TEXT("model"), X, Y, Facing}});
    };
    for (const TCHAR* Bad : {TEXT(""), TEXT("-"), TEXT("."), TEXT("nan"), TEXT("1..5"), TEXT("3in"), TEXT("1,5"),
        TEXT("5e2"), TEXT("1000001"), TEXT("-1000001"), TEXT("1111111111111111111111111")})
    {
        TestFalse(TEXT("Malformed coordinate"), Review(Bad, TEXT("7"), TEXT("0")));
        TestTrue(TEXT("No frozen offer or pose"), !Draft.Offer.IsSet() && Draft.Poses.IsEmpty());
        TestTrue(TEXT("Visible input diagnostic"), Draft.Error.Contains(TEXT("Row 1 needs X")));
    }
    TestFalse(TEXT("Y required"), Review(TEXT("1"), TEXT(""), TEXT("0")));
    TestFalse(TEXT("Negative angle"), Review(TEXT("1"), TEXT("1"), TEXT("-1")));
    TestFalse(TEXT("Full turn"), Review(TEXT("1"), TEXT("1"), TEXT("360")));
    if (!TestTrue(TEXT("No rule or board snapping"), Review(TEXT(" -1.123456789 "), TEXT(".25"), TEXT("359.99")) &&
        Draft.Poses.Num() == 1 && Draft.Rows.Num() == 1)) { return false; }
    TestTrue(TEXT("Pose precision"), Draft.Poses[0].PositionInches.X == -1.123456789 &&
        Draft.Poses[0].PositionInches.Y == 0.25 && Draft.Poses[0].FacingDegrees == 359.99 && Draft.Error.IsEmpty());
    TestFalse(TEXT("Review frozen"), Review(TEXT("2"), TEXT("3"), TEXT("4")));
    Draft.Edit();
    TestTrue(TEXT("Back to edit"), !Draft.Offer.IsSet() && Draft.Poses.IsEmpty() && Draft.Rows[0].X == TEXT(" -1.123456789 "));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentGroupDraftTest,
    "Warhammer.LiveCore.Unit.Deployment.CompleteGroup", DraftFlags)
bool FLiveCoreDeploymentGroupDraftTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FDeploymentDraft Draft;
    auto Offer = DraftOffer();
    auto Rows = DraftInputs();
    Rows[2].Y = TEXT("");
    TestFalse(TEXT("Middle Y missing"), Draft.Review(Offer, Rows));
    TestTrue(TEXT("Keep later input, publish no partial draft"), Draft.Error.Contains(TEXT("Row 3 needs Y")) &&
        Draft.Rows.Num() == 5 && Draft.Rows[4].Y == TEXT("45") && Draft.Poses.IsEmpty() && !Draft.Offer.IsSet());
    Rows[2].Y = TEXT("6.6");
    Rows[4].Facing = TEXT("90deg");
    TestFalse(TEXT("Invalid last angle"), Draft.Review(Offer, Rows));
    TestTrue(TEXT("Identify field and row"), Draft.Error.Contains(TEXT("Row 5")) &&
        Draft.Error.Contains(TEXT("facing")) && Draft.Poses.IsEmpty());
    Rows = DraftInputs();
    if (!TestTrue(TEXT("Complete draft"), Draft.Review(Offer, Rows) && Draft.Poses.Num() == 5)) { return false; }
    for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
    {
        TestTrue(TEXT("Issued order"), Draft.Poses[Index].ModelId.Equals(Offer.Members[Index].ModelId, ESearchCase::CaseSensitive));
    }
    TestTrue(TEXT("Per-model pose preserved"), Draft.Poses[0].FacingDegrees == 180 && Draft.Poses[1].PositionInches.Y == 4.8 &&
        Draft.Poses[4].FacingDegrees == 123.456789 && Draft.Poses[4].PositionInches.Y == 45);
    Draft.Edit();
    TestTrue(TEXT("Editing keeps all fields but removes the preview"), Draft.Rows.Num() == 5 && Draft.Poses.IsEmpty());
    Rows.Swap(0, 3);
    TestFalse(TEXT("Reordered models"), Draft.Review(Offer, Rows));
    TestTrue(TEXT("No text reused on a different model"), Draft.Rows.IsEmpty());
    Rows = DraftInputs();
    Rows[1].ModelId = TEXT("first");
    TestFalse(TEXT("Case change"), Draft.Review(Offer, Rows));
    Rows[1].ModelId = Rows[0].ModelId;
    TestFalse(TEXT("Duplicate row"), Draft.Review(Offer, Rows));
    Rows = DraftInputs();
    Rows.Pop();
    TestFalse(TEXT("Missing row"), Draft.Review(Offer, Rows));
    Rows = DraftInputs();
    Rows.Add(FDeploymentRow{TEXT("extra"), TEXT("4"), TEXT("5"), TEXT("0")});
    TestFalse(TEXT("Extra row"), Draft.Review(Offer, Rows));
    Offer.Members.Add(FLiveCoreDeploymentMember{TEXT("extra"), 1.0});
    TestFalse(TEXT("Unsupported size"), Draft.Review(Offer, Rows));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeepStrikeDraftTest,
    "Warhammer.LiveCore.Unit.DeepStrike.Draft", DraftFlags)
bool FLiveCoreDeepStrikeDraftTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    auto Arrival = DraftOffer();
    Arrival.Action = ELiveCoreGroundAction::DeepStrike;
    Arrival.Members.SetNum(3);
    auto Rows = DraftInputs();
    Rows.SetNum(3);
    FDeploymentDraft Draft;
    Rows[2].Facing.Reset();
    TestFalse(TEXT("Arrival needs an explicit facing"), Draft.Review(Arrival, Rows));
    TestTrue(TEXT("Incomplete reserve unit has no preview"), Draft.Poses.IsEmpty() && !Draft.Offer.IsSet());
    Rows[2].Facing = TEXT("0");
    Rows[1].Waypoints.AddDefaulted();
    TestFalse(TEXT("Arrival has no starting path"), Draft.Review(Arrival, Rows));
    Rows[1].Waypoints.Reset();
    if (!TestTrue(TEXT("Review all three at once"), Draft.Review(Arrival, Rows) && Draft.Poses.Num() == 3)) { return false; }
    Draft.Edit();
    TestTrue(TEXT("Editing keeps inputs but clears the preview"), Draft.Rows.Num() == 3 &&
        Draft.Rows[2].Facing == TEXT("0") && Draft.Poses.IsEmpty());
    if (!TestTrue(TEXT("Review corrected inputs"), Draft.Review(Arrival, Rows))) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Arrival.SessionId;
    State.ViewerPlayerId = Arrival.PlayerId;
    State.bLastCommandHasOutcome = true;
    State.bLastCommandCommitted = true;
    State.RequestType = TEXT("select_movement_unit");
    State.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("A recorded failed Ingress clears the draft at unit selection"),
        Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() && !Draft.Offer.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentDraftTest,
    "Warhammer.LiveCore.Unit.Deployment.DraftLifetime", DraftFlags)
bool FLiveCoreDeploymentDraftTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const auto Offer = DraftOffer();
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Offer.SessionId;
    State.ViewerPlayerId = Offer.PlayerId;
    State.SessionRevision = State.ProjectionRevision = Offer.Revision;
    FDeploymentDraft Draft;
    if (!TestTrue(TEXT("Review"), Draft.Review(Offer, DraftInputs()))) { return false; }
    FDeploymentDraft Refresh = Draft;
    State.bBusy = true;
    Refresh.OnSessionChanged(State);
    TestTrue(TEXT("Refresh removes preview"), Refresh.Rows.IsEmpty() && Refresh.Poses.IsEmpty() && !Refresh.Offer.IsSet());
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
        Retry.Rows.Num() == 5 && Retry.Rows[0].X == TEXT("3") && Retry.Rows[4].Y == TEXT("45") &&
        Retry.Rows[4].Facing == TEXT("123.456789") && Retry.Poses.IsEmpty() && !Retry.Offer.IsSet());

    auto Cleared = [&](const TCHAR* Label)
    {
        auto Changed = Draft;
        Changed.OnSessionChanged(State);
        TestTrue(Label, Changed.Rows.IsEmpty() && Changed.Poses.IsEmpty() && !Changed.Offer.IsSet());
    };
    State.Deployment->Revision++;
    Cleared(TEXT("Revision change clears values"));
    State.Deployment = Offer;
    State.Deployment->Members.Swap(1, 4);
    Cleared(TEXT("Changed member order clears all values"));
    State.Deployment = Offer;
    State.Deployment->Members[4].ModelId = TEXT("FOURTH");
    Cleared(TEXT("Case-sensitive identity drift clears all values"));
    State.Deployment = Offer;
    State.bLastCommandHasOutcome = State.bLastCommandAccepted = true;
    Cleared(TEXT("Acceptance clears values"));
    State.bLastCommandHasOutcome = State.bLastCommandAccepted = false;
    State.bHandoffPending = true;
    Cleared(TEXT("Handoff clears values"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCombatDraftTest,
    "Warhammer.LiveCore.Unit.CombatDisembark.Review", DraftFlags)
bool FLiveCoreCombatDraftTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    using EChoice = ELiveCorePlacementChoice;
    auto Offer = DraftOffer();
    Offer.Members.SetNum(1);
    Offer.Action = ELiveCoreGroundAction::TacticalDisembark;
    auto Rows = DraftInputs();
    Rows.SetNum(1);
    FDeploymentDraft Draft;
    TestFalse(TEXT("No inferred alternate"), Draft.ToggleDisembark(Offer));
    Offer.bCombatDisembarkOffered = true;
    TestTrue(TEXT("Default to the offer"), Draft.PlacementChoice() == EChoice::Offered);
    TestTrue(TEXT("Select Combat"), Draft.ToggleDisembark(Offer));
    auto Unavailable = Offer;
    Unavailable.bCombatDisembarkOffered = false;
    TestFalse(TEXT("Cannot review a missing choice"), Draft.Review(Unavailable, Rows));
    TestTrue(TEXT("Review the explicit choice"), Draft.Review(Offer, Rows));
    TestFalse(TEXT("Review locks the mode"), Draft.ToggleDisembark(Offer));
    Draft.Edit();
    TestTrue(TEXT("Edit preserves mode and rows"), Draft.PlacementChoice() == EChoice::Combat &&
        Draft.Rows.Num() == 1 && Draft.Rows[0].X == Rows[0].X && Draft.Poses.IsEmpty());
    if (!TestTrue(TEXT("Review again"), Draft.Review(Offer, Rows))) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Offer.SessionId;
    State.ViewerPlayerId = Offer.PlayerId;
    State.SessionRevision = State.ProjectionRevision = Offer.Revision;
    State.bUnknown = true;
    Draft.OnSessionChanged(State);
    TestFalse(TEXT("Unknown keeps mode locked"), Draft.ToggleDisembark(Offer));
    State.bUnknown = false;
    State.Deployment = Offer;
    auto Changed = Draft;
    Changed.OnSessionChanged(State);
    TestTrue(TEXT("Same offer restores mode for editing"), Changed.PlacementChoice() == EChoice::Combat &&
        Changed.Stage == FDeploymentDraft::EStage::Editing && Changed.Rows.Num() == 1);
    TestTrue(TEXT("Switch back explicitly"), Changed.ToggleDisembark(Offer) && Changed.PlacementChoice() == EChoice::Offered);
    State.Deployment = Unavailable;
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Changed permissions clear mode and coordinates"),
        Draft.PlacementChoice() == EChoice::Offered && Draft.Rows.IsEmpty());
    return true;
}
#endif
