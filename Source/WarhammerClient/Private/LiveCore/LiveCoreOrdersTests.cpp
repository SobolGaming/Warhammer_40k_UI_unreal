#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"

namespace LiveCoreTacticalTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace LiveCoreOrdersTest
{
namespace Wire = Warhammer::Migration::E01;
using LiveCoreProtocol::ECoreProfile;
constexpr EAutomationTestFlags OrdersFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

static void SetOptions(const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options)
{
    TArray<TSharedPtr<FJsonValue>> Ids;
    for (const auto& Option : Options) { Ids.Add(Option->AsObject()->TryGetField(TEXT("option_id"))); }
    Pending->SetArrayField(TEXT("options"), Options);
    const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
}

// Synthetic public Command window. Keep the Tactical fixture's board, points and B's Fixed cards.
static bool BuildHand(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId, int32 Count)
{
    if (!LiveCoreTacticalTest::Build(Test, Root, GameId)) { return false; }
    const FString Source = TEXT(R"({
        "payload":{"finite":true,"stratagem_context":{"player_id":"player-a","active_player_id":"player-a",
            "phase":"command","battle_round":1,"trigger_kind":"start_phase"}},
        "decline":{"option_id":"decline_stratagem_window","label":"Decline Stratagem Window",
            "payload":{"submission_kind":"decline_stratagem_window"}},
        "record":{"availability_kind":"core","detachment_id":null,"disabled":false,
            "definition":{"stratagem_id":"new-orders","name":"New Orders","handler_id":"core:new-orders",
                "source_id":"gw-11e-core-stratagems:core:new-orders","command_point_cost":1,"category":"strategic_ploy",
                "when_descriptor":"command phase tactical secondary mission step",
                "target_descriptor":"one active tactical secondary mission card",
                "effect_descriptor":"discard the card and draw a replacement",
                "restrictions_descriptor":"chapter approved tactical mission support",
                "timing":{"trigger_kind":"start_phase","phase":"command","timing_window_id":null},
                "target_spec":{"target_kind":"tactical_secondary_card","enumerable":true,
                    "target_policy_id":"active_tactical_secondary_card","required_keywords":[],"required_keywords_any":[],
                    "required_faction_keywords":[],"excluded_keywords":[],"excluded_faction_keywords":[]},
                "restriction_policy":{"same_stratagem_per_phase":true,"same_unit_target_per_phase":true,
                    "once_per_turn":false,"once_per_battle":true,"once_per_target_per_phase":false,
                    "allow_battle_shocked_targets":false},
                "eligible_roll_types":[],"effect_payload":null}},
        "target":{"target_kind":"tactical_secondary_card","target_player_id":"player-a","target_unit_instance_id":null}
    })");
    TSharedPtr<FJsonObject> Data;
    Wire::FReadError Error;
    if (!Test.TestTrue(TEXT("Synthetic New Orders catalog and context"), Wire::ParseObject(Source, Data, Error)))
    { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('c'));
    Board->SetStringField(TEXT("request_id"), Request);
    Board->SetArrayField(TEXT("legal_candidate_refs"), {});
    Pending->SetStringField(TEXT("request_id"), Request);
    Pending->SetStringField(TEXT("decision_type"), TEXT("use_stratagem"));
    const auto Payload = Data->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("stratagem_context"));
    Context->SetStringField(TEXT("game_id"), GameId);
    Context->SetStringField(TEXT("timing_window_id"), TEXT("view-window-") + FString::ChrN(64, TEXT('d')));
    Pending->SetObjectField(TEXT("payload"), Payload);
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    UI->SetStringField(TEXT("interaction_kind"), TEXT("opportunity_window"));
    UI->GetObjectField(TEXT("display_hints"))->SetStringField(TEXT("confirm_label"), TEXT("Resolve Opportunity"));
    UI->GetObjectField(TEXT("display_hints"))->SetStringField(TEXT("decline_label"), TEXT("Decline"));
    Variant->SetStringField(TEXT("interaction_kind"), TEXT("opportunity_window"));
    Variant->SetStringField(TEXT("display_label"), TEXT("Resolve Opportunity"));

    auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
    TArray<TSharedPtr<FJsonValue>> Options{Data->TryGetField(TEXT("decline"))};
    const auto Record = Data->GetObjectField(TEXT("record"));
    Record->SetStringField(TEXT("record_id"), TEXT("view-record-") + FString::ChrN(64, TEXT('e')));
    const TCHAR* Missions[] = {TEXT("behind-enemy-lines"), TEXT("beacon"), TEXT("secure-no-mans-land")};
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FString Id = Missions[Index];
        const auto Card = MakeShared<FJsonObject>(*Cards[0]->AsObject());
        Card->SetStringField(TEXT("player_id"), TEXT("player-a"));
        Card->SetStringField(TEXT("mode"), TEXT("tactical"));
        Card->SetStringField(TEXT("source_result_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('f')));
        Card->SetStringField(TEXT("secondary_mission_id"), Id);
        Cards.Add(MakeShared<FJsonValueObject>(Card));

        const auto Target = MakeShared<FJsonObject>(*Data->GetObjectField(TEXT("target")));
        Target->SetStringField(TEXT("target_secondary_mission_id"), Id);
        const auto Choice = MakeShared<FJsonObject>();
        Choice->SetStringField(TEXT("submission_kind"), TEXT("use_stratagem"));
        Choice->SetObjectField(TEXT("target_binding"), Target);
        Choice->SetObjectField(TEXT("context"), MakeShared<FJsonObject>(*Context));
        Choice->SetObjectField(TEXT("catalog_record"), MakeShared<FJsonObject>(*Record));
        Choice->SetField(TEXT("effect_selection"), MakeShared<FJsonValueNull>());
        const auto Option = MakeShared<FJsonObject>();
        Option->SetStringField(TEXT("option_id"), TEXT("use-stratagem:new-orders:target:") + Id);
        Option->SetStringField(TEXT("label"), TEXT("New Orders"));
        Option->SetObjectField(TEXT("payload"), Choice);
        Options.Add(MakeShared<FJsonValueObject>(Option));
    }
    SetOptions(Pending, Options);
    View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
    return true;
}

bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId)
{
    return BuildHand(Test, Root, GameId, 2);
}

static bool ReadView(const TSharedPtr<FJsonObject>& Root, FLiveCoreState& State, const FString& Viewer,
    ECoreProfile Profile = ECoreProfile::Core494)
{
    FString Text, Error;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    return FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)) &&
        LiveCoreProtocol::ReadProjection(Text, State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNewOrdersTest,
    "Warhammer.LiveCore.Unit.Command.NewOrders494", LiveCoreOrdersTest::OrdersFlags)
bool FLiveCoreNewOrdersTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreOrdersTest;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreOrdersTest::Build(*this, Root, TEXT("game-Test"))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Context = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    FLiveCoreState State;
    const auto ReadA = [&]() { return ReadView(Root, State, TEXT("player-a")); };
    const auto CheckOrder = [&](bool bReversed)
    {
        if (!TestTrue(TEXT("A sees two active missions and three actions at the current revision"),
            ReadA() && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            !State.TacticalDraw && State.TacticalCards.Num() == 2 && State.NewOrders && State.Options.Num() == 3 &&
            State.NewOrders->OptionIds.Num() == 3 && State.NewOrders->Titles.Num() == 3 &&
            State.NewOrders->Revision == State.ProjectionRevision && State.ProjectionRevision == (bReversed ? 90 : 83) &&
            State.PublicPoints && State.PublicPoints->Revision == State.ProjectionRevision &&
            State.PublicPoints->ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
            State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 1 &&
            State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0)) { return false; }
        const auto& Offer = State.NewOrders.GetValue();
        TestEqualSensitive(TEXT("Game"), Offer.GameId, FString(TEXT("game-Test")));
        TestEqualSensitive(TEXT("Viewer"), Offer.Viewer, FString(TEXT("player-a")));
        TestEqualSensitive(TEXT("Issued request"), Offer.RequestId, Pending->GetStringField(TEXT("request_id")));
        TestEqualSensitive(TEXT("Current request"), State.RequestId, Offer.RequestId);
        TestEqualSensitive(TEXT("Issued window"), Offer.WindowId, Context->GetStringField(TEXT("timing_window_id")));
        const TCHAR* Titles[] = {TEXT(""), TEXT("Behind Enemy Lines"), TEXT("Beacon")};
        const TCHAR* Labels[] = {TEXT("Keep both missions"), TEXT("Replace Behind Enemy Lines (1 CP)"), TEXT("Replace Beacon (1 CP)")};
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const int32 Original = bReversed ? 2 - Index : Index;
            const FString Id = Options[Original]->AsObject()->GetStringField(TEXT("option_id"));
            TestTrue(TEXT("Issued choice is available"), State.Options[Index].bAvailable);
            TestEqualSensitive(TEXT("Issued option"), State.Options[Index].Id, Id);
            TestEqualSensitive(TEXT("Bound option"), Offer.OptionIds[Index], Id);
            TestEqualSensitive(TEXT("Target title or free decline"), Offer.Titles[Index], FString(Titles[Original]));
            TestEqualSensitive(TEXT("Action and price"), State.FiniteOptionLabel(Index), FString(Labels[Original]));
        }
        return true;
    };
    if (!CheckOrder(false)) { return false; }
    FLiveCoreState Legacy;
    if (!TestTrue(TEXT("49.3 preserves all ordinary actions"),
        ReadView(Root, Legacy, TEXT("player-a"), ECoreProfile::Core493) && !Legacy.NewOrders &&
        Legacy.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && Legacy.Options.Num() == 3 &&
        Legacy.TacticalCards.IsEmpty())) { return false; }
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const auto Row = Options[Index]->AsObject();
        TestTrue(TEXT("49.3 action stays available"), Legacy.Options[Index].bAvailable);
        TestEqualSensitive(TEXT("49.3 ID"), Legacy.Options[Index].Id, Row->GetStringField(TEXT("option_id")));
        TestEqualSensitive(TEXT("49.3 label"), Legacy.FiniteOptionLabel(Index), Row->GetStringField(TEXT("label")));
    }
    // A fresh request reuses the option IDs. Move the decline to the end.
    // Reverse the paid choices too, leaving the hand in its original order.
    Root->SetNumberField(TEXT("session_revision"), 90);
    const FString Next = TEXT("view-request-") + FString::ChrN(64, TEXT('b'));
    Pending->SetStringField(TEXT("request_id"), Next);
    Board->SetStringField(TEXT("request_id"), Next);
    SetOptions(Pending, {Options[2], Options[1], Options[0]});
    if (!CheckOrder(true)) { return false; }
    State.Options.Swap(0, 1);
    TestTrue(TEXT("A stale index cannot relabel another card"), State.FiniteOptionLabel(0).IsEmpty() &&
        State.FiniteOptionLabel(1).IsEmpty() && State.FiniteOptionLabel(3).IsEmpty());
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears controls and titles"), !State.NewOrders && State.TacticalCards.IsEmpty() &&
        State.RequestId.IsEmpty() && State.Options.IsEmpty() && State.FiniteOptionLabel(2).IsEmpty());
    if (!CheckOrder(true)) { return false; }
    FLiveCoreState Waiting;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B sees a public decision for A without A's controls or titles"),
        ReadView(Root, Waiting, TEXT("player-b")) && Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        !Waiting.NewOrders && Waiting.Options.IsEmpty() && Waiting.TacticalCards.IsEmpty());
    TestEqualSensitive(TEXT("B keeps Fixed missions"), Waiting.MissionSummary, FString(TEXT("fixed: assassination, bring_it_down")));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    View->SetField(TEXT("pending_decision"), MakeShared<FJsonValueNull>());
    Board->SetField(TEXT("request_id"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("A later view clears the window and preserves the active hand"), ReadA() && !State.NewOrders &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::NoPending && State.TacticalCards.Num() == 2 &&
        State.Options.IsEmpty() && State.RequestId.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNewOrdersValidationTest,
    "Warhammer.LiveCore.Unit.Command.NewOrdersValidation494", LiveCoreOrdersTest::OrdersFlags)
bool FLiveCoreNewOrdersValidationTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreOrdersTest;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreOrdersTest::Build(*this, Root, TEXT("game-Test"))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("stratagem_context"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto First = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Second = Options[2]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Target = First->GetObjectField(TEXT("target_binding"));
    const auto Record = Second->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Record->GetObjectField(TEXT("definition"));
    const auto Card = View->GetArrayField(TEXT("public_secondary_mission_card_states"))[2]->AsObject();
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    FLiveCoreState State;
    const auto ReadA = [&]() { return ReadView(Root, State, TEXT("player-a")); };
    if (!TestTrue(TEXT("Valid offer before mutations"), ReadA() && State.NewOrders && State.Options.Num() == 3))
    { return false; }
    const auto Block = [&](const TCHAR* Reason, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, TSharedPtr<FJsonValue> Bad)
    {
        const auto Old = Row->TryGetField(Key);
        Row->SetField(Key, Bad);
        TestTrue(Reason, ReadA() && !State.NewOrders && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty());
        if (Old) { Row->SetField(Key, Old); } else { Row->RemoveField(Key); }
    };
    Block(TEXT("Wrong game"), Root, TEXT("game_id"), MakeShared<FJsonValueString>(TEXT("game-test")));
    Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Block(TEXT("Wrong phase"), View, TEXT("current_battle_phase"), MakeShared<FJsonValueString>(TEXT("movement")));
    Block(TEXT("Wrong round"), View, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Unexpected proposal"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Block(TEXT("Not finite"), Payload, TEXT("finite"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Empty window"), Context, TEXT("timing_window_id"), MakeShared<FJsonValueString>(TEXT("")));
    Block(TEXT("Different option window"), Second->GetObjectField(TEXT("context")), TEXT("timing_window_id"),
        MakeShared<FJsonValueString>(TEXT("view-window-") + FString::ChrN(64, TEXT('a'))));
    Block(TEXT("Other option game"), First->GetObjectField(TEXT("context")), TEXT("game_id"),
        MakeShared<FJsonValueString>(TEXT("game-test")));
    Block(TEXT("Wrong timing"), Definition->GetObjectField(TEXT("timing")), TEXT("trigger_kind"),
        MakeShared<FJsonValueString>(TEXT("end_phase")));
    Block(TEXT("Wrong price"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Price is a string"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueString>(TEXT("1")));
    Block(TEXT("Disabled option"), Record, TEXT("disabled"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Different catalog entry"), Record, TEXT("record_id"),
        MakeShared<FJsonValueString>(TEXT("view-record-") + FString::ChrN(64, TEXT('a'))));
    Block(TEXT("Other handler"), Definition, TEXT("handler_id"), MakeShared<FJsonValueString>(TEXT("core:other")));
    Block(TEXT("Wrong target player"), Target, TEXT("target_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Block(TEXT("Unit bound alongside card"), Target, TEXT("target_unit_instance_id"), MakeShared<FJsonValueString>(TEXT("unit-1")));
    Block(TEXT("Two options target Beacon"), Target, TEXT("target_secondary_mission_id"), MakeShared<FJsonValueString>(TEXT("beacon")));
    Block(TEXT("Different active card"), Card, TEXT("secondary_mission_id"), MakeShared<FJsonValueString>(TEXT("cleanse")));
    Block(TEXT("Hidden card cannot supply a target"), Card, TEXT("hidden"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Discarded card"), Card, TEXT("status"), MakeShared<FJsonValueString>(TEXT("discarded")));
    Block(TEXT("Decline carries a target"), Options[0]->AsObject()->GetObjectField(TEXT("payload")),
        TEXT("target_binding"), MakeShared<FJsonValueObject>(Target));
    Block(TEXT("Wrong interaction"), UI, TEXT("interaction_kind"), MakeShared<FJsonValueString>(TEXT("confirmation")));
    Block(TEXT("Missing candidates"), Limits, TEXT("candidate_option_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Block(TEXT("Multiple choices"), Limits, TEXT("maximum_selections"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Wrong variant"), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject(), TEXT("variant_id"),
        MakeShared<FJsonValueString>(TEXT("other")));

    // The full hand and the set of targets agree, but the bindings no longer match their option IDs.
    const auto OtherTarget = Second->GetObjectField(TEXT("target_binding"));
    First->SetObjectField(TEXT("target_binding"), OtherTarget);
    Second->SetObjectField(TEXT("target_binding"), Target);
    TestTrue(TEXT("Crossed bindings cannot relabel a paid action"), ReadA() && !State.NewOrders && State.Options.IsEmpty());
    First->SetObjectField(TEXT("target_binding"), Target);
    Second->SetObjectField(TEXT("target_binding"), OtherTarget);
    SetOptions(Pending, {Options[1], Options[2]});
    TestTrue(TEXT("The free decline must be offered"), ReadA() && !State.NewOrders && State.Options.IsEmpty());
    SetOptions(Pending, {Options[0], Options[1]});
    TestTrue(TEXT("A two-card hand requires both offered targets"), ReadA() && !State.NewOrders && State.Options.IsEmpty());
    SetOptions(Pending, Options);
    TestTrue(TEXT("Restoring the offer restores the controls"), ReadA() && State.NewOrders && State.Options.Num() == 3);

    for (const int32 Count : {1, 3})
    {
        if (!BuildHand(*this, Root, TEXT("game-Test"), Count)) { return false; }
        if (!TestTrue(TEXT("Complete offers for other hand sizes stay playable"), ReadA() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == Count + 1 && State.TacticalCards.Num() == Count)) { return false; }
        const auto& Rows = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"))->GetArrayField(TEXT("options"));
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            TestTrue(TEXT("Every issued option remains available"), State.Options[Index].bAvailable &&
                !State.FiniteOptionLabel(Index).IsEmpty() && !State.FiniteOptionLabel(Index).Equals(TEXT("Keep both missions")));
            TestEqualSensitive(TEXT("Hand-specific option ID"), State.Options[Index].Id, Rows[Index]->AsObject()->GetStringField(TEXT("option_id")));
        }
    }
    return true;
}

#endif
