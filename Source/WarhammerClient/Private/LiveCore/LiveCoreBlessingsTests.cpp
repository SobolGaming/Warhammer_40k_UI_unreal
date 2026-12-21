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

namespace LiveCoreChargePairTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
}

namespace LiveCoreBlessingsTest
{
namespace Wire = Warhammer::Migration::E01;
using LiveCoreProtocol::ECoreProfile;
constexpr EAutomationTestFlags BlessingsFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

// Synthetic subset on the existing Command board. The last die is supplied by an Idol.
struct FOffer
{
    FLiveCoreState State;
    TSharedPtr<FJsonObject> Root, View, Request, Data, Roll, Pair;
    bool Build(FAutomationTestBase& Test)
    {
        if (!LiveCoreTacticalTest::Build(Test, Root, TEXT("game-Test"))) { return false; }
        const FString Source = TEXT(R"({
            "payload":{"game_id":"game-Test","battle_round":2,"phase":"command","faction_id":"world-eaters",
                "source_rule_id":"phase17f:phase17e:world-eaters:army-rule",
                "hook_id":"warhammer_40000_11th:world_eaters:army_rule:blessings_of_khorne",
                "effect_kind":"world_eaters_blessings_of_khorne","base_dice_count":8,"bloodshed_points_spent":0,
                "target_unit_instance_ids":["army-alpha:deep-strike-unit","army-alpha:scout-redeploy-unit"],
                "idol_source_model_ids":["army-alpha:scout-redeploy-unit:core-intercessor-like:001"],
                "rules_update_sources":["warhammer_40000_11th:world_eaters:faction_pack:rules_updates:unbridled_bloodlust"],
                "dice_values":[1,1,2,3,4,5,6,2,6],
                "roll_state":{"current_values":[1,1,2,3,4,5,6,2,6],"current_total":30,"rerolls":[],"result_override":null,
                    "original_result":{"source":"rng","values":[1,1,2,3,4,5,6,2,6],"total":30,
                        "spec":{"actor_id":"player-a","roll_type":"world_eaters_blessings_of_khorne",
                            "reason":"Blessings of Khorne roll","reroll_forbidden_rule_ids":[],
                            "expression":{"quantity":9,"sides":6,"modifier":0}}}}},
            "options":[
                {"option_id":"world_eaters:blessings:none","label":"No Blessing",
                    "payload":{"selected_blessing_ids":[],"selected_blessing_labels":[],"consumed_dice_by_blessing_id":{}}},
                {"option_id":"world_eaters:blessings:unbridled_bloodlust","label":"Unbridled Bloodlust",
                    "payload":{"selected_blessing_ids":["unbridled_bloodlust"],"selected_blessing_labels":["Unbridled Bloodlust"],
                        "consumed_dice_by_blessing_id":{"unbridled_bloodlust":[0,1]}}},
                {"option_id":"world_eaters:blessings:unbridled_bloodlust+decapitating_strikes",
                    "label":"Unbridled Bloodlust, Decapitating Strikes",
                    "payload":{"selected_blessing_ids":["unbridled_bloodlust","decapitating_strikes"],
                        "selected_blessing_labels":["Unbridled Bloodlust","Decapitating Strikes"],
                        "consumed_dice_by_blessing_id":{"decapitating_strikes":[6,8],"unbridled_bloodlust":[0,1]}}}]
        })");
        TSharedPtr<FJsonObject> Fixture;
        Wire::FReadError Error;
        if (!Test.TestTrue(TEXT("Synthetic Blessings offer"), Wire::ParseObject(Source, Fixture, Error))) { return false; }
        View = Root->GetObjectField(TEXT("projection"));
        View->SetNumberField(TEXT("battle_round"), 2);
        Request = View->GetObjectField(TEXT("pending_decision"));
        Request->SetStringField(TEXT("decision_type"), TEXT("select_faction_rule_battle_round_option"));
        Data = Fixture->GetObjectField(TEXT("payload"));
        Roll = Data->GetObjectField(TEXT("roll_state"));
        Roll->GetObjectField(TEXT("original_result"))->SetStringField(TEXT("roll_id"), TEXT("view-roll-") + FString::ChrN(64, TEXT('b')));
        Request->SetObjectField(TEXT("payload"), Data);
        const auto& Options = Fixture->GetArrayField(TEXT("options"));
        Request->SetArrayField(TEXT("options"), Options);
        TArray<TSharedPtr<FJsonValue>> Ids;
        for (const auto& Item : Options)
        {
            Ids.Add(Item->AsObject()->TryGetField(TEXT("option_id")));
            const auto Row = Item->AsObject()->GetObjectField(TEXT("payload"));
            Row->SetStringField(TEXT("player_id"), TEXT("player-a"));
            Row->SetStringField(TEXT("submission_kind"), TEXT("select_world_eaters_blessings"));
            for (const TCHAR* Key : {TEXT("battle_round"), TEXT("faction_id"), TEXT("source_rule_id"), TEXT("hook_id"),
                TEXT("effect_kind"), TEXT("dice_values"), TEXT("bloodshed_points_spent"), TEXT("rules_update_sources")})
            { Row->SetField(Key, Data->TryGetField(Key)); }
        }
        Pair = Options.Last()->AsObject()->GetObjectField(TEXT("payload"));
        const auto UI = Request->GetObjectField(TEXT("interaction"));
        UI->SetStringField(TEXT("interaction_kind"), TEXT("opportunity_window"));
        UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject()->SetStringField(TEXT("interaction_kind"), TEXT("opportunity_window"));
        UI->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"), Ids);
        State.SessionId = Root->GetStringField(TEXT("session_id"));
        State.bHasSession = true;
        return true;
    }

