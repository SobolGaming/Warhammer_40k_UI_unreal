#include "LiveCore/LiveCorePreferenceStore.h"

#include "CoreGlobals.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreMisc.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#elif PLATFORM_LINUX
#include <cerrno>
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace Warhammer::LiveCore
{
namespace PreferenceFile
{
constexpr TCHAR Filename[] = TEXT("display.prefs");
constexpr char Pattern[] = "WHUI/1\nphase=0\ncycle=0\n";
constexpr int32 Size = sizeof(Pattern) - 1;
constexpr int32 Phase = sizeof("WHUI/1\nphase=") - 1;
constexpr int32 Cycle = Size - 2;
static_assert(Pattern[Phase] == '0' && Pattern[Cycle] == '0');

struct FRecord
{
    char Bytes[Size];

    explicit FRecord(const FDisplayPreferences& Values)
    {
        FMemory::Memcpy(Bytes, Pattern, Size);
        Bytes[Phase] = Values.bShowPhase ? '1' : '0';
        Bytes[Cycle] = Values.bCycleOverlappingBases ? '1' : '0';
    }
};

bool Same(const FDisplayPreferences& A, const FDisplayPreferences& B)
{
    return A.bShowPhase == B.bShowPhase && A.bCycleOverlappingBases == B.bCycleOverlappingBases;
}

// Missing is the only normal fallback. Reject links at our directory and file boundaries.
enum class EDirectoryState : uint8 { Missing, Ready, Unavailable };
EDirectoryState CheckDirectory(const FString& Directory)
{
#if PLATFORM_WINDOWS
    const ::DWORD Attr = ::GetFileAttributesW(*Directory);
    if (Attr == INVALID_FILE_ATTRIBUTES)
    {
        const ::DWORD Error = ::GetLastError();
        return Error == ERROR_FILE_NOT_FOUND || Error == ERROR_PATH_NOT_FOUND
            ? EDirectoryState::Missing : EDirectoryState::Unavailable;
    }
    return (Attr & FILE_ATTRIBUTE_DIRECTORY) && !(Attr & FILE_ATTRIBUTE_REPARSE_POINT)
        ? EDirectoryState::Ready : EDirectoryState::Unavailable;
#elif PLATFORM_LINUX
    struct stat Info{};
    if (::lstat(TCHAR_TO_UTF8(*Directory), &Info) != 0)
    { return errno == ENOENT ? EDirectoryState::Missing : EDirectoryState::Unavailable; }
    return S_ISDIR(Info.st_mode) ? EDirectoryState::Ready : EDirectoryState::Unavailable;
#else
    return EDirectoryState::Unavailable;
#endif
}

EPreferenceFileStatus Read(const FString& Path, FDisplayPreferences& Out)
{
    // Read at most one byte past the canonical end, without allocating from the file size.
    char Buffer[Size + 1] = {};
#if PLATFORM_WINDOWS
    ::HANDLE File = ::CreateFileW(*Path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (File == INVALID_HANDLE_VALUE)
    {
        return ::GetLastError() == ERROR_FILE_NOT_FOUND
            ? EPreferenceFileStatus::Defaults : EPreferenceFileStatus::ReadFailed;
    }
    ON_SCOPE_EXIT { ::CloseHandle(File); };
    ::BY_HANDLE_FILE_INFORMATION Info{};
    ::DWORD Count = 0;
    if (!::GetFileInformationByHandle(File, &Info) || Info.nNumberOfLinks != 1 ||
        (Info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
        !::ReadFile(File, Buffer, static_cast<::DWORD>(sizeof(Buffer)), &Count, nullptr))
    { return EPreferenceFileStatus::ReadFailed; }
    if (Count != static_cast<::DWORD>(Size) || Info.nFileSizeHigh != 0 || Info.nFileSizeLow != static_cast<::DWORD>(Size))
    { return EPreferenceFileStatus::Invalid; }
#elif PLATFORM_LINUX
    const int File = ::open(TCHAR_TO_UTF8(*Path), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (File < 0)
    { return errno == ENOENT ? EPreferenceFileStatus::Defaults : EPreferenceFileStatus::ReadFailed; }
    ON_SCOPE_EXIT { ::close(File); };
    struct stat Info{};
    if (::fstat(File, &Info) != 0 || !S_ISREG(Info.st_mode) || Info.st_nlink != 1)
    { return EPreferenceFileStatus::ReadFailed; }
    const auto Count = ::read(File, Buffer, sizeof(Buffer));
    if (Count < 0) { return EPreferenceFileStatus::ReadFailed; }
    if (Count != Size || Info.st_size != Size) { return EPreferenceFileStatus::Invalid; }
#else
    return EPreferenceFileStatus::ReadFailed;
#endif
    const FDisplayPreferences Values{Buffer[Phase] == '1', Buffer[Cycle] == '1'};
    if (FMemory::Memcmp(Buffer, FRecord(Values).Bytes, Size) != 0) { return EPreferenceFileStatus::Invalid; }
    Out = Values;
    return EPreferenceFileStatus::Loaded;
}

// One exclusive staging name serializes cooperating saves. Never clean up a file
// we did not create. The destination is never opened for writing or unlinked.
EPreferenceFileStatus Publish(const FString& Directory, const FDisplayPreferences& Current,
    bool bHadFile, const FDisplayPreferences& Baseline)
{
    const FString Path = FPaths::Combine(Directory, Filename);
    const FString Pending = Path + TEXT(".pending");
    const FRecord Record(Current);
    bool bPublished = false;
#if PLATFORM_WINDOWS
    ::HANDLE File = ::CreateFileW(*Pending, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (File == INVALID_HANDLE_VALUE) { return EPreferenceFileStatus::WriteFailed; }
    ON_SCOPE_EXIT { if (!bPublished) { ::DeleteFileW(*Pending); } };
    ::DWORD Written = 0;
    const bool bFlushed = ::WriteFile(File, Record.Bytes, static_cast<::DWORD>(Size), &Written, nullptr) &&
        Written == static_cast<::DWORD>(Size) && ::FlushFileBuffers(File);
    if (!::CloseHandle(File) || !bFlushed) { return EPreferenceFileStatus::WriteFailed; }
#elif PLATFORM_LINUX
    const FTCHARToUTF8 TempName(*Pending);
    const FTCHARToUTF8 FinalName(*Path);
    const int File = ::open(TempName.Get(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (File < 0) { return EPreferenceFileStatus::WriteFailed; }
    ON_SCOPE_EXIT { if (!bPublished) { ::unlink(TempName.Get()); } };
    const bool bFlushed = ::write(File, Record.Bytes, Size) == Size && ::fsync(File) == 0;
    if (::close(File) != 0 || !bFlushed) { return EPreferenceFileStatus::WriteFailed; }
#else
    return EPreferenceFileStatus::WriteFailed;
#endif
    // Strict canonical decoding makes equality equivalent to identical bytes.
    FDisplayPreferences OnDisk;
    const auto Found = Read(Path, OnDisk);
    if (Found == EPreferenceFileStatus::ReadFailed) { return Found; }
    if (bHadFile ? (Found != EPreferenceFileStatus::Loaded || !Same(OnDisk, Baseline))
                 : Found != EPreferenceFileStatus::Defaults)
    { return EPreferenceFileStatus::Changed; }

#if PLATFORM_WINDOWS
    const ::DWORD Flags = MOVEFILE_WRITE_THROUGH | (bHadFile ? MOVEFILE_REPLACE_EXISTING : 0);
    bPublished = ::MoveFileExW(*Pending, *Path, Flags) != 0;
#elif PLATFORM_LINUX
    bPublished = ::syscall(SYS_renameat2, AT_FDCWD, TempName.Get(), AT_FDCWD, FinalName.Get(),
        bHadFile ? 0U : RENAME_NOREPLACE) == 0;
#endif
    return bPublished ? EPreferenceFileStatus::Saved : EPreferenceFileStatus::WriteFailed;
}
}

bool FPreferenceStore::IsInteractiveCommandLine(const TCHAR* CommandLine)
{
    if (!CommandLine || FCString::Stristr(CommandLine, TEXT("ExecCmds=")) ||
        FCString::Stristr(CommandLine, TEXT("TestExit="))) { return false; }
    for (const TCHAR* Flag : {TEXT("DelayedSpectator"), TEXT("LiveCoreCameraInputProof"),
        TEXT("LiveCoreCameraInputProofOwnedProcess"), TEXT("unattended"), TEXT("nullrhi"),
        TEXT("RenderOffScreen"), TEXT("nowrite"), TEXT("AutomationTest")})
    {
        if (FParse::Param(CommandLine, Flag)) { return false; }
    }
    return true;
}

FDisplayPreferences FPreferenceStore::LoadForPlayer()
{
    if (IsRunningCommandlet() || GIsAutomationTesting || FApp::IsUnattended() ||
        !FApp::CanEverRender() || !IsInteractiveCommandLine(FCommandLine::Get()))
    { return {}; }
    return Load(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Preferences"))));
}

FDisplayPreferences FPreferenceStore::Load(const FString& Folder)
{
    Directory = Folder;
    Baseline = {};
    switch (PreferenceFile::CheckDirectory(Directory))
    {
    case PreferenceFile::EDirectoryState::Missing: FileStatus = EPreferenceFileStatus::Defaults; break;
    case PreferenceFile::EDirectoryState::Ready:
        FileStatus = PreferenceFile::Read(FPaths::Combine(Directory, PreferenceFile::Filename), Baseline);
        break;
    default: FileStatus = EPreferenceFileStatus::ReadFailed; break;
    }
    bHadFile = FileStatus == EPreferenceFileStatus::Loaded;
    return Baseline;
}

bool FPreferenceStore::CanSave() const
{
    return FileStatus == EPreferenceFileStatus::Defaults || FileStatus == EPreferenceFileStatus::Loaded ||
        FileStatus == EPreferenceFileStatus::Saved || FileStatus == EPreferenceFileStatus::WriteFailed;
}

bool FPreferenceStore::Save(const FDisplayPreferences& Current)
{
    if (!CanSave()) { return false; }
    const auto Before = PreferenceFile::CheckDirectory(Directory);
    if (Before == PreferenceFile::EDirectoryState::Missing && bHadFile)
    {
        FileStatus = EPreferenceFileStatus::Changed;
        return false;
    }
    if ((Before == PreferenceFile::EDirectoryState::Missing && !IFileManager::Get().MakeDirectory(*Directory, true)) ||
        PreferenceFile::CheckDirectory(Directory) != PreferenceFile::EDirectoryState::Ready)
    {
        FileStatus = EPreferenceFileStatus::WriteFailed;
        return false;
    }
    FileStatus = PreferenceFile::Publish(Directory, Current, bHadFile, Baseline);
    if (FileStatus != EPreferenceFileStatus::Saved) { return false; }
    Baseline = Current;
    bHadFile = true;
    return true;
}

bool FPreferenceStore::HasError() const
{
    return FileStatus == EPreferenceFileStatus::Invalid || FileStatus == EPreferenceFileStatus::ReadFailed ||
        FileStatus == EPreferenceFileStatus::Changed || FileStatus == EPreferenceFileStatus::WriteFailed;
}

FString FPreferenceStore::Notice(const FDisplayPreferences& Current) const
{
    switch (FileStatus)
    {
    case EPreferenceFileStatus::Disabled: return TEXT("Shared by both players until this window closes.");
    case EPreferenceFileStatus::Invalid: return TEXT("Unsupported or damaged display.prefs. Saving disabled. Both players share temporary settings.");
    case EPreferenceFileStatus::ReadFailed: return TEXT("Cannot read display.prefs. Saving disabled. Check access and restart.");
    case EPreferenceFileStatus::Changed: return TEXT("Settings changed elsewhere. File preserved. Restart to reload.");
    case EPreferenceFileStatus::WriteFailed: return TEXT("Could not save. Check write access or an unfinished display.prefs.pending save.");
    default: break;
    }
    if (!PreferenceFile::Same(Current, Baseline)) { return TEXT("Both players share these changes. Save to keep them here."); }
    if (FileStatus == EPreferenceFileStatus::Defaults) { return TEXT("Using defaults for both players. Save to keep settings here."); }
    return FileStatus == EPreferenceFileStatus::Loaded ? TEXT("Loaded local settings for both players.")
        : TEXT("Saved for both players on this installation.");
}
}
