#pragma once

#include "CoreMinimal.h"

class FDelayedSpectatorSession;
class SWidget;
class UGameViewportClient;
class UWorld;

struct FDelayedSpectatorScene
{
    void Attach(UWorld* World);
    void Shutdown();

private:
    TWeakObjectPtr<UGameViewportClient> Viewport;
    FDelegateHandle CloseHandle;
    TSharedPtr<FDelayedSpectatorSession> Session;
    TSharedPtr<SWidget> Panel;
};
