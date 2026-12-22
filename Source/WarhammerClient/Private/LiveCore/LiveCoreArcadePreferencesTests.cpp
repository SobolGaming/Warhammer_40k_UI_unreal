#include "LiveCore/LiveCoreArcadePreferences.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace Warhammer::LiveCore::ArcadePreferenceTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

// Synthetic export subset. A composition path and unrelated nested switches must be inert.
static FString Profile(bool bPhase = true, bool bCycle = false)
{
    return FString::Printf(TEXT("{\r\n  \"schema_version\":\"1\",\"profile_name\":\"private-marker\",")
        TEXT("\"hud\":{\"composition_profile\":\"../do-not-open.yaml\",\"show_phase\":%s},")
        TEXT("\"selection\":{\"cycle_overlapping_bases\":%s},")
        TEXT("\"extensions\":{\"hud\":{\"show_phase\":false},\"other\":[1,null,\"\\uD83D\\uDD35\"]}}\r\n"),
        bPhase ? TEXT("true") : TEXT("false"), bCycle ? TEXT("true") : TEXT("false"));
}

static TArray<uint8> Utf8(const FString& Value)
{
    const FTCHARToUTF8 Bytes(*Value, Value.Len());
    TArray<uint8> Result;
    Result.Append(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length());
    return Result;
}

// Selection comes first. Keys use escapes, and both switches have decoys in
// unrelated objects, arrays and string literals. Keep numeric spellings exact.
static FString ExportProfile(bool bPhase, bool bCycle)
{
    return FString::Printf(TEXT("{\n\"schema_version\":\"1\",\"profile_name\":\"caf\u00e9\",\r\n")
        TEXT("\"extensions\":[true,false,9007199254740993,-0.0001200e+04,")
        TEXT("\"\\\"show_phase\\\":true\\\\false\",{\"hud\":{\"show_phase\":false}}],\n")
        TEXT("\"selec\\u0074ion\":{\"cycle_overlapping_\\u0062ases\"\t: %s,\"show_phase\":true},")
        TEXT("\"other\":{\"cycle_overlapping_bases\":true,\"show_phase\":false},")
        TEXT("\"h\\u0075d\":{\"composition_profile\":\"../sub/hud.yaml\",\"show_\\u0070hase\":\r\n%s,")
        TEXT("\"nested\":[{\"show_phase\":true}],\"cycle_overlapping_bases\":false}}\n"),
        bCycle ? TEXT("true") : TEXT("false"), bPhase ? TEXT("true") : TEXT("false"));
}

static bool Matches(const FString& Path, const TArray<uint8>& Expected)
{
    TArray<uint8> Actual;
    return FFileHelper::LoadFileToArray(Actual, *Path) && Actual == Expected;
}

struct FArcadeFixture
{
    const FGuid Id = FGuid::NewGuid();
    const FString Folder = Directory(Id);
    const FString Path = FPaths::Combine(Folder, TEXT("arcade.json"));
    const FString Copy = FPaths::Combine(Folder, TEXT("arcade-export.json"));
    const FString Pending = Copy + TEXT(".pending");
    bool bOwned = false;

    bool Create()
    {
        auto& Files = IFileManager::Get();
        bOwned = !Files.DirectoryExists(*Folder) && Files.MakeDirectory(*Folder, true);
        return bOwned;
    }

    ~FArcadeFixture()
    {
        if (!bOwned) { return; }
        IFileManager::Get().Delete(*Pending, false);
        IFileManager::Get().Delete(*Copy, false);
        IFileManager::Get().Delete(*Path, false);
        IFileManager::Get().DeleteDirectory(*Folder, false, false);
    }

    bool Preserved(const TArray<uint8>& Expected) const
    {
        return Matches(Path, Expected) &&
            !FPaths::FileExists(FPaths::Combine(Folder, TEXT("display.prefs"))) &&
            !FPaths::FileExists(FPaths::Combine(Folder, TEXT("display.prefs.pending")));
    }

    bool Exports(const TArray<uint8>& Source, const FDisplayPreferences& Values,
        const TArray<uint8>& Expected) const
    {
        FString Error = TEXT("previous failure");
        return bOwned && FFileHelper::SaveArrayToFile(Source, *Path) && Export(Id, Values, Error) &&
            Error.IsEmpty() && Preserved(Source) && Matches(Copy, Expected) && !FPaths::FileExists(Pending);
    }

