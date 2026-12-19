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
    TSharedPtr<FJsonObject> Receipt;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Parse committed receipt"), Boundary::ParseObject(Trace.Receipt, Receipt, ReadError))) { return false; }
    TestFalse(TEXT("Three events cannot verify a hit decline"), Outcome::ReadRange(Receipt, 77, true).IsSet());
    TestTrue(TEXT("Four events suffice for the short hit decline"), Outcome::ReadRange(Receipt, 76, true).IsSet());
    TestFalse(TEXT("Other choices cannot use four events"), Outcome::ReadRange(Receipt, 76).IsSet());
    TestTrue(TEXT("Other choices still accept six events"), Outcome::ReadRange(Receipt, 74).IsSet());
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

namespace LiveCoreAttackCountTest { FString HitProjection(); }

namespace LiveCoreAttackOutcomeTest
{
// Synthetic player-B views. Reuse the finite-choice fixture and strip only
// the projection metadata absent from decision_recorded / decision_requested.
struct FHitTrace
{
    Outcome::FRange Range;
    Outcome::FChoice Choice;
    FString Delta;
    FString NextDigest;

    bool Load(bool bWound, bool bCritical = false)
    {
        const auto Request = [](const FString& Wire, bool bExpectWound, TSharedPtr<FJsonObject>& Out)
        {
            FLiveCoreState State;
            FString Error;
            TSharedPtr<FJsonObject> Envelope;
            Boundary::FReadError ReadError;
            if (!LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error, TEXT("player-b"), TEXT("game-Test")) ||
                State.HitRoll.IsSet() == bExpectWound || State.WoundRoll.IsSet() != bExpectWound ||
                !Boundary::ParseObject(Wire, Envelope, ReadError)) { return false; }
            const auto View = Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
            Out = MakeShared<FJsonObject>();
            for (const TCHAR* Name : {TEXT("actor_id"), TEXT("decision_type"), TEXT("request_id"), TEXT("options"), TEXT("payload")})
            { Out->SetField(Name, View->TryGetField(Name)); }
            return true;
        };
        FString First = LiveCoreAttackCountTest::HitProjection();
        FString Following = First;
        First.ReplaceInline(TEXT("Hit roll for synthetic Strike"), TEXT("Hit roll for Strike attack Sequence:pool-001:attack-003"));
        Following.ReplaceInline(TEXT("Request-A"), TEXT("Request-B"));
        Following.ReplaceInline(TEXT("Roll-A"), TEXT("Roll-B"));
        Following.ReplaceInline(TEXT("Window-A"), TEXT("Window-B"));
        Following.ReplaceInline(TEXT("Event-A"), TEXT("Event-B"));
        Following.ReplaceInline(TEXT("Hit roll for synthetic Strike"), bWound ?
            TEXT("Wound roll for Strike attack Sequence:pool-001:attack-001") :
            TEXT("Hit roll for Strike attack Sequence:pool-001:attack-004"));
        if (bWound) { Following.ReplaceInline(TEXT("attack_sequence.hit"), TEXT("attack_sequence.wound")); }
        TSharedPtr<FJsonObject> Previous, Next;
        if (!Request(First, false, Previous) || !Request(Following, bWound, Next)) { return false; }

