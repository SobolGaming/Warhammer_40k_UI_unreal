#include "LiveCore/LiveCoreArcadePreferences.h"

#include "Containers/StringConv.h"
#include "CoreGlobals.h"
#include "Dom/JsonObject.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreMisc.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#elif PLATFORM_LINUX
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace Warhammer::LiveCore
{
namespace ArcadePreferenceFile
{
constexpr int32 MaxBytes = 64 * 1024;

// Match the interactive player boundary even if an action is invoked without the HUD.
static bool Interactive()
{
    if (IsRunningCommandlet() || GIsAutomationTesting || FApp::IsUnattended() || !FApp::CanEverRender())
    { return false; }
    const TCHAR* Line = FCommandLine::Get();
    if (FCString::Stristr(Line, TEXT("ExecCmds=")) || FCString::Stristr(Line, TEXT("TestExit="))) { return false; }
    for (const TCHAR* Flag : {TEXT("DelayedSpectator"), TEXT("LiveCoreCameraInputProof"),
        TEXT("LiveCoreCameraInputProofOwnedProcess"), TEXT("unattended"), TEXT("nullrhi"),
        TEXT("RenderOffScreen"), TEXT("nowrite"), TEXT("AutomationTest")})
    {
        if (FParse::Param(Line, Flag)) { return false; }
    }
    return true;
}

// Trust the project Saved root only. Hold the directory during open, reject links and
// read one extra byte to detect growth without allocating from an unchecked file size.
static bool ReadBytes(const FString& Directory, TArray<uint8>& Bytes)
{
#if PLATFORM_WINDOWS
    const ::HANDLE Folder = ::CreateFileW(*Directory, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (Folder == INVALID_HANDLE_VALUE) { return false; }
    ON_SCOPE_EXIT { ::CloseHandle(Folder); };
    ::BY_HANDLE_FILE_INFORMATION Info{};
    if (!::GetFileInformationByHandle(Folder, &Info) || !(Info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        (Info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) { return false; }
    const FString Path = FPaths::Combine(Directory, TEXT("arcade.json"));
    const ::HANDLE File = ::CreateFileW(*Path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (File == INVALID_HANDLE_VALUE) { return false; }
    ON_SCOPE_EXIT { ::CloseHandle(File); };
    if (::GetFileType(File) != FILE_TYPE_DISK || !::GetFileInformationByHandle(File, &Info) ||
        Info.nNumberOfLinks != 1 || (Info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
        Info.nFileSizeHigh != 0 || Info.nFileSizeLow == 0 || Info.nFileSizeLow > static_cast<::DWORD>(MaxBytes))
    { return false; }
    Bytes.SetNumUninitialized(static_cast<int32>(Info.nFileSizeLow) + 1);
    ::DWORD Count = 0;
    if (!::ReadFile(File, Bytes.GetData(), static_cast<::DWORD>(Bytes.Num()), &Count, nullptr) ||
        Count != Info.nFileSizeLow) { return false; }
#elif PLATFORM_LINUX
    const int Folder = ::open(TCHAR_TO_UTF8(*Directory), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (Folder < 0) { return false; }
    ON_SCOPE_EXIT { ::close(Folder); };
    const int File = ::openat(Folder, "arcade.json", O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (File < 0) { return false; }
    ON_SCOPE_EXIT { ::close(File); };
    struct stat Info{};
    if (::fstat(File, &Info) != 0 || !S_ISREG(Info.st_mode) || Info.st_nlink != 1 ||
        Info.st_size <= 0 || Info.st_size > MaxBytes) { return false; }
    Bytes.SetNumUninitialized(static_cast<int32>(Info.st_size) + 1);
    if (::read(File, Bytes.GetData(), static_cast<size_t>(Bytes.Num())) != Info.st_size) { return false; }
#else
    return false;
#endif
    Bytes.SetNum(Bytes.Num() - 1, EAllowShrinking::No);
    return true;
}

// E01 checks JSON grammar. Reject escaped NUL and unpaired UTF-16 code units before
// UE can shorten a key or replace an invalid character while decoding its escapes.
static bool SafeEscapes(const FString& Text)
{
    bool bNeedsLow = false;
    for (int32 I = 0; I < Text.Len(); ++I)
    {
        if (Text[I] != TEXT('\\') || ++I >= Text.Len() || Text[I] != TEXT('u'))
        {
            if (bNeedsLow) { return false; }
            continue;
        }
        if (I + 4 >= Text.Len()) { return false; }
        uint32 Code = 0;
        for (int32 Digit = 0; Digit < 4; ++Digit)
        {
            const TCHAR C = Text[++I];
            if (!FChar::IsHexDigit(C)) { return false; }
            Code = Code * 16 + static_cast<uint32>(FParse::HexDigit(C));
        }
        if (Code == 0 || bNeedsLow != StringConv::IsLowSurrogate(Code)) { return false; }
        bNeedsLow = StringConv::IsHighSurrogate(Code);
    }
    return !bNeedsLow;
}

// UE's object lookup ignores case and some TryGet methods coerce scalar types.
static TSharedPtr<FJsonValue> Field(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, EJson Type)
{
    for (const auto& Pair : Object->Values)
    {
        if (FStringView(*Pair.Key, Pair.Key.Len()).Equals(Key, ESearchCase::CaseSensitive) &&
            Pair.Value.IsValid() && Pair.Value->Type == Type) { return Pair.Value; }
    }
    return nullptr;
}

static bool Flag(const TSharedPtr<FJsonObject>& Root, const TCHAR* Section, const TCHAR* Key, bool& Out)
{
    const auto Group = Field(Root, Section, EJson::Object);
    if (!Group.IsValid()) { return false; }
    const auto Value = Field(Group->AsObject(), Key, EJson::Boolean);
    return Value.IsValid() && Value->TryGetBool(Out);
}

static bool Read(const FString& Directory, FDisplayPreferences& Out, FString& Error)
{
    TArray<uint8> Bytes;
    if (!ReadBytes(Directory, Bytes))
    {
        Error = TEXT("Cannot read Saved/Preferences/arcade.json. Check access and the 64 KiB limit.");
        return false;
    }
    Error = TEXT("Use a valid UTF-8 Arcade JSON export.");
    if (Bytes.Contains(0)) { return false; }
    const FUTF8ToTCHAR Decoded(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
    const FString Text(Decoded.Length(), Decoded.Get());
    const FTCHARToUTF8 Encoded(*Text, Text.Len());
    TSharedPtr<FJsonObject> Root;
    Migration::E01::FReadError Detail;
    if (Encoded.Length() != Bytes.Num() || FMemory::Memcmp(Encoded.Get(), Bytes.GetData(), Bytes.Num()) != 0 ||
        !SafeEscapes(Text) || !Migration::E01::ParseObject(Text, Root, Detail)) { return false; }

    const auto Version = Field(Root, TEXT("schema_version"), EJson::String);
    const auto Name = Field(Root, TEXT("profile_name"), EJson::String);
    if (!Version.IsValid() || !Version->AsString().Equals(TEXT("1"), ESearchCase::CaseSensitive) ||
        !Name.IsValid() || Name->AsString().IsEmpty())
    {
        Error = TEXT("Use a named Arcade profile with schema version \"1\".");
        return false;
    }
    FDisplayPreferences Candidate;
    if (!Flag(Root, TEXT("hud"), TEXT("show_phase"), Candidate.bShowPhase) ||
        !Flag(Root, TEXT("selection"), TEXT("cycle_overlapping_bases"), Candidate.bCycleOverlappingBases))
    {
        Error = TEXT("Set hud.show_phase and selection.cycle_overlapping_bases to true or false.");
        return false;
    }
    Out = Candidate;
    Error.Reset();
    return true;
}
}

bool ReadArcadePreferences(FDisplayPreferences& Out, FString& Error)
{
    if (!ArcadePreferenceFile::Interactive())
    {
        Error = TEXT("Arcade import is available only in an interactive player window.");
        return false;
    }
    const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Preferences")));
    return ArcadePreferenceFile::Read(Directory, Out, Error);
}

#if WITH_DEV_AUTOMATION_TESTS
FString ArcadePreferenceTests::Directory(const FGuid& Id)
{
    return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),
        TEXT("arcade-preference-test-") + Id.ToString(EGuidFormats::Digits)));
}

bool ArcadePreferenceTests::Read(const FGuid& Id, FDisplayPreferences& Out, FString& Error)
{
    return ArcadePreferenceFile::Read(Directory(Id), Out, Error);
}
#endif
}