    bool RejectsExport(const TArray<uint8>& Source) const
    {
        FString Error = TEXT("private-marker");
        return bOwned && FFileHelper::SaveArrayToFile(Source, *Path) && !Export(Id, {false, false}, Error) &&
            !Error.IsEmpty() && !Error.Contains(TEXT("private-marker")) && !Error.Contains(Folder) &&
            !Error.Contains(TEXT("do-not-open")) && !Error.Contains(TEXT("arcade.json")) &&
            Preserved(Source) && !FPaths::FileExists(Copy) && !FPaths::FileExists(Pending);
    }

    bool Accepts(const TArray<uint8>& Bytes, bool bPhase, bool bCycle) const
    {
        FDisplayPreferences Out{!bPhase, !bCycle};
        FString Error = TEXT("previous failure");
        return bOwned && FFileHelper::SaveArrayToFile(Bytes, *Path) && Read(Id, Out, Error) &&
            Out.bShowPhase == bPhase && Out.bCycleOverlappingBases == bCycle && Error.IsEmpty() && Preserved(Bytes);
    }

    bool Rejects(const TArray<uint8>& Bytes) const
    {
        FDisplayPreferences Out{false, true};
        FString Error = TEXT("private-marker");
        return bOwned && FFileHelper::SaveArrayToFile(Bytes, *Path) && !Read(Id, Out, Error) &&
            !Out.bShowPhase && Out.bCycleOverlappingBases && !Error.IsEmpty() &&
            !Error.Contains(TEXT("private-marker")) && !Error.Contains(Folder) && Preserved(Bytes);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArcadePreferencesStageTest,
    "Warhammer.LiveCore.Unit.Preferences.Arcade.Stage", Warhammer::LiveCore::ArcadePreferenceTests::Flags)
bool FLiveCoreArcadePreferencesStageTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore::ArcadePreferenceTests;
    FArcadeFixture Files;
    if (!TestTrue(TEXT("Own a disposable folder"), Files.Create())) { return false; }
    for (const bool bPhase : {true, false})
    {
        for (const bool bCycle : {true, false})
        {
            TestTrue(TEXT("Only the two named booleans are staged together"),
                Files.Accepts(Utf8(Profile(bPhase, bCycle)), bPhase, bCycle));
        }
    }
    TestTrue(TEXT("UTF-8 name, decoded key and LF line endings"),
        Files.Accepts(Utf8(Profile().Replace(TEXT("private-marker"), TEXT("caf\u00e9"))
            .Replace(TEXT("show_phase"), TEXT("show_\\u0070hase")).Replace(TEXT("\r\n"), TEXT("\n"))), true, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArcadePreferencesValidationTest,
    "Warhammer.LiveCore.Unit.Preferences.Arcade.Validation", Warhammer::LiveCore::ArcadePreferenceTests::Flags)
bool FLiveCoreArcadePreferencesValidationTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore::ArcadePreferenceTests;
    FArcadeFixture Files;
    if (!TestTrue(TEXT("Own a disposable folder"), Files.Create())) { return false; }
    const FString Source = Profile();
    const auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        TestTrue(Label, Files.Rejects(Utf8(Source.Replace(From, To, ESearchCase::CaseSensitive))));
    };
    Reject(TEXT("Missing version"), TEXT("schema_version"), TEXT("version"));
    Reject(TEXT("Numeric version"), TEXT("\"1\""), TEXT("1"));
    Reject(TEXT("Unsupported version"), TEXT("\"1\""), TEXT("\"2\""));
    Reject(TEXT("Missing name"), TEXT("profile_name"), TEXT("name"));
    Reject(TEXT("Empty name"), TEXT("private-marker"), TEXT(""));
    Reject(TEXT("Non-string name"), TEXT("\"private-marker\""), TEXT("false"));
    Reject(TEXT("Wrong HUD case"), TEXT("\"hud\""), TEXT("\"HUD\""));
    Reject(TEXT("Missing phase"), TEXT("show_phase"), TEXT("phase"));
    Reject(TEXT("String phase"), TEXT("true"), TEXT("\"true\""));
    Reject(TEXT("Wrong section type"), TEXT("{\"cycle_overlapping_bases\":false}"), TEXT("[]"));
    Reject(TEXT("Missing cycle"), TEXT("cycle_overlapping_bases"), TEXT("cycle"));
    Reject(TEXT("Wrong switch case"), TEXT("cycle_overlapping_bases"), TEXT("Cycle_overlapping_bases"));
    Reject(TEXT("No coercion or partial update"), TEXT("bases\":false"), TEXT("bases\":0"));
    Reject(TEXT("Null switch"), TEXT("bases\":false"), TEXT("bases\":null"));
    Reject(TEXT("Duplicate decoded switch"), TEXT("true"), TEXT("true,\"show_\\u0070hase\":false"));
    Reject(TEXT("Case collision"), TEXT("true"), TEXT("true,\"SHOW_PHASE\":false"));
    Reject(TEXT("Trailing comma"), TEXT("bases\":false"), TEXT("bases\":false,"));
    Reject(TEXT("Escaped NUL"), TEXT("\"1\""), TEXT("\"1\\u0000bad\""));
    Reject(TEXT("Unpaired surrogate"), TEXT("private-marker"), TEXT("\\ud800"));
    Reject(TEXT("Isolated low surrogate"), TEXT("private-marker"), TEXT("\\udfff"));
    Reject(TEXT("Excessive nesting"), TEXT("null"), *(FString::ChrN(130, '[') + TEXT("0") + FString::ChrN(130, ']')));
    TestTrue(TEXT("Extra document"), Files.Rejects(Utf8(Source + TEXT("{}"))));
    TestTrue(TEXT("Top-level array"), Files.Rejects(Utf8(TEXT("[") + Source + TEXT("]"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArcadePreferencesFileTest,
    "Warhammer.LiveCore.Unit.Preferences.Arcade.File", Warhammer::LiveCore::ArcadePreferenceTests::Flags)
bool FLiveCoreArcadePreferencesFileTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    using namespace ArcadePreferenceTests;
    FArcadeFixture Files;
    FDisplayPreferences Out{false, false};
    FString Error;
    TestTrue(TEXT("Missing folder stays absent"), !Read(Files.Id, Out, Error) && !Error.IsEmpty() &&
        !Out.bShowPhase && !Out.bCycleOverlappingBases && !IFileManager::Get().DirectoryExists(*Files.Folder));
    if (!TestTrue(TEXT("Own a disposable folder"), Files.Create())) { return false; }
    TestTrue(TEXT("Missing file stays absent"), !Read(Files.Id, Out, Error) && !FPaths::FileExists(Files.Path));
    TestTrue(TEXT("Empty file"), Files.Rejects({}));
    auto Bytes = Utf8(Profile());
    Bytes.Add(0);
    TestTrue(TEXT("Raw NUL"), Files.Rejects(Bytes));
    Bytes = Utf8(Profile());
    const int32 Marker = Profile().Find(TEXT("private-marker"));
    if (!TestTrue(TEXT("Synthetic name is present"), Bytes.IsValidIndex(Marker))) { return false; }
    Bytes[Marker] = 0xff;
    TestTrue(TEXT("Invalid UTF-8 inside a string"), Files.Rejects(Bytes));
    Bytes = Utf8(Profile());
    while (Bytes.Num() < 64 * 1024) { Bytes.Add(' '); }
    TestTrue(TEXT("Exactly 64 KiB"), Files.Accepts(Bytes, true, false));
    Bytes.Add(' ');
    TestTrue(TEXT("Oversize file cannot be accepted as its valid prefix"), Files.Rejects(Bytes));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArcadeExportCopyTest,
    "Warhammer.LiveCore.Unit.Preferences.Arcade.Export.Copy", Warhammer::LiveCore::ArcadePreferenceTests::Flags)
bool FLiveCoreArcadeExportCopyTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore::ArcadePreferenceTests;
    for (const bool bPhase : {true, false})
    {
        for (const bool bCycle : {true, false})
        {
            FArcadeFixture Files;
            if (!TestTrue(TEXT("Own a disposable folder"), Files.Create())) { return false; }
            TestTrue(TEXT("Import an earlier version"), Files.Accepts(Utf8(Profile()), true, false));
            TestTrue(TEXT("Read the latest staged bytes and splice only the two decoded paths"),
                Files.Exports(Utf8(ExportProfile(false, true)), {bPhase, bCycle}, Utf8(ExportProfile(bPhase, bCycle))));
            TArray<uint8> Copy;
            TestTrue(TEXT("Reimport the resulting copy"), FFileHelper::LoadFileToArray(Copy, *Files.Copy) &&
                Files.Accepts(Copy, bPhase, bCycle));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArcadeExportValidationTest,
    "Warhammer.LiveCore.Unit.Preferences.Arcade.Export.Validation", Warhammer::LiveCore::ArcadePreferenceTests::Flags)
bool FLiveCoreArcadeExportValidationTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore::ArcadePreferenceTests;
    FArcadeFixture Files;
    FString Error;
    TestTrue(TEXT("No directory creation"), !Export(Files.Id, {}, Error) && !Error.IsEmpty() &&
        !IFileManager::Get().DirectoryExists(*Files.Folder));
    if (!TestTrue(TEXT("Own a disposable folder"), Files.Create())) { return false; }
    TestTrue(TEXT("No default profile creation"), !Export(Files.Id, {}, Error) && !FPaths::FileExists(Files.Path) &&
        !FPaths::FileExists(Files.Copy) && !FPaths::FileExists(Files.Pending));
    TestTrue(TEXT("An earlier import succeeds"), Files.Accepts(Utf8(Profile()), true, false));
    TestTrue(TEXT("A later malformed file cannot reuse the earlier import"), Files.RejectsExport(Utf8(Profile() + TEXT("{"))));
    TestTrue(TEXT("Duplicate decoded key"), Files.RejectsExport(Utf8(Profile().Replace(
        TEXT("true"), TEXT("true,\"show_\\u0070hase\":false")))));
    TestTrue(TEXT("Invalid version"), Files.RejectsExport(Utf8(Profile().Replace(TEXT("\"1\""), TEXT("\"2\"")))));
    TestTrue(TEXT("Wrong type"), Files.RejectsExport(Utf8(Profile().Replace(TEXT("true"), TEXT("1")))));
    TestTrue(TEXT("Invalid UTF-8"), Files.RejectsExport({0xff}));
    TArray<uint8> WithBom{0xef, 0xbb, 0xbf};
    WithBom.Append(Utf8(Profile()));
    TestTrue(TEXT("Reject a BOM on import and export"), Files.Rejects(WithBom) && Files.RejectsExport(WithBom));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArcadeExportConflictsTest,
    "Warhammer.LiveCore.Unit.Preferences.Arcade.Export.Conflicts", Warhammer::LiveCore::ArcadePreferenceTests::Flags)
bool FLiveCoreArcadeExportConflictsTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore::ArcadePreferenceTests;
    const auto Source = Utf8(Profile());
    const auto Marker = Utf8(TEXT("preserve this file"));
    for (const bool bPending : {true, false})
    {
        FArcadeFixture Files;
        if (!TestTrue(TEXT("Own a disposable folder"), Files.Create())) { return false; }
        const FString& Existing = bPending ? Files.Pending : Files.Copy;
        const FString& Absent = bPending ? Files.Copy : Files.Pending;
        if (!TestTrue(TEXT("Prepare a conflict"), FFileHelper::SaveArrayToFile(Source, *Files.Path) &&
            FFileHelper::SaveArrayToFile(Marker, *Existing))) { return false; }
        FString Error;
        TestTrue(TEXT("Leave both files unchanged and no new sibling behind"),
            !Export(Files.Id, {false, true}, Error) && !Error.IsEmpty() && !Error.Contains(Files.Folder) &&
            !Error.Contains(TEXT("private-marker")) && Matches(Existing, Marker) &&
            Files.Preserved(Source) && !FPaths::FileExists(Absent));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArcadeExportLimitTest,
    "Warhammer.LiveCore.Unit.Preferences.Arcade.Export.Limit", Warhammer::LiveCore::ArcadePreferenceTests::Flags)
bool FLiveCoreArcadeExportLimitTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore::ArcadePreferenceTests;
    FArcadeFixture Files;
    if (!TestTrue(TEXT("Own a disposable folder"), Files.Create())) { return false; }
    auto Source = Utf8(Profile(true, false));
    while (Source.Num() < 64 * 1024) { Source.Add(' '); }
    TestTrue(TEXT("A growing result would exceed 64 KiB"), Files.RejectsExport(Source));
    Source.Add(' ');
    TestTrue(TEXT("Source beyond 64 KiB"), Files.RejectsExport(Source));
    Source.Pop();
    auto Expected = Utf8(Profile(false, true));
    while (Expected.Num() < 64 * 1024) { Expected.Add(' '); }
    TestTrue(TEXT("The first token can grow when the final output fits"),
        Files.Exports(Source, {false, true}, Expected));
    return true;
}

#endif
