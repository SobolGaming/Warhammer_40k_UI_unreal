#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"

namespace LiveCoreOrdersTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace LiveCoreMissionReplaceTest
{
using LiveCoreProtocol::ECoreProfile;
constexpr EAutomationTestFlags ReplaceFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
constexpr TCHAR Keep[] = TEXT("decline_tactical_secondary_replacement");
constexpr TCHAR July[] = TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07");
constexpr TCHAR December[] = TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12");

static void SetOptions(const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options)
{
    TArray<TSharedPtr<FJsonValue>> Ids;
    for (const auto& Row : Options) { Ids.Add(Row->AsObject()->TryGetField(TEXT("option_id"))); }
    Pending->SetArrayField(TEXT("options"), Options);
    const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
}

static TSharedPtr<FJsonObject> Turn(const FString& GameId)
{
    const auto Context = MakeShared<FJsonObject>();
    Context->SetStringField(TEXT("game_id"), GameId);
    Context->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Context->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    Context->SetNumberField(TEXT("battle_round"), 1);
    Context->SetStringField(TEXT("phase"), TEXT("command"));
    return Context;
}

// Synthetic replacement following New Orders. The hand, board and public balances stay unchanged.
static void ReplaceRequest(const TSharedPtr<FJsonObject>& Root, const FString& GameId, bool bDecember = false)
{
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Setup = View->GetObjectField(TEXT("mission_setup"));
    const FString Source = bDecember ? December : July;
    Setup->SetStringField(TEXT("mission_pack_id"), bDecember ? TEXT("11e-warhammer-event-companion-2026-12") :
        TEXT("11e-warhammer-event-companion-2026-07"));
    Setup->SetStringField(TEXT("source_id"), Source);
    Setup->SetStringField(TEXT("source_version"), bDecember ? TEXT("1.4") : TEXT("1.1"));
    Root->SetNumberField(TEXT("session_revision"), 90);
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('a'));
    View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->SetStringField(TEXT("request_id"), Request);
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    Pending->SetStringField(TEXT("request_id"), Request);
    Pending->SetStringField(TEXT("decision_type"), TEXT("replace_tactical_secondary_mission"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    UI->SetStringField(TEXT("interaction_kind"), TEXT("confirmation"));
    UI->GetObjectField(TEXT("display_hints"))->SetStringField(TEXT("confirm_label"), TEXT("Confirm"));
    UI->GetObjectField(TEXT("display_hints"))->SetField(TEXT("decline_label"), MakeShared<FJsonValueNull>());
    Variant->SetStringField(TEXT("interaction_kind"), TEXT("confirmation"));
    Variant->SetStringField(TEXT("display_label"), TEXT("Confirm"));

    const auto Common = Turn(GameId);
    Common->SetStringField(TEXT("timing"), TEXT("end_of_command_phase"));
    Common->SetStringField(TEXT("replacement_source_id"), Source + TEXT(":secondary:tactical-procedure"));
    Common->SetNumberField(TEXT("replacement_cost_cp"), 1);
    Common->SetNumberField(TEXT("replacement_discard_count"), 1);
    Common->SetNumberField(TEXT("replacement_draw_count"), 1);
    const auto Payload = MakeShared<FJsonObject>(*Common);
    Payload->SetBoolField(TEXT("replacement_used"), false);
    Payload->SetArrayField(TEXT("legal_secondary_mission_ids"),
        {MakeShared<FJsonValueString>(TEXT("beacon")), MakeShared<FJsonValueString>(TEXT("behind-enemy-lines"))});
    Pending->SetObjectField(TEXT("payload"), Payload);
    const auto Option = [&](const FString& Card)
    {
        const auto Choice = MakeShared<FJsonObject>(*Common);
        if (!Card.IsEmpty()) { Choice->SetStringField(TEXT("secondary_mission_id"), Card); }
        const auto Row = MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("option_id"), Card.IsEmpty() ? FString(Keep) : TEXT("replace:") + Card);
        Row->SetStringField(TEXT("label"), Card.IsEmpty() ? FString(TEXT("Decline tactical secondary replacement")) :
            TEXT("Replace ") + Card);
        Row->SetObjectField(TEXT("payload"), Choice);
        return MakeShared<FJsonValueObject>(Row);
    };
    SetOptions(Pending, {Option(TEXT("")), Option(TEXT("behind-enemy-lines")), Option(TEXT("beacon"))});
}

bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId)
{
    if (!LiveCoreOrdersTest::Build(Test, Root, GameId)) { return false; }
    ReplaceRequest(Root, GameId);
    return true;
}

