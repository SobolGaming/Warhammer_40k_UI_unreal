#pragma once

#include "CoreMinimal.h"
#include "LiveCore/LiveCoreDisplayPreferences.h"

namespace Warhammer::LiveCore
{
enum class EPreferenceFileStatus : uint8
{
    Disabled, Defaults, Loaded, Saved, Invalid, ReadFailed, Changed, WriteFailed
};

// One instance per player window. Construction and destruction never touch disk.
class FPreferenceStore
{
public:
    FDisplayPreferences LoadForPlayer();
    bool CanSave() const;
    bool Save(const FDisplayPreferences& Current);
    EPreferenceFileStatus Status() const { return FileStatus; }
    bool HasError() const;
    FString Notice(const FDisplayPreferences& Current) const;

private:
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FPreferenceStoreTestAccess;
#endif
    static bool IsInteractiveCommandLine(const TCHAR* CommandLine);
    FDisplayPreferences Load(const FString& Folder);

    FString Directory;
    FDisplayPreferences Baseline;
    bool bHadFile = false;
    EPreferenceFileStatus FileStatus = EPreferenceFileStatus::Disabled;
};
}
