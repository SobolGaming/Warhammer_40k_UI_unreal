#include "LiveCore/DelayedSpectatorSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "LiveCore/LiveCoreSession.h"
#include "Interfaces/IHttpRequest.h"
#include "Misc/AutomationTest.h"

namespace DelayedSpectatorTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
const FString Origin = TEXT("http://127.0.0.1:8765");
const FString Id = TEXT("session-synthetic-watch");
const FString URL = Origin + TEXT("/sessions/") + Id;

// Synthetic controls for the fields read by the observer. Deliberately include
// arbitrary labels in ignored fields to exercise the display boundary.
const FString Metadata = TEXT(R"({
    "schema_version":"session-metadata-v47-contract",
    "server_contract_version":"49.3.0",
    "engine_build_id":"warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f",
    "session_id":"session-synthetic-watch","game_id":"synthetic-watch",
    "session_revision":17,"session_state":"active","last_activity_at":null,"terminal_reason":null,
    "visibility":{"role":"delayed_spectator","player_id":null,"delay_revisions":1,
        "may_mutate_lifecycle":false,"may_submit_decision":false,"omniscient":false},
    "lifecycle_status":{"stage":"setup","status_kind":"waiting_for_decision","message":"ignored label",
        "actor_id":"ignored actor","pending_request_id":"ignored request","decision_type":"ignored decision",
        "payload":{"text":"ignored payload"}}
})");

TArray<uint8> Bytes(const FString& Text)
{
    const FTCHARToUTF8 Utf8(*Text);
    TArray<uint8> Result;
    Result.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
    return Result;
}

FString Change(const TCHAR* From, const TCHAR* To)
{
    return Metadata.Replace(From, To, ESearchCase::CaseSensitive);
}
}

struct FDelayedSpectatorTestAccess
{
    static TSharedRef<FDelayedSpectatorSession> Offline(const FString& Credential = TEXT("synthetic-observer"),
        const TCHAR* CommandLine = TEXT(""))
    {
        auto Session = MakeShared<FDelayedSpectatorSession>(CommandLine);
        Session->SyntheticCredential = Credential;
        return Session;
    }

    static FHttpRequestPtr Pending(const FDelayedSpectatorSession& Session) { return Session.ActiveRequest; }

