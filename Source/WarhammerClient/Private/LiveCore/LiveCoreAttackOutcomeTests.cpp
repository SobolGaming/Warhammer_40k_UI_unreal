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

namespace LiveCoreAttackOutcomeTest
{
// Reuse only the six paid events from the synthetic Wound fixture. The active player stays B,
// but A owns the offer, debit, automatic single-die selection and replacement.
struct FSaveTrace
{
    Outcome::FRange Range;
    Outcome::FChoice Choice;
    FString Delta, NextDigest;

    bool Load(bool bSaved, bool bDestroyed = false, bool bLowerFirst = false, bool bCollateral = false)
    {
        FWoundTrace Paid;
        if (!Paid.Load(true, bSaved)) { return false; }
        FString Wire = Paid.Delta;
        Wire.ReplaceInline(TEXT("player-b"), TEXT("player-a"));
        Wire.ReplaceInline(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
        Wire.ReplaceInline(TEXT(R"("acting_player_id":"player-a")"), TEXT(R"("acting_player_id":"player-b")"));
        Wire.ReplaceInline(TEXT("Unit-A"), TEXT("Defender"));
        Wire.ReplaceInline(TEXT("attack_sequence.wound"), TEXT("attack_sequence.save.invulnerable"));
        Wire.ReplaceInline(TEXT("wound_roll"), TEXT("save_roll"));
        Wire.ReplaceInline(TEXT("Wound roll for Strike attack "), TEXT("invulnerable save for DefenderModel from "));
        Boundary::FReadError Error;
        TSharedPtr<FJsonObject> Envelope;
        if (!Boundary::ParseObject(Wire, Envelope, Error)) { return false; }
        auto Rows = Envelope->GetArrayField(TEXT("events"));
        if (Rows.Num() < 6) { return false; }
        Rows.SetNum(6);
        const auto Record = Rows[0]->AsObject()->GetObjectField(TEXT("payload"));
        const auto Issued = Record->GetObjectField(TEXT("request"));
        Choice.RequestDigest = Outcome::DecisionDigest(Issued);
        Choice.OptionId = Record->GetObjectField(TEXT("result"))->GetStringField(TEXT("selected_option_id"));
        Choice.bSaveUse = true;
        Range = Paid.Range;
        Range.Viewer = TEXT("player-a");

        bool bParsed = true;
        const auto Add = [&](const TCHAR* Type, const TCHAR* Id, const FString& Payload)
        {
            TSharedPtr<FJsonObject> Data;
            if (!Boundary::ParseObject(Payload, Data, Error)) { bParsed = false; return; }
            const auto Event = MakeShared<FJsonObject>();
            Event->SetNumberField(TEXT("sequence_number"), static_cast<double>(Range.FromRevision + Rows.Num() + 1));
            Event->SetStringField(TEXT("event_type"), Type);
            Event->SetStringField(TEXT("event_id"), Id);
            Event->SetObjectField(TEXT("payload"), Data);
            Rows.Add(MakeShared<FJsonValueObject>(Event));
        };
        const auto Pair = [&](bool bPaid, const FString& State, bool bSuccess)
        {
            const int32 Face = bPaid && bSaved ? 6 : 5;
            const FString Action = FString::Printf(TEXT(R"("sequence_id":"Sequence","pool_index":0,"attack_index":%d,
                "attack_context_id":"Sequence:pool-001:attack-%03d")"), bPaid ? 0 : 2, bPaid ? 1 : 3);
            const FString Throw = FString::Printf(TEXT(R"("roll_state":%s,"unmodified_roll":%d,"final_roll":%d,
                "target_number":5,"successful":%s,"save_kind":"armour","option":{"save_kind":"armour","target_number":6,"characteristic_target_number":5},
                "resolution_rule":"%s")"), *State, Face, Face - 1, bSuccess ? TEXT("true") : TEXT("false"),
                bSuccess ? TEXT("armour_save") : TEXT("failed"));
            const FString Save = FString::Printf(TEXT(R"({%s,"step":"save","payload":{%s,"allocated_model_id":"DefenderModel",
                "weapon_profile_id":"weapon:strike","allocation_group_id":"Group",
                "save_options":[{"save_kind":"armour","target_number":6,"characteristic_target_number":5}]}})"), *Action, *Throw);
            FString Effect = TEXT(R"("damage_application":null,"feel_no_pain":null)");
            if (!bSuccess)
            {
                const int32 Amount = bDestroyed ? 24 : 8;
                Effect = FString::Printf(TEXT(R"("damage_application":{"damage_kind":"normal","model_instance_id":"DefenderModel",
                    "target_unit_instance_id":"Defender","starting_wounds_remaining":24,"requested_damage":%d,
                    "wounds_lost":%d,"excess_damage_lost":0,"final_wounds_remaining":%d,"destroyed":%s},
                    "feel_no_pain":{"requested_wounds":%d,"ignored_wounds":0,"remaining_wounds":%d,"rolls":[],"source":null})"),
                    Amount, Amount, 24 - Amount, bDestroyed ? TEXT("true") : TEXT("false"), Amount, Amount);
            }
            const FString Damage = FString::Printf(TEXT(R"({%s,"step":"damage","payload":{"saving_throw":{%s},
                "weapon_profile_id":"weapon:strike",%s}})"), *Action, *Throw, *Effect);
            Add(TEXT("attack_sequence_step"), bPaid ? TEXT("PaidSave") : TEXT("LowerSave"), Save);
            Add(TEXT("attack_sequence_step"), bPaid ? TEXT("PaidDamage") : TEXT("LowerDamage"), Damage);
        };
        if (bLowerFirst)
        {
            const auto Original = Issued->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"))
                ->GetObjectField(TEXT("trigger_payload"))->GetObjectField(TEXT("dice_roll_state"));
            Pair(false, Encode(Original).Replace(TEXT("Roll-B"), TEXT("OtherRoll"))
                .Replace(TEXT("attack-001"), TEXT("attack-003")), false);
        }
        const bool bEarlierLethal = bDestroyed && bLowerFirst;
        if (!bEarlierLethal) { Pair(true, Encode(Rows[4]->AsObject()->GetObjectField(TEXT("payload"))), bSaved); }