    bool Read(ECoreProfile Profile = ECoreProfile::Core494)
    {
        FString Text, Error;
        return FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)) &&
            LiveCoreProtocol::ReadProjection(Text, State.SessionId, State, Error,
                View->GetStringField(TEXT("viewer_player_id")), TEXT("game-Test"), nullptr, nullptr, Profile);
    }

    bool Generic() const
    {
        const auto& Options = Request->GetArrayField(TEXT("options"));
        if (State.CurrentBlessings() || State.Blessings || State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            Options.Num() != State.Options.Num()) { return false; }
        for (int32 I = 0; I < Options.Num(); ++I)
        {
            const auto Row = Options[I]->AsObject();
            if (!State.Options[I].bAvailable || !State.Options[I].Id.Equals(Row->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive) ||
                !State.FiniteOptionLabel(I).Equals(Row->GetStringField(TEXT("label")), ESearchCase::CaseSensitive)) { return false; }
        }
        return true;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBlessings494Test,
    "Warhammer.LiveCore.Unit.Command.Blessings494", LiveCoreBlessingsTest::BlessingsFlags)
bool FLiveCoreBlessings494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreBlessingsTest;
    FOffer Offer;
    const auto& State = Offer.State;
    if (!Offer.Build(*this) || !TestTrue(TEXT("Recognize only the acting player's finite pool"),
        Offer.Read() && State.CurrentBlessings() && State.Options.Num() == 3)) { return false; }
    const FString Summary = State.CurrentBlessings()->Summary;
    TestTrue(TEXT("Round, targets, issued faces and sources"), Summary.Contains(TEXT("Round 2   /   2 affected units")) &&
        Summary.Contains(TEXT("Dice   1  1  2  3  4  5  6  2  6")) && Summary.Contains(TEXT("Base 8   /   Bloodshed 0   /   Idol 1")));
    TestEqualSensitive(TEXT("Free choice"), State.FiniteOptionLabel(0), FString(TEXT("No Blessing")));
    TestEqualSensitive(TEXT("Single"), State.FiniteOptionLabel(1), FString(TEXT("Unbridled Bloodlust   /   1 1")));
    TestEqualSensitive(TEXT("Pair uses issued index sets in selection order"), State.FiniteOptionLabel(2),
        FString(TEXT("Unbridled Bloodlust   /   1 1\nDecapitating Strikes   /   6 6")));
    const auto& Rows = Offer.Request->GetArrayField(TEXT("options"));
    for (int32 I = 0; I < Rows.Num(); ++I)
    {
        const auto Row = Rows[I]->AsObject();
        const auto& Item = State.Options[I];
        TestEqualSensitive(TEXT("Unchanged raw label"), Item.Label, Row->GetStringField(TEXT("label")));
        Wire::FCommandEnvelope Envelope;
        Wire::FReadError Error;
        const auto Body = LiveCoreProtocol::MakeFiniteCommand(State.SessionId, TEXT("test-choice"), State.SessionRevision, State.RequestId, Item.Id);
        TestTrue(TEXT("Existing finite command keeps each request, revision and issued ID"), Item.bAvailable &&
            Wire::ReadCommandEnvelope(Body, Envelope, Error, Wire::EWireProfile::Contract49) && Envelope.RequestId &&
            Envelope.RequestId->Equals(Offer.Request->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) &&
            Envelope.ExpectedSessionRevision == State.ProjectionRevision && Envelope.SubmissionKind.Equals(TEXT("finite_option"), ESearchCase::CaseSensitive) &&
            Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")).Equals(
                Row->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive));
    }

    // Costs belong to individual options. The pair can spend a different
    // double for Bloodlust and a triple for Decapitating Strikes.
    {
        FOffer Alternative;
        if (!Alternative.Build(*this)) { return false; }
        auto Faces = Alternative.Data->GetArrayField(TEXT("dice_values"));
        Faces[4] = MakeShared<FJsonValueNumber>(3);
        Faces[5] = MakeShared<FJsonValueNumber>(3);
        Alternative.Data->SetArrayField(TEXT("dice_values"), Faces);
        Alternative.Roll->SetArrayField(TEXT("current_values"), Faces);
        Alternative.Roll->SetNumberField(TEXT("current_total"), 27);
        const auto First = Alternative.Roll->GetObjectField(TEXT("original_result"));
        First->SetArrayField(TEXT("values"), Faces);
        First->SetNumberField(TEXT("total"), 27);
        for (const auto& Row : Alternative.Request->GetArrayField(TEXT("options")))
        {
            Row->AsObject()->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("dice_values"), Faces);
        }
        const auto Costs = Alternative.Pair->GetObjectField(TEXT("consumed_dice_by_blessing_id"));
        Costs->SetArrayField(TEXT("unbridled_bloodlust"), {MakeShared<FJsonValueNumber>(2), MakeShared<FJsonValueNumber>(7)});
        Costs->SetArrayField(TEXT("decapitating_strikes"), {MakeShared<FJsonValueNumber>(3),
            MakeShared<FJsonValueNumber>(4), MakeShared<FJsonValueNumber>(5)});
        if (!TestTrue(TEXT("Alternate per-option costs"), Alternative.Read() && Alternative.State.CurrentBlessings())) { return false; }
        TestEqualSensitive(TEXT("Standalone double"), Alternative.State.FiniteOptionLabel(1),
            FString(TEXT("Unbridled Bloodlust   /   1 1")));
        TestEqualSensitive(TEXT("Distinct double and triple"), Alternative.State.FiniteOptionLabel(2),
            FString(TEXT("Unbridled Bloodlust   /   2 2\nDecapitating Strikes   /   3 3 3")));
    }

    // Change the first original face. Only a matching recorded replacement can explain the current one.
    const auto Original = Offer.Roll->GetObjectField(TEXT("original_result"));
    auto Initial = Original->GetArrayField(TEXT("values"));
    Initial[0] = MakeShared<FJsonValueNumber>(3);
    Original->SetArrayField(TEXT("values"), Initial);
    Original->SetNumberField(TEXT("total"), 32);
    TestTrue(TEXT("Unexplained change loses annotations"), Offer.Read() && Offer.Generic());
    const FString Source = TEXT(R"({"selected_indices":[0],"replacement_result":{"source":"rng","total":1,"values":[1],
        "spec":{"actor_id":"player-a","roll_type":"world_eaters_blessings_of_khorne.reroll","reason":"Replacement",
            "reroll_forbidden_rule_ids":[],"expression":{"quantity":1,"sides":6,"modifier":0}}}})");
    TSharedPtr<FJsonObject> Reroll;
    Wire::FReadError ParseError;
    if (!TestTrue(TEXT("Synthetic replacement"), Wire::ParseObject(Source, Reroll, ParseError))) { return false; }
    Reroll->SetStringField(TEXT("request_id"), TEXT("view-request-") + FString::ChrN(64, TEXT('d')));
    Reroll->SetStringField(TEXT("decision_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('e')));
    Reroll->GetObjectField(TEXT("replacement_result"))->SetStringField(TEXT("roll_id"), TEXT("view-roll-") + FString::ChrN(64, TEXT('c')));
    Offer.Roll->SetArrayField(TEXT("rerolls"), {MakeShared<FJsonValueObject>(Reroll)});
    TestTrue(TEXT("Show current faces after recorded replacement"), Offer.Read() && State.CurrentBlessings() &&
        State.CurrentBlessings()->Summary.Equals(Summary, ESearchCase::CaseSensitive));

    // An absent Idol field means no Idol dice. Bloodshed comes from the request, never the roster.
    Offer.Data->RemoveField(TEXT("idol_source_model_ids"));
    auto Sources = Offer.Data->GetArrayField(TEXT("rules_update_sources"));
    Sources.Add(MakeShared<FJsonValueString>(TEXT("warhammer_40000_11th:world_eaters:faction_pack:rules_updates:icon_of_khorne")));
    const auto Spent = [&](const TSharedPtr<FJsonObject>& Row)
    {
        Row->SetNumberField(TEXT("bloodshed_points_spent"), 1);
        Row->SetArrayField(TEXT("rules_update_sources"), Sources);
    };
    Spent(Offer.Data);
    for (const auto& Row : Rows) { Spent(Row->AsObject()->GetObjectField(TEXT("payload"))); }
    TestTrue(TEXT("Report spent Bloodshed and no Idol"), Offer.Read() && State.CurrentBlessings() &&
        State.CurrentBlessings()->Summary.Contains(TEXT("Base 8   /   Bloodshed 1   /   Idol 0")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBlessingsIsolation494Test,
    "Warhammer.LiveCore.Unit.Command.BlessingsIsolation494", LiveCoreBlessingsTest::BlessingsFlags)
bool FLiveCoreBlessingsIsolation494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreBlessingsTest;
    FOffer Offer;
    auto& State = Offer.State;
    if (!Offer.Build(*this) || !TestTrue(TEXT("Initial pool"), Offer.Read() && State.CurrentBlessings())) { return false; }
    const auto Used = Offer.Pair->GetObjectField(TEXT("consumed_dice_by_blessing_id"));
    const auto Change = [&](const TCHAR* Why, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, TSharedPtr<FJsonValue> Bad)
    {
        const auto Before = Row->TryGetField(Key);
        Row->SetField(Key, Bad);
        TestTrue(Why, Offer.Read() && Offer.Generic());
        Row->SetField(Key, Before);
    };
    Change(TEXT("Other faction"), Offer.Data, TEXT("faction_id"), MakeShared<FJsonValueString>(TEXT("black-templars")));
    Change(TEXT("Wrong round"), Offer.View, TEXT("battle_round"), MakeShared<FJsonValueNumber>(1));
    TestTrue(TEXT("An inconsistent round hides turn details but preserves the actor's finite choices"),
        !State.BattleTurn && State.PlayerHeader() == TEXT("PLAYER A") && Offer.Generic());
    TestTrue(TEXT("Consistent round restores the header and annotations"),
        Offer.Read() && State.BattleTurn && State.CurrentBlessings());
    FOffer Waiting;
    if (!Waiting.Build(*this)) { return false; }
    Waiting.View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("The waiting player can see the confirmed round"), Waiting.Read() &&
        Waiting.State.BattleTurn && Waiting.State.Options.IsEmpty());
    Waiting.View->SetNumberField(TEXT("battle_round"), 1);
    TestTrue(TEXT("The waiting player cannot see a contradictory round or another player's choices"),
        Waiting.Read() && !Waiting.State.BattleTurn && Waiting.State.PlayerHeader() == TEXT("PLAYER B") &&
        Waiting.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && Waiting.State.Options.IsEmpty());
    Waiting.View->SetNumberField(TEXT("battle_round"), 2);
    Waiting.Pair->SetNumberField(TEXT("battle_round"), 1);
    TestTrue(TEXT("A stale option cannot assert the current round"), Waiting.Read() && !Waiting.State.BattleTurn);
    Change(TEXT("Wrong actor copy"), Offer.Pair, TEXT("player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Change(TEXT("Stale board"), Offer.View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction")),
        TEXT("request_id"), MakeShared<FJsonValueString>(TEXT("old")));
    Change(TEXT("Conflicting source count"), Offer.Data, TEXT("bloodshed_points_spent"), MakeShared<FJsonValueNumber>(1));
    Change(TEXT("Missing Idol"), Offer.Data, TEXT("idol_source_model_ids"), MakeShared<FJsonValueNull>());
    Change(TEXT("Wrong candidate list"), Offer.Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints")),
        TEXT("candidate_option_ids"), MakeShared<FJsonValueNull>());
    auto Labels = Offer.Pair->GetArrayField(TEXT("selected_blessing_labels"));
    Labels.Swap(0, 1);
    Change(TEXT("Conflicting pair labels"), Offer.Pair, TEXT("selected_blessing_labels"), MakeShared<FJsonValueArray>(Labels));
    auto Faces = Offer.Data->GetArrayField(TEXT("dice_values"));
    Faces.Swap(0, 8);
    Change(TEXT("Reordered option copy"), Offer.Pair, TEXT("dice_values"), MakeShared<FJsonValueArray>(Faces));
    auto Indices = Used->GetArrayField(TEXT("decapitating_strikes"));
    for (double Bad : {0.0, 6.0, 9.0, 1.5})
    {
        Indices[1] = MakeShared<FJsonValueNumber>(Bad);
        Change(TEXT("Shared, repeated, out-of-range or fractional index"), Used, TEXT("decapitating_strikes"),
            MakeShared<FJsonValueArray>(Indices));
    }
    TestTrue(TEXT("49.3 stays generic"), Offer.Read(ECoreProfile::Core493) && Offer.Generic());
    if (!TestTrue(TEXT("Same-revision refresh restores a fresh offer"), Offer.Read() && State.CurrentBlessings())) { return false; }
    State.bHandoffPending = true;
    TestTrue(TEXT("Hide detail during handoff"), !State.CurrentBlessings() &&
        State.FiniteOptionLabel(1).Equals(State.Options[1].Label, ESearchCase::CaseSensitive));
    State.bHandoffPending = false;
    Offer.View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits without A's context or choices"), Offer.Read() && !State.Blessings &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && State.Options.IsEmpty());
    Offer.View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A sees the live offer again"), Offer.Read() && State.CurrentBlessings());
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Refresh clears all annotations"), !State.Blessings && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBlessingsSecondViewerTest,
    "Warhammer.LiveCore.Unit.Blessings.SecondViewer", LiveCoreBlessingsTest::BlessingsFlags)
bool FLiveCoreBlessingsSecondViewerTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreBlessingsTest;
    FOffer Offer;
    const auto& State = Offer.State;
    TSharedPtr<FJsonObject> Pair;
    if (!Offer.Build(*this) || !LiveCoreChargePairTest::Build(*this, Pair) ||
        !TestTrue(TEXT("A initially sees the two-unit pool"), Offer.Read() && State.CurrentBlessings() &&
            State.CurrentBlessings()->Summary.StartsWith(TEXT("Round 2   /   2 affected units\n")))) { return false; }

    // Reuse the three-model board with one Lord for B. Keep the Command interaction.
    const auto View = Offer.View;
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto Other = Pair->GetObjectField(TEXT("projection"));
    const auto OtherBoard = Other->GetObjectField(TEXT("battlefield_view"));
    const auto Models = OtherBoard->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    Board->GetObjectField(TEXT("authoritative"))->SetObjectField(TEXT("models_by_id"), Models);
    const auto Units = Other->GetObjectField(TEXT("unit_display_by_id"));
    const auto Cards = Other->GetObjectField(TEXT("model_display_by_id"));
    View->SetObjectField(TEXT("unit_display_by_id"), Units);
    View->SetObjectField(TEXT("model_display_by_id"), Cards);
    Models->GetObjectField(TEXT("m2"))->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    Units->GetObjectField(TEXT("sentinel"))->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    const auto Lord = Cards->GetObjectField(TEXT("m5"));
    Lord->SetStringField(TEXT("datasheet_id"), TEXT("000002642"));
    Lord->SetNumberField(TEXT("starting_wounds"), 24);
    Lord->SetNumberField(TEXT("wounds_remaining"), 24);
    Units->GetObjectField(TEXT("carrier"))->SetStringField(TEXT("datasheet_id"), TEXT("000002642"));

    // A chose No Blessing. The next public request has its own alias, actor, roll and costs.
    const FString Next = TEXT("view-request-") + FString::ChrN(64, TEXT('d'));
    Offer.Request->SetStringField(TEXT("request_id"), Next);
    Board->GetObjectField(TEXT("interaction"))->SetStringField(TEXT("request_id"), Next);
    Offer.Request->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    Offer.Data->SetArrayField(TEXT("target_unit_instance_ids"), {MakeShared<FJsonValueString>(TEXT("carrier"))});
    Offer.Data->SetArrayField(TEXT("idol_source_model_ids"), {MakeShared<FJsonValueString>(TEXT("m5"))});
    const auto Original = Offer.Roll->GetObjectField(TEXT("original_result"));
    const auto Spec = Original->GetObjectField(TEXT("spec"));
    Spec->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    Original->SetStringField(TEXT("roll_id"), TEXT("view-roll-") + FString::ChrN(64, TEXT('e')));
    auto Faces = Offer.Data->GetArrayField(TEXT("dice_values"));
    Faces.Swap(0, 2);
    Faces.Swap(1, 7);
    Original->SetArrayField(TEXT("values"), Faces);
    Offer.Roll->SetArrayField(TEXT("current_values"), Faces);
    Offer.Data->SetArrayField(TEXT("dice_values"), Faces);
    for (const auto& Item : Offer.Request->GetArrayField(TEXT("options")))
    {
        const auto Row = Item->AsObject()->GetObjectField(TEXT("payload"));
        Row->SetStringField(TEXT("player_id"), TEXT("player-b"));
        Row->SetArrayField(TEXT("dice_values"), Faces);
    }

    const auto Waiting = [&]()
    {
        return Offer.Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            !State.Blessings && !State.CurrentBlessings() && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty();
    };
    TestTrue(TEXT("A now waits without either pool or any options"), Waiting());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    if (!TestTrue(TEXT("Only B sees the fresh pool on A's turn"), Offer.Read() && State.CurrentBlessings() &&
        State.CurrentBlessings()->RequestId.Equals(Next, ESearchCase::CaseSensitive) &&
        State.CurrentBlessings()->Summary.StartsWith(TEXT("Player A's turn   /   Player B chooses\nRound 2   /   1 affected unit\n")
            TEXT("Dice   2  2  1  3  4  5  6  1  6\nBase 8   /   Bloodshed 0   /   Idol 1\n"), ESearchCase::CaseSensitive)))
    { return false; }
    TestEqualSensitive(TEXT("Unchanged free choice"), State.FiniteOptionLabel(0), FString(TEXT("No Blessing")));
    TestEqualSensitive(TEXT("Pair shows B's allocation"), State.FiniteOptionLabel(2),
        FString(TEXT("Unbridled Bloodlust   /   2 2\nDecapitating Strikes   /   6 6")));

    Offer.Request->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("B cannot act on A's request even when all payload copies name B"), Waiting());
    Offer.Request->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    const auto Change = [&](const TCHAR* Why, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, TSharedPtr<FJsonValue> Bad)
    {
        const auto Before = Row->TryGetField(Key);
        Row->SetField(Key, Bad);
        TestTrue(Why, Offer.Read() && Offer.Generic());
        Row->SetField(Key, Before);
    };
    Change(TEXT("Unknown turn owner"), View, TEXT("active_player_id"), MakeShared<FJsonValueString>(TEXT("unknown")));
    Change(TEXT("A's roll"), Spec, TEXT("actor_id"), MakeShared<FJsonValueString>(TEXT("player-a")));
    Change(TEXT("A's option"), Offer.Pair, TEXT("player_id"), MakeShared<FJsonValueString>(TEXT("player-a")));
    Change(TEXT("Conflicting Lord card"), Lord, TEXT("datasheet_id"), MakeShared<FJsonValueString>(TEXT("000002622")));
    auto Targets = Offer.Data->GetArrayField(TEXT("target_unit_instance_ids"));
    Targets[0] = MakeShared<FJsonValueString>(TEXT("Alpha"));
    Change(TEXT("A's target"), Offer.Data, TEXT("target_unit_instance_ids"), MakeShared<FJsonValueArray>(Targets));
    auto Idols = Offer.Data->GetArrayField(TEXT("idol_source_model_ids"));
    Idols[0] = MakeShared<FJsonValueString>(TEXT("m1"));
    Change(TEXT("A's Idol"), Offer.Data, TEXT("idol_source_model_ids"), MakeShared<FJsonValueArray>(Idols));
    Faces.Swap(0, 2);
    Change(TEXT("Stale dice copy"), Offer.Pair, TEXT("dice_values"), MakeShared<FJsonValueArray>(Faces));
    TestTrue(TEXT("Default profile stays generic"), Offer.Read(ECoreProfile::Core493) && Offer.Generic());
    TestTrue(TEXT("Current B delivery restores annotations"), Offer.Read() && State.CurrentBlessings());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("Returning to A clears B's controls and dice"), Waiting());
    return true;
}

#endif
