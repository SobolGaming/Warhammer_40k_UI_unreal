#include "LiveCore/DelayedSpectatorSession.h"

#include "LiveCore/LiveCoreSession.h"
#include "HAL/PlatformMisc.h"
#include "Http.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"

namespace
{
bool ValidSpectatorCredential(const FString& Token)
{
    if (Token.IsEmpty() || Token.Len() > 256) { return false; }
    for (TCHAR C : Token) { if (C <= 32 || C >= 127) { return false; } }
    return true;
}
}

TSharedRef<FDelayedSpectatorSession> FDelayedSpectatorSession::Create()
{
    return MakeShared<FDelayedSpectatorSession>(FCommandLine::Get());
}

FDelayedSpectatorSession::FDelayedSpectatorSession(const TCHAR* CommandLine)
    : Profile(LiveCoreProtocol::ParseCoreProfile(CommandLine))
{
    if (Profile != LiveCoreProtocol::ECoreProfile::Core493 && Profile != LiveCoreProtocol::ECoreProfile::Core494)
    {
        bStopped = true;
        State.Error = TEXT("Relaunch with one -WarhammerCoreVersion=49.3.0 or -WarhammerCoreVersion=49.4.0 option.");
    }
}

FDelayedSpectatorSession::~FDelayedSpectatorSession()
{
    Shutdown();
}

void FDelayedSpectatorSession::Open(const FString& Endpoint, const FString& Id)
{
    check(IsInGameThread());
    if (!CanOpen()) { return; }

    FString Origin, Reason, Port;
    if (!LiveCoreProtocol::ValidateEndpoint(Endpoint, Origin, Reason) ||
        !Origin.Split(TEXT(":"), nullptr, &Port, ESearchCase::CaseSensitive, ESearchDir::FromEnd) ||
        FCString::Atoi(*Port) < 1024)
    {
        State.Error = TEXT("Use the local development host on a port from 1024 to 65535.");
        return;
    }
    const FString Prefix = TEXT("session-");
    if (!LiveCoreProtocol::ValidateSessionId(Id, Reason) || Id.Len() <= Prefix.Len() ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive))
    {
        State.Error = TEXT("Enter a complete session ID beginning with session-.");
        return;
    }
    SessionId = Id;
    MetadataURL = Origin + TEXT("/sessions/") + SessionId;
    Refresh();
}

void FDelayedSpectatorSession::Refresh()
{
    check(IsInGameThread());
    if (!CanRefresh()) { return; }
    State = {};
    FString Token;
#if WITH_DEV_AUTOMATION_TESTS
    if (SyntheticCredential.IsSet()) { Token = SyntheticCredential.GetValue(); }
    else
#endif
    { Token = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_SPECTATOR_TOKEN")); }

    if (!ValidSpectatorCredential(Token))
    {
        State.Error = TEXT("The delayed spectator credential is missing or invalid.");
        return;
    }

    // The dedicated observer and its native test each run in a separate process.
    // UE logs full URLs on transport failure, timeout and HTTP shutdown. Keep
    // the cap through teardown, including callbacks after this session dies.
#if WITH_DEV_AUTOMATION_TESTS
    if (!SyntheticCredential.IsSet())
#endif
    {
        // Windows UE uses the system proxy even when the URL is loopback.
        if (!FHttpModule::Get().GetHttpNoProxy().Equals(TEXT("127.0.0.1"), ESearchCase::CaseSensitive))
        {
            State.Error = TEXT("Use the delayed spectator launcher for a direct local connection.");
            return;
        }
#if !NO_LOGGING
        if (!LogHttp.IsSuppressed(ELogVerbosity::Warning))
        {
            LogHttp.SetVerbosity(ELogVerbosity::Error);
        }
        if (!LogHttp.IsSuppressed(ELogVerbosity::Warning))
        {
            State.Error = TEXT("Cannot protect the session ID in HTTP logs.");
            return;
        }
#endif
    }
    const auto Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(MetadataURL);
    Request->SetVerb(TEXT("GET"));
    Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
    Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Token);
    Request->SetTimeout(30.0f);
    Request->SetDelegateThreadPolicy(EHttpRequestDelegateThreadPolicy::CompleteOnGameThread);
    const TWeakPtr<FDelayedSpectatorSession> Weak = AsShared();
    Request->OnProcessRequestComplete().BindLambda(
        [Weak](FHttpRequestPtr Completed, FHttpResponsePtr Response, bool bSucceeded)
        {
            if (const auto Self = Weak.Pin())
            {
                Self->Receive(Completed, Response ? Response->GetResponseCode() : 0,
                    Response ? Response->GetEffectiveURL() : FString(),
                    bSucceeded && Response ? &Response->GetContent() : nullptr);
            }
        });
    ActiveRequest = Request;
    State.bBusy = true;
#if WITH_DEV_AUTOMATION_TESTS
    if (SyntheticCredential.IsSet()) { return; }
#endif
    if (!Request->ProcessRequest() && ActiveRequest == Request)
    {
        Request->OnProcessRequestComplete().Unbind();
        ActiveRequest.Reset();
        State.bBusy = false;
        State.Error = TEXT("Could not send the status request.");
    }
}

void FDelayedSpectatorSession::Receive(const FRequest& Completed, int32 Status, const FString& EffectiveURL,
    const TArray<uint8>* Body)
{
    check(IsInGameThread());
    // Every read owns a fresh request. A late or duplicate callback cannot match it.
    if (bStopped || !Completed || Completed != ActiveRequest) { return; }
    ActiveRequest.Reset();
    State.bBusy = false;
    State.LastHttpStatus = Status;
    if (!Body || !EffectiveURL.Equals(MetadataURL, ESearchCase::CaseSensitive))
    {
        State.Error = TEXT("No complete response from the requested local address.");
        return;
    }
    if (Status != 200)
    {
        State.Error = (Status == 401 || Status == 403) ? TEXT("Spectator access denied.") :
            (Status == 404 ? TEXT("Session unavailable.") : TEXT("Core did not return spectator status."));
        return;
    }
    FDelayedSpectatorDetails Details;
    // A delayed change of lifecycle can share a visible revision. Refresh
    // failures clear the displayed details, but must preserve both floors.
    if (!LiveCoreProtocol::ReadDelayedSpectator(*Body, SessionId, RevisionFloor, Profile, Details) ||
        (bObservedActiveSetup && Details.Lifecycle == TEXT("created")))
    {
        State.Error = TEXT("Spectator status is incompatible, out of date or outside this viewer's scope.");
        return;
    }
    if (Profile == LiveCoreProtocol::ECoreProfile::Core494 && Details.Lifecycle == TEXT("active"))
    { bObservedActiveSetup = true; }
    RevisionFloor = Details.Revision;
    State.Details = MoveTemp(Details);
}

void FDelayedSpectatorSession::Shutdown()
{
    check(IsInGameThread());
    bStopped = true;
    if (ActiveRequest)
    {
        ActiveRequest->OnProcessRequestComplete().Unbind();
#if WITH_DEV_AUTOMATION_TESTS
        if (!SyntheticCredential.IsSet())
#endif
        { ActiveRequest->CancelRequest(); }
        ActiveRequest.Reset();
    }
    State = {};
    SessionId.Reset();
    MetadataURL.Reset();
    RevisionFloor = -1;
    bObservedActiveSetup = false;
}