    static void Reply(FDelayedSpectatorSession& Session, const FHttpRequestPtr& Request, int32 Status,
        const FString& Text, const FString& URL = DelayedSpectatorTests::URL)
    {
        const auto Body = DelayedSpectatorTests::Bytes(Text);
        Session.Receive(Request, Status, URL, Status == 0 ? nullptr : &Body);
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorPolicyTest,
    "Warhammer.LiveCore.Unit.DelayedSpectator.Policy", DelayedSpectatorTests::Flags)
bool FDelayedSpectatorPolicyTest::RunTest(const FString&)
{
    using namespace DelayedSpectatorTests;
    FDelayedSpectatorDetails Details;
    using LiveCoreProtocol::ECoreProfile;
    const auto Read = [&](const FString& Body, ECoreProfile Profile = ECoreProfile::Core493)
    {
        return LiveCoreProtocol::ReadDelayedSpectator(Bytes(Body), Id, -1, Profile, Details);
    };
    TestTrue(TEXT("Setup status"), Read(Metadata) && Details.Lifecycle == TEXT("active") &&
        Details.Stage == TEXT("setup") && Details.Revision == 17);
    TestTrue(TEXT("Battle status"), Read(Change(TEXT("setup"), TEXT("battle"))) && Details.Stage == TEXT("battle"));
    for (const TCHAR* Kind : {TEXT("invalid"), TEXT("unsupported")})
    {
        const FString Delayed = Change(TEXT("waiting_for_decision"), Kind);
        for (const TCHAR* Stage : {TEXT("setup"), TEXT("battle")})
        {
            TestTrue(TEXT("A committed rejection retains only public status"),
                Read(Delayed.Replace(TEXT("setup"), Stage)) && Details.Stage == Stage &&
                Details.Lifecycle == TEXT("active") && Details.Revision == 17);
        }
        TestFalse(TEXT("A rejected action cannot be a creation status"), Read(Delayed.Replace(TEXT("active"), TEXT("created"))));
    }
    TestTrue(TEXT("Delayed creation"), Read(Change(TEXT("active"), TEXT("created"))
        .Replace(TEXT("waiting_for_decision"), TEXT("advanced"))) && Details.Lifecycle == TEXT("created"));
    TestTrue(TEXT("Terminal status"), Read(Change(TEXT("active"), TEXT("terminal"))
        .Replace(TEXT("setup"), TEXT("complete")).Replace(TEXT("waiting_for_decision"), TEXT("terminal"))
        .Replace(TEXT("\"terminal_reason\":null"), TEXT("\"terminal_reason\":{\"code\":\"game_complete\",\"message\":\"ignored\"}")))
        && Details.Lifecycle == TEXT("terminal") && Details.Stage == TEXT("complete"));

    const auto Reject = [&](const TCHAR* From, const TCHAR* To)
    {
        TestFalse(FString::Printf(TEXT("Reject changed %s"), From), Read(Change(From, To)));
    };
    Reject(TEXT("session-metadata-v47-contract"), TEXT("session-metadata-v46-contract"));
    Reject(TEXT("49.3.0"), TEXT("49.2.0"));
    TestFalse(TEXT("Invalid observer profile"), Read(Metadata, ECoreProfile::Invalid));
    const FString PlayerPreview = Change(TEXT("49.3.0"), TEXT("49.5.0")).Replace(
        TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"),
        TEXT("e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326"));
    TestFalse(TEXT("Even matching 49.5 setup metadata is outside the observer profile"),
        Read(PlayerPreview, ECoreProfile::Core495));
    const FString SetupPreview = Change(TEXT("49.3.0"), TEXT("49.6.0")).Replace(
        TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"),
        TEXT("4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd"));
    TestFalse(TEXT("Matching 49.6 player setup metadata cannot enable delayed observation"),
        Read(SetupPreview, ECoreProfile::Core496));
    TestFalse(TEXT("49.3 rejects the 49.4 version alone"), Read(Change(TEXT("49.3.0"), TEXT("49.4.0"))));
    Reject(TEXT("c139c8bd"), TEXT("c139c8bD"));
    Reject(TEXT("session-synthetic-watch"), TEXT("session-Synthetic-watch"));
    Reject(TEXT("\"game_id\":\"synthetic-watch\""), TEXT("\"game_id\":\"other\""));
    Reject(TEXT("\"last_activity_at\":null"), TEXT("\"last_activity_at\":\"hidden\""));
    Reject(TEXT("\"terminal_reason\":null"), TEXT("\"terminal_reason\":{}"));
    Reject(TEXT("active"), TEXT("not_a_state"));
    Reject(TEXT("active"), TEXT("terminal"));
    Reject(TEXT("waiting_for_decision"), TEXT("terminal"));
    Reject(TEXT("waiting_for_decision"), TEXT("unrecognized"));
    Reject(TEXT("setup"), TEXT("complete"));
    Reject(TEXT("setup"), TEXT("untrusted stage"));
    Reject(TEXT("delayed_spectator"), TEXT("player"));
    Reject(TEXT("delayed_spectator"), TEXT("administrator"));
    Reject(TEXT("delayed_spectator"), TEXT("Delayed_spectator"));
    Reject(TEXT("\"player_id\":null"), TEXT("\"player_id\":\"player-a\""));
    Reject(TEXT("\"player_id\":null,"), TEXT(""));
    Reject(TEXT("\"delay_revisions\":1"), TEXT("\"delay_revisions\":0"));
    Reject(TEXT("\"delay_revisions\":1"), TEXT("\"delay_revisions\":1.0"));
    Reject(TEXT("\"may_mutate_lifecycle\":false"), TEXT("\"may_mutate_lifecycle\":true"));
    Reject(TEXT("\"may_submit_decision\":false"), TEXT("\"may_submit_decision\":true"));
    Reject(TEXT("\"omniscient\":false"), TEXT("\"omniscient\":true"));
    Reject(TEXT("\"omniscient\":false"), TEXT("\"omniscient\":\"false\""));
    Reject(TEXT("\"omniscient\":false"), TEXT("\"omniscient\":false,\"extra\":false"));
    Reject(TEXT("\"session_revision\":17"), TEXT("\"session_revision\":-1"));
    Reject(TEXT("\"session_revision\":17"), TEXT("\"session_revision\":1.7"));
    Reject(TEXT("\"session_revision\":17"), TEXT("\"session_revision\":17,\"session_revision\":17"));
    TestFalse(TEXT("Bounded UTF-8"), LiveCoreProtocol::ReadDelayedSpectator({0xff}, Id, -1, ECoreProfile::Core493, Details));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorMetadataTest,
    "Warhammer.LiveCore.Unit.DelayedSpectator.MetadataOnly", DelayedSpectatorTests::Flags)
bool FDelayedSpectatorMetadataTest::RunTest(const FString&)
{
    using namespace DelayedSpectatorTests;
    using Access = FDelayedSpectatorTestAccess;
    for (const TCHAR* Invalid : {TEXT("-WarhammerCoreVersion=46.0.0"), TEXT("-WarhammerCoreVersion="),
        TEXT("-WarhammerCoreVersion=49.5.0"), TEXT("-WarhammerCoreVersion=49.6.0"),
        TEXT("-WarhammerCoreVersion=49.4.1"), TEXT("--WarhammerCoreVersion=49.4.0"),
        TEXT("-WarhammerCoreVersion=49.4.0 -WarhammerCoreVersion=49.3.0"),
        TEXT("-WarhammerCoreVersion=49.4.0 -WarhammerCoreVersion=49.4.0")})
    {
        const auto Blocked = MakeShared<FDelayedSpectatorSession>(Invalid);
        TestTrue(TEXT("Incompatible observer stops before opening"), !Blocked->CanOpen() &&
            !Blocked->CanRefresh() && !Access::Pending(Blocked.Get()) && !Blocked->GetState().Error.IsEmpty());
    }
    const auto Session = Access::Offline();
    for (const TCHAR* BadOrigin : {TEXT("http://example.invalid:8765"), TEXT("http://127.0.0.1:80"),
        TEXT("http://127.0.0.1:8765/path"), TEXT("http://127.0.0.1:8765@elsewhere")})
    {
        Session->Open(BadOrigin, Id);
        TestTrue(TEXT("Invalid host stays offline"), Session->CanOpen() && !Access::Pending(Session.Get()));
    }
    for (const TCHAR* BadId : {TEXT(""), TEXT("session-"), TEXT("session-x/events"), TEXT("session-x%2Fy"),
        TEXT("session-x?query"), TEXT("session-x#frag"), TEXT("other")})
    {
        Session->Open(Origin, BadId);
        TestTrue(TEXT("Invalid ID stays offline"), Session->CanOpen() && !Access::Pending(Session.Get()));
    }
    for (const TCHAR* Credential : {TEXT(""), TEXT("line\nbreak"), TEXT("two words")})
    {
        const auto Denied = Access::Offline(Credential);
        Denied->Open(Origin, Id);
        TestTrue(TEXT("No credential fallback"), !Access::Pending(Denied.Get()) && !Denied->GetState().Error.IsEmpty());
    }

    Session->Open(Origin + TEXT("/"), Id);
    const auto Request = Access::Pending(Session.Get());
    if (!TestTrue(TEXT("Open prepared a request"), Request.IsValid())) { return false; }
    TestTrue(TEXT("One metadata GET with spectator authorization"), Request->GetURL().Equals(URL, ESearchCase::CaseSensitive) &&
        Request->GetVerb().Equals(TEXT("GET"), ESearchCase::CaseSensitive) && Request->GetContent().IsEmpty() &&
        Request->GetHeader(TEXT("Authorization")).Equals(TEXT("Bearer synthetic-observer"), ESearchCase::CaseSensitive));
    Session->Open(Origin, TEXT("session-another"));
    Session->Refresh();
    TestTrue(TEXT("No concurrent request"), Request == Access::Pending(Session.Get()) && Session->GetState().bBusy);
    Access::Reply(Session.Get(), Request, 200, Metadata, URL + TEXT("/other"));
    TestTrue(TEXT("Redirected reply discarded"), !Session->GetState().Details.IsSet() && Session->CanRefresh());
    Session->Refresh();
    const auto Next = Access::Pending(Session.Get());
    TestTrue(TEXT("Refresh stays bound"), Next && Next != Request && Next->GetURL().Equals(URL, ESearchCase::CaseSensitive) &&
        Next->GetVerb().Equals(TEXT("GET"), ESearchCase::CaseSensitive));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorProfileTest,
    "Warhammer.LiveCore.Unit.DelayedSpectator.Profile", DelayedSpectatorTests::Flags)
bool FDelayedSpectatorProfileTest::RunTest(const FString&)
{
    using namespace DelayedSpectatorTests;
    using Access = FDelayedSpectatorTestAccess;
    const TCHAR* OldBuild = TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f");
    const TCHAR* NewBuild = TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021");
    const FString VersionOnly = Change(TEXT("49.3.0"), TEXT("49.4.0"));
    const FString BuildOnly = Change(OldBuild, NewBuild);
    const FString Active = VersionOnly.Replace(OldBuild, NewBuild);
    const FString Created = Active.Replace(TEXT("active"), TEXT("created"))
        .Replace(TEXT("waiting_for_decision"), TEXT("advanced"));
    const FString Terminal = Active.Replace(TEXT("active"), TEXT("terminal"))
        .Replace(TEXT("setup"), TEXT("complete")).Replace(TEXT("waiting_for_decision"), TEXT("terminal"))
        .Replace(TEXT("\"terminal_reason\":null"), TEXT("\"terminal_reason\":{\"code\":\"game_complete\",\"message\":\"ignored\"}"));
    for (const TCHAR* Selector : {TEXT(""), TEXT("-WarhammerCoreVersion=49.3.0")})
    {
        const auto Previous = Access::Offline(TEXT("synthetic-observer"), Selector);
        Previous->Open(Origin, Id);
        for (const FString& Wrong : {Active, VersionOnly, BuildOnly})
        {
            Access::Reply(Previous.Get(), Access::Pending(Previous.Get()), 200, Wrong);
            TestTrue(TEXT("49.3 rejects mismatched version or build"), Previous->CanRefresh() &&
                !Previous->GetState().Details.IsSet() && !Previous->GetState().Error.IsEmpty());
            Previous->Refresh();
        }
        Access::Reply(Previous.Get(), Access::Pending(Previous.Get()), 200, Metadata);
        TestTrue(TEXT("49.3 remains bound after rejected reads"), Previous->GetState().Details.IsSet());
    }

    const auto Watch = Access::Offline(TEXT("synthetic-observer"), TEXT("-WarhammerCoreVersion=49.4.0"));
    const auto& State = Watch->GetState();
    Watch->Open(Origin, Id);
    const auto First = Access::Pending(Watch.Get());
    if (!TestTrue(TEXT("49.4 uses only the known metadata endpoint"), First && First->GetURL() == URL &&
        First->GetVerb() == TEXT("GET") && First->GetContent().IsEmpty() &&
        First->GetHeader(TEXT("Authorization")) == TEXT("Bearer synthetic-observer"))) { return false; }
    Access::Reply(Watch.Get(), First, 200, Created);
    Watch->ReadMissions();
    TestTrue(TEXT("Created stays metadata-only"), !Watch->CanReadMissions() && !Access::Pending(Watch.Get()));
    TestTrue(TEXT("49.4 created setup"), State.Details.IsSet() && State.Details->Lifecycle == TEXT("created") &&
        State.Details->Stage == TEXT("setup") && State.Details->Revision == 17);
    Watch->Refresh();
    Access::Reply(Watch.Get(), First, 200, Active);
    TestTrue(TEXT("Late created read cannot satisfy refresh"), State.bBusy && !State.Details.IsSet());
    for (const FString& Wrong : {Metadata, VersionOnly, BuildOnly,
        Active.Replace(TEXT("0a6c9c22"), TEXT("0A6c9c22"), ESearchCase::CaseSensitive),
        Active.Replace(TEXT("delayed_spectator"), TEXT("player")),
        Active.Replace(TEXT("\"delay_revisions\":1"), TEXT("\"delay_revisions\":0")),
        Active.Replace(TEXT("\"may_submit_decision\":false"), TEXT("\"may_submit_decision\":true")),
        Active.Replace(TEXT("\"session_revision\":17"), TEXT("\"session_revision\":16")),
        Active.Replace(TEXT("setup"), TEXT("battle")), Terminal})
    {
        Access::Reply(Watch.Get(), Access::Pending(Watch.Get()), 200, Wrong);
        TestTrue(TEXT("49.4 rejects incompatible or out-of-scope replies"), Watch->CanRefresh() &&
            State.LastHttpStatus == 200 && !State.Details.IsSet() && !State.Error.IsEmpty());
        Watch->Refresh();
    }
    Access::Reply(Watch.Get(), Access::Pending(Watch.Get()), 200, Active);
    TestTrue(TEXT("49.4 active setup retained only after validation"), State.Details.IsSet() &&
        State.Details->Lifecycle == TEXT("active") && State.Details->Stage == TEXT("setup") &&
        State.Details->Revision == 17 && State.Error.IsEmpty());
    Watch->Refresh();
    Access::Reply(Watch.Get(), Access::Pending(Watch.Get()), 403, Active);
    TestTrue(TEXT("49.4 permission loss clears details"), State.LastHttpStatus == 403 &&
        !State.Details.IsSet() && !State.Error.IsEmpty());
    for (const FString& Regressed : {Created, Created.Replace(TEXT("\"session_revision\":17"), TEXT("\"session_revision\":18"))})
    {
        Watch->Refresh();
        Access::Reply(Watch.Get(), Access::Pending(Watch.Get()), 200, Regressed);
        TestTrue(TEXT("49.4 cannot return to created after active even across errors"), Watch->CanRefresh() &&
            State.LastHttpStatus == 200 && !State.Details.IsSet() && !State.Error.IsEmpty());
    }
    Watch->Refresh();
    Access::Reply(Watch.Get(), Access::Pending(Watch.Get()), 200, Active);
    TestTrue(TEXT("Rejected lifecycle does not raise the revision floor"), State.Details.IsSet() &&
        State.Details->Lifecycle == TEXT("active") && State.Details->Revision == 17 && State.Error.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorRefreshTest,
    "Warhammer.LiveCore.Unit.DelayedSpectator.Refresh", DelayedSpectatorTests::Flags)
bool FDelayedSpectatorRefreshTest::RunTest(const FString&)
{
    using namespace DelayedSpectatorTests;
    using Access = FDelayedSpectatorTestAccess;
    const auto Session = Access::Offline();
    const auto& State = Session->GetState();
    Session->Open(Origin, Id);
    const auto First = Access::Pending(Session.Get());
    Access::Reply(Session.Get(), First, 200, Metadata);
    Session->ReadMissions();
    TestTrue(TEXT("Default 49.3 stays metadata-only"), !Session->CanReadMissions() && !Access::Pending(Session.Get()));
    TestTrue(TEXT("Validated status only"), State.Details.IsSet() && State.Details->Revision == 17 &&
        State.Details->Lifecycle == TEXT("active") && State.Details->Stage == TEXT("setup") && State.Error.IsEmpty());
    Session->Refresh();
    TestTrue(TEXT("Pending read clears details"), State.bBusy && !State.Details.IsSet() && State.LastHttpStatus == 0);
    Access::Reply(Session.Get(), First, 200, Metadata);
    TestTrue(TEXT("Late response cannot satisfy refresh"), State.bBusy && !State.Details.IsSet());
    for (int32 Status : {403, 401, 404, 500, 0})
    {
        Access::Reply(Session.Get(), Access::Pending(Session.Get()), Status, TEXT("ignored response"));
        TestTrue(TEXT("Access or transport loss clears display"), !State.bBusy && !State.Details.IsSet() &&
            State.LastHttpStatus == Status && !State.Error.IsEmpty() && !State.Error.Contains(TEXT("ignored")));
        Session->Refresh();
    }
    for (const FString& Body : {Change(TEXT("\"session_revision\":17"), TEXT("\"session_revision\":16")),
        Change(TEXT("delayed_spectator"), TEXT("player")), FString(TEXT("{"))})
    {
        Access::Reply(Session.Get(), Access::Pending(Session.Get()), 200, Body);
        TestTrue(TEXT("Invalid or regressed status stays hidden"), !State.Details.IsSet() && !State.Error.IsEmpty());
        Session->Refresh();
    }
    Access::Reply(Session.Get(), Access::Pending(Session.Get()), 200, Metadata);
    TestTrue(TEXT("Same viewer revision can be refreshed"), State.Details.IsSet() && State.Details->Revision == 17);
    Session->Refresh();
    Access::Reply(Session.Get(), Access::Pending(Session.Get()), 200,
        Change(TEXT("\"session_revision\":17"), TEXT("\"session_revision\":35")));
    TestTrue(TEXT("Core may advance by several visible events"), State.Details.IsSet() && State.Details->Revision == 35);
    return true;
}

namespace DelayedSpectatorTests
{
const FString MissionURL = URL + TEXT("/projection");
const FString MissionStatus = Change(TEXT("49.3.0"), TEXT("49.4.0"))
    .Replace(TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"),
        TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"))
    .Replace(TEXT(R"("session_revision":17)"), TEXT(R"("session_revision":17,"event_cursor":"opaque",
        "projection_state_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef")"));
const FString Fixed = TEXT(R"({"player_id":"player-a","selected":true,"hidden":false,
    "mode":"fixed","fixed_mission_ids":["assassination","bring_it_down"]})");
const FString Tactical = TEXT(R"({"player_id":"player-b","selected":true,"hidden":false,
    "mode":"tactical","fixed_mission_ids":[]})");
const FString Masked = TEXT(R"({"player_id":"player-a","selected":true,"hidden":true})");
const FString Card = TEXT(R"({"player_id":"player-a","mode":"fixed","status":"active","hidden":false,
    "battle_round":1,"selection_payload":null,"scored_transaction_id":null,"discarded_result_id":null,
    "source_result_id":null,"secondary_mission_id":"assassination"})");
const FString BothCards = Card + TEXT(",") + Card.Replace(TEXT("assassination"), TEXT("bring-it-down"));
const FString Pair = Fixed + TEXT(",") + Tactical;

FString DelayedMissionFixture(const FString& Choices, const FString& Cards)
{
    return FString::Printf(TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","visibility_role":"delayed_spectator",
        "session_id":"session-synthetic-watch","game_id":"synthetic-watch","session_revision":17,
        "projection_state_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "retention_limit":4096,"revision_retention_limit":4096,"event_cursor":"opaque",
        "projection":{"projection_schema":"game-view-v14-viewer-identities","viewer_role":"delayed_spectator",
            "viewer_player_id":null,"game_id":"synthetic-watch","stage":"setup","player_ids":["player-a","player-b"],
            "projection_state_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
            "pending_decision":{"payload":"ignored private label"},
            "public_secondary_mission_choices":[%s],"public_secondary_mission_card_states":[%s]}
    })"), *Choices, *Cards);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorMissionPolicyTest,
    "Warhammer.LiveCore.Unit.DelayedSpectator.MissionPolicy", DelayedSpectatorTests::Flags)
bool FDelayedSpectatorMissionPolicyTest::RunTest(const FString&)
{
    using namespace DelayedSpectatorTests;
    using LiveCoreProtocol::ECoreProfile;
    LiveCoreProtocol::FDelayedAnchor Anchor;
    FDelayedSpectatorDetails Details;
    const auto Status = [&](const FString& Body, ECoreProfile Profile = ECoreProfile::Core494)
    {
        return LiveCoreProtocol::ReadDelayedSpectator(Bytes(Body), Id, -1, Profile, Details, &Anchor);
    };
    TestFalse(TEXT("A 49.3 observer cannot bind missions"), Status(Metadata, ECoreProfile::Core493));
    TestFalse(TEXT("Missing cursor"), Status(MissionStatus.Replace(TEXT("event_cursor"), TEXT("other"))));
    TestFalse(TEXT("Empty cursor"), Status(MissionStatus.Replace(TEXT("opaque"), TEXT(" "))));
    TestFalse(TEXT("Malformed hash"), Status(MissionStatus.Replace(TEXT("012345"), TEXT("01234G"))));
    if (!TestTrue(TEXT("Verified delayed metadata"), Status(MissionStatus))) { return false; }
    const auto Read = [&](const FString& Body)
    {
        Details.Missions.Reset();
        return LiveCoreProtocol::ReadDelayedMissions(Bytes(Body), Id, Anchor, Details);
    };
    for (const FString& Choices : {FString(), Masked})
    {
        TestTrue(TEXT("No public reveal discloses neither count nor owner"), Read(DelayedMissionFixture(Choices, TEXT(""))) &&
            Details.Missions.IsSet() && Details.Missions->PlayerA.IsEmpty() && Details.Missions->PlayerB.IsEmpty());
    }
    const auto Public = DelayedMissionFixture(Pair, BothCards);
    const FString Titles = TEXT("Fixed  /  Assassination, Bring It Down");
    TestTrue(TEXT("Public titles only"), Read(Public) && Details.Missions.IsSet() &&
        Details.Missions->PlayerA == Titles && Details.Missions->PlayerB == TEXT("Tactical"));
    const FString Reversed = Public.Replace(TEXT("player-a"), TEXT("other"))
        .Replace(TEXT("player-b"), TEXT("player-a")).Replace(TEXT("other"), TEXT("player-b"));
    TestTrue(TEXT("B first"), Read(Reversed) && Details.Missions.IsSet() &&
        Details.Missions->PlayerB == Titles && Details.Missions->PlayerA == TEXT("Tactical"));
    TestTrue(TEXT("No Tactical hand inferred"), Read(DelayedMissionFixture(Tactical + TEXT(",") +
        Tactical.Replace(TEXT("player-b"), TEXT("player-a")), TEXT(""))) &&
        Details.Missions.IsSet() && Details.Missions->PlayerA == TEXT("Tactical") && Details.Missions->PlayerB == TEXT("Tactical"));
    for (const auto& Bad : {DelayedMissionFixture(Masked, BothCards), DelayedMissionFixture(Fixed, BothCards),
        DelayedMissionFixture(Masked + TEXT(",") + Tactical, TEXT("")), DelayedMissionFixture(Pair, Card), DelayedMissionFixture(Pair, BothCards + TEXT(",") + Card),
        DelayedMissionFixture(Pair, BothCards.Replace(TEXT("player-a"), TEXT("player-b"))),
        DelayedMissionFixture(Pair, BothCards.Replace(TEXT("bring-it-down"), TEXT("assassination"))),
        DelayedMissionFixture(Pair, BothCards.Replace(TEXT("false"), TEXT("true"))),
        DelayedMissionFixture(Masked.Replace(TEXT(R"("hidden":true)"), TEXT(R"("hidden":true,"mode":"fixed")")), TEXT(""))})
    {
        TestTrue(TEXT("Reject partial or conflicting reveal"), !Read(Bad) && !Details.Missions.IsSet());
    }
    const auto Reject = [&](const TCHAR* From, const TCHAR* To)
    {
        TestTrue(FString::Printf(TEXT("Reject altered %s"), From),
            !Read(Public.Replace(From, To, ESearchCase::CaseSensitive)) && !Details.Missions.IsSet());
    };
    Reject(TEXT("v10-viewer"), TEXT("v9-viewer"));
    Reject(TEXT("v14-viewer"), TEXT("v13-viewer"));
    Reject(TEXT("session-synthetic-watch"), TEXT("session-other"));
    Reject(TEXT(R"("game_id":"synthetic-watch")"), TEXT(R"("game_id":"other")"));
    Reject(TEXT(R"("visibility_role":"delayed_spectator")"), TEXT(R"("visibility_role":"player")"));
    Reject(TEXT(R"("viewer_role":"delayed_spectator")"), TEXT(R"("viewer_role":"administrator")"));
    Reject(TEXT(R"("viewer_player_id":null)"), TEXT(R"("viewer_player_id":"player-a")"));
    Reject(TEXT(R"("session_revision":17)"), TEXT(R"("session_revision":18)"));
    Reject(TEXT(R"("session_revision":17)"), TEXT(R"("session_revision":17.0)"));
    Reject(TEXT("opaque"), TEXT("Opaque"));
    Reject(TEXT("012345"), TEXT("112345"));
    Reject(TEXT("setup"), TEXT("battle"));
    Reject(TEXT("player-b"), TEXT("player-a"));
    Reject(TEXT(R"("selected":true)"), TEXT(R"("selected":false)"));
    Reject(TEXT(R"("selection_payload":null)"), TEXT(R"("selection_payload":{"text":"private"})"));
    Reject(TEXT("assassination"), TEXT("private"));
    Reject(TEXT("active"), TEXT("discarded"));
    Reject(TEXT("tactical"), TEXT("Tactical"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorMissionReadsTest,
    "Warhammer.LiveCore.Unit.DelayedSpectator.MissionReads", DelayedSpectatorTests::Flags)
bool FDelayedSpectatorMissionReadsTest::RunTest(const FString&)
{
    using namespace DelayedSpectatorTests;
    using Access = FDelayedSpectatorTestAccess;
    const auto Watch = Access::Offline(TEXT("synthetic-observer"), TEXT("-WarhammerCoreVersion=49.4.0"));
    const auto& State = Watch->GetState();
    const FString Public = DelayedMissionFixture(Pair, BothCards);
    const FString Hidden = DelayedMissionFixture(Masked, TEXT(""));
    const auto Pending = [&]() { return Access::Pending(Watch.Get()); };
    const auto CheckGet = [&](const FString& Expected)
    {
        const auto Request = Pending();
        return Request && Request->GetURL().Equals(Expected, ESearchCase::CaseSensitive) &&
            Request->GetVerb() == TEXT("GET") && Request->GetContent().IsEmpty() &&
            Request->GetHeader(TEXT("Authorization")) == TEXT("Bearer synthetic-observer") &&
            State.bBusy && !State.Details.IsSet() && State.LastHttpStatus == 0 && State.Error.IsEmpty() &&
            !Watch->CanRefresh() && !Watch->CanReadMissions();
    };
    const auto StatusOnly = [&]()
    {
        Watch->Refresh();
        Access::Reply(Watch.Get(), Pending(), 200, MissionStatus);
        return Watch->CanReadMissions() && !Pending() && State.Details.IsSet() && !State.Details->Missions.IsSet();
    };
    const auto Begin = [&]()
    {
        Watch->ReadMissions();
        if (!CheckGet(URL)) { return false; }
        const auto Status = Pending();
        Access::Reply(Watch.Get(), Status, 200, MissionStatus);
        const auto Second = Pending();
        Watch->Refresh();
        Watch->ReadMissions();
        Access::Reply(Watch.Get(), Status, 403, TEXT("ignored"));
        return Second && Second != Status && Pending() == Second && CheckGet(MissionURL);
    };
    Watch->Open(Origin, Id);
    if (!TestTrue(TEXT("Status only on open"), StatusOnly())) { return false; }
    if (!TestTrue(TEXT("Revalidate before an isolated projection GET"), Begin())) { return false; }
    const auto First = Pending();
    Access::Reply(Watch.Get(), First, 200, Hidden, MissionURL);
    TestTrue(TEXT("Only a neutral hidden result"), State.Details.IsSet() && State.Details->Missions.IsSet() &&
        State.Details->Missions->PlayerA.IsEmpty() && State.Details->Missions->PlayerB.IsEmpty() && Watch->CanReadMissions());

    Watch->ReadMissions();
    Access::Reply(Watch.Get(), Pending(), 200, MissionStatus.Replace(TEXT("delay_revisions"), TEXT("other")));
    TestTrue(TEXT("No projection after scope change"), !Pending() && !State.Details.IsSet() &&
        !State.Error.IsEmpty() && Watch->CanRefresh() && !Watch->CanReadMissions());
    if (!TestTrue(TEXT("Explicit metadata recovery"), StatusOnly() && Begin())) { return false; }
    Access::Reply(Watch.Get(), First, 200, Hidden, MissionURL);
    TestTrue(TEXT("Late projection discarded"), CheckGet(MissionURL));
    Access::Reply(Watch.Get(), Pending(), 200, Public, MissionURL);
    TestTrue(TEXT("Both labels delivered atomically"), State.Details.IsSet() && State.Details->Missions.IsSet() &&
        State.Details->Missions->PlayerA == TEXT("Fixed  /  Assassination, Bring It Down") &&
        State.Details->Missions->PlayerB == TEXT("Tactical") && Watch->CanReadMissions() && Watch->CanRefresh());
    for (int32 Status : {403, 401, 404, 500, 0, 200})
    {
        if (!TestTrue(TEXT("Start a new explicit read"), Begin())) { return false; }
        Access::Reply(Watch.Get(), Pending(), Status, Hidden, MissionURL);
        TestTrue(TEXT("Loss of access or reveal rollback clears labels"), !State.Details.IsSet() && !State.bBusy &&
            State.LastHttpStatus == Status && !State.Error.IsEmpty() && Watch->CanRefresh() && !Watch->CanReadMissions());
        if (!TestTrue(TEXT("Refresh returns metadata only"), StatusOnly())) { return false; }
    }
    if (!TestTrue(TEXT("Start redirect control"), Begin())) { return false; }
    Access::Reply(Watch.Get(), Pending(), 200, Public, URL);
    TestTrue(TEXT("Projection redirect clears both reads"), !State.Details.IsSet() && !State.Error.IsEmpty());
    if (!TestTrue(TEXT("Recover after redirect"), StatusOnly())) { return false; }
    const FString Newer = MissionStatus.Replace(TEXT(R"("session_revision":17)"), TEXT(R"("session_revision":18)"));
    Watch->ReadMissions();
    Access::Reply(Watch.Get(), Pending(), 200, Newer);
    if (!TestTrue(TEXT("Check the newer projection"), CheckGet(MissionURL))) { return false; }
    Access::Reply(Watch.Get(), Pending(), 403, TEXT("denied"), MissionURL);
    TestTrue(TEXT("Denied projection preserves the newer metadata floor"), !StatusOnly() &&
        !State.Details.IsSet() && !State.Error.IsEmpty() && Watch->CanRefresh());
    Watch->Refresh();
    Access::Reply(Watch.Get(), Pending(), 200, Newer);
    if (!TestTrue(TEXT("Same newer revision recovers"), Watch->CanReadMissions() &&
        State.Details.IsSet() && State.Details->Revision == 18 && !State.Details->Missions.IsSet())) { return false; }
    Watch->ReadMissions();
    Access::Reply(Watch.Get(), Pending(), 200, Newer);
    if (!TestTrue(TEXT("Start shutdown control"), CheckGet(MissionURL))) { return false; }
    const auto Last = Pending();
    Watch->Shutdown();
    Access::Reply(Watch.Get(), Last, 200, Public, MissionURL);
    TestTrue(TEXT("Shutdown detaches projection"), !Last->OnProcessRequestComplete().IsBound() && !Pending() &&
        !Watch->CanRefresh() && !Watch->CanReadMissions() && !State.Details.IsSet() && State.Error.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorShutdownTest,
    "Warhammer.LiveCore.Unit.DelayedSpectator.Shutdown", DelayedSpectatorTests::Flags)
bool FDelayedSpectatorShutdownTest::RunTest(const FString&)
{
    using namespace DelayedSpectatorTests;
    using Access = FDelayedSpectatorTestAccess;
    const auto Session = Access::Offline();
    Session->Open(Origin, Id);
    const auto Active = Access::Pending(Session.Get());
    if (!TestTrue(TEXT("Request pending"), Active.IsValid())) { return false; }
    Session->Shutdown();
    TestFalse(TEXT("Late completion detached"), Active->OnProcessRequestComplete().IsBound());
    Access::Reply(Session.Get(), Active, 200, Metadata);
    Session->Refresh();
    Session->Open(Origin, Id);
    TestTrue(TEXT("Shutdown is final"), !Session->CanOpen() && !Session->CanRefresh() &&
        !Access::Pending(Session.Get()) && !Session->GetState().Details.IsSet() &&
        !Session->GetState().bBusy && Session->GetState().LastHttpStatus == 0);
    return true;
}

#endif
