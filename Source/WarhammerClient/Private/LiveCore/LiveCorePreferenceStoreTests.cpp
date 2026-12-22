#include "LiveCore/LiveCorePreferenceStore.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "LiveCore/LiveCoreArcadePreferences.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

namespace Warhammer::LiveCore
{
struct FPreferenceStoreTestAccess
{
    static FDisplayPreferences Load(FPreferenceStore& Store, const FString& Folder)
    { return Store.Load(Folder); }
    static bool Interactive(const TCHAR* Line) { return FPreferenceStore::IsInteractiveCommandLine(Line); }
};
}

namespace
{
constexpr EAutomationTestFlags PreferenceFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

// Only the GUID-scoped test directory and two known files are disposable.
struct FDisposablePreferences
{
    const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),
        TEXT("preference-test-") + FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    const FString Folder = FPaths::Combine(Root, TEXT("Preferences"));
    const FString Path = FPaths::Combine(Folder, TEXT("display.prefs"));
    const FString Pending = Path + TEXT(".pending");
    bool bOwned = false;

    bool Create()
    {
        auto& Files = IFileManager::Get();
        bOwned = !Files.DirectoryExists(*Root) && Files.MakeDirectory(*Root, true);
        return bOwned;
    }

    Warhammer::LiveCore::FDisplayPreferences Load(Warhammer::LiveCore::FPreferenceStore& Store) const
    { return Warhammer::LiveCore::FPreferenceStoreTestAccess::Load(Store, Folder); }

    ~FDisposablePreferences()
    {
        if (!bOwned) { return; }
        auto& Files = IFileManager::Get();
        Files.Delete(*Pending, false);
        Files.Delete(*Path, false);
        Files.DeleteDirectory(*Folder, false, false);
        Files.DeleteDirectory(*Root, false, false);
    }
};

template <SIZE_T N>
TArray<uint8> PreferenceBytes(const char (&Value)[N])
{
    TArray<uint8> Result;
    Result.Append(reinterpret_cast<const uint8*>(Value), static_cast<int32>(N - 1));
    return Result;
}

bool PreferenceFileEquals(const FString& Path, const TArray<uint8>& Expected)
{
    TArray<uint8> Bytes;
    return FFileHelper::LoadFileToArray(Bytes, *Path) && Bytes == Expected;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePreferencesLaunchTest,
    "Warhammer.LiveCore.Unit.Preferences.Launch", PreferenceFlags)
bool FLiveCorePreferencesLaunchTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    FPreferenceStore Closed;
    TestTrue(TEXT("A synthetic store is inert"), Closed.Status() == EPreferenceFileStatus::Disabled &&
        !Closed.CanSave() && !Closed.Save({}) && !Closed.HasError());
    TestTrue(TEXT("Player launcher"), FPreferenceStoreTestAccess::Interactive(TEXT("-game -windowed -CoreUrl=http://127.0.0.1:19159/")));
    for (const TCHAR* Line : {TEXT("-DelayedSpectator"), TEXT("-game -unattended"), TEXT("-NullRHI"),
        TEXT("-RenderOffScreen"), TEXT("-nowrite"), TEXT("-LiveCoreCameraInputProof"), TEXT("-LiveCoreCameraInputProofOwnedProcess"),
        TEXT("-ExecCmds=Automation RunTests Warhammer.LiveCore.Unit"), TEXT("-TestExit=Automation Test Queue Empty")})
    {
        TestFalse(TEXT("No preference reads in non-player modes"), FPreferenceStoreTestAccess::Interactive(Line));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePreferencesRoundTripTest,
    "Warhammer.LiveCore.Unit.Preferences.RoundTrip", PreferenceFlags)
bool FLiveCorePreferencesRoundTripTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    FDisposablePreferences Files;
    if (!TestTrue(TEXT("Own a disposable folder"), Files.Create())) { return false; }
    FPreferenceStore Store;
    auto Current = Files.Load(Store);
    TestTrue(TEXT("A missing file is normal and reads create nothing"), Current.bShowPhase && Current.bCycleOverlappingBases &&
        Store.Status() == EPreferenceFileStatus::Defaults && Store.CanSave() && !Store.HasError() &&
        !IFileManager::Get().DirectoryExists(*Files.Folder));
    for (const bool bPhase : {true, false})
    {
        for (const bool bCycle : {true, false})
        {
            Current = {bPhase, bCycle};
            if (!TestTrue(TEXT("Explicit create or replace"), Store.Save(Current))) { return false; }
            TestTrue(TEXT("Reported saved and no pending file"), Store.Status() == EPreferenceFileStatus::Saved &&
                !Store.HasError() && !FPaths::FileExists(Files.Pending) && Store.Notice(Current).Contains(TEXT("Saved")));
            FPreferenceStore Reopened;
            const auto Read = Files.Load(Reopened);
            TestTrue(TEXT("Both flags round-trip independently"), Reopened.Status() == EPreferenceFileStatus::Loaded &&
                Read.bShowPhase == bPhase && Read.bCycleOverlappingBases == bCycle);
        }
    }
    Current = {};
    TestTrue(TEXT("Reset stays in memory and the exact file contains only two settings"),
        Store.Notice(Current).Contains(TEXT("Save to keep")) &&
        PreferenceFileEquals(Files.Path, PreferenceBytes("WHUI/1\nphase=0\ncycle=0\n")));
    TestTrue(TEXT("Explicit Save persists the reset"), Store.Save(Current) &&
        PreferenceFileEquals(Files.Path, PreferenceBytes("WHUI/1\nphase=1\ncycle=1\n")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePreferencesInvalidTest,
    "Warhammer.LiveCore.Unit.Preferences.Invalid", PreferenceFlags)
bool FLiveCorePreferencesInvalidTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    FDisposablePreferences Files;
    if (!TestTrue(TEXT("Own an isolated folder"), Files.Create() && IFileManager::Get().MakeDirectory(*Files.Folder, true)))
    { return false; }
    for (const auto& Bad : {PreferenceBytes(""), PreferenceBytes("WHUI/2\nphase=0\ncycle=1\n"),
        PreferenceBytes("WHUI/1\nphase=0\ncycle=1"), PreferenceBytes("WHUI/1\nphase=0\ncycle=2\n"),
        PreferenceBytes("WHUI/1\nphase=0\ncycle=1\n\0"), PreferenceBytes("WHUI/1\nphase=0\ncycle=1\nextra=1\n"),
        PreferenceBytes("WHUI/1\ncycle=0\nphase=1\n"), PreferenceBytes("WHUI/1\nphase=0\ncycle=0\r\n")})
    {
        if (!TestTrue(TEXT("Install disposable malformed input"), FFileHelper::SaveArrayToFile(Bad, *Files.Path)))
        { return false; }
        FPreferenceStore Store;
        const auto Read = Files.Load(Store);
        TestTrue(TEXT("No partial values or overwrite on invalid input"), Store.Status() == EPreferenceFileStatus::Invalid &&
            Read.bShowPhase && Read.bCycleOverlappingBases && Store.HasError() && !Store.Notice(Read).IsEmpty() &&
            !Store.CanSave() && !Store.Save({false, false}) && PreferenceFileEquals(Files.Path, Bad) &&
            !FPaths::FileExists(Files.Pending));
    }
    auto& Manager = IFileManager::Get();
    if (!TestTrue(TEXT("Put a directory at the disposable file path"),
        Manager.Delete(*Files.Path, true) && Manager.MakeDirectory(*Files.Path))) { return false; }
    FPreferenceStore Blocked;
    const auto Defaults = Files.Load(Blocked);
    TestTrue(TEXT("A read failure is distinct from absence"),
        Blocked.Status() == EPreferenceFileStatus::ReadFailed && Blocked.HasError() &&
        Defaults.bShowPhase && Defaults.bCycleOverlappingBases && !Blocked.Save({false, false}) &&
        Manager.DirectoryExists(*Files.Path) && !FPaths::FileExists(Files.Pending));
    TestTrue(TEXT("Remove the isolated directory fixture"), Manager.DeleteDirectory(*Files.Path, true, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePreferencesConflictTest,
    "Warhammer.LiveCore.Unit.Preferences.Conflict", PreferenceFlags)
bool FLiveCorePreferencesConflictTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    FDisposablePreferences Files;
    if (!TestTrue(TEXT("Own an isolated folder"), Files.Create())) { return false; }
    FPreferenceStore First, Late;
    Files.Load(First);
    Files.Load(Late);
    if (!TestTrue(TEXT("First save succeeds"), First.Save({false, true}))) { return false; }
    TestTrue(TEXT("A late first save cannot replace a new file"),
        !Late.Save({}) && Late.Status() == EPreferenceFileStatus::Changed && !Late.CanSave() &&
        PreferenceFileEquals(Files.Path, PreferenceBytes("WHUI/1\nphase=0\ncycle=1\n")));
    FPreferenceStore Second;
    Files.Load(Second);
    TestTrue(TEXT("Second writer publishes a same-length edit"), Second.Save({true, false}));
    TestTrue(TEXT("First writer detects stale content"), !First.Save({}) &&
        First.Status() == EPreferenceFileStatus::Changed && First.HasError() &&
        PreferenceFileEquals(Files.Path, PreferenceBytes("WHUI/1\nphase=1\ncycle=0\n")) && !FPaths::FileExists(Files.Pending));
    const auto OtherVersion = PreferenceBytes("WHUI/2\nphase=0\ncycle=0\n");
    TestTrue(TEXT("External update is preserved"), FFileHelper::SaveArrayToFile(OtherVersion, *Files.Path) &&
        !Second.Save({}) && Second.Status() == EPreferenceFileStatus::Changed &&
        PreferenceFileEquals(Files.Path, OtherVersion) && !FPaths::FileExists(Files.Pending));

    // An external edit before import must still block Save after export.
    const FGuid Id = FGuid::NewGuid();
    const FString Folder = ArcadePreferenceTests::Directory(Id);
    const FString Settings = FPaths::Combine(Folder, TEXT("display.prefs"));
    const FString Input = FPaths::Combine(Folder, TEXT("arcade.json"));
    const FString Copy = FPaths::Combine(Folder, TEXT("arcade-export.json"));
    auto& Manager = IFileManager::Get();
    if (!TestTrue(TEXT("Own an isolated folder for all three files"), !Manager.DirectoryExists(*Folder) &&
        Manager.MakeDirectory(*Folder, true))) { return false; }
    ON_SCOPE_EXIT
    {
        Manager.Delete(*(Settings + TEXT(".pending")), false);
        Manager.Delete(*(Copy + TEXT(".pending")), false);
        Manager.Delete(*Settings, false);
        Manager.Delete(*Input, false);
        Manager.Delete(*Copy, false);
        Manager.DeleteDirectory(*Folder, false, false);
    };

    const auto Source = PreferenceBytes(R"({"schema_version":"1","profile_name":"test",)"
        R"("hud":{"show_phase":false},"selection":{"cycle_overlapping_bases":false}})");
    const auto Expected = PreferenceBytes(R"({"schema_version":"1","profile_name":"test",)"
        R"("hud":{"show_phase":false},"selection":{"cycle_overlapping_bases":true}})");
    const auto External = PreferenceBytes("WHUI/1\nphase=1\ncycle=0\n");
    FPreferenceStore Store;
    auto Current = FPreferenceStoreTestAccess::Load(Store, Folder);
    if (!TestTrue(TEXT("Save the defaults, then stage a profile and an external edit"), Store.Save(Current) &&
        FFileHelper::SaveArrayToFile(Source, *Input) && FFileHelper::SaveArrayToFile(External, *Settings)))
    { return false; }
    FString Error;
    if (!TestTrue(TEXT("Import both switches"), ArcadePreferenceTests::Read(Id, Current, Error) &&
        !Current.bShowPhase && !Current.bCycleOverlappingBases)) { return false; }
    Current.bCycleOverlappingBases = true;
    if (!TestTrue(TEXT("Export the adjusted pair without saving locally"),
        ArcadePreferenceTests::Export(Id, Current, Error) && PreferenceFileEquals(Settings, External)))
    { return false; }
    TestTrue(TEXT("Save still detects the external edit"), !Store.Save(Current) &&
        Store.Status() == EPreferenceFileStatus::Changed && Store.HasError() && !Store.CanSave());
    TestTrue(TEXT("Preserve both profiles and the external edit without staging files"),
        PreferenceFileEquals(Input, Source) && PreferenceFileEquals(Copy, Expected) &&
        PreferenceFileEquals(Settings, External) && !FPaths::FileExists(Settings + TEXT(".pending")) &&
        !FPaths::FileExists(Copy + TEXT(".pending")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePreferencesStagingTest,
    "Warhammer.LiveCore.Unit.Preferences.Staging", PreferenceFlags)
bool FLiveCorePreferencesStagingTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    FDisposablePreferences Files;
    if (!TestTrue(TEXT("Own an isolated folder"), Files.Create())) { return false; }
    FPreferenceStore Store;
    Files.Load(Store);
    const auto Partial = PreferenceBytes("WHUI/1\nphase=");
    if (!TestTrue(TEXT("Prepare previous file and occupied staging name"), Store.Save({}) &&
        FFileHelper::SaveArrayToFile(Partial, *Files.Pending))) { return false; }
    TestTrue(TEXT("A blocked save preserves both files"), !Store.Save({false, false}) &&
        Store.Status() == EPreferenceFileStatus::WriteFailed && Store.HasError() &&
        PreferenceFileEquals(Files.Pending, Partial) &&
        PreferenceFileEquals(Files.Path, PreferenceBytes("WHUI/1\nphase=1\ncycle=1\n")));
    FPreferenceStore Reopened;
    Files.Load(Reopened);
    TestTrue(TEXT("Never promote partial data"), Reopened.Status() == EPreferenceFileStatus::Loaded);
    TestTrue(TEXT("Retry after the test removes its own obstacle"),
        IFileManager::Get().Delete(*Files.Pending, true) && Store.CanSave() && Store.Save({false, true}));
    TestTrue(TEXT("An external deletion cannot be silently undone"), IFileManager::Get().Delete(*Files.Path, true) &&
        !Store.Save({}) && Store.Status() == EPreferenceFileStatus::Changed &&
        !FPaths::FileExists(Files.Path) && !FPaths::FileExists(Files.Pending));
    return true;
}

#endif
