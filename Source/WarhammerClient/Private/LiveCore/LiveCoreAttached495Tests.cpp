#include "LiveCore/LiveCoreAttached495.h"
#include "LiveCore/LiveCoreBindingJson.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "LiveCore/LiveCoreSession.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace LiveCoreOverwatchTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace LiveCoreAttached495Test
{
using namespace LiveCoreAttached495;
namespace Wire = Warhammer::Migration::E01;
using EEffect = ELiveCoreAttachedEffect;
using EDraught = ELiveCoreDraughtChoice;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

FString Receipt(const FString& Id, const FString& Before, const FString& After, bool bFinite);

FString ShooterRequest(bool bViewerB)
{
    return TEXT("view-request-") + FString::ChrN(63, '1') + (bViewerB ? TEXT("4") : TEXT("3"));
}

FString ShooterResult(bool bViewerB)
{
    return TEXT("view-result-") + FString::ChrN(63, '4') + (bViewerB ? TEXT("a") : TEXT("9"));
}

FString TypeRequest(bool bViewerB)
{
    return TEXT("view-request-") + FString::ChrN(63, '3') + (bViewerB ? TEXT("8") : TEXT("7"));
}

FString WarpRequest(bool bViewerB)
{
    return TEXT("view-request-") + FString::ChrN(63, '7') + (bViewerB ? TEXT("9") : TEXT("8"));
}

FString WarpWindow(bool bViewerB)
{
    return TEXT("view-window-") + FString::ChrN(63, '6') + (bViewerB ? TEXT("3") : TEXT("2"));
}

FString WarpRecord(bool bViewerB)
{
    return TEXT("view-record-") + FString::ChrN(63, '9') + (bViewerB ? TEXT("7") : TEXT("6"));
}

FString BindingRequest(bool bViewerB)
{
    return TEXT("view-request-") + FString::ChrN(63, '7') + (bViewerB ? TEXT("b") : TEXT("a"));
}

FString BindingWindow(bool bViewerB)
{
    return TEXT("view-window-") + FString::ChrN(63, '6') + (bViewerB ? TEXT("5") : TEXT("4"));
}

FString BindingRecord(bool bViewerB)
{
    return TEXT("view-record-") + FString::ChrN(63, '9') + (bViewerB ? TEXT("a") : TEXT("8"));
}

FString CommandRequest(bool bViewerB, EStage Stage = EStage::DefenderCommand)
{
    if (Stage == EStage::RoundTwoMovement)
    { return TEXT("view-request-") + FString::ChrN(63, '9') + (bViewerB ? TEXT("d") : TEXT("c")); }
    if (Stage == EStage::RoundTwoForm)
    { return TEXT("view-request-") + FString::ChrN(63, '9') + (bViewerB ? TEXT("b") : TEXT("a")); }
    if (Stage == EStage::RoundTwoOrder)
    { return TEXT("view-request-") + FString::ChrN(63, '8') + (bViewerB ? TEXT("e") : TEXT("d")); }
    if (Stage == EStage::DefenderShooting)
    { return TEXT("view-request-") + FString::ChrN(63, '8') + (bViewerB ? TEXT("c") : TEXT("b")); }
    if (Stage == EStage::DefenderOverwatch)
    { return TEXT("view-request-") + FString::ChrN(63, '8') + (bViewerB ? TEXT("a") : TEXT("9")); }
    if (Stage == EStage::DefenderAction)
    { return TEXT("view-request-") + FString::ChrN(63, '8') + (bViewerB ? TEXT("6") : TEXT("5")); }
    if (Stage == EStage::DefenderMovement)
    { return TEXT("view-request-") + FString::ChrN(63, '8') + (bViewerB ? TEXT("4") : TEXT("3")); }
    if (Stage == EStage::AfterAbilities)
    { return TEXT("view-request-") + FString::ChrN(63, '8') + (bViewerB ? TEXT("2") : TEXT("1")); }
    if (Stage == EStage::BeforeShock)
    { return TEXT("view-request-") + FString::ChrN(63, '7') + (bViewerB ? TEXT("f") : TEXT("e")); }
    return TEXT("view-request-") + FString::ChrN(63, '7') + (bViewerB ? TEXT("d") : TEXT("c"));
}

FString CommandWindow(bool bViewerB, EStage Stage = EStage::DefenderCommand)
{
    if (Stage == EStage::AfterAbilities)
    { return TEXT("view-window-") + FString::ChrN(63, '6') + (bViewerB ? TEXT("b") : TEXT("a")); }
    if (Stage == EStage::BeforeShock)
    { return TEXT("view-window-") + FString::ChrN(63, '6') + (bViewerB ? TEXT("9") : TEXT("8")); }
    return TEXT("view-window-") + FString::ChrN(63, '6') + (bViewerB ? TEXT("7") : TEXT("1"));
}

FString CommandRecord(bool bViewerB)
{
    return TEXT("view-record-") + FString::ChrN(63, '9') + (bViewerB ? TEXT("c") : TEXT("b"));
}

FString DefenderReactionWindow(bool bViewerB)
{
    return TEXT("view-window-") + FString::ChrN(63, '6') + (bViewerB ? TEXT("d") : TEXT("c"));
}

FString OrderWindow(bool bViewerB, EStage Stage)
{
    if (Stage == EStage::RoundTwoOrder)
    { return TEXT("view-window-") + FString::ChrN(63, '6') + (bViewerB ? TEXT("f") : TEXT("e")); }
    return TEXT("view-window-") + FString::ChrN(64, bViewerB ? 'a' : 'b');
}

FString OverwatchRecord(bool bViewerB)
{
    return TEXT("view-record-") + FString::ChrN(64, bViewerB ? 'd' : 'c');
}

FString PaidResult(bool bViewerB)
{
    return TEXT("view-result-") + FString::ChrN(64, bViewerB ? 'e' : 'f');
}

FString UnseenResult()
{
    return TEXT("view-result-") + FString::ChrN(63, '8') + TEXT("7");
}

// Synthetic player documents for the narrow reader. Each viewer has independent aliases,
// revision, cursor and projection hash. Only the catalog and setup constants are shared.
FString BindViewer(FString Body, bool bViewerB, EStage Stage, EEffect RoundTwoFirst = EEffect::None)
{
    const bool bDefenderTurn = Stage >= EStage::DefenderCommand;
    const bool bBinding = Stage == EStage::BindingShadow;
    const bool bWarp = Stage == EStage::WarpSurge;
    const bool bShootingType = Stage == EStage::ShootingType;
    const bool bShootingUnit = Stage == EStage::ShootingUnit;
    const bool bShooting = Stage == EStage::ShootingWindow;
    const bool bOverwatch = Stage == EStage::Overwatch;
    const bool bAction = Stage == EStage::Action;
    const bool bMovement = Stage == EStage::Movement;
    const bool bForm = Stage == EStage::Form;
    const bool bOrder = Stage == EStage::Order;
    Body.ReplaceInline(TEXT("@catalog"), TEXT(R"("catalog_id":"core-v2:chaos-daemons-monster-mash:2026-11-v995",
        "source_package_id":"@package")"));
    Body.ReplaceInline(TEXT("@package"), TEXT("data-package:core-v2-reviewed-app-mirror:reviewed-december-v1008-closed-faction-observations:app-data-1008-observed-2026-12-13"));
    Body.ReplaceInline(TEXT("@grant"), TEXT("faction-app:chaos-daemons:datasheet:belakor:strategic-commander"));
    Body.ReplaceInline(TEXT("@ir"), TEXT("gw-11e-chaos-daemons-datasheet-ir-2026-27:datasheet:000001148"));
    Body.ReplaceInline(TEXT("@identity"), TEXT(R"("session_id":"session-test","game_id":"game-test",
        "session_revision":@revision,"projection_state_hash":"@hash","event_cursor":"@cursor")"));
    Body.ReplaceInline(TEXT("@viewer"), bViewerB ? TEXT("player-b") : TEXT("player-a"));
    Body.ReplaceInline(TEXT("@revision"), Stage == EStage::RoundTwoMovement ? (bViewerB ? TEXT("279") : TEXT("304")) :
        Stage == EStage::RoundTwoForm ? (RoundTwoFirst == EEffect::Commander ?
            (bViewerB ? TEXT("249") : TEXT("273")) : (bViewerB ? TEXT("248") : TEXT("272"))) :
        Stage == EStage::RoundTwoOrder ? (bViewerB ? TEXT("245") : TEXT("269")) :
        Stage == EStage::DefenderShooting ? (bViewerB ? TEXT("208") : TEXT("233")) :
        Stage == EStage::DefenderOverwatch ? (bViewerB ? TEXT("198") : TEXT("223")) :
        Stage == EStage::DefenderAction ? (bViewerB ? TEXT("191") : TEXT("216")) :
        Stage == EStage::DefenderMovement ? (bViewerB ? TEXT("188") : TEXT("213")) :
        Stage == EStage::AfterAbilities ? (bViewerB ? TEXT("177") : TEXT("202")) :
        Stage == EStage::BeforeShock ? (bViewerB ? TEXT("170") : TEXT("195")) :
        bDefenderTurn ? (bViewerB ? TEXT("167") : TEXT("192")) :
        bBinding ? (bViewerB ? TEXT("151") : TEXT("168")) :
        bWarp ? (bViewerB ? TEXT("139") : TEXT("158")) :
        bShootingType ? (bViewerB ? TEXT("125") : TEXT("143")) :
        bShootingUnit ? (bViewerB ? TEXT("121") : TEXT("138")) :
        bShooting ? (bViewerB ? TEXT("115") : TEXT("131")) :
        bOverwatch ? (bViewerB ? TEXT("108") : TEXT("126")) :
        bAction ? (bViewerB ? TEXT("103") : TEXT("119")) :
        bMovement ? (bViewerB ? TEXT("99") : TEXT("114")) :
        bForm ? (bViewerB ? TEXT("88") : TEXT("101")) :
        bOrder ? (bViewerB ? TEXT("81") : TEXT("93")) : (bViewerB ? TEXT("61") : TEXT("73")));
    Body.ReplaceInline(TEXT("@hash"), *FString::ChrN(64, bViewerB ? 'b' : 'a'));
    if (bDefenderTurn)
    {
        const auto Suffix = Stage == EStage::RoundTwoMovement ? (bViewerB ? TEXT("9") : TEXT("8")) :
            Stage == EStage::RoundTwoForm ? (bViewerB ? TEXT("7") : TEXT("6")) :
            Stage == EStage::RoundTwoOrder ? (bViewerB ? TEXT("f") : TEXT("4")) :
            Stage == EStage::DefenderShooting ? (bViewerB ? TEXT("c") : TEXT("9")) :
            Stage == EStage::DefenderOverwatch ? (bViewerB ? TEXT("3") : TEXT("2")) :
            Stage == EStage::DefenderAction ? (bViewerB ? TEXT("1") : TEXT("0")) :
            Stage == EStage::DefenderMovement ? (bViewerB ? TEXT("6") : TEXT("5")) :
            Stage == EStage::AfterAbilities ? (bViewerB ? TEXT("8") : TEXT("7")) :
            Stage == EStage::BeforeShock ? (bViewerB ? TEXT("b") : TEXT("a")) : (bViewerB ? TEXT("e") : TEXT("d"));
        Body.ReplaceInline(TEXT("@cursor"), *(FString::ChrN(63, Stage >= EStage::RoundTwoOrder ? '5' : '4') + Suffix));
        Body.ReplaceInline(TEXT("view-request-@request"), *CommandRequest(bViewerB, Stage));
        Body.ReplaceInline(TEXT("@commandWindow"), *CommandWindow(bViewerB, Stage));
        if (Stage == EStage::DefenderOverwatch)
        {
            Body.ReplaceInline(TEXT("view-window-@reaction"), *DefenderReactionWindow(bViewerB));
            Body.ReplaceInline(TEXT("view-record-@record"), *OverwatchRecord(bViewerB));
        }
        else { Body.ReplaceInline(TEXT("view-record-@record"), *CommandRecord(bViewerB)); }
    }
    if (bBinding)
    {
        Body.ReplaceInline(TEXT("@cursor"), *(FString::ChrN(63, '5') + (bViewerB ? TEXT("e") : TEXT("d"))));
        Body.ReplaceInline(TEXT("view-request-@request"), *BindingRequest(bViewerB));
        Body.ReplaceInline(TEXT("@bindingWindow"), *BindingWindow(bViewerB));
        Body.ReplaceInline(TEXT("view-record-@record"), *BindingRecord(bViewerB));
    }
    if (bWarp)
    {
        Body.ReplaceInline(TEXT("@cursor"), *(FString::ChrN(63, '5') + (bViewerB ? TEXT("c") : TEXT("b"))));
        Body.ReplaceInline(TEXT("view-request-@request"), *WarpRequest(bViewerB));
        Body.ReplaceInline(TEXT("@warpWindow"), *WarpWindow(bViewerB));
        Body.ReplaceInline(TEXT("view-record-@record"), *WarpRecord(bViewerB));
    }
    if (bShootingType)
    {
        Body.ReplaceInline(TEXT("@cursor"), *(FString::ChrN(63, '2') + (bViewerB ? TEXT("6") : TEXT("5"))));
        Body.ReplaceInline(TEXT("view-request-@request"), *TypeRequest(bViewerB));
        Body.ReplaceInline(TEXT("@shotRequest"), *ShooterRequest(bViewerB));
        Body.ReplaceInline(TEXT("@shotResult"), *ShooterResult(bViewerB));
    }
    if (bShootingUnit)
    {
        Body.ReplaceInline(TEXT("@cursor"), *(FString::ChrN(63, '0') + (bViewerB ? TEXT("2") : TEXT("1"))));
        Body.ReplaceInline(TEXT("view-request-@request"), *ShooterRequest(bViewerB));
    }
    if (bShootingUnit || bShootingType)
    {
        Body.ReplaceInline(TEXT("@draughtRequest"), *FString::ChrN(64, bViewerB ? 'a' : 'b'));
        Body.ReplaceInline(TEXT("view-result-@draughtResult"), *PaidResult(bViewerB));
    }
    Body.ReplaceInline(TEXT("@draughtWindow"), *FString::ChrN(64, bViewerB ? 'd' : 'c'));
    Body.ReplaceInline(TEXT("@cursor"), *FString::ChrN(64, bShooting ? (bViewerB ? '2' : '1') :
        bOverwatch ? (bViewerB ? '4' : '3') :
        bAction ? (bViewerB ? '9' : '0') :
        bMovement ? (bViewerB ? '7' : '8') :
        bForm ? (bViewerB ? '5' : '6') : bOrder ? (bViewerB ? 'f' : 'e') : (bViewerB ? 'd' : 'c')));
    Body.ReplaceInline(TEXT("@request"), *FString::ChrN(64, bShooting ? (bViewerB ? 'a' : 'b') :
        bOverwatch ? (bViewerB ? '6' : '5') :
        bAction ? (bViewerB ? 'f' : 'e') :
        bMovement ? (bViewerB ? 'd' : 'c') :
        bForm ? (bViewerB ? '0' : '9') : bOrder ? (bViewerB ? '8' : '7') : (bViewerB ? '2' : '1')));
    Body.ReplaceInline(TEXT("view-window-@window"), *OrderWindow(bViewerB, Stage));
    Body.ReplaceInline(TEXT("@reaction"), *FString::ChrN(64, bViewerB ? '8' : '7'));
    Body.ReplaceInline(TEXT("@record"), *FString::ChrN(64, bShooting ? (bViewerB ? 'e' : 'f') : (bViewerB ? 'd' : 'c')));
    Body.ReplaceInline(TEXT("@selection"), *FString::ChrN(64, bViewerB ? '4' : '3'));
    Body.ReplaceInline(TEXT("@result"), *FString::ChrN(64, bViewerB ? '6' : '5'));
    Body.ReplaceInline(TEXT("@rules"), TEXT("da187189f7dadcc49b7681a3d81bdbb37b1587ce8e37ed54eb146f8d40e05465"));
    Body.ReplaceInline(TEXT("@source"), TEXT("7026d2ec7a1b88fc4ddd6a7d0d3c1a272ab690d5574a580df347f5fa20842570"));
    return Body;
}

FString Metadata(bool bViewerB, EStage Stage, EEffect RoundTwoFirst = EEffect::None)
{
    FString Body = TEXT(R"({@identity,@catalog,"schema_version":"session-metadata-v47-contract",
        "server_contract_version":"49.5.0","engine_version":"0.1.0","session_state":"active",
        "engine_build_id":"warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326",
        "ruleset_id":{"game":"warhammer_40000","edition":"11e","version":"core-v2-phase14a-ca2026-27"},
        "ruleset_descriptor_hash":"@rules","source_hash":"@source","rules_overlay_ids":[],
        "last_activity_at":null,"terminal_reason":null,"created_at":"2026-12-01T00:00:00.000000Z",
        "visibility":{"role":"player","player_id":"@viewer","delay_revisions":0,
            "may_mutate_lifecycle":false,"may_submit_decision":true,"omniscient":false},
        "lifecycle_status":{"stage":"setup","status_kind":"waiting_for_decision","actor_id":"player-a",
            "pending_request_id":"view-request-@request","decision_type":"submit_deployment_placement","message":null,"payload":null}})");
    if (Stage != EStage::Deployment)
    {
        Body.ReplaceInline(TEXT(R"("stage":"setup")"), TEXT(R"("stage":"battle")"));
        const bool bDefenderWindow = Stage >= EStage::BindingShadow && Stage <= EStage::AfterAbilities;
        const bool bSequencing = Stage == EStage::Order || Stage == EStage::RoundTwoOrder;
        if (bSequencing || Stage == EStage::Form || Stage == EStage::RoundTwoForm || Stage == EStage::Overwatch ||
            (Stage >= EStage::BindingShadow && Stage <= EStage::DefenderAction) || Stage == EStage::DefenderShooting)
        {
            Body.ReplaceInline(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
        }
        Body.ReplaceInline(TEXT("submit_deployment_placement"), Stage == EStage::ShootingType ? TEXT("select_shooting_type") :
            Stage == EStage::ShootingUnit || Stage == EStage::DefenderShooting ? TEXT("select_shooting_unit") :
            Stage == EStage::ShootingWindow || Stage == EStage::WarpSurge || bDefenderWindow ? TEXT("use_stratagem") :
            Stage == EStage::Overwatch || Stage == EStage::DefenderOverwatch ? TEXT("submit_stratagem_target_proposal") :
            Stage == EStage::Action || Stage == EStage::DefenderAction ? TEXT("select_movement_action") :
            Stage == EStage::Movement || Stage == EStage::DefenderMovement || Stage == EStage::RoundTwoMovement ?
                TEXT("select_movement_unit") :
            bSequencing ? TEXT("resolve_sequencing_order") : TEXT("select_faction_rule_battle_round_option"));
    }
    return BindViewer(MoveTemp(Body), bViewerB, Stage, RoundTwoFirst);
}

TArray<FLiveCoreDeploymentPose> ReviewedPoses(const FLiveCoreDeploymentRequest& Offer)
{
    TArray<FLiveCoreDeploymentPose> Poses;
    for (const auto& Member : Offer.Members)
    {
        const int32 Slot = Poses.Num();
        const double X = Slot == 10 ? 25.25 : 27.25 + Slot % 5;
        const double Y = Slot >= 5 && Slot < 10 ? 56.5 : 55.5;
        Poses.Add(FLiveCoreDeploymentPose{Member.ModelId, FVector2D(X, Y), Slot + 13.5});
    }
    return Poses;
}

void AddCardSources(FString& Body)
{
    // Core 49.5.0 exposes the datasheet sources on each unit. At deployment each
    // model also carries its profile and the now-public attachment evidence.
    const auto Put = [&](const TCHAR* Token, const TArray<FString>& Sheet, TArray<FString> Extra = {})
    {
        Extra.Append(Sheet);
        Extra.Sort([](const FString& A, const FString& B) { return A.Compare(B, ESearchCase::CaseSensitive) < 0; });
        const FString MetadataRefs = FString::Printf(TEXT(R"("source_metadata":{@catalog,"source_ids":["%s"]})"),
            *FString::Join(Extra, TEXT(R"(",")")));
        Body.ReplaceInline(Token, *MetadataRefs);
    };
    const TArray<FString> LeaderRefs = {TEXT("40k-app:v1008:chaos-daemons:infernal-enrapturess")};
    Put(TEXT("@leaderCard"), LeaderRefs);
    Put(TEXT("@leaderModel"), LeaderRefs, {TEXT("attached-role:leader"), TEXT("runtime-attached-unit:leader")});

    const TArray<FString> GuardsRefs = {
        TEXT("data-package:core-v2:december-daemons-muster-audit:2026-12:Datasheets:000001142"),
        TEXT("data-package:pdf:source-corrections:2026-07:PdfCorrections:000001142:keyword-correction"),
        TEXT("faction-app:chaos-daemons:army-rules"), TEXT("faction-app:chaos-daemons:datasheet:daemonettes"),
        TEXT("gw-11e-chaos-daemons-faction-pack-2026-07:datasheet:000001142:pages-106-107")};
    Put(TEXT("@guardCard"), GuardsRefs);
    const auto GuardModel = [&](const TCHAR* Token, const TCHAR* Row, const TCHAR* Profile)
    {
        Put(Token, GuardsRefs, {
            FString(TEXT("data-package:core-v2:december-daemons-muster-audit:2026-12:Datasheets_models:000001142:")) + Row,
            TEXT("gw-11e-mfm-2026-12:faction:chaos-daemons:unit:units-daemonettes:cost:your-unit-costs:1"),
            TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07:base-size:page-65-chaos-daemons-daemonettes"),
            FString(TEXT("model-geometry:000001142:")) + Profile,
            TEXT("pdf:warhammer40000-event-companion:2026-06-12:base-size-guide"), TEXT("runtime-attached-unit:bodyguard")});
    };
    GuardModel(TEXT("@alluressModel"), TEXT("1"), TEXT("alluress"));
    GuardModel(TEXT("@daemonetteModel"), TEXT("2"), TEXT("daemonettes"));

    const FString Review = TEXT("data-package:core-v2:chaos-daemons-exact-roster-official-review:2026-07:");
    const FString Keyword = Review + TEXT("Datasheets_keywords:000001148:");
    const TArray<FString> DefenderRefs = {
        Review + TEXT("Datasheets:000001148"),
        Keyword + TEXT("Be'lakor:global:false:4615"), Keyword + TEXT("Chaos:global:false:4617"),
        Keyword + TEXT("Character:global:false:4610"), Keyword + TEXT("Daemon:global:false:4616"),
        Keyword + TEXT("Epic Hero:global:false:4611"), Keyword + TEXT("Fly:global:false:4612"),
        Keyword + TEXT("Legiones Daemonica:global:true:4608"), Keyword + TEXT("Monster:global:false:4613"),
        Keyword + TEXT("Psyker:global:false:4609"),
        TEXT("data-package:core-v2:chaos-daemons-roster-bridge:2026-07:Datasheets:000001148"),
        TEXT("data-package:pdf:source-corrections:2026-07:PdfCorrections:000001148:keyword-correction"),
        TEXT("faction-app:chaos-daemons:army-rules"), TEXT("faction-app:chaos-daemons:datasheet:belakor"),
        TEXT("gw-11e-chaos-daemons-faction-pack-2026-07:datasheet:000001148:pages-112-113")};
    Put(TEXT("@defenderCard"), DefenderRefs);
    Put(TEXT("@defenderModel"), DefenderRefs, {
        Review + TEXT("Datasheets_models:000001148:1"), Review + TEXT("Datasheets_models_cost:000001148:1"),
        Review + TEXT("Datasheets_unit_composition:000001148:1"),
        TEXT("data-package:core-v2:chaos-daemons-roster-bridge:2026-07:Datasheets_models:000001148:1"),
        TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07:base-size:page-65-chaos-daemons-belakor"),
        TEXT("model-geometry:000001148:belakor-epic-hero"), TEXT("pdf:warhammer40000-event-companion:2026-06-12:base-size-guide")});
}

FString GuardMemberId(int32 Slot)
{
    if (Slot == 1) { return TEXT("army-alpha:guard:000001142:alluress:001"); }
    return FString::Printf(TEXT("army-alpha:guard:000001142:daemonettes:%03d"), Slot - 1);
}

void AddModels(FString& Body, bool bPlaced)
{
    TArray<FString> Members, Board, Display, PlacedGuards;
    // Reverse the map insertion order relative to the request and physical unit displays.
    for (int32 Index = 12; Index > 0; --Index)
    {
        const bool bDefender = Index == 12;
        const bool bLeader = Index == 11;
        const FString Id = bDefender ? TEXT("army-beta:defender:000001148:belakor-epic-hero:001") : bLeader ? TEXT("army-alpha:leader:000001589:infernal-enrapturess:001") :
            GuardMemberId(Index);
        if (Index <= 10) { Members.Insert(FString::Printf(TEXT(R"("%s")"), *Id), 0); }
        const TCHAR* Unit = bDefender ? TEXT("army-beta:defender") : bLeader ? TEXT("army-alpha:leader") : TEXT("army-alpha:guard");
        const TCHAR* RadiusX = bDefender ? TEXT("1.968503937007874") : bLeader ? TEXT("1.1811023622047245") : TEXT("0.4921259842519685");
        const TCHAR* RadiusY = bLeader ? TEXT("0.6988188976377954") : RadiusX;
        const TCHAR* Kind = bLeader ? TEXT("oval") : TEXT("circular");
        FString Shape = TEXT(R"({"center":{"x_inches":0.0,"y_inches":0.0},"rotation_degrees":0.0,"vertices":[],@dimensions})");
        Shape.ReplaceInline(TEXT("@dimensions"), bLeader ?
            TEXT(R"("kind":"ellipse","length_inches":2.362204724409449,"width_inches":1.3976377952755907,"radius_inches":null)") :
            TEXT(R"("kind":"circle","length_inches":null,"width_inches":null,"radius_inches":@radius)"));
        Shape.ReplaceInline(TEXT("@radius"), RadiusX);
        FString Pose = bDefender ? TEXT("@pose") : TEXT("null");
        if (bPlaced && !bDefender)
        {
            const int32 X = bLeader ? 25 : 27 + (Index - 1) % 5;
            const int32 Y = Index > 5 && !bLeader ? 56 : 55;
            Pose = FString::Printf(TEXT(R"({"position":{"x_inches":%d.25,"y_inches":%d.5,"z_inches":0},"facing_degrees":%d.5})"),
                X, Y, Index + 12);
            const FString Row = FString::Printf(TEXT(R"({@attack,"unit_instance_id":"%s","model_instance_id":"%s",
                "pose":{"position":{"x":%d.25,"y":%d.5,"z":0},"facing":{"degrees":%d.5}}})"), Unit, *Id, X, Y, Index + 12);
            if (bLeader) { Body.ReplaceInline(TEXT("@leadRow"), *Row); }
            else { PlacedGuards.Insert(Row, 0); }
        }
        const TCHAR* Sheet = bDefender ? TEXT("000001148") : bLeader ? TEXT("000001589") : TEXT("000001142");
        const TCHAR* Profile = bDefender ? TEXT("belakor-epic-hero") : bLeader ? TEXT("infernal-enrapturess") :
            Index == 1 ? TEXT("alluress") : TEXT("daemonettes");
        const TCHAR* Height = bDefender ? TEXT("6.692913385826772") : bLeader ? TEXT("3.5433070866141736") :
            TEXT("1.5748031496062993");
        const FString Provenance = FString::Printf(TEXT(R"("geometry_source_id":"model-geometry:%s:%s",
            "geometry_source_kind":"catalog_geometry_record","height_inches":%s,
            "height_source_kind":"catalog_geometry_record","height_source_id":"%s:%s:height")"),
            Sheet, Profile, Height, Sheet, Profile);
        Board.Add(FString::Printf(TEXT(R"("%s":{"entity_kind":"model","model_instance_id":"%s","unit_instance_id":"%s",
            "rules_unit_instance_id":"%s","owner_player_id":"%s","state":"%s","pose":%s,
            "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
            "geometry":{"measurement_basis":"base",%s,"measurement_shapes":[%s],"support_shape":%s}})"),
            *Id, *Id, Unit, bDefender ? Unit : TEXT("@group"), bDefender ? TEXT("player-b") : TEXT("player-a"),
            bDefender || bPlaced ? TEXT("placed") : TEXT("undeployed"), *Pose, *Provenance, *Shape, *Shape));
        const int32 Wounds = bDefender ? 20 : bLeader ? 3 : 1;
        const TCHAR* Base = bLeader ? TEXT(R"("diameter_mm":null,"length_mm":60,"width_mm":35.5)") :
            bDefender ? TEXT(R"("diameter_mm":100,"length_mm":null,"width_mm":null)") :
            TEXT(R"("diameter_mm":25,"length_mm":null,"width_mm":null)");
        const TCHAR* Sources = bDefender ? TEXT("@defenderModel") : bLeader ? TEXT("@leaderModel") :
            Index == 1 ? TEXT("@alluressModel") : TEXT("@daemonetteModel");
        Display.Add(FString::Printf(TEXT(R"("%s":{@visible,%s,"model_instance_id":"%s","unit_instance_id":"%s",
            "datasheet_id":"%s","model_profile_id":"%s:%s","starting_wounds":%d,"wounds_remaining":%d,
            "base_size":{"base_size_id":"base-size:%s:%s","kind":"%s",%s},
            "geometry":{"footprint_kind":"%s",%s,"parts":[{"part_id":"base",
                "footprint_kind":"%s","offset_x_inches":0.0,"offset_y_inches":0.0,"radius_x_inches":%s,"radius_y_inches":%s}]}})"),
            *Id, Sources, *Id, Unit, Sheet, Sheet, Profile, Wounds, Wounds, Sheet, Profile, Kind, Base, Kind, *Provenance, Kind, RadiusX, RadiusY));
    }
    Body.ReplaceInline(TEXT("@models"), *FString::Join(Board, TEXT(",")));
    Body.ReplaceInline(TEXT("@display"), *FString::Join(Display, TEXT(",")));
    Body.ReplaceInline(TEXT("@guards"), *FString::Join(Members, TEXT(",")));
    Body.ReplaceInline(TEXT("@guardRows"), *FString::Join(PlacedGuards, TEXT(",")));
    Body.ReplaceInline(TEXT("@attack"), TEXT(R"("army_id":"army-alpha","player_id":"player-a")"));
    Body.ReplaceInline(TEXT("@visible"), TEXT(R"("visible_status":"visible","redaction":{"hidden":false,"reason":null})"));
    AddCardSources(Body);
    Body.ReplaceInline(TEXT("@pose"), TEXT(R"({"position":{"x_inches":40.8,"y_inches":2.4,"z_inches":0},"facing_degrees":0})"));
}

void AddRosters(FString& Body, bool bGuardFirst)
{
    const FString LeaderSelection = TEXT(R"({"unit_selection_id":"leader","datasheet_id":"000001589",@equipment,
        "model_profile_selections":[{"model_profile_id":"000001589:infernal-enrapturess","model_count":1}]})");
    const FString GuardSelection = TEXT(R"({"unit_selection_id":"guard","datasheet_id":"000001142",@equipment,"model_profile_selections":[
        {"model_profile_id":"000001142:alluress","model_count":1},{"model_profile_id":"000001142:daemonettes","model_count":9}]})");
    Body.ReplaceInline(TEXT("@rosters"), TEXT(R"([
        {@roster,"army_id":"army-alpha","player_id":"player-a","force_disposition_id":"take-and-hold",
            "detachment_selection":{@faction,"detachment_ids":["daemonic-incursion"]},
            "unit_selections":[@alphaUnits],
            "unit_points":[{"unit_selection_id":"guard","points":90,"source_id":"@guardPrice"},
                {"unit_selection_id":"leader","points":60,"source_id":"@leaderPrice"}],
            "warlord_selection":{"unit_selection_id":"leader","model_profile_id":"000001589:infernal-enrapturess",
                "model_index":1,"source_id":"player-army-list:monster-mash:warlord"},
            "attachment_declarations":[{"source_unit_selection_id":"leader","bodyguard_unit_selection_id":"guard"}]},
        {@roster,"army_id":"army-beta","player_id":"player-b","force_disposition_id":"purge-the-foe",
            "detachment_selection":{@faction,"detachment_ids":["cavalcade-of-chaos","shadow-legion"]},
            "unit_selections":[{"unit_selection_id":"defender","datasheet_id":"000001148",@equipment,
                "model_profile_selections":[{"model_profile_id":"000001148:belakor-epic-hero","model_count":1}]}],
            "unit_points":[{"unit_selection_id":"defender","points":390,"source_id":"@defenderPrice"}],
            "warlord_selection":{"unit_selection_id":"defender","model_profile_id":"000001148:belakor-epic-hero",
                "model_index":1,"source_id":"player-army-list:cavalcade-shadow-bloodthirster:warlord"},
            "attachment_declarations":[]}])"));
    const FString Selections = bGuardFirst ? GuardSelection + TEXT(",") + LeaderSelection : LeaderSelection + TEXT(",") + GuardSelection;
    Body.ReplaceInline(TEXT("@alphaUnits"), *Selections);
    const auto Price = [&](const TCHAR* Token, const TCHAR* Unit)
    {
        const FString Source = FString(TEXT("gw-11e-mfm-2026-12:faction:chaos-daemons:unit:units-")) + Unit;
        const FString Bracket = Source + TEXT(":cost:your-unit-costs");
        Body.ReplaceInline(Token, *(Source + TEXT(";") + Bracket + TEXT(";") + Bracket + TEXT(":1")));
    };
    Price(TEXT("@guardPrice"), TEXT("daemonettes"));
    Price(TEXT("@leaderPrice"), TEXT("infernal-enrapturess"));
    Price(TEXT("@defenderPrice"), TEXT("belakor"));
    Body.ReplaceInline(TEXT("@roster"), TEXT(R"(@book,"battle_size":"strike_force","points_source_package_id":"gw-11e-mfm-2026-12",
        "enhancement_assignments":[],"enhancement_point_values":[],"dedicated_transport_manifests":[])"));
    Body.ReplaceInline(TEXT("@faction"), TEXT(R"("faction_id":"chaos-daemons","enhancement_ids":[],"stratagem_ids":[])"));
    Body.ReplaceInline(TEXT("@equipment"), TEXT(R"("mustering_option_selections":[],"wargear_selections":[])"));
    Body.ReplaceInline(TEXT("@book"), TEXT(R"(@catalog,"ruleset_id":{"game":"warhammer_40000","edition":"11e",
        "version":"warhammer-40000-11th-chaos-daemons-roster-2026-07"})"));
}

void AddRegions(FString& Body)
{
    TArray<FString> Setup, Board;
    const auto Add = [&](const TCHAR* Id, const TCHAR* Kind, const TCHAR* Role, const TCHAR* Derived,
        const TCHAR* Source, int32 Low, int32 High)
    {
        const FString Common = FString::Printf(TEXT(R"("region_id":"@layout-%s","region_kind":"%s","owner_role":%s,"source_id":"@boardSource:region:%s")"),
            Id, Kind, Role, Source);
        Setup.Add(FString::Printf(TEXT(R"({%s,"derived_from":[%s],"shape":{"cutouts":[],"polygons":[{"vertices":[
            {"x":0.0,"y":%d.0},{"x":44.0,"y":%d.0},{"x":44.0,"y":%d.0},{"x":0.0,"y":%d.0}]}]}})"),
            *Common, Derived, Low, Low, High, High));
        Board.Add(FString::Printf(TEXT(R"("@layout-%s":{"entity_kind":"battlefield_region",%s,
            "shape":{"circle_cutouts":[],"polygon_cutouts":[],"polygons":[[
            {"x_inches":0.0,"y_inches":%d.0},{"x_inches":44.0,"y_inches":%d.0},
            {"x_inches":44.0,"y_inches":%d.0},{"x_inches":0.0,"y_inches":%d.0}]]}})"),
            Id, *Common, Low, Low, High, High));
    };
    Add(TEXT("attacker-deployment-region"), TEXT("deployment_zone"), TEXT(R"("attacker")"), TEXT(R"("@layout-attacker")"),
        TEXT("attacker-deployment"), 42, 60);
    Add(TEXT("attacker-territory"), TEXT("territory"), TEXT(R"("attacker")"), TEXT(R"("attacker_edge_north")"),
        TEXT("attacker-territory"), 30, 60);
    Add(TEXT("defender-deployment-region"), TEXT("deployment_zone"), TEXT(R"("defender")"), TEXT(R"("@layout-defender")"),
        TEXT("defender-deployment"), 0, 18);
    Add(TEXT("defender-territory"), TEXT("territory"), TEXT(R"("defender")"), TEXT(R"("defender_edge_south")"),
        TEXT("defender-territory"), 0, 30);
    Add(TEXT("no-mans-land"), TEXT("no_mans_land"), TEXT("null"), TEXT(R"("@layout-attacker","@layout-defender")"),
        TEXT("no-mans-land"), 18, 42);
    Body.ReplaceInline(TEXT("@regionList"), *FString::Join(Setup, TEXT(",")));
    Body.ReplaceInline(TEXT("@regionMap"), *FString::Join(Board, TEXT(",")));
}

void AddBoard(FString& Body)
{
    // Preserve the public layout's decimal tokens across all three board representations.
    TArray<FString> Markers, Links, ObjectivesById, Areas, AreasById, Features, FeaturesById;
    const auto AddObjective = [&](const TCHAR* Suffix, const TCHAR* Area, const TCHAR* Role, const TCHAR* Name,
        const TCHAR* Coordinates)
    {
        Links.Add(FString::Printf(TEXT(R"({"objective_marker_id":"@layout-%s","objective_role":"%s",
            "source_id":"@boardSource:association:%s","terrain_area_ids":["@layout-terrain-area-%s"]})"), Suffix, Role, Suffix, Area));
        Markers.Add(FString::Printf(TEXT(R"({"objective_marker_id":"@layout-%s","objective_role":"%s",
            "source_id":"@boardSource:objective:%s","name":"%s","is_flat":true,"blocks_movement":false,"blocks_placement":false,
            %s,"z_inches":0.0,"marker_diameter_mm":40.0,"measurement_anchor":"center"})"), Suffix, Role, Suffix, Name, Coordinates));
        ObjectivesById.Add(FString::Printf(TEXT(R"("@layout-%s":{"entity_kind":"objective","objective_id":"@layout-%s",
            "objective_role":"%s","position":{%s,"z_inches":0.0},"marker_diameter_inches":1.5748031496062993,
            "measurement_anchor":"center","source_id":"@boardSource:objective:%s"})"), Suffix, Suffix, Role, Coordinates, Suffix));
    };
    AddObjective(TEXT("attacker-home-01"), TEXT("03"), TEXT("attacker_home"), TEXT("Attacker Home Objective 1"),
        TEXT(R"("x_inches":10.9,"y_inches":49.1)"));
    AddObjective(TEXT("central-01"), TEXT("07"), TEXT("central"), TEXT("Central Objective 1"), TEXT(R"("x_inches":21.45,"y_inches":32.95)"));
    AddObjective(TEXT("central-02"), TEXT("10"), TEXT("central"), TEXT("Central Objective 2"), TEXT(R"("x_inches":22.55,"y_inches":27.05)"));
    AddObjective(TEXT("defender-home-01"), TEXT("14"), TEXT("defender_home"), TEXT("Defender Home Objective 1"),
        TEXT(R"("x_inches":33.1,"y_inches":10.9)"));
    AddObjective(TEXT("expansion-01"), TEXT("01"), TEXT("expansion"), TEXT("Expansion Objective 1"), TEXT(R"("x_inches":36.0,"y_inches":37.8)"));
    AddObjective(TEXT("expansion-02"), TEXT("16"), TEXT("expansion"), TEXT("Expansion Objective 2"), TEXT(R"("x_inches":8.0,"y_inches":22.2)"));

    const auto Vertices = [](const TCHAR* Coordinates, bool bReverse)
    {
        TArray<FString> Pairs, Points;
        FString(Coordinates).ParseIntoArrayWS(Pairs);
        for (int32 Index = 0; Index < Pairs.Num(); ++Index)
        {
            FString X, Y;
            Pairs[bReverse ? Pairs.Num() - 1 - Index : Index].Split(TEXT(","), &X, &Y);
            Points.Add(FString::Printf(TEXT(R"({"x_inches":%s,"y_inches":%s})"), *X, *Y));
        }
        return FString::Join(Points, TEXT(","));
    };

    // Core reverses the mission winding for authoritative areas only.
    const auto AddArea = [&](const TCHAR* Suffix, const TCHAR* Classification, const TCHAR* Logical,
        const TCHAR* Placement, const TCHAR* Coordinates)
    {
        const FString Id = FString(TEXT("@layout-terrain-area-")) + Suffix;
        Areas.Add(FString::Printf(TEXT(R"({"terrain_area_id":"%s","classification":"%s","logical_terrain_area_id":"@layout-%s",
            "source_id":"@boardSource:area:terrain-area-%s","source_layout_id":"@boardKey","local_transform":"identity",
            "source_transform":"explicit","symmetry_axis":"none","terrain_feature_kind":"terrain_layout_area",
            %s,"footprint_polygon":[%s]})"), *Id, Classification, Logical, Suffix, Placement, *Vertices(Coordinates, false)));
        AreasById.Add(FString::Printf(TEXT(R"("%s":{"entity_kind":"terrain_area","terrain_area_id":"%s",
            "classification":"%s","logical_terrain_area_id":"@layout-%s","footprint":{@polygon,"vertices":[%s]},
            "source_id":"@boardSource:area:terrain-area-%s"})"),
            *Id, *Id, Classification, Logical, *Vertices(Coordinates, true), Suffix));
    };
    AddArea(TEXT("01"), TEXT("dense"), TEXT("terrain-area-01"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_7X11_5","center_x_inches":36.25,"center_y_inches":37.8,"rotation_degrees":90.0)"),
        TEXT(R"(30.5,34.0 30.5,41.0 31.6,41.0 32.2,41.3 32.5,41.25 33.5,41.6 34.0,41.0 34.8,41.0 35.5,41.1 36.2,41.0 37.4,41.5
            38.5,41.0 42.0,41.0 42.0,34.0)"));
    AddArea(TEXT("02"), TEXT("light"), TEXT("logical-terrain-contact-icon-05"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_6X2","center_x_inches":7.05,"center_y_inches":33.85,"rotation_degrees":0.0)"),
        TEXT(R"(4.0,35.0 5.0,35.0 5.0,35.2 6.0,35.2 6.0,35.0 10.1,35.0 10.1,33.0 9.2,33.0 8.35,32.5 7.5,33.0 4.0,33.0)"));
    AddArea(TEXT("03"), TEXT("mixed"), TEXT("terrain-area-03"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_7X11_5","center_x_inches":10.75,"center_y_inches":49.2,"rotation_degrees":270.0)"),
        TEXT(R"(16.5,53.0 16.5,46.0 15.4,46.0 14.8,45.7 14.5,45.75 13.5,45.4 13.0,46.0 12.2,46.0 11.5,45.9 10.8,46.0 9.6,45.5
            8.5,46.0 5.0,46.0 5.0,53.0)"));
    AddArea(TEXT("04"), TEXT("dense"), TEXT("logical-terrain-contact-icon-05"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_6X4","center_x_inches":11.25,"center_y_inches":38.25,"rotation_degrees":90.0)"),
        TEXT(R"(9.0,35.0 9.0,41.0 10.3,41.0 11.0,41.5 11.7,41.1 12.0,41.3 12.2,41.0 13.0,41.0 13.0,38.3 13.2,38.2 13.1,37.8
            13.5,37.0 13.0,36.2 13.0,35.0)"));
    AddArea(TEXT("05"), TEXT("dense"), TEXT("terrain-area-05"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_6X2","center_x_inches":36.909919114702,"center_y_inches":48.498687710953,"rotation_degrees":29.459175)"),
        TEXT(R"(33.688691,48.0 34.559397341859,48.491803280029 34.461036685853,48.665944548401 35.331743027711,49.157747828431
            35.430103683717,48.983606560059 38.999999685336,51.00000000818 39.983606245395,49.258587324464
            39.199970537722,48.815964372437 38.705771787158,47.962578413483 37.719769756563,47.979898796387
            34.67229756006,46.258587316283)"));
    AddArea(TEXT("06"), TEXT("light"), TEXT("terrain-area-06"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_6X4","center_x_inches":30.328794010558,"center_y_inches":49.155892213533,"rotation_degrees":301.726041)"),
        TEXT(R"(30.533542,53.103433 33.688691748684,47.999999835612 32.5829478964,47.31638405673
            32.250476506278,46.522997155685 31.444732653854,46.495125229297 31.294732653924,46.16725330305
            30.966860727677,46.31725330298 30.286402972425,45.896566669822 28.866585585517,48.193111593797
            28.643885317559,48.172997154914 28.518599220387,48.565811861684 27.757683709603,49.035926300357
            27.762283173478,49.979313201333 27.131253223741,50.99999983421)"));
    AddArea(TEXT("07"), TEXT("mixed"), TEXT("terrain-area-07"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_8X11_5_POLYGON","center_x_inches":21.111837738284,"center_y_inches":33.017477667998,"rotation_degrees":10.01541)"),
        TEXT(R"(15.0,36.0 26.324751658779,37.999999966744 26.672577739952,36.030477939131 26.180197233049,35.943521418837
            16.883684831595,28.208868409838 16.391304324692,28.121911889545 16.008695635402,30.28838611992
            15.307619479795,31.383142816195 15.695652162346,32.060955944772)"));
    AddArea(TEXT("08"), TEXT("mixed"), TEXT("terrain-area-08"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_10X2_5","center_x_inches":22.0,"center_y_inches":42.8,"rotation_degrees":0.0)"),
        TEXT(R"(17.0,44.0 17.5,44.0 17.5,44.1 19.0,44.6 19.5,44.0 24.4,44.0 24.6,44.25 25.3,44.0 27.0,44.0 27.0,41.5
            24.15,41.5 23.85,41.2 22.85,41.0 22.5,41.5 17.0,41.5)"));
    AddArea(TEXT("09"), TEXT("mixed"), TEXT("terrain-area-09"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_10X2_5","center_x_inches":22.0,"center_y_inches":17.2,"rotation_degrees":180.0)"),
        TEXT(R"(27.0,16.0 26.5,16.0 26.5,15.9 25.0,15.4 24.5,16.0 19.6,16.0 19.4,15.75 18.7,16.0 17.0,16.0 17.0,18.5
            19.85,18.5 20.15,18.8 21.15,19.0 21.5,18.5 27.0,18.5)"));
    AddArea(TEXT("10"), TEXT("mixed"), TEXT("terrain-area-10"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_8X11_5_POLYGON","center_x_inches":22.888162261716,"center_y_inches":26.982522332002,"rotation_degrees":190.01541)"),
        TEXT(R"(29.0,24.0 17.675248341221,22.000000033256 17.327422260048,23.969522060869 17.819802766951,24.056478581163
            27.116315168405,31.791131590162 27.608695675308,31.878088110455 27.991304364598,29.71161388008
            28.692380520205,28.616857183805 28.304347837654,27.939044055228)"));
    AddArea(TEXT("11"), TEXT("light"), TEXT("terrain-area-11"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_6X4","center_x_inches":13.671205989442,"center_y_inches":10.844107786467,"rotation_degrees":121.726041)"),
        TEXT(R"(13.466458,6.896567 10.311308251316,12.000000164388 11.4170521036,12.68361594327
            11.749523493722,13.477002844315 12.555267346146,13.504874770703 12.705267346076,13.83274669695
            13.033139272323,13.68274669702 13.713597027575,14.103433330178 15.133414414483,11.806888406203
            15.356114682441,11.827002845086 15.481400779613,11.434188138316 16.242316290397,10.964073699643
            16.237716826522,10.020686798667 16.868746776259,9.00000016579)"));
    AddArea(TEXT("12"), TEXT("dense"), TEXT("terrain-area-12"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_6X2","center_x_inches":7.090080885298,"center_y_inches":11.501312289047,"rotation_degrees":209.459175)"),
        TEXT(R"(10.311309,12.0 9.440602658141,11.508196719971 9.538963314147,11.334055451599 8.668256972289,10.842252171569
            8.569896316283,11.016393439941 5.000000314664,8.99999999182 4.016393754605,10.741412675536
            4.800029462278,11.184035627563 5.294228212842,12.037421586517 6.280230243437,12.020101203613
            9.32770243994,13.741412683717)"));
    AddArea(TEXT("13"), TEXT("dense"), TEXT("logical-terrain-contact-icon-06"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_6X4","center_x_inches":32.75,"center_y_inches":21.75,"rotation_degrees":270.0)"),
        TEXT(R"(35.0,25.0 35.0,19.0 33.7,19.0 33.0,18.5 32.3,18.9 32.0,18.7 31.8,19.0 31.0,19.0 31.0,21.7 30.8,21.8 30.9,22.2
            30.5,23.0 31.0,23.8 31.0,25.0)"));
    AddArea(TEXT("14"), TEXT("mixed"), TEXT("terrain-area-14"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_7X11_5","center_x_inches":33.25,"center_y_inches":10.8,"rotation_degrees":90.0)"),
        TEXT(R"(27.5,7.0 27.5,14.0 28.6,14.0 29.2,14.3 29.5,14.25 30.5,14.6 31.0,14.0 31.8,14.0 32.5,14.1 33.2,14.0 34.4,14.5
            35.5,14.0 39.0,14.0 39.0,7.0)"));
    AddArea(TEXT("15"), TEXT("light"), TEXT("logical-terrain-contact-icon-06"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_6X2","center_x_inches":36.95,"center_y_inches":26.15,"rotation_degrees":180.0)"),
        TEXT(R"(40.0,25.0 39.0,25.0 39.0,24.8 38.0,24.8 38.0,25.0 33.9,25.0 33.9,27.0 34.8,27.0 35.65,27.5 36.5,27.0 40.0,27.0)"));
    AddArea(TEXT("16"), TEXT("dense"), TEXT("terrain-area-16"),
        TEXT(R"("footprint_template_id":"FOOTPRINT_7X11_5","center_x_inches":7.75,"center_y_inches":22.2,"rotation_degrees":270.0)"),
        TEXT(R"(13.5,26.0 13.5,19.0 12.4,19.0 11.8,18.7 11.5,18.75 10.5,18.4 10.0,19.0 9.2,19.0 8.5,18.9 7.8,19.0 6.6,18.5
            5.5,19.0 2.0,19.0 2.0,26.0)"));

    // Canonical decimal tokens from the public 49.5 Layout 1 preset.
    // Bounds: centre X/Y and width/depth. Each part contains kind, ID,
    // bottom centre X/Y/Z, width, depth, thickness or height, and rotation.
    const auto AddFeature = [&](const TCHAR* Suffix, const TCHAR* Classification, const TCHAR* Kind,
        const TCHAR* Archetype, const TCHAR* Coordinates, const TCHAR* Bounds, const TCHAR* Parts)
    {
        const FString Id = FString(TEXT("@layout-terrain-area-")) + Suffix;
        const FString Polygon = Vertices(Coordinates, false);
        const FString SourceId = FString::Printf(
            TEXT("@boardSource:terrain-feature-placement:terrain-area-%s:terrain-feature-preset-source:")
            TEXT("gw-11e-warhammer-event-companion-layouts-v1-3-2026-10:full-battlefield-layouts:terrain-archetype:%s:")
            TEXT("be19e97db9124271cae2dba2cdc8ef76992526b67c11505cf7c10c00435d36a7"), Suffix, Archetype);
        TArray<FString> Box, Rows, Walls, Floors, Volumes;
        FString(Bounds).ParseIntoArrayWS(Box);
        FString(Parts).ParseIntoArrayWS(Rows);
        if (Box.Num() != 4 || Rows.IsEmpty()) { return; }
        for (const FString& Part : Rows)
        {
            TArray<FString> V;
            Part.ParseIntoArray(V, TEXT(","));
            if (V.Num() != 9) { return; }
            const bool bFloor = V[0] == TEXT("floor");
            (bFloor ? Floors : Walls).Add(FString::Printf(TEXT(R"({"%s_id":"%s","center_x_inches":%s,"center_y_inches":%s,
                "bottom_z_inches":%s,"width_inches":%s,"depth_inches":%s,"rotation_degrees":%s,"%s":%s})"),
                *V[0], *V[1], *V[2], *V[3], *V[4], *V[5], *V[6], *V[8],
                bFloor ? TEXT("thickness_inches") : TEXT("height_inches"), *V[7]));
            Volumes.Add(FString::Printf(TEXT(R"({"volume_kind":"%s","volume_id":"%s",
                "bottom_center":{"x_inches":%s,"y_inches":%s,"z_inches":%s},"width_inches":%s,
                "depth_inches":%s,"rotation_degrees":%s,"height_inches":%s})"),
                *V[0], *V[1], *V[2], *V[3], *V[4], *V[5], *V[6], *V[8], *V[7]));
        }
        Features.Add(FString::Printf(TEXT(R"({"feature_id":"%s","classification":"%s","feature_kind":"%s",
            "footprint_center_x_inches":%s,"footprint_center_y_inches":%s,"footprint_width_inches":%s,"footprint_depth_inches":%s,
            "walls":[%s],"floors":[%s],"source_id":"%s","rules_footprint_polygon":[%s],
            "display_geometry":{"schema_version":"terrain-display-v1","coordinate_space":"battlefield_inches",
                "display_template_id":"event-companion-exact-%s","footprint_kind":"polygon","footprint_polygon":[%s]}})"),
            *Id, Classification, Kind, *Box[0], *Box[1], *Box[2], *Box[3], *FString::Join(Walls, TEXT(",")),
            *FString::Join(Floors, TEXT(",")), *SourceId, *Polygon, Archetype, *Polygon));
        FeaturesById.Add(FString::Printf(TEXT(R"("%s":{"entity_kind":"terrain_feature","terrain_feature_id":"%s","source_id":"%s",
            "classification":"%s","terrain_feature_kind":"%s","footprint":{@polygon,"vertices":[%s]},
            "volumes":[%s]})"), *Id, *Id, *SourceId, Classification, Kind, *Polygon, *FString::Join(Volumes, TEXT(","))));
    };
    const TCHAR* Ruins = TEXT("ruins");
    const TCHAR* Debris = TEXT("battlefield_debris_and_statuary");
    AddFeature(TEXT("01-component-01"), TEXT("dense"), Ruins, TEXT("ruins-ef"),
        TEXT(R"(30.85,34.4 36.85,34.4 36.85,38.9 30.85,38.9)"),
        TEXT("33.85 36.65 6.0 4.5"),
        TEXT(R"(floor,first-floor,32.62,36.17,3.0,3.5,3.5,0.12,0.0
            floor,ground-floor,32.62,36.17,0.0,3.5,3.5,0.12,0.0
            floor,second-floor,32.62,36.17,6.0,3.5,3.5,0.12,0.0
            wall,first-long-solid-wall,33.85,34.47,3.0,5.98,0.12,3.0,0.0
            wall,first-short-solid-wall,30.92,36.65,3.0,4.48,0.12,3.0,90.0
            wall,ground-long-solid-wall,33.85,34.47,0.0,5.98,0.12,3.0,0.0
            wall,ground-short-solid-wall,30.92,36.65,0.0,4.48,0.12,3.0,90.0
            wall,second-long-solid-wall,33.85,34.47,6.0,5.98,0.12,2.0,0.0
            wall,second-short-solid-wall,30.92,36.65,6.0,4.48,0.12,2.0,90.0)"));
    AddFeature(TEXT("01-component-02"), TEXT("dense"), Ruins, TEXT("ruins-gh"),
        TEXT(R"(41.6,40.55 38.6,40.55 38.6,34.55 41.6,34.55)"),
        TEXT("40.1 37.55 3.0 6.0"),
        TEXT(R"(floor,first-floor,40.1,38.78,3.0,2.96,3.5,0.12,180.0
            floor,ground-floor,40.1,38.78,0.0,2.96,3.5,0.12,180.0
            wall,first-long-solid-wall,40.1,40.48,3.0,2.98,0.12,2.0,180.0
            wall,first-short-solid-wall,41.53,37.55,3.0,5.98,0.12,2.0,270.0
            wall,ground-long-solid-wall,40.1,40.48,0.0,2.98,0.12,3.0,180.0
            wall,ground-short-solid-wall,41.53,37.55,0.0,5.98,0.12,3.0,270.0)"));
    AddFeature(TEXT("02-component-01"), TEXT("light"), Debris, TEXT("light-long-barricade"),
        TEXT(R"(4.7,33.45 9.5,33.45 9.5,34.45 4.7,34.45)"),
        TEXT("7.1 33.95 4.8 1.0"),
        TEXT(R"(wall,solid-body,7.1,33.95,0.0,4.78,0.98,2.0,0.0)"));
    AddFeature(TEXT("03-component-01"), TEXT("light"), Debris, TEXT("light-corner-ef"),
        TEXT(R"(8.375,46.425 8.375,48.275 7.7275,48.275 7.7275,47.0725 5.425,47.0725 5.425,46.425)"),
        TEXT("6.9 47.349999999999994 2.95 1.8500000000000014"),
        TEXT(R"(wall,long-solid-arm,8.05125,47.35,0.0,1.83,0.6275,2.0,90.0
            wall,short-solid-arm,6.9,46.74875,0.0,2.93,0.6275,2.0,180.0)"));
    AddFeature(TEXT("03-component-02"), TEXT("dense"), Ruins, TEXT("ruins-cd"),
        TEXT(R"(16.25,46.45 16.25,52.45 13.25,52.45 13.25,46.45)"),
        TEXT("14.75 49.45 3.0 6.0"),
        TEXT(R"(floor,first-floor,14.75,48.22,3.0,3.5,2.96,0.12,90.0
            floor,ground-floor,14.75,48.22,0.0,3.5,2.96,0.12,90.0
            wall,first-long-solid-wall,16.18,49.45,3.0,5.98,0.12,2.0,90.0
            wall,first-short-solid-wall,14.75,46.52,3.0,2.98,0.12,2.0,180.0
            wall,ground-long-solid-wall,16.18,49.45,0.0,5.98,0.12,3.0,90.0
            wall,ground-short-solid-wall,14.75,46.52,0.0,2.98,0.12,3.0,180.0)"));
    AddFeature(TEXT("04-component-01"), TEXT("dense"), Debris, TEXT("dense-downed-hovercraft"),
        TEXT(R"(12.4,35.875 12.4,40.125 11.0,40.125 11.0,35.875)"),
        TEXT("11.7 38.0 1.4000000000000004 4.25"),
        TEXT(R"(wall,solid-body,11.7,38.0,0.0,4.23,1.38,3.5,90.0)"));
    AddFeature(TEXT("04-component-02"), TEXT("dense"), Debris, TEXT("dense-tall-crates"),
        TEXT(R"(11.15,39.35 9.65,39.35 9.65,36.65 11.15,36.65)"),
        TEXT("10.4 38.0 1.5 2.700000000000003"),
        TEXT(R"(wall,solid-body,10.4,38.0,0.0,1.48,2.68,3.5,180.0)"));
    AddFeature(TEXT("05-component-01"), TEXT("dense"), Debris, TEXT("dense-long-pipes"),
        TEXT(R"(34.715832877152,46.283177480285 39.940070928302,49.233997160462 39.104005352252,50.714197941621 33.879767301102,47.763378261444)"),
        TEXT("36.909919114702 48.498687710953 6.0603036272 4.431020461336004"),
        TEXT(R"(wall,solid-body,36.909919114702,48.498687710953,0.0,5.98,1.68,3.5,29.459175)"));
    AddFeature(TEXT("06-component-01"), TEXT("light"), Debris, TEXT("light-corner-cd"),
        TEXT(R"(27.855818600511,50.68376413922 29.012706841695,48.812505312277 29.399717189994,49.051770834886 28.482094471419,50.536019313529 29.200827975403,50.980369569802 28.961562452795,51.367379918101)"),
        TEXT("28.6277678952525 50.089942615189 1.5438985894829997 2.554874605824004"),
        TEXT(R"(wall,long-solid-arm,28.627767895253,49.867767487053,0.0,2.18,0.43499999999999994,2.0,301.726041
            wall,short-solid-arm,28.528323287957,50.832066854511,0.0,1.28,0.43499999999999994,2.0,31.72604100000001)"));
    AddFeature(TEXT("06-component-02"), TEXT("light"), Debris, TEXT("light-corner-gh"),
        TEXT(R"(30.281734722766,46.569696083416 32.748394085553,48.094685128613 32.536736123246,48.437040436724 30.412432068569,47.123709353835 30.019352995712,47.759512068898 29.676997687601,47.54785410659)"),
        TEXT("31.212695886577002 47.50336826007 3.071396397952004 1.867344353307999"),
        TEXT(R"(wall,long-solid-arm,31.409235423006,47.50336826007,0.0,2.88,0.38249999999999995,2.0,31.72604100000001
            wall,short-solid-arm,30.150543859239,47.164604076157,0.0,1.13,0.38249999999999995,2.0,121.72604100000001)"));
    AddFeature(TEXT("07-component-01"), TEXT("light"), Debris, TEXT("light-corner-ab"),
        TEXT(R"(26.227457836741,37.896259401279 24.60260216396,37.609302884311 24.703036944898,37.040603398837 25.759193132206,37.227125134866 25.954410520265,36.121730896868 26.523110005738,36.222165677807)"),
        TEXT("25.562856084849003 37.0089951490735 1.9205078417780008 1.774528504411002"),
        TEXT(R"(wall,long-solid-arm,25.46524739082,37.468431400058,0.0,1.63,0.5574999999999999,2.0,190.01541
            wall,short-solid-arm,26.090934178503,37.008995149073,0.0,1.68,0.5574999999999999,2.0,280.01541)"));
    AddFeature(TEXT("07-component-02"), TEXT("dense"), Ruins, TEXT("ruins-ab"),
        TEXT(R"(15.547509189039,35.870192783037 16.065558187104,31.903881494748 20.527658386429,32.486686617571 20.009609388363,36.45299790586)"),
        TEXT("18.037583787734 34.178439700304 4.98014919739 4.549116411112003"),
        TEXT(R"(floor,first-floor,17.53183861575,34.344336719613,3.0,3.5,3.5,0.12,277.44140799999997
            floor,ground-floor,17.53183861575,34.344336719613,0.0,3.5,3.5,0.12,277.44140799999997
            floor,second-floor,17.53183861575,34.344336719613,6.0,3.5,3.5,0.12,277.44140799999997
            wall,first-long-solid-wall,15.875944135617,33.896102996359,3.0,3.98,0.12,3.0,277.44140799999997
            wall,first-short-solid-wall,17.787625146168,36.092184896903,3.0,4.48,0.12,3.0,7.441407999999967
            wall,ground-long-solid-wall,15.875944135617,33.896102996359,0.0,3.98,0.12,3.0,277.44140799999997
            wall,ground-short-solid-wall,17.787625146168,36.092184896903,0.0,4.48,0.12,3.0,7.441407999999967
            wall,second-long-solid-wall,15.875944135617,33.896102996359,6.0,3.98,0.12,2.0,277.44140799999997
            wall,second-short-solid-wall,17.787625146168,36.092184896903,6.0,4.48,0.12,2.0,7.441407999999967)"));
    AddFeature(TEXT("08-component-01"), TEXT("dense"), Debris, TEXT("dense-industrial-crates"),
        TEXT(R"(23.638441483158,43.472690103977 20.188473349405,43.457861884666 20.196854516842,41.507879896023 23.646822650595,41.522708115334)"),
        TEXT("21.917648 42.490285 3.4583493011899975 1.9648102079540024"),
        TEXT(R"(wall,solid-body,21.917648,42.490285,0.0,3.43,1.93,3.5,180.24626)"));
    AddFeature(TEXT("08-component-02"), TEXT("light"), Debris, TEXT("light-end-barricade"),
        TEXT(R"(26.952604564347,43.306642787649 23.452636892424,43.291599666609 23.458009435653,42.041611212351 26.957977107576,42.056654333391)"),
        TEXT("25.205306999999998 42.674127 3.5053402151519997 1.2650315752979964"),
        TEXT(R"(wall,solid-body,25.205307,42.674127,0.0,3.48,1.23,2.0,180.24626)"));
    AddFeature(TEXT("08-component-03"), TEXT("light"), Debris, TEXT("light-end-barricade"),
        TEXT(R"(20.659368564347,43.293118787649 17.159400892424,43.278075666609 17.164773435653,42.028087212351 20.664741107576,42.043130333391)"),
        TEXT("18.912070999999997 42.660602999999995 3.5053402151519997 1.2650315752980035"),
        TEXT(R"(wall,solid-body,18.912071,42.660603,0.0,3.48,1.23,2.0,180.24626)"));
    AddFeature(TEXT("09-component-01"), TEXT("dense"), Debris, TEXT("dense-industrial-crates"),
        TEXT(R"(23.698067483158,18.032274103977 20.248099349405,18.017445884666 20.256480516842,16.067463896023 23.706448650595,16.082292115334)"),
        TEXT("21.977274 17.049869 3.458349301190001 1.9648102079539989"),
        TEXT(R"(wall,solid-body,21.977274,17.049869,0.0,3.43,1.93,3.5,180.24626)"));
    AddFeature(TEXT("09-component-02"), TEXT("light"), Debris, TEXT("light-end-barricade"),
        TEXT(R"(20.683563564347,17.887981787649 17.183595892424,17.872938666609 17.188968435653,16.622950212351 20.688936107576,16.637993333391)"),
        TEXT("18.936266000000003 17.255466 3.5053402151519997 1.265031575298"),
        TEXT(R"(wall,solid-body,18.936266,17.255466,0.0,3.48,1.23,2.0,180.24626)"));
    AddFeature(TEXT("09-component-03"), TEXT("light"), Debris, TEXT("light-end-barricade"),
        TEXT(R"(26.976799564347,17.901505787649 23.476831892424,17.886462666609 23.482204435653,16.636474212351 26.982172107576,16.651517333391)"),
        TEXT("25.229502 17.268990000000002 3.5053402151520032 1.265031575298"),
        TEXT(R"(wall,solid-body,25.229502,17.26899,0.0,3.48,1.23,2.0,180.24626)"));
    AddFeature(TEXT("10-component-01"), TEXT("light"), Debris, TEXT("light-corner-ab"),
        TEXT(R"(17.717905497372,22.04410176344 19.34276118017,22.331058223689 19.242326419083,22.899757712669 18.186170225264,22.713236013506 17.990952875792,23.818630258319 17.422253386812,23.718195497232)"),
        TEXT("18.382507283491 22.9313660108795 1.9205077933580021 1.774528494879"),
        TEXT(R"(wall,long-solid-arm,18.480115958228,22.471929738054,0.0,1.63,0.5574999999999999,2.0,10.01540799999998
            wall,short-solid-arm,17.854429186582,22.93136601088,0.0,1.68,0.5574999999999999,2.0,100.01540799999998)"));
    AddFeature(TEXT("10-component-02"), TEXT("dense"), Ruins, TEXT("ruins-ab"),
        TEXT(R"(28.435947221871,24.172601717563 27.883448713559,28.13426114239 23.42658186063,27.51270032054 23.979080368942,23.551040895713)"),
        TEXT("25.9312645412505 25.8426510190515 5.009365361240999 4.583220246676998"),
        TEXT(R"(floor,first-floor,26.438432336458,25.681155423121,3.0,3.5,3.5,0.12,97.93934100000001
            floor,ground-floor,26.438432336458,25.681155423121,0.0,3.5,3.5,0.12,97.93934100000001
            floor,second-floor,26.438432336458,25.681155423121,6.0,3.5,3.5,0.12,97.93934100000001
            wall,first-long-solid-wall,28.090368927781,26.143762706081,3.0,3.98,0.12,3.0,97.93934100000001
            wall,first-short-solid-wall,26.19784507151,23.931150346573,3.0,4.48,0.12,3.0,187.939341
            wall,ground-long-solid-wall,28.090368927781,26.143762706081,0.0,3.98,0.12,3.0,97.93934100000001
            wall,ground-short-solid-wall,26.19784507151,23.931150346573,0.0,4.48,0.12,3.0,187.939341
            wall,second-long-solid-wall,28.090368927781,26.143762706081,6.0,3.98,0.12,2.0,97.93934100000001
            wall,second-short-solid-wall,26.19784507151,23.931150346573,6.0,4.48,0.12,2.0,187.939341)"));
    AddFeature(TEXT("11-component-01"), TEXT("light"), Debris, TEXT("light-corner-cd"),
        TEXT(R"(16.144181399489,9.31623586078 14.987293158305,11.187494687723 14.600282810006,10.948229165114 15.517905528581,9.463980686471 14.799172024597,9.019630430198 15.038437547205,8.632620081899)"),
        TEXT("15.3722321047475 9.910057384811001 1.5438985894829997 2.554874605823999"),
        TEXT(R"(wall,long-solid-arm,15.372232104747,10.132232512947,0.0,2.18,0.43499999999999994,2.0,121.726041
            wall,short-solid-arm,15.471676712043,9.167933145489,0.0,1.28,0.43499999999999994,2.0,211.726041)"));
    AddFeature(TEXT("11-component-02"), TEXT("light"), Debris, TEXT("light-corner-gh"),
        TEXT(R"(13.718265277234,13.430303916584 11.251605914447,11.905314871387 11.463263876754,11.562959563276 13.587567931431,12.876290646165 13.980647004288,12.240487931102 14.323002312399,12.45214589341)"),
        TEXT("12.787304113423 12.496631739929999 3.0713963979520003 1.8673443533080007"),
        TEXT(R"(wall,long-solid-arm,12.590764576994,12.49663173993,0.0,2.88,0.38249999999999995,2.0,211.726041
            wall,short-solid-arm,13.849456140761,12.835395923843,0.0,1.13,0.38249999999999995,2.0,301.726041)"));
    AddFeature(TEXT("12-component-01"), TEXT("dense"), Debris, TEXT("dense-long-pipes"),
        TEXT(R"(9.284167122848,13.716822519715 4.059929071698,10.766002839538 4.895994647748,9.285802058379 10.120232698898,12.236621738556)"),
        TEXT("7.090080885298001 11.501312289047 6.060303627200001 4.431020461336001"),
        TEXT(R"(wall,solid-body,7.090080885298,11.501312289047,0.0,5.98,1.68,3.5,209.459175)"));
    AddFeature(TEXT("13-component-01"), TEXT("dense"), Debris, TEXT("dense-downed-hovercraft"),
        TEXT(R"(31.6,24.125 31.6,19.875 33.0,19.875 33.0,24.125)"),
        TEXT("32.3 22.0 1.3999999999999986 4.25"),
        TEXT(R"(wall,solid-body,32.3,22.0,0.0,4.23,1.38,3.5,270.0)"));
    AddFeature(TEXT("13-component-02"), TEXT("dense"), Debris, TEXT("dense-tall-crates"),
        TEXT(R"(32.85,20.65 34.35,20.65 34.35,23.35 32.85,23.35)"),
        TEXT("33.6 22.0 1.5 2.700000000000003"),
        TEXT(R"(wall,solid-body,33.6,22.0,0.0,1.48,2.68,3.5,0.0)"));
    AddFeature(TEXT("14-component-01"), TEXT("light"), Debris, TEXT("light-corner-ef"),
        TEXT(R"(35.625,13.575 35.625,11.725 36.2725,11.725 36.2725,12.9275 38.575,12.9275 38.575,13.575)"),
        TEXT("37.1 12.649999999999999 2.950000000000003 1.8499999999999996"),
        TEXT(R"(wall,long-solid-arm,35.94875,12.65,0.0,1.83,0.6275,2.0,270.0
            wall,short-solid-arm,37.1,13.25125,0.0,2.93,0.6275,2.0,0.0)"));
    AddFeature(TEXT("14-component-02"), TEXT("dense"), Ruins, TEXT("ruins-cd"),
        TEXT(R"(27.75,13.55 27.75,7.55 30.75,7.55 30.75,13.55)"),
        TEXT("29.25 10.55 3.0 6.000000000000001"),
        TEXT(R"(floor,first-floor,29.25,11.78,3.0,3.5,2.96,0.12,270.0
            floor,ground-floor,29.25,11.78,0.0,3.5,2.96,0.12,270.0
            wall,first-long-solid-wall,27.82,10.55,3.0,5.98,0.12,2.0,270.0
            wall,first-short-solid-wall,29.25,13.48,3.0,2.98,0.12,2.0,0.0
            wall,ground-long-solid-wall,27.82,10.55,0.0,5.98,0.12,3.0,270.0
            wall,ground-short-solid-wall,29.25,13.48,0.0,2.98,0.12,3.0,0.0)"));
    AddFeature(TEXT("15-component-01"), TEXT("light"), Debris, TEXT("light-long-barricade"),
        TEXT(R"(39.3,26.55 34.5,26.55 34.5,25.55 39.3,25.55)"),
        TEXT("36.9 26.05 4.799999999999997 1.0"),
        TEXT(R"(wall,solid-body,36.9,26.05,0.0,4.78,0.98,2.0,180.0)"));
    AddFeature(TEXT("16-component-01"), TEXT("dense"), Ruins, TEXT("ruins-ef"),
        TEXT(R"(13.2,25.6 7.2,25.6 7.2,21.1 13.2,21.1)"),
        TEXT("10.2 23.35 5.999999999999999 4.5"),
        TEXT(R"(floor,first-floor,11.43,23.83,3.0,3.5,3.5,0.12,180.0
            floor,ground-floor,11.43,23.83,0.0,3.5,3.5,0.12,180.0
            floor,second-floor,11.43,23.83,6.0,3.5,3.5,0.12,180.0
            wall,first-long-solid-wall,10.2,25.53,3.0,5.98,0.12,3.0,180.0
            wall,first-short-solid-wall,13.13,23.35,3.0,4.48,0.12,3.0,270.0
            wall,ground-long-solid-wall,10.2,25.53,0.0,5.98,0.12,3.0,180.0
            wall,ground-short-solid-wall,13.13,23.35,0.0,4.48,0.12,3.0,270.0
            wall,second-long-solid-wall,10.2,25.53,6.0,5.98,0.12,2.0,180.0
            wall,second-short-solid-wall,13.13,23.35,6.0,4.48,0.12,2.0,270.0)"));
    AddFeature(TEXT("16-component-02"), TEXT("dense"), Ruins, TEXT("ruins-gh"),
        TEXT(R"(2.35,19.45 5.35,19.45 5.35,25.45 2.35,25.45)"),
        TEXT("3.8499999999999996 22.45 2.9999999999999996 6.0"),
        TEXT(R"(floor,first-floor,3.85,21.22,3.0,2.96,3.5,0.12,0.0
            floor,ground-floor,3.85,21.22,0.0,2.96,3.5,0.12,0.0
            wall,first-long-solid-wall,3.85,19.52,3.0,2.98,0.12,2.0,0.0
            wall,first-short-solid-wall,2.42,22.45,3.0,5.98,0.12,2.0,90.0
            wall,ground-long-solid-wall,3.85,19.52,0.0,2.98,0.12,3.0,0.0
            wall,ground-short-solid-wall,2.42,22.45,0.0,5.98,0.12,3.0,90.0)"));

    const FString State = FString::Printf(TEXT(R"("terrain_features":[%s])"), *FString::Join(Features, TEXT(",")));
    Body.ReplaceInline(TEXT("@missionBoard"), *FString::Printf(TEXT(R"("objective_markers":[%s],"objective_terrain_areas":[%s],"terrain_areas":[%s],%s)"),
        *FString::Join(Markers, TEXT(",")), *FString::Join(Links, TEXT(",")), *FString::Join(Areas, TEXT(",")), *State));
    Body.ReplaceInline(TEXT("@stateBoard"), *State);
    Body.ReplaceInline(TEXT("@authorityBoard"), *FString::Printf(
        TEXT(R"("objectives_by_id":{%s},"terrain_areas_by_id":{%s},"terrain_features_by_id":{%s})"),
        *FString::Join(ObjectivesById, TEXT(",")), *FString::Join(AreasById, TEXT(",")), *FString::Join(FeaturesById, TEXT(","))));
    Body.ReplaceInline(TEXT("@polygon"), TEXT(R"("kind":"polygon","center":null,"rotation_degrees":0.0,
        "radius_inches":null,"length_inches":null,"width_inches":null)"));
    Body.ReplaceInline(TEXT("@boardSource"), TEXT("gw-11e-event-companion-layouts-v14-")
        TEXT("a71bb5889d3b254ce8e76aaee99f0a4fca9b1fe651d5fe8798ad505de135114c:battlefield-layout:@boardKey"));
    Body.ReplaceInline(TEXT("@boardKey"), TEXT("gw_event_companion_v1_take_and_hold_vs_purge_the_foe_layout_1"));
}

FString SequencingDecision(EStage Stage)
{
    const bool bRoundTwo = Stage == EStage::RoundTwoOrder;
    FString Body = TEXT(R"("pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-b","decision_type":"resolve_sequencing_order",
        "is_parameterized":false,"payload":{"eligible_tier":2,"previously_selected_participant_ids":[],"secret":false,
            "sequencing_model":"select_next_participant","sequencing_source_rule_id":"gw-11e-core-sequencing:rules-sequencing",
            "participants":[{@mandatory,"participant_id":"@commander","source_rule_id":"@grant",
                "payload":{"battle_round":@round,"source_model_id":"army-beta:defender:000001148:belakor-epic-hero:001"}},
                {@mandatory,"participant_id":"@shadow","source_rule_id":"@ir:6","payload":null}],
            "sequencing_conflict":{"active_player_id":"player-a","player_ids":["player-a","player-b"],
                "game_id":"game-test","conflict_id":"@batch","sequence_exception_source_id":null,"timing_window":@timing}},
        "options":[{"option_id":"next:@commander","label":"@commander","payload":{@choice,"selected_participant_id":"@commander"}},
            {"option_id":"next:@shadow","label":"@shadow","payload":{@choice,"selected_participant_id":"@shadow"}}],
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"finite",
            "interaction_kind":"ordered_sequencing","proposal_kind":null,"required_inputs":["ordered_options"],
            "selected_entity_ids":[],"display_hints":{"confirm_label":"Confirm Order","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"ordered_sequencing",
                "required_inputs":["ordered_options"],"proposal_schema_ref":null,"display_label":"Confirm Order"}],
            "constraints":{"candidate_option_ids":["next:@commander","next:@shadow"],"entity_kinds":[],
                "placement_kinds":[],"submission_schema_ref":"finite-submission.schema.json",
                "proposal_schema_ref":null,"minimum_selections":null,"maximum_selections":null,"exact_model_count":null,
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                "must_preserve_coherency":null}}}}})");
    Body.ReplaceInline(TEXT("@mandatory"), TEXT(R"("player_id":"player-b","origin":"player","requirement":"mandatory","label":null,"secret":false)"));
    Body.ReplaceInline(TEXT("@choice"), TEXT(R"("deciding_player_id":"player-b","previously_selected_participant_ids":[],
        "remaining_participant_ids":["@commander","@shadow"],"sequencing_conflict_id":"@batch","timing_window":@timing)"));
    Body.ReplaceInline(TEXT("@commander"), TEXT("@grant:player-b:army-beta:defender:000001148:belakor-epic-hero:001:round:@round"));
    Body.ReplaceInline(TEXT("@shadow"), TEXT("@ir:6:@package:catalog-ability:000001148:000001148:shadow-form:army-beta:defender"));
    Body.ReplaceInline(TEXT("@batch"), TEXT("timing-batch:battle-round-start:game-test:@round:generation-0:tier-2"));
    Body.ReplaceInline(TEXT("@timing"), TEXT(R"({"game_id":"game-test","battle_round":@round,"phase":null,
        "active_player_id":"player-a","trigger_event_id":null,"window_id":"view-window-@window",
        "descriptor":{"descriptor_id":"timing-window:game-test:round-0@round:battle-round:start:descriptor",
        "phase":null,"trigger_kind":"start_battle_round","source_step":"battle_round",
        "source_rule_id":"core-rules-lifecycle-timing","metadata":null}})"));
    Body.ReplaceInline(TEXT("@round"), bRoundTwo ? TEXT("2") : TEXT("1"));
    return Body;
}

FString OpportunityInteraction(const TCHAR* Candidates)
{
    FString Body = TEXT(R"("interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"finite",
            "interaction_kind":"opportunity_window","proposal_kind":null,"required_inputs":["selected_option"],
            "selected_entity_ids":[],"display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Resolve Opportunity"}],
            "constraints":{"candidate_option_ids":[@candidates],"entity_kinds":[],
                "placement_kinds":[],"submission_schema_ref":"finite-submission.schema.json",
                "proposal_schema_ref":null,"minimum_selections":1,"maximum_selections":1,"exact_model_count":null,
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                "must_preserve_coherency":null}})");
    Body.ReplaceInline(TEXT("@candidates"), Candidates);
    return Body;
}

// Public ability and clause identities from Core 49.5.0's December monster-mash catalog.
// B can select one of these three options after either order.
FString FormDecision()
{
    FString Body = TEXT(R"json("pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-b","decision_type":"select_faction_rule_battle_round_option",
        "is_parameterized":false,"payload":{@common,"game_id":"game-test","active_player_id":"player-a","player_id":"player-b",
            "phase":"command","catalog_record_id":"@record:shadow-form","source_ability_id":"000001148:shadow-form",
            "source_rule_id":"@ir:6","source_rule_ir_hash":"5061a93bfa9c482434bea1aefad6416d637ba56aafb6e5d43720dad13adb1690",
            "available_shadow_form_source_ids":["@ir:8","@ir:9","@ir:10"]},
        "options":[{"option_id":"@wreathed","label":"Wreathed in Shadows (Aura, Psychic)","payload":{@common,
            "selected_ability_id":"000001148:wreathed-in-shadows-aura-psychic","selected_shadow_form_source_id":"@ir:8",
            "selected_catalog_record_id":"@record:wreathed-in-shadows-aura-psychic:belakor-wreathed-in-shadows-shadow-legion",
            "selected_shadow_form_rule_ir_hash":"327588bd760fce4351ec1f1098482c69f9ab88ff50e981ff03ccb30041626456"}},
            {"option_id":"@pall","label":"Pall of Despair (Aura, Psychic)","payload":{@common,
            "selected_ability_id":"000001148:pall-of-despair-aura-psychic","selected_shadow_form_source_id":"@ir:9",
            "selected_catalog_record_id":"@record:pall-of-despair-aura-psychic:belakor-pall-of-despair-02-failed-battle-shock-heal",
            "selected_shadow_form_rule_ir_hash":"c0e8975676f7e78c641bc730fa6f4f0262e110e94d0e6c90558bba4e7d73397a"}},
            {"option_id":"@lord","label":"Shadow Lord (Aura, Psychic)","payload":{@common,
            "selected_ability_id":"000001148:shadow-lord-aura-psychic","selected_shadow_form_source_id":"@ir:10",
            "selected_catalog_record_id":"@record:shadow-lord-aura-psychic:belakor-shadow-lord-shadow-legion",
            "selected_shadow_form_rule_ir_hash":"191ed42d21ac8314e407ce1112a924f337a68e146ad5bcb295c68085bafb3580"}}],
        @interaction}}})json");
    Body.ReplaceInline(TEXT("@interaction"), *OpportunityInteraction(TEXT(R"("@wreathed","@pall","@lord")")));
    Body.ReplaceInline(TEXT("@common"), TEXT(R"("submission_kind":"catalog_shadow_form_selection",
        "hook_id":"catalog-ir:shadow-form-choice","battle_round":@battleRound,"source_unit_instance_id":"army-beta:defender")"));
    Body.ReplaceInline(TEXT("@record"), TEXT("@package:catalog-ability:000001148:000001148"));
    Body.ReplaceInline(TEXT("@wreathed"), TEXT("catalog-shadow-form:08a0b31ed26719ce"));
    Body.ReplaceInline(TEXT("@pall"), TEXT("catalog-shadow-form:0a79fd4936eced08"));
    Body.ReplaceInline(TEXT("@lord"), TEXT("catalog-shadow-form:201675cb390e5562"));
    return Body;
}

FString UnitInteraction(const TCHAR* Candidates)
{
    return FString::Printf(TEXT(R"("interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"finite",
            "interaction_kind":"entity_selection","proposal_kind":null,"required_inputs":["selected_entities"],
            "selected_entity_ids":[],"display_hints":{"confirm_label":"Confirm Selection","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"entity_selection",
                "required_inputs":["selected_entities"],"proposal_schema_ref":null,"display_label":"Confirm Selection"}],
            "constraints":{"candidate_option_ids":[%s],"entity_kinds":["unit"],
                "placement_kinds":[],"submission_schema_ref":"finite-submission.schema.json",
                "proposal_schema_ref":null,"minimum_selections":1,"maximum_selections":1,"exact_model_count":null,
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                "must_preserve_coherency":null}})"), Candidates);
}

FString DefenderMovementDecision()
{
    FString Body = TEXT(R"("primary_mission_progress_state":{"markers":[],"condemned_selections":[],"consecration_designations":[]},
        "public_stratagem_use_records":[],"pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-b","decision_type":"select_movement_unit",
        "is_parameterized":false,"payload":{"game_id":"game-test","active_player_id":"player-b","battle_round":1,
            "phase":"movement","source_rule_id":"gw-11e-core-rules:movement-phase:move-units-step"},
        "options":[{"option_id":"army-beta:defender","label":"Be'lakor","payload":{
            "unit_instance_id":"army-beta:defender","unit_location":"battlefield","model_instance_ids":["army-beta:defender:000001148:belakor-epic-hero:001"],
            "component_unit_instance_ids":["army-beta:defender"]}}],
        @interaction}}})");
    Body.ReplaceInline(TEXT("@interaction"), *UnitInteraction(TEXT(R"("army-beta:defender")")));
    return Body;
}

FString MovementDecision()
{
    FString Body = TEXT(R"("pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-a","decision_type":"select_movement_unit",
        "is_parameterized":false,"payload":{"game_id":"game-test","active_player_id":"player-a","battle_round":@battleRound,
            "phase":"movement","source_rule_id":"gw-11e-core-rules:movement-phase:move-units-step"},
        "options":[{"option_id":"@group","label":"Daemonettes + Infernal Enrapturess","payload":{
            "unit_instance_id":"@group","unit_location":"battlefield","model_instance_ids":[@guards,"army-alpha:leader:000001589:infernal-enrapturess:001"],
            "component_unit_instance_ids":["army-alpha:guard","army-alpha:leader"]}}],
        @interaction}}})");
    Body.ReplaceInline(TEXT("@interaction"), *UnitInteraction(TEXT(R"("@group")")));
    return Body;
}

FString SelectedUnitInteraction(const TCHAR* Candidates)
{
    return FString::Printf(TEXT(R"("interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"finite",
            "interaction_kind":"finite_option_list","proposal_kind":null,"required_inputs":["selected_option"],
            "selected_entity_ids":["@group"],"display_hints":{"confirm_label":"Confirm Option","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"finite_option_list",
                "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Confirm Option"}],
            "constraints":{"candidate_option_ids":[%s],"entity_kinds":[],
                "placement_kinds":[],"submission_schema_ref":"finite-submission.schema.json",
                "proposal_schema_ref":null,"minimum_selections":1,"maximum_selections":1,"exact_model_count":null,
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                "must_preserve_coherency":null}})"), Candidates);
}

FString DefenderActionDecision()
{
    FString Body = TEXT(R"("primary_mission_progress_state":{"markers":[],"condemned_selections":[],"consecration_designations":[]},
        "public_stratagem_use_records":[],"pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-b","decision_type":"select_movement_action",
        "is_parameterized":false,"payload":{"game_id":"game-test","active_player_id":"player-b","battle_round":1,
            "phase":"movement","source_rule_id":"gw-11e-core-rules:movement-phase:move-units-step","unit_instance_id":"@group"},
        "options":[{"option_id":"advance","label":"Advance","payload":{"movement_phase_action":"advance",
                "unit_instance_id":"@group","movement_mode":"advance"}},
            {"option_id":"advance:fly_take_to_skies","label":"Advance - Take To Skies","payload":{
                "movement_phase_action":"advance","unit_instance_id":"@group","movement_mode":"fly_take_to_skies"}},
            {"option_id":"normal_move","label":"Normal Move","payload":{"movement_phase_action":"normal_move",
                "unit_instance_id":"@group","movement_mode":"normal"}},
            {"option_id":"normal_move:fly_take_to_skies","label":"Normal Move - Take To Skies","payload":{
                "movement_phase_action":"normal_move","unit_instance_id":"@group","movement_mode":"fly_take_to_skies"}},
            {"option_id":"remain_stationary","label":"Remain Stationary","payload":{"movement_phase_action":"remain_stationary",
                "unit_instance_id":"@group","model_movements":[],"movement_inches":0,"witness":null}}],
        @interaction}}})");
    Body.ReplaceInline(TEXT("@interaction"), *SelectedUnitInteraction(
        TEXT(R"("advance","advance:fly_take_to_skies","normal_move","normal_move:fly_take_to_skies","remain_stationary")")));
    Body.ReplaceInline(TEXT("@group"), TEXT("army-beta:defender"));
    return Body;
}

FString ActionDecision()
{
    FString Body = TEXT(R"("pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-a","decision_type":"select_movement_action",
        "is_parameterized":false,"payload":{"game_id":"game-test","active_player_id":"player-a","battle_round":1,
            "phase":"movement","source_rule_id":"gw-11e-core-rules:movement-phase:move-units-step","unit_instance_id":"@group"},
        "options":[{"option_id":"advance","label":"Advance","payload":{"movement_phase_action":"advance",
                "unit_instance_id":"@group","movement_mode":"advance"}},
            {"option_id":"normal_move","label":"Normal Move","payload":{"movement_phase_action":"normal_move",
                "unit_instance_id":"@group","movement_mode":"normal"}},
            {"option_id":"remain_stationary","label":"Remain Stationary","payload":{"movement_phase_action":"remain_stationary",
                "unit_instance_id":"@group","model_movements":[],"movement_inches":0,"witness":null}}],
        @interaction}}})");
    Body.ReplaceInline(TEXT("@interaction"), *SelectedUnitInteraction(TEXT(R"("advance","normal_move","remain_stationary")")));
    return Body;
}

// Reuse the opening Fire Overwatch control from LiveCoreSessionTests. Keep
// its full interaction, catalog and all proposal copies, never its Scout board.
FString OverwatchDecision(FAutomationTestBase& Test, bool bDefenderTurn = false)
{
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreOverwatchTest::Build(Test, Root, TEXT("game-test"))) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    auto Reaction = MakeShared<FJsonObject>();
    if (bDefenderTurn)
    {
        // Build shares the issued proposal between the decision, handler and projection.
        const auto Decision = View->GetObjectField(TEXT("pending_decision"));
        const auto Payload = Decision->GetObjectField(TEXT("payload"));
        const auto Proposal = Payload->GetObjectField(TEXT("proposal_request"));
        const auto Context = Proposal->GetObjectField(TEXT("context"));
        const auto Window = Payload->GetObjectField(TEXT("reaction_window"));
        Decision->SetStringField(TEXT("actor_id"), TEXT("player-a"));
        Proposal->SetStringField(TEXT("actor_id"), TEXT("player-a"));
        Context->SetStringField(TEXT("player_id"), TEXT("player-a"));
        Context->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        Window->SetArrayField(TEXT("eligible_player_ids"), {MakeShared<FJsonValueString>(TEXT("player-a"))});
        Window->GetObjectField(TEXT("timing_window"))->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        auto Progress = MakeShared<FJsonObject>();
        for (const TCHAR* Key : {TEXT("markers"), TEXT("condemned_selections"), TEXT("consecration_designations")})
        { Progress->SetArrayField(Key, {}); }
        Reaction->SetObjectField(TEXT("primary_mission_progress_state"), Progress);
    }
    Reaction->SetArrayField(TEXT("public_stratagem_use_records"), {});
    for (const TCHAR* Key : {TEXT("pending_decision"), TEXT("pending_proposal")})
    { Reaction->SetObjectField(Key, View->GetObjectField(Key)); }
    FString Body;
    const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Body);
    if (!FJsonSerializer::Serialize(Reaction, Writer)) { return {}; }
    Body.ReplaceInline(TEXT("viewer-B:Rx.41"), TEXT("view-request-@request"));
    Body.ReplaceInline(TEXT("window-1"), TEXT("view-window-@reaction"));
    Body.ReplaceInline(*(TEXT("view-record-") + FString::ChrN(64, 'e')), TEXT("view-record-@record"));
    // The other decision builders also close the projection and its envelope.
    return Body.Mid(1) + TEXT("}");
}

// Minimal synthetic definition. No rules text or executable effect clauses.
constexpr auto DraughtEffect = TEXT(R"({"requires_own_turn":true,"rule_ir":{
    "ir_hash":"20be2391a5ab34d5236ec55f9494892dab95248a88035328f8071ca88f0753d6"}})");

FString ShootingWindowDecision()
{
    FString Body = TEXT(R"("public_stratagem_use_records":[],"pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-a","decision_type":"use_stratagem",
        "is_parameterized":false,"payload":{"finite":true,"stratagem_context":@context},
        "options":[{"option_id":"decline_stratagem_window","label":"Decline Stratagem Window",
            "payload":{"submission_kind":"decline_stratagem_window"}},
            {"option_id":"@use","label":"Draught of Terror","payload":{"submission_kind":"use_stratagem",
            "context":@context,"effect_selection":null,"target_binding":{"target_kind":"friendly_unit",
                "target_player_id":"player-a","target_unit_instance_id":"@group"},
            "catalog_record":{"record_id":"view-record-@record","availability_kind":"detachment",
                "detachment_id":"daemonic-incursion","disabled":false,"definition":{
                "stratagem_id":"000008437004","source_id":"phase17f:phase17e:stratagem:chaos-daemons:daemonic-incursion:000008437004",
                "name":"Draught of Terror","command_point_cost":1,"category":"battle_tactic","handler_id":"generic:rule-ir",
                "eligible_roll_types":[],"when_descriptor":"","target_descriptor":"","effect_descriptor":"",
                "restrictions_descriptor":"","restriction_policy":{},
                "timing":{"phase":"shooting","trigger_kind":"during_phase","timing_window_id":null},
                "target_spec":{"enumerable":true,"target_kind":"friendly_unit","target_policy_id":"not_selected_to_shoot_unit",
                    "required_faction_keywords":["LEGIONES DAEMONICA"],"required_keywords":[],"required_keywords_any":[],
                    "excluded_keywords":[],"excluded_faction_keywords":[]},
                "effect_payload":@effect}}}}],
        @interaction}}})");
    Body.ReplaceInline(TEXT("@effect"), DraughtEffect);
    Body.ReplaceInline(TEXT("@context"), TEXT(R"({"game_id":"game-test","player_id":"player-a","active_player_id":"player-a",
        "battle_round":1,"phase":"shooting","trigger_kind":"during_phase","timing_window_id":"view-window-@draughtWindow",
        "trigger_payload":{"selected_unit_instance_ids":[],"shot_unit_instance_ids":[],"skipped_unit_instance_ids":[]}})"));
    Body.ReplaceInline(TEXT("@interaction"), *OpportunityInteraction(TEXT(R"("decline_stratagem_window","@use")")));
    Body.ReplaceInline(TEXT("@use"), TEXT("use-stratagem:000008437004:target:@group"));
    return Body;
}

// Charge is another finite opportunity. Both component options use the same
// public catalog entry, with different target bindings and no Shooting trigger.
FString WarpSurgeDecision()
{
    FString Body = TEXT(R"("primary_mission_progress_state":{"markers":[],"condemned_selections":[],"consecration_designations":[]},
        "public_stratagem_use_records":[],"pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-a","decision_type":"use_stratagem",
        "is_parameterized":false,"payload":{"finite":true,"stratagem_context":@context},
        "options":[{"option_id":"decline_stratagem_window","label":"Decline Stratagem Window",
            "payload":{"submission_kind":"decline_stratagem_window"}},@guardsOption,@leaderOption],
        @interaction}}})");
    const FString Use = TEXT(R"({"option_id":"@warpUse:@target","label":"Warp Surge","payload":{
        "submission_kind":"use_stratagem","context":@context,"effect_selection":null,
        "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-a","target_unit_instance_id":"@target"},
        "catalog_record":{"record_id":"view-record-@record","availability_kind":"detachment",
            "detachment_id":"daemonic-incursion","disabled":false,"definition":{
            "stratagem_id":"000008437003","source_id":"phase17f:phase17e:stratagem:chaos-daemons:daemonic-incursion:000008437003",
            "name":"Warp Surge","command_point_cost":1,"category":"strategic_ploy","handler_id":"generic:rule-ir",
            "eligible_roll_types":[],"when_descriptor":"","target_descriptor":"","effect_descriptor":"",
            "restrictions_descriptor":"","restriction_policy":{"same_stratagem_per_phase":true,"same_unit_target_per_phase":true,
                "allow_battle_shocked_targets":false,"once_per_battle":false,"once_per_target_per_phase":false,"once_per_turn":false},
            "timing":{"phase":"charge","trigger_kind":"during_phase","timing_window_id":null},
            "target_spec":{"enumerable":true,"target_kind":"friendly_unit","target_policy_id":"friendly_unit",
                "required_faction_keywords":["LEGIONES DAEMONICA"],"required_keywords":[],"required_keywords_any":[],
                "excluded_keywords":[],"excluded_faction_keywords":[]},
            "effect_payload":{"requires_own_turn":true,
                "target_required_contextual_status":"warhammer_40000_11th:chaos_daemons:army_rule:shadow_of_chaos",
                "rule_ir":{"ir_hash":"df0a0b6b513b1835c10bc900f8cd290bf42fe6babb907dd733ace6bf0bdfb2a9"}}}}}})");
    Body.ReplaceInline(TEXT("@guardsOption"), *Use.Replace(TEXT("@target"), TEXT("army-alpha:guard")));
    Body.ReplaceInline(TEXT("@leaderOption"), *Use.Replace(TEXT("@target"), TEXT("army-alpha:leader")));
    Body.ReplaceInline(TEXT("@context"), TEXT(R"({"game_id":"game-test","player_id":"player-a","active_player_id":"player-a",
        "battle_round":1,"phase":"charge","trigger_kind":"during_phase","timing_window_id":"@warpWindow"})"));
    Body.ReplaceInline(TEXT("@interaction"), *OpportunityInteraction(
        TEXT(R"("decline_stratagem_window","@warpUse:army-alpha:guard","@warpUse:army-alpha:leader")")));
    Body.ReplaceInline(TEXT("@warpUse"), TEXT("use-stratagem:000008437003:target"));
    return Body;
}

// Only Fight and the opening Command request are part of sequencing batches.
// The remaining Death Denied offers reuse this viewer's record in new windows.
FString DefenderStratagemDecision(EStage Stage)
{
    const bool bCommand = Stage >= EStage::DefenderCommand;
    FString Body = TEXT(R"("primary_mission_progress_state":{"markers":[],"condemned_selections":[],"consecration_designations":[]},
        "public_stratagem_use_records":[],"pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-b","decision_type":"use_stratagem",
        "is_parameterized":false,"payload":{"finite":true,"stratagem_context":@context@participant},
        "options":[{"option_id":"decline_stratagem_window","label":"Decline Stratagem Window",
            "payload":{"submission_kind":"decline_stratagem_window"}},
            {"option_id":"@defenderUse","label":"@title","payload":{
            "submission_kind":"use_stratagem","context":@context,"effect_selection":null,
            "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-b","target_unit_instance_id":"army-beta:defender"},
            "catalog_record":{"record_id":"view-record-@record","availability_kind":"detachment",
                "detachment_id":"shadow-legion","disabled":false,"definition":{
                "stratagem_id":"@rule","source_id":"gw-11e-phase17e-exact-faction-subrules-2026-27:stratagem:chaos-daemons:shadow-legion:@rule",
                "name":"@title","command_point_cost":1,"category":"@category","handler_id":"generic:rule-ir",
                "eligible_roll_types":[],"when_descriptor":"@when","target_descriptor":"Defender","effect_descriptor":"Effect",
                "restrictions_descriptor":"Restrictions","restriction_policy":{"same_stratagem_per_phase":true,"same_unit_target_per_phase":true,
                    "allow_battle_shocked_targets":false,"once_per_battle":false,"once_per_target_per_phase":false,"once_per_turn":false},
                "timing":{"phase":"@period","trigger_kind":"@trigger","timing_window_id":null},
                "target_spec":{"enumerable":true,"target_kind":"friendly_unit","target_policy_id":"friendly_unit",
                    "required_faction_keywords":[],"required_keywords":["SHADOW LEGION"],"required_keywords_any":[],
                    "excluded_keywords":[],"excluded_faction_keywords":[]},
                "effect_payload":@effect}}}}],
        @interaction}}})");
    Body.ReplaceInline(TEXT("@participant"), Stage <= EStage::DefenderCommand ?
        TEXT(R"(,"timing_participant_id":"stratagem:@batch:player-b:player-b:gw-11e-phase17s-faction-stratagem-activation-2026-27:phase17s:stratagem:chaos-daemons:shadow-legion:@rule:phase:@period")") : TEXT(""));
    Body.ReplaceInline(TEXT("@effect"), bCommand ?
        TEXT(R"({"requires_own_turn":true,"rule_ir":{"ir_hash":"6610a856e64124906c531360fdbf59c03960d7699331f0de13b2bede0b3831a5"}})") :
        TEXT(R"({"companion_canonical_rules_unit":true,"companion_faction_pair":["HERETIC ASTARTES","LEGIONES DAEMONICA"],
                    "companion_forbidden_if_within_engagement_range":true,"companion_is_stratagem_target":true,
                    "companion_matches_target_policy":true,"companion_optional":true,"declare_fight_end_stratagem_window":true,
                    "effect_selection_kind":"selected_friendly_companion_unit","requires_opponent_turn":true,
                    "target_forbidden_if_within_engagement_range":true,
                    "rule_ir":{"ir_hash":"5c18c0a3128b6e48da355f438ad414b7c1d662a159425d1b10bd242beb9c62d9"}})"));
    Body.ReplaceInline(TEXT("@context"), TEXT(R"({"game_id":"game-test","player_id":"player-b","active_player_id":"@active",
        "battle_round":1,"phase":"@period","trigger_kind":"@trigger","timing_window_id":"@offerWindow"})"));
    Body.ReplaceInline(TEXT("@interaction"), *OpportunityInteraction(TEXT(R"("decline_stratagem_window","@defenderUse")")));
    Body.ReplaceInline(TEXT("@defenderUse"), TEXT("use-stratagem:@rule:target:army-beta:defender"));
    Body.ReplaceInline(TEXT("@batch"), bCommand ? TEXT("command-stratagems:game-test:1") : TEXT("end-fight:1:player-a"));
    Body.ReplaceInline(TEXT("@active"), bCommand ? TEXT("player-b") : TEXT("player-a"));
    Body.ReplaceInline(TEXT("@period"), bCommand ? TEXT("command") : TEXT("fight"));
    Body.ReplaceInline(TEXT("@trigger"), bCommand ? TEXT("during_phase") : TEXT("end_phase"));
    Body.ReplaceInline(TEXT("@offerWindow"), bCommand ? TEXT("@commandWindow") : TEXT("@bindingWindow"));
    Body.ReplaceInline(TEXT("@title"), bCommand ? TEXT("DEATH DENIED") : TEXT("BINDING SHADOW"));
    Body.ReplaceInline(TEXT("@rule"), bCommand ? TEXT("000009979004") : TEXT("000009979007"));
    Body.ReplaceInline(TEXT("@category"), bCommand ? TEXT("battle_tactic") : TEXT("strategic_ploy"));
    Body.ReplaceInline(TEXT("@when"), bCommand ? TEXT("During Command") : TEXT("End of Fight"));
    return Body;
}

FString ShootingDecision(bool bUse, EStage Stage)
{
    const bool bDefender = Stage == EStage::DefenderShooting;
    FString Body = bDefender ?
        TEXT(R"("primary_mission_progress_state":{"markers":[],"condemned_selections":[],"consecration_designations":[]},)") : TEXT("");
    Body += TEXT(R"("public_stratagem_use_records":[@recordedUse],"pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"@shooterOwner",)");
    if (Stage == EStage::ShootingType)
    {
        Body += TEXT(R"("decision_type":"select_shooting_type","is_parameterized":false,
            "payload":{@sourceFields,"legal_shooting_types":["normal"]},
            "options":[{"option_id":"normal","label":"Normal Shooting","payload":{@sourceFields,
                "submission_kind":"select_shooting_type","shooting_type":"normal"}}],
            @interaction}}})");
        Body.ReplaceInline(TEXT("@sourceFields"), TEXT(R"(@shooting,"unit_instance_id":"@group",
            "source_decision_request_id":"@shotRequest","source_decision_result_id":"@shotResult")"));
        Body.ReplaceInline(TEXT("@interaction"), *SelectedUnitInteraction(TEXT(R"("normal")")));
    }
    else
    {
        Body += TEXT(R"("decision_type":"select_shooting_unit",
            "is_parameterized":false,"payload":{@shooting},
            "options":[{"option_id":"@eligible","label":"@shooterName",
                "payload":{"unit_instance_id":"@eligible"}},
                {"option_id":"complete_shooting_phase","label":"Complete Shooting Phase","payload":{@shooting,
                    "submission_kind":"complete_shooting_phase","phase_body_status":"shooting_phase_complete",
                    "skipped_unit_ids":["@eligible"]}}],
            @interaction}}})");
        Body.ReplaceInline(TEXT("@interaction"), *UnitInteraction(TEXT(R"("@eligible","complete_shooting_phase")")));
        Body.ReplaceInline(TEXT("@eligible"), bDefender ? TEXT("army-beta:defender") : TEXT("@group"));
        Body.ReplaceInline(TEXT("@shooterName"), bDefender ? TEXT("Be'lakor") : TEXT("Attached Unit: Daemonettes / Infernal Enrapturess"));
    }
    Body.ReplaceInline(TEXT("@shooting"), TEXT(R"("game_id":"game-test","active_player_id":"@shooterOwner","battle_round":1,"phase":"shooting")"));
    Body.ReplaceInline(TEXT("@shooterOwner"), bDefender ? TEXT("player-b") : TEXT("player-a"));
    Body.ReplaceInline(TEXT("@recordedUse"), bUse ? TEXT(R"({"active_player_id":"player-a","player_id":"player-a",
        "battle_round":1,"phase":"shooting","use_id":"stratagem-use:player-a:round-01:000001",
        "request_id":"view-request-@draughtRequest","timing_window_id":"view-window-@draughtWindow",
        "result_id":"view-result-@draughtResult","selected_option_id":"use-stratagem:000008437004:target:@group",
        "stratagem_id":"000008437004","source_id":"phase17f:phase17e:stratagem:chaos-daemons:daemonic-incursion:000008437004",
        "command_point_cost":1,"command_point_modifier_ids":[],"command_point_modifier_source_ids":[],
        "command_point_transaction_id":"command-point:player-a:round-01:000002","handler_id":"generic:rule-ir",
        "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-a","target_unit_instance_id":"@group"},
        "targeted_unit_instance_ids":["@group"],"affected_unit_instance_ids":["@group"],
        "effect_payload":@effect,"effect_selection":null,"effects_resolved":true,"unresolved_reason":null})") : TEXT(""));
    Body.ReplaceInline(TEXT("@effect"), DraughtEffect);
    return Body;
}

// The layout links the attacker home objective to area 03. Limit edits to
// the turn evidence so that the pinned layout itself stays byte-for-byte intact.
constexpr auto GuardAreas = TEXT(R"("logical_terrain_area_ids":["take-and-hold-vs-purge-the-foe-layout-1-terrain-area-03"])");
constexpr auto OtherAreas = TEXT(R"("logical_terrain_area_ids":["take-and-hold-vs-purge-the-foe-layout-1-logical-terrain-contact-icon-05"])");
constexpr auto GuardMarker = TEXT(R"("objective_marker_id":"take-and-hold-vs-purge-the-foe-layout-1-attacker-home-01","model_instance_ids":)");
constexpr auto OtherMarker = TEXT(R"("objective_marker_id":"take-and-hold-vs-purge-the-foe-layout-1-central-01","model_instance_ids":)");
const FString& GuardTurnEvidence()
{
    static const FString Evidence = FString(GuardAreas) + TEXT(R"(,"objective_marker_witnesses":[{)") + GuardMarker +
        TEXT(R"(["army-alpha:guard:000001142:alluress:001","army-alpha:guard:000001142:daemonettes:002"]}])");
    return Evidence;
}

FString Projection(bool bViewerB, EStage Stage, EEffect First, bool bGuardFirst = false,
    const FString& Reaction = {}, EDraught Choice = EDraught::None, EEffect RoundTwoFirst = EEffect::None)
{
    const bool bPlaced = Stage != EStage::Deployment;
    const bool bRoundTwo = Stage >= EStage::RoundTwoOrder;
    const bool bSecondStep = Stage == EStage::RoundTwoMovement;
    const bool bSecondCommander = bSecondStep || (Stage == EStage::RoundTwoForm && RoundTwoFirst == EEffect::Commander);
    const bool bDefenderTurn = Stage >= EStage::DefenderCommand;
    const bool bCommandPoints = Stage >= EStage::Movement;
    const bool bUse = Stage >= EStage::ShootingUnit && Choice == EDraught::Use;
    FString Body = TEXT(R"({@identity,"schema_version":"session-projection-v10-viewer-identities","visibility_role":"player",
        "retention_limit":4096,"revision_retention_limit":4096,
        "projection":{"game_id":"game-test","projection_schema":"game-view-v14-viewer-identities","projection_state_hash":"@hash",
            "viewer_role":"player","viewer_player_id":"@viewer","player_ids":["player-a","player-b"],
            @phase,
            "rules_catalog":{@book,"projection_schema":"rules-catalog-view-v2","source_hash":"@source"},
            "mission_setup":@mission,"public_army_rosters":@rosters,"nested_interaction_requests":[],
            "public_secondary_mission_choices":[{"player_id":"player-a",@fixed},{"player_id":"player-b",@fixed}],
            "public_secondary_mission_card_states":[{"player_id":"player-a","secondary_mission_id":"assassination",@card},
                {"player_id":"player-a","secondary_mission_id":"bring-it-down",@card},
                {"player_id":"player-b","secondary_mission_id":"assassination",@card},
                {"player_id":"player-b","secondary_mission_id":"bring-it-down",@card}],
            "public_command_point_ledgers":[{"player_id":"player-a",@balanceA},
                {"player_id":"player-b",@balanceB}],
            "public_victory_point_ledgers":[{"player_id":"player-a","victory_points":0,"transactions":[]},
                {"player_id":"player-b","victory_points":0,"transactions":[]}],
            "unit_display_by_id":{
                "army-alpha:guard":{@visible,@guardCard,"unit_display_name":"Guards","unit_instance_id":"army-alpha:guard","owner_player_id":"player-a",
                    "datasheet_id":"000001142","model_instance_ids":[@guards]},
                "army-alpha:leader":{@visible,@leaderCard,"unit_display_name":"Leader","unit_instance_id":"army-alpha:leader","owner_player_id":"player-a",
                    "datasheet_id":"000001589","model_instance_ids":["army-alpha:leader:000001589:infernal-enrapturess:001"]},
                "army-beta:defender":{@visible,@defenderCard,"unit_display_name":"Defender","unit_instance_id":"army-beta:defender","owner_player_id":"player-b",
                    "datasheet_id":"000001148","model_instance_ids":["army-beta:defender:000001148:belakor-epic-hero:001"]}},
            "model_display_by_id":{@display},
            "battlefield_state":{@stateBoard,"battlefield_id":"game-test:take-and-hold-vs-purge-the-foe-layout-1-deployment:battlefield","battlefield_width_inches":44,"battlefield_depth_inches":60,
                "removed_model_ids":[],"placed_armies":[@alpha{@army,"unit_placements":[{@placed,
                    "model_placements":[{@placed,"model_instance_id":"army-beta:defender:000001148:belakor-epic-hero:001",
                        "pose":{"facing":{"degrees":0},"position":{"x":40.8,"y":2.4,"z":0}}}]}]}]},
            "battlefield_view":{"battlefield_id":"game-test:take-and-hold-vs-purge-the-foe-layout-1-deployment:battlefield","coordinate_space":"battlefield_inches_right_handed_z_up",
                "schema_version":"battlefield-view-v5-rules-unit-membership","coordinate_spec_version":"battlefield-coordinate-v1",
                "bounds":{"min_x_inches":0,"max_x_inches":44,"min_y_inches":0,"max_y_inches":60,"min_z_inches":0},
                "authoritative":{@authorityBoard,"battlefield_regions_by_id":{@regionMap},"models_by_id":{@models},"deployment_zones_by_id":{
                    "@layout-attacker":{"entity_kind":"deployment_zone","deployment_zone_id":"@layout-attacker","owner_player_id":"player-a",
                        "shape":{"polygons":[[{"x_inches":0.0,"y_inches":42.0}, {"x_inches":44.0,"y_inches":42.0},
                            {"x_inches":44.0,"y_inches":60.0}, {"x_inches":0.0,"y_inches":60.0}]],"circle_cutouts":[],"polygon_cutouts":[]}},
                    "@layout-defender":{"entity_kind":"deployment_zone","deployment_zone_id":"@layout-defender","owner_player_id":"player-b",
                        "shape":{"polygons":[[{"x_inches":0.0,"y_inches":0.0}, {"x_inches":44.0,"y_inches":0.0},
                            {"x_inches":44.0,"y_inches":18.0}, {"x_inches":0.0,"y_inches":18.0}]],"circle_cutouts":[],"polygon_cutouts":[]}}}},
                "interaction":{"request_id":"view-request-@request","selected_or_acting_entity_ids":[@selected],
                    "legal_candidate_refs":[@reference],"measurement_overlays":[],"path_overlays":[]}},
            "primary_rules_unit_turn_start_snapshots":[@turn],)");
    if (bRoundTwo)
    {
        Body += TEXT(R"("primary_mission_progress_state":{"markers":[],"condemned_selections":[],"consecration_designations":[]},
            "public_stratagem_use_records":[],)");
    }
    Body += bSecondStep ? MovementDecision() : Stage == EStage::RoundTwoForm ? FormDecision() :
        Stage == EStage::RoundTwoOrder ? SequencingDecision(Stage) :
        Stage == EStage::DefenderShooting ? ShootingDecision(bUse, Stage) :
        Stage == EStage::DefenderOverwatch ? Reaction :
        Stage == EStage::DefenderAction ? DefenderActionDecision() :
        Stage == EStage::DefenderMovement ? DefenderMovementDecision() :
        Stage >= EStage::BindingShadow ? DefenderStratagemDecision(Stage) :
        Stage == EStage::WarpSurge ? WarpSurgeDecision() :
        Stage >= EStage::ShootingUnit ? ShootingDecision(bUse, Stage) :
        Stage == EStage::ShootingWindow ? ShootingWindowDecision() : Stage == EStage::Overwatch ? Reaction :
        Stage == EStage::Action ? ActionDecision() : Stage == EStage::Movement ? MovementDecision() :
        Stage == EStage::Form ? FormDecision() : bPlaced ? SequencingDecision(Stage) :
        TEXT(R"("pending_proposal":@proposal,"pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
                "request_id":"view-request-@request","actor_id":"player-a","decision_type":"submit_deployment_placement",
                "is_parameterized":true,"payload":{"proposal_request":@proposal},"options":[{"option_id":"submit_parameterized_payload",
                    "label":"Submit Parameterized Payload","payload":{"submission_kind":"parameterized"}}],
                "interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"parameterized",
                    "interaction_kind":"multi_model_placement","proposal_kind":"deployment_placement","required_inputs":["model_poses"],
                    "selected_entity_ids":["@group"],"display_hints":{"confirm_label":"Submit Placement","decline_label":null},
                    "submission_variants":[{"variant_id":"deployment_placement","interaction_kind":"multi_model_placement",
                        "required_inputs":["model_poses"],"proposal_schema_ref":"@schema","display_label":"Submit Placement"}],
                    "constraints":{"candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                        "placement_kinds":["deployment"],"submission_schema_ref":"parameterized-submission.schema.json",
                        "proposal_schema_ref":"@schema","minimum_selections":11,"maximum_selections":11,"exact_model_count":11,
                        "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                        "must_preserve_coherency":true}}}}})");
    Body.ReplaceInline(TEXT("@balanceA"), bCommandPoints ?
        TEXT(R"("command_points":@pointsA,"transactions":[{"player_id":"player-a",@step,"transaction_id":"command-point:player-a:round-01:000001"}@changeA])") :
        TEXT(R"("command_points":0,"transactions":[])"));
    Body.ReplaceInline(TEXT("@pointsA"), bSecondStep ? TEXT("3") : bDefenderTurn ? TEXT("2") : bUse ? TEXT("0") : TEXT("1"));
    Body.ReplaceInline(TEXT("@changeA"), bDefenderTurn ?
        TEXT(R"(,{"player_id":"player-a",@award,"transaction_id":"command-point:player-a:round-01:000002"}@secondA)") :
        bUse ? TEXT(R"(,{"player_id":"player-a","battle_round":1,"amount":-1,
        "cap_exempt":false,"source_kind":"stratagem_spend","source_id":"stratagem-use:player-a:round-01:000001",
        "transaction_id":"command-point:player-a:round-01:000002"})") : TEXT(""));
    Body.ReplaceInline(TEXT("@balanceB"), bCommandPoints ?
        TEXT(R"("command_points":@pointsB,"transactions":[@bonus,{"player_id":"player-b",@step,"transaction_id":"command-point:player-b:round-01:000002"}@gainB])") :
        First == EEffect::Commander ? TEXT(R"("command_points":1,"transactions":[@bonus])") : TEXT(R"("command_points":0,"transactions":[])"));
    Body.ReplaceInline(TEXT("@pointsB"), bSecondStep ? TEXT("5") : bSecondCommander ? TEXT("4") :
        bDefenderTurn ? TEXT("3") : TEXT("2"));
    Body.ReplaceInline(TEXT("@gainB"), bDefenderTurn ?
        TEXT(R"(,{"player_id":"player-b",@award,"transaction_id":"command-point:player-b:round-01:000003"}@secondBonus@secondB)") : TEXT(""));
    Body.ReplaceInline(TEXT("@secondBonus"), bSecondCommander ?
        TEXT(R"(,{"player_id":"player-b","battle_round":2,"amount":1,"cap_exempt":false,
        "source_id":"@grant","source_kind":"other","transaction_id":"command-point:player-b:round-02:000004"})") : TEXT(""));
    Body.ReplaceInline(TEXT("@secondA"), bSecondStep ?
        TEXT(R"(,{"player_id":"player-a",@secondStep,"transaction_id":"command-point:player-a:round-02:000003"})") : TEXT(""));
    Body.ReplaceInline(TEXT("@secondB"), bSecondStep ?
        TEXT(R"(,{"player_id":"player-b",@secondStep,"transaction_id":"command-point:player-b:round-02:000005"})") : TEXT(""));
    Body.ReplaceInline(TEXT("@secondStep"), TEXT(R"("battle_round":2,"amount":1,"cap_exempt":true,"source_kind":"command_phase_start",
        "source_id":"gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a")"));
    Body.ReplaceInline(TEXT("@bonus"), TEXT(R"({"player_id":"player-b","battle_round":1,"amount":1,"cap_exempt":false,
        "source_id":"@grant","source_kind":"other","transaction_id":"command-point:player-b:round-01:000001"})"));
    Body.ReplaceInline(TEXT("@step"), TEXT(R"("battle_round":1,"amount":1,"cap_exempt":true,"source_kind":"command_phase_start",
        "source_id":"gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a")"));
    Body.ReplaceInline(TEXT("@award"), TEXT(R"("battle_round":1,"amount":1,"cap_exempt":true,"source_kind":"command_phase_start",
        "source_id":"gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b")"));
    Body.ReplaceInline(TEXT("@reference"), Stage == EStage::ShootingUnit || Stage == EStage::DefenderShooting ?
        TEXT(R"({"reference_kind":"decision_option","reference_id":"@eligible"},
            {"reference_kind":"decision_option","reference_id":"complete_shooting_phase"})") :
        Stage == EStage::Overwatch || Stage == EStage::DefenderOverwatch ?
        TEXT(R"({"reference_kind":"decision_option","reference_id":"submit_parameterized_payload"})") :
        Stage == EStage::Movement || bSecondStep ?
        TEXT(R"({"reference_kind":"decision_option","reference_id":"@group"})") : Stage == EStage::DefenderMovement ?
        TEXT(R"({"reference_kind":"decision_option","reference_id":"army-beta:defender"})") : TEXT(""));
    Body.ReplaceInline(TEXT("@eligible"), Stage == EStage::DefenderShooting ? TEXT("army-beta:defender") : TEXT("@group"));
    Body.ReplaceInline(TEXT("@selected"), Stage == EStage::DefenderAction ? TEXT(R"("army-beta:defender")") :
        !bPlaced || Stage == EStage::Action || Stage == EStage::ShootingType ?
        TEXT(R"("@group")") : TEXT(""));
    Body.ReplaceInline(TEXT("@phase"), bPlaced ?
        TEXT(R"("stage":"battle","current_setup_step":null,"battle_round":@battleRound,"active_player_id":"@active","current_battle_phase":"@battlePhase")") :
        TEXT(R"("stage":"setup","current_setup_step":"deploy_armies","battle_round":0,"active_player_id":null,"current_battle_phase":null)"));
    Body.ReplaceInline(TEXT("@battleRound"), bRoundTwo ? TEXT("2") : TEXT("1"));
    Body.ReplaceInline(TEXT("@active"), bDefenderTurn && !bRoundTwo ? TEXT("player-b") : TEXT("player-a"));
    Body.ReplaceInline(TEXT("@battlePhase"), bSecondStep ? TEXT("movement") : bRoundTwo ? TEXT("command") :
        Stage == EStage::DefenderShooting ? TEXT("shooting") :
        Stage >= EStage::DefenderMovement ? TEXT("movement") :
        bDefenderTurn ? TEXT("command") :
        Stage == EStage::BindingShadow ? TEXT("fight") : Stage == EStage::WarpSurge ? TEXT("charge") :
        Stage >= EStage::ShootingWindow ? TEXT("shooting") :
        Stage >= EStage::Movement ? TEXT("movement") : TEXT("command"));
    Body.ReplaceInline(TEXT("@alpha"), bPlaced ? TEXT(R"({@attack,"unit_placements":[
        {@attack,"unit_instance_id":"army-alpha:guard","model_placements":[@guardRows]},
        {@attack,"unit_instance_id":"army-alpha:leader","model_placements":[@leadRow]}]},)") : TEXT(""));
    const FString Snapshot = TEXT(R"({"active_player_id":"@turnOwner","game_id":"game-test","battle_round":@turnRound,
        "snapshot_id":"primary-rules-unit-turn-start:game-test:round-0@turnRound:@turnOwner",
        "source_id":"game-test:primary-rules-unit-turn-start:round-0@turnRound:@turnOwner",
        "rules_unit_memberships":[@rows]})");
    // Reverse both kinds of unit row for B without changing the evidence.
    const auto Turn = [&](bool bSecond, int32 Round = 1)
    {
        FString Result = Snapshot.Replace(TEXT("@turnOwner"), bSecond ? TEXT("player-b") : TEXT("player-a"));
        Result.ReplaceInline(TEXT("@turnRound"), *FString::FromInt(Round));
        Result.ReplaceInline(TEXT("@rows"), bSecond ? TEXT("@attached,@defender") : TEXT("@defender,@attached"));
        Result.ReplaceInline(TEXT("@defender"), TEXT(R"({"rules_unit_instance_id":"army-beta:defender","component_memberships":[
            {"unit_instance_id":"army-beta:defender","evaluated_model_instance_ids":["army-beta:defender:000001148:belakor-epic-hero:001"],
             "logical_terrain_area_ids":[],"objective_marker_witnesses":[]}]})"));
        Result.ReplaceInline(TEXT("@attached"), TEXT(R"({"rules_unit_instance_id":"@group","component_memberships":[@parts]})"));
        Result.ReplaceInline(TEXT("@parts"), bSecond ? TEXT("@leader,@bodyguards") : TEXT("@bodyguards,@leader"));
        Result.ReplaceInline(TEXT("@leader"), TEXT(R"({"unit_instance_id":"army-alpha:leader","evaluated_model_instance_ids":["army-alpha:leader:000001589:infernal-enrapturess:001"],
            "logical_terrain_area_ids":[],"objective_marker_witnesses":[]})"));
        Result.ReplaceInline(TEXT("@bodyguards"), TEXT(R"({"unit_instance_id":"army-alpha:guard","evaluated_model_instance_ids":[@guards],@evidence})"));
        Result.ReplaceInline(TEXT("@evidence"), *GuardTurnEvidence());
        return Result;
    };
    FString Turns = bPlaced ? Turn(false) : FString();
    if (bDefenderTurn) { Turns += TEXT(",") + Turn(true); }
    if (bRoundTwo) { Turns += TEXT(",") + Turn(false, 2); }
    Body.ReplaceInline(TEXT("@turn"), *Turns);
    Body.ReplaceInline(TEXT("@proposal"), TEXT(R"({"request_id":"view-request-@request","decision_type":"submit_deployment_placement",
        "actor_id":"player-a","player_id":"player-a","game_id":"game-test","setup_step":"deploy_armies",
        "proposal_kind":"deployment_placement","placement_kind":"deployment","ruleset_descriptor_hash":"@rules",
        "source_decision_request_id":"view-request-@selection","source_decision_result_id":"view-result-@result",
        "context":{"is_attached_rules_unit":true,"source_rule_id":"core_rules_deploy_armies"},
        "unit_instance_id":"@group","component_unit_instance_ids":["army-alpha:guard","army-alpha:leader"],
        "model_instance_ids":[@guards,"army-alpha:leader:000001589:infernal-enrapturess:001"],"deployment_zone_ids":["@layout-attacker"],"legal_deployment_zones":[@upper],
        "mission_setup":@mission,@map})"));
    Body.ReplaceInline(TEXT("@schema"), TEXT("proposal-payload.schema.json#/$defs/deployment_placement"));
    Body.ReplaceInline(TEXT("@mission"), TEXT(R"({@map,@missionBoard,"battlefield_regions":[@regionList],"source_version":"1.4","battlefield_layout_id":"@layout",
        "attacker_player_id":"player-a","attacker_battlefield_edge":"north","defender_player_id":"player-b","defender_battlefield_edge":"south",
        "mission_pool_entry_id":"mission-@layout","battlefield_width_inches":44.0,"battlefield_depth_inches":60.0,
        "primary_mission_assignments":[{"player_id":"player-a","force_disposition_id":"take-and-hold","primary_mission_id":"primary-immovable-object"},
            {"player_id":"player-b","force_disposition_id":"purge-the-foe","primary_mission_id":"primary-unstoppable-force"}],
        "deployment_zones":[@upper,{"player_id":"player-b","deployment_zone_id":"@layout-defender",
            "shape":{"polygons":[{"vertices":[{"x":0.0,"y":0.0},{"x":44.0,"y":0.0},{"x":44.0,"y":18.0},{"x":0.0,"y":18.0}]}],"cutouts":[]}}]})"));
    Body.ReplaceInline(TEXT("@upper"), TEXT(R"({"player_id":"player-a","deployment_zone_id":"@layout-attacker",
        "shape":{"polygons":[{"vertices":[{"x":0.0,"y":42.0},{"x":44.0,"y":42.0},{"x":44.0,"y":60.0},{"x":0.0,"y":60.0}]}],"cutouts":[]}})"));
    Body.ReplaceInline(TEXT("@map"), TEXT(R"("mission_pack_id":"11e-warhammer-event-companion-2026-12",
        "source_id":"gw-11e-warhammer-event-companion-v1-4-2026-12","terrain_layout_id":"@layout","deployment_map_id":"@layout-deployment")"));
    AddRegions(Body);
    AddBoard(Body);
    Body.ReplaceInline(TEXT("@layout"), TEXT("take-and-hold-vs-purge-the-foe-layout-1"));
    Body.ReplaceInline(TEXT("@fixed"), TEXT(R"("mode":"fixed","hidden":false,"selected":true,"fixed_mission_ids":["assassination","bring_it_down"])"));
    Body.ReplaceInline(TEXT("@card"), TEXT(R"("status":"active","mode":"fixed","hidden":false,"battle_round":1,
        "source_result_id":null,"discarded_result_id":null,"scored_transaction_id":null,"selection_payload":null)"));
    Body.ReplaceInline(TEXT("@placed"), TEXT(R"(@army,"unit_instance_id":"army-beta:defender")"));
    Body.ReplaceInline(TEXT("@army"), TEXT(R"("army_id":"army-beta","player_id":"player-b")"));
    AddModels(Body, bPlaced);
    AddRosters(Body, bGuardFirst);
    Body.ReplaceInline(TEXT("@group"), TEXT("attached-unit:army-alpha:guard"));
    return BindViewer(MoveTemp(Body), bViewerB, Stage, RoundTwoFirst);
}

bool BindProjectionHash(FString& OutMetadata, FString& OutProjection)
{
    TSharedPtr<FJsonObject> Full;
    Wire::FReadError Error;
    if (!Wire::ParseObject(OutProjection, Full, Error)) { return false; }
    const auto Hash = ProjectionHash(Full->GetObjectField(TEXT("projection")));
    const auto Placeholder = Full->GetStringField(TEXT("projection_state_hash"));
    return Hash.Len() == 64 && Placeholder.Len() == 64 &&
        OutMetadata.ReplaceInline(*Placeholder, *Hash, ESearchCase::CaseSensitive) == 1 &&
        OutProjection.ReplaceInline(*Placeholder, *Hash, ESearchCase::CaseSensitive) == 2;
}

bool Documents(bool bViewerB, EStage Stage, FString& OutMetadata, FString& OutProjection, EEffect First,
    const FString& Reaction, EDraught Choice = EDraught::None, const FString& TypeSource = {})
{
    OutMetadata = Metadata(bViewerB, Stage);
    OutProjection = Projection(bViewerB, Stage, First, /*bGuardFirst=*/false, Reaction, Choice);
    // Change both copies before hashing, so the handoff tests exercise the source binding itself.
    if (!TypeSource.IsEmpty() && OutProjection.ReplaceInline(*ShooterRequest(bViewerB), *TypeSource, ESearchCase::CaseSensitive) != 2)
    { return false; }
    return BindProjectionHash(OutMetadata, OutProjection);
}

bool Documents(bool bViewerB, EStage Stage, FString& OutMetadata, FString& OutProjection, EEffect First)
{
    return Documents(bViewerB, Stage, OutMetadata, OutProjection, First, {});
}

bool Documents(bool bViewerB, EStage Stage, FString& OutMetadata, FString& OutProjection)
{
    return Documents(bViewerB, Stage, OutMetadata, OutProjection, EEffect::None);
}

struct FDelivery
{
    FString Meta, View;
    bool Load(bool bViewerB, EStage Stage, EEffect First = EEffect::None, const FString& Reaction = {})
    {
        return Documents(bViewerB, Stage, Meta, View, First, Reaction);
    }

    bool LoadShooting(bool bViewerB, EStage Stage, EDraught Choice, const FString& TypeSource = {})
    {
        return Documents(bViewerB, Stage, Meta, View, EEffect::None, {}, Choice, TypeSource);
    }

    bool LoadRoundTwo(bool bViewerB, EStage Stage, EEffect First, EEffect RoundTwoFirst)
    {
        Meta = Metadata(bViewerB, Stage, RoundTwoFirst);
        View = Projection(bViewerB, Stage, First, /*bGuardFirst=*/false, {}, EDraught::Pass, RoundTwoFirst);
        return BindProjectionHash(Meta, View);
    }

    // Keep the metadata and both hashes valid so only the changed history can cause rejection.
    bool ReplaceResult(const FString& From, const FString& To, int32 Copies)
    {
        return !From.Equals(To, ESearchCase::CaseSensitive) &&
            View.ReplaceInline(*From, *To, ESearchCase::CaseSensitive) == Copies &&
            BindProjectionHash(Meta, View);
    }
};

// The journal advances this player's checkpoint even when the command is refused.
constexpr int32 RefusalRevision = 250;
FString Refusal(FAutomationTestBase& Test, const FString& CommandId, const FDelivery& Window, bool bFinite = true,
    const FString& RecordedHash = {})
{
    TSharedPtr<FJsonObject> Recorded;
    Wire::FReadError Error;
    if (!Test.TestTrue(TEXT("Read the issuing player's window"), Wire::ParseObject(Window.Meta, Recorded, Error)))
    { return {}; }
    Recorded->SetNumberField(TEXT("session_revision"), RefusalRevision);
    Recorded->SetStringField(TEXT("event_cursor"), FString::ChrN(62, '3') + TEXT("ac"));
    Recorded->SetStringField(TEXT("projection_state_hash"),
        RecordedHash.IsEmpty() ? FString::ChrN(62, 'c') + TEXT("12") : RecordedHash);
    const auto Status = Recorded->GetObjectField(TEXT("lifecycle_status"));
    Status->SetStringField(TEXT("status_kind"), TEXT("unsupported"));
    Status->SetStringField(TEXT("message"), TEXT("Decision refused."));
    for (const TCHAR* Field : {TEXT("actor_id"), TEXT("pending_request_id"), TEXT("decision_type")})
    { Status->SetField(Field, MakeShared<FJsonValueNull>()); }
    FString RecordedMeta;
    if (!Test.TestTrue(TEXT("Write the recorded refusal"),
        FJsonSerializer::Serialize(Recorded.ToSharedRef(), TJsonWriterFactory<>::Create(&RecordedMeta))))
    { return {}; }
    FString Body = Receipt(CommandId, Window.Meta, RecordedMeta, bFinite);
    Test.TestTrue(TEXT("Synthesize a journaled 422 without accepting the decision"),
        Body.ReplaceInline(TEXT("command_committed"), TEXT("rule_path_unsupported"), ESearchCase::CaseSensitive) == 1 &&
        Body.ReplaceInline(TEXT(R"("accepted":true)"), TEXT(R"("accepted":false)"), ESearchCase::CaseSensitive) == 1);
    return Body;
}

// This test replays the same documents across independent sessions. Keep only
// serialized fixture inputs here. Give every case its own strings to edit or move.
class FDraughtInputs
{
public:
    bool Load(FDelivery& Out, bool bViewerB, EStage Stage, EEffect First = EEffect::None, const FString& Reaction = {})
    {
        return Get(Out, EBuilder::Ordinary, bViewerB, Stage, First, EDraught::None, EEffect::None, Reaction);
    }

    bool LoadShooting(FDelivery& Out, bool bViewerB, EStage Stage, EDraught Choice, const FString& TypeSource = {})
    {
        return Get(Out, EBuilder::Shooting, bViewerB, Stage, EEffect::None, Choice, EEffect::None, TypeSource);
    }

    bool LoadRoundTwo(FDelivery& Out, bool bViewerB, EStage Stage, EEffect First, EEffect RoundTwoFirst)
    {
        return Get(Out, EBuilder::RoundTwo, bViewerB, Stage, First, EDraught::Pass, RoundTwoFirst, {});
    }

    static bool SameDocument(const FDelivery& Left, const FDelivery& Right)
    {
        return Left.Meta.Equals(Right.Meta, ESearchCase::CaseSensitive) &&
            Left.View.Equals(Right.View, ESearchCase::CaseSensitive);
    }

    // Use the full source, including any earlier edits. A failed substitution
    // or hash binding never enters the collection.
    bool ReplaceResult(FDelivery& Document, const FString& From, const FString& To, int32 Copies)
    {
        auto* Group = Variants.FindByPredicate([&](const FVariants& Entry)
        {
            return SameDocument(Entry.Source, Document);
        });
        if (Group)
        {
            for (const auto& Edit : Group->Edits)
            {
                if (Edit.Copies == Copies && Edit.From.Equals(From, ESearchCase::CaseSensitive) &&
                    Edit.To.Equals(To, ESearchCase::CaseSensitive))
                {
                    Document = Edit.Result;
                    return true;
                }
            }
        }
        FDelivery Changed = Document;
        if (!Changed.ReplaceResult(From, To, Copies)) { return false; }
        if (!Group) { Group = &Variants.Add_GetRef(FVariants{MoveTemp(Document), {}}); }
        Group->Edits.Add(FEdit{From, To, Copies, Changed});
        Document = MoveTemp(Changed);
        return true;
    }

private:
    enum class EBuilder { Ordinary, Shooting, RoundTwo };

    struct FSource
    {
        EBuilder Builder;
        bool bViewerB;
        EStage Stage;
        EEffect First;
        EDraught Choice;
        EEffect RoundTwoFirst;
        FString Parameter; // Reaction for ordinary deliveries, source alias for Shooting.
        FDelivery Result;
    };

    struct FEdit
    {
        FString From, To;
        int32 Copies;
        FDelivery Result;
    };

    struct FVariants
    {
        FDelivery Source;
        TArray<FEdit> Edits;
    };

    TArray<FSource> Sources;
    TArray<FVariants> Variants;

    bool Get(FDelivery& Out, EBuilder Builder, bool bViewerB, EStage Stage, EEffect First,
        EDraught Choice, EEffect RoundTwoFirst, const FString& Parameter)
    {
        for (const auto& Source : Sources)
        {
            if (Source.Builder == Builder && Source.bViewerB == bViewerB && Source.Stage == Stage &&
                Source.First == First && Source.Choice == Choice && Source.RoundTwoFirst == RoundTwoFirst &&
                Source.Parameter.Equals(Parameter, ESearchCase::CaseSensitive))
            {
                Out = Source.Result;
                return true;
            }
        }
        const bool bLoaded = Builder == EBuilder::RoundTwo ? Out.LoadRoundTwo(bViewerB, Stage, First, RoundTwoFirst) :
            Builder == EBuilder::Shooting ? Out.LoadShooting(bViewerB, Stage, Choice, Parameter) :
            Out.Load(bViewerB, Stage, First, Parameter);
        if (!bLoaded) { return false; }
        Sources.Add(FSource{Builder, bViewerB, Stage, First, Choice, RoundTwoFirst, Parameter, Out});
        return true;
    }
};

bool NoUnitOrGenericOffer(const FLiveCoreState& State)
{
    return !State.AttachedUnit && !State.AttachedDeployment && !State.Deployment && State.Options.IsEmpty() &&
        !State.OpeningButtonOffer() && !State.FixedMovementOffer && !State.FixedShootingOffer &&
        !State.Shooting && !State.Overwatch && !State.CurrentDecline();
}

bool NoOtherControls(const FLiveCoreState& State, bool bBinding = false, bool bDeath = false,
    bool bDefenderUnit = false, bool bDefenderHold = false, bool bDefenderDecline = false, bool bDefenderEnd = false)
{
    return State.AttachedBinding.IsValid() == bBinding && State.AttachedDeath.IsValid() == bDeath &&
        State.AttachedDefenderUnit.IsValid() == bDefenderUnit && State.AttachedDefenderHold.IsValid() == bDefenderHold &&
        State.AttachedDefenderDecline.IsValid() == bDefenderDecline && State.AttachedDefenderEnd.IsValid() == bDefenderEnd &&
        !State.AttachedForms && !State.AttachedOrder && NoUnitOrGenericOffer(State);
}

bool ClearedControls(const FLiveCoreState& State)
{
    return NoOtherControls(State) && !State.AttachedHold && !State.AttachedDecline && !State.AttachedDraught && !State.AttachedShooter &&
        !State.AttachedNormal && !State.AttachedWarp && State.RequestId.IsEmpty() && State.RequestType.IsEmpty();
}

bool RoundTwoControls(const FLiveCoreState& State, bool bViewerB, EStage Stage)
{
    if (!State.ViewerPlayerId.Equals(bViewerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive)) { return false; }
    if (!bViewerB || Stage == EStage::RoundTwoMovement) { return ClearedControls(State); }
    if (!NoUnitOrGenericOffer(State) || State.AttachedHold || State.AttachedDecline || State.AttachedDraught ||
        State.AttachedShooter || State.AttachedNormal || State.AttachedWarp || State.AttachedBinding || State.AttachedDeath ||
        State.AttachedDefenderUnit || State.AttachedDefenderHold || State.AttachedDefenderDecline || State.AttachedDefenderEnd ||
        !State.RequestId.Equals(CommandRequest(true, Stage), ESearchCase::CaseSensitive)) { return false; }
    if (Stage == EStage::RoundTwoOrder)
    {
        return State.RequestType.Equals(TEXT("resolve_sequencing_order"), ESearchCase::CaseSensitive) && !State.AttachedForms && State.AttachedOrder &&
            State.AttachedOrder->ProjectionVersion == State.ProjectionVersion &&
            State.AttachedOrder->CommanderId.EndsWith(TEXT(":player-b:army-beta:defender:000001148:belakor-epic-hero:001:round:2"), ESearchCase::CaseSensitive) &&
            State.AttachedOrder->ShadowId.EndsWith(TEXT(":shadow-form:army-beta:defender"), ESearchCase::CaseSensitive);
    }
    return Stage == EStage::RoundTwoForm && State.RequestType.Equals(TEXT("select_faction_rule_battle_round_option"), ESearchCase::CaseSensitive) &&
        !State.AttachedOrder && State.AttachedForms && State.AttachedForms->ProjectionVersion == State.ProjectionVersion &&
        State.AttachedForms->Choices.Num() == 3;
}

bool HoldOnly(const FLiveCoreState& State, const FString& UnitId)
{
    return State.ViewerPlayerId == TEXT("player-a") && State.AttachedHold &&
        State.AttachedHold->ProjectionVersion == State.ProjectionVersion &&
        State.AttachedHold->UnitId.Equals(UnitId, ESearchCase::CaseSensitive) &&
        State.AttachedHold->OptionId.Equals(TEXT("remain_stationary"), ESearchCase::CaseSensitive) &&
        State.RequestId == TEXT("view-request-") + FString::ChrN(64, 'e') &&
        State.RequestType == TEXT("select_movement_action") && !State.AttachedDecline && !State.AttachedDraught &&
        !State.AttachedShooter && !State.AttachedNormal && !State.AttachedWarp && NoOtherControls(State);
}

bool DeclineOnly(const FLiveCoreState& State, const FString& UnitId)
{
    return State.ViewerPlayerId == TEXT("player-b") && State.AttachedDecline &&
        State.AttachedDecline->ProjectionVersion == State.ProjectionVersion &&
        State.AttachedDecline->UnitId.Equals(UnitId, ESearchCase::CaseSensitive) &&
        State.AttachedDecline->WindowId == TEXT("view-window-") + FString::ChrN(64, '8') &&
        State.RequestId == TEXT("view-request-") + FString::ChrN(64, '6') &&
        State.RequestType == TEXT("submit_stratagem_target_proposal") && !State.AttachedHold && !State.AttachedDraught &&
        !State.AttachedShooter && !State.AttachedNormal && !State.AttachedWarp && NoOtherControls(State);
}

bool DraughtOnly(const FLiveCoreState& State, const FString& UnitId)
{
    const auto& Offer = State.AttachedDraught;
    return State.ViewerPlayerId == TEXT("player-a") && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->UnitId.Equals(UnitId, ESearchCase::CaseSensitive) &&
        Offer->WindowId == TEXT("view-window-") + FString::ChrN(64, 'c') &&
        Offer->PassId.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
        Offer->UseId.Equals(TEXT("use-stratagem:000008437004:target:") + UnitId, ESearchCase::CaseSensitive) &&
        State.RequestId == TEXT("view-request-") + FString::ChrN(64, 'b') &&
        State.RequestType == TEXT("use_stratagem") && !State.AttachedHold && !State.AttachedDecline &&
        !State.AttachedShooter && !State.AttachedNormal && !State.AttachedWarp && NoOtherControls(State);
}

bool ShooterOnly(const FLiveCoreState& State, const FString& UnitId)
{
    const auto& Offer = State.AttachedShooter;
    return State.ViewerPlayerId == TEXT("player-a") && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->UnitId.Equals(UnitId, ESearchCase::CaseSensitive) && State.RequestId == ShooterRequest(false) &&
        State.RequestType == TEXT("select_shooting_unit") && !State.AttachedHold && !State.AttachedDecline &&
        !State.AttachedDraught && !State.AttachedNormal && !State.AttachedWarp && NoOtherControls(State);
}

bool NormalOnly(const FLiveCoreState& State, const FString& UnitId)
{
    const auto& Offer = State.AttachedNormal;
    return State.ViewerPlayerId == TEXT("player-a") && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->UnitId.Equals(UnitId, ESearchCase::CaseSensitive) && Offer->OptionId.Equals(TEXT("normal"), ESearchCase::CaseSensitive) &&
        State.RequestId == TypeRequest(false) && State.RequestType == TEXT("select_shooting_type") &&
        !State.AttachedShooter && !State.AttachedDraught && !State.AttachedDecline && !State.AttachedHold &&
        !State.AttachedWarp && NoOtherControls(State);
}

bool WarpControls(const FLiveCoreState& State, bool bViewerB)
{
    if (bViewerB) { return State.ViewerPlayerId == TEXT("player-b") && ClearedControls(State); }
    const auto& Offer = State.AttachedWarp;
    return State.ViewerPlayerId == TEXT("player-a") && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->WindowId == WarpWindow(false) && Offer->PassId.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
        State.RequestId == WarpRequest(false) && State.RequestType == TEXT("use_stratagem") &&
        !State.AttachedNormal && !State.AttachedShooter && !State.AttachedDraught && !State.AttachedDecline &&
        !State.AttachedHold && NoOtherControls(State);
}

bool BindingControls(const FLiveCoreState& State, bool bViewerB)
{
    if (!bViewerB) { return State.ViewerPlayerId == TEXT("player-a") && ClearedControls(State); }
    const auto& Offer = State.AttachedBinding;
    return State.ViewerPlayerId == TEXT("player-b") && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->WindowId == BindingWindow(true) && Offer->PassId.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
        State.RequestId == BindingRequest(true) && State.RequestType == TEXT("use_stratagem") && !State.AttachedWarp &&
        !State.AttachedNormal && !State.AttachedShooter && !State.AttachedDraught && !State.AttachedDecline &&
        !State.AttachedHold && NoOtherControls(State, /*bBinding=*/true);
}

bool DeathControls(const FLiveCoreState& State, bool bViewerB, EStage Stage)
{
    if (!bViewerB) { return State.ViewerPlayerId == TEXT("player-a") && ClearedControls(State); }
    const auto& Offer = State.AttachedDeath;
    const int32 Number = Stage == EStage::DefenderCommand ? 1 : Stage == EStage::BeforeShock ? 2 : 3;
    return State.ViewerPlayerId == TEXT("player-b") && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->OfferNumber == Number && Offer->WindowId == CommandWindow(true, Stage) &&
        Offer->PassId.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
        State.RequestId == CommandRequest(true, Stage) && State.RequestType == TEXT("use_stratagem") &&
        !State.AttachedWarp && !State.AttachedNormal && !State.AttachedShooter && !State.AttachedDraught &&
        !State.AttachedDecline && !State.AttachedHold && NoOtherControls(State, /*bBinding=*/false, /*bDeath=*/true);
}

bool DefenderUnitControls(const FLiveCoreState& State, bool bViewerB)
{
    if (!bViewerB) { return State.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) && ClearedControls(State); }
    const auto& Offer = State.AttachedDefenderUnit;
    return State.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->UnitId.Equals(TEXT("army-beta:defender"), ESearchCase::CaseSensitive) &&
        State.RequestId.Equals(CommandRequest(true, EStage::DefenderMovement), ESearchCase::CaseSensitive) &&
        State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) &&
        !State.AttachedWarp && !State.AttachedNormal && !State.AttachedShooter && !State.AttachedDraught &&
        !State.AttachedDecline && !State.AttachedHold && NoOtherControls(State, false, false, true);
}

bool DefenderHoldControls(const FLiveCoreState& State, bool bViewerB)
{
    if (!bViewerB) { return State.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) && ClearedControls(State); }
    const auto& Offer = State.AttachedDefenderHold;
    return State.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->UnitId.Equals(TEXT("army-beta:defender"), ESearchCase::CaseSensitive) &&
        Offer->OptionId.Equals(TEXT("remain_stationary"), ESearchCase::CaseSensitive) &&
        State.RequestId.Equals(CommandRequest(true, EStage::DefenderAction), ESearchCase::CaseSensitive) &&
        State.RequestType.Equals(TEXT("select_movement_action"), ESearchCase::CaseSensitive) &&
        !State.AttachedWarp && !State.AttachedNormal && !State.AttachedShooter && !State.AttachedDraught &&
        !State.AttachedDecline && !State.AttachedHold && NoOtherControls(State, false, false, false, /*bDefenderHold=*/true);
}

bool DefenderDeclineControls(const FLiveCoreState& State, bool bViewerB)
{
    if (bViewerB) { return State.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) && ClearedControls(State); }
    const auto& Offer = State.AttachedDefenderDecline;
    return State.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->UnitId.Equals(TEXT("army-beta:defender"), ESearchCase::CaseSensitive) &&
        Offer->WindowId.Equals(DefenderReactionWindow(false), ESearchCase::CaseSensitive) &&
        State.RequestId.Equals(CommandRequest(false, EStage::DefenderOverwatch), ESearchCase::CaseSensitive) &&
        State.RequestType.Equals(TEXT("submit_stratagem_target_proposal"), ESearchCase::CaseSensitive) &&
        !State.AttachedWarp && !State.AttachedNormal && !State.AttachedShooter && !State.AttachedDraught &&
        !State.AttachedDecline && !State.AttachedHold &&
        NoOtherControls(State, false, false, false, false, /*bDefenderDecline=*/true);
}

bool DefenderEndControls(const FLiveCoreState& State, bool bViewerB)
{
    if (!bViewerB) { return State.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) && ClearedControls(State); }
    const auto& Offer = State.AttachedDefenderEnd;
    return State.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
        Offer->UnitId.Equals(TEXT("army-beta:defender"), ESearchCase::CaseSensitive) &&
        Offer->OptionId.Equals(TEXT("complete_shooting_phase"), ESearchCase::CaseSensitive) &&
        State.RequestId.Equals(CommandRequest(true, EStage::DefenderShooting), ESearchCase::CaseSensitive) &&
        State.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive) &&
        !State.AttachedWarp && !State.AttachedNormal && !State.AttachedShooter && !State.AttachedDraught &&
        !State.AttachedDecline && !State.AttachedHold &&
        NoOtherControls(State, false, false, false, false, false, /*bDefenderEnd=*/true);
}

bool NoAttacks(const FLiveCoreState& State)
{
    return !State.Shooting && !State.WeaponGroups && !State.AttackCount && !State.ShootingDie && !State.ShootingAllocation &&
        !State.AttackDice && !State.AttackOutcome && !State.HitRoll && !State.WoundRoll && !State.SaveRoll &&
        !State.HitOutcome && !State.WoundOutcome && !State.SaveOutcome && !State.ChargeTarget && !State.ChargeRoll &&
        !State.ChargeOutcome && !State.Melee && !State.ScoutAttackRoll && !State.ScoutAllocation;
}

bool SameBoard(const FLiveCoreState& State, const TArray<FLiveCoreModel>& Board, int32 ExpectedA = 1, int32 ExpectedB = 2)
{
    if (Board.Num() != 12 || State.Models.Num() != Board.Num() || State.UnplacedModelCount || !State.PublicPoints ||
        State.PublicPoints->CommandA != ExpectedA || State.PublicPoints->CommandB != ExpectedB ||
        State.PublicPoints->VictoryA || State.PublicPoints->VictoryB) { return false; }
    for (const auto& Before : Board)
    {
        const auto* After = State.Models.FindByPredicate([&](const FLiveCoreModel& Model) { return Model.Id == Before.Id; });
        if (!After || After->PlacedUnitId != Before.PlacedUnitId || After->OwnerPlayerId != Before.OwnerPlayerId ||
            After->PositionInches != Before.PositionInches || After->FacingDegrees != Before.FacingDegrees ||
            After->Wounds.IsSet() != Before.Wounds.IsSet() || (After->Wounds &&
                (After->Wounds->Remaining != Before.Wounds->Remaining || After->Wounds->Starting != Before.Wounds->Starting)))
        { return false; }
    }
    return true;
}

struct FExample
{
    FCheckpoint Checkpoint;
    FString Meta, View;
    TSharedPtr<FJsonObject> Header, Envelope;
    FLiveCoreState Candidate;

    bool Load(bool bViewerB = false, TSharedPtr<const FReviewedPlacement> Reviewed = nullptr,
        EStage Stage = EStage::Deployment, EEffect First = EEffect::None, bool bGuardFirst = false,
        const FString& Reaction = {})
    {
        Wire::FReadError Error;
        Meta = Metadata(bViewerB, Stage);
        View = Projection(bViewerB, Stage, First, bGuardFirst, Reaction);
        Candidate.ViewerPlayerId = bViewerB ? TEXT("player-b") : TEXT("player-a");
        if (!Wire::ParseObject(Meta, Header, Error) || !ReadMetadata(Header, Candidate.ViewerPlayerId, Checkpoint) ||
            !Wire::ParseObject(View, Envelope, Error)) { return false; }
        Checkpoint.Expected = MoveTemp(Reviewed);
        Checkpoint.First = First;
        if (bViewerB && Stage >= EStage::Movement)
        { Checkpoint.ConfirmedFormIndex = First == EEffect::Commander ? 0 : 2; }
        Candidate.SessionId = Checkpoint.SessionId;
        Candidate.SessionRevision = Candidate.ProjectionRevision = Checkpoint.Revision;
        ++Candidate.ProjectionVersion;
        return ReadProjection(Envelope, Checkpoint, Candidate);
    }

    bool LoadShooting(const FCheckpoint& Before, EStage Stage, EDraught Choice, const FString& Reaction = {},
        EEffect RoundTwoFirst = EEffect::None)
    {
        const bool bViewerB = Before.Viewer == TEXT("player-b");
        Meta = Metadata(bViewerB, Stage, RoundTwoFirst);
        View = Projection(bViewerB, Stage, Before.First, /*bGuardFirst=*/false, Reaction, Choice, RoundTwoFirst);
        Wire::FReadError Error;
        if (!Wire::ParseObject(Meta, Header, Error) || !ReadMetadata(Header, Before.Viewer, Checkpoint) ||
            !Wire::ParseObject(View, Envelope, Error)) { return false; }
        // Several windows share their actor and decision type. Use the preceding receipt.
        if (Stage == EStage::WarpSurge)
        {
            if (Before.Stage != EStage::ShootingType || Checkpoint.Stage != EStage::ShootingWindow) { return false; }
            Checkpoint.Stage = EStage::WarpSurge;
        }
        if (Stage >= EStage::DefenderCommand && Stage <= EStage::AfterAbilities)
        {
            if (Checkpoint.Stage != EStage::BindingShadow) { return false; }
            Checkpoint.Stage = Stage;
        }
        if (Stage >= EStage::RoundTwoOrder)
        {
            const auto Raw = Stage == EStage::RoundTwoOrder ? EStage::Order :
                Stage == EStage::RoundTwoForm ? EStage::Form : EStage::Movement;
            if (Checkpoint.Stage != Raw) { return false; }
            Checkpoint.Stage = Stage;
            if (!Checkpoint.Follows(Before.Stage)) { return false; }
            Checkpoint.RoundTwoFirst = RoundTwoFirst;
        }
        if (!Checkpoint.BindHistory(Before)) { return false; }
        Checkpoint.Expected = Before.Expected;
        Checkpoint.First = Before.First;
        Checkpoint.ConfirmedFormIndex = Before.ConfirmedFormIndex;
        Checkpoint.DraughtChoice = Choice;
        Candidate.SessionRevision = Candidate.ProjectionRevision = Checkpoint.Revision;
        ++Candidate.ProjectionVersion;
        return true;
    }

    // Bind the synthetic receipt to the previously checked window in this viewer's own document.
    bool FinishDraught(EDraught Choice)
    {
        if (Checkpoint.Stage != EStage::ShootingWindow || !Envelope) { return false; }
        const auto Before = Checkpoint;
        const auto Decision = Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        const auto Context = Decision->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"));
        const auto Use = Decision->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
        const auto Definition = Use->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
        if (!LoadShooting(Before, EStage::ShootingUnit, Choice)) { return false; }
        Checkpoint.DraughtRequest = Before.RequestId;
        Checkpoint.ShootingWindowId = Context->GetStringField(TEXT("timing_window_id"));
        Checkpoint.ShootingRecordId = Use->GetObjectField(TEXT("catalog_record"))->GetStringField(TEXT("record_id"));
        Checkpoint.DraughtEffectDigest = Digest(Definition->GetObjectField(TEXT("effect_payload")));
        if (!ReadProjection(Envelope, Checkpoint, Candidate)) { return false; }
        if (Choice == EDraught::Use)
        {
            const auto& Records = Envelope->GetObjectField(TEXT("projection"))->GetArrayField(TEXT("public_stratagem_use_records"));
            Checkpoint.DraughtResultId = Records[0]->AsObject()->GetStringField(TEXT("result_id"));
        }
        return true;
    }

    bool SelectShooter()
    {
        const auto Before = Checkpoint;
        if (Before.Stage != EStage::ShootingUnit || !LoadShooting(Before, EStage::ShootingType, Before.DraughtChoice))
        { return false; }
        return ReadProjection(Envelope, Checkpoint, Candidate);
    }

    bool FinishNormal()
    {
        const auto Before = Checkpoint;
        if (Before.Stage != EStage::ShootingType || Before.DraughtChoice != EDraught::Pass) { return false; }
        const auto Selection = Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"))
            ->GetObjectField(TEXT("payload"));
        if (!LoadShooting(Before, EStage::WarpSurge, EDraught::Pass)) { return false; }
        Checkpoint.ShooterResult = Selection->GetStringField(TEXT("source_decision_result_id"));
        return ReadProjection(Envelope, Checkpoint, Candidate);
    }

    bool PrepareDecline(EStage Next)
    {
        auto Before = Checkpoint;
        const auto Decision = Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        return Before.BindTiming(Decision) && LoadShooting(Before, Next, EDraught::Pass) && Checkpoint.Follows(Before.Stage);
    }

    bool DeclineWindow(EStage Next)
    {
        return PrepareDecline(Next) && ReadProjection(Envelope, Checkpoint, Candidate);
    }

    bool AdvanceDefender(EStage Next, const FString& Reaction = {}, EEffect RoundTwoFirst = EEffect::None)
    {
        const auto Before = Checkpoint;
        if (!LoadShooting(Before, Next, EDraught::Pass, Reaction, RoundTwoFirst) || Checkpoint.Stage != Next ||
            !Checkpoint.Follows(Before.Stage)) { return false; }
        return ReadProjection(Envelope, Checkpoint, Candidate);
    }

    bool ReachDefenderHold(bool bViewerB, const TSharedPtr<const FReviewedPlacement>& Reviewed, EEffect First)
    {
        return Load(bViewerB, Reviewed, EStage::ShootingWindow, First) && FinishDraught(EDraught::Pass) &&
            SelectShooter() && FinishNormal() && DeclineWindow(EStage::BindingShadow) &&
            DeclineWindow(EStage::DefenderCommand) && DeclineWindow(EStage::BeforeShock) &&
            DeclineWindow(EStage::AfterAbilities) && DeclineWindow(EStage::DefenderMovement) &&
            AdvanceDefender(EStage::DefenderAction) && DefenderHoldControls(Candidate, bViewerB);
    }

    void RejectResult(FAutomationTestBase& Test, const TCHAR* Label, const FString& From, const FString& To, int32 Copies) const
    {
        FDelivery Changed{Meta, View};
        TSharedPtr<FJsonObject> Object;
        Wire::FReadError Error;
        if (!Test.TestTrue(Label, Changed.ReplaceResult(From, To, Copies) && Wire::ParseObject(Changed.View, Object, Error)))
        { return; }
        auto Bound = Checkpoint;
        Bound.ProjectionHash = Object->GetStringField(TEXT("projection_state_hash"));
        auto State = Candidate;
        Test.TestFalse(Label, ReadProjection(Object, Bound, State));
        Test.TestTrue(TEXT("A changed result clears the offer and points"), ClearedControls(State) && !State.PublicPoints);
    }

    // Always start with a successful read. A malformed test edit must never count as a rejected document.
    void Reject(FAutomationTestBase& Test, const TCHAR* Label, const FString& From, const FString& To, bool bMetadata = false) const
    {
        FString Changed = bMetadata ? Meta : View;
        Wire::FReadError Error;
        TSharedPtr<FJsonObject> Object;
        if (!Test.TestTrue(Label, Changed.ReplaceInline(*From, *To, ESearchCase::CaseSensitive) > 0 &&
            Wire::ParseObject(Changed, Object, Error))) { return; }
        if (bMetadata)
        {
            FCheckpoint Other;
            Test.TestFalse(Label, ReadMetadata(Object, Candidate.ViewerPlayerId, Other));
            return;
        }
        FLiveCoreState State = Candidate;
        auto Bound = Checkpoint;
        Test.TestFalse(Label, ReadProjection(Object, Bound, State));
        Test.TestTrue(TEXT("Failed reads retain no editor, points or request"), ClearedControls(State) && !State.PublicPoints);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495ViewersTest,
    "Warhammer.LiveCore.Unit.Attached495.Viewers", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495ViewersTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A, B;
    if (!TestTrue(TEXT("Synthetic A checkpoint and projection"), A.Load()) ||
        !TestTrue(TEXT("Synthetic B checkpoint and projection"), B.Load(true))) { return false; }
    TestTrue(TEXT("A sees the two components"), A.Candidate.AttachedDeployment &&
        A.Candidate.AttachedDeployment->LeaderCount == 1 && A.Candidate.AttachedDeployment->BodyguardCount == 10);
    TestFalse(TEXT("B has no inspection details"), B.Candidate.AttachedDeployment.IsValid());
    if (!TestTrue(TEXT("Only A can edit"), A.Candidate.Deployment && A.Candidate.Deployment->IsAttachedDeployment() &&
        !B.Candidate.Deployment && B.Candidate.RequestId.IsEmpty() && B.Candidate.RequestType.IsEmpty() &&
        B.Candidate.Options.IsEmpty() && A.Candidate.Options.IsEmpty())) { return false; }
    const auto& Offer = A.Candidate.Deployment.GetValue();
    TestTrue(TEXT("Bind this exact issued proposal and delivery"),
        A.Candidate.RequestId == A.Checkpoint.RequestId && A.Candidate.RequestType == TEXT("submit_deployment_placement") &&
        Offer.RequestId == A.Checkpoint.RequestId && Offer.SessionId == A.Checkpoint.SessionId &&
        Offer.PlayerId == A.Checkpoint.Viewer && Offer.Revision == A.Checkpoint.Revision &&
        Offer.ArmyId == TEXT("army-alpha") && Offer.UnitId == TEXT("attached-unit:army-alpha:guard") &&
        Offer.AttachedDelivery->ProjectionHash == A.Checkpoint.ProjectionHash &&
        Offer.AttachedDelivery->ProjectionVersion == A.Candidate.ProjectionVersion &&
        Offer.ProposalDigest == Digest(A.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"))));
    for (int32 Index = 0; Index < 10; ++Index)
    {
        const auto& GuardMember = Offer.Members[Index];
        TestTrue(TEXT("Ten circular models in proposal order"), GuardMember.ModelId == GuardMemberId(Index + 1) &&
            GuardMember.PhysicalUnitId == TEXT("army-alpha:guard") && GuardMember.RadiusInches > 0.0 && !GuardMember.Ellipse);
    }
    const auto& LeaderMember = Offer.Members.Last();
    TestTrue(TEXT("Oval belongs to the second physical unit"), LeaderMember.ModelId == TEXT("army-alpha:leader:000001589:infernal-enrapturess:001") &&
        LeaderMember.PhysicalUnitId == TEXT("army-alpha:leader") && LeaderMember.Ellipse && LeaderMember.RadiusInches == 0.0);
    FCheckpoint Crossed;
    TestFalse(TEXT("A cannot open B's metadata"), ReadMetadata(B.Header, TEXT("player-a"), Crossed));
    B.Candidate.AttachedDeployment = A.Candidate.AttachedDeployment;
    B.Candidate.Deployment = A.Candidate.Deployment;
    B.Candidate.RequestId = A.Candidate.RequestId;
    B.Candidate.RequestType = A.Candidate.RequestType;
    TestTrue(TEXT("Reading B drops any old actor data"), ReadProjection(B.Envelope, B.Checkpoint, B.Candidate) &&
        !B.Candidate.AttachedDeployment && !B.Candidate.Deployment && B.Candidate.RequestId.IsEmpty() && B.Candidate.RequestType.IsEmpty());
    TestFalse(TEXT("A's document and checkpoint cannot be published to B"), ReadProjection(A.Envelope, A.Checkpoint, B.Candidate));
    TestFalse(TEXT("A's view under B's checkpoint"), ReadProjection(A.Envelope, B.Checkpoint, B.Candidate));
    TestFalse(TEXT("B's view under A's checkpoint"), ReadProjection(B.Envelope, A.Checkpoint, A.Candidate));
    TestFalse(TEXT("A's earlier offer is gone"), A.Candidate.AttachedDeployment || A.Candidate.Deployment);
    B.Reject(*this, TEXT("B cannot consume A's request alias"), B.Checkpoint.RequestId, A.Checkpoint.RequestId);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495CheckpointTest,
    "Warhammer.LiveCore.Unit.Attached495.Checkpoint", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495CheckpointTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A;
    if (!TestTrue(TEXT("Valid synthetic control"), A.Load())) { return false; }
    A.Reject(*this, TEXT("Wrong contract"), TEXT("49.5.0"), TEXT("49.4.0"), true);
    A.Reject(*this, TEXT("Wrong engine"), TEXT("e649f342"), TEXT("0649f342"), true);
    A.Reject(*this, TEXT("Wrong catalog"), TEXT("monster-mash"), TEXT("other-muster"), true);
    A.Reject(*this, TEXT("Wrong package"), TEXT("reviewed-december"), TEXT("reviewed-october"), true);
    A.Reject(*this, TEXT("Wrong actor"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"), true);
    A.Reject(*this, TEXT("Wrong role"), TEXT(R"("role":"player")"), TEXT(R"("role":"administrator")"), true);
    A.Reject(*this, TEXT("Malformed metadata request"), TEXT("view-request-"), TEXT("not-request-"), true);
    A.Reject(*this, TEXT("Catalog hash drift at admission"), A.Checkpoint.SourceHash, FString::ChrN(64, '9'), true);
    A.Reject(*this, TEXT("Rules hash drift at admission"), A.Checkpoint.Ruleset, FString::ChrN(64, '9'), true);
    A.Reject(*this, TEXT("Stale revision"), TEXT(R"("session_revision":73)"), TEXT(R"("session_revision":72)"));
    A.Reject(*this, TEXT("Another session"), TEXT("session-test"), TEXT("session-other"));
    A.Reject(*this, TEXT("Another game"), TEXT("game-test"), TEXT("game-other"));
    A.Reject(*this, TEXT("Crossed player"), TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    A.Reject(*this, TEXT("Stale cursor"), A.Checkpoint.Cursor, FString::ChrN(64, 'd'));
    A.Reject(*this, TEXT("Stale hash in both copies"), A.Checkpoint.ProjectionHash, FString::ChrN(64, 'b'));
    A.Reject(*this, TEXT("Different rules"), A.Checkpoint.Ruleset, FString::ChrN(64, '9'));
    A.Reject(*this, TEXT("Different catalog contents"), A.Checkpoint.SourceHash, FString::ChrN(64, '9'));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DeploymentTest,
    "Warhammer.LiveCore.Unit.Attached495.Deployment", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DeploymentTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A;
    if (!TestTrue(TEXT("Valid synthetic control"), A.Load())) { return false; }
    A.Reject(*this, TEXT("Wrong setup"), TEXT("deploy_armies"), TEXT("redeploy_units"));
    A.Reject(*this, TEXT("Wrong layout throughout"), TEXT("layout-1"), TEXT("layout-3"));
    A.Reject(*this, TEXT("Wrong fixed card"), TEXT("bring_it_down"), TEXT("cleanse"));
    A.Reject(*this, TEXT("Wrong deployment zone"), TEXT(R"("x":44.0,"y":42.0)"), TEXT(R"("x":44.0,"y":43.0)"));
    A.Reject(*this, TEXT("Split the logical terrain area"), TEXT("logical-terrain-contact-icon-05"), TEXT("other-logical-area"));
    A.Reject(*this, TEXT("Rotate the layout area"), TEXT(R"("rotation_degrees":270.0)"), TEXT(R"("rotation_degrees":90.0)"));
    A.Reject(*this, TEXT("No area map"), TEXT("terrain_areas_by_id"), TEXT("missing_areas"));
    A.Reject(*this, TEXT("No terrain map"), TEXT("terrain_features_by_id"), TEXT("missing_terrain"));
    A.Reject(*this, TEXT("Missing objective inventory"), TEXT("objectives_by_id"), TEXT("missing_markers"));
    A.Reject(*this, TEXT("Change every copy of a marker"), TEXT(R"("x_inches":10.9,"y_inches":49.1)"), TEXT(R"("x_inches":10.8,"y_inches":49.1)"));
    A.Reject(*this, TEXT("Change every copy of a footprint"), TEXT(R"("x_inches":30.85,"y_inches":34.4)"), TEXT(R"("x_inches":30.84,"y_inches":34.4)"));
    A.Reject(*this, TEXT("Wrong displayed height"), TEXT(R"("height_inches":3.5})"), TEXT(R"("height_inches":3.6})"));
    // Internal agreement cannot replace the pinned catalog. Change every copy of one source.
    A.Reject(*this, TEXT("Wrong objective source throughout"), TEXT(":objective:attacker-home-01"), TEXT(":objective:central-01"));
    A.Reject(*this, TEXT("Wrong association source"), TEXT(":association:central-02"), TEXT(":association:central-01"));
    A.Reject(*this, TEXT("Wrong area source throughout"), TEXT(":area:terrain-area-03"), TEXT(":area:terrain-area-04"));
    A.Reject(*this, TEXT("Wrong feature source throughout"), TEXT(":terrain-archetype:ruins-ef:"), TEXT(":terrain-archetype:ruins-gh:"));
    A.Reject(*this, TEXT("Wrong area transform"), TEXT(R"("local_transform":"identity")"), TEXT(R"("local_transform":"mirror_y_axis")"));
    A.Reject(*this, TEXT("Wrong display template"), TEXT("event-companion-exact-ruins-ef"), TEXT("event-companion-exact-ruins-gh"));
    A.Reject(*this, TEXT("Wrong display schema"), TEXT("terrain-display-v1"), TEXT("terrain-display-v2"));
    A.Reject(*this, TEXT("Wrong display space"), TEXT(R"("coordinate_space":"battlefield_inches")"),
        TEXT(R"("coordinate_space":"model_inches")"));
    A.Reject(*this, TEXT("Wrong display shape"), TEXT(R"("footprint_kind":"polygon")"), TEXT(R"("footprint_kind":"circle")"));
    A.Reject(*this, TEXT("Missing rules footprint"), TEXT("rules_footprint_polygon"), TEXT("other_polygon"));
    A.Reject(*this, TEXT("Polygon has a center"), TEXT(R"("center":null)"), TEXT(R"("center":{"x_inches":0,"y_inches":0})"));
    A.Reject(*this, TEXT("Missing inactive polygon dimension"), TEXT(R"("width_inches":null,"vertices")"), TEXT(R"("vertices")"));
    A.Reject(*this, TEXT("Polygon has a length"), TEXT(R"("radius_inches":null,"length_inches":null)"),
        TEXT(R"("radius_inches":null,"length_inches":2.0)"));
    A.Reject(*this, TEXT("Wrong decision"), TEXT("submit_deployment_placement"), TEXT("submit_redeploy_placement"));
    A.Reject(*this, TEXT("Wrong selection result kind"), TEXT("view-result-"), TEXT("view-event-"));
    A.Reject(*this, TEXT("Selection alias reused for placement"), FString::ChrN(64, '3'), FString::ChrN(64, '1'));
    A.Reject(*this, TEXT("Wrong count"), TEXT(R"("exact_model_count":11)"), TEXT(R"("exact_model_count":10)"));
    A.Reject(*this, TEXT("Different nested proposal"), TEXT(R"("proposal_request":{)"), TEXT(R"("proposal_request":{"extra":true,)"));
    A.Reject(*this, TEXT("Detached context"), TEXT(R"("is_attached_rules_unit":true)"), TEXT(R"("is_attached_rules_unit":false)"));
    A.Reject(*this, TEXT("Wrong parent"), TEXT(R"("bodyguard_unit_selection_id":"guard")"), TEXT(R"("bodyguard_unit_selection_id":"leader")"));
    A.Reject(*this, TEXT("Duplicate component"), TEXT(R"("army-alpha:guard","army-alpha:leader")"), TEXT(R"("army-alpha:guard","army-alpha:guard")"));
    A.Reject(*this, TEXT("Missing member"), TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-alpha:leader:000001589:infernal-enrapturess:001")"), TEXT(R"("army-alpha:leader:000001589:infernal-enrapturess:001")"));
    A.Reject(*this, TEXT("Repeated member"), TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-alpha:leader:000001589:infernal-enrapturess:001")"), TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-alpha:guard:000001142:daemonettes:009")"));
    A.Reject(*this, TEXT("Enemy member"), TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-alpha:leader:000001589:infernal-enrapturess:001")"), TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-beta:defender:000001148:belakor-epic-hero:001")"));
    A.Reject(*this, TEXT("Wrong physical join"), TEXT(R"("model_instance_id":"army-alpha:guard:000001142:daemonettes:006","unit_instance_id":"army-alpha:guard")"),
        TEXT(R"("model_instance_id":"army-alpha:guard:000001142:daemonettes:006","unit_instance_id":"army-alpha:leader")"));
    A.Reject(*this, TEXT("Another rules unit"), TEXT(R"("rules_unit_instance_id":"attached-unit:army-alpha:guard")"),
        TEXT(R"("rules_unit_instance_id":"army-alpha:guard")"));
    A.Reject(*this, TEXT("Incorrect deployment state"), TEXT(R"("state":"undeployed")"), TEXT(R"("state":"reserves")"));
    A.Reject(*this, TEXT("B off the board"), TEXT(R"("state":"placed")"), TEXT(R"("state":"undeployed")"));
    A.Reject(*this, TEXT("B moved"), TEXT("40.8"), TEXT("39.8"));
    A.Reject(*this, TEXT("Unsupported Leader base"), TEXT(R"("kind":"ellipse")"), TEXT(R"("kind":"rectangle")"));
    A.Reject(*this, TEXT("Oval width drift"), TEXT("1.3976377952755907"), TEXT("1.3"));
    A.Reject(*this, TEXT("Bodyguard radius drift"), TEXT(R"("radius_inches":0.4921259842519685)"), TEXT(R"("radius_inches":0.5)"));
    A.Reject(*this, TEXT("Display disagrees with support"), TEXT(R"("diameter_mm":25)"), TEXT(R"("diameter_mm":32)"));
    A.Reject(*this, TEXT("Another base of the same diameter"), TEXT("base-size:000001142:alluress"), TEXT("base-size:000001142:daemonettes"));
    A.Reject(*this, TEXT("Wrong model record throughout"), TEXT("model-geometry:000001142:alluress"), TEXT("model-geometry:000001142:daemonettes"));
    A.Reject(*this, TEXT("Unsupported base source"), TEXT(R"("geometry_source_kind":"catalog_geometry_record")"),
        TEXT(R"("geometry_source_kind":"manual_override")"));
    A.Reject(*this, TEXT("Unsupported height source"), TEXT(R"("height_source_kind":"catalog_geometry_record")"),
        TEXT(R"("height_source_kind":"keyword_heuristic")"));
    A.Reject(*this, TEXT("Wrong height evidence"), TEXT("000001142:alluress:height"), TEXT("000001142:daemonettes:height"));
    A.Reject(*this, TEXT("Wrong leader height throughout"), TEXT("3.5433070866141736"), TEXT("3.0"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495PlacedTest,
    "Warhammer.LiveCore.Unit.Attached495.Placed", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495PlacedTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A, B;
    if (!A.Load() || !A.Candidate.Deployment || !B.Load(true)) { AddError(TEXT("Missing setup views.")); return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = A.Candidate.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    if (!TestTrue(TEXT("A receives all reviewed poses"), A.Load(false, Reviewed, EStage::Order)) ||
        !TestTrue(TEXT("B receives the same public placement with B's own checkpoint"), B.Load(true, Reviewed, EStage::Order))) { return false; }
    // With defender army "beta" Core sorts attached-unit:... first.
    // Change the opening board too so both players must match the new baseline.
    const auto RenameDefender = [](const FExample& Input, TSharedPtr<FJsonObject>& Output)
    {
        FString Body = Input.View;
        Wire::FReadError Error;
        return Body.ReplaceInline(TEXT("army-beta"), TEXT("beta"), ESearchCase::CaseSensitive) > 0 &&
            Wire::ParseObject(Body, Output, Error);
    };
    FExample Alternate;
    TSharedPtr<FJsonObject> Opening;
    if (!TestTrue(TEXT("Alternate defender permits reviewed deployment"),
        Alternate.Load() && RenameDefender(Alternate, Opening) &&
        ReadProjection(Opening, Alternate.Checkpoint, Alternate.Candidate) && Alternate.Candidate.Deployment.IsSet()))
    { return false; }
    auto AlternateReview = MakeShared<FReviewedPlacement>();
    AlternateReview->Offer = Alternate.Candidate.Deployment.GetValue();
    AlternateReview->Poses = ReviewedPoses(AlternateReview->Offer);
    for (const FExample* Example : {&A, &B})
    {
        TSharedPtr<FJsonObject> Placed;
        if (!TestTrue(TEXT("Alternate defender after placement"), RenameDefender(*Example, Placed))) { return false; }
        const auto& Snapshots = Placed->GetObjectField(TEXT("projection"))->GetArrayField(
            TEXT("primary_rules_unit_turn_start_snapshots"));
        if (!TestEqual(TEXT("One opening snapshot"), Snapshots.Num(), 1)) { return false; }
        const auto Snapshot = Snapshots[0]->AsObject();
        auto Rows = Snapshot->GetArrayField(TEXT("rules_unit_memberships"));
        if (!TestEqual(TEXT("Both turn memberships supplied"), Rows.Num(), 2)) { return false; }
        Rows.Swap(0, 1);
        Snapshot->SetArrayField(TEXT("rules_unit_memberships"), Rows);
        auto Candidate = Example->Candidate;
        auto Original = Example->Checkpoint;
        Original.Expected = AlternateReview;
        TestFalse(TEXT("Renaming the defender cannot rewrite an observed turn"),
            ReadProjection(Placed, Original, Candidate));
        // This is a new deployment. Start from metadata without the original army's witnesses.
        FCheckpoint Checkpoint;
        if (!TestTrue(TEXT("Read fresh Order metadata"),
            ReadMetadata(Example->Header, Example->Candidate.ViewerPlayerId, Checkpoint))) { return false; }
        Checkpoint.Expected = AlternateReview;
        TestTrue(TEXT("Both viewers verify the attached unit before the defender"),
            ReadProjection(Placed, Checkpoint, Candidate));
        Rows.Swap(0, 1);
        Snapshot->SetArrayField(TEXT("rules_unit_memberships"), Rows);
        TestTrue(TEXT("The same evidence in either row order is valid"), ReadProjection(Placed, Checkpoint, Candidate));
        Rows.Swap(0, 1);
        const auto DefenderEntry = Rows[1];
        Rows[1] = Rows[0];
        Snapshot->SetArrayField(TEXT("rules_unit_memberships"), Rows);
        TestFalse(TEXT("Duplicate attached membership"), ReadProjection(Placed, Checkpoint, Candidate));
        Rows[0] = DefenderEntry;
        Rows[1] = DefenderEntry;
        Snapshot->SetArrayField(TEXT("rules_unit_memberships"), Rows);
        TestFalse(TEXT("Duplicate defender membership"), ReadProjection(Placed, Checkpoint, Candidate));
    }
    // Check the first delivery, with no previous witnesses to compare against.
    FExample Unseen = A;
    if (!TestTrue(TEXT("Fresh placement metadata"),
        ReadMetadata(A.Header, A.Candidate.ViewerPlayerId, Unseen.Checkpoint))) { return false; }
    Unseen.Checkpoint.Expected = Reviewed;
    Unseen.RejectResult(*this, TEXT("Reject an unknown logical area from the outset"), GuardAreas,
        TEXT(R"("logical_terrain_area_ids":["area-1"])"), 1);
    Unseen.RejectResult(*this, TEXT("Physical area 02 is not itself a logical area"), GuardAreas,
        TEXT(R"("logical_terrain_area_ids":["take-and-hold-vs-purge-the-foe-layout-1-terrain-area-02"])"), 1);
    Unseen.RejectResult(*this, TEXT("Reject an unknown objective from the outset"), GuardMarker,
        TEXT(R"("objective_marker_id":"marker-1","model_instance_ids":)"), 1);
    FDelivery Different{A.Meta, A.View};
    TSharedPtr<FJsonObject> DifferentView;
    Wire::FReadError DifferentError;
    if (!TestTrue(TEXT("Prepare a different valid pair of references for a fresh turn"),
        Different.ReplaceResult(GuardAreas, OtherAreas, 1) && Different.ReplaceResult(GuardMarker, OtherMarker, 1) &&
        Wire::ParseObject(Different.View, DifferentView, DifferentError))) { return false; }
    Unseen.Checkpoint.ProjectionHash = DifferentView->GetStringField(TEXT("projection_state_hash"));
    TestTrue(TEXT("A first read can reference a shared logical area and another marker on the layout"),
        ReadProjection(DifferentView, Unseen.Checkpoint, Unseen.Candidate));

    const auto& Offer = B.Candidate.AttachedOrder;
    const auto& Options = B.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"))->GetArrayField(TEXT("options"));
    if (!TestTrue(TEXT("B receives both issued IDs with B's alias and delivery"), Offer && Options.Num() == 2 &&
        Offer->CommanderId.Equals(Options[0]->AsObject()->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive) &&
        Offer->ShadowId.Equals(Options[1]->AsObject()->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive) &&
        Offer->CommanderId != Offer->ShadowId && Offer->ProjectionVersion == B.Candidate.ProjectionVersion &&
        B.Candidate.RequestId == B.Checkpoint.RequestId && B.Candidate.RequestType == TEXT("resolve_sequencing_order")))
    { return false; }
    A.Candidate.AttachedOrder = Offer;
    A.Candidate.RequestId = B.Candidate.RequestId;
    A.Candidate.RequestType = B.Candidate.RequestType;
    TestTrue(TEXT("A's read clears B's choices and private alias"), ReadProjection(A.Envelope, A.Checkpoint, A.Candidate) &&
        !A.Candidate.AttachedOrder && A.Candidate.RequestId.IsEmpty() && A.Candidate.RequestType.IsEmpty());
    for (FExample* Example : {&A, &B})
    {
        const auto& State = Example->Candidate;
        TestTrue(TEXT("Neither player gets generic, form or placement controls"), Example->Checkpoint.Placed() &&
            Example->Checkpoint.Stage == EStage::Order && !State.AttachedForms &&
            !State.Deployment && !State.AttachedDeployment && State.Options.IsEmpty());
        auto Orphan = Example->Checkpoint;
        Orphan.Expected.Reset();
        auto OrphanState = State;
        TestFalse(TEXT("A post view alone cannot certify a review"),
            ReadProjection(Example->Envelope, Orphan, OrphanState));
        TestFalse(TEXT("An orphaned request cannot retain an order"), OrphanState.AttachedOrder.IsValid());
        Example->Reject(*this, TEXT("A cannot own B's sequencing"), TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), true);
        Example->Reject(*this, TEXT("Setup cannot report a battle result"), TEXT(R"("stage":"battle")"), TEXT(R"("stage":"setup")"), true);
        Example->Reject(*this, TEXT("Wrong sequencing decision"), TEXT("resolve_sequencing_order"), TEXT("select_unit"));
        Example->Reject(*this, TEXT("Wrong phase"), TEXT(R"("current_battle_phase":"command")"), TEXT(R"("current_battle_phase":"movement")"));
        Example->Reject(*this, TEXT("Later round"), TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"));
        Example->Reject(*this, TEXT("A second placement proposal"), TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"));
        Example->Reject(*this, TEXT("Already selected participant"), TEXT(R"("previously_selected_participant_ids":[])"),
            TEXT(R"("previously_selected_participant_ids":["prior"])"));
        Example->Reject(*this, TEXT("Mandatory effects only"), TEXT(R"("requirement":"mandatory")"), TEXT(R"("requirement":"optional")"));
        Example->Reject(*this, TEXT("Changed Commander source and every matching option"), TEXT("strategic-commander"), TEXT("strategic-commandEr"));
        Example->Reject(*this, TEXT("Changed Shadow Form source and every matching option"), TEXT("000001148:6"), TEXT("000001148:7"));
        Example->Reject(*this, TEXT("Wrong Shadow Form catalog record"), TEXT("000001148:shadow-form:"), TEXT("000001148:other:"));
        Example->Reject(*this, TEXT("Shadow Form belongs to B's defender"), TEXT("shadow-form:army-beta:defender"), TEXT("shadow-form:army-alpha:leader"));
        Example->Reject(*this, TEXT("Wrong Commander model in participant identity"), TEXT("player-b:army-beta:defender:000001148:belakor-epic-hero:001:round:1"), TEXT("player-b:army-alpha:leader:000001589:infernal-enrapturess:001:round:1"));
        Example->Reject(*this, TEXT("Wrong deciding player"), TEXT(R"("deciding_player_id":"player-b")"), TEXT(R"("deciding_player_id":"player-a")"));
        Example->Reject(*this, TEXT("Wrong active player"), TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
        Example->Reject(*this, TEXT("Wrong conflict throughout"), TEXT("generation-0:tier-2"), TEXT("generation-1:tier-2"));
        Example->Reject(*this, TEXT("Wrong timing descriptor throughout"), TEXT("round-01:battle-round"), TEXT("round-02:battle-round"));
        Example->Reject(*this, TEXT("Option no longer selects its participant"), TEXT(R"("selected_participant_id":"gw-)"),
            TEXT(R"("selected_participant_id":"other-)"));
        Example->Reject(*this, TEXT("Replaced option in candidates and choices"), TEXT("next:gw-"), TEXT("first:gw-"));
        Example->Reject(*this, TEXT("Duplicated option and candidate"), Offer->ShadowId, Offer->CommanderId);
        Example->Reject(*this, TEXT("No CP before the order"), TEXT(R"("command_points":0)"), TEXT(R"("command_points":1)"));
        Example->Reject(*this, TEXT("Wrong source model"), TEXT(R"("source_model_id":"army-beta:defender:000001148:belakor-epic-hero:001")"),
            TEXT(R"("source_model_id":"army-alpha:leader:000001589:infernal-enrapturess:001")"));
        Example->Reject(*this, TEXT("Changed defender throughout"), TEXT("army-beta:defender:000001148:belakor-epic-hero:001"), TEXT("army-beta:defender:000001148:belakor-epic-hero:002"));
        Example->Reject(*this, TEXT("Shifted defender"), TEXT("40.8"), TEXT("40.7"));
        Example->Reject(*this, TEXT("Changed unit display"), TEXT(R"("unit_display_name":"Leader")"), TEXT(R"("unit_display_name":"Guard")"));
        Example->Reject(*this, TEXT("Crossed army"), TEXT(R"("army_id":"army-alpha","player_id":"player-a","unit_placements")"),
            TEXT(R"("army_id":"army-beta","player_id":"player-a","unit_placements")"));
        Example->Reject(*this, TEXT("Wrong physical unit"), TEXT(R"("unit_instance_id":"army-alpha:leader","model_instance_id":"army-alpha:leader:000001589:infernal-enrapturess:001")"),
            TEXT(R"("unit_instance_id":"army-alpha:guard","model_instance_id":"army-alpha:leader:000001589:infernal-enrapturess:001")"));
        Example->Reject(*this, TEXT("Wrong opening snapshot"), TEXT(R"("evaluated_model_instance_ids":["army-alpha:leader:000001589:infernal-enrapturess:001"])"),
            TEXT(R"("evaluated_model_instance_ids":["army-alpha:guard:000001142:alluress:001"])"));
        Example->Reject(*this, TEXT("Leader facing in state"), TEXT(R"("degrees":23.5)"), TEXT(R"("degrees":23.6)"));
        Example->Reject(*this, TEXT("Leader on board"), TEXT(R"("x_inches":25.25)"), TEXT(R"("x_inches":25.2500000000001)"));
        Example->Reject(*this, TEXT("Guard in state"), TEXT(R"("x":31.25)"), TEXT(R"("x":31.5)"));
        Example->Reject(*this, TEXT("Guard on board"), TEXT(R"("facing_degrees":16.5)"), TEXT(R"("facing_degrees":17.5)"));
        Example->Reject(*this, TEXT("Changed in both representations"), TEXT("27.25"), TEXT("27.5"));
        Example->Reject(*this, TEXT("Unsupported Leader height"), TEXT(R"("x_inches":25.25,"y_inches":55.5,"z_inches":0)"),
            TEXT(R"("x_inches":25.25,"y_inches":55.5,"z_inches":1)"));
    }
    Reviewed->Poses.Swap(0, 1);
    TestFalse(TEXT("Review cannot change member order"), ReadProjection(A.Envelope, A.Checkpoint, A.Candidate));
    Reviewed->Poses.Pop();
    TestFalse(TEXT("All eleven reviewed poses required"), ReadProjection(B.Envelope, B.Checkpoint, B.Candidate));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495FormTest,
    "Warhammer.LiveCore.Unit.Attached495.Form", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495FormTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    if (!Example.Load() || !Example.Candidate.Deployment) { AddError(TEXT("Missing placement.")); return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = Example.Candidate.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    {
        if (!TestTrue(TEXT("B's order is pending"), Example.Load(true, Reviewed, EStage::Order) &&
            Example.Candidate.AttachedOrder && !Example.Candidate.AttachedForms)) { return false; }
        // Read B then A into the same presentation to exercise removal of B's controls.
        for (const bool bViewerB : {true, false})
        {
            const auto& State = Example.Candidate;
            if (!TestTrue(TEXT("The form replaces the order and never opens generic controls"),
                Example.Load(bViewerB, Reviewed, EStage::Form, First) && Example.Checkpoint.Stage == EStage::Form &&
                Example.Checkpoint.Placed() && !State.AttachedOrder && !State.AttachedDeployment &&
                !State.Deployment && State.Options.IsEmpty() && !State.OpeningButtonOffer())) { return false; }
            const auto& Offer = State.AttachedForms;
            if (bViewerB)
            {
                const auto& Options = Example.Envelope->GetObjectField(TEXT("projection"))->
                    GetObjectField(TEXT("pending_decision"))->GetArrayField(TEXT("options"));
                if (!TestTrue(TEXT("B receives exactly three buttons from the current request"), Offer &&
                    Offer->ProjectionVersion == State.ProjectionVersion && Offer->Choices.Num() == 3 && Options.Num() == 3 &&
                    State.RequestId.Equals(Example.Checkpoint.RequestId, ESearchCase::CaseSensitive) &&
                    State.RequestType == TEXT("select_faction_rule_battle_round_option"))) { return false; }
                for (int32 Index = 0; Index < Options.Num(); ++Index)
                {
                    const auto Option = Options[Index]->AsObject();
                    const auto& Choice = Offer->Choices[Index];
                    TestTrue(TEXT("Each label selects its exact issued option"),
                        Choice.Id.Equals(Option->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive) &&
                        Choice.Label.Equals(Option->GetStringField(TEXT("label")), ESearchCase::CaseSensitive));
                }
            }
            else
            {
                TestTrue(TEXT("A gets no form or private request"), !Offer && State.RequestId.IsEmpty() && State.RequestType.IsEmpty());
            }
            for (const auto Other : {EEffect::None, First == EEffect::Commander ? EEffect::Shadow : EEffect::Commander})
            {
                auto Wrong = Example.Checkpoint;
                Wrong.First = Other;
                auto Rejected = Example.Candidate;
                TestFalse(TEXT("No missing or contradictory effect history"),
                    ReadProjection(Example.Envelope, Wrong, Rejected));
            }
            Example.Reject(*this, TEXT("A cannot own the form"), TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"));
            Example.Reject(*this, TEXT("Wrong ability"), TEXT("000001148:shadow-form"), TEXT("000001148:other"));
            Example.Reject(*this, TEXT("Wrong source unit throughout"), TEXT(R"("source_unit_instance_id":"army-beta:defender")"),
                TEXT(R"("source_unit_instance_id":"army-alpha:leader")"));
            Example.Reject(*this, TEXT("Source hash drift"), TEXT("5061a93b"), TEXT("5061a93c"));
            Example.Reject(*this, TEXT("One option hash drift"), TEXT("191ed42d"), TEXT("191ed42e"));
            Example.Reject(*this, TEXT("Wrong clause"), TEXT("belakor-shadow-lord-shadow-legion"), TEXT("belakor-shadow-lord-other"));
            Example.Reject(*this, TEXT("Wrong label"), TEXT("Pall of Despair"), TEXT("Pall of Doom"));
            Example.Reject(*this, TEXT("Substituted aura option and candidate"), TEXT("0a79fd4936eced08"), TEXT("08a0b31ed26719ce"));
            Example.Reject(*this, TEXT("Duplicated form source"), TEXT("000001148:10"), TEXT("000001148:8"));
            Example.Reject(*this, TEXT("Wrong interaction"), TEXT("opportunity_window"), TEXT("ordered_sequencing"));
            Example.Reject(*this, TEXT("No public A CP"), TEXT(R"("player_id":"player-a","command_points":0)"),
                TEXT(R"("player_id":"player-a","command_points":1)"));
            Example.Reject(*this, TEXT("Placement stays fixed"), TEXT("27.25"), TEXT("27.5"));
            if (First == EEffect::Commander)
            {
                Example.Reject(*this, TEXT("Missing B gain"), TEXT(R"("command_points":1)"), TEXT(R"("command_points":0)"));
                Example.Reject(*this, TEXT("Substituted gain source"), TEXT("strategic-commander"), TEXT("other-source"));
                Example.Reject(*this, TEXT("Wrong gain recipient"), TEXT("command-point:player-b"), TEXT("command-point:player-a"));
                Example.Reject(*this, TEXT("Wrong amount"), TEXT(R"("amount":1)"), TEXT(R"("amount":2)"));
            }
            else
            {
                Example.Reject(*this, TEXT("No premature gain from Shadow Form"), TEXT(R"("player_id":"player-b","command_points":0)"),
                    TEXT(R"("player_id":"player-b","command_points":1)"));
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495MovementTest,
    "Warhammer.LiveCore.Unit.Attached495.Movement", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495MovementTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    if (!Example.Load() || !Example.Candidate.Deployment) { AddError(TEXT("Missing placement.")); return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = Example.Candidate.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    {
        for (bool bViewerB : {false, true})
        {
            const auto& State = Example.Candidate;
            if (!TestTrue(TEXT("Begin with B's three buttons"), Example.Load(true, Reviewed, EStage::Form, First) &&
                State.AttachedForms && State.AttachedForms->Choices.Num() == 3) ||
                !TestTrue(TEXT("A's unanswered Movement replaces B's form for both players"),
                    Example.Load(bViewerB, Reviewed, EStage::Movement, First) &&
                    Example.Checkpoint.Stage == EStage::Movement && Example.Checkpoint.Follows(EStage::Form) &&
                    !State.AttachedHold && !State.AttachedForms && !State.AttachedOrder && !State.AttachedDeployment && !State.Deployment &&
                    State.Options.IsEmpty() && !State.OpeningButtonOffer() && State.PublicPoints && State.PublicPoints->CommandA == 1 &&
                    State.PublicPoints->CommandB == 2 && !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB &&
                    State.PublicPoints->ViewerPlayerId == State.ViewerPlayerId &&
                    State.PublicPoints->Revision == State.ProjectionRevision &&
                    State.PublicPoints->ProjectionVersion == State.ProjectionVersion)) { return false; }
            if (bViewerB)
            {
                TestTrue(TEXT("B receives no unit button or active request"),
                    !State.AttachedUnit && State.RequestId.IsEmpty() && State.RequestType.IsEmpty());
            }
            else
            {
                TestTrue(TEXT("A's sole button binds both components to A's Movement delivery"),
                    State.AttachedUnit && State.AttachedUnit->ProjectionVersion == State.ProjectionVersion &&
                    State.AttachedUnit->UnitId.Equals(Reviewed->Offer.UnitId, ESearchCase::CaseSensitive) &&
                    State.RequestType == TEXT("select_movement_unit") &&
                    State.RequestId.Equals(Example.Checkpoint.RequestId, ESearchCase::CaseSensitive));
                auto Invalidated = State;
                LiveCoreProtocol::InvalidateProjectionPresentation(Invalidated);
                TestFalse(TEXT("Invalidation drops the unit button"), Invalidated.AttachedUnit.IsValid());
            }
            auto MissingOrder = Example.Checkpoint;
            MissingOrder.First = EEffect::None;
            auto Rejected = State;
            TestFalse(TEXT("A final board alone does not prove the order"), ReadProjection(Example.Envelope, MissingOrder, Rejected));
            Example.Reject(*this, TEXT("Unknown Movement actor"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-c")"), true);
            Example.Header->GetObjectField(TEXT("lifecycle_status"))->SetStringField(TEXT("actor_id"), TEXT("player-b"));
            FCheckpoint OtherActor;
            TestTrue(TEXT("B's Movement metadata cannot follow Shadow Form"),
                ReadMetadata(Example.Header, State.ViewerPlayerId, OtherActor) && OtherActor.Stage == EStage::DefenderMovement &&
                !OtherActor.Follows(EStage::Form));
            Example.RejectResult(*this, TEXT("Wrong Movement actor"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"), 1);
            Example.Reject(*this, TEXT("Wrong phase"), TEXT(R"("current_battle_phase":"movement")"), TEXT(R"("current_battle_phase":"command")"));
            Example.Reject(*this, TEXT("Wrong step"), TEXT("move-units-step"), TEXT("reinforcements-step"));
            Example.Reject(*this, TEXT("A later action"), TEXT("select_movement_unit"), TEXT("select_movement_action"));
            Example.Reject(*this, TEXT("Selection cannot target one component"), TEXT(R"("option_id":"attached-unit:army-alpha:guard")"),
                TEXT(R"("option_id":"army-alpha:guard")"));
            Example.Reject(*this, TEXT("Wrong battlefield reference"), TEXT(R"("reference_id":"attached-unit:army-alpha:guard")"),
                TEXT(R"("reference_id":"army-beta:defender")"));
            Example.Reject(*this, TEXT("Replaced candidate"), TEXT(R"("candidate_option_ids":["attached-unit:army-alpha:guard"])"),
                TEXT(R"("candidate_option_ids":["army-alpha:leader"])"));
            Example.Reject(*this, TEXT("Both components required"), TEXT(R"("army-alpha:guard","army-alpha:leader")"), TEXT(R"("army-alpha:guard")"));
            Example.Reject(*this, TEXT("Movement must include the Leader"), TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-alpha:leader:000001589:infernal-enrapturess:001")"), TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-alpha:guard:000001142:alluress:001")"));
            Example.Reject(*this, TEXT("All models remain on the battlefield"), TEXT(R"("unit_location":"battlefield")"), TEXT(R"("unit_location":"reserves")"));
            Example.Reject(*this, TEXT("Leader must stay at the reviewed pose"), TEXT("25.25"), TEXT("25.5"));
            Example.Reject(*this, TEXT("Defender cannot move"), TEXT("40.8"), TEXT("41.8"));
            Example.Reject(*this, TEXT("Strategic Commander granted once"), TEXT("command-point:player-b:round-01:000002"),
                TEXT("command-point:player-b:round-01:000001"));
            Example.Reject(*this, TEXT("Wrong Commander source"), TEXT("strategic-commander"), TEXT("other-source"));
            Example.Reject(*this, TEXT("Command gains are exempt"), TEXT(R"("cap_exempt":true)"), TEXT(R"("cap_exempt":false)"));
            Example.Reject(*this, TEXT("Wrong active player for both gains"), TEXT("active-player-a"), TEXT("active-player-b"));
            Example.Reject(*this, TEXT("Missing A command point"), TEXT(R"("command_points":1)"), TEXT(R"("command_points":0)"));
            Example.Reject(*this, TEXT("Missing B command point"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"));
            Example.Reject(*this, TEXT("No score change"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495ActionTest,
    "Warhammer.LiveCore.Unit.Attached495.Action", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495ActionTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    if (!Example.Load() || !Example.Candidate.Deployment) { AddError(TEXT("Missing placement.")); return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = Example.Candidate.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    const auto& State = Example.Candidate;
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    {
        for (const bool bViewerB : {false, true})
        {
            if (!TestTrue(TEXT("Begin with A's unit button"), Example.Load(false, Reviewed, EStage::Movement, First) &&
                State.AttachedUnit && !State.RequestId.IsEmpty()) ||
                !TestTrue(TEXT("Selecting both components replaces A's unit button with a hold available only to A"),
                    Example.Load(bViewerB, Reviewed, EStage::Action, First) && Example.Checkpoint.Stage == EStage::Action &&
                    Example.Checkpoint.Follows(EStage::Movement) && !Example.Checkpoint.Follows(EStage::Form) &&
                    !Example.Checkpoint.Follows(EStage::Action) &&
                    (bViewerB ? ClearedControls(State) : HoldOnly(State, Reviewed->Offer.UnitId)) &&
                    State.PublicPoints && State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 2 &&
                    !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB &&
                    State.PublicPoints->ViewerPlayerId == State.ViewerPlayerId &&
                    State.PublicPoints->Revision == State.ProjectionRevision &&
                    State.PublicPoints->ProjectionVersion == State.ProjectionVersion)) { return false; }
            if (!bViewerB)
            {
                TestEqual(TEXT("A's hold uses the authenticated action alias"), State.RequestId, Example.Checkpoint.RequestId);
                auto Cleared = State;
                LiveCoreProtocol::InvalidateProjectionPresentation(Cleared);
                TestTrue(TEXT("Invalidation erases A's hold"), ClearedControls(Cleared));
            }
            auto Missing = Example.Checkpoint;
            Missing.First = EEffect::None;
            auto Rejected = State;
            TestFalse(TEXT("No action without the earlier order"), ReadProjection(Example.Envelope, Missing, Rejected));
            Missing = Example.Checkpoint;
            Missing.Expected.Reset();
            TestFalse(TEXT("No action without the reviewed placement"), ReadProjection(Example.Envelope, Missing, Rejected));
            Example.Reject(*this, TEXT("Unknown action owner in metadata"), TEXT(R"("actor_id":"player-a")"),
                TEXT(R"("actor_id":"player-c")"), true);
            Example.Header->GetObjectField(TEXT("lifecycle_status"))->SetStringField(TEXT("actor_id"), TEXT("player-b"));
            FCheckpoint OtherActor;
            TestTrue(TEXT("B's action cannot follow A's Movement selection"),
                ReadMetadata(Example.Header, State.ViewerPlayerId, OtherActor) && OtherActor.Stage == EStage::DefenderAction &&
                !OtherActor.Follows(EStage::Movement));
            Example.Reject(*this, TEXT("Wrong action owner in projection"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
            Example.Reject(*this, TEXT("No second unit selection"), TEXT("select_movement_action"), TEXT("select_movement_unit"));
            Example.Reject(*this, TEXT("Wrong Movement step"), TEXT("move-units-step"), TEXT("reinforcements-step"));
            Example.Reject(*this, TEXT("Decision targets one physical unit"), TEXT(R"("unit_instance_id":"attached-unit:army-alpha:guard"})"),
                TEXT(R"("unit_instance_id":"army-alpha:guard"})"));
            Example.Reject(*this, TEXT("Action targets one physical unit"), TEXT(R"("unit_instance_id":"attached-unit:army-alpha:guard","movement_mode":"normal")"),
                TEXT(R"("unit_instance_id":"army-alpha:leader","movement_mode":"normal")"));
            Example.Reject(*this, TEXT("Wrong selected entity"), TEXT(R"("selected_entity_ids":["attached-unit:army-alpha:guard"])"),
                TEXT(R"("selected_entity_ids":["army-alpha:guard"])"));
            Example.Reject(*this, TEXT("No battlefield selection"), TEXT(R"("selected_or_acting_entity_ids":["attached-unit:army-alpha:guard"])"),
                TEXT(R"("selected_or_acting_entity_ids":[])"));
            Example.Reject(*this, TEXT("No battlefield candidates"), TEXT(R"("legal_candidate_refs":[])"),
                TEXT(R"("legal_candidate_refs":[{"reference_kind":"decision_option","reference_id":"advance"}])"));
            Example.Reject(*this, TEXT("Different interaction"), TEXT("finite_option_list"), TEXT("entity_selection"));
            Example.Reject(*this, TEXT("Wrong candidate order"), TEXT(R"(["advance","normal_move","remain_stationary"])"),
                TEXT(R"(["normal_move","advance","remain_stationary"])"));
            Example.Reject(*this, TEXT("Substituted option"), TEXT(R"("option_id":"normal_move")"), TEXT(R"("option_id":"advance")"));
            Example.Reject(*this, TEXT("Changed label"), TEXT("Normal Move"), TEXT("Fall Back"));
            Example.Reject(*this, TEXT("Wrong mode"), TEXT(R"("movement_mode":"advance")"), TEXT(R"("movement_mode":"normal")"));
            Example.Reject(*this, TEXT("Wrong movement action"), TEXT(R"("movement_phase_action":"normal_move")"),
                TEXT(R"("movement_phase_action":"remain_stationary")"));
            Example.Reject(*this, TEXT("No replacement hold ID"), TEXT(R"("option_id":"remain_stationary")"),
                TEXT(R"("option_id":"normal_move")"));
            Example.Reject(*this, TEXT("Cannot hold the Leader alone"),
                TEXT(R"("unit_instance_id":"attached-unit:army-alpha:guard","model_movements")"),
                TEXT(R"("unit_instance_id":"army-alpha:leader","model_movements")"));
            Example.Reject(*this, TEXT("No path for remaining stationary"), TEXT(R"("witness":null)"), TEXT(R"("witness":{})"));
            Example.Reject(*this, TEXT("No movement for remaining stationary"), TEXT(R"("model_movements":[])"), TEXT(R"("model_movements":[{}])"));
            Example.Reject(*this, TEXT("No distance for remaining stationary"), TEXT(R"("movement_inches":0)"), TEXT(R"("movement_inches":1)"));
            Example.Reject(*this, TEXT("Leader has not moved"), TEXT("25.25"), TEXT("25.5"));
            Example.Reject(*this, TEXT("Guard has not moved"), TEXT("27.25"), TEXT("27.5"));
            Example.Reject(*this, TEXT("Defender has not moved"), TEXT("40.8"), TEXT("40.7"));
            Example.Reject(*this, TEXT("No CP change"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"));
            Example.Reject(*this, TEXT("No VP change"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"));
        }
    }
    // A different roster order is valid on first open, but cannot change after review.
    FExample GuardFirst;
    if (!TestFalse(TEXT("A different roster order cannot replace the reviewed placement"),
            GuardFirst.Load(false, Reviewed, EStage::Movement, EEffect::Commander, true)) ||
        !TestTrue(TEXT("A fresh review can start with Bodyguards first"),
            GuardFirst.Load(false, nullptr, EStage::Deployment, EEffect::None, true) && GuardFirst.Candidate.Deployment))
    { return false; }
    auto Reordered = MakeShared<FReviewedPlacement>();
    Reordered->Offer = GuardFirst.Candidate.Deployment.GetValue();
    Reordered->Poses = ReviewedPoses(Reordered->Offer);
    TestTrue(TEXT("Both players retain the reordered roster through selection"),
        GuardFirst.Load(false, Reordered, EStage::Movement, EEffect::Commander, true) && GuardFirst.Candidate.AttachedUnit &&
        GuardFirst.Load(false, Reordered, EStage::Action, EEffect::Commander, true) && HoldOnly(GuardFirst.Candidate, Reordered->Offer.UnitId) &&
        GuardFirst.Load(true, Reordered, EStage::Action, EEffect::Commander, true) && ClearedControls(GuardFirst.Candidate));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495OverwatchTest,
    "Warhammer.LiveCore.Unit.Attached495.Overwatch", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495OverwatchTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this);
    FExample Example;
    const auto& State = Example.Candidate;
    if (!TestTrue(TEXT("Synthetic attached deployment and Overwatch"), !Reaction.IsEmpty() &&
        Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    {
        for (const bool bViewerB : {false, true})
        {
            if (!TestTrue(TEXT("Start with A's issued hold"), Example.Load(false, Reviewed, EStage::Action, First) &&
                HoldOnly(State, Reviewed->Offer.UnitId)) ||
                !TestTrue(TEXT("Only B can decline Fire Overwatch after A's action"),
                    Example.Load(bViewerB, Reviewed, EStage::Overwatch, First, /*bGuardFirst=*/false, Reaction) &&
                    Example.Checkpoint.Stage == EStage::Overwatch && Example.Checkpoint.Follows(EStage::Action) &&
                    !Example.Checkpoint.Follows(EStage::Movement) && !Example.Checkpoint.Follows(EStage::Overwatch) &&
                    (bViewerB ? DeclineOnly(State, Reviewed->Offer.UnitId) : ClearedControls(State)) &&
                    State.PublicPoints && State.PublicPoints->CommandA == 1 &&
                    State.PublicPoints->CommandB == 2 && !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB &&
                    State.PublicPoints->ViewerPlayerId == State.ViewerPlayerId &&
                    State.PublicPoints->Revision == State.ProjectionRevision &&
                    State.PublicPoints->ProjectionVersion == State.ProjectionVersion)) { return false; }
            auto Missing = Example.Checkpoint;
            auto Rejected = State;
            Missing.Expected.Reset();
            TestFalse(TEXT("No Overwatch without the reviewed poses"), ReadProjection(Example.Envelope, Missing, Rejected));
            Missing = Example.Checkpoint;
            Missing.First = EEffect::None;
            TestFalse(TEXT("No Overwatch without the earlier order"), ReadProjection(Example.Envelope, Missing, Rejected));
            Example.Header->GetObjectField(TEXT("lifecycle_status"))->SetStringField(TEXT("actor_id"), TEXT("player-a"));
            FCheckpoint Reversed;
            TestTrue(TEXT("A's reaction metadata cannot follow A's hold"),
                ReadMetadata(Example.Header, State.ViewerPlayerId, Reversed) && Reversed.Stage == EStage::DefenderOverwatch &&
                !Reversed.Follows(EStage::Action));
            Example.Reject(*this, TEXT("Metadata must name a player"), TEXT(R"("actor_id":"player-b")"),
                TEXT(R"("actor_id":"spectator")"), true);
            Example.Reject(*this, TEXT("B owns the reaction"), TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"));
            Example.Reject(*this, TEXT("A is still active"), TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
            Example.Reject(*this, TEXT("B alone is eligible"), TEXT(R"("eligible_player_ids":["player-b"])"),
                TEXT(R"("eligible_player_ids":["player-a"])"));
            Example.Reject(*this, TEXT("Only Fire Overwatch"), TEXT("core:fire-overwatch"), TEXT("core:rapid-ingress"));
            Example.Reject(*this, TEXT("Only the end of opponent Movement"), TEXT("end_opponent_movement_phase"), TEXT("end_movement_phase"));
            Example.Reject(*this, TEXT("Scoped window required"), TEXT("view-window-"), TEXT("wrong-window-"));
            Example.Reject(*this, TEXT("Scoped catalog record required"), TEXT("view-record-"), TEXT("wrong-record-"));
            Example.Reject(*this, TEXT("One CP price"), TEXT(R"("command_point_cost":1)"), TEXT(R"("command_point_cost":2)"));
            Example.Reject(*this, TEXT("Must be declinable"), TEXT(R"("declinable":true)"), TEXT(R"("declinable":false)"));
            Example.Reject(*this, TEXT("Binding is not a submission"), TEXT("stratagem_target_submission"), TEXT("stratagem_target_binding"));
            Example.Reject(*this, TEXT("Missing proposal copy"), TEXT(R"("pending_proposal":)"), TEXT(R"("other_proposal":)"));
            Example.Reject(*this, TEXT("Retired unit option"), TEXT(R"("reference_id":"submit_parameterized_payload")"),
                TEXT(R"("reference_id":"attached-unit:army-alpha:guard")"));
            Example.Reject(*this, TEXT("No prior stratagem use"), TEXT(R"("public_stratagem_use_records":[])"),
                TEXT(R"("public_stratagem_use_records":[{}])"));
            Example.Reject(*this, TEXT("No spend by B"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"));
            Example.Reject(*this, TEXT("A retains its point"), TEXT(R"("command_points":1)"), TEXT(R"("command_points":0)"));
            Example.Reject(*this, TEXT("No scoring"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"));
            Example.Reject(*this, TEXT("Leader stayed"), TEXT("25.25"), TEXT("25.5"));
            Example.Reject(*this, TEXT("Bodyguards stayed"), TEXT("27.25"), TEXT("27.5"));
            Example.Reject(*this, TEXT("Defender stayed"), TEXT("40.8"), TEXT("40.7"));
            // Replace only the top-level copy with a different valid-looking catalog alias.
            const auto View = Example.Envelope->GetObjectField(TEXT("projection"));
            const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
            Proposal->GetObjectField(TEXT("catalog_record"))->SetStringField(TEXT("record_id"),
                TEXT("view-record-") + FString::ChrN(64, bViewerB ? 'c' : 'd'));
            TestFalse(TEXT("All three issued proposal copies must agree"), ReadProjection(Example.Envelope, Example.Checkpoint, Rejected));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495ShootingWindowTest,
    "Warhammer.LiveCore.Unit.Attached495.ShootingWindow", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495ShootingWindowTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this);
    FExample Example;
    const auto& State = Example.Candidate;
    if (!TestTrue(TEXT("Start with A's attached group"), !Reaction.IsEmpty() && Example.Load() && State.Deployment))
    { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    {
        for (const bool bViewerB : {false, true})
        {
            if (!TestTrue(TEXT("Start with B's Fire Overwatch decline"),
                Example.Load(true, Reviewed, EStage::Overwatch, First, /*bGuardFirst=*/false, Reaction) && DeclineOnly(State, Reviewed->Offer.UnitId)) ||
                !TestTrue(TEXT("Only A can answer the Shooting window after Overwatch"),
                    Example.Load(bViewerB, Reviewed, EStage::ShootingWindow, First) &&
                    Example.Checkpoint.Stage == EStage::ShootingWindow && Example.Checkpoint.Follows(EStage::Overwatch) &&
                    !Example.Checkpoint.Follows(EStage::Action) && !Example.Checkpoint.Follows(EStage::ShootingWindow) &&
                    !Example.Checkpoint.Follows(EStage::WarpSurge) &&
                    (bViewerB ? ClearedControls(State) : DraughtOnly(State, Reviewed->Offer.UnitId)) &&
                    State.PublicPoints && State.PublicPoints->CommandA == 1 &&
                    State.PublicPoints->CommandB == 2 && !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB &&
                    State.PublicPoints->ViewerPlayerId == State.ViewerPlayerId &&
                    State.PublicPoints->Revision == State.ProjectionRevision &&
                    State.PublicPoints->ProjectionVersion == State.ProjectionVersion)) { return false; }

            Example.Reject(*this, TEXT("Unknown stratagem actor"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-c")"), true);
            const auto Status = Example.Header->GetObjectField(TEXT("lifecycle_status"));
            Status->SetStringField(TEXT("actor_id"), TEXT("player-b"));
            FCheckpoint OtherActor;
            TestTrue(TEXT("B's stratagem metadata cannot authorize Draught after Overwatch"),
                ReadMetadata(Example.Header, State.ViewerPlayerId, OtherActor) && OtherActor.Stage == EStage::BindingShadow &&
                !OtherActor.Follows(EStage::Overwatch));
            Example.Reject(*this, TEXT("A owns the offer"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
            Example.Reject(*this, TEXT("Shooting phase required"), TEXT(R"("current_battle_phase":"shooting")"),
                TEXT(R"("current_battle_phase":"movement")"));
            Example.Reject(*this, TEXT("No leftover proposal"), TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"));
            Example.Reject(*this, TEXT("Finite window only"), TEXT(R"("finite":true)"), TEXT(R"("finite":false)"));
            Example.Reject(*this, TEXT("Scoped timing alias"), TEXT("view-window-"), TEXT("wrong-window-"));
            Example.Reject(*this, TEXT("No prior shots"), TEXT(R"("shot_unit_instance_ids":[])"),
                TEXT(R"("shot_unit_instance_ids":["army-alpha:leader"])"));
            Example.Reject(*this, TEXT("Both candidate IDs required"), TEXT(R"("candidate_option_ids":["decline_stratagem_window",)"),
                TEXT(R"("candidate_option_ids":[)"));
            Example.Reject(*this, TEXT("No paid decline"), TEXT(R"("submission_kind":"decline_stratagem_window")"),
                TEXT(R"("submission_kind":"decline_stratagem_window","cost":1)"));
            Example.Reject(*this, TEXT("Target is the whole group"), TEXT(R"("target_unit_instance_id":"attached-unit:army-alpha:guard")"),
                TEXT(R"("target_unit_instance_id":"army-alpha:guard")"));
            Example.Reject(*this, TEXT("Verified detachment offer"), TEXT("000008437004"), TEXT("000008437005"));
            Example.Reject(*this, TEXT("Catalog must be active"), TEXT(R"("disabled":false)"), TEXT(R"("disabled":true)"));
            Example.Reject(*this, TEXT("One CP price"), TEXT(R"("command_point_cost":1)"), TEXT(R"("command_point_cost":2)"));
            Example.Reject(*this, TEXT("No stratagem played"), TEXT(R"("public_stratagem_use_records":[])"),
                TEXT(R"("public_stratagem_use_records":[{}])"));
            Example.Reject(*this, TEXT("B spent no CP"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"));
            Example.Reject(*this, TEXT("No scoring"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"));
            Example.Reject(*this, TEXT("Leader stayed"), TEXT("25.25"), TEXT("25.5"));
            Example.Reject(*this, TEXT("Bodyguards stayed"), TEXT("27.25"), TEXT("27.5"));
            Example.Reject(*this, TEXT("Defender stayed"), TEXT("40.8"), TEXT("40.7"));
            const auto Decision = Example.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
            Decision->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"))->
                SetStringField(TEXT("timing_window_id"), TEXT("view-window-") + FString::ChrN(64, '4'));
            auto Rejected = State;
            TestFalse(TEXT("Both copies of A's context agree"), ReadProjection(Example.Envelope, Example.Checkpoint, Rejected));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495ShootingUnitTest,
    "Warhammer.LiveCore.Unit.Attached495.ShootingUnit", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495ShootingUnitTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    const auto& State = Example.Candidate;
    if (!TestTrue(TEXT("Start with the reviewed placement"), Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const auto Choice : {EDraught::Pass, EDraught::Use})
    {
        const bool bUse = Choice == EDraught::Use;
        for (const bool bViewerB : {false, true})
        {
            const auto& Checked = Example.Checkpoint;
            if (!TestTrue(TEXT("Start with this player's Shooting window"),
                Example.Load(bViewerB, Reviewed, EStage::ShootingWindow, EEffect::Commander) &&
                (bViewerB ? ClearedControls(State) : DraughtOnly(State, Reviewed->Offer.UnitId))) ||
                !TestTrue(TEXT("Only A can select the attached shooter and neither player can end Shooting"),
                    Example.FinishDraught(Choice) && Checked.Stage == EStage::ShootingUnit &&
                    Checked.DraughtResultId == (bUse ? PaidResult(bViewerB) : FString()) &&
                    Checked.Follows(EStage::ShootingWindow) && !Checked.Follows(EStage::Overwatch) &&
                    !Checked.Follows(EStage::ShootingUnit) && Checked.PriorRequests.Contains(Checked.DraughtRequest) &&
                    (bViewerB ? ClearedControls(State) : ShooterOnly(State, Reviewed->Offer.UnitId)) &&
                    State.PublicPoints && State.PublicPoints->CommandA == (bUse ? 0 : 1) &&
                    State.PublicPoints->CommandB == 2 && !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB &&
                    State.PublicPoints->ViewerPlayerId == State.ViewerPlayerId && State.PublicPoints->Revision == Checked.Revision &&
                    State.PublicPoints->ProjectionVersion == State.ProjectionVersion)) { return false; }

            auto Rejected = State;
            auto Wrong = Checked;
            Wrong.DraughtChoice = EDraught::None;
            TestFalse(TEXT("The board alone cannot confirm a choice"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong.DraughtChoice = bUse ? EDraught::Pass : EDraught::Use;
            TestFalse(TEXT("The ledger must match A's command"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.ShootingWindowId.Reset();
            TestFalse(TEXT("The receipt needs this player's window"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.ShootingRecordId.Reset();
            TestFalse(TEXT("The receipt needs this player's catalog record"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.PriorRequests.Remove(Checked.DraughtRequest);
            TestFalse(TEXT("The receipt needs this player's retired request"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Example.Reject(*this, TEXT("Unknown Shooting actor"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-c")"), true);
            Example.Header->GetObjectField(TEXT("lifecycle_status"))->SetStringField(TEXT("actor_id"), TEXT("player-b"));
            FCheckpoint OtherActor;
            TestTrue(TEXT("B's Shooting selection follows A's Overwatch decline, never A's Draught of Terror"),
                ReadMetadata(Example.Header, State.ViewerPlayerId, OtherActor) && OtherActor.Stage == EStage::DefenderShooting &&
                !OtherActor.Follows(EStage::ShootingWindow) && OtherActor.Follows(EStage::DefenderOverwatch));
            Example.RejectResult(*this, TEXT("A owns the decision"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"), 1);
            Example.Reject(*this, TEXT("Still in Shooting"), TEXT(R"("current_battle_phase":"shooting")"),
                TEXT(R"("current_battle_phase":"movement")"));
            Example.Reject(*this, TEXT("The shooter is the group"), TEXT(R"("payload":{"unit_instance_id":"attached-unit:army-alpha:guard"})"),
                TEXT(R"("payload":{"unit_instance_id":"army-alpha:leader"})"));
            Example.Reject(*this, TEXT("The issued label names both components"),
                TEXT("Attached Unit: Daemonettes / Infernal Enrapturess"), TEXT("Daemonettes"));
            Example.Reject(*this, TEXT("End Shooting skips exactly the group"), TEXT(R"("skipped_unit_ids":["attached-unit:army-alpha:guard"])"),
                TEXT(R"("skipped_unit_ids":[])"));
            Example.Reject(*this, TEXT("Check the completion payload"), TEXT("shooting_phase_complete"), TEXT("movement_phase_complete"));
            Example.Reject(*this, TEXT("Check the issued candidate list"), TEXT(R"("candidate_option_ids":["attached-unit:army-alpha:guard",)"),
                TEXT(R"("candidate_option_ids":[)"));
            Example.Reject(*this, TEXT("No stale battlefield reference"), TEXT(R"("reference_id":"complete_shooting_phase")"),
                TEXT(R"("reference_id":"decline_stratagem_window")"));
            Example.Reject(*this, TEXT("A's balance matches the choice"), bUse ? TEXT(R"("command_points":0)") : TEXT(R"("command_points":1)"),
                bUse ? TEXT(R"("command_points":1)") : TEXT(R"("command_points":0)"));
            Example.Reject(*this, TEXT("B retains both points"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"));
            Example.Reject(*this, TEXT("No scoring"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"));
            Example.Reject(*this, TEXT("Leader stayed"), TEXT("25.25"), TEXT("25.5"));
            Example.Reject(*this, TEXT("Bodyguards stayed"), TEXT("27.25"), TEXT("27.5"));
            Example.Reject(*this, TEXT("Defender stayed"), TEXT("40.8"), TEXT("40.7"));
            if (!bUse)
            {
                Example.Reject(*this, TEXT("Passing leaves no use record"), TEXT(R"("public_stratagem_use_records":[])"),
                    TEXT(R"("public_stratagem_use_records":[{}])"));
                continue;
            }
            Example.Reject(*this, TEXT("The spend is one CP"), TEXT(R"("amount":-1)"), TEXT(R"("amount":1)"));
            Example.Reject(*this, TEXT("No CP discount"), TEXT(R"("command_point_modifier_ids":[])"),
                TEXT(R"("command_point_modifier_ids":["discount"])"));
            Example.Reject(*this, TEXT("The spend names this use"), TEXT(R"("source_id":"stratagem-use:player-a:round-01:000001")"),
                TEXT(R"("source_id":"stratagem-use:player-a:round-01:000002")"));
            Example.Reject(*this, TEXT("The use names the spend"), TEXT(R"("command_point_transaction_id":"command-point:player-a:round-01:000002")"),
                TEXT(R"("command_point_transaction_id":"command-point:player-a:round-01:000001")"));
            Example.Reject(*this, TEXT("Use the prior request from this viewer"), Checked.DraughtRequest,
                TEXT("view-request-") + FString::ChrN(64, bViewerB ? 'b' : 'a'));
            Example.Reject(*this, TEXT("Use the prior timing window from this viewer"), Checked.ShootingWindowId,
                TEXT("view-window-") + FString::ChrN(64, bViewerB ? 'c' : 'd'));
            Example.Reject(*this, TEXT("Use a viewer-scoped result"), TEXT("view-result-"), TEXT("other-result-"));
            Example.RejectResult(*this, TEXT("A second shooter view must preserve the paid result"),
                Checked.DraughtResultId, UnseenResult(), 1);
            Example.Reject(*this, TEXT("Check the paid option"), TEXT("use-stratagem:000008437004:target:attached-unit:army-alpha:guard"),
                TEXT("decline_stratagem_window"));
            Example.Reject(*this, TEXT("The use targets the whole group"), TEXT(R"("target_unit_instance_id":"attached-unit:army-alpha:guard")"),
                TEXT(R"("target_unit_instance_id":"army-alpha:leader")"));
            Example.Reject(*this, TEXT("The effect belongs to the whole group"), TEXT(R"("affected_unit_instance_ids":["attached-unit:army-alpha:guard"])"),
                TEXT(R"("affected_unit_instance_ids":["army-alpha:guard"])"));
            Example.Reject(*this, TEXT("No unresolved effect"), TEXT(R"("effects_resolved":true)"), TEXT(R"("effects_resolved":false)"));
            Example.Reject(*this, TEXT("Match the full issued effect even with its original IR hash"),
                TEXT(R"("requires_own_turn":true)"), TEXT(R"("requires_own_turn":false)"));
            Wrong = Checked;
            Wrong.DraughtEffectDigest = FString::ChrN(64, '0');
            TestFalse(TEXT("An unrelated catalog digest cannot authorize the use"), ReadProjection(Example.Envelope, Wrong, Rejected));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495ShootingTypeTest,
    "Warhammer.LiveCore.Unit.Attached495.ShootingType", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495ShootingTypeTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    const auto& State = Example.Candidate;
    if (!TestTrue(TEXT("Start with the reviewed placement"), Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const auto Choice : {EDraught::Pass, EDraught::Use})
    {
        const bool bUse = Choice == EDraught::Use;
        for (const bool bViewerB : {false, true})
        {
            const auto& Checked = Example.Checkpoint;
            if (!TestTrue(TEXT("A alone can select the attached unit"), Example.Load(bViewerB, Reviewed,
                EStage::ShootingWindow, EEffect::Shadow) && Example.FinishDraught(Choice) &&
                (bViewerB ? ClearedControls(State) : ShooterOnly(State, Reviewed->Offer.UnitId)))) { return false; }
            auto Cleared = State;
            LiveCoreProtocol::InvalidateProjectionPresentation(Cleared);
            TestTrue(TEXT("Invalidation erases the shooter"), ClearedControls(Cleared));
            if (!TestTrue(TEXT("Only A after a free decline can choose Normal Shooting"),
                Example.SelectShooter() && Checked.Stage == EStage::ShootingType && Checked.Follows(EStage::ShootingUnit) &&
                Checked.DraughtResultId == (bUse ? PaidResult(bViewerB) : FString()) &&
                !Checked.Follows(EStage::ShootingWindow) && !Checked.Follows(EStage::ShootingType) &&
                Checked.PriorRequests.Contains(Checked.ShooterRequest) && Checked.PriorRequests.Contains(Checked.DraughtRequest) &&
                (bUse || bViewerB ? ClearedControls(State) : NormalOnly(State, Reviewed->Offer.UnitId)) &&
                NoAttacks(State) && State.PublicPoints && State.PublicPoints->CommandA == (bUse ? 0 : 1) &&
                State.PublicPoints->CommandB == 2 && State.PublicPoints->ViewerPlayerId == Checked.Viewer &&
                State.PublicPoints->Revision == Checked.Revision && State.PublicPoints->ProjectionVersion == State.ProjectionVersion))
            { return false; }
            Cleared = State;
            LiveCoreProtocol::InvalidateProjectionPresentation(Cleared);
            TestTrue(TEXT("Invalidation retires Normal Shooting"), ClearedControls(Cleared));

            auto Rejected = State;
            auto Wrong = Checked;
            Wrong.DraughtChoice = EDraught::None;
            TestFalse(TEXT("The type cannot replace the Draught receipt"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong.DraughtChoice = bUse ? EDraught::Pass : EDraught::Use;
            TestFalse(TEXT("The type preserves the choice"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.ShootingWindowId.Reset();
            TestFalse(TEXT("Keep the window through the type decision"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.ShootingRecordId.Reset();
            TestFalse(TEXT("Keep the catalog record through the type decision"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.PriorCursors.Add(ShooterResult(bViewerB));
            TestFalse(TEXT("A retired cursor cannot be the shooter result"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.ShooterResult = UnseenResult();
            TestFalse(TEXT("Keep this viewer's known shooter result"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            if (!bViewerB)
            {
                Wrong.ShooterRequest.Reset();
                Wrong.PriorRequests.Remove(Checked.ShooterRequest);
                TestFalse(TEXT("A cannot infer a selection from a later prompt"), ReadProjection(Example.Envelope, Wrong, Rejected));
                Wrong = Checked;
            }
            if (bUse)
            {
                Example.RejectResult(*this, TEXT("The type must preserve the result seen at shooter selection"),
                    Checked.DraughtResultId, UnseenResult(), 1);
                Example.RejectResult(*this, TEXT("Draught and selection need distinct results"),
                    ShooterResult(bViewerB), Checked.DraughtResultId, 2);
            }
            Wrong.SelectionResult = ShooterResult(bViewerB);
            TestFalse(TEXT("Cannot reuse the deployment result as selection"), ReadProjection(Example.Envelope, Wrong, Rejected));
            if (bUse)
            {
                Wrong.SelectionResult = PaidResult(bViewerB);
                TestFalse(TEXT("Cannot reuse the deployment result for a paid use"), ReadProjection(Example.Envelope, Wrong, Rejected));
            }
            Wrong = Checked;
            Wrong.ShooterRequest = ShooterRequest(!bViewerB);
            TestFalse(TEXT("The selection must match this viewer"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Example.Reject(*this, TEXT("A owns the type metadata"), TEXT(R"("actor_id":"player-a")"),
                TEXT(R"("actor_id":"player-b")"), true);
            Example.Reject(*this, TEXT("A owns the type decision"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
            Example.Reject(*this, TEXT("No declaration pending"), TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"));
            Example.Reject(*this, TEXT("The same player's selection request"), Checked.ShooterRequest, ShooterRequest(!bViewerB));
            Example.Reject(*this, TEXT("Cannot reuse the Draught request"), Checked.ShooterRequest, Checked.DraughtRequest);
            Example.Reject(*this, TEXT("The type cannot be its own source"), Checked.ShooterRequest, Checked.RequestId);
            Example.Reject(*this, TEXT("Require a selection result alias"), ShooterResult(bViewerB), TEXT("unreal-choice-result"));
            const FString Suffix = TEXT(R"(","legal_shooting_types")");
            Example.Reject(*this, TEXT("The type and option use the same result"), ShooterResult(bViewerB) + Suffix,
                ShooterResult(!bViewerB) + Suffix);
            Example.Reject(*this, TEXT("Only Normal Shooting is legal"), TEXT(R"("legal_shooting_types":["normal"])"),
                TEXT(R"("legal_shooting_types":["normal","snap"])"));
            Example.Reject(*this, TEXT("The type option is normal"), TEXT(R"("option_id":"normal")"), TEXT(R"("option_id":"snap")"));
            Example.Reject(*this, TEXT("The type label is exact"), TEXT("Normal Shooting"), TEXT("Snap Shooting"));
            Example.Reject(*this, TEXT("The payload declares Normal Shooting"), TEXT(R"("shooting_type":"normal")"),
                TEXT(R"("shooting_type":"snap")"));
            Example.Reject(*this, TEXT("The option selects a type"), TEXT(R"("submission_kind":"select_shooting_type")"),
                TEXT(R"("submission_kind":"complete_shooting_phase")"));
            Example.Reject(*this, TEXT("No additional option"), TEXT(R"("options":[)"), TEXT(R"("options":[{},)"));
            Example.Reject(*this, TEXT("The payload selects the entire group"), TEXT(R"("unit_instance_id":"attached-unit:army-alpha:guard")"),
                TEXT(R"("unit_instance_id":"army-alpha:leader")"));
            Example.Reject(*this, TEXT("Selected group in the descriptor"), TEXT(R"("selected_entity_ids":["attached-unit:army-alpha:guard"])"),
                TEXT(R"("selected_entity_ids":[])"));
            Example.Reject(*this, TEXT("Selected group on the battlefield"),
                TEXT(R"("selected_or_acting_entity_ids":["attached-unit:army-alpha:guard"])"), TEXT(R"("selected_or_acting_entity_ids":[])"));
            Example.Reject(*this, TEXT("No End Shooting option"), TEXT(R"("candidate_option_ids":["normal"])"),
                TEXT(R"("candidate_option_ids":["normal","complete_shooting_phase"])"));
            Example.Reject(*this, TEXT("No shooter candidate on the battlefield"), TEXT(R"("legal_candidate_refs":[])"),
                TEXT(R"("legal_candidate_refs":[{"reference_kind":"decision_option","reference_id":"attached-unit:army-alpha:guard"}])"));
            Example.Reject(*this, TEXT("Same number of CP"), bUse ? TEXT(R"("command_points":0)") : TEXT(R"("command_points":1)"),
                bUse ? TEXT(R"("command_points":1)") : TEXT(R"("command_points":0)"));
            Example.Reject(*this, TEXT("No Victory Points"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"));
            Example.Reject(*this, TEXT("The leader stayed in place"), TEXT("25.25"), TEXT("25.5"));
            if (bUse)
            {
                Example.Reject(*this, TEXT("Preserve the paid request"), Checked.DraughtRequest, Checked.ShooterRequest);
                Example.Reject(*this, TEXT("Preserve the paid window"), Checked.ShootingWindowId,
                    TEXT("view-window-") + FString::ChrN(64, bViewerB ? 'c' : 'd'));
                Example.Reject(*this, TEXT("Preserve the paid effect"), TEXT(R"("requires_own_turn":true)"),
                    TEXT(R"("requires_own_turn":false)"));
            }
            else
            {
                Example.Reject(*this, TEXT("The free pass remains free"), TEXT(R"("public_stratagem_use_records":[])"),
                    TEXT(R"("public_stratagem_use_records":[{}])"));
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495WarpSurgeTest,
    "Warhammer.LiveCore.Unit.Attached495.WarpSurge", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495WarpSurgeTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    const auto& State = Example.Candidate;
    if (!TestTrue(TEXT("Start with the reviewed placement"), Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const bool bViewerB : {false, true})
    {
        const auto& Checked = Example.Checkpoint;
        if (!TestTrue(TEXT("Normal Shooting advances to A's free Warp Surge decline"),
            Example.Load(bViewerB, Reviewed, EStage::ShootingWindow, EEffect::Commander) &&
            Example.FinishDraught(EDraught::Pass) && Example.SelectShooter() && Example.FinishNormal() &&
            Checked.Stage == EStage::WarpSurge && Checked.Follows(EStage::ShootingType) &&
            !Checked.Follows(EStage::ShootingWindow) && !Checked.Follows(EStage::ShootingUnit) &&
            !Checked.Follows(EStage::WarpSurge) && Checked.RequestId == WarpRequest(bViewerB) &&
            Checked.PriorRequests.Contains(TypeRequest(bViewerB)) && WarpControls(State, bViewerB) && NoAttacks(State) &&
            State.PublicPoints && State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 2 &&
            !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB && State.PublicPoints->ViewerPlayerId == Checked.Viewer &&
            State.PublicPoints->Revision == Checked.Revision && State.PublicPoints->ProjectionVersion == State.ProjectionVersion))
        { return false; }

        auto Rejected = State;
        auto Wrong = Checked;
        Wrong.Stage = EStage::ShootingWindow;
        TestFalse(TEXT("A second use_stratagem request is not a Draught offer"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.DraughtChoice = EDraught::Use;
        TestFalse(TEXT("A paid use cannot reach this stop"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.PriorRequests.Remove(Checked.DraughtRequest);
        TestFalse(TEXT("Require this viewer's earlier window"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.ShootingRecordId.Reset();
        TestFalse(TEXT("Keep this player's catalog entry after Shooting"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.WarpWindow = WarpWindow(!bViewerB);
        TestFalse(TEXT("A refresh must preserve the Charge window"), ReadProjection(Example.Envelope, Wrong, Rejected));
        if (!bViewerB)
        {
            Wrong = Checked;
            Wrong.ShooterResult.Reset();
            TestFalse(TEXT("A needs the selection result"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.PriorRequests.Remove(Checked.ShooterRequest);
            TestFalse(TEXT("A needs the selection request"), ReadProjection(Example.Envelope, Wrong, Rejected));
        }
        Example.RejectResult(*this, TEXT("Only A owns Warp Surge"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"), 1);
        Example.RejectResult(*this, TEXT("Shooting ended"), TEXT(R"("current_battle_phase":"charge")"),
            TEXT(R"("current_battle_phase":"shooting")"), 1);
        Example.RejectResult(*this, TEXT("No attack proposal"), TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"), 1);
        Example.RejectResult(*this, TEXT("No parameterized answer"), TEXT(R"("is_parameterized":false)"),
            TEXT(R"("is_parameterized":true)"), 1);
        Example.RejectResult(*this, TEXT("No stratagem was used"), TEXT(R"("public_stratagem_use_records":[])"),
            TEXT(R"("public_stratagem_use_records":[{}])"), 1);
        Example.RejectResult(*this, TEXT("Decline only as issued"), TEXT(R"("submission_kind":"decline_stratagem_window")"),
            TEXT(R"("submission_kind":"use_stratagem")"), 1);
        Example.RejectResult(*this, TEXT("Three options only"), TEXT(R"("options":[)"), TEXT(R"("options":[{},)"), 1);
        Example.RejectResult(*this, TEXT("Candidate list matches the options"), TEXT(R"("candidate_option_ids":["decline_stratagem_window",)"),
            TEXT(R"("candidate_option_ids":[)"), 1);
        Example.RejectResult(*this, TEXT("The bodyguards have their own binding"),
            TEXT(R"("target_unit_instance_id":"army-alpha:guard")"), TEXT(R"("target_unit_instance_id":"attached-unit:army-alpha:guard")"), 1);
        Example.RejectResult(*this, TEXT("The second option targets the leader"),
            TEXT(R"("target_unit_instance_id":"army-alpha:leader")"), TEXT(R"("target_unit_instance_id":"army-alpha:guard")"), 1);
        Example.RejectResult(*this, TEXT("Require both distinct issued option IDs"),
            TEXT("use-stratagem:000008437003:target:army-alpha:leader"), TEXT("use-stratagem:000008437003:target:army-alpha:guard"), 2);
        Example.RejectResult(*this, TEXT("Both contexts must match the request"), TEXT(R"("context":{"game_id":"game-test")"),
            TEXT(R"("context":{"game_id":"game-other")"), 2);
        Example.RejectResult(*this, TEXT("Do not accept a Shooting trigger in Charge"), TEXT(R"("phase":"charge")"),
            TEXT(R"("phase":"shooting")"), 5);
        Example.RejectResult(*this, TEXT("Charge has a new timing window"), WarpWindow(bViewerB), Checked.ShootingWindowId, 3);
        Example.RejectResult(*this, TEXT("Reject extra fields in the Leader option"),
            TEXT(R"("target_unit_instance_id":"army-alpha:leader"},)"),
            TEXT(R"("target_unit_instance_id":"army-alpha:leader"},"extra":null,)"), 1);
        Example.RejectResult(*this, TEXT("Warp Surge costs one point"), TEXT(R"("command_point_cost":1)"),
            TEXT(R"("command_point_cost":0)"), 2);
        Example.RejectResult(*this, TEXT("Require the Warp Surge rule"), TEXT("df0a0b6b513b1835c10bc900f8cd290bf42fe6babb907dd733ace6bf0bdfb2a9"),
            FString::ChrN(64, '0'), 2);
        Example.RejectResult(*this, TEXT("No mission progress"), TEXT(R"("markers":[])"), TEXT(R"("markers":[{}])"), 1);
        Example.RejectResult(*this, TEXT("A keeps one point"), TEXT(R"("command_points":1)"), TEXT(R"("command_points":0)"), 1);
        Example.RejectResult(*this, TEXT("B keeps two points"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"), 1);
        Example.RejectResult(*this, TEXT("No score change"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"), 2);
        Example.RejectResult(*this, TEXT("No damage to the defender"), TEXT(R"("wounds_remaining":20)"),
            TEXT(R"("wounds_remaining":19)"), 1);
        Example.RejectResult(*this, TEXT("The leader stayed put"), TEXT("25.25"), TEXT("25.5"), 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495BindingShadowTest,
    "Warhammer.LiveCore.Unit.Attached495.BindingShadow", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495BindingShadowTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    const auto& State = Example.Candidate;
    if (!TestTrue(TEXT("Start with the reviewed group"), Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const bool bViewerB : {false, true})
    {
        const auto& Checked = Example.Checkpoint;
        if (!TestTrue(TEXT("Only a free Warp Surge decline advances to B's unanswered Fight opportunity"),
            Example.Load(bViewerB, Reviewed, EStage::ShootingWindow, EEffect::Shadow) &&
            Example.FinishDraught(EDraught::Pass) && Example.SelectShooter() && Example.FinishNormal() &&
            WarpControls(State, bViewerB) && Example.DeclineWindow(EStage::BindingShadow) &&
            Checked.Stage == EStage::BindingShadow && Checked.Follows(EStage::WarpSurge) &&
            !Checked.Follows(EStage::ShootingWindow) && !Checked.Follows(EStage::ShootingType) &&
            !Checked.Follows(EStage::BindingShadow) && Checked.RequestId == BindingRequest(bViewerB) &&
            Checked.PriorRequests.Contains(WarpRequest(bViewerB)) && BindingControls(State, bViewerB) && NoAttacks(State) &&
            State.PublicPoints && State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 2 &&
            !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB && State.PublicPoints->ViewerPlayerId == Checked.Viewer &&
            State.PublicPoints->Revision == Checked.Revision && State.PublicPoints->ProjectionVersion == State.ProjectionVersion))
        { return false; }

        auto Rejected = State;
        auto Wrong = Checked;
        Wrong.Stage = EStage::WarpSurge;
        TestFalse(TEXT("A second use_stratagem cannot reopen Charge"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.DraughtChoice = EDraught::Use;
        TestFalse(TEXT("The paid path cannot advance to Fight"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.BindingWindow = BindingWindow(!bViewerB);
        TestFalse(TEXT("A refresh preserves this viewer's Fight window"), ReadProjection(Example.Envelope, Wrong, Rejected));
        if (!bViewerB)
        {
            Wrong = Checked;
            Wrong.WarpWindow.Reset();
            TestFalse(TEXT("A needs the previous Charge window"), ReadProjection(Example.Envelope, Wrong, Rejected));
            Wrong = Checked;
            Wrong.ShooterResult.Reset();
            TestFalse(TEXT("A retains the selection result"), ReadProjection(Example.Envelope, Wrong, Rejected));
        }
        Example.RejectResult(*this, TEXT("B owns Binding Shadow"), TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), 1);
        Example.RejectResult(*this, TEXT("Charge ended"), TEXT(R"("current_battle_phase":"fight")"),
            TEXT(R"("current_battle_phase":"charge")"), 1);
        Example.RejectResult(*this, TEXT("A remains active in both contexts"), TEXT(R"("player_id":"player-b","active_player_id":"player-a")"),
            TEXT(R"("player_id":"player-b","active_player_id":"player-b")"), 2);
        Example.RejectResult(*this, TEXT("Only at the end of Fight"), TEXT(R"("trigger_kind":"end_phase")"),
            TEXT(R"("trigger_kind":"during_phase")"), 3);
        Example.RejectResult(*this, TEXT("The participant belongs to B in this timing batch"),
            TEXT("end-fight:1:player-a:player-b:player-b"), TEXT("end-fight:1:player-a:player-b:player-a"), 1);
        Example.RejectResult(*this, TEXT("The paid option matches the issued context"), TEXT(R"("context":{"game_id":"game-test")"),
            TEXT(R"("context":{"game_id":"another-game")"), 1);
        Example.RejectResult(*this, TEXT("Both options are required"), TEXT(R"("options":[)"), TEXT(R"("options":[{},)"), 1);
        Example.RejectResult(*this, TEXT("The decline payload stays free"), TEXT(R"("submission_kind":"decline_stratagem_window")"),
            TEXT(R"("submission_kind":"use_stratagem")"), 1);
        Example.RejectResult(*this, TEXT("Check both candidate IDs"), TEXT(R"("candidate_option_ids":["decline_stratagem_window",)"),
            TEXT(R"("candidate_option_ids":[)"), 1);
        Example.RejectResult(*this, TEXT("B's target is friendly"), TEXT(R"("target_player_id":"player-b")"),
            TEXT(R"("target_player_id":"player-a")"), 1);
        Example.RejectResult(*this, TEXT("The issued target is B's defender"), TEXT(R"("target_unit_instance_id":"army-beta:defender")"),
            TEXT(R"("target_unit_instance_id":"army-alpha:guard")"), 1);
        Example.RejectResult(*this, TEXT("Both option references must identify that defender"),
            TEXT("use-stratagem:000009979007:target:army-beta:defender"), TEXT("use-stratagem:000009979007:target:army-alpha:leader"), 2);
        Example.RejectResult(*this, TEXT("Binding Shadow costs one point"), TEXT(R"("command_point_cost":1)"),
            TEXT(R"("command_point_cost":0)"), 1);
        Example.RejectResult(*this, TEXT("Check the opponent turn rule"), TEXT(R"("requires_opponent_turn":true)"),
            TEXT(R"("requires_opponent_turn":false)"), 1);
        Example.RejectResult(*this, TEXT("Check the Binding Shadow rule"),
            TEXT("5c18c0a3128b6e48da355f438ad414b7c1d662a159425d1b10bd242beb9c62d9"), FString::ChrN(64, '0'), 1);
        Example.RejectResult(*this, TEXT("A decline cannot create a use record"), TEXT(R"("public_stratagem_use_records":[])"),
            TEXT(R"("public_stratagem_use_records":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No mission progress"), TEXT(R"("markers":[])"), TEXT(R"("markers":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No charge move"), TEXT("25.25"), TEXT("25.5"), 2);
        Example.RejectResult(*this, TEXT("A keeps one CP"), TEXT(R"("command_points":1)"), TEXT(R"("command_points":0)"), 1);
        Example.RejectResult(*this, TEXT("B keeps two CP"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"), 1);
        Example.RejectResult(*this, TEXT("Neither player scored"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"), 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DefenderCommandTest,
    "Warhammer.LiveCore.Unit.Attached495.DefenderCommand", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DefenderCommandTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    const auto& State = Example.Candidate;
    if (!TestTrue(TEXT("Start with the reviewed group"), Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const bool bViewerB : {false, true})
    {
        const auto& Checked = Example.Checkpoint;
        if (!TestTrue(TEXT("Carry the confirmed Fight witnesses into Command before reading its first projection"),
            Example.Load(bViewerB, Reviewed, EStage::ShootingWindow, EEffect::Commander) &&
            Example.FinishDraught(EDraught::Pass) && Example.SelectShooter() && Example.FinishNormal() &&
            Example.DeclineWindow(EStage::BindingShadow) && BindingControls(State, bViewerB) &&
            Example.PrepareDecline(EStage::DefenderCommand) && !Checked.OpeningDigest.IsEmpty())) { return false; }
        // Both copies can agree with each other yet contradict the earlier Fight view.
        Example.RejectResult(*this, TEXT("The Command snapshots must preserve the observed marker"),
            GuardMarker, OtherMarker, 2);
        if (!TestTrue(TEXT("B's decline reaches Command with the same terrain and witnesses in reordered units"),
            ReadProjection(Example.Envelope, Example.Checkpoint, Example.Candidate) && Checked.Stage == EStage::DefenderCommand &&
            Checked.Follows(EStage::BindingShadow) && !Checked.Follows(EStage::WarpSurge) &&
            !Checked.Follows(EStage::DefenderCommand) && Checked.RequestId == CommandRequest(bViewerB) &&
            Checked.PriorRequests.Contains(BindingRequest(bViewerB)) && Checked.PriorRequests.Contains(WarpRequest(bViewerB)) &&
            Checked.BindingWindow == BindingWindow(bViewerB) && DeathControls(State, bViewerB, EStage::DefenderCommand) && NoAttacks(State) &&
            State.PublicPoints && State.PublicPoints->CommandA == 2 && State.PublicPoints->CommandB == 3 &&
            !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB && State.PublicPoints->ViewerPlayerId == Checked.Viewer &&
            State.PublicPoints->Revision == Checked.Revision && State.PublicPoints->ProjectionVersion == State.ProjectionVersion))
        { return false; }

        auto Rejected = State;
        auto Wrong = Checked;
        Wrong.Stage = EStage::BindingShadow;
        TestFalse(TEXT("A second B stratagem cannot reopen Fight"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.BindingWindow.Reset();
        TestFalse(TEXT("Require this viewer's prior Fight window"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.DraughtChoice = EDraught::Use;
        TestFalse(TEXT("No continuation from paid Draught"), ReadProjection(Example.Envelope, Wrong, Rejected));
        if (!bViewerB)
        {
            Wrong = Checked;
            Wrong.WarpWindow.Reset();
            TestFalse(TEXT("A still needs the Charge window"), ReadProjection(Example.Envelope, Wrong, Rejected));
        }
        Example.RejectResult(*this, TEXT("Only B owns Death Denied"), TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), 1);
        Example.RejectResult(*this, TEXT("B starts the turn"), TEXT(R"("active_player_id":"player-b","current_battle_phase":"command")"),
            TEXT(R"("active_player_id":"player-a","current_battle_phase":"command")"), 1);
        Example.RejectResult(*this, TEXT("B is active in both contexts"), TEXT(R"("player_id":"player-b","active_player_id":"player-b")"),
            TEXT(R"("player_id":"player-b","active_player_id":"player-a")"), 2);
        Example.RejectResult(*this, TEXT("The participant belongs to this game"), TEXT("command-stratagems:game-test:1:player-b:player-b"),
            TEXT("command-stratagems:other-game:1:player-b:player-b"), 1);
        Example.RejectResult(*this, TEXT("During Command only"), TEXT(R"("trigger_kind":"during_phase")"),
            TEXT(R"("trigger_kind":"end_phase")"), 3);
        Example.RejectResult(*this, TEXT("Require a scoped window"), CommandWindow(bViewerB), TEXT("unknown-window"), 2);
        Example.RejectResult(*this, TEXT("Reject a malformed catalog alias"), CommandRecord(bViewerB), TEXT("unknown-record"), 1);
        Example.RejectResult(*this, TEXT("The paid context must match"), TEXT(R"("context":{"game_id":"game-test")"),
            TEXT(R"("context":{"game_id":"other-game")"), 1);
        Example.RejectResult(*this, TEXT("The free decline cannot spend"), TEXT(R"("submission_kind":"decline_stratagem_window")"),
            TEXT(R"("submission_kind":"use_stratagem")"), 1);
        Example.RejectResult(*this, TEXT("Both candidate IDs are required"), TEXT(R"("candidate_option_ids":["decline_stratagem_window",)"),
            TEXT(R"("candidate_option_ids":[)"), 1);
        Example.RejectResult(*this, TEXT("The defender belongs to B"), TEXT(R"("target_player_id":"player-b")"),
            TEXT(R"("target_player_id":"player-a")"), 1);
        Example.RejectResult(*this, TEXT("Only the defender is offered"), TEXT(R"("target_unit_instance_id":"army-beta:defender")"),
            TEXT(R"("target_unit_instance_id":"army-alpha:leader")"), 1);
        Example.RejectResult(*this, TEXT("No recycled Binding Shadow option"),
            TEXT("use-stratagem:000009979004:target:army-beta:defender"), TEXT("use-stratagem:000009979007:target:army-beta:defender"), 2);
        Example.RejectResult(*this, TEXT("Death Denied costs one point"), TEXT(R"("command_point_cost":1)"), TEXT(R"("command_point_cost":0)"), 1);
        Example.RejectResult(*this, TEXT("Check the own-turn restriction"), TEXT(R"("requires_own_turn":true)"),
            TEXT(R"("requires_own_turn":false)"), 1);
        Example.RejectResult(*this, TEXT("Check the Death Denied rule"),
            TEXT("6610a856e64124906c531360fdbf59c03960d7699331f0de13b2bede0b3831a5"), FString::ChrN(64, '0'), 1);
        Example.RejectResult(*this, TEXT("Both declines remain free"), TEXT(R"("public_stratagem_use_records":[])"),
            TEXT(R"("public_stratagem_use_records":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No mission progress"), TEXT(R"("markers":[])"), TEXT(R"("markers":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No move into Command"), TEXT("25.25"), TEXT("25.5"), 2);
        Example.RejectResult(*this, TEXT("A gained a second point"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"), 1);
        Example.RejectResult(*this, TEXT("B gained a third point"), TEXT(R"("command_points":3)"), TEXT(R"("command_points":2)"), 1);
        Example.RejectResult(*this, TEXT("Both new gains are for B's turn"), TEXT("gain-core-cp:round-01:active-player-b"),
            TEXT("gain-core-cp:round-01:active-player-a"), 2);
        Example.RejectResult(*this, TEXT("The third grant cannot replay the second"), TEXT("command-point:player-b:round-01:000003"),
            TEXT("command-point:player-b:round-01:000002"), 1);
        Example.RejectResult(*this, TEXT("Neither player scored"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"), 2);
        Example.RejectResult(*this, TEXT("Exactly two turn starts"), TEXT(R"("primary_rules_unit_turn_start_snapshots":[)"),
            TEXT(R"("primary_rules_unit_turn_start_snapshots":[{},)"), 1);
        Example.RejectResult(*this, TEXT("The second snapshot is B's"), TEXT(R"("active_player_id":"player-b","game_id":"game-test")"),
            TEXT(R"("active_player_id":"player-a","game_id":"game-test")"), 1);
        Example.RejectResult(*this, TEXT("Keep A's first snapshot"), TEXT("primary-rules-unit-turn-start:game-test:round-01:player-a"),
            TEXT("primary-rules-unit-turn-start:game-test:round-01:player-b"), 1);
        Example.RejectResult(*this, TEXT("B's snapshot source names this game"), TEXT("game-test:primary-rules-unit-turn-start:round-01:player-b"),
            TEXT("other-game:primary-rules-unit-turn-start:round-01:player-b"), 1);
        Example.RejectResult(*this, TEXT("Both turn starts retain the Leader"), TEXT(R"("evaluated_model_instance_ids":["army-alpha:leader:000001589:infernal-enrapturess:001"])"),
            TEXT(R"("evaluated_model_instance_ids":["army-beta:defender:000001148:belakor-epic-hero:001"])"), 2);
        Example.RejectResult(*this, TEXT("Require terrain evidence even when empty"),
            TEXT(R"("logical_terrain_area_ids":[],)"), TEXT(""), 4);
        Example.RejectResult(*this, TEXT("Require objective evidence even when empty"),
            TEXT(R"(,"objective_marker_witnesses":[])"), TEXT(""), 4);
        Example.RejectResult(*this, TEXT("Terrain evidence must be an array"),
            TEXT(R"("logical_terrain_area_ids":[])"), TEXT(R"("logical_terrain_area_ids":null)"), 4);
        Example.RejectResult(*this, TEXT("Objective evidence must be an array"),
            TEXT(R"("objective_marker_witnesses":[])"), TEXT(R"("objective_marker_witnesses":{})"), 4);
        Example.RejectResult(*this, TEXT("Area IDs are strings"), GuardAreas, TEXT(R"("logical_terrain_area_ids":[1])"), 2);
        Example.RejectResult(*this, TEXT("No duplicate areas"), GuardAreas,
            TEXT(R"("logical_terrain_area_ids":["take-and-hold-vs-purge-the-foe-layout-1-terrain-area-03","take-and-hold-vs-purge-the-foe-layout-1-terrain-area-03"])"), 2);
        Example.RejectResult(*this, TEXT("Require a marker ID"), GuardMarker,
            TEXT(R"("objective_marker_id":"","model_instance_ids":)"), 2);
        Example.RejectResult(*this, TEXT("No duplicate markers"), GuardMarker,
            FString(GuardMarker) + TEXT(R"(["army-alpha:guard:000001142:daemonettes:001"]},{)") + GuardMarker, 2);
        const FString WitnessModels = TEXT(R"("model_instance_ids":["army-alpha:guard:000001142:alluress:001","army-alpha:guard:000001142:daemonettes:002"])");
        Example.RejectResult(*this, TEXT("Witnesses must name a model"), WitnessModels, TEXT(R"("model_instance_ids":[])"), 2);
        Example.RejectResult(*this, TEXT("No repeated witness models"), WitnessModels,
            TEXT(R"("model_instance_ids":["army-alpha:guard:000001142:alluress:001","army-alpha:guard:000001142:alluress:001"])"), 2);
        Example.RejectResult(*this, TEXT("Witnesses belong to the evaluated component"), WitnessModels,
            TEXT(R"("model_instance_ids":["army-alpha:guard:000001142:alluress:001","army-alpha:leader:000001589:infernal-enrapturess:001"])"), 2);
        // The guard is the last component only in B's snapshot.
        const FString SecondGuard = GuardTurnEvidence() + TEXT("}]");
        Example.RejectResult(*this, TEXT("No terrain change between stationary turns"), SecondGuard,
            SecondGuard.Replace(GuardAreas, OtherAreas), 1);
        Example.RejectResult(*this, TEXT("No marker change between stationary turns"), SecondGuard,
            SecondGuard.Replace(GuardMarker, OtherMarker), 1);
        Example.RejectResult(*this, TEXT("No witness model change between stationary turns"), SecondGuard,
            SecondGuard.Replace(TEXT("army-alpha:guard:000001142:daemonettes:002"), TEXT("army-alpha:guard:000001142:daemonettes:001")), 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DeathDeniedTest,
    "Warhammer.LiveCore.Unit.Attached495.DeathDenied", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DeathDeniedTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    const auto& State = Example.Candidate;
    const auto& Checked = Example.Checkpoint;
    if (!TestTrue(TEXT("Start with the reviewed group"), Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const bool bViewerB : {false, true})
    {
        if (!TestTrue(TEXT("Reach Death Denied through the free path"),
            Example.Load(bViewerB, Reviewed, EStage::ShootingWindow, EEffect::Shadow) &&
            Example.FinishDraught(EDraught::Pass) && Example.SelectShooter() && Example.FinishNormal() &&
            Example.DeclineWindow(EStage::BindingShadow) && Example.DeclineWindow(EStage::DefenderCommand) &&
            DeathControls(State, bViewerB, EStage::DefenderCommand))) { return false; }
        for (const EStage Next : {EStage::BeforeShock, EStage::AfterAbilities, EStage::DefenderMovement})
        {
            const auto Before = Checked;
            const auto PreviousOffer = State.AttachedDeath;
            const FString Window = CommandWindow(bViewerB, Before.Stage);
            if (!TestTrue(TEXT("Each pass retires only this viewer's current request, window and cursor"),
                Example.DeclineWindow(Next) && Checked.Stage == Next && Checked.Follows(Before.Stage) &&
                !Checked.Follows(EStage::BindingShadow) && !Checked.Follows(Next) &&
                Checked.RequestId == CommandRequest(bViewerB, Next) && Checked.PriorRequests.Contains(Before.RequestId) &&
                Checked.HasPriorCursor(Before.Cursor) && Checked.TimingAliases.FindRef(Window) == Before.Stage &&
                Checked.TimingAliases.FindRef(CommandRecord(bViewerB)) == EStage::DefenderCommand &&
                Checked.BindingWindow == BindingWindow(bViewerB) && NoAttacks(State) &&
                State.PublicPoints && State.PublicPoints->CommandA == 2 && State.PublicPoints->CommandB == 3 &&
                !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB &&
                State.PublicPoints->ViewerPlayerId == Checked.Viewer && State.PublicPoints->Revision == Checked.Revision &&
                State.PublicPoints->ProjectionVersion == State.ProjectionVersion)) { return false; }

            Example.RejectResult(*this, TEXT("Only B acts"), TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), 1);
            Example.RejectResult(*this, TEXT("No paid use appears"), TEXT(R"("public_stratagem_use_records":[])"),
                TEXT(R"("public_stratagem_use_records":[{}])"), 1);
            Example.RejectResult(*this, TEXT("B keeps all three CP"), TEXT(R"("command_points":3)"), TEXT(R"("command_points":2)"), 1);
            Example.RejectResult(*this, TEXT("The force remains stationary"), TEXT("25.25"), TEXT("25.5"), 2);
            if (Next == EStage::DefenderMovement)
            {
                TestTrue(TEXT("Only B can select the defender"), DefenderUnitControls(State, bViewerB) &&
                    !Checked.Follows(EStage::BeforeShock) && Checked.PriorRequests.Contains(CommandRequest(bViewerB)));
                Example.RejectResult(*this, TEXT("Stay in B's Movement"), TEXT(R"("current_battle_phase":"movement")"),
                    TEXT(R"("current_battle_phase":"command")"), 1);
                Example.RejectResult(*this, TEXT("B's Movement candidate cannot be A's Leader"),
                    TEXT(R"("reference_id":"army-beta:defender")"), TEXT(R"("reference_id":"army-alpha:leader")"), 1);
                Example.RejectResult(*this, TEXT("Require the physical defender"),
                    TEXT(R"("component_unit_instance_ids":["army-beta:defender"])"),
                    TEXT(R"("component_unit_instance_ids":["army-alpha:leader"])"), 1);
                Example.RejectResult(*this, TEXT("Require exactly the defender model in the Movement payload"),
                    TEXT(R"("unit_location":"battlefield","model_instance_ids":["army-beta:defender:000001148:belakor-epic-hero:001"])"),
                    TEXT(R"("unit_location":"battlefield","model_instance_ids":["army-alpha:leader:000001589:infernal-enrapturess:001"])"), 1);
                continue;
            }
            if (!TestTrue(TEXT("Only B can decline the fresh offer, even though the option ID is unchanged"),
                DeathControls(State, bViewerB, Next) && (!bViewerB || (PreviousOffer && State.AttachedDeath != PreviousOffer &&
                    State.AttachedDeath->PassId == PreviousOffer->PassId && State.AttachedDeath->WindowId != PreviousOffer->WindowId))))
            { return false; }
            const auto Decision = Example.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
            auto Refreshed = Checked;
            TestTrue(TEXT("Same-step refresh preserves the new window and original catalog record"),
                Refreshed.BindTiming(Decision) && Refreshed.BindTiming(Decision) &&
                Refreshed.TimingAliases.FindRef(CommandWindow(bViewerB, Next)) == Next &&
                Refreshed.TimingAliases.FindRef(CommandRecord(bViewerB)) == EStage::DefenderCommand);
            Example.RejectResult(*this, TEXT("No participant after the opening Command batch"),
                TEXT(R"("stratagem_context":)"), TEXT(R"("timing_participant_id":null,"stratagem_context":)"), 1);
            Example.RejectResult(*this, TEXT("The decline remains a free finite option"),
                TEXT(R"("submission_kind":"decline_stratagem_window")"), TEXT(R"("submission_kind":"use_stratagem")"), 1);
            Example.RejectResult(*this, TEXT("Still check the unavailable paid target"),
                TEXT(R"("target_unit_instance_id":"army-beta:defender")"), TEXT(R"("target_unit_instance_id":"army-alpha:guard")"), 1);
            Example.RejectResult(*this, TEXT("Require the new scoped window"), CommandWindow(bViewerB, Next), TEXT("invalid"), 2);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DefenderActionTest,
    "Warhammer.LiveCore.Unit.Attached495.DefenderAction", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DefenderActionTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample Example;
    const auto& State = Example.Candidate;
    const auto& Checked = Example.Checkpoint;
    if (!TestTrue(TEXT("Begin from A's reviewed placement"), Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const bool bViewerB : {false, true})
    {
        if (!TestTrue(TEXT("Only B receives the sole unit after three free declines"),
            Example.Load(bViewerB, Reviewed, EStage::ShootingWindow, EEffect::Commander) &&
            Example.FinishDraught(EDraught::Pass) && Example.SelectShooter() && Example.FinishNormal() &&
            Example.DeclineWindow(EStage::BindingShadow) && Example.DeclineWindow(EStage::DefenderCommand) &&
            Example.DeclineWindow(EStage::BeforeShock) && Example.DeclineWindow(EStage::AfterAbilities) &&
            Example.DeclineWindow(EStage::DefenderMovement) && DefenderUnitControls(State, bViewerB))) { return false; }
        auto Cleared = State;
        LiveCoreProtocol::InvalidateProjectionPresentation(Cleared);
        TestTrue(TEXT("Invalidating Movement removes B's selection"), ClearedControls(Cleared) && !Cleared.PublicPoints);
        const auto Before = Checked;
        if (!TestTrue(TEXT("Only B's unit selection precedes these actions"),
            Example.AdvanceDefender(EStage::DefenderAction) &&
            Checked.Stage == EStage::DefenderAction && Checked.Follows(Before.Stage) &&
            !Checked.Follows(EStage::AfterAbilities) && !Checked.Follows(EStage::Movement) && !Checked.Follows(Checked.Stage) &&
            Checked.RequestId == CommandRequest(bViewerB, Checked.Stage) && Checked.Revision - Before.Revision == 3 &&
            Checked.PriorRequests.Contains(Before.RequestId) && Checked.HasPriorCursor(Before.Cursor))) { return false; }
        if (!TestTrue(TEXT("Only B can remain stationary and both players keep their points"),
            DefenderHoldControls(State, bViewerB) && NoAttacks(State) &&
            State.PublicPoints && State.PublicPoints->CommandA == 2 && State.PublicPoints->CommandB == 3 &&
            !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB && State.PublicPoints->Revision == Checked.Revision &&
            State.PublicPoints->ViewerPlayerId == Checked.Viewer && State.PublicPoints->ProjectionVersion == State.ProjectionVersion))
        { return false; }
        Cleared = State;
        LiveCoreProtocol::InvalidateProjectionPresentation(Cleared);
        TestTrue(TEXT("Invalidation retires B's action"), ClearedControls(Cleared) && !Cleared.PublicPoints);
        auto Missing = Checked;
        Missing.BindingWindow.Reset();
        auto Rejected = State;
        Rejected.ViewerPlayerId = State.ViewerPlayerId.ToUpper();
         TestFalse(TEXT("The viewer ID is case-sensitive"), DefenderHoldControls(Rejected, bViewerB));
         Rejected.ViewerPlayerId = State.ViewerPlayerId;
         if (bViewerB)
         {
             Rejected.RequestId = State.RequestId.ToUpper();
             TestFalse(TEXT("A differently cased request cannot authorize the hold"), DefenderHoldControls(Rejected, true));
             Rejected.RequestId = State.RequestId;
         }
         TestFalse(TEXT("Keep this player's Fight evidence"), ReadProjection(Example.Envelope, Missing, Rejected));
        Missing = Checked;
        Missing.DraughtChoice = EDraught::Use;
        TestFalse(TEXT("The paid route cannot reach B's actions"), ReadProjection(Example.Envelope, Missing, Rejected));
        if (bViewerB)
        {
            for (const int32 OtherForm : {int32(INDEX_NONE), 1, 2})
            {
                Missing = Checked;
                Missing.ConfirmedFormIndex = OtherForm;
                Rejected = State;
                TestTrue(TEXT("Other form pairs keep B's actions read-only"),
                    ReadProjection(Example.Envelope, Missing, Rejected) && ClearedControls(Rejected));
            }
        }
        Example.RejectResult(*this, TEXT("B must own the action"), TEXT(R"("actor_id":"player-b")"),
            TEXT(R"("actor_id":"player-a")"), 1);
        Example.RejectResult(*this, TEXT("Require the move-units step"), TEXT("move-units-step"), TEXT("reinforcements-step"), 1);
        Example.RejectResult(*this, TEXT("B's decision cannot target A's group"),
            TEXT(R"(:move-units-step","unit_instance_id":"army-beta:defender")"),
            TEXT(R"(:move-units-step","unit_instance_id":"attached-unit:army-alpha:guard")"), 1);
        Example.RejectResult(*this, TEXT("The selected entity is the physical unit"),
            TEXT(R"("selected_entity_ids":["army-beta:defender"])"), TEXT(R"("selected_entity_ids":["army-beta:defender:000001148:belakor-epic-hero:001"])"), 1);
        Example.RejectResult(*this, TEXT("The battlefield must show the same selection"),
            TEXT(R"("selected_or_acting_entity_ids":["army-beta:defender"])"),
            TEXT(R"("selected_or_acting_entity_ids":["attached-unit:army-alpha:guard"])"), 1);
        Example.RejectResult(*this, TEXT("No battlefield candidate after selection"),
            TEXT(R"("legal_candidate_refs":[])"), TEXT(R"("legal_candidate_refs":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No path before a movement action"),
            TEXT(R"("path_overlays":[])"), TEXT(R"("path_overlays":[{}])"), 1);
        Example.RejectResult(*this, TEXT("Require the exact order of modes"),
            TEXT(R"("advance","advance:fly_take_to_skies")"), TEXT(R"("advance:fly_take_to_skies","advance")"), 1);
        Example.RejectResult(*this, TEXT("Both flight choices must have distinct IDs in both copies"),
            TEXT("normal_move:fly_take_to_skies"), TEXT("advance:fly_take_to_skies"), 2);
        Example.RejectResult(*this, TEXT("Check the issued flight label"),
            TEXT("Advance - Take To Skies"), TEXT("Advance"), 1);
        Example.RejectResult(*this, TEXT("Flying Advance keeps the base action"),
            TEXT(R"("movement_phase_action":"advance","unit_instance_id")"),
            TEXT(R"("movement_phase_action":"advance:fly_take_to_skies","unit_instance_id")"), 1);
        Example.RejectResult(*this, TEXT("Both flight options use the flight mode"),
            TEXT(R"("movement_mode":"fly_take_to_skies")"), TEXT(R"("movement_mode":"normal")"), 2);
        Example.RejectResult(*this, TEXT("Normal Move uses normal mode"),
            TEXT(R"("movement_mode":"normal")"), TEXT(R"("movement_mode":"normal_move")"), 1);
        Example.RejectResult(*this, TEXT("The flight option belongs to Be'lakor"),
            TEXT(R"("movement_phase_action":"normal_move","unit_instance_id":"army-beta:defender")"),
            TEXT(R"("movement_phase_action":"normal_move","unit_instance_id":"army-alpha:leader")"), 1);
        Example.RejectResult(*this, TEXT("Remain Stationary cannot move the model"),
            TEXT(R"("movement_inches":0)"), TEXT(R"("movement_inches":1)"), 1);
        Example.RejectResult(*this, TEXT("The issued hold ID is case sensitive"),
            TEXT(R"("option_id":"remain_stationary")"), TEXT(R"("option_id":"Remain_Stationary")"), 1);
        Example.RejectResult(*this, TEXT("The hold must belong to the selected defender"),
            TEXT(R"("unit_instance_id":"army-beta:defender","model_movements":[])"),
            TEXT(R"("unit_instance_id":"army-alpha:leader","model_movements":[])"), 1);
        Example.RejectResult(*this, TEXT("A hold carries no model movements"),
            TEXT(R"("model_movements":[])"), TEXT(R"("model_movements":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No hidden path witness"), TEXT(R"("witness":null)"), TEXT(R"("witness":{})"), 1);
        Example.RejectResult(*this, TEXT("B retains three CP"), TEXT(R"("command_points":3)"), TEXT(R"("command_points":2)"), 1);
        Example.RejectResult(*this, TEXT("The group has not moved"), TEXT("25.25"), TEXT("25.5"), 2);
        Example.RejectResult(*this, TEXT("The defender has not moved"), TEXT("40.8"), TEXT("39.8"), 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DefenderOverwatchTest,
    "Warhammer.LiveCore.Unit.Attached495.DefenderOverwatch", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DefenderOverwatchTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this, /*bDefenderTurn=*/true);
    FExample Example;
    const auto& State = Example.Candidate;
    const auto& Checked = Example.Checkpoint;
    if (!TestTrue(TEXT("Build A's reaction and the reviewed deployment"), !Reaction.IsEmpty() &&
        Example.Load() && State.Deployment)) { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const bool bViewerB : {false, true})
    {
        if (!TestTrue(TEXT("Reach B's hold through the Shadow Lord route"),
            Example.ReachDefenderHold(bViewerB, Reviewed, EEffect::Shadow))) { return false; }
        const auto Before = Checked;
        if (!TestTrue(TEXT("A's unanswered reaction follows B's action by seven visible events"),
            Example.AdvanceDefender(EStage::DefenderOverwatch, Reaction) && Checked.Revision - Before.Revision == 7 &&
            !Checked.Follows(EStage::Action) && !Checked.Follows(EStage::DefenderMovement) && !Checked.Follows(Checked.Stage) &&
            Checked.RequestId == CommandRequest(bViewerB, Checked.Stage) && Checked.PriorRequests.Contains(Before.RequestId) &&
            Checked.HasPriorCursor(Before.Cursor) && NoAttacks(State) && DefenderDeclineControls(State, bViewerB) && State.PublicPoints &&
            State.PublicPoints->CommandA == 2 && State.PublicPoints->CommandB == 3 &&
            !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB && State.PublicPoints->Revision == Checked.Revision &&
            State.PublicPoints->ViewerPlayerId == Checked.Viewer && State.PublicPoints->ProjectionVersion == State.ProjectionVersion))
        { return false; }

        auto Cleared = State;
        Cleared.ViewerPlayerId = State.ViewerPlayerId.ToUpper();
        TestFalse(TEXT("Reject a differently cased reaction viewer"), DefenderDeclineControls(Cleared, bViewerB));
        Cleared = State;
        if (!bViewerB)
        {
            Cleared.RequestId = State.RequestId.ToUpper();
            TestFalse(TEXT("Reject a differently cased Overwatch request"), DefenderDeclineControls(Cleared, false));
            Cleared = State;
        }
        LiveCoreProtocol::InvalidateProjectionPresentation(Cleared);
        TestTrue(TEXT("Invalidating the reaction clears A's decline"), ClearedControls(Cleared) && !Cleared.PublicPoints);
        const auto Decision = Example.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        const FString Window = DefenderReactionWindow(bViewerB);
        const FString Record = OverwatchRecord(bViewerB);
        auto Timing = Checked;
        TestTrue(TEXT("The first observed reaction can establish this viewer's record and refresh it"),
            Timing.BindTiming(Decision) && Timing.BindTiming(Decision) &&
            Timing.TimingAliases.FindRef(Window) == Checked.Stage && Timing.TimingAliases.Contains(Record));
        Timing = Checked;
        Timing.TimingAliases.Add(Record, EStage::Overwatch);
        TestTrue(TEXT("Both reactions share a catalog record for this viewer"), Timing.BindTiming(Decision));
        Timing = Checked;
        Timing.TimingAliases.Add(Window, EStage::Overwatch);
        TestFalse(TEXT("The second reaction cannot reuse the first window"), Timing.BindTiming(Decision));
        Timing = Checked;
        Timing.TimingAliases.Add(OverwatchRecord(!bViewerB), EStage::Overwatch);
        TestFalse(TEXT("A second record cannot replace this viewer's Fire Overwatch record"), Timing.BindTiming(Decision));
        Timing = Checked;
        Timing.TimingAliases.Add(Record, EStage::WarpSurge);
        TestFalse(TEXT("An unrelated catalog entry cannot authorize Overwatch"), Timing.BindTiming(Decision));

        auto Missing = Checked;
        auto Rejected = State;
        Missing.BindingWindow.Reset();
        TestFalse(TEXT("The reaction needs Fight history"), ReadProjection(Example.Envelope, Missing, Rejected));
        Missing = Checked;
        Missing.DraughtChoice = EDraught::Use;
        TestFalse(TEXT("Paid Shooting cannot authorize the reaction"), ReadProjection(Example.Envelope, Missing, Rejected));
        Example.RejectResult(*this, TEXT("Only A can react to B's hold"), TEXT(R"("actor_id":"player-a")"),
            TEXT(R"("actor_id":"player-b")"), 4);
        Example.RejectResult(*this, TEXT("A is the sole eligible player"), TEXT(R"("eligible_player_ids":["player-a"])"),
            TEXT(R"("eligible_player_ids":["player-b"])"), 1);
        Example.RejectResult(*this, TEXT("B stays active through the end of Movement"),
            TEXT(R"("current_battle_phase":"movement")"), TEXT(R"("current_battle_phase":"shooting")"), 1);
        Example.RejectResult(*this, TEXT("Require Fire Overwatch in all proposals"),
            TEXT(R"("stratagem_id":"fire-overwatch")"), TEXT(R"("stratagem_id":"rapid-ingress")"), 3);
        Example.RejectResult(*this, TEXT("Check the quoted cost without paying it"),
            TEXT(R"("command_point_cost":1)"), TEXT(R"("command_point_cost":2)"), 3);
        Example.RejectResult(*this, TEXT("Require the end of opponent Movement trigger"),
            TEXT("end_opponent_movement_phase"), TEXT("end_movement_phase"), 4);
        Example.RejectResult(*this, TEXT("An unscoped window is invalid"), Window, TEXT("invalid"), 8);
        Example.RejectResult(*this, TEXT("An unscoped catalog alias is invalid"), Record, TEXT("invalid"), 3);
        Example.RejectResult(*this, TEXT("No missing proposal copy"),
            TEXT(R"("pending_proposal":)"), TEXT(R"("unrelated_proposal":)"), 1);
        Example.RejectResult(*this, TEXT("The board cannot retain B's previous selection"),
            TEXT(R"("selected_or_acting_entity_ids":[])"), TEXT(R"("selected_or_acting_entity_ids":["army-beta:defender"])"), 1);
        Example.RejectResult(*this, TEXT("No decline or paid response has been recorded"),
            TEXT(R"("public_stratagem_use_records":[])"), TEXT(R"("public_stratagem_use_records":[{}])"), 1);
        Example.RejectResult(*this, TEXT("A keeps two CP"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"), 1);
        Example.RejectResult(*this, TEXT("B keeps three CP"), TEXT(R"("command_points":3)"), TEXT(R"("command_points":2)"), 1);
        Example.RejectResult(*this, TEXT("The defender stays at full health"),
            TEXT(R"("wounds_remaining":20)"), TEXT(R"("wounds_remaining":19)"), 1);
        Example.RejectResult(*this, TEXT("B's hold cannot change the defender's pose"), TEXT("40.8"), TEXT("39.8"), 2);
        Example.RejectResult(*this, TEXT("A's attached group still has its original poses"), TEXT("25.25"), TEXT("25.5"), 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DefenderShootingTest,
    "Warhammer.LiveCore.Unit.Attached495.DefenderShooting", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DefenderShootingTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this, /*bDefenderTurn=*/true);
    FExample Example;
    const auto& State = Example.Candidate;
    const auto& Checked = Example.Checkpoint;
    if (!TestTrue(TEXT("Start from the reviewed board"), !Reaction.IsEmpty() && Example.Load() && State.Deployment))
    { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const bool bViewerB : {false, true})
    {
        if (!TestTrue(TEXT("Only A receives the free reaction after B holds on the Wreathed route"),
            Example.ReachDefenderHold(bViewerB, Reviewed, EEffect::Commander) &&
            Example.AdvanceDefender(EStage::DefenderOverwatch, Reaction) && DefenderDeclineControls(State, bViewerB) &&
            Example.Checkpoint.BindTiming(Example.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision")))))
        { return false; }
        const auto Before = Checked;
        if (!TestTrue(TEXT("Ten visible events lead to B's unanswered Shooting unit selection"),
            Example.AdvanceDefender(EStage::DefenderShooting) && Checked.Revision - Before.Revision == 10 &&
            Checked.Follows(EStage::DefenderOverwatch) && !Checked.Follows(EStage::DefenderAction) &&
            !Checked.Follows(EStage::Overwatch) && !Checked.Follows(Checked.Stage) &&
            Checked.RequestId == CommandRequest(bViewerB, Checked.Stage) && Checked.PriorRequests.Contains(Before.RequestId) &&
            Checked.HasPriorCursor(Before.Cursor) &&
            Checked.TimingAliases.FindRef(DefenderReactionWindow(bViewerB)) == Before.Stage &&
            Checked.DraughtChoice == EDraught::Pass && Checked.DraughtResultId.IsEmpty() &&
            DefenderEndControls(State, bViewerB) && NoAttacks(State) && State.PublicPoints &&
            State.PublicPoints->CommandA == 2 && State.PublicPoints->CommandB == 3 &&
            !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB && State.PublicPoints->Revision == Checked.Revision &&
            State.PublicPoints->ViewerPlayerId == Checked.Viewer && State.PublicPoints->ProjectionVersion == State.ProjectionVersion))
        { return false; }

        auto Missing = Checked;
        auto Rejected = State;
        Missing.BindingWindow.Reset();
        TestFalse(TEXT("Keep this viewer's Fight history"), ReadProjection(Example.Envelope, Missing, Rejected));
        Missing = Checked;
        Missing.DraughtChoice = EDraught::Use;
        TestFalse(TEXT("Paid Draught cannot reach this stop"), ReadProjection(Example.Envelope, Missing, Rejected));
        Example.RejectResult(*this, TEXT("Only B owns the selection"), TEXT(R"("actor_id":"player-b")"),
            TEXT(R"("actor_id":"player-a")"), 1);
        Example.RejectResult(*this, TEXT("Movement has ended"), TEXT(R"("current_battle_phase":"shooting")"),
            TEXT(R"("current_battle_phase":"movement")"), 1);
        Example.RejectResult(*this, TEXT("Both Shooting payloads belong to B"),
            TEXT(R"("active_player_id":"player-b","battle_round":1,"phase":"shooting")"),
            TEXT(R"("active_player_id":"player-a","battle_round":1,"phase":"shooting")"), 2);
        Example.RejectResult(*this, TEXT("The reaction proposal is retired"), TEXT(R"("pending_proposal":null)"),
            TEXT(R"("pending_proposal":{})"), 1);
        Example.RejectResult(*this, TEXT("No selection yet"), TEXT(R"("selected_or_acting_entity_ids":[])"),
            TEXT(R"("selected_or_acting_entity_ids":["army-beta:defender"])"), 1);
        Example.RejectResult(*this, TEXT("The board offers B's unit"), TEXT(R"("reference_id":"army-beta:defender")"),
            TEXT(R"("reference_id":"attached-unit:army-alpha:guard")"), 1);
        Example.RejectResult(*this, TEXT("Both actions must be candidates"),
            TEXT(R"("candidate_option_ids":["army-beta:defender","complete_shooting_phase"])"),
            TEXT(R"("candidate_option_ids":["army-beta:defender"])"), 1);
        Example.RejectResult(*this, TEXT("Do not substitute A's shooter"), TEXT(R"("option_id":"army-beta:defender")"),
            TEXT(R"("option_id":"attached-unit:army-alpha:guard")"), 1);
        Example.RejectResult(*this, TEXT("The shooter label matches the defender"), TEXT(R"("label":"Be'lakor")"),
            TEXT(R"("label":"Leader")"), 1);
        Example.RejectResult(*this, TEXT("The submitted entity must match the option"),
            TEXT(R"("payload":{"unit_instance_id":"army-beta:defender"})"),
            TEXT(R"("payload":{"unit_instance_id":"defender-1"})"), 1);
        Example.RejectResult(*this, TEXT("Completion would skip only the defender"), TEXT(R"("skipped_unit_ids":["army-beta:defender"])"),
            TEXT(R"("skipped_unit_ids":["army-beta:defender","attached-unit:army-alpha:guard"])"), 1);
        Example.RejectResult(*this, TEXT("Completion needs the correct status"), TEXT("shooting_phase_complete"),
            TEXT("movement_phase_complete"), 1);
        Example.RejectResult(*this, TEXT("The decline cannot record a use"), TEXT(R"("public_stratagem_use_records":[])"),
            TEXT(R"("public_stratagem_use_records":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No new mission progress"), TEXT(R"("markers":[])"), TEXT(R"("markers":[{}])"), 1);
        Example.RejectResult(*this, TEXT("Keep A's turn start"), TEXT("primary-rules-unit-turn-start:game-test:round-01:player-a"),
            TEXT("primary-rules-unit-turn-start:game-test:round-01:player-b"), 1);
        Example.RejectResult(*this, TEXT("Keep B's turn start"), TEXT("game-test:primary-rules-unit-turn-start:round-01:player-b"),
            TEXT("game-test:primary-rules-unit-turn-start:round-01:player-a"), 1);
        Example.RejectResult(*this, TEXT("A declines for free"), TEXT(R"("command_points":2)"), TEXT(R"("command_points":1)"), 1);
        Example.RejectResult(*this, TEXT("B keeps three CP"), TEXT(R"("command_points":3)"), TEXT(R"("command_points":2)"), 1);
        Example.RejectResult(*this, TEXT("No score change"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"), 2);
        Example.RejectResult(*this, TEXT("The defender was not damaged"), TEXT(R"("wounds_remaining":20)"),
            TEXT(R"("wounds_remaining":19)"), 1);
        Example.RejectResult(*this, TEXT("The defender stayed stationary"), TEXT("40.8"), TEXT("39.8"), 2);
        Example.RejectResult(*this, TEXT("The Leader stayed stationary"), TEXT("25.25"), TEXT("25.5"), 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495RoundTwoOrderTest,
    "Warhammer.LiveCore.Unit.Attached495.RoundTwoOrder", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495RoundTwoOrderTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this, /*bDefenderTurn=*/true);
    FExample Example;
    const auto& State = Example.Candidate;
    const auto& Checked = Example.Checkpoint;
    if (!TestTrue(TEXT("Start with the reviewed group"), !Reaction.IsEmpty() && Example.Load() && State.Deployment))
    { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    for (const bool bViewerB : {false, true})
    {
        if (!TestTrue(TEXT("After A's decline only B may skip the defender"),
            Example.ReachDefenderHold(bViewerB, Reviewed, First) &&
            Example.AdvanceDefender(EStage::DefenderOverwatch, Reaction) && DefenderDeclineControls(State, bViewerB) &&
            Example.Checkpoint.BindTiming(Example.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"))) &&
            Example.AdvanceDefender(EStage::DefenderShooting) && DefenderEndControls(State, bViewerB)))
        { return false; }
        auto WrongIdentity = State;
        WrongIdentity.ViewerPlayerId = State.ViewerPlayerId.ToUpper();
        TestFalse(TEXT("Reject a differently cased Shooting viewer"), DefenderEndControls(WrongIdentity, bViewerB));
        if (bViewerB)
        {
            WrongIdentity = State;
            WrongIdentity.RequestId = State.RequestId.ToUpper();
            TestFalse(TEXT("Reject a differently cased Shooting request"), DefenderEndControls(WrongIdentity, true));
        }
        const auto Before = Checked;
        if (!TestTrue(TEXT("End Shooting leads to a new unanswered order with no points awarded"),
            Example.AdvanceDefender(EStage::RoundTwoOrder) && Checked.Revision - Before.Revision == (bViewerB ? 37 : 36) &&
            Checked.Follows(EStage::DefenderShooting) && !Checked.Follows(EStage::Order) &&
            !Checked.Follows(EStage::DefenderOverwatch) && !Checked.Follows(Checked.Stage) &&
            Checked.RequestId == CommandRequest(bViewerB, Checked.Stage) && Checked.PriorRequests.Contains(Before.RequestId) &&
            Checked.HasPriorCursor(Before.Cursor) && Checked.First == First && Checked.Expected == Before.Expected &&
            Checked.BindingWindow == Before.BindingWindow && Checked.DraughtChoice == EDraught::Pass &&
            Checked.TimingAliases.FindRef(DefenderReactionWindow(bViewerB)) == EStage::DefenderOverwatch &&
            RoundTwoControls(State, bViewerB, Checked.Stage) && NoAttacks(State) && State.PublicPoints &&
            State.PublicPoints->CommandA == 2 && State.PublicPoints->CommandB == 3 &&
            !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB && State.PublicPoints->Revision == Checked.Revision &&
            State.PublicPoints->ViewerPlayerId == Checked.Viewer && State.PublicPoints->ProjectionVersion == State.ProjectionVersion))
        { return false; }

        const auto Decision = Example.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        auto Bound = Checked;
        const auto Window = OrderWindow(bViewerB, EStage::RoundTwoOrder);
        TestTrue(TEXT("A refresh may repeat only the new order window"), Bound.BindTiming(Decision) &&
            Bound.TimingAliases.FindRef(Window) == EStage::RoundTwoOrder && Bound.BindTiming(Decision));
        Bound.TimingAliases.Add(Window, EStage::Order);
        TestFalse(TEXT("The first order cannot supply the second window"), Bound.BindTiming(Decision));
        auto Wrong = Checked;
        auto Rejected = State;
        Wrong.Stage = EStage::Order;
        TestFalse(TEXT("Do not reopen round one"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.BindingWindow.Reset();
        TestFalse(TEXT("Retain this viewer's Fight history"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.DraughtChoice = EDraught::Use;
        TestFalse(TEXT("The paid route cannot reach round two"), ReadProjection(Example.Envelope, Wrong, Rejected));
        Wrong = Checked;
        Wrong.PriorRequests.Remove(Checked.DraughtRequest);
        TestFalse(TEXT("Require the original free pass"), ReadProjection(Example.Envelope, Wrong, Rejected));

        Example.RejectResult(*this, TEXT("Only B owns the order"), TEXT(R"("actor_id":"player-b")"),
            TEXT(R"("actor_id":"player-a")"), 1);
        Example.RejectResult(*this, TEXT("A starts the second round"),
            TEXT(R"("battle_round":2,"active_player_id":"player-a","current_battle_phase":"command")"),
            TEXT(R"("battle_round":2,"active_player_id":"player-b","current_battle_phase":"command")"), 1);
        Example.RejectResult(*this, TEXT("Command has begun"), TEXT(R"("current_battle_phase":"command")"),
            TEXT(R"("current_battle_phase":"shooting")"), 1);
        Example.RejectResult(*this, TEXT("A prior round is stale"), TEXT(R"("battle_round":2,"active_player_id")"),
            TEXT(R"("battle_round":1,"active_player_id")"), 1);
        Example.RejectResult(*this, TEXT("The pending decision is finite"), TEXT(R"("pending_proposal":null)"),
            TEXT(R"("pending_proposal":{})"), 1);
        Example.RejectResult(*this, TEXT("No participant has resolved yet"), TEXT(R"("previously_selected_participant_ids":[])"),
            TEXT(R"("previously_selected_participant_ids":["prior"])"), 3);
        Example.RejectResult(*this, TEXT("Both participants are mandatory"), TEXT(R"("requirement":"mandatory")"),
            TEXT(R"("requirement":"optional")"), 2);
        Example.RejectResult(*this, TEXT("Commander belongs to this round in every candidate"),
            TEXT("player-b:army-beta:defender:000001148:belakor-epic-hero:001:round:2"), TEXT("player-b:army-beta:defender:000001148:belakor-epic-hero:001:round:1"), 7);
        Example.RejectResult(*this, TEXT("The Commander payload has not carried over"),
            TEXT(R"("battle_round":2,"source_model_id")"), TEXT(R"("battle_round":1,"source_model_id")"), 1);
        Example.RejectResult(*this, TEXT("Commander comes from B's model"), TEXT(R"("source_model_id":"army-beta:defender:000001148:belakor-epic-hero:001")"),
            TEXT(R"("source_model_id":"leader-1")"), 1);
        Example.RejectResult(*this, TEXT("Shadow Form belongs to B's unit"),
            TEXT("shadow-form:army-beta:defender"), TEXT("shadow-form:army-alpha:leader"), 7);
        Example.RejectResult(*this, TEXT("The timing batch must be current throughout"),
            TEXT("game-test:2:generation-0:tier-2"), TEXT("game-test:1:generation-0:tier-2"), 3);
        Example.RejectResult(*this, TEXT("All three windows name round two"),
            TEXT(R"("battle_round":2,"phase":null)"), TEXT(R"("battle_round":1,"phase":null)"), 3);
        Example.RejectResult(*this, TEXT("All descriptors name round two"),
            TEXT("round-02:battle-round:start"), TEXT("round-01:battle-round:start"), 3);
        Example.RejectResult(*this, TEXT("Both options require B"), TEXT(R"("deciding_player_id":"player-b")"),
            TEXT(R"("deciding_player_id":"player-a")"), 2);
        Example.RejectResult(*this, TEXT("Check the option and descriptor candidates together"),
            TEXT("next:gw-"), TEXT("other:gw-"), 2);
        Example.RejectResult(*this, TEXT("Keep the first round A snapshot"),
            TEXT("primary-rules-unit-turn-start:game-test:round-01:player-a"),
            TEXT("primary-rules-unit-turn-start:game-test:round-02:player-a"), 1);
        Example.RejectResult(*this, TEXT("Keep the first round B snapshot"),
            TEXT("game-test:primary-rules-unit-turn-start:round-01:player-b"),
            TEXT("game-test:primary-rules-unit-turn-start:round-01:player-a"), 1);
        const FString NewStart = TEXT("primary-rules-unit-turn-start:game-test:round-02:player-a");
        Example.RejectResult(*this, TEXT("The third turn belongs to A"), NewStart,
            TEXT("primary-rules-unit-turn-start:game-test:round-02:player-b"), 1);
        Example.RejectResult(*this, TEXT("A needs the new turn source"),
            TEXT("game-test:primary-rules-unit-turn-start:round-02:player-a"),
            TEXT("game-test:primary-rules-unit-turn-start:round-01:player-a"), 1);
        const int32 Start = Example.View.Find(*NewStart, ESearchCase::CaseSensitive);
        const int32 Witness = Example.View.Find(*GuardTurnEvidence(), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
        if (!TestTrue(TEXT("Locate the guard in only A's new snapshot"), Start != INDEX_NONE && Witness > Start))
        { return false; }
        const FString LastGuard = Example.View.Mid(Start, Witness - Start) + GuardTurnEvidence();
        Example.RejectResult(*this, TEXT("The third turn must retain the objective witness"), LastGuard,
            LastGuard.Replace(TEXT(R"("army-alpha:guard:000001142:alluress:001","army-alpha:guard:000001142:daemonettes:002")"), TEXT(R"("army-alpha:guard:000001142:alluress:001","army-alpha:guard:000001142:daemonettes:001")")), 1);
        Example.RejectResult(*this, TEXT("The third turn must retain terrain evidence"), LastGuard,
            LastGuard.Replace(GuardAreas, OtherAreas), 1);
        Example.RejectResult(*this, TEXT("No stratagem used"), TEXT(R"("public_stratagem_use_records":[])"),
            TEXT(R"("public_stratagem_use_records":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No mission progress"), TEXT(R"("markers":[])"), TEXT(R"("markers":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No automatic Command step gain"), TEXT(R"("command_points":2)"),
            TEXT(R"("command_points":3)"), 1);
        Example.RejectResult(*this, TEXT("No automatic Commander gain"), TEXT(R"("command_points":3)"),
            TEXT(R"("command_points":4)"), 1);
        Example.RejectResult(*this, TEXT("No score change"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"), 2);
        Example.RejectResult(*this, TEXT("The defender took no damage"), TEXT(R"("wounds_remaining":20)"),
            TEXT(R"("wounds_remaining":19)"), 1);
        Example.RejectResult(*this, TEXT("The defender did not move"), TEXT("40.8"), TEXT("39.8"), 2);
        Example.RejectResult(*this, TEXT("Keep A's placement"), TEXT("25.25"), TEXT("25.5"), 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495RoundTwoChoicesTest,
    "Warhammer.LiveCore.Unit.Attached495.RoundTwoChoices", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495RoundTwoChoicesTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this, /*bDefenderTurn=*/true);
    FExample Example;
    const auto& State = Example.Candidate;
    const auto& Checked = Example.Checkpoint;
    if (!TestTrue(TEXT("Start with A's placement"), !Reaction.IsEmpty() && Example.Load() && State.Deployment))
    { return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = State.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    for (const auto Again : {EEffect::Commander, EEffect::Shadow})
    for (const bool bViewerB : {true, false})
    {
        const auto BindWindow = [&]()
        {
            const auto Decision = Example.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
            return Example.Checkpoint.BindTiming(Decision);
        };
        if (!TestTrue(TEXT("Reach a fresh round-two order after either free route"),
            Example.ReachDefenderHold(bViewerB, Reviewed, First) &&
            Example.AdvanceDefender(EStage::DefenderOverwatch, Reaction) && BindWindow() &&
            Example.AdvanceDefender(EStage::DefenderShooting) && Example.AdvanceDefender(EStage::RoundTwoOrder) &&
            BindWindow() && RoundTwoControls(State, bViewerB, Checked.Stage) && Checked.RoundTwoFirst == EEffect::None))
        { return false; }
        auto WrongIdentity = State;
        WrongIdentity.ViewerPlayerId = State.ViewerPlayerId.ToUpper();
        TestFalse(TEXT("Reject a differently cased round-two viewer"), RoundTwoControls(WrongIdentity, bViewerB, Checked.Stage));
        if (bViewerB)
        {
            WrongIdentity = State;
            WrongIdentity.RequestId = State.RequestId.ToUpper();
            TestFalse(TEXT("Reject a differently cased order request"), RoundTwoControls(WrongIdentity, true, Checked.Stage));
            WrongIdentity = State;
            WrongIdentity.RequestType = State.RequestType.ToUpper();
            TestFalse(TEXT("Reject a differently cased order type"), RoundTwoControls(WrongIdentity, true, Checked.Stage));
        }
        const auto Order = Checked;
        // This test calls the projection reader without the session that builds State.Models.
        // Compare the physical placements and public wounds in the actual response here.
        // The session tests also compare all twelve display model records with SameBoard.
        const auto ReadBoard = [&]() -> FString
        {
            const auto View = Example.Envelope->GetObjectField(TEXT("projection"));
            const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->
                GetObjectField(TEXT("models_by_id"));
            const auto Display = View->GetObjectField(TEXT("model_display_by_id"));
            if (Models->Values.Num() != 12 || Display->Values.Num() != 12) { return {}; }
            for (const auto& Item : Models->Values)
            {
                if (!Display->HasField(Item.Key) ||
                    Item.Value->AsObject()->GetStringField(TEXT("state")) != TEXT("placed")) { return {}; }
            }
            return Digest(Models) + Digest(Display);
        };
        const FString Board = ReadBoard();
        if (!TestFalse(TEXT("All twelve placed models have public wound records at the order"), Board.IsEmpty()))
        { return false; }
        const auto SamePoints = [&](int32 A, int32 B)
        {
            return State.PublicPoints && State.PublicPoints->CommandA == A && State.PublicPoints->CommandB == B &&
                !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB;
        };
        const bool bCommander = Again == EEffect::Commander;
        const auto VerifyHistory = [&](const FCheckpoint& Previous)
        {
            return Checked.Follows(Previous.Stage) && !Checked.Follows(Checked.Stage) &&
                !Checked.Follows(EStage::Order) && !Checked.Follows(EStage::Form) && Checked.First == First &&
                Checked.ConfirmedFormIndex == Order.ConfirmedFormIndex && Checked.RoundTwoFirst == Again &&
                Checked.Expected == Order.Expected && Checked.DraughtChoice == EDraught::Pass &&
                Checked.PriorRequests.Contains(Previous.RequestId) && Checked.PriorCursors.Contains(Previous.Cursor) &&
                Checked.TimingAliases.FindRef(OrderWindow(bViewerB, Order.Stage)) == Order.Stage &&
                Checked.RequestId == CommandRequest(bViewerB, Checked.Stage) && State.PublicPoints &&
                State.PublicPoints->ViewerPlayerId == Checked.Viewer && State.PublicPoints->Revision == Checked.Revision &&
                State.PublicPoints->ProjectionVersion == State.ProjectionVersion &&
                RoundTwoControls(State, bViewerB, Checked.Stage) && NoAttacks(State);
        };
        const auto RejectHistory = [&](const TCHAR* Label, FCheckpoint Wrong)
        {
            auto Rejected = State;
            TestFalse(Label, ReadProjection(Example.Envelope, Wrong, Rejected));
            TestTrue(TEXT("History failure clears all controls and points"), ClearedControls(Rejected) && !Rejected.PublicPoints);
        };
        if (!TestTrue(TEXT("The second order leads to a fresh form offer"),
                Example.AdvanceDefender(EStage::RoundTwoForm, {}, Again) && VerifyHistory(Order) &&
                Checked.Revision - Order.Revision == (bCommander ? 4 : 3)) ||
            !TestTrue(TEXT("Only Commander first grants B a point before the form"), SamePoints(2, bCommander ? 4 : 3)) ||
            !TestTrue(TEXT("The form offer preserves all positions and wounds"), ReadBoard() == Board))
        { return false; }
        if (bViewerB)
        {
            const auto& Issued = Example.Envelope->GetObjectField(TEXT("projection"))->
                GetObjectField(TEXT("pending_decision"))->GetArrayField(TEXT("options"));
            if (!TestTrue(TEXT("B gets the three issued forms"), Issued.Num() == State.AttachedForms->Choices.Num()))
            { return false; }
            for (int32 Index = 0; Index < Issued.Num(); ++Index)
            {
                const auto& Button = State.AttachedForms->Choices[Index];
                TestTrue(TEXT("Each second-round button keeps its issued ID and label"),
                    Button.Id.Equals(Issued[Index]->AsObject()->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive) &&
                    Button.Label.Equals(Issued[Index]->AsObject()->GetStringField(TEXT("label")), ESearchCase::CaseSensitive));
            }
        }
        auto Wrong = Checked;
        Wrong.RoundTwoFirst = EEffect::None;
        RejectHistory(TEXT("The first round cannot authorize a second form"), Wrong);
        Wrong.RoundTwoFirst = bCommander ? EEffect::Shadow : EEffect::Commander;
        RejectHistory(TEXT("The Commander grant must agree with this order"), Wrong);
        Wrong = Checked;
        Wrong.DraughtChoice = EDraught::Use;
        RejectHistory(TEXT("Keep the free route through the form"), Wrong);
        Example.RejectResult(*this, TEXT("Only B chooses a form"), TEXT(R"("actor_id":"player-b")"),
            TEXT(R"("actor_id":"player-a")"), 1);
        Example.RejectResult(*this, TEXT("The form request and every option belong to round two"),
            TEXT(R"("battle_round":2,"source_unit_instance_id")"), TEXT(R"("battle_round":1,"source_unit_instance_id")"), 4);
        Example.RejectResult(*this, TEXT("The form comes from the defender"),
            TEXT(R"("source_unit_instance_id":"army-beta:defender")"), TEXT(R"("source_unit_instance_id":"army-alpha:guard")"), 4);
        Example.RejectResult(*this, TEXT("No substituted form and matching candidate"),
            TEXT("0a79fd4936eced08"), TEXT("08a0b31ed26719ce"), 2);
        Example.RejectResult(*this, TEXT("No changed aura clause"),
            TEXT("belakor-shadow-lord-shadow-legion"), TEXT("belakor-shadow-lord-other"), 1);
        Example.RejectResult(*this, TEXT("No premature command step"), TEXT(R"("command_points":2)"),
            TEXT(R"("command_points":3)"), 1);
        if (bCommander)
        {
            Example.RejectResult(*this, TEXT("A second Commander gain needs a fresh transaction"),
                TEXT("player-b:round-02:000004"), TEXT("player-b:round-01:000001"), 1);
            Example.RejectResult(*this, TEXT("Commander is subject to the cap"),
                TEXT(R"("battle_round":2,"amount":1,"cap_exempt":false)"),
                TEXT(R"("battle_round":2,"amount":1,"cap_exempt":true)"), 1);
        }
        else
        {
            Example.RejectResult(*this, TEXT("Shadow first defers the Commander gain"),
                TEXT(R"("command_points":3)"), TEXT(R"("command_points":4)"), 1);
        }
        const auto BeforeMovement = Checked;
        if (!TestTrue(TEXT("Both orders reach A's read-only round-two Movement"),
                Example.AdvanceDefender(EStage::RoundTwoMovement, {}, Again) && VerifyHistory(BeforeMovement) &&
                !Checked.Follows(Order.Stage) && Checked.Revision - BeforeMovement.Revision ==
                    (bCommander ? (bViewerB ? 30 : 31) : (bViewerB ? 31 : 32))) ||
            !TestTrue(TEXT("Both orders finish the Command step at the same balances"), SamePoints(3, 5)) ||
            !TestTrue(TEXT("Movement preserves all positions and wounds"), ReadBoard() == Board))
        { return false; }
        Wrong = Checked;
        Wrong.RoundTwoFirst = EEffect::None;
        RejectHistory(TEXT("A full ledger cannot replace the second order receipt"), Wrong);
        Wrong = Checked;
        Wrong.BindingWindow.Reset();
        RejectHistory(TEXT("Keep the first Fight window at Movement"), Wrong);
        Example.RejectResult(*this, TEXT("A owns the pending selection"), TEXT(R"("actor_id":"player-a")"),
            TEXT(R"("actor_id":"player-b")"), 1);
        Example.RejectResult(*this, TEXT("No earlier Movement payload"),
            TEXT(R"("active_player_id":"player-a","battle_round":2)"), TEXT(R"("active_player_id":"player-a","battle_round":1)"), 1);
        Example.RejectResult(*this, TEXT("Both components move as one"),
            TEXT(R"("component_unit_instance_ids":["army-alpha:guard","army-alpha:leader"])"),
            TEXT(R"("component_unit_instance_ids":["army-alpha:guard"])"), 1);
        Example.RejectResult(*this, TEXT("The Leader remains in the selection"),
            TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-alpha:leader:000001589:infernal-enrapturess:001")"), TEXT(R"("army-alpha:guard:000001142:daemonettes:009","army-alpha:guard:000001142:alluress:001")"), 1);
        Example.RejectResult(*this, TEXT("The candidate must be the rules unit"),
            TEXT(R"("reference_id":"attached-unit:army-alpha:guard")"), TEXT(R"("reference_id":"army-alpha:guard")"), 1);
        Example.RejectResult(*this, TEXT("Check the original round's Commander grant"),
            TEXT("player-b:round-01:000001"), TEXT("player-b:round-02:000004"), 1);
        Example.RejectResult(*this, TEXT("Check the new Commander grant even if it resolves last"),
            TEXT("player-b:round-02:000004"), TEXT("player-b:round-02:000005"), 1);
        Example.RejectResult(*this, TEXT("Keep both Command step sources"),
            TEXT("round-02:active-player-a"), TEXT("round-02:active-player-b"), 2);
        Example.RejectResult(*this, TEXT("A needs a new award"),
            TEXT("player-a:round-02:000003"), TEXT("player-a:round-01:000002"), 1);
        Example.RejectResult(*this, TEXT("B needs a new award"),
            TEXT("player-b:round-02:000005"), TEXT("player-b:round-01:000003"), 1);
        Example.RejectResult(*this, TEXT("B's gains sum to five"), TEXT(R"("command_points":5)"), TEXT(R"("command_points":4)"), 1);
        Example.RejectResult(*this, TEXT("No score change"), TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)"), 2);
        Example.RejectResult(*this, TEXT("No paid use"), TEXT(R"("public_stratagem_use_records":[])"),
            TEXT(R"("public_stratagem_use_records":[{}])"), 1);
        Example.RejectResult(*this, TEXT("No damage"), TEXT(R"("wounds_remaining":20)"), TEXT(R"("wounds_remaining":19)"), 1);
        Example.RejectResult(*this, TEXT("No movement"), TEXT("25.25"), TEXT("25.5"), 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495UnitCommandTest,
    "Warhammer.LiveCore.Unit.Attached495.UnitCommand", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495UnitCommandTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FDelivery Setup, AOrder, BOrder, BForm, AMove, BMove, AAction, BAction;
    if (!Setup.Load(false, EStage::Deployment) || !AOrder.Load(false, EStage::Order) || !BOrder.Load(true, EStage::Order) ||
        !AMove.Load(false, EStage::Movement) || !BMove.Load(true, EStage::Movement) ||
        !AAction.Load(false, EStage::Action) || !BAction.Load(true, EStage::Action))
    { AddError(TEXT("Missing synthetic attached game documents.")); return false; }

    const auto RunCase = [&](EEffect First, int32 Choice)
    {
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
        const auto& State = Client->GetState();
        int32 Posts = 0;
        Client->BlockedReplyForTests.Emplace();
        Client->RequestAttemptForTests = [&](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            TestFalse(TEXT("Only authenticated player traffic"), bAdmin);
            if (bMutation)
            {
                ++Posts;
                TestTrue(TEXT("Only the command route"), Verb == TEXT("POST") && Path == TEXT("/sessions/session-test/commands"));
            }
            else { TestTrue(TEXT("Read only"), Verb == TEXT("GET")); }
        };
        const auto Reply = [&](const FString& Body)
        {
            if (!State.bBusy || !Client->BlockedReplyForTests.GetValue())
            { AddError(TEXT("Missing synthetic request.")); return false; }
            auto Callback = MoveTemp(Client->BlockedReplyForTests.GetValue());
            Client->State.bBusy = false;
            Client->State.LastHttpStatus = 200;
            Callback(200, Body);
            return true;
        };
        const auto NoControls = [&]() { return ClearedControls(State); };
        const auto Handoff = [&](const FDelivery& Next)
        {
            if (!Client->BeginPlayerHandoff() || !State.bHandoffPending || !NoControls() || State.PublicPoints ||
                !State.ViewerPlayerId.IsEmpty() || !State.Models.IsEmpty() || State.SetupPrompt(true, false) ||
                State.bLastCommandHasOutcome || !State.LastOutcomeCode.IsEmpty()) { return false; }
            Client->HandleExistingReply(200, Next.Meta, TEXT("session-test"));
            return Reply(Next.View) && State.Error.IsEmpty() && !State.bHandoffPending &&
                State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome && State.LastOutcomeCode.IsEmpty();
        };
        const auto Refresh = [&](const FDelivery& Next)
        {
            Client->Refresh();
            return NoControls() && !State.PublicPoints && State.Models.IsEmpty() &&
                State.Terrain.IsEmpty() && State.TerrainAreas.IsEmpty() && State.Objectives.IsEmpty() &&
                Reply(Next.Meta) && Reply(Next.View) && State.Error.IsEmpty();
        };
        const auto Commit = [&](const FDelivery& Before, const FDelivery& After, bool bFinite)
        {
            return Client->PendingCommand && Reply(Receipt(Client->PendingCommand->Id, Before.Meta, After.Meta, bFinite)) &&
                Reply(After.View) && State.Error.IsEmpty() && State.bLastCommandAccepted && State.bLastCommandCommitted;
        };

        Client->HandleExistingReply(200, Setup.Meta, TEXT("session-test"));
        if (!Reply(Setup.View) || !TestTrue(TEXT("A starts in deployment"), State.Deployment.IsSet())) { return false; }
        const auto Placement = State.Deployment.GetValue();
        if (!TestTrue(TEXT("A places the group and hands off to B"),
            Client->SubmitDeployment(Placement, ReviewedPoses(Placement)) && Commit(Setup, AOrder, false) &&
            Handoff(BOrder) && State.AttachedOrder)) { return false; }
        const auto Order = State.AttachedOrder;
        if (!TestTrue(TEXT("B chooses the first effect"),
            Client->SubmitAttachedOrder(Order, First) && Commit(BOrder, BForm, true) && State.AttachedForms)) { return false; }
        const auto IssuedForms = State.AttachedForms;
        if (!TestTrue(TEXT("B's form receipt leaves no controls on B's Movement view"),
            Client->SubmitAttachedForm(IssuedForms, Choice) && Commit(BForm, BMove, true) && Posts == 3 && NoControls() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedMovement && State.ProjectionRevision == 99 &&
            State.ViewerPlayerId == TEXT("player-b") && State.Models.Num() == 12)) { return false; }
        const auto Board = State.Models;
        const auto Unchanged = [&]() { return SameBoard(State, Board); };
        // Even consistent metadata and projection cannot reuse a cursor or request.
        const auto BeforeReady = Client->AttachedViews.FindRef(TEXT("player-a"));
        if (!Client->BeginPlayerHandoff() || !BeforeReady) { return false; }
        const auto RejectHandoff = [&](bool bCursor, TCHAR Alias, const TCHAR* CursorPrefix = TEXT(""))
        {
            FDelivery Bad = AMove;
            const auto From = bCursor ? FString::ChrN(64, '8') : TEXT("view-request-") + FString::ChrN(64, 'c');
            const FString To = FString(bCursor ? CursorPrefix : TEXT("view-request-")) + FString::ChrN(64, Alias);
            if (Bad.Meta.ReplaceInline(*From, *To, ESearchCase::CaseSensitive) != 1 ||
                !Bad.View.ReplaceInline(*From, *To, ESearchCase::CaseSensitive)) { return false; }
            TSharedPtr<FJsonObject> Envelope;
            Wire::FReadError Error;
            if (!Wire::ParseObject(Bad.View, Envelope, Error)) { return false; }
            const FString OldHash = Envelope->GetStringField(TEXT("projection_state_hash"));
            const FString NewHash = ProjectionHash(Envelope->GetObjectField(TEXT("projection")));
            if (NewHash.Len() != 64) { return false; }
            if (bCursor ? NewHash != OldHash :
                (Bad.Meta.ReplaceInline(*OldHash, *NewHash, ESearchCase::CaseSensitive) != 1 ||
                 Bad.View.ReplaceInline(*OldHash, *NewHash, ESearchCase::CaseSensitive) != 2)) { return false; }
            Client->HandleExistingReply(200, Bad.Meta, TEXT("session-test"));
            if (State.bBusy && !Reply(Bad.View)) { return false; }
            return State.bHandoffPending && !State.Error.IsEmpty() && State.Models.IsEmpty() && NoControls() &&
                Posts == 3 && !Client->PendingAttached && Client->AttachedViews.FindRef(TEXT("player-a")) == BeforeReady;
        };
        if (!TestTrue(TEXT("Reject B's cursor before publishing A"), RejectHandoff(true, '7')) ||
            !TestTrue(TEXT("Reject B's request before publishing A"), RejectHandoff(false, 'd')) ||
            !TestTrue(TEXT("Reject the deployment selection that preceded placement"), RejectHandoff(false, '3')) ||
            !TestTrue(TEXT("A cursor cannot reuse the deployment selection result"), RejectHandoff(true, '5', TEXT("view-result-"))) ||
            !TestTrue(TEXT("A cursor cannot reuse A's order window"), RejectHandoff(true, 'b', TEXT("view-window-"))) ||
            !TestTrue(TEXT("A cursor cannot reuse B's order window"), RejectHandoff(true, 'a', TEXT("view-window-"))) ||
            !TestTrue(TEXT("Reject B's earlier form request"), RejectHandoff(false, '0')) ||
            !TestTrue(TEXT("Reject B's earlier form cursor"), RejectHandoff(true, '5')) ||
            !TestTrue(TEXT("Reject the retired placement request"), RejectHandoff(false, '1')) ||
            !TestTrue(TEXT("Reject the retired placement cursor"), RejectHandoff(true, 'c'))) { return false; }
        Client->HandleExistingReply(200, AMove.Meta, TEXT("session-test"));
        if (!TestTrue(TEXT("Ready can retry A's own Movement offer after B's form"),
            Reply(AMove.View) && State.Error.IsEmpty() && !State.bHandoffPending && Unchanged() && State.AttachedUnit && State.ViewerPlayerId == TEXT("player-a") &&
            State.RequestType == TEXT("select_movement_unit") && State.ProjectionRevision == 114 &&
            State.RequestId == TEXT("view-request-") + FString::ChrN(64, 'c') &&
            State.AttachedUnit->UnitId.Equals(Placement.UnitId, ESearchCase::CaseSensitive))) { return false; }
        const auto Original = State.AttachedUnit;
        if (!TestTrue(TEXT("Refresh retires the old button even at the same revision"),
            Refresh(AMove) && State.AttachedUnit && State.AttachedUnit != Original && !Client->SubmitAttachedUnit(Original)))
        { return false; }
        const auto Refreshed = State.AttachedUnit;
        if (!TestTrue(TEXT("B cannot use A's button"), Handoff(BMove) && NoControls() && Unchanged() &&
            !Client->SubmitAttachedUnit(Refreshed)) ||
            !TestTrue(TEXT("Returning to A requires a fresh button"), Handoff(AMove) && State.AttachedUnit &&
                State.AttachedUnit != Refreshed && !Client->SubmitAttachedUnit(Refreshed))) { return false; }

        const auto Current = State.AttachedUnit;
        const auto Source = Client->AttachedViews.FindRef(TEXT("player-a"));
        if (!TestTrue(TEXT("Only A's authenticated delivery can issue the unit"), Source && Source->UnitOffer == Current &&
            Source->Revision == 114 && Source->RequestId == State.RequestId && Current->ProjectionVersion == State.ProjectionVersion))
        { return false; }
        Client->SubmitOption(Placement.UnitId);
        TestFalse(TEXT("Missing button"), Client->SubmitAttachedUnit(nullptr));
        auto Substitute = MakeShared<FLiveCoreAttachedUnit>(*Current);
        Substitute->UnitId = Placement.Members.Last().PhysicalUnitId;
        TestFalse(TEXT("Cannot select the Leader alone"), Client->SubmitAttachedUnit(Substitute));
        Client->State.AttachedUnit = Substitute;
        TestFalse(TEXT("A substituted presentation cannot replace A's checkpoint"), Client->SubmitAttachedUnit(Substitute));
        Client->State.AttachedUnit = Current;
        Client->State.RequestId = TEXT("view-request-") + FString::ChrN(64, 'd');
        TestFalse(TEXT("B's private alias cannot select the unit"), Client->SubmitAttachedUnit(Current));
        Client->State.RequestId = Source->RequestId;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("Expired delivery version"), Client->SubmitAttachedUnit(Current));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("The displayed revisions must both match A's checkpoint"), Client->SubmitAttachedUnit(Current));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        if (!TestTrue(TEXT("Select exactly once and clear the presentation immediately"),
            Posts == 3 && Client->SubmitAttachedUnit(Current) && Posts == 4 && Client->PendingCommand && State.bBusy &&
            NoControls() && State.Models.IsEmpty() && !State.PublicPoints && !Client->SubmitAttachedUnit(Current))) { return false; }
        const auto& Pending = Client->PendingCommand.GetValue();
        const FString Sent = Pending.Body, Id = Pending.Id;
        TSharedPtr<FJsonObject> Root;
        Wire::FReadError Error;
        if (!TestTrue(TEXT("Use A's issued request and revision without copying B's receipt"),
            !Id.IsEmpty() && Pending.ViewerPlayerId == TEXT("player-a") && Pending.ExpectedRevision == Source->Revision &&
            Pending.AttachedUnitId.Equals(Placement.UnitId, ESearchCase::CaseSensitive) && Pending.AttachedFormId.IsEmpty() &&
            Pending.FirstEffect == EEffect::None && Pending.Operation == TEXT("submit_finite_decision") &&
            Wire::ParseObject(Sent, Root, Error) && Root->Values.Num() == 7 &&
            Root->GetStringField(TEXT("command_id")) == Id && Root->GetStringField(TEXT("result_id")) == Id + TEXT("-result") &&
            Root->GetStringField(TEXT("session_id")) == Source->SessionId && Root->GetStringField(TEXT("request_id")) == Source->RequestId &&
            Root->GetIntegerField(TEXT("expected_session_revision")) == Source->Revision)) { return false; }
        const auto Submission = Root->GetObjectField(TEXT("submission"));
        TestTrue(TEXT("Submit only the whole attached unit, without a movement action"), Submission->Values.Num() == 2 &&
            Submission->GetStringField(TEXT("submission_kind")) == TEXT("finite_option") &&
            Submission->GetStringField(TEXT("option_id")).Equals(Placement.UnitId, ESearchCase::CaseSensitive));

        const bool bRecover = First == EEffect::Shadow;
        if (bRecover)
        {
            // Exercise both retired form aliases and an incorrect starting cursor.
            FString BadResult = AAction.Meta;
            if (Choice == 0 && BadResult.ReplaceInline(*(TEXT("view-request-") + FString::ChrN(64, 'e')),
                *(TEXT("view-request-") + FString::ChrN(64, '0')), ESearchCase::CaseSensitive) != 1) { return false; }
            if (Choice == 1 && BadResult.ReplaceInline(*FString::ChrN(64, '0'),
                *FString::ChrN(64, '5'), ESearchCase::CaseSensitive) != 1) { return false; }
            if (!Reply(Receipt(Id, Choice == 2 ? BMove.Meta : AMove.Meta, BadResult, true)) ||
                !TestTrue(TEXT("A receipt with B's request or cursor leaves A's command unresolved"),
                    State.bUnknown && State.bCanReconcile && NoControls() && !State.bLastCommandHasOutcome && Posts == 4 &&
                    !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && !Client->SubmitAttachedUnit(Current))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Explicit reconciliation preserves A's exact command"),
                Posts == 5 && Client->PendingCommand && Client->PendingCommand->ViewerPlayerId == TEXT("player-a") &&
                Client->PendingCommand->Id == Id && Client->PendingCommand->Body.Equals(Sent, ESearchCase::CaseSensitive)))
            { return false; }
        }
        if (!Reply(Receipt(Id, AMove.Meta, AAction.Meta, true)) ||
            !TestTrue(TEXT("A committed selection retires the offer before the next read"), State.bLastCommandHasOutcome &&
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
                State.bBusy && NoControls() && !Client->PendingCommand)) { return false; }
        if (bRecover)
        {
            if (!Reply(AMove.View) || !TestTrue(TEXT("A stale projection cannot reopen the accepted selection"),
                !State.Error.IsEmpty() && State.Models.IsEmpty() && NoControls() && Client->CanRefresh() &&
                !Client->CanBeginPlayerHandoff() && !Client->SubmitAttachedUnit(Current) && Refresh(AAction))) { return false; }
        }
        else if (!Reply(AAction.View)) { return false; }

        const auto Action = [&](bool bViewerB)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            return State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile && Unchanged() &&
                (bViewerB ? NoControls() : HoldOnly(State, Placement.UnitId)) &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedAction &&
                State.ViewerPlayerId == (bViewerB ? TEXT("player-b") : TEXT("player-a")) &&
                State.ProjectionRevision == (bViewerB ? 103 : 119) && State.Phase == TEXT("battle / movement") &&
                Prompt && FString(Prompt->Title).Contains(TEXT("Movement")) &&
                (bViewerB || FString(Prompt->Detail).Contains(TEXT("Remain Stationary")));
        };
        if (!TestTrue(TEXT("A sees only Remain Stationary even after refresh"), Action(false) && Refresh(AAction) && Action(false)) ||
            !TestTrue(TEXT("B sees the same result without A's receipt"), Handoff(BAction) && Action(true) && Refresh(BAction) &&
                Action(true) && !Client->SubmitAttachedUnit(Current)) ||
            !TestTrue(TEXT("A returns to the unanswered action"), Handoff(AAction) && Action(false))) { return false; }
        for (const TCHAR* IdToTry : {TEXT("advance"), TEXT("normal_move"), TEXT("remain_stationary")})
        { Client->SubmitOption(IdToTry); }
        Client->ReconcileUnknown();
        TestTrue(TEXT("No generic action, repeated selection or replay"), !Client->SubmitAttachedUnit(Current) &&
            !Client->PendingCommand && Posts == (bRecover ? 5 : 4));
        Client->Shutdown();
        return true;
    };
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    {
        if (!BForm.Load(true, EStage::Form, First)) { AddError(TEXT("Missing B's Shadow Form projection.")); return false; }
        for (int32 Choice = 0; Choice < 3; ++Choice)
        {
            if (!RunCase(First, Choice)) { return false; }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495HoldCommandTest,
    "Warhammer.LiveCore.Unit.Attached495.HoldCommand", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495HoldCommandTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this);
    FDelivery Setup, AOrder, BOrder, BForm, AMove, BMove, AAction, BAction, AStop, BStop;
    if (!TestTrue(TEXT("Both player documents through Fire Overwatch"), !Reaction.IsEmpty() &&
        Setup.Load(false, EStage::Deployment) && AOrder.Load(false, EStage::Order) && BOrder.Load(true, EStage::Order) &&
        AMove.Load(false, EStage::Movement) && BMove.Load(true, EStage::Movement) &&
        AAction.Load(false, EStage::Action) && BAction.Load(true, EStage::Action) &&
        AStop.Load(false, EStage::Overwatch, EEffect::None, Reaction) &&
        BStop.Load(true, EStage::Overwatch, EEffect::None, Reaction))) { return false; }

    for (const bool bViewerB : {false, true})
    {
        FDelivery LaterShooting, LaterPass, LaterUse, PassType, UseType, LaterCharge;
        if (!TestTrue(TEXT("Build the later Shooting and Charge views"), LaterShooting.Load(bViewerB, EStage::ShootingWindow) &&
            LaterPass.LoadShooting(bViewerB, EStage::ShootingUnit, EDraught::Pass) &&
            LaterUse.LoadShooting(bViewerB, EStage::ShootingUnit, EDraught::Use) &&
            PassType.LoadShooting(bViewerB, EStage::ShootingType, EDraught::Pass) &&
            UseType.LoadShooting(bViewerB, EStage::ShootingType, EDraught::Use) &&
            LaterCharge.Load(bViewerB, EStage::WarpSurge)))
        { return false; }
        for (const auto* LaterView : {bViewerB ? &BAction : &AAction, bViewerB ? &BStop : &AStop,
            &LaterShooting, &LaterPass, &LaterUse, &PassType, &UseType, &LaterCharge})
        {
            auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
            Client->ExpectedViewerPlayerId = bViewerB ? TEXT("player-b") : TEXT("player-a");
            Client->State.ViewerPlayerId.Reset();
            Client->RequestAttemptForTests = [this](const FString&, const FString&, bool, bool)
            { AddError(TEXT("Opening after deployment without a receipt must stop at metadata.")); };
            Client->HandleExistingReply(200, LaterView->Meta, TEXT("session-test"));
            const auto& State = Client->GetState();
            if (!TestTrue(TEXT("A fresh open cannot infer prior commands from a later board"),
                !State.Error.IsEmpty() && !State.bHasSession && Client->CanCreateSession() &&
                !Client->bAttachedSession && !Client->PendingAttached && Client->AttachedViews.IsEmpty() &&
                Client->VerifiedGameId.IsEmpty() && Client->ExpectedViewerPlayerId.IsEmpty() && ClearedControls(State)))
            { return false; }
            Client->Shutdown();
        }
    }

    const auto RunCase = [&](EEffect First, int32 Choice)
    {
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
        const auto& State = Client->GetState();
        int32 Posts = 0;
        Client->BlockedReplyForTests.Emplace();
        Client->RequestAttemptForTests = [&](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            TestFalse(TEXT("No administrator traffic"), bAdmin);
            if (bMutation)
            {
                ++Posts;
                TestTrue(TEXT("Only player commands"), Verb == TEXT("POST") && Path == TEXT("/sessions/session-test/commands"));
            }
            else { TestTrue(TEXT("Read only"), Verb == TEXT("GET")); }
        };
        const auto Reply = [&](const FString& Text, int32 Status = 200)
        {
            if (!State.bBusy || !Client->BlockedReplyForTests.GetValue())
            { AddError(TEXT("Missing synthetic request.")); return false; }
            auto Callback = MoveTemp(Client->BlockedReplyForTests.GetValue());
            Client->State.bBusy = false;
            Client->State.LastHttpStatus = Status;
            Callback(Status, Text);
            return true;
        };
        const auto Hidden = [&]()
        {
            return ClearedControls(State) && !State.PublicPoints && !State.bHasPublicArmyRosters &&
                State.Models.IsEmpty() && State.Terrain.IsEmpty() && State.TerrainAreas.IsEmpty() && State.Objectives.IsEmpty();
        };
        const auto Handoff = [&](const FDelivery& Next)
        {
            if (!Client->BeginPlayerHandoff() || !State.bHandoffPending || !Hidden() || State.SetupPrompt(true, false) ||
                !State.ViewerPlayerId.IsEmpty() || State.bLastCommandHasOutcome || !State.LastOutcomeCode.IsEmpty()) { return false; }
            Client->HandleExistingReply(200, Next.Meta, TEXT("session-test"));
            return Reply(Next.View) && State.Error.IsEmpty() && !State.bHandoffPending &&
                !State.bLastCommandHasOutcome && State.LastOutcomeCode.IsEmpty() && !State.AcceptedActionCount;
        };
        const auto Refresh = [&](const FDelivery& Next)
        {
            Client->Refresh();
            return Hidden() && Reply(Next.Meta) && Hidden() && Reply(Next.View) && State.Error.IsEmpty();
        };
        const auto Commit = [&](const FDelivery& Before, const FDelivery& After, bool bFinite)
        {
            return Client->PendingCommand && Reply(Receipt(Client->PendingCommand->Id, Before.Meta, After.Meta, bFinite)) &&
                Reply(After.View) && State.Error.IsEmpty() && State.bLastCommandAccepted && State.bLastCommandCommitted;
        };

        Client->HandleExistingReply(200, Setup.Meta, TEXT("session-test"));
        if (!TestTrue(TEXT("Start with A's deployment"), Reply(Setup.View) && State.Deployment)) { return false; }
        const auto Placement = State.Deployment.GetValue();
        if (!TestTrue(TEXT("Place the group and resolve B's order and form"),
            Client->SubmitDeployment(Placement, ReviewedPoses(Placement)) && Commit(Setup, AOrder, false) &&
            Handoff(BOrder) && Client->SubmitAttachedOrder(State.AttachedOrder, First) && Commit(BOrder, BForm, true) &&
            Client->SubmitAttachedForm(State.AttachedForms, Choice) && Commit(BForm, BMove, true) && Handoff(AMove) &&
            State.AttachedUnit && !State.AttachedHold)) { return false; }
        const auto Board = State.Models;
        const auto Unit = State.AttachedUnit;
        if (!TestTrue(TEXT("A selects both components and receives a separate hold button"),
            Client->SubmitAttachedUnit(Unit) && Commit(AMove, AAction, true) && Posts == 4 && SameBoard(State, Board) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedAction && HoldOnly(State, Placement.UnitId)))
        { return false; }
        const auto Original = State.AttachedHold;
        if (!TestTrue(TEXT("Same-revision refresh retires the original hold"),
            Refresh(AAction) && HoldOnly(State, Placement.UnitId) && State.AttachedHold != Original &&
            !Client->SubmitAttachedHold(Original))) { return false; }
        const auto Refreshed = State.AttachedHold;
        if (!TestTrue(TEXT("B cannot use A's button or receipt"),
            Handoff(BAction) && ClearedControls(State) && SameBoard(State, Board) && State.ViewerPlayerId == TEXT("player-b") &&
            State.ProjectionRevision == 103 && !Client->SubmitAttachedHold(Refreshed)) ||
            !TestTrue(TEXT("Returning to A requires A's new button"), Handoff(AAction) && HoldOnly(State, Placement.UnitId) &&
                State.AttachedHold != Refreshed && !Client->SubmitAttachedHold(Refreshed))) { return false; }

        const auto Current = State.AttachedHold;
        const auto Source = Client->AttachedViews.FindRef(TEXT("player-a"));
        if (!TestTrue(TEXT("A's action matches the selection receipt"), Source && Source->HoldOffer == Current &&
            Source->Revision == 119 && Source->RequestId == State.RequestId && Source->Stage == EStage::Action &&
            Client->AttachedReceipt && Client->AttachedReceipt->RequestId == Source->RequestId &&
            Client->AttachedReceipt->Cursor == Source->Cursor)) { return false; }
        for (const TCHAR* Attempt : {TEXT("advance"), TEXT("normal_move"), TEXT("remain_stationary")})
        { Client->SubmitOption(Attempt); }
        TestFalse(TEXT("A cannot select the unit again"), Client->SubmitAttachedUnit(Unit));
        TestFalse(TEXT("Missing hold"), Client->SubmitAttachedHold(nullptr));
        auto Substitute = MakeShared<FLiveCoreAttachedHold>(*Current);
        TestFalse(TEXT("Copied hold"), Client->SubmitAttachedHold(Substitute));
        Substitute->UnitId = Placement.Members.Last().PhysicalUnitId;
        Client->State.AttachedHold = Substitute;
        TestFalse(TEXT("Leader alone"), Client->SubmitAttachedHold(Substitute));
        Substitute->UnitId = Current->UnitId;
        Substitute->OptionId = TEXT("normal_move");
        TestFalse(TEXT("Substituted movement action"), Client->SubmitAttachedHold(Substitute));
        Client->State.AttachedHold = Current;
        Client->State.RequestId = TEXT("view-request-") + FString::ChrN(64, 'f');
        TestFalse(TEXT("B's action alias"), Client->SubmitAttachedHold(Current));
        Client->State.RequestId = Source->RequestId;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("Expired action delivery"), Client->SubmitAttachedHold(Current));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("Revision diverged from A's verified action"), Client->SubmitAttachedHold(Current));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        if (!TestTrue(TEXT("Only the current hold dispatches once and immediately retires the display"),
            Posts == 4 && Client->SubmitAttachedHold(Current) && Posts == 5 && Client->PendingCommand && State.bBusy &&
            Hidden() && !Client->SubmitAttachedHold(Current) && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff()))
        { return false; }
        const auto& Pending = Client->PendingCommand.GetValue();
        const FString Sent = Pending.Body, Id = Pending.Id;
        TSharedPtr<FJsonObject> Root;
        Wire::FReadError Error;
        if (!TestTrue(TEXT("Hold uses A's own finite request and revision"),
            !Id.IsEmpty() && Pending.ViewerPlayerId == TEXT("player-a") && Pending.ExpectedRevision == Source->Revision &&
            Pending.Operation == TEXT("submit_finite_decision") && Wire::ParseObject(Sent, Root, Error) && Root->Values.Num() == 7 &&
            Root->GetStringField(TEXT("command_id")) == Id && Root->GetStringField(TEXT("result_id")) == Id + TEXT("-result") &&
            Root->GetStringField(TEXT("session_id")) == Source->SessionId && Root->GetStringField(TEXT("request_id")) == Source->RequestId &&
            Root->GetIntegerField(TEXT("expected_session_revision")) == Source->Revision)) { return false; }
        const auto Submission = Root->GetObjectField(TEXT("submission"));
        TestTrue(TEXT("Only the issued stationary ID, no unit payload, poses or movement"),
            Submission->Values.Num() == 2 && Submission->GetStringField(TEXT("submission_kind")) == TEXT("finite_option") &&
            Submission->GetStringField(TEXT("option_id")).Equals(Current->OptionId, ESearchCase::CaseSensitive));

        const bool bRecover = Choice == 2;
        if (bRecover)
        {
            const bool bTimeout = First == EEffect::Shadow;
            if (!(bTimeout ? Reply(FString(), 0) : Reply(Receipt(Id, BAction.Meta, AStop.Meta, true))) ||
                !TestTrue(TEXT("Timeout or another viewer's cursor keeps the hold unresolved"),
                    State.bUnknown && State.bCanReconcile && Hidden() && !State.bLastCommandHasOutcome && Posts == 5 &&
                    !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && !Client->SubmitAttachedHold(Current)))
            { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Reconciliation repeats exactly A's original command"),
                Posts == 6 && Client->PendingCommand && Client->PendingCommand->ViewerPlayerId == TEXT("player-a") &&
                Client->PendingCommand->Id == Id && Client->PendingCommand->Body.Equals(Sent, ESearchCase::CaseSensitive)))
            { return false; }
        }
        if (!Reply(Receipt(Id, AAction.Meta, AStop.Meta, true)) ||
            !TestTrue(TEXT("Committed hold retires before reading the next view"), State.bLastCommandHasOutcome &&
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
                State.bBusy && Hidden() && !Client->PendingCommand && !Client->SubmitAttachedHold(Current))) { return false; }
        if (bRecover)
        {
            if (!Reply(AAction.View) || !TestTrue(TEXT("Stale action cannot restore an accepted hold"),
                !State.Error.IsEmpty() && Hidden() && Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
                !Client->SubmitAttachedHold(Current) && Refresh(AStop))) { return false; }
        }
        else if (!Reply(AStop.View)) { return false; }

        const auto Stopped = [&](bool bViewerB)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            return State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile &&
                (bViewerB ? DeclineOnly(State, Placement.UnitId) : ClearedControls(State)) &&
                SameBoard(State, Board) && State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedOverwatch &&
                State.ViewerPlayerId == (bViewerB ? TEXT("player-b") : TEXT("player-a")) &&
                State.ProjectionRevision == (bViewerB ? 108 : 126) && State.Phase == TEXT("battle / movement") &&
                Prompt && (FString(Prompt->Title).Contains(TEXT("Fire Overwatch")) ||
                    FString(Prompt->Detail).Contains(TEXT("Fire Overwatch")));
        };
        if (!TestTrue(TEXT("A sees B's unanswered reaction after refresh"), Stopped(false) && Refresh(AStop) && Stopped(false)))
        { return false; }

        // Recompute both hashes after changing every copy of one alias. Cover
        // B's retired order window and A's private reaction window and record.
        const auto BeforeReady = Client->AttachedViews.FindRef(TEXT("player-b"));
        FString Crossed = Reaction;
        FDelivery Bad;
        const TCHAR* AliasToken = Choice == 2 ? TEXT("@record") : TEXT("@reaction");
        const FString Reused = FString::ChrN(64, Choice == 0 ? 'a' : Choice == 1 ? '7' : 'c');
        if (!TestTrue(TEXT("A reused reaction alias leaves B's verified checkpoint and privacy screen intact"),
            BeforeReady && Crossed.ReplaceInline(AliasToken, *Reused, ESearchCase::CaseSensitive) > 0 &&
            Bad.Load(true, EStage::Overwatch, EEffect::None, Crossed) && !Handoff(Bad) &&
            State.bHandoffPending && Hidden() && !State.bBusy && !Client->PendingAttached &&
            Client->AttachedViews.FindRef(TEXT("player-b")) == BeforeReady &&
            State.Error == (Choice == 0 ? TEXT("The attached deployment reused a player alias.") :
                TEXT("The attached projection reuses another player's private alias."))))
        { return false; }
        Client->HandleExistingReply(200, BStop.Meta, TEXT("session-test"));
        if (!TestTrue(TEXT("B can retry Ready and see only the decline without A's receipt"),
            Reply(BStop.View) && !State.bHandoffPending && !State.bLastCommandHasOutcome && State.LastOutcomeCode.IsEmpty() &&
            !State.AcceptedActionCount && Stopped(true) && Refresh(BStop) && Stopped(true)))
        { return false; }
        Client->SubmitOption(TEXT("decline_stratagem_window"));
        Client->SubmitOption(TEXT("submit_parameterized_payload"));
        Client->ReconcileUnknown();
        TestTrue(TEXT("No generic submit or repeated hold"), !Client->SubmitAttachedHold(Current) &&
            Handoff(AStop) && Stopped(false) && !Client->SubmitAttachedHold(Current) &&
            !Client->PendingCommand && Posts == (bRecover ? 6 : 5));
        Client->Shutdown();
        return true;
    };
    for (const auto First : {EEffect::Commander, EEffect::Shadow})
    {
        if (!BForm.Load(true, EStage::Form, First)) { AddError(TEXT("Missing B's Shadow Form projection.")); return false; }
        for (int32 Choice = 0; Choice < 3; ++Choice)
        {
            if (!RunCase(First, Choice)) { return false; }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DeclineCommandTest,
    "Warhammer.LiveCore.Unit.Attached495.DeclineCommand", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DeclineCommandTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this);
    FDelivery Setup, AOrder, BOrder, BForm, AMove, BMove, AAction, AReaction, BReaction, AShooting, BShooting;
    if (!TestTrue(TEXT("Both player documents through the Shooting window"), !Reaction.IsEmpty() &&
        Setup.Load(false, EStage::Deployment) && AOrder.Load(false, EStage::Order) && BOrder.Load(true, EStage::Order) &&
        AMove.Load(false, EStage::Movement) && BMove.Load(true, EStage::Movement) && AAction.Load(false, EStage::Action) &&
        AReaction.Load(false, EStage::Overwatch, EEffect::None, Reaction) &&
        BReaction.Load(true, EStage::Overwatch, EEffect::None, Reaction) &&
        AShooting.Load(false, EStage::ShootingWindow) && BShooting.Load(true, EStage::ShootingWindow))) { return false; }

    enum class EReply { Success, Timeout, WrongCursor, WrongViewer, WrongOperation, WrongStage, WrongStatus };
    const auto RunCase = [&](EEffect First, int32 Choice, EReply Result)
    {
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
        const auto& State = Client->GetState();
        int32 Posts = 0;
        Client->BlockedReplyForTests.Emplace();
        Client->RequestAttemptForTests = [&](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            TestFalse(TEXT("No administrator traffic"), bAdmin);
            if (bMutation)
            {
                ++Posts;
                TestTrue(TEXT("Only player commands"), Verb == TEXT("POST") && Path == TEXT("/sessions/session-test/commands"));
            }
            else { TestTrue(TEXT("Read only"), Verb == TEXT("GET")); }
        };
        const auto Reply = [&](const FString& Text, int32 Status = 200)
        {
            if (!State.bBusy || !Client->BlockedReplyForTests.GetValue())
            { AddError(TEXT("Missing synthetic request.")); return false; }
            auto Callback = MoveTemp(Client->BlockedReplyForTests.GetValue());
            Client->State.bBusy = false;
            Client->State.LastHttpStatus = Status;
            Callback(Status, Text);
            return true;
        };
        const auto Hidden = [&]()
        {
            return ClearedControls(State) && !State.PublicPoints && !State.bHasPublicArmyRosters &&
                State.Models.IsEmpty() && State.Terrain.IsEmpty() && State.TerrainAreas.IsEmpty() && State.Objectives.IsEmpty();
        };
        const auto Handoff = [&](const FDelivery& Next)
        {
            if (!Client->BeginPlayerHandoff() || !State.bHandoffPending || !Hidden() || State.SetupPrompt(true, false) ||
                !State.ViewerPlayerId.IsEmpty() || State.bLastCommandHasOutcome || !State.LastOutcomeCode.IsEmpty()) { return false; }
            Client->HandleExistingReply(200, Next.Meta, TEXT("session-test"));
            return Reply(Next.View) && State.Error.IsEmpty() && !State.bHandoffPending &&
                !State.bLastCommandHasOutcome && State.LastOutcomeCode.IsEmpty() && !State.AcceptedActionCount;
        };
        const auto Refresh = [&](const FDelivery& Next)
        {
            Client->Refresh();
            return Hidden() && Reply(Next.Meta) && Hidden() && Reply(Next.View) && State.Error.IsEmpty();
        };
        const auto Commit = [&](const FDelivery& Before, const FDelivery& After, bool bFinite)
        {
            return Client->PendingCommand && Reply(Receipt(Client->PendingCommand->Id, Before.Meta, After.Meta, bFinite)) &&
                Reply(After.View) && State.Error.IsEmpty() && State.bLastCommandAccepted && State.bLastCommandCommitted;
        };

        Client->HandleExistingReply(200, Setup.Meta, TEXT("session-test"));
        if (!TestTrue(TEXT("Start with A's deployment"), Reply(Setup.View) && State.Deployment)) { return false; }
        const auto Placement = State.Deployment.GetValue();
        if (!TestTrue(TEXT("Reach B's reaction through a committed stationary action"),
            BForm.Load(true, EStage::Form, First) && Client->SubmitDeployment(Placement, ReviewedPoses(Placement)) &&
            Commit(Setup, AOrder, false) && Handoff(BOrder) && Client->SubmitAttachedOrder(State.AttachedOrder, First) &&
            Commit(BOrder, BForm, true) && Client->SubmitAttachedForm(State.AttachedForms, Choice) && Commit(BForm, BMove, true) &&
            Handoff(AMove) && Client->SubmitAttachedUnit(State.AttachedUnit) && Commit(AMove, AAction, true) &&
            Client->SubmitAttachedHold(State.AttachedHold) && Commit(AAction, AReaction, true) && ClearedControls(State) &&
            Posts == 5 && State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedOverwatch)) { return false; }
        const auto Board = State.Models;
        if (!TestTrue(TEXT("B gets the only decline"), Handoff(BReaction) && DeclineOnly(State, Placement.UnitId)))
        { return false; }
        const auto Original = State.AttachedDecline;
        if (!TestTrue(TEXT("Refresh retires the previous offer even at the same revision"),
            Refresh(BReaction) && DeclineOnly(State, Placement.UnitId) && State.AttachedDecline != Original &&
            !Client->SubmitAttachedDecline(Original))) { return false; }
        const auto Refreshed = State.AttachedDecline;
        if (!TestTrue(TEXT("A cannot decline B's offer"), Handoff(AReaction) && ClearedControls(State) &&
            !Client->SubmitAttachedDecline(Refreshed)) ||
            !TestTrue(TEXT("B must use the new delivery"), Handoff(BReaction) && DeclineOnly(State, Placement.UnitId) &&
                State.AttachedDecline != Refreshed && !Client->SubmitAttachedDecline(Refreshed))) { return false; }

        const auto Current = State.AttachedDecline;
        const auto Source = Client->AttachedViews.FindRef(TEXT("player-b"));
        if (!TestTrue(TEXT("Use B's own reaction checkpoint after A's hold"), Source && Source->DeclineOffer == Current &&
            Source->ReactionWindowId == Current->WindowId && Source->ReactionWindowId != Source->WindowId &&
            Source->Revision == 108 && Source->RequestId == State.RequestId && Source->Stage == EStage::Overwatch &&
            Client->AttachedReceipt && Client->AttachedReceipt->Viewer == TEXT("player-a") &&
            Client->AttachedReceipt->RequestId != Source->RequestId && Client->AttachedReceipt->Cursor != Source->Cursor))
        { return false; }
        Client->SubmitOption(TEXT("decline_stratagem_window"));
        Client->SubmitOption(TEXT("submit_parameterized_payload"));
        TestFalse(TEXT("No missing offer"), Client->SubmitAttachedDecline(nullptr));
        auto Substitute = MakeShared<FLiveCoreAttachedDecline>(*Current);
        TestFalse(TEXT("No copied offer"), Client->SubmitAttachedDecline(Substitute));
        Client->State.AttachedDecline = Substitute;
        Substitute->UnitId = Placement.Members.Last().PhysicalUnitId;
        TestFalse(TEXT("No physical component in place of the group"), Client->SubmitAttachedDecline(Substitute));
        Substitute->UnitId = Current->UnitId;
        Substitute->WindowId = TEXT("view-window-") + FString::ChrN(64, '7');
        TestFalse(TEXT("No substituted window"), Client->SubmitAttachedDecline(Substitute));
        Client->State.AttachedDecline = Current;
        Client->State.RequestId = Client->AttachedReceipt->RequestId;
        TestFalse(TEXT("No request from A's receipt"), Client->SubmitAttachedDecline(Current));
        Client->State.RequestId = Source->RequestId;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("No expired button"), Client->SubmitAttachedDecline(Current));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("Both displayed revisions must match B's delivery"), Client->SubmitAttachedDecline(Current));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        if (!TestTrue(TEXT("One decline immediately retires the offer"), Posts == 5 && Client->SubmitAttachedDecline(Current) &&
            Posts == 6 && Client->PendingCommand && State.bBusy && Hidden() && !Client->SubmitAttachedDecline(Current) &&
            !Client->CanRefresh() && !Client->CanBeginPlayerHandoff())) { return false; }
        const auto& Pending = Client->PendingCommand.GetValue();
        const FString Sent = Pending.Body, Id = Pending.Id;
        TSharedPtr<FJsonObject> Root;
        Wire::FReadError Error;
        if (!TestTrue(TEXT("Use B's issued request and revision"), !Id.IsEmpty() && Pending.ViewerPlayerId == TEXT("player-b") &&
            Pending.ExpectedRevision == Source->Revision && Pending.Operation == TEXT("submit_parameterized_decision") &&
            Wire::ParseObject(Sent, Root, Error) && Root->Values.Num() == 7 &&
            Root->GetStringField(TEXT("command_id")) == Id && Root->GetStringField(TEXT("result_id")) == Id + TEXT("-result") &&
            Root->GetStringField(TEXT("session_id")) == Source->SessionId && Root->GetStringField(TEXT("request_id")) == Source->RequestId &&
            Root->GetIntegerField(TEXT("expected_session_revision")) == Source->Revision)) { return false; }
        const auto Submission = Root->GetObjectField(TEXT("submission"));
        const auto Payload = Submission->GetObjectField(TEXT("payload"));
        TestTrue(TEXT("Only a free decline, no target or payment"), Submission->Values.Num() == 2 &&
            Submission->GetStringField(TEXT("submission_kind")) == TEXT("parameterized_payload") && Payload->Values.Num() == 1 &&
            Payload->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));

        const FString Success = Receipt(Id, BReaction.Meta, BShooting.Meta, false);
        const bool bRecover = Result != EReply::Success;
        if (bRecover)
        {
            const FString Wrong = Result == EReply::WrongCursor ? Receipt(Id, AReaction.Meta, BShooting.Meta, false) :
                Result == EReply::WrongViewer ? Receipt(Id, BReaction.Meta, AShooting.Meta, false) :
                Result == EReply::WrongOperation ? Receipt(Id, BReaction.Meta, BShooting.Meta, true) :
                Result == EReply::WrongStage ? Receipt(Id, BReaction.Meta, BReaction.Meta, false) :
                Result == EReply::WrongStatus ? Success : FString();
            if (!Reply(Wrong, Result == EReply::Timeout ? 0 : Result == EReply::WrongStatus ? 201 : 200) ||
                !TestTrue(TEXT("Timeout or mismatched receipt leaves the decline unresolved"),
                    State.bUnknown && State.bCanReconcile && Hidden() && !State.bLastCommandHasOutcome && Posts == 6 &&
                    !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && !Client->SubmitAttachedDecline(Current)))
            { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Explicit reconciliation repeats B's exact command"), Posts == 7 && Client->PendingCommand &&
                Client->PendingCommand->ViewerPlayerId == TEXT("player-b") && Client->PendingCommand->Id == Id &&
                Client->PendingCommand->Body.Equals(Sent, ESearchCase::CaseSensitive))) { return false; }
        }
        if (!Reply(Success) || !TestTrue(TEXT("Commit counts once and retires the command before the next read"),
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == 1 && State.bBusy && Hidden() && !Client->PendingCommand &&
            !Client->SubmitAttachedDecline(Current))) { return false; }
        if (bRecover)
        {
            if (!Reply(BReaction.View) || !TestTrue(TEXT("A stale read cannot restore B's accepted decline"),
                !State.Error.IsEmpty() && Hidden() && Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
                !Client->SubmitAttachedDecline(Current) && Refresh(BShooting))) { return false; }
        }
        else if (!Reply(BShooting.View)) { return false; }

        const auto Stopped = [&](bool bViewerB)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            return State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile &&
                (bViewerB ? ClearedControls(State) : DraughtOnly(State, Placement.UnitId)) &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingWindow && SameBoard(State, Board) &&
                State.ViewerPlayerId == (bViewerB ? TEXT("player-b") : TEXT("player-a")) &&
                State.ProjectionRevision == (bViewerB ? 115 : 131) && State.Phase == TEXT("battle / shooting") &&
                Prompt && (FString(Prompt->Title).Contains(TEXT("Draught of Terror")) ||
                    FString(Prompt->Detail).Contains(TEXT("Draught of Terror")));
        };
        if (!TestTrue(TEXT("B sees A's unanswered Shooting window"), Stopped(true) && Refresh(BShooting) && Stopped(true)))
        { return false; }

        // Change every copy and rehash the projection. Across the six form
        // paths try retired order and reaction aliases and B's new aliases.
        const auto BeforeReady = Client->AttachedViews.FindRef(TEXT("player-a"));
        const auto AfterDecline = Client->AttachedViews.FindRef(TEXT("player-b"));
        if (!TestTrue(TEXT("Keep both players' checkpoints"), BeforeReady && AfterDecline)) { return false; }
        const bool bRecord = First == EEffect::Shadow;
        const FString AliasPrefix = bRecord ? TEXT("view-record-") : TEXT("view-window-");
        const FString Issued = AliasPrefix + FString::ChrN(64, bRecord ? 'f' : 'c');
        const FString& Reused = bRecord ?
            (Choice == 0 ? BeforeReady->ReactionRecordId : Choice == 1 ? AfterDecline->ReactionRecordId : AfterDecline->ShootingRecordId) :
            (Choice == 0 ? BeforeReady->WindowId : Choice == 1 ? BeforeReady->ReactionWindowId : AfterDecline->ShootingWindowId);
        const bool bCrossed = bRecord ? Choice != 0 : Choice == 2;
        FDelivery Bad = AShooting;
        TSharedPtr<FJsonObject> Envelope;
        if (!TestTrue(TEXT("Change the Shooting alias in every copy"),
            !Reused.IsEmpty() && Bad.View.ReplaceInline(*Issued, *Reused,
                ESearchCase::CaseSensitive) == (bRecord ? 1 : 2) && Wire::ParseObject(Bad.View, Envelope, Error)))
        { return false; }
        const FString OldHash = Envelope->GetStringField(TEXT("projection_state_hash"));
        const FString NewHash = ProjectionHash(Envelope->GetObjectField(TEXT("projection")));
        if (!TestTrue(TEXT("A stale or crossed Shooting alias keeps the handoff private and retryable"),
            NewHash.Len() == 64 && OldHash != NewHash &&
            Bad.Meta.ReplaceInline(*OldHash, *NewHash, ESearchCase::CaseSensitive) == 1 &&
            Bad.View.ReplaceInline(*OldHash, *NewHash, ESearchCase::CaseSensitive) == 2 &&
            !Handoff(Bad) && Hidden() && State.bHandoffPending && !State.bBusy && !Client->PendingAttached &&
            Client->AttachedViews.FindRef(TEXT("player-a")) == BeforeReady &&
            State.Error == (bCrossed ? TEXT("The attached projection reuses another player's private alias.") :
                TEXT("The attached deployment reused a player alias."))))
        { return false; }
        Client->HandleExistingReply(200, AShooting.Meta, TEXT("session-test"));
        if (!TestTrue(TEXT("A gets the finite Draught choice on the corrected window"), Reply(AShooting.View) && !State.bHandoffPending &&
            !State.bLastCommandHasOutcome && State.LastOutcomeCode.IsEmpty() && !State.AcceptedActionCount &&
            Stopped(false) && Refresh(AShooting) && Stopped(false))) { return false; }
        Client->SubmitOption(TEXT("decline_stratagem_window"));
        Client->SubmitOption(TEXT("use-stratagem:000008437004:target:") + Placement.UnitId);
        Client->ReconcileUnknown();
        TestTrue(TEXT("No generic submission or replay from either player"), !Client->SubmitAttachedDecline(Current) &&
            Handoff(BShooting) && Stopped(true) && !Client->SubmitAttachedDecline(Current) &&
            !Client->PendingCommand && Posts == (bRecover ? 7 : 6));
        Client->Shutdown();
        return true;
    };
    return RunCase(EEffect::Commander, 0, EReply::Success) && RunCase(EEffect::Shadow, 2, EReply::Success) &&
        RunCase(EEffect::Commander, 1, EReply::Timeout) && RunCase(EEffect::Shadow, 1, EReply::WrongCursor) &&
        RunCase(EEffect::Commander, 2, EReply::WrongViewer) && RunCase(EEffect::Shadow, 0, EReply::WrongOperation) &&
        RunCase(EEffect::Commander, 0, EReply::WrongStage) && RunCase(EEffect::Shadow, 2, EReply::WrongStatus);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DraughtCommandTest,
    "Warhammer.LiveCore.Unit.Attached495.DraughtCommand", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DraughtCommandTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    const FString Reaction = OverwatchDecision(*this);
    const FString DefenderReaction = OverwatchDecision(*this, /*bDefenderTurn=*/true);
    FDelivery Setup, AOrder, BOrder, AMove, BMove, AAction, AReaction, BReaction, AWindow, BWindow;
    if (!TestTrue(TEXT("Both player documents through B's decline"), !Reaction.IsEmpty() &&
        Setup.Load(false, EStage::Deployment) && AOrder.Load(false, EStage::Order) && BOrder.Load(true, EStage::Order) &&
        AMove.Load(false, EStage::Movement) && BMove.Load(true, EStage::Movement) && AAction.Load(false, EStage::Action) &&
        AReaction.Load(false, EStage::Overwatch, EEffect::None, Reaction) &&
        BReaction.Load(true, EStage::Overwatch, EEffect::None, Reaction) &&
        AWindow.Load(false, EStage::ShootingWindow) && BWindow.Load(true, EStage::ShootingWindow))) { return false; }

    FDraughtInputs Inputs;
    {
        FDelivery Fresh, Local;
        if (!TestTrue(TEXT("B's serialized Charge document matches a fresh build"),
            Fresh.Load(true, EStage::WarpSurge) && Inputs.Load(Local, true, EStage::WarpSurge) &&
            FDraughtInputs::SameDocument(Fresh, Local))) { return false; }
        FDelivery Crossed = Fresh;
        if (!TestTrue(TEXT("B's crossed window matches a freshly resealed document"),
            Crossed.ReplaceResult(WarpWindow(true), WarpWindow(false), 3) &&
            Inputs.ReplaceResult(Local, WarpWindow(true), WarpWindow(false), 3) &&
            FDraughtInputs::SameDocument(Crossed, Local))) { return false; }
        Local.Meta.Reset();
        Local.View.Reset();
        if (!TestTrue(TEXT("Editing a case cannot alter the original or the crossed window for later cases"),
            Inputs.Load(Local, true, EStage::WarpSurge) && FDraughtInputs::SameDocument(Fresh, Local) &&
            Inputs.ReplaceResult(Local, WarpWindow(true), WarpWindow(false), 3) &&
            FDraughtInputs::SameDocument(Crossed, Local))) { return false; }
    }

    enum class ERefusal
    {
        None, WarpSurge, BindingShadow, DeathDenied, DefenderUnit, DefenderHold, DefenderDecline, DefenderEnd,
        RoundTwoOrder, RoundTwoForm
    };
    int32 Sessions = 0, ChargeRejections = 0, FightRejections = 0, CommandRejections = 0;
    const auto RunCase = [&](EDraught Choice, bool bRecover, bool bSkipShooter, bool bShowTypeToB, bool bShowWarpToB = true,
        ERefusal Refuse = ERefusal::None, EStage Stop = EStage::DefenderMovement, int32 OtherForm = INDEX_NONE,
        EStage AlteredStage = EStage::Deployment, EEffect Again = EEffect::None, int32 NextForm = INDEX_NONE,
        bool bChangePoseToken = false)
    {
        FDelivery BForm, AUnit, BUnit;
        const auto First = bRecover ? EEffect::Shadow : EEffect::Commander;
        const int32 FormIndex = OtherForm == INDEX_NONE ? (bRecover ? 2 : 0) : OtherForm;
        const bool bUse = Choice == EDraught::Use;
        const auto Alternative = bUse ? EDraught::Pass : EDraught::Use;
        ++Sessions;
        // Later refusals, altered replies and second-round choices start from one of
        // three already exercised Pass histories. Never share sessions or their results.
        // Retain every mutation on novel histories and through representative round-two
        // completions. On repeats still reject a bad view before each valid handoff.
        const bool bSharedOpening = !bUse && !bSkipShooter && bShowWarpToB && OtherForm == INDEX_NONE &&
            (bShowTypeToB || bRecover);
        const bool bReferenceRoute = Refuse == ERefusal::None && AlteredStage == EStage::Deployment &&
            (Stop == EStage::DefenderMovement || (Stop == EStage::RoundTwoOrder &&
                (Again == EEffect::None || (Again == EEffect::Commander && NextForm == 0))));
        const bool bExerciseAllAliases = !bSharedOpening || bReferenceRoute;
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
        const auto& State = Client->GetState();
        int32 Posts = 0;
        Client->BlockedReplyForTests.Emplace();
        Client->RequestAttemptForTests = [&](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            TestFalse(TEXT("No administrator traffic"), bAdmin);
            if (bMutation)
            {
                ++Posts;
                TestTrue(TEXT("Only player commands"), Verb == TEXT("POST") && Path == TEXT("/sessions/session-test/commands"));
            }
            else { TestTrue(TEXT("Read only"), Verb == TEXT("GET")); }
        };
        const auto Reply = [&](const FString& Text, int32 Status = 200)
        {
            if (!State.bBusy || !Client->BlockedReplyForTests.GetValue())
            { AddError(TEXT("Missing synthetic request.")); return false; }
            auto Callback = MoveTemp(Client->BlockedReplyForTests.GetValue());
            Client->State.bBusy = false;
            Client->State.LastHttpStatus = Status;
            Callback(Status, Text);
            return true;
        };
        const auto Hidden = [&]()
        {
            return ClearedControls(State) && !State.PublicPoints && !State.bHasPublicArmyRosters &&
                State.Models.IsEmpty() && State.Terrain.IsEmpty() && State.TerrainAreas.IsEmpty() && State.Objectives.IsEmpty();
        };
        const auto FinishHandoff = [&](const FDelivery& Next, const TArray<FDelivery>& RejectedViews = {},
            bool bExpectAliasError = false)
        {
            if (!State.bHandoffPending || !Hidden() || State.SetupPrompt(true, false) ||
                !State.ViewerPlayerId.IsEmpty() || State.bLastCommandHasOutcome || !State.LastOutcomeCode.IsEmpty()) { return false; }
            for (int32 RejectionIndex = 0; RejectionIndex < RejectedViews.Num(); ++RejectionIndex)
            {
                const auto& Invalid = RejectedViews[RejectionIndex];
                const auto PreviousA = Client->AttachedViews.FindRef(TEXT("player-a"));
                const auto PreviousB = Client->AttachedViews.FindRef(TEXT("player-b"));
                Client->HandleExistingReply(200, Invalid.Meta, TEXT("session-test"));
                if (!Reply(Invalid.View) || !State.bHandoffPending || State.Error.IsEmpty() || !Hidden() ||
                    (bExpectAliasError && State.Error != TEXT("The attached projection reuses another player's private alias.")) ||
                    !State.ViewerPlayerId.IsEmpty() || Client->PendingCommand ||
                    Client->PendingAttached || Client->AttachedViews.FindRef(TEXT("player-a")) != PreviousA ||
                    Client->AttachedViews.FindRef(TEXT("player-b")) != PreviousB)
                {
                    AddError(FString::Printf(TEXT("Draught session %d failed rejection %d of %d on handoff."),
                        Sessions, RejectionIndex + 1, RejectedViews.Num()));
                    return false;
                }
            }
            Client->HandleExistingReply(200, Next.Meta, TEXT("session-test"));
            return Reply(Next.View) && State.Error.IsEmpty() && !State.bHandoffPending &&
                !State.bLastCommandHasOutcome && State.LastOutcomeCode.IsEmpty() && !State.AcceptedActionCount;
        };
        const auto Handoff = [&](const FDelivery& Next, const TArray<FDelivery>& RejectedViews = {},
            bool bExpectAliasError = false)
        {
            return Client->BeginPlayerHandoff() && FinishHandoff(Next, RejectedViews, bExpectAliasError);
        };
        const auto Refresh = [&](const FDelivery& Next)
        {
            Client->Refresh();
            return Hidden() && Reply(Next.Meta) && Hidden() && Reply(Next.View) && State.Error.IsEmpty();
        };
        const auto RejectWitnessTwice = [&](const FString& SentId, const FDelivery& Before, FDelivery Changed)
        {
            const auto Last = Client->AttachedViews.FindRef(State.ViewerPlayerId);
            const int32 PostCount = Posts;
            const int32 SnapshotCount = AlteredStage >= EStage::RoundTwoOrder ? 3 : 2;
            // Both changes have matching metadata and receipt hashes. A changed objective
            // fails the opening check first. Equivalent coordinates with a different
            // wire spelling pass that check but change the public board digest.
            const TCHAR* ExpectedError = bChangePoseToken
                ? TEXT("The attached deployment changed during inspection.")
                : TEXT("The attached deployment differs from this player's verified setup.");
            const bool bChanged = bChangePoseToken
                ? Inputs.ReplaceResult(Changed, TEXT("25.25"), TEXT("25.250"), 2)
                : Inputs.ReplaceResult(Changed, GuardMarker, OtherMarker, SnapshotCount);
            if (!TestTrue(TEXT("Commit the receipt while retaining the original board and turn history"),
                Last && !Last->PublicDigest.IsEmpty() && !Last->OpeningDigest.IsEmpty() && bChanged &&
                Reply(Receipt(SentId, Before.Meta, Changed.Meta, AlteredStage != EStage::DefenderShooting)) &&
                State.bLastCommandAccepted && State.bLastCommandCommitted && !Client->PendingCommand &&
                Client->PendingAttached && Client->PendingAttached->Stage == AlteredStage &&
                Client->PendingAttached->PublicDigest == Last->PublicDigest &&
                Client->PendingAttached->OpeningDigest == Last->OpeningDigest)) { return false; }
            for (int32 ReadIndex = 0; ReadIndex < 2; ++ReadIndex)
            {
                if (ReadIndex)
                {
                    Client->Refresh();
                    if (!TestTrue(TEXT("Refresh recovers the board check from the original command"),
                        Hidden() && Reply(Changed.Meta) && Client->PendingAttached &&
                        Client->PendingAttached->PublicDigest == Last->PublicDigest &&
                        Client->PendingAttached->OpeningDigest == Last->OpeningDigest)) { return false; }
                }
                if (!TestTrue(FString::Printf(TEXT("Read %d rejects the altered %s and keeps the original view"),
                    ReadIndex + 1, bChangePoseToken ? TEXT("board") : TEXT("turn history")),
                    Reply(Changed.View) && State.Error == ExpectedError &&
                    Hidden() && !Client->PendingAttached && !Client->PendingCommand && Client->CanRefresh() &&
                    !Client->CanBeginPlayerHandoff() && Posts == PostCount &&
                    Client->AttachedViews.FindRef(Last->Viewer) == Last)) { return false; }
            }
            Client->Shutdown();
            return true;
        };
        const auto Commit = [&](const FDelivery& Before, const FDelivery& After, bool bFinite)
        {
            return Client->PendingCommand && Reply(Receipt(Client->PendingCommand->Id, Before.Meta, After.Meta, bFinite)) &&
                Reply(After.View) && State.Error.IsEmpty() && State.bLastCommandAccepted && State.bLastCommandCommitted;
        };

        Client->HandleExistingReply(200, Setup.Meta, TEXT("session-test"));
        if (!TestTrue(TEXT("Start with A's deployment"), Reply(Setup.View) && State.Deployment)) { return false; }
        const auto Placement = State.Deployment.GetValue();
        if (!TestTrue(TEXT("Hand the first round order to B"),
            Inputs.Load(BForm, true, EStage::Form, First) && Client->SubmitDeployment(Placement, ReviewedPoses(Placement)) &&
            Commit(Setup, AOrder, false) && Handoff(BOrder) && State.AttachedOrder)) { return false; }
        const auto FirstOrder = State.AttachedOrder;
        const FString FirstOrderRequest = State.RequestId;
        if (!TestTrue(TEXT("B receives the first form offer"),
            Client->SubmitAttachedOrder(FirstOrder, First) && Commit(BOrder, BForm, true) && State.AttachedForms))
        { return false; }
        const auto FirstForms = State.AttachedForms;
        const auto FirstFormRequest = State.RequestId;
        if (!TestTrue(TEXT("B sees A's first Movement choice"),
            Client->SubmitAttachedForm(FirstForms, FormIndex) && Commit(BForm, BMove, true)))
        { return false; }
        const auto FirstBMovement = Client->AttachedViews.FindRef(TEXT("player-b"));
        if (!TestTrue(TEXT("A receives the attached group"),
            FirstBMovement && FirstBMovement->Stage == EStage::Movement && Handoff(AMove) && State.AttachedUnit)) { return false; }
        const auto FirstUnit = State.AttachedUnit;
        if (!TestTrue(TEXT("A selects the attached group"),
            Client->SubmitAttachedUnit(FirstUnit) && Commit(AMove, AAction, true))) { return false; }
        const auto AHold = State.AttachedHold;
        if (!TestTrue(TEXT("A's first hold cannot use B's command path"),
            AHold && !Client->SubmitAttachedDefenderHold(AHold) && Client->SubmitAttachedHold(AHold) &&
            Commit(AAction, AReaction, true) && Handoff(BReaction))) { return false; }
        const auto BDecline = State.AttachedDecline;
        if (!TestTrue(TEXT("B declines Fire Overwatch and sees A's window without controls"),
            !Client->SubmitAttachedDefenderDecline(BDecline) &&
            Client->SubmitAttachedDecline(BDecline) && Commit(BReaction, BWindow, false) && Posts == 6 &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingWindow && ClearedControls(State)))
        { return false; }
        const auto Board = State.Models;
        if (bRecover)
        {
            // Change both contexts before A's first Shooting view. Keep A's request and cursor.
            const auto Prior = Client->AttachedViews.FindRef(TEXT("player-a"));
            const auto Waiting = Client->AttachedViews.FindRef(TEXT("player-b"));
            FDelivery Shared = AWindow;
            if (!TestTrue(TEXT("Bind A's projection and metadata to B's timing window"),
                Prior && Prior->Stage == EStage::Overwatch && Waiting && !Waiting->ShootingWindowId.IsEmpty() &&
                Shared.View.ReplaceInline(*(TEXT("view-window-") + FString::ChrN(64, 'c')),
                    *Waiting->ShootingWindowId, ESearchCase::CaseSensitive) == 2 &&
                BindProjectionHash(Shared.Meta, Shared.View) && Client->BeginPlayerHandoff())) { return false; }
            Client->HandleExistingReply(200, Shared.Meta, TEXT("session-test"));
            if (!TestTrue(TEXT("Reject a shared timing window before showing either choice"),
                Client->PendingAttached && Client->PendingAttached->RequestId != Waiting->RequestId &&
                Client->PendingAttached->Cursor != Waiting->Cursor && Reply(Shared.View) &&
                State.bHandoffPending && State.ViewerPlayerId.IsEmpty() && Hidden() &&
                State.Error == TEXT("The attached projection reuses another player's private alias.") &&
                !Client->PendingAttached && Client->AttachedViews.FindRef(TEXT("player-a")) == Prior &&
                !Client->PendingCommand && Posts == 6)) { return false; }
            FDelivery SharedRecord = AWindow;
            if (!TestTrue(TEXT("Bind A's projection and metadata to B's catalog record"),
                !Waiting->ShootingRecordId.IsEmpty() &&
                SharedRecord.View.ReplaceInline(*(TEXT("view-record-") + FString::ChrN(64, 'f')),
                    *Waiting->ShootingRecordId, ESearchCase::CaseSensitive) == 1 &&
                BindProjectionHash(SharedRecord.Meta, SharedRecord.View))) { return false; }
            Client->HandleExistingReply(200, SharedRecord.Meta, TEXT("session-test"));
            if (!TestTrue(TEXT("Reject a shared catalog record before showing either choice"),
                Reply(SharedRecord.View) && State.bHandoffPending && State.ViewerPlayerId.IsEmpty() && Hidden() &&
                State.Error == TEXT("The attached projection reuses another player's private alias.") &&
                !Client->PendingAttached && Client->AttachedViews.FindRef(TEXT("player-a")) == Prior &&
                !Client->PendingCommand && Posts == 6)) { return false; }
            Client->HandleExistingReply(200, AWindow.Meta, TEXT("session-test"));
            if (!TestTrue(TEXT("Ready can retry with A's own window"),
                Reply(AWindow.View) && State.Error.IsEmpty() && !State.bHandoffPending)) { return false; }
        }
        else if (!TestTrue(TEXT("Hand off to A's own window"), Handoff(AWindow))) { return false; }
        if (!TestTrue(TEXT("A alone gets the two issued options"), DraughtOnly(State, Placement.UnitId)))
        { return false; }
        const auto Original = State.AttachedDraught;
        if (!TestTrue(TEXT("Even a same-revision refresh retires the original offer"),
            Refresh(AWindow) && DraughtOnly(State, Placement.UnitId) && State.AttachedDraught != Original &&
            !Client->SubmitAttachedDraught(Original, Choice))) { return false; }
        const auto Refreshed = State.AttachedDraught;
        if (!TestTrue(TEXT("B cannot answer A's window"), Handoff(BWindow) && ClearedControls(State) &&
            !Client->SubmitAttachedDraught(Refreshed, Choice)) ||
            !TestTrue(TEXT("A needs the new delivery after handback"), Handoff(AWindow) && DraughtOnly(State, Placement.UnitId) &&
                State.AttachedDraught != Refreshed && !Client->SubmitAttachedDraught(Refreshed, Choice))) { return false; }

        const auto Current = State.AttachedDraught;
        const auto Source = Client->AttachedViews.FindRef(TEXT("player-a"));
        const auto Other = Client->AttachedViews.FindRef(TEXT("player-b"));
        if (!TestTrue(TEXT("A must use A's own delivery after B's decline"), Source && Other && Source->DraughtOffer == Current &&
            !Other->DraughtOffer && Source->Stage == EStage::ShootingWindow && Source->RequestId == State.RequestId &&
            Source->Revision == 131 && Client->AttachedReceipt && Client->AttachedReceipt->Viewer == TEXT("player-b") &&
            Source->RequestId != Other->RequestId && Source->Cursor != Other->Cursor &&
            Source->ShootingWindowId != Other->ShootingWindowId && Source->ShootingRecordId != Other->ShootingRecordId))
        { return false; }
        auto Conflicting = MakeShared<FCheckpoint>(*Other);
        Conflicting->ShootingWindowId = Current->WindowId;
        Client->AttachedViews.Add(TEXT("player-b"), Conflicting);
        if (!TestTrue(TEXT("Recheck the timing window before submitting"),
            !Client->SubmitAttachedDraught(Current, Choice) && !Client->PendingCommand && Posts == 6)) { return false; }
        Conflicting->ShootingWindowId = Other->ShootingWindowId;
        Conflicting->ShootingRecordId = Source->ShootingRecordId;
        if (!TestTrue(TEXT("Recheck the catalog record before submitting"),
            !Client->SubmitAttachedDraught(Current, Choice) && !Client->PendingCommand && Posts == 6)) { return false; }
        Client->AttachedViews.Add(TEXT("player-b"), Other);
        Client->SubmitOption(Current->PassId);
        Client->SubmitOption(Current->UseId);
        TestFalse(TEXT("No missing choice"), Client->SubmitAttachedDraught(Current, EDraught::None));
        TestFalse(TEXT("No missing offer"), Client->SubmitAttachedDraught(nullptr, Choice));
        auto Substitute = MakeShared<FLiveCoreAttachedDraught>(*Current);
        TestFalse(TEXT("No copied offer"), Client->SubmitAttachedDraught(Substitute, Choice));
        Client->State.AttachedDraught = Substitute;
        Substitute->WindowId = TEXT("view-window-") + FString::ChrN(64, 'd');
        TestFalse(TEXT("No other player's window"), Client->SubmitAttachedDraught(Substitute, Choice));
        Substitute->WindowId = Current->WindowId;
        Substitute->UnitId = Placement.Members.Last().PhysicalUnitId;
        TestFalse(TEXT("No component alone"), Client->SubmitAttachedDraught(Substitute, Choice));
        Client->State.AttachedDraught = Current;
        Client->State.RequestId = Other->RequestId;
        TestFalse(TEXT("No request from B's receipt"), Client->SubmitAttachedDraught(Current, Choice));
        Client->State.RequestId = Source->RequestId;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("No expired delivery"), Client->SubmitAttachedDraught(Current, Choice));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("Both revisions must match A's delivery"), Client->SubmitAttachedDraught(Current, Choice));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        if (!TestTrue(TEXT("One answer retires both options"), Posts == 6 && Client->SubmitAttachedDraught(Current, Choice) &&
            Posts == 7 && Client->PendingCommand && State.bBusy && Hidden() && !Client->SubmitAttachedDraught(Current, Choice) &&
            !Client->SubmitAttachedDraught(Current, Alternative) && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff()))
        { return false; }
        const auto SentSubmission = [&](const FCheckpoint& Issued, const TCHAR* Operation) -> TSharedPtr<FJsonObject>
        {
            const auto& Pending = Client->PendingCommand.GetValue();
            TSharedPtr<FJsonObject> Root;
            Wire::FReadError Error;
            if (Pending.Id.IsEmpty() || !Pending.ViewerPlayerId.Equals(Issued.Viewer, ESearchCase::CaseSensitive) ||
                !Pending.Operation.Equals(Operation, ESearchCase::CaseSensitive) ||
                Pending.ExpectedRevision != Issued.Revision || !Wire::ParseObject(Pending.Body, Root, Error) || Root->Values.Num() != 7 ||
                !Root->GetStringField(TEXT("command_id")).Equals(Pending.Id, ESearchCase::CaseSensitive) ||
                !Root->GetStringField(TEXT("result_id")).Equals(Pending.Id + TEXT("-result"), ESearchCase::CaseSensitive) ||
                !Root->GetStringField(TEXT("session_id")).Equals(Issued.SessionId, ESearchCase::CaseSensitive) ||
                !Root->GetStringField(TEXT("request_id")).Equals(Issued.RequestId, ESearchCase::CaseSensitive) ||
                Root->GetIntegerField(TEXT("expected_session_revision")) != Issued.Revision) { return nullptr; }
            return Root->GetObjectField(TEXT("submission"));
        };
        const auto SentOption = [&](const FCheckpoint& Issued, const FString& OptionId)
        {
            const auto Submission = SentSubmission(Issued, TEXT("submit_finite_decision"));
            return Submission && Submission->Values.Num() == 2 &&
                Submission->GetStringField(TEXT("submission_kind")).Equals(TEXT("finite_option"), ESearchCase::CaseSensitive) &&
                Submission->GetStringField(TEXT("option_id")).Equals(OptionId, ESearchCase::CaseSensitive);
        };
        const FString Sent = Client->PendingCommand->Body, Id = Client->PendingCommand->Id;
        if (!TestTrue(TEXT("Only A's issued option without a target, effect or payment payload"),
            Client->PendingCommand->DraughtChoice == Choice && SentOption(*Source, bUse ? Current->UseId : Current->PassId)))
        { return false; }

        if (!TestTrue(TEXT("Build both post-command projections"),
            Inputs.LoadShooting(AUnit, false, EStage::ShootingUnit, Choice) &&
            Inputs.LoadShooting(BUnit, true, EStage::ShootingUnit, Choice))) { return false; }
        const FString Success = Receipt(Id, AWindow.Meta, AUnit.Meta, true);
        int32 ExpectedPosts = 7;
        if (bRecover)
        {
            const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
            {
                if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || !Hidden() ||
                    State.bLastCommandHasOutcome || Posts != ExpectedPosts || Client->CanBeginPlayerHandoff() ||
                    Client->CanRefresh() || Client->SubmitAttachedDraught(Current, Alternative)) { return false; }
                Client->ReconcileUnknown();
                ++ExpectedPosts;
                return Posts == ExpectedPosts && Client->PendingCommand && Client->PendingCommand->DraughtChoice == Choice &&
                    Client->PendingCommand->ViewerPlayerId == TEXT("player-a") && Client->PendingCommand->Id == Id &&
                    Client->PendingCommand->Body.Equals(Sent, ESearchCase::CaseSensitive);
            };
            FString Retired = AUnit.Meta;
            FString WrongActor = AUnit.Meta;
            if (!TestTrue(TEXT("Use the old request in an otherwise advancing receipt"),
                Retired.ReplaceInline(*ShooterRequest(false),
                    *Source->RequestId, ESearchCase::CaseSensitive) == 1) ||
                !TestTrue(TEXT("Change only the next actor"), WrongActor.ReplaceInline(TEXT(R"("actor_id":"player-a")"),
                    TEXT(R"("actor_id":"player-b")"), ESearchCase::CaseSensitive) == 1) ||
                !TestTrue(TEXT("A timeout retains the exact command"), Reconcile({}, 0)) ||
                !TestTrue(TEXT("Reject B's starting cursor"), Reconcile(Receipt(Id, BWindow.Meta, AUnit.Meta, true))) ||
                !TestTrue(TEXT("Reject B's receipt"), Reconcile(Receipt(Id, AWindow.Meta, BUnit.Meta, true))) ||
                !TestTrue(TEXT("Reject an unexpected Shooting actor"), Reconcile(Receipt(Id, AWindow.Meta, WrongActor, true))) ||
                !TestTrue(TEXT("Reject a parameterized receipt"), Reconcile(Receipt(Id, AWindow.Meta, AUnit.Meta, false))) ||
                !TestTrue(TEXT("Reject a retired request"), Reconcile(Receipt(Id, AWindow.Meta, Retired, true))) ||
                !TestTrue(TEXT("Reject an unrelated command"), Reconcile(Receipt(Id + TEXT("-other"), AWindow.Meta, AUnit.Meta, true))))
            { return false; }
        }
        if (!Reply(Success) || !TestTrue(TEXT("Count one acceptance before fetching Shooting"),
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == 1 && State.bBusy && Hidden() && !Client->PendingCommand &&
            !Client->SubmitAttachedDraught(Current, Choice))) { return false; }
        if (bRecover)
        {
            if (!Reply(AWindow.View) || !TestTrue(TEXT("A stale read cannot reopen the accepted choice"),
                !State.Error.IsEmpty() && Hidden() && Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
                !Client->SubmitAttachedDraught(Current, Alternative) && Refresh(AUnit))) { return false; }
        }
        else if (!Reply(AUnit.View)) { return false; }

        // Compare historical evidence with this viewer's original window across both later decisions.
        const auto ShootingView = [&](bool bViewerB, EStage Stage)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            const auto Before = bViewerB ? Other : Source;
            const auto After = Client->AttachedViews.FindRef(Before->Viewer);
            const bool bType = Stage == EStage::ShootingType;
            const bool bActorOffer = !bViewerB && (!bType || !bUse);
            if (!Prompt) { return false; }
            const FString Detail(Prompt->Detail);
            if (bType && (!Detail.Contains(TEXT("Normal Shooting")) ||
                (bUse && (!Detail.Contains(TEXT("1 CP")) || !Detail.Contains(TEXT("HTTP 409")))) ||
                (!bUse && bViewerB && !Detail.Contains(TEXT("Waiting for Player A"))))) { return false; }
            return State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile &&
                (bActorOffer ? (bType ? NormalOnly(State, Placement.UnitId) : ShooterOnly(State, Placement.UnitId)) :
                    ClearedControls(State)) && NoAttacks(State) &&
                State.DecisionPresentation == (bType ? ELiveCoreDecisionPresentation::AttachedShootingType :
                    ELiveCoreDecisionPresentation::AttachedShootingUnit) &&
                State.ViewerPlayerId == Before->Viewer && SameBoard(State, Board, bUse ? 0 : 1) &&
                State.ProjectionRevision == (bType ? (bViewerB ? 125 : 143) : (bViewerB ? 121 : 138)) &&
                State.Phase == TEXT("battle / shooting") &&
                (FString(Prompt->Title).Contains(TEXT("Shooting")) || Detail.Contains(TEXT("Shooting"))) &&
                After && !After->DraughtOffer && After->Stage == Stage && After->DraughtChoice == Choice &&
                After->ShooterOffer == State.AttachedShooter && After->NormalOffer == State.AttachedNormal &&
                (bType ? After->ShooterRequest : After->RequestId) == ShooterRequest(bViewerB) &&
                After->ShooterResult == (bType ? ShooterResult(bViewerB) : FString()) &&
                After->DraughtResultId == (bUse ? PaidResult(bViewerB) : FString()) &&
                After->DraughtRequest == Before->RequestId && After->ShootingWindowId == Before->ShootingWindowId &&
                After->ShootingRecordId == Before->ShootingRecordId && !After->ShootingRecordId.IsEmpty() &&
                After->ReactionWindowId == Before->ReactionWindowId && After->ReactionRecordId == Before->ReactionRecordId &&
                After->SelectionResult == Before->SelectionResult && After->WindowId == Before->WindowId && After->DistinctAliases() &&
                After->ShootingWindowId == TEXT("view-window-") + FString::ChrN(64, bViewerB ? 'd' : 'c') &&
                !After->DraughtEffectDigest.IsEmpty() && After->DraughtEffectDigest == Before->DraughtEffectDigest;
        };
        const auto FirstShooter = State.AttachedShooter;
        if (!TestTrue(TEXT("Refresh replaces A's offer at the same revision"), ShootingView(false, EStage::ShootingUnit) &&
            Refresh(AUnit) && ShootingView(false, EStage::ShootingUnit) && State.AttachedShooter != FirstShooter &&
            !Client->SubmitAttachedShooter(FirstShooter))) { return false; }
        if (bUse && bRecover)
        {
            const auto Paid = Client->AttachedViews.FindRef(TEXT("player-a"));
            auto Reused = *Paid;
            Reused.DraughtResultId = Paid->SelectionResult;
            if (!TestTrue(TEXT("The paid use cannot reuse the deployment result"),
                !Paid->SelectionResult.IsEmpty() && !Reused.DistinctAliases())) { return false; }
        }
        // On the direct route B misses the selection, seeing the source aliases first on the type request.
        if (!bSkipShooter)
        {
            const auto BeforeHandoff = State.AttachedShooter;
            TArray<FDelivery> InvalidUnits;
            if (bUse && !TestTrue(TEXT("Substitute A's paid result on B's first shooter view"),
                Inputs.ReplaceResult(InvalidUnits.Add_GetRef(BUnit), PaidResult(true), PaidResult(false), 1))) { return false; }
            if (!TestTrue(TEXT("B can inspect the shooter without accepting A's offer"),
                Handoff(BUnit, InvalidUnits, /*bExpectAliasError=*/true) && ShootingView(true, EStage::ShootingUnit) &&
                Refresh(BUnit) && ShootingView(true, EStage::ShootingUnit) &&
                !Client->SubmitAttachedDraught(Current, Choice) && !Client->SubmitAttachedShooter(BeforeHandoff)) ||
                !TestTrue(TEXT("Handback issues a new shooter offer"), Handoff(AUnit) && ShootingView(false, EStage::ShootingUnit) &&
                    State.AttachedShooter != BeforeHandoff && !Client->SubmitAttachedShooter(BeforeHandoff))) { return false; }
        }
        Client->SubmitOption(Placement.UnitId);
        Client->SubmitOption(TEXT("complete_shooting_phase"));
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("No generic selection, End Shooting or repeated answer"), !Client->SubmitAttachedDraught(Current, Choice) &&
            !Client->SubmitAttachedDraught(Current, Alternative) && !Client->PendingCommand && Posts == ExpectedPosts))
        { return false; }

        const auto Shooter = State.AttachedShooter;
        const auto Issued = Client->AttachedViews.FindRef(TEXT("player-a"));
        if (!TestTrue(TEXT("A has the issued 11-model group"), Issued && Issued->ShooterOffer == Shooter &&
            Placement.Members.Num() == 11 && Issued->Revision == 138 && Issued->RequestId == State.RequestId)) { return false; }
        TestFalse(TEXT("No missing shooter"), Client->SubmitAttachedShooter(nullptr));
        auto Copy = MakeShared<FLiveCoreAttachedShooter>(*Shooter);
        TestFalse(TEXT("A copy cannot authorize selection"), Client->SubmitAttachedShooter(Copy));
        // Match the public and private pointers so pointer identity alone cannot reject a changed unit.
        auto Tampered = MakeShared<FCheckpoint>(*Issued);
        Tampered->ShooterOffer = Copy;
        Client->AttachedViews.Add(TEXT("player-a"), Tampered);
        Client->State.AttachedShooter = Copy;
        Copy->UnitId = Placement.Members.Last().PhysicalUnitId;
        TestFalse(TEXT("No individual component"), Client->SubmitAttachedShooter(Copy));
        Copy->UnitId = TEXT("complete_shooting_phase");
        TestFalse(TEXT("No substitution of the skip option"), Client->SubmitAttachedShooter(Copy));
        Client->State.AttachedShooter = Shooter;
        Tampered->ShooterOffer = Shooter;
        Tampered->ShootingWindowId = TEXT("view-window-") + FString::ChrN(64, '2');
        TestFalse(TEXT("The previous window must match A's receipt"), Client->SubmitAttachedShooter(Shooter));
        Tampered->ShootingWindowId = Issued->ShootingWindowId;
        Tampered->ShootingRecordId = TEXT("view-record-") + FString::ChrN(64, '2');
        TestFalse(TEXT("The previous record must match A's receipt"), Client->SubmitAttachedShooter(Shooter));
        Tampered->ShootingRecordId = Issued->ShootingRecordId;
        if (bUse)
        {
            Tampered->DraughtResultId = Issued->SelectionResult;
            TestFalse(TEXT("The paid result cannot be the deployment result"), Client->SubmitAttachedShooter(Shooter));
        }
        Client->AttachedViews.Add(TEXT("player-a"), Issued);
        Client->State.RequestId = ShooterRequest(true);
        TestFalse(TEXT("Cannot select through B's request"), Client->SubmitAttachedShooter(Shooter));
        Client->State.RequestId = Issued->RequestId;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("Cannot select through an expired delivery"), Client->SubmitAttachedShooter(Shooter));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("A's issued revision is required"), Client->SubmitAttachedShooter(Shooter));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        FDelivery AType, BType, InvalidType;
        const int32 AcceptedBefore = State.AcceptedActionCount;
        // With a prior selection even a fresh alias is wrong. Without one, reject a retired alias or A's request.
        const auto BadSource = !bSkipShooter ? TEXT("view-request-") + FString::ChrN(63, '8') + TEXT("9") :
            bUse ? Other->DraughtRequest : ShooterRequest(false);
        if (!TestTrue(TEXT("The two players receive independent type requests"),
            Inputs.LoadShooting(AType, false, EStage::ShootingType, Choice) &&
            Inputs.LoadShooting(BType, true, EStage::ShootingType, Choice) &&
            Inputs.LoadShooting(InvalidType, true, EStage::ShootingType, Choice, BadSource)) ||
            !TestTrue(TEXT("One selection disables every control"), Posts == ExpectedPosts && Client->SubmitAttachedShooter(Shooter) &&
                Posts == ExpectedPosts + 1 && Client->PendingCommand && State.bBusy && Hidden() &&
                !Client->SubmitAttachedShooter(Shooter) && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff()) ||
            !TestTrue(TEXT("The selection sends only the attached option through A's current finite request"),
                SentOption(*Issued, Placement.UnitId) && Client->PendingCommand->Id != Id)) { return false; }
        ++ExpectedPosts;
        const FString SelectionId = Client->PendingCommand->Id, SelectionBody = Client->PendingCommand->Body;
        if (bRecover)
        {
            const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
            {
                if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || !Hidden() || State.bLastCommandHasOutcome ||
                    Posts != ExpectedPosts || Client->CanBeginPlayerHandoff() || Client->CanRefresh() ||
                    Client->SubmitAttachedShooter(Shooter) || State.AcceptedActionCount != AcceptedBefore) { return false; }
                Client->ReconcileUnknown();
                ++ExpectedPosts;
                return Posts == ExpectedPosts && Client->PendingCommand && Client->PendingCommand->ViewerPlayerId == TEXT("player-a") &&
                    Client->PendingCommand->Id == SelectionId && Client->PendingCommand->Body.Equals(SelectionBody, ESearchCase::CaseSensitive);
            };
            FString Retired = AType.Meta;
            if (!TestTrue(TEXT("Substitute the retired Draught request in an advancing type receipt"),
                Retired.ReplaceInline(*TypeRequest(false), *Source->RequestId, ESearchCase::CaseSensitive) == 1) ||
                !TestTrue(TEXT("Timeout retains A's original selection"), Reconcile({}, 0)) ||
                !TestTrue(TEXT("Reject B's starting cursor for A"), Reconcile(Receipt(SelectionId, BUnit.Meta, AType.Meta, true))) ||
                !TestTrue(TEXT("Reject B's type receipt"), Reconcile(Receipt(SelectionId, AUnit.Meta, BType.Meta, true))) ||
                !TestTrue(TEXT("Reject a parameterized selection"), Reconcile(Receipt(SelectionId, AUnit.Meta, AType.Meta, false))) ||
                !TestTrue(TEXT("Reject the retired window"), Reconcile(Receipt(SelectionId, AUnit.Meta, Retired, true))) ||
                !TestTrue(TEXT("Reject the earlier Draught command ID"), Reconcile(Receipt(Id, AUnit.Meta, AType.Meta, true))))
            { return false; }
        }
        if (!TestTrue(TEXT("One committed selection before the type refresh"), Reply(Receipt(SelectionId, AUnit.Meta, AType.Meta, true)) &&
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == AcceptedBefore + 1 && State.bBusy && Hidden() && !Client->PendingCommand &&
            Client->PendingAttached && Client->PendingAttached->DraughtResultId == Issued->DraughtResultId &&
            !Client->SubmitAttachedShooter(Shooter))) { return false; }
        if (bRecover)
        {
            if (!TestTrue(TEXT("The old request never reopens after commitment"),
                Reply(AUnit.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                !Client->SubmitAttachedShooter(Shooter) && Client->CanRefresh() && Refresh(AType))) { return false; }
        }
        else if (!Reply(AType.View)) { return false; }
        TArray<FDelivery> InvalidTypes;
        InvalidTypes.Add(MoveTemp(InvalidType));
        const FString DeploymentResult = TEXT("view-result-") + FString::ChrN(64, '5');
        if (!TestTrue(TEXT("A retains the source result from the opening placement"),
            Issued->SelectionResult == DeploymentResult) ||
            !TestTrue(TEXT("Reject A's deployment result as B's selection"),
                Inputs.ReplaceResult(InvalidTypes.Add_GetRef(BType), ShooterResult(true), DeploymentResult, 2)) ||
            (bUse && !TestTrue(TEXT("Reject A's deployment result as B's paid result"),
                Inputs.ReplaceResult(InvalidTypes.Add_GetRef(BType), PaidResult(true), DeploymentResult, 1)))) { return false; }
        if (!TestTrue(TEXT("Bind B's view to both copies of A's selection result"),
            Inputs.ReplaceResult(InvalidTypes.Add_GetRef(BType), ShooterResult(true), ShooterResult(false), 2))) { return false; }
        if (bUse)
        {
            // B must retain a result seen at the shooter step, or learn B's own result here.
            if (!TestTrue(!bSkipShooter ? TEXT("Replace B's known paid result with an unseen result") :
                    TEXT("Give B A's paid result on the first type delivery"),
                    Inputs.ReplaceResult(InvalidTypes.Add_GetRef(BType), PaidResult(true),
                        bSkipShooter ? PaidResult(false) : UnseenResult(), 1)) ||
                !TestTrue(TEXT("Substitute A's paid result for B's selection"),
                    Inputs.ReplaceResult(InvalidTypes.Add_GetRef(BType), ShooterResult(true), PaidResult(false), 2)) ||
                !TestTrue(TEXT("Substitute A's selection result for B's paid use"),
                    Inputs.ReplaceResult(InvalidTypes.Add_GetRef(BType), PaidResult(true), ShooterResult(false), 1)) ||
                (!bSkipShooter && !TestTrue(TEXT("Reassign B's observed paid result to B's shooting selection"),
                    Inputs.ReplaceResult(InvalidTypes.Add_GetRef(BType), PaidResult(true), UnseenResult(), 1) &&
                    Inputs.ReplaceResult(InvalidTypes.Last(), ShooterResult(true), PaidResult(true), 2))) ||
                !TestTrue(TEXT("Repeat B's paid result as B's selection"),
                    Inputs.ReplaceResult(InvalidTypes.Add_GetRef(BType), ShooterResult(true), PaidResult(true), 2)))
                { return false; }
        }
        const auto FirstNormal = State.AttachedNormal;
        if (!TestTrue(TEXT("A's type is read-only after a spend and requires a fresh offer after a decline"),
            ShootingView(false, EStage::ShootingType) && Refresh(AType) && ShootingView(false, EStage::ShootingType) &&
            (bUse || State.AttachedNormal != FirstNormal) && !Client->SubmitAttachedNormal(FirstNormal)))
        { return false; }
        if (bShowTypeToB)
        {
            const auto BeforeHandoff = State.AttachedNormal;
            if (!TestTrue(TEXT("Reject substituted requests and results, then show B's history without controls"),
                Handoff(BType, InvalidTypes) && ShootingView(true, EStage::ShootingType) &&
                Refresh(BType) && ShootingView(true, EStage::ShootingType) &&
                !Client->SubmitAttachedShooter(Shooter) && !Client->SubmitAttachedNormal(BeforeHandoff)) ||
                !TestTrue(TEXT("Handback retires A's old Normal Shooting offer"),
                    Handoff(AType) && ShootingView(false, EStage::ShootingType) &&
                    (bUse || State.AttachedNormal != BeforeHandoff) && !Client->SubmitAttachedNormal(BeforeHandoff)))
            { return false; }
        }
        Client->SubmitOption(TEXT("normal"));
        Client->SubmitOption(TEXT("complete_shooting_phase"));
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("No generic type, skip or duplicate shooter command"), !Client->SubmitAttachedShooter(Shooter) &&
            !Client->SubmitAttachedDraught(Current, Choice) && !Client->SubmitAttachedNormal(nullptr) &&
            !Client->PendingCommand && Posts == ExpectedPosts)) { return false; }
        if (bUse)
        {
            const auto Forged = MakeShared<FLiveCoreAttachedNormal>(FLiveCoreAttachedNormal{
                Placement.UnitId, TEXT("normal"), State.ProjectionVersion});
            const auto Paid = Client->AttachedViews.FindRef(TEXT("player-a"));
            if (!TestTrue(TEXT("The paid route stops before the HTTP 409"), Paid && !Paid->NormalOffer &&
                ClearedControls(State) && !Client->SubmitAttachedNormal(Forged))) { return false; }
            // Even a matching pair of forged pointers cannot override a paid receipt.
            auto Altered = MakeShared<FCheckpoint>(*Paid);
            Altered->NormalOffer = Forged;
            Client->AttachedViews.Add(TEXT("player-a"), Altered);
            Client->State.AttachedNormal = Forged;
            Client->State.RequestId = Paid->RequestId;
            Client->State.RequestType = TEXT("select_shooting_type");
            TestTrue(TEXT("A spent point prevents dispatch"), !Client->SubmitAttachedNormal(Forged) &&
                !Client->PendingCommand && Posts == ExpectedPosts);
            Client->Shutdown();
            return true;
        }

        const auto Normal = State.AttachedNormal;
        const auto Type = Client->AttachedViews.FindRef(TEXT("player-a"));
        const auto Waiting = Client->AttachedViews.FindRef(TEXT("player-b"));
        if (!TestTrue(TEXT("The type is bound to A's confirmed selection and sole Normal option"),
            Type && Waiting && Normal && Type->NormalOffer == Normal && Type->Stage == EStage::ShootingType &&
            Type->ShooterRequest == Issued->RequestId && Type->ShooterResult == ShooterResult(false) &&
            Type->DraughtChoice == EDraught::Pass && Type->DraughtResultId.IsEmpty() && !Waiting->NormalOffer))
        { return false; }
        const auto NormalCopy = MakeShared<FLiveCoreAttachedNormal>(*Normal);
        TestFalse(TEXT("A copy is not the current offer"), Client->SubmitAttachedNormal(NormalCopy));
        auto Changed = MakeShared<FCheckpoint>(*Type);
        Changed->NormalOffer = NormalCopy;
        Client->AttachedViews.Add(TEXT("player-a"), Changed);
        Client->State.AttachedNormal = NormalCopy;
        NormalCopy->UnitId = Placement.Members.Last().PhysicalUnitId;
        TestFalse(TEXT("The Leader cannot shoot alone"), Client->SubmitAttachedNormal(NormalCopy));
        NormalCopy->UnitId = Normal->UnitId;
        NormalCopy->OptionId = TEXT("complete_shooting_phase");
        TestFalse(TEXT("Cannot substitute End Shooting"), Client->SubmitAttachedNormal(NormalCopy));
        Changed->NormalOffer = Normal;
        Client->State.AttachedNormal = Normal;
        Changed->ShootingRecordId = TEXT("view-record-") + FString::ChrN(64, '2');
        TestFalse(TEXT("Normal requires the confirmed Shooting record"), Client->SubmitAttachedNormal(Normal));
        Changed->ShootingRecordId = Type->ShootingRecordId;
        Changed->ShootingWindowId = TEXT("view-window-") + FString::ChrN(64, '2');
        TestFalse(TEXT("Normal requires the confirmed Shooting window"), Client->SubmitAttachedNormal(Normal));
        Changed->ShootingWindowId = Type->ShootingWindowId;
        Changed->ShooterResult = Type->SelectionResult;
        TestFalse(TEXT("Normal cannot reuse the deployment result"), Client->SubmitAttachedNormal(Normal));
        Changed->ShooterResult.Reset();
        TestFalse(TEXT("A's selection result is required at dispatch"), Client->SubmitAttachedNormal(Normal));
        Changed->ShooterResult = Type->ShooterResult;
        Changed->ShooterRequest = ShooterRequest(true);
        Changed->PriorRequests.Add(Changed->ShooterRequest);
        TestFalse(TEXT("B's shooter cannot authorize A's command"), Client->SubmitAttachedNormal(Normal));
        Client->AttachedViews.Add(TEXT("player-a"), Type);
        if (bShowTypeToB)
        {
            auto Peer = MakeShared<FCheckpoint>(*Waiting);
            Peer->ShooterResult = Type->ShooterResult;
            Client->AttachedViews.Add(TEXT("player-b"), Peer);
            TestFalse(TEXT("Recheck both viewers' source aliases at dispatch"), Client->SubmitAttachedNormal(Normal));
            Client->AttachedViews.Add(TEXT("player-b"), Waiting);
        }
        Client->State.RequestId = TypeRequest(true);
        TestFalse(TEXT("Cannot submit B's type request"), Client->SubmitAttachedNormal(Normal));
        Client->State.RequestId = Type->RequestId;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("Normal Shooting requires the current delivery"), Client->SubmitAttachedNormal(Normal));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("Normal Shooting requires A's issued revision"), Client->SubmitAttachedNormal(Normal));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        FDelivery AWarp, BWarp;
        const int32 BeforeNormal = State.AcceptedActionCount;
        if (!TestTrue(TEXT("Build separate Charge windows for the two viewers"),
            Inputs.Load(AWarp, false, EStage::WarpSurge) && Inputs.Load(BWarp, true, EStage::WarpSurge)) ||
            !TestTrue(TEXT("One Normal click retires the controls and blocks duplicates"),
                Posts == ExpectedPosts && Client->SubmitAttachedNormal(Normal) && Posts == ExpectedPosts + 1 &&
                Client->PendingCommand && Hidden() && State.bBusy && !Client->SubmitAttachedNormal(Normal) &&
                !Client->CanBeginPlayerHandoff() && !Client->CanRefresh()) ||
            !TestTrue(TEXT("Send only A's Normal Shooting option with the type's request and revision"),
                SentOption(*Type, TEXT("normal")) && Client->PendingCommand->AttachedNormalId == Normal->OptionId &&
                Client->PendingCommand->Id != SelectionId && Client->PendingCommand->Id != Id)) { return false; }
        ++ExpectedPosts;
        const FString NormalId = Client->PendingCommand->Id, NormalBody = Client->PendingCommand->Body;
        if (bRecover)
        {
            const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
            {
                if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || !Hidden() || State.bLastCommandHasOutcome ||
                    Posts != ExpectedPosts || Client->CanBeginPlayerHandoff() || Client->CanRefresh() ||
                    Client->SubmitAttachedNormal(Normal) || State.AcceptedActionCount != BeforeNormal) { return false; }
                Client->ReconcileUnknown();
                ++ExpectedPosts;
                return Posts == ExpectedPosts && Client->PendingCommand && Client->PendingCommand->Id == NormalId &&
                    Client->PendingCommand->AttachedNormalId == Normal->OptionId &&
                    Client->PendingCommand->Body.Equals(NormalBody, ESearchCase::CaseSensitive) && SentOption(*Type, TEXT("normal"));
            };
            FString Retired = AWarp.Meta;
            FString WrongStage = AWarp.Meta;
            // Receipt builds the session, checkpoint and event range from this
            // document. All three copies agree even with a substituted cursor.
            const FString WarpCursor = FString::ChrN(63, '5') + TEXT("b");
            FString WindowCursor = AWarp.Meta;
            FString RecordCursor = AWarp.Meta;
            const FString RetiredRecord = TEXT("view-record-") + FString::ChrN(64, 'c');
            if (!TestTrue(TEXT("A retired window or record cannot identify the new history checkpoint"),
                Type->TimingAliases.Contains(Type->ShootingWindowId) && Type->TimingAliases.Contains(RetiredRecord) &&
                WindowCursor.ReplaceInline(*WarpCursor, *Type->ShootingWindowId, ESearchCase::CaseSensitive) == 1 &&
                RecordCursor.ReplaceInline(*WarpCursor, *RetiredRecord, ESearchCase::CaseSensitive) == 1))
            { return false; }
            if (!TestTrue(TEXT("Give an advancing receipt A's retired shooter request"),
                Retired.ReplaceInline(*WarpRequest(false), *Type->ShooterRequest, ESearchCase::CaseSensitive) == 1) ||
                !TestTrue(TEXT("Substitute an unexpected decision in the Charge receipt"),
                    WrongStage.ReplaceInline(TEXT("use_stratagem"), TEXT("select_shooting_unit"), ESearchCase::CaseSensitive) == 1) ||
                !TestTrue(TEXT("Timeout retains the exact Normal command"), Reconcile({}, 0)) ||
                !TestTrue(TEXT("Reject A's Draught timing window as a cursor"),
                    Reconcile(Receipt(NormalId, AType.Meta, WindowCursor, true))) ||
                !TestTrue(TEXT("Reject A's Overwatch catalog entry as a cursor"),
                    Reconcile(Receipt(NormalId, AType.Meta, RecordCursor, true))) ||
                !TestTrue(TEXT("Reject B's starting cursor"), Reconcile(Receipt(NormalId, BType.Meta, AWarp.Meta, true))) ||
                !TestTrue(TEXT("Reject B's Charge receipt"), Reconcile(Receipt(NormalId, AType.Meta, BWarp.Meta, true))) ||
                !TestTrue(TEXT("Reject a parameterized type command"), Reconcile(Receipt(NormalId, AType.Meta, AWarp.Meta, false))) ||
                !TestTrue(TEXT("Reject the retired shooter"), Reconcile(Receipt(NormalId, AType.Meta, Retired, true))) ||
                !TestTrue(TEXT("Reject a repeated shooter decision"), Reconcile(Receipt(NormalId, AType.Meta, WrongStage, true))) ||
                !TestTrue(TEXT("Reject the selection command ID"), Reconcile(Receipt(SelectionId, AType.Meta, AWarp.Meta, true))))
            { return false; }
        }
        if (!TestTrue(TEXT("One committed Normal command advances to the Charge read"),
            Reply(Receipt(NormalId, AType.Meta, AWarp.Meta, true)) && State.bLastCommandHasOutcome &&
            State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == BeforeNormal + 1 &&
            State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
            Client->PendingAttached->Stage == EStage::WarpSurge && Client->PendingAttached->ShooterResult == Type->ShooterResult &&
            !Client->SubmitAttachedNormal(Normal))) { return false; }
        if (bRecover)
        {
            if (!TestTrue(TEXT("An old projection never reopens the accepted type"),
                Reply(AType.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                !Client->SubmitAttachedNormal(Normal) && Client->CanRefresh() && Refresh(AWarp))) { return false; }
        }
        else if (!Reply(AWarp.View)) { return false; }

        const FString BRecord = TEXT("view-record-") + FString::ChrN(63, '9') + TEXT("7");
        const FString ARecord = TEXT("view-record-") + FString::ChrN(63, '9') + TEXT("6");
        const auto WarpView = [&](bool bViewerB)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            const auto Previous = bViewerB ? Waiting : Type;
            const auto After = Client->AttachedViews.FindRef(Previous->Viewer);
            const auto& PriorShooter = Previous->Stage == EStage::ShootingUnit ? Previous->RequestId : Previous->ShooterRequest;
            return State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile && WarpControls(State, bViewerB) && NoAttacks(State) &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedWarpSurge &&
                Prompt && FString(Prompt->Title).Contains(TEXT("Warp Surge")) && State.Phase == TEXT("battle / charge") &&
                FString(Prompt->Detail).Contains(TEXT("Bodyguards")) && FString(Prompt->Detail).Contains(TEXT("Leader")) &&
                State.ViewerPlayerId == Previous->Viewer && State.ProjectionRevision == (bViewerB ? 139 : 158) &&
                SameBoard(State, Board) && After && After->Stage == EStage::WarpSurge &&
                After->WarpOffer == State.AttachedWarp && After->BindingWindow.IsEmpty() &&
                !After->DraughtOffer && !After->ShooterOffer && !After->NormalOffer && After->DraughtChoice == EDraught::Pass &&
                After->RequestId == WarpRequest(bViewerB) && After->WarpWindow == WarpWindow(bViewerB) &&
                After->PriorRequests.Contains(Previous->RequestId) && After->DraughtResultId.IsEmpty() &&
                After->ShooterRequest == PriorShooter && After->ShooterResult == Previous->ShooterResult &&
                After->DraughtRequest == Previous->DraughtRequest && After->ShootingWindowId == Previous->ShootingWindowId &&
                After->ShootingRecordId == Previous->ShootingRecordId && After->WindowId == Previous->WindowId &&
                After->ReactionWindowId == Previous->ReactionWindowId && After->ReactionRecordId == Previous->ReactionRecordId &&
                After->SelectionResult == Previous->SelectionResult && After->DistinctAliases() &&
                After->TimingAliases.Num() == Previous->TimingAliases.Num() + 2 &&
                After->TimingAliases.FindRef(After->WarpWindow) == EStage::WarpSurge &&
                After->TimingAliases.FindRef(bViewerB ? BRecord : ARecord) == EStage::WarpSurge &&
                After->TimingAliases.FindRef(After->ShootingRecordId) == EStage::ShootingWindow &&
                After->DraughtEffectDigest == Previous->DraughtEffectDigest;
        };
        const auto FirstWarp = State.AttachedWarp;
        if (!TestTrue(TEXT("A sees both targets and a fresh free decline after refresh"),
            WarpView(false) && Refresh(AWarp) && WarpView(false) && State.AttachedWarp != FirstWarp &&
            !Client->SubmitAttachedWarp(FirstWarp))) { return false; }
        if (bShowWarpToB)
        {
            const auto BeforeHandoff = State.AttachedWarp;
            TArray<FDelivery> InvalidWindows;
            if (bExerciseAllAliases)
            {
                // Both players saw sequencing, Overwatch and Draught. Even a previously
                // valid scoped record from one of those steps cannot identify Warp Surge.
                for (const TCHAR Digit : { 'a', 'b', '7', '8', 'c', 'd' })
                {
                    if (!TestTrue(TEXT("Reseal a retired window in all Charge contexts"),
                        Inputs.ReplaceResult(InvalidWindows.Add_GetRef(BWarp), WarpWindow(true),
                            TEXT("view-window-") + FString::ChrN(64, Digit), 3)))
                    { return false; }
                }
                for (const TCHAR Digit : { 'c', 'd', 'e', 'f' })
                {
                    if (!TestTrue(TEXT("Reseal a retired record in both Charge targets"),
                        Inputs.ReplaceResult(InvalidWindows.Add_GetRef(BWarp), BRecord,
                            TEXT("view-record-") + FString::ChrN(64, Digit), 2)))
                    { return false; }
                }
                // Both target options must repeat the same record, even when each ID alone would be fresh.
                auto& SplitCatalog = InvalidWindows.Add_GetRef(BWarp);
                const int32 FirstRecord = SplitCatalog.View.Find(*BRecord, ESearchCase::CaseSensitive);
                if (!TestTrue(TEXT("Find the Bodyguards' Warp Surge record"), FirstRecord != INDEX_NONE)) { return false; }
                SplitCatalog.View = SplitCatalog.View.Left(FirstRecord) + TEXT("view-record-") + FString::ChrN(64, '2') +
                    SplitCatalog.View.Mid(FirstRecord + BRecord.Len());
                if (!TestTrue(TEXT("Bind two different records to the same Warp Surge offer"),
                    BindProjectionHash(SplitCatalog.Meta, SplitCatalog.View))) { return false; }
                if (!TestTrue(TEXT("Reject A's window in B's Charge view"),
                    Inputs.ReplaceResult(InvalidWindows.Add_GetRef(BWarp), WarpWindow(true), WarpWindow(false), 3)))
                { return false; }
            }
            if (!TestTrue(TEXT("Handoff rejects shared and retired Charge windows and leaves B waiting"),
                Inputs.ReplaceResult(InvalidWindows.Add_GetRef(BWarp), BRecord, ARecord, 2) &&
                Handoff(BWarp, InvalidWindows) && WarpView(true) && Refresh(BWarp) && WarpView(true) &&
                !Client->SubmitAttachedNormal(Normal) && !Client->SubmitAttachedWarp(BeforeHandoff)) ||
                !TestTrue(TEXT("Handback replaces A's decline"), Handoff(AWarp) && WarpView(false) &&
                    State.AttachedWarp != BeforeHandoff && !Client->SubmitAttachedWarp(BeforeHandoff))) { return false; }
            ChargeRejections += InvalidWindows.Num();
        }
        Client->SubmitOption(TEXT("normal"));
        Client->SubmitOption(TEXT("decline_stratagem_window"));
        Client->SubmitOption(TEXT("use-stratagem:000008437003:target:army-alpha:guard"));
        Client->SubmitOption(TEXT("use-stratagem:000008437003:target:army-alpha:leader"));
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("No generic decline, paid target or stale Shooting control"),
            !Client->SubmitAttachedNormal(Normal) && !Client->SubmitAttachedDraught(Current, Choice) &&
            !Client->SubmitAttachedWarp(nullptr) && !Client->PendingCommand && Posts == ExpectedPosts && WarpView(false)))
        { return false; }

        const auto Warp = State.AttachedWarp;
        const auto Charge = Client->AttachedViews.FindRef(TEXT("player-a"));
        const auto PeerBeforeFight = Client->AttachedViews.FindRef(TEXT("player-b"));
        if (!TestTrue(TEXT("Keep B's last verified checkpoint before the decline"), PeerBeforeFight.IsValid())) { return false; }
        auto SharedWindow = MakeShared<FCheckpoint>(*PeerBeforeFight);
        SharedWindow->TimingAliases.Add(Warp->WindowId, EStage::WarpSurge);
        Client->AttachedViews.Add(TEXT("player-b"), SharedWindow);
        TestFalse(TEXT("A's current window cannot belong to B"), Client->SubmitAttachedWarp(Warp));
        Client->AttachedViews.Add(TEXT("player-b"), PeerBeforeFight);
        auto WarpCopy = MakeShared<FLiveCoreAttachedWarp>(*Warp);
        TestFalse(TEXT("A copied decline is stale"), Client->SubmitAttachedWarp(WarpCopy));
        auto ForgedCharge = MakeShared<FCheckpoint>(*Charge);
        ForgedCharge->WarpOffer = WarpCopy;
        Client->AttachedViews.Add(TEXT("player-a"), ForgedCharge);
        Client->State.AttachedWarp = WarpCopy;
        WarpCopy->WindowId = Charge->ShootingWindowId;
        TestFalse(TEXT("The same decline ID cannot answer a previous window"), Client->SubmitAttachedWarp(WarpCopy));
        WarpCopy->WindowId = Warp->WindowId;
        WarpCopy->PassId = TEXT("use-stratagem:000008437003:target:army-alpha:leader");
        TestFalse(TEXT("The free button cannot pay for the Leader"), Client->SubmitAttachedWarp(WarpCopy));
        WarpCopy->PassId = Warp->PassId;
        ForgedCharge->TimingAliases.Remove(Warp->WindowId);
        TestFalse(TEXT("The Charge window must have been verified"), Client->SubmitAttachedWarp(WarpCopy));
        Client->AttachedViews.Add(TEXT("player-a"), Charge);
        Client->State.AttachedWarp = Warp;
        Client->State.RequestId = Charge->DraughtRequest;
        TestFalse(TEXT("A prior use_stratagem request cannot authorize this answer"), Client->SubmitAttachedWarp(Warp));
        Client->State.RequestId = Charge->RequestId;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("Require A's current Charge delivery"), Client->SubmitAttachedWarp(Warp));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("Require A's issued revision"), Client->SubmitAttachedWarp(Warp));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        FDelivery ABinding, BBinding;
        const int32 BeforeWarp = State.AcceptedActionCount;
        if (!TestTrue(TEXT("Separate Fight documents"), Inputs.Load(ABinding, false, EStage::BindingShadow) &&
            Inputs.Load(BBinding, true, EStage::BindingShadow)) ||
            !TestTrue(TEXT("One decline retires the button and blocks another action"),
                Posts == ExpectedPosts && Client->SubmitAttachedWarp(Warp) && Posts == ExpectedPosts + 1 &&
                State.bBusy && Hidden() && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() &&
                !Client->SubmitAttachedWarp(Warp) && Client->PendingCommand) ||
            !TestTrue(TEXT("Send only A's issued free decline against the current Charge request"),
                SentOption(*Charge, Warp->PassId) && Client->PendingCommand->AttachedWarpId == Warp->PassId &&
                Client->PendingCommand->Id != NormalId && Client->PendingCommand->Id != Id)) { return false; }
        ++ExpectedPosts;
        const FString WarpId = Client->PendingCommand->Id, WarpBody = Client->PendingCommand->Body;
        if (Refuse == ERefusal::WarpSurge)
        {
            if (!Reply(Refusal(*this, WarpId, AWarp), 422)) { return false; }
            Client->ReconcileUnknown();
            const bool bKnown = TestTrue(TEXT("A bound Charge rejection stays visible and cannot be replayed"),
                State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted &&
                State.LastHttpStatus == 422 && State.LastOutcomeCode == TEXT("rule_path_unsupported") &&
                State.Error.Contains(TEXT("422")) && State.Status.Contains(TEXT("Warp Surge")) &&
                !State.bBusy && !State.bUnknown && !State.bCanReconcile && Hidden() &&
                State.SessionRevision == RefusalRevision && State.AcceptedActionCount == BeforeWarp &&
                !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && !Client->SubmitAttachedWarp(Warp) &&
                Posts == ExpectedPosts);
            Client->Shutdown();
            return bKnown;
        }
        if (bRecover)
        {
            const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
            {
                if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || !Hidden() || State.bLastCommandHasOutcome ||
                    Client->CanBeginPlayerHandoff() || Client->CanRefresh() || Client->SubmitAttachedWarp(Warp) ||
                    Posts != ExpectedPosts || State.AcceptedActionCount != BeforeWarp) { return false; }
                Client->ReconcileUnknown();
                ++ExpectedPosts;
                return Posts == ExpectedPosts && Client->PendingCommand && Client->PendingCommand->Id == WarpId &&
                    Client->PendingCommand->AttachedWarpId == Warp->PassId &&
                    Client->PendingCommand->Body.Equals(WarpBody, ESearchCase::CaseSensitive) && SentOption(*Charge, Warp->PassId);
            };
            FString WrongActor = ABinding.Meta, Retired = ABinding.Meta, OldCursor = ABinding.Meta;
            if (!TestTrue(TEXT("Construct another use_stratagem for A and a retired request for B"),
                WrongActor.ReplaceInline(TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), ESearchCase::CaseSensitive) == 1 &&
                Retired.ReplaceInline(*BindingRequest(false), *Charge->DraughtRequest, ESearchCase::CaseSensitive) == 1 &&
                OldCursor.ReplaceInline(*(FString::ChrN(63, '5') + TEXT("d")), *Type->Cursor, ESearchCase::CaseSensitive) == 1) ||
                !TestTrue(TEXT("Timeout retains the original Warp Surge decline"), Reconcile({}, 0)) ||
                !TestTrue(TEXT("The next use_stratagem belongs to B"), Reconcile(Receipt(WarpId, AWarp.Meta, WrongActor, true))) ||
                !TestTrue(TEXT("B's new request cannot repeat Draught"), Reconcile(Receipt(WarpId, AWarp.Meta, Retired, true))) ||
                !TestTrue(TEXT("Fight cannot reuse A's Shooting cursor"), Reconcile(Receipt(WarpId, AWarp.Meta, OldCursor, true))) ||
                !TestTrue(TEXT("A's receipt must begin at A's cursor"), Reconcile(Receipt(WarpId, BWarp.Meta, ABinding.Meta, true))) ||
                !TestTrue(TEXT("A cannot use B's Fight receipt"), Reconcile(Receipt(WarpId, AWarp.Meta, BBinding.Meta, true))) ||
                !TestTrue(TEXT("Require a finite command"), Reconcile(Receipt(WarpId, AWarp.Meta, ABinding.Meta, false))) ||
                !TestTrue(TEXT("Reject the Normal command ID"), Reconcile(Receipt(NormalId, AWarp.Meta, ABinding.Meta, true))))
            { return false; }
        }
        if (!TestTrue(TEXT("The accepted decline binds Fight and retires Charge before reading the board"),
            Reply(Receipt(WarpId, AWarp.Meta, ABinding.Meta, true)) && State.bLastCommandHasOutcome &&
            State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == BeforeWarp + 1 &&
            State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
            Client->PendingAttached->Stage == EStage::BindingShadow && Client->PendingAttached->WarpWindow == Warp->WindowId &&
            Client->PendingAttached->PriorRequests.Contains(Charge->RequestId) && !Client->PendingAttached->WarpOffer &&
            !Client->SubmitAttachedWarp(Warp))) { return false; }
        if (bRecover)
        {
            if (!TestTrue(TEXT("A stale Charge projection cannot restore the accepted decline"),
                Reply(AWarp.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                !Client->SubmitAttachedWarp(Warp) && Client->CanRefresh() && Refresh(ABinding))) { return false; }
        }
        else if (!Reply(ABinding.View)) { return false; }

        const auto FightView = [&](bool bViewerB)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            const auto Previous = bViewerB ? PeerBeforeFight : Charge;
            const auto After = Client->AttachedViews.FindRef(Previous->Viewer);
            return State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile && BindingControls(State, bViewerB) && NoAttacks(State) &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedBindingShadow &&
                Prompt && FString(Prompt->Title).Contains(TEXT("Binding Shadow")) && FString(Prompt->Detail).Contains(TEXT("Warp Surge")) &&
                State.Phase == TEXT("battle / fight") && State.ViewerPlayerId == Previous->Viewer &&
                State.ProjectionRevision == (bViewerB ? 151 : 168) && SameBoard(State, Board) &&
                After && After->Stage == EStage::BindingShadow && After->BindingOffer == State.AttachedBinding &&
                !After->WarpOffer && !After->NormalOffer && !After->DraughtOffer && !After->ShooterOffer &&
                After->DraughtChoice == EDraught::Pass &&
                After->RequestId == BindingRequest(bViewerB) && After->BindingWindow == BindingWindow(bViewerB) &&
                After->TimingAliases.FindRef(After->BindingWindow) == EStage::BindingShadow &&
                After->TimingAliases.FindRef(BindingRecord(bViewerB)) == EStage::BindingShadow &&
                After->TimingAliases.Contains(WarpRecord(bViewerB)) == (!bViewerB || bShowWarpToB) &&
                After->TimingAliases.Contains(WarpWindow(bViewerB)) == (!bViewerB || bShowWarpToB) &&
                After->PriorRequests.Contains(Previous->RequestId) && After->WarpWindow == Previous->WarpWindow &&
                After->ShooterRequest == (Previous->Stage == EStage::ShootingUnit ? Previous->RequestId : Previous->ShooterRequest) &&
                After->ShooterResult == Previous->ShooterResult &&
                After->DraughtRequest == Previous->DraughtRequest && After->ShootingWindowId == Previous->ShootingWindowId &&
                After->DraughtEffectDigest == Previous->DraughtEffectDigest && After->DraughtResultId.IsEmpty();
        };
        const auto NoOtherAnswer = [&]()
        {
            Client->SubmitOption(TEXT("decline_stratagem_window"));
            Client->SubmitOption(TEXT("use-stratagem:000009979007:target:army-beta:defender"));
            Client->SubmitOption(TEXT("use-stratagem:000009979004:target:army-beta:defender"));
            Client->ReconcileUnknown();
            return !Client->SubmitAttachedDeath(nullptr) && !Client->SubmitAttachedBinding(nullptr) && !Client->SubmitAttachedWarp(Warp) &&
                !Client->SubmitAttachedDraught(Current, Choice) &&
                !Client->PendingCommand && Posts == ExpectedPosts && !State.bBusy;
        };
        if (!TestTrue(TEXT("A sees B's unanswered Binding Shadow through refresh"),
            FightView(false) && NoOtherAnswer() && Refresh(ABinding) && FightView(false))) { return false; }
        // Keep the metadata and hashes consistent while substituting each
        // observed Charge or Shooting alias into B's first Fight projection.
        TArray<FDelivery> InvalidFight;
        if (!TestTrue(TEXT("B cannot inherit another game's opening snapshot"),
            Inputs.ReplaceResult(InvalidFight.Add_GetRef(BBinding), TEXT("game-test:primary-rules-unit-turn-start:round-01:player-a"),
                TEXT("other-game:primary-rules-unit-turn-start:round-01:player-a"), 1))) { return false; }
        if (bExerciseAllAliases)
        {
            for (const bool bFromB : {false, true})
            {
                const auto Previous = bFromB ? PeerBeforeFight : Charge;
                const auto Reused = [&](const FString& Window, const FString& Record)
                {
                    return Inputs.ReplaceResult(InvalidFight.Add_GetRef(BBinding), BindingWindow(true), Window, 2) &&
                        Inputs.ReplaceResult(InvalidFight.Add_GetRef(BBinding), BindingRecord(true), Record, 1);
                };
                if (!TestTrue(TEXT("Do not recycle either player's observed windows or catalog records"),
                    Reused(Previous->ShootingWindowId, TEXT("view-record-") + FString::ChrN(64, bFromB ? 'e' : 'f')) &&
                    (Previous->WarpWindow.IsEmpty() || Reused(Previous->WarpWindow, WarpRecord(bFromB))) &&
                    (bFromB || Reused(BindingWindow(false), BindingRecord(false))))) { return false; }
            }
        }
        if (!TestTrue(TEXT("Only B's own Fight window permits a free decline"),
            Handoff(BBinding, InvalidFight) && FightView(true) && NoOtherAnswer())) { return false; }
        FightRejections += InvalidFight.Num();
        const auto FirstBinding = State.AttachedBinding;
        if (!TestTrue(TEXT("A same-revision refresh retires B's decline"),
            Refresh(BBinding) && FightView(true) && State.AttachedBinding != FirstBinding &&
            !Client->SubmitAttachedBinding(FirstBinding))) { return false; }
        const auto BeforeHandback = State.AttachedBinding;
        if (!TestTrue(TEXT("A cannot submit B's offer and B must use the new delivery on return"),
            Handoff(ABinding) && FightView(false) && NoOtherAnswer() && !Client->SubmitAttachedBinding(BeforeHandback) &&
            Handoff(BBinding) && FightView(true) && NoOtherAnswer() && State.AttachedBinding != BeforeHandback &&
            !Client->SubmitAttachedBinding(BeforeHandback))) { return false; }

        const auto Binding = State.AttachedBinding;
        const auto Fight = Client->AttachedViews.FindRef(TEXT("player-b"));
        const auto PeerFight = Client->AttachedViews.FindRef(TEXT("player-a"));
        if (!TestTrue(TEXT("A's Warp Surge receipt records progress, B's delivery authorizes the decline"),
            Fight && PeerFight && Fight->Viewer == TEXT("player-b") && Fight->BindingOffer == Binding &&
            !PeerFight->BindingOffer && Client->AttachedReceipt && Client->AttachedReceipt->Viewer == TEXT("player-a") &&
            Client->AttachedReceipt->Stage == EStage::BindingShadow && Fight->RequestId != PeerFight->RequestId &&
            Fight->Cursor != PeerFight->Cursor && Fight->BindingWindow != PeerFight->BindingWindow)) { return false; }
        auto SharedFight = MakeShared<FCheckpoint>(*PeerFight);
        SharedFight->TimingAliases.Add(Binding->WindowId, EStage::BindingShadow);
        Client->AttachedViews.Add(TEXT("player-a"), SharedFight);
        TestFalse(TEXT("A cannot share B's Fight window"), Client->SubmitAttachedBinding(Binding));
        Client->AttachedViews.Add(TEXT("player-a"), PeerFight);
        auto BindingCopy = MakeShared<FLiveCoreAttachedBinding>(*Binding);
        TestFalse(TEXT("A copied Fight offer has no authority"), Client->SubmitAttachedBinding(BindingCopy));
        auto ForgedFight = MakeShared<FCheckpoint>(*Fight);
        ForgedFight->BindingOffer = BindingCopy;
        Client->AttachedViews.Add(TEXT("player-b"), ForgedFight);
        Client->State.AttachedBinding = BindingCopy;
        BindingCopy->WindowId = Fight->ShootingWindowId;
        TestFalse(TEXT("The shared decline option cannot answer a previous window"), Client->SubmitAttachedBinding(BindingCopy));
        BindingCopy->WindowId = Binding->WindowId;
        BindingCopy->PassId = TEXT("use-stratagem:000009979007:target:army-beta:defender");
        TestFalse(TEXT("The decline cannot spend one CP on the defender"), Client->SubmitAttachedBinding(BindingCopy));
        BindingCopy->PassId = Binding->PassId;
        ForgedFight->TimingAliases.Remove(Binding->WindowId);
        TestFalse(TEXT("Require a verified Fight timing window"), Client->SubmitAttachedBinding(BindingCopy));
        Client->AttachedViews.Add(TEXT("player-b"), Fight);
        Client->State.AttachedBinding = Binding;
        Client->State.RequestId = PeerFight->RequestId;
        TestFalse(TEXT("A's request cannot authorize B's answer"), Client->SubmitAttachedBinding(Binding));
        Client->State.RequestId = Fight->RequestId;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("Require B's current delivery"), Client->SubmitAttachedBinding(Binding));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("Require B's issued revision"), Client->SubmitAttachedBinding(Binding));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        FDelivery ACommand, BCommand;
        const int32 BeforeBinding = State.AcceptedActionCount;
        if (!TestTrue(TEXT("Both Command documents"), Inputs.Load(ACommand, false, EStage::DefenderCommand) &&
            Inputs.Load(BCommand, true, EStage::DefenderCommand)) ||
            !TestTrue(TEXT("Only one free decline can leave B's Fight view"),
                Posts == ExpectedPosts && Client->SubmitAttachedBinding(Binding) && Posts == ExpectedPosts + 1 &&
                State.bBusy && Hidden() && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() &&
                !Client->SubmitAttachedBinding(Binding) && Client->PendingCommand) ||
            !TestTrue(TEXT("Send only the issued finite pass with B's revision, request and new command ID"),
                SentOption(*Fight, Binding->PassId) && Client->PendingCommand->AttachedBindingId == Binding->PassId &&
                Client->PendingCommand->AttachedWarpId.IsEmpty() && Client->PendingCommand->Id != WarpId &&
                Client->PendingCommand->Id != Id)) { return false; }
        ++ExpectedPosts;
        const FString BindingId = Client->PendingCommand->Id, BindingBody = Client->PendingCommand->Body;
        if (Refuse == ERefusal::BindingShadow)
        {
            if (!Reply(Refusal(*this, BindingId, BBinding), 422)) { return false; }
            Client->ReconcileUnknown();
            const bool bKnown = TestTrue(TEXT("A bound Fight rejection is visible and cannot be replayed"),
                State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted &&
                State.LastHttpStatus == 422 && State.LastOutcomeCode == TEXT("rule_path_unsupported") &&
                State.Error.Contains(TEXT("422")) && State.Status.Contains(TEXT("Binding Shadow")) &&
                !State.bBusy && !State.bUnknown && !State.bCanReconcile && Hidden() &&
                State.SessionRevision == RefusalRevision && State.AcceptedActionCount == BeforeBinding &&
                !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && !Client->SubmitAttachedBinding(Binding) &&
                Posts == ExpectedPosts);
            Client->Shutdown();
            return bKnown;
        }
        if (bRecover)
        {
            const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
            {
                if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || !Hidden() || State.bLastCommandHasOutcome ||
                    Client->CanBeginPlayerHandoff() || Client->CanRefresh() || Client->SubmitAttachedBinding(Binding) ||
                    Posts != ExpectedPosts || State.AcceptedActionCount != BeforeBinding) { return false; }
                Client->ReconcileUnknown();
                ++ExpectedPosts;
                return Posts == ExpectedPosts && Client->PendingCommand && Client->PendingCommand->Id == BindingId &&
                    Client->PendingCommand->AttachedBindingId == Binding->PassId &&
                    Client->PendingCommand->Body.Equals(BindingBody, ESearchCase::CaseSensitive) && SentOption(*Fight, Binding->PassId);
            };
            // Receipt() copies the supplied hash to both session and checkpoint.
            // Reject an internally consistent reference to a different delivery.
            TSharedPtr<FJsonObject> CommandMetadata;
            Wire::FReadError ParseError;
            if (!TestTrue(TEXT("Read B's Command identity"), Wire::ParseObject(BCommand.Meta, CommandMetadata, ParseError)))
            { return false; }
            const auto WrongProjection = [&](const FString& Hash)
            {
                FString Mixed = BCommand.Meta;
                const FString Expected = CommandMetadata->GetStringField(TEXT("projection_state_hash"));
                return Hash != Expected && Mixed.ReplaceInline(*Expected, *Hash, ESearchCase::CaseSensitive) == 1 &&
                    Reconcile(Receipt(BindingId, BBinding.Meta, Mixed, true)) &&
                    Reconcile(Refusal(*this, BindingId, BBinding, true, Hash), 422);
            };
            if (!TestTrue(TEXT("Neither a 200 nor a 422 may reuse A's Fight or Charge view or B's previous view"),
                WrongProjection(PeerFight->ProjectionHash) && WrongProjection(Charge->ProjectionHash) &&
                WrongProjection(Other->ProjectionHash))) { return false; }
            FString WrongActor = BCommand.Meta, Retired = BCommand.Meta, OldCursor = BCommand.Meta, Shared = BCommand.Meta;
            if (!TestTrue(TEXT("Prepare a wrong actor and reused aliases for B's next offer"),
                WrongActor.ReplaceInline(TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), ESearchCase::CaseSensitive) == 1 &&
                Retired.ReplaceInline(*CommandRequest(true), *Fight->DraughtRequest, ESearchCase::CaseSensitive) == 1 &&
                Shared.ReplaceInline(*CommandRequest(true), *PeerFight->RequestId, ESearchCase::CaseSensitive) == 1 &&
                OldCursor.ReplaceInline(*(FString::ChrN(63, '4') + TEXT("e")), *Other->Cursor, ESearchCase::CaseSensitive) == 1) ||
                !TestTrue(TEXT("Timeout retains B's exact decline"), Reconcile({}, 0)) ||
                !TestTrue(TEXT("A's refusal cannot settle B's decline"), Reconcile(Refusal(*this, BindingId, ABinding), 422)) ||
                !TestTrue(TEXT("A refusal starting in Command cannot settle B's Fight decline"), Reconcile(Refusal(*this, BindingId, BCommand), 422)) ||
                !TestTrue(TEXT("Command still belongs to B"), Reconcile(Receipt(BindingId, BBinding.Meta, WrongActor, true))) ||
                !TestTrue(TEXT("Command cannot repeat Draught"), Reconcile(Receipt(BindingId, BBinding.Meta, Retired, true))) ||
                !TestTrue(TEXT("No reuse of A's Fight request"), Reconcile(Receipt(BindingId, BBinding.Meta, Shared, true))) ||
                !TestTrue(TEXT("No retired B cursor"), Reconcile(Receipt(BindingId, BBinding.Meta, OldCursor, true))) ||
                !TestTrue(TEXT("Require B's start cursor"), Reconcile(Receipt(BindingId, ABinding.Meta, BCommand.Meta, true))) ||
                !TestTrue(TEXT("No A receipt for B"), Reconcile(Receipt(BindingId, BBinding.Meta, ACommand.Meta, true))) ||
                !TestTrue(TEXT("No parameterized decline"), Reconcile(Receipt(BindingId, BBinding.Meta, BCommand.Meta, false))) ||
                !TestTrue(TEXT("No reuse of the Warp Surge ID"), Reconcile(Receipt(WarpId, BBinding.Meta, BCommand.Meta, true))))
            { return false; }
        }
        if (!TestTrue(TEXT("The accepted decline retires Fight before reading the Command board"),
            Reply(Receipt(BindingId, BBinding.Meta, BCommand.Meta, true)) && State.bLastCommandHasOutcome &&
            State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == BeforeBinding + 1 &&
            State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
            Client->PendingAttached->Stage == EStage::DefenderCommand && Client->PendingAttached->BindingWindow == Binding->WindowId &&
            Client->PendingAttached->PriorRequests.Contains(Fight->RequestId) && !Client->PendingAttached->BindingOffer &&
            !Client->SubmitAttachedBinding(Binding))) { return false; }
        if (bRecover)
        {
            if (!TestTrue(TEXT("An old Fight view cannot undo acceptance or reopen the decline"),
                Reply(BBinding.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                !Client->SubmitAttachedBinding(Binding) && Client->CanRefresh() && Refresh(BCommand))) { return false; }
        }
        else if (!Reply(BCommand.View)) { return false; }

        const auto CommandView = [&](bool bViewerB, EStage Stage)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            const auto Previous = bViewerB ? Fight : PeerFight;
            const auto After = Client->AttachedViews.FindRef(Previous->Viewer);
            const bool bAction = Stage == EStage::DefenderAction;
            const bool bMovement = Stage == EStage::DefenderMovement || bAction;
            const auto Presentation = bAction ? ELiveCoreDecisionPresentation::AttachedDefenderAction :
                bMovement ? ELiveCoreDecisionPresentation::AttachedDefenderMovement :
                Stage == EStage::AfterAbilities ? ELiveCoreDecisionPresentation::AttachedAfterAbilities :
                Stage == EStage::BeforeShock ? ELiveCoreDecisionPresentation::AttachedBeforeShock :
                ELiveCoreDecisionPresentation::AttachedDefenderCommand;
            const auto Title = bAction ? TEXT("Choose a movement action") : bMovement ? TEXT("Select a unit to move") : TEXT("Death Denied");
            if (!After || !Prompt || !Prompt->Title || !Prompt->Detail || State.DecisionPresentation != Presentation ||
                !FString(Prompt->Title).Equals(Title, ESearchCase::CaseSensitive) ||
                (bMovement && !FString(Prompt->Detail).Contains(TEXT("Be'lakor"))) ||
                (bAction && (!FString(Prompt->Detail).Contains(TEXT("\nAdvance\nAdvance - Take To Skies")) ||
                    !FString(Prompt->Detail).Contains(TEXT("\nNormal Move\nNormal Move - Take To Skies")) ||
                    !FString(Prompt->Detail).Contains(TEXT("Remain Stationary")))) ||
                State.Phase != (bMovement ? TEXT("battle / movement") : TEXT("battle / command")) ||
                (bAction ? !DefenderHoldControls(State, bViewerB) : bMovement ? !DefenderUnitControls(State, bViewerB) :
                    !DeathControls(State, bViewerB, Stage))) { return false; }
            if (Stage == EStage::DefenderCommand && (!FString(Prompt->Detail).Contains(TEXT("Binding Shadow")) ||
                State.ProjectionRevision != (bViewerB ? 167 : 192)))
            { return false; }
            return State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile && NoAttacks(State) &&
                State.ViewerPlayerId == Previous->Viewer && State.ProjectionRevision == After->Revision &&
                State.SessionRevision == After->Revision && SameBoard(State, Board, 2, 3) &&
                After->Stage == Stage && After->DeathOffer == State.AttachedDeath && !After->BindingOffer && !After->WarpOffer &&
                After->DefenderHoldOffer == State.AttachedDefenderHold && After->DefenderOffer == State.AttachedDefenderUnit &&
                !After->NormalOffer && !After->DraughtOffer && !After->ShooterOffer && After->DraughtChoice == EDraught::Pass &&
                After->RequestId == CommandRequest(bViewerB, Stage) && After->PriorRequests.Contains(Previous->RequestId) &&
                After->HasPriorCursor(Previous->Cursor) && After->BindingWindow == Previous->BindingWindow &&
                (bMovement || After->TimingAliases.FindRef(CommandWindow(bViewerB, Stage)) == Stage) &&
                ((!bViewerB && bMovement && !bShowWarpToB) ?
                    !After->TimingAliases.Contains(CommandRecord(false)) :
                    After->TimingAliases.FindRef(CommandRecord(bViewerB)) == EStage::DefenderCommand) &&
                After->TimingAliases.FindRef(BindingWindow(bViewerB)) == EStage::BindingShadow &&
                After->TimingAliases.FindRef(BindingRecord(bViewerB)) == EStage::BindingShadow &&
                After->WarpWindow == Previous->WarpWindow && After->ShooterRequest == Previous->ShooterRequest &&
                After->ShooterResult == Previous->ShooterResult && After->DraughtRequest == Previous->DraughtRequest &&
                After->ShootingWindowId == Previous->ShootingWindowId && After->DraughtEffectDigest == Previous->DraughtEffectDigest &&
                After->DraughtResultId.IsEmpty() && NoOtherAnswer() && !Client->SubmitAttachedBinding(Binding);
        };
        if (OtherForm != INDEX_NONE)
        {
            const auto ReadOnly = [&]()
            {
                const auto Prompt = State.SetupPrompt(true, false);
                const auto Own = Client->AttachedViews.FindRef(TEXT("player-b"));
                return Prompt && FString(Prompt->Detail).Contains(TEXT("read-only")) && State.Error.IsEmpty() &&
                    Own && Own->ConfirmedFormIndex == OtherForm && !Own->HasDeathRoute() && !Own->DeathOffer &&
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderCommand &&
                    ClearedControls(State) && SameBoard(State, Board, 2, 3) && Posts == ExpectedPosts &&
                    !Client->SubmitAttachedDeath(nullptr) && !Client->PendingCommand;
            };
            const bool bStopped = TestTrue(TEXT("Other effect pairs stay read-only through refresh and both handoffs"),
                ReadOnly() && Refresh(BCommand) && ReadOnly() && Handoff(ACommand) &&
                CommandView(false, EStage::DefenderCommand) && Handoff(BCommand) && ReadOnly());
            Client->Shutdown();
            return bStopped;
        }
        EStage Stage = EStage::DefenderCommand;
        TSharedPtr<const FLiveCoreAttachedDeath> RetiredDeath;
        TSet<FString> CommandIds{BindingId, WarpId, NormalId, SelectionId, Id};
        for (const auto Next : {EStage::BeforeShock, EStage::AfterAbilities, EStage::DefenderMovement})
        {
            const auto OriginalDeath = State.AttachedDeath;
            if (!TestTrue(TEXT("B must explicitly decline each new offer and refresh replaces the delivery"),
                CommandView(true, Stage) && !Client->SubmitAttachedDeath(RetiredDeath) && Refresh(BCommand) &&
                CommandView(true, Stage) && State.AttachedDeath != OriginalDeath && !Client->SubmitAttachedDeath(OriginalDeath)))
            { return false; }

            // On the route where B missed Charge, A misses all three Command windows.
            if (bShowWarpToB && (bShowTypeToB || Stage != EStage::BeforeShock))
            {
                const auto BeforeHandoff = State.AttachedDeath;
                if (!TestTrue(TEXT("Begin the handoff to A during B's Command phase"), Client->BeginPlayerHandoff()))
                { return false; }
                TArray<FDelivery> InvalidCommand;
                if (bExerciseAllAliases && Stage == EStage::DefenderCommand &&
                    !TestTrue(TEXT("Rehash both Command snapshots with a different terrain area for A"),
                        Inputs.ReplaceResult(InvalidCommand.Add_GetRef(ACommand), GuardAreas, OtherAreas, 2)))
                { return false; }
                if (!bShowTypeToB && Stage == EStage::AfterAbilities)
                {
                    // A saw the first offer but missed the second. The intact
                    // second delivery must fail before fetching its projection.
                    FDelivery Missed;
                    const auto SavedA = Client->AttachedViews.FindRef(TEXT("player-a"));
                    const auto SavedB = Client->AttachedViews.FindRef(TEXT("player-b"));
                    if (!TestTrue(TEXT("Start a handoff after A missed the second offer"),
                        Inputs.Load(Missed, false, EStage::BeforeShock) && SavedA && SavedA->Stage == EStage::DefenderCommand &&
                        Hidden())) { return false; }
                    Client->HandleExistingReply(200, Missed.Meta, TEXT("session-test"));
                    if (!TestTrue(TEXT("The stale second offer cannot stand in for the third"),
                        !State.bBusy && State.bHandoffPending && !State.Error.IsEmpty() && Hidden() &&
                        State.ViewerPlayerId.IsEmpty() && !Client->PendingCommand && !Client->PendingAttached &&
                        Client->AttachedViews.FindRef(TEXT("player-a")) == SavedA &&
                        Client->AttachedViews.FindRef(TEXT("player-b")) == SavedB && Posts == ExpectedPosts)) { return false; }
                }
                if (bExerciseAllAliases)
                {
                    const auto InvalidWindow = [&](const FString& Alias)
                    {
                        return Inputs.ReplaceResult(InvalidCommand.Add_GetRef(ACommand), CommandWindow(false, Stage), Alias, 2);
                    };
                    for (const bool bFromB : {false, true})
                    {
                        if (!TestTrue(TEXT("Neither player's Fight aliases may identify Death Denied"),
                            InvalidWindow(BindingWindow(bFromB)) &&
                            Inputs.ReplaceResult(InvalidCommand.Add_GetRef(ACommand), CommandRecord(false),
                                BindingRecord(bFromB), 1)))
                        { return false; }
                        if (Stage != EStage::DefenderCommand &&
                            !TestTrue(TEXT("The opening window cannot identify another offer"), InvalidWindow(CommandWindow(bFromB))))
                        { return false; }
                    }
                    if (Stage != EStage::DefenderCommand &&
                        !TestTrue(TEXT("A new timing window must keep the original catalog entry"),
                            Inputs.ReplaceResult(InvalidCommand.Add_GetRef(ACommand), CommandRecord(false),
                                TEXT("view-record-") + FString::ChrN(64, '1'), 1))) { return false; }
                    if (!TestTrue(TEXT("A cannot borrow B's Command window"), InvalidWindow(CommandWindow(true, Stage))))
                    { return false; }
                }
                if (!TestTrue(TEXT("A cannot borrow B's catalog record or answer B's offer"),
                    Inputs.ReplaceResult(InvalidCommand.Add_GetRef(ACommand), CommandRecord(false), CommandRecord(true), 1) &&
                    FinishHandoff(ACommand, InvalidCommand) && CommandView(false, Stage) && !Client->SubmitAttachedDeath(BeforeHandoff) &&
                    Refresh(ACommand) && CommandView(false, Stage)) ||
                    !TestTrue(TEXT("Handback invalidates B's previous button without submitting"),
                        Handoff(BCommand) && CommandView(true, Stage) && State.AttachedDeath != BeforeHandoff &&
                        !Client->SubmitAttachedDeath(BeforeHandoff) && Posts == ExpectedPosts)) { return false; }
                CommandRejections += InvalidCommand.Num();
            }
            const auto Death = State.AttachedDeath;
            const auto Own = Client->AttachedViews.FindRef(TEXT("player-b"));
            const auto Peer = Client->AttachedViews.FindRef(TEXT("player-a"));
            if (!TestTrue(TEXT("Use only B's current delivery and the last accepted receipt"),
                Own && Peer && Own->DeathOffer == Death && !Peer->DeathOffer && Client->AttachedReceipt &&
                Client->AttachedReceipt->Stage == Stage && Client->AttachedReceipt->Viewer == TEXT("player-b") &&
                Own->RequestId != Peer->RequestId && !Peer->TimingAliases.Contains(Death->WindowId))) { return false; }
            auto Shared = MakeShared<FCheckpoint>(*Peer);
            Shared->TimingAliases.Add(Death->WindowId, Stage);
            Client->AttachedViews.Add(TEXT("player-a"), Shared);
            TestFalse(TEXT("Check for another viewer's window again at submission"), Client->SubmitAttachedDeath(Death));
            Client->AttachedViews.Add(TEXT("player-a"), Peer);
            auto DeathCopy = MakeShared<FLiveCoreAttachedDeath>(*Death);
            TestFalse(TEXT("A copied Death Denied offer has no authority"), Client->SubmitAttachedDeath(DeathCopy));
            auto Forged = MakeShared<FCheckpoint>(*Own);
            Forged->ConfirmedFormIndex = 1;
            Client->AttachedViews.Add(TEXT("player-b"), Forged);
            TestFalse(TEXT("Pall cannot authorize even a genuine Death Denied offer"), Client->SubmitAttachedDeath(Death));
            Forged->ConfirmedFormIndex = Own->ConfirmedFormIndex;
            Forged->DeathOffer = DeathCopy;
            Client->AttachedViews.Add(TEXT("player-b"), Forged);
            Client->State.AttachedDeath = DeathCopy;
            DeathCopy->WindowId = RetiredDeath ? RetiredDeath->WindowId : Binding->WindowId;
            TestFalse(TEXT("A previous window cannot use the same decline again"), Client->SubmitAttachedDeath(DeathCopy));
            DeathCopy->WindowId = Death->WindowId;
            DeathCopy->PassId = TEXT("use-stratagem:000009979004:target:army-beta:defender");
            TestFalse(TEXT("The free decline cannot pay for Death Denied"), Client->SubmitAttachedDeath(DeathCopy));
            DeathCopy->PassId = Death->PassId;
            ++DeathCopy->OfferNumber;
            TestFalse(TEXT("The offer number must match the verified step"), Client->SubmitAttachedDeath(DeathCopy));
            Client->AttachedViews.Add(TEXT("player-b"), Own);
            Client->State.AttachedDeath = Death;
            Client->State.RequestId = Peer->RequestId;
            TestFalse(TEXT("A's request cannot authorize Death Denied"), Client->SubmitAttachedDeath(Death));
            Client->State.RequestId = Own->RequestId;
            ++Client->State.ProjectionVersion;
            TestFalse(TEXT("Require B's current delivery"), Client->SubmitAttachedDeath(Death));
            --Client->State.ProjectionVersion;
            ++Client->State.SessionRevision;
            ++Client->State.ProjectionRevision;
            TestFalse(TEXT("Require B's issued revision"), Client->SubmitAttachedDeath(Death));
            --Client->State.SessionRevision;
            --Client->State.ProjectionRevision;

            FDelivery ANext, BNext;
            const int32 BeforeDeath = State.AcceptedActionCount;
            if (!TestTrue(TEXT("Both players have independent next deliveries"),
                Inputs.Load(ANext, false, Next) && Inputs.Load(BNext, true, Next)) ||
                !TestTrue(TEXT("One command retires the free button without submitting the next choice"),
                    Posts == ExpectedPosts && Client->SubmitAttachedDeath(Death) && Posts == ExpectedPosts + 1 &&
                    State.bBusy && Hidden() && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() &&
                    !Client->SubmitAttachedDeath(Death) && Client->PendingCommand) ||
                !TestTrue(TEXT("Send B's issued finite decline once with a fresh ID"),
                    SentOption(*Own, Death->PassId) && Client->PendingCommand->AttachedDeath == Death &&
                    Client->PendingCommand->AttachedBindingId.IsEmpty() && !CommandIds.Contains(Client->PendingCommand->Id)))
            { return false; }
            ++ExpectedPosts;
            const FString DeathId = Client->PendingCommand->Id, DeathBody = Client->PendingCommand->Body;
            CommandIds.Add(DeathId);
            if (Refuse == ERefusal::DeathDenied && Stage == EStage::BeforeShock)
            {
                if (!Reply(Refusal(*this, DeathId, BCommand), 422)) { return false; }
                Client->ReconcileUnknown();
                const bool bKnown = TestTrue(TEXT("A refusal in the second window stays visible and cannot be retried"),
                    State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted &&
                    State.LastHttpStatus == 422 && State.LastOutcomeCode == TEXT("rule_path_unsupported") &&
                    State.Error.Contains(TEXT("422")) && State.Status.Contains(TEXT("Death Denied")) &&
                    State.Error.Contains(TEXT("Decision refused.")) && !State.Error.Contains(TEXT("not supplied")) &&
                    !State.bBusy && !State.bUnknown && !State.bCanReconcile && Hidden() &&
                    State.SessionRevision == RefusalRevision && State.AcceptedActionCount == BeforeDeath &&
                    !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && !Client->SubmitAttachedDeath(Death) &&
                    Posts == ExpectedPosts);
                Client->Shutdown();
                return bKnown;
            }
            if (bRecover)
            {
                const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
                {
                    if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || !Hidden() || State.bLastCommandHasOutcome ||
                        Client->CanBeginPlayerHandoff() || Client->CanRefresh() || Client->SubmitAttachedDeath(Death) ||
                        Posts != ExpectedPosts || State.AcceptedActionCount != BeforeDeath) { return false; }
                    Client->ReconcileUnknown();
                    ++ExpectedPosts;
                    return Posts == ExpectedPosts && Client->PendingCommand && Client->PendingCommand->Id == DeathId &&
                        Client->PendingCommand->AttachedDeath == Death &&
                        Client->PendingCommand->Body.Equals(DeathBody, ESearchCase::CaseSensitive) && SentOption(*Own, Death->PassId);
                };
                const FString Unrecorded = Receipt(DeathId, BCommand.Meta, BCommand.Meta, true)
                    .Replace(TEXT("command_committed"), TEXT("rule_path_unsupported"))
                    .Replace(TEXT(R"("committed":true,"accepted":true)"), TEXT(R"("committed":false,"accepted":false)"));
                const FString NoReceipt = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
                    "error":{"code":"rule_path_unsupported","message":"No recorded command."}})");
                FString Retired = BNext.Meta, Borrowed = BNext.Meta, Extra = BNext.Meta;
                const FString NextRequest = CommandRequest(true, Next);
                const int32 Revision = Next == EStage::BeforeShock ? 170 : Next == EStage::AfterAbilities ? 177 : 188;
                if (!TestTrue(TEXT("Prepare stale and borrowed request IDs and an extra visible event"),
                    Retired.ReplaceInline(*NextRequest, *CommandRequest(true), ESearchCase::CaseSensitive) == 1 &&
                    Borrowed.ReplaceInline(*NextRequest, *Peer->RequestId, ESearchCase::CaseSensitive) == 1 &&
                    Extra.ReplaceInline(*FString::Printf(TEXT(R"("session_revision":%d)"), Revision),
                        *FString::Printf(TEXT(R"("session_revision":%d)"), Revision + 1),
                        ESearchCase::CaseSensitive) == 1) ||
                    !TestTrue(TEXT("A timeout retains this exact window"), Reconcile({}, 0)) ||
                    !TestTrue(TEXT("A contradictory refusal retains the original pass"), Reconcile(Unrecorded, 422)) ||
                    !TestTrue(TEXT("A bare HTTP 422 cannot settle a pass"), Reconcile(NoReceipt, 422)) ||
                    !TestTrue(TEXT("A refusal starting in the next window cannot settle this pass"), Reconcile(Refusal(*this, DeathId, BNext), 422)) ||
                    !TestTrue(TEXT("The first request cannot recur"), Reconcile(Receipt(DeathId, BCommand.Meta, Retired, true))) ||
                    !TestTrue(TEXT("B cannot inherit A's request"), Reconcile(Receipt(DeathId, BCommand.Meta, Borrowed, true))) ||
                    !TestTrue(TEXT("The visible event count must match"), Reconcile(Receipt(DeathId, BCommand.Meta, Extra, true))) ||
                    !TestTrue(TEXT("Require B's starting cursor"), Reconcile(Receipt(DeathId, ACommand.Meta, BNext.Meta, true))) ||
                    !TestTrue(TEXT("A's receipt cannot settle B's command"), Reconcile(Receipt(DeathId, BCommand.Meta, ANext.Meta, true))) ||
                    !TestTrue(TEXT("Require a finite decline"), Reconcile(Receipt(DeathId, BCommand.Meta, BNext.Meta, false))) ||
                    !TestTrue(TEXT("Reject the old command ID"), Reconcile(Receipt(BindingId, BCommand.Meta, BNext.Meta, true))))
                { return false; }
            }
            if (Next == AlteredStage)
            { return RejectWitnessTwice(DeathId, BCommand, BNext); }
            if (!TestTrue(TEXT("The committed receipt advances one step before the new projection"),
                Reply(Receipt(DeathId, BCommand.Meta, BNext.Meta, true)) && State.bLastCommandHasOutcome &&
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == BeforeDeath + 1 &&
                State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
                Client->PendingAttached->Stage == Next && !Client->PendingAttached->DeathOffer &&
                Client->PendingAttached->PriorRequests.Contains(Own->RequestId) &&
                Client->PendingAttached->HasPriorCursor(Own->Cursor) && !Client->SubmitAttachedDeath(Death))) { return false; }
            if (bRecover)
            {
                if (!TestTrue(TEXT("A stale projection cannot revive a committed decline"),
                    Reply(BCommand.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                    !Client->SubmitAttachedDeath(Death) && Client->CanRefresh() && Refresh(BNext))) { return false; }
            }
            else if (!Reply(BNext.View)) { return false; }
            RetiredDeath = Death;
            Stage = Next;
            ACommand = MoveTemp(ANext);
            BCommand = MoveTemp(BNext);
        }

        // Start at B's verified Movement offer. Keep these checks in a separate
        // function so MSVC can optimize the earlier phases independently.
        const auto CheckDefenderMovementAndReaction = [&]() -> bool
        {
            const auto FirstDefender = State.AttachedDefenderUnit;
            Client->SubmitOption(TEXT("army-beta:defender"));
            if (!TestTrue(TEXT("Refresh replaces B's selection without answering Movement"),
                FirstDefender && CommandView(true, Stage) && !Client->SubmitAttachedDeath(RetiredDeath) && Refresh(BCommand) &&
                CommandView(true, Stage) && State.AttachedDefenderUnit != FirstDefender &&
                !Client->SubmitAttachedDefenderUnit(FirstDefender))) { return false; }
            const auto BeforePass = State.AttachedDefenderUnit;
            if (!TestTrue(TEXT("A cannot use B's selection and B must use the new delivery on return"),
                Handoff(ACommand) && CommandView(false, Stage) && !Client->SubmitAttachedDefenderUnit(BeforePass) &&
                !Client->SubmitAttachedDeath(RetiredDeath) && Handoff(BCommand) && CommandView(true, Stage) &&
                State.AttachedDefenderUnit != BeforePass && !Client->SubmitAttachedDefenderUnit(BeforePass) &&
                !Client->SubmitAttachedUnit(nullptr) && !Client->SubmitAttachedDeath(RetiredDeath) &&
                Posts == ExpectedPosts && !Client->PendingCommand)) { return false; }
            if (Stop == EStage::DefenderMovement)
            {
                Client->Shutdown();
                return true;
            }

            const auto DefenderSelectionOffer = State.AttachedDefenderUnit;
            const auto BSelection = Client->AttachedViews.FindRef(TEXT("player-b"));
            const auto ASelection = Client->AttachedViews.FindRef(TEXT("player-a"));
            const auto Confirmed = Client->AttachedReceipt;
            if (!TestTrue(TEXT("The last free decline and B's current offer must agree"),
                DefenderSelectionOffer && Confirmed && BSelection && ASelection && Confirmed->Stage == EStage::DefenderMovement &&
                Confirmed->Viewer == BSelection->Viewer && Confirmed->RequestId == BSelection->RequestId &&
                Confirmed->Cursor == BSelection->Cursor && Confirmed->ProjectionHash == BSelection->ProjectionHash &&
                Confirmed->Revision == BSelection->Revision && Confirmed->Expected == BSelection->Expected &&
                BSelection->RequestId != ASelection->RequestId && BSelection->Cursor != ASelection->Cursor &&
                !Client->SubmitAttachedUnit(DefenderSelectionOffer) && !Client->SubmitAttachedDefenderUnit(nullptr) &&
                !Client->SubmitAttachedDefenderUnit(MakeShared<FLiveCoreAttachedUnit>(*DefenderSelectionOffer)))) { return false; }
            auto WrongReceipt = MakeShared<FCheckpoint>(*Confirmed);
            Client->AttachedReceipt = WrongReceipt;
            WrongReceipt->Cursor = ASelection->Cursor;
            TestFalse(TEXT("A's cursor cannot bind B's selection"), Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer));
            WrongReceipt->Cursor = Confirmed->Cursor;
            WrongReceipt->ProjectionHash = ASelection->ProjectionHash;
            TestFalse(TEXT("An unrelated projection cannot authorize selection"), Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer));
            Client->AttachedReceipt = Confirmed;
            Client->State.RequestId = ASelection->RequestId;
            TestFalse(TEXT("Require B's request ID"), Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer));
            Client->State.RequestId = BSelection->RequestId;
            ++Client->State.ProjectionVersion;
            TestFalse(TEXT("Require the current projection version"), Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer));
            --Client->State.ProjectionVersion;
            ++Client->State.SessionRevision;
            ++Client->State.ProjectionRevision;
            TestFalse(TEXT("Require the original player revision"), Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer));
            --Client->State.SessionRevision;
            --Client->State.ProjectionRevision;

            FDelivery AEnd, BEnd;
            const int32 BeforeSelect = State.AcceptedActionCount;
            if (!TestTrue(TEXT("One finite command selects B's issued unit and immediately clears all controls"),
                Inputs.Load(AEnd, false, EStage::DefenderAction) && Inputs.Load(BEnd, true, EStage::DefenderAction) &&
                Posts == ExpectedPosts && Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer) && Posts == ExpectedPosts + 1 &&
                State.bBusy && Hidden() && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() &&
                !Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer) && Client->PendingCommand &&
                !CommandIds.Contains(Client->PendingCommand->Id) && SentOption(*BSelection, TEXT("army-beta:defender"))))
            { return false; }
            ++ExpectedPosts;
            const FString DefenderId = Client->PendingCommand->Id, DefenderBody = Client->PendingCommand->Body;
            if (Refuse == ERefusal::DefenderUnit)
            {
                if (!Reply(Refusal(*this, DefenderId, BCommand), 422)) { return false; }
                Client->ReconcileUnknown();
                const bool bKnown = TestTrue(TEXT("A bound refusal stays visible and cannot be submitted again"),
                    State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted &&
                    State.LastHttpStatus == 422 && State.LastOutcomeCode == TEXT("rule_path_unsupported") &&
                    State.Error.Contains(TEXT("422")) && !State.Status.IsEmpty() && !State.bUnknown && !State.bCanReconcile &&
                    !State.bBusy && Hidden() && State.SessionRevision == RefusalRevision &&
                    State.AcceptedActionCount == BeforeSelect && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
                    !Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer) && Posts == ExpectedPosts);
                Client->Shutdown();
                return bKnown;
            }
            if (bRecover)
            {
                const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
                {
                    if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || !Hidden() || State.bLastCommandHasOutcome ||
                        Client->CanBeginPlayerHandoff() || Client->CanRefresh() || Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer) ||
                        Posts != ExpectedPosts || State.AcceptedActionCount != BeforeSelect) { return false; }
                    Client->ReconcileUnknown();
                    ++ExpectedPosts;
                    return Posts == ExpectedPosts && Client->PendingCommand && Client->PendingCommand->Id == DefenderId &&
                        Client->PendingCommand->Body.Equals(DefenderBody, ESearchCase::CaseSensitive) &&
                        SentOption(*BSelection, TEXT("army-beta:defender"));
                };
                const auto Request = CommandRequest(true, EStage::DefenderAction);
                FString Borrowed = BEnd.Meta, Retired = BEnd.Meta, Extra = BEnd.Meta;
                if (!TestTrue(TEXT("Build crossed and retired aliases and an unexpected fourth event"),
                    Borrowed.ReplaceInline(*Request, *ASelection->RequestId, ESearchCase::CaseSensitive) == 1 &&
                    Retired.ReplaceInline(*Request, *CommandRequest(true), ESearchCase::CaseSensitive) == 1 &&
                    Extra.ReplaceInline(TEXT(R"("session_revision":191)"), TEXT(R"("session_revision":192)"),
                        ESearchCase::CaseSensitive) == 1) ||
                    !TestTrue(TEXT("Reconcile a timeout using the original ID and bytes"), Reconcile({}, 0)) ||
                    !TestTrue(TEXT("A refusal starting after the selection is not bound"), Reconcile(Refusal(*this, DefenderId, BEnd), 422)) ||
                    !TestTrue(TEXT("No borrowed alias"), Reconcile(Receipt(DefenderId, BCommand.Meta, Borrowed, true))) ||
                    !TestTrue(TEXT("No recycled Command alias"), Reconcile(Receipt(DefenderId, BCommand.Meta, Retired, true))) ||
                    !TestTrue(TEXT("Require three visible events"), Reconcile(Receipt(DefenderId, BCommand.Meta, Extra, true))) ||
                    !TestTrue(TEXT("Require B's starting cursor"), Reconcile(Receipt(DefenderId, ACommand.Meta, BEnd.Meta, true))) ||
                    !TestTrue(TEXT("A cannot settle B's command"), Reconcile(Receipt(DefenderId, BCommand.Meta, AEnd.Meta, true))) ||
                    !TestTrue(TEXT("Require the action stage"), Reconcile(Receipt(DefenderId, BCommand.Meta, BCommand.Meta, true))) ||
                    !TestTrue(TEXT("No parameterized reply"), Reconcile(Receipt(DefenderId, BCommand.Meta, BEnd.Meta, false))) ||
                    !TestTrue(TEXT("Require the selection ID"), Reconcile(Receipt(BindingId, BCommand.Meta, BEnd.Meta, true))))
                { return false; }
            }
            if (AlteredStage == EStage::DefenderAction)
            { return RejectWitnessTwice(DefenderId, BCommand, BEnd); }
            if (!TestTrue(TEXT("A committed selection retires the unit before fetching the actions"),
                Reply(Receipt(DefenderId, BCommand.Meta, BEnd.Meta, true)) && State.bLastCommandHasOutcome &&
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == BeforeSelect + 1 &&
                State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
                Client->PendingAttached->Stage == EStage::DefenderAction && Client->PendingAttached->Follows(Stage) &&
                Client->PendingAttached->RequestId == CommandRequest(true, EStage::DefenderAction) &&
                Client->PendingAttached->PriorRequests.Contains(BSelection->RequestId) &&
                Client->PendingAttached->HasPriorCursor(BSelection->Cursor) &&
                !Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer))) { return false; }
            if (bRecover)
            {
                if (!TestTrue(TEXT("A stale GET cannot reverse the selection or authorize a second POST"),
                    Reply(BCommand.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                    !Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer) && Client->CanRefresh() && Refresh(BEnd))) { return false; }
            }
            else if (!Reply(BEnd.View)) { return false; }
            const auto ActionView = [&](bool bViewerB)
            {
                const auto Previous = bViewerB ? BSelection : ASelection;
                const auto After = Client->AttachedViews.FindRef(Previous->Viewer);
                for (const TCHAR* Action : {TEXT("advance"), TEXT("advance:fly_take_to_skies"), TEXT("normal_move"),
                    TEXT("normal_move:fly_take_to_skies"), TEXT("remain_stationary")})
                { Client->SubmitOption(Action); }
                return After && CommandView(bViewerB, EStage::DefenderAction) && After->Revision - Previous->Revision == 3 &&
                    After->PriorRequests.Contains(Previous->RequestId) && After->HasPriorCursor(Previous->Cursor) &&
                    After->PublicDigest == Previous->PublicDigest && After->Expected == Previous->Expected &&
                    !Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer) && !Client->SubmitAttachedHold(State.AttachedDefenderHold) &&
                    !Client->SubmitAttachedDefenderHold(AHold) && !Client->SubmitAttachedDefenderHold(nullptr) &&
                    !Client->SubmitAttachedDeath(RetiredDeath) && Posts == ExpectedPosts && !Client->PendingCommand;
            };
            const auto FirstHold = State.AttachedDefenderHold;
            FString Skipped = AEnd.Meta;
            auto AlteredTargets = AEnd;
            if (!TestTrue(TEXT("Refreshing B's actions retires the hold even at the same revision"),
                ActionView(true) && Refresh(BEnd) && ActionView(true) &&
                FirstHold && State.AttachedDefenderHold != FirstHold && !Client->SubmitAttachedDefenderHold(FirstHold)))
            { return false; }
            const auto BeforeHandoff = State.AttachedDefenderHold;
            if (!TestTrue(TEXT("A gets a fresh view of B's selection"),
                Skipped.ReplaceInline(TEXT(R"("session_revision":216)"), TEXT(R"("session_revision":217)")) == 1 &&
                Inputs.ReplaceResult(AlteredTargets, GuardMarker,
                    OtherMarker, 2) &&
                Client->BeginPlayerHandoff() && Hidden())) { return false; }
            Client->HandleExistingReply(200, Skipped, TEXT("session-test"));
            if (!TestTrue(TEXT("A's view must advance by exactly the three visible selection events"),
                !State.bBusy && State.bHandoffPending && !State.Error.IsEmpty() && Hidden() &&
                Client->AttachedViews.FindRef(TEXT("player-a")) == ASelection)) { return false; }
            Client->HandleExistingReply(200, AlteredTargets.Meta, TEXT("session-test"));
            if (!TestTrue(TEXT("Both turn snapshots cannot change the same objective witness together"),
                Reply(AlteredTargets.View) && State.bHandoffPending && !State.Error.IsEmpty() && Hidden() &&
                Client->AttachedViews.FindRef(TEXT("player-a")) == ASelection)) { return false; }
            Client->HandleExistingReply(200, AEnd.Meta, TEXT("session-test"));
            if (!TestTrue(TEXT("A cannot use the hold and B needs a new delivery on return"),
                Reply(AEnd.View) && ActionView(false) && !Client->SubmitAttachedDefenderHold(BeforeHandoff) &&
                Refresh(AEnd) && ActionView(false) && Handoff(BEnd) && ActionView(true) &&
                State.AttachedDefenderHold != BeforeHandoff && !Client->SubmitAttachedDefenderHold(BeforeHandoff))) { return false; }

            const auto Hold = State.AttachedDefenderHold;
            const auto ASelected = Client->AttachedViews.FindRef(TEXT("player-a"));
            const auto BSelected = Client->AttachedViews.FindRef(TEXT("player-b"));
            const auto SelectionReceipt = Client->AttachedReceipt;
            if (!TestTrue(TEXT("Only the exact current B delivery can confirm the selected defender"),
                Hold && ASelected && BSelected && SelectionReceipt && SelectionReceipt->Stage == EStage::DefenderAction &&
                BSelected->HasDeathRoute() && BSelected->DefenderHoldOffer == Hold && !ASelected->DefenderHoldOffer &&
                SelectionReceipt->Viewer == BSelected->Viewer && SelectionReceipt->RequestId == BSelected->RequestId &&
                SelectionReceipt->Revision == BSelected->Revision && SelectionReceipt->Cursor == BSelected->Cursor &&
                SelectionReceipt->ProjectionHash == BSelected->ProjectionHash && SelectionReceipt->Expected == BSelected->Expected &&
                !Client->SubmitAttachedDefenderHold(MakeShared<FLiveCoreAttachedHold>(*Hold)))) { return false; }
            for (const TCHAR* OtherMode : {TEXT("advance"), TEXT("advance:fly_take_to_skies"),
                TEXT("normal_move"), TEXT("normal_move:fly_take_to_skies")})
            {
                auto SubstituteHold = MakeShared<FLiveCoreAttachedHold>(*Hold);
                SubstituteHold->OptionId = OtherMode;
                TestFalse(TEXT("No other movement mode can be submitted as a hold"), Client->SubmitAttachedDefenderHold(SubstituteHold));
            }
            Client->AttachedReceipt = Confirmed;
            TestFalse(TEXT("The earlier free decline cannot prove B selected this unit"), Client->SubmitAttachedDefenderHold(Hold));
            auto WrongSelection = MakeShared<FCheckpoint>(*SelectionReceipt);
            WrongSelection->Cursor = ASelected->Cursor;
            Client->AttachedReceipt = WrongSelection;
            TestFalse(TEXT("A's cursor cannot authorize B's hold"), Client->SubmitAttachedDefenderHold(Hold));
            WrongSelection->Cursor = SelectionReceipt->Cursor;
            WrongSelection->ProjectionHash = ASelected->ProjectionHash;
            TestFalse(TEXT("Require B's projection hash"), Client->SubmitAttachedDefenderHold(Hold));
            WrongSelection->ProjectionHash = SelectionReceipt->ProjectionHash;
            WrongSelection->ConfirmedFormIndex = 1;
            TestFalse(TEXT("An unapproved form cannot authorize the hold"), Client->SubmitAttachedDefenderHold(Hold));
            Client->AttachedReceipt = SelectionReceipt;
            Client->State.RequestId = ASelected->RequestId;
            TestFalse(TEXT("A's alias cannot authorize B's hold"), Client->SubmitAttachedDefenderHold(Hold));
            Client->State.RequestId = BSelected->RequestId;
            ++Client->State.ProjectionVersion;
            TestFalse(TEXT("B's hold cannot survive a projection change"), Client->SubmitAttachedDefenderHold(Hold));
            --Client->State.ProjectionVersion;
            ++Client->State.SessionRevision;
            ++Client->State.ProjectionRevision;
            TestFalse(TEXT("B's hold requires the issuing revision"), Client->SubmitAttachedDefenderHold(Hold));
            --Client->State.SessionRevision;
            --Client->State.ProjectionRevision;

            FDelivery AStop, BStop;
            const auto FinalStage = EStage::DefenderOverwatch;
            const int32 BeforeHold = State.AcceptedActionCount;
            CommandIds.Add(DefenderId);
            if (!TestTrue(TEXT("Submit B's issued finite hold once with no movement path, target or proposal"),
                !DefenderReaction.IsEmpty() && Inputs.Load(AStop, false, FinalStage, First, DefenderReaction) &&
                Inputs.Load(BStop, true, FinalStage, First, DefenderReaction) && Posts == ExpectedPosts &&
                Client->SubmitAttachedDefenderHold(Hold) && State.bBusy && Hidden() && !Client->CanRefresh() &&
                !Client->CanBeginPlayerHandoff() && !Client->SubmitAttachedDefenderHold(Hold) && Posts == ExpectedPosts + 1 &&
                Client->PendingCommand && Client->PendingCommand->AttachedDefenderHold == Hold &&
                !CommandIds.Contains(Client->PendingCommand->Id) && SentOption(*BSelected, TEXT("remain_stationary"))))
            { return false; }
            ++ExpectedPosts;
            const FString HoldId = Client->PendingCommand->Id, HoldBody = Client->PendingCommand->Body;
            if (Refuse == ERefusal::DefenderHold)
            {
                if (!Reply(Refusal(*this, HoldId, BEnd), 422)) { return false; }
                Client->ReconcileUnknown();
                const bool bKnown = TestTrue(TEXT("A recorded refusal ends the hold without a duplicate submission"),
                    State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted &&
                    State.LastHttpStatus == 422 && State.LastOutcomeCode == TEXT("rule_path_unsupported") &&
                    State.Error.Contains(TEXT("422")) && !State.Status.IsEmpty() && !State.bUnknown && !State.bCanReconcile &&
                    Hidden() && !State.bBusy && State.SessionRevision == RefusalRevision &&
                    State.AcceptedActionCount == BeforeHold && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() &&
                    !Client->SubmitAttachedDefenderHold(Hold) && Posts == ExpectedPosts);
                Client->Shutdown();
                return bKnown;
            }
            if (bRecover)
            {
                const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
                {
                    if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || State.bLastCommandHasOutcome ||
                        !Hidden() || Client->CanBeginPlayerHandoff() || Client->CanRefresh() || Client->SubmitAttachedDefenderHold(Hold) ||
                        Posts != ExpectedPosts || State.AcceptedActionCount != BeforeHold) { return false; }
                    Client->ReconcileUnknown();
                    ++ExpectedPosts;
                    return Posts == ExpectedPosts && Client->PendingCommand && Client->PendingCommand->Id == HoldId &&
                        Client->PendingCommand->AttachedDefenderHold == Hold &&
                        Client->PendingCommand->Body.Equals(HoldBody, ESearchCase::CaseSensitive) &&
                        SentOption(*BSelected, TEXT("remain_stationary"));
                };
                const auto Request = CommandRequest(true, FinalStage);
                FString Borrowed = BStop.Meta, Retired = BStop.Meta, Extra = BStop.Meta, WrongActor = BStop.Meta;
                if (!TestTrue(TEXT("Build crossed, stale and off-by-one hold receipts"),
                    Borrowed.ReplaceInline(*Request, *ASelected->RequestId, ESearchCase::CaseSensitive) == 1 &&
                    Retired.ReplaceInline(*Request, *BSelection->RequestId, ESearchCase::CaseSensitive) == 1 &&
                    Extra.ReplaceInline(TEXT(R"("session_revision":198)"), TEXT(R"("session_revision":199)")) == 1 &&
                    WrongActor.ReplaceInline(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")")) == 1) ||
                    !TestTrue(TEXT("Reconcile a lost reply with B's original hold ID and bytes"), Reconcile({}, 0)) ||
                    !TestTrue(TEXT("A refusal must start at the hold"), Reconcile(Refusal(*this, HoldId, BStop), 422)) ||
                    !TestTrue(TEXT("Reject A's alias"), Reconcile(Receipt(HoldId, BEnd.Meta, Borrowed, true))) ||
                    !TestTrue(TEXT("Reject an earlier selection alias"), Reconcile(Receipt(HoldId, BEnd.Meta, Retired, true))) ||
                    !TestTrue(TEXT("Require seven visible events"), Reconcile(Receipt(HoldId, BEnd.Meta, Extra, true))) ||
                    !TestTrue(TEXT("A must own the reaction"), Reconcile(Receipt(HoldId, BEnd.Meta, WrongActor, true))) ||
                    !TestTrue(TEXT("Require B's original cursor"), Reconcile(Receipt(HoldId, AEnd.Meta, BStop.Meta, true))) ||
                    !TestTrue(TEXT("A cannot settle B's hold"), Reconcile(Receipt(HoldId, BEnd.Meta, AStop.Meta, true))) ||
                    !TestTrue(TEXT("Require the finite operation"), Reconcile(Receipt(HoldId, BEnd.Meta, BStop.Meta, false))) ||
                    !TestTrue(TEXT("The selection command ID is retired"), Reconcile(Receipt(DefenderId, BEnd.Meta, BStop.Meta, true))))
                { return false; }
            }
            if (!TestTrue(TEXT("A confirmed hold retires B's control before the following GET"),
                Reply(Receipt(HoldId, BEnd.Meta, BStop.Meta, true)) && State.bLastCommandHasOutcome &&
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == BeforeHold + 1 &&
                State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
                Client->PendingAttached->Stage == FinalStage && Client->PendingAttached->Follows(BSelected->Stage) &&
                Client->PendingAttached->RequestId == CommandRequest(true, FinalStage) &&
                Client->PendingAttached->PriorRequests.Contains(BSelected->RequestId) &&
                Client->PendingAttached->HasPriorCursor(BSelected->Cursor) && !Client->SubmitAttachedDefenderHold(Hold)))
            { return false; }
            if (bRecover)
            {
                if (!TestTrue(TEXT("A stale action view after acceptance is repaired by GET alone"),
                    Reply(BEnd.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                    !Client->SubmitAttachedDefenderHold(Hold) && Client->CanRefresh() && Refresh(BStop) && Posts == ExpectedPosts))
                { return false; }
            }
            else if (!Reply(BStop.View)) { return false; }

            const auto ReactionView = [&](bool bViewerB)
            {
                const auto Previous = bViewerB ? BSelected : ASelected;
                const auto After = Client->AttachedViews.FindRef(Previous->Viewer);
                const auto Prompt = State.SetupPrompt(true, false);
                Client->SubmitOption(TEXT("remain_stationary"));
                Client->SubmitOption(TEXT("submit_parameterized_payload"));
                return After && After->Stage == FinalStage && After->Revision - Previous->Revision == 7 &&
                    After->RequestId == CommandRequest(bViewerB, FinalStage) && After->PriorRequests.Contains(Previous->RequestId) &&
                    After->HasPriorCursor(Previous->Cursor) && After->PublicDigest == Previous->PublicDigest &&
                    After->Expected == Previous->Expected && After->DraughtChoice == EDraught::Pass &&
                    After->BindingWindow == Previous->BindingWindow && After->ShooterResult == Previous->ShooterResult &&
                    After->TimingAliases.FindRef(OverwatchRecord(bViewerB)) == EStage::Overwatch &&
                    After->TimingAliases.FindRef(DefenderReactionWindow(bViewerB)) == FinalStage &&
                    !After->DefenderOffer && !After->DefenderHoldOffer && !After->HoldOffer && !After->DeclineOffer &&
                    After->DefenderDeclineOffer == State.AttachedDefenderDecline &&
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderOverwatch &&
                    Prompt && Prompt->Title && Prompt->Detail && FString(Prompt->Title).Equals(TEXT("Fire Overwatch"), ESearchCase::CaseSensitive) &&
                    (!bViewerB || FString(Prompt->Detail).Contains(TEXT("Player A"))) &&
                    State.Phase == TEXT("battle / movement") && State.ViewerPlayerId == Previous->Viewer &&
                    State.SessionRevision == After->Revision && State.ProjectionRevision == After->Revision &&
                    SameBoard(State, Board, 2, 3) && NoAttacks(State) && DefenderDeclineControls(State, bViewerB) &&
                    State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile && !State.bBusy &&
                    !Client->SubmitAttachedDefenderDecline(BDecline) && !Client->SubmitAttachedDecline(State.AttachedDefenderDecline) &&
                    !Client->SubmitAttachedDefenderHold(Hold) && !Client->SubmitAttachedDecline(BDecline) &&
                    !Client->SubmitAttachedDefenderUnit(DefenderSelectionOffer) && NoOtherAnswer() && Posts == ExpectedPosts;
            };
            FString WrongRevision = AStop.Meta;
            if (!TestTrue(TEXT("B sees A's unanswered Fire Overwatch after refresh"),
                ReactionView(true) && Refresh(BStop) && ReactionView(true) &&
                WrongRevision.ReplaceInline(TEXT(R"("session_revision":223)"), TEXT(R"("session_revision":222)")) == 1 &&
                Client->BeginPlayerHandoff() && Hidden())) { return false; }
            Client->HandleExistingReply(200, WrongRevision, TEXT("session-test"));
            if (!TestTrue(TEXT("A must advance by seven visible events from A's own action view"),
                !State.bBusy && State.bHandoffPending && !State.Error.IsEmpty() && Hidden() &&
                Client->AttachedViews.FindRef(TEXT("player-a")) == ASelected)) { return false; }
            // Keep all three copies and the projection hash consistent. Only this
            // player's saved timing history and the peer's aliases distinguish them.
            FDelivery ReusedWindow = AStop, BorrowedReaction = AStop, ChangedCatalog = AStop;
            if (!TestTrue(TEXT("Prepare internally consistent reactions with the wrong alias history"),
                Inputs.ReplaceResult(ReusedWindow, DefenderReactionWindow(false),
                    TEXT("view-window-") + FString::ChrN(64, '7'), 8) &&
                Inputs.ReplaceResult(BorrowedReaction, DefenderReactionWindow(false), DefenderReactionWindow(true), 8) &&
                Inputs.ReplaceResult(ChangedCatalog, OverwatchRecord(false), TEXT("view-record-") + FString::ChrN(64, '1'), 3)))
            { return false; }
            for (const auto* Invalid : {&ReusedWindow, &BorrowedReaction, &ChangedCatalog})
            {
                Client->HandleExistingReply(200, Invalid->Meta, TEXT("session-test"));
                if (!TestTrue(TEXT("Keep the handoff private after a reused window, crossed window or replaced record"),
                    Reply(Invalid->View) && State.bHandoffPending && !State.Error.IsEmpty() && Hidden() &&
                    Client->AttachedViews.FindRef(TEXT("player-a")) == ASelected && !Client->PendingAttached &&
                    !Client->PendingCommand && Posts == ExpectedPosts)) { return false; }
            }
            Client->HandleExistingReply(200, AStop.Meta, TEXT("session-test"));
            if (!TestTrue(TEXT("Only A gets the free decline"), Reply(AStop.View) && ReactionView(false))) { return false; }
            const auto FirstReaction = State.AttachedDefenderDecline;
            if (!TestTrue(TEXT("Refresh invalidates A's decline even at the same revision"),
                Refresh(AStop) && ReactionView(false) && State.AttachedDefenderDecline != FirstReaction &&
                !Client->SubmitAttachedDefenderDecline(FirstReaction))) { return false; }
            const auto BeforeReturn = State.AttachedDefenderDecline;
            if (!TestTrue(TEXT("B cannot answer A's reaction"), Handoff(BStop) && ReactionView(true) &&
                !Client->SubmitAttachedDefenderDecline(BeforeReturn))) { return false; }
            if (Stop == EStage::DefenderOverwatch)
            {
                Client->Shutdown();
                return true;
            }
            if (!TestTrue(TEXT("A needs a fresh offer on handback"),
                Handoff(AStop) && ReactionView(false) && State.AttachedDefenderDecline != BeforeReturn &&
                !Client->SubmitAttachedDefenderDecline(BeforeReturn))) { return false; }

            const auto Decline = State.AttachedDefenderDecline;
            const auto AWatch = Client->AttachedViews.FindRef(TEXT("player-a"));
            const auto BWatch = Client->AttachedViews.FindRef(TEXT("player-b"));
            const auto HoldReceipt = Client->AttachedReceipt;
            if (!TestTrue(TEXT("A's offer belongs to A's own delivery after B's confirmed hold"),
                Decline && AWatch && BWatch && HoldReceipt && HoldReceipt->Stage == FinalStage &&
                HoldReceipt->HasDeathRoute() && HoldReceipt->DraughtChoice == EDraught::Pass &&
                HoldReceipt->Viewer == BWatch->Viewer && HoldReceipt->RequestId == BWatch->RequestId &&
                HoldReceipt->Revision == BWatch->Revision && HoldReceipt->Cursor == BWatch->Cursor &&
                HoldReceipt->ProjectionHash == BWatch->ProjectionHash && HoldReceipt->Expected == AWatch->Expected &&
                AWatch->DefenderDeclineOffer == Decline && !BWatch->DefenderDeclineOffer &&
                !Client->SubmitAttachedDefenderDecline(nullptr) &&
                !Client->SubmitAttachedDefenderDecline(MakeShared<FLiveCoreAttachedDecline>(*Decline)))) { return false; }
            Client->AttachedReceipt = SelectionReceipt;
            TestFalse(TEXT("Selecting the defender does not prove B held"), Client->SubmitAttachedDefenderDecline(Decline));
            auto WrongHold = MakeShared<FCheckpoint>(*HoldReceipt);
            Client->AttachedReceipt = WrongHold;
            WrongHold->ConfirmedFormIndex = 1;
            TestFalse(TEXT("Pall of Despair cannot authorize the decline"), Client->SubmitAttachedDefenderDecline(Decline));
            WrongHold->ConfirmedFormIndex = HoldReceipt->ConfirmedFormIndex;
            WrongHold->DraughtChoice = EDraught::Use;
            TestFalse(TEXT("No paid path"), Client->SubmitAttachedDefenderDecline(Decline));
            WrongHold->DraughtChoice = EDraught::Pass;
            WrongHold->Cursor = AWatch->Cursor;
            TestFalse(TEXT("B's hold must keep B's cursor"), Client->SubmitAttachedDefenderDecline(Decline));
            WrongHold->Cursor = BWatch->Cursor;
            WrongHold->ProjectionHash = AWatch->ProjectionHash;
            TestFalse(TEXT("B's hold must keep B's projection"), Client->SubmitAttachedDefenderDecline(Decline));
            WrongHold->ProjectionHash = BWatch->ProjectionHash;
            WrongHold->RequestId = AWatch->RequestId;
            TestFalse(TEXT("A's request cannot prove B's hold"), Client->SubmitAttachedDefenderDecline(Decline));
            Client->AttachedReceipt = HoldReceipt;
            Client->State.RequestId = BWatch->RequestId;
            TestFalse(TEXT("B's request cannot authorize A's decline"), Client->SubmitAttachedDefenderDecline(Decline));
            Client->State.RequestId = AWatch->RequestId;
            ++Client->State.ProjectionVersion;
            TestFalse(TEXT("A's button expires with its projection"), Client->SubmitAttachedDefenderDecline(Decline));
            --Client->State.ProjectionVersion;
            ++Client->State.SessionRevision;
            ++Client->State.ProjectionRevision;
            TestFalse(TEXT("A's issued revision is required"), Client->SubmitAttachedDefenderDecline(Decline));
            --Client->State.SessionRevision;
            --Client->State.ProjectionRevision;
            auto WrongDecline = MakeShared<FLiveCoreAttachedDecline>(*Decline);
            Client->State.AttachedDefenderDecline = WrongDecline;
            WrongDecline->UnitId = Placement.UnitId;
            TestFalse(TEXT("No substitution of A's group"), Client->SubmitAttachedDefenderDecline(WrongDecline));
            WrongDecline->UnitId = Decline->UnitId;
            WrongDecline->WindowId = DefenderReactionWindow(true);
            TestFalse(TEXT("No substitution of B's window"), Client->SubmitAttachedDefenderDecline(WrongDecline));
            Client->State.AttachedDefenderDecline = Decline;

            const auto SentDecline = [&]()
            {
                if (!Client->PendingCommand || Client->PendingCommand->AttachedDefenderDecline != Decline ||
                    !Client->PendingCommand->AttachedDeclineWindow.IsEmpty()) { return false; }
                const auto Submission = SentSubmission(*AWatch, TEXT("submit_parameterized_decision"));
                if (!Submission || Submission->Values.Num() != 2 ||
                    !Submission->GetStringField(TEXT("submission_kind")).Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))
                { return false; }
                const auto Payload = Submission->GetObjectField(TEXT("payload"));
                return Payload && Payload->Values.Num() == 1 &&
                    Payload->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive);
            };
            FDelivery AShooting, BShooting;
            const auto ShootingStage = EStage::DefenderShooting;
            const int32 BeforeDecline = State.AcceptedActionCount;
            CommandIds.Add(HoldId);
            if (!TestTrue(TEXT("One parameterized decline with A's request and no target or payment"),
                Inputs.Load(AShooting, false, ShootingStage, First) &&
                Inputs.Load(BShooting, true, ShootingStage, First) && Posts == ExpectedPosts &&
                Client->SubmitAttachedDefenderDecline(Decline) && State.bBusy && Hidden() && !Client->CanRefresh() &&
                !Client->CanBeginPlayerHandoff() && !Client->SubmitAttachedDefenderDecline(Decline) && Posts == ExpectedPosts + 1 &&
                SentDecline() && !CommandIds.Contains(Client->PendingCommand->Id))) { return false; }
            ++ExpectedPosts;
            const FString DeclineId = Client->PendingCommand->Id, DeclineBody = Client->PendingCommand->Body;
            if (Refuse == ERefusal::DefenderDecline)
            {
                if (!Reply(Refusal(*this, DeclineId, AStop, false), 422)) { return false; }
                Client->ReconcileUnknown();
                const bool bKnown = TestTrue(TEXT("A recorded refusal ends this response without a replay"),
                    State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted &&
                    State.LastHttpStatus == 422 && State.LastOutcomeCode == TEXT("rule_path_unsupported") &&
                    State.Error.Contains(TEXT("422")) && !State.Status.IsEmpty() && !State.bUnknown && !State.bCanReconcile &&
                    Hidden() && !State.bBusy && State.SessionRevision == RefusalRevision &&
                    State.AcceptedActionCount == BeforeDecline && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() &&
                    !Client->SubmitAttachedDefenderDecline(Decline) && Posts == ExpectedPosts);
                Client->Shutdown();
                return bKnown;
            }
            if (bRecover)
            {
                const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
                {
                    if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || State.bLastCommandHasOutcome ||
                        !Hidden() || Client->CanBeginPlayerHandoff() || Client->CanRefresh() ||
                        Client->SubmitAttachedDefenderDecline(Decline) || Posts != ExpectedPosts ||
                        State.AcceptedActionCount != BeforeDecline) { return false; }
                    Client->ReconcileUnknown();
                    ++ExpectedPosts;
                    return Posts == ExpectedPosts && SentDecline() && Client->PendingCommand->Id == DeclineId &&
                        Client->PendingCommand->Body.Equals(DeclineBody, ESearchCase::CaseSensitive);
                };
                const FString NoReceipt = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
                    "error":{"code":"rule_path_unsupported","message":"No recorded command."}})");
                const auto Request = CommandRequest(false, ShootingStage);
                FString Borrowed = AShooting.Meta, Retired = AShooting.Meta, Extra = AShooting.Meta, WrongActor = AShooting.Meta;
                if (!TestTrue(TEXT("Prepare crossed and stale Shooting identities and an unexpected eleventh event"),
                    Borrowed.ReplaceInline(*Request, *BWatch->RequestId, ESearchCase::CaseSensitive) == 1 &&
                    Retired.ReplaceInline(*Request, *ASelected->RequestId, ESearchCase::CaseSensitive) == 1 &&
                    Extra.ReplaceInline(TEXT(R"("session_revision":233)"), TEXT(R"("session_revision":234)")) == 1 &&
                    WrongActor.ReplaceInline(TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")")) == 1) ||
                    !TestTrue(TEXT("Recover a lost response with A's original ID and bytes"), Reconcile({}, 0)) ||
                    !TestTrue(TEXT("A bare 422 cannot settle this decline"), Reconcile(NoReceipt, 422)) ||
                    !TestTrue(TEXT("A refusal must start at A's request"), Reconcile(Refusal(*this, DeclineId, BStop, false), 422)) ||
                    !TestTrue(TEXT("No request from B"), Reconcile(Receipt(DeclineId, AStop.Meta, Borrowed, false))) ||
                    !TestTrue(TEXT("No recycled action request"), Reconcile(Receipt(DeclineId, AStop.Meta, Retired, false))) ||
                    !TestTrue(TEXT("Require ten visible events"), Reconcile(Receipt(DeclineId, AStop.Meta, Extra, false))) ||
                    !TestTrue(TEXT("Only B can be the actor"), Reconcile(Receipt(DeclineId, AStop.Meta, WrongActor, false))) ||
                    !TestTrue(TEXT("Require A's cursor"), Reconcile(Receipt(DeclineId, BStop.Meta, AShooting.Meta, false))) ||
                    !TestTrue(TEXT("B cannot settle A's decline"), Reconcile(Receipt(DeclineId, AStop.Meta, BShooting.Meta, false))) ||
                    !TestTrue(TEXT("Reject a finite operation"), Reconcile(Receipt(DeclineId, AStop.Meta, AShooting.Meta, true))) ||
                    !TestTrue(TEXT("The hold ID is retired"), Reconcile(Receipt(HoldId, AStop.Meta, AShooting.Meta, false))))
                { return false; }
            }
            if (AlteredStage == EStage::DefenderShooting)
            { return RejectWitnessTwice(DeclineId, AStop, AShooting); }
            if (!TestTrue(TEXT("One accepted decline retires A's offer before fetching the next view"),
                Reply(Receipt(DeclineId, AStop.Meta, AShooting.Meta, false)) && State.bLastCommandHasOutcome &&
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == BeforeDecline + 1 &&
                State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
                Client->PendingAttached->Stage == ShootingStage && Client->PendingAttached->Follows(AWatch->Stage) &&
                Client->PendingAttached->RequestId == CommandRequest(false, ShootingStage) && !Client->PendingAttached->DefenderDeclineOffer &&
                !Client->PendingAttached->DefenderEndOffer &&
                Client->PendingAttached->PriorRequests.Contains(AWatch->RequestId) &&
                Client->PendingAttached->HasPriorCursor(AWatch->Cursor) && !Client->SubmitAttachedDefenderDecline(Decline)))
            { return false; }
            if (bRecover)
            {
                if (!TestTrue(TEXT("A stale reaction after acceptance needs only a fresh GET"),
                    Reply(AStop.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                    !Client->SubmitAttachedDefenderDecline(Decline) && Client->CanRefresh() && Refresh(AShooting) && Posts == ExpectedPosts))
                { return false; }
            }
            else if (!Reply(AShooting.View)) { return false; }

            const auto DefenderShootingView = [&](bool bViewerB)
            {
                const auto Previous = bViewerB ? BWatch : AWatch;
                const auto After = Client->AttachedViews.FindRef(Previous->Viewer);
                const auto Prompt = State.SetupPrompt(true, false);
                Client->SubmitOption(TEXT("army-beta:defender"));
                Client->SubmitOption(TEXT("complete_shooting_phase"));
                return After && After->Stage == ShootingStage && After->Revision - Previous->Revision == 10 &&
                    After->RequestId == CommandRequest(bViewerB, ShootingStage) && After->PriorRequests.Contains(Previous->RequestId) &&
                    After->HasPriorCursor(Previous->Cursor) && After->PublicDigest == Previous->PublicDigest &&
                    After->Expected == Previous->Expected && After->DraughtChoice == EDraught::Pass &&
                    After->BindingWindow == Previous->BindingWindow && After->ShooterResult == Previous->ShooterResult &&
                    After->TimingAliases.FindRef(DefenderReactionWindow(bViewerB)) == FinalStage &&
                    !After->DefenderDeclineOffer && !After->DeclineOffer && !After->ShooterOffer &&
                    After->DefenderEndOffer == State.AttachedDefenderEnd &&
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderShooting &&
                    Prompt && Prompt->Title && Prompt->Detail &&
                    FString(Prompt->Title).Equals(TEXT("Shooting unit selection"), ESearchCase::CaseSensitive) &&
                    FString(Prompt->Detail).Contains(TEXT("Player B")) && FString(Prompt->Detail).Contains(TEXT("Be'lakor")) &&
                    FString(Prompt->Detail).Contains(TEXT("Complete Shooting Phase")) &&
                    State.Phase == TEXT("battle / shooting") && State.ViewerPlayerId == Previous->Viewer &&
                    State.SessionRevision == After->Revision && State.ProjectionRevision == After->Revision &&
                    SameBoard(State, Board, 2, 3) && NoAttacks(State) && DefenderEndControls(State, bViewerB) &&
                    State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile && !State.bBusy &&
                    !Client->SubmitAttachedDefenderDecline(Decline) && !Client->SubmitAttachedDefenderHold(Hold) &&
                    !Client->SubmitAttachedShooter(Shooter) && !Client->SubmitAttachedNormal(Normal) &&
                    NoOtherAnswer() && Posts == ExpectedPosts;
            };
            FString Short = BShooting.Meta;
            if (!TestTrue(TEXT("A sees B's unanswered Shooting selection after refresh"),
                DefenderShootingView(false) && Refresh(AShooting) && DefenderShootingView(false) &&
                Short.ReplaceInline(TEXT(R"("session_revision":208)"), TEXT(R"("session_revision":207)")) == 1 &&
                Client->BeginPlayerHandoff() && Hidden())) { return false; }
            Client->HandleExistingReply(200, Short, TEXT("session-test"));
            if (!TestTrue(TEXT("B must also advance ten visible events from B's own reaction"),
                !State.bBusy && State.bHandoffPending && !State.Error.IsEmpty() && Hidden() &&
                Client->AttachedViews.FindRef(TEXT("player-b")) == BWatch)) { return false; }
            FDelivery WrongShooter = BShooting;
            if (!TestTrue(TEXT("Reject a mismatched skip list before issuing B's End Shooting control"),
                Inputs.ReplaceResult(WrongShooter, TEXT(R"("skipped_unit_ids":["army-beta:defender"])"),
                    TEXT(R"("skipped_unit_ids":["attached-unit:army-alpha:guard"])"), 1) &&
                FinishHandoff(BShooting, {WrongShooter}) && DefenderShootingView(true))) { return false; }
            const auto FirstEnd = State.AttachedDefenderEnd;
            if (!TestTrue(TEXT("Refreshing B at the same revision replaces the offer"),
                Refresh(BShooting) && DefenderShootingView(true) && State.AttachedDefenderEnd != FirstEnd &&
                !Client->SubmitAttachedDefenderEnd(FirstEnd))) { return false; }
            const auto HandedEnd = State.AttachedDefenderEnd;
            if (!TestTrue(TEXT("A cannot skip B's shooter"),
                Handoff(AShooting) && DefenderShootingView(false) && !Client->SubmitAttachedDefenderEnd(HandedEnd)))
            { return false; }
            if (Stop == ShootingStage)
            {
                Client->Shutdown();
                return true;
            }
            if (!TestTrue(TEXT("B needs a fresh offer after handoff"),
                Stop == EStage::RoundTwoOrder && Handoff(BShooting) && DefenderShootingView(true) &&
                State.AttachedDefenderEnd != HandedEnd && !Client->SubmitAttachedDefenderEnd(HandedEnd)))
            { return false; }

            const auto End = State.AttachedDefenderEnd;
            const auto AShot = Client->AttachedViews.FindRef(TEXT("player-a"));
            const auto BShot = Client->AttachedViews.FindRef(TEXT("player-b"));
            const auto DeclineReceipt = Client->AttachedReceipt;
            if (!TestTrue(TEXT("A's decline proves progress while only B's own Shooting delivery can authorize the command"),
                End && AShot && BShot && DeclineReceipt && DeclineReceipt->Stage == ShootingStage &&
                DeclineReceipt->HasDeathRoute() && DeclineReceipt->DraughtChoice == EDraught::Pass &&
                DeclineReceipt->Viewer == AShot->Viewer && DeclineReceipt->RequestId == AShot->RequestId &&
                DeclineReceipt->Revision == AShot->Revision && DeclineReceipt->Cursor == AShot->Cursor &&
                DeclineReceipt->ProjectionHash == AShot->ProjectionHash && DeclineReceipt->Expected == BShot->Expected &&
                BShot->HasDeathRoute() && BShot->DefenderEndOffer == End && !AShot->DefenderEndOffer &&
                !Client->SubmitAttachedDefenderEnd(nullptr) &&
                !Client->SubmitAttachedDefenderEnd(MakeShared<FLiveCoreAttachedEnd>(*End)))) { return false; }
            Client->AttachedReceipt = HoldReceipt;
            TestFalse(TEXT("Holding the defender does not prove the decline"), Client->SubmitAttachedDefenderEnd(End));
            auto OtherDecline = MakeShared<FCheckpoint>(*DeclineReceipt);
            Client->AttachedReceipt = OtherDecline;
            OtherDecline->ConfirmedFormIndex = 1;
            TestFalse(TEXT("Pall of Despair cannot authorize End Shooting"), Client->SubmitAttachedDefenderEnd(End));
            OtherDecline->ConfirmedFormIndex = DeclineReceipt->ConfirmedFormIndex;
            OtherDecline->DraughtChoice = EDraught::Use;
            TestFalse(TEXT("The paid route is closed"), Client->SubmitAttachedDefenderEnd(End));
            OtherDecline->DraughtChoice = EDraught::Pass;
            OtherDecline->Cursor = BShot->Cursor;
            TestFalse(TEXT("A's decline requires A's cursor"), Client->SubmitAttachedDefenderEnd(End));
            OtherDecline->Cursor = AShot->Cursor;
            OtherDecline->ProjectionHash = BShot->ProjectionHash;
            TestFalse(TEXT("B's projection cannot prove A's decline"), Client->SubmitAttachedDefenderEnd(End));
            OtherDecline->ProjectionHash = AShot->ProjectionHash;
            OtherDecline->RequestId = BShot->RequestId;
            TestFalse(TEXT("The receipt retains A's request"), Client->SubmitAttachedDefenderEnd(End));
            Client->AttachedReceipt = DeclineReceipt;
            Client->State.RequestId = AShot->RequestId;
            TestFalse(TEXT("A's request cannot authorize B's choice"), Client->SubmitAttachedDefenderEnd(End));
            Client->State.RequestId = BShot->RequestId;
            ++Client->State.ProjectionVersion;
            TestFalse(TEXT("B's button expires with the projection"), Client->SubmitAttachedDefenderEnd(End));
            --Client->State.ProjectionVersion;
            ++Client->State.SessionRevision;
            ++Client->State.ProjectionRevision;
            TestFalse(TEXT("B must use the issued revision"), Client->SubmitAttachedDefenderEnd(End));
            --Client->State.SessionRevision;
            --Client->State.ProjectionRevision;
            auto WrongEnd = MakeShared<FLiveCoreAttachedEnd>(*End);
            Client->State.AttachedDefenderEnd = WrongEnd;
            WrongEnd->UnitId = Placement.UnitId;
            TestFalse(TEXT("Cannot skip A's attached unit"), Client->SubmitAttachedDefenderEnd(WrongEnd));
            WrongEnd->UnitId = End->UnitId;
            WrongEnd->OptionId = End->UnitId;
            TestFalse(TEXT("Cannot substitute the shooter selection"), Client->SubmitAttachedDefenderEnd(WrongEnd));
            Client->State.AttachedDefenderEnd = End;

            FDelivery ARoundTwo, BRoundTwo;
            const int32 BeforeEnd = State.AcceptedActionCount;
            CommandIds.Add(DeclineId);
            const auto SentEnd = [&]()
            {
                return Client->PendingCommand && Client->PendingCommand->AttachedDefenderEnd == End &&
                    !Client->PendingCommand->AttachedDefenderDecline && SentOption(*BShot, TEXT("complete_shooting_phase"));
            };
            if (!TestTrue(TEXT("Submit B's finite End Shooting once without a target or a skip payload"),
                Inputs.Load(ARoundTwo, false, Stop, First) &&
                Inputs.Load(BRoundTwo, true, Stop, First) && Posts == ExpectedPosts &&
                Client->SubmitAttachedDefenderEnd(State.AttachedDefenderEnd) && State.bBusy && Hidden() && !Client->CanRefresh() &&
                !Client->CanBeginPlayerHandoff() && !Client->SubmitAttachedDefenderEnd(End) && Posts == ExpectedPosts + 1 &&
                SentEnd() && !CommandIds.Contains(Client->PendingCommand->Id))) { return false; }
            ++ExpectedPosts;
            const FString EndId = Client->PendingCommand->Id, EndBody = Client->PendingCommand->Body;
            if (Refuse == ERefusal::DefenderEnd)
            {
                if (!Reply(Refusal(*this, EndId, BShooting), 422)) { return false; }
                Client->ReconcileUnknown();
                const bool bKnown = TestTrue(TEXT("A recorded 422 ends B's submission without a replay"),
                    State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted &&
                    State.LastHttpStatus == 422 && State.LastOutcomeCode == TEXT("rule_path_unsupported") &&
                    State.Error.Contains(TEXT("422")) && !State.Status.IsEmpty() && !State.bUnknown && !State.bCanReconcile &&
                    Hidden() && !State.bBusy && State.SessionRevision == RefusalRevision &&
                    State.AcceptedActionCount == BeforeEnd && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() &&
                    !Client->SubmitAttachedDefenderEnd(End) && Posts == ExpectedPosts);
                Client->Shutdown();
                return bKnown;
            }
            if (bRecover)
            {
                const auto Reconcile = [&](const FString& Bad, int32 Status = 200)
                {
                    if (!Reply(Bad, Status) || !State.bUnknown || !State.bCanReconcile || State.bLastCommandHasOutcome ||
                        !Hidden() || Client->CanBeginPlayerHandoff() || Client->CanRefresh() ||
                        Client->SubmitAttachedDefenderEnd(End) || Posts != ExpectedPosts ||
                        State.AcceptedActionCount != BeforeEnd) { return false; }
                    Client->ReconcileUnknown();
                    ++ExpectedPosts;
                    return Posts == ExpectedPosts && SentEnd() && Client->PendingCommand->Id == EndId &&
                        Client->PendingCommand->Body.Equals(EndBody, ESearchCase::CaseSensitive);
                };
                const FString NoReceipt = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
                    "error":{"code":"rule_path_unsupported","message":"No recorded command."}})");
                const auto Request = CommandRequest(true, Stop);
                FString Borrowed = BRoundTwo.Meta, Retired = BRoundTwo.Meta, Missing = BRoundTwo.Meta;
                FString WrongActor = BRoundTwo.Meta, WrongType = BRoundTwo.Meta, StaleCursor = BRoundTwo.Meta;
                if (!TestTrue(TEXT("Prepare wrong viewer, round, revision, decision and cursor receipts"),
                    Borrowed.ReplaceInline(*Request, *AShot->RequestId, ESearchCase::CaseSensitive) == 1 &&
                    !FirstOrderRequest.IsEmpty() && Retired.ReplaceInline(*Request, *FirstOrderRequest, ESearchCase::CaseSensitive) == 1 &&
                    Missing.ReplaceInline(TEXT(R"("session_revision":245)"), TEXT(R"("session_revision":244)")) == 1 &&
                    WrongActor.ReplaceInline(TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")")) == 1 &&
                    WrongType.ReplaceInline(TEXT("resolve_sequencing_order"), TEXT("select_faction_rule_battle_round_option")) == 1 &&
                    StaleCursor.ReplaceInline(*(FString::ChrN(63, '5') + TEXT("f")), *BWatch->Cursor, ESearchCase::CaseSensitive) == 1) ||
                    !TestTrue(TEXT("Recover a lost reply using B's original ID and bytes"), Reconcile({}, 0)) ||
                    !TestTrue(TEXT("A bare 422 cannot settle End Shooting"), Reconcile(NoReceipt, 422)) ||
                    !TestTrue(TEXT("A's cursor cannot start a refusal"), Reconcile(Refusal(*this, EndId, AShooting), 422)) ||
                    !TestTrue(TEXT("Reject A's request alias"), Reconcile(Receipt(EndId, BShooting.Meta, Borrowed, true))) ||
                    !TestTrue(TEXT("Do not reuse B's first order request"), Reconcile(Receipt(EndId, BShooting.Meta, Retired, true))) ||
                    !TestTrue(TEXT("B must see 37 events"), Reconcile(Receipt(EndId, BShooting.Meta, Missing, true))) ||
                    !TestTrue(TEXT("B must own the order"), Reconcile(Receipt(EndId, BShooting.Meta, WrongActor, true))) ||
                    !TestTrue(TEXT("A form choice cannot stand for the order"), Reconcile(Receipt(EndId, BShooting.Meta, WrongType, true))) ||
                    !TestTrue(TEXT("Reject a retired cursor"), Reconcile(Receipt(EndId, BShooting.Meta, StaleCursor, true))) ||
                    !TestTrue(TEXT("Require B's starting cursor"), Reconcile(Receipt(EndId, AShooting.Meta, BRoundTwo.Meta, true))) ||
                    !TestTrue(TEXT("A cannot settle B's command"), Reconcile(Receipt(EndId, BShooting.Meta, ARoundTwo.Meta, true))) ||
                    !TestTrue(TEXT("Require a finite operation"), Reconcile(Receipt(EndId, BShooting.Meta, BRoundTwo.Meta, false))) ||
                    !TestTrue(TEXT("The decline ID is retired"), Reconcile(Receipt(DeclineId, BShooting.Meta, BRoundTwo.Meta, true))))
                { return false; }
            }
            if (AlteredStage == EStage::RoundTwoOrder)
            { return RejectWitnessTwice(EndId, BShooting, BRoundTwo); }
            if (!TestTrue(TEXT("End Shooting retires B's offer before fetching round two"),
                Reply(Receipt(EndId, BShooting.Meta, BRoundTwo.Meta, true)) && State.bLastCommandHasOutcome &&
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == BeforeEnd + 1 &&
                State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
                Client->PendingAttached->Stage == Stop && Client->PendingAttached->Follows(BShot->Stage) &&
                Client->PendingAttached->RequestId == CommandRequest(true, Stop) && !Client->PendingAttached->DefenderEndOffer &&
                !Client->PendingAttached->Order && Client->PendingAttached->PriorRequests.Contains(BShot->RequestId) &&
                Client->PendingAttached->HasPriorCursor(BShot->Cursor) && !Client->SubmitAttachedDefenderEnd(End)))
            { return false; }
            if (bRecover)
            {
                if (!TestTrue(TEXT("A stale Shooting projection after acceptance needs only a new GET"),
                    Reply(BShooting.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                    !Client->SubmitAttachedDefenderEnd(End) && Client->CanRefresh() && Refresh(BRoundTwo) && Posts == ExpectedPosts))
                { return false; }
            }
            else if (!Reply(BRoundTwo.View)) { return false; }

            const auto RoundTwoView = [&](bool bViewerB)
            {
                const auto Previous = bViewerB ? BShot : AShot;
                const auto After = Client->AttachedViews.FindRef(Previous->Viewer);
                const auto Prompt = State.SetupPrompt(true, false);
                Client->SubmitOption(TEXT("complete_shooting_phase"));
                Client->SubmitOption(FirstOrder->CommanderId);
                Client->SubmitOption(FirstOrder->ShadowId);
                return After && After->Stage == Stop && After->Revision - Previous->Revision == (bViewerB ? 37 : 36) &&
                    After->RequestId == CommandRequest(bViewerB, Stop) && After->PriorRequests.Contains(Previous->RequestId) &&
                    After->HasPriorCursor(Previous->Cursor) && After->PublicDigest == Previous->PublicDigest &&
                    After->TimingAliases.FindRef(OrderWindow(bViewerB, EStage::Order)) == EStage::Order &&
                    After->TimingAliases.FindRef(DefenderReactionWindow(bViewerB)) == FinalStage &&
                    After->TimingAliases.FindRef(OrderWindow(bViewerB, Stop)) == Stop &&
                    !After->TimingAliases.Contains(OrderWindow(!bViewerB, Stop)) &&
                    After->Expected == Previous->Expected && After->DraughtChoice == EDraught::Pass &&
                    After->DraughtRequest == Previous->DraughtRequest && After->ShootingWindowId == Previous->ShootingWindowId &&
                    After->BindingWindow == Previous->BindingWindow && After->ShooterResult == Previous->ShooterResult &&
                    !After->DefenderEndOffer && After->Order == State.AttachedOrder && !After->FormOffer &&
                    After->First == First && After->RoundTwoFirst == EEffect::None &&
                    After->ConfirmedFormIndex == (bViewerB ? FormIndex : INDEX_NONE) &&
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedRoundTwoOrder &&
                    Prompt && Prompt->Title && Prompt->Detail &&
                    FString(Prompt->Title).Equals(TEXT("Round 2 effect order"), ESearchCase::CaseSensitive) &&
                    FString(Prompt->Detail).Contains(TEXT("Player A's turn")) &&
                    FString(Prompt->Detail).Contains(TEXT("Player B")) && FString(Prompt->Detail).Contains(TEXT("Strategic Commander")) &&
                    FString(Prompt->Detail).Contains(TEXT("Shadow Form")) && State.Phase == TEXT("battle / command") &&
                    State.ViewerPlayerId == Previous->Viewer && State.SessionRevision == After->Revision &&
                    State.ProjectionRevision == After->Revision && SameBoard(State, Board, 2, 3) && NoAttacks(State) &&
                    RoundTwoControls(State, bViewerB, Stop) && State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile && !State.bBusy &&
                    !Client->SubmitAttachedDefenderEnd(End) && !Client->SubmitAttachedDefenderDecline(Decline) &&
                    !Client->SubmitAttachedOrder(FirstOrder, First) && !Client->SubmitAttachedOrder(State.AttachedOrder, EEffect::None) &&
                    !Client->SubmitAttachedForm(FirstForms, FormIndex) && NoOtherAnswer() && Posts == ExpectedPosts;
            };
            const auto UnrefreshedOrder = State.AttachedOrder;
            if (!TestTrue(TEXT("The new order replaces both round one's offer and an earlier delivery of round two"),
                RoundTwoView(true) && UnrefreshedOrder->CommanderId != FirstOrder->CommanderId &&
                UnrefreshedOrder->ShadowId == FirstOrder->ShadowId && Refresh(BRoundTwo) && RoundTwoView(true) &&
                State.AttachedOrder != UnrefreshedOrder && !Client->SubmitAttachedOrder(UnrefreshedOrder, EEffect::Shadow)))
            { return false; }
            // Exercise all four observation histories for A. A may miss the order, the form, both or neither.
            const bool bASeesOrder = Again == EEffect::None || Again == EEffect::Commander;
            const bool bASeesForm = NextForm == 0;
            if (bASeesOrder)
            {
                const auto HandedOrder = State.AttachedOrder;
                FString ExtraEvent = ARoundTwo.Meta;
                if (!TestTrue(TEXT("Hide the new order during handoff"),
                    ExtraEvent.ReplaceInline(TEXT(R"("session_revision":269)"), TEXT(R"("session_revision":270)")) == 1 &&
                    Client->BeginPlayerHandoff() && Hidden())) { return false; }
                Client->HandleExistingReply(200, ExtraEvent, TEXT("session-test"));
                if (!TestTrue(TEXT("A must see 36 events from A's own Shooting view"),
                    !State.bBusy && State.bHandoffPending && !State.Error.IsEmpty() && Hidden() &&
                    Client->AttachedViews.FindRef(TEXT("player-a")) == AShot)) { return false; }
                FDelivery ReusedOrder = ARoundTwo, CrossedOrder = ARoundTwo, ReusedWatch = ARoundTwo, ChangedTurn = ARoundTwo;
                const FString AWindowId = OrderWindow(false, Stop);
                if (!TestTrue(TEXT("Recompute all hashes for substituted windows and a changed objective witness"),
                    Inputs.ReplaceResult(ReusedOrder, AWindowId, OrderWindow(false, EStage::Order), 3) &&
                    Inputs.ReplaceResult(CrossedOrder, AWindowId, OrderWindow(true, Stop), 3) &&
                    Inputs.ReplaceResult(ReusedWatch, AWindowId, DefenderReactionWindow(false), 3) &&
                    Inputs.ReplaceResult(ChangedTurn, GuardMarker, OtherMarker, 3)) ||
                    !TestTrue(TEXT("Reject stale and crossed windows and retire the handed order"),
                        FinishHandoff(ARoundTwo, {ReusedOrder, CrossedOrder, ReusedWatch, ChangedTurn}) && RoundTwoView(false) &&
                        !Client->SubmitAttachedOrder(HandedOrder, EEffect::Shadow) &&
                        Refresh(ARoundTwo) && RoundTwoView(false) && Handoff(BRoundTwo) && RoundTwoView(true) &&
                        State.AttachedOrder != HandedOrder && !Client->SubmitAttachedOrder(HandedOrder, EEffect::Commander)))
                { return false; }
            }
            if (Again == EEffect::None)
            {
                Client->Shutdown();
                return true;
            }
            CommandIds.Add(EndId);
            const auto SecondOrder = State.AttachedOrder;
            TSharedPtr<const FLiveCoreAttachedForms> SecondForms;
            const bool bCommanderAgain = Again == EEffect::Commander;
            for (const bool bChoosingForm : {false, true})
            {
                const EStage FromStage = bChoosingForm ? EStage::RoundTwoForm : EStage::RoundTwoOrder;
                const EStage ToStage = bChoosingForm ? EStage::RoundTwoMovement : EStage::RoundTwoForm;
                const auto Acting = Client->AttachedViews.FindRef(TEXT("player-b"));
                const auto Observing = Client->AttachedViews.FindRef(TEXT("player-a"));
                const auto Proof = Client->AttachedReceipt;
                if (!TestTrue(TEXT("B's receipt, requests and window authorize these choices independently of round one"),
                    Acting && Observing && Proof && Proof->Stage == FromStage && Acting->Stage == FromStage &&
                    Proof->Viewer == Acting->Viewer && Proof->Revision == Acting->Revision && Proof->Cursor == Acting->Cursor &&
                    Proof->ProjectionHash == Acting->ProjectionHash && Proof->RequestId == Acting->RequestId &&
                    Proof->First == First && Proof->ConfirmedFormIndex == FormIndex && Proof->HasDeathRoute() &&
                    Proof->RoundTwoFirst == (bChoosingForm ? Again : EEffect::None) &&
                    Acting->TimingAliases.FindRef(OrderWindow(true, Stop)) == Stop && RoundTwoControls(State, true, FromStage) &&
                    !Client->SubmitAttachedOrder(nullptr, Again) && !Client->SubmitAttachedForm(nullptr, NextForm)))
                { return false; }
                if (bChoosingForm)
                {
                    SecondForms = State.AttachedForms;
                    if (!TestTrue(TEXT("Repeated labels and IDs do not revive any retired buttons"),
                        SecondForms != FirstForms && SecondForms->Choices.IsValidIndex(NextForm) && FirstForms->Choices.IsValidIndex(NextForm) &&
                        SecondForms->Choices[NextForm].Id == FirstForms->Choices[NextForm].Id &&
                        !Client->SubmitAttachedForm(FirstForms, NextForm) &&
                        !Client->SubmitAttachedForm(MakeShared<FLiveCoreAttachedForms>(*SecondForms), NextForm) &&
                        !Client->SubmitAttachedForm(SecondForms, INDEX_NONE) && !Client->SubmitAttachedForm(SecondForms, 3) &&
                        !Client->SubmitAttachedOrder(SecondOrder, Again))) { return false; }
                }
                else if (!TestTrue(TEXT("A copied order is not a current delivery"),
                    !Client->SubmitAttachedOrder(MakeShared<FLiveCoreAttachedOrder>(*SecondOrder), Again))) { return false; }
                const auto SubmitRoundChoice = [&]()
                {
                    return bChoosingForm ? Client->SubmitAttachedForm(SecondForms, NextForm) :
                        Client->SubmitAttachedOrder(SecondOrder, Again);
                };
                const FString ChosenId = bChoosingForm ? SecondForms->Choices[NextForm].Id :
                    bCommanderAgain ? SecondOrder->CommanderId : SecondOrder->ShadowId;
                Client->SubmitOption(ChosenId);
                auto ChangedProof = MakeShared<FCheckpoint>(*Proof);
                Client->AttachedReceipt = ChangedProof;
                ChangedProof->Cursor = Observing->Cursor;
                TestFalse(TEXT("Never borrow A's cursor for B's choice"), SubmitRoundChoice());
                ChangedProof->Cursor = Proof->Cursor;
                ChangedProof->ConfirmedFormIndex = 1;
                TestFalse(TEXT("Require the original free route"), SubmitRoundChoice());
                ChangedProof->ConfirmedFormIndex = FormIndex;
                if (bChoosingForm)
                {
                    ChangedProof->RoundTwoFirst = bCommanderAgain ? EEffect::Shadow : EEffect::Commander;
                    TestFalse(TEXT("The form requires the accepted second order"), SubmitRoundChoice());
                }
                Client->AttachedReceipt = Proof;
                Client->State.RequestId = Observing->RequestId;
                TestFalse(TEXT("Only B's current request may be submitted"), SubmitRoundChoice());
                Client->State.RequestId = Acting->RequestId;
                ++Client->State.ProjectionVersion;
                TestFalse(TEXT("A round-two button expires with its projection"), SubmitRoundChoice());
                --Client->State.ProjectionVersion;
                ++Client->State.SessionRevision;
                ++Client->State.ProjectionRevision;
                TestFalse(TEXT("B cannot submit against a new revision"), SubmitRoundChoice());
                --Client->State.SessionRevision;
                --Client->State.ProjectionRevision;

                FDelivery AResult, BResult;
                const int32 ActionsBeforeChoice = State.AcceptedActionCount;
                const auto SentRoundChoice = [&]()
                {
                    return Client->PendingCommand && SentOption(*Acting, ChosenId) &&
                        Client->PendingCommand->FirstEffect == (bChoosingForm ? EEffect::None : Again) &&
                        Client->PendingCommand->AttachedFormId == (bChoosingForm ? ChosenId : FString());
                };
                if (!TestTrue(TEXT("Submit the exact finite option once with B's viewer and revision"),
                    Inputs.LoadRoundTwo(AResult, false, ToStage, First, Again) &&
                    Inputs.LoadRoundTwo(BResult, true, ToStage, First, Again) &&
                    !Client->PendingCommand && Posts == ExpectedPosts && SubmitRoundChoice() && State.bBusy && Hidden() &&
                    !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && !SubmitRoundChoice() &&
                    !Client->SubmitAttachedOrder(SecondOrder, bCommanderAgain ? EEffect::Shadow : EEffect::Commander) &&
                    !Client->SubmitAttachedForm(SecondForms, (NextForm + 1) % 3) && Posts == ExpectedPosts + 1 &&
                    SentRoundChoice() && !CommandIds.Contains(Client->PendingCommand->Id))) { return false; }
                ++ExpectedPosts;
                const FString ChoiceId = Client->PendingCommand->Id, ChoiceBody = Client->PendingCommand->Body;
                CommandIds.Add(ChoiceId);
                if (Refuse == (bChoosingForm ? ERefusal::RoundTwoForm : ERefusal::RoundTwoOrder))
                {
                    if (!Reply(Refusal(*this, ChoiceId, BRoundTwo), 422)) { return false; }
                    Client->ReconcileUnknown();
                    const bool bSettled = TestTrue(TEXT("A bound refusal ends only this choice and cannot be replayed"),
                        State.bLastCommandHasOutcome && State.bLastCommandCommitted && !State.bLastCommandAccepted &&
                        State.LastHttpStatus == 422 && State.LastOutcomeCode == TEXT("rule_path_unsupported") &&
                        State.Error.Contains(TEXT("422")) && !State.Status.IsEmpty() && !State.bUnknown && !State.bCanReconcile &&
                        !State.bBusy && Hidden() && State.SessionRevision == RefusalRevision &&
                        State.AcceptedActionCount == ActionsBeforeChoice && !Client->CanRefresh() &&
                        !Client->CanBeginPlayerHandoff() && !SubmitRoundChoice() && Posts == ExpectedPosts);
                    Client->Shutdown();
                    return bSettled;
                }
                if (bRecover)
                {
                    const auto RecoverChoice = [&](const FString& Response, int32 HttpStatus = 200)
                    {
                        if (!Reply(Response, HttpStatus) || State.bLastCommandHasOutcome || !State.bUnknown || !State.bCanReconcile ||
                            !Hidden() || Client->CanBeginPlayerHandoff() || Client->CanRefresh() || SubmitRoundChoice() ||
                            Posts != ExpectedPosts || State.AcceptedActionCount != ActionsBeforeChoice) { return false; }
                        Client->ReconcileUnknown();
                        ++ExpectedPosts;
                        return Posts == ExpectedPosts && SentRoundChoice() && Client->PendingCommand->Id == ChoiceId &&
                            Client->PendingCommand->Body.Equals(ChoiceBody, ESearchCase::CaseSensitive);
                    };
                    FString WrongCount = BResult.Meta, OldRequest = BResult.Meta, OldCursor = BResult.Meta, Crossed = BResult.Meta;
                    const auto BRequest = CommandRequest(true, ToStage);
                    const int32 BRevision = bChoosingForm ? 279 : bCommanderAgain ? 249 : 248;
                    const FString BCursor = FString::ChrN(63, '5') + (bChoosingForm ? TEXT("9") : TEXT("7"));
                    if (!TestTrue(TEXT("Prepare a wrong visible event count and retired identities"),
                        WrongCount.ReplaceInline(*FString::Printf(TEXT(R"("session_revision":%d)"), BRevision),
                            *FString::Printf(TEXT(R"("session_revision":%d)"), BRevision - 1)) == 1 &&
                        OldRequest.ReplaceInline(*BRequest, *(bChoosingForm ? FirstBMovement->RequestId : FirstFormRequest)) == 1 &&
                        OldCursor.ReplaceInline(*BCursor, *BShot->Cursor) == 1 &&
                        Crossed.ReplaceInline(*BRequest, *Observing->RequestId) == 1) ||
                        !TestTrue(TEXT("A lost response retains B's exact command"), RecoverChoice({}, 0)) ||
                        !TestTrue(TEXT("An unbound 422 remains uncertain"), RecoverChoice(TEXT("{}"), 422)) ||
                        !TestTrue(TEXT("Reject the old command ID"), RecoverChoice(Receipt(EndId, BRoundTwo.Meta, BResult.Meta, true))) ||
                        !TestTrue(TEXT("Require B's own receipt"), RecoverChoice(Receipt(ChoiceId, BRoundTwo.Meta, AResult.Meta, true))) ||
                        !TestTrue(TEXT("Require a finite option"), RecoverChoice(Receipt(ChoiceId, BRoundTwo.Meta, BResult.Meta, false))) ||
                        !TestTrue(TEXT("Check B's event count"), RecoverChoice(Receipt(ChoiceId, BRoundTwo.Meta, WrongCount, true))) ||
                        !TestTrue(TEXT("Reject the first round request"), RecoverChoice(Receipt(ChoiceId, BRoundTwo.Meta, OldRequest, true))) ||
                        !TestTrue(TEXT("Reject the retired cursor"), RecoverChoice(Receipt(ChoiceId, BRoundTwo.Meta, OldCursor, true))) ||
                        !TestTrue(TEXT("Reject A's request"), RecoverChoice(Receipt(ChoiceId, BRoundTwo.Meta, Crossed, true))))
                    { return false; }
                }
                if (AlteredStage == ToStage) { return RejectWitnessTwice(ChoiceId, BRoundTwo, BResult); }
                if (!TestTrue(TEXT("Commit only B's chosen action before fetching a new projection"),
                    Reply(Receipt(ChoiceId, BRoundTwo.Meta, BResult.Meta, true)) && State.bLastCommandHasOutcome &&
                    State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == ActionsBeforeChoice + 1 &&
                    State.bBusy && Hidden() && !Client->PendingCommand && Client->PendingAttached &&
                    Client->PendingAttached->Stage == ToStage && Client->PendingAttached->Follows(FromStage) &&
                    Client->PendingAttached->First == First && Client->PendingAttached->ConfirmedFormIndex == FormIndex &&
                    Client->PendingAttached->RoundTwoFirst == Again && !Client->PendingAttached->Order &&
                    !Client->PendingAttached->FormOffer && Client->PendingAttached->PriorRequests.Contains(Acting->RequestId) &&
                    Client->PendingAttached->PriorCursors.Contains(Acting->Cursor) && !SubmitRoundChoice())) { return false; }
                if (bRecover)
                {
                    if (!TestTrue(TEXT("A failed read after commitment needs only a new GET"),
                        Reply(BRoundTwo.View) && !State.Error.IsEmpty() && Hidden() && !Client->CanBeginPlayerHandoff() &&
                        !SubmitRoundChoice() && Client->CanRefresh() && Refresh(BResult) && Posts == ExpectedPosts)) { return false; }
                }
                else if (!Reply(BResult.View)) { return false; }
                const auto SecondResultView = [&](bool bViewerB)
                {
                    const auto Previous = bViewerB ? Acting : Observing;
                    const auto After = Client->AttachedViews.FindRef(Previous->Viewer);
                    const auto Prompt = State.SetupPrompt(true, false);
                    const int32 ExpectedRevision = bChoosingForm ? (bViewerB ? 279 : 304) :
                        bCommanderAgain ? (bViewerB ? 249 : 273) : (bViewerB ? 248 : 272);
                    Client->SubmitOption(Placement.UnitId);
                    Client->SubmitOption(ChosenId);
                    return After && After->Stage == ToStage && After->Revision == ExpectedRevision &&
                        After->RequestId == CommandRequest(bViewerB, ToStage) && After->PriorRequests.Contains(Previous->RequestId) &&
                        After->PriorCursors.Contains(Previous->Cursor) && After->PublicDigest == Previous->PublicDigest &&
                        After->TimingAliases.FindRef(OrderWindow(bViewerB, EStage::Order)) == EStage::Order &&
                        After->TimingAliases.Contains(OrderWindow(bViewerB, Stop)) == (bViewerB || bASeesOrder) &&
                        !After->TimingAliases.Contains(OrderWindow(!bViewerB, Stop)) &&
                        After->PriorRequests.Contains(CommandRequest(bViewerB, Stop)) == (bViewerB || bASeesOrder) &&
                        After->PriorRequests.Contains(CommandRequest(bViewerB, EStage::RoundTwoForm)) ==
                            (bChoosingForm && (bViewerB || bASeesForm)) &&
                        After->Expected == Previous->Expected && After->DraughtChoice == EDraught::Pass &&
                        After->DraughtRequest == Previous->DraughtRequest && After->BindingWindow == Previous->BindingWindow &&
                        After->First == First && After->ConfirmedFormIndex == (bViewerB ? FormIndex : INDEX_NONE) &&
                        After->RoundTwoFirst == Again && !After->Order && !After->UnitOffer && After->FormOffer == State.AttachedForms &&
                        State.DecisionPresentation == (bChoosingForm ? ELiveCoreDecisionPresentation::AttachedRoundTwoMovement :
                            ELiveCoreDecisionPresentation::AttachedRoundTwoForm) &&
                        Prompt && Prompt->Title && Prompt->Detail &&
                        FString(Prompt->Title).Equals(bChoosingForm ? TEXT("Round 2 Movement") : TEXT("Round 2 Shadow Form"),
                            ESearchCase::CaseSensitive) &&
                        FString(Prompt->Detail).Contains(bChoosingForm ? TEXT("Player A") : TEXT("Player B")) &&
                        (bChoosingForm || FString(Prompt->Detail).Contains(TEXT("Player A's turn"))) &&
                        State.Phase == (bChoosingForm ? TEXT("battle / movement") : TEXT("battle / command")) &&
                        State.SessionRevision == After->Revision && State.ProjectionRevision == After->Revision &&
                        SameBoard(State, Board, bChoosingForm ? 3 : 2, bChoosingForm ? 5 : bCommanderAgain ? 4 : 3) &&
                        NoAttacks(State) && RoundTwoControls(State, bViewerB, ToStage) && State.Error.IsEmpty() &&
                        !State.bUnknown && !State.bCanReconcile && !State.bBusy && !SubmitRoundChoice() &&
                        !Client->SubmitAttachedOrder(SecondOrder, Again) && !Client->SubmitAttachedForm(FirstForms, NextForm) &&
                        !Client->SubmitAttachedUnit(FirstUnit) && !Client->SubmitAttachedUnit(State.AttachedUnit) &&
                        NoOtherAnswer() && Posts == ExpectedPosts;
                };
                const auto BeforeRefresh = State.AttachedForms;
                if (!TestTrue(TEXT("Refresh B's result without reviving a previous order, form or Movement button"),
                    SecondResultView(true) && Refresh(BResult) && SecondResultView(true) &&
                    (bChoosingForm || (BeforeRefresh && State.AttachedForms != BeforeRefresh)) &&
                    !Client->SubmitAttachedForm(BeforeRefresh, NextForm))) { return false; }
                if (bChoosingForm || bASeesForm)
                {
                    const auto HandedForms = State.AttachedForms;
                    FString ShortHistory = AResult.Meta;
                    const int32 ARevision = bChoosingForm ? 304 : bCommanderAgain ? 273 : 272;
                    if (!TestTrue(TEXT("Omit one event from A's next view"),
                        ShortHistory.ReplaceInline(*FString::Printf(TEXT(R"("session_revision":%d)"), ARevision),
                            *FString::Printf(TEXT(R"("session_revision":%d)"), ARevision - 1)) == 1 &&
                        Client->BeginPlayerHandoff() && Hidden())) { return false; }
                    Client->HandleExistingReply(200, ShortHistory, TEXT("session-test"));
                    if (!TestTrue(TEXT("A needs every visible event since A's own last visit"),
                        !State.bBusy && State.bHandoffPending && !State.Error.IsEmpty() && Hidden() &&
                        Client->AttachedViews.FindRef(TEXT("player-a")) == Observing)) { return false; }
                    FDelivery AlteredTurn = AResult, AlteredPoints = AResult;
                    if (!TestTrue(TEXT("Change the points and the historical witnesses with valid hashes"),
                        Inputs.ReplaceResult(AlteredTurn, GuardMarker, OtherMarker, 3) &&
                        Inputs.ReplaceResult(AlteredPoints, bChoosingForm ? TEXT(R"("command_points":5)") :
                            bCommanderAgain ? TEXT(R"("command_points":4)") : TEXT(R"("command_points":3)"),
                            TEXT(R"("command_points":0)"), 1)) ||
                        !TestTrue(TEXT("A gets a private read-only result even after missing B's choices"),
                            FinishHandoff(AResult, {AlteredTurn, AlteredPoints}) && SecondResultView(false) &&
                            !Client->SubmitAttachedForm(HandedForms, NextForm) && Refresh(AResult) && SecondResultView(false)) ||
                        !TestTrue(TEXT("Returning to B requires a new form delivery or leaves Movement unanswered"),
                            Handoff(BResult) && SecondResultView(true) && (bChoosingForm || State.AttachedForms != HandedForms) &&
                            !Client->SubmitAttachedForm(HandedForms, NextForm))) { return false; }
                }
                BRoundTwo = MoveTemp(BResult);
            }
            Client->Shutdown();
            return true;
        };
        return CheckDefenderMovementAndReaction();
    };
    for (const auto Choice : {EDraught::Pass, EDraught::Use})
    {
        if (!RunCase(Choice, false, false, true) || !RunCase(Choice, true, false, true) ||
            !RunCase(Choice, false, true, true)) { return false; }
    }
    for (const bool bShadowFirst : {false, true})
    {
        // Pall of Despair and the opposite route's form retain the prior read-only stop.
        for (const int32 OtherForm : {1, bShadowFirst ? 0 : 2})
        {
            if (!RunCase(EDraught::Pass, bShadowFirst, false, true, true, ERefusal::None, EStage::DefenderMovement, OtherForm))
            { return false; }
        }
    }
    for (const bool bChangePoseToken : {false, true})
    {
        if (!RunCase(EDraught::Pass, false, false, true, true, ERefusal::None,
                EStage::DefenderMovement, INDEX_NONE, EStage::DefenderMovement, EEffect::None, INDEX_NONE, bChangePoseToken))
        { return false; }
    }
    if (!RunCase(EDraught::Pass, false, false, true, true, ERefusal::None, EStage::DefenderOverwatch, INDEX_NONE, EStage::DefenderAction))
    { return false; }
    // On these two routes B last saw Draught or the shooter, never the type.
    if (!RunCase(EDraught::Pass, false, true, false) || !RunCase(EDraught::Pass, true, false, false)) { return false; }
    if (!RunCase(EDraught::Pass, false, false, true, true, ERefusal::WarpSurge) ||
        !RunCase(EDraught::Pass, false, false, true, true, ERefusal::BindingShadow) ||
        !RunCase(EDraught::Pass, false, false, true, true, ERefusal::DeathDenied)) { return false; }
    for (const auto Stop : {EStage::DefenderOverwatch, EStage::DefenderShooting, EStage::RoundTwoOrder})
    {
        if (!RunCase(EDraught::Pass, false, false, true, true, ERefusal::None, Stop) ||
            !RunCase(EDraught::Pass, true, false, false, true, ERefusal::None, Stop)) { return false; }
    }
    if (!RunCase(EDraught::Pass, false, false, true, true, ERefusal::DefenderUnit, EStage::DefenderOverwatch) ||
        !RunCase(EDraught::Pass, false, false, true, true, ERefusal::DefenderHold, EStage::DefenderOverwatch) ||
        !RunCase(EDraught::Pass, false, false, true, true, ERefusal::DefenderDecline, EStage::DefenderShooting) ||
        !RunCase(EDraught::Pass, false, false, true, true, ERefusal::DefenderEnd, EStage::RoundTwoOrder) ||
        !RunCase(EDraught::Pass, false, false, true, true, ERefusal::None, EStage::RoundTwoOrder, INDEX_NONE, EStage::RoundTwoOrder) ||
        !RunCase(EDraught::Pass, false, false, true, true, ERefusal::None, EStage::DefenderShooting, INDEX_NONE, EStage::DefenderShooting))
    { return false; }
    for (const bool bFirstShadow : {false, true})
    for (const auto SecondEffect : {EEffect::Commander, EEffect::Shadow})
    for (const int32 SecondFormIndex : {0, 1, 2})
    {
        if (!RunCase(EDraught::Pass, bFirstShadow, false, true, true, ERefusal::None,
            EStage::RoundTwoOrder, INDEX_NONE, EStage::Deployment, SecondEffect, SecondFormIndex)) { return false; }
    }
    for (const auto RefusedChoice : {ERefusal::RoundTwoOrder, ERefusal::RoundTwoForm})
    {
        if (!RunCase(EDraught::Pass, false, false, true, true, RefusedChoice,
            EStage::RoundTwoOrder, INDEX_NONE, EStage::Deployment, EEffect::Shadow, 1)) { return false; }
    }
    for (const auto AlteredResult : {EStage::RoundTwoForm, EStage::RoundTwoMovement})
    {
        if (!RunCase(EDraught::Pass, false, false, true, true, ERefusal::None,
            EStage::RoundTwoOrder, INDEX_NONE, AlteredResult, EEffect::Commander, 2)) { return false; }
    }
    // B can miss all of A's offers after Draught, or only the type and Charge.
    if (!RunCase(EDraught::Pass, false, true, false, false) || !RunCase(EDraught::Pass, false, false, false, false))
    { return false; }
    AddInfo(FString::Printf(TEXT("Draught sessions %d. Rejected views in Charge %d, Fight %d, Command %d."),
        Sessions, ChargeRejections, FightRejections, CommandRejections));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495PromptTest,
    "Warhammer.LiveCore.Unit.Attached495.Prompt", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495PromptTest::RunTest(const FString&)
{
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionRevision = State.ProjectionRevision = 1;
    State.ViewerPlayerId = TEXT("player-a");
    State.DecisionPresentation = ELiveCoreDecisionPresentation::AttachedDeployment;
    State.AttachedDeployment = MakeShared<FLiveCoreAttachedDeployment>(FLiveCoreAttachedDeployment{1, 10});
    const auto Actor = State.SetupPrompt(true, false);
    TestTrue(TEXT("A sees both base counts"), Actor && FString(Actor->Detail).Contains(TEXT("1 oval")) &&
        FString(Actor->Detail).Contains(TEXT("10 circular")));
    State.SessionRevision = 2;
    TestFalse(TEXT("Stale inspection"), State.SetupPrompt(true, false).IsSet());
    State.SessionRevision = 1;
    State.bHandoffPending = true;
    TestFalse(TEXT("Handoff conceals the inspection"), State.SetupPrompt(true, false).IsSet());
    State.bHandoffPending = false;
    State.ViewerPlayerId = TEXT("spectator");
    TestFalse(TEXT("No observer prompt"), State.SetupPrompt(true, false).IsSet());
    State.ViewerPlayerId = TEXT("player-b");
    TestFalse(TEXT("B cannot use A's summary"), State.SetupPrompt(true, false).IsSet());
    State.AttachedDeployment.Reset();
    const auto Waiting = State.SetupPrompt(true, false);
    TestTrue(TEXT("B waits without proposal detail"), Waiting && FString(Waiting->Title).Contains(TEXT("Waiting")) &&
        !FString(Waiting->Detail).Contains(TEXT("oval")) && !FString(Waiting->Detail).Contains(TEXT("circular")));
    State.ViewerPlayerId = TEXT("player-a");
    TestFalse(TEXT("Missing actor summary"), State.SetupPrompt(true, false).IsSet());
    State.AttachedDeployment = MakeShared<FLiveCoreAttachedDeployment>(FLiveCoreAttachedDeployment{1, 10});
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestFalse(TEXT("Invalidation erases the inspection"), State.AttachedDeployment.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495RetryTest,
    "Warhammer.LiveCore.Unit.Attached495.FailedHandoffRetry", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495RetryTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A, B;
    if (!A.Load() || !B.Load(true)) { AddError(TEXT("Cannot construct the two player views.")); return false; }
    // B's new form replaces the order delivery. A cannot borrow either
    // retired alias after B refreshes, even if B's receipt is no longer shown.
    {
        const auto Decode = [](const FString& Body, const FString& Viewer, FCheckpoint& Out)
        {
            TSharedPtr<FJsonObject> Header;
            Wire::FReadError Failure;
            return Wire::ParseObject(Body, Header, Failure) && ReadMetadata(Header, Viewer, Out);
        };
        FCheckpoint OrderB, FormB, RefreshedB, FormA;
        const FString BForm = Metadata(true, EStage::Form);
        if (!TestTrue(TEXT("Bind B's order, form and refresh separately from A's form"),
            Decode(Metadata(true, EStage::Order), B.Checkpoint.Viewer, OrderB) &&
            Decode(BForm, B.Checkpoint.Viewer, FormB) && FormB.BindHistory(OrderB) &&
            Decode(BForm, B.Checkpoint.Viewer, RefreshedB) && RefreshedB.BindHistory(FormB) &&
            Decode(Metadata(false, EStage::Form), A.Checkpoint.Viewer, FormA))) { return false; }
        auto Reused = FormB;
        Reused.Cursor = OrderB.RequestId;
        TestFalse(TEXT("B's own receipt cannot consume B's retired request as a cursor"), Reused.BindHistory(OrderB));
        auto Session = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Session->AttachedViews.Add(RefreshedB.Viewer, MakeShared<FCheckpoint>(RefreshedB));
        TestFalse(TEXT("A's own form aliases remain distinct"), Session->ConflictsWithOtherViewer(FormA));
        auto Crossed = FormA;
        Crossed.Cursor = OrderB.Cursor;
        TestTrue(TEXT("A cannot reuse B's retired order cursor"), Session->ConflictsWithOtherViewer(Crossed));
        Crossed.Cursor = OrderB.Cursor.ToUpper();
        TestFalse(TEXT("Opaque cursors are case-sensitive"), Session->ConflictsWithOtherViewer(Crossed));
        Crossed = FormA;
        Crossed.RequestId = OrderB.RequestId;
        TestTrue(TEXT("A cannot reuse B's retired order request"), Session->ConflictsWithOtherViewer(Crossed));
        Crossed = FormA;
        Crossed.Cursor = OrderB.RequestId;
        TestTrue(TEXT("A's opaque cursor cannot hide B's order request"), Session->ConflictsWithOtherViewer(Crossed));
        Crossed.Cursor = OrderB.RequestId.ToUpper();
        TestFalse(TEXT("Opaque cursors compare exactly to request aliases"), Session->ConflictsWithOtherViewer(Crossed));
        Session->Shutdown();
    }
    // Fixed vector from Core's canonical JSON encoding. Exercise key ordering,
    // exact floating tokens, embedded slashes and exclusion of the hash field.
    TSharedPtr<FJsonObject> Vector;
    Wire::FReadError Error;
    if (!Wire::ParseObject(TEXT(R"({"b":22.625,"projection_state_hash":"ignore","a":[true,null,3.0,{"s":"a/b"}]})"), Vector, Error) ||
        !TestEqual(TEXT("Canonical projection hash"), ProjectionHash(Vector),
            FString(TEXT("c2651c4f11d7c482ec6200c55740aa71edce03cb765caafafefbfde2b0372698")))) { return false; }

    // Compare the internal writer directly with UE on both stored numeric
    // tokens and native doubles. ProjectionHash above also pins sorting.
    {
        const auto SameEncoding = [](const TSharedRef<FJsonObject>& Object)
        {
            FString Reference;
            const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Reference);
            if (!FJsonSerializer::Serialize(Object, Writer)) { return false; }
            const FString Actual = LiveCoreBindingJson::Write(Object);
            return !Reference.IsEmpty() && Actual.Len() == Reference.Len() &&
                FMemory::Memcmp(*Actual, *Reference, Reference.Len() * sizeof(TCHAR)) == 0;
        };
        TSharedPtr<FJsonObject> Sample;
        const FString Example = TEXT(R"({"z":[-0,3.00,1.2e-03,null,true,false,{},[],{"":"\"\\\n\t"}],"a":"\u2019","q\"\\":"a/b"})");
        if (!Wire::ParseObject(Example, Sample, Error)) { AddError(TEXT("Invalid writer fixture.")); return false; }
        Sample->SetNumberField(TEXT("native"), -12.125);
        TestTrue(TEXT("Condensed keys, escapes, scalar tokens and nested values match UE"),
            SameEncoding(Sample.ToSharedRef()) && SameEncoding(Vector.ToSharedRef()));
        // A constructed object may exceed the input parser's depth limit.
        auto Leaf = Sample.ToSharedRef();
        for (int32 Level = 0; Level < 130; ++Level)
        {
            auto Nested = MakeShared<FJsonObject>();
            Leaf->SetObjectField(TEXT("child"), Nested);
            Leaf = Nested;
        }
        TestTrue(TEXT("Deep local objects keep the iterative UE encoding"), SameEncoding(Sample.ToSharedRef()));
    }

    // Bind each edited projection to both hash fields and its metadata. A
    // stale hash must never be the reason a crossed alias or moved marker fails.
    const auto Rehash = [&](FString& Meta, FString& View)
    {
        TSharedPtr<FJsonObject> Full;
        if (!Wire::ParseObject(View, Full, Error)) { AddError(TEXT("Invalid synthetic board.")); return false; }
        const FString Previous = Full->GetStringField(TEXT("projection_state_hash"));
        const FString Hash = ProjectionHash(Full->GetObjectField(TEXT("projection")));
        return TestTrue(TEXT("Bind the changed projection"), Hash.Len() == 64 && Hash != Previous) &&
            TestEqual(TEXT("Update the metadata hash"), Meta.ReplaceInline(*Previous, *Hash, ESearchCase::CaseSensitive), 1) &&
            TestEqual(TEXT("Update both projection hashes"), View.ReplaceInline(*Previous, *Hash, ESearchCase::CaseSensitive), 2);
    };
    if (!Rehash(A.Meta, A.View) || !Rehash(B.Meta, B.View)) { return false; }

    for (const FExample* First : {&A, &B})
    {
        const FExample* Second = First == &A ? &B : &A;
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        const auto& State = Client->GetState();
        int32 Reads = 0;
        Client->RequestAttemptForTests = [this, &Reads](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            TestTrue(TEXT("Projection GET only"), Verb == TEXT("GET") && !bMutation && !bAdmin &&
                Path == TEXT("/sessions/session-test/projection"));
            ++Reads;
        };
        const auto Read = [&](const FString& Meta, const FString& View, bool bMayRejectMetadata = false)
        {
            if (!State.bHasSession && !State.bHandoffPending)
            {
                Client->ExpectedViewerPlayerId = First->Checkpoint.Viewer;
                Client->State.ViewerPlayerId.Reset();
                Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
            }
            const int32 Before = Reads;
            const bool bOpening = !State.bHasSession && !State.bHandoffPending;
            Client->HandleExistingReply(200, Meta, TEXT("session-test"));
            if (bOpening && !TestTrue(TEXT("Initial metadata is provisional until the projection verifies"),
                !State.bHasSession && State.SessionId.IsEmpty() && State.ViewerPlayerId.IsEmpty() &&
                State.SessionRevision == -1 && Client->VerifiedGameId.IsEmpty() && !Client->bAttachedSession))
            { return false; }
            if (bMayRejectMetadata && Reads == Before) { return true; }
            if (Reads != Before + 1) { AddError(TEXT("Expected the projection request.")); return false; }
            Client->HandleProjectionReply(200, View);
            return true;
        };
        const auto Verified = [&](const FExample* Viewer, int32 Count)
        {
            const bool bControls = Viewer == &A ?
                State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment &&
                    State.AttachedDeployment && State.Deployment && State.Deployment->IsAttachedDeployment() &&
                    State.RequestId == Viewer->Checkpoint.RequestId && State.RequestType == TEXT("submit_deployment_placement") &&
                    State.Deployment->AttachedDelivery->ProjectionVersion == State.ProjectionVersion :
                State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDeployment &&
                    !State.AttachedDeployment && !State.Deployment && State.RequestId.IsEmpty() && State.RequestType.IsEmpty();
            return State.bHasSession && !State.bHandoffPending && State.Error.IsEmpty() &&
                State.ViewerPlayerId == Viewer->Checkpoint.Viewer && State.ProjectionRevision == Viewer->Checkpoint.Revision &&
                bControls && State.Options.IsEmpty() && State.SetupPrompt(true, false).IsSet() &&
                State.Models.Num() == 1 && State.UnplacedModelCount == 11 && State.Objectives.Num() == 6 &&
                State.Terrain.Num() == 30 && State.TerrainAreas.Num() == 16 &&
                State.TerrainAreas.FilterByPredicate([](const FLiveCoreTerrainArea& Area)
                { return !Area.ObjectiveId.IsEmpty() && Area.PolygonInches.Num() >= 3; }).Num() == 6 &&
                !Client->PendingAttached && Client->bAttachedSession && Client->VerifiedGameId == TEXT("game-test") &&
                Client->AttachedViews.Num() == Count && Client->AttachedViews.Contains(Viewer->Checkpoint.Viewer);
        };

        const auto RejectFirstOpen = [&](const TCHAR* Label, FString ChangedView)
        {
            FString ChangedMeta = First->Meta;
            return Rehash(ChangedMeta, ChangedView) && Read(ChangedMeta, ChangedView) &&
                TestTrue(Label, !State.Error.IsEmpty() && !State.bHasSession && Client->CanCreateSession() &&
                    State.ProjectionVersion == 0 && State.Models.IsEmpty() && State.Objectives.IsEmpty() &&
                    State.Terrain.IsEmpty() && State.TerrainAreas.IsEmpty() && !State.AttachedDeployment && !State.Deployment &&
                    State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() && !Client->PendingAttached &&
                    Client->AttachedViews.IsEmpty() && !Client->CanBeginPlayerHandoff());
        };
        const auto RevisionToken = [](int64 Revision)
        { return FString(TEXT("\"session_revision\":")) + LexToString(Revision); };
        FString TooNew = First->Meta;
        if (!TestEqual(TEXT("Only the initial metadata advances"), TooNew.ReplaceInline(
                *RevisionToken(First->Checkpoint.Revision), *RevisionToken(First->Checkpoint.Revision + 1),
                ESearchCase::CaseSensitive), 1) ||
            !Read(TooNew, First->View) ||
            !TestTrue(TEXT("After rejection the player can open again from the start form"),
                !State.Error.IsEmpty() && !State.bBusy && !State.bHasSession && Client->CanCreateSession() &&
                !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && !Client->PendingAttached &&
                Client->ExpectedViewerPlayerId.IsEmpty() && Client->VerifiedGameId.IsEmpty() &&
                !Client->bAttachedSession && Client->AttachedViews.IsEmpty())) { return false; }
        FString Relabeled = First->Meta;
        const int32 BeforeCatalog = Reads;
        if (!TestTrue(TEXT("Standard catalog identifiers cannot disguise the attached source"),
            Relabeled.ReplaceInline(TEXT("core-v2:chaos-daemons-monster-mash:2026-11-v995"),
                TEXT("phase9a-canonical"), ESearchCase::CaseSensitive) == 1 &&
            Relabeled.ReplaceInline(
                TEXT("data-package:core-v2-reviewed-app-mirror:reviewed-december-v1008-closed-faction-observations:app-data-1008-observed-2026-12-13"),
                TEXT("data-package:core-v2:phase9a-canonical:0.1.0"), ESearchCase::CaseSensitive) == 1 &&
            Read(Relabeled, First->View, true) && Reads == BeforeCatalog && !State.Error.IsEmpty() &&
            Client->CanCreateSession() && Client->ExpectedViewerPlayerId.IsEmpty())) { return false; }
        FString WrongGame = First->Meta;
        if (!TestEqual(TEXT("Change the initial game in metadata only"), WrongGame.ReplaceInline(
                TEXT("game-test"), TEXT("game-other"), ESearchCase::CaseSensitive), 1) ||
            !Read(WrongGame, First->View) ||
            !TestTrue(TEXT("A mismatched game leaves the start form available"),
                !State.Error.IsEmpty() && Client->CanCreateSession() && Client->VerifiedGameId.IsEmpty() &&
                Client->ExpectedViewerPlayerId.IsEmpty() && !Client->PendingAttached)) { return false; }
        FString Missing = First->View;
        if (!TestEqual(TEXT("Remove every association list"), Missing.ReplaceInline(
            TEXT("objective_terrain_areas"), TEXT("absent"), ESearchCase::CaseSensitive), 3) ||
            !RejectFirstOpen(TEXT("Missing objective links"), Missing)) { return false; }
        FString Swapped = First->View;
        const auto AreaLink = [](const TCHAR* Number)
        {
            return FString(TEXT(R"("terrain_area_ids":["take-and-hold-vs-purge-the-foe-layout-1-terrain-area-)")) + Number;
        };
        if (Swapped.ReplaceInline(*AreaLink(TEXT("03")), *AreaLink(TEXT("temp"))) != 3 ||
            Swapped.ReplaceInline(*AreaLink(TEXT("07")), *AreaLink(TEXT("03"))) != 3 ||
            Swapped.ReplaceInline(*AreaLink(TEXT("temp")), *AreaLink(TEXT("07"))) != 3 ||
            !RejectFirstOpen(TEXT("Swapped objective links"), Swapped))
        { AddError(TEXT("Expected three consistent association edits and rejection.")); return false; }
        // No previous public digest can catch this drift on the initial read.
        // Rebind the metadata and both hashes after each edit, for either starting viewer.
        const auto RejectEdit = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To, int32 Copies = 1)
        {
            FString Changed = First->View;
            return TestEqual(Label, Changed.ReplaceInline(From, To, ESearchCase::CaseSensitive), Copies) &&
                RejectFirstOpen(Label, MoveTemp(Changed));
        };
        if (!RejectEdit(TEXT("Zero footprint width with every polygon unchanged"),
                TEXT(R"("footprint_center_x_inches":33.85,"footprint_center_y_inches":36.65,"footprint_width_inches":6.0)"),
                TEXT(R"("footprint_center_x_inches":33.85,"footprint_center_y_inches":36.65,"footprint_width_inches":0.0)"), 4) ||
            !RejectEdit(TEXT("Shifted wall in all mission copies and state"),
                TEXT(R"("wall_id":"first-long-solid-wall","center_x_inches":33.85)"),
                TEXT(R"("wall_id":"first-long-solid-wall","center_x_inches":33.84)"), 4) ||
            !RejectEdit(TEXT("Missing floor collection from the ruins"),
                TEXT(R"("floors":[{"floor_id":"first-floor","center_x_inches":32.62)"),
                TEXT(R"("absent":[{"floor_id":"first-floor","center_x_inches":32.62)"), 4) ||
            !RejectEdit(TEXT("Shifted board floor with unchanged maximum height"),
                TEXT(R"("bottom_center":{"x_inches":32.62,"y_inches":36.17,"z_inches":3.0})"),
                TEXT(R"("bottom_center":{"x_inches":32.62,"y_inches":36.17,"z_inches":3.1})")) ||
            !RejectEdit(TEXT("Board wall begins one inch too high"),
                TEXT(R"("bottom_center":{"x_inches":33.85,"y_inches":34.47,"z_inches":3.0})"),
                TEXT(R"("bottom_center":{"x_inches":33.85,"y_inches":34.47,"z_inches":4.0})")))
        { return false; }
        if (!RejectEdit(TEXT("Missing mission regions"),
                TEXT(R"("battlefield_regions":)"), TEXT(R"("ignored_regions":)"), 3) ||
            !RejectEdit(TEXT("Missing board regions"),
                TEXT(R"("battlefield_regions_by_id":)"), TEXT(R"("ignored_regions_by_id":)")) ||
            !RejectEdit(TEXT("Attacker deployment region changes owner on every copy but the zone does not"),
                TEXT(R"("region_kind":"deployment_zone","owner_role":"attacker")"),
                TEXT(R"("region_kind":"deployment_zone","owner_role":"defender")"), 4) ||
            !RejectEdit(TEXT("Shifted board deployment region"),
                TEXT(R"({"x_inches":0.0,"y_inches":42.0},{"x_inches":44.0,"y_inches":42.0})"),
                TEXT(R"({"x_inches":0.0,"y_inches":41.0},{"x_inches":44.0,"y_inches":41.0})")) ||
            !RejectEdit(TEXT("Unsupported territory derivation in the mission"),
                TEXT(R"("derived_from":["defender_edge_south"])"), TEXT(R"("derived_from":["attacker_edge_north"])"), 3) ||
            !RejectEdit(TEXT("Misattributed neutral region in both maps"),
                TEXT(":region:no-mans-land"), TEXT(":region:defender-territory"), 4) ||
            !RejectEdit(TEXT("Unexpected split origin on the ordinary defender"),
                TEXT(R"("model_placements":[{"army_id":"army-beta")"),
                TEXT(R"("model_placements":[{"split_origin":{},"army_id":"army-beta")")))
        { return false; }
        // Change exactly one card's source list. The IDs, dimensions, geometry
        // records and other cards stay intact, including the other 25 mm models.
        if (!RejectEdit(TEXT("Every copy of the defender ID names a different model"),
                TEXT("army-beta:defender:000001148:belakor-epic-hero:001"),
                TEXT("army-beta:defender:000001148:belakor-epic-hero:002"), 6) ||
            !RejectEdit(TEXT("Leader unit has no source list"),
                TEXT(R"(,"source_ids":["40k-app:v1008:chaos-daemons:infernal-enrapturess"])"), TEXT("")) ||
            !RejectEdit(TEXT("Bodyguard unit cites the defender's datasheet"),
                TEXT(R"(datasheet:000001142:pages-106-107"])"), TEXT(R"(datasheet:000001148:pages-112-113"])")) ||
            !RejectEdit(TEXT("Defender unit cites the Bodyguards' datasheet"),
                TEXT(R"(datasheet:000001148:pages-112-113"])"), TEXT(R"(datasheet:000001142:pages-106-107"])")) ||
            !RejectEdit(TEXT("Leader model cites a different attachment role"),
                TEXT("attached-role:leader"), TEXT("attached-role:support")) ||
            !RejectEdit(TEXT("Leader model sources are out of order"),
                TEXT(R"("attached-role:leader","runtime-attached-unit:leader")"),
                TEXT(R"("runtime-attached-unit:leader","attached-role:leader")")) ||
            !RejectEdit(TEXT("Alluress cites the other Bodyguard profile's source row"),
                TEXT("Datasheets_models:000001142:1"), TEXT("Datasheets_models:000001142:2")) ||
            !RejectEdit(TEXT("Alluress card cites another model's geometry without moving it"),
                TEXT(R"("model-geometry:000001142:alluress","pdf:)"), TEXT(R"("model-geometry:000001142:daemonettes","pdf:)")) ||
            !RejectEdit(TEXT("Only the seventh Bodyguard cites a different role"),
                TEXT(R"("runtime-attached-unit:bodyguard"]},"model_instance_id":"army-alpha:guard:000001142:daemonettes:006")"),
                TEXT(R"("runtime-attached-unit:leader"]},"model_instance_id":"army-alpha:guard:000001142:daemonettes:006")")) ||
            !RejectEdit(TEXT("Defender model cites an unsupported composition"),
                TEXT("Datasheets_unit_composition:000001148:1"), TEXT("Datasheets_unit_composition:000001148:2")))
        { return false; }

        // The public roster's bearer, prices and unit selections stay unchanged.
        if (!RejectEdit(TEXT("A cites B's Warlord source"),
                TEXT("player-army-list:monster-mash:warlord"), TEXT("player-army-list:cavalcade-shadow-bloodthirster:warlord")) ||
            !RejectEdit(TEXT("B cites A's Warlord source"),
                TEXT("player-army-list:cavalcade-shadow-bloodthirster:warlord"), TEXT("player-army-list:monster-mash:warlord")) ||
            !RejectEdit(TEXT("Bodyguard points cite a different cost row"),
                TEXT(R"(units-daemonettes:cost:your-unit-costs:1"})"), TEXT(R"(units-daemonettes:cost:your-unit-costs:2"})")) ||
            !RejectEdit(TEXT("Leader points cite a different cost row"),
                TEXT(R"(units-infernal-enrapturess:cost:your-unit-costs:1"})"), TEXT(R"(units-infernal-enrapturess:cost:your-unit-costs:2"})")) ||
            !RejectEdit(TEXT("Defender points cite a different cost row"),
                TEXT(R"(units-belakor:cost:your-unit-costs:1"})"), TEXT(R"(units-belakor:cost:your-unit-costs:2"})")))
        { return false; }

        if (!RejectEdit(TEXT("Both battlefield references belong to a different game"),
                TEXT("game-test:take-and-hold-vs-purge-the-foe-layout-1-deployment:battlefield"),
                TEXT("game-other:take-and-hold-vs-purge-the-foe-layout-1-deployment:battlefield"), 2) ||
            !RejectEdit(TEXT("Moved authoritative objective"),
                TEXT(R"("position":{"x_inches":10.9,"y_inches":49.1,)"), TEXT(R"("position":{"x_inches":11.9,"y_inches":49.1,)")) ||
            !RejectEdit(TEXT("Authoritative objective source disagrees"),
                TEXT(R"(:objective:attacker-home-01"})"), TEXT(R"(:objective:central-01"})")) ||
            !RejectEdit(TEXT("Authoritative area source disagrees"),
                TEXT(R"(:area:terrain-area-01"})"), TEXT(R"(:area:terrain-area-02"})")) ||
            !RejectEdit(TEXT("Authoritative feature source disagrees"),
                TEXT(R"(01-component-01","source_id":"gw-11e-)"), TEXT(R"(01-component-01","source_id":"other-)")) ||
            !RejectEdit(TEXT("Feature rules disagree with the display and board in all three missions and the state"),
                TEXT(R"("rules_footprint_polygon":[{"x_inches":30.85,)"), TEXT(R"("rules_footprint_polygon":[{"x_inches":30.84,)"), 4) ||
            !RejectEdit(TEXT("Area polygon has a second rotation"),
                TEXT(R"(terrain-area-01","footprint":{"kind":"polygon","center":null,"rotation_degrees":0.0)"),
                TEXT(R"(terrain-area-01","footprint":{"kind":"polygon","center":null,"rotation_degrees":90.0)")) ||
            !RejectEdit(TEXT("Feature polygon has a radius"),
                TEXT(R"("radius_inches":null,"length_inches":null,"width_inches":null,"vertices":[{"x_inches":30.85,)"),
                TEXT(R"("radius_inches":1.0,"length_inches":null,"width_inches":null,"vertices":[{"x_inches":30.85,)")) ||
            !RejectEdit(TEXT("Physical guard source uses another profile with the same radius"),
                TEXT(R"("measurement_basis":"base","geometry_source_id":"model-geometry:000001142:alluress")"),
                TEXT(R"("measurement_basis":"base","geometry_source_id":"model-geometry:000001142:daemonettes")")) ||
            !RejectEdit(TEXT("Leader display source disagrees with the physical model"),
                TEXT(R"("footprint_kind":"oval","geometry_source_id":"model-geometry:000001589:infernal-enrapturess")"),
                TEXT(R"("footprint_kind":"oval","geometry_source_id":"model-geometry:000001142:alluress")")) ||
            !Read(First->Meta, First->View) || !TestTrue(TEXT("Recover with the original board"), Verified(First, 1)))
        { return false; }

        if (!Read(TooNew, First->View, true) ||
            !TestTrue(TEXT("A later metadata error preserves the verified revision"),
                !State.Error.IsEmpty() && Client->CanRefresh() && Client->bAttachedSession &&
                State.SessionRevision == First->Checkpoint.Revision && Client->AttachedViews.Num() == 1) ||
            !Read(First->Meta, First->View) || !TestTrue(TEXT("Restore the verified view"), Verified(First, 1)))
        { return false; }

        for (const FExample* Target : {Second, First})
        {
            const FExample* Peer = Target == First ? Second : First;
            const bool bReturning = Target == First;
            if (!TestTrue(TEXT("Begin handoff"), Client->BeginPlayerHandoff())) { return false; }
            const auto Hidden = [&]()
            {
                return State.bHandoffPending && State.HandoffTargetPlayerId == Target->Checkpoint.Viewer &&
                    !State.bBusy && !State.Error.IsEmpty() && State.Models.IsEmpty() && !State.AttachedDeployment &&
                    !State.Deployment && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
                    !Client->PendingAttached && Client->AttachedViews.Num() == (bReturning ? 2 : 1) &&
                    Client->AttachedViews.Contains(Peer->Checkpoint.Viewer);
            };
            if (!bReturning)
            {
                const auto RejectPublicChange = [&](const TCHAR* From, const TCHAR* To, int32 Copies)
                {
                    FString Meta = Target->Meta, View = Target->View;
                    return View.ReplaceInline(From, To, ESearchCase::CaseSensitive) == Copies &&
                        Rehash(Meta, View) && Read(Meta, View) && Hidden();
                };
                if (!TestTrue(TEXT("Same layout on a different battlefield"), RejectPublicChange(
                        TEXT(R"("battlefield_id":"game-test:take-and-hold-vs-purge-the-foe-layout-1-deployment:battlefield")"), TEXT(R"("battlefield_id":"other-field")"), 2)) ||
                    !TestTrue(TEXT("Consistent local order differs from the first viewer"), RejectPublicChange(
                        TEXT(R"("army-alpha:guard:000001142:daemonettes:001","army-alpha:guard:000001142:daemonettes:002")"), TEXT(R"("army-alpha:guard:000001142:daemonettes:002","army-alpha:guard:000001142:daemonettes:001")"), 3))) { return false; }
                FString Wrong = Target->Meta;
                const FString Other = TEXT("view-request-") + FString::ChrN(64, '9');
                if (!TestEqual(TEXT("Change only the metadata request"),
                    Wrong.ReplaceInline(*Target->Checkpoint.RequestId, *Other, ESearchCase::CaseSensitive), 1) ||
                    !Read(Wrong, Target->View) || !TestTrue(TEXT("Do not pin the mismatched metadata"), Hidden()))
                { return false; }
            }

            const auto Proposal = Target->Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"));
            const auto OtherProposal = Peer->Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"));
            for (const TCHAR* Key : {TEXT("source_decision_request_id"), TEXT("source_decision_result_id"), TEXT("request_id")})
            {
                const FString Original = Proposal->GetStringField(Key);
                const FString Crossed = OtherProposal->GetStringField(Key);
                const bool bPlacement = Original == Target->Checkpoint.RequestId;
                FString Meta = Target->Meta, View = Target->View;
                if (bPlacement && !bReturning)
                {
                    // A crossed but internally consistent pair claims a newer
                    // revision. Ready must still accept this viewer's real pair.
                    const FString Current = RevisionToken(Target->Checkpoint.Revision);
                    const FString Higher = RevisionToken(Target->Checkpoint.Revision + 1);
                    if (!TestEqual(TEXT("Advance the crossed metadata"),
                            Meta.ReplaceInline(*Current, *Higher, ESearchCase::CaseSensitive), 1) ||
                        !TestEqual(TEXT("Advance the crossed projection"),
                            View.ReplaceInline(*Current, *Higher, ESearchCase::CaseSensitive), 1))
                    { return false; }
                }
                // The placement ID also appears in the decision and battlefield interaction.
                if (!TestEqual(TEXT("Align every copy of the alias in the projection"),
                    View.ReplaceInline(*Original, *Crossed, ESearchCase::CaseSensitive), bPlacement ? 4 : 2) ||
                    (bPlacement && !TestEqual(TEXT("Align the placement ID in metadata"),
                        Meta.ReplaceInline(*Original, *Crossed, ESearchCase::CaseSensitive), 1)) ||
                    !Rehash(Meta, View) || !Read(Meta, View, bPlacement || bReturning) ||
                    !TestTrue(FString::Printf(TEXT("Reject the peer's %s on handoff to %s"), Key, *Target->Checkpoint.Viewer), Hidden()))
                { return false; }
            }
            if (!bReturning)
            {
                // Each view joins selections by ID. Only the public digest binds their order across players.
                FString Meta = Metadata(Target == &B, EStage::Deployment);
                FString View = Projection(Target == &B, EStage::Deployment, EEffect::None, /*bGuardFirst=*/true);
                if (!Rehash(Meta, View)) { return false; }

                auto Fresh = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
                Fresh->RequestAttemptForTests = Client->RequestAttemptForTests;
                Fresh->ExpectedViewerPlayerId = Target->Checkpoint.Viewer;
                Fresh->State.ViewerPlayerId.Reset();
                Fresh->State.Endpoint = Client->HandoffEndpoint;
                const int32 Before = Reads;
                Fresh->HandleExistingReply(200, Meta, TEXT("session-test"));
                if (!TestEqual(TEXT("Fresh open requests the reordered projection"), Reads, Before + 1)) { return false; }
                Fresh->HandleProjectionReply(200, View);
                const auto& Opened = Fresh->GetState();
                const bool bOpened = TestTrue(TEXT("A's reversed selections are valid on a fresh open"),
                    Opened.bHasSession && Opened.Error.IsEmpty() && Opened.ViewerPlayerId == Target->Checkpoint.Viewer &&
                    Opened.PublicArmyRosters.Num() == 2 &&
                    Opened.PublicArmyRosters[0].UnitSelectionIds == TArray<FString>{TEXT("guard"), TEXT("leader")});
                Fresh->Shutdown();
                if (!bOpened || !Read(Meta, View) ||
                    !TestEqual(TEXT("The peer's public digest rejects the same projection"), State.Error,
                        FString(TEXT("The attached deployment changed during inspection."))) ||
                    !TestTrue(TEXT("A roster mismatch leaves handoff private and retryable"), Hidden()))
                { return false; }
            }
            if (!Read(Target->Meta, Target->View) ||
                !TestTrue(TEXT("Restore the correct viewer on the same handoff"), Verified(Target, 2))) { return false; }
        }
        Client->Shutdown();
    }
    return true;
}

#if WITH_WARHAMMER_CQTEST
#include "Tests/DefenderPanelPilotTests.inl"
#endif

#endif
