#include "LiveCore/LiveCoreRuntimeData.h"

#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include "IPlatformCrypto.h"
#include "PlatformCryptoTypes.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"

namespace LiveCoreRuntimeData
{
FString CanonicalSessionCreatePath()
{
    return FPaths::Combine(FPaths::ProjectContentDir(),
        TEXT("RuntimeData/Core/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/session-create.json"));
}

FString SessionCreatePath496()
{
    return FPaths::Combine(FPaths::ProjectContentDir(),
        TEXT("RuntimeData/Core/275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json"));
}

namespace
{
constexpr TCHAR WarlordFolder[] = TEXT("RuntimeData/Core/743670faed17002c2dfbb846c682e4aa34f8c23e");
constexpr TCHAR WarlordBFile[] = TEXT("warlord-template.json");
constexpr TCHAR WarlordCFile[] = TEXT("warlord-c-template.json");

struct FCreatePin
{
    int32 Bytes;
    const TCHAR* Hash;
    const TCHAR* WarlordLayout;
};

constexpr FCreatePin CanonicalPin{225070, TEXT("73385BBA0A5F3D6A201C59AAB03F741AC7C7D22B"), nullptr};
constexpr FCreatePin Standard496Pin{225078, TEXT("4F945015497659ECD5D3211ED93DE2BCD1FFA765"), nullptr};
constexpr FCreatePin WarlordBPin{989670, TEXT("24CD5F6C804CE819C3E53C0B81D40908B0D36582"),
    TEXT("purge-the-foe-vs-disruption-layout-2")};
constexpr FCreatePin WarlordCPin{998917, TEXT("6C2FC695C486C29668D1FD20D706E75BA4D2D33F"),
    TEXT("purge-the-foe-vs-disruption-layout-3")};

bool ReadPinnedCreate(const FCreatePin& Pin, const FString& Path, TSharedPtr<FJsonObject>& OutPayload, FString& OutError)
{
    OutPayload.Reset();
    const bool bWarlord = Pin.WarlordLayout != nullptr;
    const TCHAR* ChecksumError = bWarlord ? TEXT("Warlord template checksum differs from the pinned Core 49.4.0 preset.")
        : TEXT("Canonical session-create fixture checksum differs from the selected Core fixture.");
    const TCHAR* InvalidPayload = bWarlord ? TEXT("Invalid Warlord template.") : TEXT("Invalid canonical session-create payload.");
    const int64 FileBytes = IFileManager::Get().FileSize(*Path);
    if (FileBytes < 0)
    { OutError = TEXT("Required runtime session-create data is missing or unreadable."); return false; }
    if (FileBytes != Pin.Bytes)
    { OutError = ChecksumError; return false; }
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *Path))
    { OutError = TEXT("Required runtime session-create data is missing or unreadable."); return false; }
    // The installed Windows SHA256 hook asserts. Keep the portable checksum
    // for consistency and verify the profile separately at session creation.
    if (Bytes.Num() != Pin.Bytes || !FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString().Equals(
        Pin.Hash, ESearchCase::IgnoreCase))
    { OutError = ChecksumError; return false; }
    const FUTF8ToTCHAR Decoded(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
    const FString Text(Decoded.Length(), Decoded.Get());
    const FTCHARToUTF8 Reencoded(*Text, Text.Len());
    if (Reencoded.Length() != Bytes.Num() || FMemory::Memcmp(Reencoded.Get(), Bytes.GetData(), Bytes.Num()) != 0)
    { OutError = bWarlord ? TEXT("Invalid UTF-8 Warlord template.") : TEXT("Invalid UTF-8 canonical session-create payload."); return false; }
    TSharedPtr<FJsonObject> Candidate;
    Warhammer::Migration::E01::FReadError ReadError;
    if (!Warhammer::Migration::E01::ParseObject(Text, Candidate, ReadError))
    { OutError = InvalidPayload; return false; }
    FString Schema;
    const TSharedPtr<FJsonObject>* Config = nullptr;
    if (!Candidate->TryGetStringField(TEXT("schema_version"), Schema) ||
        !Schema.Equals(TEXT("session-create-v6-numerical-identity"), ESearchCase::CaseSensitive) ||
        !Candidate->TryGetObjectField(TEXT("config"), Config) || !Config || !Config->IsValid())
    { OutError = InvalidPayload; return false; }
    if (bWarlord)
    {
        const TSharedPtr<FJsonObject>* Mission = nullptr;
        FString Terrain, Battlefield;
        if ((*Config)->HasField(TEXT("private_rng_seed")) || (*Config)->HasField(TEXT("game_id")) ||
            !(*Config)->TryGetObjectField(TEXT("mission_setup"), Mission) || !Mission || !Mission->IsValid() ||
            !(*Mission)->TryGetStringField(TEXT("terrain_layout_id"), Terrain) ||
            !(*Mission)->TryGetStringField(TEXT("battlefield_layout_id"), Battlefield) ||
            !Terrain.Equals(Pin.WarlordLayout, ESearchCase::CaseSensitive) ||
            !Battlefield.Equals(Pin.WarlordLayout, ESearchCase::CaseSensitive))
        { OutError = InvalidPayload; return false; }
    }
    // Create independent cryptographic randomness for each privileged create
    // payload. Never derive it from game_id, display it, or retain it in state.
    auto Crypto = IPlatformCrypto::Get().CreateContext();
    uint8 SeedBytes[32] = {};
    if (!Crypto.IsValid() || Crypto->CreateRandomBytes(MakeArrayView(SeedBytes)) != EPlatformCryptoResult::Success)
    {
        FMemory::Memzero(SeedBytes, sizeof(SeedBytes));
        OutError = TEXT("Secure randomness is unavailable; no session-create payload was produced.");
        return false;
    }
    (*Config)->SetStringField(TEXT("private_rng_seed"), BytesToHex(SeedBytes, UE_ARRAY_COUNT(SeedBytes)).ToLower());
    FMemory::Memzero(SeedBytes, sizeof(SeedBytes));
    OutPayload = MoveTemp(Candidate); OutError.Reset(); return true;
}
}

bool ReadCanonicalSessionCreate(const FString& Path, TSharedPtr<FJsonObject>& OutPayload, FString& OutError)
{
    return ReadPinnedCreate(CanonicalPin, Path, OutPayload, OutError);
}

bool ReadSessionCreate496(const FString& Path, TSharedPtr<FJsonObject>& OutPayload, FString& OutError)
{
    return ReadPinnedCreate(Standard496Pin, Path, OutPayload, OutError);
}

FString WarlordSessionCreatePath()
{
    return FPaths::Combine(FPaths::ProjectContentDir(), WarlordFolder, WarlordBFile);
}

FString WarlordCSessionCreatePath()
{
    return FPaths::Combine(FPaths::ProjectContentDir(), WarlordFolder, WarlordCFile);
}

bool ReadWarlordSessionCreate(const FString& Path, TSharedPtr<FJsonObject>& OutPayload, FString& OutError)
{
    const FString Filename = FPaths::GetCleanFilename(Path);
    if (Filename.Equals(WarlordBFile, ESearchCase::CaseSensitive))
    { return ReadPinnedCreate(WarlordBPin, Path, OutPayload, OutError); }
    if (Filename.Equals(WarlordCFile, ESearchCase::CaseSensitive))
    { return ReadPinnedCreate(WarlordCPin, Path, OutPayload, OutError); }
    OutPayload.Reset();
    OutError = TEXT("Unknown Warlord template filename.");
    return false;
}
}
