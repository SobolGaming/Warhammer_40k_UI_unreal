#include "LiveCore/LiveCoreAttached495.h"

#include "LiveCore/LiveCoreSession.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include <initializer_list>

namespace LiveCoreAttached495
{
namespace
{
using FObject = TSharedPtr<FJsonObject>;
using FValue = TSharedPtr<FJsonValue>;
using FArray = TArray<FValue>;
namespace Boundary = Warhammer::Migration::E01;

constexpr auto PlayerA = TEXT("player-a");
constexpr auto PlayerB = TEXT("player-b");
constexpr auto DecisionType = TEXT("submit_deployment_placement");
constexpr auto ProposalKind = TEXT("deployment_placement");
constexpr auto PlacementSchema = TEXT("proposal-payload.schema.json#/$defs/deployment_placement");
constexpr auto CatalogVersion = TEXT("warhammer-40000-11th-chaos-daemons-roster-2026-07");
constexpr auto Layout = TEXT("take-and-hold-vs-purge-the-foe-layout-1");
constexpr auto AttackerZone = TEXT("take-and-hold-vs-purge-the-foe-layout-1-attacker");
constexpr auto DefenderZone = TEXT("take-and-hold-vs-purge-the-foe-layout-1-defender");

bool Same(const FString& Left, const FString& Right)
{
    return Left.Equals(Right, ESearchCase::CaseSensitive);
}

// FJsonObject's ordinary lookup can match a differently cased wire key.
FValue Field(const FObject& Object, const TCHAR* Name)
{
    if (Object)
    {
        for (const auto& Pair : Object->Values)
        {
            if (FStringView(*Pair.Key, Pair.Key.Len()).Equals(Name, ESearchCase::CaseSensitive)) { return Pair.Value; }
        }
    }
    return {};
}

FObject AsObject(const FValue& Value)
{
    return Value && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
}

FObject Child(const FObject& Object, const TCHAR* Name)
{
    return AsObject(Field(Object, Name));
}

bool Size(const FObject& Object, int32 Count)
{
    return Object && Object->Values.Num() == Count;
}

const FArray* Items(const FValue& Value, int32 Count)
{
    const FArray* Array = nullptr;
    return Value && Value->Type == EJson::Array && Value->TryGetArray(Array) && Array->Num() == Count ? Array : nullptr;
}

const FArray* Items(const FObject& Object, const TCHAR* Name, int32 Count)
{
    return Items(Field(Object, Name), Count);
}

FObject Single(const FObject& Object, const TCHAR* Name)
{
    const auto* Array = Items(Object, Name, 1);
    return Array ? AsObject((*Array)[0]) : nullptr;
}

bool Is(const FValue& Value, const FString& Expected)
{
    return Value && Value->Type == EJson::String && Same(Value->AsString(), Expected);
}

bool Is(const FObject& Object, const TCHAR* Name, const FString& Expected)
{
    return Is(Field(Object, Name), Expected);
}

bool Strings(const FObject& Object, const TCHAR* Name, std::initializer_list<const TCHAR*> Expected)
{
    const auto* Array = Items(Object, Name, static_cast<int32>(Expected.size()));
    if (!Array) { return false; }
    int32 Index = 0;
    for (const TCHAR* Text : Expected)
    {
        if (!Is((*Array)[Index++], Text)) { return false; }
    }
    return true;
}

bool Id(const FValue& Value, FString& Out)
{
    if (!Value || Value->Type != EJson::String || !Value->TryGetString(Out) ||
        Out.IsEmpty() || Out.Len() > 256) { return false; }
    for (TCHAR C : Out)
    {
        if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) ||
            (C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('-') || C == TEXT('_') ||
            C == TEXT('.') || C == TEXT(':'))) { return false; }
    }
    return true;
}

bool Id(const FObject& Object, const TCHAR* Name, FString& Out)
{
    return Id(Field(Object, Name), Out);
}

bool HexDigest(const FString& Value)
{
    if (Value.Len() != 64) { return false; }
    for (TCHAR C : Value)
    {
        if (!((C >= TEXT('0') && C <= TEXT('9')) || (C >= TEXT('a') && C <= TEXT('f')))) { return false; }
    }
    return true;
}

bool Alias(const FObject& Object, const TCHAR* Name, const TCHAR* Prefix, FString& Out)
{
    return Id(Object, Name, Out) && Out.StartsWith(Prefix, ESearchCase::CaseSensitive) &&
        HexDigest(Out.Mid(FCString::Strlen(Prefix)));
}

bool Null(const FObject& Object, const TCHAR* Name)
{
    const auto Value = Field(Object, Name);
    return Value && Value->Type == EJson::Null;
}

bool Flag(const FObject& Object, const TCHAR* Name, bool Expected)
{
    const auto Value = Field(Object, Name);
    return Value && Value->Type == EJson::Boolean && Value->AsBool() == Expected;
}

bool Integer(const FObject& Object, const TCHAR* Name, int64 Expected)
{
    int64 Actual;
    Boundary::FReadError Error;
    return Boundary::ReadExactRevision(Field(Object, Name), Actual, Error) && Actual == Expected;
}

bool Dimension(const FObject& Object, const TCHAR* Name, double Expected)
{
    double Number;
    const auto Value = Field(Object, Name);
    return Value && Value->Type == EJson::Number && Value->TryGetNumber(Number) &&
        FMath::IsFinite(Number) && FMath::IsNearlyEqual(Number, Expected, 1.e-12);
}

bool SameObject(const FObject& Left, const FObject& Right)
{
    return Left && Right && Same(Digest(Left), Digest(Right));
}

bool Source(const FObject& Object)
{
    return Is(Object, TEXT("catalog_id"), TEXT("core-v2:chaos-daemons-monster-mash:2026-11-v995")) &&
        Is(Object, TEXT("source_package_id"), TEXT("data-package:core-v2-reviewed-app-mirror:reviewed-december-v1008-closed-faction-observations:app-data-1008-observed-2026-12-13"));
}

bool Rules(const FObject& Object, const TCHAR* Version)
{
    const auto Ruleset = Child(Object, TEXT("ruleset_id"));
    return Size(Ruleset, 3) && Is(Ruleset, TEXT("game"), TEXT("warhammer_40000")) &&
        Is(Ruleset, TEXT("edition"), TEXT("11e")) && Is(Ruleset, TEXT("version"), Version);
}

bool Setup(const FObject& Envelope, const FObject& View, const FCheckpoint& Checkpoint)
{
    const auto Catalog = Child(View, TEXT("rules_catalog"));
    return Checkpoint.Revision > 0 && (Same(Checkpoint.Viewer, PlayerA) || Same(Checkpoint.Viewer, PlayerB)) &&
        Is(Envelope, TEXT("schema_version"), TEXT("session-projection-v10-viewer-identities")) &&
        Is(Envelope, TEXT("session_id"), Checkpoint.SessionId) && Is(Envelope, TEXT("game_id"), Checkpoint.GameId) &&
        Is(Envelope, TEXT("visibility_role"), TEXT("player")) &&
        Integer(Envelope, TEXT("session_revision"), Checkpoint.Revision) &&
        Is(Envelope, TEXT("event_cursor"), Checkpoint.Cursor) &&
        Is(Envelope, TEXT("projection_state_hash"), Checkpoint.ProjectionHash) &&
        Is(View, TEXT("projection_state_hash"), Checkpoint.ProjectionHash) &&
        Is(View, TEXT("projection_schema"), TEXT("game-view-v14-viewer-identities")) &&
        Is(View, TEXT("game_id"), Checkpoint.GameId) && Is(View, TEXT("viewer_role"), TEXT("player")) &&
        Is(View, TEXT("viewer_player_id"), Checkpoint.Viewer) &&
        Strings(View, TEXT("player_ids"), {PlayerA, PlayerB}) &&
        Is(View, TEXT("stage"), TEXT("setup")) && Is(View, TEXT("current_setup_step"), TEXT("deploy_armies")) &&
        Null(View, TEXT("active_player_id")) && Null(View, TEXT("current_battle_phase")) &&
        Integer(View, TEXT("battle_round"), 0) && Items(View, TEXT("nested_interaction_requests"), 0) &&
        Is(Catalog, TEXT("projection_schema"), TEXT("rules-catalog-view-v2")) &&
        Source(Catalog) && Rules(Catalog, CatalogVersion) && Is(Catalog, TEXT("source_hash"), Checkpoint.SourceHash);
}