        FString Death = TEXT(R"("sequence_id":"Sequence","attack_context_id":"Sequence:pool-001:attack-001",
            "model_instance_id":"DefenderModel","target_unit_instance_id":"Defender")");
        if (bEarlierLethal) { Death.ReplaceInline(TEXT("attack-001"), TEXT("attack-003")); }
        const FString Phase = TEXT(R"("game_id":"game-Test","battle_round":1,"phase":"fight")");
        const FString Turn = Phase + TEXT(R"(,"active_player_id":"player-b")");
        if (bDestroyed)
        {
            Add(TEXT("attack_model_destruction_deferred"), TEXT("Deferred"),
                TEXT("{") + Death + TEXT(R"(,"damage_event_id":"PaidDamage"})"));
        }
        Add(TEXT("attack_sequence_models_attacked"), TEXT("Attacked"), TEXT("{") + Turn + TEXT(R"(,
            "attack_phase":"fight","attacking_unit_instance_id":"Fighter","model_instance_ids":["FighterModel"],
            "sequence_id":"Sequence"})"));
        if (bDestroyed)
        {
            Add(TEXT("attack_sequence_attacks_resolved"), TEXT("Resolved"), TEXT(R"({
                "sequence_id":"Sequence","attacker_player_id":"player-b","attacking_unit_instance_id":"Fighter",
                "pending_destruction_count":1,"timing_rule_id":"Timing"})"));
            const FString Descriptor = TEXT(R"({"mortal_wounds":{"kind":"d6","modifier":2},
                "range_inches":6,"trigger_roll_threshold":6})");
            const FString Source = TEXT(R"({"source_id":"Demise","source_rule_id":"DemiseRule",
                "reaction_kind":"deadly_demise","payload":)") + Descriptor + TEXT("}");
            const int32 TriggerFace = bCollateral ? 6 : 2;
            const FString Trigger = FString::Printf(TEXT(R"({"roll_id":"Trigger","source":"rng","total":%d,"values":[%d],
                "spec":{"actor_id":"player-a","roll_type":"destruction_reaction.deadly_demise.trigger",
                "reason":"Deadly Demise trigger for Demise on DefenderModel","reroll_forbidden_rule_ids":[],
                "expression":{"quantity":1,"sides":6,"modifier":0}}})"), TriggerFace, TriggerFace);
            Add(TEXT("dice_rolled"), TEXT("ReactionDie"), Trigger);
            if (bCollateral)
            {
                const FString Mortal = TEXT(R"({"roll_id":"Collateral","source":"rng","total":5,"values":[3],
                    "spec":{"actor_id":"player-a","roll_type":"destruction_reaction.deadly_demise.mortal_wounds",
                    "reason":"Deadly Demise mortal wounds for Demise into Fighter","reroll_forbidden_rule_ids":[],
                    "expression":{"quantity":1,"sides":6,"modifier":2}}})");
                Add(TEXT("dice_rolled"), TEXT("MortalDie"), Mortal);
                TArray<FString> Losses;
                for (int32 Before = 24; Before > 19; --Before)
                {
                    Losses.Add(FString::Printf(TEXT(R"({"damage_kind":"mortal","model_instance_id":"FighterModel",
                        "target_unit_instance_id":"Fighter","starting_wounds_remaining":%d,"requested_damage":1,
                        "wounds_lost":1,"excess_damage_lost":0,"final_wounds_remaining":%d,"destroyed":false})"),
                        Before, Before - 1));
                }
                Add(TEXT("deadly_demise_mortal_wounds_applied"), TEXT("MortalDamage"),
                    TEXT(R"({"sequence_id":"Sequence","attack_context_id":"Sequence:pool-001:attack-001",
                    "source_rule_id":"DemiseRule","target_unit_instance_id":"Fighter","mortal_wounds":5,
                    "source":)") + Source + TEXT(R"(,"mortal_wound_roll":{"current_total":5,"current_values":[3],
                    "rerolls":[],"result_override":null,"original_result":)") + Mortal + TEXT(R"(},
                    "mortal_wound_application":{"target_unit_instance_id":"Fighter","mortal_wounds":5,
                    "ignored_mortal_wounds":0,"remaining_mortal_wounds_lost":0,"applications":[)") +
                    FString::Join(Losses, TEXT(",")) + TEXT("]}}"));
            }
            Add(TEXT("destruction_reaction_resolved"), TEXT("Reaction"), FString::Printf(TEXT(R"({%s,
                "selected_reaction_kind":"deadly_demise","execution_status":"%s","selected_source":%s,
                "deadly_demise":{"triggered":%s,"affected_target_unit_ids":[%s],"descriptor":%s,
                "trigger_roll":{"current_total":%d,"current_values":[%d],"rerolls":[],"result_override":null,
                "original_result":%s}}})"), *Death, bCollateral ? TEXT("resolved") : TEXT("resolved_no_effect"),
                *Source, bCollateral ? TEXT("true") : TEXT("false"), bCollateral ? TEXT("\"Fighter\"") : TEXT(""),
                *Descriptor, TriggerFace, TriggerFace, *Trigger));
            Add(TEXT("model_destroyed"), TEXT("Removed"), TEXT("{") + Turn + TEXT(",") + Death + TEXT(R"(,
                "damage_event_id":"PaidDamage","attacking_unit_instance_id":"Fighter","attacking_model_instance_id":"FighterModel",
                "destroying_player_id":"player-b","damage_kind":"normal","removal_record":{"source_event_id":"PaidDamage",
                "source_phase":"fight","source_step":"damage","removal_kind":"destroyed","model_instance_id":"DefenderModel"}})"));
        }
        Add(TEXT("attack_sequence_completed"), TEXT("Complete"), TEXT(R"({"sequence_id":"Sequence",
            "attacker_player_id":"player-b","attacking_unit_instance_id":"Fighter"})"));
        if (bDestroyed)
        {
            Add(TEXT("primary_battlefield_departure_recorded"), TEXT("Departure"), TEXT("{") + Turn + TEXT(R"(,
                "primary_battlefield_departure_state":{"owner_player_id":"player-a","rules_unit_instance_id":"Defender",
                "removed_model_instance_ids":["DefenderModel"]}})"));
            Add(TEXT("primary_unit_destruction_recorded"), TEXT("Destroyed"), TEXT("{") + Turn + TEXT(R"(,
                "source_model_destroyed_event_id":"Removed","primary_unit_destruction_state":{"destroyed_unit_instance_id":"Defender",
                "destroyed_player_id":"player-a","destroying_player_id":"player-b"}})"));
        }

        const FString Activation = TEXT(R"({"request_id":"Activation","result_id":"Selection","battle_round":1,
            "player_id":"player-b","unit_instance_id":"Fighter","ordering_band":"fights_first",
            "eligibility_reasons":["charged_this_turn","engaged_at_fight_step_start","currently_engaged"],
            "fight_type":"normal","interrupt_id":null})");
        const FString End = TEXT("{") + Phase + TEXT(R"(,"activation_selection":)") + Activation;
        Add(TEXT("melee_attack_sequence_completed"), TEXT("Melee"), End +
            TEXT(R"(,"phase_body_status":"melee_attack_sequence_completed"})"));
        Add(TEXT("fight_selection_completed"), TEXT("SelectionDone"), End +
            TEXT(R"(,"phase_body_status":"fight_selection_completed","has_fought":true,"attack_sequence_id":"Sequence"})"));
        Add(TEXT("unit_has_fought"), TEXT("Fought"), End +
            TEXT(R"(,"phase_body_status":"unit_fought","attack_sequence_id":"Sequence"})"));
        Add(TEXT("fight_activation_completed"), TEXT("ActivationDone"), Activation);

        if (bDestroyed)
        {
            Add(TEXT("fight_step_completed"), TEXT("StepDone"), TEXT("{") + Turn +
                TEXT(R"(,"phase_body_status":"fight_step_completed","fight_phase_state":{"current_step":"consolidate"}})"));
            TArray<FString> Markers;
            for (int32 Index = 0; Index < 5; ++Index)
            {
                Markers.Add(FString::Printf(TEXT(R"({"objective_marker_id":"marker-%d","source_id":"source-%d",
                    "name":"Marker-%d","x_inches":%d,"y_inches":20,"z_inches":0,"is_flat":true,"blocks_movement":false,
                    "blocks_placement":false,"measurement_anchor":"center","marker_diameter_mm":40,
                    "control_horizontal_inches":3,"control_vertical_inches":5})"), Index, Index, Index, 5 + Index));
            }
            const FString Context = TEXT(R"("eligible_unit_ids":["Fighter"],"fight_movement_step":"consolidate",
                "movement_mode":"consolidate","legal_consolidation_modes":["objective"],"maximum_distance_inches":3,
                "objective_markers":[)") + FString::Join(Markers, TEXT(",")) + TEXT("]");
            const FString Base = Phase + TEXT(R"(,"request_id":"Move","proposal_kind":"consolidate","unit_instance_id":"Fighter")");
            Add(TEXT("decision_requested"), TEXT("Next"), TEXT(R"({"request_id":"Move","actor_id":"player-b",
                "decision_type":"submit_movement_proposal","options":[{"option_id":"submit_parameterized_payload",
                "label":"Submit Parameterized Payload","payload":{"submission_kind":"parameterized"}}],
                "payload":{"proposal_request":{)") + Base + TEXT(R"(,"actor_id":"player-b","placement_kinds":[],
                "decision_type":"submit_movement_proposal","movement_phase_action":"consolidate",
                "source_decision_request_id":"Origin","source_decision_result_id":"OriginResult",
                "spatial_context_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                "context":{"active_player_id":"player-b",)") + Context + TEXT("}}}}"));
            Add(TEXT("fight_movement_requested"), TEXT("Opened"), TEXT("{") + Base +
                TEXT(R"(,"phase_body_status":"fight_consolidate_required","player_id":"player-b","context":{)") +
                Context + TEXT("}}"));
        }
        else
        {
            const FString NextTurn = Turn + TEXT(R"(,"player_id":"player-a","ordering_band":"remaining_combats")");
            const FString Eligibility = TEXT(R"({"unit_instance_id":"Defender","player_id":"player-a","battle_round":1,
                "ordering_band":"remaining_combats","closest_enemy_distance_inches":0.25,
                "eligibility_reasons":["engaged_at_fight_step_start","currently_engaged"],
                "more_than_pass_distance_from_all_enemies":false})");
            Add(TEXT("decision_requested"), TEXT("Next"), TEXT(R"({"request_id":"Return","actor_id":"player-a",
                "decision_type":"select_fight_activation","payload":{)") + NextTurn +
                TEXT(R"(,"eligible_pass_available":false,"eligible_contexts":[)") + Eligibility +
                TEXT(R"(],"step_states":[{"step":"start","status":"complete"},{"step":"pile_in","status":"complete"},
                {"step":"fight","status":"active"},{"step":"consolidate","status":"pending"},{"step":"end","status":"pending"}]},
                "options":[{"option_id":"Pick","label":"Defender normal","payload":{)") + NextTurn +
                TEXT(R"(,"submission_kind":"select_fight_activation","fight_type":"normal","unit_instance_id":"Defender",
                "eligibility_context":)") + Eligibility + TEXT("}}]}"));
            Add(TEXT("fight_activation_selection_requested"), TEXT("Opened"), TEXT("{") + NextTurn +
                TEXT(R"(,"request_id":"Return","phase_body_status":"fight_activation_required",
                "eligible_unit_ids":["Defender"],"eligible_pass_available":false})"));
        }
        if (!bParsed) { return false; }
        NextDigest = Outcome::DecisionDigest(Rows[Rows.Num() - 2]->AsObject()->GetObjectField(TEXT("payload")));
        Range.ToRevision = Range.FromRevision + Rows.Num();
        Envelope->SetNumberField(TEXT("to_revision"), static_cast<double>(Range.ToRevision));
        Envelope->SetArrayField(TEXT("events"), Rows);
        Delta = Encode(Envelope);
        if (bEarlierLethal) { Delta.ReplaceInline(TEXT("PaidDamage"), TEXT("LowerDamage")); }
        return !Choice.RequestDigest.IsEmpty() && !NextDigest.IsEmpty();
    }

    TOptional<Outcome::FSaveResult> Read(const FString& Text) const
    {
        return Outcome::ReadSave(Text, Range, Choice, NextDigest);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightSaveOutcomeTest,
    "Warhammer.LiveCore.Unit.Fight.SaveOutcome", LiveCoreAttackOutcomeTest::Flags)
bool FLiveCoreFightSaveOutcomeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackOutcomeTest;
    FSaveTrace Trace;
    if (!TestTrue(TEXT("Grouped defender saves"), Trace.Load(true, false, true))) { return false; }
    const auto Saved = Trace.Read(Trace.Delta);
    TestTrue(TEXT("Paid die resolves after a different lower die"), Saved.IsSet() && Saved->Original == 5 &&
        Saved->Replacement == 6 && Saved->bSuccessful && Saved->Cost == 1);
    Outcome::FSaveView Board{TEXT("Defender"), TEXT("DefenderModel"), TEXT("Fighter"), TEXT("FighterModel"), 16, 24};
    const auto WithBoard = [&]()
    {
        return Outcome::ReadSave(Trace.Delta, Trace.Range, Trace.Choice, Trace.NextDigest, &Board).IsSet();
    };
    TestTrue(TEXT("Matches public wounds for both vehicles"), WithBoard());
    for (const TCHAR* Rule : {TEXT("failed"), TEXT("unmodified_1"), TEXT("invulnerable_save"), TEXT("unknown")})
    {
        // Mutate the recorded save and its damage echo together.
        TestFalse(TEXT("A contradictory rule cannot confirm a save"),
            Trace.Read(Trace.Delta.Replace(TEXT("armour_save"), Rule)).IsSet());
    }
    TestFalse(TEXT("A different characteristic cannot confirm a save"), Trace.Read(Trace.Delta.Replace(
        TEXT(R"("characteristic_target_number":5)"), TEXT(R"("characteristic_target_number":6)"))).IsSet());
    Board.Remaining = 24;
    TestFalse(TEXT("Stale defender wounds"), WithBoard());
    Board.Remaining = 16;
    Board.AttackingModel = TEXT("Other");
    TestFalse(TEXT("Foreign attacking model"), WithBoard());
    if (!TestTrue(TEXT("A second roll may repeat the original face"), Trace.Load(false))) { return false; }
    const auto Failed = Trace.Read(Trace.Delta);
    TestFalse(TEXT("A successful rule cannot confirm failure"),
        Trace.Read(Trace.Delta.Replace(TEXT("failed"), TEXT("armour_save"))).IsSet());
    TestFalse(TEXT("An unmodified five cannot carry the one-only reason"),
        Trace.Read(Trace.Delta.Replace(TEXT("failed"), TEXT("unmodified_1"))).IsSet());
    TestTrue(TEXT("An unchanged face is a new roll with Core's recorded failure"), Failed.IsSet() &&
        Failed->Original == 5 && Failed->Replacement == 5 && !Failed->bSuccessful && Failed->Cost == 1);
    if (!TestTrue(TEXT("Lethal save history"), Trace.Load(false, true))) { return false; }
    const auto Removed = Trace.Read(Trace.Delta);
    TestTrue(TEXT("A's paid failure before B's Consolidate"), Removed.IsSet() &&
        Removed->Original == 5 && Removed->Replacement == 5 && !Removed->bSuccessful && Removed->Cost == 1);
    TestFalse(TEXT("Different damage source"), Trace.Read(Trace.Delta.Replace(
        TEXT(R"("damage_event_id":"PaidDamage")"), TEXT(R"("damage_event_id":"OtherDamage")"))).IsSet());
    TestFalse(TEXT("Unrelated destroyed model"), Trace.Read(Trace.Delta.Replace(
        TEXT(R"("removed_model_instance_ids":["DefenderModel"])"), TEXT(R"("removed_model_instance_ids":["Other"])"))).IsSet());
    const FString Projection = TEXT(R"({
        "stage":"battle","current_setup_step":null,
        "unit_display_by_id":{"Defender":{"visible_status":"visible","owner_player_id":"player-a","unit_instance_id":"Defender",
            "model_instance_ids":["DefenderModel"],"redaction":{"hidden":false,"reason":null}}},
        "model_display_by_id":{"DefenderModel":{"visible_status":"visible","model_instance_id":"DefenderModel","unit_instance_id":"Defender",
            "starting_wounds":24,"wounds_remaining":0,"redaction":{"hidden":false,"reason":null}}}
    })");
    const auto Row = MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("state"), TEXT("destroyed"));
    Row->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    Row->SetStringField(TEXT("unit_instance_id"), TEXT("Defender"));
    Row->SetStringField(TEXT("model_instance_id"), TEXT("DefenderModel"));
    const auto Confirm = [&](const FString& Wire)
    {
        Boundary::FReadError Error;
        TSharedPtr<FJsonObject> Parsed;
        return Boundary::ParseObject(Wire, Parsed, Error) && Outcome::ConfirmSaveRemoval(Parsed, Row);
    };
    TestTrue(TEXT("Visible zero wounds confirm destruction"), Confirm(Projection));
    TestFalse(TEXT("No display row"), Confirm(Projection.Replace(TEXT("model_display_by_id"), TEXT("other"))));
    TestFalse(TEXT("Wrong model"), Confirm(Projection.Replace(TEXT("DefenderModel"), TEXT("OtherModel"))));
    TestFalse(TEXT("Wrong starting wounds"), Confirm(Projection.Replace(TEXT(":24"), TEXT(":20"))));
    TestFalse(TEXT("Contradictory remaining wounds"), Confirm(Projection.Replace(TEXT(":0"), TEXT(":1"))));
    TestFalse(TEXT("Hidden wound count"), Confirm(Projection.Replace(TEXT(":false"), TEXT(":true"))));
    TestFalse(TEXT("Nonpublic display"), Confirm(Projection.Replace(TEXT(R"(:"visible")"), TEXT(R"(:"hidden")"))));
    if (!TestTrue(TEXT("Earlier lethal save"), Trace.Load(true, true, true))) { return false; }
    TestFalse(TEXT("No result when damage removed A before the paid die resolved"), Trace.Read(Trace.Delta).IsSet());
    if (!TestTrue(TEXT("Paid save followed by a Deadly Demise D6+2"), Trace.Load(false, true, false, true))) { return false; }
    Board.AttackingModel = TEXT("FighterModel");
    Board.Remaining = 0;
    Board.EnemyRemaining = 19;
    TestTrue(TEXT("B's collateral loss matches the independent reaction"), WithBoard());
    const int32 Die = Trace.Delta.Find(TEXT("Collateral"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Collateral die present"), Die != INDEX_NONE)) { return false; }
    Trace.Delta[Die] = TEXT('X');
    TestFalse(TEXT("Mortal wound echo differs from the recorded die"), WithBoard());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightSaveScopeTest,
    "Warhammer.LiveCore.Unit.Fight.SaveScope", LiveCoreAttackOutcomeTest::Flags)
bool FLiveCoreFightSaveScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackOutcomeTest;
    FSaveTrace Trace;
    if (!TestTrue(TEXT("Paid save before A's activation"), Trace.Load(true) && Trace.Read(Trace.Delta).IsSet()))
    { return false; }
    auto Other = Trace.Range;
    Other.Viewer = TEXT("player-b");
    TestFalse(TEXT("Wrong viewer"), Outcome::ReadSave(Trace.Delta, Other, Trace.Choice, Trace.NextDigest).IsSet());
    Other = Trace.Range;
    Other.ToCursor = Other.FromCursor;
    TestFalse(TEXT("Stale cursor"), Outcome::ReadSave(Trace.Delta, Other, Trace.Choice, Trace.NextDigest).IsSet());
    TestFalse(TEXT("Stale continuation"),
        Outcome::ReadSave(Trace.Delta, Trace.Range, Trace.Choice, Trace.Choice.RequestDigest).IsSet());
    const auto Paid = Trace.Choice;
    Trace.Choice.bWoundUse = true;
    TestFalse(TEXT("Ambiguous paid command"), Trace.Read(Trace.Delta).IsSet());
    Trace.Choice = Paid;
    Trace.Choice.bSaveUse = false;
    TestFalse(TEXT("Wrong command kind"), Trace.Read(Trace.Delta).IsSet());
    Trace.Choice = Paid;
    Trace.Choice.OptionId = TEXT("decline_stratagem_window");
    TestFalse(TEXT("Decline cannot pay"), Trace.Read(Trace.Delta).IsSet());
    Trace.Choice = Paid;
    const auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        const int32 At = Trace.Delta.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        TestFalse(Label, Trace.Read(Trace.Delta.Left(At) + To + Trace.Delta.Mid(At + FCString::Strlen(From))).IsSet());
    };
    Reject(TEXT("Wrong CP debit"), TEXT(R"("amount":-1)"), TEXT(R"("amount":-2)"));
    Reject(TEXT("Wrong selection"), TEXT(R"("selected_indices":[0])"), TEXT(R"("selected_indices":[1])"));
    Reject(TEXT("Different die"), TEXT("Roll-New"), TEXT("OtherRoll"));
    Reject(TEXT("Foreign allocation"), TEXT(R"("allocated_model_id":"DefenderModel")"), TEXT(R"("allocated_model_id":"Other")"));
    Reject(TEXT("Wrong profile"), TEXT("weapon:strike"), TEXT("weapon:sweep"));
    Reject(TEXT("Wrong status type"), TEXT(R"("successful":true)"), TEXT(R"("successful":1)"));
    Reject(TEXT("Save and damage disagree"), TEXT(R"("successful":true)"), TEXT(R"("successful":false)"));
    Reject(TEXT("Extra command"), TEXT("fight_selection_completed"), TEXT("decision_recorded"));
    Reject(TEXT("Partial page"), TEXT(R"("has_more":false)"), TEXT(R"("has_more":true)"));
    return true;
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