        Choice.RequestDigest = Outcome::DecisionDigest(Previous);
        Choice.OptionId = TEXT("decline_stratagem_window");
        Choice.bHitDecline = true;
        NextDigest = Outcome::DecisionDigest(Next);
        if (Choice.RequestDigest.IsEmpty() || NextDigest.IsEmpty()) { return false; }
        const auto Dice = [](const TSharedPtr<FJsonObject>& Row)
        {
            return Row->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"))
                ->GetObjectField(TEXT("trigger_payload"))->GetObjectField(TEXT("dice_roll_state"));
        };
        const auto Decline = Previous->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
        FString Record = TEXT(R"({"request":$request,"result":{
            "actor_id":"player-b","decision_type":"use_stratagem","request_id":"Request-A","result_id":"Result-A",
            "selected_option_id":"decline_stratagem_window","payload":$decline}})");
        Record.ReplaceInline(TEXT("$request"), *Encode(Previous));
        Record.ReplaceInline(TEXT("$decline"), *Encode(Decline));
        FString Step = TEXT(R"({"sequence_id":"Sequence","attack_context_id":"Sequence:pool-001:attack-003",
            "pool_index":0,"attack_index":2,"step":"hit","payload":{
                "weapon_profile_id":"Strike","is_psychic_attack":false,"selected_weapon_ability_ids":[],
                "unmodified_roll":5,"skipped":false,"successful":true,"critical":$critical,"roll_state":$state}})");
        Step.ReplaceInline(TEXT("$critical"), bCritical ? TEXT("true") : TEXT("false"));
        Step.ReplaceInline(TEXT("$state"), *Encode(Dice(Previous)));

        TArray<FString> Events;
        const auto Add = [&](const TCHAR* Type, const TCHAR* Id, const FString& Payload)
        {
            const int32 Sequence = 57 + Events.Num();
            Events.Add(FString::Printf(TEXT(R"({"sequence_number":%d,"event_type":"%s","event_id":"%s","payload":%s})"),
                Sequence, Type, Id, *Payload));
        };
        Add(TEXT("decision_recorded"), TEXT("E1"), Record);
        Add(TEXT("stratagem_window_declined"), TEXT("E2"), TEXT(R"({
            "active_player_id":"player-b","player_id":"player-b","battle_round":1,
            "game_id":"game-Test","phase":"fight","trigger_kind":"after_dice_roll","timing_window_id":"Window-A",
            "decision_type":"use_stratagem","request_id":"Request-A","result_id":"Result-A"})"));
        Add(TEXT("attack_sequence_step"), TEXT("E3"), Step);
        if (bCritical)
        {
            Add(TEXT("attack_sequence_step"), TEXT("Echo"),
                Step.Replace(TEXT(R"("step":"hit")"), TEXT(R"("step":"critical_hit")")));
        }
        if (bWound)
        {
            const FString Initial = Encode(Dice(Next)->GetObjectField(TEXT("original_result")));
            Add(TEXT("dice_rolled"), TEXT("Event-B"), Initial);
            Add(TEXT("dice_rolled"), TEXT("Event-C"),
                Initial.Replace(TEXT("Roll-B"), TEXT("Roll-C")).Replace(TEXT("attack-001"), TEXT("attack-003")));
        }
        Add(TEXT("decision_requested"), TEXT("Next"), Encode(Next));
        Range = {TEXT("session-Test"), TEXT("game-Test"), TEXT("player-b"), FString::ChrN(64, TEXT('F')),
            FString::ChrN(64, TEXT('T')), FString::ChrN(64, TEXT('a')), 56, 56 + Events.Num()};
        Delta = TEXT(R"({"schema_version":"event-delta-v6-viewer-identities","visibility_role":"player",
            "session_id":"session-Test","game_id":"game-Test","from_revision":56,"to_revision":$end,
            "supplied_cursor":"$from","next_cursor":"$to","projection_state_hash":"$hash",
            "has_more":false,"resync_required":false,"resync_reason":null,"command_id":null,"events":[$events]})");
        Delta.ReplaceInline(TEXT("$end"), *FString::FromInt(56 + Events.Num()));
        Delta.ReplaceInline(TEXT("$from"), *Range.FromCursor);
        Delta.ReplaceInline(TEXT("$to"), *Range.ToCursor);
        Delta.ReplaceInline(TEXT("$hash"), *Range.ProjectionHash);
        Delta.ReplaceInline(TEXT("$events"), *FString::Join(Events, TEXT(",")));
        return true;
    }

    TOptional<Outcome::FHitResult> Read(const FString& Text) const
    {
        return Outcome::ReadHit(Text, Range, Choice, NextDigest);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightHitOutcomeTest,
    "Warhammer.LiveCore.Unit.Fight.HitOutcome", LiveCoreAttackOutcomeTest::Flags)
bool FLiveCoreFightHitOutcomeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackOutcomeTest;
    FHitTrace Trace;
    if (!TestTrue(TEXT("Consecutive Hit fixture"), Trace.Load(false))) { return false; }
    const auto Hit = Trace.Read(Trace.Delta);
    TestTrue(TEXT("Four-event resolution with another pending Hit of the same face"),
        Hit.IsSet() && Hit->Face == 5 && Hit->bSuccessful && !Hit->bCritical);
    const auto Miss = Trace.Read(Trace.Delta.Replace(TEXT(R"("successful":true)"), TEXT(R"("successful":false)")));
    TestTrue(TEXT("The same die can miss when Core says so"),
        Miss.IsSet() && Miss->Face == 5 && !Miss->bSuccessful && !Miss->bCritical);

    const auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        const FString Changed = Trace.Delta.Replace(From, To, ESearchCase::CaseSensitive);
        TestTrue(Label, !Changed.Equals(Trace.Delta, ESearchCase::CaseSensitive) && !Trace.Read(Changed).IsSet());
    };
    Reject(TEXT("Wrong result echo"), TEXT(R"("result_id":"Result-A"})"), TEXT(R"("result_id":"Other"})"));
    Reject(TEXT("Other request"), TEXT("Request-A"), TEXT("Request-X"));
    Reject(TEXT("Next projection drift"), TEXT("Request-B"), TEXT("Request-C"));
    Reject(TEXT("Wrong sequence"), TEXT(R"("sequence_id":"Sequence")"), TEXT(R"("sequence_id":"Other")"));
    Reject(TEXT("Other pool"), TEXT(R"("pool_index":0)"), TEXT(R"("pool_index":1)"));
    Reject(TEXT("Unrelated attack"), TEXT(R"("attack_index":2)"), TEXT(R"("attack_index":1)"));
    Reject(TEXT("Skipped roll"), TEXT(R"("skipped":false)"), TEXT(R"("skipped":true)"));
    Reject(TEXT("Mismatched face"), TEXT(R"("unmodified_roll":5)"), TEXT(R"("unmodified_roll":4)"));
    Reject(TEXT("Success must be a boolean"), TEXT(R"("successful":true)"), TEXT(R"("successful":1)"));
    Reject(TEXT("Critical requires its echo"), TEXT(R"("critical":false)"), TEXT(R"("critical":true)"));
    Reject(TEXT("Skipped revision"), TEXT(R"("sequence_number":58)"), TEXT(R"("sequence_number":55)"));
    Reject(TEXT("Incomplete delta"), TEXT(R"("has_more":false)"), TEXT(R"("has_more":true)"));
    auto Other = Trace.Range;
    Other.Viewer = TEXT("player-a");
    TestFalse(TEXT("Other viewer"), Outcome::ReadHit(Trace.Delta, Other, Trace.Choice, Trace.NextDigest).IsSet());
    Other = Trace.Range;
    Other.ToCursor = Other.FromCursor;
    TestFalse(TEXT("Stale cursor"), Outcome::ReadHit(Trace.Delta, Other, Trace.Choice, Trace.NextDigest).IsSet());
    TestFalse(TEXT("No matching next request"), Outcome::ReadHit(Trace.Delta, Trace.Range, Trace.Choice, FString()).IsSet());
    Trace.Choice.bChargeDecline = true;
    TestFalse(TEXT("Ambiguous decline classification"), Trace.Read(Trace.Delta).IsSet());
    Trace.Choice.bChargeDecline = false;
    Trace.Choice.bHitDecline = false;
    TestFalse(TEXT("Generic decline"), Trace.Read(Trace.Delta).IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightHitTransitionTest,
    "Warhammer.LiveCore.Unit.Fight.HitTransition", LiveCoreAttackOutcomeTest::Flags)
bool FLiveCoreFightHitTransitionTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackOutcomeTest;
    FHitTrace Trace;
    for (bool bCritical : {false, true})
    {
        if (!TestTrue(TEXT("Wound fixture"), Trace.Load(true, bCritical))) { return false; }
        const auto Hit = Trace.Read(Trace.Delta);
        TestTrue(TEXT("Only the completed Hit is reported when Wound dice follow"),
            Hit.IsSet() && Hit->Face == 5 && Hit->bSuccessful && Hit->bCritical == bCritical);
    }
    // Change only one event. Keep the retained request and pending offer intact.
    const auto RejectFirst = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        const int32 Index = Trace.Delta.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, Index != INDEX_NONE)) { return; }
        const FString Changed = Trace.Delta.Left(Index) + To + Trace.Delta.Mid(Index + FCString::Strlen(From));
        TestFalse(Label, Trace.Read(Changed).IsSet());
    };
    RejectFirst(TEXT("Missing critical step"), TEXT("critical_hit"), TEXT("wound"));
    RejectFirst(TEXT("Mismatched echo"), TEXT(R"("critical":true)"), TEXT(R"("critical":false)"));
    RejectFirst(TEXT("Different event"), TEXT("dice_rolled"), TEXT("command_points_spent"));
    RejectFirst(TEXT("Wrong trigger"), TEXT("Event-B"), TEXT("Event-X"));
    RejectFirst(TEXT("Wrong first die"), TEXT("Roll-B"), TEXT("Other"));
    RejectFirst(TEXT("Repeated roll"), TEXT("Roll-C"), TEXT("Roll-B"));
    RejectFirst(TEXT("Earlier hit roll reused"), TEXT("Roll-C"), TEXT("Roll-A"));
    RejectFirst(TEXT("Different attack batch"), TEXT("Wound roll for Strike"), TEXT("Wound roll for Other"));
    RejectFirst(TEXT("Critical cannot be a miss"), TEXT(R"("successful":true)"), TEXT(R"("successful":false)"));
    if (!TestTrue(TEXT("Critical before another Hit fixture"), Trace.Load(false, true))) { return false; }
    const auto Critical = Trace.Read(Trace.Delta);
    TestTrue(TEXT("Critical echo can also precede another Hit"), Critical.IsSet() && Critical->bCritical);
    return true;
}

namespace LiveCoreAttackOutcomeTest
{
// All rows are synthetic. Begin with the Wound request from the Hit fixture.
// A later successful Wound can open saves even if this first one failed.
struct FWoundTrace
{
    Outcome::FRange Range;
    Outcome::FChoice Choice;
    FString Delta;
    FString NextDigest;