bool FixedMissions(const FObject& View, const FObject& Mission)
{
    const auto* Primaries = Items(Mission, TEXT("primary_mission_assignments"), 2);
    const auto* Choices = Items(View, TEXT("public_secondary_mission_choices"), 2);
    const auto* Cards = Items(View, TEXT("public_secondary_mission_card_states"), 4);
    const auto* Command = Items(View, TEXT("public_command_point_ledgers"), 2);
    const auto* Victory = Items(View, TEXT("public_victory_point_ledgers"), 2);
    if (!Primaries || !Choices || !Cards || !Command || !Victory) { return false; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Player = Index == 0 ? PlayerA : PlayerB;
        const auto Primary = AsObject((*Primaries)[Index]);
        const auto Choice = AsObject((*Choices)[Index]);
        const auto CP = AsObject((*Command)[Index]);
        const auto VP = AsObject((*Victory)[Index]);
        if (!Is(Primary, TEXT("player_id"), Player) ||
            !Is(Primary, TEXT("force_disposition_id"), Index == 0 ? TEXT("take-and-hold") : TEXT("purge-the-foe")) ||
            !Is(Primary, TEXT("primary_mission_id"), Index == 0 ? TEXT("primary-immovable-object") : TEXT("primary-unstoppable-force")) ||
            !Is(Choice, TEXT("player_id"), Player) || !Is(Choice, TEXT("mode"), TEXT("fixed")) ||
            !Flag(Choice, TEXT("hidden"), false) || !Flag(Choice, TEXT("selected"), true) ||
            !Strings(Choice, TEXT("fixed_mission_ids"), {TEXT("assassination"), TEXT("bring_it_down")}) ||
            !Is(CP, TEXT("player_id"), Player) || !Integer(CP, TEXT("command_points"), 0) || !Items(CP, TEXT("transactions"), 0) ||
            !Is(VP, TEXT("player_id"), Player) || !Integer(VP, TEXT("victory_points"), 0) || !Items(VP, TEXT("transactions"), 0))
        { return false; }
        for (int32 Slot = 0; Slot < 2; ++Slot)
        {
            const auto Card = AsObject((*Cards)[Index * 2 + Slot]);
            // Core's active card and setup choice use different Bring It Down keys.
            if (!Is(Card, TEXT("player_id"), Player) || !Is(Card, TEXT("mode"), TEXT("fixed")) ||
                !Is(Card, TEXT("secondary_mission_id"), Slot == 0 ? TEXT("assassination") : TEXT("bring-it-down")) ||
                !Is(Card, TEXT("status"), TEXT("active")) || !Integer(Card, TEXT("battle_round"), 1) ||
                !Flag(Card, TEXT("hidden"), false) || !Null(Card, TEXT("selection_payload")) ||
                !Null(Card, TEXT("discarded_result_id")) || !Null(Card, TEXT("scored_transaction_id")) ||
                !Null(Card, TEXT("source_result_id"))) { return false; }
        }
    }
    return true;
}

bool Zone(const FObject& MissionZone, const FObject& BoardZones, bool bAttacker)
{
    const auto Player = bAttacker ? PlayerA : PlayerB;
    const auto ZoneId = bAttacker ? AttackerZone : DefenderZone;
    const auto BoardZone = Child(BoardZones, ZoneId);
    const auto Shape = Child(MissionZone, TEXT("shape"));
    const auto BoardShape = Child(BoardZone, TEXT("shape"));
    const auto* Points = Items(Single(Shape, TEXT("polygons")), TEXT("vertices"), 4);
    const auto* Polygons = Items(BoardShape, TEXT("polygons"), 1);
    const auto* BoardPoints = Polygons ? Items((*Polygons)[0], 4) : nullptr;
    if (!Points || !BoardPoints || !Is(MissionZone, TEXT("deployment_zone_id"), ZoneId) ||
        !Is(MissionZone, TEXT("player_id"), Player) || !Items(Shape, TEXT("cutouts"), 0) ||
        !Is(BoardZone, TEXT("entity_kind"), TEXT("deployment_zone")) ||
        !Is(BoardZone, TEXT("deployment_zone_id"), ZoneId) || !Is(BoardZone, TEXT("owner_player_id"), Player) ||
        !Items(BoardShape, TEXT("circle_cutouts"), 0) || !Items(BoardShape, TEXT("polygon_cutouts"), 0)) { return false; }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const double X = Index == 1 || Index == 2 ? 44.0 : 0.0;
        const double Y = (bAttacker ? 42.0 : 0.0) + (Index < 2 ? 0.0 : 18.0);
        const auto Point = AsObject((*Points)[Index]);
        const auto BoardPoint = AsObject((*BoardPoints)[Index]);
        if (!Dimension(Point, TEXT("x"), X) || !Dimension(Point, TEXT("y"), Y) ||
            !Dimension(BoardPoint, TEXT("x_inches"), X) || !Dimension(BoardPoint, TEXT("y_inches"), Y)) { return false; }
    }
    return true;
}

