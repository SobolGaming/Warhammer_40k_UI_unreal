#pragma once

#include "CoreMinimal.h"
#include "LiveCore/LiveCoreDisplayPreferences.h"

namespace Warhammer::LiveCore
{
// Explicit interactive player action only. Stage both flags or leave Out unchanged.
// Error is empty on success and contains only fixed UI text on failure.
bool ReadArcadePreferences(FDisplayPreferences& Out, FString& Error);

// Call only after the player explicitly opts to copy ALL settings in the staged
// file, including unrecognized and potentially private fields. Never overwrites.
bool ExportArcadePreferences(const FDisplayPreferences& Values, FString& Error);

#if WITH_DEV_AUTOMATION_TESTS
namespace ArcadePreferenceTests
{
// Tests can select a disposable ID only, never the player's Preferences directory.
FString Directory(const FGuid& Id);
bool Read(const FGuid& Id, FDisplayPreferences& Out, FString& Error);
bool Export(const FGuid& Id, const FDisplayPreferences& Values, FString& Error);
}
#endif
}