    bool Load(bool bSuccess = true, bool bCritical = true)
    {
        FHitTrace Hits;
        TSharedPtr<FJsonObject> Envelope, Next;
        Boundary::FReadError Error;
        if (!Hits.Load(true) || !Boundary::ParseObject(Hits.Delta, Envelope, Error)) { return false; }
        const auto Previous = Envelope->GetArrayField(TEXT("events")).Last()->AsObject()->GetObjectField(TEXT("payload"));
        const auto Option = Previous->GetArrayField(TEXT("options"))[0]->AsObject();
        const auto Paid = Option->GetObjectField(TEXT("payload"));
        Paid->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"))
            ->SetStringField(TEXT("source_id"), TEXT("Rule-Test"));
        const auto Context = Paid->GetObjectField(TEXT("context"));
        const auto State = Context->GetObjectField(TEXT("trigger_payload"))->GetObjectField(TEXT("dice_roll_state"));
        const auto Initial = State->GetObjectField(TEXT("original_result"));
        Choice.OptionId = Option->GetStringField(TEXT("option_id"));
        Choice.RequestDigest = Outcome::DecisionDigest(Previous);
        Choice.bWoundUse = true;
        const FString Request = Encode(Previous);
        const FString FirstId = TEXT("Sequence:pool-001:attack-001");
        const FString LaterId = TEXT("Sequence:pool-001:attack-003");
        const FString SaveId = bSuccess ? FirstId : LaterId;
        FString Following = Request;
        Following.ReplaceInline(TEXT("Request-B"), TEXT("Request-S"));
        Following.ReplaceInline(TEXT("Roll-B"), TEXT("Roll-S"));
        Following.ReplaceInline(TEXT("Event-B"), TEXT("Event-S"));
        Following.ReplaceInline(TEXT("Window-B"), TEXT("Window-S"));
        Following.ReplaceInline(TEXT("Unit-A"), TEXT("Defender"));
        Following.ReplaceInline(TEXT("player-b"), TEXT("player-a"));
        Following.ReplaceInline(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
        Following.ReplaceInline(TEXT(R"("acting_player_id":"player-a")"), TEXT(R"("acting_player_id":"player-b")"));
        Following.ReplaceInline(TEXT("attack_sequence.wound"), TEXT("attack_sequence.save.invulnerable"));
        Following.ReplaceInline(TEXT("wound_roll"), TEXT("save_roll"));
        Following.ReplaceInline(*(TEXT("Wound roll for Strike attack ") + FirstId),
            *(TEXT("invulnerable save for DefenderModel from ") + SaveId));
        if (!Boundary::ParseObject(Following, Next, Error)) { return false; }
        NextDigest = Outcome::DecisionDigest(Next);
        if (NextDigest.IsEmpty() || Choice.RequestDigest.IsEmpty()) { return false; }

        FString Use = TEXT(R"({"request_id":"Request-B","result_id":"Result-B","selected_option_id":"$option",
            "active_player_id":"player-b","player_id":"player-b","battle_round":1,"phase":"fight",
            "timing_window_id":"Window-B","stratagem_id":"command-reroll","handler_id":"core:command-reroll",
            "source_id":"Rule-Test","use_id":"Use-B","effects_resolved":true,"unresolved_reason":null,
            "effect_payload":null,"effect_selection":null,"target_binding":$binding,
            "targeted_unit_instance_ids":["Unit-A"],"affected_unit_instance_ids":["Unit-A"],
            "command_point_cost":1,"command_point_modifier_ids":[],"command_point_modifier_source_ids":[],
            "command_point_transaction_id":"Spend-B"})");
        Use.ReplaceInline(TEXT("$option"), *Choice.OptionId);
        Use.ReplaceInline(TEXT("$binding"), *Encode(Paid->GetObjectField(TEXT("target_binding"))));
        FString Replacement = Encode(Initial).Replace(TEXT("Roll-B"), TEXT("Roll-New"))
            .Replace(TEXT("attack_sequence.wound"), TEXT("attack_sequence.wound.reroll"))
            .Replace(TEXT("Wound roll for"), TEXT("Reroll selected dice for Wound roll for"));
        FString Updated = TEXT(R"({"current_values":[$face],"current_total":$face,"original_result":$original,
            "result_override":null,"rerolls":[{"decision_id":"AutoResult","request_id":"AutoRequest",
                "replacement_result":$new,"selected_indices":[0]}]})");
        // The non-critical case deliberately repeats Core's original face.
        const TCHAR* Face = bCritical ? TEXT("6") : TEXT("5");
        Replacement.ReplaceInline(TEXT("[5]"), *FString::Printf(TEXT("[%s]"), Face));
        Replacement.ReplaceInline(TEXT(R"("total":5)"), *FString::Printf(TEXT("\"total\":%s"), Face));
        Updated.ReplaceInline(TEXT("$face"), Face);
        Updated.ReplaceInline(TEXT("$original"), *Encode(Initial));
        Updated.ReplaceInline(TEXT("$new"), *Replacement);
        FString Command = TEXT(R"({"game_id":"game-Test","player_id":"player-b","battle_round":1,"phase":"fight",
            "stratagem_use":$use,"updated_roll_state":$updated,
            "reroll_request":{"actor_id":"player-b","decision_type":"select_dice_reroll","request_id":"AutoRequest",
                "options":[{"option_id":"Die-Z","label":"Replace","payload":{"selected_indices":[0]}},
                    {"option_id":"decline","label":"Pass","payload":{"selected_indices":[]}}],
                "payload":{"roll_id":"Roll-B","roll_type":"attack_sequence.wound","current_values":[5],
                    "allowed_selections":[[0]],"command_reroll_context":{"stratagem_use":$use,
                        "stratagem_context":$context,"roll_state":$state},
                    "permission":{"owning_player_id":"player-b","source_id":"Rule-Test","timing_window":"Window-B",
                        "eligible_roll_type":"attack_sequence.wound","allowed_component_selections":null,
                        "component_selection_policy":"whole_roll"}}},
            "reroll_result":{"actor_id":"player-b","decision_type":"select_dice_reroll","request_id":"AutoRequest",
                "result_id":"AutoResult","selected_option_id":"Die-Z","payload":{"selected_indices":[0]}}})");
        Command.ReplaceInline(TEXT("$use"), *Use);
        Command.ReplaceInline(TEXT("$updated"), *Updated);
        Command.ReplaceInline(TEXT("$context"), *Encode(Context));
        Command.ReplaceInline(TEXT("$state"), *Encode(State));

