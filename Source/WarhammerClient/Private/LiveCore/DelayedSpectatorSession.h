#pragma once

#include "CoreMinimal.h"

class IHttpRequest;

// Only the allowlisted display fields leave the metadata reader.
struct FDelayedSpectatorDetails
{
    FString Lifecycle;
    FString Stage;
    int64 Revision = -1;
};

struct FDelayedSpectatorState
{
    TOptional<FDelayedSpectatorDetails> Details;
    FString Error;
    int32 LastHttpStatus = 0;
    bool bBusy = false;
};

namespace LiveCoreProtocol
{
enum class ECoreProfile : uint8;
bool ReadDelayedSpectator(const TArray<uint8>& Body, const FString& ExpectedSessionId,
    int64 MinimumRevision, ECoreProfile Profile, FDelayedSpectatorDetails& Out);
}

// A single binding to a known session on the trusted local development host.
class FDelayedSpectatorSession final : public TSharedFromThis<FDelayedSpectatorSession>
{
public:
    static TSharedRef<FDelayedSpectatorSession> Create();
    explicit FDelayedSpectatorSession(const TCHAR* CommandLine);
    ~FDelayedSpectatorSession();

    const FDelayedSpectatorState& GetState() const { return State; }
    bool CanOpen() const { return !bStopped && SessionId.IsEmpty(); }
    bool CanRefresh() const { return !bStopped && !SessionId.IsEmpty() && !State.bBusy; }
    void Open(const FString& Endpoint, const FString& Id);
    void Refresh();
    void Shutdown();

private:
    using FRequest = TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>;
    void Receive(const FRequest& Completed, int32 Status, const FString& EffectiveURL, const TArray<uint8>* Body);

    const LiveCoreProtocol::ECoreProfile Profile;
    FDelayedSpectatorState State;
    FString SessionId;
    FString MetadataURL;
    int64 RevisionFloor = -1;
    bool bObservedActiveSetup = false;
    FRequest ActiveRequest;
    bool bStopped = false;

#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDelayedSpectatorTestAccess;
    // A synthetic credential blocks both environment access and network dispatch.
    TOptional<FString> SyntheticCredential;
#endif
};
