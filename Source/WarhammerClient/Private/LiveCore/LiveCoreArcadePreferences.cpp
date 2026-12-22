#include "LiveCore/LiveCoreArcadePreferences.h"

#include "Containers/StringConv.h"
#include "CoreGlobals.h"
#include "Dom/JsonObject.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreMisc.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#elif PLATFORM_LINUX
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/stat.h>
#include <sys/syscall.h>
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

// Keep the validated directory and source open through publication. On Windows
// the directory handle denies delete sharing. On Linux address siblings by fd.
#if PLATFORM_LINUX
using FFolder = int;
#else
using FFolder = FString;
#endif

static bool WithSource(const FString& Directory,
    TFunctionRef<bool(const FFolder&, const TArray<uint8>&)> Use)
{
    TArray<uint8> Bytes;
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
#if PLATFORM_LINUX
    return Use(Folder, Bytes);
#else
    return Use(Directory, Bytes);
#endif
}

// Publish the flushed sibling in one move. Even a destination that appears
// during the write must survive, so the move itself must refuse replacement.
static bool Publish(const FFolder& Folder, const TArray<uint8>& Bytes)
{
#if PLATFORM_WINDOWS
    const FString Path = FPaths::Combine(Folder, TEXT("arcade-export.json"));
    const FString Pending = Path + TEXT(".pending");
    const ::HANDLE File = ::CreateFileW(*Pending, GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (File == INVALID_HANDLE_VALUE) { return false; }
    bool bPublished = false;
    ON_SCOPE_EXIT { if (!bPublished) { ::DeleteFileW(*Pending); } };
    const ::DWORD Size = static_cast<::DWORD>(Bytes.Num());
    ::DWORD Written = 0;
    const bool bFlushed = ::WriteFile(File, Bytes.GetData(), Size, &Written, nullptr) &&
        Written == Size && ::FlushFileBuffers(File);
    if (!::CloseHandle(File) || !bFlushed) { return false; }
    bPublished = ::MoveFileExW(*Pending, *Path, MOVEFILE_WRITE_THROUGH) != 0;
    return bPublished;
#elif PLATFORM_LINUX
    constexpr char Pending[] = "arcade-export.json.pending";
    const int File = ::openat(Folder, Pending, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (File < 0) { return false; }
    bool bPublished = false;
    ON_SCOPE_EXIT { if (!bPublished) { ::unlinkat(Folder, Pending, 0); } };
    const bool bFlushed = ::write(File, Bytes.GetData(), static_cast<size_t>(Bytes.Num())) == Bytes.Num() &&
        ::fsync(File) == 0;
    if (::close(File) != 0 || !bFlushed) { return false; }
    bPublished = ::syscall(SYS_renameat2, Folder, Pending, Folder, "arcade-export.json", RENAME_NOREPLACE) == 0;
    return bPublished;
#else
    return false;
#endif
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

static bool Decode(const TArray<uint8>& Bytes, FString& Text, FDisplayPreferences& Out, FString& Error)
{
    Error = TEXT("Use a valid UTF-8 Arcade JSON export.");
    if (Bytes.IsEmpty() || Bytes.Num() > MaxBytes || Bytes.Contains(0)) { return false; }
    // Use the same BOM-free UTF-8 format for import and export as Arcade's JSON writer.
    if (Bytes.Num() >= 3 && Bytes[0] == 0xef && Bytes[1] == 0xbb && Bytes[2] == 0xbf) { return false; }
    const FUTF8ToTCHAR Decoded(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
    Text = FString(Decoded.Length(), Decoded.Get());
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

static bool Read(const FString& Directory, FDisplayPreferences& Out, FString& Error)
{
    Error = TEXT("Cannot read Saved/Preferences/arcade.json. Check access and the 64 KiB limit.");
    return WithSource(Directory, [&](const FFolder&, const TArray<uint8>& Bytes)
    {
        FString Text;
        return Decode(Bytes, Text, Out, Error);
    });
}

// Decode has already checked strict JSON. Outside strings only true and false
// contain a 't' or 'f'. Pair these byte offsets with UE's decoded boolean tokens
// in document order, independent of line endings and UTF-8 character widths.
static int32 NextBoolean(const TArray<uint8>& Bytes, int32& Cursor)
{
    bool bQuoted = false;
    while (Cursor < Bytes.Num())
    {
        const uint8 C = Bytes[Cursor++];
        if (C == '"') { bQuoted = !bQuoted; }
        else if (bQuoted && C == '\\') { ++Cursor; }
        else if (!bQuoted && (C == 't' || C == 'f')) { return Cursor - 1; }
    }
    return INDEX_NONE;
}

static bool CopyWithFlags(const TArray<uint8>& Bytes, const FString& Text,
    const FDisplayPreferences& Values, TArray<uint8>& Copy)
{
    const auto Reader = TJsonReaderFactory<>::Create(Text);
    EJsonNotation Token;
    int32 Depth = 0;
    FString Section;
    int32 Cursor = 0;
    int32 Uncopied = 0;
    bool bSawPhase = false;
    bool bSawCycle = false;
    while (Reader->ReadNext(Token))
    {
        if (Token == EJsonNotation::Error) { return false; }
        if (Token == EJsonNotation::ObjectStart || Token == EJsonNotation::ArrayStart)
        {
            if (Depth == 1)
            {
                Section = Token == EJsonNotation::ObjectStart ? Reader->GetIdentifier() : FString();
            }
            ++Depth;
        }
        else if (Token == EJsonNotation::ObjectEnd || Token == EJsonNotation::ArrayEnd) { --Depth; }
        else if (Token == EJsonNotation::Boolean)
        {
            const int32 At = NextBoolean(Bytes, Cursor);
            if (At == INDEX_NONE || Reader->GetValueAsBoolean() != (Bytes[At] == 't')) { return false; }
            if (Depth != 2) { continue; }
            const FString& Key = Reader->GetIdentifier();
            const bool bPhase = Section.Equals(TEXT("hud"), ESearchCase::CaseSensitive) &&
                Key.Equals(TEXT("show_phase"), ESearchCase::CaseSensitive);
            const bool bCycle = Section.Equals(TEXT("selection"), ESearchCase::CaseSensitive) &&
                Key.Equals(TEXT("cycle_overlapping_bases"), ESearchCase::CaseSensitive);
            if (!bPhase && !bCycle) { continue; }
            bool& bSeen = bPhase ? bSawPhase : bSawCycle;
            if (bSeen || At < Uncopied) { return false; }
            bSeen = true;
            Copy.Append(Bytes.GetData() + Uncopied, At - Uncopied);
            const bool bValue = bPhase ? Values.bShowPhase : Values.bCycleOverlappingBases;
            Copy.Append(reinterpret_cast<const uint8*>(bValue ? "true" : "false"), bValue ? 4 : 5);
            Uncopied = At + (Bytes[At] == 't' ? 4 : 5);
        }
    }
    if (Depth != 0 || !bSawPhase || !bSawCycle || Uncopied > Bytes.Num() ||
        NextBoolean(Bytes, Cursor) != INDEX_NONE || !Reader->GetErrorMessage().IsEmpty()) { return false; }
    Copy.Append(Bytes.GetData() + Uncopied, Bytes.Num() - Uncopied);
    return true;
}

static bool Export(const FString& Directory, const FDisplayPreferences& Values, FString& Error)
{
    Error = TEXT("Cannot read the staged Arcade profile. Check access and the 64 KiB limit.");
    return WithSource(Directory, [&](const FFolder& Folder, const TArray<uint8>& Bytes)
    {
        FDisplayPreferences Checked;
        FString Text;
        if (!Decode(Bytes, Text, Checked, Error)) { return false; }

        TArray<uint8> Copy;
        if (!CopyWithFlags(Bytes, Text, Values, Copy) || Copy.Num() > MaxBytes ||
            !Decode(Copy, Text, Checked, Error) || Checked.bShowPhase != Values.bShowPhase ||
            Checked.bCycleOverlappingBases != Values.bCycleOverlappingBases)
        {
            Error = TEXT("Cannot produce a valid Arcade copy within 64 KiB.");
            return false;
        }
        if (!Publish(Folder, Copy))
        {
            Error = TEXT("Cannot create the copy. Check write access and move any earlier export aside.");
            return false;
        }
        Error.Reset();
        return true;
    });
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

bool ExportArcadePreferences(const FDisplayPreferences& Values, FString& Error)
{
    if (!ArcadePreferenceFile::Interactive())
    {
        Error = TEXT("Arcade export is available only in an interactive player window.");
        return false;
    }
    const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Preferences")));
    return ArcadePreferenceFile::Export(Directory, Values, Error);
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

bool ArcadePreferenceTests::Export(const FGuid& Id, const FDisplayPreferences& Values, FString& Error)
{
    return ArcadePreferenceFile::Export(Directory(Id), Values, Error);
}
#endif
}