TSharedPtr<FJsonObject> BeaconSelection()
{
    auto Selection = MakeShared<FJsonObject>();
    Selection->SetField(TEXT("tempting_objective_id"), MakeShared<FJsonValueNull>());
    Selection->SetStringField(TEXT("beacon_unit_instance_id"), TEXT("private-unit"));
    Selection->SetArrayField(TEXT("guarded_objective_unit_ids"), {});
    Selection->SetArrayField(TEXT("resolved_guard_objective_ids"), {});
    Selection->SetBoolField(TEXT("when_drawn_resolved"), false);
    Selection->SetField(TEXT("guard_selection_battle_round"), MakeShared<FJsonValueNull>());
    Selection->SetArrayField(TEXT("resolved_objective_control_record_ids"), {});
    return Selection;
}

static bool ReadView(const TSharedPtr<FJsonObject>& Root, FLiveCoreState& State, const FString& Viewer = TEXT("player-a"),
    ECoreProfile Profile = ECoreProfile::Core494)
{
    FString Text, Error;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    return FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)) &&
        LiveCoreProtocol::ReadProjection(Text, State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMissionReplaceTest,
    "Warhammer.LiveCore.Unit.Command.MissionReplace494", LiveCoreMissionReplaceTest::ReplaceFlags)
bool FLiveCoreMissionReplaceTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreMissionReplaceTest;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!LiveCoreOrdersTest::Build(*this, Root, TEXT("game-Test")) ||
        !TestTrue(TEXT("Start with the separate stratagem"), ReadView(Root, State) && State.NewOrders &&
            !State.MissionReplacement && State.ProjectionRevision == 83)) { return false; }
    const FString OldRequest = State.RequestId;
    const auto Hand = State.TacticalCards;
    ReplaceRequest(Root, TEXT("game-Test"));
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Rows = Pending->GetArrayField(TEXT("options"));
    const auto CheckOffer = [&](bool bReversed)
    {
        if (!TestTrue(TEXT("The new request replaces New Orders without spending CP or changing cards"),
            ReadView(Root, State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            !State.NewOrders && !State.TacticalDraw && State.MissionReplacement && State.TacticalCards == Hand &&
            State.Options.Num() == 3 && State.MissionReplacement->OptionIds.Num() == 3 && State.MissionReplacement->Titles.Num() == 3 &&
            State.ProjectionRevision == 90 && State.MissionReplacement->Revision == State.ProjectionRevision &&
            !State.RequestId.Equals(OldRequest, ESearchCase::CaseSensitive) && State.PublicPoints &&
            State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 1)) { return false; }
        const auto& Offer = State.MissionReplacement.GetValue();
        TestEqualSensitive(TEXT("Current game"), Offer.GameId, FString(TEXT("game-Test")));
        TestEqualSensitive(TEXT("Current viewer"), Offer.Viewer, FString(TEXT("player-a")));
        TestEqualSensitive(TEXT("Issued request"), Offer.RequestId, Pending->GetStringField(TEXT("request_id")));
        TestEqualSensitive(TEXT("Current request"), State.RequestId, Offer.RequestId);
        const TCHAR* Ids[] = {Keep, TEXT("replace:behind-enemy-lines"), TEXT("replace:beacon")};
        const TCHAR* Titles[] = {TEXT(""), TEXT("Behind Enemy Lines"), TEXT("Beacon")};
        const TCHAR* Labels[] = {TEXT("Keep both missions"), TEXT("Replace Behind Enemy Lines (1 CP)"), TEXT("Replace Beacon (1 CP)")};
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const int32 Original = bReversed ? 2 - Index : Index;
            TestTrue(TEXT("Current option is available"), State.Options[Index].bAvailable);
            TestEqualSensitive(TEXT("Issued replacement ID"), State.Options[Index].Id, FString(Ids[Original]));
            TestEqualSensitive(TEXT("Bound option"), Offer.OptionIds[Index], State.Options[Index].Id);
            TestEqualSensitive(TEXT("Bound mission"), Offer.Titles[Index], FString(Titles[Original]));
            TestEqualSensitive(TEXT("Action and price"), State.FiniteOptionLabel(Index), FString(Labels[Original]));
        }
        return true;
    };
    if (!CheckOffer(false)) { return false; }
    FLiveCoreState Legacy;
    if (!TestTrue(TEXT("49.3 retains the ordinary replacement options"),
        ReadView(Root, Legacy, TEXT("player-a"), ECoreProfile::Core493) && !Legacy.MissionReplacement &&
        !Legacy.NewOrders && Legacy.TacticalCards.IsEmpty() && Legacy.Options.Num() == 3)) { return false; }
    for (int32 Index = 0; Index < 3; ++Index)
    {
        TestEqualSensitive(TEXT("49.3 ID"), Legacy.Options[Index].Id, Rows[Index]->AsObject()->GetStringField(TEXT("option_id")));
        TestEqualSensitive(TEXT("49.3 label"), Legacy.FiniteOptionLabel(Index), Rows[Index]->AsObject()->GetStringField(TEXT("label")));
    }
    SetOptions(Pending, {Rows[2], Rows[1], Rows[0]}); // Core's sorted targets, then the decline.
    if (!CheckOffer(true)) { return false; }
    State.Options.Swap(0, 1);
    TestTrue(TEXT("No stale target labels"), State.FiniteOptionLabel(0).IsEmpty() && State.FiniteOptionLabel(1).IsEmpty());
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("No stale hand or replacement"), !State.MissionReplacement && State.TacticalCards.IsEmpty() &&
        State.Options.IsEmpty() && State.RequestId.IsEmpty());
    if (!CheckOffer(true)) { return false; }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    FLiveCoreState Waiting;
    TestTrue(TEXT("B waits without A's cards or controls"), ReadView(Root, Waiting, TEXT("player-b")) &&
        Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !Waiting.MissionReplacement &&
        Waiting.TacticalCards.IsEmpty() && Waiting.Options.IsEmpty());
    TestEqualSensitive(TEXT("B keeps Fixed missions"), Waiting.MissionSummary, FString(TEXT("fixed: assassination, bring_it_down")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalPrivacyTest,
    "Warhammer.LiveCore.Unit.Command.TacticalPrivacy494", LiveCoreMissionReplaceTest::ReplaceFlags)
bool FLiveCoreTacticalPrivacyTest::RunTest(const FString&)
{
    using namespace LiveCoreMissionReplaceTest;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!LiveCoreOrdersTest::Build(*this, Root, TEXT("game-Test"))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
    const auto Public = BeaconSelection();
    Public->SetField(TEXT("beacon_unit_instance_id"), MakeShared<FJsonValueNull>());
    Public->SetBoolField(TEXT("when_drawn_resolved"), true);
    Cards[2]->AsObject()->SetObjectField(TEXT("selection_payload"), Public);
    const auto Beacon = Cards[3]->AsObject();
    Beacon->SetObjectField(TEXT("selection_payload"), BeaconSelection());
    const auto Rows = Pending->GetArrayField(TEXT("options"));
    SetOptions(Pending, {Rows[2], Rows[0], Rows[1]});
    TestTrue(TEXT("Reordered New Orders blocks Beacon only"), ReadView(Root, State) && State.NewOrders &&
        State.Options.Num() == 3 && !State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.Options[2].bAvailable && State.FiniteOptionLabel(0).Equals(TEXT("Replace Beacon (1 CP)"), ESearchCase::CaseSensitive));
    FLiveCoreState Legacy;
    TestTrue(TEXT("49.3 generic New Orders uses the same target guard"), ReadView(Root, Legacy, TEXT("player-a"), ECoreProfile::Core493) &&
        !Legacy.NewOrders && Legacy.TacticalCards.IsEmpty() && Legacy.Options.Num() == 3 &&
        !Legacy.Options[0].bAvailable && Legacy.Options[1].bAvailable && Legacy.Options[2].bAvailable);
    ReplaceRequest(Root, TEXT("game-Test"));
    const auto Check = [&](bool bBeacon)
    {
        return ReadView(Root, State) && State.MissionReplacement && State.Options.Num() == 3 &&
            State.Options[0].bAvailable && State.Options[1].bAvailable && State.Options[2].bAvailable == bBeacon;
    };
    TestTrue(TEXT("Replacement checks the same card in its new position"), Check(false));
    TestTrue(TEXT("49.3 generic replacement preserves the free and public choices"),
        ReadView(Root, Legacy, TEXT("player-a"), ECoreProfile::Core493) && !Legacy.MissionReplacement &&
        Legacy.TacticalCards.IsEmpty() && Legacy.Options.Num() == 3 &&
        Legacy.Options[0].bAvailable && Legacy.Options[1].bAvailable && !Legacy.Options[2].bAvailable);
    Beacon->RemoveField(TEXT("selection_payload"));
    TestTrue(TEXT("The missing selection blocks only that target"), Check(false));
    Beacon->SetField(TEXT("selection_payload"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("A fresh public card clears the old restriction"), Check(true));
    const auto NewRows = Pending->GetArrayField(TEXT("options"));
    Beacon->SetObjectField(TEXT("selection_payload"), BeaconSelection());
    View->SetArrayField(TEXT("public_secondary_mission_card_states"), {Cards[0], Cards[1], Cards[3]});
    Pending->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("legal_secondary_mission_ids"),
        {MakeShared<FJsonValueString>(TEXT("beacon"))});
    SetOptions(Pending, {NewRows[2], NewRows[0]});
    TestTrue(TEXT("An owner can keep a single protected mission"), ReadView(Root, State) && State.MissionReplacement &&
        State.Options.Num() == 2 && !State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.FiniteOptionLabel(1).Equals(TEXT("Keep mission"), ESearchCase::CaseSensitive));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMissionReplaceValidationTest,
    "Warhammer.LiveCore.Unit.Command.MissionReplaceValidation494", LiveCoreMissionReplaceTest::ReplaceFlags)
bool FLiveCoreMissionReplaceValidationTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreMissionReplaceTest;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!LiveCoreMissionReplaceTest::Build(*this, Root, TEXT("game-Test")) ||
        !TestTrue(TEXT("Valid July replacement"), ReadView(Root, State) && State.MissionReplacement)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Setup = View->GetObjectField(TEXT("mission_setup"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Rows = Pending->GetArrayField(TEXT("options"));
    const auto Decline = Rows[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Paid = Rows[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
    const auto Blocked = [&]() { return ReadView(Root, State) && !State.MissionReplacement && !State.NewOrders &&
        State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty(); };
    const auto Block = [&](const TCHAR* Why, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, TSharedPtr<FJsonValue> Bad)
    {
        const auto Old = Row->TryGetField(Key);
        Row->SetField(Key, Bad);
        TestTrue(Why, Blocked());
        if (Old) { Row->SetField(Key, Old); } else { Row->RemoveField(Key); }
    };
    Block(TEXT("Other envelope game"), Root, TEXT("game_id"), MakeShared<FJsonValueString>(TEXT("game-test")));
    Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Block(TEXT("Not Command"), View, TEXT("current_battle_phase"), MakeShared<FJsonValueString>(TEXT("movement")));
    Block(TEXT("Wrong round"), View, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("No setup"), View, TEXT("mission_setup"), MakeShared<FJsonValueNull>());
    Block(TEXT("Mixed pack and procedure"), Setup, TEXT("source_id"), MakeShared<FJsonValueString>(December));
    Block(TEXT("Wrong pack"), Setup, TEXT("mission_pack_id"), MakeShared<FJsonValueString>(TEXT("11e-warhammer-event-companion-2026-12")));
    Block(TEXT("Wrong timing"), Payload, TEXT("timing"), MakeShared<FJsonValueString>(TEXT("start_phase")));
    Block(TEXT("Already used"), Payload, TEXT("replacement_used"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Wrong price"), Payload, TEXT("replacement_cost_cp"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Wrong discard count"), Payload, TEXT("replacement_discard_count"), MakeShared<FJsonValueNumber>(0));
    Block(TEXT("Wrong draw count"), Payload, TEXT("replacement_draw_count"), MakeShared<FJsonValueString>(TEXT("1")));
    Block(TEXT("Decline names a card"), Decline, TEXT("secondary_mission_id"), MakeShared<FJsonValueString>(TEXT("beacon")));
    Block(TEXT("Offer from another game"), Paid, TEXT("game_id"), MakeShared<FJsonValueString>(TEXT("game-test")));
    Block(TEXT("Paid option uses another procedure"), Paid, TEXT("replacement_source_id"), MakeShared<FJsonValueString>(TEXT("other")));
    Block(TEXT("Target differs from ID"), Paid, TEXT("secondary_mission_id"), MakeShared<FJsonValueString>(TEXT("beacon")));
    Block(TEXT("Hidden target"), Cards[2]->AsObject(), TEXT("hidden"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Changed hand"), Cards[2]->AsObject(), TEXT("secondary_mission_id"), MakeShared<FJsonValueString>(TEXT("cleanse")));
    Block(TEXT("New Orders interaction"), UI, TEXT("interaction_kind"), MakeShared<FJsonValueString>(TEXT("opportunity_window")));
    auto Legal = Payload->GetArrayField(TEXT("legal_secondary_mission_ids"));
    Legal[0] = Legal[1];
    Block(TEXT("Duplicate legal target"), Payload, TEXT("legal_secondary_mission_ids"), MakeShared<FJsonValueArray>(Legal));
    SetOptions(Pending, {Rows[0], Rows[1]});
    TestTrue(TEXT("Missing paid target"), Blocked());
    SetOptions(Pending, {Rows[1], Rows[2]});
    TestTrue(TEXT("Missing free decline"), Blocked());
    Rows[0]->AsObject()->SetStringField(TEXT("option_id"), TEXT("decline_stratagem_window"));
    SetOptions(Pending, Rows);
    TestTrue(TEXT("The preceding stratagem decline cannot answer replacement"), Blocked());
    ReplaceRequest(Root, TEXT("game-Test"), true);
    TestTrue(TEXT("Consistent December replacement"), ReadView(Root, State) && State.MissionReplacement && State.Options.Num() == 3);

    // Tactical discard also has a legal mission list and a confirmation descriptor.
    // It must retain its own finite actions when the replacement window disappears.
    View->SetArrayField(TEXT("public_secondary_mission_card_states"), {Cards[0], Cards[1], Cards[3]});
    const TArray<TSharedPtr<FJsonValue>> Single{MakeShared<FJsonValueString>(TEXT("beacon"))};
    const auto Choice = Turn(TEXT("game-Test"));
    Choice->SetStringField(TEXT("discard_cp_reward_window_id"), TEXT("view-window-") + FString::ChrN(64, TEXT('f')));
    const auto Discard = MakeShared<FJsonObject>(*Choice);
    Discard->SetArrayField(TEXT("legal_secondary_mission_ids"), Single);
    Discard->SetArrayField(TEXT("legal_secondary_mission_id_sets"), {MakeShared<FJsonValueArray>(Single)});
    Discard->SetBoolField(TEXT("discard_cp_reward_window_used"), false);
    Choice->SetArrayField(TEXT("secondary_mission_ids"), Single);
    const auto Row = MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("option_id"), TEXT("discard:beacon"));
    Row->SetStringField(TEXT("label"), TEXT("Discard beacon"));
    Row->SetObjectField(TEXT("payload"), Choice);
    const FString Next = TEXT("view-request-") + FString::ChrN(64, TEXT('d'));
    Root->SetNumberField(TEXT("session_revision"), 97);
    View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->SetStringField(TEXT("request_id"), Next);
    Pending->SetStringField(TEXT("request_id"), Next);
    Pending->SetStringField(TEXT("decision_type"), TEXT("discard_tactical_secondary_mission"));
    Pending->SetObjectField(TEXT("payload"), Discard);
    SetOptions(Pending, {MakeShared<FJsonValueObject>(Row)});
    TestTrue(TEXT("Ordinary discard stays playable"), ReadView(Root, State) && !State.MissionReplacement &&
        !State.NewOrders && State.Options.Num() == 1 && State.Options[0].bAvailable &&
        State.Options[0].Id.Equals(TEXT("discard:beacon"), ESearchCase::CaseSensitive) &&
        State.FiniteOptionLabel(0).Equals(TEXT("Discard beacon"), ESearchCase::CaseSensitive));
    const auto Guard = BeaconSelection();
    Guard->SetField(TEXT("beacon_unit_instance_id"), MakeShared<FJsonValueNull>());
    Guard->SetNumberField(TEXT("guard_selection_battle_round"), 1);
    Guard->SetArrayField(TEXT("resolved_guard_objective_ids"), {MakeShared<FJsonValueString>(TEXT("private-skip"))});
    const auto Public = BeaconSelection();
    Public->SetField(TEXT("beacon_unit_instance_id"), MakeShared<FJsonValueNull>());
    Public->SetStringField(TEXT("tempting_objective_id"), TEXT("public-target"));
    Cards[2]->AsObject()->SetStringField(TEXT("secondary_mission_id"), TEXT("a-tempting-target"));
    Cards[2]->AsObject()->SetObjectField(TEXT("selection_payload"), Public);
    Cards[3]->AsObject()->SetStringField(TEXT("secondary_mission_id"), TEXT("burden-of-trust"));
    Cards[3]->AsObject()->SetObjectField(TEXT("selection_payload"), Guard);
    View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
    const auto A = MakeShared<FJsonValueString>(TEXT("a-tempting-target"));
    const auto B = MakeShared<FJsonValueString>(TEXT("burden-of-trust"));
    TArray<TSharedPtr<FJsonValue>> Sets, Offers;
    const auto Add = [&](const TCHAR* Id, const TArray<TSharedPtr<FJsonValue>>& Targets)
    {
        auto Option = MakeShared<FJsonObject>(*Row);
        auto Data = MakeShared<FJsonObject>(*Choice);
        Data->SetArrayField(TEXT("secondary_mission_ids"), Targets);
        Option->SetObjectField(TEXT("payload"), Data);
        Option->SetStringField(TEXT("option_id"), Id);
        Option->SetStringField(TEXT("label"), Id);
        Offers.Add(MakeShared<FJsonValueObject>(Option));
        Sets.Add(MakeShared<FJsonValueArray>(Targets));
    };
    Add(TEXT("discard:a-tempting-target"), {A});
    Add(TEXT("discard:burden-of-trust"), {B});
    Add(TEXT("discard:a-tempting-target+burden-of-trust"), {A, B});
    Discard->SetArrayField(TEXT("legal_secondary_mission_ids"), {A, B});
    Discard->SetArrayField(TEXT("legal_secondary_mission_id_sets"), Sets);
    SetOptions(Pending, Offers);
    TestTrue(TEXT("A guard skip protects every set containing it, public choices remain available"),
        ReadView(Root, State) && State.Options.Num() == 3 &&
        State.Options[0].bAvailable && !State.Options[1].bAvailable && !State.Options[2].bAvailable);
    TestTrue(TEXT("49.3 generic discard also guards mixed sets"),
        ReadView(Root, State, TEXT("player-a"), ECoreProfile::Core493) && State.Options.Num() == 3 &&
        State.Options[0].bAvailable && !State.Options[1].bAvailable && !State.Options[2].bAvailable);
    Cards[3]->AsObject()->SetField(TEXT("selection_payload"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("A wholly public set remains available"),
        ReadView(Root, State) && State.Options.Num() == 3 && State.Options[2].bAvailable);
    Offers[2]->AsObject()->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("secondary_mission_ids"), {A});
    TestTrue(TEXT("A different target set cannot authorize the issued ID"),
        ReadView(Root, State) && State.Options.Num() == 3 && !State.Options[2].bAvailable);
    return true;
}

#endif
