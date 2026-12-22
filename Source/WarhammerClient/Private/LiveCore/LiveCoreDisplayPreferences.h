#pragma once

namespace Warhammer::LiveCore
{
// Local defaults shared by both players in this game window. Never store viewer data here.
struct FDisplayPreferences
{
    bool bShowPhase = true;
    bool bCycleOverlappingBases = true;
};
}
