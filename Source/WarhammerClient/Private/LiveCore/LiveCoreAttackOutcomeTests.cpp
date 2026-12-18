#include "LiveCore/LiveCoreAttackOutcome.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "LiveCore/LiveCoreSession.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// Use the same synthetic, reversed die options as LiveCoreAttackDieTests.cpp.
namespace LiveCoreAttackDieTest { FString DieProjection(); }

namespace LiveCoreAttackOutcomeTest
{
namespace Outcome = LiveCoreAttackOutcome;
namespace Boundary = Warhammer::Migration::E01;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

FString Encode(const TSharedPtr<FJsonObject>& Data)
{
    FString Wire;
    FJsonSerializer::Serialize(Data.ToSharedRef(), TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Wire));
    return Wire;
}

struct FAttackOutcomeTrace
{
    Outcome::FChoice Choice;
    Outcome::FRange Range;
    FString Receipt;
    FString Projection;
    FString NextDigest;
    FString Delta;

    bool Load(int32 Index = 1, int32 Face = 4)
    {
        const FString Wire = LiveCoreAttackDieTest::DieProjection()
            .Replace(TEXT("reroll:0"), TEXT("Issued:A.3")).Replace(TEXT("reroll:1"), TEXT("Issued:Z.8"));
        FLiveCoreState State;
        FString Error;
        TSharedPtr<FJsonObject> Start;
        Boundary::FReadError ReadError;
        if (!LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error, TEXT("player-a"), TEXT("game-Test")) ||
            !State.AttackDice.IsSet() || !Boundary::ParseObject(Wire, Start, ReadError)) { return false; }
        const auto Pending = Start->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        Choice = {Outcome::DecisionDigest(Pending), State.AttackDice->OptionIds[Index], Index};
        const auto Request = MakeShared<FJsonObject>();
        for (const TCHAR* Name : {TEXT("actor_id"), TEXT("decision_type"), TEXT("request_id"), TEXT("options"), TEXT("payload")})
        { Request->SetField(Name, Pending->TryGetField(Name)); }
        const auto Link = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("command_reroll_context"));
        const auto Original = Link->GetObjectField(TEXT("roll_state"))->GetObjectField(TEXT("original_result"));

        // Receipt and projection fragments exercise the additional outcome checks
        // after the caller has authenticated the transport and player identity.
        const auto Fill = [](FString Text)
        {
            Text.ReplaceInline(TEXT("$from"), *FString::ChrN(64, TEXT('F')));
            Text.ReplaceInline(TEXT("$to"), *FString::ChrN(64, TEXT('T')));
            Text.ReplaceInline(TEXT("$hash"), *FString::ChrN(64, TEXT('a')));
            return Text;
        };
        Receipt = Fill(TEXT(R"({"operation":"submit_finite_decision","accepted":true,"committed":true,
            "session":{"session_id":"session-Test","game_id":"game-Test"},
            "checkpoint":{"visibility_role":"player","viewer_player_id":"player-a","session_revision":80,
                "projection_state_hash":"$hash","event_cursor":"$to"},
            "event_range":{"from_cursor":"$from","to_cursor":"$to"}})"));
        TSharedPtr<FJsonObject> Object;
        if (!Boundary::ParseObject(Receipt, Object, ReadError)) { return false; }
        const auto Parsed = Outcome::ReadRange(Object, State.SessionRevision);
        if (!Parsed.IsSet()) { return false; }
        Range = Parsed.GetValue();
        const FString Next = TEXT(R"({"actor_id":"player-a","decision_type":"use_stratagem","request_id":"Request-Next",
            "options":[{"option_id":"decline","label":"Decline","payload":{"pass":true}}],"payload":{"finite":true}})");
        Projection = Fill(TEXT(R"({"session_id":"session-Test","session_revision":80,"event_cursor":"$to",
            "projection_state_hash":"$hash","projection":{"game_id":"game-Test","viewer_player_id":"player-a",
            "pending_decision":$next}})"));
        // The projection includes view-only fields that are absent from the event.
        Projection.ReplaceInline(TEXT("$next"), *Next);
        Projection.ReplaceInline(TEXT(R"("actor_id":)"), TEXT(R"("is_parameterized":false,"actor_id":)"));
        if (!Boundary::ParseObject(Projection, Object, ReadError)) { return false; }
        NextDigest = Outcome::NextDecisionDigest(Object, Range);
        if (NextDigest.IsEmpty() || Choice.RequestDigest.IsEmpty()) { return false; }

        Delta = Fill(TEXT(R"({
            "schema_version":"event-delta-v6-viewer-identities","visibility_role":"player",
            "session_id":"session-Test","game_id":"game-Test","from_revision":73,"to_revision":80,
            "supplied_cursor":"$from","next_cursor":"$to","projection_state_hash":"$hash",
            "has_more":false,"resync_required":false,"resync_reason":null,"command_id":null,
            "events":[
                {"sequence_number":74,"event_id":"E1","event_type":"decision_recorded",
                    "payload":{"request":$request,"result":$result}},
                {"sequence_number":75,"event_id":"E2","event_type":"dice_rolled","payload":$replacement},
                {"sequence_number":76,"event_id":"E3","event_type":"dice_reroll_resolved","payload":$roll},
                {"sequence_number":77,"event_id":"E4","event_type":"command_reroll_resolved",
                    "payload":{"game_id":"game-Test","player_id":"player-a","phase":"shooting","battle_round":2,
                        "reroll_request":$request,"reroll_result":$result,"updated_roll_state":$roll,"stratagem_use":$use}},
                {"sequence_number":78,"event_id":"E5","event_type":"ranged_attack_counts_gathered",
                    "payload":{"sequence_id":"Sequence-A","group_id":"Group-A",
                        "counts":[{"pool_index":0,"roll_id":"Roll-A","attacks":13}]}},
                {"sequence_number":79,"event_id":"E6","event_type":"dice_rolled",
                    "payload":{"roll_id":"Later","values":[1],"total":1}},
                {"sequence_number":80,"event_id":"E7","event_type":"decision_requested","payload":$next}
            ]
        })"));
        Delta.ReplaceInline(TEXT("$result"), TEXT(R"({"actor_id":"player-a","decision_type":"select_dice_reroll",
            "request_id":"Request-Die","result_id":"Die-Result","selected_option_id":"$option",
            "payload":{"selected_indices":[$index]}})"));
        Delta.ReplaceInline(TEXT("$roll"), TEXT(R"({"original_result":$initial,"current_values":[$first,$second],
            "current_total":$sum,"result_override":null,"rerolls":[{"request_id":"Request-Die","decision_id":"Die-Result",
                "selected_indices":[$index],"replacement_result":$replacement}]})"));
        Delta.ReplaceInline(TEXT("$replacement"), TEXT(R"({"roll_id":"Roll-B","values":[$face],"total":$face,"source":"rng",
            "spec":{"actor_id":"player-a","roll_type":"number_of_attacks_roll.reroll",
                "expression":{"quantity":1,"sides":6,"modifier":0},"reason":"Reroll selected dice",
                "reroll_forbidden_rule_ids":[]}})"));
        Delta.ReplaceInline(TEXT("$option"), *Choice.OptionId);
        Delta.ReplaceInline(TEXT("$index"), *FString::FromInt(Index));
        Delta.ReplaceInline(TEXT("$face"), *FString::FromInt(Face));
        const int32 First = Index == 0 ? Face : 6;
        const int32 Second = Index == 1 ? Face : 2;
        Delta.ReplaceInline(TEXT("$first"), *FString::FromInt(First));
        Delta.ReplaceInline(TEXT("$second"), *FString::FromInt(Second));
        Delta.ReplaceInline(TEXT("$sum"), *FString::FromInt(First + Second));
        Delta.ReplaceInline(TEXT("$initial"), *Encode(Original));
        Delta.ReplaceInline(TEXT("$request"), *Encode(Request));
        Delta.ReplaceInline(TEXT("$use"), *Encode(Link->GetObjectField(TEXT("stratagem_use"))));
        Delta.ReplaceInline(TEXT("$next"), *Next);
        return true;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttackOutcomeRangeTest,
    "Warhammer.LiveCore.Unit.Shooting.AttackOutcomeRange", LiveCoreAttackOutcomeTest::Flags)
bool FLiveCoreAttackOutcomeRangeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackOutcomeTest;
    FAttackOutcomeTrace Trace;
    if (!TestTrue(TEXT("Synthetic accepted die command and next projection"), Trace.Load())) { return false; }
    const auto& Range = Trace.Range;
    TestTrue(TEXT("Receipt retains the submitting viewer and exact interval"),
        Range.Viewer == TEXT("player-a") && Range.FromRevision == 73 && Range.ToRevision == 80);
    auto Reject = [&](const TCHAR* Label, bool bReceipt, const FString& From, const FString& To)
    {
        FString Wire = bReceipt ? Trace.Receipt : Trace.Projection;
        if (!TestTrue(Label, Wire.ReplaceInline(*From, *To, ESearchCase::CaseSensitive) > 0)) { return; }
        TSharedPtr<FJsonObject> Object;
        Boundary::FReadError Error;
        if (!TestTrue(Label, Boundary::ParseObject(Wire, Object, Error))) { return; }
        TestTrue(Label, bReceipt ? !Outcome::ReadRange(Object, 73).IsSet() : Outcome::NextDecisionDigest(Object, Range).IsEmpty());
    };
    Reject(TEXT("Uncommitted outcome"), true, TEXT(R"("committed":true)"), TEXT(R"("committed":false)"));
    Reject(TEXT("Rejected outcome"), true, TEXT(R"("accepted":true)"), TEXT(R"("accepted":false)"));
    Reject(TEXT("Other operation"), true, TEXT("submit_finite_decision"), TEXT("start_session"));
    Reject(TEXT("Administrator scope"), true, TEXT(R"("visibility_role":"player")"), TEXT(R"("visibility_role":"administrator")"));
    Reject(TEXT("Unknown player"), true, TEXT("player-a"), TEXT("player-c"));
    Reject(TEXT("Cursor is too short"), true, Range.FromCursor, Range.FromCursor.Left(63));
    Reject(TEXT("Cursor cannot become a query"), true, Range.FromCursor, Range.FromCursor.Left(63) + TEXT("&"));
    Reject(TEXT("Empty interval"), true, Range.FromCursor, Range.ToCursor);
    Reject(TEXT("Checkpoint cursor drift"), true, TEXT(R"("event_cursor":")"), TEXT(R"("event_cursor":"X)"));
    Reject(TEXT("Too few events"), true, TEXT(":80"), TEXT(":78"));
    Reject(TEXT("Requires pagination"), true, TEXT(":80"), TEXT(":574"));
    Reject(TEXT("Malformed projection hash"), true, Range.ProjectionHash, FString::ChrN(64, TEXT('z')));
    Reject(TEXT("Other player projection"), false, TEXT("player-a"), TEXT("player-b"));
    Reject(TEXT("Different session"), false, TEXT("session-Test"), TEXT("session-test"));
    Reject(TEXT("Different game"), false, TEXT("game-Test"), TEXT("game-test"));
    Reject(TEXT("Intervening revision"), false, TEXT(":80"), TEXT(":81"));
    Reject(TEXT("Stale cursor"), false, Range.ToCursor, Range.FromCursor);
    Reject(TEXT("Stale hash"), false, Range.ProjectionHash, FString::ChrN(64, TEXT('b')));
    Reject(TEXT("Pending die choice"), false, TEXT("use_stratagem"), TEXT("select_dice_reroll"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttackOutcomeDeltaTest,
    "Warhammer.LiveCore.Unit.Shooting.AttackOutcomeDelta", LiveCoreAttackOutcomeTest::Flags)
bool FLiveCoreAttackOutcomeDeltaTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackOutcomeTest;
    FAttackOutcomeTrace Trace;
    auto Read = [&](const FString& Wire)
    { return Outcome::ReadDelta(Wire, Trace.Range, Trace.Choice, Trace.NextDigest); };
    for (int32 Index : {0, 1})
    {
        if (!TestTrue(TEXT("Both selected positions have synthetic histories"), Trace.Load(Index))) { return false; }
        const auto Result = Read(Trace.Delta);
        if (!TestTrue(TEXT("Complete history includes a later unrelated roll"), Result.IsSet())) { return false; }
        TestEqual(TEXT("One-based die position"), Result->Die, Index + 1);
        TestEqual(TEXT("Original selected face"), Result->Before, Index == 0 ? 6 : 2);
        TestEqual(TEXT("Replacement face"), Result->After, 4);
        TestEqual(TEXT("Updated roll total"), Result->RollTotal, Index == 0 ? 6 : 10);
        TestEqual(TEXT("Gathered attacks come directly from Core"), Result->Attacks, 13);
    }
    auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To, bool bAll = false)
    {
        const int32 At = Trace.Delta.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        const FString Changed = bAll ? Trace.Delta.Replace(From, To, ESearchCase::CaseSensitive) :
            Trace.Delta.Left(At) + To + Trace.Delta.Mid(At + FCString::Strlen(From));
        TestFalse(Label, Read(Changed).IsSet());
    };
    Reject(TEXT("Stale start cursor"), *Trace.Range.FromCursor, *Trace.Range.ToCursor);
    Reject(TEXT("Stale end cursor"), *Trace.Range.ToCursor, *Trace.Range.FromCursor);
    Reject(TEXT("Different projection"), *Trace.Range.ProjectionHash, *FString::ChrN(64, TEXT('b')));
    Reject(TEXT("Wrong session"), TEXT("session-Test"), TEXT("session-test"));
    Reject(TEXT("Wrong game"), TEXT("game-Test"), TEXT("game-test"));
    Reject(TEXT("Wrong visibility"), TEXT(R"("visibility_role":"player")"), TEXT(R"("visibility_role":"administrator")"));
    Reject(TEXT("Partial history"), TEXT(R"("has_more":false)"), TEXT(R"("has_more":true)"));
    Reject(TEXT("Resynchronization required"), TEXT(R"("resync_required":false)"), TEXT(R"("resync_required":true)"));
    Reject(TEXT("Sequence gap"), TEXT(R"("sequence_number":77)"), TEXT(R"("sequence_number":78)"));
    Reject(TEXT("Duplicate event"), TEXT(R"("E6")"), TEXT(R"("E5")"));
    Reject(TEXT("Missing roll resolution"), TEXT("dice_reroll_resolved"), TEXT("dice_rolled"));
    Reject(TEXT("Repeated command"), TEXT(R"("E6","event_type":"dice_rolled")"), TEXT(R"("E6","event_type":"decision_recorded")"));
    Reject(TEXT("Second spend"), TEXT(R"("E6","event_type":"dice_rolled")"), TEXT(R"("E6","event_type":"command_points_spent")"));
    Reject(TEXT("Different next request"), TEXT("Request-Next"), TEXT("Request-Other"));
    Reject(TEXT("Changed original decision"), TEXT("Window-A"), TEXT("Window-B"));
    Reject(TEXT("Result does not match re-roll entry"), TEXT(R"("decision_id":"Die-Result")"), TEXT(R"("decision_id":"old")"), true);
    Reject(TEXT("Selection echo changed"), TEXT(R"("selected_option_id":"Issued:Z.8")"), TEXT(R"("selected_option_id":"Issued:A.3")"));
    Reject(TEXT("Receipt links to another game"), TEXT(R"("game_id":"game-Test","player_id":"player-a","phase")"),
        TEXT(R"("game_id":"game-Other","player_id":"player-a","phase")"));
    Reject(TEXT("No private command request echo"), TEXT(R"("reroll_request":)"), TEXT(R"("unrelated":)"));
    // Change all three echoes together so equality alone cannot pass.
    Reject(TEXT("Blank replacement ID"), TEXT("Roll-B"), TEXT("   "), true);
    Reject(TEXT("Missing replacement spec"), TEXT(R"("spec":{"actor_id":"player-a","roll_type":"number_of_attacks_roll.reroll")"),
        TEXT(R"("missing":{"actor_id":"player-a","roll_type":"number_of_attacks_roll.reroll")"), true);
    Reject(TEXT("Wrong replacement player"), TEXT(R"("actor_id":"player-a","roll_type":"number_of_attacks_roll.reroll")"),
        TEXT(R"("actor_id":"player-b","roll_type":"number_of_attacks_roll.reroll")"), true);
    Reject(TEXT("Wrong replacement type"), TEXT("number_of_attacks_roll.reroll"), TEXT("hit_roll.reroll"), true);
    Reject(TEXT("Wrong replacement quantity"), TEXT(R"("quantity":1,"sides":6)"), TEXT(R"("quantity":2,"sides":6)"), true);
    Reject(TEXT("Wrong replacement die"), TEXT(R"("quantity":1,"sides":6)"), TEXT(R"("quantity":1,"sides":8)"), true);
    Reject(TEXT("Modified replacement"), TEXT(R"("quantity":1,"sides":6,"modifier":0)"),
        TEXT(R"("quantity":1,"sides":6,"modifier":1)"), true);
    Reject(TEXT("Wrong replacement echo"), TEXT("Roll-B"), TEXT("Roll-C"));
    Reject(TEXT("Replacement reused original roll"), TEXT("Roll-B"), TEXT("Roll-A"), true);
    Reject(TEXT("Wrong replacement values"), TEXT(R"("values":[4],"total":4)"), TEXT(R"("values":[3],"total":4)"), true);
    Reject(TEXT("Changed unselected die"), TEXT(R"("current_values":[6,4])"), TEXT(R"("current_values":[5,5])"), true);
    Reject(TEXT("Inconsistent roll total"), TEXT(R"("current_total":10)"), TEXT(R"("current_total":9)"), true);
    Reject(TEXT("Pool uses replacement roll"), TEXT(R"("pool_index":0,"roll_id":"Roll-A")"),
        TEXT(R"("pool_index":0,"roll_id":"Roll-B")"));
    Reject(TEXT("Other pool"), TEXT(R"("pool_index":0)"), TEXT(R"("pool_index":1)"));
    Reject(TEXT("Noninteger attack count"), TEXT(R"("attacks":13)"), TEXT(R"("attacks":13.0)"));
    Reject(TEXT("Attack count overflow"), TEXT(R"("attacks":13)"), TEXT(R"("attacks":2147483648)"));
    TestFalse(TEXT("Truncated JSON"), Read(Trace.Delta.LeftChop(1)).IsSet());
    TSharedPtr<FJsonObject> Incomplete;
    Boundary::FReadError Error;
    if (!TestTrue(TEXT("Complete synthetic viewer history"), Boundary::ParseObject(Trace.Delta, Incomplete, Error))) { return false; }
    auto Events = Incomplete->GetArrayField(TEXT("events"));
    Events.RemoveAt(Events.Num() - 1);
    Incomplete->SetArrayField(TEXT("events"), Events);
    TestFalse(TEXT("Missing final event despite complete-page flags"), Read(Encode(Incomplete)).IsSet());
    auto Other = Trace.Range;
    Other.Viewer = TEXT("player-b");
    TestFalse(TEXT("Opponent cannot display this private result"),
        Outcome::ReadDelta(Trace.Delta, Other, Trace.Choice, Trace.NextDigest).IsSet());
    TestFalse(TEXT("Missing following decision"),
        Outcome::ReadDelta(Trace.Delta, Trace.Range, Trace.Choice, FString()).IsSet());
    auto Wrong = Trace.Choice;
    Wrong.Index = 0;
    TestFalse(TEXT("Retained position drift"), Outcome::ReadDelta(Trace.Delta, Trace.Range, Wrong, Trace.NextDigest).IsSet());
    Wrong = Trace.Choice;
    Wrong.OptionId = TEXT("issued:Z.8");
    TestFalse(TEXT("Retained option drift"), Outcome::ReadDelta(Trace.Delta, Trace.Range, Wrong, Trace.NextDigest).IsSet());
    Wrong = Trace.Choice;
    Wrong.RequestDigest.Reset();
    TestFalse(TEXT("Missing original digest"), Outcome::ReadDelta(Trace.Delta, Trace.Range, Wrong, Trace.NextDigest).IsSet());
    if (!TestTrue(TEXT("Unchanged face fixture"), Trace.Load(1, 2))) { return false; }
    const auto SameFace = Read(Trace.Delta);
    TestTrue(TEXT("A legal re-roll may show the same face"), SameFace.IsSet() && SameFace->Before == 2 &&
        SameFace->After == 2 && SameFace->Die == 2 && SameFace->RollTotal == 8);
    return true;
}

#endif
