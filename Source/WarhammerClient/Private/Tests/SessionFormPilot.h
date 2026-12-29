#pragma once

#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST && WITH_E02_AUTOMATION_DRIVER

#include "CoreMinimal.h"

class AWarhammerClientGameMode;
class FLiveCoreSession;
class ISlateMetaData;
class SButton;
class SEditableTextBox;
class SLiveCorePanel;
class SOverlay;
class SWidget;

struct FSessionFormObservation
{
    TWeakPtr<SWidget> Endpoint;
    TWeakPtr<SWidget> Create;
    TWeakPtr<SWidget> Obstruction;
    FString EndpointText;
    bool bEndpointFocused = false;
    bool bDisconnected = false;
    int32 RequestAttempts = 0;
};

// Game-thread scope for the actual startup form in a dedicated, disconnected client.
class FSessionFormPilot
{
public:
    static constexpr const TCHAR* EndpointId = TEXT("Warhammer.Session.Endpoint");
    static constexpr const TCHAR* CreateId = TEXT("Warhammer.Session.Create");
    static bool IsAllowedLaunch();

    FSessionFormPilot() = default;
    FSessionFormPilot(const FSessionFormPilot&) = delete;
    FSessionFormPilot& operator=(const FSessionFormPilot&) = delete;
    ~FSessionFormPilot();

    bool Begin(AWarhammerClientGameMode& Game, FString& OutError);
    bool Observe(FSessionFormObservation& Out) const;
    bool SetObstructed(bool bObstructed);
    bool RebuildEndpoint();
    bool End();

private:
    static bool IsDisconnected(const FLiveCoreSession& Client);

    TSharedPtr<SLiveCorePanel> Panel;
    TSharedPtr<FLiveCoreSession> Session;
    TSharedPtr<SEditableTextBox> OriginalEndpoint;
    TSharedPtr<SButton> Create;
    TSharedPtr<ISlateMetaData> EndpointTag;
    TSharedPtr<ISlateMetaData> CreateTag;
    TSharedPtr<SOverlay> Cover;
    TSharedPtr<SWidget> Obstruction;
    FText OriginalText;
    int32 RequestAttempts = 0;
};

#endif
