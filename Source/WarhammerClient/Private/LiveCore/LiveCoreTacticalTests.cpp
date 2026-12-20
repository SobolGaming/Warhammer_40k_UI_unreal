#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"

namespace LiveCoreOverwatchTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace LiveCoreTacticalTest
{
namespace Wire = Warhammer::Migration::E01;
using LiveCoreProtocol::ECoreProfile;
constexpr EAutomationTestFlags TacticalFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

// Synthetic Command snapshot shared with the receipt tests. Reuse the board and
// point ledgers, replacing the Movement request with A's first Tactical draw.
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId)
{
    if (!LiveCoreOverwatchTest::Build(Test, Root, GameId)) { return false; }
    const FString Source = TEXT(R"({
        "choices":[
            {"player_id":"player-a","selected":true,"hidden":false,"mode":"tactical","fixed_mission_ids":[]},
            {"player_id":"player-b","selected":true,"hidden":false,"mode":"fixed",
                "fixed_mission_ids":["assassination","bring_it_down"]}],
        "fixed":{"player_id":"player-b","mode":"fixed","hidden":false,"status":"active","battle_round":1,
            "secondary_mission_id":"assassination","selection_payload":null,"source_result_id":null,
            "scored_transaction_id":null,"discarded_result_id":null},
        "pending":{
            "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
            "decision_type":"draw_tactical_secondary_missions","is_parameterized":false,
            "payload":{"battle_round":1,"phase":"command","draw_count":2},
            "options":[{"option_id":"draw","label":"Draw tactical secondary missions",
                "payload":{"battle_round":1,"draw_count":2}}],
            "interaction":{
                "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"confirmation",
                "proposal_kind":null,"submission_kind":"finite","selected_entity_ids":[],"required_inputs":["selected_option"],
                "display_hints":{"confirm_label":"Confirm","decline_label":null},
                "constraints":{"candidate_option_ids":["draw"],"entity_kinds":[],"minimum_selections":1,
                    "maximum_selections":1,"maximum_distance_in":null,"minimum_enemy_distance_in":null,
                    "exact_model_count":null,"must_preserve_coherency":null,"may_enter_engagement_range":null,
                    "placement_kinds":[],"submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null},
                "submission_variants":[{"variant_id":"finite_option","interaction_kind":"confirmation",
                    "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Confirm"}]
            }
        }
    })");
    Wire::FReadError Error;
    TSharedPtr<FJsonObject> Data;
    if (!Test.TestTrue(TEXT("Synthetic Tactical request"), Wire::ParseObject(Source, Data, Error))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    View->SetStringField(TEXT("current_battle_phase"), TEXT("command"));
    View->SetArrayField(TEXT("public_secondary_mission_choices"), Data->GetArrayField(TEXT("choices")));
    const auto First = Data->GetObjectField(TEXT("fixed"));
    const auto Second = MakeShared<FJsonObject>(*First);
    Second->SetStringField(TEXT("secondary_mission_id"), TEXT("bring-it-down"));
    View->SetArrayField(TEXT("public_secondary_mission_card_states"),
        {MakeShared<FJsonValueObject>(First), MakeShared<FJsonValueObject>(Second)});
    const auto Pending = Data->GetObjectField(TEXT("pending"));
    Pending->GetObjectField(TEXT("payload"))->SetStringField(TEXT("game_id"), GameId);
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('a'));
    Pending->SetStringField(TEXT("request_id"), Request);
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    Board->SetStringField(TEXT("request_id"), Request);
    Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    return true;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalDrawTest,
    "Warhammer.LiveCore.Unit.Command.TacticalDraw494", LiveCoreTacticalTest::TacticalFlags)
bool FLiveCoreTacticalDrawTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreTacticalTest;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreTacticalTest::Build(*this, Root, TEXT("game-Test"))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Option = Pending->GetArrayField(TEXT("options"))[0]->AsObject();
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    FLiveCoreState State;
    const auto ReadA = [&]() { return ReadView(Root, State, TEXT("player-a")); };
    if (!TestTrue(TEXT("A has one bound draw, no cards and unchanged points"), ReadA() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.TacticalDraw &&
        State.TacticalDraw->Count == 2 && State.TacticalDraw->Revision == State.ProjectionRevision &&
        State.TacticalDraw->Revision == 83 && State.Options.Num() == 1 && State.Options[0].bAvailable &&
        State.TacticalCards.IsEmpty() && State.PublicPoints && State.PublicPoints->CommandA == 1 &&
        State.PublicPoints->CommandB == 1 && State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0))
    { return false; }
    TestEqualSensitive(TEXT("Game"), State.TacticalDraw->GameId, FString(TEXT("game-Test")));
    TestEqualSensitive(TEXT("Issued request"), State.TacticalDraw->RequestId, Pending->GetStringField(TEXT("request_id")));
    TestEqualSensitive(TEXT("Current request"), State.RequestId, State.TacticalDraw->RequestId);
    TestEqualSensitive(TEXT("Issued option"), State.Options[0].Id, FString(TEXT("draw")));
    TestEqualSensitive(TEXT("Count in action"), State.FiniteOptionLabel(0), FString(TEXT("Draw 2 Tactical missions")));
    TestEqualSensitive(TEXT("Existing summary"), State.MissionSummary, FString(TEXT("tactical")));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears the offer"), !State.TacticalDraw && State.Options.IsEmpty() &&
        State.FiniteOptionLabel(0).IsEmpty() && State.RequestId.IsEmpty());
    if (!TestTrue(TEXT("Fresh projection restores the offer"), ReadA() && State.TacticalDraw)) { return false; }

    // Change just one part of each otherwise valid draw. None may fall back to a generic button.
    auto Block = [&](const TCHAR* Reason, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, TSharedPtr<FJsonValue> Bad)
    {
        const auto Old = Row->TryGetField(Key);
        Row->SetField(Key, Bad);
        TestTrue(Reason, ReadA() && !State.TacticalDraw && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty());
        if (Old) { Row->SetField(Key, Old); } else { Row->RemoveField(Key); }
    };
    Block(TEXT("Other envelope game"), Root, TEXT("game_id"), MakeShared<FJsonValueString>(TEXT("game-Other")));
    Block(TEXT("Other request game"), Payload, TEXT("game_id"), MakeShared<FJsonValueString>(TEXT("game-test")));
    Block(TEXT("Proposal alongside draw"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Block(TEXT("Wrong phase"), View, TEXT("current_battle_phase"), MakeShared<FJsonValueString>(TEXT("movement")));
    Block(TEXT("Wrong round"), Payload, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Fractional draw"), Payload, TEXT("draw_count"), MakeShared<FJsonValueNumber>(2.5));
    Block(TEXT("Missing draw payload"), Pending, TEXT("payload"), MakeShared<FJsonValueNull>());
    Block(TEXT("Wrong option ID"), Option, TEXT("option_id"), MakeShared<FJsonValueString>(TEXT("Draw")));
    const auto Extra = MakeShared<FJsonObject>(*Option);
    Extra->SetStringField(TEXT("option_id"), TEXT("extra"));
    auto Options = Pending->GetArrayField(TEXT("options"));
    Options.Add(MakeShared<FJsonValueObject>(Extra));
    Block(TEXT("Extra draw choice"), Pending, TEXT("options"), MakeShared<FJsonValueArray>(Options));
    const auto Choice = Option->GetObjectField(TEXT("payload"));
    Block(TEXT("Different count"), Choice, TEXT("draw_count"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Numeric string"), Choice, TEXT("draw_count"), MakeShared<FJsonValueString>(TEXT("2")));
    Block(TEXT("Different option round"), Choice, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Extra input"), Choice, TEXT("secondary_mission_id"), MakeShared<FJsonValueString>(TEXT("beacon")));
    Block(TEXT("Wrong interaction"), UI, TEXT("interaction_kind"), MakeShared<FJsonValueString>(TEXT("finite_option_list")));
    Block(TEXT("Unexpected proposal"), UI, TEXT("proposal_kind"), MakeShared<FJsonValueString>(TEXT("placement")));
    Block(TEXT("No candidate"), Limits, TEXT("candidate_option_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Block(TEXT("Multiple selections"), Limits, TEXT("maximum_selections"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Wrong variant"), Variant, TEXT("variant_id"), MakeShared<FJsonValueString>(TEXT("other")));
    Block(TEXT("Missing variant inputs"), Variant, TEXT("required_inputs"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("Restored request still works"), ReadA() && State.TacticalDraw && State.Options.Num() == 1);

    FLiveCoreState Legacy;
    TestTrue(TEXT("49.3 keeps the ordinary finite option"), ReadView(Root, Legacy, TEXT("player-a"), ECoreProfile::Core493) &&
        !Legacy.TacticalDraw && Legacy.TacticalCards.IsEmpty() && Legacy.Options.Num() == 1 &&
        Legacy.FiniteOptionLabel(0).Equals(TEXT("Draw tactical secondary missions"), ESearchCase::CaseSensitive));

    FLiveCoreState Waiting;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits without draw controls"), ReadView(Root, Waiting, TEXT("player-b")) &&
        Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !Waiting.TacticalDraw &&
        Waiting.TacticalCards.IsEmpty() && Waiting.Options.IsEmpty());
    TestEqualSensitive(TEXT("B keeps Fixed summary"), Waiting.MissionSummary, FString(TEXT("fixed: assassination, bring_it_down")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalCardsTest,
    "Warhammer.LiveCore.Unit.Command.TacticalCards494", LiveCoreTacticalTest::TacticalFlags)
bool FLiveCoreTacticalCardsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreTacticalTest;
    TSharedPtr<FJsonObject> Root, Data;
    if (!LiveCoreTacticalTest::Build(*this, Root, TEXT("game-Test"))) { return false; }
    FLiveCoreState State;
    const auto ReadA = [&]() { return ReadView(Root, State, TEXT("player-a")); };
    if (!TestTrue(TEXT("No titles before the draw"), ReadA() && State.TacticalDraw && State.TacticalCards.IsEmpty()))
    { return false; }
    // One possible follow-up is a secret keep/shuffle choice. Core issues it separately.
    const FString Source = TEXT(R"({
        "context":{"game_id":"game-Test","player_id":"player-a","active_player_id":"player-a",
            "battle_round":1,"phase":"command","secondary_mission_id":"behind-enemy-lines","secret":true,
            "legal_option_ids":["keep:behind-enemy-lines","shuffle:behind-enemy-lines"]},
        "selection":{"tempting_objective_id":null,"beacon_unit_instance_id":"private-unit",
            "guarded_objective_unit_ids":[],"resolved_guard_objective_ids":[],"when_drawn_resolved":false,
            "guard_selection_battle_round":null,"resolved_objective_control_record_ids":[]},
        "hidden":{"schema_version":"decision-request-view-v6-viewer-identities","request_id":"hidden-request",
            "decision_type":"hidden_decision","actor_id":null,"payload":{"secret":true,"hidden":true},
            "options":[],"is_parameterized":false,"interaction":null}
    })");
    Wire::FReadError Error;
    if (!TestTrue(TEXT("Synthetic follow-up"), Wire::ParseObject(Source, Data, Error))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Context = Data->GetObjectField(TEXT("context"));
    const auto& Ids = Context->GetArrayField(TEXT("legal_option_ids"));
    const auto Option = [&](int32 Index, const TCHAR* Action, const TCHAR* Label)
    {
        const auto Payload = MakeShared<FJsonObject>(*Context);
        Payload->SetStringField(TEXT("action"), Action);
        const auto Row = MakeShared<FJsonObject>();
        Row->SetField(TEXT("option_id"), Ids[Index]);
        Row->SetStringField(TEXT("label"), Label);
        Row->SetObjectField(TEXT("payload"), Payload);
        return MakeShared<FJsonValueObject>(Row);
    };
    const FString Next = TEXT("view-request-") + FString::ChrN(64, TEXT('b'));
    Root->SetNumberField(TEXT("session_revision"), 86);
    Board->SetStringField(TEXT("request_id"), Next);
    Pending->SetStringField(TEXT("request_id"), Next);
    Pending->SetStringField(TEXT("decision_type"), TEXT("resolve_tactical_secondary_when_drawn"));
    Pending->SetObjectField(TEXT("payload"), Context);
    Pending->SetArrayField(TEXT("options"), {Option(0, TEXT("keep"), TEXT("Keep behind-enemy-lines")),
        Option(1, TEXT("shuffle"), TEXT("Shuffle behind-enemy-lines"))});
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    UI->SetStringField(TEXT("interaction_kind"), TEXT("finite_option_list"));
    UI->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"), Ids);
    UI->GetObjectField(TEXT("display_hints"))->SetStringField(TEXT("confirm_label"), TEXT("Confirm Option"));
    Variant->SetStringField(TEXT("interaction_kind"), TEXT("finite_option_list"));
    Variant->SetStringField(TEXT("display_label"), TEXT("Confirm Option"));

    auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
    const auto First = MakeShared<FJsonObject>(*Cards[0]->AsObject());
    First->SetStringField(TEXT("player_id"), TEXT("player-a"));
    First->SetStringField(TEXT("mode"), TEXT("tactical"));
    First->SetStringField(TEXT("source_result_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('c')));
    First->SetStringField(TEXT("secondary_mission_id"), TEXT("behind-enemy-lines"));
    const auto Second = MakeShared<FJsonObject>(*First);
    Second->SetStringField(TEXT("secondary_mission_id"), TEXT("beacon"));
    Cards.Add(MakeShared<FJsonValueObject>(First));
    Cards.Add(MakeShared<FJsonValueObject>(Second));
    View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
    const auto BothTitles = [&]()
    {
        return State.TacticalCards.Num() == 2 && State.TacticalCards.ContainsByPredicate([](const FString& Title)
            { return Title.Equals(TEXT("Behind Enemy Lines"), ESearchCase::CaseSensitive); }) &&
            State.TacticalCards.ContainsByPredicate([](const FString& Title)
            { return Title.Equals(TEXT("Beacon"), ESearchCase::CaseSensitive); });
    };
    if (!TestTrue(TEXT("Two active titles replace the draw and leave the new finite decision intact"),
        ReadA() && !State.TacticalDraw && BothTitles() && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable))
    { return false; }
    TestEqualSensitive(TEXT("Next request"), State.RequestId, Next);
    TestEqualSensitive(TEXT("First ordinary option"), State.Options[0].Id, Ids[0]->AsString());
    TestEqualSensitive(TEXT("Second ordinary option"), State.FiniteOptionLabel(1), FString(TEXT("Shuffle behind-enemy-lines")));
    FLiveCoreState Legacy;
    TestTrue(TEXT("49.3 retains the original follow-up without the new title list"),
        ReadView(Root, Legacy, TEXT("player-a"), ECoreProfile::Core493) && !Legacy.TacticalDraw &&
        Legacy.TacticalCards.IsEmpty() && Legacy.Options.Num() == 2 && Legacy.MissionSummary.Equals(TEXT("tactical")));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation also clears titles"), State.TacticalCards.IsEmpty() && State.Options.IsEmpty());

    FLiveCoreState Other;
    Root->SetNumberField(TEXT("session_revision"), 77);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    Board->SetField(TEXT("request_id"), MakeShared<FJsonValueNull>());
    View->SetObjectField(TEXT("pending_decision"), Data->GetObjectField(TEXT("hidden")));
    TestTrue(TEXT("B's own list omits A's public cards and secret follow-up"), ReadView(Root, Other, TEXT("player-b")) &&
        Other.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden && Other.RequestId.IsEmpty() &&
        Other.Options.IsEmpty() && Other.TacticalCards.IsEmpty() && !Other.TacticalDraw);
    TestEqualSensitive(TEXT("B's Fixed summary stays separate"), Other.MissionSummary, FString(TEXT("fixed: assassination, bring_it_down")));

    // Isolate later card state from the follow-up. Only active titles may survive each replacement snapshot.
    Root->SetNumberField(TEXT("session_revision"), 92);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    View->SetField(TEXT("pending_decision"), MakeShared<FJsonValueNull>());
    Second->SetObjectField(TEXT("selection_payload"), Data->GetObjectField(TEXT("selection")));
    TestTrue(TEXT("Selection details cannot enter titles or summary"), ReadA() && BothTitles() &&
        State.MissionSummary.Equals(TEXT("tactical"), ESearchCase::CaseSensitive) && State.Options.IsEmpty());
    First->SetStringField(TEXT("status"), TEXT("discarded"));
    First->SetStringField(TEXT("discarded_result_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('d')));
    TestTrue(TEXT("Discarded card disappears"), ReadA() && State.TacticalCards.Num() == 1 &&
        State.TacticalCards[0].Equals(TEXT("Beacon"), ESearchCase::CaseSensitive));
    Second->SetBoolField(TEXT("hidden"), true);
    TestTrue(TEXT("Hidden card cannot retain a title even with an ID present"), ReadA() && State.TacticalCards.IsEmpty());
    Second->SetBoolField(TEXT("hidden"), false);
    Second->SetStringField(TEXT("status"), TEXT("scored"));
    Second->SetStringField(TEXT("scored_transaction_id"), TEXT("score-1"));
    TestTrue(TEXT("Scored cards do not reappear"), ReadA() && State.TacticalCards.IsEmpty());
    return true;
}

#endif