        TArray<FString> Events;
        const auto Add = [&](const TCHAR* Type, const TCHAR* Id, const FString& Payload)
        {
            const int32 Sequence = static_cast<int32>(Hits.Range.ToRevision) + Events.Num() + 1;
            Events.Add(FString::Printf(TEXT(R"({"sequence_number":%d,"event_type":"%s","event_id":"%s","payload":%s})"),
                Sequence, Type, Id, *Payload));
        };
        FString Record = TEXT(R"({"record_id":"Recorded","request":$request,"result":{
            "actor_id":"player-b","decision_type":"use_stratagem","request_id":"Request-B","result_id":"Result-B",
            "selected_option_id":"$option","payload":$paid}})");
        Record.ReplaceInline(TEXT("$request"), *Request);
        Record.ReplaceInline(TEXT("$option"), *Choice.OptionId);
        Record.ReplaceInline(TEXT("$paid"), *Encode(Paid));
        Add(TEXT("decision_recorded"), TEXT("Record"), Record);
        Add(TEXT("command_points_spent"), TEXT("Debit"), TEXT(R"({
            "requested_amount":1,"applied_amount":1,"player_id":"player-b","battle_round":1,"source_id":"Use-B",
            "source_kind":"stratagem_spend","status":"applied","insufficient_reason":null,
            "transaction":{"transaction_id":"Spend-B","player_id":"player-b","battle_round":1,"source_id":"Use-B",
                "source_kind":"stratagem_spend","amount":-1,"cap_exempt":false}})"));
        Add(TEXT("stratagem_used"), TEXT("Use"), Use);
        Add(TEXT("dice_rolled"), TEXT("Die"), Replacement);
        Add(TEXT("dice_reroll_resolved"), TEXT("Update"), Updated);
        Add(TEXT("command_reroll_resolved"), TEXT("Command"), Command);
        const auto Step = [](int32 Index, const FString& Id, const FString& Roll, const TCHAR* Value, bool bOK, bool bCrit)
        {
            return FString::Printf(TEXT(R"({"step":"wound","sequence_id":"Sequence","pool_index":0,
                "attack_index":%d,"attack_context_id":"%s","payload":{"weapon_profile_id":"Strike",
                "is_psychic_attack":false,"selected_weapon_ability_ids":[],"skipped":false,
                "successful":%s,"critical":%s,"unmodified_roll":%s,"roll_state":%s}})"),
                Index, *Id, bOK ? TEXT("true") : TEXT("false"), bCrit ? TEXT("true") : TEXT("false"), Value, *Roll);
        };
        const FString Wound = Step(0, FirstId, Updated, Face, bSuccess, bCritical);
        Add(TEXT("attack_sequence_step"), TEXT("First"), Wound);
        if (bCritical)
        {
            Add(TEXT("attack_sequence_step"), TEXT("Critical"),
                Wound.Replace(TEXT(R"("step":"wound")"), TEXT(R"("step":"critical_wound")")));
        }
        const FString Other = Encode(State).Replace(TEXT("Roll-B"), TEXT("Roll-C")).Replace(*FirstId, *LaterId);
        Add(TEXT("attack_sequence_step"), TEXT("Later"), Step(2, LaterId, Other, TEXT("5"), true, false));
        FString Allocation = TEXT(R"({"step":"allocate","sequence_id":"Sequence","pool_index":0,"attack_index":0,
            "attack_context_id":"Sequence:pool-001:grouped","payload":{"forced":true,"grouped_save_before_allocation":true,
            "allocation_context":{"target_unit_instance_id":"Defender"},"allocation_group":$group,"allocation_groups":[$group],
            "allocation_order_group_ids":["Group-1"],"attack_context_ids":[$ids]}})");
        Allocation.ReplaceInline(TEXT("$group"), TEXT(R"({"group_id":"Group-1","target_unit_instance_id":"Defender",
            "model_ids":["DefenderModel"]})"));
        Allocation.ReplaceInline(TEXT("$ids"), bSuccess ? TEXT(R"("Sequence:pool-001:attack-001","Sequence:pool-001:attack-003")")
            : TEXT(R"("Sequence:pool-001:attack-003")"));
        Add(TEXT("attack_sequence_step"), TEXT("Group"), Allocation);
        const FString Save = Encode(Next->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"))
            ->GetObjectField(TEXT("trigger_payload"))->GetObjectField(TEXT("dice_roll_state"))->GetObjectField(TEXT("original_result")));
        Add(TEXT("dice_rolled"), TEXT("Event-S"), Save);
        if (bSuccess)
        {
            Add(TEXT("dice_rolled"), TEXT("AnotherSave"), Save.Replace(TEXT("Roll-S"), TEXT("Roll-T")).Replace(*FirstId, *LaterId));
        }
        Add(TEXT("decision_requested"), TEXT("Pending"), Following);
        Range = {Hits.Range.Session, Hits.Range.Game, Hits.Range.Viewer, Hits.Range.ToCursor,
            FString::ChrN(64, TEXT('U')), FString::ChrN(64, TEXT('b')),
            Hits.Range.ToRevision, Hits.Range.ToRevision + Events.Num()};
        Delta = TEXT(R"({"schema_version":"event-delta-v6-viewer-identities","visibility_role":"player",
            "session_id":"session-Test","game_id":"game-Test","from_revision":$begin,"to_revision":$end,
            "supplied_cursor":"$from","next_cursor":"$to","projection_state_hash":"$hash",
            "has_more":false,"resync_required":false,"resync_reason":null,"command_id":null,"events":[$events]})");
        Delta.ReplaceInline(TEXT("$begin"), *LexToString(Range.FromRevision));
        Delta.ReplaceInline(TEXT("$end"), *LexToString(Range.ToRevision));
        Delta.ReplaceInline(TEXT("$from"), *Range.FromCursor);
        Delta.ReplaceInline(TEXT("$to"), *Range.ToCursor);
        Delta.ReplaceInline(TEXT("$hash"), *Range.ProjectionHash);
        Delta.ReplaceInline(TEXT("$events"), *FString::Join(Events, TEXT(",")));
        return true;
    }

    TOptional<Outcome::FWoundResult> Read(const FString& Wire) const
    {
        return Outcome::ReadWound(Wire, Range, Choice, NextDigest);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightWoundOutcomeTest,
    "Warhammer.LiveCore.Unit.Fight.WoundOutcome", LiveCoreAttackOutcomeTest::Flags)
bool FLiveCoreFightWoundOutcomeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackOutcomeTest;
    FWoundTrace Trace;
    if (!TestTrue(TEXT("Paid Wound fixture"), Trace.Load())) { return false; }
    const auto Critical = Trace.Read(Trace.Delta);
    TestTrue(TEXT("Only B's first Wound and its actual debit"), Critical.IsSet() && Critical->Original == 5 &&
        Critical->Replacement == 6 && Critical->Cost == 1 && Critical->bSuccessful && Critical->bCritical);
    if (!TestTrue(TEXT("Repeated face fixture"), Trace.Load(true, false))) { return false; }
    const auto Same = Trace.Read(Trace.Delta);
    TestTrue(TEXT("A new roll may show the old face"), Same.IsSet() && Same->Original == 5 &&
        Same->Replacement == 5 && Same->bSuccessful && !Same->bCritical);
    if (!TestTrue(TEXT("Miss followed by a successful Wound"), Trace.Load(false, false))) { return false; }
    const auto Failed = Trace.Read(Trace.Delta);
    TestTrue(TEXT("Later success cannot replace the original failure"), Failed.IsSet() &&
        Failed->Replacement == 5 && !Failed->bSuccessful && !Failed->bCritical);

    auto Other = Trace.Range;
    Other.Viewer = TEXT("player-a");
    TestFalse(TEXT("Wrong viewer"), Outcome::ReadWound(Trace.Delta, Other, Trace.Choice, Trace.NextDigest).IsSet());
    Other = Trace.Range;
    Other.ToCursor = Other.FromCursor;
    TestFalse(TEXT("Stale cursor"), Outcome::ReadWound(Trace.Delta, Other, Trace.Choice, Trace.NextDigest).IsSet());
    TestFalse(TEXT("Stale pending offer"), Outcome::ReadWound(Trace.Delta, Trace.Range, Trace.Choice, Trace.Choice.RequestDigest).IsSet());
    const auto Paid = Trace.Choice;
    Trace.Choice.bHitDecline = true;
    TestFalse(TEXT("Ambiguous command"), Trace.Read(Trace.Delta).IsSet());
    Trace.Choice = Paid;
    Trace.Choice.bWoundUse = false;
    TestFalse(TEXT("No Wound command"), Trace.Read(Trace.Delta).IsSet());
    Trace.Choice = Paid;
    Trace.Choice.OptionId = TEXT("decline_stratagem_window");
    TestFalse(TEXT("Wrong submitted option"), Trace.Read(Trace.Delta).IsSet());
    Trace.Choice = Paid;
    Trace.Choice.RequestDigest = Trace.NextDigest;
    TestFalse(TEXT("Stale submitted decision"), Trace.Read(Trace.Delta).IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightWoundTransitionTest,
    "Warhammer.LiveCore.Unit.Fight.WoundTransition", LiveCoreAttackOutcomeTest::Flags)
bool FLiveCoreFightWoundTransitionTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackOutcomeTest;
    FWoundTrace Trace;
    if (!TestTrue(TEXT("Grouped saves fixture"), Trace.Load() && Trace.Read(Trace.Delta).IsSet())) { return false; }
    const auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To, bool bAll = false)
    {
        const int32 Index = Trace.Delta.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, Index != INDEX_NONE)) { return; }
        const FString Wire = bAll ? Trace.Delta.Replace(From, To, ESearchCase::CaseSensitive) :
            Trace.Delta.Left(Index) + To + Trace.Delta.Mid(Index + FCString::Strlen(From));
        TestFalse(Label, Trace.Read(Wire).IsSet());
    };
    Reject(TEXT("Other debit"), TEXT(R"("applied_amount":1)"), TEXT(R"("applied_amount":0)"));
    Reject(TEXT("Wrong transaction sign"), TEXT(R"("amount":-1)"), TEXT(R"("amount":1)"));
    Reject(TEXT("Wrong transaction"), TEXT(R"("transaction_id":"Spend-B")"), TEXT(R"("transaction_id":"Foreign")"));
    Reject(TEXT("Unresolved use"), TEXT(R"("effects_resolved":true)"), TEXT(R"("effects_resolved":false)"), true);
    Reject(TEXT("Stale automatic result"), TEXT("AutoResult"), TEXT("Unrelated"));
    Reject(TEXT("Wrong automatic selection"), TEXT(R"("selected_indices":[0])"), TEXT(R"("selected_indices":[1])"), true);
    Reject(TEXT("Wrong permission"), TEXT("whole_roll"), TEXT("component_selection"));
    Reject(TEXT("Mismatched die"), TEXT("Roll-New"), TEXT("Roll-X"));
    Reject(TEXT("Reused roll ID"), TEXT("Roll-New"), TEXT("Roll-B"), true);
    Reject(TEXT("Wrong type"), TEXT("attack_sequence.wound.reroll"), TEXT("attack_sequence.hit.reroll"), true);
    Reject(TEXT("Wrong face"), TEXT(R"("unmodified_roll":6)"), TEXT(R"("unmodified_roll":4)"), true);
    Reject(TEXT("Malformed flag"), TEXT(R"("successful":true)"), TEXT(R"("successful":1)"));
    Reject(TEXT("Missing critical step"), TEXT("critical_wound"), TEXT("wound"));
    Reject(TEXT("Duplicate Wound"), TEXT("Roll-C"), TEXT("Roll-B"));
    Reject(TEXT("Different pool"), TEXT("Sequence:pool-001:grouped"), TEXT("Sequence:pool-002:grouped"));
    Reject(TEXT("Unrelated action"), TEXT("attack_sequence_step"), TEXT("decision_recorded"));
    Reject(TEXT("Wrong first save"), TEXT("Roll-S"), TEXT("Roll-X"));
    Reject(TEXT("Wrong save anchor"), TEXT("Event-S"), TEXT("Event-X"));
    Reject(TEXT("Replayed save"), TEXT("Roll-T"), TEXT("Roll-S"));
    Reject(TEXT("Stale handoff"), TEXT("Request-S"), TEXT("Request-X"));
    Reject(TEXT("Incomplete page"), TEXT(R"("has_more":false)"), TEXT(R"("has_more":true)"));
    return true;
}
#endif
