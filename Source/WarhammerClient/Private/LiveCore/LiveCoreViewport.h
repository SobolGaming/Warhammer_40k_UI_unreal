#pragma once

#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

class FViewport;

namespace Warhammer::LiveCore
{
// UE 5.8 Slate draws can pin the scene viewport on the render thread.
// Finish those draws while UGameEngine still owns it on the game thread.
inline void FlushSlateBeforeClose(FViewport*)
{
    if (!IsInGameThread() || !FSlateApplication::IsInitialized()) { return; }
    if (FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer())
    {
        Renderer->FlushCommands();
        UE_LOG(LogTemp, Display, TEXT("Slate draw queue drained before game viewport release"));
    }
}
}
