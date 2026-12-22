#include "LiveCore/LiveCoreRuntimeData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "WarhammerClientGameMode.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

namespace
{
constexpr EAutomationTestFlags DataFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRuntimeFixtureTest, "Warhammer.RuntimeData.CanonicalSession", DataFlags)
bool FLiveCoreRuntimeFixtureTest::RunTest(const FString&)
{
    TSharedPtr<FJsonObject> Payload; FString Error;
    const FString Path = LiveCoreRuntimeData::CanonicalSessionCreatePath();
    TestTrue(TEXT("Canonical data resolves within this runtime Content directory"), Path.StartsWith(FPaths::ProjectContentDir()));
    if (!TestTrue(TEXT("Pinned session-create bytes load through UFS without a tests directory"),
        LiveCoreRuntimeData::ReadCanonicalSessionCreate(Path, Payload, Error))) { return false; }
    TestTrue(TEXT("Successful load clears diagnostic"), Error.IsEmpty());
    TestEqual(TEXT("Canonical payload schema"), Payload->GetStringField(TEXT("schema_version")), FString(TEXT("session-create-v6-numerical-identity")));
    TestTrue(TEXT("Canonical payload retains its Core config"), Payload->GetObjectField(TEXT("config")).IsValid());
    const auto Identity = Payload->GetObjectField(TEXT("config"))->GetObjectField(TEXT("numerical_identity"));
    if (!TestTrue(TEXT("Creation binds the numerical identity"), Identity.IsValid())) { return false; }
    TestEqual(TEXT("Numerical identity version"), Identity->GetStringField(TEXT("version")), FString(TEXT("engine-numerical-identity-v1")));
    TestEqual(TEXT("Original binary poses"), Identity->GetStringField(TEXT("coordinate_representation_id")), FString(TEXT("binary-float-pose-v1")));
    TestEqual(TEXT("Whole-path budget policy"), Identity->GetStringField(TEXT("numerical_policy_id")), FString(TEXT("binary-inch-milli-inch-movement-budget-v1")));
    const FString Seed = Payload->GetObjectField(TEXT("config"))->GetStringField(TEXT("private_rng_seed"));
    bool bLowerHex = Seed.Len() == 64;
    for (TCHAR C : Seed) { bLowerHex &= (C >= '0' && C <= '9') || (C >= 'a' && C <= 'f'); }
    TestTrue(TEXT("Private seed is exactly 32 lower-case hexadecimal bytes without displaying its value"), bLowerHex);
    TSharedPtr<FJsonObject> Second;
    if (!TestTrue(TEXT("A second creation independently obtains secure randomness"),
        LiveCoreRuntimeData::ReadCanonicalSessionCreate(Path, Second, Error))) { return false; }
    TestTrue(TEXT("Separate creates never reuse the first private seed"),
        Seed != Second->GetObjectField(TEXT("config"))->GetStringField(TEXT("private_rng_seed")));
    FString PublishedText; TSharedPtr<FJsonObject> Published;
    if (!TestTrue(TEXT("The published example remains readable"), FFileHelper::LoadFileToString(PublishedText, *Path))) { return false; }
    const auto Reader = TJsonReaderFactory<>::Create(PublishedText);
    if (!TestTrue(TEXT("The exact public example parses independently"), FJsonSerializer::Deserialize(Reader, Published))) { return false; }
    TestTrue(TEXT("The known public example seed is never used for the private create"),
        Seed != Published->GetObjectField(TEXT("config"))->GetStringField(TEXT("private_rng_seed")));

    const FString WarlordPath = LiveCoreRuntimeData::WarlordSessionCreatePath();
    TestTrue(TEXT("Warlords use staged project content"), WarlordPath.StartsWith(FPaths::ProjectContentDir()));
    if (!TestTrue(TEXT("Warlords load independently from UFS"),
        LiveCoreRuntimeData::ReadWarlordSessionCreate(WarlordPath, Payload, Error)) ||
        !TestTrue(TEXT("Warlords support a second create"),
        LiveCoreRuntimeData::ReadWarlordSessionCreate(WarlordPath, Second, Error))) { return false; }
    const auto Config = Payload->GetObjectField(TEXT("config"));
    TestFalse(TEXT("Creation supplies the game ID separately"), Config->HasField(TEXT("game_id")));
    const FString Fresh = Config->GetStringField(TEXT("private_rng_seed"));
    bool bValid = Fresh.Len() == 64;
    for (TCHAR C : Fresh) { bValid &= (C >= '0' && C <= '9') || (C >= 'a' && C <= 'f'); }
    TestTrue(TEXT("Each Warlord game has a private 32-byte seed"), bValid && Fresh != Seed &&
        Fresh != Second->GetObjectField(TEXT("config"))->GetStringField(TEXT("private_rng_seed")));
    TestFalse(TEXT("Canonical bytes cannot be loaded as Warlords"),
        LiveCoreRuntimeData::ReadWarlordSessionCreate(Path, Payload, Error));
    TestFalse(TEXT("Warlord bytes cannot be loaded as canonical"),
        LiveCoreRuntimeData::ReadCanonicalSessionCreate(WarlordPath, Second, Error));
    TestFalse(TEXT("Cross-profile failures clear outputs"), Payload.IsValid() || Second.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMissingRuntimeFixtureTest, "Warhammer.RuntimeData.MissingSessionFails", DataFlags)
bool FLiveCoreMissingRuntimeFixtureTest::RunTest(const FString&)
{
    const FString Missing = FPaths::Combine(FPaths::ProjectSavedDir(),
        TEXT("missing-runtime-data-") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".json"));
    TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>(); FString Error;
    TestFalse(TEXT("Missing runtime data is a visible local failure"), LiveCoreRuntimeData::ReadCanonicalSessionCreate(Missing, Payload, Error));
    TestFalse(TEXT("No previous payload survives a missing-data failure"), Payload.IsValid());
    TestTrue(TEXT("Missing-data diagnostic identifies runtime data"), Error.Contains(TEXT("runtime session-create data is missing or unreadable")));
    Payload = MakeShared<FJsonObject>();
    TestFalse(TEXT("Missing Warlord data fails locally"), LiveCoreRuntimeData::ReadWarlordSessionCreate(Missing, Payload, Error));
    TestTrue(TEXT("A missing Warlord template discards the payload"), !Payload.IsValid() && !Error.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCorruptRuntimeFixtureTest, "Warhammer.RuntimeData.CorruptSessionFails", DataFlags)
bool FLiveCoreCorruptRuntimeFixtureTest::RunTest(const FString&)
{
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Load the actual runtime file for the corruption control"),
        FFileHelper::LoadFileToArray(Bytes, *LiveCoreRuntimeData::CanonicalSessionCreatePath())) || Bytes.IsEmpty()) { return false; }
    const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(),
        TEXT("runtime-data-corrupt-") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".json"));
    ON_SCOPE_EXIT { TestTrue(TEXT("Remove only this test's temporary file"), IFileManager::Get().Delete(*Path, false)); };
    if (!TestTrue(TEXT("Runtime Saved directory is writable"), IFileManager::Get().MakeDirectory(*FPaths::ProjectSavedDir(), true))) { return false; }
    // Keep the length unchanged so the portable checksum, rather than size alone,
    // must reject the actual file read. The shipped Content file is never edited.
    Bytes[Bytes.Num() / 2] ^= 1;
    if (!TestTrue(TEXT("Write the isolated corruption control"), FFileHelper::SaveArrayToFile(Bytes, *Path))) { return false; }
    TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>(); FString Error;
    TestFalse(TEXT("Changed bytes cannot be submitted as a canonical session"), LiveCoreRuntimeData::ReadCanonicalSessionCreate(Path, Payload, Error));
    TestFalse(TEXT("No previous payload survives checksum failure"), Payload.IsValid());
    TestEqual(TEXT("Original checksum-failure diagnostic is preserved"), Error,
        FString(TEXT("Canonical session-create fixture checksum differs from the selected Core fixture.")));
    Bytes.Pop();
    if (!TestTrue(TEXT("Write the isolated truncation control"), FFileHelper::SaveArrayToFile(Bytes, *Path))) { return false; }
    TestFalse(TEXT("Truncated data also fails closed"), LiveCoreRuntimeData::ReadCanonicalSessionCreate(Path, Payload, Error));
    TestFalse(TEXT("Truncation cannot publish a payload"), Payload.IsValid());

    if (!TestTrue(TEXT("Read Warlord bytes for the same-size mutation"),
        FFileHelper::LoadFileToArray(Bytes, *LiveCoreRuntimeData::WarlordSessionCreatePath())) || Bytes.IsEmpty()) { return false; }
    Bytes[Bytes.Num() / 2] ^= 1;
    if (!TestTrue(TEXT("Write only the mutated copy"), FFileHelper::SaveArrayToFile(Bytes, *Path))) { return false; }
    Payload = MakeShared<FJsonObject>();
    TestFalse(TEXT("Changed Warlord data fails locally"), LiveCoreRuntimeData::ReadWarlordSessionCreate(Path, Payload, Error));
    TestTrue(TEXT("Warlord checksum failure discards the payload"), !Payload.IsValid() && Error.Contains(TEXT("checksum")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRuntimeResourcesTest, "Warhammer.RuntimeData.StartupResources",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRuntimeResourcesTest::RunTest(const FString&)
{
    FString Map, Mode;
    TestTrue(TEXT("Runtime startup map is configured"), GConfig && GConfig->GetString(TEXT("/Script/EngineSettings.GameMapsSettings"), TEXT("GameDefaultMap"), Map, GEngineIni));
    TestTrue(TEXT("Runtime GameMode is configured"), GConfig && GConfig->GetString(TEXT("/Script/EngineSettings.GameMapsSettings"), TEXT("GlobalDefaultGameMode"), Mode, GEngineIni));
    TestEqual(TEXT("Configured map remains the current client Entry map"), Map, FString(TEXT("/Engine/Maps/Entry")));
    TestEqual(TEXT("Configured GameMode remains the ordinary live client"), Mode, FString(TEXT("/Script/WarhammerClient.WarhammerClientGameMode")));
    TestTrue(TEXT("Startup map package is present in this runtime"), FPackageName::DoesPackageExist(TEXT("/Engine/Maps/Entry")));
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    TestNotNull(TEXT("Dynamically loaded Cube is available"), Cube);
    TestNotNull(TEXT("Dynamically loaded Cylinder is available"), Cylinder);
    if (TestNotNull(TEXT("Dynamically loaded display material is available"), Material))
    {
        TArray<FMaterialParameterInfo> Parameters; TArray<FGuid> Ids;
        Material->GetAllVectorParameterInfo(Parameters, Ids);
        TestTrue(TEXT("Display material retains the client's required Color parameter"),
            Parameters.ContainsByPredicate([](const FMaterialParameterInfo& P) { return P.Name == TEXT("Color"); }));
    }
    // Installed CoreStyle uses these runtime Slate fonts; Slate.Build.cs declares
    // their UFS runtime dependencies. Reading bytes proves availability only.
    for (const TCHAR* Font : { TEXT("Roboto-Regular.ttf"), TEXT("Roboto-Bold.ttf"), TEXT("DroidSansFallback.ttf") })
    {
        TArray<uint8> FontBytes;
        const FString FontPath = FPaths::Combine(FPaths::EngineContentDir(), TEXT("Slate/Fonts"), Font);
        TestTrue(FString::Printf(TEXT("Required runtime Slate font bytes are readable: %s"), Font),
            FFileHelper::LoadFileToArray(FontBytes, *FontPath) && !FontBytes.IsEmpty());
    }
    bool bLiveStartup = false;
    if (GEngine)
    {
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            UWorld* World = Context.World();
            const auto* GameMode = World && World->IsGameWorld() ? World->GetAuthGameMode() : nullptr;
            bLiveStartup |= GameMode && GameMode->GetClass() == AWarhammerClientGameMode::StaticClass() &&
                World->GetOutermost()->GetName().Equals(TEXT("/Engine/Maps/Entry"), ESearchCase::CaseSensitive);
        }
    }
    TestTrue(TEXT("Actual current game world uses Entry and the ordinary live GameMode"), bLiveStartup);
    AddInfo(TEXT("Runtime data/assets/font bytes/config/world check only; NullRHI success does not verify shader execution, text rendering, board or interaction fidelity."));
    return true;
}

#endif