bool MissionIds(const FObject& Object)
{
    return Is(Object, TEXT("mission_pack_id"), TEXT("11e-warhammer-event-companion-2026-12")) &&
        Is(Object, TEXT("source_id"), TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12")) &&
        Is(Object, TEXT("deployment_map_id"), TEXT("take-and-hold-vs-purge-the-foe-layout-1-deployment")) &&
        Is(Object, TEXT("terrain_layout_id"), Layout);
}

bool LayoutNumber(const FObject& Row, const TCHAR* Name, double& Out)
{
    const auto Value = Field(Row, Name);
    return Value && Value->Type == EJson::Number && Value->TryGetNumber(Out) && FMath::IsFinite(Out);
}

// Feature provenance includes the preset's complete source and can exceed
// the entity ID limit. Compare it as opaque text and pin it in the layout hash.
bool MatchesLayoutSource(const FObject& Row, const FObject& Entity)
{
    const auto SourceId = Field(Row, TEXT("source_id"));
    return SourceId && SourceId->Type == EJson::String && Is(Entity, TEXT("source_id"), SourceId->AsString());
}

// Core projects world-space polygons with no local transform or dimensions.
// Only the area boundaries have reversed winding on this layout.
bool MatchesFootprint(const FObject& Item, const FValue& Shape, bool bReverse)
{
    const auto Footprint = Child(Item, TEXT("footprint"));
    const FArray* Polygon = nullptr;
    double Rotation;
    if (!Size(Footprint, 7) || !Is(Footprint, TEXT("kind"), TEXT("polygon")) || !Null(Footprint, TEXT("center")) ||
        !LayoutNumber(Footprint, TEXT("rotation_degrees"), Rotation) || Rotation != 0.0 ||
        !Null(Footprint, TEXT("radius_inches")) || !Null(Footprint, TEXT("length_inches")) || !Null(Footprint, TEXT("width_inches")) ||
        !Shape || !Shape->TryGetArray(Polygon) || Polygon->Num() < 3 || Polygon->Num() > 15) { return false; }
    const auto* Vertices = Items(Footprint, TEXT("vertices"), Polygon->Num());
    if (!Vertices) { return false; }
    for (int32 Index = 0; Index < Polygon->Num(); ++Index)
    {
        const int32 Other = bReverse ? Polygon->Num() - Index - 1 : Index;
        if (!SameObject(AsObject((*Polygon)[Index]), AsObject((*Vertices)[Other]))) { return false; }
    }
    return true;
}

// Bind the part of the December Layout 1 catalog that the client renders.
// The two deployment zones describe legal placements. The five regions
// separately describe those zones, both territories and no man's land.
// Bind both wire formats to the public December Layout 1 preset.
bool LayoutRegions(const FObject& Mission, const FObject& Board)
{
    const auto* Regions = Items(Mission, TEXT("battlefield_regions"), 5);
    const auto BoardRegions = Child(Board, TEXT("battlefield_regions_by_id"));
    if (!Regions || !Size(BoardRegions, 5)) { return false; }
    const auto ById = MakeShared<FJsonObject>();
    for (const auto& Value : *Regions)
    {
        const auto Row = AsObject(Value);
        FString Key;
        if (!Id(Row, TEXT("region_id"), Key) || ById->HasField(Key) || !Child(BoardRegions, *Key)) { return false; }
        ById->SetObjectField(Key, Row);
    }

    // SHA-256 over canonical {board, mission} maps keyed by region_id,
    // including source, derivation, ownership, vertices and all cutouts.
    const auto Pair = MakeShared<FJsonObject>();
    Pair->SetObjectField(TEXT("mission"), ById);
    Pair->SetObjectField(TEXT("board"), BoardRegions);
    return Same(ProjectionHash(Pair),
        TEXT("873c9a19d306bbc2cc221d2f3ce623dc6c6790f277ecfbb6a495453041671dca"));
}

// A hash of the received projection alone cannot identify the expected map.
// Use Core's exact wire numbers, keyed by public IDs, independent of array order.
bool LayoutGeometry(const FObject& Mission, const FObject& State, const FObject& Authoritative,
    TArray<FLiveCoreTerrainArea>& Out)
{
    const auto* Markers = Items(Mission, TEXT("objective_markers"), 6);
    const auto* Areas = Items(Mission, TEXT("terrain_areas"), 16);
    const auto* Features = Items(Mission, TEXT("terrain_features"), 30);
    const auto* StateFeatures = Items(State, TEXT("terrain_features"), 30);
    const auto Objectives = Child(Authoritative, TEXT("objectives_by_id"));
    const auto BoardAreas = Child(Authoritative, TEXT("terrain_areas_by_id"));
    const auto Terrain = Child(Authoritative, TEXT("terrain_features_by_id"));
    if (!LayoutRegions(Mission, Authoritative) || !Markers || !Areas || !Features ||
        !StateFeatures || !Size(Objectives, 6) ||
        !Size(BoardAreas, 16) || !Size(Terrain, 30)) { return false; }

    // This layout has one physical polygon per objective. Reject compound
    // or remapped objectives instead of inferring grouping from proximity.
    const auto* Associations = Items(Mission, TEXT("objective_terrain_areas"), 6);
    if (!Associations) { return false; }
    TMap<FString, FString> ObjectiveByArea;
    TMap<FString, FObject> ByMarker;
    for (const auto& Entry : *Associations)
    {
        const auto Link = AsObject(Entry);
        const auto* Keys = Items(Link, TEXT("terrain_area_ids"), 1);
        FString MarkerId, AreaId;
        if (!Keys || !Id((*Keys)[0], AreaId) || !Child(BoardAreas, *AreaId) ||
            !Id(Link, TEXT("objective_marker_id"), MarkerId) || !Child(Objectives, *MarkerId) ||
            ByMarker.Contains(MarkerId) || ObjectiveByArea.Contains(AreaId)) { return false; }
        ObjectiveByArea.Add(AreaId, MarkerId);
        ByMarker.Add(MarkerId, Link);
    }
    const auto Geometry = MakeShared<FJsonObject>();
    for (const auto& Value : *Markers)
    {
        const auto Marker = AsObject(Value);
        FString Key, Role;
        if (!Id(Marker, TEXT("objective_marker_id"), Key) || !Id(Marker, TEXT("objective_role"), Role)) { return false; }
        const auto Link = ByMarker.FindRef(Key);
        const auto LinkSource = Field(Link, TEXT("source_id"));
        if (!Is(Link, TEXT("objective_role"), Role) || !LinkSource || LinkSource->Type != EJson::String) { return false; }
        const auto Objective = Child(Objectives, *Key);
        const auto Position = Child(Objective, TEXT("position"));
        if (!Is(Objective, TEXT("entity_kind"), TEXT("objective")) || !Is(Objective, TEXT("objective_id"), Key) ||
            !MatchesLayoutSource(Marker, Objective) ||
            !Is(Objective, TEXT("objective_role"), Role) || !Is(Objective, TEXT("measurement_anchor"), TEXT("center")) ||
            !Is(Marker, TEXT("measurement_anchor"), TEXT("center")) || !Dimension(Marker, TEXT("marker_diameter_mm"), 40) ||
            !Dimension(Objective, TEXT("marker_diameter_inches"), 40.0 / 25.4)) { return false; }
        for (const TCHAR* Axis : {TEXT("x_inches"), TEXT("y_inches"), TEXT("z_inches")})
        {
            double Coordinate;
            if (!LayoutNumber(Position, Axis, Coordinate) || !Dimension(Marker, Axis, Coordinate)) { return false; }
        }
        Geometry->SetArrayField(Key, FArray{Field(Marker, TEXT("objective_role")), Field(Objective, TEXT("position")),
            Field(Link, TEXT("terrain_area_ids")), Field(Marker, TEXT("source_id")), LinkSource});
    }

    TArray<FLiveCoreTerrainArea> Bound;
    for (const auto& Value : *Areas)
    {
        const auto Area = AsObject(Value);
        FString Key, Classification;
        if (!Id(Area, TEXT("terrain_area_id"), Key) || !Id(Area, TEXT("classification"), Classification)) { return false; }
        const auto Item = Child(BoardAreas, *Key);
        const auto Polygon = Field(Area, TEXT("footprint_polygon"));
        if (!Is(Item, TEXT("entity_kind"), TEXT("terrain_area")) || !Is(Item, TEXT("terrain_area_id"), Key) ||
            !MatchesLayoutSource(Area, Item) ||
            !Is(Area, TEXT("source_layout_id"), TEXT("gw_event_companion_v1_take_and_hold_vs_purge_the_foe_layout_1")) ||
            !Is(Area, TEXT("source_transform"), TEXT("explicit")) || !Is(Area, TEXT("symmetry_axis"), TEXT("none")) ||
            !Is(Area, TEXT("local_transform"), TEXT("identity")) || !Is(Area, TEXT("terrain_feature_kind"), TEXT("terrain_layout_area")) ||
            !Is(Item, TEXT("classification"), Classification) || !MatchesFootprint(Item, Polygon, true)) { return false; }
        auto& Row = Bound.AddDefaulted_GetRef();
        Row.Id = Key;
        Row.Classification = Classification;
        Row.ObjectiveId = ObjectiveByArea.FindRef(Key);
        if (!Id(Area, TEXT("logical_terrain_area_id"), Row.LogicalId) ||
            !Is(Item, TEXT("logical_terrain_area_id"), Row.LogicalId) ||
            !Id(Area, TEXT("footprint_template_id"), Row.TemplateId) ||
            !LayoutNumber(Area, TEXT("center_x_inches"), Row.CenterInches.X) ||
            !LayoutNumber(Area, TEXT("center_y_inches"), Row.CenterInches.Y) ||
            !LayoutNumber(Area, TEXT("rotation_degrees"), Row.RotationDegrees)) { return false; }
        for (const auto& Vertex : Polygon->AsArray())
        {
            FVector2D Point;
            if (!LayoutNumber(AsObject(Vertex), TEXT("x_inches"), Point.X) ||
                !LayoutNumber(AsObject(Vertex), TEXT("y_inches"), Point.Y)) { return false; }
            Row.PolygonInches.Add(Point);
        }
        Geometry->SetArrayField(Key, FArray{Field(Area, TEXT("classification")), Polygon,
            Field(Area, TEXT("logical_terrain_area_id")), Field(Area, TEXT("footprint_template_id")),
            Field(Area, TEXT("center_x_inches")), Field(Area, TEXT("center_y_inches")), Field(Area, TEXT("rotation_degrees")),
            Field(Area, TEXT("source_id"))});
    }
    for (int32 Index = 0; Index < Features->Num(); ++Index)
    {
        const auto Feature = AsObject((*Features)[Index]);
        FString Key, Classification, Kind;
        if (!Id(Feature, TEXT("feature_id"), Key) || !Id(Feature, TEXT("classification"), Classification) ||
            !Id(Feature, TEXT("feature_kind"), Kind) || !SameObject(Feature, AsObject((*StateFeatures)[Index]))) { return false; }
        const auto Item = Child(Terrain, *Key);
        const auto Display = Child(Feature, TEXT("display_geometry"));
        const auto TemplateId = Field(Display, TEXT("display_template_id"));
        const auto Polygon = Field(Display, TEXT("footprint_polygon"));
        const auto Volumes = Field(Item, TEXT("volumes"));
        const FArray* Parts = nullptr;
        // This preset catalog uses the same polygon for rules and display.
        if (!Is(Item, TEXT("entity_kind"), TEXT("terrain_feature")) || !Is(Item, TEXT("terrain_feature_id"), Key) ||
            !Is(Item, TEXT("classification"), Classification) || !Is(Item, TEXT("terrain_feature_kind"), Kind) ||
            !MatchesLayoutSource(Feature, Item) || !Is(Display, TEXT("schema_version"), TEXT("terrain-display-v1")) ||
            !Is(Display, TEXT("coordinate_space"), TEXT("battlefield_inches")) || !Is(Display, TEXT("footprint_kind"), TEXT("polygon")) ||
            !TemplateId || TemplateId->Type != EJson::String || !MatchesFootprint(Item, Polygon, false) ||
            !MatchesFootprint(Item, Field(Feature, TEXT("rules_footprint_polygon")), false) ||
            !Volumes || !Volumes->TryGetArray(Parts) || Parts->IsEmpty()) { return false; }
        // Match the height reduction used by the normal board reader.
        double Maximum = -1.0;
        FValue Height;
        for (const auto& Part : *Parts)
        {
            const auto Token = Field(AsObject(Part), TEXT("height_inches"));
            double Extent;
            if (!LayoutNumber(AsObject(Part), TEXT("height_inches"), Extent) || Extent < 0.0) { return false; }
            if (Extent > Maximum) { Height = Token; Maximum = Extent; }
        }
        Geometry->SetArrayField(Key, FArray{Field(Feature, TEXT("classification")), Field(Feature, TEXT("feature_kind")),
            Polygon, Height, Field(Feature, TEXT("source_id")), TemplateId});
    }
    // Canonical SHA-256 of the 6 marker, 16 area and 30 feature records,
    // including their sources from Core 49.5.0 event_companion_layouts_2026_12.
    if (!Size(Geometry, 52) || !Same(ProjectionHash(Geometry),
        TEXT("540c3311411cc0bb3b706ecdfdb3af00974e8cc4571512e2920ca38bef0deca6"))) { return false; }
    Out = MoveTemp(Bound);
    return true;
}

bool MissionSetup(const FObject& View, const FObject& Proposal, const FString& GameId,
    TArray<FLiveCoreTerrainArea>& Areas)
{
    const auto Mission = Child(View, TEXT("mission_setup"));
    const auto Board = Child(View, TEXT("battlefield_view"));
    const auto Bounds = Child(Board, TEXT("bounds"));
    const auto State = Child(View, TEXT("battlefield_state"));
    const auto BoardZones = Child(Child(Board, TEXT("authoritative")), TEXT("deployment_zones_by_id"));
    const auto* Zones = Items(Mission, TEXT("deployment_zones"), 2);
    // Deployment uses this game's ID and the verified Layout 1 deployment map.
    const FString BattlefieldId = GameId + TEXT(":") + Layout + TEXT("-deployment:battlefield");
    return MissionIds(Proposal) && MissionIds(Mission) && SameObject(Mission, Child(Proposal, TEXT("mission_setup"))) &&
        Is(Mission, TEXT("battlefield_layout_id"), Layout) && Is(Mission, TEXT("source_version"), TEXT("1.4")) &&
        Is(Mission, TEXT("mission_pool_entry_id"), TEXT("mission-take-and-hold-vs-purge-the-foe-layout-1")) &&
        Is(Mission, TEXT("attacker_player_id"), PlayerA) && Is(Mission, TEXT("defender_player_id"), PlayerB) &&
        Is(Mission, TEXT("attacker_battlefield_edge"), TEXT("north")) && Is(Mission, TEXT("defender_battlefield_edge"), TEXT("south")) &&
        Dimension(Mission, TEXT("battlefield_depth_inches"), 60) && Dimension(Mission, TEXT("battlefield_width_inches"), 44) &&
        Dimension(State, TEXT("battlefield_depth_inches"), 60) && Dimension(State, TEXT("battlefield_width_inches"), 44) &&
        Is(State, TEXT("battlefield_id"), BattlefieldId) && Is(Board, TEXT("battlefield_id"), BattlefieldId) &&
        Is(Board, TEXT("schema_version"), TEXT("battlefield-view-v5-rules-unit-membership")) &&
        Is(Board, TEXT("coordinate_spec_version"), TEXT("battlefield-coordinate-v1")) &&
        Is(Board, TEXT("coordinate_space"), TEXT("battlefield_inches_right_handed_z_up")) &&
        Dimension(Bounds, TEXT("min_x_inches"), 0) && Dimension(Bounds, TEXT("min_y_inches"), 0) &&
        Dimension(Bounds, TEXT("min_z_inches"), 0) && Dimension(Bounds, TEXT("max_x_inches"), 44) &&
        Dimension(Bounds, TEXT("max_y_inches"), 60) && Zones && Size(BoardZones, 2) &&
        LayoutGeometry(Mission, State, Child(Board, TEXT("authoritative")), Areas) &&
        Zone(AsObject((*Zones)[0]), BoardZones, true) && Zone(AsObject((*Zones)[1]), BoardZones, false) &&
        Strings(Proposal, TEXT("deployment_zone_ids"), {AttackerZone}) &&
        SameObject(Single(Proposal, TEXT("legal_deployment_zones")), AsObject((*Zones)[0])) && FixedMissions(View, Mission);
}

bool Interaction(const FObject& Descriptor, const FString& RuleId)
{
    const auto Constraints = Child(Descriptor, TEXT("constraints"));
    const auto Variant = Single(Descriptor, TEXT("submission_variants"));
    const auto Hints = Child(Descriptor, TEXT("display_hints"));
    return Size(Descriptor, 9) && Is(Descriptor, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) &&
        Is(Descriptor, TEXT("interaction_kind"), TEXT("multi_model_placement")) &&
        Is(Descriptor, TEXT("proposal_kind"), ProposalKind) && Is(Descriptor, TEXT("submission_kind"), TEXT("parameterized")) &&
        Strings(Descriptor, TEXT("selected_entity_ids"), {*RuleId}) && Strings(Descriptor, TEXT("required_inputs"), {TEXT("model_poses")}) &&
        Size(Hints, 2) && Is(Hints, TEXT("confirm_label"), TEXT("Submit Placement")) && Null(Hints, TEXT("decline_label")) &&
        Size(Variant, 5) && Is(Variant, TEXT("variant_id"), ProposalKind) && Is(Variant, TEXT("display_label"), TEXT("Submit Placement")) &&
        Is(Variant, TEXT("interaction_kind"), TEXT("multi_model_placement")) && Is(Variant, TEXT("proposal_schema_ref"), PlacementSchema) &&
        Strings(Variant, TEXT("required_inputs"), {TEXT("model_poses")}) &&
        Size(Constraints, 12) && Strings(Constraints, TEXT("candidate_option_ids"), {TEXT("submit_parameterized_payload")}) &&
        Strings(Constraints, TEXT("entity_kinds"), {TEXT("unit"), TEXT("model")}) &&
        Strings(Constraints, TEXT("placement_kinds"), {TEXT("deployment")}) &&
        Integer(Constraints, TEXT("exact_model_count"), 11) && Integer(Constraints, TEXT("minimum_selections"), 11) &&
        Integer(Constraints, TEXT("maximum_selections"), 11) && Flag(Constraints, TEXT("must_preserve_coherency"), true) &&
        Null(Constraints, TEXT("maximum_distance_in")) && Null(Constraints, TEXT("minimum_enemy_distance_in")) &&
        Null(Constraints, TEXT("may_enter_engagement_range")) && Is(Constraints, TEXT("proposal_schema_ref"), PlacementSchema) &&
        Is(Constraints, TEXT("submission_schema_ref"), TEXT("parameterized-submission.schema.json"));
}

bool IssuedPlacement(const FObject& View, const FObject& Proposal, const FCheckpoint& Checkpoint, FString& RuleId)
{
    const auto Decision = Child(View, TEXT("pending_decision"));
    const auto Option = Single(Decision, TEXT("options"));
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Context = Child(Proposal, TEXT("context"));
    const auto Selection = Child(Child(View, TEXT("battlefield_view")), TEXT("interaction"));
    FString SourceRequest, SourceResult;
    return Size(Decision, 8) && Is(Decision, TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities")) &&
        Is(Decision, TEXT("actor_id"), PlayerA) && Is(Decision, TEXT("request_id"), Checkpoint.RequestId) &&
        Is(Decision, TEXT("decision_type"), DecisionType) && Flag(Decision, TEXT("is_parameterized"), true) &&
        Size(Option, 3) && Is(Option, TEXT("option_id"), TEXT("submit_parameterized_payload")) &&
        Is(Option, TEXT("label"), TEXT("Submit Parameterized Payload")) && Size(Child(Option, TEXT("payload")), 1) &&
        Is(Child(Option, TEXT("payload")), TEXT("submission_kind"), TEXT("parameterized")) &&
        Size(Payload, 1) && Size(Proposal, 22) && SameObject(Child(Payload, TEXT("proposal_request")), Proposal) &&
        Is(Proposal, TEXT("actor_id"), PlayerA) && Is(Proposal, TEXT("player_id"), PlayerA) &&
        Is(Proposal, TEXT("request_id"), Checkpoint.RequestId) && Is(Proposal, TEXT("game_id"), Checkpoint.GameId) &&
        Is(Proposal, TEXT("ruleset_descriptor_hash"), Checkpoint.Ruleset) &&
        Is(Proposal, TEXT("decision_type"), DecisionType) && Is(Proposal, TEXT("setup_step"), TEXT("deploy_armies")) &&
        Is(Proposal, TEXT("proposal_kind"), ProposalKind) && Is(Proposal, TEXT("placement_kind"), TEXT("deployment")) &&
        Alias(Proposal, TEXT("source_decision_request_id"), TEXT("view-request-"), SourceRequest) &&
        !Same(SourceRequest, Checkpoint.RequestId) &&
        Alias(Proposal, TEXT("source_decision_result_id"), TEXT("view-result-"), SourceResult) &&
        Size(Context, 2) && Flag(Context, TEXT("is_attached_rules_unit"), true) &&
        Is(Context, TEXT("source_rule_id"), TEXT("core_rules_deploy_armies")) && Id(Proposal, TEXT("unit_instance_id"), RuleId) &&
        Interaction(Child(Decision, TEXT("interaction")), RuleId) && Size(Selection, 5) &&
        Is(Selection, TEXT("request_id"), Checkpoint.RequestId) && Strings(Selection, TEXT("selected_or_acting_entity_ids"), {*RuleId}) &&
        Items(Selection, TEXT("legal_candidate_refs"), 0) && Items(Selection, TEXT("measurement_overlays"), 0) &&
        Items(Selection, TEXT("path_overlays"), 0);
}

// A deliberately narrow public roster. These are the three supported
// datasheets and their display dimensions, never an attachment eligibility test.
struct FUnitSpec
{
    const TCHAR* Sheet;
    const TCHAR* FirstProfile;
    int32 Count;
    int32 Points;
    int32 Wounds;
    double LengthMm, WidthMm, HeightMm;
    const TCHAR* PointsName;
    // SHA-256 of the complete public source_metadata object in canonical
    // Core 49.5.0 JSON, separately for the unit and its first model profile.
    const TCHAR* UnitSources;
    const TCHAR* FirstProfileSources;
};

constexpr FUnitSpec Leader{TEXT("000001589"), TEXT("000001589:infernal-enrapturess"), 1, 60, 3, 60, 35.5, 90, TEXT("infernal-enrapturess"),
    TEXT("27607db6237911cb571b106789f6a08e791c5cc0edf805085fb4ceb03baa7bee"),
    TEXT("e273785c79d1bf4d7d437e37cc0d631c9e164629e390381e6e2cdb9c6fa4c832")};
constexpr FUnitSpec Guard{TEXT("000001142"), TEXT("000001142:alluress"), 10, 90, 1, 25, 25, 40, TEXT("daemonettes"),
    TEXT("8c51470c5b903b406110e82b6705f11de013e02cf208b0cc910d3610b6748409"),
    TEXT("2f110237218924fe5fcf3d22c7b6f7392d43a15f604b8d62a8d75e49aba53ec8")};
constexpr FUnitSpec Defender{TEXT("000001148"), TEXT("000001148:belakor-epic-hero"), 1, 390, 20, 100, 100, 170, TEXT("belakor"),
    TEXT("6bdf275fb47716718fe86299ee9dc812a1907298a3d87bd5dc82a712538471e4"),
    TEXT("8d33d402700ea21aacbfe046d454618f1f128a836609ea37cd45a93d5b032a52")};
constexpr auto GuardProfile = TEXT("000001142:daemonettes");
constexpr auto GuardSources = TEXT("a57f550af84ef9f9ebde43c57c9a7a4190e7f6c7335fcfa968f3570324608816");

bool Roster(const FObject& Row, bool bAttacker, FString& Army)
{
    const auto Detachment = Child(Row, TEXT("detachment_selection"));
    const auto Warlord = Child(Row, TEXT("warlord_selection"));
    return Size(Row, 16) && Source(Row) && Rules(Row, CatalogVersion) && Id(Row, TEXT("army_id"), Army) &&
        Is(Row, TEXT("player_id"), bAttacker ? PlayerA : PlayerB) &&
        Is(Row, TEXT("force_disposition_id"), bAttacker ? TEXT("take-and-hold") : TEXT("purge-the-foe")) &&
        Is(Row, TEXT("battle_size"), TEXT("strike_force")) &&
        Is(Row, TEXT("points_source_package_id"), TEXT("gw-11e-mfm-2026-12")) &&
        Items(Row, TEXT("enhancement_assignments"), 0) && Items(Row, TEXT("enhancement_point_values"), 0) &&
        Items(Row, TEXT("dedicated_transport_manifests"), 0) && Items(Row, TEXT("attachment_declarations"), bAttacker ? 1 : 0) &&
        Size(Detachment, 4) && Is(Detachment, TEXT("faction_id"), TEXT("chaos-daemons")) &&
        Items(Detachment, TEXT("enhancement_ids"), 0) && Items(Detachment, TEXT("stratagem_ids"), 0) &&
        (bAttacker ? Strings(Detachment, TEXT("detachment_ids"), {TEXT("daemonic-incursion")}) :
            Strings(Detachment, TEXT("detachment_ids"), {TEXT("cavalcade-of-chaos"), TEXT("shadow-legion")})) &&
        Size(Warlord, 4) && Is(Warlord, TEXT("source_id"), bAttacker ?
            TEXT("player-army-list:monster-mash:warlord") : TEXT("player-army-list:cavalcade-shadow-bloodthirster:warlord")) &&
        Is(Warlord, TEXT("model_profile_id"), bAttacker ? Leader.FirstProfile : Defender.FirstProfile) &&
        Integer(Warlord, TEXT("model_index"), 1);
}

FObject BySelection(const FObject& Row, const TCHAR* Key, int32 Count, const FString& Selection)
{
    const auto* Entries = Items(Row, Key, Count);
    if (!Entries) { return {}; }
    for (const auto& Entry : *Entries)
    {
        const auto Object = AsObject(Entry);
        if (Is(Object, TEXT("unit_selection_id"), Selection)) { return Object; }
    }
    return {};
}

bool SelectionMatches(const FObject& Row, const FString& Army, const FString& Selection, const FString& Unit, const FUnitSpec& Spec)
{
    // Section 25's physical instance join uses the army and original
    // selection. Verify the issued unit ID, never create a replacement ID.
    if (!Unit.StartsWith(Army + TEXT(":"), ESearchCase::CaseSensitive) ||
        !Same(Unit.Mid(Army.Len() + 1), Selection)) { return false; }
    const int32 Units = Is(Row, TEXT("player_id"), PlayerA) ? 2 : 1;
    const auto Selected = BySelection(Row, TEXT("unit_selections"), Units, Selection);
    const auto Price = BySelection(Row, TEXT("unit_points"), Units, Selection);
    const FString PriceSheet = FString(TEXT("gw-11e-mfm-2026-12:faction:chaos-daemons:unit:units-")) + Spec.PointsName;
    const FString PriceLine = PriceSheet + TEXT(":cost:your-unit-costs");
    const auto* Profiles = Items(Selected, TEXT("model_profile_selections"), Spec.Count == 1 ? 1 : 2);
    return Profiles && Size(Selected, 5) && Is(Selected, TEXT("datasheet_id"), Spec.Sheet) &&
        Items(Selected, TEXT("mustering_option_selections"), 0) && Items(Selected, TEXT("wargear_selections"), 0) &&
        Size(Price, 3) && Integer(Price, TEXT("points"), Spec.Points) &&
        Is(Price, TEXT("source_id"), PriceSheet + TEXT(";") + PriceLine + TEXT(";") + PriceLine + TEXT(":1")) &&
        Is(AsObject((*Profiles)[0]), TEXT("model_profile_id"), Spec.FirstProfile) &&
        Integer(AsObject((*Profiles)[0]), TEXT("model_count"), 1) &&
        (Spec.Count == 1 || (Is(AsObject((*Profiles)[1]), TEXT("model_profile_id"), GuardProfile) &&
            Integer(AsObject((*Profiles)[1]), TEXT("model_count"), Spec.Count - 1)));
}

bool Geometry(const FObject& Model, const FObject& Card, const FUnitSpec& Spec, const FString& Profile)
{
    const auto Physical = Child(Model, TEXT("geometry"));
    const auto Shape = Child(Physical, TEXT("support_shape"));
    const auto Center = Child(Shape, TEXT("center"));
    const auto Base = Child(Card, TEXT("base_size"));
    const auto Display = Child(Card, TEXT("geometry"));
    const auto Part = Single(Display, TEXT("parts"));
    const bool bOval = Spec.LengthMm != Spec.WidthMm;
    const auto Kind = bOval ? TEXT("oval") : TEXT("circular");
    const double Length = Spec.LengthMm / 25.4;
    const double Width = Spec.WidthMm / 25.4;
    // All four profiles use a single catalog footprint. Equal dimensions
    // alone cannot identify which Bodyguard profile supplied the geometry.
    for (const auto& Record : {Physical, Display})
    {
        if (!Is(Record, TEXT("geometry_source_kind"), TEXT("catalog_geometry_record")) ||
            !Is(Record, TEXT("geometry_source_id"), TEXT("model-geometry:") + Profile) ||
            !Is(Record, TEXT("height_source_kind"), TEXT("catalog_geometry_record")) ||
            !Is(Record, TEXT("height_source_id"), Profile + TEXT(":height")) ||
            !Dimension(Record, TEXT("height_inches"), Spec.HeightMm / 25.4)) { return false; }
    }
    if (!Size(Physical, 8) || !Size(Display, 7) || !Size(Part, 6) || !Size(Base, 5) ||
        !Is(Base, TEXT("base_size_id"), TEXT("base-size:") + Profile) || !Is(Physical, TEXT("measurement_basis"), TEXT("base")) ||
        !Size(Shape, 7) || !Size(Center, 2) || !Dimension(Center, TEXT("x_inches"), 0) || !Dimension(Center, TEXT("y_inches"), 0) ||
        !Dimension(Shape, TEXT("rotation_degrees"), 0) || !Items(Shape, TEXT("vertices"), 0) ||
        !SameObject(Shape, Single(Physical, TEXT("measurement_shapes"))) ||
        !Is(Base, TEXT("kind"), Kind) || !Is(Display, TEXT("footprint_kind"), Kind) ||
        !Is(Part, TEXT("part_id"), TEXT("base")) || !Is(Part, TEXT("footprint_kind"), Kind) ||
        !Dimension(Part, TEXT("offset_x_inches"), 0) || !Dimension(Part, TEXT("offset_y_inches"), 0) ||
        !Dimension(Part, TEXT("radius_x_inches"), Length / 2) || !Dimension(Part, TEXT("radius_y_inches"), Width / 2))
    { return false; }
    if (bOval)
    {
        return Is(Shape, TEXT("kind"), TEXT("ellipse")) && Null(Shape, TEXT("radius_inches")) &&
            Dimension(Shape, TEXT("length_inches"), Length) && Dimension(Shape, TEXT("width_inches"), Width) &&
            Null(Base, TEXT("diameter_mm")) && Dimension(Base, TEXT("length_mm"), Spec.LengthMm) &&
            Dimension(Base, TEXT("width_mm"), Spec.WidthMm);
    }
    return Is(Shape, TEXT("kind"), TEXT("circle")) && Null(Shape, TEXT("length_inches")) && Null(Shape, TEXT("width_inches")) &&
        Dimension(Shape, TEXT("radius_inches"), Width / 2) && Dimension(Base, TEXT("diameter_mm"), Spec.WidthMm) &&
        Null(Base, TEXT("length_mm")) && Null(Base, TEXT("width_mm"));
}

bool VisibleCard(const FObject& Card, const FString& UnitId, const FUnitSpec& Spec, const TCHAR* ExpectedSources)
{
    const auto Redaction = Child(Card, TEXT("redaction"));
    const auto Metadata = Child(Card, TEXT("source_metadata"));
    // Equal bases do not establish which profile supplied the card. Some
    // profiles cite catalog entries without an explicit geometry source.
    return Size(Metadata, 3) && Source(Metadata) && Same(ProjectionHash(Metadata), ExpectedSources) &&
        Is(Card, TEXT("unit_instance_id"), UnitId) &&
        Is(Card, TEXT("datasheet_id"), Spec.Sheet) && Is(Card, TEXT("visible_status"), TEXT("visible")) &&
        Flag(Redaction, TEXT("hidden"), false) && Null(Redaction, TEXT("reason"));
}

// The defender was already placed by Core. Both views of that placement
// must agree before allowing the common board reader's token to be shown.
bool DefenderPose(const FObject& Pose, bool bBoard)
{
    const auto Position = Child(Pose, TEXT("position"));
    return Size(Pose, 2) && Size(Position, 3) && (bBoard || Size(Child(Pose, TEXT("facing")), 1)) &&
        Dimension(Position, bBoard ? TEXT("x_inches") : TEXT("x"), 40.8) &&
        Dimension(Position, bBoard ? TEXT("y_inches") : TEXT("y"), 2.4) &&
        Dimension(Position, bBoard ? TEXT("z_inches") : TEXT("z"), 0) &&
        (bBoard ? Dimension(Pose, TEXT("facing_degrees"), 0) : Dimension(Child(Pose, TEXT("facing")), TEXT("degrees"), 0));
}

bool DefenderPlacement(const FObject& State, const FString& ArmyId, FString& UnitId, FString& ModelId)
{
    const auto Army = Single(State, TEXT("placed_armies"));
    const auto Unit = Single(Army, TEXT("unit_placements"));
    const auto Model = Single(Unit, TEXT("model_placements"));
    return Size(Army, 3) && Size(Unit, 4) && Size(Model, 5) &&
        Items(State, TEXT("removed_model_ids"), 0) && Is(Army, TEXT("player_id"), PlayerB) &&
        Is(Army, TEXT("army_id"), ArmyId) && Is(Unit, TEXT("army_id"), ArmyId) && Is(Model, TEXT("army_id"), ArmyId) &&
        Is(Unit, TEXT("player_id"), PlayerB) && Is(Model, TEXT("player_id"), PlayerB) &&
        Id(Unit, TEXT("unit_instance_id"), UnitId) && Is(Model, TEXT("unit_instance_id"), UnitId) &&
        Id(Model, TEXT("model_instance_id"), ModelId) && DefenderPose(Child(Model, TEXT("pose")), false);
}

struct FInventory
{
    FObject Units, Cards, Models;
    const FArray* Requested;
    FString RuleId, DefenderId;
    TSet<FString> Seen;

    bool CheckUnit(const FString& UnitId, const FUnitSpec& Spec, int32 Offset)
    {
        const bool bPlaced = Offset == INDEX_NONE;
        const auto Owner = bPlaced ? PlayerB : PlayerA;
        const auto Unit = Child(Units, *UnitId);
        const auto* Members = Items(Unit, TEXT("model_instance_ids"), Spec.Count);
        if (!Members || !VisibleCard(Unit, UnitId, Spec, Spec.UnitSources) || !Is(Unit, TEXT("owner_player_id"), Owner)) { return false; }
        for (int32 Index = 0; Index < Spec.Count; ++Index)
        {
            FString Member;
            if (!Id((*Members)[Index], Member) || Seen.Contains(Member) || Field(Units, *Member) || Same(Member, RuleId) ||
                (bPlaced ? !Same(Member, DefenderId) : !Is((*Requested)[Offset + Index], Member))) { return false; }
            const auto Model = Child(Models, *Member);
            const auto Context = Child(Model, TEXT("state_context"));
            const auto Card = Child(Cards, *Member);
            const auto Profile = Index == 0 ? Spec.FirstProfile : GuardProfile;
            // Native 49.5.0 muster numbers models from one within each
            // profile. Check the issued bearer without replacing its ID.
            const int32 Ordinal = Index == 0 ? 1 : Index;
            if (!Same(Member, FString::Printf(TEXT("%s:%s:%03d"), *UnitId, Profile, Ordinal))) { return false; }
            if (!Size(Model, 9) || !Is(Model, TEXT("entity_kind"), TEXT("model")) ||
                !Is(Model, TEXT("model_instance_id"), Member) || !Is(Model, TEXT("unit_instance_id"), UnitId) ||
                !Is(Model, TEXT("rules_unit_instance_id"), bPlaced ? UnitId : RuleId) || !Is(Model, TEXT("owner_player_id"), Owner) ||
                !Is(Model, TEXT("state"), bPlaced ? TEXT("placed") : TEXT("undeployed")) ||
                !(bPlaced ? DefenderPose(Child(Model, TEXT("pose")), true) : Null(Model, TEXT("pose"))) ||
                !Size(Context, 2) || !Null(Context, TEXT("reserve_kind")) || !Null(Context, TEXT("transport_unit_instance_id")) ||
                !VisibleCard(Card, UnitId, Spec, Index == 0 ? Spec.FirstProfileSources : GuardSources) ||
                !Is(Card, TEXT("model_instance_id"), Member) ||
                !Is(Card, TEXT("model_profile_id"), Profile) ||
                !Integer(Card, TEXT("starting_wounds"), Spec.Wounds) || !Integer(Card, TEXT("wounds_remaining"), Spec.Wounds) ||
                !Geometry(Model, Card, Spec, Profile)) { return false; }
            Seen.Add(Member);
        }
        return true;
    }
};

bool Membership(const FObject& View, const FObject& Proposal, const FString& RuleId)
{
    const auto* Rosters = Items(View, TEXT("public_army_rosters"), 2);
    const auto* Components = Items(Proposal, TEXT("component_unit_instance_ids"), 2);
    const auto* Requested = Items(Proposal, TEXT("model_instance_ids"), 11);
    if (!Rosters || !Components || !Requested) { return false; }
    const auto A = AsObject((*Rosters)[0]);
    const auto B = AsObject((*Rosters)[1]);
    const auto Declaration = Single(A, TEXT("attachment_declarations"));
    FString ArmyA, ArmyB, LeaderKey, GuardKey, DefenderKey, LeaderId, GuardId, DefenderUnit, DefenderModel;
    if (!Roster(A, true, ArmyA) || !Roster(B, false, ArmyB) || Same(ArmyA, ArmyB) ||
        !Size(Declaration, 2) || !Id(Declaration, TEXT("source_unit_selection_id"), LeaderKey) ||
        !Id(Declaration, TEXT("bodyguard_unit_selection_id"), GuardKey) || Same(LeaderKey, GuardKey) ||
        !Is(Child(A, TEXT("warlord_selection")), TEXT("unit_selection_id"), LeaderKey) ||
        !Id(Child(B, TEXT("warlord_selection")), TEXT("unit_selection_id"), DefenderKey) ||
        !Id((*Components)[0], GuardId) || !Id((*Components)[1], LeaderId) ||
        !RuleId.StartsWith(TEXT("attached-unit:"), ESearchCase::CaseSensitive) ||
        !Same(RuleId.Mid(FCString::Strlen(TEXT("attached-unit:"))), GuardId) ||
        !DefenderPlacement(Child(View, TEXT("battlefield_state")), ArmyB, DefenderUnit, DefenderModel) ||
        !SelectionMatches(A, ArmyA, LeaderKey, LeaderId, Leader) || !SelectionMatches(A, ArmyA, GuardKey, GuardId, Guard) ||
        !SelectionMatches(B, ArmyB, DefenderKey, DefenderUnit, Defender)) { return false; }

    // Ordered proposal membership must match the full union of the two
    // physical unit cards. All three maps are closed over those 11 plus B.
    const auto Board = Child(Child(View, TEXT("battlefield_view")), TEXT("authoritative"));
    FInventory Inventory{Child(View, TEXT("unit_display_by_id")), Child(View, TEXT("model_display_by_id")),
        Child(Board, TEXT("models_by_id")), Requested, RuleId, DefenderModel, {}};
    return Size(Inventory.Units, 3) && !Field(Inventory.Units, *RuleId) &&
        Size(Inventory.Models, 12) && Size(Inventory.Cards, 12) &&
        Inventory.CheckUnit(GuardId, Guard, 0) && Inventory.CheckUnit(LeaderId, Leader, Guard.Count) &&
        Inventory.CheckUnit(DefenderUnit, Defender, INDEX_NONE) && Inventory.Seen.Num() == 12;
}
}

bool ReadMetadata(const TSharedPtr<FJsonObject>& Metadata, const FString& Viewer, FCheckpoint& Out)
{
    Out = {};
    FCheckpoint Checked;
    Checked.Viewer = Viewer;
    const auto Visibility = Child(Metadata, TEXT("visibility"));
    const auto Status = Child(Metadata, TEXT("lifecycle_status"));
    const auto Cursor = Field(Metadata, TEXT("event_cursor"));
    Boundary::FReadError Error;
    if ((!Same(Viewer, PlayerA) && !Same(Viewer, PlayerB)) ||
        !Is(Metadata, TEXT("schema_version"), TEXT("session-metadata-v47-contract")) ||
        !Is(Metadata, TEXT("server_contract_version"), TEXT("49.5.0")) ||
        !Is(Metadata, TEXT("engine_version"), TEXT("0.1.0")) ||
        !Is(Metadata, TEXT("engine_build_id"), TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326")) ||
        !Id(Metadata, TEXT("session_id"), Checked.SessionId) || !Id(Metadata, TEXT("game_id"), Checked.GameId) ||
        !Boundary::ReadExactRevision(Field(Metadata, TEXT("session_revision")), Checked.Revision, Error) || Checked.Revision <= 0 ||
        !Cursor || Cursor->Type != EJson::String || !Cursor->TryGetString(Checked.Cursor) ||
        Checked.Cursor.TrimStartAndEnd().IsEmpty() || Checked.Cursor.Len() > 2048 ||
        !Id(Metadata, TEXT("projection_state_hash"), Checked.ProjectionHash) || !HexDigest(Checked.ProjectionHash) ||
        !Is(Metadata, TEXT("session_state"), TEXT("active")) || !Null(Metadata, TEXT("terminal_reason")) ||
        !Null(Metadata, TEXT("last_activity_at")) || !Size(Visibility, 6) ||
        !Is(Visibility, TEXT("role"), TEXT("player")) || !Is(Visibility, TEXT("player_id"), Viewer) ||
        !Integer(Visibility, TEXT("delay_revisions"), 0) || !Flag(Visibility, TEXT("may_mutate_lifecycle"), false) ||
        !Flag(Visibility, TEXT("omniscient"), false) || !Flag(Visibility, TEXT("may_submit_decision"), true) ||
        !Size(Status, 7) || !Is(Status, TEXT("stage"), TEXT("setup")) ||
        !Is(Status, TEXT("status_kind"), TEXT("waiting_for_decision")) || !Is(Status, TEXT("actor_id"), PlayerA) ||
        !Is(Status, TEXT("decision_type"), DecisionType) ||
        !Alias(Status, TEXT("pending_request_id"), TEXT("view-request-"), Checked.RequestId) ||
        !Null(Status, TEXT("payload")) || !Null(Status, TEXT("message"))) { return false; }

    // Public 49.5.0 current_tournament_muster("monster-mash") catalog and
    // RulesetDescriptor.warhammer_40000_eleventh_chapter_approved_2026_27().
    if (!Source(Metadata) || !Rules(Metadata, TEXT("core-v2-phase14a-ca2026-27")) || !Items(Metadata, TEXT("rules_overlay_ids"), 0) ||
        !Id(Metadata, TEXT("source_hash"), Checked.SourceHash) ||
        !Same(Checked.SourceHash, CatalogSourceHash) ||
        !Id(Metadata, TEXT("ruleset_descriptor_hash"), Checked.Ruleset) ||
        !Same(Checked.Ruleset, TEXT("da187189f7dadcc49b7681a3d81bdbb37b1587ce8e37ed54eb146f8d40e05465"))) { return false; }
    Out = MoveTemp(Checked);
    return true;
}

bool ReadProjection(const TSharedPtr<FJsonObject>& Envelope, const FCheckpoint& Checkpoint, FLiveCoreState& Candidate)
{
    Candidate.AttachedDeployment.Reset();
    Candidate.TerrainAreas.Reset();
    TArray<FLiveCoreTerrainArea> Areas;
    const auto View = Child(Envelope, TEXT("projection"));
    const auto Proposal = Child(View, TEXT("pending_proposal"));
    FString RuleId;
    if (!Same(Candidate.ViewerPlayerId, Checkpoint.Viewer) || !Setup(Envelope, View, Checkpoint) ||
        !IssuedPlacement(View, Proposal, Checkpoint, RuleId) || !MissionSetup(View, Proposal, Checkpoint.GameId, Areas) ||
        !Membership(View, Proposal, RuleId)) { return false; }

    Candidate.TerrainAreas = MoveTemp(Areas);
    // Both authenticated views contain a public deployment request. Only
    // the actor gets a summary. Never transfer the request into an editor.
    if (Same(Checkpoint.Viewer, PlayerA))
    {
        Candidate.AttachedDeployment = MakeShared<FLiveCoreAttachedDeployment>(
            FLiveCoreAttachedDeployment{Leader.Count, Guard.Count});
    }
    return true;
}
}
