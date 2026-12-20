#include "LiveCore/DelayedSpectatorSession.h"

#if WITH_DEV_AUTOMATION_TESTS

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
    static TSharedRef<FDelayedSpectatorSession> Offline(const FString& Credential = TEXT("synthetic-observer"))
    {
        auto Session = MakeShared<FDelayedSpectatorSession>(TEXT(""));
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
    const auto Read = [&](const FString& Body)
    {
        return LiveCoreProtocol::ReadDelayedSpectator(Bytes(Body), Id, -1, Details);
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
    TestFalse(TEXT("Even a matched 49.4 player build is unsupported by the observer"),
        Read(Change(TEXT("49.3.0"), TEXT("49.4.0")).Replace(
            TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"),
            TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"))));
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
    TestFalse(TEXT("Bounded UTF-8"), LiveCoreProtocol::ReadDelayedSpectator({0xff}, Id, -1, Details));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorMetadataTest,
    "Warhammer.LiveCore.Unit.DelayedSpectator.MetadataOnly", DelayedSpectatorTests::Flags)
bool FDelayedSpectatorMetadataTest::RunTest(const FString&)
{
    using namespace DelayedSpectatorTests;
    using Access = FDelayedSpectatorTestAccess;
    for (const TCHAR* Invalid : {TEXT("-WarhammerCoreVersion=49.4.0"), TEXT("-WarhammerCoreVersion=")})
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
