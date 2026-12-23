#include "LiveCore/LiveCoreDeploymentAim.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreStratagemReview.h"
#include "LiveCore/LiveCoreShootingReview.h"
#include "LiveCore/LiveCoreInspection.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformMisc.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

// Shared synthetic 49.3 offer from LiveCoreDeploymentProtocolTests.cpp.
namespace LiveCoreDeploymentTest
{
    FString Projection(int32 Count);
    FString NormalProjection(int32 Count);
    FString ReserveProjection(int32 Count, const TCHAR* Kind);
}

struct FOpenRequestAttempt
{
    FString Verb;
    FString Path;
    bool bMutation;
    bool bAdministrator;
};

struct FLiveCoreSessionCreationTestAccess
{
    static bool TryStratagemUse(FLiveCoreSession& Client, const FLiveCoreDeclineOffer& Offer)
    {
        return Client.SubmitStratagemUse(Offer);
    }
    static bool RetiredForCurrentViewer(const FLiveCoreSession& Client, const FString& Request)
    {
        return Client.AlreadyAcceptedSetup(Request);
    }
    static void RetireSetupRequest(FLiveCoreSession& Client, const FString& Viewer, const FString& Request)
    {
        Client.AcceptedSetupRequests.FindOrAdd(Viewer).Add(Request);
    }
    static void BindViewer(FLiveCoreSession& Client, const FString& Viewer, const FString& Game)
    {
        Client.VerifiedGameId = Game;
        Client.ExpectedViewerPlayerId = Viewer;
    }
    static void BindInterruptedCharge(FLiveCoreSession& Client, const FString& Viewer = TEXT("player-a"))
    {
        BindViewer(Client, Viewer, TEXT("game-1"));
    }
    static void MissingHistoryCredential(FLiveCoreSession& Client, FLiveCoreState&& Candidate)
    {
        Client.PlayerToken.Reset();
        Client.FetchRollOutcome(MoveTemp(Candidate), LiveCoreAttackOutcome::FRead{});
    }
    static void BlockRequests(FLiveCoreSession& Client, int32& Count)
    {
        Client.RequestAttemptForTests = [&Count](const FString&, const FString&, bool, bool) { ++Count; };
    }
    static void RecordAndBlockRequests(FLiveCoreSession& Client, TArray<FOpenRequestAttempt>& Attempts)
    {
        Client.RequestAttemptForTests = [&Attempts](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
        { Attempts.Add({Verb, Path, bMutation, bAdministrator}); };
    }
    static void HoldRequests(FLiveCoreSession& Client, TArray<FOpenRequestAttempt>& Attempts)
    {
        RecordAndBlockRequests(Client, Attempts);
        Client.BlockedReplyForTests.Emplace();
    }
    static bool Respond(FLiveCoreSession& Client, int32 Status, const FString& Body)
    {
        if (!Client.State.bBusy || !Client.BlockedReplyForTests.IsSet() || !Client.BlockedReplyForTests.GetValue())
        { return false; }
        auto Reply = MoveTemp(Client.BlockedReplyForTests.GetValue());
        Client.State.bBusy = false;
        Client.State.LastHttpStatus = Status;
        Reply(Status, Body);
        return true;
    }
    static FString CreatingGame(const FLiveCoreSession& Client) { return Client.CreatingGameId; }
    static FLiveCoreState& MutableState(FLiveCoreSession& Client) { return Client.State; }
    static int32 MovementCount(const FLiveCoreSession& Client)
    {
        const auto* View = Client.MovementViews.Find(Client.State.ViewerPlayerId);
        return View ? View->MovementUnitCount : INDEX_NONE;
    }
    static void RetainPending(FLiveCoreSession& Client)
    {
        FLiveCoreSession::FPendingCommand Command;
        Command.Body = TEXT("retained-exact-command"); Command.Id = TEXT("retained-id");
        Command.Operation = TEXT("submit_finite_decision"); Command.ExpectedRevision = 7;
        Client.PendingCommand = MoveTemp(Command);
    }
    static bool HasExactRetainedCommand(const FLiveCoreSession& Client)
    {
        return Client.PendingCommand.IsSet() && Client.PendingCommand->Body == TEXT("retained-exact-command") &&
            Client.PendingCommand->Id == TEXT("retained-id") && Client.PendingCommand->ExpectedRevision == 7;
    }
    static bool HasNoAdminCredential(const FLiveCoreSession& Client) { return Client.AdministratorToken.IsEmpty(); }
    static void ExistingReply(FLiveCoreSession& Client, int32 Status, const FString& Body, const FString& ExpectedSessionId)
    { Client.HandleExistingReply(Status, Body, ExpectedSessionId); }
    static void CheckRequestBlocker(FLiveCoreSession& Client)
    {
        Client.Request(TEXT("GET"), TEXT("/test-must-not-be-sent"),
            FLiveCoreSession::ECredential::Administrator, FString(), false,
            [](int32, const FString&) {});
    }
    static void ExpectCreation(FLiveCoreSession& Client, const FString& GameId) { Client.CreatingGameId = GameId; }
    static void CreationReply(FLiveCoreSession& Client, int32 Status, const FString& Body)
    {
        Client.HandleCreateReply(Status, Body);
    }
    static void ProjectionReply(FLiveCoreSession& Client, int32 Status, const FString& Body,
        TOptional<LiveCoreAttackOutcome::FRead> History = {})
    { Client.HandleProjectionReply(Status, Body, MoveTemp(History)); }
    static void CommandReply(FLiveCoreSession& Client, int32 Status, const FString& Body)
    {
        Client.State.LastHttpStatus = Status;
        Client.HandleCommandReply(Status, Body);
    }
    static FString PendingBody(const FLiveCoreSession& Client)
    { return Client.PendingCommand.IsSet() ? Client.PendingCommand->Body : FString(); }
    static void SeedPrivateDisplay(FLiveCoreSession& Client)
    {
        auto& State = Client.State; State.Endpoint = TEXT("http://127.0.0.1:8765");
        State.bHasSession = true; State.SessionId = TEXT("session-synthetic-handoff"); State.SessionRevision = 2;
        State.ProjectionRevision = 2; State.ProjectionVersion = 7; State.ViewerPlayerId = TEXT("player-a");
        State.Phase = TEXT("old-private-phase"); State.RequestId = TEXT("old-private-request");
        State.RequestType = TEXT("old-private-type"); State.MissionSummary = TEXT("old-private-missions");
        State.Error = TEXT("old-private-error"); State.RecordedCommandError = State.Error;
        State.bLastCommandHasOutcome = true; State.bLastCommandAccepted = true; State.bLastCommandCommitted = true;
        State.LastOutcomeCode = TEXT("old-private-outcome"); State.AcceptedActionCount = 9;
        State.SaveOutcome.Emplace(); State.SaveOutcome->Replacement = 6;
        State.LastHttpStatus = 200; State.BoardBoundsInches = FBox2D(FVector2D(0, 0), FVector2D(44, 60));
        State.Terrain.AddDefaulted(); State.Objectives.AddDefaulted(); State.Models.AddDefaulted(); State.Options.AddDefaulted();
        State.bHasPublicArmyRosters = true; State.PublicArmyRosters.AddDefaulted();
        Client.AdministratorToken = TEXT("synthetic-admin"); Client.PlayerToken = TEXT("synthetic-player");
    }
    static bool CredentialsCleared(const FLiveCoreSession& Client)
    { return Client.AdministratorToken.IsEmpty() && Client.PlayerToken.IsEmpty(); }
    static bool UsesPlayerACredential(const FLiveCoreSession& Client)
    { return !Client.PlayerToken.IsEmpty() && Client.PlayerToken == FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_TOKEN")) && Client.AdministratorToken.IsEmpty(); }
    static bool UsesPlayerBCredential(const FLiveCoreSession& Client)
    { return !Client.PlayerToken.IsEmpty() && Client.PlayerToken == FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_B_TOKEN")) && Client.AdministratorToken.IsEmpty(); }
    static uint64 CurrentGeneration(const FLiveCoreSession& Client) { return Client.Generation; }
    static bool ReplyMatchesGeneration(FLiveCoreSession& Client, uint64 Generation)
    {
        auto Request = FHttpModule::Get().CreateRequest(); Client.ActiveRequest = Request;
        const bool Accepted = Client.IsCurrentReply(Generation, Request); Client.ActiveRequest.Reset(); return Accepted;
    }
    static void SetUnsentActiveRequest(FLiveCoreSession& Client)
    { Client.ActiveRequest = FHttpModule::Get().CreateRequest(); }
    static void SeedAttachedPlayer(FLiveCoreSession& Client)
    {
        SeedPrivateDisplay(Client);
        Client.VerifiedGameId = Client.CreatingGameId = TEXT("synthetic-game");
        Client.State.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
        Client.State.TacticalCards.Add(TEXT("old-card"));
        Client.State.PublicPoints.Emplace();
    }
    static void AwaitFinalMetadata(FLiveCoreSession& Client)
    { Client.PendingFinalView = MakeUnique<FLiveCoreSession::FPendingFinalView>(); }
    static void AwaitFinalProjection(FLiveCoreSession& Client)
    { Client.PendingFinalResult.Emplace(); }
    static void CompleteGame(FLiveCoreSession& Client)
    {
        auto& State = Client.State;
        LiveCoreProtocol::InvalidateDecisionPresentation(State);
        State.Phase = TEXT("complete");
        State.DecisionPresentation = ELiveCoreDecisionPresentation::GameComplete;
        Client.bCompletedSession = true;
        State.FinalResult.Emplace();
        auto& Final = *State.FinalResult;
        Final.SessionId = State.SessionId; Final.GameId = Client.VerifiedGameId;
        Final.ViewerPlayerId = State.ViewerPlayerId;
        Final.Revision = State.ProjectionRevision; Final.ProjectionVersion = State.ProjectionVersion;
        Final.BattleRound = 5; Final.bDraw = true;
        Final.VictoryA = Final.VictoryB = Final.RawVictoryA = Final.RawVictoryB = 0;
        Final.WinnerPlayerIds = {TEXT("player-a"), TEXT("player-b")};
    }
    static bool Detached(const FLiveCoreSession& Client)
    {
        return CredentialsCleared(Client) && Client.ExpectedViewerPlayerId.IsEmpty() &&
            Client.VerifiedGameId.IsEmpty() && Client.CreatingGameId.IsEmpty() &&
            Client.HandoffEndpoint.IsEmpty() && Client.HandoffSessionId.IsEmpty() && Client.HandoffMinimumRevision == -1 &&
            !Client.bCompletedSession && !Client.PendingFinalView && !Client.PendingFinalResult &&
            !Client.PendingCommand && !Client.ActiveRequest && !Client.bStopped;
    }
};

namespace
{
constexpr EAutomationTestFlags CreationFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

class FScopedOpenCredentials
{
public:
    FScopedOpenCredentials()
        : Administrator(FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_ADMIN_TOKEN"))),
          Player(FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_TOKEN"))),
          PlayerB(FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_B_TOKEN")))
    {
        FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_ADMIN_TOKEN"), TEXT("synthetic-unused-admin"));
        FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_TOKEN"), TEXT("synthetic-open-player"));
        FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_B_TOKEN"), TEXT("synthetic-handoff-player-b"));
    }
    ~FScopedOpenCredentials()
    {
        FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_ADMIN_TOKEN"), *Administrator);
        FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_TOKEN"), *Player);
        FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_B_TOKEN"), *PlayerB);
    }
private:
    FString Administrator;
    FString Player;
    FString PlayerB;
};

bool DisplayClearedForHandoff(const FLiveCoreState& Value)
{
    return Value.bHandoffPending && !Value.bHasSession && Value.SessionId.IsEmpty() && Value.ViewerPlayerId.IsEmpty() &&
        !Value.SaveOutcome.IsSet() && !Value.SaveRoll.IsSet() &&
        Value.Endpoint.IsEmpty() && Value.Phase.IsEmpty() && Value.RequestId.IsEmpty() && Value.RequestType.IsEmpty() &&
        Value.MissionSummary.IsEmpty() && Value.RecordedCommandError.IsEmpty() && Value.LastOutcomeCode.IsEmpty() &&
        !Value.bLastCommandHasOutcome && !Value.bLastCommandAccepted && !Value.bLastCommandCommitted && Value.AcceptedActionCount == 0 &&
        Value.SessionRevision == -1 && Value.ProjectionRevision == -1 && Value.ProjectionVersion == 0 &&
        !Value.BoardBoundsInches.bIsValid && Value.Terrain.IsEmpty() && Value.Objectives.IsEmpty() && Value.Models.IsEmpty() &&
        Value.Options.IsEmpty() && !Value.Deployment.IsSet() && !Value.bHasPublicArmyRosters && Value.PublicArmyRosters.IsEmpty() &&
        Value.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable;
}

bool LoadActivePlayerMetadata(FAutomationTestBase& Test, FString& Out, FString& SessionId, FString* Created = nullptr)
{
    FString Text;
    const FString Path = FPaths::Combine(FPaths::ProjectDir(),
        TEXT("tests/migration/fixtures/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/examples/sessions/session-metadata-created.json"));
    if (!FFileHelper::LoadFileToString(Text, *Path)) { Test.AddError(TEXT("Selected metadata control is unavailable.")); return false; }
    Warhammer::Migration::E01::FReadError Error; TSharedPtr<FJsonObject> Root;
    if (!Warhammer::Migration::E01::ParseObject(Text, Root, Error)) { Test.AddError(TEXT("Selected metadata control is invalid.")); return false; }
    // Published examples intentionally carry an illustrative build identity.
    Root->SetStringField(TEXT("engine_build_id"), TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"));
    if (Created)
    {
        const auto Writer = TJsonWriterFactory<>::Create(Created);
        FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
    }
    SessionId = Root->GetStringField(TEXT("session_id"));
    Root->SetStringField(TEXT("session_state"), TEXT("active")); Root->SetNumberField(TEXT("session_revision"), 1);
    Root->SetField(TEXT("last_activity_at"), MakeShared<FJsonValueNull>());
    const auto Visibility = Root->GetObjectField(TEXT("visibility"));
    Visibility->SetStringField(TEXT("role"), TEXT("player")); Visibility->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Visibility->SetNumberField(TEXT("delay_revisions"), 0); Visibility->SetBoolField(TEXT("may_mutate_lifecycle"), false);
    Visibility->SetBoolField(TEXT("may_submit_decision"), true); Visibility->SetBoolField(TEXT("omniscient"), false);
    const auto Writer = TJsonWriterFactory<>::Create(&Out); FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
    Test.AddInfo(TEXT("Synthetic callback control derives active player metadata from the selected committed example; no real service is contacted."));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreProfileSelectionTest,
    "Warhammer.LiveCore.Unit.Profile.LaunchSelection", CreationFlags)
bool FLiveCoreProfileSelectionTest::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    TestTrue(TEXT("Omission keeps 49.3"), ParseCoreProfile(TEXT("-game -CoreUrl=http://127.0.0.1:8765")) == ECoreProfile::Core493);
    TestTrue(TEXT("Explicit 49.3"), ParseCoreProfile(TEXT("-WarhammerCoreVersion=49.3.0")) == ECoreProfile::Core493);
    for (const TCHAR* Valid : {TEXT("-game -WarhammerCoreVersion=49.4.0 -windowed"),
        TEXT("\"c:/editor route/client.uproject\" \"-WarhammerCoreVersion=49.4.0\" -game"),
        TEXT("-NullRHI -WarhammerCoreVersion=\"49.4.0\" -unattended")})
    {
        TestTrue(TEXT("Player launch formats select 49.4"), ParseCoreProfile(Valid) == ECoreProfile::Core494);
        const FString Preview = FString(Valid).Replace(TEXT("49.4.0"), TEXT("49.5.0"));
        TestTrue(TEXT("Player launch formats select 49.5"), ParseCoreProfile(*Preview) == ECoreProfile::Core495);
    }
    FScopedOpenCredentials Credentials;
    const auto Offline = [this](const TCHAR* Launch)
    {
        int32 Requests = 0;
        const auto Client = MakeShared<FLiveCoreSession>(Launch);
        FLiveCoreSessionCreationTestAccess::BlockRequests(Client.Get(), Requests);
        Client->CreateAndStart(TEXT("http://127.0.0.1:8765"));
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), TEXT("session-test"));
        TestTrue(TEXT("Invalid selection remains offline with a visible reason"),
            Requests == 0 && !Client->GetState().Error.IsEmpty() && !Client->GetState().bUnknown &&
            FLiveCoreSessionCreationTestAccess::CredentialsCleared(Client.Get()));
    };
    Offline(TEXT("-DelayedSpectator -WarhammerCoreVersion=49.5.0"));
    for (const TCHAR* Invalid : {TEXT("-WarhammerCoreVersion"), TEXT("-WarhammerCoreVersion="),
        TEXT("-WarhammerCoreVersion 49.4.0"), TEXT("--WarhammerCoreVersion=49.4.0"), TEXT("/WarhammerCoreVersion=49.4.0"),
        TEXT("-WarhammerCoreVersion=49.4"), TEXT("-WarhammerCoreVersion=49.4.0.1"), TEXT("-WarhammerCoreVersion=49.5.1"),
        TEXT("-WarhammerCoreVersion=\"49.5.0"), TEXT("\"-WarhammerCoreVersion=49.5.0\"junk"),
        TEXT("-WarhammerCoreVersion=49.5.0 -warhammercoreversion=49.4.0"),
        TEXT("\"-WarhammerCoreVersion=49.5.0\" -WarhammerCoreVersion=\"49.5.0\""),
        TEXT("-WarhammerCoreVersion=\"49.4.0"), TEXT("\"-WarhammerCoreVersion=49.4.0"),
        TEXT("-WarhammerCoreVersion=49.4.0 -warhammercoreversion=49.3.0"),
        TEXT("\"-WarhammerCoreVersion=49.4.0\" -game -WarhammerCoreVersion=\"49.4.0\"")})
    {
        TestTrue(TEXT("Invalid or duplicated selection rejected"), ParseCoreProfile(Invalid) == ECoreProfile::Invalid);
        Offline(Invalid);
    }
    return true;
}

namespace Profile495Tests
{
using LiveCoreProtocol::ECoreProfile;
using Access = FLiveCoreSessionCreationTestAccess;
namespace Wire = Warhammer::Migration::E01;

struct FRuntime
{
    ECoreProfile Profile;
    const TCHAR* Version;
    const TCHAR* Build;
};
constexpr FRuntime Profiles[] = {
    {ECoreProfile::Core493, TEXT("49.3.0"), TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f")},
    {ECoreProfile::Core494, TEXT("49.4.0"), TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021")},
    {ECoreProfile::Core495, TEXT("49.5.0"), TEXT("e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326")}
};
constexpr TCHAR Selection[] = TEXT("-WarhammerCoreVersion=49.5.0");
constexpr TCHAR Endpoint[] = TEXT("http://127.0.0.1:8765");

// Change only one metadata field at a time. Both Two Warlords templates
// share a catalog and source package distinct from the standard game.
static FString OtherCatalog(const FString& Body)
{
    return Body.Replace(TEXT(R"("phase9a-canonical")"), TEXT(R"("core-v2:court-of-slaughter-anvanth:2026-08-rhino")"),
        ESearchCase::CaseSensitive);
}
static FString OtherSourcePackage(const FString& Body)
{
    return Body.Replace(TEXT("data-package:core-v2:phase9a-canonical:0.1.0"),
        TEXT("data-package:core-v2:court-of-slaughter-anvanth:2026-08"), ESearchCase::CaseSensitive);
}
// Keep the command, checkpoint and player binding intact. Change one policy field.
static FString WrongPlayerVisibility(FAutomationTestBase& Test, const FString& Receipt, const TCHAR* Key)
{
    TSharedPtr<FJsonObject> Row;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Receipt, Row, Error)) { Test.AddError(TEXT("Invalid receipt control.")); return {}; }
    const auto Visibility = Row->GetObjectField(TEXT("session"))->GetObjectField(TEXT("visibility"));
    if (FString(Key) == TEXT("delay_revisions")) { Visibility->SetNumberField(Key, 1); }
    else { Visibility->SetBoolField(Key, !Visibility->GetBoolField(Key)); }
    FString Changed;
    if (!FJsonSerializer::Serialize(Row.ToSharedRef(), TJsonWriterFactory<>::Create(&Changed)))
    { Test.AddError(TEXT("Could not serialize the altered receipt.")); }
    return Changed;
}
static FString Identity(FString Body, const FRuntime& Version = Profiles[2], const FRuntime& Build = Profiles[2])
{
    Body.ReplaceInline(Profiles[0].Version, Version.Version, ESearchCase::CaseSensitive);
    Body.ReplaceInline(Profiles[0].Build, Build.Build, ESearchCase::CaseSensitive);
    return Body;
}

struct FControl
{
    FString Active, Created, Id, Game;

    bool Load(FAutomationTestBase& Test)
    {
        if (!LoadActivePlayerMetadata(Test, Active, Id, &Created)) { return false; }
        TSharedPtr<FJsonObject> Source;
        Wire::FReadError Error;
        if (!Wire::ParseObject(Created, Source, Error)) { Test.AddError(TEXT("Invalid metadata control.")); return false; }
        Game = Source->GetStringField(TEXT("game_id"));
        return true;
    }

    // Emit the same metadata and checkpoint scope. Preserve the administrator's
    // separate revision namespace and the requested player's exact visible count.
    FString Receipt(const FString& Command, bool bAdmin, const TCHAR* Viewer, int32 Revision,
        bool bAccepted = true, bool bCommitted = true, const FString& GameOverride = {}) const
    {
        TSharedPtr<FJsonObject> Row;
        Wire::FReadError Error;
        if (!Wire::ParseObject(bAdmin ? Created : Active, Row, Error)) { return {}; }
        Row->SetStringField(TEXT("session_state"), TEXT("active"));
        Row->SetNumberField(TEXT("session_revision"), Revision);
        if (!GameOverride.IsEmpty()) { Row->SetStringField(TEXT("game_id"), GameOverride); }
        if (!bAdmin) { Row->GetObjectField(TEXT("visibility"))->SetStringField(TEXT("player_id"), Viewer); }
        const FString Cursor = Row->GetStringField(TEXT("event_cursor"));
        const FString Hash = Row->GetStringField(TEXT("projection_state_hash"));
        FString Metadata;
        const auto Writer = TJsonWriterFactory<>::Create(&Metadata);
        FJsonSerializer::Serialize(Row.ToSharedRef(), Writer);
        const FString Player = bAdmin ? FString(TEXT("null")) : FString::Printf(TEXT("\"%s\""), Viewer);
        return FString::Printf(TEXT(R"({
            "schema_version":"session-command-outcome-v47-contract","operation":"%s","command_id":"%s",
            "accepted":%s,"committed":%s,"outcome_code":"%s","session":%s,
            "checkpoint":{"session_revision":%d,"visibility_role":"%s","viewer_player_id":%s,
                "event_cursor":"%s","projection_state_hash":"%s"},
            "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
        })"), bAdmin ? TEXT("start_session") : TEXT("submit_finite_decision"), *Command,
            bAccepted ? TEXT("true") : TEXT("false"), bCommitted ? TEXT("true") : TEXT("false"),
            bAccepted ? TEXT("command_committed") : TEXT("proposal_invalid"), *Metadata,
            Revision, bAdmin ? TEXT("administrator") : TEXT("player"), *Player, *Cursor, *Hash, *Cursor);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreProfileBindingTest,
    "Warhammer.LiveCore.Unit.Profile.ExactRuntime", CreationFlags)
bool FLiveCoreProfileBindingTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    using namespace LiveCoreProtocol;
    namespace Wire = Warhammer::Migration::E01;
    using Profile495Tests::Identity;
    using Profile495Tests::Profiles;
    Profile495Tests::FControl Control;
    if (!Control.Load(*this)) { return false; }
    const FString& Created = Control.Created;
    const FString& Active = Control.Active;
    const FString& Game = Control.Game;
    const FString& Id = Control.Id;
    FString Error;
    const FString MatrixId = TEXT("synthetic-command");
    const FString Start = Control.Receipt(MatrixId, true, TEXT("player-a"), 1);
    const FString Choice = Control.Receipt(MatrixId, false, TEXT("player-a"), 1);
    for (const auto& Selected : Profiles)
    {
        for (const auto& Version : Profiles)
        {
            for (const auto& Build : Profiles)
            {
                const FString Label = FString::Printf(TEXT("%s with version %s and build for %s"),
                    Selected.Version, Version.Version, Build.Version);
                const bool bExpected = Selected.Profile == Version.Profile && Selected.Profile == Build.Profile;
                FMetadata Metadata;
                FOutcome Outcome;
                TestEqual(Label + TEXT(" create"), ReadCreatedSession(Identity(Created, Version, Build),
                    Metadata, Error, Selected.Profile), bExpected);
                TestEqual(Label + TEXT(" start"), ReadOutcome(Identity(Start, Version, Build), 200,
                    MatrixId, Id, 0, true, TEXT("start_session"), Outcome, Error, TEXT("player-a"), false,
                    Selected.Profile), bExpected);
                for (const TCHAR* Viewer : {TEXT("player-a"), TEXT("player-b")})
                {
                    const FString Player = Identity(Active, Version, Build).Replace(TEXT("player-a"), Viewer);
                    const FString Receipt = Identity(Choice, Version, Build).Replace(TEXT("player-a"), Viewer);
                    TestEqual(Label + TEXT(" reopen ") + Viewer, ReadExistingSession(Player, Id,
                        Metadata, Error, Viewer, Selected.Profile), bExpected);
                    TestEqual(Label + TEXT(" submit ") + Viewer, ReadOutcome(Receipt, 200, MatrixId, Id, 1,
                        false, TEXT("submit_finite_decision"), Outcome, Error, Viewer, false, Selected.Profile), bExpected);
                }
            }
        }
    }

    Wire::FReadError ReadError;
    const auto WithIdentity = [](const FString& Body, bool bNewVersion, bool bNewBuild)
    { return Identity(Body, Profiles[bNewVersion ? 1 : 0], Profiles[bNewBuild ? 1 : 0]); };
    const TCHAR* Selection = TEXT("-WarhammerCoreVersion=49.4.0");
    TArray<FOpenRequestAttempt> Attempts;
    const auto Mismatch = MakeShared<FLiveCoreSession>(Selection);
    Access::RecordAndBlockRequests(Mismatch.Get(), Attempts);
    Access::ExpectCreation(Mismatch.Get(), Game);
    Access::CreationReply(Mismatch.Get(), 201, Created);
    Mismatch->ReconcileUnknown();
    TestTrue(TEXT("Mismatched creation stays UNKNOWN without a retry or start"),
        Mismatch->GetState().bUnknown && !Mismatch->GetState().bCanReconcile &&
        !Mismatch->GetState().bHasSession && Attempts.IsEmpty());

    FScopedOpenCredentials Credentials;
    for (bool bAdmin : {true, false})
    {
        Attempts.Reset();
        const auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        if (bAdmin)
        {
            Access::ExpectCreation(Client.Get(), Game);
            Access::CreationReply(Client.Get(), 201, WithIdentity(Created, true, true));
        }
        else
        {
            Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id);
            Access::ExistingReply(Client.Get(), 200, Active, Id);
            TestTrue(TEXT("A foreign build cannot trigger the projection"), Attempts.Num() == 1 &&
                !State.bHasSession && !State.Error.IsEmpty() && !State.bUnknown);
            Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id);
            Access::ExistingReply(Client.Get(), 200, WithIdentity(Active, true, true), Id);
            if (!TestTrue(TEXT("The selected build permits a scoped read"), State.bHasSession && Attempts.Num() == 3 &&
                !Attempts.Last().bAdministrator && Attempts.Last().Path.EndsWith(TEXT("/projection")))) { return false; }
            Attempts.Reset();
            State.RequestId = TEXT("synthetic-request");
            State.Options.AddDefaulted_GetRef().Id = TEXT("synthetic-choice");
            Client->SubmitOption(TEXT("synthetic-choice"));
        }
        Wire::FCommandEnvelope Command;
        const FString Body = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("Exactly one command with the original role"), Attempts.Num() == 1 &&
            Attempts[0].bMutation && Attempts[0].bAdministrator == bAdmin &&
            Wire::ReadCommandEnvelope(Body, Command, ReadError, Wire::EWireProfile::Contract49))) { return false; }
        const FString Reply = Control.Receipt(Command.CommandId, bAdmin, TEXT("player-a"), 1);
        const auto DefaultAccepts = [&](const FString& Receipt)
        {
            LiveCoreProtocol::FOutcome Outcome;
            return ReadOutcome(Receipt, 200, Command.CommandId, Id, Command.ExpectedSessionRevision, bAdmin,
                bAdmin ? TEXT("start_session") : TEXT("submit_finite_decision"), Outcome, Error);
        };
        TestTrue(TEXT("The default profile still accepts its own receipt"), DefaultAccepts(Reply));
        TestFalse(TEXT("The default profile refuses a matched 49.4 receipt"), DefaultAccepts(WithIdentity(Reply, true, true)));
        for (const FString& Foreign : {Reply, WithIdentity(Reply, true, false), WithIdentity(Reply, false, true)})
        {
            Attempts.Reset();
            Access::CommandReply(Client.Get(), 200, Foreign);
            Client->Refresh();
            TestTrue(TEXT("A foreign or mixed receipt leaves the exact command UNKNOWN"),
                State.bUnknown && State.bCanReconcile && State.AcceptedActionCount == 0 && Attempts.IsEmpty() &&
                Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive));
            Client->ReconcileUnknown();
            TestTrue(TEXT("Only explicit reconciliation resends the same command and role"),
                Attempts.Num() == 1 && Attempts[0].bMutation && Attempts[0].bAdministrator == bAdmin &&
                Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive));
        }
        Attempts.Reset();
        Access::CommandReply(Client.Get(), 200, WithIdentity(Reply, true, true));
        TestTrue(TEXT("Only the selected receipt clears UNKNOWN and requests the player projection"),
            !State.bUnknown && !State.bCanReconcile && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == (bAdmin ? 0 : 1) && Access::PendingBody(Client.Get()).IsEmpty() &&
            Attempts.Num() == 1 && !Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            Attempts[0].Path.EndsWith(TEXT("/projection")));
    }
    return true;
}

namespace Profile495Tests
{
// Synthetic projection subset. Check the supplied order for each offer. No
// private sessions or example seeds are used. These are parser controls only.
constexpr TCHAR FixedId[] = TEXT("fixed:bring_it_down:cleanse");
constexpr TCHAR DeclareId[] = TEXT("declare_strategic_reserves:army-alpha:strategic-reserve-unit");
constexpr TCHAR ReserveId[] = TEXT("complete_reserve_declarations");
constexpr TCHAR ARequest[] = TEXT("view-request-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
constexpr TCHAR BRequest[] = TEXT("view-request-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");
constexpr TCHAR FormationsRequest[] = TEXT("view-request-cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc");
constexpr TCHAR NextRequest[] = TEXT("view-request-dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd");
constexpr TCHAR DeployRequest[] = TEXT("view-request-eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee");
constexpr TCHAR DeepId[] = TEXT("declare_deep_strike:army-alpha:deep-strike-unit");
constexpr TCHAR DeployId[] = TEXT("deploy:army-beta:scout-redeploy-unit");
constexpr TCHAR Tactical[] = TEXT(R"({"player_id":"player-a","selected":true,"hidden":false,"mode":"tactical","fixed_mission_ids":[]})");
constexpr TCHAR Redacted[] = TEXT(R"({"player_id":"player-a","selected":true,"hidden":true})");
constexpr TCHAR Fixed[] = TEXT(R"({"player_id":"player-b","selected":true,"hidden":false,"mode":"fixed","fixed_mission_ids":["bring_it_down","cleanse"]})");

constexpr TCHAR PlaceRequest[] = TEXT("view-request-ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
constexpr TCHAR NextUnit[] = TEXT("view-request-0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
constexpr TCHAR Rules[] = TEXT("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
constexpr TCHAR Hash[] = TEXT("1111111111111111111111111111111111111111111111111111111111111111");

constexpr TCHAR AScoutId[] = TEXT("deploy:army-alpha:scout-redeploy-unit");
constexpr TCHAR ADeepId[] = TEXT("deploy:army-alpha:deep-strike-unit");
constexpr TCHAR APlace[] = TEXT("view-request-2222222222222222222222222222222222222222222222222222222222222222");
constexpr TCHAR LastUnit[] = TEXT("view-request-3333333333333333333333333333333333333333333333333333333333333333");
constexpr TCHAR LastPlace[] = TEXT("view-request-4444444444444444444444444444444444444444444444444444444444444444");
constexpr TCHAR RedeployRequest[] = TEXT("view-request-5555555555555555555555555555555555555555555555555555555555555555");
constexpr TCHAR RedeployBRequest[] = TEXT("view-request-6666666666666666666666666666666666666666666666666666666666666666");
constexpr TCHAR PrebattleRequest[] = TEXT("view-request-7777777777777777777777777777777777777777777777777777777777777777");
constexpr TCHAR PrebattleBRequest[] = TEXT("view-request-8888888888888888888888888888888888888888888888888888888888888888");
constexpr TCHAR BattleRequest[] = TEXT("view-request-9999999999999999999999999999999999999999999999999999999999999999");
constexpr TCHAR ActionRequest[] = TEXT("view-request-1212121212121212121212121212121212121212121212121212121212121212");
constexpr TCHAR SecondRequest[] = TEXT("view-request-3434343434343434343434343434343434343434343434343434343434343434");
constexpr TCHAR MoveScouts[] = TEXT("army-alpha:scout-redeploy-unit");
constexpr TCHAR MoveDeep[] = TEXT("army-alpha:deep-strike-unit");
constexpr TCHAR MoveVehicle[] = TEXT("army-alpha:strategic-reserve-unit");
constexpr TCHAR HoldScouts[] = TEXT("remain_stationary");
constexpr TCHAR PrebattleId[] = TEXT("complete_prebattle_actions");
constexpr TCHAR PassId[] = TEXT("complete_redeploys");
enum class ESetupView { Initial, AfterStrategic, Deployment, NoReserve, Placement, Placed,
    PlaceAScouts, PlaceADeep, AfterAScouts, AfterADeep, BothReserved, LastScouts, LastDeep,
    Redeploy, RedeployB, Prebattle, PrebattleB, Battle, ScoutAction, RemainingUnits };

static bool FullyDeployed(ESetupView Step)
{
    return Step == ESetupView::Redeploy || Step == ESetupView::RedeployB || Step == ESetupView::Prebattle ||
        Step == ESetupView::PrebattleB || Step == ESetupView::Battle ||
        Step == ESetupView::ScoutAction || Step == ESetupView::RemainingUnits;
}

static bool LastPlacement(ESetupView Step)
{
    return Step == ESetupView::LastScouts || Step == ESetupView::LastDeep;
}

static bool AfterB(ESetupView Step)
{
    return Step == ESetupView::Placed || Step == ESetupView::PlaceAScouts || Step == ESetupView::PlaceADeep ||
        Step == ESetupView::AfterAScouts || Step == ESetupView::AfterADeep || LastPlacement(Step) ||
        FullyDeployed(Step);
}

static FString SetupModels(const TCHAR* Viewer, ESetupView Step)
{
    TArray<FString> Rows;
    const auto Add = [&](const TCHAR* Unit, const TCHAR* Owner, int32 Count, bool bVehicle)
    {
        const bool bHidden = (Step == ESetupView::Initial || Step == ESetupView::AfterStrategic) &&
            !FString(Owner).Equals(Viewer, ESearchCase::CaseSensitive);
        const bool bDeepReserve = Step == ESetupView::BothReserved && FString(Unit) == TEXT("army-alpha:deep-strike-unit");
        const bool bReserved = bDeepReserve ||
            (!bHidden && bVehicle && Step != ESetupView::Initial && Step != ESetupView::NoReserve);
        const bool bBeta = FString(Owner) == TEXT("player-b");
        const bool bDeep = FString(Unit) == TEXT("army-alpha:deep-strike-unit");
        const bool bPlaced = (AfterB(Step) && bBeta) ||
            ((Step == ESetupView::AfterAScouts || Step == ESetupView::LastDeep) && FString(Unit) == TEXT("army-alpha:scout-redeploy-unit")) ||
            ((Step == ESetupView::AfterADeep || Step == ESetupView::LastScouts) && bDeep) ||
            (FullyDeployed(Step) && !bVehicle);
        const FString RulesId = bHidden ? FString(TEXT("null")) : FString::Printf(TEXT(R"("%s")"), Unit);
        for (int32 Index = 1; Index <= Count; ++Index)
        {
            const FString Model = FString::Printf(TEXT("%s:%d"), Unit, Index);
            const FString Pose = bPlaced ? FString::Printf(TEXT(R"({"position":{
                "x_inches":%d,"y_inches":%d,"z_inches":0},"facing_degrees":%d})"),
                bBeta ? 3 : bDeep ? 4 : 2, (bBeta ? 0 : 48) + Index * 2, bBeta ? 180 : 0) : FString(TEXT("null"));
            Rows.Add(FString::Printf(TEXT(R"("%s":{"entity_kind":"model","model_instance_id":"%s",
                "owner_player_id":"%s","unit_instance_id":"%s","rules_unit_instance_id":%s,"pose":%s,
                "geometry":{"support_shape":{"kind":"circle","center":{"x_inches":0,"y_inches":0},
                    "radius_inches":0.63,"length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[]}},
                "state":"%s","state_context":{"reserve_kind":%s,"transport_unit_instance_id":null}})"),
                *Model, *Model, Owner, Unit, *RulesId, *Pose, bPlaced ? TEXT("placed") : bReserved ? TEXT("reserves") : TEXT("undeployed"),
                bDeepReserve ? TEXT(R"("deep_strike")") : bReserved ? TEXT(R"("strategic_reserves")") : TEXT("null")));
        }
    };
    Add(TEXT("army-alpha:scout-redeploy-unit"), TEXT("player-a"), 5, false);
    Add(TEXT("army-alpha:deep-strike-unit"), TEXT("player-a"), 3, false);
    Add(TEXT("army-alpha:strategic-reserve-unit"), TEXT("player-a"), 1, true);
    Add(TEXT("army-beta:scout-redeploy-unit"), TEXT("player-b"), 5, false);
    return FString::Join(Rows, TEXT(","));
}

static void Declaration(const FControl& Control, const TCHAR* Request, bool bAfter, FString& Ids,
    FString& Options, FString& Payload)
{
    const FString Common = FString::Printf(TEXT(R"("game_id":"%s","player_id":"player-a","setup_step":"declare_battle_formations",
        "ruleset_descriptor_hash":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "strategic_reserves_points_limit":500,"current_strategic_reserves_points":%d)"), *Control.Game, bAfter ? 75 : 0);
    Payload = FString::Printf(TEXT(R"({"secret":true,"reserve_declaration_request":{
        "decision_type":"select_reserve_declaration","request_id":"%s","actor_id":"player-a",
        "available_declaration_count":%d,%s}})"), Request, bAfter ? 1 : 2, *Common);
    Ids = TEXT(R"("complete_reserve_declarations","declare_deep_strike:army-alpha:deep-strike-unit")");
    Options = TEXT(R"(
        {"option_id":"complete_reserve_declarations","label":"Complete Reserve Declarations",
         "payload":{@common,"submission_kind":"select_reserve_declaration","action_kind":"complete_reserve_declarations",
            "reserve_kind":null,"reserve_origin":null,"source_rule_id":null,"unit_instance_id":null,
            "unit_points":0,"embarked_unit_points":0,"points_contribution":0,"points_after_declaration":@current,
            "source_ids":[],"embarked_unit_instance_ids":[]}},
        {"option_id":"declare_deep_strike:army-alpha:deep-strike-unit","label":"Declare Deep Strike army-alpha:deep-strike-unit",
         "payload":{@common,"submission_kind":"select_reserve_declaration","action_kind":"declare_reserve",
            "reserve_kind":"deep_strike","reserve_origin":"declare_battle_formations","source_rule_id":"deep_strike",
            "unit_instance_id":"army-alpha:deep-strike-unit","unit_points":0,"embarked_unit_points":0,
            "points_contribution":0,"points_after_declaration":@current,"source_ids":["source"],"embarked_unit_instance_ids":[]}})");
    if (!bAfter)
    {
        Ids += TEXT(R"(,"declare_strategic_reserves:army-alpha:strategic-reserve-unit")");
        Options += TEXT(R"(,
            {"option_id":"declare_strategic_reserves:army-alpha:strategic-reserve-unit",
             "label":"Declare Strategic Reserves army-alpha:strategic-reserve-unit",
             "payload":{@common,"submission_kind":"select_reserve_declaration","action_kind":"declare_reserve",
                "reserve_kind":"strategic_reserves","reserve_origin":"declare_battle_formations","source_rule_id":"strategic_reserves",
                "unit_instance_id":"army-alpha:strategic-reserve-unit","unit_points":75,"embarked_unit_points":0,
                "points_contribution":75,"points_after_declaration":75,"source_ids":["source"],"embarked_unit_instance_ids":[]}})");
    }
    Options.ReplaceInline(TEXT("@common"), *Common);
    Options.ReplaceInline(TEXT("@current"), bAfter ? TEXT("75") : TEXT("0"));
}

// Synthetic public setup with the standard roster. The mission and board
// spell the same rectangular zones in the two contract coordinate forms.
static FString DeploymentProjection(const FControl& Control, bool bViewerB, int32 Revision, ESetupView Step,
    bool bFixedA = false, bool bTacticalB = false)
{
    const bool bPlacement = Step == ESetupView::Placement || Step == ESetupView::PlaceAScouts ||
        Step == ESetupView::PlaceADeep || LastPlacement(Step);
    const bool bPlaced = AfterB(Step);
    const bool bRemaining = Step == ESetupView::AfterAScouts || Step == ESetupView::AfterADeep;
    const bool bAction = Step == ESetupView::ScoutAction;
    const bool bSecond = Step == ESetupView::RemainingUnits;
    const bool bBattle = Step == ESetupView::Battle || bAction || bSecond;
    const bool bDraw = bBattle && !bFixedA;
    const bool bPassB = Step == ESetupView::RedeployB || Step == ESetupView::PrebattleB;
    const bool bPrebattle = Step == ESetupView::Prebattle || Step == ESetupView::PrebattleB;
    const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
    const TCHAR* Actor = bPlaced && !bPassB ? TEXT("player-a") : TEXT("player-b");
    const TCHAR* Request = bAction ? ActionRequest : bSecond ? SecondRequest :
        bBattle ? BattleRequest : bPrebattle ? (bPassB ? PrebattleBRequest : PrebattleRequest) :
        bPassB ? RedeployBRequest :
        Step == ESetupView::Redeploy ? RedeployRequest : LastPlacement(Step) ? LastPlace : bRemaining ? LastUnit :
        bPlaced ? (bPlacement ? APlace : NextUnit) : bPlacement ? PlaceRequest : DeployRequest;
    FString Body = TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","visibility_role":"player",
        "session_id":"@session","game_id":"@game","session_revision":@revision,"projection_state_hash":"@hash",
        "projection":{"projection_schema":"game-view-v14-viewer-identities","game_id":"@game",
            "viewer_role":"player","viewer_player_id":"@viewer","player_ids":["player-a","player-b"],
            "rules_catalog":{"catalog_id":"phase9a-canonical","source_package_id":"data-package:core-v2:phase9a-canonical:0.1.0"},
            "projection_state_hash":"@hash","stage":"setup","current_setup_step":"@step",
            "battle_round":0,"current_battle_phase":null,"active_player_id":null,
            "public_secondary_mission_choices":[@missions],"nested_interaction_requests":[],
            "public_army_rosters":[
                {"army_id":"army-alpha","player_id":"player-a","unit_selections":[
                    {"unit_selection_id":"scout-redeploy-unit"},{"unit_selection_id":"deep-strike-unit"},
                    {"unit_selection_id":"strategic-reserve-unit"}],@roster},
                {"army_id":"army-beta","player_id":"player-b","unit_selections":[{"unit_selection_id":"scout-redeploy-unit"}],@roster}],
            "mission_setup":@mission,
            "battlefield_state":{"battlefield_id":"field","battlefield_width_inches":44,"battlefield_depth_inches":60},
            "battlefield_view":{"coordinate_space":"battlefield_inches_right_handed_z_up",
                "schema_version":"battlefield-view-v5-rules-unit-membership","coordinate_spec_version":"battlefield-coordinate-v1",
                "battlefield_id":"field","bounds":{"min_x_inches":0,"max_x_inches":44,"min_y_inches":0,"max_y_inches":60,"min_z_inches":0},
                "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{@models},
                    "deployment_zones_by_id":{
                        "upper":{"entity_kind":"deployment_zone","deployment_zone_id":"upper","owner_player_id":"player-a",
                            "shape":{"polygons":[[{"x_inches":0,"y_inches":42},{"x_inches":44,"y_inches":42},
                                {"x_inches":44,"y_inches":60},{"x_inches":0,"y_inches":60}]],"circle_cutouts":[],"polygon_cutouts":[]}},
                        "lower":{"entity_kind":"deployment_zone","deployment_zone_id":"lower","owner_player_id":"player-b",
                            "shape":{"polygons":[[{"x_inches":0,"y_inches":0},{"x_inches":44,"y_inches":0},
                                {"x_inches":44,"y_inches":18},{"x_inches":0,"y_inches":18}]],"circle_cutouts":[],"polygon_cutouts":[]}}}},
                "interaction":{"request_id":"@request","legal_candidate_refs":[@refs],"selected_or_acting_entity_ids":[@selected],
                    "measurement_overlays":[],"path_overlays":[]}},
            "pending_proposal":@proposal,
            "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities","request_id":"@request",
                "actor_id":"@actor",@decision}}})");
    if (bPlacement)
    {
        Body.ReplaceInline(TEXT("@decision"), TEXT(R"("decision_type":"submit_deployment_placement","is_parameterized":true,
            "payload":{"proposal_request":@proposal},"options":[{"option_id":"submit_parameterized_payload",
            "label":"Submit Parameterized Payload","payload":{"submission_kind":"parameterized"}}],
            "interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"parameterized",
                "interaction_kind":"multi_model_placement","proposal_kind":"deployment_placement","required_inputs":["model_poses"],
                "selected_entity_ids":[@selected],"display_hints":{"confirm_label":"Submit Placement","decline_label":null},
                "submission_variants":[{"variant_id":"deployment_placement","interaction_kind":"multi_model_placement",
                    "required_inputs":["model_poses"],"proposal_schema_ref":"@schema","display_label":"Submit Placement"}],
                "constraints":{"candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                    "placement_kinds":["deployment"],"submission_schema_ref":"parameterized-submission.schema.json",
                    "proposal_schema_ref":"@schema","minimum_selections":@count,"maximum_selections":@count,"exact_model_count":@count,
                    "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                    "must_preserve_coherency":true}})"));
        Body.ReplaceInline(TEXT("@schema"), TEXT("proposal-payload.schema.json#/$defs/deployment_placement"));
        Body.ReplaceInline(TEXT("@refs"), TEXT(""));
        Body.ReplaceInline(TEXT("@selected"), TEXT(R"("@unit")"));
        Body.ReplaceInline(TEXT("@proposal"), TEXT(R"({"request_id":"@request","decision_type":"submit_deployment_placement",
            "actor_id":"@actor","proposal_kind":"deployment_placement","placement_kind":"deployment",@common,
            "unit_instance_id":"@unit","component_unit_instance_ids":["@unit"],
            "model_instance_ids":[@members],"source_decision_request_id":"@source",
            "source_decision_result_id":"view-result-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
            "context":{"is_attached_rules_unit":false,"source_rule_id":"core_rules_deploy_armies"},
            "source_id":"source","mission_setup":@mission,"legal_deployment_zones":[@issued]})"));
        Body.ReplaceInline(TEXT("@source"), LastPlacement(Step) ? LastUnit : bPlaced ? NextUnit : DeployRequest);
        Body.ReplaceInline(TEXT("@issued"), bPlaced ? TEXT("@upper") : TEXT("@lower"));
        const bool bDeep = Step == ESetupView::PlaceADeep || Step == ESetupView::LastDeep;
        const int32 Count = bDeep ? 3 : 5;
        const TCHAR* Unit = bDeep ? TEXT("army-alpha:deep-strike-unit") :
            bPlaced ? TEXT("army-alpha:scout-redeploy-unit") : TEXT("army-beta:scout-redeploy-unit");
        TArray<FString> Members;
        for (int32 Index = 1; Index <= Count; ++Index)
        { Members.Add(FString::Printf(TEXT(R"("%s:%d")"), Unit, Index)); }
        Body.ReplaceInline(TEXT("@unit"), Unit);
        Body.ReplaceInline(TEXT("@count"), *FString::FromInt(Count));
        Body.ReplaceInline(TEXT("@members"), *FString::Join(Members, TEXT(",")));
    }
    else
    {
        TArray<FString> Ids, Options, Refs;
        const auto AddUnit = [&](const TCHAR* Unit, int32 Count)
        {
            TArray<FString> Members;
            for (int32 Index = 1; Index <= Count; ++Index)
            { Members.Add(FString::Printf(TEXT(R"("%s:%d")"), Unit, Index)); }
            Ids.Add(FString::Printf(TEXT(R"("deploy:%s")"), Unit));
            Refs.Add(FString::Printf(TEXT(R"({"reference_kind":"decision_option","reference_id":"deploy:%s"})"), Unit));
            Options.Add(FString::Printf(TEXT(R"({"option_id":"deploy:%s","label":"Deploy %s",
                "payload":{@common,"submission_kind":"select_deployment_unit","unit_instance_id":"%s",
                    "is_attached_rules_unit":false,"component_unit_instance_ids":["%s"],"model_instance_ids":[%s]}})"),
                Unit, Unit, Unit, Unit, *FString::Join(Members, TEXT(","))));
        };
        if (bDraw)
        {
            Ids.Add(TEXT(R"("draw")"));
            Options.Add(TEXT(R"({"option_id":"draw","label":"Draw tactical secondary missions",
                "payload":{"battle_round":1,"draw_count":2}})"));
        }
        else if (bAction)
        {
            Ids.Add(TEXT(R"("advance")"));
            Ids.Add(TEXT(R"("normal_move")"));
            Ids.Add(TEXT(R"("remain_stationary")"));
            Options.Add(TEXT(R"({"option_id":"advance","label":"Advance","payload":{"movement_phase_action":"advance",
                "unit_instance_id":"army-alpha:scout-redeploy-unit","movement_mode":"advance"}})"));
            Options.Add(TEXT(R"({"option_id":"normal_move","label":"Normal Move","payload":{"movement_phase_action":"normal_move",
                "unit_instance_id":"army-alpha:scout-redeploy-unit","movement_mode":"normal"}})"));
            Options.Add(TEXT(R"({"option_id":"remain_stationary","label":"Remain Stationary","payload":{
                "movement_phase_action":"remain_stationary","unit_instance_id":"army-alpha:scout-redeploy-unit",
                "movement_inches":0,"model_movements":[],"witness":null}})"));
        }
        else if (bBattle)
        {
            const auto Movement = [&](const TCHAR* Unit, const TCHAR* Label, int32 Count)
            {
                TArray<FString> Members;
                for (int32 Index = 1; Index <= Count; ++Index)
                { Members.Add(FString::Printf(TEXT(R"("%s:%d")"), Unit, Index)); }
                Ids.Add(FString::Printf(TEXT(R"("%s")"), Unit));
                Refs.Add(FString::Printf(TEXT(R"({"reference_kind":"decision_option","reference_id":"%s"})"), Unit));
                Options.Add(FString::Printf(TEXT(R"({"option_id":"%s","label":"%s","payload":{
                    "unit_instance_id":"%s","component_unit_instance_ids":["%s"],"model_instance_ids":[%s],
                    "unit_location":"%s"}})"), Unit, Label, Unit, Unit, *FString::Join(Members, TEXT(",")),
                    Count == 1 ? TEXT("strategic_reserves") : TEXT("battlefield")));
            };
            Movement(TEXT("army-alpha:deep-strike-unit"), TEXT("CORE Deep Strike Unit"), 3);
            if (!bSecond) { Movement(MoveScouts, TEXT("CORE Intercessor-like Infantry"), 5); }
            Movement(TEXT("army-alpha:strategic-reserve-unit"), TEXT("CORE Vehicle Monster"), 1);
        }
        else if (FullyDeployed(Step))
        {
            const TCHAR* Unit = bPassB ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit");
            TArray<FString> Members, Abilities;
            for (int32 Index = 1; Index <= 5; ++Index)
            {
                Members.Add(FString::Printf(TEXT(R"("%s:%d")"), Unit, Index));
                Abilities.Add(FString::Printf(TEXT(R"({"model_instance_id":%s,"distance_inches":6,
                    "source_id":"datasheet:core-intercessor-like-infantry:ability:setup-smoke-scouts-6"})"), *Members.Last()));
            }
            Ids.Add(bPrebattle ? TEXT(R"("complete_prebattle_actions")") : TEXT(R"("complete_redeploys")"));
            Ids.Add(FString::Printf(TEXT(R"("%s:%s")"), bPrebattle ? TEXT("scout_move") : TEXT("redeploy"), Unit));
            if (!bPrebattle)
            {
                for (const auto& Id : Ids)
                { Refs.Add(FString::Printf(TEXT(R"({"reference_kind":"decision_option","reference_id":%s})"), *Id)); }
            }
            Options.Add(FString::Printf(TEXT(R"({"option_id":%s,"label":"%s","payload":{@base,
                "submission_kind":"@type","action_kind":%s}})"),
                *Ids[0], bPrebattle ? TEXT("Complete Pre-battle Actions") : TEXT("Complete Redeploys"), *Ids[0]));
            Options.Add(FString::Printf(TEXT(R"({"option_id":%s,"label":"%s %s%s",
                "payload":{@base,"submission_kind":"@type","unit_instance_id":"%s",
                    "component_unit_instance_ids":["%s"],"is_attached_rules_unit":false,
                    "model_instance_ids":[%s],"deployment_zone_ids":["%s"],@layout,"action_kind":"%s",
                    "proposal_kind":"%s","source_rule_id":"%s",
                    "scout_distance_inches":6,"scout_ability_instances":[%s]}})"),
                *Ids[1], bPrebattle ? TEXT("Scout Move") : TEXT("Redeploy"), Unit,
                bPrebattle ? TEXT(" (6 inches)") : TEXT(""), Unit, Unit, *FString::Join(Members, TEXT(",")),
                bPassB ? TEXT("lower") : TEXT("upper"), bPrebattle ? TEXT("scout_move") : TEXT("redeploy"),
                bPrebattle ? TEXT("scout_move") : TEXT("redeploy_placement"),
                bPrebattle ? TEXT("core_rules:scouts") : TEXT("core_rules:redeploy"), *FString::Join(Abilities, TEXT(","))));
        }
        else if (bPlaced)
        {
            if (Step != ESetupView::AfterADeep) { AddUnit(TEXT("army-alpha:deep-strike-unit"), 3); }
            if (Step != ESetupView::AfterAScouts) { AddUnit(TEXT("army-alpha:scout-redeploy-unit"), 5); }
        }
        else { AddUnit(TEXT("army-beta:scout-redeploy-unit"), 5); }
        Body.ReplaceInline(TEXT("@decision"), TEXT(R"("decision_type":"@type","is_parameterized":false,
            "payload":{@context},
            "options":[@options],"interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"finite",
                "interaction_kind":"entity_selection","proposal_kind":null,"selected_entity_ids":[],
                "required_inputs":["selected_entities"],"display_hints":{"confirm_label":"Confirm Selection","decline_label":null},
                "submission_variants":[{"variant_id":"finite_option","interaction_kind":"entity_selection",
                    "required_inputs":["selected_entities"],"proposal_schema_ref":null,"display_label":"Confirm Selection"}],
                "constraints":{"candidate_option_ids":[@candidates],"entity_kinds":["unit"],"placement_kinds":[],
                    "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null,
                    "minimum_selections":1,"maximum_selections":1,"exact_model_count":null,"maximum_distance_in":null,
                    "minimum_enemy_distance_in":null,"may_enter_engagement_range":null,"must_preserve_coherency":null}})"));
        if (bPrebattle || bDraw || bAction)
        {
            Body.ReplaceInline(TEXT("entity_selection"), bDraw ? TEXT("confirmation") : TEXT("finite_option_list"));
            Body.ReplaceInline(TEXT("selected_entities"), TEXT("selected_option"));
            Body.ReplaceInline(TEXT("Confirm Selection"), bDraw ? TEXT("Confirm") : TEXT("Confirm Option"));
            Body.ReplaceInline(TEXT(R"("entity_kinds":["unit"])"), TEXT(R"("entity_kinds":[])"));
        }
        if (bBattle)
        {
            Body.ReplaceInline(TEXT(R"("stage":"setup","current_setup_step":"@step")"),
                TEXT(R"("stage":"battle","current_setup_step":null)"));
            Body.ReplaceInline(TEXT(R"("battle_round":0,"current_battle_phase":null,"active_player_id":null)"),
                TEXT(R"("battle_round":1,"current_battle_phase":"@phase","active_player_id":"player-a")"));
            Body.ReplaceInline(TEXT("@type"), bAction ? TEXT("select_movement_action") :
                bDraw ? TEXT("draw_tactical_secondary_missions") : TEXT("select_movement_unit"));
            Body.ReplaceInline(TEXT("@context"), TEXT(R"("game_id":"@game","battle_round":1,"phase":"@phase",@extra)"));
            Body.ReplaceInline(TEXT("@phase"), bDraw ? TEXT("command") : TEXT("movement"));
            Body.ReplaceInline(TEXT("@extra"), bDraw ? TEXT(R"("draw_count":2)") :
                TEXT(R"("active_player_id":"player-a","source_rule_id":"gw-11e-core-rules:movement-phase:move-units-step")"));
            if (bDraw && !bTacticalB)
            {
                Body.ReplaceInline(TEXT(R"("stage":"battle")"), TEXT(R"("stage":"battle",
                    "public_stratagem_use_records":[],"public_secondary_mission_card_states":[
                        {"player_id":"player-b","mode":"fixed","secondary_mission_id":"bring-it-down",
                         "battle_round":1,"status":"active","hidden":false,"source_result_id":null,
                         "scored_transaction_id":null,"discarded_result_id":null,"selection_payload":null},
                        {"player_id":"player-b","mode":"fixed","secondary_mission_id":"cleanse",
                         "battle_round":1,"status":"active","hidden":false,"source_result_id":null,
                         "scored_transaction_id":null,"discarded_result_id":null,"selection_payload":null}])"));
            }
            if (bAction)
            {
                Body.ReplaceInline(TEXT(R"("selected_entity_ids":[])"), TEXT(R"("selected_entity_ids":[@selected])"));
                Body.ReplaceInline(TEXT("@selected"), TEXT(R"("army-alpha:scout-redeploy-unit")"));
                Body.ReplaceInline(TEXT(R"("phase":"movement")"),
                    TEXT(R"("phase":"movement","unit_instance_id":"army-alpha:scout-redeploy-unit")"));
            }
            Body.ReplaceInline(TEXT(R"("stage":"battle")"), TEXT(R"("stage":"battle",
                "unit_display_by_id":{"army-alpha:strategic-reserve-unit":{
                    "unit_instance_id":"army-alpha:strategic-reserve-unit","owner_player_id":"player-a",
                    "model_instance_ids":["army-alpha:strategic-reserve-unit:1"],
                    "visible_status":"visible","redaction":{"hidden":false,"reason":null}}},
                "model_display_by_id":{"army-alpha:strategic-reserve-unit:1":{
                    "model_instance_id":"army-alpha:strategic-reserve-unit:1","unit_instance_id":"army-alpha:strategic-reserve-unit",
                    "visible_status":"visible","redaction":{"hidden":false,"reason":null}}},
                "public_command_point_ledgers":[{"player_id":"player-a","command_points":1,"transactions":[]},
                    {"player_id":"player-b","command_points":1,"transactions":[]}],
                "public_victory_point_ledgers":[{"player_id":"player-a","victory_points":0,"transactions":[]},
                    {"player_id":"player-b","victory_points":0,"transactions":[]}])"));
        }
        Body.ReplaceInline(TEXT("@context"), FullyDeployed(Step) ? TEXT("@base") :
            TEXT(R"(@common,"deployment_order_policy":"defender_first_alternating","deployment_zones":[@issued])"));
        Body.ReplaceInline(TEXT("@issued"), bPlaced ? TEXT("@upper") : TEXT("@lower"));
        Body.ReplaceInline(TEXT("@options"), *FString::Join(Options, TEXT(",")));
        Body.ReplaceInline(TEXT("@type"), bPrebattle ? TEXT("select_prebattle_action") :
            FullyDeployed(Step) ? TEXT("select_redeploy_unit") : TEXT("select_deployment_unit"));
        Body.ReplaceInline(TEXT("@candidates"), *FString::Join(Ids, TEXT(",")));
        Body.ReplaceInline(TEXT("@refs"), *FString::Join(Refs, TEXT(",")));
        Body.ReplaceInline(TEXT("@selected"), TEXT(""));
        Body.ReplaceInline(TEXT("@proposal"), TEXT("null"));
    }
    Body.ReplaceInline(TEXT("@common"), TEXT(R"(@base,"deployment_zone_ids":["@zone"],@layout)"));
    Body.ReplaceInline(TEXT("@base"), TEXT(R"("game_id":"@game","player_id":"@actor","setup_step":"@step",
        "ruleset_descriptor_hash":"@rules")"));
    Body.ReplaceInline(TEXT("@step"), bPrebattle ? TEXT("resolve_prebattle_actions") :
        FullyDeployed(Step) ? TEXT("redeploy_units") : TEXT("deploy_armies"));
    Body.ReplaceInline(TEXT("@zone"), bPlaced ? TEXT("upper") : TEXT("lower"));
    Body.ReplaceInline(TEXT("@models"), *SetupModels(Viewer, Step));
    Body.ReplaceInline(TEXT("@missions"), *(FString(Tactical) + TEXT(",") + Fixed));
    if (bFixedA) { Body.ReplaceInline(Tactical, *FString(Fixed).Replace(TEXT("player-b"), TEXT("player-a"))); }
    if (bTacticalB) { Body.ReplaceInline(Fixed, *FString(Tactical).Replace(TEXT("player-a"), TEXT("player-b"))); }
    Body.ReplaceInline(TEXT("@mission"), TEXT(R"({@layout,"source_id":"source","battlefield_width_inches":44,
        "battlefield_depth_inches":60,"deployment_zones":[@upper,@lower]})"));
    Body.ReplaceInline(TEXT("@layout"), TEXT(R"("mission_pack_id":"pack","terrain_layout_id":"layout",
        "deployment_map_id":"take-and-hold-vs-purge-the-foe-layout-3-deployment")"));
    Body.ReplaceInline(TEXT("@upper"), TEXT(R"({"player_id":"player-a","deployment_zone_id":"upper",
        "shape":{"polygons":[{"vertices":[{"x":0,"y":42},{"x":44,"y":42},{"x":44,"y":60},{"x":0,"y":60}]}],"cutouts":[]}})"));
    Body.ReplaceInline(TEXT("@lower"), TEXT(R"({"player_id":"player-b","deployment_zone_id":"lower",
        "shape":{"polygons":[{"vertices":[{"x":0,"y":0},{"x":44,"y":0},{"x":44,"y":18},{"x":0,"y":18}]}],"cutouts":[]}})"));
    Body.ReplaceInline(TEXT("@roster"), TEXT(R"("detachment_selection":{"faction_id":"f","detachment_ids":[]},
        "attachment_declarations":[],"dedicated_transport_manifests":[],"enhancement_assignments":[],"warlord_selection":null)"));
    Body.ReplaceInline(TEXT("@session"), *Control.Id);
    Body.ReplaceInline(TEXT("@game"), *Control.Game);
    Body.ReplaceInline(TEXT("@viewer"), Viewer);
    Body.ReplaceInline(TEXT("@actor"), Actor);
    Body.ReplaceInline(TEXT("@request"), Request);
    Body.ReplaceInline(TEXT("@revision"), *FString::FromInt(Revision));
    Body.ReplaceInline(TEXT("@rules"), Rules);
    Body.ReplaceInline(TEXT("@hash"), Hash);
    return Body;
}

static FString SetupReceipt(const FControl& Control, const FString& Command, bool bPlacement, int32 Revision,
    const TCHAR* Actor, const TCHAR* NextActor, const TCHAR* Decision, const TCHAR* Request)
{
    TSharedPtr<FJsonObject> Outcome;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Identity(Control.Receipt(Command, false, Actor, Revision)), Outcome, Error)) { return {}; }
    const auto Metadata = Outcome->GetObjectField(TEXT("session"));
    const auto Status = Metadata->GetObjectField(TEXT("lifecycle_status"));
    Metadata->SetStringField(TEXT("ruleset_descriptor_hash"), Rules);
    Metadata->SetStringField(TEXT("projection_state_hash"), Hash);
    Outcome->GetObjectField(TEXT("checkpoint"))->SetStringField(TEXT("projection_state_hash"), Hash);
    if (bPlacement) { Outcome->SetStringField(TEXT("operation"), TEXT("submit_parameterized_decision")); }
    Status->SetStringField(TEXT("status_kind"), TEXT("waiting_for_decision"));
    Status->SetStringField(TEXT("actor_id"), NextActor);
    Status->SetStringField(TEXT("decision_type"), Decision);
    Status->SetStringField(TEXT("pending_request_id"), Request);
    if (FString(Decision) == TEXT("select_shooting_unit") || FString(Decision) == TEXT("select_shooting_type") ||
        FString(Decision) == TEXT("submit_shooting_declaration") || FString(Decision) == TEXT("select_attack_weapon_group") ||
        FString(Decision) == TEXT("select_movement_unit") || FString(Decision) == TEXT("select_movement_action") ||
        FString(Decision) == TEXT("submit_movement_proposal") || FString(Decision) == TEXT("submit_placement_proposal") ||
        FString(Decision) == TEXT("draw_tactical_secondary_missions") || FString(Decision) == TEXT("submit_stratagem_target_proposal"))
    { Status->SetStringField(TEXT("stage"), TEXT("battle")); }
    FString Text;
    const auto Writer = TJsonWriterFactory<>::Create(&Text);
    FJsonSerializer::Serialize(Outcome.ToSharedRef(), Writer);
    return Text;
}

static FString ScoutReceipt(const FControl& Control, const FString& Command, bool bPlacement, int32 Revision,
    bool bActorA = false, bool bLast = false)
{
    const TCHAR* Actor = bActorA ? TEXT("player-a") : TEXT("player-b");
    return SetupReceipt(Control, Command, bPlacement, Revision, Actor, bPlacement ? TEXT("player-a") : Actor,
        !bPlacement ? TEXT("submit_deployment_placement") : bLast ? TEXT("select_redeploy_unit") : TEXT("select_deployment_unit"),
        bLast ? (bPlacement ? RedeployRequest : LastPlace) : bActorA ? (bPlacement ? LastUnit : APlace) :
        (bPlacement ? NextUnit : PlaceRequest));
}

static FString Projection(const FControl& Control, bool bViewerB, int32 Choices, int32 Revision,
    ESetupView Setup = ESetupView::Initial)
{
    if (Setup != ESetupView::Initial && Setup != ESetupView::AfterStrategic)
    { return DeploymentProjection(Control, bViewerB, Revision, Setup); }
    // Tactical comes first here to exercise the order in a synthetic projection.
    // The packaged test checks the real Core order with Tactical last.
    const bool bFormations = Choices == 2;
    const bool bActing = bViewerB == (Choices == 1);
    FString Rows;
    if (Choices == 1) { Rows = bViewerB ? Redacted : Tactical; }
    if (Choices == 2) { Rows = FString(Tactical) + TEXT(",") + Fixed; }
    const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
    const TCHAR* Step = bFormations ? TEXT("declare_battle_formations") : TEXT("select_secondary_missions");
    const TCHAR* Request = !bActing ? TEXT("hidden-request") :
        Setup == ESetupView::AfterStrategic ? NextRequest : bFormations ? FormationsRequest : bViewerB ? BRequest : ARequest;
    FString Decision = TEXT(R"("decision_type":"hidden_decision","actor_id":null,"options":[],
        "payload":{"secret":true,"hidden":true},"interaction":null)");
    if (bActing)
    {
        FString Ids = TEXT(R"("tactical","fixed:assassination:bring_it_down","fixed:assassination:cleanse","fixed:bring_it_down:cleanse")");
        FString Options = TEXT(R"(
            {"option_id":"tactical","label":"Tactical","payload":{"mode":"tactical","fixed_mission_ids":[]}},
            {"option_id":"fixed:assassination:bring_it_down","label":"Fixed assassination bring_it_down",
             "payload":{"mode":"fixed","fixed_mission_ids":["assassination","bring_it_down"]}},
            {"option_id":"fixed:assassination:cleanse","label":"Fixed assassination cleanse",
             "payload":{"mode":"fixed","fixed_mission_ids":["assassination","cleanse"]}},
            {"option_id":"fixed:bring_it_down:cleanse","label":"Fixed bring_it_down cleanse",
             "payload":{"mode":"fixed","fixed_mission_ids":["bring_it_down","cleanse"]}})");
        FString Payload = FString::Printf(TEXT(R"({"secret":true,"game_id":"%s","setup_step":"%s","fixed_choices_required":2})"),
            *Control.Game, Step);
        if (bFormations) { Declaration(Control, Request, Setup == ESetupView::AfterStrategic, Ids, Options, Payload); }
        Decision = FString::Printf(TEXT(R"("decision_type":"%s","actor_id":"%s","payload":%s,"options":[%s],
            "interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"finite",
                "interaction_kind":"finite_option_list","proposal_kind":null,"selected_entity_ids":[],
                "required_inputs":["selected_option"],"display_hints":{"confirm_label":"Confirm Option","decline_label":null},
                "submission_variants":[{"variant_id":"finite_option","interaction_kind":"finite_option_list",
                    "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Confirm Option"}],
                "constraints":{"candidate_option_ids":[%s],"entity_kinds":[],"placement_kinds":[],
                    "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null,
                    "minimum_selections":1,"maximum_selections":1,"exact_model_count":null,"maximum_distance_in":null,
                    "minimum_enemy_distance_in":null,"may_enter_engagement_range":null,"must_preserve_coherency":null}})"),
            bFormations ? TEXT("select_reserve_declaration") : Step, Viewer, *Payload, *Options, *Ids);
    }
    return FString::Printf(TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","visibility_role":"player",
        "session_id":"%s","game_id":"%s","session_revision":%d,
        "projection_state_hash":"1111111111111111111111111111111111111111111111111111111111111111",
        "projection":{"projection_schema":"game-view-v14-viewer-identities","game_id":"%s",
            "viewer_role":"player","viewer_player_id":"%s","player_ids":["player-a","player-b"],
            "projection_state_hash": "1111111111111111111111111111111111111111111111111111111111111111",
            "rules_catalog":{"catalog_id":"phase9a-canonical","source_package_id":"data-package:core-v2:phase9a-canonical:0.1.0"},
            "stage":"setup","current_setup_step":"%s","battle_round":0,"current_battle_phase":null,"active_player_id":null,
            "public_secondary_mission_choices":[%s],"pending_proposal":null,"nested_interaction_requests":[],
            "battlefield_view":{"coordinate_space":"battlefield_inches_right_handed_z_up",
                "bounds":{"min_x_inches":0,"max_x_inches":60,"min_y_inches":0,"max_y_inches":44},
                "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{%s}},
                "interaction":{"request_id":"%s"}},
            "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
                "request_id":"%s","is_parameterized":false,%s}}})"),
        *Control.Id, *Control.Game, Revision, *Control.Game, Viewer, Step, *Rows, *SetupModels(Viewer, Setup), Request, Request, *Decision);
}

static bool NoActions(const FLiveCoreState& State)
{
    return !State.Overwatch && !State.CurrentDecline() && !State.OpeningKeepOffer && !State.OpeningDrawOffer && !State.TacticalDraw &&
        !State.FixedShootingOffer && !State.FixedMovementOffer && !State.SecondaryOffer && !State.ReserveOffer && !State.ScoutUnitOffer &&
        !State.RedeployOffer && !State.PrebattleOffer &&
        State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() &&
        !State.Deployment && !State.Shooting && !State.Melee && !State.HasAvailableOption(ReserveId);
}

static bool ReadView(FLiveCoreSession& Client, const FControl& Control, bool bViewerB, int32 Choices,
    int32 Revision, bool bHandoff = false)
{
    const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
    if (bHandoff) { Client.ContinuePlayerHandoff(); }
    else { Client.OpenExistingSession(Endpoint, Control.Id, Viewer); }
    return Access::Respond(Client, 200, Identity(Control.Active).Replace(TEXT("player-a"), Viewer)) &&
        Access::Respond(Client, 200, Profile495Tests::Projection(Control, bViewerB, Choices, Revision)) &&
        Client.GetState().Error.IsEmpty() && !Client.GetState().bBusy && Client.GetState().bHasSession &&
        Client.GetState().ViewerPlayerId == Viewer && Client.GetState().SessionRevision == Revision &&
        Client.GetState().ProjectionRevision == Revision;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningViews495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningViews495", CreationFlags)
bool FLiveCoreOpeningViews495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (int32 Choices : {0, 1, 2})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        for (bool bViewerB : {false, true})
        {
            const int32 Revision = bViewerB ? 3 : 8;
            if (bViewerB)
            {
                if (!TestTrue(TEXT("Handoff retires the entire prior view before Ready"), Client->BeginPlayerHandoff() &&
                    State.bHandoffPending && State.ViewerPlayerId.IsEmpty() && State.MissionSummary.IsEmpty() &&
                    NoActions(State) && Attempts.Num() == 2)) { return false; }
            }
            if (!TestTrue(TEXT("Each viewer uses their own metadata and projection baseline"),
                ReadView(Client.Get(), Control, bViewerB, Choices, Revision, bViewerB))) { return false; }
            const auto Prompt = State.SetupPrompt(Client->CanBeginPlayerHandoff(), false);
            if (!TestTrue(TEXT("Setup offers a current prompt"), Prompt.IsSet())) { return false; }
            const TCHAR* Summary = Choices == 2 && bViewerB ? TEXT("fixed: bring_it_down, cleanse") :
                Choices > 0 && !bViewerB ? TEXT("tactical") : TEXT("");
            TestTrue(TEXT("Only this player's selection enters presentation"), State.MissionSummary.Equals(Summary, ESearchCase::CaseSensitive));
            if (Choices == 2 && !bViewerB)
            {
                TestTrue(TEXT("Only A receives the issued declarations with matching point figures"),
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && !State.SecondaryOffer &&
                    State.ReserveOffer && State.RequestType == TEXT("select_reserve_declaration") &&
                    State.RequestId == FormationsRequest && State.Options.Num() == 3 &&
                    State.Options[0].Id == ReserveId && !State.Options[0].ReserveFigures &&
                    State.Options[1].Id == DeepId && State.Options[1].ReserveFigures &&
                    State.Options[1].ReserveFigures->Contribution == 0 && State.Options[2].Id == DeclareId &&
                    State.Options[2].ReserveFigures && State.Options[2].ReserveFigures->After == 75 &&
                    State.FiniteOptionLabel(2).Contains(TEXT("75 of 500 pts after")) && FString(Prompt->Title) == TEXT("Declare reserves"));
            }
            else if (bViewerB == (Choices == 1))
            {
                TestTrue(TEXT("Only the issuing viewer gets the request and ordered choices"),
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.SecondaryOffer &&
                    State.RequestId.Equals(bViewerB ? BRequest : ARequest, ESearchCase::CaseSensitive) &&
                    State.RequestType == TEXT("select_secondary_missions") && State.Options.Num() == 4 &&
                    State.Options[0].Id == TEXT("tactical") && State.Options[0].Label == TEXT("Tactical") &&
                    State.Options.Last().Id == FixedId && State.Options.Last().Label == TEXT("Fixed bring_it_down cleanse") &&
                    State.HasAvailableOption(FixedId) && FString(Prompt->Title) == TEXT("Choose secondary missions"));
            }
            else
            {
                TestTrue(TEXT("A waiting viewer sees no identity or options"),
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden && NoActions(State) &&
                    FString(Prompt->Title) == TEXT("Waiting for a decision"));
            }
            if (!State.ReserveOffer)
            {
                Client->SubmitOption(DeclareId);
                Client->SubmitOption(ReserveId);
            }
            if (!State.SecondaryOffer)
            {
                Client->SubmitOption(TEXT("tactical"));
                Client->SubmitOption(FixedId);
            }
            TestTrue(TEXT("Unsupported choices issue no POST"), Attempts.Num() == (bViewerB ? 4 : 2) &&
                !Attempts.ContainsByPredicate([](const auto& Item) { return Item.bMutation || Item.bAdministrator; }));
        }
        Client->Shutdown();
        TestTrue(TEXT("Shutdown clears player bindings and summaries"), NoActions(State) && State.MissionSummary.IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMalformedOpening495Test,
    "Warhammer.LiveCore.Unit.Profile.MalformedOpening495", CreationFlags)
bool FLiveCoreMalformedOpening495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    const FString Acting = Profile495Tests::Projection(Control, false, 0, 8);
    const FString Waiting = Profile495Tests::Projection(Control, true, 0, 3);
    const FString Second = Profile495Tests::Projection(Control, true, 1, 3);
    const FString Revealed = Profile495Tests::Projection(Control, false, 2, 8);
    const auto Reject = [&](const TCHAR* Label, const FString& Source, const TCHAR* From, const TCHAR* To, bool bViewerB = false)
    {
        const FString Changed = Source.Replace(From, To, ESearchCase::CaseSensitive);
        FLiveCoreState State;
        State.bHasSession = true;
        State.SessionId = Control.Id;
        State.SessionRevision = bViewerB ? 3 : 8;
        State.ViewerPlayerId = bViewerB ? TEXT("player-b") : TEXT("player-a");
        State.ProjectionVersion = 11;
        FString Error;
        TestTrue(Label, !Changed.Equals(Source, ESearchCase::CaseSensitive) &&
            !LiveCoreProtocol::ReadProjection(Changed, Control.Id, State, Error, State.ViewerPlayerId, Control.Game,
                nullptr, nullptr, ECoreProfile::Core495) &&
            !Error.IsEmpty() && State.ProjectionVersion == 11 && State.MissionSummary.IsEmpty() && NoActions(State));
    };
    const FString WithRoster = Revealed.Replace(TEXT(R"("rules_catalog":)"), TEXT(R"(
        "public_army_rosters":[{"army_id":"army-beta","player_id":"player-b",
        "detachment_selection":{"faction_id":"demo","detachment_ids":["one"]},
        "unit_selections":[],"warlord_selection":null,"enhancement_assignments":[],
        "attachment_declarations":null,"dedicated_transport_manifests":null}],
        "rules_catalog":)"), ESearchCase::CaseSensitive);
    FLiveCoreState RosterView495;
    RosterView495.bHasSession = true;
    RosterView495.SessionId = Control.Id;
    RosterView495.SessionRevision = 8;
    FString RosterError;
    TestTrue(TEXT("The opposing roster remains readable without private fields"),
        LiveCoreProtocol::ReadProjection(WithRoster, Control.Id, RosterView495, RosterError, TEXT("player-a"), Control.Game,
            nullptr, nullptr, ECoreProfile::Core495) && RosterView495.PublicArmyRosters.Num() == 1 && RosterView495.ReserveOffer);
    Reject(TEXT("Premature attachment disclosure"), WithRoster, TEXT(R"("attachment_declarations":null)"),
        TEXT(R"("attachment_declarations":[])"));
    Reject(TEXT("Premature cargo disclosure"), WithRoster, TEXT(R"("dedicated_transport_manifests":null)"),
        TEXT(R"("dedicated_transport_manifests":[])"));
    Reject(TEXT("Different projected catalog"), Acting, TEXT(R"("catalog_id":"phase9a-canonical")"), TEXT(R"("catalog_id":"other")"));
    Reject(TEXT("Different projected package"), Acting, TEXT("data-package:core-v2:phase9a-canonical:0.1.0"), TEXT("other-package"));
    Reject(TEXT("No projected catalog"), Acting, TEXT("rules_catalog"), TEXT("other_catalog"));
    Reject(TEXT("Outer game"), Acting, TEXT(R"("game_id":"phase18e-contract-session","session_revision")"),
        TEXT(R"("game_id":"other","session_revision")"));
    Reject(TEXT("Inner game"), Acting, TEXT(R"("game-view-v14-viewer-identities","game_id":"phase18e-contract-session")"),
        TEXT(R"("game-view-v14-viewer-identities","game_id":"other")"));
    Reject(TEXT("Wrong viewer"), Acting, TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    Reject(TEXT("Regressing revision"), Acting, TEXT(R"("session_revision":8)"), TEXT(R"("session_revision":7)"));
    Reject(TEXT("Matching malformed hashes"), Acting, TEXT("11111111"), TEXT("gggggggg"));
    Reject(TEXT("Conflicting hashes"), Acting, TEXT(R"("projection_state_hash":"1111111111111111111111111111111111111111111111111111111111111111",)"),
        TEXT(R"("projection_state_hash":"2222222222222222222222222222222222222222222222222222222222222222",)"));
    Reject(TEXT("Wrong actor"), Acting, TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Reject(TEXT("Foreign request alias"), Acting, ARequest, TEXT("request-0001"));
    Reject(TEXT("Stale board request"), Acting, TEXT(R"("interaction":{"request_id":"view-request-a)"), TEXT(R"("interaction":{"request_id":"view-request-b)"));
    Reject(TEXT("Public instead of secret"), Acting, TEXT(R"("secret":true)"), TEXT(R"("secret":false)"));
    Reject(TEXT("Different fixed count"), Acting, TEXT(R"("fixed_choices_required":2)"), TEXT(R"("fixed_choices_required":1)"));
    Reject(TEXT("Wrong option label"), Acting, TEXT("Fixed bring_it_down cleanse"), TEXT("Fixed assassination cleanse"));
    Reject(TEXT("Duplicate option ID"), Acting, FixedId, TEXT("fixed:assassination:cleanse"));
    Reject(TEXT("Contradictory payload"), Acting, TEXT(R"("mode":"fixed")"), TEXT(R"("mode":"tactical")"));
    Reject(TEXT("Duplicate mission"), Acting, TEXT(R"(["bring_it_down","cleanse"])"), TEXT(R"(["cleanse","cleanse"])"));
    Reject(TEXT("Wrong interaction order"), Acting, TEXT(R"(["tactical","fixed:assassination:bring_it_down")"),
        TEXT(R"(["fixed:assassination:bring_it_down","tactical")"));
    Reject(TEXT("Different submission kind"), Acting, TEXT(R"("submission_kind":"finite")"), TEXT(R"("submission_kind":"parameterized")"));
    Reject(TEXT("Parameterized request"), Acting, TEXT(R"("is_parameterized":false)"), TEXT(R"("is_parameterized":true)"));
    Reject(TEXT("Injected proposal"), Acting, TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"));
    Reject(TEXT("Nested request"), Acting, TEXT(R"("nested_interaction_requests":[])"), TEXT(R"("nested_interaction_requests":[{}])"));
    Reject(TEXT("Fight completion"), Acting, TEXT(R"("decision_type":"select_secondary_missions")"),
        TEXT(R"("decision_type":"select_fight_completion_option")"));
    Reject(TEXT("Command revival"), Acting, TEXT(R"("decision_type":"select_secondary_missions")"),
        TEXT(R"("decision_type":"select_command_bodyguard_revival")"));
    Reject(TEXT("Battle"), Acting, TEXT(R"("stage":"setup")"), TEXT(R"("stage":"battle")"));
    Reject(TEXT("Completed"), Acting, TEXT(R"("stage":"setup")"), TEXT(R"("stage":"complete")"));
    Reject(TEXT("Hidden actor"), Waiting, TEXT(R"("actor_id":null)"), TEXT(R"("actor_id":"player-a")"), true);
    Reject(TEXT("Hidden options"), Waiting, TEXT(R"("options":[])"), TEXT(R"("options":[{}])"), true);
    Reject(TEXT("Hidden request alias"), Waiting, TEXT("hidden-request"), ARequest, true);
    Reject(TEXT("Hidden payload detail"), Waiting, TEXT(R"("hidden":true)"), TEXT(R"("hidden":true,"mode":"fixed")"), true);
    Reject(TEXT("Premature mission disclosure"), Second, Redacted, Tactical, true);
    Reject(TEXT("Detail on redacted row"), Second, TEXT(R"("hidden":true)"), TEXT(R"("hidden":true,"mode":"tactical")"), true);
    Reject(TEXT("Reserve for another player"), Revealed, TEXT(R"("player_id":"player-a","setup_step")"),
        TEXT(R"("player_id":"player-b","setup_step")"));
    Reject(TEXT("Unrevealed choice at formations"), Revealed, Tactical, Redacted);
    Reject(TEXT("Nested reserve request"), Revealed, TEXT(R"("select_reserve_declaration","request_id":"view-request-c)"),
        TEXT(R"("select_reserve_declaration","request_id":"view-request-d)"));
    Reject(TEXT("Nested reserve actor"), Revealed, TEXT(R"(cccccccc","actor_id":"player-a")"),
        TEXT(R"(cccccccc","actor_id":"player-b")"));
    Reject(TEXT("Reserve request count"), Revealed, TEXT(R"("available_declaration_count":2)"), TEXT(R"("available_declaration_count":1)"));
    Reject(TEXT("Reserve for a different game"), Revealed, TEXT(R"("game_id":"phase18e-contract-session","player_id":"player-a")"),
        TEXT(R"("game_id":"other","player_id":"player-a")"));
    Reject(TEXT("Contradictory option data"), Revealed, TEXT(R"("points_after_declaration":75)"), TEXT(R"("points_after_declaration":74)"));
    Reject(TEXT("Wrong declaration source"), Revealed, TEXT(R"("source_rule_id":"deep_strike")"), TEXT(R"("source_rule_id":"other")"));
    Reject(TEXT("Duplicate declaration"), Revealed, DeepId, DeclareId);
    Reject(TEXT("Invalid completion label"), Revealed, TEXT("Complete Reserve Declarations"), TEXT("Declare reserves"));
    Reject(TEXT("Contradictory completion"), Revealed, TEXT(R"("reserve_kind":null,"reserve_origin":null)"),
        TEXT(R"("reserve_kind":"deep_strike","reserve_origin":null)"));
    Reject(TEXT("Wrong reserve option order"), Revealed, TEXT(R"("candidate_option_ids":["complete_reserve_declarations")"),
        TEXT(R"("candidate_option_ids":["other")"));
    Reject(TEXT("Unsupported mission roster"), Acting, TEXT("army-alpha:scout-redeploy-unit"), TEXT("other-unit"));
    Reject(TEXT("Unsupported unit roster"), Revealed, TEXT("army-alpha:scout-redeploy-unit"), TEXT("other-unit"));
    Reject(TEXT("Other player's rules unit disclosed"), Revealed, TEXT(R"("rules_unit_instance_id":null)"),
        TEXT(R"("rules_unit_instance_id":"army-beta:scout-redeploy-unit")"));
    Reject(TEXT("Injected action at hidden formations"), Profile495Tests::Projection(Control, true, 2, 3), TEXT(R"("options":[])"),
        TEXT(R"("options":[{}])"), true);
    const FString Stop = Profile495Tests::Projection(Control, false, 2, 8, ESetupView::Deployment);
    Reject(TEXT("Wrong deployment actor"), Stop, TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"));
    Reject(TEXT("A different deployment offer"), Stop, DeployId, TEXT("deploy:army-alpha:scout-redeploy-unit"));
    Reject(TEXT("Placement at the first unit boundary"), Stop, TEXT("select_deployment_unit"), TEXT("submit_deployment_placement"));
    Reject(TEXT("Duplicate deployment member"), Stop, TEXT(R"("army-beta:scout-redeploy-unit:4","army-beta:scout-redeploy-unit:5")"),
        TEXT(R"("army-beta:scout-redeploy-unit:4","army-beta:scout-redeploy-unit:4")"));
    Reject(TEXT("Wrong selection label"), Stop, TEXT("Deploy army-beta"), TEXT("Deploy army-alpha"));
    Reject(TEXT("Foreign reference"), Stop, TEXT(R"("reference_id":"deploy:army-beta)"), TEXT(R"("reference_id":"deploy:army-alpha)"));
    Reject(TEXT("Attached selection"), Stop, TEXT(R"("is_attached_rules_unit":false)"), TEXT(R"("is_attached_rules_unit":true)"));
    Reject(TEXT("Undisclosed cargo"), Stop, TEXT(R"("dedicated_transport_manifests":[])"), TEXT(R"("dedicated_transport_manifests":null)"));
    const FString Placement = DeploymentProjection(Control, true, 12, ESetupView::Placement);
    Reject(TEXT("Placement actor"), Placement, TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), true);
    Reject(TEXT("Missing placement member"), Placement, TEXT(R"(,"army-beta:scout-redeploy-unit:5"])"), TEXT("]"), true);
    Reject(TEXT("Unsupported attachment"), Placement, TEXT(R"("is_attached_rules_unit":false)"), TEXT(R"("is_attached_rules_unit":true)"), true);
    Reject(TEXT("Wrong placement context"), Placement, TEXT("core_rules_deploy_armies"), TEXT("core_rules:redeploy"), true);
    Reject(TEXT("Reused selection alias"), Placement, DeployRequest, PlaceRequest, true);
    Reject(TEXT("Wrong result alias"), Placement, TEXT("view-result-"), TEXT("view-request-"), true);
    Reject(TEXT("Misleading interaction"), Placement, TEXT(R"("exact_model_count":5)"), TEXT(R"("exact_model_count":1)"), true);
    Reject(TEXT("Different deployment zones"), Placement, TEXT(R"("x_inches":44,"y_inches":18)"), TEXT(R"("x_inches":44,"y_inches":17)"), true);
    Reject(TEXT("Extra movement option"), Placement, TEXT("submit_parameterized_payload"), TEXT("submit_scout_move"), true);
    Reject(TEXT("Scout move instead of initial placement"), Placement, TEXT("submit_deployment_placement"), TEXT("submit_scout_move"), true);
    Reject(TEXT("Movement phase"), Placement, TEXT(R"("stage":"setup")"), TEXT(R"("stage":"battle")"), true);
    Reject(TEXT("Different request copies"), Placement, TEXT(R"("pending_proposal":{"request_id":"view-request-f)"),
        TEXT(R"("pending_proposal":{"request_id":"view-request-a)"), true);
    const FString Placed = DeploymentProjection(Control, false, 30, ESetupView::Placed);
    Reject(TEXT("Not A's prompt"), Placed, TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Reject(TEXT("No positions at the stop"), Placed, TEXT(R"("state":"placed")"), TEXT(R"("state":"undeployed")"));
    Reject(TEXT("Wrong unit inventory after B"), Placed, ADeepId, DeployId);
    for (bool bViewerB : {false, true})
    {
        const FString Choice = DeploymentProjection(Control, bViewerB, 30, ESetupView::Placed);
        const FString Editor = DeploymentProjection(Control, bViewerB, 34, ESetupView::PlaceADeep);
        const FString StopA = DeploymentProjection(Control, bViewerB, 42, ESetupView::AfterADeep);
        Reject(TEXT("Foreign selection member"), Choice, TEXT(R"("model_instance_ids":["army-alpha:deep-strike-unit:1")"),
            TEXT(R"("model_instance_ids":["army-beta:scout-redeploy-unit:1")"), bViewerB);
        Reject(TEXT("Wrong A deployment zone"), Choice, TEXT(R"("deployment_zone_ids":["upper"])"),
            TEXT(R"("deployment_zone_ids":["lower"])"), bViewerB);
        Reject(TEXT("Only vehicle in reserves permits A"), Choice, TEXT(R"("state":"reserves")"),
            TEXT(R"("state":"undeployed")"), bViewerB);
        Reject(TEXT("Wrong A placement shape"), Editor, TEXT(R"("exact_model_count":3)"), TEXT(R"("exact_model_count":5)"), bViewerB);
        Reject(TEXT("This is setup, not a Deep Strike arrival"), Editor, TEXT("deployment_placement"),
            TEXT("deep_strike_placement"), bViewerB);
        Reject(TEXT("Wrong A placement actor"), Editor, TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"), bViewerB);
        Reject(TEXT("A setup placement must stay on the ground"), StopA, TEXT(R"("y_inches":50,"z_inches":0)"),
            TEXT(R"("y_inches":50,"z_inches":1)"), bViewerB);
        Reject(TEXT("No repeated deployed unit"), StopA, AScoutId, ADeepId, bViewerB);
        Reject(TEXT("No reserved vehicle row"), StopA, AScoutId, TEXT("deploy:army-alpha:strategic-reserve-unit"), bViewerB);
        const FString Last = DeploymentProjection(Control, bViewerB, 46, ESetupView::LastDeep);
        Reject(TEXT("Last unit cannot be reserved"), Last, TEXT(R"("state":"undeployed")"), TEXT(R"("state":"reserves")"), bViewerB);
        Reject(TEXT("Final deployment requires exactly three members"), Last, TEXT(R"("exact_model_count":3)"),
            TEXT(R"("exact_model_count":5)"), bViewerB);
        Reject(TEXT("No reserve arrival at deployment"), Last, TEXT("deployment_placement"), TEXT("deep_strike_placement"), bViewerB);
        const FString Complete = DeploymentProjection(Control, bViewerB, 51, ESetupView::Redeploy);
        Reject(TEXT("Still deploying at the boundary"), Complete, TEXT("redeploy_units"), TEXT("deploy_armies"), bViewerB);
        Reject(TEXT("Unexpected sequencing request"), Complete, TEXT("select_redeploy_unit"), TEXT("resolve_sequencing_order"), bViewerB);
        Reject(TEXT("Unexpected redeploy actor"), Complete, TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"), bViewerB);
        Reject(TEXT("A later prebattle option"), Complete, TEXT("complete_redeploys"), TEXT("complete_prebattle_actions"), bViewerB);
        Reject(TEXT("Only the Scout redeploy candidate"), Complete, TEXT("redeploy:army-alpha:scout-redeploy-unit"),
            TEXT("redeploy:army-alpha:deep-strike-unit"), bViewerB);
        Reject(TEXT("Mismatched Scout abilities"), Complete, TEXT(R"("distance_inches":6)"), TEXT(R"("distance_inches":5)"), bViewerB);
        Reject(TEXT("Missing redeploy member"), Complete, TEXT(R"(,"army-alpha:scout-redeploy-unit:5"])"), TEXT("]"), bViewerB);
        Reject(TEXT("Unplaced vehicle stays in Strategic Reserves"), Complete, TEXT(R"("state":"reserves")"),
            TEXT(R"("state":"undeployed")"), bViewerB);
        Reject(TEXT("No pending proposal at redeployment"), Complete, TEXT(R"("pending_proposal":null)"),
            TEXT(R"("pending_proposal":{})"), bViewerB);
        const FString SecondPass = DeploymentProjection(Control, bViewerB, 55, ESetupView::RedeployB);
        Reject(TEXT("B's completion must be issued"), SecondPass, TEXT(R"("option_id":"complete_redeploys")"),
            TEXT(R"("option_id":"pass")"), bViewerB);
        Reject(TEXT("B cannot redeploy A's unit"), SecondPass, TEXT("redeploy:army-beta:scout-redeploy-unit"),
            TEXT("redeploy:army-alpha:scout-redeploy-unit"), bViewerB);
        Reject(TEXT("B's unit needs B's zone"), SecondPass, TEXT(R"("deployment_zone_ids":["lower"])"),
            TEXT(R"("deployment_zone_ids":["upper"])"), bViewerB);
        Reject(TEXT("No extra approval data on a pass"), SecondPass, TEXT(R"("action_kind":"complete_redeploys")"),
            TEXT(R"("action_kind":"complete_redeploys","source_rule_id":"extra")"), bViewerB);
        const FString Prebattle = DeploymentProjection(Control, bViewerB, 60, ESetupView::Prebattle);
        Reject(TEXT("Pre-battle actor must own the issued rows"), Prebattle, TEXT(R"("actor_id":"player-a")"),
            TEXT(R"("actor_id":"player-b")"), bViewerB);
        Reject(TEXT("No Scout movement editor"), Prebattle, TEXT("select_prebattle_action"), TEXT("submit_scout_move"), bViewerB);
        Reject(TEXT("A Scout action is a finite list"), Prebattle, TEXT("finite_option_list"), TEXT("entity_selection"), bViewerB);
        Reject(TEXT("No board candidates on the pre-battle list"), Prebattle, TEXT(R"("legal_candidate_refs":[])"),
            TEXT(R"("legal_candidate_refs":[{"reference_kind":"decision_option","reference_id":"complete_prebattle_actions"}])"), bViewerB);
        Reject(TEXT("No unsupported Scout distance"), Prebattle, TEXT(" (6 inches)"), TEXT(" (9 inches)"), bViewerB);
        const FString Next = DeploymentProjection(Control, bViewerB, 63, ESetupView::PrebattleB);
        Reject(TEXT("No pass without the issued completion"), Next, TEXT(R"("option_id":"complete_prebattle_actions")"),
            TEXT(R"("option_id":"complete_redeploys")"), bViewerB);
        Reject(TEXT("The second Scout row belongs to B"), Next, TEXT("scout_move:army-beta:scout-redeploy-unit"),
            TEXT("scout_move:army-alpha:scout-redeploy-unit"), bViewerB);
        Reject(TEXT("No extra fields on the completion"), Next, TEXT(R"("action_kind":"complete_prebattle_actions")"),
            TEXT(R"("action_kind":"complete_prebattle_actions","extra":true)"), bViewerB);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreStaleOpening495Test,
    "Warhammer.LiveCore.Unit.Profile.StaleOpening495", CreationFlags)
bool FLiveCoreStaleOpening495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    if (!TestTrue(TEXT("Start with A's actual offer"), ReadView(Client.Get(), Control, false, 0, 8) &&
        State.SecondaryOffer && State.Options.Num() == 4 && Attempts.Num() == 2)) { return false; }
    const auto First = State.SecondaryOffer;
    Client->Refresh();
    Client->SubmitOption(TEXT("tactical"));
    if (!TestTrue(TEXT("Refresh withdraws controls before HTTP and rebinds an equal count to a new delivery"),
        NoActions(State) && State.bBusy && Attempts.Num() == 3 && !Attempts.Last().bMutation &&
        Access::Respond(Client.Get(), 200, Profile495Tests::Projection(Control, false, 0, 8)) &&
        State.SecondaryOffer && State.SecondaryOffer != First && State.Options.Num() == 4 &&
        State.ProjectionVersion == 2 && State.SessionRevision == 8)) { return false; }
    const auto Baseline = State;
    const auto Block = [&](const TCHAR* Label, auto Change)
    {
        Change(State);
        Client->SubmitOption(TEXT("tactical"));
        TestTrue(Label, Attempts.Num() == 3 && !State.bBusy && Access::PendingBody(Client.Get()).IsEmpty());
        State = Baseline;
    };
    Block(TEXT("Stale offer from same revision"), [&](auto& S) { S.SecondaryOffer = First; });
    Block(TEXT("Missing offer"), [](auto& S) { S.SecondaryOffer.Reset(); });
    Block(TEXT("Changed session"), [](auto& S) { S.SessionId += TEXT("-changed"); });
    Block(TEXT("Changed viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Block(TEXT("Changed request"), [](auto& S) { S.RequestId = BRequest; });
    Block(TEXT("Changed family"), [](auto& S) { S.RequestType = TEXT("select_fight_completion_option"); });
    Block(TEXT("Changed setup step"), [](auto& S) { S.Phase = TEXT("setup / declare_battle_formations"); });
    Block(TEXT("Changed authority"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("Changed board revision"), [](auto& S) { ++S.ProjectionRevision; });
    Block(TEXT("Changed delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("Changed label"), [](auto& S) { S.Options.Last().Label = TEXT("other"); });
    Block(TEXT("Changed ID"), [](auto& S) { S.Options.Last().Id = TEXT("other"); });
    Block(TEXT("Reordered rows"), [](auto& S) { S.Options.Swap(1, 2); });
    Block(TEXT("Disabled row"), [](auto& S) { S.Options[0].bAvailable = false; });
    Block(TEXT("Already accepted"), [](auto& S) { ++S.AcceptedActionCount; });
    Block(TEXT("Handoff underway"), [](auto& S) { S.bHandoffPending = true; });
    Block(TEXT("Reconciliation pending"), [](auto& S) { S.bCanReconcile = true; });
    Client->Refresh();
    if (!TestTrue(TEXT("Malformed refresh does not revive the offer"), Access::Respond(Client.Get(), 200,
        Profile495Tests::Projection(Control, false, 0, 8).Replace(ARequest, TEXT("other"))) && !State.Error.IsEmpty() &&
        NoActions(State) && State.ProjectionVersion == 2)) { return false; }
    Client->SubmitOption(FixedId);
    TestTrue(TEXT("A failed delivery cannot dispatch"), Attempts.Num() == 4 && Access::PendingBody(Client.Get()).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveControls495Test,
    "Warhammer.LiveCore.Unit.Profile.ReserveControls495", CreationFlags)
bool FLiveCoreReserveControls495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    if (!TestTrue(TEXT("Open A's declarations"), ReadView(Client.Get(), Control, false, 2, 8) &&
        State.ReserveOffer && State.Options.Num() == 3)) { return false; }
    const auto First = State.ReserveOffer;
    Client->Refresh();
    Client->SubmitOption(ReserveId);
    if (!TestTrue(TEXT("An equal revision delivers a new offer"), NoActions(State) && State.bBusy &&
        Access::Respond(Client.Get(), 200, Profile495Tests::Projection(Control, false, 2, 8)) && State.ReserveOffer &&
        State.ReserveOffer != First && State.Options.Num() == 3 && Attempts.Num() == 3)) { return false; }
    const auto Baseline = State;
    const auto Block = [&](const TCHAR* Label, auto Change)
    {
        Change(State);
        Client->SubmitOption(ReserveId);
        TestTrue(Label, Attempts.Num() == 3 && Access::PendingBody(Client.Get()).IsEmpty());
        State = Baseline;
    };
    Block(TEXT("No reserve delivery"), [](auto& S) { S.ReserveOffer.Reset(); });
    Block(TEXT("Stale delivery"), [&](auto& S) { S.ReserveOffer = First; });
    Block(TEXT("Wrong offer family"), [](auto& S) { S.SecondaryOffer = MoveTemp(S.ReserveOffer); });
    Block(TEXT("Changed player"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Block(TEXT("Changed request alias"), [](auto& S) { S.RequestId = BRequest; });
    Block(TEXT("Different setup step"), [](auto& S) { S.Phase = TEXT("setup / deploy_armies"); });
    Block(TEXT("Different session"), [](auto& S) { S.SessionId += TEXT("-old"); });
    Block(TEXT("Different session revision"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("Different projection revision"), [](auto& S) { ++S.ProjectionRevision; });
    Block(TEXT("Mutated sibling"), [](auto& S) { S.Options.Last().Id = DeployId; });
    Block(TEXT("Disabled sibling"), [](auto& S) { S.Options.Last().bAvailable = false; });
    Block(TEXT("Reordered inventory"), [](auto& S) { S.Options.Swap(0, 2); });
    Block(TEXT("Handoff underway"), [](auto& S) { S.bHandoffPending = true; });
    Block(TEXT("Unknown completion"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Reconciliation pending"), [](auto& S) { S.bCanReconcile = true; });
    Block(TEXT("Already accepted"), [](auto& S) { ++S.AcceptedActionCount; });

    Client->SubmitOption(DeepId);
    const FString Body = Access::PendingBody(Client.Get());
    Wire::FCommandEnvelope Command;
    Wire::FReadError Error;
    if (!TestTrue(TEXT("Submit the issued Deep Strike option"), Attempts.Num() == 4 &&
        Wire::ReadCommandEnvelope(Body, Command, Error, Wire::EWireProfile::Contract49) &&
        Command.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")) == DeepId)) { return false; }
    if (!TestTrue(TEXT("A foreign receipt leaves only the retained command"), Access::Respond(Client.Get(), 200,
        Identity(Control.Receipt(Command.CommandId, false, TEXT("player-a"), 12, true, true, TEXT("other-game")))) &&
        NoActions(State) && State.bUnknown && State.bCanReconcile && !Client->BeginPlayerHandoff())) { return false; }
    Client->SubmitOption(ReserveId);
    Client->ReconcileUnknown();
    if (!TestTrue(TEXT("Explicit reconciliation preserves the exact body"), Attempts.Num() == 5 &&
        Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive) &&
        Access::Respond(Client.Get(), 200, Identity(Control.Receipt(Command.CommandId, false, TEXT("player-a"), 12))) &&
        Attempts.Num() == 6 && !Attempts.Last().bMutation)) { return false; }
    TestTrue(TEXT("An accepted alias cannot be issued again even at a new revision"),
        Access::Respond(Client.Get(), 200, Profile495Tests::Projection(Control, false, 2, 12)) && NoActions(State) && !State.Error.IsEmpty());
    Client->SubmitOption(ReserveId);
    TestTrue(TEXT("No further mutation"), Attempts.Num() == 6 && Access::PendingBody(Client.Get()).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveRoute495Test,
    "Warhammer.LiveCore.Unit.Profile.ReserveRoute495", CreationFlags)
bool FLiveCoreReserveRoute495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    const auto& State = Client->GetState();
    if (!TestTrue(TEXT("Read A's current reserve offer"), ReadView(Client.Get(), Control, false, 2, 8) &&
        State.ReserveOffer && State.HasAvailableOption(DeclareId))) { return false; }

    const auto Send = [&](const TCHAR* Choice, const TCHAR* Alias, int32 Revision, ESetupView Next)
    {
        const int64 Before = State.SessionRevision;
        Attempts.Reset();
        Client->SubmitOption(Choice);
        Client->SubmitOption(Choice);
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        return State.bBusy && NoActions(State) && !Client->CanBeginPlayerHandoff() &&
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && Attempts[0].Verb == TEXT("POST") &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) &&
            Command.SessionId == Control.Id && Command.ExpectedSessionRevision == Before &&
            Command.SubmissionKind == TEXT("finite_option") && Command.RequestId.IsSet() &&
            Command.RequestId->Equals(Alias, ESearchCase::CaseSensitive) &&
            Command.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")).Equals(Choice, ESearchCase::CaseSensitive) &&
            Access::Respond(Client.Get(), 200, Identity(Control.Receipt(Command.CommandId, false, TEXT("player-a"), Revision))) &&
            Attempts.Num() == 2 && !Attempts.Last().bMutation && Attempts.Last().Path.EndsWith(TEXT("/projection")) &&
            Access::Respond(Client.Get(), 200, Profile495Tests::Projection(Control, false, 2, Revision, Next)) &&
            State.Error.IsEmpty() && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.ProjectionRevision == Revision && State.SessionRevision == Revision;
    };
    if (!TestTrue(TEXT("A selects Strategic Reserves and receives a different offer"),
        Send(DeclareId, FormationsRequest, 12, ESetupView::AfterStrategic) && State.AcceptedActionCount == 1 &&
        State.ReserveOffer && State.Options.Num() == 2 && State.HasAvailableOption(ReserveId) &&
        !State.HasAvailableOption(DeclareId) && State.Options.Last().ReserveFigures &&
        State.Options.Last().ReserveFigures->Current == 75)) { return false; }
    Client->SubmitOption(DeclareId);
    if (!TestTrue(TEXT("A explicitly completes the new offer once"), Attempts.Num() == 2 &&
        Send(ReserveId, NextRequest, 20, ESetupView::Deployment) && State.AcceptedActionCount == 2)) { return false; }

    for (bool bViewerB : {false, true})
    {
        Attempts.Reset();
        if (bViewerB)
        {
            if (!TestTrue(TEXT("Pass without carrying A's receipt or choices"), Client->BeginPlayerHandoff() &&
                NoActions(State) && State.AcceptedActionCount == 0 && State.MissionSummary.IsEmpty())) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("B receives its own unit selection on an independent baseline"),
                Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) &&
                Access::Respond(Client.Get(), 200, Profile495Tests::Projection(Control, true, 2, 6, ESetupView::Deployment)) &&
                State.SessionRevision == 6 && !State.bLastCommandHasOutcome)) { return false; }
        }
        const auto Prompt = State.SetupPrompt(Client->CanBeginPlayerHandoff(), false);
        Client->SubmitOption(ReserveId);
        Client->SubmitOption(TEXT("deploy:army-alpha:deep-strike-unit"));
        TestTrue(TEXT("Only B can select the Scout unit after the handoff"),
            State.Phase == TEXT("setup / deploy_armies") && Prompt && State.Models.IsEmpty() &&
            State.UnplacedModelCount == 14 && Attempts.Num() == (bViewerB ? 2 : 0) &&
            (bViewerB ? (State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
                State.ScoutUnitOffer && State.Options.Num() == 1 && State.HasAvailableOption(DeployId) &&
                FString(Prompt->Title) == TEXT("Choose a unit to deploy")) :
                (State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
                NoActions(State) && FString(Prompt->Title) == TEXT("Waiting for a decision"))) &&
            !Attempts.ContainsByPredicate([](const auto& Item) { return Item.bMutation || Item.bAdministrator; }));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutRoute495Test,
    "Warhammer.LiveCore.Unit.Profile.ScoutRoute495", CreationFlags)
bool FLiveCoreScoutRoute495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    const FString Initial = DeploymentProjection(Control, true, 6, ESetupView::Deployment);
    const FString Placement = DeploymentProjection(Control, true, 10, ESetupView::Placement);
    Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
    if (!TestTrue(TEXT("Open as B at the first unit choice"), Access::Respond(Client.Get(), 200,
        Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) && Access::Respond(Client.Get(), 200, Initial) &&
        State.ScoutUnitOffer && State.Options.Num() == 1 && State.HasAvailableOption(DeployId))) { return false; }
    const auto Prior = State.ScoutUnitOffer;
    Client->Refresh();
    if (!TestTrue(TEXT("Refresh retires selection controls"), NoActions(State) &&
        Access::Respond(Client.Get(), 200, Initial) && State.ScoutUnitOffer && State.ScoutUnitOffer != Prior)) { return false; }
    const auto Fresh = State;
    Attempts.Reset();
    State.ScoutUnitOffer = Prior;
    Client->SubmitOption(DeployId);
    State = Fresh;
    State.Options[0].Label = TEXT("Changed");
    Client->SubmitOption(DeployId);
    State = Fresh;
    Client->SubmitOption(TEXT("submit_parameterized_payload"));
    if (!TestTrue(TEXT("Blocked stale, altered or synthetic option"), Attempts.IsEmpty())) { return false; }
    Client->SubmitOption(DeployId);
    Client->SubmitOption(DeployId);
    Wire::FCommandEnvelope SelectionCommand;
    Wire::FReadError Error;
    const FString SelectionBody = Access::PendingBody(Client.Get());
    if (!TestTrue(TEXT("Select exactly once using B's finite command"),
        NoActions(State) && Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
        Wire::ReadCommandEnvelope(SelectionBody, SelectionCommand, Error, Wire::EWireProfile::Contract49) &&
        SelectionCommand.ExpectedSessionRevision == 6 && SelectionCommand.RequestId && *SelectionCommand.RequestId == DeployRequest &&
        SelectionCommand.SubmissionKind == TEXT("finite_option") &&
        SelectionCommand.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")) == DeployId)) { return false; }
    const FString Selected = ScoutReceipt(Control, SelectionCommand.CommandId, false, 10);
    if (!TestTrue(TEXT("Alias reuse cannot unlock the placement"),
        Access::Respond(Client.Get(), 200, Selected.Replace(PlaceRequest, DeployRequest)) && State.bUnknown &&
        State.bCanReconcile && NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
    Client->ReconcileUnknown();
    if (!TestTrue(TEXT("Reconcile the exact selection and obtain the separate placement"), Attempts.Num() == 2 &&
        Access::PendingBody(Client.Get()).Equals(SelectionBody, ESearchCase::CaseSensitive) &&
        Access::Respond(Client.Get(), 200, Selected) && Attempts.Num() == 3 && !Attempts.Last().bMutation &&
        Access::Respond(Client.Get(), 200, Placement) && State.Deployment && State.Deployment->ScoutDelivery &&
        State.Deployment->Members.Num() == 5 && State.RequestId == PlaceRequest && State.AcceptedActionCount == 1 &&
        State.Options.IsEmpty() && !State.ScoutUnitOffer && State.Models.IsEmpty())) { return false; }
    auto Old = *State.Deployment;
    FDeploymentAim Aim;
    TArray<FDeploymentRow> Rows;
    for (const auto& Member : Old.Members)
    {
        auto& Row = Rows.AddDefaulted_GetRef();
        Row.ModelId = Member.ModelId;
        Row.X = TEXT("3"); Row.Y = FString::FromInt(Rows.Num() * 2); Row.Facing = TEXT("180");
    }
    Rows[0].X.Reset();
    FDeploymentDraft Draft;
    if (!TestTrue(TEXT("Pick one row, review, edit and preserve facing"), !Draft.Review(Old, Rows) &&
        Aim.Arm(State, 0) && Aim.Apply(State, FVector2D(3, 2), Rows) && !Aim.Apply(State, FVector2D(9, 9), Rows) &&
        Rows[0].X == TEXT("3.000") && Rows[0].Facing == TEXT("180") && Rows[1].Y == TEXT("4") &&
        Draft.Review(Old, Rows) && Draft.Poses.Num() == 5)) { return false; }
    Draft.Edit();
    Rows.Last().Y = TEXT("45");
    if (!TestTrue(TEXT("Core alone validates the five reviewed positions"), Draft.Review(Old, Rows))) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("Same-revision refresh requires a new review"), Access::Respond(Client.Get(), 200, Placement) &&
        State.Deployment && State.Deployment->Matches(Old) && !Client->SubmitDeployment(Old, Draft.Poses))) { return false; }
    Draft.OnSessionChanged(State);
    const auto Current = *State.Deployment;
    Attempts.Reset();
    if (!TestTrue(TEXT("Re-enter this delivery"), Draft.Rows.IsEmpty() && Draft.Review(Current, Rows))) { return false; }
    for (const TCHAR* Profile : {TEXT("-WarhammerCoreVersion=49.3.0"), TEXT("-WarhammerCoreVersion=49.4.0")})
    {
        auto Earlier = MakeShared<FLiveCoreSession>(Profile);
        Access::HoldRequests(Earlier.Get(), Attempts);
        Access::MutableState(Earlier.Get()) = State;
        TestFalse(TEXT("Earlier profiles cannot reuse a 49.5 deployment"), Earlier->SubmitDeployment(Current, Draft.Poses));
    }
    auto Changed = Current;
    Changed.ProposalDigest += TEXT("-other");
    TestFalse(TEXT("A changed proposal cannot dispatch"), Client->SubmitDeployment(Changed, Draft.Poses));
    auto Invalid = Current;
    Invalid.Action = ELiveCoreGroundAction::ScoutMove;
    auto Partial = Draft.Poses;
    Partial.Pop();
    if (!TestTrue(TEXT("No movement, partial submission or alternative variant"),
        !Client->SubmitDeployment(Invalid, Draft.Poses) && !Client->SubmitDeployment(Current, Partial) &&
        !Client->SubmitDeployment(Current, Draft.Poses, ELiveCorePlacementChoice::DeepStrike) && Attempts.IsEmpty())) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    if (!TestTrue(TEXT("Post all five once"), Client->SubmitDeployment(Current, Draft.Poses) && NoActions(State) &&
        !Client->SubmitDeployment(Current, Draft.Poses) && Attempts.Num() == 1)) { return false; }
    const FString Body = Access::PendingBody(Client.Get());
    Wire::FCommandEnvelope First;
    if (!TestTrue(TEXT("One player placement command"), !Attempts[0].bAdministrator &&
        Wire::ReadCommandEnvelope(Body, First, Error, Wire::EWireProfile::Contract49) &&
        First.RequestId && *First.RequestId == PlaceRequest && First.ExpectedSessionRevision == 10 &&
        First.SubmissionKind == TEXT("parameterized_payload"))) { return false; }
    const auto Payload = First.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Sent = Payload->GetArrayField(TEXT("model_placements"));
    if (!TestTrue(TEXT("The complete proposal uses the current actor, context and alias"), Sent.Num() == 5 &&
        Payload->GetStringField(TEXT("proposal_request_id")) == PlaceRequest &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("deployment_placement") &&
        Payload->GetStringField(TEXT("ruleset_descriptor_hash")) == Rules &&
        Payload->GetStringField(TEXT("player_id")) == TEXT("player-b") &&
        !Payload->GetObjectField(TEXT("context"))->GetBoolField(TEXT("is_attached_rules_unit")))) { return false; }
    for (int32 Index = 0; Index < Sent.Num(); ++Index)
    {
        const auto Item = Sent[Index]->AsObject();
        TestTrue(TEXT("Issued order and actor"), Item->GetStringField(TEXT("model_instance_id")) == Rows[Index].ModelId &&
            Item->GetStringField(TEXT("army_id")) == TEXT("army-beta") && Item->GetStringField(TEXT("player_id")) == TEXT("player-b"));
    }
    const FString Rejected = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
        "error":{"code":"proposal_invalid","message":"Submitted proposal was invalid."}})");
    if (!TestTrue(TEXT("Bare 422 locks mutations and keeps the draft private"), Access::Respond(Client.Get(), 422, Rejected) &&
        NoActions(State) && State.bUnknown && State.bCanReconcile && !Client->CanBeginPlayerHandoff() &&
        !State.bLastCommandHasOutcome && !Client->CanRefresh())) { return false; }
    Draft.OnSessionChanged(State);
    Client->ReconcileUnknown();
    if (!TestTrue(TEXT("Identical explicit replay and matching authenticated GET restore only editing"), Attempts.Num() == 2 &&
        Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive) && Access::Respond(Client.Get(), 422, Rejected) &&
        Attempts.Num() == 3 && !Attempts.Last().bMutation && Access::Respond(Client.Get(), 200, Placement) &&
        State.Deployment && State.Deployment->Matches(Current) && !State.bUnknown && !State.bLastCommandHasOutcome &&
        !Client->SubmitDeployment(Current, Draft.Poses))) { return false; }
    Draft.OnSessionChanged(State);
    if (!TestTrue(TEXT("All five rows are editable again"), Draft.Stage == FDeploymentDraft::EStage::Editing &&
        Draft.Rows.Num() == 5 && Draft.Rows.Last().Y == TEXT("45"))) { return false; }
    Rows = Draft.Rows;
    Rows.Last().Y = TEXT("10");
    Wire::FCommandEnvelope Corrected;
    if (!TestTrue(TEXT("Confirm again from the newly verified offer"), Draft.Review(*State.Deployment, Rows) &&
        Client->SubmitDeployment(*Draft.Offer, Draft.Poses) && Attempts.Num() == 4 &&
        Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Corrected, Error, Wire::EWireProfile::Contract49) &&
        Corrected.CommandId != First.CommandId && Access::Respond(Client.Get(), 200, ScoutReceipt(Control, Corrected.CommandId, true, 19)) &&
        Attempts.Num() == 5 && !Attempts.Last().bMutation && NoActions(State))) { return false; }
    const auto Stop = [&](bool bViewerB)
    {
        const int32 Before = Attempts.Num();
        const int32 Revision = bViewerB ? 19 : 31;
        const FString Final = DeploymentProjection(Control, bViewerB, Revision, ESetupView::Placed);
        const auto Matches = [&]()
        {
            return bViewerB ? NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::ScoutDeployed :
                State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.ScoutUnitOffer &&
                State.Options.Num() == 2 && State.HasAvailableOption(AScoutId) && State.HasAvailableOption(ADeepId);
        };
        if (!Access::Respond(Client.Get(), 200, Final) || State.Models.Num() != 5 || State.UnplacedModelCount != 9 ||
            State.AcceptedActionCount != (bViewerB ? 2 : 0) || State.bLastCommandHasOutcome != bViewerB || !Matches()) { return false; }
        if (bViewerB) { Client->SubmitOption(AScoutId); }
        Client->SubmitOption(DeployId);
        if (Client->SubmitDeployment(*Draft.Offer, Draft.Poses) || Attempts.Num() != Before) { return false; }
        Client->Refresh();
        const bool bRead = Attempts.Num() == Before + 1 && !Attempts.Last().bMutation && State.Models.IsEmpty() &&
            Access::Respond(Client.Get(), 200, Final);
        const auto Prompt = State.SetupPrompt(true, false);
        return bRead && Matches() && State.Models.Num() == 5 && State.ProjectionRevision == Revision &&
            Prompt && FString(Prompt->Title) == (bViewerB ? TEXT("Scouts deployed") : TEXT("Choose a unit to deploy"));
    };
    if (!TestTrue(TEXT("B sees five authoritative Scouts and no further action"), Stop(true))) { return false; }
    if (!TestTrue(TEXT("Handoff clears B's receipt and models"), Client->BeginPlayerHandoff() && NoActions(State) &&
        State.Models.IsEmpty() && State.bHandoffPending && !State.bLastCommandHasOutcome)) { return false; }
    Client->ContinuePlayerHandoff();
    TestTrue(TEXT("A sees two choices on an independent projection"), Access::Respond(Client.Get(), 200, Identity(Control.Active)) && Stop(false));
    if (!TestTrue(TEXT("Return to B privately"), Client->BeginPlayerHandoff())) { return false; }
    for (const auto Step : {ESetupView::Deployment, ESetupView::Placement})
    {
        Attempts.Reset();
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B must not receive an already accepted selection or placement"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, true, 19, Step)) &&
            State.bHandoffPending && State.Error.Contains(TEXT("previously accepted deployment request")) &&
            NoActions(State) && State.Models.IsEmpty())) { return false; }
        Client->SubmitOption(DeployId);
        TestTrue(TEXT("An accepted Scout action cannot be sent on handback"), Attempts.Num() == 2 &&
            !Client->SubmitDeployment(*Draft.Offer, Draft.Poses) && Access::PendingBody(Client.Get()).IsEmpty());
    }
    Client->Shutdown();
    TestTrue(TEXT("Shutdown retires the board"), NoActions(State) && State.Models.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutBoundary495Test,
    "Warhammer.LiveCore.Unit.Profile.ScoutBoundary495", CreationFlags)
bool FLiveCoreScoutBoundary495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (bool bViewerB : {false, true})
    {
        for (const auto Step : {ESetupView::NoReserve, ESetupView::BothReserved, ESetupView::Placement,
            ESetupView::PlaceAScouts, ESetupView::PlaceADeep, ESetupView::LastScouts, ESetupView::LastDeep})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            const auto& State = Client->GetState();
            const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
            Client->OpenExistingSession(Endpoint, Control.Id, Viewer);
            if (!TestTrue(TEXT("Read the current public boundary"), Access::Respond(Client.Get(), 200,
                Identity(Control.Active).Replace(TEXT("player-a"), Viewer)) &&
                Access::Respond(Client.Get(), 200, DeploymentProjection(Control, bViewerB, 12, Step)) && State.Error.IsEmpty()))
            { return false; }
            Client->SubmitOption(DeployId);
            Client->SubmitOption(TEXT("submit_parameterized_payload"));
            if (Step == ESetupView::NoReserve || Step == ESetupView::BothReserved)
            {
                TestTrue(TEXT("Other formation outcomes stay read-only"), Attempts.Num() == 2 &&
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::BattleFormationsComplete && NoActions(State));
                continue;
            }
            const bool bDeep = Step == ESetupView::PlaceADeep || Step == ESetupView::LastDeep;
            const int32 OnTable = LastPlacement(Step) ? (bDeep ? 10 : 8) : AfterB(Step) ? 5 : 0;
            TestTrue(TEXT("The earlier groups remain visible during A's placement"),
                State.Models.Num() == OnTable && State.UnplacedModelCount == 14 - OnTable);
            if (bViewerB == (Step == ESetupView::Placement))
            {
                TestTrue(TEXT("Only the requesting player can reopen the deployment editor"), Attempts.Num() == 2 &&
                    State.Deployment && State.Deployment->ScoutDelivery && State.Options.IsEmpty() &&
                    State.Deployment->Members.Num() == (bDeep ? 3 : 5));
            }
            else
            {
                TestTrue(TEXT("Other player has no editor, options or aliases"), Attempts.Num() == 2 &&
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && NoActions(State));
            }
        }
    }
    const FString SelectionView = DeploymentProjection(Control, true, 6, ESetupView::Deployment);
    const FString Placement = DeploymentProjection(Control, true, 10, ESetupView::Placement);
    // Direct reopen, like returning to B after a handoff, has no previous
    // selection receipt. A failed verification must never permit a third POST.
    enum class ERecovery { Match, NewHash, ChangedView, ReadFailed, ParseFailed, NewDiagnostic };
    for (const auto Case : {ERecovery::Match, ERecovery::NewHash, ERecovery::ChangedView,
        ERecovery::ReadFailed, ERecovery::ParseFailed, ERecovery::NewDiagnostic})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        if (!TestTrue(TEXT("Reopen B at a placement without a selection receipt"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) &&
            Access::Respond(Client.Get(), 200, Placement) && State.Deployment && State.Deployment->Members.Num() == 5))
        { return false; }
        const auto Offer = *State.Deployment;
        TArray<Warhammer::LiveCore::FDeploymentRow> Rows;
        for (const auto& Member : Offer.Members)
        {
            auto& Row = Rows.AddDefaulted_GetRef();
            Row.ModelId = Member.ModelId;
            Row.X = TEXT("3"); Row.Y = FString::FromInt(Rows.Num() * 2); Row.Facing = TEXT("180");
        }
        Rows.Last().Y = TEXT("45");
        Warhammer::LiveCore::FDeploymentDraft Draft;
        Attempts.Reset();
        if (!TestTrue(TEXT("Send one reviewed placement"), Draft.Review(Offer, Rows) &&
            Client->SubmitDeployment(Offer, Draft.Poses) && Attempts.Num() == 1)) { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        const FString Rejected = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
            "error":{"code":"proposal_invalid","message":"Submitted proposal was invalid."}})");
        if (!TestTrue(TEXT("One unbound rejection permits explicit reconciliation"),
            Access::Respond(Client.Get(), 422, Rejected) && State.bUnknown && State.bCanReconcile)) { return false; }
        Client->ReconcileUnknown();
        const bool bChanged = Case == ERecovery::NewDiagnostic;
        if (!TestTrue(TEXT("One exact replay consumes the placement recovery attempt"),
            Attempts.Num() == 2 && Attempts.Last().bMutation && !State.bCanReconcile &&
            Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive) &&
            Access::Respond(Client.Get(), 422, bChanged ? Rejected.Replace(TEXT("invalid."), TEXT("different.")) : Rejected)))
        { return false; }
        if (!bChanged)
        {
            FString Response = Placement;
            if (Case == ERecovery::NewHash) { Response.ReplaceInline(Hash, Rules, ESearchCase::CaseSensitive); }
            if (Case == ERecovery::ChangedView)
            { Response.ReplaceInline(TEXT("bring_it_down"), TEXT("assassination"), ESearchCase::CaseSensitive); }
            if (Case == ERecovery::ParseFailed) { Response = TEXT("{"); }
            if (!TestTrue(TEXT("Only a matching diagnostic authorizes a single verification GET"),
                Attempts.Num() == 3 && !Attempts.Last().bMutation && !State.bCanReconcile &&
                Access::Respond(Client.Get(), Case == ERecovery::ReadFailed ? 503 : 200, Response))) { return false; }
        }
        Client->ReconcileUnknown();
        if (Case == ERecovery::Match)
        {
            TestTrue(TEXT("An unchanged reopen allows only a fresh placement review"), Attempts.Num() == 3 &&
                !State.bUnknown && !State.bCanReconcile && State.Deployment && State.Deployment->Matches(Offer) &&
                !Client->SubmitDeployment(Offer, Draft.Poses) && Access::PendingBody(Client.Get()).IsEmpty());
            continue;
        }
        Client->Refresh();
        TestTrue(TEXT("Failed recovery retains the command without another POST or restored editor"),
            State.bUnknown && !State.bCanReconcile && !State.bBusy && !State.Error.IsEmpty() &&
            !Client->CanBeginPlayerHandoff() && !Client->SubmitDeployment(Offer, Draft.Poses) && NoActions(State) &&
            Attempts.Num() == (bChanged ? 2 : 3) &&
            Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive));
    }
    for (const FString& Changed : {
        Placement.Replace(DeployRequest, BRequest),
        Placement.Replace(Hash, Rules),
        Placement.Replace(TEXT(R"("radius_inches":0.63)"), TEXT(R"("radius_inches":0.6)")),
        Placement.Replace(TEXT(R"("army-beta:scout-redeploy-unit:4","army-beta:scout-redeploy-unit:5")"),
            TEXT(R"("army-beta:scout-redeploy-unit:5","army-beta:scout-redeploy-unit:4")"))})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        if (!TestTrue(TEXT("Open before selection"), Access::Respond(Client.Get(), 200,
            Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) &&
            Access::Respond(Client.Get(), 200, SelectionView) && State.ScoutUnitOffer)) { return false; }
        Client->SubmitOption(DeployId);
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        if (!TestTrue(TEXT("Accept selection against a matching receipt"),
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) &&
            Access::Respond(Client.Get(), 200, ScoutReceipt(Control, Command.CommandId, false, 10)))) { return false; }
        if (!TestTrue(TEXT("A different selection source, hash, board or order cannot become editable"),
            Changed != Placement && Access::Respond(Client.Get(), 200, Changed) && NoActions(State) &&
            !State.Error.IsEmpty() && State.bLastCommandAccepted && State.AcceptedActionCount == 1 &&
            !Client->CanBeginPlayerHandoff() && !State.bCanReconcile))
        { return false; }
        Client->SubmitOption(DeployId);
        Client->ReconcileUnknown();
        Client->Refresh();
        TestTrue(TEXT("A failed GET never replays the selection"), Attempts.Num() == 5 && !Attempts.Last().bMutation &&
            Access::Respond(Client.Get(), 200, Placement) && State.Deployment && State.AcceptedActionCount == 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePlacementHandback495Test,
    "Warhammer.LiveCore.Unit.Profile.PlacementHandback495", CreationFlags)
bool FLiveCorePlacementHandback495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (bool bDeep : {false, true})
    {
        const auto Step = bDeep ? ESetupView::PlaceADeep : ESetupView::PlaceAScouts;
        const auto Other = bDeep ? ESetupView::PlaceAScouts : ESetupView::PlaceADeep;
        const auto Placement = DeploymentProjection(Control, false, 34, Step);
        const auto Swapped = DeploymentProjection(Control, false, 34, Other);
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
        if (!TestTrue(TEXT("A starts with both issued units"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active)) &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, false, 30, ESetupView::Placed)) &&
            State.Options.Num() == 2)) { return false; }
        Client->SubmitOption(bDeep ? ADeepId : AScoutId);
        Wire::FCommandEnvelope Choice;
        Wire::FReadError Error;
        if (!TestTrue(TEXT("Verify A's selected group before switching viewers"),
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Choice, Error, Wire::EWireProfile::Contract49) &&
            Access::Respond(Client.Get(), 200, ScoutReceipt(Control, Choice.CommandId, false, 34, true)) &&
            Access::Respond(Client.Get(), 200, Placement) && State.Deployment && State.bLastCommandAccepted))
        { return false; }
        const auto Original = *State.Deployment;
        Attempts.Reset();
        if (!TestTrue(TEXT("Hide selection receipt and rows"), Client->BeginPlayerHandoff() &&
            NoActions(State) && !State.bLastCommandHasOutcome && State.Models.IsEmpty())) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B waits at B's own revision"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, true, 20, Step)) &&
            !State.bHandoffPending && State.Error.IsEmpty() && NoActions(State) && State.Models.Num() == 5 &&
            !State.bLastCommandHasOutcome && State.ProjectionRevision == 20 && Client->BeginPlayerHandoff()))
        { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("The same alias, revision and hash cannot substitute the other group"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active)) && Access::Respond(Client.Get(), 200, Swapped) &&
            State.bHandoffPending && State.Error.Contains(TEXT("pending placement differs")) && NoActions(State) &&
            State.Models.IsEmpty() && !State.bLastCommandHasOutcome)) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("A can recover exactly the original group without the old editor or receipt"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active)) && Access::Respond(Client.Get(), 200, Placement) &&
            !State.bHandoffPending && State.Error.IsEmpty() && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
            State.Deployment && State.Deployment->Matches(Original) && State.Deployment->ScoutDelivery != Original.ScoutDelivery))
        { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("A subsequent refresh cannot change this selection either"),
            Access::Respond(Client.Get(), 200, Swapped) && !State.Error.IsEmpty() && NoActions(State) && State.Models.IsEmpty() &&
            Attempts.Num() == 7 && !Attempts.ContainsByPredicate([](const auto& Request) { return Request.bMutation; })))
        { return false; }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFirstADeployment495Test,
    "Warhammer.LiveCore.Unit.Profile.FirstADeployment495", CreationFlags)
bool FLiveCoreFirstADeployment495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (bool bDeep : {false, true})
    {
        const auto Step = bDeep ? ESetupView::PlaceADeep : ESetupView::PlaceAScouts;
        const auto Other = bDeep ? ESetupView::PlaceAScouts : ESetupView::PlaceADeep;
        const auto Done = bDeep ? ESetupView::AfterADeep : ESetupView::AfterAScouts;
        const int32 Count = bDeep ? 3 : 5;
        const TCHAR* Id = bDeep ? ADeepId : AScoutId;
        const TCHAR* Unit = bDeep ? TEXT("army-alpha:deep-strike-unit") : TEXT("army-alpha:scout-redeploy-unit");
        const FString Initial = DeploymentProjection(Control, false, 30, ESetupView::Placed);
        const FString Placement = DeploymentProjection(Control, false, 34, Step);
        const FString Final = DeploymentProjection(Control, false, 42, Done);
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
        if (!TestTrue(TEXT("Two issued rows, five opposing models"), Access::Respond(Client.Get(), 200, Identity(Control.Active)) &&
            Access::Respond(Client.Get(), 200, Initial) && State.ScoutUnitOffer && State.RequestId == NextUnit &&
            State.Options.Num() == 2 && State.Options[0].Id == ADeepId && State.Options[1].Id == AScoutId &&
            State.Models.Num() == 5 && State.UnplacedModelCount == 9)) { return false; }
        const auto Previous = State.ScoutUnitOffer;
        Client->Refresh();
        if (!TestTrue(TEXT("A fresh delivery retires the old controls and board"), NoActions(State) && State.Models.IsEmpty() &&
            Access::Respond(Client.Get(), 200, Initial) && State.ScoutUnitOffer && State.ScoutUnitOffer != Previous &&
            State.Options.Num() == 2 && State.Models.Num() == 5)) { return false; }
        const auto Current = State;
        Attempts.Reset();
        State.ScoutUnitOffer = Previous;
        Client->SubmitOption(Id);
        State = Current;
        State.Options.Swap(0, 1);
        Client->SubmitOption(Id);
        State = Current;
        State.Models[0].PositionInches.X += 1;
        Client->SubmitOption(Id);
        State = Current;
        Client->SubmitOption(TEXT("deploy:army-alpha:strategic-reserve-unit"));
        Client->SubmitOption(DeployId);
        if (!TestTrue(TEXT("No stale, reordered, changed-board or unissued command"), Attempts.IsEmpty())) { return false; }
        Client->SubmitOption(Id);
        Client->SubmitOption(Id);
        Wire::FCommandEnvelope Selected;
        Wire::FReadError Error;
        if (!TestTrue(TEXT("A submits only the selected option"), Attempts.Num() == 1 && !Attempts[0].bAdministrator &&
            Attempts[0].bMutation && NoActions(State) && State.Models.IsEmpty() &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Selected, Error, Wire::EWireProfile::Contract49) &&
            Selected.RequestId && *Selected.RequestId == NextUnit && Selected.ExpectedSessionRevision == 30 &&
            Selected.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")) == Id &&
            Access::Respond(Client.Get(), 200, ScoutReceipt(Control, Selected.CommandId, false, 34, true)))) { return false; }
        if (!TestTrue(TEXT("A valid but unselected unit cannot open the editor"),
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, false, 34, Other)) && !State.Error.IsEmpty() &&
            NoActions(State) && State.bLastCommandAccepted && !Client->CanBeginPlayerHandoff())) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("Refresh recovers only the selected ordinary setup proposal"),
            Access::Respond(Client.Get(), 200, Placement) && State.Deployment && State.Deployment->ScoutDelivery &&
            State.Deployment->Action == ELiveCoreGroundAction::Deployment && State.RequestId == APlace &&
            State.Deployment->UnitId == Unit && State.Deployment->Members.Num() == Count &&
            State.AcceptedActionCount == 1 && State.Models.Num() == 5 && State.Options.IsEmpty() && !State.ScoutUnitOffer))
        { return false; }
        const auto Old = *State.Deployment;
        TArray<FDeploymentRow> Rows;
        for (const auto& Member : Old.Members)
        {
            auto& Row = Rows.AddDefaulted_GetRef();
            Row.ModelId = Member.ModelId;
            Row.X = bDeep ? TEXT("4") : TEXT("2"); Row.Y = FString::FromInt(48 + Rows.Num() * 2); Row.Facing = TEXT("0");
        }
        FDeploymentDraft Draft;
        if (!TestTrue(TEXT("Review all selected members"), Draft.Review(Old, Rows) && Draft.Poses.Num() == Count)) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("Same-value refresh invalidates the first review"),
            Access::Respond(Client.Get(), 200, Placement) && State.Deployment && State.Deployment->Matches(Old) &&
            !Client->SubmitDeployment(Old, Draft.Poses))) { return false; }
        Draft.OnSessionChanged(State);
        if (!TestTrue(TEXT("Review the new delivery"), Draft.Rows.IsEmpty() && Draft.Review(*State.Deployment, Rows)))
        { return false; }
        const auto Offer = *Draft.Offer;
        const auto Poses = Draft.Poses;
        auto Reordered = Poses;
        Reordered.Swap(0, 1);
        Attempts.Reset();
        if (!TestTrue(TEXT("No arrival method or reordered poses"),
            !Client->SubmitDeployment(Offer, Poses, ELiveCorePlacementChoice::DeepStrike) &&
            !Client->SubmitDeployment(Offer, Reordered) && Attempts.IsEmpty())) { return false; }
        if (!TestTrue(TEXT("One confirmation under A's current request"), Client->SubmitDeployment(Offer, Poses) &&
            !Client->SubmitDeployment(Offer, Poses) && NoActions(State) && State.Models.IsEmpty() &&
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator)) { return false; }
        const auto Body = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Posted;
        if (!TestTrue(TEXT("New command and all reviewed positions"),
            Wire::ReadCommandEnvelope(Body, Posted, Error, Wire::EWireProfile::Contract49) &&
            Posted.RequestId && *Posted.RequestId == APlace && Posted.ExpectedSessionRevision == 34 &&
            Posted.CommandId != Selected.CommandId && Posted.SubmissionKind == TEXT("parameterized_payload") &&
            Body.Equals(LiveCoreProtocol::MakeDeploymentCommand(Offer, Posted.CommandId, Poses), ESearchCase::CaseSensitive)))
        { return false; }
        const auto Payload = Posted.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto& Sent = Payload->GetArrayField(TEXT("model_placements"));
        if (!TestTrue(TEXT("A's ordinary deployment has the right group size"), Sent.Num() == Count &&
            Payload->GetStringField(TEXT("proposal_kind")) == TEXT("deployment_placement") &&
            Payload->GetStringField(TEXT("unit_instance_id")) == Unit &&
            Payload->GetStringField(TEXT("player_id")) == TEXT("player-a"))) { return false; }
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const auto Member = Sent[Index]->AsObject();
            TestTrue(TEXT("A's issued member order"), Member->GetStringField(TEXT("model_instance_id")) == Rows[Index].ModelId &&
                Member->GetStringField(TEXT("army_id")) == TEXT("army-alpha"));
        }
        const auto Receipt = ScoutReceipt(Control, Posted.CommandId, true, 42, true);
        if (!TestTrue(TEXT("A reused alias leaves the command unresolved"),
            Access::Respond(Client.Get(), 200, Receipt.Replace(LastUnit, APlace)) &&
            State.bUnknown && State.bCanReconcile && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff())) { return false; }
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("Exact replay and one follow-up GET"), Attempts.Num() == 2 &&
            Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive) &&
            Access::Respond(Client.Get(), 200, Receipt) && Attempts.Num() == 3 && !Attempts.Last().bMutation)) { return false; }
        const FString Rotated = Final.Replace(TEXT(R"("facing_degrees":0)"), TEXT(R"("facing_degrees":90)"));
        if (!TestTrue(TEXT("Even with the correct positions, a changed facing cannot verify the receipt"),
            Rotated != Final && Access::Respond(Client.Get(), 200, Rotated) && State.bLastCommandAccepted &&
            !State.Error.IsEmpty() && NoActions(State) && State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff()))
        { return false; }
        Client->Refresh();
        for (const auto& Changed : {Final.Replace(TEXT(R"("x_inches":3,"y_inches":2)"), TEXT(R"("x_inches":4,"y_inches":2)")),
            Final.Replace(TEXT(R"("y_inches":50,"z_inches":0)"), TEXT(R"("y_inches":49,"z_inches":0)"))})
        {
            if (!TestTrue(TEXT("Neither B's old nor A's new poses may drift"),
                Changed != Final && Access::Respond(Client.Get(), 200, Changed) && State.bLastCommandAccepted &&
                !State.Error.IsEmpty() && NoActions(State) && State.Models.IsEmpty() && !State.bCanReconcile &&
                !Client->CanBeginPlayerHandoff())) { return false; }
            Client->Refresh();
        }
        const auto Remaining = [&](bool bViewerB, const FString& Projection)
        {
            if (!Access::Respond(Client.Get(), 200, Projection) || !State.Error.IsEmpty() || State.Deployment ||
                State.Models.Num() != Count + 5 || State.UnplacedModelCount != 9 - Count ||
                State.AcceptedActionCount != (bViewerB ? 0 : 2) || State.bLastCommandHasOutcome == bViewerB) { return false; }
            const int32 Before = Attempts.Num();
            Client->SubmitOption(Id);
            const TCHAR* LastId = bDeep ? AScoutId : ADeepId;
            if (bViewerB) { Client->SubmitOption(LastId); }
            const auto Prompt = State.SetupPrompt(true, false);
            if (Client->SubmitDeployment(Offer, Poses) || Attempts.Num() != Before || !Prompt) { return false; }
            return bViewerB ? NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FirstADeployed &&
                FString(Prompt->Title) == TEXT("Player A deployed one unit") :
                State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.ScoutUnitOffer &&
                State.RequestId == LastUnit && State.Options.Num() == 1 && State.HasAvailableOption(LastId) &&
                FString(Prompt->Title) == TEXT("Choose a unit to deploy");
        };
        if (!TestTrue(TEXT("A can explicitly select only the remaining unit"), Remaining(false, Final))) { return false; }
        if (!TestTrue(TEXT("Handoff clears all rows, tokens and command details"), Client->BeginPlayerHandoff() &&
            NoActions(State) && State.Models.IsEmpty() && !State.bLastCommandHasOutcome)) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B sees the read-only board at B's own revision"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) &&
            Remaining(true, DeploymentProjection(Control, true, 20, Done)) && State.ProjectionRevision == 20)) { return false; }
        Client->Shutdown();
        TestTrue(TEXT("No retained public tokens"), State.Models.IsEmpty() && NoActions(State));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondADeployment495Test,
    "Warhammer.LiveCore.Unit.Profile.SecondADeployment495", CreationFlags)
bool FLiveCoreSecondADeployment495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (bool bDeepLast : {false, true})
    {
        const auto FirstStep = bDeepLast ? ESetupView::PlaceAScouts : ESetupView::PlaceADeep;
        const auto RemainingStep = bDeepLast ? ESetupView::AfterAScouts : ESetupView::AfterADeep;
        const auto LastStep = bDeepLast ? ESetupView::LastDeep : ESetupView::LastScouts;
        const TCHAR* Choice = bDeepLast ? ADeepId : AScoutId;
        const TCHAR* Unit = bDeepLast ? TEXT("army-alpha:deep-strike-unit") : TEXT("army-alpha:scout-redeploy-unit");
        const int32 Count = bDeepLast ? 3 : 5;
        const FString Remaining = DeploymentProjection(Control, false, 42, RemainingStep);
        const FString Placement = DeploymentProjection(Control, false, 46, LastStep);
        const FString Final = DeploymentProjection(Control, false, 51, ESetupView::Redeploy);
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        FDeploymentDraft Draft;
        const auto Review = [&](bool bDeep)
        {
            if (!State.Deployment || !State.Deployment->ScoutDelivery || State.Deployment->ArrivalMethods ||
                State.Deployment->Action != ELiveCoreGroundAction::Deployment ||
                State.Deployment->Members.Num() != (bDeep ? 3 : 5)) { return false; }
            TArray<FDeploymentRow> Rows;
            for (const auto& Member : State.Deployment->Members)
            {
                Rows.Add(FDeploymentRow{Member.ModelId, bDeep ? TEXT("4") : TEXT("2"),
                    FString::FromInt(50 + 2 * Rows.Num()), TEXT("0")});
            }
            return Draft.Review(*State.Deployment, Rows) && Draft.Offer &&
                Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered;
        };
        // Begin at A's first editor. The next selection must work even when the
        // same client retains that placement's checkpoint through a refresh.
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
        Wire::FCommandEnvelope First, Selected, Posted;
        Wire::FReadError Error;
        if (!TestTrue(TEXT("Accept the first placement and deliver exactly one remaining row"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active)) &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, false, 34, FirstStep)) &&
            Review(!bDeepLast) && Client->SubmitDeployment(*Draft.Offer, Draft.Poses) &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), First, Error, Wire::EWireProfile::Contract49) &&
            Access::Respond(Client.Get(), 200, ScoutReceipt(Control, First.CommandId, true, 42, true)) &&
            Access::Respond(Client.Get(), 200, Remaining) && State.ScoutUnitOffer && State.RequestId == LastUnit &&
            State.Options.Num() == 1 && State.HasAvailableOption(Choice) && State.Models.Num() == 13 - Count)) { return false; }
        const auto Previous = State.ScoutUnitOffer;
        Client->Refresh();
        if (!TestTrue(TEXT("Only the current one-row prompt is actionable"),
            Access::Respond(Client.Get(), 200, Remaining) && State.ScoutUnitOffer && State.ScoutUnitOffer != Previous &&
            State.Options.Num() == 1 && State.HasAvailableOption(Choice) && State.Models.Num() == 13 - Count)) { return false; }
        Attempts.Reset();
        const auto Current = State;
        State.ScoutUnitOffer = Previous;
        Client->SubmitOption(Choice);
        State = Current;
        State.Models[0].FacingDegrees += 1;
        Client->SubmitOption(Choice);
        State = Current;
        Client->SubmitOption(bDeepLast ? AScoutId : ADeepId);
        Client->SubmitOption(TEXT("deploy:army-alpha:strategic-reserve-unit"));
        if (!TestTrue(TEXT("Stale, changed-board and absent options cannot dispatch"), Attempts.IsEmpty())) { return false; }
        const FString OfferedId = State.Options[0].Id;
        Client->SubmitOption(OfferedId);
        Client->SubmitOption(OfferedId);
        if (!TestTrue(TEXT("One explicit finite decision for the remaining unit"), Attempts.Num() == 1 &&
            Attempts[0].bMutation && !Attempts[0].bAdministrator && NoActions(State) && State.Models.IsEmpty() &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Selected, Error, Wire::EWireProfile::Contract49) &&
            Selected.RequestId && *Selected.RequestId == LastUnit && Selected.ExpectedSessionRevision == 42 &&
            Selected.CommandId != First.CommandId && Selected.SubmissionKind == TEXT("finite_option") &&
            Selected.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")) == Choice &&
            Access::Respond(Client.Get(), 200, ScoutReceipt(Control, Selected.CommandId, false, 46, true, true))))
        { return false; }
        if (!TestTrue(TEXT("The previous unit selection cannot source this placement"),
            Access::Respond(Client.Get(), 200, Placement.Replace(LastUnit, NextUnit)) && !State.Error.IsEmpty() &&
            NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
        Client->Refresh();
        Draft = FDeploymentDraft();
        if (!TestTrue(TEXT("Review the current second group"), Access::Respond(Client.Get(), 200, Placement) &&
            State.Error.IsEmpty() && State.RequestId == LastPlace && State.Deployment && State.Deployment->UnitId == Unit &&
            State.AcceptedActionCount == 2 && State.Models.Num() == 13 - Count && Review(bDeepLast))) { return false; }
        const auto Old = *Draft.Offer;
        const auto OldPoses = Draft.Poses;
        Client->Refresh();
        Draft.OnSessionChanged(State);
        if (!TestTrue(TEXT("A refresh retires the review at the same revision"), !Draft.Offer && Draft.Rows.IsEmpty() &&
            Access::Respond(Client.Get(), 200, Placement) && State.Deployment && State.Deployment->Matches(Old) &&
            !Client->SubmitDeployment(Old, OldPoses) && Review(bDeepLast))) { return false; }
        const auto BeforePass = *Draft.Offer;
        const auto Pass = [&](bool bViewerB, int32 Revision, ESetupView Step)
        {
            if (!Client->BeginPlayerHandoff() || !NoActions(State) || !State.Models.IsEmpty() ||
                State.bLastCommandHasOutcome) { return false; }
            Draft.OnSessionChanged(State);
            Client->ContinuePlayerHandoff();
            const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
            return !Draft.Offer && Draft.Rows.IsEmpty() && Access::Respond(Client.Get(), 200,
                Identity(Control.Active).Replace(TEXT("player-a"), Viewer)) &&
                Access::Respond(Client.Get(), 200, DeploymentProjection(Control, bViewerB, Revision, Step)) &&
                State.Error.IsEmpty() && State.ViewerPlayerId == Viewer && State.ProjectionRevision == Revision &&
                State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome;
        };
        if (!TestTrue(TEXT("B sees only the earlier groups. Returning A needs a fresh review."),
            Pass(true, 22, LastStep) && NoActions(State) && State.Models.Num() == 13 - Count &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !Client->SubmitDeployment(BeforePass, OldPoses) &&
            Pass(false, 46, LastStep) && State.Deployment && State.Deployment->Matches(BeforePass) &&
            !Client->SubmitDeployment(BeforePass, OldPoses) && Review(bDeepLast))) { return false; }
        const auto Offer = *Draft.Offer;
        const auto Poses = Draft.Poses;
        auto Reordered = Poses;
        Reordered.Swap(0, 1);
        Attempts.Reset();
        if (!TestTrue(TEXT("Confirm the second group once in issued order as ordinary deployment"),
            !Client->SubmitDeployment(Offer, Poses, ELiveCorePlacementChoice::DeepStrike) &&
            !Client->SubmitDeployment(Offer, Poses, ELiveCorePlacementChoice::StrategicReserves) &&
            !Client->SubmitDeployment(Offer, Reordered) && Attempts.IsEmpty() && Client->SubmitDeployment(Offer, Poses) &&
            !Client->SubmitDeployment(Offer, Poses) && NoActions(State) && State.Models.IsEmpty() &&
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator)) { return false; }
        const auto Body = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("Current request, player revision and exact reviewed payload"),
            Wire::ReadCommandEnvelope(Body, Posted, Error, Wire::EWireProfile::Contract49) && Posted.RequestId &&
            *Posted.RequestId == LastPlace && Posted.ExpectedSessionRevision == 46 && Posted.CommandId != Selected.CommandId &&
            Posted.CommandId != First.CommandId && Posted.SubmissionKind == TEXT("parameterized_payload") &&
            Body.Equals(LiveCoreProtocol::MakeDeploymentCommand(Offer, Posted.CommandId, Poses), ESearchCase::CaseSensitive)))
        { return false; }
        const auto Receipt = ScoutReceipt(Control, Posted.CommandId, true, 51, true, true);
        if (!TestTrue(TEXT("Another deployment receipt cannot advance the last placement"),
            Access::Respond(Client.Get(), 200, Receipt.Replace(TEXT("select_redeploy_unit"), TEXT("select_deployment_unit"))) &&
            State.bUnknown && State.bCanReconcile && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh())) { return false; }
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("Only original command recovery"), Attempts.Num() == 2 &&
            Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive) &&
            Access::Respond(Client.Get(), 200, Receipt) && Attempts.Num() == 3 && !Attempts.Last().bMutation)) { return false; }
        for (const auto& Changed : {Final.Replace(RedeployRequest, LastPlace), Final.Replace(Hash, Rules),
            Final.Replace(TEXT(R"("x_inches":3,"y_inches":2)"), TEXT(R"("x_inches":2,"y_inches":2)")),
            Final.Replace(TEXT(R"("x_inches":2,"y_inches":50)"), TEXT(R"("x_inches":1,"y_inches":50)")),
            Final.Replace(TEXT(R"("x_inches":4,"y_inches":50)"), TEXT(R"("x_inches":5,"y_inches":50)"))})
        {
            if (!TestTrue(TEXT("A mismatched checkpoint or drift in any group blocks publication"),
                Changed != Final && Access::Respond(Client.Get(), 200, Changed) && State.bLastCommandAccepted &&
                !State.Error.IsEmpty() && NoActions(State) && State.Models.IsEmpty() && !State.bCanReconcile &&
                !Client->CanBeginPlayerHandoff())) { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("The last placement offers only A's current completion row"),
            Access::Respond(Client.Get(), 200, Final) && State.Error.IsEmpty() && State.ProjectionRevision == 51 &&
            State.AcceptedActionCount == 1 && State.bLastCommandAccepted && State.Models.Num() == 13 &&
            State.UnplacedModelCount == 1 && State.Phase == TEXT("setup / redeploy_units") &&
            State.RedeployOffer && State.RequestId == RedeployRequest && State.Options.Num() == 1 &&
            State.HasAvailableOption(PassId))) { return false; }
        Attempts.Reset();
        Client->SubmitOption(Choice);
        Client->SubmitOption(TEXT("redeploy:army-alpha:scout-redeploy-unit"));
        if (!TestTrue(TEXT("The old placement and the unsupported reposition cannot dispatch"),
            !Client->SubmitDeployment(Offer, Poses) && Attempts.IsEmpty())) { return false; }
        Client->SubmitOption(PassId);
        Wire::FCommandEnvelope PassCommand;
        if (!TestTrue(TEXT("Complete after either placement order at its own checkpoint"),
            Attempts.Num() == 1 && Attempts[0].bMutation && NoActions(State) &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), PassCommand, Error, Wire::EWireProfile::Contract49) &&
            PassCommand.RequestId && *PassCommand.RequestId == RedeployRequest && PassCommand.ExpectedSessionRevision == 51 &&
            Access::Respond(Client.Get(), 200, SetupReceipt(Control, PassCommand.CommandId, false, 55, TEXT("player-a"),
                TEXT("player-b"), TEXT("select_redeploy_unit"), RedeployBRequest)) &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, false, 55, ESetupView::RedeployB)) &&
            State.AcceptedActionCount == 2 && NoActions(State) && State.Models.Num() == 13 &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::DeploymentComplete)) { return false; }
        Client->Shutdown();
        TestTrue(TEXT("No public tokens or actions on shutdown"), State.Models.IsEmpty() && NoActions(State));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCompleteRedeploys495Test,
    "Warhammer.LiveCore.Unit.Profile.CompleteRedeploys495", CreationFlags)
bool FLiveCoreCompleteRedeploys495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using Presentation = ELiveCoreDecisionPresentation;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    const auto ReadAs = [&](bool bViewerB, ESetupView Step, int32 Revision)
    {
        const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
        if (State.bHasSession)
        {
            const int32 Before = Attempts.Num();
            if (!Client->BeginPlayerHandoff() || !State.bHandoffPending || Attempts.Num() != Before ||
                !NoActions(State) || !State.Models.IsEmpty() || State.bLastCommandHasOutcome ||
                !State.ViewerPlayerId.IsEmpty() || !State.MissionSummary.IsEmpty()) { return false; }
            Client->ContinuePlayerHandoff();
            if (Step == ESetupView::Prebattle)
            {
                // A higher revision cannot make this viewer's completed pass available again.
                const auto Retired = bViewerB ? ESetupView::RedeployB : ESetupView::Redeploy;
                if (!TestTrue(TEXT("Handback rejects the retired pass before publishing any controls"),
                    Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), Viewer)) &&
                    Access::Respond(Client.Get(), 200, DeploymentProjection(Control, bViewerB, Revision, Retired)) &&
                    State.bHandoffPending && State.Error.Contains(TEXT("previously accepted deployment request")) &&
                    NoActions(State) && State.Models.IsEmpty())) { return false; }
                Client->SubmitOption(PassId);
                if (!TestTrue(TEXT("The blocked handoff issued only two reads"),
                    Attempts.Num() == Before + 2 && !Attempts[Before].bMutation && !Attempts.Last().bMutation &&
                    Access::PendingBody(Client.Get()).IsEmpty())) { return false; }
                Client->ContinuePlayerHandoff();
            }
        }
        else { Client->OpenExistingSession(Endpoint, Control.Id, Viewer); }
        return Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), Viewer)) &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, bViewerB, Revision, Step)) &&
            !State.bHandoffPending && State.ViewerPlayerId == Viewer && State.Error.IsEmpty() &&
            State.ProjectionRevision == Revision && State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome &&
            State.Models.Num() == 13 && State.UnplacedModelCount == 1;
    };
    const auto ReadOnly = [&](bool bFinished)
    {
        const int32 Before = Attempts.Num();
        Client->SubmitOption(PassId);
        Client->SubmitOption(TEXT("complete_prebattle_actions"));
        Client->SubmitOption(TEXT("scout_move:army-alpha:scout-redeploy-unit"));
        const auto Prompt = State.SetupPrompt(true, false);
        return NoActions(State) && Attempts.Num() == Before && State.Models.Num() == 13 && State.UnplacedModelCount == 1 &&
            State.Error.IsEmpty() && Prompt && (bFinished ?
                State.DecisionPresentation == Presentation::RedeploymentComplete &&
                    State.Phase == TEXT("setup / resolve_prebattle_actions") && FString(Prompt->Title) == TEXT("Redeployment complete") :
                State.DecisionPresentation == Presentation::DeploymentComplete && State.Phase == TEXT("setup / redeploy_units") &&
                    FString(Prompt->Detail).Contains(State.ViewerPlayerId == TEXT("player-a") ? TEXT("Player B") : TEXT("Player A")));
    };
    if (!TestTrue(TEXT("B cannot answer for A"), ReadAs(true, ESetupView::Redeploy, 27) && ReadOnly(false))) { return false; }
    for (bool bActorB : {false, true})
    {
        const TCHAR* Actor = bActorB ? TEXT("player-b") : TEXT("player-a");
        const TCHAR* Other = bActorB ? TEXT("player-a") : TEXT("player-b");
        const TCHAR* Request = bActorB ? RedeployBRequest : RedeployRequest;
        const TCHAR* Next = bActorB ? PrebattleRequest : RedeployBRequest;
        const TCHAR* Type = bActorB ? TEXT("select_prebattle_action") : TEXT("select_redeploy_unit");
        const auto Step = bActorB ? ESetupView::RedeployB : ESetupView::Redeploy;
        const int32 Before = bActorB ? 31 : 51;
        const int32 After = bActorB ? 37 : 55;
        if (!TestTrue(TEXT("A fresh player view offers a single deliberate pass"),
            ReadAs(bActorB, Step, Before) && State.RedeployOffer && State.RequestId == Request &&
            State.RequestType == TEXT("select_redeploy_unit") && State.DecisionPresentation == Presentation::FiniteOptions &&
            State.Options.Num() == 1 && State.HasAvailableOption(PassId) &&
            State.FiniteOptionLabel(0) == TEXT("Complete Redeploys"))) { return false; }
        const auto Prompt = State.SetupPrompt(true, false);
        const auto Old = State.RedeployOffer;
        Client->Refresh();
        if (!TestTrue(TEXT("Refresh retires the controls even at equal revision"), Prompt &&
            FString(Prompt->Title) == TEXT("Redeploy units") && FString(Prompt->Detail).Contains(TEXT("skips")) &&
            State.Models.IsEmpty() && NoActions(State) &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, bActorB, Before, Step)) &&
            State.RedeployOffer && State.RedeployOffer != Old && State.Models.Num() == 13)) { return false; }
        Attempts.Reset();
        const auto Baseline = State;
        State.RedeployOffer = Old;
        Client->SubmitOption(PassId);
        State = Baseline;
        State.ViewerPlayerId = Other;
        Client->SubmitOption(PassId);
        State = Baseline;
        State.Models[0].FacingDegrees += 1;
        Client->SubmitOption(PassId);
        State = Baseline;
        State.RequestId = Next;
        Client->SubmitOption(PassId);
        State = Baseline;
        State.Options[0].Label = TEXT("Reposition");
        Client->SubmitOption(PassId);
        State = Baseline;
        Client->SubmitOption(TEXT("redeploy:army-alpha:scout-redeploy-unit"));
        Client->SubmitOption(TEXT("redeploy:army-beta:scout-redeploy-unit"));
        Client->SubmitOption(TEXT("complete_prebattle_actions"));
        if (!TestTrue(TEXT("No stale, wrong-viewer or unsupported command"), Attempts.IsEmpty())) { return false; }

        Client->SubmitOption(PassId);
        Client->SubmitOption(PassId);
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        const auto Original = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("One player command uses the exact current alias and viewer revision"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && NoActions(State) &&
            State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff() &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.SubmissionKind == TEXT("finite_option") && Command.RequestId && *Command.RequestId == Request &&
            Command.ExpectedSessionRevision == Before && Original.Equals(
                LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, Request, PassId),
                ESearchCase::CaseSensitive))) { return false; }
        const auto Receipt = SetupReceipt(Control, Command.CommandId, false, After, Actor, Other, Type, Next);
        for (const auto& Bad : {SetupReceipt(Control, Command.CommandId, false, After, Actor, Actor, Type, Next),
            Receipt.Replace(Next, Request), Receipt.Replace(Type, TEXT("submit_redeploy_placement"))})
        {
            Attempts.Reset();
            if (!TestTrue(TEXT("Wrong actor, repeated alias or unexpected next decision leaves completion unknown"),
                Access::Respond(Client.Get(), 200, Bad) && State.bUnknown && State.bCanReconcile && NoActions(State) &&
                !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && Attempts.IsEmpty())) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Only explicit replay of the retained pass"), Attempts.Num() == 1 && Attempts[0].bMutation &&
                Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
        }
        if (!TestTrue(TEXT("A committed pass requires a fresh same-player read"), Access::Respond(Client.Get(), 200, Receipt) &&
            State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
            NoActions(State) && Attempts.Num() == 2 && !Attempts.Last().bMutation && !Attempts.Last().bAdministrator))
        { return false; }
        const auto Result = DeploymentProjection(Control, bActorB, After, bActorB ? ESetupView::Prebattle : ESetupView::RedeployB);
        for (const auto& Bad : {Result.Replace(Next, Request), Result.Replace(Hash, Rules), Result.Replace(Rules, Hash),
            Result.Replace(TEXT(R"("x_inches":3,"y_inches":2)"), TEXT(R"("x_inches":4,"y_inches":2)")),
            Result.Replace(TEXT(R"("terrain_layout_id":"layout")"), TEXT(R"("terrain_layout_id":"different")"))})
        {
            if (!TestTrue(TEXT("Drift after acceptance cannot expose the board, another pass or handoff"),
                Bad != Result && Access::Respond(Client.Get(), 200, Bad) && State.bLastCommandAccepted &&
                !State.Error.IsEmpty() && State.Models.IsEmpty() && NoActions(State) && !Client->CanBeginPlayerHandoff()))
            { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("Both passes leave this player read-only and preserve all poses"),
            Access::Respond(Client.Get(), 200, Result) && State.ProjectionRevision == After && ReadOnly(bActorB)))
        { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("Refresh cannot restore an accepted pass"), Access::Respond(Client.Get(), 200, Result) &&
            State.AcceptedActionCount == 1 && ReadOnly(bActorB))) { return false; }
    }
    TestTrue(TEXT("Handing back to A reveals only the next completion"),
        ReadAs(false, ESetupView::Prebattle, 61) && State.PrebattleOffer && State.Options.Num() == 1 &&
        State.HasAvailableOption(PrebattleId) && !State.RedeployOffer && !State.Deployment);
    TestTrue(TEXT("B can also retry handback and wait after both redeployments"),
        ReadAs(true, ESetupView::Prebattle, 43) && NoActions(State));
    Client->Shutdown();
    TestTrue(TEXT("No lingering setup data"), NoActions(State) && State.Models.IsEmpty());

    auto Rejected = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Rejected.Get(), Attempts);
    Rejected->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
    if (!TestTrue(TEXT("Open a separate pass for rejection"), Access::Respond(Rejected.Get(), 200, Identity(Control.Active)) &&
        Access::Respond(Rejected.Get(), 200, DeploymentProjection(Control, false, 51, ESetupView::Redeploy)))) { return false; }
    Attempts.Reset();
    Rejected->SubmitOption(PassId);
    Wire::FCommandEnvelope Refused;
    Wire::FReadError ReadError;
    if (!TestTrue(TEXT("A bound refusal has a known outcome"), Wire::ReadCommandEnvelope(Access::PendingBody(Rejected.Get()),
        Refused, ReadError, Wire::EWireProfile::Contract49) && Access::Respond(Rejected.Get(), 422,
        Identity(Control.Receipt(Refused.CommandId, false, TEXT("player-a"), 51, false, false))))) { return false; }
    Rejected->ReconcileUnknown();
    Rejected->SubmitOption(PassId);
    const auto& Refusal = Rejected->GetState();
    TestTrue(TEXT("No replay after refusal"), Attempts.Num() == 1 && Refusal.bLastCommandHasOutcome &&
        !Refusal.bLastCommandAccepted && !Refusal.bCanReconcile && !Refusal.bUnknown &&
        NoActions(Refusal) && Refusal.AcceptedActionCount == 0 && Refusal.LastHttpStatus == 422);
    Rejected->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCompletePrebattle495Test,
    "Warhammer.LiveCore.Unit.Profile.CompletePrebattle495", CreationFlags)
bool FLiveCoreCompletePrebattle495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using Presentation = ELiveCoreDecisionPresentation;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (bool bFixedA : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
        for (bool bActorB : {false, true})
        {
            const TCHAR* Actor = bActorB ? TEXT("player-b") : TEXT("player-a");
            const TCHAR* Other = bActorB ? TEXT("player-a") : TEXT("player-b");
            const TCHAR* Request = bActorB ? PrebattleBRequest : PrebattleRequest;
            const TCHAR* Next = bActorB ? BattleRequest : PrebattleBRequest;
            const TCHAR* Type = !bActorB ? TEXT("select_prebattle_action") :
                bFixedA ? TEXT("select_movement_unit") : TEXT("draw_tactical_secondary_missions");
            const int32 Before = bActorB ? 40 : 61;
            const int32 After = bActorB ? 57 : 67;
            const auto Opening = DeploymentProjection(Control, bActorB, Before,
                bActorB ? ESetupView::PrebattleB : ESetupView::Prebattle, bFixedA);
            if (!TestTrue(TEXT("Only the actor's explicit completion is available"),
                Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), Actor)) &&
                Access::Respond(Client.Get(), 200, Opening) && State.Error.IsEmpty() && State.PrebattleOffer &&
                !State.RedeployOffer && !State.Deployment && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
                State.ViewerPlayerId == Actor && State.RequestId == Request && State.RequestType == TEXT("select_prebattle_action") &&
                State.Options.Num() == 1 && State.HasAvailableOption(PrebattleId) &&
                State.FiniteOptionLabel(0) == TEXT("Complete Pre-battle Actions"))) { return false; }
            const auto Prompt = State.SetupPrompt(true, false);
            const auto Old = State.PrebattleOffer;
            Client->Refresh();
            if (!TestTrue(TEXT("Same-revision refresh must rebind the pass"), Prompt &&
                FString(Prompt->Title) == TEXT("Pre-battle actions") && FString(Prompt->Detail).Contains(TEXT("leaves your Scouts")) &&
                NoActions(State) && State.Models.IsEmpty() && Access::Respond(Client.Get(), 200, Opening) &&
                State.PrebattleOffer && State.PrebattleOffer != Old && State.Models.Num() == 13 &&
                State.UnplacedModelCount == 1)) { return false; }
            Attempts.Reset();
            const auto Baseline = State;
            State.PrebattleOffer = Old;
            Client->SubmitOption(PrebattleId);
            State = Baseline;
            State.ViewerPlayerId = Other;
            Client->SubmitOption(PrebattleId);
            State = Baseline;
            State.RequestId = Next;
            Client->SubmitOption(PrebattleId);
            State = Baseline;
            State.Models[0].FacingDegrees += 1;
            Client->SubmitOption(PrebattleId);
            State = Baseline;
            State.Options[0].Label = TEXT("Move Scouts");
            Client->SubmitOption(PrebattleId);
            State = Baseline;
            Client->SubmitOption(PassId);
            Client->SubmitOption(TEXT("scout_move:army-alpha:scout-redeploy-unit"));
            Client->SubmitOption(TEXT("scout_move:army-beta:scout-redeploy-unit"));
            if (!TestTrue(TEXT("No stale pass or Scout move"), Attempts.IsEmpty())) { return false; }
            Client->SubmitOption(PrebattleId);
            Client->SubmitOption(PrebattleId);
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            const auto Original = Access::PendingBody(Client.Get());
            if (!TestTrue(TEXT("One finite submission preserves the viewer's alias and revision"),
                Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                NoActions(State) && State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff() &&
                Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
                Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, Request, PrebattleId),
                    ESearchCase::CaseSensitive))) { return false; }
            const auto Receipt = SetupReceipt(Control, Command.CommandId, false, After, Actor, Other, Type, Next);
            for (const auto& Bad : {Receipt.Replace(Next, Request),
                SetupReceipt(Control, Command.CommandId, false, After, Actor, Actor, Type, Next),
                Receipt.Replace(Type, bActorB && !bFixedA ? TEXT("select_movement_unit") : TEXT("draw_tactical_secondary_missions")),
                Receipt.Replace(bActorB ? TEXT("\"battle\"") : TEXT("\"setup\""), bActorB ? TEXT("\"setup\"") : TEXT("\"battle\""))})
            {
                Attempts.Reset();
                if (!TestTrue(TEXT("Wrong alias, actor, decision or stage keeps the exact command unresolved"),
                    Bad != Receipt && Access::Respond(Client.Get(), 200, Bad) && Attempts.IsEmpty() && State.bUnknown &&
                    State.bCanReconcile && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && NoActions(State)))
                { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("Reconciliation replays only the original command"), Attempts.Num() == 1 &&
                    Attempts[0].bMutation && Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive)))
                { return false; }
            }
            if (!TestTrue(TEXT("Only a bound acceptance requests the fresh player view"),
                Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && State.bLastCommandCommitted &&
                State.AcceptedActionCount == 1 && Attempts.Num() == 2 && !Attempts.Last().bMutation &&
                !Attempts.Last().bAdministrator && NoActions(State))) { return false; }
            const auto Result = DeploymentProjection(Control, bActorB, After,
                bActorB ? ESetupView::Battle : ESetupView::PrebattleB, bFixedA);
            if (bActorB && !bFixedA)
            {
                const auto ChangedPair = Result.Replace(TEXT("bring_it_down"), TEXT("assassination"))
                    .Replace(TEXT("bring-it-down"), TEXT("assassination"));
                if (!TestTrue(TEXT("B's completion cannot switch Fixed pairs on the way to A's draw"),
                    ChangedPair != Result && Access::Respond(Client.Get(), 200, ChangedPair) && !State.Error.IsEmpty() &&
                    State.bLastCommandAccepted && NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
                Client->Refresh();
            }
            for (const auto& Bad : {Result.Replace(Next, Request), Result.Replace(Hash, Rules),
                Result.Replace(TEXT(R"("x_inches":3,"y_inches":2)"), TEXT(R"("x_inches":4,"y_inches":2)")),
                DeploymentProjection(Control, bActorB, After, bActorB ? ESetupView::Battle : ESetupView::PrebattleB, !bFixedA)})
            {
                if (!TestTrue(TEXT("A changed alias, hash, pose or mission mode cannot expose another action"),
                    Bad != Result && Access::Respond(Client.Get(), 200, Bad) && State.bLastCommandAccepted &&
                    !State.Error.IsEmpty() && NoActions(State) && State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff()))
                { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("The acting viewer sees the unchanged board without the next player's controls"),
                Access::Respond(Client.Get(), 200, Result) && State.Error.IsEmpty() && State.ProjectionRevision == After &&
                State.Models.Num() == 13 && State.UnplacedModelCount == 1 && State.AcceptedActionCount == 1 &&
                NoActions(State) && State.DecisionPresentation == (bActorB ? Presentation::PrebattleComplete :
                    Presentation::RedeploymentComplete))) { return false; }
            Attempts.Reset();
            Client->SubmitOption(PrebattleId);
            Client->SubmitOption(TEXT("draw"));
            Client->SubmitOption(TEXT("army-alpha:deep-strike-unit"));
            if (!TestTrue(TEXT("No second pass or battle action"), Attempts.IsEmpty())) { return false; }
            if (!bActorB)
            {
                const auto Waiting = State.SetupPrompt(true, false);
                if (!TestTrue(TEXT("Private handoff clears A's receipt, mission and board before B is ready"),
                    Waiting && FString(Waiting->Detail) == TEXT("Hand off to Player B for pre-battle actions.") &&
                    Client->BeginPlayerHandoff() && State.bHandoffPending && Attempts.IsEmpty() && NoActions(State) &&
                    State.ViewerPlayerId.IsEmpty() && State.MissionSummary.IsEmpty() && !State.bLastCommandHasOutcome &&
                    State.AcceptedActionCount == 0 && State.Models.IsEmpty())) { return false; }
                Client->ContinuePlayerHandoff();
            }
        }
        Client->Shutdown();
    }
    return true;
}

namespace Profile495Tests
{
static bool DrawABoundary(const FLiveCoreState& State, bool bViewerB)
{
    const auto Prompt = State.SetupPrompt(true, false);
    if (!Prompt || FString(Prompt->Title) != TEXT("Tactical missions") ||
        !State.BattleTurn || !State.PublicPoints || State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 1 ||
        State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 ||
        !State.TacticalCards.IsEmpty() || !State.OpeningTacticalOwner.IsEmpty() || !State.OpeningTacticalSummary().IsEmpty())
    { return false; }
    if (bViewerB)
    {
        return NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::PrebattleComplete &&
            State.MissionSummary == TEXT("fixed: bring_it_down, cleanse") &&
            State.PlayerHeader() == TEXT("PLAYER B   /   R1   /   TURN A   /   ACT A") &&
            FString(Prompt->Detail) == TEXT("Hand off to Player A to draw Tactical missions.");
    }
    return State.OpeningDrawOffer && State.TacticalDraw && State.TacticalDraw->Count == 2 &&
        State.TacticalDraw->Viewer == TEXT("player-a") && State.TacticalDraw->RequestId == BattleRequest &&
        State.RequestId == BattleRequest && State.RequestType == TEXT("draw_tactical_secondary_missions") &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        State.Options.Num() == 1 && State.HasAvailableOption(TEXT("draw")) &&
        State.FiniteOptionLabel(0) == TEXT("Draw 2 Tactical missions") && State.MissionSummary == TEXT("tactical") &&
        State.PlayerHeader() == TEXT("PLAYER A   /   R1   /   TURN A   /   ACT A") &&
        FString(Prompt->Detail) == TEXT("Draw two Tactical missions for Player A.");
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFirstBattleDecision495Test,
    "Warhammer.LiveCore.Unit.Profile.FirstBattleDecision495", CreationFlags)
bool FLiveCoreFirstBattleDecision495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (bool bFixedA : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        for (bool bViewerB : {true, false})
        {
            const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
            const int32 Revision = bViewerB ? 57 : 90;
            const auto Result = DeploymentProjection(Control, bViewerB, Revision, ESetupView::Battle, bFixedA);
            const auto Receipt = SetupReceipt(Control, TEXT("synthetic-command"), false, Revision, Viewer, TEXT("player-a"),
                bFixedA ? TEXT("select_movement_unit") : TEXT("draw_tactical_secondary_missions"), BattleRequest);
            TSharedPtr<FJsonObject> Outcome;
            Wire::FReadError Error;
            if (!TestTrue(TEXT("Synthetic session metadata"), Wire::ParseObject(Receipt, Outcome, Error))) { return false; }
            FString Metadata;
            const auto Writer = TJsonWriterFactory<>::Create(&Metadata);
            FJsonSerializer::Serialize(Outcome->GetObjectField(TEXT("session")).ToSharedRef(), Writer);
            if (bViewerB) { Client->OpenExistingSession(Endpoint, Control.Id, Viewer); }
            else
            {
                if (!TestTrue(TEXT("The stop supports a private handoff"), Client->BeginPlayerHandoff() &&
                    State.Models.IsEmpty() && State.MissionSummary.IsEmpty() && NoActions(State))) { return false; }
                Client->ContinuePlayerHandoff();
            }
            if (!TestTrue(TEXT("Reopen and handoff use the new viewer's own first battle checkpoint"),
                Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200, Result) &&
                State.Error.IsEmpty() && State.ViewerPlayerId == Viewer && State.ProjectionRevision == Revision &&
                State.bOpeningDeployment && State.Phase == (bFixedA ? TEXT("battle / movement") : TEXT("battle / command")) &&
                State.Models.Num() == 13 && State.UnplacedModelCount == 1 && !State.MovementOrder &&
                !State.bLastCommandHasOutcome)) { return false; }
            const auto Boundary = [&]()
            {
                if (!bFixedA) { return DrawABoundary(State, bViewerB); }
                const auto Prompt = State.SetupPrompt(true, false);
                return !State.BattleTurn && NoActions(State) &&
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::PrebattleComplete && Prompt &&
                    FString(Prompt->Title) == TEXT("Pre-battle actions complete") && FString(Prompt->Detail) ==
                        TEXT("The Core 49.5.0 preview ends here. Player A's first Movement choice remains unanswered.");
            };
            if (!TestTrue(TEXT("Only A's Tactical draw opens a control"), Boundary())) { return false; }
            Attempts.Reset();
            if (bFixedA || bViewerB) { Client->SubmitOption(TEXT("draw")); }
            Client->SubmitOption(TEXT("army-alpha:scout-redeploy-unit"));
            Client->SubmitOption(PrebattleId);
            if (!TestTrue(TEXT("Neither viewer can submit an unissued choice"), Attempts.IsEmpty())) { return false; }
            for (const auto& Bad : {Result.Replace(BattleRequest, PrebattleRequest), Result.Replace(Hash, Rules),
                Result.Replace(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)")),
                Result.Replace(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")")),
                Result.Replace(TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})")),
                Result.Replace(TEXT(R"("state":"reserves")"), TEXT(R"("state":"undeployed")")),
                bFixedA ? Result.Replace(TEXT(R"("unit_location":"strategic_reserves")"), TEXT(R"("unit_location":"battlefield")")) :
                    Result.Replace(TEXT(R"("draw_count":2)"), TEXT(R"("draw_count":1)")),
                DeploymentProjection(Control, bViewerB, Revision, ESetupView::Battle, !bFixedA)})
            {
                Client->Refresh();
                if (!TestTrue(TEXT("Refresh rejects a changed checkpoint, setup, decision or later round"),
                    Bad != Result && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                    State.Models.IsEmpty() && NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
            }
            Client->Refresh();
            if (!TestTrue(TEXT("An unchanged read restores the viewer's decision"), Access::Respond(Client.Get(), 200, Result) &&
                State.Error.IsEmpty() && State.Models.Num() == 13 && Boundary())) { return false; }
        }
        Client->Shutdown();
    }
    return true;
}

namespace Profile495Tests
{
static bool CheckOpeningRefusal(FAutomationTestBase& Test, FLiveCoreSession& Client, const FControl& Control,
    TArray<FOpenRequestAttempt>& Attempts, bool bViewerB, int32 Revision, const TCHAR* Option, const TCHAR* Family);

static FString MovementMetadata(const FControl& Control, bool bViewerB, int32 Revision, ESetupView Step)
{
    const bool bAction = Step == ESetupView::ScoutAction;
    const FString Receipt = SetupReceipt(Control, TEXT("synthetic-command"), false, Revision,
        bViewerB ? TEXT("player-b") : TEXT("player-a"), TEXT("player-a"),
        bAction ? TEXT("select_movement_action") : TEXT("select_movement_unit"),
        bAction ? ActionRequest : Step == ESetupView::RemainingUnits ? SecondRequest : BattleRequest);
    TSharedPtr<FJsonObject> Outcome;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Receipt, Outcome, Error)) { return {}; }
    FString Result;
    const auto Writer = TJsonWriterFactory<>::Create(&Result);
    FJsonSerializer::Serialize(Outcome->GetObjectField(TEXT("session")).ToSharedRef(), Writer);
    return Result;
}

static bool MovementBoard(const FLiveCoreState& State, bool bViewerB)
{
    return State.Error.IsEmpty() && State.bOpeningDeployment && State.BattleTurn &&
        State.PlayerHeader() == (bViewerB ? TEXT("PLAYER B   /   R1   /   TURN A   /   ACT A") :
            TEXT("PLAYER A   /   R1   /   TURN A   /   ACT A")) &&
        State.MissionSummary == (bViewerB ? TEXT("tactical") : TEXT("fixed: bring_it_down, cleanse")) &&
        State.Phase == TEXT("battle / movement") && State.Models.Num() == 13 && State.UnplacedModelCount == 1 &&
        State.PublicPoints && State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 1 &&
        State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0 &&
        !State.TacticalDraw && !State.MovementOrder && !State.PrebattleOffer && !State.Deployment;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMovementHandback495Test,
    "Warhammer.LiveCore.Unit.Profile.MovementHandback495", CreationFlags)
bool FLiveCoreMovementHandback495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    const auto& State = Client->GetState();
    Client->OpenExistingSession(Endpoint, Control.Id);
    if (!TestTrue(TEXT("Open A's selection"),
        Access::Respond(Client.Get(), 200, MovementMetadata(Control, false, 81, ESetupView::Battle)) &&
        Access::Respond(Client.Get(), 200, DeploymentProjection(Control, false, 81, ESetupView::Battle, true, true)) &&
        State.HasAvailableOption(MoveScouts))) { return false; }
    for (const bool bHold : {false, true})
    {
        const auto Step = bHold ? ESetupView::RemainingUnits : ESetupView::ScoutAction;
        const int32 RevisionA = bHold ? 91 : 87;
        const int32 RevisionB = bHold ? 66 : 58;
        const auto Metadata = MovementMetadata(Control, false, RevisionA, Step);
        const auto View = DeploymentProjection(Control, false, RevisionA, Step, true, true);
        Attempts.Reset();
        Client->SubmitOption(bHold ? HoldScouts : MoveScouts);
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        const FString Original = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("One local order"), Attempts.Num() == 1 && Attempts[0].bMutation &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49))) { return false; }
        const auto Receipt = SetupReceipt(Control, Command.CommandId, false, RevisionA, TEXT("player-a"), TEXT("player-a"),
            bHold ? TEXT("select_movement_unit") : TEXT("select_movement_action"), bHold ? SecondRequest : ActionRequest);
        if (bHold)
        {
            if (!TestTrue(TEXT("The original selection alias stays retired across handoff"),
                Access::Respond(Client.Get(), 200, Receipt.Replace(SecondRequest, BattleRequest)) &&
                State.bUnknown && State.bCanReconcile && !State.bLastCommandAccepted && NoActions(State) &&
                !Client->CanBeginPlayerHandoff() && Attempts.Num() == 1)) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Reconcile only the original hold"), Attempts.Num() == 2 && Attempts[1].bMutation &&
                Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
        }
        if (!TestTrue(TEXT("Check the accepted action as A, then the public board as B"),
            Access::Respond(Client.Get(), 200, Receipt) && Access::Respond(Client.Get(), 200, View) &&
            MovementBoard(State, false) && Client->BeginPlayerHandoff())) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B has an independent visible revision and cannot give A's orders"),
            Access::Respond(Client.Get(), 200, MovementMetadata(Control, true, RevisionB, Step)) &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, true, RevisionB, Step, true, true)) &&
            MovementBoard(State, true) && NoActions(State) && Client->BeginPlayerHandoff())) { return false; }
        Attempts.Reset();
        const auto Changed = bHold
            ? DeploymentProjection(Control, false, RevisionA, ESetupView::Battle, true, true).Replace(BattleRequest, SecondRequest)
            : View.Replace(TEXT(R"("x_inches":3,"y_inches":2)"), TEXT(R"("x_inches":4,"y_inches":2)"));
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("Handback rejects a changed pose or restored unit inventory at A's same checkpoint"),
            Changed != View && Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200, Changed) &&
            State.bHandoffPending && !State.Error.IsEmpty() && State.Models.IsEmpty() && NoActions(State))) { return false; }
        Client->SubmitOption(MoveScouts);
        Client->SubmitOption(HoldScouts);
        if (!TestTrue(TEXT("Failed handback cannot post"), Attempts.Num() == 2 &&
            !Attempts[0].bMutation && !Attempts[1].bMutation)) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("Retry restores only A's verified view"),
            Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200, View) &&
            MovementBoard(State, false) && !State.bHandoffPending && !State.HasAvailableOption(MoveScouts) &&
            (bHold ? State.FixedMovementOffer && State.Options.Num() == 2 : State.HasAvailableOption(HoldScouts)))) { return false; }
    }
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedMovement495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedMovement495", CreationFlags)
bool FLiveCoreFixedMovement495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    Client->OpenExistingSession(Endpoint, Control.Id);
    if (!TestTrue(TEXT("Open the issued first unit request as A"),
        Access::Respond(Client.Get(), 200, MovementMetadata(Control, false, 81, ESetupView::Battle)) &&
        Access::Respond(Client.Get(), 200, DeploymentProjection(Control, false, 81, ESetupView::Battle, true, true))))
    { return false; }
    for (const bool bAction : {false, true})
    {
        const int32 Before = bAction ? 87 : 81;
        const int32 After = bAction ? 91 : 87;
        const auto Step = bAction ? ESetupView::ScoutAction : ESetupView::Battle;
        const auto NextStep = bAction ? ESetupView::RemainingUnits : ESetupView::ScoutAction;
        const TCHAR* Request = bAction ? ActionRequest : BattleRequest;
        const TCHAR* Next = bAction ? SecondRequest : ActionRequest;
        const TCHAR* Type = bAction ? TEXT("select_movement_action") : TEXT("select_movement_unit");
        const TCHAR* NextType = bAction ? TEXT("select_movement_unit") : TEXT("select_movement_action");
        const TCHAR* Option = bAction ? HoldScouts : MoveScouts;
        const auto Prompt = State.SetupPrompt(true, false);
        if (!TestTrue(TEXT("A sees only the current supported row, with the issued label and members"),
            MovementBoard(State, false) && State.FixedMovementOffer && State.ProjectionRevision == Before &&
            State.RequestId == Request && State.RequestType == Type && State.Options.Num() == 1 &&
            State.HasAvailableOption(Option) && (bAction ? !State.Options[0].OfferedUnit :
                State.Options[0].OfferedUnit && State.Options[0].OfferedUnit->ModelIds.Num() == 5) &&
            State.FiniteOptionLabel(0) == (bAction ? TEXT("Remain Stationary") : TEXT("CORE Intercessor-like Infantry")) &&
            Prompt && FString(Prompt->Title) == (bAction ? TEXT("Keep the Scouts in place") : TEXT("Select the Scouts"))))
        { return false; }
        const auto Members = Warhammer::LiveCore::FocusMembers(State, 0);
        if (!TestTrue(TEXT("Only unit selection focuses A's five Scouts"),
            Members.Num() == (bAction ? 0 : 5) && !Members.ContainsByPredicate([&](int32 Index)
            {
                return !State.Models.IsValidIndex(Index) || !State.Models[Index].Id.StartsWith(MoveScouts) ||
                    Warhammer::LiveCore::FocusForModel(State, Index) != 0;
            }))) { return false; }
        const auto Old = State.FixedMovementOffer;
        Client->Refresh();
        if (!TestTrue(TEXT("Refresh invalidates even a same-revision button"),
            NoActions(State) && State.Models.IsEmpty() && !State.BattleTurn && !State.PublicPoints &&
            Access::Respond(Client.Get(), 200, DeploymentProjection(Control, false, Before, Step, true, true)) &&
            MovementBoard(State, false) && State.FixedMovementOffer && Old != State.FixedMovementOffer))
        { return false; }
        Attempts.Reset();
        const auto Baseline = State;
        State.FixedMovementOffer = Old;
        Client->SubmitOption(Option);
        State = Baseline;
        State.ViewerPlayerId = TEXT("player-b");
        Client->SubmitOption(Option);
        State = Baseline;
        State.Models[0].FacingDegrees += 1;
        Client->SubmitOption(Option);
        State = Baseline;
        State.PublicPoints->CommandA = 0;
        Client->SubmitOption(Option);
        State = Baseline;
        State.RequestId = Next;
        Client->SubmitOption(Option);
        State = Baseline;
        State.BattleTurn.Reset();
        Client->SubmitOption(Option);
        State = Baseline;
        if (!bAction) { State.Options[0].OfferedUnit->ModelIds.Reset(); }
        else { State.Options[0].Label = TEXT("Normal Move"); }
        Client->SubmitOption(Option);
        State = Baseline;
        Client->SubmitOption(bAction ? MoveScouts : HoldScouts);
        Client->SubmitOption(TEXT("army-alpha:strategic-reserve-unit"));
        Client->SubmitOption(TEXT("army-alpha:deep-strike-unit"));
        Client->SubmitOption(TEXT("normal_move"));
        Client->SubmitOption(TEXT("advance"));
        if (!TestTrue(TEXT("Stale bindings, board drift and unsupported choices cannot post"), Attempts.IsEmpty()))
        { return false; }

        Client->SubmitOption(Option);
        Client->SubmitOption(Option);
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        const auto Original = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("Post exactly the finite alias, option and viewer revision once"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && NoActions(State) &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, Request, Option),
                ESearchCase::CaseSensitive))) { return false; }
        const auto Receipt = SetupReceipt(Control, Command.CommandId, false, After,
            TEXT("player-a"), TEXT("player-a"), NextType, Next);
        // A development server may send an error envelope with no command
        // identity. It cannot settle either finite Movement submission.
        const FString Bare422 = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
            "error":{"code":"proposal_invalid","message":"Submitted proposal was invalid."}})");
        for (const auto& Bad : {Bare422, FString(), Receipt.Replace(Next, Request), Receipt.Replace(Next, BattleRequest),
            Receipt.Replace(NextType, Type), Receipt.Replace(Rules, Hash), OtherCatalog(Receipt),
            SetupReceipt(Control, Command.CommandId, false, Before, TEXT("player-a"), TEXT("player-a"), NextType, Next),
            SetupReceipt(Control, Command.CommandId, false, After, TEXT("player-a"), TEXT("player-b"), NextType, Next)})
        {
            Attempts.Reset();
            const int32 Status = Bad.IsEmpty() ? 0 : Bad == Bare422 ? 422 : 200;
            if (!TestTrue(TEXT("A bare 422, lost or mismatched receipt leaves the exact command unresolved"),
                Bad != Receipt && Access::Respond(Client.Get(), Status, Bad) && State.bUnknown &&
                (Status != 422 || (State.LastHttpStatus == 422 && State.Error.Contains(TEXT("HTTP 422")) &&
                    State.Error.Contains(TEXT("proposal_invalid")))) &&
                State.bCanReconcile && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
                Attempts.IsEmpty() && NoActions(State))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Explicit recovery preserves the original command and player"),
                Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
        }
        Attempts.Reset();
        if (!TestTrue(TEXT("Only a matching acceptance can request the next view"),
            Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == (bAction ? 2 : 1) && Attempts.Num() == 1 && !Attempts[0].bMutation &&
            !Attempts[0].bAdministrator && NoActions(State))) { return false; }
        const auto Result = DeploymentProjection(Control, false, After, NextStep, true, true);
        for (const auto& Bad : {Result.Replace(Next, Request), Result.Replace(Hash, Rules),
            Result.Replace(TEXT(R"("x_inches":3,"y_inches":2)"), TEXT(R"("x_inches":4,"y_inches":2)")),
            Result.Replace(TEXT("bring_it_down"), TEXT("assassination")),
            DeploymentProjection(Control, false, After + 1, NextStep, true, true),
            DeploymentProjection(Control, false, After, ESetupView::Battle, true, true).Replace(BattleRequest, Next)})
        {
            if (!TestTrue(TEXT("Reject a different alias, checkpoint, board, mission or repeated unit inventory"),
                Bad != Result && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                State.bLastCommandAccepted && NoActions(State) && State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff()))
            { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("Accept the expected new same-player checkpoint"), Access::Respond(Client.Get(), 200, Result) &&
            State.ProjectionRevision == After && MovementBoard(State, false))) { return false; }
    }
    Attempts.Reset();
    Client->SubmitOption(HoldScouts);
    Client->SubmitOption(MoveScouts);
    Client->SubmitOption(TEXT("ingress"));
    const auto NextPrompt = State.SetupPrompt(true, false);
    TestTrue(TEXT("Only the two remaining units can be selected"), Attempts.IsEmpty() && State.FixedMovementOffer &&
        State.Options.Num() == 2 && State.HasAvailableOption(MoveDeep) && State.HasAvailableOption(MoveVehicle) &&
        NextPrompt && FString(NextPrompt->Title) == TEXT("Select the next unit"));
    Client->SubmitOption(MoveVehicle);
    TestTrue(TEXT("The next selection can follow a local Scout hold"), Attempts.Num() == 1 && Attempts[0].bMutation);
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedMovementViews495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedMovementViews495", CreationFlags)
bool FLiveCoreFixedMovementViews495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using Presentation = ELiveCoreDecisionPresentation;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const auto Step : {ESetupView::Battle, ESetupView::ScoutAction, ESetupView::RemainingUnits})
    {
        const bool bAction = Step == ESetupView::ScoutAction;
        const bool bSecond = Step == ESetupView::RemainingUnits;
        const auto B = DeploymentProjection(Control, true, 57, Step, true, true);
        const auto A = DeploymentProjection(Control, false, 90, Step, true, true);
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        if (Step == ESetupView::Battle)
        {
            if (!TestTrue(TEXT("B opens the last pre-battle pass in A Fixed and B Tactical"),
                Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) &&
                Access::Respond(Client.Get(), 200, DeploymentProjection(Control, true, 41, ESetupView::PrebattleB, true, true)) &&
                State.PrebattleOffer && State.HasAvailableOption(PrebattleId))) { return false; }
            Client->SubmitOption(PrebattleId);
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            if (!TestTrue(TEXT("B receives a public checkpoint for A's first unit"),
                Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) &&
                Access::Respond(Client.Get(), 200, SetupReceipt(Control, Command.CommandId, false, 57,
                    TEXT("player-b"), TEXT("player-a"), TEXT("select_movement_unit"), BattleRequest)))) { return false; }
            for (const auto& Changed : {
                DeploymentProjection(Control, true, 57, ESetupView::ScoutAction, true, true).Replace(ActionRequest, BattleRequest),
                DeploymentProjection(Control, true, 57, ESetupView::RemainingUnits, true, true).Replace(SecondRequest, BattleRequest)})
            {
                if (!TestTrue(TEXT("B's pass cannot lead directly to an action or the second unit inventory"),
                    Changed != B && Access::Respond(Client.Get(), 200, Changed) && !State.Error.IsEmpty() &&
                    State.bLastCommandAccepted && NoActions(State) && State.Models.IsEmpty() &&
                    !Client->CanBeginPlayerHandoff())) { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("B can refresh the correct first unit request after rejecting either substitution"),
                Access::Respond(Client.Get(), 200, B) && MovementBoard(State, true) && NoActions(State))) { return false; }
            Client->Refresh();
        }
        else if (!TestTrue(TEXT("Reopen as B"), Access::Respond(Client.Get(), 200, MovementMetadata(Control, true, 57, Step))))
        { return false; }
        for (const bool bViewerB : {true, false})
        {
            const auto& Body = bViewerB ? B : A;
            if (!bViewerB)
            {
                if (!TestTrue(TEXT("Handoff clears B's private delivery before Ready"), Client->BeginPlayerHandoff() &&
                    NoActions(State) && State.bHandoffPending && State.MissionSummary.IsEmpty() && State.Models.IsEmpty() &&
                    !State.PublicPoints && !State.BattleTurn && State.ViewerPlayerId.IsEmpty() && !State.bLastCommandHasOutcome))
                { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("A receives an independent checkpoint"),
                    Access::Respond(Client.Get(), 200, MovementMetadata(Control, false, 90, Step)))) { return false; }
            }
            // A pending handoff cannot refresh until it has its first valid view.
            if (bViewerB)
            {
                for (const auto& Bad : {Body.Replace(TEXT(R"("command_points":1)"), TEXT(R"("command_points":2)")),
                    Body.Replace(TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)")),
                    Body.Replace(TEXT("movement-phase:move-units-step"), TEXT("movement-phase:other")),
                    Body.Replace(TEXT(R"("state":"reserves")"), TEXT(R"("state":"undeployed")")),
                    bAction ? Body.Replace(TEXT(R"("witness":null)"), TEXT(R"("witness":{})")) :
                        Body.Replace(TEXT("CORE Vehicle Monster"), TEXT("Other vehicle")),
                    bAction ? Body.Replace(TEXT(R"("movement_mode":"normal")"), TEXT(R"("movement_mode":"advance")")) :
                        Body.Replace(TEXT(R"("reference_id":"army-alpha:deep-strike-unit")"), TEXT(R"("reference_id":"other")")),
                    bAction ? Body.Replace(TEXT(R"("selected_entity_ids":["army-alpha:scout-redeploy-unit"])"),
                        TEXT(R"("selected_entity_ids":[])")) :
                        Body.Replace(TEXT(R"("unit_location":"battlefield")"), TEXT(R"("unit_location":"strategic_reserves")"))})
                {
                    if (!TestTrue(TEXT("Validate the request, public totals and board even in the waiting view"),
                        Bad != Body && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                        NoActions(State) && State.Models.IsEmpty() && !State.PublicPoints && !State.BattleTurn))
                    { return false; }
                    Client->Refresh();
                }
            }
            if (!TestTrue(TEXT("The complete unchanged board is scoped to this player"),
                Access::Respond(Client.Get(), 200, Body) && MovementBoard(State, bViewerB) &&
                State.ProjectionRevision == (bViewerB ? 57 : 90) &&
                State.DecisionPresentation == (bViewerB ? Presentation::OtherActor : Presentation::FiniteOptions))) { return false; }
            if (!bAction)
            {
                const auto Swapped = DeploymentProjection(Control, bViewerB, bViewerB ? 57 : 90,
                    bSecond ? ESetupView::Battle : ESetupView::RemainingUnits, true, true)
                    .Replace(bSecond ? BattleRequest : SecondRequest, bSecond ? SecondRequest : BattleRequest);
                Client->Refresh();
                if (!TestTrue(TEXT("The same alias and hash cannot swap first and second unit inventories"),
                    Access::Respond(Client.Get(), 200, Swapped) && !State.Error.IsEmpty() && NoActions(State) &&
                    !Client->CanBeginPlayerHandoff())) { return false; }
                Client->Refresh();
                if (!TestTrue(TEXT("Refresh can restore the original verified inventory"),
                    Access::Respond(Client.Get(), 200, Body) && MovementBoard(State, bViewerB))) { return false; }
            }
            Attempts.Reset();
            if (bViewerB)
            {
                Client->SubmitOption(MoveScouts);
                Client->SubmitOption(HoldScouts);
                Client->SubmitOption(MoveDeep);
                Client->SubmitOption(MoveVehicle);
                if (!TestTrue(TEXT("The waiting screen publishes no request or commands"),
                    Attempts.IsEmpty() && NoActions(State))) { return false; }
            }
            else
            {
                const TCHAR* Option = bAction ? HoldScouts : bSecond ? MoveDeep : MoveScouts;
                if (!TestTrue(TEXT("Handoff restores only A's unanswered choice"), State.FixedMovementOffer &&
                    State.HasAvailableOption(Option) && State.Options.Num() == (bSecond ? 2 : 1))) { return false; }
                if (!CheckOpeningRefusal(*this, Client.Get(), Control, Attempts, false, 90, Option, TEXT("Movement")))
                { return false; }
            }
        }
        Client->Shutdown();
    }
    return true;
}

namespace LiveCoreOverwatchTest
{
FString Projection(FAutomationTestBase& Test, const FString& SessionId, const FString& GameId);
}

namespace Profile495Tests
{
enum class EHold { Pair, DeepOnly, VehicleOnly, DeepAction, VehicleAction, Overwatch, Shooting, DrawB, FirstUnit, ScoutAction };
enum class EFixedPair { BringItDownCleanse, AssassinationBringItDown, AssassinationCleanse };
constexpr TCHAR EndShooting[] = TEXT("complete_shooting_phase");

static bool HoldAction(EHold Stage)
{
    return Stage == EHold::ScoutAction || Stage == EHold::DeepAction || Stage == EHold::VehicleAction;
}

static const TCHAR* HoldDecision(EHold Stage)
{
    return Stage == EHold::DrawB ? TEXT("draw_tactical_secondary_missions") :
        Stage == EHold::Shooting ? TEXT("select_shooting_unit") :
        Stage == EHold::Overwatch ? TEXT("submit_stratagem_target_proposal") :
        HoldAction(Stage) ? TEXT("select_movement_action") : TEXT("select_movement_unit");
}

static const TCHAR* HoldAlias(EHold Stage)
{
    switch (Stage)
    {
    case EHold::FirstUnit: return ActionRequest;
    case EHold::ScoutAction: return BattleRequest;
    case EHold::Pair: return SecondRequest;
    case EHold::DeepOnly: return TEXT("view-request-5656565656565656565656565656565656565656565656565656565656565656");
    case EHold::VehicleOnly: return TEXT("view-request-7878787878787878787878787878787878787878787878787878787878787878");
    case EHold::DeepAction: return TEXT("view-request-abababababababababababababababababababababababababababababababab");
    case EHold::VehicleAction: return TEXT("view-request-cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd");
    case EHold::Overwatch: return TEXT("view-request-efefefefefefefefefefefefefefefefefefefefefefefefefefefefefefefef");
    case EHold::Shooting: return TEXT("view-request-9090909090909090909090909090909090909090909090909090909090909090");
    case EHold::DrawB: return TEXT("view-request-acacacacacacacacacacacacacacacacacacacacacacacacacacacacacacacac");
    }
    return TEXT("");
}

static FString HoldReceipt(const FControl& Control, const FString& Command, int32 Revision, EHold Stage, bool bViewerB = false)
{
    return SetupReceipt(Control, Command, Stage == EHold::Shooting, Revision, bViewerB ? TEXT("player-b") : TEXT("player-a"),
        Stage == EHold::Overwatch || Stage == EHold::DrawB ? TEXT("player-b") : TEXT("player-a"),
        HoldDecision(Stage), HoldAlias(Stage));
}

static FString HoldMetadata(const FControl& Control, int32 Revision, EHold Stage, bool bViewerB)
{
    TSharedPtr<FJsonObject> Receipt;
    Wire::FReadError Error;
    if (!Wire::ParseObject(HoldReceipt(Control, TEXT("synthetic-command"), Revision, Stage, bViewerB), Receipt, Error))
    { return {}; }
    FString Result;
    const auto Writer = TJsonWriterFactory<>::Create(&Result);
    FJsonSerializer::Serialize(Receipt->GetObjectField(TEXT("session")).ToSharedRef(), Writer);
    return Result;
}

static TSharedPtr<FJsonValue> FixedCard(const TCHAR* Player, const TCHAR* Mission)
{
    const auto Card = MakeShared<FJsonObject>();
    Card->SetStringField(TEXT("player_id"), Player);
    Card->SetStringField(TEXT("secondary_mission_id"), Mission);
    Card->SetStringField(TEXT("mode"), TEXT("fixed"));
    Card->SetStringField(TEXT("status"), TEXT("active"));
    Card->SetNumberField(TEXT("battle_round"), 1);
    Card->SetBoolField(TEXT("hidden"), false);
    for (const TCHAR* Key : {TEXT("selection_payload"), TEXT("source_result_id"),
        TEXT("scored_transaction_id"), TEXT("discarded_result_id")})
    { Card->SetField(Key, MakeShared<FJsonValueNull>()); }
    return MakeShared<FJsonValueObject>(Card);
}

// Reuse the public board for each decision and the turn change.
static FString HoldView(FAutomationTestBase& Test, const FControl& Control, int32 Revision, EHold Stage, bool bViewerB = false,
    EFixedPair Pair = EFixedPair::BringItDownCleanse)
{
    if (Stage == EHold::FirstUnit || Stage == EHold::ScoutAction)
    {
        // The Tactical draw fixtures already use ActionRequest for the first unit list.
        const bool bFirst = Stage == EHold::FirstUnit;
        return DeploymentProjection(Control, bViewerB, Revision,
            bFirst ? ESetupView::Battle : ESetupView::ScoutAction, true, true)
            .Replace(bFirst ? BattleRequest : ActionRequest, HoldAlias(Stage));
    }
    const bool bVehicle = Stage == EHold::VehicleAction || Stage == EHold::VehicleOnly;
    const bool bDrawB = Stage == EHold::DrawB;
    const auto Base = Stage == EHold::Shooting || bDrawB ? ESetupView::Battle :
        HoldAction(Stage) ? ESetupView::ScoutAction : ESetupView::RemainingUnits;
    const auto Body = DeploymentProjection(Control, bViewerB, Revision, Base, !bDrawB, true);
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Body, Root, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Constraints = UI->GetObjectField(TEXT("constraints"));
    const auto StringValue = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(Value); };
    Board->SetStringField(TEXT("request_id"), HoldAlias(Stage));
    Pending->SetStringField(TEXT("request_id"), HoldAlias(Stage));
    View->SetArrayField(TEXT("public_stratagem_use_records"), {});
    auto Options = Pending->GetArrayField(TEXT("options"));
    if (Stage == EHold::Overwatch || Stage == EHold::Shooting || bDrawB)
    {
        const bool bAssassination = Pair != EFixedPair::BringItDownCleanse;
        const bool bCleanse = Pair != EFixedPair::AssassinationBringItDown;
        const auto Choice = View->GetArrayField(TEXT("public_secondary_mission_choices"))[0]->AsObject();
        Choice->SetStringField(TEXT("mode"), TEXT("fixed"));
        Choice->SetArrayField(TEXT("fixed_mission_ids"), {
            StringValue(bAssassination ? TEXT("assassination") : TEXT("bring_it_down")),
            StringValue(bCleanse ? TEXT("cleanse") : TEXT("bring_it_down"))});
        View->SetArrayField(TEXT("public_secondary_mission_card_states"), {
            FixedCard(TEXT("player-a"), bAssassination ? TEXT("assassination") : TEXT("bring-it-down")),
            FixedCard(TEXT("player-a"), bCleanse ? TEXT("cleanse") : TEXT("bring-it-down"))});
    }
    if (bDrawB)
    {
        // Reuse the two-card confirmation descriptor, now on B's turn.
        View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
        for (const auto& Value : View->GetArrayField(TEXT("public_command_point_ledgers")))
        { Value->AsObject()->SetNumberField(TEXT("command_points"), 2); }
    }
    else if (Stage == EHold::Shooting)
    {
        const TCHAR* Finish = EndShooting;
        View->SetStringField(TEXT("current_battle_phase"), TEXT("shooting"));
        Pending->SetStringField(TEXT("decision_type"), HoldDecision(Stage));
        const auto Payload = Pending->GetObjectField(TEXT("payload"));
        Payload->SetStringField(TEXT("phase"), TEXT("shooting"));
        Payload->RemoveField(TEXT("source_rule_id"));
        Constraints->SetArrayField(TEXT("candidate_option_ids"), {StringValue(MoveDeep), StringValue(MoveScouts), StringValue(Finish)});
        Board->GetArrayField(TEXT("legal_candidate_refs"))[2]->AsObject()->SetStringField(TEXT("reference_id"), Finish);
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const auto Data = MakeShared<FJsonObject>();
            Data->SetStringField(TEXT("unit_instance_id"), Index ? MoveScouts : MoveDeep);
            Options[Index]->AsObject()->SetObjectField(TEXT("payload"), Data);
        }
        const auto End = Options[2]->AsObject();
        End->SetStringField(TEXT("option_id"), Finish);
        End->SetStringField(TEXT("label"), TEXT("Complete Shooting Phase"));
        const auto Completion = MakeShared<FJsonObject>();
        Completion->SetStringField(TEXT("submission_kind"), Finish);
        Completion->SetStringField(TEXT("game_id"), Control.Game);
        Completion->SetNumberField(TEXT("battle_round"), 1);
        Completion->SetStringField(TEXT("phase"), TEXT("shooting"));
        Completion->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
        Completion->SetStringField(TEXT("phase_body_status"), TEXT("shooting_phase_complete"));
        Completion->SetArrayField(TEXT("skipped_unit_ids"), {StringValue(MoveDeep), StringValue(MoveScouts)});
        End->SetObjectField(TEXT("payload"), Completion);
    }
    else if (Stage == EHold::Overwatch)
    {
        TSharedPtr<FJsonObject> Reaction;
        const auto ControlBody = LiveCoreOverwatchTest::Projection(Test, Control.Id, Control.Game)
            .Replace(TEXT("viewer-B:Rx.41"), HoldAlias(Stage))
            .Replace(TEXT("window-1"), TEXT("view-window-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
        if (!Wire::ParseObject(ControlBody, Reaction, Error)) { return {}; }
        const auto Source = Reaction->GetObjectField(TEXT("projection"));
        for (const TCHAR* Key : {TEXT("pending_decision"), TEXT("pending_proposal")})
        { View->SetObjectField(Key, Source->GetObjectField(Key)); }
        auto Ref = MakeShared<FJsonObject>();
        Ref->SetStringField(TEXT("reference_kind"), TEXT("decision_option"));
        Ref->SetStringField(TEXT("reference_id"), TEXT("submit_parameterized_payload"));
        Board->SetArrayField(TEXT("legal_candidate_refs"), {MakeShared<FJsonValueObject>(Ref)});
    }
    else if (HoldAction(Stage))
    {
        const TCHAR* Unit = bVehicle ? MoveVehicle : MoveDeep;
        Pending->GetObjectField(TEXT("payload"))->SetStringField(TEXT("unit_instance_id"), Unit);
        Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {StringValue(Unit)});
        UI->SetArrayField(TEXT("selected_entity_ids"), {StringValue(Unit)});
        for (const auto& Value : Options)
        {
            const auto Data = Value->AsObject()->GetObjectField(TEXT("payload"));
            Data->SetStringField(TEXT("unit_instance_id"), Unit);
            if (bVehicle) { Data->SetStringField(TEXT("unit_location"), TEXT("strategic_reserves")); }
        }
        if (bVehicle)
        {
            Options.RemoveAt(1);
            const auto Ingress = Options[0]->AsObject();
            Ingress->SetStringField(TEXT("option_id"), TEXT("ingress"));
            Ingress->SetStringField(TEXT("label"), TEXT("Ingress"));
            const auto Data = Ingress->GetObjectField(TEXT("payload"));
            Data->RemoveField(TEXT("movement_mode"));
            Data->SetStringField(TEXT("movement_phase_action"), TEXT("ingress"));
            Data->SetStringField(TEXT("reserve_kind"), TEXT("strategic_reserves"));
            Data->SetStringField(TEXT("reserve_origin"), TEXT("declare_battle_formations"));
            Constraints->SetArrayField(TEXT("candidate_option_ids"), {StringValue(TEXT("ingress")), StringValue(HoldScouts)});
            Pending->SetArrayField(TEXT("options"), Options);
        }
    }
    else if (Stage != EHold::Pair)
    {
        const int32 Index = bVehicle ? 1 : 0;
        const auto Refs = Board->GetArrayField(TEXT("legal_candidate_refs"));
        Pending->SetArrayField(TEXT("options"), {Options[Index]});
        Board->SetArrayField(TEXT("legal_candidate_refs"), {Refs[Index]});
        Constraints->SetArrayField(TEXT("candidate_option_ids"), {StringValue(bVehicle ? MoveVehicle : MoveDeep)});
    }
    FString Result;
    const auto Writer = TJsonWriterFactory<>::Create(&Result);
    FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
    return Result;
}

static bool OverwatchBoundary(const FLiveCoreState& State, bool bViewerB)
{
    const auto Prompt = State.SetupPrompt(true, false);
    const bool bOffer = bViewerB ? State.DecisionPresentation == ELiveCoreDecisionPresentation::Overwatch &&
        !Prompt && State.Overwatch && State.Overwatch->Opening && !State.Overwatch->Binding && !State.Overwatch->bDiagnostic &&
        State.CurrentDecline() == State.Overwatch && !LiveCoreProtocol::ReviewableStratagem(State) &&
        !State.RequiresDeclineReview() && State.RequestId == HoldAlias(EHold::Overwatch) &&
        State.RequestType == HoldDecision(EHold::Overwatch) && State.Options.IsEmpty() && State.MissionSummary == TEXT("tactical") :
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FixedMovementComplete && NoActions(State) &&
        Prompt && FString(Prompt->Title) == TEXT("Fire Overwatch") &&
        FString(Prompt->Detail) == TEXT("Hand off to Player B for Fire Overwatch.");
    return bOffer && State.Error.IsEmpty() && State.BattleTurn && State.bOpeningDeployment &&
        State.PlayerHeader() == (bViewerB ? TEXT("PLAYER B   /   R1   /   TURN A   /   ACT B") :
            TEXT("PLAYER A   /   R1   /   TURN A   /   ACT B")) &&
        State.Models.Num() == 13 && State.UnplacedModelCount == 1 && State.PublicPoints &&
        State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 1 &&
        State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0 &&
        !State.FixedMovementOffer && !State.Deployment && !State.Shooting && !State.RapidIngress;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedHolds495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedHolds495", CreationFlags)
bool FLiveCoreFixedHolds495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    struct FHoldRoute { bool bVehicleFirst, bHandback; };
    for (const auto& Route : {FHoldRoute{false, false}, FHoldRoute{true, false},
        FHoldRoute{false, true}, FHoldRoute{true, true}})
    {
        const bool bVehicleFirst = Route.bVehicleFirst;
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        const EHold Steps[] = {EHold::Pair, bVehicleFirst ? EHold::VehicleAction : EHold::DeepAction,
            bVehicleFirst ? EHold::DeepOnly : EHold::VehicleOnly,
            bVehicleFirst ? EHold::DeepAction : EHold::VehicleAction, EHold::Overwatch};
        Client->OpenExistingSession(Endpoint, Control.Id);
        if (!TestTrue(TEXT("A opens the issued two-unit list after the Scout hold"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 91, Steps[0], false)) &&
            Access::Respond(Client.Get(), 200, HoldView(*this, Control, 91, Steps[0])) &&
            MovementBoard(State, false))) { return false; }
        const auto OriginalBoard = State.Models;
        const int32 Revisions[] = {91, 96, 103, 109, 118};
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const auto Step = Steps[Index];
            const auto Next = Steps[Index + 1];
            const bool bAction = HoldAction(Step);
            const bool bVehicle = Index < 2 ? bVehicleFirst : !bVehicleFirst;
            const int32 Selected = Step == EHold::Pair && bVehicle ? 1 : 0;
            const TCHAR* Option = bAction ? HoldScouts : bVehicle ? MoveVehicle : MoveDeep;
            const int32 Before = Revisions[Index];
            const int32 After = Revisions[Index + 1];
            if (!TestTrue(TEXT("Separate explicit unit and hold controls, even for the final singleton"),
                MovementBoard(State, false) && State.FixedMovementOffer &&
                State.RequestId == HoldAlias(Step) && State.RequestType == HoldDecision(Step) &&
                State.Options.Num() == (Step == EHold::Pair ? 2 : 1) && State.Options[Selected].Id == Option &&
                State.HasAvailableOption(Option) && !State.HasAvailableOption(TEXT("ingress")) &&
                !State.HasAvailableOption(TEXT("advance")) && !State.HasAvailableOption(TEXT("normal_move"))))
            { return false; }
            const auto& Unit = State.Options[Selected].OfferedUnit;
            const auto Focus = Warhammer::LiveCore::FocusMembers(State, Selected);
            if (!TestTrue(TEXT("Only the deployed group has board focus"),
                Focus.Num() == (bAction || bVehicle ? 0 : 3) && (bAction ? !Unit :
                Unit && Unit->Location == (bVehicle ? ELiveCoreUnitLocation::Reserve : ELiveCoreUnitLocation::Battlefield) &&
                Unit->ModelIds.Num() == (bVehicle ? 1 : 3)))) { return false; }
            if (Route.bHandback && bAction)
            {
                // A second round trip must preserve the verified count even
                // though the first return no longer has a local receipt.
                const int32 RevisionB = Index == 1 ? 61 : 78;
                for (int32 Pass = 0; Pass < 2; ++Pass)
                {
                    if (!TestTrue(TEXT("Hide A's selection and receipt"), Client->BeginPlayerHandoff() &&
                        NoActions(State) && !State.bLastCommandHasOutcome)) { return false; }
                    Client->ContinuePlayerHandoff();
                    if (!TestTrue(TEXT("B can only wait and hand back the pending hold"),
                        Access::Respond(Client.Get(), 200, HoldMetadata(Control, RevisionB, Step, true)) &&
                        Access::Respond(Client.Get(), 200, HoldView(*this, Control, RevisionB, Step, true)) &&
                        MovementBoard(State, true) && NoActions(State) && Client->BeginPlayerHandoff())) { return false; }
                    Client->ContinuePlayerHandoff();
                    if (!TestTrue(TEXT("Return to A's exact action without restoring the previous receipt"),
                        Access::Respond(Client.Get(), 200, HoldMetadata(Control, Before, Step, false)) &&
                        Access::Respond(Client.Get(), 200, HoldView(*this, Control, Before, Step)) &&
                        MovementBoard(State, false) && State.HasAvailableOption(HoldScouts) &&
                        !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0)) { return false; }
                }
            }
            const auto Old = State.FixedMovementOffer;
            Client->Refresh();
            if (!TestTrue(TEXT("Each refresh retires its old delivery"),
                NoActions(State) && Access::Respond(Client.Get(), 200, HoldView(*this, Control, Before, Step)) &&
                MovementBoard(State, false) && State.FixedMovementOffer && State.FixedMovementOffer != Old)) { return false; }
            const auto Good = State;
            Attempts.Reset();
            State.FixedMovementOffer = Old;
            Client->SubmitOption(Option);
            State = Good;
            State.Models[12].PositionInches.X += 1;
            Client->SubmitOption(Option);
            State = Good;
            State.PublicPoints->VictoryB = 1;
            Client->SubmitOption(Option);
            State = Good;
            if (bAction) { State.Options[0].Label = TEXT("Ingress"); }
            else { State.Options[0].OfferedUnit->ModelIds.Reset(); }
            Client->SubmitOption(Option);
            State = Good;
            Client->SubmitOption(TEXT("ingress"));
            Client->SubmitOption(MoveScouts);
            if (!bAction) { Client->SubmitOption(HoldScouts); }
            if (Step != EHold::Pair) { Client->SubmitOption(bVehicle ? MoveDeep : MoveVehicle); }
            if (!TestTrue(TEXT("Changed rows, board, offers or scores and unsupported choices do not submit"),
                Attempts.IsEmpty())) { return false; }
            Client->SubmitOption(Option);
            Client->SubmitOption(Option);
            const auto Original = Access::PendingBody(Client.Get());
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            if (!TestTrue(TEXT("One finite command for the exact issued row"),
                Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && NoActions(State) &&
                Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
                Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before,
                    HoldAlias(Step), Option), ESearchCase::CaseSensitive))) { return false; }
            const auto Receipt = HoldReceipt(Control, Command.CommandId, After, Next);
            // Use a fresh alias so only the original selection count can reject
            // early Overwatch or an extra unit after the last hold.
            const auto Wrong = Next == EHold::Overwatch
                ? (bVehicle ? EHold::DeepOnly : EHold::VehicleOnly) : EHold::Overwatch;
            for (const auto& Bad : {FString(), Receipt.Replace(HoldAlias(Next), SecondRequest),
                HoldReceipt(Control, Command.CommandId, After, Wrong),
                SetupReceipt(Control, Command.CommandId, false, After, TEXT("player-a"),
                    Next == EHold::Overwatch ? TEXT("player-a") : TEXT("player-b"), HoldDecision(Next), HoldAlias(Next))})
            {
                Attempts.Reset();
                if (!TestTrue(TEXT("Uncertain, repeated and mismatched receipts retain the original command"),
                    Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown &&
                    State.bCanReconcile && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
                    NoActions(State) && Attempts.IsEmpty())) { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("Explicit reconciliation reuses the same command"),
                    Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                    Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
            }
            Attempts.Reset();
            if (!TestTrue(TEXT("Only the matching acceptance advances the same viewer"),
                Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandCommitted && State.bLastCommandAccepted &&
                State.AcceptedActionCount == Good.AcceptedActionCount + 1 && NoActions(State) && Attempts.Num() == 1 &&
                !Attempts[0].bMutation && !Attempts[0].bAdministrator)) { return false; }
            const auto Other = !bAction ? (bVehicle ? EHold::DeepAction : EHold::VehicleAction) :
                (bVehicle ? EHold::VehicleOnly : EHold::DeepOnly);
            const auto Result = HoldView(*this, Control, After, Next);
            for (const auto& Bad : {Result.Replace(Hash, Rules), Result.Replace(HoldAlias(Next), HoldAlias(Step)),
                Result.Replace(TEXT("bring_it_down"), TEXT("assassination")),
                HoldView(*this, Control, After, Other).Replace(HoldAlias(Other), HoldAlias(Next)),
                HoldView(*this, Control, After, EHold::Pair).Replace(SecondRequest, HoldAlias(Next))})
            {
                if (!TestTrue(TEXT("Reject wrong unit, repeated pair or changed checkpoint before publishing any action"),
                    Bad != Result && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                    State.bLastCommandAccepted && NoActions(State) && State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff()))
                { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("The accepted checkpoint restores all 13 unchanged poses"),
                Access::Respond(Client.Get(), 200, Result) && State.ProjectionRevision == After &&
                (Next == EHold::Overwatch ? OverwatchBoundary(State, false) : MovementBoard(State, false)))) { return false; }
            for (const auto& Model : OriginalBoard)
            {
                const auto* Same = State.Models.FindByPredicate([&](const auto& Row) { return Row.Id == Model.Id; });
                if (!TestTrue(TEXT("The model stayed in place"), Same && Same->PositionInches == Model.PositionInches &&
                    Same->FacingDegrees == Model.FacingDegrees)) { return false; }
            }
        }
        Attempts.Reset();
        Client->SubmitOption(HoldScouts);
        Client->SubmitOption(TEXT("submit_parameterized_payload"));
        if (!TestTrue(TEXT("Leave B's reaction pending"), Attempts.IsEmpty() && NoActions(State))) { return false; }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedHoldViews495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedHoldViews495", CreationFlags)
bool FLiveCoreFixedHoldViews495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const auto Step : {EHold::DeepOnly, EHold::VehicleOnly, EHold::DeepAction, EHold::VehicleAction, EHold::Overwatch})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        const bool bStop = Step == EHold::Overwatch;
        const bool bVehicle = Step == EHold::VehicleAction || Step == EHold::VehicleOnly;
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        if (!TestTrue(TEXT("B reopens using an independent visible checkpoint"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 61, Step, true)))) { return false; }
        const auto B = HoldView(*this, Control, 61, Step, true);
        TArray<FString> Invalid = {B.Replace(HoldAlias(Step), BattleRequest), B.Replace(TEXT("command_points"), TEXT("other"))};
        if (bStop)
        {
            Invalid.Add(B.Replace(TEXT("\"public_stratagem_use_records\""), TEXT("\"public_stratagem_use_records\":[{}],\"other\"")));
            Invalid.Add(B.Replace(TEXT("core:fire-overwatch"), TEXT("core:rapid-ingress")));
            Invalid.Add(B.Replace(TEXT("end_opponent_movement_phase"), TEXT("end_movement_phase")));
            Invalid.Add(B.Replace(TEXT("view-window-"), TEXT("other-window-")));
            Invalid.Add(B.Replace(TEXT("stratagem_target_submission"), TEXT("stratagem_target_binding")));
            Invalid.Add(B.Replace(TEXT("command_point_cost"), TEXT("other")));
            Invalid.Add(B.Replace(TEXT("declinable"), TEXT("other")));
            Invalid.Add(B.Replace(TEXT("stratagem_target_binding"), TEXT("stratagem_target_submission")));
            Invalid.Add(B.Replace(TEXT("public_stratagem_use_records"), TEXT("other")));
            Invalid.Add(B.Replace(TEXT("public_secondary_mission_card_states"), TEXT("missing_cards")));
            Invalid.Add(B.Replace(TEXT("bring-it-down"), TEXT("assassination")));
            Invalid.Add(B.Replace(TEXT("view-record-"), TEXT("other-record-")));
        }
        else if (HoldAction(Step))
        {
            Invalid.Add(B.Replace(TEXT("movement_inches"), TEXT("other")));
            Invalid.Add(bVehicle ? B.Replace(TEXT("unit_location"), TEXT("other")) :
                B.Replace(TEXT("\"movement_inches\""), TEXT("\"unit_location\":\"battlefield\",\"movement_inches\"")));
            Invalid.Add(bVehicle ? B.Replace(TEXT("declare_battle_formations"), TEXT("other")) :
                B.Replace(TEXT("Normal Move"), TEXT("Ingress")));
        }
        else
        {
            Invalid.Add(B.Replace(TEXT("unit_location"), TEXT("other")));
            Invalid.Add(B.Replace(TEXT("component_unit_instance_ids"), TEXT("other")));
        }
        for (const auto& Bad : Invalid)
        {
            if (!TestTrue(TEXT("Both viewers require the exact current unit or reaction"),
                Bad != B && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                NoActions(State) && !State.BattleTurn && State.Models.IsEmpty() && !State.PublicPoints))
            { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("B waits until the issued reaction and sees only the free response"),
            Access::Respond(Client.Get(), 200, B) && (bStop ? OverwatchBoundary(State, true) :
                NoActions(State) && MovementBoard(State, true) && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor)))
        { return false; }
        Attempts.Reset();
        for (const TCHAR* Choice : {MoveDeep, MoveVehicle, HoldScouts, TEXT("ingress"), TEXT("submit_parameterized_payload")})
        { Client->SubmitOption(Choice); }
        if (!TestTrue(TEXT("No B mutation or stale delivery across the handoff"),
            Attempts.IsEmpty() && Client->BeginPlayerHandoff() && State.bHandoffPending && State.Models.IsEmpty() &&
            NoActions(State) && State.MissionSummary.IsEmpty() && !State.BattleTurn && !State.PublicPoints)) { return false; }
        Client->ContinuePlayerHandoff();
        const auto A = HoldView(*this, Control, 101, Step);
        if (!TestTrue(TEXT("Ready loads A's own checkpoint"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 101, Step, false)) &&
            Access::Respond(Client.Get(), 200, A) && (bStop ? OverwatchBoundary(State, false) : MovementBoard(State, false))))
        { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("The same checkpoint rejects a different valid inventory or changed public offer"),
            NoActions(State) && Access::Respond(Client.Get(), 200, A.Replace(TEXT("bring_it_down"), TEXT("assassination"))) &&
            !State.Error.IsEmpty() && NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("Restore the original view"), Access::Respond(Client.Get(), 200, A) &&
            (bStop ? OverwatchBoundary(State, false) : MovementBoard(State, false)))) { return false; }
        if (HoldAction(Step))
        {
            // Directly opened actions have no selection count. The acceptance
            // identifies the only permissible follow-up before we read it.
            const auto Next = bVehicle ? EHold::Overwatch : EHold::VehicleOnly;
            const auto Other = bVehicle ? EHold::DeepOnly : EHold::Overwatch;
            Client->SubmitOption(HoldScouts);
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            if (!TestTrue(TEXT("An action reopened without its local selection still needs a matching receipt"),
                Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) &&
                Access::Respond(Client.Get(), 200, HoldReceipt(Control, Command.CommandId, 115, Next)) &&
                Access::Respond(Client.Get(), 200, HoldView(*this, Control, 115, Other).Replace(HoldAlias(Other), HoldAlias(Next))) &&
                !State.Error.IsEmpty() && NoActions(State))) { return false; }
            Client->Refresh();
            if (!TestTrue(TEXT("Only the receipt's actual next decision can restore the view"),
                Access::Respond(Client.Get(), 200, HoldView(*this, Control, 115, Next)) &&
                (bVehicle ? OverwatchBoundary(State, false) : MovementBoard(State, false) && State.HasAvailableOption(MoveVehicle))))
            { return false; }
        }
        Client->Shutdown();
    }
    return true;
}

namespace Profile495Tests
{
static FString ShootingView(FAutomationTestBase& Test, const FControl& Control, int32 Revision, EHold Stage, bool bViewerB = false)
{
    return HoldView(Test, Control, Revision, Stage, bViewerB, EFixedPair::AssassinationBringItDown);
}

static bool ShootingBoundary(const FLiveCoreState& State, bool bViewerB, bool bCleanse = false)
{
    const auto Prompt = State.SetupPrompt(true, false);
    const bool bCorrectOffer = bViewerB || bCleanse ? NoActions(State) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FixedShooting &&
        Prompt && FString(Prompt->Title) == TEXT("Shooting") &&
        FString(Prompt->Detail) == (bCleanse ?
            TEXT("Player A's first Shooting choice remains unanswered. Core 49.5.0 rejects End Shooting with Cleanse (HTTP 409).") :
            TEXT("Hand off to Player A to end Shooting.")) :
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.FixedShootingOffer &&
        Prompt && FString(Prompt->Title) == TEXT("End Shooting") &&
        FString(Prompt->Detail) == TEXT("Submit now skips Deep Strike and the Scouts. No unit will fire.") &&
        State.RequestType == HoldDecision(EHold::Shooting) && !State.RequestId.IsEmpty() && State.Options.Num() == 1 &&
        State.HasAvailableOption(EndShooting) && State.Options[0].Label == TEXT("Complete Shooting Phase") &&
        !State.Options[0].OfferedUnit && !State.Options[0].bShowShootingUnitId &&
        State.Options[0].SkippedShootingUnitIds.Num() == 2 &&
        State.Options[0].SkippedShootingUnitIds[0] == MoveDeep && State.Options[0].SkippedShootingUnitIds[1] == MoveScouts &&
        State.FiniteOptionLabel(0) == FString(TEXT("End Shooting and skip 2 units\n")) + MoveDeep + TEXT("\n") + MoveScouts &&
        Warhammer::LiveCore::FocusMembers(State, 0).IsEmpty();
    return bCorrectOffer && State.Error.IsEmpty() && State.bOpeningDeployment && State.BattleTurn &&
        State.MissionSummary == (bViewerB ? TEXT("tactical") : bCleanse ?
            TEXT("fixed: bring_it_down, cleanse") : TEXT("fixed: assassination, bring_it_down")) &&
        !State.FixedMovementOffer && !State.Shooting && !State.Overwatch && !State.TacticalDraw &&
        State.Phase == TEXT("battle / shooting") &&
        State.PlayerHeader() == (bViewerB ? TEXT("PLAYER B   /   R1   /   TURN A   /   ACT A") :
            TEXT("PLAYER A   /   R1   /   TURN A   /   ACT A")) &&
        State.Models.Num() == 13 && State.UnplacedModelCount == 1 && State.PublicPoints &&
        State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 1 &&
        State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedOverwatch495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedOverwatch495", CreationFlags)
bool FLiveCoreFixedOverwatch495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    constexpr auto Reaction = EHold::Overwatch;
    constexpr auto Shooting = EHold::Shooting;
    const auto B = HoldView(*this, Control, 61, Reaction, true);
    const auto Next = HoldView(*this, Control, 74, Shooting, true);
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
    if (!TestTrue(TEXT("B opens the current reaction using B's own metadata"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 61, Reaction, true)) &&
        Access::Respond(Client.Get(), 200, B) && OverwatchBoundary(State, true))) { return false; }
    const auto Old = State.Overwatch;
    Client->Refresh();
    if (!TestTrue(TEXT("Refresh retires the old control, including at the same revision"),
        NoActions(State) && State.Models.IsEmpty() && !State.PublicPoints && !State.BattleTurn &&
        Access::Respond(Client.Get(), 200, B) && OverwatchBoundary(State, true) && State.Overwatch != Old))
    { return false; }
    Attempts.Reset();
    const auto Good = State;
    const auto Offer = State.Overwatch;
    const auto Copy = *Offer;
    if (!TestTrue(TEXT("No stale button, copied offer, target or paid response"),
        !Client->DeclineStratagem(*Old) && !Client->DeclineStratagem(Copy) && !FLiveCoreSessionCreationTestAccess::TryStratagemUse(Client.Get(), *Offer) &&
        LiveCoreProtocol::MakeStratagemUse(State, *Offer, TEXT("unsupported")).IsEmpty())) { return false; }
    for (const TCHAR* Launch : {TEXT(""), TEXT("-WarhammerCoreVersion=49.4.0")})
    {
        auto Other = MakeShared<FLiveCoreSession>(Launch);
        Access::RecordAndBlockRequests(Other.Get(), Attempts);
        Access::MutableState(Other.Get()) = Good;
        Access::BindViewer(Other.Get(), TEXT("player-b"), Control.Game);
        if (!TestTrue(TEXT("Older profiles reject the new delivery"),
            !Other->DeclineStratagem(*Offer) && Attempts.IsEmpty())) { return false; }
        Other->Shutdown();
    }
    const auto Blocked = [&](const TCHAR* Label)
    {
        const bool bBlocked = !Client->DeclineStratagem(*Offer) && Attempts.IsEmpty();
        State = Good;
        return TestTrue(Label, bBlocked);
    };
    State.ViewerPlayerId = TEXT("player-a");
    if (!Blocked(TEXT("Another viewer cannot decline"))) { return false; }
    Access::BindViewer(Client.Get(), TEXT("player-b"), TEXT("another-game"));
    if (!Blocked(TEXT("Another verified game cannot receive the decline"))) { return false; }
    Access::BindViewer(Client.Get(), TEXT("player-b"), Control.Game);
    State.RequestId = SecondRequest;
    if (!Blocked(TEXT("Wrong request"))) { return false; }
    State.ProjectionVersion++;
    if (!Blocked(TEXT("Old delivery"))) { return false; }
    State.SessionRevision++;
    if (!Blocked(TEXT("Wrong revision"))) { return false; }
    State.BattleTurn.Reset();
    if (!Blocked(TEXT("Missing turn"))) { return false; }
    State.PublicPoints->CommandB = 0;
    if (!Blocked(TEXT("Changed balance"))) { return false; }
    State.Models[0].FacingDegrees += 1;
    if (!Blocked(TEXT("Moved model"))) { return false; }
    State.MissionSummary.Reset();
    if (!Blocked(TEXT("Changed missions"))) { return false; }
    State.Options.AddDefaulted();
    if (!Blocked(TEXT("Unexpected option"))) { return false; }
    auto Legacy = MakeShared<FLiveCoreDeclineOffer>(*Offer);
    Legacy->Opening.Reset();
    State.Overwatch = Legacy;
    if (!TestTrue(TEXT("49.4's decline cannot substitute for this delivery"),
        !Client->DeclineStratagem(*Legacy) && LiveCoreProtocol::MakeStratagemDecline(State, *Legacy, TEXT("wrong")).IsEmpty()))
    { return false; }
    State = Good;
    Client->SubmitOption(TEXT("submit_parameterized_payload"));
    Client->SubmitOption(TEXT("decline_stratagem_window"));
    if (!TestTrue(TEXT("The single immediate decline retires its entire delivery"),
        Attempts.IsEmpty() && Client->DeclineStratagem(*Offer) && !Client->DeclineStratagem(*Offer) &&
        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
        Attempts[0].Verb == TEXT("POST") && Attempts[0].Path.EndsWith(TEXT("/commands")) &&
        NoActions(State) && !State.bDisplayDeclineSnapshot && !State.PublicPoints && !State.BattleTurn && State.Models.IsEmpty()))
    { return false; }
    const auto Original = Access::PendingBody(Client.Get());
    Wire::FCommandEnvelope Command;
    Wire::FReadError Error;
    if (!TestTrue(TEXT("Use B's own request alias, command identity and visible revision"),
        Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
        Command.SessionId == Control.Id && Command.ExpectedSessionRevision == 61 && Command.RequestId &&
        *Command.RequestId == HoldAlias(Reaction) && Command.ResultId && *Command.ResultId == Command.CommandId + TEXT("-result") &&
        Command.SubmissionKind == TEXT("parameterized_payload"))) { return false; }
    const auto Submission = Command.Json->GetObjectField(TEXT("submission"));
    const auto Payload = Submission->GetObjectField(TEXT("payload"));
    if (!TestTrue(TEXT("Only the canonical decline, no target, catalog, option or client cost"),
        Submission->Values.Num() == 2 && Payload->Values.Num() == 1 &&
        Payload->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive)))
    { return false; }

    // Only B's own retired requests can invalidate the next alias in B's receipt.
    Access::RetireSetupRequest(Client.Get(), TEXT("player-b"), PrebattleBRequest);
    Access::RetireSetupRequest(Client.Get(), TEXT("player-a"), HoldAlias(Shooting));
    const auto Receipt = HoldReceipt(Control, Command.CommandId, 74, Shooting, true);
    const auto Reused = Receipt.Replace(HoldAlias(Shooting), PrebattleBRequest);
    Attempts.Reset();
    if (!TestTrue(TEXT("B's pre-battle alias cannot identify Shooting in the decline receipt"),
        Access::Respond(Client.Get(), 200, Reused) && State.bUnknown && State.bCanReconcile &&
        !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 && State.SessionRevision == 61 &&
        State.Error.Contains(TEXT("previously accepted request")) && NoActions(State) && Attempts.IsEmpty() &&
        Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    Client->ReconcileUnknown();
    if (!TestTrue(TEXT("Reconcile the original decline after a reused alias"),
        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
        Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    const FString Schema = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics","error":{
        "code":"canonical_schema_invalid","message":"Unexpected schema failure at $.submission."}})");
    for (const auto& Bad : {FString(), Schema, Receipt.Replace(*Control.Game, TEXT("foreign-game")),
        Receipt.Replace(*Command.CommandId, TEXT("other-command")), Receipt.Replace(Rules, Hash),
        Receipt.Replace(HoldAlias(Shooting), HoldAlias(Reaction)), OtherCatalog(Receipt),
        Receipt.Replace(Profiles[2].Build, Profiles[1].Build), Receipt.Replace(Profiles[2].Version, Profiles[1].Version),
        Receipt.Replace(TEXT("\"payload\""), TEXT("\"missing_payload\"")),
        Receipt.Replace(TEXT("submit_parameterized_decision"), TEXT("submit_finite_decision")),
        WrongPlayerVisibility(*this, Receipt, TEXT("may_mutate_lifecycle")),
        WrongPlayerVisibility(*this, Receipt, TEXT("may_submit_decision")),
        Receipt.Replace(HoldDecision(Shooting), TEXT("select_movement_unit")),
        HoldReceipt(Control, Command.CommandId, 61, Shooting, true), HoldReceipt(Control, Command.CommandId, 74, Shooting, false),
        SetupReceipt(Control, Command.CommandId, true, 74, TEXT("player-b"), TEXT("player-b"),
            HoldDecision(Shooting), HoldAlias(Shooting))})
    {
        Attempts.Reset();
        const int32 Status = Bad.IsEmpty() ? 0 : Bad == Schema ? 400 : 200;
        if (!TestTrue(TEXT("Lost responses and mismatched successes preserve the exact command, without auto-retry"),
            Bad != Receipt && Access::Respond(Client.Get(), Status, Bad) && State.LastHttpStatus == Status &&
            State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
            !Client->CanRefresh() && !Client->BeginPlayerHandoff() && NoActions(State) &&
            !Client->DeclineStratagem(*Offer) && Attempts.IsEmpty() && !State.bDisplayDeclineSnapshot &&
            Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("Only explicit reconciliation sends the same player command"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    }
    Attempts.Reset();
    if (!TestTrue(TEXT("One matching receipt requests B's fresh projection"),
        Access::Respond(Client.Get(), 200, Receipt) && !State.bUnknown && State.bLastCommandAccepted &&
        State.bLastCommandCommitted && State.AcceptedActionCount == 1 && State.SessionRevision == 74 &&
        Access::PendingBody(Client.Get()).IsEmpty() && Attempts.Num() == 1 && !Attempts[0].bMutation &&
        !Attempts[0].bAdministrator && Attempts[0].Path.EndsWith(TEXT("/projection")) && NoActions(State))) { return false; }

    TSharedPtr<FJsonObject> Changed;
    if (!Wire::ParseObject(Next, Changed, Error)) { return false; }
    const auto View = Changed->GetObjectField(TEXT("projection"));
    const auto Model = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(TEXT("army-beta:scout-redeploy-unit:1"));
    Model->GetObjectField(TEXT("pose"))->SetNumberField(TEXT("facing_degrees"), 179);
    FString Turned;
    FJsonSerializer::Serialize(Changed.ToSharedRef(), TJsonWriterFactory<>::Create(&Turned));
    Model->GetObjectField(TEXT("pose"))->SetNumberField(TEXT("facing_degrees"), 180);
    View->SetArrayField(TEXT("public_stratagem_use_records"), {MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())});
    FString Spent;
    FJsonSerializer::Serialize(Changed.ToSharedRef(), TJsonWriterFactory<>::Create(&Spent));
    for (const auto& Bad : {Turned, Spent, Next.Replace(Hash, Rules), Next.Replace(HoldAlias(Shooting), HoldAlias(Reaction)),
        ShootingView(*this, Control, 74, Shooting, true),
        Next.Replace(TEXT("bring_it_down"), TEXT("assassination")),
        Next.Replace(TEXT("command_points"), TEXT("missing_points")),
        Next.Replace(TEXT("public_stratagem_use_records"), TEXT("missing_uses")),
        Next.Replace(TEXT("skipped_unit_ids"), TEXT("skipped")),
        Next.Replace(TEXT("shooting_phase_complete"), TEXT("other")),
        Next.Replace(TEXT("CORE Deep Strike Unit"), TEXT("other")),
        Next.Replace(TEXT("reference_id"), TEXT("other_ref")),
        HoldView(*this, Control, 74, Reaction, true).Replace(HoldAlias(Reaction), HoldAlias(Shooting))})
    {
        if (!TestTrue(TEXT("A stale or inconsistent refresh cannot restore B's accepted reaction"),
            Bad != Next && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && State.bLastCommandAccepted &&
            NoActions(State) && !State.BattleTurn && State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff() &&
            !Client->DeclineStratagem(*Offer))) { return false; }
        Client->Refresh();
    }
    if (!TestTrue(TEXT("B receives a read-only view of A's first Shooting choice"),
        Access::Respond(Client.Get(), 200, Next) && ShootingBoundary(State, true, true) && State.AcceptedActionCount == 1))
    { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("Refresh leaves the same choice open"),
        NoActions(State) && Access::Respond(Client.Get(), 200, Next) && ShootingBoundary(State, true, true) &&
        Client->BeginPlayerHandoff() && NoActions(State) && !State.BattleTurn && State.Models.IsEmpty() &&
        !State.PublicPoints && State.MissionSummary.IsEmpty() && !State.bLastCommandHasOutcome)) { return false; }
    Client->ContinuePlayerHandoff();
    const auto A = HoldView(*this, Control, 112, Shooting).Replace(HoldAlias(Shooting), ARequest);
    const auto MetadataA = HoldMetadata(Control, 112, Shooting, false).Replace(HoldAlias(Shooting), ARequest).Replace(Hash, Rules);
    const auto Switched = ShootingView(*this, Control, 112, Shooting).Replace(HoldAlias(Shooting), ARequest).Replace(Hash, Rules);
    if (!TestTrue(TEXT("A different valid pair cannot unlock End Shooting on handoff"),
        Access::Respond(Client.Get(), 200, MetadataA) && Access::Respond(Client.Get(), 200, Switched) &&
        DisplayClearedForHandoff(State) && State.Error.Contains(TEXT("revealed Fixed missions")) && NoActions(State)))
    { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("Ready uses A's independent metadata, hash, alias and revision"),
        Access::Respond(Client.Get(), 200, MetadataA) &&
        Access::Respond(Client.Get(), 200, A.Replace(Hash, Rules)) && ShootingBoundary(State, false, true) &&
        State.ProjectionRevision == 112 && !State.bLastCommandHasOutcome)) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("A can refresh without gaining Shooting authority"),
        Access::Respond(Client.Get(), 200, A.Replace(Hash, Rules)) && ShootingBoundary(State, false, true))) { return false; }
    Attempts.Reset();
    for (const TCHAR* Id : {MoveDeep, MoveScouts, EndShooting, TEXT("decline_stratagem_window")}) { Client->SubmitOption(Id); }
    TestTrue(TEXT("No Shooting selection, completion or old decline for Fixed Cleanse"),
        !Client->DeclineStratagem(*Offer) && Attempts.IsEmpty() && ShootingBoundary(State, false, true) &&
        State.LastHttpStatus == 200 && !State.bLastCommandHasOutcome);
    if (!TestTrue(TEXT("Return to B's Shooting checkpoint"), Client->BeginPlayerHandoff())) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("A later revision cannot repeat B's request"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 75, Shooting, true)) &&
        DisplayClearedForHandoff(State) && State.Error.Contains(TEXT("current request")))) { return false; }
    Client->ContinuePlayerHandoff();
    TestTrue(TEXT("A hash change at B's original revision keeps Shooting private"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 74, Shooting, true).Replace(Hash, Rules)) &&
        DisplayClearedForHandoff(State) && State.Error.Contains(TEXT("verified checkpoint")));
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedOverwatchGuards495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedOverwatchGuards495", CreationFlags)
bool FLiveCoreFixedOverwatchGuards495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    constexpr auto Reaction = EHold::Overwatch;
    const auto B = HoldView(*this, Control, 61, Reaction, true);
    for (const bool bOtherPair : {true, false})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        if (!TestTrue(TEXT("Open B's checkpoint"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 61, Reaction, true)) &&
            Access::Respond(Client.Get(), 200, bOtherPair ?
                HoldView(*this, Control, 61, Reaction, true, EFixedPair::AssassinationCleanse) : B)))
        { return false; }
        Attempts.Reset();
        if (bOtherPair)
        {
            Client->SubmitOption(TEXT("decline_stratagem_window"));
            if (!TestTrue(TEXT("Other Fixed pairs retain the read-only stop"),
                NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FixedMovementComplete &&
                State.BattleTurn && State.Error.IsEmpty() && Attempts.IsEmpty() && Client->BeginPlayerHandoff())) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("A also has no handoff instruction for an unsupported pair"),
                Access::Respond(Client.Get(), 200, HoldMetadata(Control, 101, Reaction, false)) &&
                Access::Respond(Client.Get(), 200, HoldView(*this, Control, 101, Reaction, false, EFixedPair::AssassinationCleanse)) &&
                NoActions(State) && State.Error.IsEmpty() && State.SetupPrompt(true, false) &&
                FString(State.SetupPrompt(true, false)->Detail).Contains(TEXT("remains unanswered")))) { return false; }
            Client->Shutdown();
            continue;
        }
        const auto Offer = State.Overwatch;
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        if (!TestTrue(TEXT("Send one current decline"),
            OverwatchBoundary(State, true) && Client->DeclineStratagem(*Offer) &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49)))
        { return false; }
        // An uncommitted outcome can retain B's original waiting status and unchanged checkpoint.
        const auto Original = Access::PendingBody(Client.Get());
        TSharedPtr<FJsonObject> Outcome;
        if (!Wire::ParseObject(SetupReceipt(Control, Command.CommandId, true, 61, TEXT("player-b"), TEXT("player-b"),
            HoldDecision(Reaction), HoldAlias(Reaction)), Outcome, Error)) { return false; }
        Outcome->SetBoolField(TEXT("accepted"), false);
        Outcome->SetBoolField(TEXT("committed"), false);
        Outcome->SetStringField(TEXT("outcome_code"), TEXT("proposal_invalid"));
        const auto Range = Outcome->GetObjectField(TEXT("event_range"));
        Range->SetStringField(TEXT("from_cursor"), Range->GetStringField(TEXT("to_cursor")));
        FString Rejection, WrongRules;
        FJsonSerializer::Serialize(Outcome.ToSharedRef(), TJsonWriterFactory<>::Create(&Rejection));
        Outcome->GetObjectField(TEXT("session"))->SetStringField(TEXT("ruleset_descriptor_hash"), Hash);
        FJsonSerializer::Serialize(Outcome.ToSharedRef(), TJsonWriterFactory<>::Create(&WrongRules));
        const FString Bare422 = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
            "error":{"code":"proposal_invalid","message":"Submitted proposal was invalid."}})");
        // Even a repeated bare 422 must not enter the deployment editor's recovery path.
        for (const auto& Bad : {Bare422, Bare422, WrongRules})
        {
            Attempts.Reset();
            if (!TestTrue(TEXT("An unbound 422 or wrong ruleset leaves the original decline unresolved"),
                Access::Respond(Client.Get(), 422, Bad) && State.LastHttpStatus == 422 && State.bUnknown &&
                State.bCanReconcile && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
                State.SessionRevision == 61 && State.Error.Contains(TEXT("HTTP 422")) &&
                State.Error.Contains(Bad == Bare422 ? TEXT("proposal_invalid") : TEXT("different ruleset")) &&
                !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && NoActions(State) && Attempts.IsEmpty() &&
                Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Explicit reconciliation resends only the original player command"),
                Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
        }
        if (!TestTrue(TEXT("A bound refusal remains an HTTP 422 with no accepted action"),
            Access::Respond(Client.Get(), 422, Rejection) && State.LastHttpStatus == 422 && State.bLastCommandHasOutcome &&
            !State.bLastCommandAccepted && !State.bLastCommandCommitted && State.AcceptedActionCount == 0 &&
            !State.bUnknown && !State.bCanReconcile && State.Status.Contains(TEXT("Fire Overwatch")) &&
            State.Status.Contains(TEXT("Close and reopen the client")) && !Client->ReturnToStartBinding() &&
            State.SessionRevision == 61 && State.Error.Contains(TEXT("proposal_invalid")) && NoActions(State))) { return false; }
        Client->ReconcileUnknown();
        Client->Refresh();
        TestTrue(TEXT("No automatic continuation, replay or second response"),
            !Client->BeginPlayerHandoff() && !Client->DeclineStratagem(*Offer) && Attempts.Num() == 1);
        Client->Shutdown();
    }
    return true;
}

namespace Profile495Tests
{
static bool DrawBoundary(const FLiveCoreState& State, bool bViewerB)
{
    const auto Prompt = State.SetupPrompt(true, false);
    const bool bCorrect = bViewerB
        ? State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.OpeningDrawOffer && State.TacticalDraw && State.TacticalDraw->Count == 2 &&
            State.RequestType == HoldDecision(EHold::DrawB) && State.Options.Num() == 1 &&
            State.Options[0].Label == TEXT("Draw tactical secondary missions") && State.HasAvailableOption(TEXT("draw")) &&
            State.FiniteOptionLabel(0) == TEXT("Draw 2 Tactical missions")
        : NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FixedShootingComplete;
    return bCorrect && State.Error.IsEmpty() && State.bOpeningDeployment && State.BattleTurn &&
        State.TacticalCards.IsEmpty() && State.Phase == TEXT("battle / command") &&
        State.MissionSummary == (bViewerB ? TEXT("tactical") : TEXT("fixed: assassination, bring_it_down")) &&
        State.PlayerHeader() == (bViewerB ? TEXT("PLAYER B   /   R1   /   TURN B   /   ACT B") :
            TEXT("PLAYER A   /   R1   /   TURN B   /   ACT B")) &&
        Prompt && FString(Prompt->Title) == TEXT("Tactical missions") &&
        FString(Prompt->Detail) == (bViewerB ? TEXT("Draw two Tactical missions for Player B.") :
            TEXT("Hand off to Player B to draw Tactical missions.")) &&
        State.Models.Num() == 13 && State.UnplacedModelCount == 1 && State.PublicPoints &&
        State.PublicPoints->CommandA == 2 && State.PublicPoints->CommandB == 2 &&
        State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedShooting495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedShooting495", CreationFlags)
bool FLiveCoreFixedShooting495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    constexpr auto Reaction = EHold::Overwatch;
    constexpr auto Shooting = EHold::Shooting;
    constexpr auto Draw = EHold::DrawB;
    const auto A = ShootingView(*this, Control, 112, Shooting);
    const auto Next = ShootingView(*this, Control, 149, Draw);
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    Client->OpenExistingSession(Endpoint, Control.Id);
    if (!TestTrue(TEXT("A sees only the Overwatch handoff with Assassination and Bring It Down"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 101, Reaction, false)) &&
        Access::Respond(Client.Get(), 200, ShootingView(*this, Control, 101, Reaction)) &&
        OverwatchBoundary(State, false) && State.MissionSummary == TEXT("fixed: assassination, bring_it_down") &&
        Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State))) { return false; }
    Client->ContinuePlayerHandoff();
    const auto MetadataB = HoldMetadata(Control, 61, Reaction, true);
    const auto ReactionB = ShootingView(*this, Control, 61, Reaction, true);
    for (const auto& Bad : {HoldView(*this, Control, 61, Reaction, true),
        ReactionB.Replace(TEXT("bring-it-down"), TEXT("cleanse")),
        ReactionB.Replace(TEXT("public_secondary_mission_card_states"), TEXT("missing_cards"))})
    {
        if (!TestTrue(TEXT("B needs A's original pair and its two active cards"),
            Bad != ReactionB && Access::Respond(Client.Get(), 200, MetadataB) && Access::Respond(Client.Get(), 200, Bad) &&
            DisplayClearedForHandoff(State) && !State.Error.IsEmpty() && NoActions(State))) { return false; }
        Client->ContinuePlayerHandoff();
    }
    if (!TestTrue(TEXT("B alone can decline the matching Overwatch window"),
        Access::Respond(Client.Get(), 200, MetadataB) && Access::Respond(Client.Get(), 200, ReactionB) &&
        OverwatchBoundary(State, true))) { return false; }
    const auto Decline = State.Overwatch;
    Attempts.Reset();
    Wire::FCommandEnvelope DeclineCommand;
    Wire::FReadError DeclineError;
    if (!TestTrue(TEXT("B declines once and the first projection cannot swap A to Fixed Cleanse"),
        Client->DeclineStratagem(*Decline) && Attempts.Num() == 1 && Attempts[0].bMutation &&
        Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), DeclineCommand, DeclineError, Wire::EWireProfile::Contract49) &&
        DeclineCommand.RequestId && *DeclineCommand.RequestId == HoldAlias(Reaction) && DeclineCommand.ExpectedSessionRevision == 61 &&
        Access::Respond(Client.Get(), 200, HoldReceipt(Control, DeclineCommand.CommandId, 74, Shooting, true)) &&
        Access::Respond(Client.Get(), 200, HoldView(*this, Control, 74, Shooting, true)) && State.bLastCommandAccepted &&
        !State.Error.IsEmpty() && NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("B waits for A after the free decline"),
        Access::Respond(Client.Get(), 200, ShootingView(*this, Control, 74, Shooting, true)) &&
        ShootingBoundary(State, true) && !Client->DeclineStratagem(*Decline) &&
        Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State))) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("A reopens the first Shooting request with completion alone"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 112, Shooting, false)) &&
        Access::Respond(Client.Get(), 200, A) && ShootingBoundary(State, false) && State.RequestId == HoldAlias(Shooting)))
    { return false; }
    const auto Old = State.FixedShootingOffer;
    Client->Refresh();
    if (!TestTrue(TEXT("Refresh retires the old completion even at the same revision"),
        NoActions(State) && State.Models.IsEmpty() && !State.PublicPoints && !State.BattleTurn &&
        Access::Respond(Client.Get(), 200, A) && ShootingBoundary(State, false) && State.FixedShootingOffer != Old))
    { return false; }
    Attempts.Reset();
    const auto Good = State;
    const auto Blocked = [&]()
    {
        Client->SubmitOption(EndShooting);
        State = Good;
        return TestTrue(TEXT("No completion with a stale or inconsistent delivery"), Attempts.IsEmpty());
    };
    State.FixedShootingOffer = Old;
    if (!Blocked()) { return false; }
    State.Options[0].SkippedShootingUnitIds.Swap(0, 1);
    if (!Blocked()) { return false; }
    State.Options[0].Label = TEXT("Select a shooter");
    if (!Blocked()) { return false; }
    State.RequestId = SecondRequest;
    if (!Blocked()) { return false; }
    State.MissionSummary.Reset();
    if (!Blocked()) { return false; }
    State.ViewerPlayerId = TEXT("player-b");
    if (!Blocked()) { return false; }
    State.SessionRevision++;
    if (!Blocked()) { return false; }
    State.BattleTurn.Reset();
    if (!Blocked()) { return false; }
    State.PublicPoints->CommandA = 0;
    if (!Blocked()) { return false; }
    State.Models[0].FacingDegrees += 1;
    if (!Blocked()) { return false; }
    Access::BindViewer(Client.Get(), TEXT("player-a"), TEXT("foreign-game"));
    if (!Blocked()) { return false; }
    Access::BindViewer(Client.Get(), TEXT("player-a"), Control.Game);
    for (const TCHAR* Id : {MoveDeep, MoveScouts, MoveVehicle, TEXT("draw"), TEXT("Complete_shooting_phase")})
    { Client->SubmitOption(Id); }
    if (!TestTrue(TEXT("No shooter selection or invented option"), Attempts.IsEmpty())) { return false; }
    Client->SubmitOption(EndShooting);
    Client->SubmitOption(EndShooting);
    Wire::FCommandEnvelope Command;
    Wire::FReadError Error;
    const auto Original = Access::PendingBody(Client.Get());
    if (!TestTrue(TEXT("One finite submission with A's alias and revision, without a client payload"),
        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && NoActions(State) &&
        State.Models.IsEmpty() && !State.BattleTurn && !State.PublicPoints &&
        Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
        Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, 112,
            HoldAlias(Shooting), EndShooting), ESearchCase::CaseSensitive))) { return false; }
    // Only A's own retired aliases can invalidate the next request in A's receipt.
    Access::RetireSetupRequest(Client.Get(), TEXT("player-a"), HoldAlias(EHold::DeepAction));
    Access::RetireSetupRequest(Client.Get(), TEXT("player-b"), HoldAlias(Draw));
    const auto Receipt = HoldReceipt(Control, Command.CommandId, 149, Draw);
    const auto Reused = Receipt.Replace(HoldAlias(Draw), HoldAlias(EHold::DeepAction));
    for (const auto& Bad : {Reused, FString(), Receipt.Replace(*Command.CommandId, TEXT("other-command")),
        Receipt.Replace(*Control.Game, TEXT("foreign-game")), Receipt.Replace(Rules, Hash), OtherCatalog(Receipt),
        WrongPlayerVisibility(*this, Receipt, TEXT("delay_revisions")),
        WrongPlayerVisibility(*this, Receipt, TEXT("omniscient")),
        Receipt.Replace(HoldDecision(Draw), HoldDecision(Shooting)), Receipt.Replace(HoldAlias(Draw), HoldAlias(Shooting)),
        Receipt.Replace(TEXT("\"payload\""), TEXT("\"missing_payload\"")), HoldReceipt(Control, Command.CommandId, 112, Draw),
        HoldReceipt(Control, Command.CommandId, 149, Draw, true), SetupReceipt(Control, Command.CommandId, false,
            149, TEXT("player-a"), TEXT("player-a"), HoldDecision(Draw), HoldAlias(Draw))})
    {
        Attempts.Reset();
        if (!TestTrue(TEXT("Loss or a mismatched receipt never restores completion or advances the turn"),
            Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) &&
            (Bad != Reused || State.Error.Contains(TEXT("previously accepted request"))) &&
            State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
            Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive) &&
            NoActions(State) && !Client->CanRefresh() && !Client->BeginPlayerHandoff() && Attempts.IsEmpty()))
        { return false; }
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("Explicit reconciliation sends only A's exact original command"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    }
    Attempts.Reset();
    if (!TestTrue(TEXT("An accepted receipt requests only A's projection"),
        Access::Respond(Client.Get(), 200, Receipt) && !State.bUnknown && State.bLastCommandAccepted &&
        State.bLastCommandCommitted && State.AcceptedActionCount == 1 && State.SessionRevision == 149 &&
        Access::PendingBody(Client.Get()).IsEmpty() && Attempts.Num() == 1 && !Attempts[0].bMutation &&
        !Attempts[0].bAdministrator && Attempts[0].Path.EndsWith(TEXT("/projection")) && NoActions(State))) { return false; }
    TSharedPtr<FJsonObject> Changed;
    if (!Wire::ParseObject(Next, Changed, Error)) { return false; }
    const auto View = Changed->GetObjectField(TEXT("projection"));
    const auto Pose = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(TEXT("army-beta:scout-redeploy-unit:1"))->GetObjectField(TEXT("pose"));
    Pose->SetNumberField(TEXT("facing_degrees"), 179);
    FString Turned;
    FJsonSerializer::Serialize(Changed.ToSharedRef(), TJsonWriterFactory<>::Create(&Turned));
    Pose->SetNumberField(TEXT("facing_degrees"), 180);
    View->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject()->SetNumberField(TEXT("command_points"), 1);
    FString WrongPoints;
    FJsonSerializer::Serialize(Changed.ToSharedRef(), TJsonWriterFactory<>::Create(&WrongPoints));
    for (const auto& Bad : {Turned, WrongPoints, Next.Replace(Hash, Rules), Next.Replace(HoldAlias(Draw), HoldAlias(Shooting)),
        HoldView(*this, Control, 149, Draw),
        Next.Replace(TEXT("draw_count"), TEXT("missing_count")), Next.Replace(TEXT("bring-it-down"), TEXT("assassination")),
        Next.Replace(TEXT("Draw tactical secondary missions"), TEXT("Draw one")), Next.Replace(TEXT("confirmation"), TEXT("entity_selection")),
        Next.Replace(TEXT("public_stratagem_use_records"), TEXT("missing_uses")),
        ShootingView(*this, Control, 149, Shooting).Replace(HoldAlias(Shooting), HoldAlias(Draw))})
    {
        if (!TestTrue(TEXT("A mismatched projection cannot restore a committed choice or allow a handoff"),
            Bad != Next && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && State.bLastCommandAccepted &&
            NoActions(State) && State.Models.IsEmpty() && !State.BattleTurn && !Client->CanBeginPlayerHandoff()))
        { return false; }
        Client->Refresh();
    }
    if (!TestTrue(TEXT("Only a matching public view publishes B's unanswered draw"),
        Access::Respond(Client.Get(), 200, Next) && DrawBoundary(State, false) && State.AcceptedActionCount == 1))
    { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("A refreshes and clears the display before handoff"),
        NoActions(State) && Access::Respond(Client.Get(), 200, Next) && DrawBoundary(State, false) &&
        Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State) && NoActions(State) && !State.BattleTurn &&
        !State.PublicPoints)) { return false; }
    Client->ContinuePlayerHandoff();
    const auto B = ShootingView(*this, Control, 98, Draw, true).Replace(HoldAlias(Draw), BRequest).Replace(Hash, Rules);
    if (!TestTrue(TEXT("B uses an independent revision, hash and alias"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 98, Draw, true).Replace(HoldAlias(Draw), BRequest).Replace(Hash, Rules)) &&
        Access::Respond(Client.Get(), 200, B) && DrawBoundary(State, true) && State.ProjectionRevision == 98 &&
        !State.bLastCommandHasOutcome)) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("B refreshes the two-card draw"), Access::Respond(Client.Get(), 200, B) && DrawBoundary(State, true)))
    { return false; }
    Attempts.Reset();
    Client->SubmitOption(EndShooting);
    Client->SubmitOption(TEXT("decline_stratagem_window"));
    TestTrue(TEXT("Only Draw is available on B's turn"), Attempts.IsEmpty() && DrawBoundary(State, true));
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedShootingGuards495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedShootingGuards495", CreationFlags)
bool FLiveCoreFixedShootingGuards495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    constexpr auto Shooting = EHold::Shooting;
    constexpr auto Draw = EHold::DrawB;
    for (bool bViewerB : {true, false})
    {
        const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, Viewer);
        if (!TestTrue(TEXT("Open at the Shooting checkpoint"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 112, Shooting, bViewerB)))) { return false; }
        const auto Body = ShootingView(*this, Control, 112, Shooting, bViewerB);
        Wire::FReadError Error;
        TSharedPtr<FJsonObject> Root;
        if (!Wire::ParseObject(Body, Root, Error)) { return false; }
        const auto View = Root->GetObjectField(TEXT("projection"));
        auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
        Cards.Swap(0, 1);
        View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
        FString ReversedCards;
        FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&ReversedCards));
        Cards.Swap(0, 1);
        View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
        const auto Pending = View->GetObjectField(TEXT("pending_decision"));
        const auto Completion = Pending->GetArrayField(TEXT("options"))[2]->AsObject()->GetObjectField(TEXT("payload"));
        Completion->SetArrayField(TEXT("skipped_unit_ids"),
            {MakeShared<FJsonValueString>(MoveScouts), MakeShared<FJsonValueString>(MoveDeep)});
        FString Reversed;
        FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Reversed));
        for (const auto& Bad : {Reversed, ReversedCards, Body.Replace(EndShooting, TEXT("end_phase")),
            Body.Replace(TEXT("CORE Deep Strike Unit"), TEXT("Other unit")),
            HoldView(*this, Control, 112, Shooting, bViewerB, EFixedPair::AssassinationCleanse),
            Body.Replace(TEXT("bring-it-down"), TEXT("cleanse")),
            Body.Replace(TEXT("bring_it_down"), TEXT("assassination")), Body.Replace(TEXT("strategic_reserves"), TEXT("deep_strike")),
            Body.Replace(TEXT("reference_kind"), TEXT("missing_kind")), Body.Replace(TEXT("candidate_option_ids"), TEXT("other")),
            Body.Replace(TEXT("skipped_unit_ids"), TEXT("missing_units")), Body.Replace(TEXT("shooting_phase_complete"), TEXT("other")),
            Body.Replace(TEXT("public_secondary_mission_card_states"), TEXT("missing_cards"))})
        {
            if (!TestTrue(TEXT("Both players require the original units, order, completion and references"),
                Bad != Body && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
                State.Models.IsEmpty() && !State.BattleTurn && !Client->CanBeginPlayerHandoff())) { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("Only the unchanged inventory is usable"),
            Access::Respond(Client.Get(), 200, Body) && ShootingBoundary(State, bViewerB))) { return false; }
        Attempts.Reset();
        if (bViewerB)
        {
            Client->SubmitOption(EndShooting);
            if (!TestTrue(TEXT("B cannot end A's Shooting"), Attempts.IsEmpty() && ShootingBoundary(State, true)))
            { return false; }
        }
        else
        {
            for (const TCHAR* Launch : {TEXT(""), TEXT("-WarhammerCoreVersion=49.4.0")})
            {
                auto Other = MakeShared<FLiveCoreSession>(Launch);
                Access::RecordAndBlockRequests(Other.Get(), Attempts);
                Access::MutableState(Other.Get()) = State;
                Access::BindViewer(Other.Get(), Viewer, Control.Game);
                Other->SubmitOption(EndShooting);
                if (!TestTrue(TEXT("An older profile cannot reuse this offer"), Attempts.IsEmpty())) { return false; }
                Other->Shutdown();
            }
            Client->SubmitOption(EndShooting);
            Wire::FCommandEnvelope Command;
            if (!Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49))
            { return false; }
            const auto Original = Access::PendingBody(Client.Get());
            TSharedPtr<FJsonObject> Outcome;
            if (!Wire::ParseObject(Identity(Control.Receipt(Command.CommandId, false, Viewer, 112, false, false)), Outcome, Error))
            { return false; }
            const auto Session = Outcome->GetObjectField(TEXT("session"));
            FString WrongRules, Rejection;
            Session->SetStringField(TEXT("ruleset_descriptor_hash"), Hash);
            FJsonSerializer::Serialize(Outcome.ToSharedRef(), TJsonWriterFactory<>::Create(&WrongRules));
            Session->SetStringField(TEXT("ruleset_descriptor_hash"), Rules);
            FJsonSerializer::Serialize(Outcome.ToSharedRef(), TJsonWriterFactory<>::Create(&Rejection));
            Attempts.Reset();
            if (!TestTrue(TEXT("A refusal with the wrong ruleset leaves End Shooting unresolved"),
                Access::Respond(Client.Get(), 422, WrongRules) && State.LastHttpStatus == 422 && State.bUnknown &&
                State.bCanReconcile && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
                State.SessionRevision == 112 && State.Error.Contains(TEXT("different ruleset")) && NoActions(State) &&
                !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && Attempts.IsEmpty() &&
                Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Reconcile End Shooting with A's original command only"),
                Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
            if (!TestTrue(TEXT("A bound refusal remains HTTP 422 with no accepted action"),
                Access::Respond(Client.Get(), 422, Rejection) && State.LastHttpStatus == 422 && State.bLastCommandHasOutcome &&
                !State.bLastCommandAccepted && !State.bLastCommandCommitted && State.AcceptedActionCount == 0 &&
                !State.bUnknown && !State.bCanReconcile && State.Status.Contains(TEXT("Shooting")) &&
                State.Error.Contains(TEXT("proposal_invalid")) && NoActions(State))) { return false; }
            Client->ReconcileUnknown();
            Client->Refresh();
            Client->SubmitOption(EndShooting);
            if (!TestTrue(TEXT("No replay of the rejected completion"), Attempts.Num() == 1)) { return false; }
        }
        Client->Shutdown();

        // Draw requests can belong to A or B. Match the actor even if all aliases agree.
        auto Reopened = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Reopened.Get(), Attempts);
        const auto& Stop = Reopened->GetState();
        Reopened->OpenExistingSession(Endpoint, Control.Id, Viewer);
        const auto WrongActor = DeploymentProjection(Control, bViewerB, 149, ESetupView::Battle)
            .Replace(BattleRequest, HoldAlias(Draw));
        if (!TestTrue(TEXT("B's draw metadata cannot authorize a projection of A's draw"),
            Access::Respond(Reopened.Get(), 200, HoldMetadata(Control, 149, Draw, bViewerB)) &&
            Access::Respond(Reopened.Get(), 200, WrongActor) && !Stop.Error.IsEmpty() && NoActions(Stop))) { return false; }
        Reopened->Refresh();
        if (!TestTrue(TEXT("The Assassination and Bring It Down stop cannot be used with Cleanse"),
            Access::Respond(Reopened.Get(), 200, HoldView(*this, Control, 149, Draw, bViewerB)) &&
            !Stop.Error.IsEmpty() && NoActions(Stop))) { return false; }
        Reopened->Refresh();
        if (!TestTrue(TEXT("Both players reopen the same unanswered draw"),
            Access::Respond(Reopened.Get(), 200, ShootingView(*this, Control, 149, Draw, bViewerB)) && DrawBoundary(Stop, bViewerB)))
        { return false; }
        Attempts.Reset();
        if (!bViewerB) { Reopened->SubmitOption(TEXT("draw")); }
        Reopened->SubmitOption(EndShooting);
        TestTrue(TEXT("A cannot draw and neither player can replay Shooting"), Attempts.IsEmpty());
        Reopened->Shutdown();
    }
    return true;
}

namespace LiveCoreOrdersTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace Profile495Tests
{
// Synthetic round-one continuations. No draw order or recovery alias is
// inferred from a live game. A and B deliberately use unrelated revisions.
enum class EDrawStop { When, Discard, Beacon, Guard, Target, Orders };
enum class EDrawOwner { A, B };

static bool DrawMasked(EDrawStop Stop, bool bViewerB, EDrawOwner Owner)
{
    return bViewerB != (Owner == EDrawOwner::B) && Stop != EDrawStop::Target && Stop != EDrawStop::Orders;
}

static const TCHAR* FollowType(EDrawStop Stop, bool bViewerB, EDrawOwner Owner = EDrawOwner::B)
{
    if (DrawMasked(Stop, bViewerB, Owner)) { return TEXT("hidden_decision"); }
    switch (Stop)
    {
    case EDrawStop::Discard:
    case EDrawStop::When: return TEXT("resolve_tactical_secondary_when_drawn");
    case EDrawStop::Beacon: return TEXT("select_beacon_unit");
    case EDrawStop::Guard: return TEXT("select_burden_of_trust_guard");
    case EDrawStop::Target: return TEXT("select_tempting_target_objective");
    case EDrawStop::Orders: return TEXT("use_stratagem");
    }
    return TEXT("");
}

static FString DrawJson(const TSharedPtr<FJsonObject>& Object)
{
    FString Text;
    FJsonSerializer::Serialize(Object.ToSharedRef(), TJsonWriterFactory<>::Create(&Text));
    return Text;
}

static FString DrawStatus(const FControl& Control, EDrawStop Stop, bool bViewerB, const FString& Command = {},
    EDrawOwner Owner = EDrawOwner::B)
{
    TSharedPtr<FJsonObject> Outcome;
    Wire::FReadError Error;
    const bool bActorB = (Owner == EDrawOwner::B) != (Stop == EDrawStop::Target);
    const auto Receipt = SetupReceipt(Control, Command.IsEmpty() ? FString(TEXT("synthetic-command")) : Command,
        false, bViewerB ? 127 : 176, bViewerB ? TEXT("player-b") : TEXT("player-a"),
        bActorB ? TEXT("player-b") : TEXT("player-a"), FollowType(Stop, bViewerB, Owner),
        bViewerB ? BRequest : ARequest);
    if (!Wire::ParseObject(Receipt, Outcome, Error)) { return {}; }
    const auto Metadata = Outcome->GetObjectField(TEXT("session"));
    const auto Status = Metadata->GetObjectField(TEXT("lifecycle_status"));
    Status->SetStringField(TEXT("stage"), TEXT("battle"));
    Status->SetField(TEXT("message"), MakeShared<FJsonValueNull>());
    if (DrawMasked(Stop, bViewerB, Owner))
    {
        Status->SetField(TEXT("pending_request_id"), MakeShared<FJsonValueNull>());
        Status->SetField(TEXT("actor_id"), MakeShared<FJsonValueNull>());
    }
    return Command.IsEmpty() ? DrawJson(Metadata) : DrawJson(Outcome);
}

// Standard layout 3 has six public markers. Core issues these four choices to the opponent.
constexpr const TCHAR* TemptingObjectives[] = {
    TEXT("take-and-hold-vs-purge-the-foe-layout-3-central-01"),
    TEXT("take-and-hold-vs-purge-the-foe-layout-3-central-02"),
    TEXT("take-and-hold-vs-purge-the-foe-layout-3-expansion-01"),
    TEXT("take-and-hold-vs-purge-the-foe-layout-3-expansion-02")
};
static_assert(UE_ARRAY_COUNT(TemptingObjectives) == 4);

static FString DrawBoard(FAutomationTestBase& Test, const FControl& Control, int32 Revision, bool bViewerB,
    EDrawOwner Owner = EDrawOwner::B, bool bStandardObjectives = false)
{
    Wire::FReadError Error;
    TSharedPtr<FJsonObject> Root, Markers;
    const auto Opening = Owner == EDrawOwner::A ? DeploymentProjection(Control, bViewerB, Revision, ESetupView::Battle) :
        ShootingView(Test, Control, Revision, EHold::DrawB, bViewerB);
    if (!Wire::ParseObject(Opening, Root, Error)) { return {}; }
    if (bStandardObjectives)
    {
        // The checked-in example and Core 49.5 have identical objective maps.
        FString Text;
        TSharedPtr<FJsonObject> Example;
        const auto Path = FPaths::Combine(FPaths::ProjectDir(),
            TEXT("tests/migration/fixtures/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/examples/projections/initial_setup_view_player1.json"));
        if (!FFileHelper::LoadFileToString(Text, *Path) || !Wire::ParseObject(Text, Example, Error))
        { Test.AddError(TEXT("The Standard objective fixture is missing or invalid.")); return {}; }
        Markers = Example->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->
            GetObjectField(TEXT("objectives_by_id"));
    }
    else if (!Wire::ParseObject(TEXT(R"({"central":{"entity_kind":"objective","objective_id":"central","objective_role":"central",
            "marker_diameter_inches":1.57,"position":{"x_inches":22,"y_inches":30,"z_inches":0}}})"), Markers, Error))
    { return {}; }
    Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"))->
        GetObjectField(TEXT("authoritative"))->SetObjectField(TEXT("objectives_by_id"), Markers);
    return DrawJson(Root);
}

static FString DrawView(FAutomationTestBase& Test, const FControl& Control, EDrawStop Stop, bool bViewerB,
    EDrawOwner Owner = EDrawOwner::B, bool bStandardObjectives = false)
{
    Wire::FReadError Error;
    TSharedPtr<FJsonObject> Root;
    const bool bTarget = Stop == EDrawStop::Target;
    if (!Wire::ParseObject(DrawBoard(Test, Control, bViewerB ? 127 : 176, bViewerB, Owner, bTarget || bStandardObjectives),
        Root, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const bool bTacticalA = Owner == EDrawOwner::A;
    const TCHAR* Player = bTacticalA ? TEXT("player-a") : TEXT("player-b");
    const bool bMasked = DrawMasked(Stop, bViewerB, Owner);
    const bool bBeacon = Stop == EDrawStop::Beacon;
    const bool bGuard = Stop == EDrawStop::Guard;
    const TCHAR* Alias = bMasked ? TEXT("hidden-request") : bViewerB ? BRequest : ARequest;
    const TCHAR* Mission = bTarget ? TEXT("a-tempting-target") : bBeacon ? TEXT("beacon") :
        bGuard ? TEXT("burden-of-trust") : Stop == EDrawStop::Orders ? TEXT("cleanse") :
        Stop == EDrawStop::Discard ? TEXT("a-grievous-blow") : TEXT("behind-enemy-lines");
    auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
    const auto FixedCard = Cards[0]->AsObject();
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Card = MakeShared<FJsonObject>(*FixedCard);
        Card->SetStringField(TEXT("player_id"), Player);
        Card->SetStringField(TEXT("mode"), TEXT("tactical"));
        Card->SetStringField(TEXT("secondary_mission_id"), Index == 0 ? Mission : TEXT("no-prisoners"));
        // A mandatory shuffle can leave a replacement with a separate result.
        const bool bReplacement = Index == 0 && Stop == EDrawStop::Orders;
        Card->SetStringField(TEXT("source_result_id"), FString(TEXT("view-result-")) +
            FString::ChrN(64, bReplacement ? TEXT('d') : TEXT('f')));
        if (bReplacement && bViewerB == (Owner == EDrawOwner::B))
        {
            TSharedPtr<FJsonObject> Resolved;
            if (!Wire::ParseObject(TEXT(R"({"beacon_unit_instance_id":null,"guard_selection_battle_round":null,
                "guarded_objective_unit_ids":[],"resolved_guard_objective_ids":[],"tempting_objective_id":null,
                "resolved_objective_control_record_ids":[],"when_drawn_resolved":true})"), Resolved, Error)) { return {}; }
            Card->SetObjectField(TEXT("selection_payload"), Resolved);
        }
        Cards.Insert(MakeShared<FJsonValueObject>(Card), bTacticalA ? Index : Cards.Num());
    }
    View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
    Board->SetStringField(TEXT("request_id"), Alias);
    if (Stop == EDrawStop::Orders)
    {
        TSharedPtr<FJsonObject> Source, Changed;
        if (!LiveCoreOrdersTest::Build(Test, Source, Control.Game)) { return {}; }
        const auto Orders = Source->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        const auto Body = DrawJson(Orders).Replace(TEXT("player-a"), Player)
            .Replace(TEXT("behind-enemy-lines"), Mission).Replace(TEXT("beacon"), TEXT("no-prisoners"));
        if (!Wire::ParseObject(Body, Changed, Error)) { return {}; }
        Changed->SetStringField(TEXT("request_id"), Alias);
        // The shared fixture already has Decline before both New Orders targets.
        View->SetObjectField(TEXT("pending_decision"), Changed);
        return DrawJson(Root);
    }
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    Request->SetStringField(TEXT("request_id"), Alias);
    Request->SetStringField(TEXT("decision_type"), FollowType(Stop, bViewerB, Owner));
    const auto Payload = MakeShared<FJsonObject>();
    Request->SetObjectField(TEXT("payload"), Payload);
    Payload->SetBoolField(TEXT("secret"), !bTarget);
    if (bMasked)
    {
        Request->SetField(TEXT("actor_id"), MakeShared<FJsonValueNull>());
        Request->SetField(TEXT("interaction"), MakeShared<FJsonValueNull>());
        Request->SetArrayField(TEXT("options"), {});
        Payload->SetBoolField(TEXT("hidden"), true);
        return DrawJson(Root);
    }
    Payload->SetStringField(TEXT("player_id"), Player);
    Payload->SetStringField(TEXT("game_id"), Control.Game);
    Payload->SetStringField(TEXT("phase"), TEXT("command"));
    Payload->SetNumberField(TEXT("battle_round"), 1);
    Payload->SetStringField(TEXT("secondary_mission_id"), Mission);
    TArray<TSharedPtr<FJsonValue>> Ids, Options;
    const auto Add = [&](const FString& Id, const FString& Label)
    {
        const auto Option = MakeShared<FJsonObject>();
        Option->SetStringField(TEXT("option_id"), Id);
        Option->SetStringField(TEXT("label"), Label);
        Ids.Add(Option->TryGetField(TEXT("option_id")));
        Options.Add(MakeShared<FJsonValueObject>(Option));
        const auto Copy = MakeShared<FJsonObject>(*Payload);
        Option->SetObjectField(TEXT("payload"), Copy);
        return Copy;
    };
    if (bTarget)
    {
        const TCHAR* Opponent = bTacticalA ? TEXT("player-b") : TEXT("player-a");
        Request->SetStringField(TEXT("actor_id"), Opponent);
        Payload->SetStringField(TEXT("actor_player_id"), Opponent);
        for (const TCHAR* Id : TemptingObjectives)
        {
            const FString Marker(Id);
            Add(TEXT("tempting:") + Marker, TEXT("Select ") + Marker)->SetStringField(TEXT("objective_id"), Marker);
        }
    }
    else if (bBeacon || bGuard)
    {
        if (bGuard)
        {
            Payload->SetStringField(TEXT("objective_id"), TEXT("central"));
            Add(TEXT("skip:central"), TEXT("Skip central"))->SetBoolField(TEXT("skip"), true);
        }
        TArray<TSharedPtr<FJsonValue>> Refs;
        const TArray<FString> Units = bTacticalA ? TArray<FString>{MoveDeep, MoveScouts} :
            TArray<FString>{TEXT("army-beta:scout-redeploy-unit")};
        for (const auto& Unit : Units)
        {
            if (bBeacon)
            {
                Add(TEXT("beacon:") + Unit, TEXT("Beacon ") + Unit)->SetStringField(TEXT("unit_instance_id"), Unit);
                const auto Ref = MakeShared<FJsonObject>();
                Ref->SetStringField(TEXT("reference_kind"), TEXT("decision_option"));
                Ref->SetField(TEXT("reference_id"), Ids.Last());
                Refs.Add(MakeShared<FJsonValueObject>(Ref));
            }
            else
            {
                const auto Guard = Add(TEXT("guard:central:") + Unit, TEXT("Guard central with ") + Unit);
                Guard->SetBoolField(TEXT("skip"), false);
                Guard->SetStringField(TEXT("unit_instance_id"), Unit);
            }
        }
        Board->SetArrayField(TEXT("legal_candidate_refs"), Refs);
    }
    else if (Stop == EDrawStop::Discard)
    {
        Payload->SetStringField(TEXT("active_player_id"), Player);
        Add(TEXT("keep:a-grievous-blow"), TEXT("Keep a-grievous-blow"))->SetStringField(TEXT("action"), TEXT("keep"));
        Add(TEXT("discard:a-grievous-blow"), TEXT("Discard a-grievous-blow"))->SetStringField(TEXT("action"), TEXT("discard"));
    }
    else
    {
        Payload->SetStringField(TEXT("active_player_id"), Player);
        Add(TEXT("keep:behind-enemy-lines"), TEXT("Keep behind-enemy-lines"))->SetStringField(TEXT("action"), TEXT("keep"));
        Add(TEXT("shuffle:behind-enemy-lines"), TEXT("Shuffle behind-enemy-lines"))->SetStringField(TEXT("action"), TEXT("shuffle"));
    }
    Payload->SetArrayField(TEXT("legal_option_ids"), Ids);
    for (const auto& Option : Options)
    { Option->AsObject()->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("legal_option_ids"), Ids); }
    // The request and UI use ID order, independently of the legal list above.
    if (bGuard || Stop == EDrawStop::Discard)
    {
        for (int32 Index = 1; Index < Options.Num(); ++Index)
        {
            Options.Swap(Index - 1, Index);
            Ids.Swap(Index - 1, Index);
        }
    }
    Request->SetArrayField(TEXT("options"), Options);
    const auto UI = Request->GetObjectField(TEXT("interaction"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
    const TCHAR* Label = bBeacon ? TEXT("Confirm Selection") : TEXT("Confirm Option");
    UI->GetObjectField(TEXT("display_hints"))->SetStringField(TEXT("confirm_label"), Label);
    Variant->SetStringField(TEXT("display_label"), Label);
    if (bBeacon) { Limits->SetArrayField(TEXT("entity_kinds"), {MakeShared<FJsonValueString>(TEXT("unit"))}); }
    for (const auto& Descriptor : {UI, Variant})
    {
        Descriptor->SetStringField(TEXT("interaction_kind"), bBeacon ? TEXT("entity_selection") : TEXT("finite_option_list"));
        if (bBeacon) { Descriptor->SetArrayField(TEXT("required_inputs"), {MakeShared<FJsonValueString>(TEXT("selected_entities"))}); }
    }
    return DrawJson(Root);
}

static bool HasTemptingChoices(const FLiveCoreState& State)
{
    if (State.Objectives.Num() != 6 || State.Options.Num() != 4) { return false; }
    for (int32 Index = 0; Index < State.Options.Num(); ++Index)
    {
        const FString Marker(TemptingObjectives[Index]);
        const auto& Row = State.Options[Index];
        if (!Row.bAvailable || !Row.Id.Equals(TEXT("tempting:") + Marker, ESearchCase::CaseSensitive) ||
            !State.FiniteOptionLabel(Index).Equals(TEXT("Select ") + Marker, ESearchCase::CaseSensitive)) { return false; }
    }
    return true;
}

static bool AfterDrawBoundary(const FLiveCoreState& State, EDrawStop Stop, bool bViewerB, EDrawOwner Owner = EDrawOwner::B)
{
    using EPresentation = ELiveCoreDecisionPresentation;
    const bool bHidden = DrawMasked(Stop, bViewerB, Owner);
    const bool bOwnerB = Owner == EDrawOwner::B;
    const bool bActorB = bOwnerB != (Stop == EDrawStop::Target);
    const int32 Points = bOwnerB ? 2 : 1;
    FString Header = bViewerB ? TEXT("PLAYER B") : TEXT("PLAYER A");
    if (!bHidden)
    {
        Header += bOwnerB ? TEXT("   /   R1   /   TURN B") : TEXT("   /   R1   /   TURN A");
        Header += bActorB ? TEXT("   /   ACT B") : TEXT("   /   ACT A");
    }
    const bool bActing = !bHidden && bViewerB == bActorB;
    const auto Presentation = bActing ? EPresentation::FiniteOptions : bHidden ? EPresentation::OpeningHiddenChoice :
        Stop == EDrawStop::Orders ? EPresentation::OpeningNewOrders : EPresentation::OpeningTemptingTarget;
    const auto Prompt = State.SetupPrompt(true, false);
    const TCHAR* Title = Stop == EDrawStop::Orders ? TEXT("Cleanse") : Stop == EDrawStop::Target ?
        TEXT("A Tempting Target") : Stop == EDrawStop::Guard ? TEXT("Burden of Trust") :
        Stop == EDrawStop::Beacon ? TEXT("Beacon") :
        Stop == EDrawStop::Discard ? TEXT("A Grievous Blow") : TEXT("Behind Enemy Lines");
    const bool bWhen = Stop == EDrawStop::When || Stop == EDrawStop::Discard;
    const TCHAR* Heading = bHidden ? TEXT("Tactical missions drawn") : bWhen ? TEXT("When Drawn") :
        Stop == EDrawStop::Orders ? TEXT("New Orders") : Title;
    if (bActing)
    {
        const int32 Rows = Stop == EDrawStop::Target ? 4 : Stop == EDrawStop::Beacon ? (bOwnerB ? 1 : 2) :
            Stop == EDrawStop::Guard ? (bOwnerB ? 2 : 3) : 1;
        const TCHAR* Label = Stop == EDrawStop::Orders ? TEXT("Decline New Orders (free)") :
            Stop == EDrawStop::Guard ? (bOwnerB ? TEXT("Guard central with Scouts") : TEXT("Guard central with Deep Strike")) :
            Stop == EDrawStop::Beacon ? (bOwnerB ? TEXT("Beacon Scouts") : TEXT("Beacon Deep Strike")) :
            Stop == EDrawStop::Discard ? TEXT("Keep A Grievous Blow") : TEXT("Keep Behind Enemy Lines");
        if (!State.OpeningKeepOffer || State.OpeningDrawOffer || State.TacticalDraw || State.Options.Num() != Rows ||
            State.RequestId != (bViewerB ? BRequest : ARequest) || State.RequestType != FollowType(Stop, bViewerB, Owner) ||
            (Stop == EDrawStop::Target ? !HasTemptingChoices(State) : State.FiniteOptionLabel(0) != Label) ||
            (Stop == EDrawStop::Guard && State.FiniteOptionLabel(Rows - 1) != TEXT("Skip central")) ||
            State.Options.ContainsByPredicate([](const auto& Row) { return !Row.bAvailable; }))
        { return false; }
    }
    else if (!NoActions(State)) { return false; }
    return !State.NewOrders && !State.MissionReplacement && State.Error.IsEmpty() &&
        State.DecisionPresentation == Presentation && State.bOpeningDeployment && State.Models.Num() == 13 &&
        State.UnplacedModelCount == 1 && State.PublicPoints && State.PublicPoints->CommandA == Points &&
        State.PublicPoints->CommandB == Points && State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0 &&
        State.TacticalCards.Num() == 2 && State.TacticalCards[0] == Title && State.TacticalCards[1] == TEXT("No Prisoners") &&
        State.OpeningTacticalOwner == (bOwnerB ? TEXT("player-b") : TEXT("player-a")) &&
        State.OpeningTacticalSummary() == FString(bOwnerB ? TEXT("Player B's active Tactical missions\n") :
            TEXT("Player A's active Tactical missions\n")) + Title + TEXT("\nNo Prisoners") &&
        State.MissionSummary == (bOwnerB == bViewerB ? TEXT("tactical") : bOwnerB ?
            TEXT("fixed: assassination, bring_it_down") : TEXT("fixed: bring_it_down, cleanse")) &&
        State.BattleTurn.IsValid() != bHidden && State.PlayerHeader() == Header &&
        Prompt && FString(Prompt->Title) == Heading &&
        (!bHidden || FString(Prompt->Detail) == TEXT("Hand off to the other player for a private choice."));
}

static bool CheckDrawOrder(FAutomationTestBase& Test, FLiveCoreSession& Client, const FString& Next)
{
    TSharedPtr<FJsonObject> Unsorted;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Next, Unsorted, Error)) { return false; }
    const auto View = Unsorted->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
    auto Rows = Pending->GetArrayField(TEXT("options"));
    const auto Type = Pending->GetStringField(TEXT("decision_type"));
    if (Rows.Num() < 2) { return Type == TEXT("select_beacon_unit"); }
    Ids.Swap(0, 1);
    Rows.Swap(0, 1);
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
    Pending->SetArrayField(TEXT("options"), Rows);
    if (Type == TEXT("select_beacon_unit"))
    {
        const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
        auto Refs = Board->GetArrayField(TEXT("legal_candidate_refs"));
        Refs.Swap(0, 1);
        Board->SetArrayField(TEXT("legal_candidate_refs"), Refs);
    }
    const auto& State = Client.GetState();
    if (!Test.TestTrue(TEXT("Unsorted rows remain invalid even with matching interaction IDs"),
        Access::Respond(Client, 200, DrawJson(Unsorted)) && !State.Error.IsEmpty() &&
        State.bLastCommandAccepted && NoActions(State) && State.TacticalCards.IsEmpty() &&
        State.OpeningTacticalOwner.IsEmpty() && !Client.CanBeginPlayerHandoff())) { return false; }
    Client.Refresh();
    return true;
}

// Tempting Target passes the decision to the opponent. The receipt still uses
// the drawing player's request aliases, including that player's retired set.
static bool CheckRetiredDrawRequest(FAutomationTestBase& Test, FLiveCoreSession& Client, EDrawOwner Owner,
    TArray<FOpenRequestAttempt>& Attempts, const FString& Receipt, const FString& Original)
{
    const bool bOwnerB = Owner == EDrawOwner::B;
    const TCHAR* Next = bOwnerB ? BRequest : ARequest;
    const TCHAR* Retired = bOwnerB ? HoldAlias(EHold::Overwatch) : PrebattleRequest;
    Access::RetireSetupRequest(Client, bOwnerB ? TEXT("player-b") : TEXT("player-a"), Retired);
    Access::RetireSetupRequest(Client, bOwnerB ? TEXT("player-a") : TEXT("player-b"), Next);
    const auto Reused = Receipt.Replace(Next, Retired);
    const auto& State = Client.GetState();
    Attempts.Reset();
    if (!Test.TestTrue(TEXT("The drawing player's retired alias cannot identify the opponent's next decision"),
        Reused != Receipt && Access::Respond(Client, 200, Reused) &&
        State.Error.Contains(TEXT("previously accepted request")) && State.bUnknown && State.bCanReconcile &&
        !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 && State.SessionRevision == (bOwnerB ? 98 : 90) &&
        NoActions(State) && State.TacticalCards.IsEmpty() && State.OpeningTacticalOwner.IsEmpty() &&
        !Client.CanRefresh() && !Client.CanBeginPlayerHandoff() && Attempts.IsEmpty() &&
        Access::PendingBody(Client).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    Client.ReconcileUnknown();
    return Test.TestTrue(TEXT("Reconcile only the original draw as its owner"),
        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
        (bOwnerB ? Access::UsesPlayerBCredential(Client) : Access::UsesPlayerACredential(Client)) &&
        Access::PendingBody(Client).Equals(Original, ESearchCase::CaseSensitive));
}

static bool CheckOpeningRefusal(FAutomationTestBase& Test, FLiveCoreSession& Client, const FControl& Control,
    TArray<FOpenRequestAttempt>& Attempts, bool bViewerB, int32 Revision, const TCHAR* Option, const TCHAR* Family)
{
    const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
    const auto& State = Client.GetState();
    Attempts.Reset();
    Client.SubmitOption(Option);
    Wire::FCommandEnvelope Command;
    Wire::FReadError Error;
    const auto Original = Access::PendingBody(Client);
    TSharedPtr<FJsonObject> Outcome;
    if (!Test.TestTrue(TEXT("Prepare a refusal for the current player's issued choice"),
        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
        Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
        Wire::ParseObject(Identity(Control.Receipt(Command.CommandId, false, Viewer, Revision, false, false)), Outcome, Error)))
    { return false; }
    const auto Session = Outcome->GetObjectField(TEXT("session"));
    Session->SetStringField(TEXT("ruleset_descriptor_hash"), Hash);
    const auto WrongRules = DrawJson(Outcome);
    Session->SetStringField(TEXT("ruleset_descriptor_hash"), Rules);
    const auto Refusal = DrawJson(Outcome);
    Attempts.Reset();
    if (!Test.TestTrue(TEXT("A refusal with the wrong ruleset leaves the command unresolved"),
        Access::Respond(Client, 422, WrongRules) && State.LastHttpStatus == 422 && State.bUnknown &&
        State.bCanReconcile && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
        State.SessionRevision == Revision && State.Error.Contains(TEXT("different ruleset")) &&
        NoActions(State) && State.TacticalCards.IsEmpty() && State.OpeningTacticalOwner.IsEmpty() &&
        !Client.CanRefresh() && !Client.CanBeginPlayerHandoff() && Attempts.IsEmpty() &&
        Access::PendingBody(Client).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    Client.ReconcileUnknown();
    if (!Test.TestTrue(TEXT("Reconcile the refusal with the acting player's original command only"),
        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
        (bViewerB ? Access::UsesPlayerBCredential(Client) : Access::UsesPlayerACredential(Client)) &&
        Access::PendingBody(Client).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    for (const TCHAR* Key : {TEXT("delay_revisions"), TEXT("omniscient"),
        TEXT("may_submit_decision"), TEXT("may_mutate_lifecycle")})
    {
        const auto Altered = WrongPlayerVisibility(Test, Refusal, Key);
        Attempts.Reset();
        if (!Test.TestTrue(TEXT("A refusal must match all four player visibility flags"),
            Altered != Refusal && Access::Respond(Client, 422, Altered) && State.LastHttpStatus == 422 &&
            State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
            State.SessionRevision == Revision && State.TacticalCards.IsEmpty() && NoActions(State) && Attempts.IsEmpty() &&
            !Client.CanRefresh() && !Client.CanBeginPlayerHandoff() &&
            Access::PendingBody(Client).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
        Client.ReconcileUnknown();
        if (!Test.TestTrue(TEXT("Only the acting player can reconcile the original command after an invalid refusal"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            (bViewerB ? Access::UsesPlayerBCredential(Client) : Access::UsesPlayerACredential(Client)) &&
            Access::PendingBody(Client).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    }
    if (!Test.TestTrue(TEXT("A bound rejection stays separate from uncertainty"),
        Access::Respond(Client, 422, Refusal) && State.LastHttpStatus == 422 && State.bLastCommandHasOutcome &&
        !State.bUnknown && !State.bCanReconcile && State.Status.Contains(Family) &&
        !State.bLastCommandAccepted && !State.bLastCommandCommitted && State.AcceptedActionCount == 0 &&
        State.Error.Contains(TEXT("proposal_invalid")) && NoActions(State) &&
        State.TacticalCards.IsEmpty() && State.OpeningTacticalOwner.IsEmpty())) { return false; }
    Client.ReconcileUnknown();
    Client.SubmitOption(Option);
    Client.Refresh();
    return Test.TestTrue(TEXT("No rejection replay"), Attempts.Num() == 1);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningDraw495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningDraw495", CreationFlags)
bool FLiveCoreOpeningDraw495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        const auto Stop = EDrawStop::When;
        const auto Masked = DrawStatus(Control, Stop, false);
        const auto Hidden = DrawView(*this, Control, Stop, false);
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
        if (!TestTrue(TEXT("Open directly on A's redacted checkpoint without any earlier receipt"),
            Access::Respond(Client.Get(), 200, Masked) && Access::Respond(Client.Get(), 200, Hidden) &&
            AfterDrawBoundary(State, Stop, false) && Client->BeginPlayerHandoff())) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B's first handoff cannot restore a draw already visible to A"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 98, EHold::DrawB, true)) &&
            Access::Respond(Client.Get(), 200, DrawBoard(*this, Control, 98, true)) &&
            DisplayClearedForHandoff(State) && State.Error.Contains(TEXT("revealed Tactical missions")) && NoActions(State)))
        { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B has a separate revision and the same public hand"),
            Access::Respond(Client.Get(), 200, DrawStatus(Control, Stop, true)) &&
            Access::Respond(Client.Get(), 200, DrawView(*this, Control, Stop, true)) &&
            AfterDrawBoundary(State, Stop, true) && Client->BeginPlayerHandoff())) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("Handback rejects older metadata for the masked player before fetching a board"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 98, EHold::Shooting, false)) &&
            DisplayClearedForHandoff(State) && State.Error.Contains(TEXT("current request")) && NoActions(State)))
        { return false; }
        Client->ContinuePlayerHandoff();
        const auto Drift = Hidden.Replace(TEXT("view-result-ffff"), TEXT("view-result-eeee"));
        if (!TestTrue(TEXT("Unchanged revision and hash cannot cover drift in A's own result aliases"),
            Drift != Hidden && Access::Respond(Client.Get(), 200, Masked) && Access::Respond(Client.Get(), 200, Drift) &&
            DisplayClearedForHandoff(State) && State.Error.Contains(TEXT("same player checkpoint")) && NoActions(State)))
        { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("An identical hidden handback remains read-only"),
            Access::Respond(Client.Get(), 200, Masked) && Access::Respond(Client.Get(), 200, Hidden) &&
            AfterDrawBoundary(State, Stop, false) && State.ProjectionRevision == 176)) { return false; }
        Client->Shutdown();
    }
    for (const auto Stop : {EDrawStop::When, EDrawStop::Discard, EDrawStop::Beacon, EDrawStop::Guard, EDrawStop::Target, EDrawStop::Orders})
    {
        const auto First = DrawBoard(*this, Control, 98, true, EDrawOwner::B, Stop == EDrawStop::Target);
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        if (!TestTrue(TEXT("B reopens the two-card confirmation"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 98, EHold::DrawB, true)) &&
            Access::Respond(Client.Get(), 200, First) && DrawBoundary(State, true))) { return false; }
        Attempts.Reset();
        Client->SubmitOption(TEXT("draw"));
        Client->SubmitOption(TEXT("draw"));
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        const auto Original = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("One finite draw on B's exact request and revision"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            Access::UsesPlayerBCredential(Client.Get()) && NoActions(State) && State.Models.IsEmpty() &&
            !State.PublicPoints && !State.BattleTurn && !Client->CanBeginPlayerHandoff() &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, 98,
                HoldAlias(EHold::DrawB), TEXT("draw")), ESearchCase::CaseSensitive))) { return false; }
        const auto Receipt = DrawStatus(Control, Stop, true, Command.CommandId);
        if (Stop == EDrawStop::Target &&
            !CheckRetiredDrawRequest(*this, Client.Get(), EDrawOwner::B, Attempts, Receipt, Original)) { return false; }
        if (Stop == EDrawStop::When)
        {
            for (const auto& Bad : {FString(), Receipt.Replace(*Command.CommandId, TEXT("another-command")),
                Receipt.Replace(*Control.Game, TEXT("other-game")), Receipt.Replace(Rules, Hash), OtherCatalog(Receipt),
                Receipt.Replace(FollowType(Stop, true), TEXT("draw_tactical_secondary_missions")),
                Receipt.Replace(FollowType(Stop, true), TEXT("select_tempting_target_objective")),
                Receipt.Replace(BRequest, HoldAlias(EHold::DrawB)), Receipt.Replace(TEXT("actor_id"), TEXT("missing_actor")),
                DrawStatus(Control, Stop, false, Command.CommandId),
                HoldReceipt(Control, Command.CommandId, 98, EHold::DrawB, true)})
            {
                Attempts.Reset();
                if (!TestTrue(TEXT("Lost or mismatched draw receipts cannot publish cards or authorize another decision"),
                    Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown &&
                    State.bCanReconcile && NoActions(State) && State.TacticalCards.IsEmpty() && !State.bLastCommandHasOutcome &&
                    !Client->CanRefresh() && !Client->BeginPlayerHandoff() && Attempts.IsEmpty())) { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("Reconciliation uses the original command bytes with B's credential"),
                    Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerBCredential(Client.Get()) &&
                    Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
            }
        }
        Attempts.Reset();
        if (!TestTrue(TEXT("B's receipt requests one projection only"),
            Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            !State.bUnknown && !State.bCanReconcile && State.AcceptedActionCount == 1 && State.SessionRevision == 127 &&
            NoActions(State) && State.TacticalCards.IsEmpty() && Attempts.Num() == 1 && !Attempts[0].bMutation &&
            !Attempts[0].bAdministrator && Attempts[0].Path.EndsWith(TEXT("/projection")))) { return false; }
        const auto Next = DrawView(*this, Control, Stop, true);
        if (!CheckDrawOrder(*this, Client.Get(), Next)) { return false; }
        if (Stop == EDrawStop::When)
        {
            TSharedPtr<FJsonObject> Drift;
            if (!Wire::ParseObject(Next, Drift, Error)) { return false; }
            const auto View = Drift->GetObjectField(TEXT("projection"));
            const auto Pose = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
                ->GetObjectField(TEXT("models_by_id"))->GetObjectField(TEXT("army-beta:scout-redeploy-unit:1"))->GetObjectField(TEXT("pose"));
            Pose->SetNumberField(TEXT("facing_degrees"), 179);
            const auto Turned = DrawJson(Drift);
            Pose->SetNumberField(TEXT("facing_degrees"), 180);
            View->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject()->SetNumberField(TEXT("command_points"), 1);
            for (const auto& Bad : {Turned, DrawJson(Drift), Next.Replace(Hash, Rules),
                Next.Replace(BRequest, HoldAlias(EHold::DrawB)), Next.Replace(TEXT("no-prisoners"), TEXT("behind-enemy-lines")),
                Next.Replace(TEXT("view-result-"), TEXT("unscoped-")), Next.Replace(TEXT("legal_option_ids"), TEXT("wrong_options")),
                Next.Replace(TEXT("keep:behind-enemy-lines"), TEXT("keep:no-prisoners")),
                Next.Replace(TEXT("bring_it_down"), TEXT("assassination")), DrawView(*this, Control, EDrawStop::Beacon, true),
                DrawBoard(*this, Control, 127, true).Replace(HoldAlias(EHold::DrawB), BRequest)})
            {
                if (!TestTrue(TEXT("A committed draw cannot publish a mismatched checkpoint or restore the button"),
                    Bad != Next && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && State.bLastCommandAccepted &&
                    NoActions(State) && State.TacticalCards.IsEmpty() && State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff()))
                { return false; }
                Client->Refresh();
            }
        }
        if (!TestTrue(TEXT("B sees the current cards and an unanswered prompt only"),
            Access::Respond(Client.Get(), 200, Next) && AfterDrawBoundary(State, Stop, true))) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("Refresh clears the hand and restores only this viewer's checkpoint"),
            State.TacticalCards.IsEmpty() && !State.BattleTurn && NoActions(State) &&
            Access::Respond(Client.Get(), 200, Next) && AfterDrawBoundary(State, Stop, true))) { return false; }
        Attempts.Reset();
        Client->SubmitOption(FString(TEXT("tempting:")) + TemptingObjectives[0]);
        for (const TCHAR* Id : {TEXT("draw"), TEXT("shuffle:behind-enemy-lines"),
            TEXT("discard:behind-enemy-lines"), TEXT("discard:a-grievous-blow"),
            TEXT("use-stratagem:new-orders:target:cleanse"), TEXT("replace:cleanse")})
        { Client->SubmitOption(Id); }
        if (!TestTrue(TEXT("No unissued, paid or discard submission and no private state in handoff"),
            Attempts.IsEmpty() && Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State) &&
            State.TacticalCards.IsEmpty() && NoActions(State))) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("A receives only public cards and the appropriate public actor or masked status"),
            Access::Respond(Client.Get(), 200, DrawStatus(Control, Stop, false)) &&
            Access::Respond(Client.Get(), 200, DrawView(*this, Control, Stop, false)) &&
            AfterDrawBoundary(State, Stop, false) && State.ProjectionRevision == 176 && !State.bLastCommandHasOutcome))
        { return false; }
        Attempts.Reset();
        Client->SubmitOption(TEXT("tempting:unknown"));
        Client->SubmitOption(TEXT("keep:behind-enemy-lines"));
        Client->SubmitOption(TEXT("decline_stratagem_window"));
        Client->SubmitOption(TEXT("draw"));
        if (!TestTrue(TEXT("A cannot issue a stale or foreign choice and B can reopen the current offer"),
            Attempts.IsEmpty() && Client->BeginPlayerHandoff() && State.TacticalCards.IsEmpty())) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("Ready reloads B's independent checkpoint"),
            Access::Respond(Client.Get(), 200, DrawStatus(Control, Stop, true)) &&
            Access::Respond(Client.Get(), 200, Next) && AfterDrawBoundary(State, Stop, true) &&
            State.ProjectionRevision == 127 && !State.bLastCommandHasOutcome)) { return false; }
        if (Stop == EDrawStop::When && !CheckOpeningRefusal(*this, Client.Get(), Control, Attempts, true, 127,
            TEXT("keep:behind-enemy-lines"), TEXT("Tactical choice"))) { return false; }
        Client->Shutdown();
        if (!TestTrue(TEXT("Shutdown retires both titles and the turn"), State.TacticalCards.IsEmpty() &&
            !State.BattleTurn && NoActions(State))) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningDrawGuards495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningDrawGuards495", CreationFlags)
bool FLiveCoreOpeningDrawGuards495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
    const auto First = ShootingView(*this, Control, 98, EHold::DrawB, true);
    if (!TestTrue(TEXT("Open B's current offer"), Access::Respond(Client.Get(), 200, HoldMetadata(Control, 98, EHold::DrawB, true)) &&
        Access::Respond(Client.Get(), 200, First) && DrawBoundary(State, true))) { return false; }
    const auto Old = State;
    Client->Refresh();
    if (!TestTrue(TEXT("Same-revision refresh delivers a new offer"),
        NoActions(State) && Access::Respond(Client.Get(), 200, First) && DrawBoundary(State, true) &&
        Old.OpeningDrawOffer != State.OpeningDrawOffer)) { return false; }
    Attempts.Reset();
    const auto Current = State;
    const auto Blocked = [&]()
    {
        Client->SubmitOption(TEXT("draw"));
        State = Current;
        return TestTrue(TEXT("No draw with stale or inconsistent authority"), Attempts.IsEmpty());
    };
    State.OpeningDrawOffer = Old.OpeningDrawOffer;
    if (!Blocked()) { return false; }
    State.TacticalDraw = Old.TacticalDraw;
    if (!Blocked()) { return false; }
    State.TacticalDraw->Count = 1;
    if (!Blocked()) { return false; }
    State.TacticalDraw->GameId.Reset();
    if (!Blocked()) { return false; }
    State.ViewerPlayerId = TEXT("player-a");
    if (!Blocked()) { return false; }
    State.RequestId = ARequest;
    if (!Blocked()) { return false; }
    State.SessionRevision++;
    if (!Blocked()) { return false; }
    State.Options[0].Label.Reset();
    if (!Blocked()) { return false; }
    State.PublicPoints->CommandB = 1;
    if (!Blocked()) { return false; }
    State.BattleTurn.Reset();
    if (!Blocked()) { return false; }
    State.Models[0].FacingDegrees += 1;
    if (!Blocked()) { return false; }
    State.TacticalCards.Add(TEXT("Plunder"));
    if (!Blocked()) { return false; }
    for (const TCHAR* Launch : {TEXT(""), TEXT("-WarhammerCoreVersion=49.4.0")})
    {
        auto Other = MakeShared<FLiveCoreSession>(Launch);
        Access::RecordAndBlockRequests(Other.Get(), Attempts);
        Access::MutableState(Other.Get()) = State;
        Access::BindViewer(Other.Get(), TEXT("player-b"), Control.Game);
        Other->SubmitOption(TEXT("draw"));
        if (!TestTrue(TEXT("Older profiles reject the 49.5.0 draw"), Attempts.IsEmpty())) { return false; }
        Other->Shutdown();
    }
    if (!CheckOpeningRefusal(*this, Client.Get(), Control, Attempts, true, 98, TEXT("draw"), TEXT("Tactical draw")))
    { return false; }
    Client->Shutdown();

    const auto Masked = DrawStatus(Control, EDrawStop::When, false);
    Wire::FReadError Error;
    TSharedPtr<FJsonObject> Private;
    if (!Wire::ParseObject(DrawStatus(Control, EDrawStop::When, true), Private, Error)) { return false; }
    Private->GetObjectField(TEXT("visibility"))->SetStringField(TEXT("player_id"), TEXT("player-a"));
    for (const auto& Bad : {Masked.Replace(TEXT("pending_request_id"), TEXT("missing_request")),
        Masked.Replace(TEXT("actor_id"), TEXT("missing_actor")), DrawJson(Private)})
    {
        LiveCoreProtocol::FMetadata Metadata;
        FString Reason;
        if (!TestFalse(TEXT("A cannot reopen a malformed or private lifecycle"),
            LiveCoreProtocol::ReadExistingSession(Bad, Control.Id, Metadata, Reason, TEXT("player-a"), ECoreProfile::Core495)))
        { return false; }
    }
    auto A = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(A.Get(), Attempts);
    const auto& Waiting = A->GetState();
    A->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
    if (!TestTrue(TEXT("A reopens with null lifecycle actor and alias"), Access::Respond(A.Get(), 200, Masked))) { return false; }
    const auto Hidden = DrawView(*this, Control, EDrawStop::When, false);
    TSharedPtr<FJsonObject> Changed;
    if (!Wire::ParseObject(Hidden, Changed, Error)) { return false; }
    const auto View = Changed->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    const auto LeakedActor = DrawJson(Changed);
    Pending->SetField(TEXT("actor_id"), MakeShared<FJsonValueNull>());
    View->GetArrayField(TEXT("public_secondary_mission_card_states"))[2]->AsObject()->SetObjectField(
        TEXT("selection_payload"), MakeShared<FJsonObject>());
    for (const auto& Bad : {LeakedActor, DrawJson(Changed), Hidden.Replace(TEXT("hidden-request"), ARequest),
        Hidden.Replace(TEXT("secret"), TEXT("missing_secret")), Hidden.Replace(TEXT("interaction"), TEXT("missing_interaction")),
        DrawView(*this, Control, EDrawStop::Target, false)})
    {
        if (!TestTrue(TEXT("A cannot see a mismatched actor, alias, disclosed selection or changed decision"),
            Bad != Hidden && Access::Respond(A.Get(), 200, Bad) && !Waiting.Error.IsEmpty() && !Waiting.BattleTurn &&
            Waiting.TacticalCards.IsEmpty() && NoActions(Waiting) && !A->CanBeginPlayerHandoff())) { return false; }
        A->Refresh();
    }
    TestTrue(TEXT("Only the exact hidden projection restores a public hand"),
        Access::Respond(A.Get(), 200, Hidden) && AfterDrawBoundary(Waiting, EDrawStop::When, false));
    A->Shutdown();
    return true;
}

namespace Profile495Tests
{
static FString DrawAMetadata(const FControl& Control)
{
    TSharedPtr<FJsonObject> Outcome;
    Wire::FReadError Error;
    const FString Body = SetupReceipt(Control, TEXT("synthetic-command"), false, 90, TEXT("player-a"),
        TEXT("player-a"), TEXT("draw_tactical_secondary_missions"), BattleRequest);
    if (!Wire::ParseObject(Body, Outcome, Error)) { return {}; }
    return DrawJson(Outcome->GetObjectField(TEXT("session")));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningDrawA495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningDrawA495", CreationFlags)
bool FLiveCoreOpeningDrawA495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    constexpr auto Owner = EDrawOwner::A;
    for (const auto Stop : {EDrawStop::When, EDrawStop::Discard, EDrawStop::Beacon, EDrawStop::Guard, EDrawStop::Target, EDrawStop::Orders})
    {
        const auto First = DrawBoard(*this, Control, 90, false, Owner, Stop == EDrawStop::Target);
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
        if (!TestTrue(TEXT("A can reopen the issued confirmation without spending either player's CP"),
            Access::Respond(Client.Get(), 200, DrawAMetadata(Control)) &&
            Access::Respond(Client.Get(), 200, First) && DrawABoundary(State, false))) { return false; }
        Attempts.Reset();
        Client->SubmitOption(TEXT("draw"));
        Client->SubmitOption(TEXT("draw"));
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        const auto Original = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("Exactly one finite request for A, with no pending controls or predicted cards"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            Access::UsesPlayerACredential(Client.Get()) && NoActions(State) && State.Models.IsEmpty() &&
            !State.PublicPoints && !State.BattleTurn && !Client->CanBeginPlayerHandoff() &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, 90,
                BattleRequest, TEXT("draw")), ESearchCase::CaseSensitive))) { return false; }
        const auto Receipt = DrawStatus(Control, Stop, false, Command.CommandId, Owner);
        if (Stop == EDrawStop::Target &&
            !CheckRetiredDrawRequest(*this, Client.Get(), Owner, Attempts, Receipt, Original)) { return false; }
        if (Stop == EDrawStop::When)
        {
            for (const auto& Bad : {FString(), Receipt.Replace(ARequest, BattleRequest),
                Receipt.Replace(FollowType(Stop, false, Owner), TEXT("select_tempting_target_objective")),
                Receipt.Replace(Rules, Hash), DrawStatus(Control, Stop, true, Command.CommandId)})
            {
                Attempts.Reset();
                if (!TestTrue(TEXT("A missing receipt, B's receipt or a mismatched checkpoint cannot advance A"),
                    Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown &&
                    State.bCanReconcile && !Client->CanRefresh() && !Client->BeginPlayerHandoff() && NoActions(State) &&
                    State.TacticalCards.IsEmpty() && State.OpeningTacticalOwner.IsEmpty() && Attempts.IsEmpty())) { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("Only explicit reconciliation reuses A's original request"),
                    Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerACredential(Client.Get()) &&
                    Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
            }
        }
        Attempts.Reset();
        if (!TestTrue(TEXT("The accepted draw requests one fresh projection and no further decision"),
            Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            !State.bUnknown && !State.bCanReconcile && State.AcceptedActionCount == 1 && State.SessionRevision == 176 &&
            NoActions(State) && State.TacticalCards.IsEmpty() && Attempts.Num() == 1 && !Attempts[0].bMutation &&
            !Attempts[0].bAdministrator && Attempts[0].Path.EndsWith(TEXT("/projection")))) { return false; }
        const auto Next = DrawView(*this, Control, Stop, false, Owner);
        if (!CheckDrawOrder(*this, Client.Get(), Next)) { return false; }
        if (Stop == EDrawStop::Beacon || Stop == EDrawStop::Guard)
        {
            // Corrupt just the issued choices, keeping every public model unchanged.
            TSharedPtr<FJsonObject> Drift;
            if (!Wire::ParseObject(Next, Drift, Error)) { return false; }
            const auto View = Drift->GetObjectField(TEXT("projection"));
            const auto Pending = View->GetObjectField(TEXT("pending_decision"));
            const auto ScoutRow = Pending->GetArrayField(TEXT("options"))[1]->AsObject();
            ScoutRow->GetObjectField(TEXT("payload"))->SetStringField(TEXT("unit_instance_id"), MoveVehicle);
            const auto Reserved = DrawJson(Drift);
            ScoutRow->GetObjectField(TEXT("payload"))->SetStringField(TEXT("unit_instance_id"), MoveScouts);
            if (Stop == EDrawStop::Beacon)
            {
                View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->
                    GetArrayField(TEXT("legal_candidate_refs")).Last()->AsObject()->SetStringField(
                        TEXT("reference_id"), TEXT("beacon:army-alpha:deep-strike-unit"));
            }
            else { ScoutRow->GetObjectField(TEXT("payload"))->SetBoolField(TEXT("skip"), true); }
            for (const auto& Bad : {Reserved, DrawJson(Drift), Next.Replace(ARequest, BattleRequest),
                Next.Replace(TEXT("view-result-"), TEXT("wrong-result-")),
                Next.Replace(TEXT("no-prisoners"), Stop == EDrawStop::Beacon ? TEXT("beacon") : TEXT("burden-of-trust"))})
            {
                if (!TestTrue(TEXT("Drift cannot reveal an invalid hand or restore an accepted draw"),
                    Bad != Next && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                    State.bLastCommandAccepted && NoActions(State) && State.TacticalCards.IsEmpty() &&
                    State.OpeningTacticalOwner.IsEmpty() && !Client->CanBeginPlayerHandoff())) { return false; }
                Client->Refresh();
            }
        }
        if (!TestTrue(TEXT("A sees two public cards and only the first unanswered prompt"),
            Access::Respond(Client.Get(), 200, Next) && AfterDrawBoundary(State, Stop, false, Owner))) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("Refresh retires and then restores only A's current titles"),
            State.TacticalCards.IsEmpty() && State.OpeningTacticalOwner.IsEmpty() && NoActions(State) &&
            Access::Respond(Client.Get(), 200, Next) && AfterDrawBoundary(State, Stop, false, Owner))) { return false; }
        Attempts.Reset();
        Client->SubmitOption(FString(TEXT("tempting:")) + TemptingObjectives[0]);
        for (const TCHAR* Id : {TEXT("draw"), TEXT("shuffle:behind-enemy-lines"),
            TEXT("discard:behind-enemy-lines"), TEXT("discard:a-grievous-blow"),
            TEXT("use-stratagem:new-orders:target:cleanse"), TEXT("replace:cleanse")})
        { Client->SubmitOption(Id); }
        if (!TestTrue(TEXT("No unsupported continuation and no hand visible during handoff"),
            Attempts.IsEmpty() && Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State) && NoActions(State) &&
            State.TacticalCards.IsEmpty() && State.OpeningTacticalOwner.IsEmpty())) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B receives public cards and only the actor information Core disclosed"),
            Access::Respond(Client.Get(), 200, DrawStatus(Control, Stop, true, {}, Owner)) &&
            Access::Respond(Client.Get(), 200, DrawView(*this, Control, Stop, true, Owner)) &&
            AfterDrawBoundary(State, Stop, true, Owner) && State.ProjectionRevision == 127 && !State.bLastCommandHasOutcome))
        { return false; }
        Attempts.Reset();
        Client->SubmitOption(TEXT("tempting:unknown"));
        Client->SubmitOption(TEXT("keep:behind-enemy-lines"));
        Client->SubmitOption(TEXT("decline_stratagem_window"));
        Client->SubmitOption(TEXT("draw"));
        if (!TestTrue(TEXT("B cannot choose for A or repeat the draw"), Attempts.IsEmpty() && Client->BeginPlayerHandoff() &&
            State.TacticalCards.IsEmpty() && State.OpeningTacticalOwner.IsEmpty())) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("A reopens the same stop on A's own checkpoint"),
            Access::Respond(Client.Get(), 200, DrawStatus(Control, Stop, false, {}, Owner)) &&
            Access::Respond(Client.Get(), 200, Next) && AfterDrawBoundary(State, Stop, false, Owner) &&
            State.ProjectionRevision == 176 && !State.bLastCommandHasOutcome)) { return false; }
        if (Stop == EDrawStop::When && !CheckOpeningRefusal(*this, Client.Get(), Control, Attempts, false, 176,
            TEXT("keep:behind-enemy-lines"), TEXT("Tactical choice"))) { return false; }
        Client->Shutdown();
        if (!TestTrue(TEXT("Shutdown clears the owner, hand and controls"), State.TacticalCards.IsEmpty() &&
            State.OpeningTacticalOwner.IsEmpty() && !State.BattleTurn && NoActions(State))) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningDrawAGuards495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningDrawAGuards495", CreationFlags)
bool FLiveCoreOpeningDrawAGuards495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    const auto First = DeploymentProjection(Control, false, 90, ESetupView::Battle);
    for (const auto& Other : {First.Replace(TEXT("bring_it_down"), TEXT("assassination"))
        .Replace(TEXT("bring-it-down"), TEXT("assassination")),
        DeploymentProjection(Control, false, 90, ESetupView::Battle, false, true)})
    {
        auto Unsupported = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Unsupported.Get(), Attempts);
        Unsupported->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
        const auto& View = Unsupported->GetState();
        if (!TestTrue(TEXT("Other matchups retain the read-only draw"),
            Access::Respond(Unsupported.Get(), 200, DrawAMetadata(Control)) && Access::Respond(Unsupported.Get(), 200, Other) &&
            View.Error.IsEmpty() && NoActions(View) && !View.BattleTurn &&
            View.DecisionPresentation == ELiveCoreDecisionPresentation::PrebattleComplete)) { return false; }
        Attempts.Reset();
        Unsupported->SubmitOption(TEXT("draw"));
        if (!TestTrue(TEXT("No draw outside the standard pair"), Attempts.IsEmpty())) { return false; }
        Unsupported->Shutdown();
    }

    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
    if (!Access::Respond(Client.Get(), 200, DrawAMetadata(Control))) { return false; }
    for (const auto& Bad : {First.Replace(TEXT(R"("command_points":1)"), TEXT(R"("command_points":2)")),
        First.Replace(TEXT(R"("victory_points":0)"), TEXT(R"("victory_points":1)")),
        First.Replace(TEXT("public_stratagem_use_records"), TEXT("missing_records")),
        First.Replace(TEXT("public_secondary_mission_card_states"), TEXT("missing_cards")),
        First.Replace(TEXT("bring-it-down"), TEXT("assassination")),
        First.Replace(TEXT("Draw tactical secondary missions"), TEXT("Draw one")),
        First.Replace(TEXT(R"("option_id":"draw")"), TEXT(R"("option_id":"skip")"))})
    {
        if (!TestTrue(TEXT("A's fresh checkpoint requires the Standard cards, points and exact issued offer"),
            Bad != First && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
            NoActions(State) && State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff())) { return false; }
        Client->Refresh();
    }
    if (!TestTrue(TEXT("Only the complete confirmation is actionable"),
        Access::Respond(Client.Get(), 200, First) && DrawABoundary(State, false))) { return false; }
    const auto Previous = State;
    Client->Refresh();
    if (!TestTrue(TEXT("Equal revisions still retire A's previous binding"),
        NoActions(State) && Access::Respond(Client.Get(), 200, First) && DrawABoundary(State, false) &&
        Previous.OpeningDrawOffer != State.OpeningDrawOffer)) { return false; }
    Attempts.Reset();
    const auto Current = State;
    const auto Blocked = [&]()
    {
        Client->SubmitOption(TEXT("draw"));
        State = Current;
        return TestTrue(TEXT("No submission under changed authority"), Attempts.IsEmpty());
    };
    State.OpeningDrawOffer = Previous.OpeningDrawOffer;
    if (!Blocked()) { return false; }
    State.TacticalDraw = Previous.TacticalDraw;
    if (!Blocked()) { return false; }
    State.TacticalDraw->Viewer = TEXT("player-b");
    if (!Blocked()) { return false; }
    State.PublicPoints->CommandA = 2;
    if (!Blocked()) { return false; }
    State.PublicPoints->CommandB = 2;
    if (!Blocked()) { return false; }
    State.OpeningTacticalOwner = TEXT("player-a");
    if (!Blocked()) { return false; }
    State.BattleTurn.Reset();
    if (!Blocked()) { return false; }
    State.Models[0].FacingDegrees += 1;
    if (!Blocked()) { return false; }
    for (const TCHAR* Launch : {TEXT(""), TEXT("-WarhammerCoreVersion=49.4.0")})
    {
        auto OtherProfile = MakeShared<FLiveCoreSession>(Launch);
        Access::RecordAndBlockRequests(OtherProfile.Get(), Attempts);
        Access::MutableState(OtherProfile.Get()) = State;
        Access::BindViewer(OtherProfile.Get(), TEXT("player-a"), Control.Game);
        OtherProfile->SubmitOption(TEXT("draw"));
        if (!TestTrue(TEXT("Older profiles cannot reuse A's 49.5.0 offer"), Attempts.IsEmpty())) { return false; }
        OtherProfile->Shutdown();
    }
    constexpr auto Owner = EDrawOwner::A;
    if (!CheckOpeningRefusal(*this, Client.Get(), Control, Attempts, false, 90, TEXT("draw"), TEXT("Tactical draw")))
    { return false; }
    Client->Shutdown();

    Wire::FReadError Error;
    constexpr auto Stop = EDrawStop::Beacon;
    auto Waiting = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Waiting.Get(), Attempts);
    const auto& View = Waiting->GetState();
    Waiting->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
    const auto Masked = DrawStatus(Control, Stop, true, {}, Owner);
    if (!Access::Respond(Waiting.Get(), 200, Masked)) { return false; }
    const auto Hidden = DrawView(*this, Control, Stop, true, Owner);
    TSharedPtr<FJsonObject> Changed;
    if (!Wire::ParseObject(Hidden, Changed, Error)) { return false; }
    const auto Projection = Changed->GetObjectField(TEXT("projection"));
    Projection->GetArrayField(TEXT("public_secondary_mission_card_states"))[0]->AsObject()->SetObjectField(
        TEXT("selection_payload"), MakeShared<FJsonObject>());
    for (const auto& Bad : {DrawJson(Changed), Hidden.Replace(TEXT("hidden-request"), BRequest),
        Hidden.Replace(TEXT("actor_id"), TEXT("missing_actor")), Hidden.Replace(TEXT("secret"), TEXT("missing_secret")),
        DrawView(*this, Control, EDrawStop::Target, true, Owner)})
    {
        if (!TestTrue(TEXT("B rejects a disclosed selection or inconsistent hidden decision"),
            Bad != Hidden && Access::Respond(Waiting.Get(), 200, Bad) && !View.Error.IsEmpty() && !View.BattleTurn &&
            View.OpeningTacticalOwner.IsEmpty() && View.TacticalCards.IsEmpty() && NoActions(View))) { return false; }
        Waiting->Refresh();
    }
    if (!TestTrue(TEXT("Only B's masked view restores the public hand"), Access::Respond(Waiting.Get(), 200, Hidden) &&
        AfterDrawBoundary(View, Stop, true, Owner) && Waiting->BeginPlayerHandoff() && DisplayClearedForHandoff(View)))
    { return false; }
    Waiting->ContinuePlayerHandoff();
    // Both masked views lack a BattleTurn. The public pair still identifies who drew.
    if (!TestTrue(TEXT("A masked handoff cannot switch the Fixed player and the drawing player"),
        Access::Respond(Waiting.Get(), 200, DrawStatus(Control, Stop, false, {}, EDrawOwner::B)) &&
        Access::Respond(Waiting.Get(), 200, DrawView(*this, Control, Stop, false, EDrawOwner::B)) &&
        DisplayClearedForHandoff(View) && View.Error.Contains(TEXT("revealed Fixed missions")) &&
        View.OpeningTacticalOwner.IsEmpty() && View.TacticalCards.IsEmpty() && !View.BattleTurn && NoActions(View)))
    { return false; }
    Waiting->ContinuePlayerHandoff();
    TestTrue(TEXT("Ready restores only A's own checkpoint and public mission titles"),
        Access::Respond(Waiting.Get(), 200, DrawStatus(Control, Stop, false, {}, Owner)) &&
        Access::Respond(Waiting.Get(), 200, DrawView(*this, Control, Stop, false, Owner)) &&
        AfterDrawBoundary(View, Stop, false, Owner));
    Waiting->Shutdown();
    return true;
}

namespace LiveCoreMissionReplaceTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace Profile495Tests
{
// Synthetic successive deliveries for one actor. The first Keep can
// trigger a mandatory shuffle of the other card, with a new result alias.
enum class EKeepStep { Choice, AnotherGuard, Orders, Replacement, Movement };

static const TCHAR* KeepAlias(EKeepStep Step)
{
    switch (Step)
    {
    case EKeepStep::Choice: return NextRequest;
    case EKeepStep::AnotherGuard: return PlaceRequest;
    case EKeepStep::Orders: return LastUnit;
    case EKeepStep::Replacement: return LastPlace;
    case EKeepStep::Movement: return ActionRequest;
    }
    return TEXT("");
}

static int32 KeepRevision(EKeepStep Step)
{
    return 180 + 7 * static_cast<int32>(Step);
}

static FString KeepStatus(const FControl& Control, EDrawOwner Owner, EDrawStop Stop, EKeepStep Step,
    const FString& Command = {})
{
    const bool bB = Owner == EDrawOwner::B;
    const auto* Actor = bB ? TEXT("player-b") : TEXT("player-a");
    const auto* Type = Step == EKeepStep::Movement ? TEXT("select_movement_unit") :
        Step == EKeepStep::Replacement ? TEXT("replace_tactical_secondary_mission") :
        Step == EKeepStep::Orders ? TEXT("use_stratagem") : FollowType(Stop, bB, Owner);
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(SetupReceipt(Control, Command.IsEmpty() ? FString(TEXT("open")) : Command,
        false, KeepRevision(Step), Actor, Stop == EDrawStop::Target ? (bB ? TEXT("player-a") : TEXT("player-b")) : Actor,
        Type, KeepAlias(Step)), Root, Error)) { return {}; }
    const auto Session = Root->GetObjectField(TEXT("session"));
    const auto Status = Session->GetObjectField(TEXT("lifecycle_status"));
    Status->SetStringField(TEXT("stage"), TEXT("battle"));
    Status->SetField(TEXT("message"), MakeShared<FJsonValueNull>());
    return Command.IsEmpty() ? DrawJson(Session) : DrawJson(Root);
}

static void KeepRows(const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Rows, bool bGuard)
{
    TArray<TSharedPtr<FJsonValue>> Ids;
    for (const auto& Row : Rows) { Ids.Add(Row->AsObject()->TryGetField(TEXT("option_id"))); }
    Request->SetArrayField(TEXT("options"), Rows);
    Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"))->
        SetArrayField(TEXT("candidate_option_ids"), Ids);
    if (!bGuard) { return; }
    // This follow-up declares Skip before the remaining guard, if any.
    if (Ids.Num() > 1) { Ids.Swap(0, 1); }
    Request->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("legal_option_ids"), Ids);
    for (const auto& Row : Rows)
    { Row->AsObject()->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("legal_option_ids"), Ids); }
}

static FString KeepView(FAutomationTestBase& Test, const FControl& Control, EDrawOwner Owner, EDrawStop Stop,
    EKeepStep Step, bool bStandardObjectives = false)
{
    Wire::FReadError Error;
    TSharedPtr<FJsonObject> Root, Template;
    const bool bB = Owner == EDrawOwner::B;
    const bool bGuard = Stop == EDrawStop::Guard;
    const auto* Player = bB ? TEXT("player-b") : TEXT("player-a");
    const auto* Scouts = bB ? TEXT("army-beta:scout-redeploy-unit") : MoveScouts;
    const auto* Mission = bGuard ? TEXT("burden-of-trust") : Stop == EDrawStop::Beacon ? TEXT("beacon") :
        Stop == EDrawStop::Discard ? TEXT("a-grievous-blow") : TEXT("behind-enemy-lines");
    const auto Base = Step == EKeepStep::Orders ? EDrawStop::Orders : Stop;
    if (!Wire::ParseObject(DrawView(Test, Control, Base, bB, Owner, bStandardObjectives), Root, Error)) { return {}; }
    Root->SetNumberField(TEXT("session_revision"), KeepRevision(Step));
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Setup = View->GetObjectField(TEXT("mission_setup"));
    Setup->SetStringField(TEXT("mission_pack_id"), TEXT("11e-warhammer-event-companion-2026-07"));
    Setup->SetStringField(TEXT("source_id"), TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07"));
    Setup->SetStringField(TEXT("source_version"), TEXT("1.1"));
    const auto Field = View->GetObjectField(TEXT("battlefield_view"));
    const auto Board = Field->GetObjectField(TEXT("interaction"));
    const auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
    const auto First = Cards[bB ? 2 : 0]->AsObject();
    const auto Second = Cards[bB ? 3 : 1]->AsObject();
    First->SetStringField(TEXT("secondary_mission_id"), Mission);
    First->SetStringField(TEXT("source_result_id"), FString(TEXT("view-result-")) + FString::ChrN(64, TEXT('f')));
    if (Stop == EDrawStop::When)
    {
        if (Step == EKeepStep::Choice)
        { Second->SetStringField(TEXT("secondary_mission_id"), TEXT("defend-stronghold")); }
        else { Second->SetStringField(TEXT("source_result_id"), FString(TEXT("view-result-")) + FString::ChrN(64, TEXT('e'))); }
    }
    if (bGuard)
    {
        const auto Objectives = Field->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("objectives_by_id"));
        TSharedPtr<FJsonObject> Extra;
        if (!Wire::ParseObject(DrawJson(Objectives->GetObjectField(TEXT("central"))), Extra, Error)) { return {}; }
        Extra->SetStringField(TEXT("objective_id"), TEXT("east"));
        Extra->SetStringField(TEXT("objective_role"), TEXT("expansion"));
        Extra->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 35);
        Objectives->SetObjectField(TEXT("east"), Extra);
    }
    if (Step != EKeepStep::Choice)
    {
        TSharedPtr<FJsonObject> Resolved;
        if (!Wire::ParseObject(TEXT(R"({"beacon_unit_instance_id":null,"guard_selection_battle_round":null,
            "guarded_objective_unit_ids":[],"resolved_guard_objective_ids":[],"tempting_objective_id":null,
            "resolved_objective_control_record_ids":[],"when_drawn_resolved":true})"), Resolved, Error)) { return {}; }
        if (Stop == EDrawStop::Beacon) { Resolved->SetStringField(TEXT("beacon_unit_instance_id"), Scouts); }
        if (bGuard)
        {
            TArray<TSharedPtr<FJsonValue>> Done = {MakeShared<FJsonValueString>(TEXT("central"))};
            const TArray<TSharedPtr<FJsonValue>> Pair = {Done[0], MakeShared<FJsonValueString>(Scouts)};
            if (Step != EKeepStep::AnotherGuard) { Done.Add(MakeShared<FJsonValueString>(TEXT("east"))); }
            Resolved->SetNumberField(TEXT("guard_selection_battle_round"), 1);
            Resolved->SetArrayField(TEXT("resolved_guard_objective_ids"), Done);
            Resolved->SetArrayField(TEXT("guarded_objective_unit_ids"), {MakeShared<FJsonValueArray>(Pair)});
        }
        First->SetObjectField(TEXT("selection_payload"), Resolved);
    }
    auto Pending = View->GetObjectField(TEXT("pending_decision"));
    if (Stop == EDrawStop::Target)
    {
        // Core sorted the replacement ahead of the kept card. Only the
        // owner sees that Behind Enemy Lines was explicitly kept.
        Second->SetStringField(TEXT("secondary_mission_id"), TEXT("behind-enemy-lines"));
        Second->SetField(TEXT("selection_payload"), First->TryGetField(TEXT("selection_payload")));
        First->SetField(TEXT("selection_payload"), MakeShared<FJsonValueNull>());
        First->SetStringField(TEXT("secondary_mission_id"), TEXT("a-tempting-target"));
        First->SetStringField(TEXT("source_result_id"), FString(TEXT("view-result-")) + FString::ChrN(64, TEXT('e')));
    }
    else if (Step == EKeepStep::AnotherGuard)
    {
        if (!Wire::ParseObject(DrawJson(Pending).Replace(TEXT("central"), TEXT("east")), Pending, Error)) { return {}; }
        auto Rows = Pending->GetArrayField(TEXT("options"));
        Rows.RemoveAt(Rows.Num() - 2); // Remove the assigned Scouts and retain Skip.
        KeepRows(Pending, Rows, true);
    }
    else if (Step == EKeepStep::Orders)
    {
        if (!Wire::ParseObject(DrawJson(Pending).Replace(TEXT("cleanse"), Mission), Pending, Error)) { return {}; }
    }
    else if (Step == EKeepStep::Replacement)
    {
        if (!LiveCoreMissionReplaceTest::Build(Test, Template, Control.Game)) { return {}; }
        const auto Source = Template->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        const auto Body = DrawJson(Source).Replace(TEXT("player-a"), Player).Replace(TEXT("behind-enemy-lines"), TEXT("no-prisoners"))
            .Replace(TEXT("beacon"), Mission);
        if (!Wire::ParseObject(Body, Pending, Error)) { return {}; }
        const auto Rows = Pending->GetArrayField(TEXT("options"));
        KeepRows(Pending, {Rows[0], Rows[2], Rows[1]}, false);
    }
    else if (Step == EKeepStep::Movement)
    {
        if (!Wire::ParseObject(DeploymentProjection(Control, bB, KeepRevision(Step), ESetupView::Battle, true, true),
            Template, Error)) { return {}; }
        const auto Source = Template->GetObjectField(TEXT("projection"));
        const auto Interaction = Source->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
        Pending = Source->GetObjectField(TEXT("pending_decision"));
        const auto Refs = Interaction->GetArrayField(TEXT("legal_candidate_refs"));
        if (bB)
        {
            const auto Rows = Pending->GetArrayField(TEXT("options"));
            KeepRows(Pending, {Rows[1]}, false);
            const auto Text = DrawJson(Pending).Replace(MoveScouts, Scouts).Replace(TEXT("player-a"), Player);
            if (!Wire::ParseObject(Text, Pending, Error)) { return {}; }
            Refs[1]->AsObject()->SetStringField(TEXT("reference_id"), Scouts);
            Board->SetArrayField(TEXT("legal_candidate_refs"), {Refs[1]});
        }
        else { Board->SetArrayField(TEXT("legal_candidate_refs"), Refs); }
        View->SetStringField(TEXT("current_battle_phase"), TEXT("movement"));
    }
    if (Step == EKeepStep::Orders || Step == EKeepStep::Replacement) { Board->SetArrayField(TEXT("legal_candidate_refs"), {}); }
    Board->SetStringField(TEXT("request_id"), KeepAlias(Step));
    Pending->SetStringField(TEXT("request_id"), KeepAlias(Step));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    return DrawJson(Root);
}

// Apply the resolved Tactical hand to this viewer's issued Movement fixture.
static FString WithTacticalHand(FAutomationTestBase& Test, const FControl& Control, const FString& Movement,
    bool bViewerB, bool bLeak)
{
    Wire::FReadError Error;
    TSharedPtr<FJsonObject> Root, Command;
    if (!Wire::ParseObject(Movement, Root, Error) ||
        !Wire::ParseObject(KeepView(Test, Control, EDrawOwner::A, EDrawStop::Beacon, EKeepStep::Movement), Command, Error))
    { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Source = Command->GetObjectField(TEXT("projection"));
    View->SetObjectField(TEXT("mission_setup"), Source->GetObjectField(TEXT("mission_setup")));
    for (const auto* Key : {TEXT("public_secondary_mission_choices"), TEXT("public_secondary_mission_card_states"),
        TEXT("public_stratagem_use_records")})
    { View->SetArrayField(Key, Source->GetArrayField(Key)); }
    View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->SetObjectField(
        TEXT("objectives_by_id"), Source->GetObjectField(TEXT("battlefield_view"))->GetObjectField(
            TEXT("authoritative"))->GetObjectField(TEXT("objectives_by_id")));
    if (bViewerB && !bLeak)
    {
        View->GetArrayField(TEXT("public_secondary_mission_card_states"))[0]->AsObject()->SetField(
            TEXT("selection_payload"), MakeShared<FJsonValueNull>());
    }
    const auto Body = DrawJson(Root);
    return bViewerB ? Body.Replace(TEXT("view-result-fff"), TEXT("view-result-aaa")) : Body;
}

static FString TacticalHoldView(FAutomationTestBase& Test, const FControl& Control, int32 Revision,
    EHold Stage, bool bViewerB = false, bool bLeak = false)
{
    return WithTacticalHand(Test, Control, HoldView(Test, Control, Revision, Stage, bViewerB), bViewerB, bLeak);
}

static bool TacticalHoldBoard(const FLiveCoreState& State, bool bViewerB, bool bReaction)
{
    const auto Prompt = State.SetupPrompt(true, false);
    if (!Prompt || !State.Error.IsEmpty() || !State.bOpeningDeployment || !State.BattleTurn ||
        State.Phase != TEXT("battle / movement") || State.Models.Num() != 13 || State.UnplacedModelCount != 1 ||
        State.MissionSummary != (bViewerB ? TEXT("fixed: bring_it_down, cleanse") : TEXT("tactical")) ||
        State.OpeningTacticalOwner != TEXT("player-a") || State.TacticalCards.Num() != 2 ||
        State.TacticalCards[0] != TEXT("Beacon") || State.TacticalCards[1] != TEXT("No Prisoners") ||
        !State.PublicPoints || State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 1 ||
        State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 || State.OpeningKeepOffer ||
        State.Overwatch || State.CurrentDecline() || State.TacticalDraw || State.RapidIngress || State.Shooting ||
        State.PlayerHeader() != FString::Printf(TEXT("PLAYER %s   /   R1   /   TURN A   /   ACT %s"),
            bViewerB ? TEXT("B") : TEXT("A"), bReaction ? TEXT("B") : TEXT("A"))) { return false; }
    if (bReaction)
    {
        return NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FixedMovementComplete &&
            FString(Prompt->Title) == TEXT("Fire Overwatch") && FString(Prompt->Detail).Contains(TEXT("remains unanswered"));
    }
    return bViewerB ? NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor :
        State.FixedMovementOffer && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningKeep495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningKeep495", CreationFlags)
bool FLiveCoreOpeningKeep495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const auto Owner : {EDrawOwner::A, EDrawOwner::B})
    {
        const bool bB = Owner == EDrawOwner::B;
        const auto* Viewer = bB ? TEXT("player-b") : TEXT("player-a");
        const auto* Scouts = bB ? TEXT("army-beta:scout-redeploy-unit") : MoveScouts;
        // A Keep that replaces Defend Stronghold can lead to a private
        // Beacon or to a public objective choice for the other player.
        for (const bool bPublicTarget : {false, true})
        {
            const auto* Waiting = bB ? TEXT("player-a") : TEXT("player-b");
            const auto* Keep = TEXT("keep:behind-enemy-lines");
            const FString Beacon = FString(TEXT("beacon:")) + Scouts;
            const auto Masked = DrawStatus(Control, EDrawStop::When, !bB, {}, Owner);
            const auto Before = DrawView(*this, Control, EDrawStop::When, !bB, Owner, bPublicTarget)
                .Replace(TEXT("no-prisoners"), TEXT("defend-stronghold"));
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            const auto& State = Client->GetState();
            Client->OpenExistingSession(Endpoint, Control.Id, Waiting);
            if (!TestTrue(TEXT("The waiting player sees the original public pair only"),
                Access::Respond(Client.Get(), 200, Masked) && Access::Respond(Client.Get(), 200, Before) &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::OpeningHiddenChoice &&
                State.TacticalCards.Num() == 2 && State.TacticalCards[0] == TEXT("Behind Enemy Lines") &&
                State.TacticalCards[1] == TEXT("Defend Stronghold") && !State.BattleTurn && NoActions(State))) { return false; }
            const auto WaitingRevision = State.ProjectionRevision;
            if (!Client->BeginPlayerHandoff()) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("Only the owner can Keep Behind Enemy Lines"),
                Access::Respond(Client.Get(), 200, KeepStatus(Control, Owner, EDrawStop::When, EKeepStep::Choice)) &&
                Access::Respond(Client.Get(), 200, KeepView(*this, Control, Owner, EDrawStop::When,
                    EKeepStep::Choice, bPublicTarget)) &&
                State.ViewerPlayerId == Viewer && State.OpeningKeepOffer && State.HasAvailableOption(Keep))) { return false; }
            Client->SubmitOption(Keep);
            Wire::FReadError Error;
            Wire::FCommandEnvelope Command;
            if (!Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49))
            { return false; }

            const auto HandBack = [&](const FString& Metadata, const FString& View)
            {
                Attempts.Reset();
                Client->ContinuePlayerHandoff();
                return Access::Respond(Client.Get(), 200, Metadata) &&
                    (Attempts.Num() == 1 || Access::Respond(Client.Get(), 200, View));
            };
            const auto Cleared = [&]()
            { return !State.Error.IsEmpty() && DisplayClearedForHandoff(State) && State.TacticalCards.IsEmpty() && NoActions(State); };

            if (bPublicTarget)
            {
                const auto Answer = KeepStatus(Control, Owner, EDrawStop::Target, EKeepStep::AnotherGuard, Command.CommandId);
                if (!TestTrue(TEXT("Keep can issue a public choice for the opponent"),
                    Access::Respond(Client.Get(), 200, Answer) &&
                    Access::Respond(Client.Get(), 200, KeepView(*this, Control, Owner, EDrawStop::Target, EKeepStep::AnotherGuard)) &&
                    State.bLastCommandAccepted && State.Error.IsEmpty() && NoActions(State) &&
                    Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State))) { return false; }

                TSharedPtr<FJsonObject> PublicStatus, PublicView;
                if (!Wire::ParseObject(DrawStatus(Control, EDrawStop::Target, !bB, {}, Owner), PublicStatus, Error) ||
                    !Wire::ParseObject(DrawView(*this, Control, EDrawStop::Target, !bB, Owner)
                        .Replace(TEXT("no-prisoners"), TEXT("behind-enemy-lines")), PublicView, Error)) { return false; }
                const auto Advanced = WaitingRevision + 4;
                PublicStatus->SetNumberField(TEXT("session_revision"), Advanced);
                PublicView->SetNumberField(TEXT("session_revision"), Advanced);
                const auto PublicProjection = PublicView->GetObjectField(TEXT("projection"));
                const auto AdvancedHash = FString::ChrN(64, TEXT('3'));
                PublicStatus->SetStringField(TEXT("projection_state_hash"), AdvancedHash);
                PublicView->SetStringField(TEXT("projection_state_hash"), AdvancedHash);
                PublicProjection->SetStringField(TEXT("projection_state_hash"), AdvancedHash);
                const auto Metadata = DrawJson(PublicStatus);
                const auto Pair = PublicProjection->GetArrayField(TEXT("public_secondary_mission_card_states"));
                const auto Shared = DrawJson(PublicView);
                Pair[bB ? 2 : 0]->AsObject()->SetStringField(TEXT("source_result_id"),
                    FString(TEXT("view-result-")) + FString::ChrN(64, TEXT('d')));
                const auto Valid = DrawJson(PublicView);
                const auto Changed = Valid.Replace(TEXT("view-result-ffff"), TEXT("view-result-cccc"));
                if (!TestTrue(TEXT("A later request cannot reuse the draw or change the retained source"),
                    Shared != Valid && Changed != Valid && HandBack(Metadata, Shared) && Attempts.Num() == 2 && Cleared() &&
                    State.Error.Contains(TEXT("draw sources changed")) &&
                    HandBack(Metadata, Changed) && Attempts.Num() == 2 && Cleared() &&
                    State.Error.Contains(TEXT("beyond the mandatory replacement"))) ||
                    !TestTrue(TEXT("The replacement can have this viewer's own distinct alias at a later revision"),
                    HandBack(Metadata, Valid) && State.Error.IsEmpty() && State.ProjectionRevision == Advanced &&
                    State.ViewerPlayerId == Waiting && HasTemptingChoices(State))) { return false; }
                Client->Shutdown();
                continue;
            }

            // Core sorts Beacon ahead of the kept card. Only its owner gets the resolved selection.
            TSharedPtr<FJsonObject> Private, Hidden, Resolved;
            if (!Wire::ParseObject(KeepView(*this, Control, Owner, EDrawStop::Beacon, EKeepStep::Choice)
                    .Replace(NextRequest, PlaceRequest), Private, Error) ||
                !Wire::ParseObject(DrawView(*this, Control, EDrawStop::Beacon, !bB, Owner), Hidden, Error) ||
                !Wire::ParseObject(KeepView(*this, Control, Owner, EDrawStop::When, EKeepStep::Orders), Resolved, Error))
            { return false; }
            const int32 First = bB ? 2 : 0;
            const auto Cards = [](const TSharedPtr<FJsonObject>& Root)
            { return Root->GetObjectField(TEXT("projection"))->GetArrayField(TEXT("public_secondary_mission_card_states")); };
            for (const auto& Root : {Private, Hidden})
            {
                const auto Hand = Cards(Root);
                Hand[First]->AsObject()->SetStringField(TEXT("source_result_id"), FString(TEXT("view-result-")) +
                    FString::ChrN(64, Root == Private ? TEXT('e') : TEXT('d')));
                Hand[First + 1]->AsObject()->SetStringField(TEXT("secondary_mission_id"), TEXT("behind-enemy-lines"));
            }
            Cards(Private)[First + 1]->AsObject()->SetField(TEXT("selection_payload"),
                Cards(Resolved)[First]->AsObject()->TryGetField(TEXT("selection_payload")));
            Private->SetNumberField(TEXT("session_revision"), KeepRevision(EKeepStep::AnotherGuard));
            const auto Receipt = KeepStatus(Control, Owner, EDrawStop::Beacon, EKeepStep::AnotherGuard, Command.CommandId);
            const TArray<FString> Replaced = {TEXT("Beacon"), TEXT("Behind Enemy Lines")};
            const auto NewHand = DrawJson(Private);
            const auto Borrowed = NewHand.Replace(*(FString(TEXT("view-result-")) + FString::ChrN(64, TEXT('e'))),
                *(FString(TEXT("view-result-")) + FString::ChrN(64, TEXT('f'))));
            if (!TestTrue(TEXT("A mandatory replacement cannot reuse the original draw result"),
                Borrowed != NewHand && Access::Respond(Client.Get(), 200, Receipt) &&
                Access::Respond(Client.Get(), 200, Borrowed) && State.bLastCommandAccepted &&
                !State.Error.IsEmpty() && NoActions(State) && State.TacticalCards.IsEmpty())) { return false; }
            Client->Refresh();
            if (!TestTrue(TEXT("The owner's accepted Keep leads to a private Beacon choice"),
                Access::Respond(Client.Get(), 200, NewHand) &&
                State.bLastCommandAccepted && State.OpeningKeepOffer && State.HasAvailableOption(Beacon) &&
                State.TacticalCards == Replaced && Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State) &&
                NoActions(State) && State.TacticalCards.IsEmpty())) { return false; }

            const auto UnchangedHash = DrawJson(Hidden);
            const auto NewHash = FString::ChrN(64, TEXT('2'));
            const auto Metadata = Masked.Replace(Hash, *NewHash);
            const auto After = UnchangedHash.Replace(Hash, *NewHash);
            const auto Reused = After.Replace(*(FString(TEXT("view-result-")) + FString::ChrN(64, TEXT('d'))),
                *(FString(TEXT("view-result-")) + FString::ChrN(64, TEXT('f'))));
            const auto Drift = After.Replace(TEXT("view-result-ffff"), TEXT("view-result-cccc"));
            if (!TestTrue(TEXT("A replacement requires a new masked hash"), HandBack(Masked, UnchangedHash) && Cleared()) ||
                !TestTrue(TEXT("A replacement cannot share the kept card's source in the waiting view"),
                    Reused != After && HandBack(Metadata, Reused) && Attempts.Num() == 2 && Cleared()) ||
                !TestTrue(TEXT("The kept card must retain the waiting player's result alias"),
                    Drift != After && HandBack(Metadata, Drift) && Attempts.Num() == 2 && Cleared())) { return false; }
            if (!TestTrue(TEXT("The same masked revision now shows the new public pair and no private choice"),
                HandBack(Metadata, After) && State.Error.IsEmpty() && State.ViewerPlayerId == Waiting &&
                State.ProjectionRevision == WaitingRevision && State.SessionRevision == WaitingRevision &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::OpeningHiddenChoice &&
                State.OpeningTacticalOwner == Viewer && State.TacticalCards == Replaced && !State.BattleTurn &&
                !State.bLastCommandHasOutcome && !State.NewOrders && !State.MissionReplacement && NoActions(State))) { return false; }
            Attempts.Reset();
            Client->SubmitOption(Keep);
            Client->SubmitOption(Beacon);
            if (!TestTrue(TEXT("Neither private option can be submitted by the waiting player"), Attempts.IsEmpty())) { return false; }
            Client->Shutdown();
        }
        for (const auto Stop : {EDrawStop::When, EDrawStop::Discard, EDrawStop::Beacon, EDrawStop::Guard})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            auto& State = Access::MutableState(Client.Get());
            Client->OpenExistingSession(Endpoint, Control.Id, Viewer);
            if (!TestTrue(TEXT("Reopen the authenticated private offer"),
                Access::Respond(Client.Get(), 200, KeepStatus(Control, Owner, Stop, EKeepStep::Choice)) &&
                Access::Respond(Client.Get(), 200, KeepView(*this, Control, Owner, Stop, EKeepStep::Choice)) &&
                State.OpeningKeepOffer && State.TacticalCards.Num() == 2)) { return false; }
            TArray<EKeepStep> Steps = {EKeepStep::Choice};
            if (Stop == EDrawStop::Guard) { Steps.Add(EKeepStep::AnotherGuard); }
            Steps.Add(EKeepStep::Orders);
            Steps.Add(EKeepStep::Replacement);
            Steps.Add(EKeepStep::Movement);
            for (int32 Index = 0; Index + 1 < Steps.Num(); ++Index)
            {
                const auto Step = Steps[Index];
                const auto Next = Steps[Index + 1];
                const FString Id = Step == EKeepStep::Orders ? FString(TEXT("decline_stratagem_window")) :
                    Step == EKeepStep::Replacement ? FString(TEXT("decline_tactical_secondary_replacement")) :
                    Step == EKeepStep::AnotherGuard ? FString(TEXT("skip:east")) :
                    Stop == EDrawStop::Guard ? FString(TEXT("guard:central:")) + Scouts :
                    Stop == EDrawStop::Beacon ? FString(TEXT("beacon:")) + Scouts :
                    Stop == EDrawStop::Discard ? FString(TEXT("keep:a-grievous-blow")) : FString(TEXT("keep:behind-enemy-lines"));
                const auto Prompt = State.SetupPrompt(true, false);
                if (!TestTrue(TEXT("Each choice needs a fresh issued row and its own request"),
                    Prompt && State.OpeningKeepOffer && State.RequestId == KeepAlias(Step) &&
                    State.ProjectionRevision == KeepRevision(Step) && State.HasAvailableOption(Id) &&
                    State.AcceptedActionCount == Index && !State.NewOrders && !State.MissionReplacement &&
                    !State.TacticalDraw && !State.OpeningDrawOffer && State.OpeningTacticalOwner == Viewer &&
                    State.TacticalCards.Num() == 2 && !State.FiniteOptionLabel(0).IsEmpty())) { return false; }
                if (Step == EKeepStep::AnotherGuard)
                {
                    if (!TestTrue(TEXT("The assigned Scouts disappear. B has Skip alone"),
                        State.Options.Num() == (bB ? 1 : 2) && State.FiniteOptionLabel(bB ? 0 : 1) == TEXT("Skip east") &&
                        (bB || State.FiniteOptionLabel(0) == TEXT("Guard east with Deep Strike")))) { return false; }
                }
                if (Step == EKeepStep::Replacement || Step == EKeepStep::Orders)
                {
                    if (!TestTrue(TEXT("Only the current free decline is available"),
                        State.Options.Num() == 1 && State.FiniteOptionLabel(0) == (Step == EKeepStep::Orders ?
                            TEXT("Decline New Orders (free)") : TEXT("Decline replacement (free)")))) { return false; }
                }
                Attempts.Reset();
                const auto Original = State;
                State.TacticalCards[0] = TEXT("Assassination");
                Client->SubmitOption(Id);
                State = Original;
                State.BattleTurn.Reset();
                Client->SubmitOption(Id);
                State = Original;
                ++State.ProjectionVersion;
                Client->SubmitOption(Id);
                State = Original;
                State.Models[0].FacingDegrees += 1;
                Client->SubmitOption(Id);
                State = Original;
                State.Objectives.Reset();
                Client->SubmitOption(Id);
                State = Original;
                State.Options[0].Label = TEXT("Different choice");
                Client->SubmitOption(Id);
                State = Original;
                State.PublicPoints->CommandA += 1;
                Client->SubmitOption(Id);
                State = Original;
                for (const TCHAR* Blocked : {TEXT("draw"), TEXT("shuffle:behind-enemy-lines"), TEXT("discard:behind-enemy-lines"),
                    TEXT("discard:a-grievous-blow"), TEXT("use-stratagem:new-orders:target:a-grievous-blow"), TEXT("replace:a-grievous-blow"),
                    TEXT("use-stratagem:new-orders:target:no-prisoners"), TEXT("replace:no-prisoners"),
                    TEXT("decline_tactical_secondary_replacement"), TEXT("decline_stratagem_window")})
                { if (Id != Blocked) { Client->SubmitOption(Blocked); } }
                if (!TestTrue(TEXT("Changed hand, turn, board, balance, stale or paid row sends nothing"), Attempts.IsEmpty()))
                { return false; }
                Client->SubmitOption(Id);
                Client->SubmitOption(Id);
                Wire::FReadError Error;
                Wire::FCommandEnvelope Envelope;
                const auto Body = Access::PendingBody(Client.Get());
                if (!TestTrue(TEXT("One finite option and no leaked hand during submission"),
                    Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                    (bB ? Access::UsesPlayerBCredential(Client.Get()) : Access::UsesPlayerACredential(Client.Get())) &&
                    Wire::ReadCommandEnvelope(Body, Envelope, Error, Wire::EWireProfile::Contract49) &&
                    Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Envelope.CommandId, KeepRevision(Step),
                        KeepAlias(Step), Id), ESearchCase::CaseSensitive) && NoActions(State) &&
                    State.TacticalCards.IsEmpty() && !State.BattleTurn && !Client->CanBeginPlayerHandoff())) { return false; }
                const auto Receipt = KeepStatus(Control, Owner, Stop, Next, Envelope.CommandId);
                if (Stop == EDrawStop::When && Next == EKeepStep::Movement)
                {
                    // This alias predates the reopened hand. Only this viewer's history applies.
                    const auto* Retired = bB ? PrebattleBRequest : PrebattleRequest;
                    Access::RetireSetupRequest(Client.Get(), Viewer, Retired);
                    Access::RetireSetupRequest(Client.Get(), bB ? TEXT("player-a") : TEXT("player-b"), KeepAlias(Next));
                    const auto Reused = Receipt.Replace(KeepAlias(Next), Retired);
                    Attempts.Reset();
                    if (!TestTrue(TEXT("The replacement receipt cannot recycle the acting player's retired alias for Movement"),
                        Reused != Receipt && Access::Respond(Client.Get(), 200, Reused) &&
                        State.bUnknown && State.bCanReconcile && State.Error.Contains(TEXT("previously accepted request")) &&
                        State.SessionRevision == KeepRevision(Step) && State.AcceptedActionCount == Index &&
                        NoActions(State) && State.TacticalCards.IsEmpty() && !State.BattleTurn &&
                        !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && Attempts.IsEmpty())) { return false; }
                    Client->ReconcileUnknown();
                    if (!TestTrue(TEXT("Repeat only the original replacement decline for this viewer"),
                        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                        (bB ? Access::UsesPlayerBCredential(Client.Get()) : Access::UsesPlayerACredential(Client.Get())) &&
                        Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
                }
                if (Stop == EDrawStop::Guard && Step == EKeepStep::Orders)
                {
                    for (const auto& Bad : {FString(), Receipt.Replace(KeepAlias(Next), KeepAlias(Step)),
                        Receipt.Replace(KeepAlias(Next), NextRequest),
                        Receipt.Replace(TEXT("replace_tactical_secondary_mission"), TEXT("select_movement_unit"))})
                    {
                        Attempts.Reset();
                        if (!TestTrue(TEXT("A stale receipt or skipped replacement keeps the original command locked"),
                            Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) &&
                            State.bUnknown && State.bCanReconcile && !Client->CanRefresh() && Attempts.IsEmpty() && NoActions(State)))
                        { return false; }
                        Client->ReconcileUnknown();
                        if (!TestTrue(TEXT("Explicit reconciliation repeats the exact bytes once"),
                            Attempts.Num() == 1 && Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive)))
                        { return false; }
                    }
                }
                Attempts.Reset();
                if (!TestTrue(TEXT("A receipt fetches only the same player's verified projection"),
                    Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted &&
                    NoActions(State) && Attempts.Num() == 1 && !Attempts[0].bMutation)) { return false; }
                const auto Fresh = KeepView(*this, Control, Owner, Stop, Next);
                if (Next == EKeepStep::Replacement && !CheckDrawOrder(*this, Client.Get(), Fresh)) { return false; }
                if (Next == EKeepStep::Orders || Next == EKeepStep::Replacement || Next == EKeepStep::Movement)
                {
                    TSharedPtr<FJsonObject> Changed;
                    if (!Wire::ParseObject(Fresh, Changed, Error)) { return false; }
                    const auto View = Changed->GetObjectField(TEXT("projection"));
                    const auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
                    Cards[bB ? 2 : 0]->AsObject()->SetField(TEXT("selection_payload"), MakeShared<FJsonValueNull>());
                    const auto LostSelection = DrawJson(Changed);
                    // On the Keep that triggers a mandatory shuffle Core can
                    // deal either card. Mutate the retained card in that case.
                    const auto ChangedHand = Stop == EDrawStop::When && Step == EKeepStep::Choice
                        ? Fresh.Replace(TEXT("behind-enemy-lines"), TEXT("cleanse"))
                        : Fresh.Replace(TEXT("no-prisoners"), TEXT("outflank"));
                    int32 Mutation = 0;
                    for (const auto& Bad : {LostSelection, ChangedHand, Fresh.Replace(KeepAlias(Next), KeepAlias(Step)),
                        Fresh.Replace(TEXT("command_points"), TEXT("missing_balance"))})
                    {
                        const auto Context = FString::Printf(TEXT("No actions after mutation %d, choice %d, next step %d, %s"),
                            ++Mutation, static_cast<int32>(Stop), static_cast<int32>(Next), Viewer);
                        if (!TestTrue(*Context,
                            Bad != Fresh && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                            State.bLastCommandAccepted && NoActions(State) && State.TacticalCards.IsEmpty() &&
                            !Client->CanBeginPlayerHandoff())) { return false; }
                        Client->Refresh();
                    }
                }
                if (!TestTrue(TEXT("Matching refreshed checkpoint"),
                    Access::Respond(Client.Get(), 200, Fresh) && State.Error.IsEmpty() && State.bLastCommandAccepted &&
                    State.AcceptedActionCount == Index + 1 && State.ProjectionRevision == KeepRevision(Next)))
                { return false; }
            }
            Attempts.Reset();
            if (bB) { Client->SubmitOption(Scouts); }
            else { Client->SubmitOption(MoveVehicle); }
            Client->SubmitOption(TEXT("decline_tactical_secondary_replacement"));
            const auto Prompt = State.SetupPrompt(true, false);
            if (!TestTrue(TEXT("Only A can select the Scouts. B's Movement stays read-only"),
                Prompt && (bB ? State.DecisionPresentation == ELiveCoreDecisionPresentation::OpeningCommandComplete &&
                    NoActions(State) && FString(Prompt->Title) == TEXT("Command complete") :
                    State.FixedMovementOffer && State.Options.Num() == 1 && State.HasAvailableOption(Scouts) &&
                    FString(Prompt->Title) == TEXT("Select the Scouts")) &&
                State.Phase == TEXT("battle / movement") && State.BattleTurn && Attempts.IsEmpty() && State.TacticalCards.Num() == 2 &&
                State.PublicPoints && State.PublicPoints->CommandA == (bB ? 2 : 1) &&
                State.PublicPoints->CommandB == (bB ? 2 : 1) && !State.PublicPoints->VictoryA &&
                !State.PublicPoints->VictoryB && State.Models.Num() == 13 && State.UnplacedModelCount == 1))
            { return false; }
            Client->Shutdown();
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalHolds495Test,
    "Warhammer.LiveCore.Unit.Profile.TacticalHolds495", CreationFlags)
bool FLiveCoreTacticalHolds495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const bool bVehicleFirst : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        const auto Owner = EDrawOwner::A;
        const auto Card = EDrawStop::Beacon;
        Client->OpenExistingSession(Endpoint, Control.Id);
        if (!TestTrue(TEXT("A can reopen at the last free decline"),
            Access::Respond(Client.Get(), 200, KeepStatus(Control, Owner, Card, EKeepStep::Replacement)) &&
            Access::Respond(Client.Get(), 200, KeepView(*this, Control, Owner, Card, EKeepStep::Replacement)) &&
            State.OpeningKeepOffer && State.HasAvailableOption(TEXT("decline_tactical_secondary_replacement"))))
        { return false; }
        const EHold Steps[] = {EHold::FirstUnit, EHold::ScoutAction, EHold::Pair,
            bVehicleFirst ? EHold::VehicleAction : EHold::DeepAction,
            bVehicleFirst ? EHold::DeepOnly : EHold::VehicleOnly,
            bVehicleFirst ? EHold::DeepAction : EHold::VehicleAction, EHold::Overwatch};
        const TCHAR* Options[] = {TEXT("decline_tactical_secondary_replacement"), MoveScouts, HoldScouts,
            bVehicleFirst ? MoveVehicle : MoveDeep, HoldScouts, bVehicleFirst ? MoveDeep : MoveVehicle, HoldScouts};
        const int32 Revisions[] = {KeepRevision(EKeepStep::Replacement), KeepRevision(EKeepStep::Movement),
            211, 214, 217, 220, 223, 230};
        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Steps)); ++Index)
        {
            const auto Next = Steps[Index];
            const auto* Option = Options[Index];
            const int32 Before = Revisions[Index], After = Revisions[Index + 1];
            const auto* Request = Index ? HoldAlias(Steps[Index - 1]) : KeepAlias(EKeepStep::Replacement);
            if (Index)
            {
                // In particular there is no handoff or refresh between
                // declining replacement and selecting the Scouts.
                const auto Step = Steps[Index - 1];
                if (!TestTrue(TEXT("A has only the supported rows for this fresh request"),
                    TacticalHoldBoard(State, false, false) && State.RequestId == Request &&
                    State.RequestType == HoldDecision(Step) && State.ProjectionRevision == Before &&
                    State.Options.Num() == (Step == EHold::Pair || Step == EHold::ScoutAction ? 2 : 1) &&
                    State.HasAvailableOption(TEXT("normal_move")) == (Step == EHold::ScoutAction) && State.HasAvailableOption(Option) &&
                    State.HasAvailableOption(MoveScouts) == (Step == EHold::FirstUnit) &&
                    State.HasAvailableOption(HoldScouts) == HoldAction(Step))) { return false; }
                Attempts.Reset();
                const auto Original = State;
                State.TacticalCards[0] = TEXT("Assassination");
                Client->SubmitOption(Option);
                State = Original;
                State.OpeningTacticalOwner = TEXT("player-b");
                Client->SubmitOption(Option);
                State = Original;
                State.BattleTurn.Reset();
                Client->SubmitOption(Option);
                State = Original;
                State.Objectives.Reset();
                Client->SubmitOption(Option);
                State = Original;
                if (Step != EHold::ScoutAction) { Client->SubmitOption(TEXT("normal_move")); }
                for (const auto* Blocked : {TEXT("advance"), TEXT("ingress"),
                    TEXT("decline_tactical_secondary_replacement"), TEXT("decline_stratagem_window")})
                { Client->SubmitOption(Blocked); }
                if (!TestTrue(TEXT("A changed Tactical hand or unavailable action sends nothing"), Attempts.IsEmpty()))
                { return false; }
            }
            Attempts.Reset();
            Client->SubmitOption(Option);
            Client->SubmitOption(Option);
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            const auto Body = Access::PendingBody(Client.Get());
            if (!TestTrue(TEXT("Exactly one finite decision for A retires the hand and board"),
                Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerACredential(Client.Get()) &&
                Wire::ReadCommandEnvelope(Body, Command, Error, Wire::EWireProfile::Contract49) &&
                Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, Request, Option),
                    ESearchCase::CaseSensitive) && NoActions(State) && State.TacticalCards.IsEmpty() &&
                State.OpeningTacticalOwner.IsEmpty() && State.Models.IsEmpty())) { return false; }
            const auto Receipt = Index ? HoldReceipt(Control, Command.CommandId, After, Next) :
                KeepStatus(Control, Owner, Card, EKeepStep::Movement, Command.CommandId);
            if (Next == EHold::Overwatch)
            {
                // B acts next. The last hold's receipt is still scoped to A,
                // including aliases retired before this Movement sequence.
                Access::RetireSetupRequest(Client.Get(), TEXT("player-a"), PrebattleRequest);
                Access::RetireSetupRequest(Client.Get(), TEXT("player-b"), HoldAlias(Next));
                const auto Reused = Receipt.Replace(HoldAlias(Next), PrebattleRequest);
                Attempts.Reset();
                if (!TestTrue(TEXT("A's retired request cannot identify B's Overwatch in A's hold receipt"),
                    Reused != Receipt && Access::Respond(Client.Get(), 200, Reused) &&
                    State.Error.Contains(TEXT("previously accepted request")) && State.bUnknown && State.bCanReconcile &&
                    State.SessionRevision == Before && State.AcceptedActionCount == Index && NoActions(State) &&
                    State.TacticalCards.IsEmpty() && !State.BattleTurn && !Client->CanRefresh() &&
                    !Client->CanBeginPlayerHandoff() && Attempts.IsEmpty())) { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("Only A's original hold can be reconciled"),
                    Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                    Access::UsesPlayerACredential(Client.Get()) &&
                    Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
            }
            if (Index)
            {
                for (const auto& Bad : {FString(), Receipt.Replace(HoldAlias(Next), LastPlace),
                    HoldReceipt(Control, Command.CommandId, After, Next == EHold::Overwatch ? EHold::Pair : EHold::Overwatch)})
                {
                    Attempts.Reset();
                    if (!TestTrue(TEXT("Loss, an old Command alias or the wrong reaction keeps the command locked"),
                        Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) &&
                        State.bUnknown && State.bCanReconcile && !Client->CanRefresh() && NoActions(State) &&
                        !Client->CanBeginPlayerHandoff() && Attempts.IsEmpty())) { return false; }
                    Client->ReconcileUnknown();
                    if (!TestTrue(TEXT("Only explicit recovery repeats the identical envelope"),
                        Attempts.Num() == 1 && Attempts[0].bMutation &&
                        Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
                }
            }
            Attempts.Reset();
            if (!TestTrue(TEXT("The accepted command fetches only A's next projection"),
                Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && State.bLastCommandCommitted &&
                Attempts.Num() == 1 && !Attempts[0].bMutation && NoActions(State))) { return false; }
            const auto Fresh = TacticalHoldView(*this, Control, After, Next);
            TSharedPtr<FJsonObject> Changed;
            if (!Wire::ParseObject(Fresh, Changed, Error)) { return false; }
            Changed->GetObjectField(TEXT("projection"))->GetArrayField(TEXT("public_secondary_mission_card_states"))[0]->
                AsObject()->GetObjectField(TEXT("selection_payload"))->SetStringField(TEXT("beacon_unit_instance_id"), MoveDeep);
            const auto Other = Next == EHold::FirstUnit ? EHold::Pair : EHold::FirstUnit;
            for (const auto& Bad : {DrawJson(Changed), Fresh.Replace(TEXT("no-prisoners"), TEXT("outflank")),
                Fresh.Replace(TEXT("view-result-fff"), TEXT("view-result-ddd")),
                TacticalHoldView(*this, Control, After, Other).Replace(HoldAlias(Other), HoldAlias(Next))})
            {
                if (!TestTrue(TEXT("Reject a different legal Beacon, card, source alias or unit inventory"),
                    Bad != Fresh && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                    State.bLastCommandAccepted && NoActions(State) && State.TacticalCards.IsEmpty() &&
                    State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff())) { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("Only the exact successor restores the hand, board, points and actor"),
                Access::Respond(Client.Get(), 200, Fresh) && State.ProjectionRevision == After &&
                State.AcceptedActionCount == Index + 1 && TacticalHoldBoard(State, false, Next == EHold::Overwatch)))
            { return false; }
        }
        Attempts.Reset();
        Client->SubmitOption(HoldScouts);
        Client->SubmitOption(TEXT("submit_parameterized_payload"));
        if (!TestTrue(TEXT("A cannot answer B's Overwatch and handoff clears the entire hand"),
            Attempts.IsEmpty() && Client->BeginPlayerHandoff() && State.TacticalCards.IsEmpty() &&
            State.OpeningTacticalOwner.IsEmpty() && !State.BattleTurn && NoActions(State))) { return false; }
        Client->ContinuePlayerHandoff();
        const auto End = EHold::Overwatch;
        if (!TestTrue(TEXT("Handoff cannot substitute A's Fixed Cleanse route to unlock B's decline"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 94, End, true).Replace(HoldAlias(End), BRequest)) &&
            Access::Respond(Client.Get(), 200, HoldView(*this, Control, 94, End, true).Replace(HoldAlias(End), BRequest)) &&
            DisplayClearedForHandoff(State) && State.Error.Contains(TEXT("revealed Fixed missions")) &&
            State.TacticalCards.IsEmpty() && !State.BattleTurn && NoActions(State))) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B sees the public reaction without any decline or target"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 94, End, true).Replace(HoldAlias(End), BRequest)) &&
            Access::Respond(Client.Get(), 200, TacticalHoldView(*this, Control, 94, End, true).Replace(HoldAlias(End), BRequest)) &&
            TacticalHoldBoard(State, true, true) && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0))
        { return false; }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalHoldViews495Test,
    "Warhammer.LiveCore.Unit.Profile.TacticalHoldViews495", CreationFlags)
bool FLiveCoreTacticalHoldViews495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const auto Step : {EHold::FirstUnit, EHold::ScoutAction, EHold::Pair, EHold::DeepAction, EHold::VehicleAction,
        EHold::DeepOnly, EHold::VehicleOnly, EHold::Overwatch})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        const bool bStop = Step == EHold::Overwatch;
        const auto* Key = HoldAlias(Step);
        const auto B = TacticalHoldView(*this, Control, 88, Step, true).Replace(Key, BRequest);
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        if (!TestTrue(TEXT("B reopens against an independent checkpoint"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 88, Step, true).Replace(Key, BRequest))))
        { return false; }
        for (const auto& Bad : {TacticalHoldView(*this, Control, 88, Step, true, true).Replace(Key, BRequest),
            B.Replace(TEXT("bring_it_down"), TEXT("assassination")), B.Replace(TEXT("command_points"), TEXT("missing")),
            bStop ? B.Replace(TEXT("core:fire-overwatch"), TEXT("core:rapid-ingress")) :
                B.Replace(TEXT("move-units-step"), TEXT("wrong-step"))})
        {
            if (!TestTrue(TEXT("No private Beacon, alternate Fixed pair or mismatched public context"),
                Bad != B && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
                State.TacticalCards.IsEmpty() && !State.BattleTurn && State.Models.IsEmpty())) { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("B can inspect both titles but has no controls, even at the reaction"),
            Access::Respond(Client.Get(), 200, B) && TacticalHoldBoard(State, true, bStop))) { return false; }
        Attempts.Reset();
        for (const auto* Id : {MoveScouts, MoveVehicle, MoveDeep, HoldScouts, TEXT("submit_parameterized_payload"),
            TEXT("decline_stratagem_window")})
        { Client->SubmitOption(Id); }
        if (!TestTrue(TEXT("B sends nothing and the privacy screen retires the public view"),
            Attempts.IsEmpty() && Client->BeginPlayerHandoff() && State.TacticalCards.IsEmpty() &&
            State.OpeningTacticalOwner.IsEmpty() && !State.BattleTurn && State.Models.IsEmpty() && NoActions(State)))
        { return false; }
        // The first handoff to A has no local A revision to fall back on.
        // Even a valid earlier selection must not reopen play after Overwatch.
        const auto Different = Step == EHold::FirstUnit ? EHold::Pair :
            Step == EHold::DeepOnly ? EHold::VehicleOnly :
            Step == EHold::DeepAction ? EHold::VehicleAction : EHold::FirstUnit;
        Attempts.Reset();
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("A different public step clears the first handoff to A"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 160, Different, false)) &&
            Access::Respond(Client.Get(), 200, TacticalHoldView(*this, Control, 160, Different)) &&
            State.Error.Contains(TEXT("Movement step changed")) && DisplayClearedForHandoff(State) &&
            State.TacticalCards.IsEmpty() && NoActions(State))) { return false; }
        Client->SubmitOption(MoveScouts);
        Client->SubmitOption(HoldScouts);
        if (!TestTrue(TEXT("A stale public step sends nothing"), Attempts.Num() == 2 &&
            !Attempts[0].bMutation && !Attempts[1].bMutation)) { return false; }
        Client->ContinuePlayerHandoff();
        const auto A = TacticalHoldView(*this, Control, 172, Step);
        if (!TestTrue(TEXT("Ready obtains A's own hand and request"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 172, Step, false)) &&
            Access::Respond(Client.Get(), 200, A) && TacticalHoldBoard(State, false, bStop))) { return false; }
        const auto Old = State.FixedMovementOffer;
        Client->Refresh();
        if (!TestTrue(TEXT("A changed source on same-revision refresh cannot publish any action"),
            Access::Respond(Client.Get(), 200, A.Replace(TEXT("view-result-fff"), TEXT("view-result-ddd"))) &&
            !State.Error.IsEmpty() && NoActions(State) && State.TacticalCards.IsEmpty() && !Client->CanBeginPlayerHandoff()))
        { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("The original projection restores only this current delivery"),
            Access::Respond(Client.Get(), 200, A) && TacticalHoldBoard(State, false, bStop) &&
            (bStop || State.FixedMovementOffer != Old))) { return false; }
        if (HoldAction(Step))
        {
            const auto Next = Step == EHold::ScoutAction ? EHold::Pair :
                Step == EHold::DeepAction ? EHold::VehicleOnly : EHold::Overwatch;
            Attempts.Reset();
            Client->SubmitOption(HoldScouts);
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            if (!TestTrue(TEXT("A reopened action follows the receipt without assuming an earlier unit count"),
                Attempts.Num() == 1 && Attempts[0].bMutation &&
                Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) &&
                Access::Respond(Client.Get(), 200, HoldReceipt(Control, Command.CommandId, 186, Next)) &&
                Access::Respond(Client.Get(), 200, TacticalHoldView(*this, Control, 186, Next)) &&
                TacticalHoldBoard(State, false, Next == EHold::Overwatch))) { return false; }

            const auto Back = TacticalHoldView(*this, Control, 104, Next, true);
            const auto Changed = Back.Replace(TEXT("view-result-aaa"), TEXT("view-result-ddd"));
            if (!Client->BeginPlayerHandoff()) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("A later B revision cannot replace the public draw source"),
                Changed != Back && Access::Respond(Client.Get(), 200, HoldMetadata(Control, 104, Next, true)) &&
                Access::Respond(Client.Get(), 200, Changed) && State.Error.Contains(TEXT("retained Tactical hand changed")) &&
                DisplayClearedForHandoff(State) && NoActions(State))) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("B can return to the same sources after A's hold"),
                Access::Respond(Client.Get(), 200, HoldMetadata(Control, 104, Next, true)) &&
                Access::Respond(Client.Get(), 200, Back) && TacticalHoldBoard(State, true, Next == EHold::Overwatch)))
            { return false; }
        }
        else if (!bStop)
        {
            const auto* Unit = Step == EHold::FirstUnit ? MoveScouts : Step == EHold::VehicleOnly ? MoveVehicle : MoveDeep;
            if (!CheckOpeningRefusal(*this, Client.Get(), Control, Attempts, false, 172, Unit, TEXT("Movement")))
            { return false; }
        }
        Client->Shutdown();
    }

    // Beacon is the replacement. B can see its projection-only alias change
    // after A selects the Scouts. Only No Prisoners still identifies the draw.
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    const auto& State = Client->GetState();
    const auto SplitHand = [&](int32 Revision, EHold Step, bool bViewerB, TCHAR Beacon, TCHAR Draw) -> FString
    {
        TSharedPtr<FJsonObject> Root;
        Wire::FReadError Error;
        if (!Wire::ParseObject(TacticalHoldView(*this, Control, Revision, Step, bViewerB), Root, Error)) { return {}; }
        const auto& Cards = Root->GetObjectField(TEXT("projection"))->GetArrayField(
            TEXT("public_secondary_mission_card_states"));
        if (Cards.Num() != 4) { return {}; }
        const auto Alias = [](TCHAR Id) { return FString(TEXT("view-result-")) + FString::ChrN(64, Id); };
        Cards[0]->AsObject()->SetStringField(TEXT("source_result_id"), Alias(Beacon));
        Cards[1]->AsObject()->SetStringField(TEXT("source_result_id"), Alias(Draw));
        return DrawJson(Root);
    };
    const auto ReadB = [&](int32 Revision, EHold Step, const TCHAR* Request, TCHAR Beacon, TCHAR Draw)
    {
        const auto* Key = HoldAlias(Step);
        return Access::Respond(Client.Get(), 200, HoldMetadata(Control, Revision, Step, true).Replace(Key, Request)) &&
            Access::Respond(Client.Get(), 200, SplitHand(Revision, Step, true, Beacon, Draw).Replace(Key, Request));
    };
    const auto AnswerA = [&](const TCHAR* Option, int32 Revision, EHold Next)
    {
        Attempts.Reset();
        Client->SubmitOption(Option);
        Wire::FCommandEnvelope Command;
        Wire::FReadError Error;
        return Attempts.Num() == 1 && Attempts[0].bMutation &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) &&
            Access::Respond(Client.Get(), 200, HoldReceipt(Control, Command.CommandId, Revision, Next)) &&
            Access::Respond(Client.Get(), 200, SplitHand(Revision, Next, false, TEXT('e'), TEXT('f'))) &&
            TacticalHoldBoard(State, false, false);
    };

    Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
    if (!TestTrue(TEXT("B opens Movement with two distinct Tactical sources"),
        ReadB(88, EHold::FirstUnit, BRequest, TEXT('b'), TEXT('a')) && TacticalHoldBoard(State, true, false) &&
        Client->BeginPlayerHandoff())) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("A selects the Scouts with separate owner aliases"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 172, EHold::FirstUnit, false)) &&
        Access::Respond(Client.Get(), 200, SplitHand(172, EHold::FirstUnit, false, TEXT('e'), TEXT('f'))) &&
        AnswerA(MoveScouts, 179, EHold::ScoutAction) && Client->BeginPlayerHandoff())) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("B accepts a new Beacon alias while the draw stays fixed"),
        ReadB(94, EHold::ScoutAction, NextRequest, TEXT('c'), TEXT('a')) && TacticalHoldBoard(State, true, false) &&
        Client->BeginPlayerHandoff())) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("A returns to the same selection and holds the Scouts"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 179, EHold::ScoutAction, false)) &&
        Access::Respond(Client.Get(), 200, SplitHand(179, EHold::ScoutAction, false, TEXT('e'), TEXT('f'))) &&
        AnswerA(HoldScouts, 186, EHold::Pair) && Client->BeginPlayerHandoff())) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("Keeping the remapped Beacon cannot justify changing B's original draw"),
        ReadB(104, EHold::Pair, NextUnit, TEXT('c'), TEXT('d')) &&
        State.Error.Contains(TEXT("retained Tactical hand changed")) && DisplayClearedForHandoff(State) &&
        State.TacticalCards.IsEmpty() && State.OpeningTacticalOwner.IsEmpty() && !State.BattleTurn && NoActions(State)))
    { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("Restoring only the original draw lets B inspect the remaining unit choice"),
        ReadB(104, EHold::Pair, NextUnit, TEXT('c'), TEXT('a')) && TacticalHoldBoard(State, true, false) &&
        State.ProjectionRevision == 104)) { return false; }
    Client->Shutdown();
    return true;
}

namespace Profile495Tests
{
// P4-PAIR495. Keep the issued unit lists and reaction identical to the mixed route.
static FString PairProjection(const FString& Body)
{
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Body, Root, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    for (const auto& Item : View->GetArrayField(TEXT("public_secondary_mission_choices")))
    {
        const auto Choice = Item->AsObject();
        Choice->SetStringField(TEXT("mode"), TEXT("fixed"));
        Choice->SetArrayField(TEXT("fixed_mission_ids"), {
            MakeShared<FJsonValueString>(TEXT("assassination")), MakeShared<FJsonValueString>(TEXT("bring_it_down"))});
    }
    View->SetArrayField(TEXT("public_stratagem_use_records"), {});
    View->SetArrayField(TEXT("public_secondary_mission_card_states"), {
        FixedCard(TEXT("player-a"), TEXT("assassination")), FixedCard(TEXT("player-a"), TEXT("bring-it-down")),
        FixedCard(TEXT("player-b"), TEXT("assassination")), FixedCard(TEXT("player-b"), TEXT("bring-it-down"))});
    return DrawJson(Root);
}

static FString PairView(FAutomationTestBase& Test, const FControl& Control, int32 Revision, EHold Step, bool bViewerB)
{
    return PairProjection(HoldView(Test, Control, Revision, Step, bViewerB));
}

static bool PairBoard(const FLiveCoreState& State, bool bViewerB, bool bReaction)
{
    const auto Prompt = State.SetupPrompt(true, false);
    if (!State.Error.IsEmpty() || !State.bOpeningDeployment || !State.BattleTurn || !State.OpeningChoices ||
        State.Phase != TEXT("battle / movement") || State.Models.Num() != 13 || State.UnplacedModelCount != 1 ||
        State.MissionSummary != TEXT("fixed: assassination, bring_it_down") ||
        !State.OpeningTacticalOwner.IsEmpty() || !State.TacticalCards.IsEmpty() || State.TacticalDraw ||
        !State.PublicPoints || State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 1 ||
        State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 || State.MovementOrder || State.RapidIngress ||
        LiveCoreProtocol::ReviewableStratagem(State) ||
        State.PlayerHeader() != FString::Printf(TEXT("PLAYER %s   /   R1   /   TURN A   /   ACT %s"),
            bViewerB ? TEXT("B") : TEXT("A"), bReaction ? TEXT("B") : TEXT("A"))) { return false; }
    if (bReaction && bViewerB)
    {
        return !Prompt && State.DecisionPresentation == ELiveCoreDecisionPresentation::Overwatch &&
            State.Overwatch && State.Overwatch->Opening && !State.Overwatch->Binding && !State.Overwatch->bDiagnostic &&
            State.CurrentDecline() == State.Overwatch && State.Options.IsEmpty() && !State.FixedMovementOffer;
    }
    if (!Prompt || State.Overwatch || State.CurrentDecline()) { return false; }
    if (bReaction)
    {
        return NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FixedMovementComplete &&
            FString(Prompt->Title) == TEXT("Fire Overwatch") &&
            FString(Prompt->Detail) == TEXT("Hand off to Player B for Fire Overwatch.");
    }
    return bViewerB ? NoActions(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor :
        State.FixedMovementOffer && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedPair495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedPair495", CreationFlags)
bool FLiveCoreFixedPair495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const bool bVehicleFirst : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        const auto Setup = PairProjection(DeploymentProjection(Control, true, 40, ESetupView::PrebattleB, true));
        if (!TestTrue(TEXT("B can finish pre-battle with the revealed Fixed choices"),
            Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), TEXT("player-b"))) &&
            Access::Respond(Client.Get(), 200, Setup) && State.PrebattleOffer && State.HasAvailableOption(PrebattleId)))
        { return false; }
        Wire::FCommandEnvelope Pass;
        Wire::FReadError Error;
        Client->SubmitOption(PrebattleId);
        const auto First = EHold::FirstUnit;
        if (!TestTrue(TEXT("B's own receipt requires A's full inventory and the same two choices"),
            Access::UsesPlayerBCredential(Client.Get()) &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Pass, Error, Wire::EWireProfile::Contract49) &&
            Access::Respond(Client.Get(), 200, HoldReceipt(Control, Pass.CommandId, 57, First, true)) &&
            State.bLastCommandAccepted && NoActions(State))) { return false; }
        const auto Waiting = PairView(*this, Control, 57, First, true);
        TSharedPtr<FJsonObject> Obsolete;
        if (!Wire::ParseObject(Waiting, Obsolete, Error)) { return false; }
        const auto View = Obsolete->GetObjectField(TEXT("projection"));
        View->GetArrayField(TEXT("public_secondary_mission_choices"))[0]->AsObject()->SetArrayField(
            TEXT("fixed_mission_ids"), {MakeShared<FJsonValueString>(TEXT("bring_it_down")), MakeShared<FJsonValueString>(TEXT("cleanse"))});
        const auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
        View->SetArrayField(TEXT("public_secondary_mission_card_states"), {
            FixedCard(TEXT("player-a"), TEXT("bring-it-down")), FixedCard(TEXT("player-a"), TEXT("cleanse")), Cards[2], Cards[3]});
        for (const auto& Bad : {DrawJson(Obsolete), Waiting.Replace(TEXT("assassination"), TEXT("cleanse")),
            PairView(*this, Control, 57, EHold::Pair, true).Replace(HoldAlias(EHold::Pair), HoldAlias(First))})
        {
            if (!TestTrue(TEXT("No relabelled Fixed hand or partial inventory after B's pass"),
                Bad != Waiting && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
                !Client->CanBeginPlayerHandoff())) { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("B waits for A and the handoff clears both mission and board state"),
            Access::Respond(Client.Get(), 200, Waiting) && PairBoard(State, true, false) &&
            Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State) && !State.OpeningChoices)) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("A verifies a separate player checkpoint"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 201, First, false)) &&
            Access::Respond(Client.Get(), 200, PairView(*this, Control, 201, First, false)) &&
            !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0)) { return false; }

        const EHold Steps[] = {First, EHold::ScoutAction, EHold::Pair,
            bVehicleFirst ? EHold::VehicleAction : EHold::DeepAction, bVehicleFirst ? EHold::DeepOnly : EHold::VehicleOnly,
            bVehicleFirst ? EHold::DeepAction : EHold::VehicleAction, EHold::Overwatch};
        const TCHAR* Options[] = {MoveScouts, HoldScouts, bVehicleFirst ? MoveVehicle : MoveDeep, HoldScouts,
            bVehicleFirst ? MoveDeep : MoveVehicle, HoldScouts};
        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Options)); ++Index)
        {
            const auto Step = Steps[Index], Next = Steps[Index + 1];
            const auto* Option = Options[Index];
            const int32 Before = 201 + 4 * Index, After = Before + 4;
            const bool bCanMove = Step == EHold::ScoutAction;
            if (!TestTrue(TEXT("A can still hold every unit. Only the first Scout action offers Normal Move."),
                PairBoard(State, false, false) && State.RequestId == HoldAlias(Step) && State.RequestType == HoldDecision(Step) &&
                State.Options.Num() == (Step == EHold::Pair || bCanMove ? 2 : 1) && State.HasAvailableOption(Option) &&
                State.HasAvailableOption(TEXT("normal_move")) == bCanMove)) { return false; }
            Attempts.Reset();
            const auto Original = State;
            State.OpeningChoices.Reset();
            Client->SubmitOption(Option);
            State = Original;
            State.ViewerPlayerId = TEXT("player-b");
            Client->SubmitOption(Option);
            State = Original;
            if (!bCanMove) { Client->SubmitOption(TEXT("normal_move")); }
            for (const auto* Id : {TEXT("ingress"), TEXT("advance"), TEXT("decline_stratagem_window")})
            { Client->SubmitOption(Id); }
            if (!TestTrue(TEXT("No changed viewer, detached choices or unsupported actions"), Attempts.IsEmpty())) { return false; }
            Client->SubmitOption(Option);
            Client->SubmitOption(Option);
            Wire::FCommandEnvelope Command;
            const auto Body = Access::PendingBody(Client.Get());
            if (!TestTrue(TEXT("One issued finite answer retires the whole delivery"),
                Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerACredential(Client.Get()) &&
                Wire::ReadCommandEnvelope(Body, Command, Error, Wire::EWireProfile::Contract49) &&
                Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, HoldAlias(Step), Option),
                    ESearchCase::CaseSensitive) && NoActions(State) && !State.OpeningChoices && State.Models.IsEmpty())) { return false; }
            if (Next == EHold::Overwatch)
            {
                Attempts.Reset();
                if (!TestTrue(TEXT("A lost hold stays locked until explicit reconciliation"),
                    Access::Respond(Client.Get(), 0, FString()) && State.bUnknown && State.bCanReconcile &&
                    NoActions(State) && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && Attempts.IsEmpty()))
                { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("Replay the same command once"), Attempts.Num() == 1 && Attempts[0].bMutation &&
                    Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
            }
            if (!TestTrue(TEXT("A's committed answer cannot turn B's Fixed pair into Tactical"),
                Access::Respond(Client.Get(), 200, HoldReceipt(Control, Command.CommandId, After, Next)) &&
                Access::Respond(Client.Get(), 200, HoldView(*this, Control, After, Next)) && !State.Error.IsEmpty() &&
                State.bLastCommandAccepted && NoActions(State) && !State.OpeningChoices && !Client->CanBeginPlayerHandoff()))
            { return false; }
            Client->Refresh();
            if (!TestTrue(TEXT("Restore only the checked successor and original board"),
                Access::Respond(Client.Get(), 200, PairView(*this, Control, After, Next, false)) &&
                State.AcceptedActionCount == Index + 1 && PairBoard(State, false, Next == EHold::Overwatch))) { return false; }
        }
        if (!TestTrue(TEXT("Ready clears the reaction"), Client->BeginPlayerHandoff() &&
            DisplayClearedForHandoff(State) && !State.OpeningChoices)) { return false; }
        const auto End = EHold::Overwatch;
        const auto Metadata = HoldMetadata(Control, 86, End, true).Replace(HoldAlias(End), BRequest);
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("A different matchup cannot expose B's decline on handoff"),
            Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200,
                ShootingView(*this, Control, 86, End, true).Replace(HoldAlias(End), BRequest)) &&
            DisplayClearedForHandoff(State) && !State.Error.IsEmpty() && !State.OpeningChoices && NoActions(State))) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B's verified reaction offers a free decline after retry"),
            Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200,
                PairView(*this, Control, 86, End, true).Replace(HoldAlias(End), BRequest)) &&
            PairBoard(State, true, true) && State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome)) { return false; }
        Attempts.Reset();
        for (const auto* Id : {MoveScouts, HoldScouts, TEXT("submit_parameterized_payload"), TEXT("decline_stratagem_window")})
        { Client->SubmitOption(Id); }
        if (!TestTrue(TEXT("No finite answer at B's reaction"), Attempts.IsEmpty())) { return false; }
        Client->Shutdown();
    }
    return true;
}

namespace Profile495Tests
{
constexpr TCHAR PathType[] = TEXT("submit_movement_proposal");
constexpr TCHAR NormalId[] = TEXT("normal_move");
constexpr TCHAR ActionResult[] = TEXT("view-result-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");

static FString WiderBoard495(const FString& Original)
{
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Original, Root, Error)) { return {}; }
    const auto Board = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"));
    const auto Bounds = Board->GetObjectField(TEXT("bounds"));
    Bounds->SetNumberField(TEXT("max_x_inches"), Bounds->GetNumberField(TEXT("max_x_inches")) + 1);
    return DrawJson(Root);
}

static FString PathView(FAutomationTestBase& Test, const FControl& Control, int32 Revision, bool bViewerB, bool bRetry)
{
    TSharedPtr<FJsonObject> Root, Source;
    Wire::FReadError Error;
    const auto* Id = bViewerB ? (bRetry ? RedeployBRequest : RedeployRequest) : (bRetry ? LastPlace : APlace);
    const auto Base = PairView(Test, Control, Revision, EHold::ScoutAction, bViewerB);
    const auto Shape = LiveCoreDeploymentTest::NormalProjection(5)
        .Replace(TEXT("move-1"), Id).Replace(TEXT("unit-1"), MoveScouts).Replace(TEXT("game-1"), *Control.Game)
        .Replace(TEXT("source-1"), bViewerB ? PrebattleBRequest : HoldAlias(EHold::ScoutAction))
        .Replace(TEXT("result-1"), ActionResult);
    if (!Wire::ParseObject(Base, Root, Error) || !Wire::ParseObject(Shape, Source, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Template = Source->GetObjectField(TEXT("projection"));
    const auto Request = Template->GetObjectField(TEXT("pending_decision"));
    Request->GetArrayField(TEXT("options"))[0]->AsObject()->SetStringField(TEXT("label"), TEXT("Submit Parameterized Payload"));
    View->SetObjectField(TEXT("pending_decision"), Request);
    View->SetObjectField(TEXT("pending_proposal"), Template->GetObjectField(TEXT("pending_proposal")));
    if (bRetry)
    {
        for (const auto& Proposal : {View->GetObjectField(TEXT("pending_proposal")),
            Request->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"))})
        { Proposal->SetStringField(TEXT("spatial_context_hash"), Hash); }
    }
    View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->SetStringField(TEXT("request_id"), Id);
    return DrawJson(Root);
}

static FString PathStatus(const FControl& Control, int32 Revision, bool bViewerB, bool bRetry, const FString& Command = {})
{
    const auto* Id = bViewerB ? RedeployRequest : APlace;
    const auto* Next = bViewerB ? RedeployBRequest : LastPlace;
    const auto Receipt = SetupReceipt(Control, Command.IsEmpty() ? FString(TEXT("synthetic-move")) : Command, bRetry,
        Revision, bViewerB ? TEXT("player-b") : TEXT("player-a"), TEXT("player-a"), PathType, Id);
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Receipt, Root, Error)) { return {}; }
    const auto Session = Root->GetObjectField(TEXT("session"));
    if (bRetry)
    {
        Root->SetBoolField(TEXT("accepted"), false);
        Root->SetStringField(TEXT("outcome_code"), TEXT("proposal_invalid"));
        TSharedPtr<FJsonObject> Status;
        const auto Body = FString::Printf(TEXT(R"({
            "status_kind":"invalid","stage":"battle","actor_id":null,"decision_type":null,"pending_request_id":null,
            "message":"Normal Move path is invalid.","payload":{"battle_round":1,"phase":"movement",
                "phase_body_status":"movement_proposal_invalid","active_player_id":"player-a",
                "unit_instance_id":"%s","movement_phase_action":"normal_move","next_request_id":"%s",
                "violation_code":"movement_distance_exceeded","proposal_validation":{
                    "proposal_kind":"normal_move","proposal_request_id":"%s","status":"invalid","is_valid":false,
                    "violations":[{"violation_code":"movement_distance_exceeded","field":"witness",
                        "message":"Normal Move path is invalid."}]}}})"), MoveScouts, Next, Id);
        if (!Wire::ParseObject(Body, Status, Error)) { return {}; }
        Session->SetObjectField(TEXT("lifecycle_status"), Status);
    }
    return Command.IsEmpty() ? DrawJson(Session) : DrawJson(Root);
}

static FString MovedView(FAutomationTestBase& Test, const FControl& Control, int32 Revision, bool bViewerB,
    EHold Step, double Facing, const FString& Drift = {})
{
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(PairView(Test, Control, Revision, Step, bViewerB), Root, Error)) { return {}; }
    const auto Board = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->AsObject();
        const bool bMoving = Row->GetStringField(TEXT("unit_instance_id")) == MoveScouts;
        const bool bDrift = Row->GetStringField(TEXT("model_instance_id")) == Drift;
        if (!bMoving && !bDrift) { continue; }
        const auto Pose = Row->GetObjectField(TEXT("pose"));
        Pose->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), bDrift ? 5 : 6);
        if (bMoving) { Pose->SetNumberField(TEXT("facing_degrees"), Facing); }
    }
    return DrawJson(Root);
}

static bool NormalPair(const FLiveCoreState& State, bool bViewerB)
{
    if (!PairBoard(State, bViewerB, false) || State.Deployment) { return false; }
    const auto Prompt = State.SetupPrompt(true, false);
    if (bViewerB) { return Prompt && FString(Prompt->Title) == TEXT("Waiting for a decision"); }
    return Prompt && FString(Prompt->Title) == TEXT("Select the next unit") &&
        State.RequestId == HoldAlias(EHold::Pair) && State.RequestType == HoldDecision(EHold::Pair) &&
        State.Options.Num() == 2 && State.Options[0].Id == MoveDeep && State.Options[1].Id == MoveVehicle &&
        State.HasAvailableOption(MoveDeep) && State.HasAvailableOption(MoveVehicle) &&
        Warhammer::LiveCore::FocusMembers(State, 0).Num() == 3 && Warhammer::LiveCore::FocusMembers(State, 1).IsEmpty();
}

static TArray<Warhammer::LiveCore::FDeploymentRow> PathRows(const FLiveCoreDeploymentRequest& Offer, bool bDetour,
    const TCHAR* Facing = TEXT("25"))
{
    TArray<Warhammer::LiveCore::FDeploymentRow> Rows;
    for (const auto& Member : Offer.Members)
    {
        auto& Row = Rows.AddDefaulted_GetRef();
        Row.ModelId = Member.ModelId;
        Row.X = TEXT("6");
        Row.Y = FString::Printf(TEXT("%.0f"), Member.StartInches.Y);
        Row.Facing = Facing;
        if (bDetour && Member.StartInches.Y == 50)
        { Row.Waypoints.Add({TEXT("12"), Row.Y, TEXT("15")}); }
    }
    return Rows;
}

static bool ReviewedPath(const Wire::FCommandEnvelope& Posted, const FLiveCoreDeploymentRequest& Offer, bool bDetour,
    double EndFacing = 25)
{
    const auto Payload = Posted.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Paths = Payload->GetObjectField(TEXT("witness"))->GetArrayField(TEXT("model_paths"));
    if (!Posted.RequestId || *Posted.RequestId != Offer.RequestId || Posted.ExpectedSessionRevision != Offer.Revision ||
        Posted.SubmissionKind != TEXT("parameterized_payload") || Payload->Values.Num() != 6 ||
        Payload->GetStringField(TEXT("proposal_request_id")) != Offer.RequestId ||
        Payload->GetStringField(TEXT("proposal_kind")) != NormalId || Payload->GetStringField(TEXT("unit_instance_id")) != MoveScouts ||
        Payload->GetStringField(TEXT("movement_phase_action")) != NormalId || Payload->GetStringField(TEXT("movement_mode")) != TEXT("normal") ||
        Paths.Num() != 5 || Offer.Members.Num() != 5) { return false; }
    for (int32 Index = 0; Index < Paths.Num(); ++Index)
    {
        const auto& Member = Offer.Members[Index];
        const auto Path = Paths[Index]->AsObject();
        const auto& Poses = Path->GetArrayField(TEXT("poses"));
        const bool bVia = bDetour && Member.StartInches.Y == 50;
        const auto Matches = [&](int32 I, double X, double Facing)
        {
            const auto Pose = Poses[I]->AsObject();
            const auto Point = Pose->GetObjectField(TEXT("position"));
            return Point->GetNumberField(TEXT("x")) == X && Point->GetNumberField(TEXT("y")) == Member.StartInches.Y &&
                Point->GetNumberField(TEXT("z")) == 0 && Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == Facing;
        };
        if (Path->GetStringField(TEXT("model_id")) != Member.ModelId || Poses.Num() != (bVia ? 3 : 2) ||
            !Matches(0, 2, 0) || (bVia && !Matches(1, 12, 15)) || !Matches(Poses.Num() - 1, 6, EndFacing)) { return false; }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalMove495Test,
    "Warhammer.LiveCore.Unit.Profile.NormalMove495", CreationFlags)
bool FLiveCoreNormalMove495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    const auto& State = Client->GetState();
    Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
    const auto First = EHold::FirstUnit, Action = EHold::ScoutAction;
    if (!TestTrue(TEXT("The paired Fixed route starts with A's Scouts"),
        Access::Respond(Client.Get(), 200, HoldMetadata(Control, 11, First, false)) &&
        Access::Respond(Client.Get(), 200, PairView(*this, Control, 11, First, false)) &&
        PairBoard(State, false, false) && State.Options.Num() == 1 && State.HasAvailableOption(MoveScouts))) { return false; }
    Wire::FReadError Error;
    Wire::FCommandEnvelope Selected, Move, Attempt, Corrected;
    Client->SubmitOption(MoveScouts);
    if (!TestTrue(TEXT("Only Normal Move and Remain Stationary keep their issued order"),
        Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Selected, Error, Wire::EWireProfile::Contract49) &&
        Access::Respond(Client.Get(), 200, HoldReceipt(Control, Selected.CommandId, 16, Action)) &&
        Access::Respond(Client.Get(), 200, PairView(*this, Control, 16, Action, false)) &&
        State.Options.Num() == 2 && State.Options[0].Id == NormalId && State.Options[1].Id == HoldScouts &&
        State.SetupPrompt(true, false) && FString(State.SetupPrompt(true, false)->Title) == TEXT("Move the Scouts"))) { return false; }
    Attempts.Reset();
    Client->SubmitOption(NormalId);
    Client->SubmitOption(HoldScouts);
    const auto Choice = Access::PendingBody(Client.Get());
    const auto Path = PathView(*this, Control, 21, false, false);
    if (!TestTrue(TEXT("One issued finite action. A different source selection cannot open an editor."),
        Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerACredential(Client.Get()) && NoActions(State) &&
        Wire::ReadCommandEnvelope(Choice, Move, Error, Wire::EWireProfile::Contract49) &&
        Choice == LiveCoreProtocol::MakeFiniteCommand(Control.Id, Move.CommandId, 16, HoldAlias(Action), NormalId) &&
        Access::Respond(Client.Get(), 200, PathStatus(Control, 21, false, false, Move.CommandId)) &&
        Access::Respond(Client.Get(), 200, Path.Replace(HoldAlias(Action), HoldAlias(First))) &&
        NoActions(State) && !State.Error.IsEmpty() && !Client->CanBeginPlayerHandoff())) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("A can review the five projected Scout starts on the requested path"),
        Access::Respond(Client.Get(), 200, Path) && State.Deployment && State.Deployment->ScoutDelivery &&
        State.Deployment->IsNormalMove() && State.RequestId == APlace && State.RequestType == PathType &&
        State.Deployment->Members.Num() == 5 && State.Models.Num() == 13 && State.UnplacedModelCount == 1 &&
        State.PlayerHeader() == TEXT("PLAYER A   /   R1   /   TURN A   /   ACT A") &&
        State.AcceptedActionCount == 2 && !State.SetupPrompt(true, false))) { return false; }

    FDeploymentDraft Draft;
    const auto Old = *State.Deployment;
    if (!Draft.Review(Old, PathRows(Old, true))) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("A refresh invalidates even an unchanged review"),
        Access::Respond(Client.Get(), 200, Path) && State.Deployment && !Client->SubmitDeployment(Old, Draft.Poses)))
    { return false; }
    Draft.OnSessionChanged(State);
    const auto Offer = *State.Deployment;
    auto Altered = Offer;
    Altered.Members[0].StartInches.X += 1;
    Attempts.Reset();
    if (!TestTrue(TEXT("No client-side distance ruling. A changed start is never submitted."),
        Draft.Rows.IsEmpty() && Draft.Review(Offer, PathRows(Offer, true)) &&
        !Client->SubmitDeployment(Altered, Draft.Poses) && Attempts.IsEmpty())) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    const auto Original = Draft.Poses;
    if (!TestTrue(TEXT("Send the reviewed detour once"), Client->SubmitDeployment(Offer, Original) &&
        !Client->SubmitDeployment(Offer, Original) && Attempts.Num() == 1 && NoActions(State))) { return false; }
    const auto Body = Access::PendingBody(Client.Get());
    if (!TestTrue(TEXT("Exact starts, waypoint, endpoints and facings on the issued alias"),
        Wire::ReadCommandEnvelope(Body, Attempt, Error, Wire::EWireProfile::Contract49) && ReviewedPath(Attempt, Offer, true)))
    { return false; }
    const FString Bare = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
        "error":{"code":"proposal_invalid","message":"Submitted proposal was invalid."}})");
    const auto Rejected = PathStatus(Control, 30, false, true, Attempt.CommandId);
    TSharedPtr<FJsonObject> Mismatch;
    if (!Wire::ParseObject(Rejected, Mismatch, Error)) { return false; }
    Mismatch->GetObjectField(TEXT("session"))->GetObjectField(TEXT("lifecycle_status"))->GetObjectField(TEXT("payload"))->
        SetStringField(TEXT("violation_code"), TEXT("unit_coherency_broken"));
    for (const auto& Bad : {Bare, Bare, DrawJson(Mismatch), Rejected.Replace(LastPlace, APlace), Rejected.Replace(APlace, PlaceRequest),
        Rejected.Replace(TEXT("witness"), TEXT("pose")), Rejected.Replace(LastPlace, HoldAlias(First))})
    {
        Attempts.Reset();
        if (!TestTrue(TEXT("No deployment recovery or inferred retry on an unbound or inconsistent 422"),
            Access::Respond(Client.Get(), 422, Bad) && State.bUnknown && State.bCanReconcile &&
            !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && Attempts.IsEmpty() && NoActions(State)))
        { return false; }
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("Explicit reconciliation retains the entire command"), Attempts.Num() == 1 &&
            Attempts[0].bMutation && Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
    }
    Attempts.Reset();
    const auto Retry = PathView(*this, Control, 30, false, true);
    if (!TestTrue(TEXT("A committed invalid attempt is consumed and refreshes once without resubmitting"),
        Access::Respond(Client.Get(), 422, Rejected) && State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
        State.bLastCommandCommitted && State.AcceptedActionCount == 2 && State.SessionRevision == 30 &&
        State.RecordedCommandError.Contains(TEXT("422")) && State.RecordedCommandError.Contains(TEXT("movement_distance_exceeded")) &&
        State.RecordedCommandError.Contains(TEXT("witness")) && !State.bUnknown && !State.bCanReconcile &&
        Attempts.Num() == 1 && !Attempts[0].bMutation && Access::PendingBody(Client.Get()).IsEmpty())) { return false; }
    if (!TestTrue(TEXT("Even a fresh alias cannot replace the original action result"),
        Access::Respond(Client.Get(), 200, Retry.Replace(ActionResult,
            TEXT("view-result-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"))) &&
        NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
    Client->Refresh();
    const auto Wider = WiderBoard495(Retry);
    if (!TestTrue(TEXT("Reject a replacement on a resized battlefield despite identical model starts"),
        !Wider.IsEmpty() && Access::Respond(Client.Get(), 200, Wider) && NoActions(State) && !State.Error.IsEmpty() &&
        !Client->CanBeginPlayerHandoff() && !Client->SubmitDeployment(Offer, Original))) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("Core supplies a different proposal on the unchanged board"),
        Access::Respond(Client.Get(), 200, Retry) && State.Deployment && State.RequestId == LastPlace &&
        State.Deployment->Members == Offer.Members && State.Error.Contains(TEXT("movement_distance_exceeded")) &&
        !Client->SubmitDeployment(Offer, Original))) { return false; }
    Draft.OnSessionChanged(State);
    if (!TestTrue(TEXT("The rejected review and detour are gone"), !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty()))
    { return false; }

    for (const bool bViewerB : {true, false})
    {
        const int32 Revision = bViewerB ? 77 : 30;
        if (!Client->BeginPlayerHandoff() || !DisplayClearedForHandoff(State)) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("Invalid metadata binds only the replacement proposal. B waits without A's diagnostics."),
            Access::Respond(Client.Get(), 200, PathStatus(Control, Revision, bViewerB, true)) &&
            Access::Respond(Client.Get(), 200, PathView(*this, Control, Revision, bViewerB, true)) &&
            Access::RetiredForCurrentViewer(Client.Get(), bViewerB ? RedeployRequest : APlace) == !bViewerB &&
            State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty() && !State.bLastCommandHasOutcome &&
            (bViewerB ? PairBoard(State, true, false) : State.Deployment && State.RequestId == LastPlace))) { return false; }
    }
    Attempts.Reset();
    const auto Fresh = *State.Deployment;
    if (!TestTrue(TEXT("Only an explicit fresh review and confirmation posts the corrected paths"),
        Draft.Review(Fresh, PathRows(Fresh, false)) && Attempts.IsEmpty() &&
        Client->SubmitDeployment(*Draft.Offer, Draft.Poses) && Attempts.Num() == 1 &&
        Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Corrected, Error, Wire::EWireProfile::Contract49) &&
        Corrected.CommandId != Attempt.CommandId && ReviewedPath(Corrected, Fresh, false))) { return false; }
    const auto Accepted = SetupReceipt(Control, Corrected.CommandId, true, 39, TEXT("player-a"), TEXT("player-a"),
        HoldDecision(EHold::Pair), HoldAlias(EHold::Pair));
    if (!Access::Respond(Client.Get(), 200, Accepted)) { return false; }
    for (const auto* Drift : {TEXT("army-alpha:scout-redeploy-unit:5"), TEXT("army-alpha:deep-strike-unit:2"),
        TEXT("army-beta:scout-redeploy-unit:3")})
    {
        if (!TestTrue(TEXT("A changed endpoint or a moved bystander blocks the new projection"),
            Access::Respond(Client.Get(), 200, MovedView(*this, Control, 39, false, EHold::Pair, 25, Drift)) &&
            NoActions(State) && !State.Error.IsEmpty() && !Client->CanBeginPlayerHandoff())) { return false; }
        Client->Refresh();
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const bool bViewerB = Index == 2;
        const int32 Revision = bViewerB ? 83 : 39;
        if (Index == 1) { Client->Refresh(); }
        if (Index >= 2)
        {
            if (!Client->BeginPlayerHandoff()) { return false; }
            Client->ContinuePlayerHandoff();
            if (!Access::Respond(Client.Get(), 200, HoldMetadata(Control, Revision, EHold::Pair, bViewerB))) { return false; }
        }
        if (!Access::Respond(Client.Get(), 200, MovedView(*this, Control, Revision, bViewerB, EHold::Pair, 25))) { return false; }
        Attempts.Reset();
        if (bViewerB) { Client->SubmitOption(MoveDeep); Client->SubmitOption(MoveVehicle); }
        Client->SubmitOption(MoveScouts);
        Client->SubmitOption(HoldScouts);
        if (!TestTrue(TEXT("Only A sees the same unanswered pair through refresh and handback"),
            Attempts.IsEmpty() && NormalPair(State, bViewerB) && State.ProjectionRevision == Revision)) { return false; }
    }
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalMoveViews495Test,
    "Warhammer.LiveCore.Unit.Profile.NormalMoveViews495", CreationFlags)
bool FLiveCoreNormalMoveViews495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (int32 Case = 0; Case < 4; ++Case)
    {
        const bool bViewerB = Case == 0;
        const bool bRetry = Case == 3;
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, bViewerB ? TEXT("player-b") : TEXT("player-a"));
        if (!Access::Respond(Client.Get(), 200, PathStatus(Control, 64, bViewerB, bRetry))) { return false; }
        const auto Good = PathView(*this, Control, 64, bViewerB, bRetry);
        const auto* Current = bViewerB ? RedeployRequest : (bRetry ? LastPlace : APlace);
        Wire::FReadError Error;
        TSharedPtr<FJsonObject> Root;
        if (!Wire::ParseObject(Good, Root, Error)) { return false; }
        const auto View = Root->GetObjectField(TEXT("projection"));
        View->GetObjectField(TEXT("pending_proposal"))->SetStringField(TEXT("spatial_context_hash"), Rules);
        for (const auto& Bad : {DrawJson(Root), Good.Replace(TEXT("path_editor"), TEXT("multi_model_placement")),
            Good.Replace(TEXT("assassination"), TEXT("cleanse")), Good.Replace(TEXT("command_points"), TEXT("missing")),
            Good.Replace(TEXT("selected_movement_action_grants"), TEXT("missing")), Good.Replace(NormalId, TEXT("advance")),
            Good.Replace(bViewerB ? PrebattleBRequest : HoldAlias(EHold::ScoutAction), Current),
            Good.Replace(TEXT("final_poses"), TEXT("model_poses")), Good.Replace(TEXT("Submit Paths"), TEXT("Submit Placement"))})
        {
            if (!TestTrue(TEXT("Both viewers reject changed proposal copies, source, editor, points or missions"),
                Bad != Good && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
                State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff())) { return false; }
            Client->Refresh();
        }
        if (!Access::Respond(Client.Get(), 200, Good)) { return false; }
        Attempts.Reset();
        Client->SubmitOption(NormalId);
        Client->SubmitOption(TEXT("submit_parameterized_payload"));
        if (!TestTrue(TEXT("A proposal has no shortcuts through finite choices"), Attempts.IsEmpty())) { return false; }
        if (bViewerB)
        {
            if (!TestTrue(TEXT("B sees A acting with no editor, aliases or submission controls"), PairBoard(State, true, false)))
            { return false; }
            Client->Shutdown();
            continue;
        }
        FDeploymentDraft Draft;
        if (!TestTrue(TEXT("The acting viewer can open the issued path directly"),
            State.Deployment && State.RequestId == Current && Draft.Review(*State.Deployment, PathRows(*State.Deployment, false)) &&
            Client->SubmitDeployment(*Draft.Offer, Draft.Poses))) { return false; }
        const auto Body = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Sent;
        if (!Wire::ReadCommandEnvelope(Body, Sent, Error, Wire::EWireProfile::Contract49)) { return false; }
        if (Case == 2)
        {
            const auto Coherency = PathStatus(Control, 72, false, true, Sent.CommandId)
                .Replace(TEXT("movement_distance_exceeded"), TEXT("unit_coherency_broken"))
                .Replace(TEXT("Normal Move path is invalid."), TEXT("Normal Move endpoint violates unit coherency."));
            Attempts.Reset();
            if (!TestTrue(TEXT("Core's matching witness violation is authoritative even for a short straight path"),
                Access::Respond(Client.Get(), 422, Coherency) && Attempts.Num() == 1 && !Attempts[0].bMutation &&
                Access::Respond(Client.Get(), 200, PathView(*this, Control, 72, false, true)) &&
                !State.bUnknown && !State.bCanReconcile && State.bLastCommandCommitted && !State.bLastCommandAccepted &&
                State.AcceptedActionCount == 0 && State.Deployment && State.RequestId == LastPlace &&
                State.Error.Contains(TEXT("unit_coherency_broken")) && State.Error.Contains(TEXT("witness"))))
            { return false; }
            Client->Shutdown();
            continue;
        }
        const auto Receipt = SetupReceipt(Control, Sent.CommandId, true, 72, TEXT("player-a"), TEXT("player-a"),
            HoldDecision(EHold::Pair), HoldAlias(EHold::Pair));
        TArray<FString> BadReceipts{FString(), Receipt.Replace(TEXT("submit_parameterized_decision"), TEXT("submit_finite_decision")),
            Receipt.Replace(HoldAlias(EHold::Pair), Current), Receipt.Replace(HoldDecision(EHold::Pair), PathType)};
        // On a fresh open at LastPlace, only the metadata identifies APlace as rejected.
        if (bRetry) { BadReceipts.Insert(Receipt.Replace(HoldAlias(EHold::Pair), APlace), 0); }
        for (const auto& Bad : BadReceipts)
        {
            Attempts.Reset();
            if (!TestTrue(TEXT("Missing or inconsistent success stays locked on the exact command"),
                Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown && State.bCanReconcile &&
                NoActions(State) && Attempts.IsEmpty() && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh())) { return false; }
            Client->ReconcileUnknown();
            if (Attempts.Num() != 1 || !Attempts[0].bMutation ||
                !Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive)) { return false; }
        }
        if (!TestTrue(TEXT("A valid receipt still needs the next two-unit checkpoint"),
            Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && State.AcceptedActionCount == 1 &&
            Access::Respond(Client.Get(), 200, PairView(*this, Control, 72, EHold::Pair, false)) &&
            NoActions(State) && !State.Error.IsEmpty() && !Client->CanBeginPlayerHandoff())) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("The matching board resolves once without answering the next request"),
            Access::Respond(Client.Get(), 200, MovedView(*this, Control, 72, false, EHold::Pair, 25)) && NormalPair(State, false) &&
            State.AcceptedActionCount == 1 && Client->CanBeginPlayerHandoff())) { return false; }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalHolds495Test,
    "Warhammer.LiveCore.Unit.Profile.NormalHolds495", CreationFlags)
bool FLiveCoreNormalHolds495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const bool bVehicleFirst : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
        if (!TestTrue(TEXT("Reopen the issued Normal Move without a local selection receipt"),
            Access::Respond(Client.Get(), 200, PathStatus(Control, 64, false, false)) &&
            Access::Respond(Client.Get(), 200, PathView(*this, Control, 64, false, false)) &&
            State.Deployment && State.Models.Num() == 13 && State.AcceptedActionCount == 0)) { return false; }
        const auto Starts = State.Models;
        const auto MovedBoard = [&]()
        {
            int32 Moved = 0;
            for (const auto& Start : Starts)
            {
                const auto* Model = State.Models.FindByPredicate([&](const auto& Row) { return Row.Id == Start.Id; });
                const bool bScout = Start.Id.StartsWith(MoveScouts, ESearchCase::CaseSensitive);
                if (bScout) { ++Moved; }
                if (!Model || Model->OwnerPlayerId != Start.OwnerPlayerId || Model->FacingDegrees != Start.FacingDegrees ||
                    Model->PositionInches != Start.PositionInches + FVector(bScout ? 4 : 0, 0, 0)) { return false; }
            }
            return Moved == 5 && State.Models.Num() == 13 && State.UnplacedModelCount == 1;
        };
        Wire::FReadError Error;
        Wire::FCommandEnvelope Path;
        const auto SendPath = [&](bool bDetour)
        {
            FDeploymentDraft Draft;
            Attempts.Reset();
            return State.Deployment && Draft.Review(*State.Deployment, PathRows(*State.Deployment, bDetour, TEXT("0"))) &&
                Client->SubmitDeployment(*Draft.Offer, Draft.Poses) && Attempts.Num() == 1 && Attempts[0].bMutation &&
                Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Path, Error, Wire::EWireProfile::Contract49) &&
                ReviewedPath(Path, *Draft.Offer, bDetour, 0);
        };
        FString Rejected;
        if (bVehicleFirst)
        {
            if (!TestTrue(TEXT("The detour consumes only its proposal and keeps all five starts"),
                SendPath(true) && Access::Respond(Client.Get(), 422, PathStatus(Control, 72, false, true, Path.CommandId)) &&
                Access::Respond(Client.Get(), 200, PathView(*this, Control, 72, false, true)) &&
                State.Error.Contains(TEXT("movement_distance_exceeded")) && State.RequestId == LastPlace &&
                State.Deployment && !State.FixedMovementOffer && State.AcceptedActionCount == 0)) { return false; }
            Rejected = Path.CommandId;
        }
        if (!TestTrue(TEXT("The accepted straight paths leave A's two issued rows unanswered"),
            SendPath(false) && Path.CommandId != Rejected &&
            Access::Respond(Client.Get(), 200, SetupReceipt(Control, Path.CommandId, true, 81, TEXT("player-a"),
                TEXT("player-a"), HoldDecision(EHold::Pair), HoldAlias(EHold::Pair))) &&
            Access::Respond(Client.Get(), 200, MovedView(*this, Control, 81, false, EHold::Pair, 0)) &&
            Attempts.Num() == 2 && !Attempts[1].bMutation && NormalPair(State, false) &&
            State.AcceptedActionCount == 1 && MovedBoard())) { return false; }

        const EHold Steps[] = {EHold::Pair, bVehicleFirst ? EHold::VehicleAction : EHold::DeepAction,
            bVehicleFirst ? EHold::DeepOnly : EHold::VehicleOnly,
            bVehicleFirst ? EHold::DeepAction : EHold::VehicleAction, EHold::Overwatch};
        const TCHAR* Options[] = {bVehicleFirst ? MoveVehicle : MoveDeep, HoldScouts,
            bVehicleFirst ? MoveDeep : MoveVehicle, HoldScouts};
        const int32 Revisions[] = {81, 85, 92, 97, 109};
        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Options)); ++Index)
        {
            const auto Step = Steps[Index], Next = Steps[Index + 1];
            const int32 Before = Revisions[Index], After = Revisions[Index + 1];
            const auto* Option = Options[Index];
            if (bVehicleFirst && Index == 0)
            {
                const auto Old = State.FixedMovementOffer;
                Client->Refresh();
                if (!TestTrue(TEXT("Refresh rebinds the pair to the moved board"),
                    Access::Respond(Client.Get(), 200, MovedView(*this, Control, Before, false, Step, 0)) &&
                    NormalPair(State, false) && State.FixedMovementOffer != Old)) { return false; }
                const auto Fresh = State.FixedMovementOffer;
                Attempts.Reset();
                State.FixedMovementOffer = Old;
                Client->SubmitOption(Option);
                State.FixedMovementOffer = Fresh;
                if (!TestTrue(TEXT("The earlier offer cannot select a unit"), Attempts.IsEmpty())) { return false; }
            }
            if (bVehicleFirst && Index == 1)
            {
                if (!Client->BeginPlayerHandoff() || !DisplayClearedForHandoff(State)) { return false; }
                const auto Metadata = HoldMetadata(Control, 17, Step, true).Replace(HoldAlias(Step), PrebattleBRequest);
                const auto Resized = WiderBoard495(MovedView(*this, Control, 17, true, Step, 0).Replace(HoldAlias(Step), PrebattleBRequest));
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("B cannot receive A's first hold on a resized battlefield"),
                    !Resized.IsEmpty() && Access::Respond(Client.Get(), 200, Metadata) &&
                    Access::Respond(Client.Get(), 200, Resized) && !State.Error.IsEmpty() && DisplayClearedForHandoff(State)))
                { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("A first visit by B cannot roll back the moved Scouts"),
                    Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200,
                        PairView(*this, Control, 17, Step, true).Replace(HoldAlias(Step), PrebattleBRequest)) &&
                    !State.Error.IsEmpty() && DisplayClearedForHandoff(State))) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("B waits at a separate checkpoint with no access to A's hold"),
                    Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200,
                        MovedView(*this, Control, 17, true, Step, 0).Replace(HoldAlias(Step), PrebattleBRequest)) &&
                    PairBoard(State, true, false) && MovedBoard() && Client->BeginPlayerHandoff())) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("A returns to the same unanswered hold"),
                    Access::Respond(Client.Get(), 200, HoldMetadata(Control, Before, Step, false)) &&
                    Access::Respond(Client.Get(), 200, MovedView(*this, Control, Before, false, Step, 0)) &&
                    !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0)) { return false; }
            }
            if (bVehicleFirst && Index == 2)
            {
                const auto Binding = Client->ReturnToStartBinding();
                if (!Binding || !Client->ReturnToStart(*Binding)) { return false; }
                Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
                if (!TestTrue(TEXT("A fresh open can explicitly select the remaining unit"),
                    Access::Respond(Client.Get(), 200, HoldMetadata(Control, Before, Step, false)) &&
                    Access::Respond(Client.Get(), 200, MovedView(*this, Control, Before, false, Step, 0)) &&
                    !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0)) { return false; }
            }
            const int32 Count = State.AcceptedActionCount;
            if (!TestTrue(TEXT("A must explicitly select and hold each issued unit"),
                PairBoard(State, false, false) && MovedBoard() && State.RequestId == HoldAlias(Step) &&
                State.ProjectionRevision == Before && State.RequestType == HoldDecision(Step) &&
                State.Options.Num() == (Index ? 1 : 2) && State.HasAvailableOption(Option))) { return false; }
            Attempts.Reset();
            for (const auto* Id : {MoveScouts, NormalId, TEXT("advance"), TEXT("ingress")}) { Client->SubmitOption(Id); }
            Client->SubmitOption(Option);
            Client->SubmitOption(Option);
            const auto Body = Access::PendingBody(Client.Get());
            Wire::FCommandEnvelope Command;
            if (!TestTrue(TEXT("One exact finite submission, including directly after the path"),
                Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerACredential(Client.Get()) &&
                NoActions(State) && Wire::ReadCommandEnvelope(Body, Command, Error, Wire::EWireProfile::Contract49) &&
                Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, HoldAlias(Step), Option),
                    ESearchCase::CaseSensitive))) { return false; }
            const auto Receipt = HoldReceipt(Control, Command.CommandId, After, Next);
            Attempts.Reset();
            if (bVehicleFirst && Index != 2)
            {
                FString Bad;
                if (Index == 0) { Bad = Receipt.Replace(HoldAlias(Next), HoldAlias(EHold::ScoutAction)); }
                if (Index == 1) { Bad = HoldReceipt(Control, Command.CommandId, After, EHold::Overwatch); }
                if (!TestTrue(TEXT("A reused action, premature reaction after handback or lost hold locks the command"),
                    Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown && State.bCanReconcile &&
                    NoActions(State) && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && Attempts.IsEmpty()))
                { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("Reconcile only the original command"), Attempts.Num() == 1 && Attempts[0].bMutation &&
                    Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
                Attempts.Reset();
            }
            if (!TestTrue(TEXT("Acceptance reads one successor and never auto-selects"),
                Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && NoActions(State) &&
                State.AcceptedActionCount == Count + 1 && Attempts.Num() == 1 && !Attempts[0].bMutation)) { return false; }
            const auto Successor = MovedView(*this, Control, After, false, Next, 0);
            if (bVehicleFirst && Index == 0)
            {
                const auto Resized = WiderBoard495(Successor);
                if (!TestTrue(TEXT("A cannot hold the selected unit on a resized battlefield"),
                    !Resized.IsEmpty() && Access::Respond(Client.Get(), 200, Resized) &&
                    !State.Error.IsEmpty() && NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
                Attempts.Reset();
                Client->Refresh();
            }
            if (bVehicleFirst)
            {
                const auto Bad = Index == 0 ? PairView(*this, Control, After, Next, false) :
                    Index == 1 ? Successor.Replace(TEXT("\"reserves\""), TEXT("\"undeployed\"")) :
                    Index == 2 ? Successor.Replace(TEXT("command_points"), TEXT("missing_points")) :
                    MovedView(*this, Control, After, false, Next, 0, TEXT("army-alpha:deep-strike-unit:2"));
                if (!TestTrue(TEXT("Reject rolled-back Scouts, a missing reserve, missing points or a moved bystander"),
                    Bad != Successor && Access::Respond(Client.Get(), 200, Bad) &&
                    !State.Error.IsEmpty() && NoActions(State) && !Client->CanBeginPlayerHandoff())) { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("Restore only the successor with five moved Scouts and every bystander unchanged"),
                Access::Respond(Client.Get(), 200, Successor) &&
                PairBoard(State, false, Next == EHold::Overwatch) && MovedBoard() &&
                State.AcceptedActionCount == Count + 1 && Attempts.Num() == (bVehicleFirst ? 2 : 1) &&
                !Attempts.Last().bMutation)) { return false; }
        }
        Attempts.Reset();
        if (!Client->BeginPlayerHandoff() || !DisplayClearedForHandoff(State)) { return false; }
        Client->ContinuePlayerHandoff();
        const auto End = EHold::Overwatch;
        if (!TestTrue(TEXT("B alone sees the unanswered Fire Overwatch offer against the moved board"),
            Access::Respond(Client.Get(), 200, HoldMetadata(Control, 37, End, true).Replace(HoldAlias(End), BRequest)) &&
            Access::Respond(Client.Get(), 200, MovedView(*this, Control, 37, true, End, 0).Replace(HoldAlias(End), BRequest)) &&
            PairBoard(State, true, true) && MovedBoard() && State.RequestId == BRequest &&
            State.RequestType == HoldDecision(End) && State.ProjectionRevision == 37 &&
            State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome &&
            Attempts.Num() == 2 && !Attempts[0].bMutation && !Attempts[1].bMutation)) { return false; }
        Client->Shutdown();
    }
    return true;
}

namespace Profile495Tests
{
// Start from a paired Fixed fixture so the request, poses and proposal stay
// identical. B hasn't drawn yet when A uses Assassination and Bring It Down.
static FString MixedMovement(FAutomationTestBase& Test, const FControl& Control, const FString& Body,
    bool bTacticalA, bool bViewerB = false)
{
    if (bTacticalA) { return WithTacticalHand(Test, Control, Body, bViewerB, false); }
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Body, Root, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto B = View->GetArrayField(TEXT("public_secondary_mission_choices"))[1]->AsObject();
    B->SetStringField(TEXT("mode"), TEXT("tactical"));
    B->SetArrayField(TEXT("fixed_mission_ids"), {});
    auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
    Cards.SetNum(2);
    View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
    return DrawJson(Root);
}

static bool MixedHand(const FLiveCoreState& State, bool bTacticalA, bool bViewerB)
{
    if (!State.BattleTurn || !State.OpeningChoices || !State.PublicPoints ||
        State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 1 ||
        State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 ||
        State.Models.Num() != 13 || State.UnplacedModelCount != 1 ||
        State.ViewerPlayerId != (bViewerB ? TEXT("player-b") : TEXT("player-a"))) { return false; }
    return bTacticalA ?
        State.MissionSummary == (bViewerB ? TEXT("fixed: bring_it_down, cleanse") : TEXT("tactical")) &&
        State.OpeningTacticalOwner == TEXT("player-a") && State.TacticalCards.Num() == 2 &&
        State.TacticalCards[0] == TEXT("Beacon") && State.TacticalCards[1] == TEXT("No Prisoners") :
        State.MissionSummary == (bViewerB ? TEXT("tactical") : TEXT("fixed: assassination, bring_it_down")) &&
        State.OpeningTacticalOwner.IsEmpty() && State.TacticalCards.IsEmpty();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMixedNormal495Test,
    "Warhammer.LiveCore.Unit.Profile.MixedNormal495", CreationFlags)
bool FLiveCoreMixedNormal495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const bool bTacticalA : {true, false})
    {
        for (const bool bVehicleFirst : {true, false})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            auto& State = Access::MutableState(Client.Get());
            const auto AsA = [&](const FString& Body) { return MixedMovement(*this, Control, Body, bTacticalA); };
            const auto First = EHold::FirstUnit, Action = EHold::ScoutAction;
            Client->OpenExistingSession(Endpoint, Control.Id);
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            const auto Finite = [&](const TCHAR* Id)
            {
                const auto Request = State.RequestId;
                const auto Revision = State.ProjectionRevision;
                Attempts.Reset();
                Client->SubmitOption(Id);
                Client->SubmitOption(Id);
                const auto Body = Access::PendingBody(Client.Get());
                return Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerACredential(Client.Get()) &&
                    NoActions(State) && State.TacticalCards.IsEmpty() && State.Models.IsEmpty() &&
                    Wire::ReadCommandEnvelope(Body, Command, Error, Wire::EWireProfile::Contract49) &&
                    Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Revision, Request, Id),
                        ESearchCase::CaseSensitive);
            };
            if (!TestTrue(TEXT("A selects the five Scouts and chooses between two issued actions"),
                Access::Respond(Client.Get(), 200, HoldMetadata(Control, 46, First, false)) &&
                Access::Respond(Client.Get(), 200, AsA(PairView(*this, Control, 46, First, false))) &&
                MixedHand(State, bTacticalA, false) && State.Options.Num() == 1 && Finite(MoveScouts) &&
                Access::Respond(Client.Get(), 200, HoldReceipt(Control, Command.CommandId, 53, Action)) &&
                Access::Respond(Client.Get(), 200, AsA(PairView(*this, Control, 53, Action, false))) &&
                MixedHand(State, bTacticalA, false) && State.Options.Num() == 2 &&
                State.Options[0].Id == NormalId && State.Options[1].Id == HoldScouts &&
                State.SetupPrompt(true, false) && FString(State.SetupPrompt(true, false)->Title) == TEXT("Move the Scouts") &&
                Finite(NormalId) && Access::Respond(Client.Get(), 200, PathStatus(Control, 64, false, false, Command.CommandId))))
            { return false; }
            const auto ReadProjection = [&](const FString& Body)
            {
                // Reject a different legal Beacon choice as well as changed card sources.
                TArray<FString> Invalid;
                if (bTacticalA)
                {
                    TSharedPtr<FJsonObject> Changed;
                    if (!Wire::ParseObject(Body, Changed, Error)) { return false; }
                    Changed->GetObjectField(TEXT("projection"))->GetArrayField(TEXT("public_secondary_mission_card_states"))[0]->
                        AsObject()->GetObjectField(TEXT("selection_payload"))->SetStringField(TEXT("beacon_unit_instance_id"), MoveDeep);
                    Invalid.Add(DrawJson(Changed));
                    Invalid.Add(Body.Replace(TEXT("view-result-fff"), TEXT("view-result-ddd")));
                }
                else { Invalid.Add(Body.Replace(TEXT("bring-it-down"), TEXT("cleanse"))); }
                for (const auto& Bad : Invalid)
                {
                    if (Bad == Body || !Access::Respond(Client.Get(), 200, Bad) || State.Error.IsEmpty() ||
                        !NoActions(State) || !State.TacticalCards.IsEmpty() || Client->CanBeginPlayerHandoff()) { return false; }
                    Client->Refresh();
                }
                return Access::Respond(Client.Get(), 200, Body) && MixedHand(State, bTacticalA, false);
            };
            if (!TestTrue(TEXT("A keeps the original missions while reviewing all five starts"),
                ReadProjection(AsA(PathView(*this, Control, 64, false, false))) && State.Deployment &&
                State.Deployment->IsNormalMove() && State.Deployment->Members.Num() == 5)) { return false; }
            const auto Starts = State.Models;
            const auto SendPath = [&](bool bDetour)
            {
                FDeploymentDraft Draft;
                if (!State.Deployment || !Draft.Review(*State.Deployment, PathRows(*State.Deployment, bDetour, TEXT("0"))))
                { return false; }
                Attempts.Reset();
                const auto Saved = State;
                if (bTacticalA) { State.TacticalCards[0] = TEXT("Outflank"); }
                else { State.OpeningTacticalOwner = TEXT("player-b"); }
                if (Client->SubmitDeployment(*Draft.Offer, Draft.Poses) || !Attempts.IsEmpty()) { return false; }
                State = Saved;
                if (bTacticalA)
                {
                    State.Objectives.Reset();
                    if (Client->SubmitDeployment(*Draft.Offer, Draft.Poses) || !Attempts.IsEmpty()) { return false; }
                    State = Saved;
                }
                return Client->SubmitDeployment(*Draft.Offer, Draft.Poses) &&
                    !Client->SubmitDeployment(*Draft.Offer, Draft.Poses) && Attempts.Num() == 1 && Attempts[0].bMutation &&
                    NoActions(State) && State.TacticalCards.IsEmpty() &&
                    Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) &&
                    ReviewedPath(Command, *Draft.Offer, bDetour, 0);
            };
            FString Rejected;
            if (bVehicleFirst)
            {
                const auto Original = *State.Deployment;
                if (!TestTrue(TEXT("Submit the original detour once"), SendPath(true)))
                { return false; }
                const auto Body = Access::PendingBody(Client.Get());
                Rejected = Command.CommandId;
                if (!TestTrue(TEXT("A lost path reply locks the editor and handoff"),
                    Access::Respond(Client.Get(), 0, FString()) && State.bUnknown && State.bCanReconcile &&
                    !Client->CanBeginPlayerHandoff() && NoActions(State))) { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("A recorded rejection issues a fresh proposal for the same hand and five starts"),
                    Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive) &&
                    Access::Respond(Client.Get(), 422, PathStatus(Control, 72, false, true, Rejected)) &&
                    ReadProjection(AsA(PathView(*this, Control, 72, false, true))) && State.Deployment &&
                    State.Deployment->Members == Original.Members && State.RequestId == LastPlace &&
                    State.AcceptedActionCount == 2 && State.RecordedCommandError.Contains(TEXT("movement_distance_exceeded"))))
                { return false; }
            }
            const auto Moved = [&](int32 Revision, EHold Step, bool bViewerB = false)
            {
                return MixedMovement(*this, Control, MovedView(*this, Control, Revision, bViewerB, Step, 0), bTacticalA, bViewerB);
            };
            const auto CheckBoard = [&]()
            {
                for (const auto& Start : Starts)
                {
                    const auto* Model = State.Models.FindByPredicate([&](const auto& Row) { return Row.Id == Start.Id; });
                    const bool bScout = Start.Id.StartsWith(MoveScouts, ESearchCase::CaseSensitive);
                    if (!Model || Model->OwnerPlayerId != Start.OwnerPlayerId || Model->FacingDegrees != Start.FacingDegrees ||
                        Model->PositionInches != Start.PositionInches + FVector(bScout ? 4 : 0, 0, 0)) { return false; }
                }
                return State.Models.Num() == 13 && State.UnplacedModelCount == 1;
            };
            if (!TestTrue(TEXT("Only a reviewed fresh path can advance to the two remaining units"),
                SendPath(false) && Command.CommandId != Rejected &&
                Access::Respond(Client.Get(), 200, SetupReceipt(Control, Command.CommandId, true, 81,
                    TEXT("player-a"), TEXT("player-a"), HoldDecision(EHold::Pair), HoldAlias(EHold::Pair))) &&
                ReadProjection(Moved(81, EHold::Pair)) && State.AcceptedActionCount == 3 && CheckBoard() &&
                State.FixedMovementOffer && State.Options.Num() == 2 && State.HasAvailableOption(MoveDeep) &&
                State.HasAvailableOption(MoveVehicle))) { return false; }
            const EHold Steps[] = {bVehicleFirst ? EHold::VehicleAction : EHold::DeepAction,
                bVehicleFirst ? EHold::DeepOnly : EHold::VehicleOnly,
                bVehicleFirst ? EHold::DeepAction : EHold::VehicleAction, EHold::Overwatch};
            const TCHAR* Choices[] = {bVehicleFirst ? MoveVehicle : MoveDeep, HoldScouts,
                bVehicleFirst ? MoveDeep : MoveVehicle, HoldScouts};
            const int32 Revisions[] = {85, 92, 97, 109};
            for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Steps)); ++I)
            {
                if (!TestTrue(TEXT("Hold the other two units explicitly in either order"),
                    !State.HasAvailableOption(NormalId) && Finite(Choices[I]) &&
                    Access::Respond(Client.Get(), 200, HoldReceipt(Control, Command.CommandId, Revisions[I], Steps[I])) &&
                    Access::Respond(Client.Get(), 200, Moved(Revisions[I], Steps[I])) && State.AcceptedActionCount == 4 + I &&
                    MixedHand(State, bTacticalA, false) && CheckBoard())) { return false; }
            }
            if (!TestTrue(TEXT("A has no reaction controls after either move"),
                (bTacticalA ? TacticalHoldBoard(State, false, true) : OverwatchBoundary(State, false)) &&
                Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State))) { return false; }
            const auto End = EHold::Overwatch;
            const auto Metadata = HoldMetadata(Control, 37, End, true);
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("B cannot roll back A's move on a first visit"),
                Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200,
                    MixedMovement(*this, Control, PairView(*this, Control, 37, End, true), bTacticalA, true)) &&
                !State.Error.IsEmpty() && DisplayClearedForHandoff(State))) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("Only the Fixed A opening leaves B the existing optional decline"),
                Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200, Moved(37, End, true)) &&
                MixedHand(State, bTacticalA, true) && CheckBoard() && !State.bLastCommandHasOutcome &&
                (bTacticalA ? TacticalHoldBoard(State, true, true) : OverwatchBoundary(State, true)))) { return false; }
            Client->Shutdown();
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMixedNormalViews495Test,
    "Warhammer.LiveCore.Unit.Profile.MixedNormalViews495", CreationFlags)
bool FLiveCoreMixedNormalViews495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using namespace Warhammer::LiveCore;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const bool bTacticalA : {true, false})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        const auto SourceA = PathView(*this, Control, 72, false, true);
        const auto SourceB = PathView(*this, Control, 41, true, true);
        const auto A = MixedMovement(*this, Control, SourceA, bTacticalA);
        const auto B = MixedMovement(*this, Control, SourceB, bTacticalA, true);
        const auto StatusA = PathStatus(Control, 72, false, true);
        const auto StatusB = PathStatus(Control, 41, true, true);
        Client->OpenExistingSession(Endpoint, Control.Id);
        FDeploymentDraft Draft;
        if (!TestTrue(TEXT("A reopens the replacement proposal under the mixed missions"),
            Access::Respond(Client.Get(), 200, StatusA) && Access::Respond(Client.Get(), 200, A) &&
            MixedHand(State, bTacticalA, false) && State.Deployment && State.RequestId == LastPlace &&
            Draft.Review(*State.Deployment, PathRows(*State.Deployment, false)) &&
            Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State))) { return false; }
        const auto Resized = WiderBoard495(B);
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("A changed battlefield size blocks the first handoff under either mixed assignment"),
            !Resized.IsEmpty() && Resized != B && Access::Respond(Client.Get(), 200, StatusB) &&
            Access::Respond(Client.Get(), 200, Resized) && !State.Error.IsEmpty() &&
            DisplayClearedForHandoff(State) && NoActions(State))) { return false; }
        const auto Invalid = bTacticalA ? WithTacticalHand(*this, Control, SourceB, true, true) :
            B.Replace(TEXT("public_secondary_mission_card_states"), TEXT("missing_cards"));
        for (const auto& Bad : {Invalid, SourceB, B.Replace(TEXT("selected_movement_action_grants"), TEXT("missing"))})
        {
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("B rejects leaked Beacon choices, missing cards, a changed pairing or unbound grants"),
                Bad != B && Access::Respond(Client.Get(), 200, StatusB) && Access::Respond(Client.Get(), 200, Bad) &&
                !State.Error.IsEmpty() && DisplayClearedForHandoff(State) && NoActions(State))) { return false; }
        }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B sees public missions and poses without the path, request or private response"),
            Access::Respond(Client.Get(), 200, StatusB) && Access::Respond(Client.Get(), 200, B) &&
            MixedHand(State, bTacticalA, true) && NoActions(State) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            State.ProjectionRevision == 41 && State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty()))
        { return false; }
        Attempts.Reset();
        Client->SubmitOption(NormalId);
        Client->SubmitOption(HoldScouts);
        if (!TestTrue(TEXT("B cannot post the previous review or a finite substitute"),
            !Client->SubmitDeployment(*Draft.Offer, Draft.Poses) && Attempts.IsEmpty() &&
            Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State))) { return false; }
        Client->ContinuePlayerHandoff();
        FDeploymentDraft Fresh;
        if (!TestTrue(TEXT("Only A's current proposal can be reviewed and confirmed again"),
            Access::Respond(Client.Get(), 200, StatusA) && Access::Respond(Client.Get(), 200, A) &&
            MixedHand(State, bTacticalA, false) && State.ProjectionRevision == 72 && State.Deployment &&
            !Client->SubmitDeployment(*Draft.Offer, Draft.Poses) && State.RequestId == LastPlace &&
            Fresh.Review(*State.Deployment, PathRows(*State.Deployment, false)) &&
            Client->SubmitDeployment(*Fresh.Offer, Fresh.Poses) && Access::UsesPlayerACredential(Client.Get())))
        { return false; }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedPairViews495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedPairViews495", CreationFlags)
bool FLiveCoreFixedPairViews495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const bool bViewerB : {true, false})
    {
        for (const auto Step : {ESetupView::Initial, ESetupView::Redeploy, ESetupView::RedeployB,
            ESetupView::Prebattle, ESetupView::PrebattleB})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            auto& State = Access::MutableState(Client.Get());
            const auto Valid = PairProjection(Profile495Tests::Projection(Control, bViewerB, 2, 40, Step));
            Wire::FReadError Error;
            TSharedPtr<FJsonObject> Root;
            if (!Wire::ParseObject(Valid, Root, Error)) { return false; }
            const auto View = Root->GetObjectField(TEXT("projection"));
            const auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
            TArray<FString> Invalid = {Valid.Replace(TEXT("public_secondary_mission_card_states"), TEXT("missing"))};
            View->SetArrayField(TEXT("public_secondary_mission_card_states"), {Cards[0], Cards[1], Cards[3], Cards[2]});
            Invalid.Add(DrawJson(Root));
            View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
            Cards[2]->AsObject()->SetStringField(TEXT("player_id"), TEXT("player-a"));
            Invalid.Add(DrawJson(Root));
            const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
            Client->OpenExistingSession(Endpoint, Control.Id, Viewer);
            if (!Access::Respond(Client.Get(), 200, Identity(Control.Active).Replace(TEXT("player-a"), Viewer))) { return false; }
            for (const auto& Bad : Invalid)
            {
                if (!TestTrue(TEXT("Invalid Fixed cards block both setup viewers from reveal"),
                    Bad != Valid && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                    !State.OpeningChoices && NoActions(State) && State.Models.IsEmpty())) { return false; }
                Client->Refresh();
            }
            const bool bActorB = Step == ESetupView::RedeployB || Step == ESetupView::PrebattleB;
            const bool bRedeploy = Step == ESetupView::Redeploy || Step == ESetupView::RedeployB;
            const bool bReveal = Step == ESetupView::Initial;
            const TCHAR* Option = bReveal ? ReserveId : bRedeploy ? PassId : PrebattleId;
            if (!TestTrue(TEXT("Only the setup actor can act after restoring the four active cards"),
                Access::Respond(Client.Get(), 200, Valid) && State.Error.IsEmpty() && State.OpeningChoices &&
                (bReveal || (State.Models.Num() == 13 && State.UnplacedModelCount == 1)) &&
                (bActorB != bViewerB ? NoActions(State) : State.HasAvailableOption(Option))))
            { return false; }
            if (Step == ESetupView::PrebattleB)
            {
                const auto Other = PairProjection(DeploymentProjection(Control, !bViewerB, 57, Step, true));
                const TCHAR* Target = bViewerB ? TEXT("player-a") : TEXT("player-b");
                const auto Meta = Identity(Control.Active).Replace(TEXT("player-a"), Target);
                TSharedPtr<FJsonObject> Swapped;
                if (!Wire::ParseObject(Other, Swapped, Error)) { return false; }
                const auto Changed = Swapped->GetObjectField(TEXT("projection"));
                Changed->GetArrayField(TEXT("public_secondary_mission_choices"))[0]->AsObject()->SetArrayField(
                    TEXT("fixed_mission_ids"), {MakeShared<FJsonValueString>(TEXT("bring_it_down")),
                        MakeShared<FJsonValueString>(TEXT("cleanse"))});
                Changed->SetArrayField(TEXT("public_secondary_mission_card_states"), {
                    FixedCard(TEXT("player-a"), TEXT("bring-it-down")), FixedCard(TEXT("player-a"), TEXT("cleanse")),
                    FixedCard(TEXT("player-b"), TEXT("assassination")), FixedCard(TEXT("player-b"), TEXT("bring-it-down"))});
                if (!Client->BeginPlayerHandoff()) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("A coherent change to a whole Fixed hand is rejected across setup viewers"),
                    Access::Respond(Client.Get(), 200, Meta) && Access::Respond(Client.Get(), 200, DrawJson(Swapped)) &&
                    State.Error.Contains(TEXT("revealed secondary mission choices changed")) &&
                    DisplayClearedForHandoff(State) && NoActions(State))) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("Ready accepts the original choices on a fresh delivery"),
                    Access::Respond(Client.Get(), 200, Meta) && Access::Respond(Client.Get(), 200, Other) &&
                    State.Error.IsEmpty() && State.OpeningChoices && State.Models.Num() == 13 &&
                    (bViewerB ? NoActions(State) : State.HasAvailableOption(PrebattleId)))) { return false; }
            }
            if (!bViewerB && Step == ESetupView::PrebattleB)
            {
                // B has just reopened the correct setup. Crossing into battle,
                // a valid mixed matchup is still the wrong game for this pair.
                if (!Client->BeginPlayerHandoff()) { return false; }
                Client->ContinuePlayerHandoff();
                constexpr auto First = EHold::FirstUnit;
                if (!TestTrue(TEXT("An inconsistent battle delivery publishes no controls"),
                    Access::Respond(Client.Get(), 200, HoldMetadata(Control, 161, First, false)) &&
                    Access::Respond(Client.Get(), 200, HoldView(*this, Control, 161, First)) &&
                    State.Error.Contains(TEXT("revealed secondary mission choices changed")) &&
                    DisplayClearedForHandoff(State) && NoActions(State))) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("The rejected battle view cannot bind the next handoff"),
                    Access::Respond(Client.Get(), 200, HoldMetadata(Control, 162, First, false)) &&
                    Access::Respond(Client.Get(), 200, PairView(*this, Control, 162, First, false)) &&
                    PairBoard(State, false, false) && State.HasAvailableOption(MoveScouts))) { return false; }
                Attempts.Reset();
                Client->SubmitOption(MoveScouts);
                Client->SubmitOption(MoveScouts);
                Wire::FCommandEnvelope Command;
                const auto Body = Access::PendingBody(Client.Get());
                if (!TestTrue(TEXT("Only A's corrected delivery can submit the Scouts once"),
                    Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                    Access::UsesPlayerACredential(Client.Get()) &&
                    Wire::ReadCommandEnvelope(Body, Command, Error, Wire::EWireProfile::Contract49) &&
                    Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, 162,
                        HoldAlias(First), MoveScouts), ESearchCase::CaseSensitive) && NoActions(State))) { return false; }
            }
            Client->Shutdown();
        }
        for (const auto Step : {EHold::FirstUnit, EHold::VehicleAction, EHold::Overwatch})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            auto& State = Access::MutableState(Client.Get());
            const bool bStop = Step == EHold::Overwatch;
            const auto Valid = PairView(*this, Control, 105, Step, bViewerB);
            Client->OpenExistingSession(Endpoint, Control.Id, bViewerB ? TEXT("player-b") : TEXT("player-a"));
            if (!TestTrue(TEXT("Open with authenticated actor and request"),
                Access::Respond(Client.Get(), 200, HoldMetadata(Control, 105, Step, bViewerB)))) { return false; }
            Wire::FReadError Error;
            TSharedPtr<FJsonObject> Root;
            if (!Wire::ParseObject(Valid, Root, Error)) { return false; }
            const auto View = Root->GetObjectField(TEXT("projection"));
            const auto Pending = View->GetObjectField(TEXT("pending_decision"));
            Pending->SetStringField(TEXT("actor_id"), bStop ? TEXT("player-a") : TEXT("player-b"));
            TArray<FString> Invalid = {DrawJson(Root), Valid.Replace(TEXT("command_points"), TEXT("missing")),
                Valid.Replace(TEXT("victory_points"), TEXT("missing")), Valid.Replace(TEXT("bring-it-down"), TEXT("cleanse")),
                Valid.Replace(TEXT("public_secondary_mission_card_states"), TEXT("missing"))};
            Pending->SetStringField(TEXT("actor_id"), bStop ? TEXT("player-b") : TEXT("player-a"));
            View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
            Invalid.Add(DrawJson(Root));
            View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
            const auto Cards = View->GetArrayField(TEXT("public_secondary_mission_card_states"));
            View->SetArrayField(TEXT("public_secondary_mission_card_states"), {Cards[1], Cards[0], Cards[2], Cards[3]});
            Invalid.Add(DrawJson(Root));
            View->SetArrayField(TEXT("public_secondary_mission_card_states"), {Cards[0], Cards[1], Cards[3], Cards[2]});
            Invalid.Add(DrawJson(Root));
            View->SetArrayField(TEXT("public_secondary_mission_card_states"), {Cards[0], Cards[1], Cards[2]});
            Invalid.Add(DrawJson(Root));
            View->SetArrayField(TEXT("public_secondary_mission_card_states"), Cards);
            Cards[0]->AsObject()->SetStringField(TEXT("player_id"), TEXT("player-b"));
            Invalid.Add(DrawJson(Root));
            Cards[0]->AsObject()->SetStringField(TEXT("player_id"), TEXT("player-a"));
            const auto B = Cards[2]->AsObject();
            B->SetBoolField(TEXT("hidden"), true);
            Invalid.Add(DrawJson(Root));
            B->SetBoolField(TEXT("hidden"), false);
            B->SetStringField(TEXT("status"), TEXT("discarded"));
            Invalid.Add(DrawJson(Root));
            B->SetStringField(TEXT("status"), TEXT("active"));
            B->SetStringField(TEXT("player_id"), TEXT("player-a"));
            Invalid.Add(DrawJson(Root));
            for (const auto& Bad : Invalid)
            {
                if (!TestTrue(TEXT("A changed actor, turn, points, card, visibility or owner blocks both viewers"),
                    Bad != Valid && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
                    !State.OpeningChoices && !State.BattleTurn && State.Models.IsEmpty())) { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("Only the verified player view restores the board"),
                Access::Respond(Client.Get(), 200, Valid) && PairBoard(State, bViewerB, bStop))) { return false; }
            const auto Old = State.FixedMovementOffer;
            Client->Refresh();
            if (!TestTrue(TEXT("Fresh delivery for an unchanged player revision"),
                NoActions(State) && !State.OpeningChoices && Access::Respond(Client.Get(), 200, Valid) &&
                PairBoard(State, bViewerB, bStop) && (!Old || State.FixedMovementOffer != Old))) { return false; }
            Attempts.Reset();
            const auto Current = State.FixedMovementOffer;
            State.FixedMovementOffer = Old;
            Client->SubmitOption(Step == EHold::FirstUnit ? MoveScouts : HoldScouts);
            Client->SubmitOption(TEXT("decline_stratagem_window"));
            if (!TestTrue(TEXT("No stale, waiting or reaction controls can dispatch"), Attempts.IsEmpty())) { return false; }
            State.FixedMovementOffer = Current;
            if (!TestTrue(TEXT("Clear the board before the first Fixed handoff"),
                Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State))) { return false; }
            const auto Different = bStop ? EHold::FirstUnit : Step == EHold::FirstUnit ? EHold::Pair : EHold::DeepAction;
            Attempts.Reset();
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("A different first Movement step cannot reopen play"),
                Access::Respond(Client.Get(), 200, HoldMetadata(Control, 161, Different, !bViewerB)) &&
                Access::Respond(Client.Get(), 200, PairView(*this, Control, 161, Different, !bViewerB)) &&
                State.Error.Contains(TEXT("Fixed mission turn")) && DisplayClearedForHandoff(State) && NoActions(State)))
            { return false; }
            Client->SubmitOption(MoveScouts);
            Client->SubmitOption(HoldScouts);
            if (!TestTrue(TEXT("No stale handoff can dispatch"), Attempts.Num() == 2 &&
                !Attempts[0].bMutation && !Attempts[1].bMutation)) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("The other player can resume the same public step"),
                Access::Respond(Client.Get(), 200, HoldMetadata(Control, 162, Step, !bViewerB)) &&
                Access::Respond(Client.Get(), 200, PairView(*this, Control, 162, Step, !bViewerB)) &&
                PairBoard(State, !bViewerB, bStop))) { return false; }
            // A verified refusal ends play in this session. Exercise it last,
            // after the first handoff from B has established A's own offer.
            if (bViewerB && !bStop && !CheckOpeningRefusal(*this, Client.Get(), Control, Attempts, false, 162,
                Step == EHold::FirstUnit ? MoveScouts : HoldScouts, TEXT("Movement"))) { return false; }
            Client->Shutdown();
        }
    }
    return true;
}

namespace LiveCoreDeclarationTest
{
bool LoadInPhaseSquad(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& Game,
    bool bAssault, bool bSecondTurn);
bool ScoutRifles(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Proposal,
    const FString& Enemy, const TCHAR* Type, bool bAllEligible);
bool LoadInPhaseOrder(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Count, bool bAssault);
}

namespace Profile495Tests
{
constexpr TCHAR BetaScouts[] = TEXT("army-beta:scout-redeploy-unit");
struct FPairStage
{
    EHold Shape;
    bool bTurnB;
    const TCHAR* RequestA;
    const TCHAR* RequestB;
    int32 CP;

    bool IsReaction() const { return Shape == EHold::Overwatch; }
    bool ActorB() const { return IsReaction() ? !bTurnB : bTurnB; }
    bool RoundTwo() const { return CP == 3; }
    const TCHAR* Request(bool bViewerB) const { return bViewerB ? RequestB : RequestA; }
    const TCHAR* Actor() const { return ActorB() ? TEXT("player-b") : TEXT("player-a"); }
    const TCHAR* Option() const
    {
        if (RoundTwo())
        {
            return Shape == EHold::FirstUnit ? MoveScouts : Shape == EHold::Pair ? MoveDeep :
                Shape == EHold::VehicleOnly ? MoveVehicle : Shape == EHold::VehicleAction ? TEXT("ingress") : HoldScouts;
        }
        return Shape == EHold::Shooting ? EndShooting : Shape == EHold::ScoutAction ? HoldScouts : BetaScouts;
    }
};

// Independent aliases for each player.
constexpr FPairStage PairStages[] = {
    {EHold::Overwatch, false, ARequest, BRequest, 1},
    {EHold::Shooting, false, NextRequest, DeployRequest, 1},
    {EHold::FirstUnit, true, PlaceRequest, NextUnit, 2},
    {EHold::ScoutAction, true, APlace, LastUnit, 2},
    {EHold::Overwatch, true, LastPlace, RedeployRequest, 2},
    {EHold::Shooting, true, RedeployBRequest, PrebattleRequest, 2},
    {EHold::FirstUnit, false, PrebattleBRequest, SecondRequest, 3}
};

constexpr FPairStage SecondMovement[] = {
    PairStages[6],
    {EHold::ScoutAction, false, ARequest, BRequest, 3},
    {EHold::Pair, false, NextRequest, DeployRequest, 3},
    {EHold::DeepAction, false, PlaceRequest, NextUnit, 3},
    {EHold::VehicleOnly, false, APlace, LastUnit, 3},
    {EHold::VehicleAction, false, LastPlace, RedeployRequest, 3}
};

static FString PairStatus(const FControl& Control, const FPairStage& Step, int32 Revision, bool bViewerB,
    const FString& Command = {})
{
    const auto Receipt = SetupReceipt(Control, Command.IsEmpty() ? FString(TEXT("synthetic-command")) : Command,
        Step.Shape == EHold::Shooting, Revision, bViewerB ? TEXT("player-b") : TEXT("player-a"), Step.Actor(),
        HoldDecision(Step.Shape), Step.Request(bViewerB));
    if (!Command.IsEmpty()) { return Receipt; }
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Receipt, Root, Error)) { return {}; }
    return DrawJson(Root->GetObjectField(TEXT("session")));
}

static FString PairRoundView(FAutomationTestBase& Test, const FControl& Control, const FPairStage& Step,
    int32 Revision, bool bViewerB, bool bMoved = false)
{
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    const auto Base = (bMoved ? MovedView(Test, Control, Revision, bViewerB, Step.Shape, 25) :
        PairView(Test, Control, Revision, Step.Shape, bViewerB)).Replace(HoldAlias(Step.Shape), Step.Request(bViewerB));
    if (!Wire::ParseObject(Base, Root, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Field = View->GetObjectField(TEXT("battlefield_view"));
    const auto Board = Field->GetObjectField(TEXT("interaction"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Request->GetObjectField(TEXT("payload"));
    for (const auto& Item : View->GetArrayField(TEXT("public_command_point_ledgers")))
    { Item->AsObject()->SetNumberField(TEXT("command_points"), Step.CP); }
    if (Step.RoundTwo())
    {
        View->SetNumberField(TEXT("battle_round"), 2);
        Payload->SetNumberField(TEXT("battle_round"), 2);
    }
    if (!Step.bTurnB) { return DrawJson(Root); }
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    if (Step.IsReaction())
    {
        // Swap the actor and turn owner in the issued window only.
        for (const auto* Key : {TEXT("pending_decision"), TEXT("pending_proposal")})
        {
            TSharedPtr<FJsonObject> Window;
            const auto Swapped = DrawJson(View->GetObjectField(Key)).Replace(TEXT("player-b"), TEXT("@reaction"))
                .Replace(TEXT("player-a"), TEXT("player-b")).Replace(TEXT("@reaction"), TEXT("player-a"));
            if (!Wire::ParseObject(Swapped, Window, Error)) { return {}; }
            View->SetObjectField(Key, Window);
        }
        return DrawJson(Root);
    }
    Request->SetStringField(TEXT("actor_id"), Step.Actor());
    Payload->SetStringField(TEXT("active_player_id"), Step.Actor());
    if (Step.Shape != EHold::ScoutAction)
    {
        const auto Limits = Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
        const auto Options = Request->GetArrayField(TEXT("options"));
        const auto Refs = Board->GetArrayField(TEXT("legal_candidate_refs"));
        const auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
        if (Step.Shape == EHold::Shooting)
        {
            const auto End = Options[2]->AsObject()->GetObjectField(TEXT("payload"));
            End->SetStringField(TEXT("active_player_id"), Step.Actor());
            End->SetArrayField(TEXT("skipped_unit_ids"), {MakeShared<FJsonValueString>(BetaScouts)});
            Request->SetArrayField(TEXT("options"), {Options[1], Options[2]});
            Board->SetArrayField(TEXT("legal_candidate_refs"), {Refs[1], Refs[2]});
            Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[2]});
        }
        else
        {
            Request->SetArrayField(TEXT("options"), {Options[1]});
            Board->SetArrayField(TEXT("legal_candidate_refs"), {Refs[1]});
            Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[1]});
        }
    }
    TSharedPtr<FJsonObject> Issued, Interaction;
    if (!Wire::ParseObject(DrawJson(Request).Replace(MoveScouts, BetaScouts), Issued, Error) ||
        !Wire::ParseObject(DrawJson(Board).Replace(MoveScouts, BetaScouts), Interaction, Error)) { return {}; }
    View->SetObjectField(TEXT("pending_decision"), Issued);
    Field->SetObjectField(TEXT("interaction"), Interaction);
    return DrawJson(Root);
}

static bool PairRoundBoard(const FLiveCoreSession& Client, const FPairStage& Step, bool bViewerB)
{
    using EView = ELiveCoreDecisionPresentation;
    const auto& State = Client.GetState();
    const auto Prompt = State.SetupPrompt(true, false);
    const auto Header = FString::Printf(TEXT("PLAYER %s   /   R%d   /   TURN %s   /   ACT %s"),
        bViewerB ? TEXT("B") : TEXT("A"), Step.RoundTwo() ? 2 : 1, Step.bTurnB ? TEXT("B") : TEXT("A"),
        Step.ActorB() ? TEXT("B") : TEXT("A"));
    if (!State.Error.IsEmpty() || !State.bOpeningDeployment || !State.BattleTurn || !State.OpeningChoices ||
        State.PlayerHeader() != Header || State.Models.Num() != 13 || State.UnplacedModelCount != 1 ||
        State.MissionSummary != TEXT("fixed: assassination, bring_it_down") || !State.OpeningTacticalOwner.IsEmpty() ||
        !State.TacticalCards.IsEmpty() || State.OpeningKeepOffer || State.OpeningDrawOffer || State.TacticalDraw ||
        State.Shooting || State.Deployment || State.MovementOrder || State.RapidIngress ||
        !State.PublicPoints || State.PublicPoints->CommandA != Step.CP || State.PublicPoints->CommandB != Step.CP ||
        State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 ||
        State.Phase != (Step.Shape == EHold::Shooting ? TEXT("battle / shooting") : TEXT("battle / movement")) ||
        (!Step.RoundTwo() && Access::MovementCount(Client) != (Step.Shape == EHold::ScoutAction && bViewerB ? 1 : 0)))
    { return false; }
    if (Step.RoundTwo())
    {
        if (!Prompt || State.Overwatch || State.FixedShootingOffer) { return false; }
        if (bViewerB)
        {
            return NoActions(State) && State.DecisionPresentation == EView::OtherActor &&
                FString(Prompt->Title) == TEXT("Waiting for a decision");
        }
        const auto* Title = Step.Shape == EHold::FirstUnit ? TEXT("Select the Scouts") :
            Step.Shape == EHold::ScoutAction ? TEXT("Keep the Scouts in place") :
            Step.Shape == EHold::Pair ? TEXT("Select Deep Strike") :
            Step.Shape == EHold::DeepAction ? TEXT("Keep Deep Strike in place") :
            Step.Shape == EHold::VehicleAction ? TEXT("Bring in the vehicle") : TEXT("Select the vehicle");
        return State.FixedMovementOffer && State.DecisionPresentation == EView::FiniteOptions &&
            State.RequestId == Step.Request(false) && State.RequestType == HoldDecision(Step.Shape) &&
            State.Options.Num() == 1 && State.HasAvailableOption(Step.Option()) &&
            State.Options[0].OfferedUnit.IsSet() != HoldAction(Step.Shape) && FString(Prompt->Title) == Title &&
            Warhammer::LiveCore::FocusMembers(State, 0).Num() ==
                (Step.Shape == EHold::FirstUnit ? 5 : Step.Shape == EHold::Pair ? 3 : 0);
    }
    if (bViewerB != Step.ActorB())
    {
        if (!NoActions(State) || !Prompt) { return false; }
        if (Step.IsReaction())
        {
            return State.DecisionPresentation == EView::FixedMovementComplete && FString(Prompt->Detail) ==
                (Step.ActorB() ? TEXT("Hand off to Player B for Fire Overwatch.") : TEXT("Hand off to Player A for Fire Overwatch."));
        }
        if (Step.Shape == EHold::Shooting)
        {
            return State.DecisionPresentation == EView::FixedShooting && FString(Prompt->Detail) ==
                (Step.ActorB() ? TEXT("Hand off to Player B to end Shooting.") :
                    TEXT("Hand off to Player A to choose a shooter or end Shooting."));
        }
        return State.DecisionPresentation == EView::OtherActor;
    }
    if (State.RequestId != Step.Request(bViewerB) || State.RequestType != HoldDecision(Step.Shape)) { return false; }
    if (Step.IsReaction())
    {
        return !Prompt && State.DecisionPresentation == EView::Overwatch && State.CurrentDecline() == State.Overwatch &&
            State.Overwatch && State.Overwatch->Opening && !State.Overwatch->Binding && !State.Overwatch->bDiagnostic &&
            !State.RequiresDeclineReview() && !LiveCoreProtocol::ReviewableStratagem(State) &&
            State.Options.IsEmpty() && !State.FixedMovementOffer && !State.FixedShootingOffer;
    }
    if (!Prompt || State.Overwatch || State.DecisionPresentation != EView::FiniteOptions ||
        State.Options.Num() != (Step.Shape == EHold::Shooting && !bViewerB ? 2 : 1) ||
        !State.HasAvailableOption(Step.Option())) { return false; }
    const auto Focus = Warhammer::LiveCore::FocusMembers(State, 0);
    if (Step.Shape == EHold::Shooting)
    {
        const int32 End = bViewerB ? 0 : 1;
        const auto& Row = State.Options[End];
        if (!State.FixedShootingOffer || State.FixedMovementOffer || Row.OfferedUnit || Row.bShowShootingUnitId ||
            Row.Id != EndShooting || !Warhammer::LiveCore::FocusMembers(State, End).IsEmpty()) { return false; }
        if (bViewerB)
        {
            return FString(Prompt->Title) == TEXT("End Shooting") && Row.SkippedShootingUnitIds == TArray<FString>{BetaScouts} &&
                FString(Prompt->Detail) == TEXT("Submit now skips the Scouts. No unit will fire.") &&
                State.FiniteOptionLabel(0) == FString(TEXT("End Shooting and skip 1 unit\n")) + BetaScouts;
        }
        return FString(Prompt->Title) == TEXT("Shooting") &&
            FString(Prompt->Detail) == TEXT("Select the Scouts to choose a shooting type, or end Shooting and skip both units.") &&
            State.HasAvailableOption(MoveScouts) && !State.HasAvailableOption(MoveDeep) &&
            State.Options[0].Id == MoveScouts && State.Options[0].bShowShootingUnitId && State.Options[0].OfferedUnit &&
            State.Options[0].SkippedShootingUnitIds.IsEmpty() && Focus.Num() == 5 && !Focus.ContainsByPredicate([&](int32 Index)
            {
                return !State.Models.IsValidIndex(Index) || !State.Models[Index].Id.StartsWith(MoveScouts) ||
                    Warhammer::LiveCore::FocusForModel(State, Index) != 0;
            }) && Row.SkippedShootingUnitIds == TArray<FString>{MoveDeep, MoveScouts} &&
            State.FiniteOptionLabel(1) == FString(TEXT("End Shooting and skip 2 units\n")) + MoveDeep + TEXT("\n") + MoveScouts;
    }
    if (!State.FixedMovementOffer || State.FixedShootingOffer) { return false; }
    if (Step.Shape == EHold::ScoutAction)
    {
        return !State.Options[0].OfferedUnit && Focus.IsEmpty() && State.FiniteOptionLabel(0) == TEXT("Remain Stationary") &&
            FString(Prompt->Title) == TEXT("Keep the Scouts in place");
    }
    return FString(Prompt->Title) == TEXT("Select the Scouts") && State.Options[0].OfferedUnit &&
        Focus.Num() == 5 && !Focus.ContainsByPredicate([&](int32 Index)
        {
            return !State.Models.IsValidIndex(Index) || !State.Models[Index].Id.StartsWith(BetaScouts) ||
                Warhammer::LiveCore::FocusForModel(State, Index) != 0;
        });
}
}

namespace Profile495Tests
{
enum class EScoutShot { Type, Remaining, Declaration, Groups };

static const TCHAR* ShotDecision(EScoutShot Step)
{
    if (Step == EScoutShot::Groups) { return TEXT("select_attack_weapon_group"); }
    return Step == EScoutShot::Type ? TEXT("select_shooting_type") :
        Step == EScoutShot::Declaration ? TEXT("submit_shooting_declaration") : TEXT("select_shooting_unit");
}

static const TCHAR* ShotAlias(EScoutShot Step, bool bViewerB)
{
    return PairStages[Step == EScoutShot::Type ? 2 : Step == EScoutShot::Groups ? 4 : 3].Request(bViewerB);
}

static FString ShotStatus(const FControl& Control, EScoutShot Step, int32 Revision, bool bViewerB,
    const FString& Command = {})
{
    const auto Receipt = SetupReceipt(Control, Command.IsEmpty() ? FString(TEXT("synthetic-command")) : Command,
        Step == EScoutShot::Groups, Revision, bViewerB ? TEXT("player-b") : TEXT("player-a"),
        TEXT("player-a"), ShotDecision(Step), ShotAlias(Step, bViewerB));
    if (!Command.IsEmpty()) { return Receipt; }
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Receipt, Root, Error)) { return {}; }
    return DrawJson(Root->GetObjectField(TEXT("session")));
}

// Complete the public unit and model joins for the synthetic sight witnesses.
static void ShotCards(const TSharedPtr<FJsonObject>& View)
{
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->
        GetObjectField(TEXT("models_by_id"));
    for (const auto* Id : {MoveScouts, MoveDeep, BetaScouts})
    {
        const auto Unit = MakeShared<FJsonObject>(*Units->GetObjectField(MoveVehicle));
        Unit->SetStringField(TEXT("unit_instance_id"), Id);
        TArray<TSharedPtr<FJsonValue>> Members;
        for (const auto& Pair : Models->Values)
        {
            const auto Model = Pair.Value->AsObject();
            if (Model->GetStringField(TEXT("unit_instance_id")) != Id) { continue; }
            const FString Member = Model->GetStringField(TEXT("model_instance_id"));
            Unit->SetField(TEXT("owner_player_id"), Model->TryGetField(TEXT("owner_player_id")));
            Members.Add(MakeShared<FJsonValueString>(Member));
            const auto Detail = MakeShared<FJsonObject>(*Cards->GetObjectField(TEXT("army-alpha:strategic-reserve-unit:1")));
            Detail->SetStringField(TEXT("unit_instance_id"), Id);
            Detail->SetStringField(TEXT("model_instance_id"), Member);
            Cards->SetObjectField(Member, Detail);
        }
        Unit->SetArrayField(TEXT("model_instance_ids"), MoveTemp(Members));
        Units->SetObjectField(Id, Unit);
    }
}

static bool ShotGroups(FAutomationTestBase& Test, const FControl& Control, const TSharedPtr<FJsonObject>& View,
    const TSharedPtr<FJsonObject>& Proposal, bool bViewerB)
{
    TSharedPtr<FJsonObject> Fixture;
    if (!LiveCoreDeclarationTest::LoadInPhaseOrder(Test, Fixture, 5, false)) { return false; }
    const auto Request = Fixture->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    Request->SetStringField(TEXT("request_id"), ShotAlias(EScoutShot::Groups, bViewerB));
    const auto Payload = Request->GetObjectField(TEXT("payload"));
    Payload->SetStringField(TEXT("game_id"), Control.Game);
    const auto& Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto& Targets = Proposal->GetArrayField(TEXT("target_candidates"));
    auto Rows = Request->GetArrayField(TEXT("options"));
    if (bViewerB) { Rows.Swap(0, 1); }
    TArray<TSharedPtr<FJsonValue>> Ids;
    for (const auto& Value : Rows)
    {
        const auto Row = Value->AsObject();
        const auto Group = Row->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
        const auto Contribution = Group->GetArrayField(TEXT("contributions"))[0]->AsObject();
        const int32 Index = Contribution->GetIntegerField(TEXT("pool_index"));
        const auto Weapon = Weapons[Index]->AsObject();
        const auto Target = Targets[4 - Index]->AsObject();
        const auto Signature = Group->GetObjectField(TEXT("signature"));
        Contribution->SetField(TEXT("weapon_instance_id"), Weapon->TryGetField(TEXT("weapon_instance_id")));
        for (const auto& Part : {Contribution, Signature})
        { Part->SetField(TEXT("attacker_model_instance_id"), Weapon->TryGetField(TEXT("model_instance_id"))); }
        for (const auto* Key : {TEXT("target_visible_model_ids"), TEXT("target_in_range_model_ids"), TEXT("targeting_rule_ids")})
        { Signature->SetField(Key, Target->TryGetField(Key)); }
        const FString Id = TEXT("attack-group:") + FString::ChrN(16, static_cast<TCHAR>((bViewerB ? TEXT('1') : TEXT('a')) + Index));
        Group->SetStringField(TEXT("group_id"), Id);
        Row->SetStringField(TEXT("option_id"), Id);
        Row->SetStringField(TEXT("label"), Id);
        Ids.Add(MakeShared<FJsonValueString>(Id));
    }
    Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"))->
        SetArrayField(TEXT("candidate_option_ids"), Ids);
    Payload->SetArrayField(TEXT("group_ids"), MoveTemp(Ids));
    Request->SetArrayField(TEXT("options"), MoveTemp(Rows));
    View->SetObjectField(TEXT("pending_decision"), Request);
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->
        SetArrayField(TEXT("selected_or_acting_entity_ids"), {MakeShared<FJsonValueString>(BetaScouts)});
    return true;
}

// Vary Core's offered inventory independently of the positions. The client
// may only use the issued candidates and never computes range or visibility.
static FString ShotProjection(FAutomationTestBase& Test, const FControl& Control, EScoutShot Step,
    int32 Revision, bool bViewerB, bool bMoved, bool bPartial = false)
{
    TSharedPtr<FJsonObject> Root, Fixture;
    Wire::FReadError Error;
    if (!Wire::ParseObject(PairRoundView(Test, Control, PairStages[1], Revision, bViewerB, bMoved), Root, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Field = View->GetObjectField(TEXT("battlefield_view"));
    const auto Board = Field->GetObjectField(TEXT("interaction"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Request->GetObjectField(TEXT("payload"));
    const auto Id = ShotAlias(Step, bViewerB);
    const auto Source = PairStages[1].Request(bViewerB);
    const FString Result = TEXT("view-result-") + FString::ChrN(64, bViewerB ? TEXT('e') : TEXT('c'));
    Board->SetStringField(TEXT("request_id"), Id);
    Request->SetStringField(TEXT("request_id"), Id);
    Request->SetStringField(TEXT("decision_type"), ShotDecision(Step));
    if (Step == EScoutShot::Remaining)
    {
        const auto Options = Request->GetArrayField(TEXT("options"));
        const auto Refs = Board->GetArrayField(TEXT("legal_candidate_refs"));
        Options[2]->AsObject()->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("skipped_unit_ids"),
            {MakeShared<FJsonValueString>(MoveDeep)});
        Request->SetArrayField(TEXT("options"), {Options[0], Options[2]});
        Board->SetArrayField(TEXT("legal_candidate_refs"), {Refs[0], Refs[2]});
        Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"))->
            SetArrayField(TEXT("candidate_option_ids"), {MakeShared<FJsonValueString>(MoveDeep), MakeShared<FJsonValueString>(EndShooting)});
        return DrawJson(Root);
    }
    Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {MakeShared<FJsonValueString>(MoveScouts)});
    Board->SetArrayField(TEXT("legal_candidate_refs"), {});
    if (Step == EScoutShot::Type)
    {
        if (!Wire::ParseObject(PairView(Test, Control, Revision, EHold::ScoutAction, bViewerB), Fixture, Error)) { return {}; }
        const auto UI = Fixture->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"))->
            GetObjectField(TEXT("interaction"));
        UI->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"),
            {MakeShared<FJsonValueString>(TEXT("normal"))});
        Request->SetObjectField(TEXT("interaction"), UI);
        Payload->SetStringField(TEXT("unit_instance_id"), MoveScouts);
        Payload->SetStringField(TEXT("source_decision_request_id"), Source);
        Payload->SetStringField(TEXT("source_decision_result_id"), Result);
        const auto Data = MakeShared<FJsonObject>(*Payload);
        Data->SetStringField(TEXT("submission_kind"), ShotDecision(Step));
        Data->SetStringField(TEXT("shooting_type"), TEXT("normal"));
        Payload->SetArrayField(TEXT("legal_shooting_types"), {MakeShared<FJsonValueString>(TEXT("normal"))});
        const auto Row = MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("option_id"), TEXT("normal"));
        Row->SetStringField(TEXT("label"), TEXT("Normal Shooting"));
        Row->SetObjectField(TEXT("payload"), Data);
        Request->SetArrayField(TEXT("options"), {MakeShared<FJsonValueObject>(Row)});
        return DrawJson(Root);
    }
    if (!LiveCoreDeclarationTest::LoadInPhaseSquad(Test, Fixture, Control.Game, false, false)) { return {}; }
    const auto Pending = Fixture->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    const auto Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    Pending->SetStringField(TEXT("request_id"), Id);
    Proposal->SetStringField(TEXT("request_id"), Id);
    Proposal->SetStringField(TEXT("source_decision_request_id"), Source);
    Proposal->SetStringField(TEXT("source_decision_result_id"), Result);
    Proposal->SetStringField(TEXT("ruleset_descriptor_hash"), Rules);
    ShotCards(View);
    const auto Unavailable = Proposal->GetArrayField(TEXT("target_candidates"))[2];
    if (!LiveCoreDeclarationTest::ScoutRifles(View, Proposal, BetaScouts, TEXT("normal"), true)) { return {}; }
    auto Targets = Proposal->GetArrayField(TEXT("target_candidates"));
    if (bPartial && Step == EScoutShot::Declaration) { Targets[2] = Unavailable; }
    Proposal->SetStringField(TEXT("visibility_cache_key"), TEXT("los:0123456789abcdef"));
    int32 Observer = 0;
    for (const auto& Value : Targets)
    {
        const auto Target = Value->AsObject();
        Target->SetField(TEXT("visibility_cache_key"), Proposal->TryGetField(TEXT("visibility_cache_key")));
        Target->GetObjectField(TEXT("weapon_ability_selection_context"))->SetStringField(TEXT("source_request_id"), Id);
        if (!Target->GetBoolField(TEXT("is_legal"))) { continue; }
        const auto Sight = Target->GetObjectField(TEXT("line_of_sight_witness"));
        Sight->SetStringField(TEXT("context_fingerprint"), FString::ChrN(64, static_cast<TCHAR>(TEXT('1') + Observer++)));
        Sight->SetStringField(TEXT("ruleset_descriptor_hash"), Rules);
        Sight->SetField(TEXT("los_cache_key"), Proposal->TryGetField(TEXT("visibility_cache_key")));
    }
    Proposal->SetArrayField(TEXT("target_candidates"), MoveTemp(Targets));
    if (Step == EScoutShot::Groups)
    {
        return ShotGroups(Test, Control, View, Proposal, bViewerB) ? DrawJson(Root) : FString();
    }
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetObjectField(TEXT("pending_proposal"), Proposal);
    return DrawJson(Root);
}

static bool ShotBoard(const FLiveCoreState& State, EScoutShot Step, bool bViewerB, bool bFive = false)
{
    using EView = ELiveCoreDecisionPresentation;
    const auto Prompt = State.SetupPrompt(true, false);
    if (!State.Error.IsEmpty() || !State.BattleTurn || !State.OpeningChoices || !State.bOpeningDeployment ||
        State.Phase != TEXT("battle / shooting") || State.Models.Num() != 13 || State.UnplacedModelCount != 1 ||
        State.PlayerHeader() != (bViewerB ? TEXT("PLAYER B   /   R1   /   TURN A   /   ACT A") :
            TEXT("PLAYER A   /   R1   /   TURN A   /   ACT A")) ||
        !State.PublicPoints || State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 1 ||
        State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 ||
        State.WeaponGroups || State.Overwatch || State.FixedMovementOffer || !State.TacticalCards.IsEmpty() ||
        !Warhammer::LiveCore::FocusMembers(State, 0).IsEmpty()) { return false; }
    if (Step == EScoutShot::Declaration && bFive && !bViewerB)
    {
        const auto& Offer = State.Shooting;
        return !Prompt && State.DecisionPresentation == EView::Shooting && !State.FixedShootingOffer && State.Options.IsEmpty() &&
            State.RequestId == ShotAlias(Step, false) && State.RequestType == ShotDecision(Step) &&
            Offer && Offer->bOpeningScoutDeclaration && Offer->Opening && Offer->UsesExplicitSelection() &&
            Offer->InPhaseSquad == ELiveCoreInPhaseSquad::Normal && Offer->EligibleCount == 5 && Offer->Weapons.Num() == 5 &&
            Offer->EligibleIndex == INDEX_NONE && Offer->UnitId == MoveScouts && Offer->TargetUnitId == BetaScouts &&
            Offer->SourceRequestId == NextRequest && Offer->SourceResultId == TEXT("view-result-") + FString::ChrN(64, TEXT('c'));
    }
    if (State.Shooting || !Prompt) { return false; }
    if (Step == EScoutShot::Type && !bViewerB)
    {
        return State.DecisionPresentation == EView::FiniteOptions && State.FixedShootingOffer &&
            State.RequestId == ShotAlias(Step, false) && State.RequestType == ShotDecision(Step) &&
            State.Options.Num() == 1 && State.HasAvailableOption(TEXT("normal")) && !State.Options[0].OfferedUnit &&
            State.FiniteOptionLabel(0) == TEXT("Normal Shooting") && FString(Prompt->Title) == TEXT("Scout shooting");
    }
    if (!NoActions(State)) { return false; }
    if (Step == EScoutShot::Type)
    {
        return State.DecisionPresentation == EView::ScoutTypePending &&
            FString(Prompt->Detail) == TEXT("Hand off to Player A to choose a shooting type for the Scouts.");
    }
    if (Step == EScoutShot::Groups)
    {
        return State.DecisionPresentation == EView::ScoutGroupsPending &&
            FString(Prompt->Detail) == TEXT("Player A has five rifle groups. The preview stops before choosing one or rolling dice.");
    }
    if (Step == EScoutShot::Remaining)
    {
        return State.DecisionPresentation == EView::DeepShooterPending &&
            FString(Prompt->Detail) == TEXT("The preview stops before Player A chooses Deep Strike or ends Shooting.");
    }
    return bFive ? State.DecisionPresentation == EView::ScoutDeclarationPending &&
        FString(Prompt->Detail) == TEXT("Hand off to Player A to declare all five Scout rifles.") :
        State.DecisionPresentation == EView::ScoutDeclarationLimited &&
        FString(Prompt->Detail) == TEXT("This preview requires five eligible rifles. No shot has been declared.");
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutType495Test,
    "Warhammer.LiveCore.Unit.Profile.ScoutType495", CreationFlags)
bool FLiveCoreScoutType495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const bool bMoved : {false, true})
    {
        for (const auto Stop : {EScoutShot::Remaining, EScoutShot::Declaration})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            auto& State = Access::MutableState(Client.Get());
            Client->OpenExistingSession(Endpoint, Control.Id);
            if (!TestTrue(TEXT("Both paired Fixed starts allow Scouts or the original skip"),
                Access::Respond(Client.Get(), 200, PairStatus(Control, PairStages[1], 107, false)) &&
                Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, PairStages[1], 107, false, bMoved)) &&
                PairRoundBoard(Client.Get(), PairStages[1], false))) { return false; }
            for (const auto Step : {EScoutShot::Type, Stop})
            {
                const bool bUnit = Step == EScoutShot::Type;
                const TCHAR* Option = bUnit ? MoveScouts : TEXT("normal");
                const int32 Before = bUnit ? 107 : 111;
                const int32 After = bUnit ? 111 : 115;
                const auto Good = State;
                Attempts.Reset();
                if (bUnit) { State.Options[0].OfferedUnit->ModelIds.Swap(0, 1); }
                else { State.Options[0].Label = TEXT("Assault Shooting"); }
                Client->SubmitOption(Option);
                State = Good;
                State.Models[0].FacingDegrees += 1;
                Client->SubmitOption(Option);
                State = Good;
                for (const auto* Invalid : {MoveDeep, MoveVehicle, TEXT("assault"), TEXT("Normal"), bUnit ? TEXT("normal") : EndShooting})
                { Client->SubmitOption(Invalid); }
                if (!TestTrue(TEXT("Stale members, changed rows and unrelated commands stay local"), Attempts.IsEmpty())) { return false; }
                Client->SubmitOption(Option);
                Client->SubmitOption(Option);
                Wire::FCommandEnvelope Command;
                Wire::FReadError Error;
                const auto Original = Access::PendingBody(Client.Get());
                if (!TestTrue(TEXT("Exactly the issued finite ID and current A revision, no proposal"),
                    Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && NoActions(State) &&
                    Access::UsesPlayerACredential(Client.Get()) &&
                    Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
                    Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, Good.RequestId, Option),
                        ESearchCase::CaseSensitive))) { return false; }
                const auto Receipt = ShotStatus(Control, Step, After, false, Command.CommandId);
                for (const auto& Bad : {FString(), Receipt.Replace(ShotAlias(Step, false), NextRequest),
                    Receipt.Replace(ShotDecision(Step), TEXT("select_movement_unit")),
                    SetupReceipt(Control, Command.CommandId, false, After, TEXT("player-a"), TEXT("player-b"),
                        ShotDecision(Step), ShotAlias(Step, false))})
                {
                    Attempts.Reset();
                    if (!TestTrue(TEXT("Only explicit reconciliation may repeat an uncertain choice"),
                        Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown && State.bCanReconcile &&
                        !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() && NoActions(State) && Attempts.IsEmpty()))
                    { return false; }
                    Client->ReconcileUnknown();
                    if (!TestTrue(TEXT("The original command body is retained"), Attempts.Num() == 1 &&
                        Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
                }
                const auto Body = ShotProjection(*this, Control, Step, After, false, bMoved, !bMoved);
                const auto Drift = Step == EScoutShot::Remaining ?
                    PairRoundView(*this, Control, PairStages[1], After, false, bMoved).Replace(NextRequest, ShotAlias(Step, false)) :
                    Body.Replace(NextRequest, LastPlace);
                if (!TestTrue(TEXT("The receipt must match the next projection, including source or exact remaining inventory"),
                    !Body.IsEmpty() && Drift != Body && Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted &&
                    NoActions(State) && Access::Respond(Client.Get(), 200, Drift) && !State.Error.IsEmpty() && NoActions(State)))
                { return false; }
                Client->Refresh();
                if (!TestTrue(TEXT("A changed board cannot complete this transition"),
                    Access::Respond(Client.Get(), 200, ShotProjection(*this, Control, Step, After, false, !bMoved)) &&
                    !State.Error.IsEmpty() && NoActions(State))) { return false; }
                Client->Refresh();
                if (!TestTrue(TEXT("A sees the verified successor once"), Access::Respond(Client.Get(), 200, Body) &&
                    ShotBoard(State, Step, false, bMoved) && State.AcceptedActionCount == (bUnit ? 1 : 2))) { return false; }
            }
            Attempts.Reset();
            for (const auto* Id : {MoveDeep, MoveScouts, EndShooting, TEXT("normal"), TEXT("submit_parameterized_payload")})
            { Client->SubmitOption(Id); }
            if (!TestTrue(TEXT("Neither successor can submit an unchecked finite choice"),
                Attempts.IsEmpty() && Client->BeginPlayerHandoff())) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("B has independent metadata and no control over the remaining choice"),
                Access::Respond(Client.Get(), 200, ShotStatus(Control, Stop, 81, true)) &&
                Access::Respond(Client.Get(), 200, ShotProjection(*this, Control, Stop, 81, true, bMoved, !bMoved)) &&
                ShotBoard(State, Stop, true, bMoved))) { return false; }
            Client->Shutdown();
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutTypeGuards495Test,
    "Warhammer.LiveCore.Unit.Profile.ScoutTypeGuards495", CreationFlags)
bool FLiveCoreScoutTypeGuards495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    // Each bound refusal closes its own fresh session. A mismatched ruleset
    // or player permission must retain only the original command for reconciliation.
    for (const bool bType : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(Endpoint, Control.Id);
        const auto Status = bType ? ShotStatus(Control, EScoutShot::Type, 121, false) :
            PairStatus(Control, PairStages[1], 121, false);
        const auto Body = bType ? ShotProjection(*this, Control, EScoutShot::Type, 121, false, true) :
            PairRoundView(*this, Control, PairStages[1], 121, false, true);
        if (!TestTrue(TEXT("Open A's current Scout or Normal Shooting choice"),
            Access::Respond(Client.Get(), 200, Status) && Access::Respond(Client.Get(), 200, Body)) ||
            !CheckOpeningRefusal(*this, Client.Get(), Control, Attempts, false, 121,
                bType ? TEXT("normal") : MoveScouts, TEXT("Shooting"))) { return false; }
        Client->Shutdown();
    }
    for (const auto Step : {EScoutShot::Type, EScoutShot::Declaration, EScoutShot::Remaining})
    {
        for (const bool bViewerB : {false, true})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            const auto& State = Client->GetState();
            Client->OpenExistingSession(Endpoint, Control.Id, bViewerB ? TEXT("player-b") : TEXT("player-a"));
            if (!Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 121, bViewerB))) { return false; }
            const auto Good = ShotProjection(*this, Control, Step, 121, bViewerB, false, true);
            TArray<FString> BadViews{Good.Replace(TEXT("bring-it-down"), TEXT("cleanse")),
                Good.Replace(TEXT("selected_or_acting_entity_ids"), TEXT("missing_selection")),
                Good.Replace(TEXT("candidate_option_ids"), TEXT("missing_inventory"))};
            if (Step == EScoutShot::Remaining)
            {
                BadViews.Add(Good.Replace(TEXT("skipped_unit_ids"), TEXT("missing_skips")));
                BadViews.Add(Good.Replace(TEXT("CORE Deep Strike Unit"), TEXT("other")));
            }
            else
            {
                BadViews.Add(Good.Replace(PairStages[1].Request(bViewerB), ShotAlias(Step, bViewerB)));
                BadViews.Add(Good.Replace(TEXT("view-result-"), TEXT("result-")));
                BadViews.Add(Good.Replace(TEXT("normal"), TEXT("assault")));
                BadViews.Add(Good.Replace(Step == EScoutShot::Type ? TEXT("legal_shooting_types") : TEXT("target_candidates"),
                    TEXT("missing_field")));
            }
            for (const auto& Bad : BadViews)
            {
                if (!TestTrue(TEXT("Neither viewer can accept drift in the public shooting context"),
                    Bad != Good && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
                    !State.BattleTurn && State.Models.IsEmpty())) { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("Both players can reopen the verified decision with only their own controls"),
                Access::Respond(Client.Get(), 200, Good) && ShotBoard(State, Step, bViewerB))) { return false; }
            Client->Refresh();
            if (!TestTrue(TEXT("Refresh retains the same public boundary"),
                Access::Respond(Client.Get(), 200, Good) && ShotBoard(State, Step, bViewerB))) { return false; }
            if (Step == EScoutShot::Type && !bViewerB)
            {
                if (!Client->BeginPlayerHandoff()) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("B sees a public type prompt using an independent alias"),
                    Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 57, true)) &&
                    Access::Respond(Client.Get(), 200, ShotProjection(*this, Control, Step, 57, true, false)) &&
                    ShotBoard(State, Step, true) && Client->BeginPlayerHandoff())) { return false; }
                Client->ContinuePlayerHandoff();
                const auto Different = Good.Replace(NextRequest, LastPlace);
                if (!TestTrue(TEXT("The same A checkpoint must retain its original selection on handback"),
                    Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 121, false)) &&
                    Access::Respond(Client.Get(), 200, Different) && !State.Error.IsEmpty() && NoActions(State))) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("Only A receives the original Normal Shooting choice"),
                    Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 121, false)) &&
                    Access::Respond(Client.Get(), 200, Good) && ShotBoard(State, Step, false))) { return false; }
            }
            Attempts.Reset();
            Client->SubmitOption(TEXT("normal"));
            if (Step == EScoutShot::Type && !bViewerB)
            {
                Wire::FReadError Error;
                Wire::FCommandEnvelope Command;
                if (!TestTrue(TEXT("A's reopened type cannot return to its unit selection alias"),
                    Attempts.Num() == 1 && Attempts[0].bMutation &&
                    Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) &&
                    Access::Respond(Client.Get(), 200, ShotStatus(Control, EScoutShot::Remaining, 125, false, Command.CommandId)
                        .Replace(APlace, NextRequest)) && State.bUnknown && State.bCanReconcile && NoActions(State))) { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("Direct reopen can submit the verified type and stop at the reduced list"),
                    Access::Respond(Client.Get(), 200, ShotStatus(Control, EScoutShot::Remaining, 125, false, Command.CommandId)) &&
                    Access::Respond(Client.Get(), 200, ShotProjection(*this, Control, EScoutShot::Remaining, 125, false, false)) &&
                    ShotBoard(State, EScoutShot::Remaining, false) && State.AcceptedActionCount == 1)) { return false; }
            }
            else if (!TestTrue(TEXT("A waiting viewer and either stop remain read-only"), Attempts.IsEmpty() && NoActions(State)))
            { return false; }
            Client->Shutdown();
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutDeclaration495Test,
    "Warhammer.LiveCore.Unit.Profile.ScoutDeclaration495", CreationFlags)
bool FLiveCoreScoutDeclaration495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    using EShot = EScoutShot;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    const auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    Client->OpenExistingSession(Endpoint, Control.Id);
    Wire::FReadError Error;
    Wire::FCommandEnvelope Type;
    if (!Access::Respond(Client.Get(), 200, ShotStatus(Control, EShot::Type, 111, false)) ||
        !Access::Respond(Client.Get(), 200, ShotProjection(*this, Control, EShot::Type, 111, false, true))) { return false; }
    Client->SubmitOption(TEXT("normal"));
    if (!TestTrue(TEXT("The valid type receipt opens a five-rifle review for A immediately"),
        Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Type, Error, Wire::EWireProfile::Contract49) &&
        Access::Respond(Client.Get(), 200, ShotStatus(Control, EShot::Declaration, 115, false, Type.CommandId)) &&
        Access::Respond(Client.Get(), 200, ShotProjection(*this, Control, EShot::Declaration, 115, false, true)) &&
        ShotBoard(State, EShot::Declaration, false, true))) { return false; }

    const auto Offer = State.Shooting;
    FLiveCoreShootingReview Review;
    TArray<int32> Selected;
    Attempts.Reset();
    for (int32 Index : {4, 1, 2, 0, 3})
    {
        if (!TestTrue(TEXT("A partial selection never reaches review or submission"),
            !Review.Begin(Offer, Selected) && !Client->SubmitShooting(*Offer, Selected) &&
            Offer->ToggleSelection(Selected, Index))) { return false; }
    }
    if (!TestTrue(TEXT("No inferred shot, hold fire, duplicate rifle or target override"),
        !Client->SubmitShooting(*Offer) && !Review.Begin(Offer, {}, ELiveCoreShootingChoice::HoldFire) &&
        !Review.Begin(Offer, {0, 0, 2, 3, 4}) && !Client->SubmitShooting(*Offer, {0, 1, 2, 3, 5}) &&
        !Review.BeginTargets(Offer, {{0, MoveDeep}}) && Review.Begin(Offer, Selected))) { return false; }
    Review.Cancel();
    if (!TestTrue(TEXT("Cancel stays local and re-review requires an explicit confirmation"),
        !Review.Confirm(*Client) && Review.Begin(Offer, Selected) && Attempts.IsEmpty())) { return false; }
    const auto Before = State;
    State.Models[0].FacingDegrees += 1;
    TestFalse(TEXT("A changed pose invalidates confirmation"), Review.Confirm(*Client));
    State = Before;
    State.Models[0].PlacedUnitId.Reset();
    TestFalse(TEXT("An incomplete unit join invalidates confirmation"), Review.Confirm(*Client));
    State = Before;
    State.BoardBoundsInches.Max.X += 1;
    TestFalse(TEXT("A changed board invalidates confirmation"), Review.Confirm(*Client));
    State = Before;
    State.PublicPoints->CommandA = 2;
    TestFalse(TEXT("The current points belong to this turn"), Review.Confirm(*Client));
    State = Before;
    for (const auto* Profile : {TEXT(""), TEXT("-WarhammerCoreVersion=49.4.0")})
    {
        const auto Other = MakeShared<FLiveCoreSession>(Profile);
        Access::RecordAndBlockRequests(Other.Get(), Attempts);
        Access::MutableState(Other.Get()) = State;
        Access::BindViewer(Other.Get(), TEXT("player-a"), Control.Game);
        TestFalse(TEXT("Other profiles cannot replay this review"), Review.Confirm(*Other));
        Other->Shutdown();
    }
    if (!TestTrue(TEXT("Only A sends one command, then the editor retires"),
        Attempts.IsEmpty() && Review.Confirm(*Client) && !Review.Confirm(*Client) && NoActions(State) &&
        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
        Access::UsesPlayerACredential(Client.Get()))) { return false; }
    const FString Original = Access::PendingBody(Client.Get());
    Wire::FCommandEnvelope Command;
    if (!Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49)) { return false; }
    const auto Submission = Command.Json->GetObjectField(TEXT("submission"));
    const auto Payload = Submission->GetObjectField(TEXT("payload"));
    const auto& Shots = Payload->GetArrayField(TEXT("declarations"));
    if (!TestTrue(TEXT("Use the current declaration alias with the original unit selection aliases"),
        Command.ExpectedSessionRevision == 115 && Command.RequestId && *Command.RequestId == APlace &&
        Submission->GetStringField(TEXT("submission_kind")) == TEXT("parameterized_payload") &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("shooting_declaration") &&
        Payload->GetStringField(TEXT("proposal_request_id")) == APlace &&
        Payload->GetStringField(TEXT("player_id")) == TEXT("player-a") && Payload->GetNumberField(TEXT("battle_round")) == 1 &&
        Payload->GetStringField(TEXT("unit_instance_id")) == MoveScouts &&
        Payload->GetStringField(TEXT("source_decision_request_id")) == NextRequest &&
        Payload->GetStringField(TEXT("source_decision_result_id")) == Offer->SourceResultId &&
        Payload->GetStringField(TEXT("visibility_cache_key")) == Offer->VisibilityKey &&
        Payload->HasTypedField<EJson::Null>(TEXT("firing_deck_selection")) && Shots.Num() == 5)) { return false; }
    for (int32 I = 0; I < Shots.Num(); ++I)
    {
        const auto Row = Shots[I]->AsObject();
        const auto& Rifle = Offer->Weapons[I];
        if (!TestTrue(TEXT("Each exact physical copy appears in inventory order with its one offered target"),
            Row->Values.Num() == 9 && Row->GetStringField(TEXT("weapon_instance_id")).Equals(Rifle.WeaponId, ESearchCase::CaseSensitive) &&
            Row->GetStringField(TEXT("attacker_model_instance_id")).Equals(Rifle.AttackerModelId, ESearchCase::CaseSensitive) &&
            Row->GetStringField(TEXT("weapon_profile_id")) == Rifle.ProfileId && Row->GetStringField(TEXT("wargear_id")) == Rifle.WargearId &&
            Row->GetStringField(TEXT("target_unit_instance_id")) == BetaScouts &&
            Row->GetStringField(TEXT("shooting_type")) == TEXT("normal") && Row->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty() &&
            Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_unit_instance_id")) &&
            Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_model_instance_id")))) { return false; }
    }
    const auto Receipt = ShotStatus(Control, EShot::Groups, 124, false, Command.CommandId);
    for (const auto& Bad : {FString(), Receipt.Replace(LastPlace, APlace), Receipt.Replace(LastPlace, NextRequest),
        Receipt.Replace(LastPlace, PlaceRequest), Receipt.Replace(Rules, Hash),
        Receipt.Replace(TEXT("submit_parameterized_decision"), TEXT("submit_finite_decision")),
        Receipt.Replace(ShotDecision(EShot::Groups), TEXT("use_stratagem")),
        ShotStatus(Control, EShot::Groups, 115, false, Command.CommandId),
        SetupReceipt(Control, Command.CommandId, true, 124, TEXT("player-a"), TEXT("player-b"), ShotDecision(EShot::Groups), LastPlace)})
    {
        Attempts.Reset();
        if (!TestTrue(TEXT("No automatic retry or handoff on an unconfirmed declaration"),
            Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) &&
            State.bUnknown && State.bCanReconcile && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
            State.AcceptedActionCount == 1 && NoActions(State) && Attempts.IsEmpty())) { return false; }
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("Only the same command may reconcile this declaration"),
            Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerACredential(Client.Get()) &&
            Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
    }
    const auto Groups = ShotProjection(*this, Control, EShot::Groups, 124, false, true);
    Attempts.Reset();
    if (!TestTrue(TEXT("Committed declaration fetches one new projection"),
        Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && State.bLastCommandCommitted &&
        Attempts.Num() == 1 && !Attempts[0].bMutation && NoActions(State))) { return false; }
    const FString WrongCopy = TEXT("weapon-instance:") + FString::ChrN(64, TEXT('f'));
    for (const auto& Bad : {Groups.Replace(*Offer->Weapons[0].WeaponId, *WrongCopy),
        ShotProjection(*this, Control, EShot::Groups, 124, false, false), Groups.Replace(LastPlace, APlace)})
    {
        if (!TestTrue(TEXT("A changed weapon, board or successor alias cannot complete the receipt"),
            Bad != Groups && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
            !State.bUnknown && !Client->CanBeginPlayerHandoff() && !Review.Confirm(*Client))) { return false; }
        Attempts.Reset();
        Client->Refresh();
        if (Attempts.Num() != 1 || Attempts[0].bMutation) { return false; }
    }
    if (!TestTrue(TEXT("Five unanswered groups end this preview"),
        Access::Respond(Client.Get(), 200, Groups) && ShotBoard(State, EShot::Groups, false) && State.AcceptedActionCount == 2))
    { return false; }
    Attempts.Reset();
    Client->SubmitOption(TEXT("attack-group:aaaaaaaaaaaaaaaa"));
    if (!TestTrue(TEXT("No implicit order or dice"), Attempts.IsEmpty() && Client->BeginPlayerHandoff())) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("B sees the same public pools through B's own aliases"),
        Access::Respond(Client.Get(), 200, ShotStatus(Control, EShot::Groups, 76, true)) &&
        Access::Respond(Client.Get(), 200, ShotProjection(*this, Control, EShot::Groups, 76, true, true)) &&
        ShotBoard(State, EShot::Groups, true) && !Review.Confirm(*Client))) { return false; }
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutDeclarationRefresh495Test,
    "Warhammer.LiveCore.Unit.Profile.ScoutDeclarationRefresh495", CreationFlags)
bool FLiveCoreScoutDeclarationRefresh495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    const auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    const auto& State = Client->GetState();
    constexpr auto Step = EScoutShot::Declaration;
    const auto Good = ShotProjection(*this, Control, Step, 113, false, true);
    Client->OpenExistingSession(Endpoint, Control.Id);
    if (!Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 113, false)) ||
        !Access::Respond(Client.Get(), 200, Good) || !ShotBoard(State, Step, false, true)) { return false; }
    FLiveCoreShootingReview Review;
    const TArray<int32> All{1, 3, 4, 2, 0};
    if (!Review.Begin(State.Shooting, All)) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("A fresh delivery invalidates the previous review even at the same revision"),
        NoActions(State) && Access::Respond(Client.Get(), 200, Good) && ShotBoard(State, Step, false, true) &&
        !Review.Confirm(*Client) && Client->BeginPlayerHandoff())) { return false; }
    const auto Waiting = ShotProjection(*this, Control, Step, 58, true, true);
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("B cannot silently replace A's five-copy inventory with a partial offer"),
        Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 58, true)) &&
        Access::Respond(Client.Get(), 200, ShotProjection(*this, Control, Step, 58, true, true, true)) && !State.Error.IsEmpty() &&
        NoActions(State))) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("B's waiting view exposes no shooting controls"),
        Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 58, true)) &&
        Access::Respond(Client.Get(), 200, Waiting) && ShotBoard(State, Step, true, true) &&
        !Review.Confirm(*Client) && Client->BeginPlayerHandoff())) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("Handback restores A's original declaration only"),
        Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 113, false)) &&
        Access::Respond(Client.Get(), 200, Good) && ShotBoard(State, Step, false, true))) { return false; }
    Review.Cancel();
    Attempts.Reset();
    Wire::FReadError Error;
    Wire::FCommandEnvelope Command;
    TSharedPtr<FJsonObject> Outcome;
    if (!Review.Begin(State.Shooting, All) || !Review.Confirm(*Client) ||
        !Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Command, Error, Wire::EWireProfile::Contract49) ||
        !Wire::ParseObject(Identity(Control.Receipt(Command.CommandId, false, TEXT("player-a"), 113, false, false)), Outcome, Error))
    { return false; }
    Outcome->SetStringField(TEXT("operation"), TEXT("submit_parameterized_decision"));
    Outcome->GetObjectField(TEXT("session"))->SetStringField(TEXT("ruleset_descriptor_hash"), Rules);
    if (!TestTrue(TEXT("A bound refusal stays distinct from an uncertain declaration"),
        Access::Respond(Client.Get(), 422, DrawJson(Outcome)) && !State.bUnknown && !State.bCanReconcile &&
        State.LastHttpStatus == 422 && State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
        !State.bLastCommandCommitted && State.AcceptedActionCount == 0 && State.Error.Contains(TEXT("proposal_invalid")) &&
        NoActions(State))) { return false; }
    Client->ReconcileUnknown();
    Client->Refresh();
    TestTrue(TEXT("The rejected declaration is never replayed"), Attempts.Num() == 1 && !Review.Confirm(*Client));
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutGroups495Test,
    "Warhammer.LiveCore.Unit.Profile.ScoutGroups495", CreationFlags)
bool FLiveCoreScoutGroups495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const auto Step : {EScoutShot::Declaration, EScoutShot::Groups})
    {
        for (const bool bViewerB : {false, true})
        {
            const auto Client = MakeShared<FLiveCoreSession>(Selection);
            TArray<FOpenRequestAttempt> Attempts;
            Access::HoldRequests(Client.Get(), Attempts);
            const auto& State = Client->GetState();
            Client->OpenExistingSession(Endpoint, Control.Id, bViewerB ? TEXT("player-b") : TEXT("player-a"));
            if (!Access::Respond(Client.Get(), 200, ShotStatus(Control, Step, 121, bViewerB))) { return false; }
            const auto Good = ShotProjection(*this, Control, Step, 121, bViewerB, true);
            const FString First = TEXT("weapon-instance:") + FString::ChrN(64, TEXT('a'));
            const FString Second = TEXT("weapon-instance:") + FString::ChrN(64, TEXT('b'));
            TArray<FString> BadViews{Good.Replace(*First, *Second), Good.Replace(TEXT("target_visible_model_ids"), TEXT("unknown_sight")),
                Good.Replace(TEXT("core-bolt-rifle:standard"), TEXT("core-bolt-rifle:other")),
                Good.Replace(TEXT("target_unit_instance_id"), TEXT("wrong_target")),
                Good.Replace(TEXT("model_display_by_id"), TEXT("missing_cards")),
                Good.Replace(TEXT("assassination"), TEXT("cleanse"))};
            if (Step == EScoutShot::Groups)
            {
                BadViews.Add(Good.Replace(TEXT("group_ids"), TEXT("wrong_groups")));
                BadViews.Add(Good.Replace(TEXT("pool_indices"), TEXT("missing_pools")));
                BadViews.Add(Good.Replace(TEXT("total_attacks"), TEXT("missing_count")));
                BadViews.Add(Good.Replace(TEXT("attack-sequence:"), TEXT("other:")));
                BadViews.Add(Good.Replace(bViewerB ? TEXT("attack-group:1111111111111111") : TEXT("attack-group:aaaaaaaaaaaaaaaa"),
                    bViewerB ? TEXT("attack-group:2222222222222222") : TEXT("attack-group:bbbbbbbbbbbbbbbb")));
            }
            else
            {
                BadViews.Add(Good.Replace(TEXT("observer_model_id"), TEXT("missing_observer")));
                BadViews.Add(Good.Replace(TEXT("context_fingerprint"), TEXT("missing_context")));
                BadViews.Add(Good.Replace(TEXT("los:0123456789abcdef"), TEXT("los:invalid")));
                BadViews.Add(Good.Replace(TEXT("required_weapon_ability_selections"), TEXT("missing_abilities")));
                BadViews.Add(Good.Replace(TEXT("target_profiles"), TEXT("missing_profiles")));
            }
            for (const auto& Bad : BadViews)
            {
                if (!TestTrue(TEXT("Malformed rifle, target, alias or battlefield data fail closed for both players"),
                    !Good.IsEmpty() && Bad != Good && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                    NoActions(State) && !State.WeaponGroups && State.Models.IsEmpty() && !State.BattleTurn)) { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("Both players reopen independently with controls restricted to A's declaration"),
                Access::Respond(Client.Get(), 200, Good) && ShotBoard(State, Step, bViewerB, true))) { return false; }
            Client->Refresh();
            if (!TestTrue(TEXT("Refresh never revives finite actions or rolls dice"),
                Access::Respond(Client.Get(), 200, Good) && ShotBoard(State, Step, bViewerB, true) &&
                !Attempts.ContainsByPredicate([](const auto& Attempt) { return Attempt.bMutation; }))) { return false; }
            Client->Shutdown();
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedPairRound495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedPairRound495", CreationFlags)
bool FLiveCoreFixedPairRound495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    const auto Revision = [](int32 Index, bool bViewerB) { return bViewerB ? 61 + 4 * Index : 101 + 7 * Index; };
    Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
    if (!TestTrue(TEXT("Open B's verified Fire Overwatch window"),
        Access::Respond(Client.Get(), 200, PairStatus(Control, PairStages[0], Revision(0, true), true)) &&
        Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, PairStages[0], Revision(0, true), true))))
    { return false; }

    for (int32 Index = 0; Index + 1 < static_cast<int32>(UE_ARRAY_COUNT(PairStages)); ++Index)
    {
        const auto& Step = PairStages[Index];
        const auto& Next = PairStages[Index + 1];
        const bool bViewerB = Step.ActorB();
        const int32 Before = Revision(Index, bViewerB);
        const int32 After = Revision(Index + 1, bViewerB);
        if (!TestTrue(TEXT("Act only from the issuing player's complete projection"),
            State.ProjectionRevision == Before && PairRoundBoard(Client.Get(), Step, bViewerB))) { return false; }
        const auto Prior = State;
        Client->Refresh();
        if (!TestTrue(TEXT("A fresh delivery retires the old controls at the same revision"),
            NoActions(State) && !State.OpeningChoices && !State.PublicPoints && !State.BattleTurn &&
            Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, Step, Before, bViewerB)) &&
            PairRoundBoard(Client.Get(), Step, bViewerB))) { return false; }
        Attempts.Reset();
        const auto Verified = State;
        const auto Decline = State.Overwatch;
        const auto Send = [&]()
        {
            if (Decline) { Client->DeclineStratagem(*Decline); }
            else { Client->SubmitOption(Step.Option()); }
        };
        if (Prior.Overwatch)
        {
            if (!TestTrue(TEXT("No stale or paid Overwatch"),
                !Client->DeclineStratagem(*Prior.Overwatch) && !Access::TryStratagemUse(Client.Get(), *Decline)))
            { return false; }
        }
        else
        {
            State.FixedMovementOffer = Prior.FixedMovementOffer;
            State.FixedShootingOffer = Prior.FixedShootingOffer;
            Send();
            State = Verified;
            if (Step.Shape == EHold::Shooting)
            {
                if (bViewerB) { State.Options[0].SkippedShootingUnitIds[0] = MoveScouts; }
                else { State.Options[1].SkippedShootingUnitIds.Swap(0, 1); }
            }
            else if (Step.Shape == EHold::FirstUnit) { State.Options[0].OfferedUnit->ModelIds.Swap(0, 1); }
            else { State.Options[0].Id = TEXT("advance"); }
            Send();
            State = Verified;
        }
        State.BattleTurn = Prior.BattleTurn;
        Send();
        State = Verified;
        State.ViewerPlayerId = bViewerB ? TEXT("player-a") : TEXT("player-b");
        Send();
        State = Verified;
        State.PublicPoints->CommandA++;
        Send();
        State = Verified;
        State.Models[0].FacingDegrees += 1;
        Send();
        State = Verified;
        State.OpeningChoices.Reset();
        Send();
        State = Verified;
        for (const auto* Id : {TEXT("advance"), TEXT("normal_move"), TEXT("decline_stratagem_window"), TEXT("draw"), MoveDeep})
        { Client->SubmitOption(Id); }
        if (Step.Shape != EHold::Shooting || bViewerB) { Client->SubmitOption(MoveScouts); }
        if (!TestTrue(TEXT("Reject changed identities, points, board, roles, inventory and unsupported actions"),
            Attempts.IsEmpty())) { return false; }

        Send();
        Send();
        Wire::FReadError Error;
        Wire::FCommandEnvelope Command;
        const auto Original = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("Exactly one command carries the issued viewer, alias and revision"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            (bViewerB ? Access::UsesPlayerBCredential(Client.Get()) : Access::UsesPlayerACredential(Client.Get())) &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.ExpectedSessionRevision == Before && Command.RequestId && *Command.RequestId == Step.Request(bViewerB) &&
            NoActions(State) && !State.OpeningChoices && State.Models.IsEmpty())) { return false; }
        if (Decline)
        {
            const auto Payload = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
            if (!TestTrue(TEXT("Only the decline is submitted, with no target or payment"),
                Command.SubmissionKind == TEXT("parameterized_payload") && Payload->Values.Num() == 1 &&
                Payload->GetStringField(TEXT("submission_kind")) == TEXT("decline_stratagem_window"))) { return false; }
        }
        else if (!TestTrue(TEXT("Submit only the issued finite option"), Original.Equals(
            LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, Step.Request(bViewerB), Step.Option()),
            ESearchCase::CaseSensitive))) { return false; }

        const auto Receipt = PairStatus(Control, Next, After, bViewerB, Command.CommandId);
        const auto WrongActor = SetupReceipt(Control, Command.CommandId, Step.IsReaction(), After, Step.Actor(),
            Next.ActorB() ? TEXT("player-a") : TEXT("player-b"), HoldDecision(Next.Shape), Next.Request(bViewerB));
        const auto WrongType = Receipt.Replace(HoldDecision(Next.Shape), HoldDecision(EHold::DrawB));
        for (const auto& Bad : {FString(), WrongActor, WrongType, Receipt.Replace(Next.Request(bViewerB), Step.Request(bViewerB))})
        {
            Attempts.Reset();
            if (!TestTrue(TEXT("A lost response, wrong actor, wrong decision or reused alias keeps the command locked"),
                Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown &&
                State.bCanReconcile && NoActions(State) && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
                Attempts.IsEmpty() && Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive)))
            { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Replay the identical command only when explicitly requested"),
                Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
        }

        const auto Body = PairRoundView(*this, Control, Next, After, bViewerB);
        if (!TestTrue(TEXT("A receipt cannot stand in for the acting viewer's successor projection"),
            Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && NoActions(State))) { return false; }
        // All of these are coherent public views in isolation. Their turn or
        // decision contradicts the accepted command despite the matching alias.
        const auto& Alternate = Next.RoundTwo() ? PairStages[2] : Next.IsReaction() ? PairStages[0] :
            Next.Shape == EHold::Shooting ? PairStages[Next.bTurnB ? 1 : 5] : PairStages[6];
        const auto Other = PairRoundView(*this, Control, Alternate, After, bViewerB)
            .Replace(Alternate.Request(bViewerB), Next.Request(bViewerB));
        const auto FirstRound = PairView(*this, Control, After, EHold::FirstUnit, bViewerB)
            .Replace(HoldAlias(EHold::FirstUnit), Next.Request(bViewerB));
        if (Next.RoundTwo())
        {
            const auto Partial = PairRoundView(*this, Control, SecondMovement[2], After, bViewerB)
                .Replace(SecondMovement[2].Request(bViewerB), Next.Request(bViewerB));
            if (!TestTrue(TEXT("B ending Shooting must open all three units, never a later R2 list"),
                Access::Respond(Client.Get(), 200, Partial) && State.bLastCommandAccepted &&
                !State.Error.IsEmpty() && NoActions(State) && !State.BattleTurn && !Client->CanBeginPlayerHandoff()))
            { return false; }
            Client->Refresh();
        }
        for (const auto& Bad : {Other, FirstRound, Body.Replace(TEXT("command_points"), TEXT("missing"))})
        {
            if (!TestTrue(TEXT("A mismatched projection never exposes a control or allows handoff"),
                Body != Bad && Access::Respond(Client.Get(), 200, Bad) && State.bLastCommandAccepted &&
                !State.Error.IsEmpty() && NoActions(State) && !State.BattleTurn && !Client->CanBeginPlayerHandoff()))
            { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("Refresh restores only the exact decision and unchanged board"),
            Access::Respond(Client.Get(), 200, Body) && PairRoundBoard(Client.Get(), Next, bViewerB))) { return false; }
        if (Next.ActorB() == bViewerB) { continue; }
        if (!TestTrue(TEXT("Clear the sender's delivery and receipt before Ready"),
            Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State) && !State.OpeningChoices && NoActions(State)))
        { return false; }
        const int32 OtherRevision = Revision(Index + 1, !bViewerB);
        Client->ContinuePlayerHandoff();
        if (Next.RoundTwo())
        {
            const auto Stale = PairView(*this, Control, OtherRevision, EHold::FirstUnit, false)
                .Replace(HoldAlias(EHold::FirstUnit), Next.Request(false));
            if (!TestTrue(TEXT("R2 handoff cannot regress to the matching R1 inventory, even at a new player revision"),
                Access::Respond(Client.Get(), 200, PairStatus(Control, Next, OtherRevision, false)) &&
                Access::Respond(Client.Get(), 200, Stale) && DisplayClearedForHandoff(State) &&
                !State.Error.IsEmpty() && NoActions(State))) { return false; }
            Client->ContinuePlayerHandoff();
        }
        if (!TestTrue(TEXT("Load the same public step from a different revision and alias"),
            Access::Respond(Client.Get(), 200, PairStatus(Control, Next, OtherRevision, !bViewerB)) &&
            Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, Next, OtherRevision, !bViewerB)) &&
            PairRoundBoard(Client.Get(), Next, !bViewerB) && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0))
        { return false; }
    }
    Attempts.Reset();
    Client->SubmitOption(MoveDeep);
    Client->SubmitOption(MoveVehicle);
    Client->SubmitOption(TEXT("normal_move"));
    Client->SubmitOption(EndShooting);
    TestTrue(TEXT("Only A's Scout selection is available at the start of round two"),
        Attempts.IsEmpty() && PairRoundBoard(Client.Get(), SecondMovement[0], false));
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedPairRoundGuards495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedPairRoundGuards495", CreationFlags)
bool FLiveCoreFixedPairRoundGuards495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    Wire::FReadError Error;
    for (const auto& Step : PairStages)
    {
        for (bool bViewerB : {false, true})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            auto& State = Access::MutableState(Client.Get());
            const auto Good = PairRoundView(*this, Control, Step, 117, bViewerB);
            const auto Metadata = PairStatus(Control, Step, 117, bViewerB);
            Client->OpenExistingSession(Endpoint, Control.Id, bViewerB ? TEXT("player-b") : TEXT("player-a"));
            if (!Access::Respond(Client.Get(), 200, Metadata)) { return false; }
            TSharedPtr<FJsonObject> Root;
            if (!Wire::ParseObject(Good, Root, Error)) { return false; }
            const auto View = Root->GetObjectField(TEXT("projection"));
            const auto Request = View->GetObjectField(TEXT("pending_decision"));
            const auto Options = Request->GetArrayField(TEXT("options"));
            const auto Payload = Request->GetObjectField(TEXT("payload"));
            TArray<FString> BadViews = {
                Good.Replace(Step.Request(bViewerB), Step.Request(!bViewerB)), Good.Replace(Hash, Rules),
                Good.Replace(TEXT("public_stratagem_use_records"), TEXT("missing")),
                Good.Replace(TEXT("strategic_reserves"), TEXT("reserves")),
                Good.Replace(TEXT("candidate_option_ids"), TEXT("other_ids"))};
            View->SetNumberField(TEXT("battle_round"), Step.RoundTwo() ? 1 : 2);
            BadViews.Add(DrawJson(Root));
            View->SetNumberField(TEXT("battle_round"), Step.RoundTwo() ? 2 : 1);
            View->SetStringField(TEXT("active_player_id"), Step.bTurnB ? TEXT("player-a") : TEXT("player-b"));
            BadViews.Add(DrawJson(Root));
            View->SetStringField(TEXT("active_player_id"), Step.bTurnB ? TEXT("player-b") : TEXT("player-a"));
            Request->SetStringField(TEXT("actor_id"), Step.ActorB() ? TEXT("player-a") : TEXT("player-b"));
            BadViews.Add(DrawJson(Root));
            Request->SetStringField(TEXT("actor_id"), Step.Actor());
            const auto CP = View->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject();
            CP->SetNumberField(TEXT("command_points"), Step.CP + 1);
            BadViews.Add(DrawJson(Root));
            CP->SetNumberField(TEXT("command_points"), Step.CP);
            const auto VP = View->GetArrayField(TEXT("public_victory_point_ledgers"))[1]->AsObject();
            VP->SetNumberField(TEXT("victory_points"), 1);
            BadViews.Add(DrawJson(Root));
            VP->SetNumberField(TEXT("victory_points"), 0);
            const auto Card = View->GetArrayField(TEXT("public_secondary_mission_card_states"))[3]->AsObject();
            Card->SetNumberField(TEXT("battle_round"), 2);
            BadViews.Add(DrawJson(Root));
            Card->SetNumberField(TEXT("battle_round"), 1);
            View->SetArrayField(TEXT("public_stratagem_use_records"), {MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())});
            BadViews.Add(DrawJson(Root));
            View->SetArrayField(TEXT("public_stratagem_use_records"), {});
            if (Step.IsReaction())
            {
                View->GetObjectField(TEXT("pending_proposal"))->GetObjectField(TEXT("context"))->
                    SetStringField(TEXT("active_player_id"), Step.Actor());
            }
            else if (Step.Shape == EHold::Shooting)
            {
                const auto End = Options.Last()->AsObject()->GetObjectField(TEXT("payload"));
                if (Step.bTurnB) { End->SetArrayField(TEXT("skipped_unit_ids"), {MakeShared<FJsonValueString>(MoveScouts)}); }
                else
                {
                    End->SetArrayField(TEXT("skipped_unit_ids"),
                        {MakeShared<FJsonValueString>(MoveScouts), MakeShared<FJsonValueString>(MoveDeep)});
                }
                BadViews.Add(DrawJson(Root));
                End->SetArrayField(TEXT("skipped_unit_ids"), {});
            }
            else if (Step.Shape == EHold::ScoutAction)
            {
                Payload->SetStringField(TEXT("unit_instance_id"), MoveScouts);
                BadViews.Add(Good.Replace(TEXT("normal_move"), TEXT("fall_back")));
            }
            else
            {
                Options[0]->AsObject()->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("model_instance_ids"), {});
                if (Step.RoundTwo())
                {
                    // The reserve vehicle must remain in every R2 selection.
                    const FPairStage MissingVehicle{EHold::DeepOnly, false, Step.RequestA, Step.RequestB, 3};
                    BadViews.Add(PairRoundView(*this, Control, MissingVehicle, 117, bViewerB));
                }
            }
            BadViews.Add(DrawJson(Root));
            for (const auto& Bad : BadViews)
            {
                if (!TestTrue(TEXT("Both viewers require a matching checkpoint, board, cards, points, turn and complete request"),
                    Bad != Good && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() &&
                    NoActions(State) && !State.BattleTurn && !State.OpeningChoices && !State.PublicPoints &&
                    State.Models.IsEmpty() && !Client->CanBeginPlayerHandoff())) { return false; }
                Client->Refresh();
            }
            if (!TestTrue(TEXT("Reopen directly at this decision with the correct viewer's controls"),
                Access::Respond(Client.Get(), 200, Good) && PairRoundBoard(Client.Get(), Step, bViewerB))) { return false; }
            Client->Refresh();
            if (!TestTrue(TEXT("Refresh preserves the waiting and read-only boundaries"),
                Access::Respond(Client.Get(), 200, Good) && PairRoundBoard(Client.Get(), Step, bViewerB))) { return false; }
            Attempts.Reset();
            if (bViewerB != Step.ActorB())
            {
                for (const auto* Id : {MoveScouts, MoveDeep, MoveVehicle, BetaScouts, HoldScouts, EndShooting, TEXT("draw")})
                { Client->SubmitOption(Id); }
                if (!TestTrue(TEXT("No submissions from a waiting viewer"), NoActions(State) && Attempts.IsEmpty()))
                { return false; }
            }
            if (Step.RoundTwo() && !bViewerB)
            {
                auto Earlier = MakeShared<FLiveCoreSession>(Selection);
                Access::HoldRequests(Earlier.Get(), Attempts);
                Earlier->OpenExistingSession(Endpoint, Control.Id);
                const auto First = PairView(*this, Control, 117, EHold::FirstUnit, false)
                    .Replace(HoldAlias(EHold::FirstUnit), Step.Request(false));
                if (!TestTrue(TEXT("Build the valid R1 control using even the same synthetic metadata"),
                    Access::Respond(Earlier.Get(), 200, Metadata) && Access::Respond(Earlier.Get(), 200, First) &&
                    PairBoard(Earlier->GetState(), false, false))) { return false; }
                const auto SecondRound = State;
                State = Earlier->GetState();
                Attempts.Reset();
                Client->SubmitOption(MoveScouts);
                State = SecondRound;
                if (!TestTrue(TEXT("The old R1 delivery cannot answer the R2 request"),
                    Attempts.IsEmpty() && PairRoundBoard(Client.Get(), Step, false))) { return false; }
                Earlier->Shutdown();
            }
            if (Step.Shape == EHold::ScoutAction && bViewerB)
            {
                // A directly opened B action has one remaining unit. Its receipt
                // cannot be used to infer a second choice, even after handback.
                if (!TestTrue(TEXT("Reopen the pending hold as its observer"), Client->BeginPlayerHandoff() &&
                    DisplayClearedForHandoff(State))) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("A cannot see a playable hold"), Access::Respond(Client.Get(), 200,
                    PairStatus(Control, Step, 153, false)) && Access::Respond(Client.Get(), 200,
                    PairRoundView(*this, Control, Step, 153, false)) && PairRoundBoard(Client.Get(), Step, false) &&
                    Client->BeginPlayerHandoff())) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("B retains the original one-unit inventory on handback"),
                    Access::Respond(Client.Get(), 200, Metadata) && Access::Respond(Client.Get(), 200, Good) &&
                    PairRoundBoard(Client.Get(), Step, true))) { return false; }
                Client->SubmitOption(HoldScouts);
                Wire::FCommandEnvelope Command;
                const auto Original = Access::PendingBody(Client.Get());
                if (!Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49)) { return false; }
                const auto& Next = PairStages[4];
                const auto Wrong = SetupReceipt(Control, Command.CommandId, false, 133, TEXT("player-b"), TEXT("player-b"),
                    HoldDecision(EHold::FirstUnit), Next.Request(true));
                if (!TestTrue(TEXT("Require A's reaction even without a preceding local selection"),
                    Access::Respond(Client.Get(), 200, Wrong) && State.bUnknown && State.bCanReconcile && NoActions(State)))
                { return false; }
                Client->ReconcileUnknown();
                if (!TestTrue(TEXT("The original hold reconciles only to A's reaction on B's turn"),
                    Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive) &&
                    Access::Respond(Client.Get(), 200, PairStatus(Control, Next, 133, true, Command.CommandId)) &&
                    Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, Next, 133, true)) &&
                    PairRoundBoard(Client.Get(), Next, true))) { return false; }
            }
            Client->Shutdown();
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedPairSecondMovement495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedPairSecondMovement495", CreationFlags)
bool FLiveCoreFixedPairSecondMovement495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    const auto Revision = [](int32 Index, bool bViewerB) { return bViewerB ? 61 + 4 * Index : 101 + 7 * Index; };
    for (bool bMoved : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        const auto Load = [&](int32 Index, bool bViewerB)
        {
            const auto& Step = SecondMovement[Index];
            const int32 Version = Revision(Index, bViewerB);
            return Access::Respond(Client.Get(), 200, PairStatus(Control, Step, Version, bViewerB)) &&
                Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, Step, Version, bViewerB, bMoved)) &&
                PairRoundBoard(Client.Get(), Step, bViewerB);
        };
        Client->OpenExistingSession(Endpoint, Control.Id);
        if (!TestTrue(TEXT("Open A's first R2 list with either R1 board"), Load(0, false))) { return false; }

        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(SecondMovement)); ++Index)
        {
            const auto& Step = SecondMovement[Index];
            const int32 Before = Revision(Index, false);
            const bool bStop = Step.Shape == EHold::VehicleAction;
            const int32 Count = !HoldAction(Step.Shape) ? 0 : bStop ? 1 : Step.Shape == EHold::DeepAction ? 2 : 3;
            if (!TestTrue(TEXT("Preserve the full issued inventory despite the single visible option"),
                PairRoundBoard(Client.Get(), Step, false) && Access::MovementCount(Client.Get()) == Count)) { return false; }
            // One route tests consecutive local receipts. The other hands
            // every decision to its observer and back before continuing.
            if (bMoved || bStop)
            {
                if (!TestTrue(TEXT("Hide A's board before handing off"), Client->BeginPlayerHandoff() &&
                    DisplayClearedForHandoff(State) && NoActions(State))) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("B has only the public board, with no inherited selection"),
                    Load(Index, true) && Access::MovementCount(Client.Get()) == 0 && NoActions(State))) { return false; }
                Attempts.Reset();
                Client->SubmitOption(Step.Option());
                Client->SubmitOption(TEXT("ingress"));
                if (!TestTrue(TEXT("B cannot submit for A"), Attempts.IsEmpty() && Client->BeginPlayerHandoff() &&
                    DisplayClearedForHandoff(State))) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("A recovers the same choice and selected inventory"),
                    Load(Index, false) && Access::MovementCount(Client.Get()) == Count)) { return false; }
            }
            Attempts.Reset();
            for (const auto* Id : {MoveScouts, MoveDeep, MoveVehicle, HoldScouts, TEXT("normal_move"),
                TEXT("advance"), TEXT("ingress"), EndShooting, TEXT("draw")})
            {
                if (FString(Id) != Step.Option()) { Client->SubmitOption(Id); }
            }
            if (!TestTrue(TEXT("No alternate Movement answer can dispatch"),
                Attempts.IsEmpty())) { return false; }
            if (bStop) { break; }

            const auto Verified = State;
            State.Options[0].Id = TEXT("other");
            Client->SubmitOption(Step.Option());
            State = Verified;
            State.BattleTurn.Reset();
            Client->SubmitOption(Step.Option());
            State = Verified;
            State.PublicPoints->CommandA = 1;
            Client->SubmitOption(Step.Option());
            State = Verified;
            State.Models[0].FacingDegrees += 1;
            Client->SubmitOption(Step.Option());
            State = Verified;
            if (!TestTrue(TEXT("Reject changed turn, CP, order or board"), Attempts.IsEmpty())) { return false; }

            Client->SubmitOption(Step.Option());
            Client->SubmitOption(Step.Option());
            Wire::FReadError Error;
            Wire::FCommandEnvelope Command;
            const auto Original = Access::PendingBody(Client.Get());
            if (!TestTrue(TEXT("Submit exactly one issued finite option as A"),
                Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                Access::UsesPlayerACredential(Client.Get()) && NoActions(State) &&
                Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
                Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId,
                    Before, Step.Request(false), Step.Option()), ESearchCase::CaseSensitive))) { return false; }
            const auto& Next = SecondMovement[Index + 1];
            const int32 After = Revision(Index + 1, false);
            const auto Receipt = PairStatus(Control, Next, After, false, Command.CommandId);
            if (bMoved)
            {
                for (const auto& Bad : {FString(), Receipt.Replace(Next.Request(false), Step.Request(false))})
                {
                    Attempts.Reset();
                    if (!TestTrue(TEXT("Lost or reused receipts keep all controls locked"),
                        Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown &&
                        State.bCanReconcile && NoActions(State) && !Client->CanRefresh() &&
                        !Client->CanBeginPlayerHandoff() && Attempts.IsEmpty())) { return false; }
                    Client->ReconcileUnknown();
                    if (!TestTrue(TEXT("Reconcile by replaying the identical command"),
                        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                        Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))) { return false; }
                }
            }
            if (!TestTrue(TEXT("Require the successor projection after each receipt"),
                Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && NoActions(State)))
            { return false; }
            if (bMoved)
            {
                // A different unit or a skipped/extra remaining unit can be a
                // valid R2 reopen while contradicting this particular receipt.
                const auto& Other = SecondMovement[Next.Shape == EHold::ScoutAction ? 3 : Next.Shape == EHold::Pair ? 4 :
                    Next.Shape == EHold::VehicleOnly ? 2 : 1];
                const auto Wrong = PairRoundView(*this, Control, Other, After, false, true)
                    .Replace(Other.Request(false), Next.Request(false));
                const auto Drift = PairRoundView(*this, Control, Next, After, false, false);
                for (const auto& Bad : {Wrong, Drift})
                {
                    if (!TestTrue(TEXT("Reject an unexpected successor or reset Scout poses even under the right alias"),
                        Access::Respond(Client.Get(), 200, Bad) && State.bLastCommandAccepted && !State.Error.IsEmpty() &&
                        NoActions(State) && !State.BattleTurn && !Client->CanBeginPlayerHandoff())) { return false; }
                    Client->Refresh();
                }
            }
            if (!TestTrue(TEXT("Restore only the issued successor on the unchanged board"),
                Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, Next, After, false, bMoved)) &&
                PairRoundBoard(Client.Get(), Next, false))) { return false; }
        }
        Client->Shutdown();
    }
    // An arrival can be compulsory. Check both viewers on direct open,
    // without an earlier selection or any assumption that a hold is offered.
    for (bool bViewerB : {false, true})
    {
        const auto& Step = SecondMovement[5];
        const int32 Version = Revision(5, bViewerB);
        TSharedPtr<FJsonObject> Root;
        Wire::FReadError Error;
        if (!Wire::ParseObject(PairRoundView(*this, Control, Step, Version, bViewerB), Root, Error)) { return false; }
        const auto Request = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        const auto Ingress = Request->GetArrayField(TEXT("options"))[0];
        Request->SetArrayField(TEXT("options"), {Ingress});
        Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"))->
            SetArrayField(TEXT("candidate_option_ids"), {MakeShared<FJsonValueString>(TEXT("ingress"))});
        const auto Data = Ingress->AsObject()->GetObjectField(TEXT("payload"));
        Data->SetStringField(TEXT("ingress_placement_kind"), TEXT("deep_strike"));
        const auto Unsupported = DrawJson(Root);
        Data->SetStringField(TEXT("ingress_placement_kind"), TEXT("strategic_reserves"));
        const auto Required = DrawJson(Root);
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, bViewerB ? TEXT("player-b") : TEXT("player-a"));
        if (!TestTrue(TEXT("Reject an unsupported vehicle method before offering Ingress"),
            Access::Respond(Client.Get(), 200, PairStatus(Control, Step, Version, bViewerB)) &&
            Access::Respond(Client.Get(), 200, Unsupported) && NoActions(State) && !State.Error.IsEmpty() &&
            !State.BattleTurn && !Client->CanBeginPlayerHandoff())) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("Only A can answer a compulsory Ingress"),
            Access::Respond(Client.Get(), 200, Required) && PairRoundBoard(Client.Get(), Step, bViewerB) &&
            Access::MovementCount(Client.Get()) == (bViewerB ? 0 : 1))) { return false; }
        Client->Shutdown();
    }
    return true;
}

namespace Profile495Tests
{
constexpr TCHAR ArrivalType[] = TEXT("submit_placement_proposal");
constexpr TCHAR ArrivalVehicleId[] = TEXT("army-alpha:strategic-reserve-unit:1");
constexpr FPairStage VehicleReaction{EHold::Overwatch, false, BattleRequest, ActionRequest, 3};

static FString ArrivalStatus(const FControl& Control, int32 Revision, bool bViewerB, const FString& Command = {})
{
    const auto Receipt = SetupReceipt(Control, Command.IsEmpty() ? FString(TEXT("synthetic-arrival")) : Command,
        false, Revision, bViewerB ? TEXT("player-b") : TEXT("player-a"), TEXT("player-a"), ArrivalType,
        bViewerB ? PrebattleRequest : RedeployBRequest);
    if (!Command.IsEmpty()) { return Receipt; }
    TSharedPtr<FJsonObject> Root;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Receipt, Root, Error)) { return {}; }
    return DrawJson(Root->GetObjectField(TEXT("session")));
}

static FString ArrivalView(FAutomationTestBase& Test, const FControl& Control, int32 Revision, bool bViewerB, bool bMoved)
{
    TSharedPtr<FJsonObject> Root, Source;
    Wire::FReadError Error;
    const auto& Selected = SecondMovement[5];
    const auto* Id = bViewerB ? PrebattleRequest : RedeployBRequest;
    const auto Shape = LiveCoreDeploymentTest::ReserveProjection(1, TEXT("strategic_reserves"))
        .Replace(TEXT("arrival-1"), Id).Replace(TEXT("unit-1"), MoveVehicle).Replace(TEXT("game-1"), *Control.Game)
        .Replace(TEXT("model-1"), ArrivalVehicleId).Replace(TEXT("source-1"), Selected.Request(bViewerB))
        .Replace(TEXT("result-1"), bViewerB ?
            TEXT("view-result-dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd") : ActionResult);
    if (!Wire::ParseObject(PairRoundView(Test, Control, Selected, Revision, bViewerB, bMoved), Root, Error) ||
        !Wire::ParseObject(Shape, Source, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Template = Source->GetObjectField(TEXT("projection"));
    const auto Request = Template->GetObjectField(TEXT("pending_decision"));
    const auto Proposal = Template->GetObjectField(TEXT("pending_proposal"));
    Proposal->GetObjectField(TEXT("context"))->GetObjectField(TEXT("reserve_state"))->
        SetNumberField(TEXT("points_contribution"), 300);
    Request->GetObjectField(TEXT("payload"))->SetObjectField(TEXT("proposal_request"), Proposal);
    View->SetObjectField(TEXT("pending_decision"), Request);
    View->SetObjectField(TEXT("pending_proposal"), Proposal);
    View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->SetStringField(TEXT("request_id"), Id);
    return DrawJson(Root);
}

static void PlacedGrants(const TSharedPtr<FJsonObject>& View, int32 Count)
{
    for (const auto& Item : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        const auto Ledger = Item->AsObject();
        const auto Player = Ledger->GetStringField(TEXT("player_id"));
        TArray<TSharedPtr<FJsonValue>> Grants;
        for (int32 I = 0; I < Count; ++I)
        {
            const auto Grant = MakeShared<FJsonObject>();
            Grant->SetStringField(TEXT("transaction_id"), FString::Printf(TEXT("grant-%s-%d"), *Player, I));
            Grant->SetStringField(TEXT("player_id"), Player);
            Grant->SetStringField(TEXT("source_kind"), TEXT("command_phase_start"));
            Grant->SetStringField(TEXT("source_id"), FString::Printf(
                TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-%02d:active-player-%s"), 1 + I / 2,
                I % 2 ? TEXT("b") : TEXT("a")));
            Grant->SetBoolField(TEXT("cap_exempt"), true);
            Grant->SetNumberField(TEXT("battle_round"), 1 + I / 2);
            Grant->SetNumberField(TEXT("amount"), 1);
            Grants.Add(MakeShared<FJsonValueObject>(Grant));
        }
        Ledger->SetNumberField(TEXT("command_points"), Count);
        Ledger->SetArrayField(TEXT("transactions"), Grants);
    }
}

static FString PlacedView(FAutomationTestBase& Test, const FControl& Control, const FPairStage& Step,
    int32 Revision, bool bViewerB, bool bMoved, double Facing = 0, const TCHAR* Held = nullptr)
{
    TSharedPtr<FJsonObject> Root, Pose;
    Wire::FReadError Error;
    if (!Wire::ParseObject(PairRoundView(Test, Control, Step, Revision, bViewerB, bMoved), Root, Error) ||
        !Wire::ParseObject(TEXT(R"({"position":{"x_inches":7,"y_inches":57,"z_inches":0}})"), Pose, Error)) { return {}; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Request->GetObjectField(TEXT("payload"));
    const int32 Round = (Step.CP + 1) / 2;
    View->SetNumberField(TEXT("battle_round"), Round);
    PlacedGrants(View, Step.CP);
    if (Step.IsReaction())
    {
        Payload->RemoveField(TEXT("battle_round"));
        Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"))->
            SetNumberField(TEXT("battle_round"), Round);
        for (const auto& Proposal : {View->GetObjectField(TEXT("pending_proposal")),
            Payload->GetObjectField(TEXT("proposal_request")),
            Payload->GetObjectField(TEXT("handler_payload"))->GetObjectField(TEXT("proposal_request"))})
        { Proposal->GetObjectField(TEXT("context"))->SetNumberField(TEXT("battle_round"), Round); }
    }
    else
    {
        Payload->SetNumberField(TEXT("battle_round"), Round);
        const auto Field = View->GetObjectField(TEXT("battlefield_view"));
        const auto Board = Field->GetObjectField(TEXT("interaction"));
        const auto Limits = Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
        auto Options = Request->GetArrayField(TEXT("options"));
        auto Refs = Board->GetArrayField(TEXT("legal_candidate_refs"));
        auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
        if (Step.Shape == EHold::Shooting)
        {
            const auto End = Options.Last()->AsObject()->GetObjectField(TEXT("payload"));
            End->SetNumberField(TEXT("battle_round"), Round);
            if (!Step.bTurnB)
            {
                TSharedPtr<FJsonObject> Unit, Ref;
                if (!Wire::ParseObject(DrawJson(Options[0]->AsObject()).Replace(MoveDeep, MoveVehicle), Unit, Error) ||
                    !Wire::ParseObject(DrawJson(Refs[0]->AsObject()).Replace(MoveDeep, MoveVehicle), Ref, Error)) { return {}; }
                Unit->SetStringField(TEXT("label"), TEXT("CORE Vehicle Monster"));
                Options.Insert(MakeShared<FJsonValueObject>(Unit), 2);
                Refs.Insert(MakeShared<FJsonValueObject>(Ref), 2);
                Ids.Insert(MakeShared<FJsonValueString>(MoveVehicle), 2);
                End->SetArrayField(TEXT("skipped_unit_ids"), {Ids[0], Ids[1], Ids[2]});
            }
        }
        else if (!Step.bTurnB && Step.Shape == EHold::FirstUnit)
        {
            Options[2]->AsObject()->GetObjectField(TEXT("payload"))->SetStringField(TEXT("unit_location"), TEXT("battlefield"));
            if (Held)
            {
                const int32 Index = Ids.IndexOfByPredicate([&](const auto& Id) { return Id->AsString() == Held; });
                if (Index == INDEX_NONE) { return {}; }
                Options.RemoveAt(Index);
                Refs.RemoveAt(Index);
                Ids.RemoveAt(Index);
            }
        }
        Request->SetArrayField(TEXT("options"), Options);
        Board->SetArrayField(TEXT("legal_candidate_refs"), Refs);
        Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
        if (Step.Shape == EHold::ScoutAction && Held)
        {
            TSharedPtr<FJsonObject> Action, Interaction;
            if (!Wire::ParseObject(DrawJson(Request).Replace(MoveScouts, Held), Action, Error) ||
                !Wire::ParseObject(DrawJson(Board).Replace(MoveScouts, Held), Interaction, Error)) { return {}; }
            View->SetObjectField(TEXT("pending_decision"), Action);
            Field->SetObjectField(TEXT("interaction"), Interaction);
        }
    }
    const auto Model = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->
        GetObjectField(TEXT("models_by_id"))->GetObjectField(ArrivalVehicleId);
    Pose->SetNumberField(TEXT("facing_degrees"), Facing);
    Model->SetStringField(TEXT("state"), TEXT("placed"));
    Model->SetObjectField(TEXT("pose"), Pose);
    return DrawJson(Root);
}

static FString ArrivedView(FAutomationTestBase& Test, const FControl& Control, int32 Revision, bool bViewerB,
    bool bMoved, double Facing = 0)
{
    return PlacedView(Test, Control, VehicleReaction, Revision, bViewerB, bMoved, Facing);
}

// A failed reinforcement consumes the move and clears the selection.
// The invalid lifecycle describes only the old request in this viewer's scope.
static FString RejectedArrival(const FControl& Control, int32 Revision, bool bViewerB, const FString& Command = {})
{
    const auto Receipt = SetupReceipt(Control, Command.IsEmpty() ? FString(TEXT("synthetic-rejection")) : Command,
        true, Revision, bViewerB ? TEXT("player-b") : TEXT("player-a"), TEXT("player-a"),
        HoldDecision(EHold::VehicleOnly), SecondMovement[4].Request(bViewerB));
    TSharedPtr<FJsonObject> Root, Status;
    Wire::FReadError Error;
    const auto Body = FString::Printf(TEXT(R"({
        "status_kind":"invalid","stage":"battle","actor_id":null,"decision_type":null,"pending_request_id":null,
        "message":"Reinforcement placement is invalid.","payload":{
            "game_id":"%s","battle_round":2,"phase":"movement","step":"move_units","active_player_id":"player-a",
            "unit_instance_id":"%s","placement_kind":"strategic_reserves","request_id":"%s",
            "result_id":"view-result-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
            "phase_body_status":"reinforcement_placement_invalid","violations":[{
                "violation_code":"strategic_reserves_edge_distance","model_instance_id":"%s",
                "blocker_id":null,"battlefield_edge":null,
                "message":"Strategic Reserves model is not wholly within 6 inches of an edge."}],
            "coherency_result":{"status":"coherent","unit_instance_id":"%s","ruleset_descriptor_hash":"%s",
                "coherency_policy":{},"model_instance_ids":["%s"],"offending_model_instance_ids":[],"violations":[]}}})"),
        *Control.Game, MoveVehicle, bViewerB ? PrebattleRequest : RedeployBRequest, ArrivalVehicleId, MoveVehicle, Rules, ArrivalVehicleId);
    if (!Wire::ParseObject(Receipt, Root, Error) || !Wire::ParseObject(Body, Status, Error)) { return {}; }
    Root->SetBoolField(TEXT("accepted"), false);
    Root->SetStringField(TEXT("outcome_code"), TEXT("proposal_invalid"));
    const auto Session = Root->GetObjectField(TEXT("session"));
    Session->SetObjectField(TEXT("lifecycle_status"), Status);
    return Command.IsEmpty() ? DrawJson(Session) : DrawJson(Root);
}

static bool Arrived(const FLiveCoreState& State, bool bViewerB)
{
    const auto Prompt = State.SetupPrompt(true, false);
    const auto* Model = State.Models.FindByPredicate([](const auto& Row) { return Row.Id == ArrivalVehicleId; });
    return State.Error.IsEmpty() && State.bOpeningDeployment && State.OpeningChoices && State.BattleTurn &&
        State.PlayerHeader() == FString::Printf(TEXT("PLAYER %s   /   R2   /   TURN A   /   ACT B"), bViewerB ? TEXT("B") : TEXT("A")) &&
        State.MissionSummary == TEXT("fixed: assassination, bring_it_down") && State.TacticalCards.IsEmpty() &&
        State.Models.Num() == 14 && State.UnplacedModelCount == 0 && Model && Model->PositionInches == FVector(7, 57, 0) &&
        Model->FacingDegrees == 0 && State.PublicPoints && State.PublicPoints->CommandA == 3 && State.PublicPoints->CommandB == 3 &&
        State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0 && !State.RapidIngress &&
        !State.MovementOrder && !State.FixedMovementOffer && !State.FixedShootingOffer && State.Options.IsEmpty() &&
        (bViewerB ? !Prompt && State.Overwatch && State.CurrentDecline() == State.Overwatch &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Overwatch :
            NoActions(State) && !State.CurrentDecline() && !State.Overwatch &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FixedMovementComplete &&
            Prompt && FString(Prompt->Title) == TEXT("Fire Overwatch") &&
            FString(Prompt->Detail) == TEXT("Hand off to Player B for Fire Overwatch."));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedPairContinuation495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedPairContinuation495", CreationFlags)
bool FLiveCoreFixedPairContinuation495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    constexpr FPairStage Steps[] = {
        VehicleReaction,
        {EHold::Shooting, false, ARequest, BRequest, 3},
        {EHold::FirstUnit, true, NextRequest, DeployRequest, 4},
        {EHold::ScoutAction, true, PlaceRequest, NextUnit, 4},
        {EHold::Overwatch, true, APlace, LastUnit, 4},
        {EHold::Shooting, true, LastPlace, RedeployRequest, 4},
        {EHold::FirstUnit, false, RedeployBRequest, PrebattleRequest, 5},
        {EHold::ScoutAction, false, PrebattleBRequest, SecondRequest, 5},
        {EHold::FirstUnit, false, NextUnit, APlace, 5}
    };
    for (const bool bMoved : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        const auto Revision = [](int32 I, bool bB) { return (bB ? 51 : 97) + 3 * I; };
        const auto* Pick = bMoved ? MoveDeep : MoveVehicle;
        const auto View = [&](int32 I, bool bB, double Facing = 0)
        {
            return PlacedView(*this, Control, Steps[I], Revision(I, bB), bB, bMoved, Facing, I >= 7 ? Pick : nullptr);
        };
        Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
        if (!TestTrue(TEXT("Reopen directly at B's free decline with no placement history"),
            Access::Respond(Client.Get(), 200, PairStatus(Control, Steps[0], Revision(0, true), true)) &&
            Access::Respond(Client.Get(), 200, View(0, true)) && Arrived(State, true))) { return false; }
        for (int32 I = 0; I + 1 < static_cast<int32>(UE_ARRAY_COUNT(Steps)); ++I)
        {
            const auto& Step = Steps[I];
            const auto& Next = Steps[I + 1];
            const bool bB = Step.ActorB();
            const int32 Before = Revision(I, bB);
            const int32 After = Revision(I + 1, bB);
            const auto* Choice = Step.Shape == EHold::Shooting ? EndShooting :
                Step.Shape == EHold::FirstUnit ? (bB ? BetaScouts : Pick) : HoldScouts;
            if (!TestTrue(TEXT("Only the current actor can answer the verified turn"),
                State.Error.IsEmpty() && State.ViewerPlayerId == Step.Actor() && State.RequestId == Step.Request(bB) &&
                State.ProjectionRevision == Before && State.BattleTurn && State.Models.Num() == 14 && !State.UnplacedModelCount &&
                State.PublicPoints && State.PublicPoints->CommandA == Step.CP && State.PublicPoints->CommandB == Step.CP &&
                (Step.IsReaction() ? State.Overwatch && State.CurrentDecline() == State.Overwatch :
                    State.HasAvailableOption(Choice) && State.Options.Num() == (I == 6 ? 3 : 1)))) { return false; }
            const auto Prior = State;
            Client->Refresh();
            if (!TestTrue(TEXT("A refresh invalidates every earlier offer"),
                NoActions(State) && Access::Respond(Client.Get(), 200, View(I, bB)) && State.Error.IsEmpty())) { return false; }
            Attempts.Reset();
            const auto Valid = State;
            const auto Send = [&]()
            {
                if (Step.IsReaction()) { Client->DeclineStratagem(*Valid.Overwatch); }
                else { Client->SubmitOption(Choice); }
            };
            State.BattleTurn = Prior.BattleTurn;
            Send();
            State = Valid;
            State.Models.Last().FacingDegrees++;
            Send();
            State = Valid;
            if (Step.Shape == EHold::Shooting)
            {
                if (!TestEqual(TEXT("All of this player's shooters are named"), State.Options[0].SkippedShootingUnitIds.Num(),
                    bB ? 1 : 3)) { return false; }
                State.Options[0].SkippedShootingUnitIds.Pop();
                Send();
                State = Valid;
            }
            else if (I == 6)
            {
                State.Options.Swap(0, 2);
                Send();
                State = Valid;
            }
            Client->SubmitOption(TEXT("ingress"));
            Client->SubmitOption(TEXT("normal_move"));
            if (!TestTrue(TEXT("No substituted inventory, stale turn, moved pose, second arrival or Normal Move"),
                Attempts.IsEmpty())) { return false; }
            Send();
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            const auto Body = Access::PendingBody(Client.Get());
            if (!TestTrue(TEXT("Submit once in the issuing player's scope"),
                Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                Wire::ReadCommandEnvelope(Body, Command, Error, Wire::EWireProfile::Contract49) &&
                Command.ExpectedSessionRevision == Before && Command.RequestId && *Command.RequestId == Step.Request(bB) &&
                (Step.IsReaction() ? Body.Contains(TEXT("decline_stratagem_window")) :
                    Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, Before, Step.Request(bB), Choice),
                        ESearchCase::CaseSensitive)) && NoActions(State) &&
                Access::Respond(Client.Get(), 200, PairStatus(Control, Next, After, bB, Command.CommandId)) &&
                State.bLastCommandAccepted && NoActions(State))) { return false; }
            const auto Following = View(I + 1, bB);
            const auto Bad = I == 0 ? Following.Replace(TEXT("skipped_unit_ids"), TEXT("missing")) :
                I == 1 ? Following.Replace(TEXT("grant-player-b-3"), TEXT("grant-player-b-2")) :
                I == 7 ? PlacedView(*this, Control, Next, After, bB, bMoved, 0, MoveScouts) : View(I + 1, bB, 9);
            if (!TestTrue(TEXT("Require all shooters, unique grants, unchanged board and exactly the unheld inventory"),
                Bad != Following && Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
                !Client->CanBeginPlayerHandoff())) { return false; }
            Client->Refresh();
            if (!TestTrue(TEXT("Restore only the verified next request"),
                Access::Respond(Client.Get(), 200, Following) && State.Error.IsEmpty())) { return false; }
            if (Next.ActorB() == bB) { continue; }
            if (!TestTrue(TEXT("Clear both the receipt and controls at handoff"),
                NoActions(State) && Client->BeginPlayerHandoff() && DisplayClearedForHandoff(State))) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("Bind the next player independently"),
                Access::Respond(Client.Get(), 200, PairStatus(Control, Next, Revision(I + 1, !bB), !bB)) &&
                Access::Respond(Client.Get(), 200, View(I + 1, !bB)))) { return false; }
        }
        if (!TestTrue(TEXT("A can choose either remaining unit, never the held unit"),
            State.Options.Num() == 2 && State.HasAvailableOption(MoveScouts) && !State.HasAvailableOption(Pick) &&
            State.HasAvailableOption(bMoved ? MoveVehicle : MoveDeep))) { return false; }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedPairFinish495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedPairFinish495", CreationFlags)
bool FLiveCoreFixedPairFinish495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    constexpr FPairStage Last{EHold::Shooting, true, ARequest, BRequest, 10};
    const auto FinalStatus = [&](bool bB, const FString& Command = {}) -> FString
    {
        const auto Receipt = SetupReceipt(Control, Command.IsEmpty() ? FString(TEXT("synthetic-finish")) : Command, false,
            bB ? 125 : 171, bB ? TEXT("player-b") : TEXT("player-a"), Last.Actor(), HoldDecision(Last.Shape), Last.Request(bB));
        TSharedPtr<FJsonObject> Root, Status, Reason;
        Wire::FReadError Error;
        const auto Body = FString::Printf(TEXT(R"({
            "status_kind":"terminal","stage":"complete","actor_id":null,"decision_type":null,
            "pending_request_id":null,"message":"Game complete.","payload":{
                "game_id":"%s","battle_round":5,"game_length_battle_rounds":5,
                "result_id":"synthetic-game-result","winner_player_ids":["player-a","player-b"],"is_draw":true,
                "final_scores":[{"player_id":"player-a","victory_points":0},{"player_id":"player-b","victory_points":0}],
                "scoring_audit":{"player_scores":[
                    {"player_id":"player-a","raw_victory_points":0,"victory_points":0},
                    {"player_id":"player-b","raw_victory_points":0,"victory_points":0}]}}})"), *Control.Game);
        if (!Wire::ParseObject(Receipt, Root, Error) || !Wire::ParseObject(Body, Status, Error) ||
            !Wire::ParseObject(TEXT(R"({"code":"game_complete","message":"Game complete."})"), Reason, Error)) { return {}; }
        const auto Meta = Root->GetObjectField(TEXT("session"));
        Meta->SetStringField(TEXT("session_state"), TEXT("terminal"));
        Meta->SetObjectField(TEXT("terminal_reason"), Reason);
        Meta->SetObjectField(TEXT("lifecycle_status"), Status);
        return Command.IsEmpty() ? DrawJson(Meta) : DrawJson(Root);
    };
    const auto Board = [&](bool bB, double Facing = 0) -> FString
    {
        TSharedPtr<FJsonObject> Root;
        Wire::FReadError Error;
        if (!Wire::ParseObject(PlacedView(*this, Control, Last, bB ? 125 : 171, bB, true, Facing), Root, Error)) { return {}; }
        const auto View = Root->GetObjectField(TEXT("projection"));
        View->SetStringField(TEXT("stage"), TEXT("complete"));
        for (const auto* Field : {TEXT("active_player_id"), TEXT("current_battle_phase"), TEXT("pending_decision")})
        { View->SetField(Field, MakeShared<FJsonValueNull>()); }
        const auto UI = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
        UI->SetField(TEXT("request_id"), MakeShared<FJsonValueNull>());
        UI->SetArrayField(TEXT("legal_candidate_refs"), {});
        return DrawJson(Root);
    };
    const auto Complete = [](const FLiveCoreState& State, bool bB)
    {
        return State.Error.IsEmpty() && NoActions(State) && State.Phase == TEXT("complete") && !State.BattleTurn &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::GameComplete &&
            State.FinalResult && State.FinalResult->bDraw && State.FinalResult->BattleRound == 5 &&
            State.FinalResult->ViewerPlayerId == (bB ? TEXT("player-b") : TEXT("player-a")) &&
            State.FinalResult->ProjectionVersion == State.ProjectionVersion && State.OpeningChoices &&
            State.Models.Num() == 14 && State.PublicPoints && State.PublicPoints->CommandA == 10 &&
            State.PublicPoints->CommandB == 10 && State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0;
    };
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Client.Get(), Attempts);
    auto& State = Access::MutableState(Client.Get());
    Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b"));
    if (!TestTrue(TEXT("Reopen directly on the last Shooting decision"),
        Access::Respond(Client.Get(), 200, PairStatus(Control, Last, 121, true)) &&
        Access::Respond(Client.Get(), 200, PlacedView(*this, Control, Last, 121, true, true)) &&
        State.FixedShootingOffer && State.HasAvailableOption(EndShooting) && !State.FinalResult)) { return false; }
    Client->SubmitOption(EndShooting);
    Wire::FReadError Error;
    Wire::FCommandEnvelope Command;
    const auto Original = Access::PendingBody(Client.Get());
    if (!TestTrue(TEXT("Only an explicit final submission may finish this turn"),
        Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
        Original.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Command.CommandId, 121, BRequest, EndShooting),
            ESearchCase::CaseSensitive))) { return false; }
    const auto Receipt = FinalStatus(true, Command.CommandId);
    for (const auto& Bad : {FString(), PairStatus(Control, PairStages[6], 125, true, Command.CommandId),
        Receipt.Replace(TEXT("scoring_audit"), TEXT("missing"))})
    {
        Attempts.Reset();
        if (!TestTrue(TEXT("A lost response, unexpected next turn or missing audit cannot finish or unlock play"),
            Bad != Receipt && Access::Respond(Client.Get(), Bad.IsEmpty() ? 0 : 200, Bad) && State.bUnknown &&
            State.bCanReconcile && NoActions(State) && !State.FinalResult && !Client->CanRefresh() &&
            !Client->CanBeginPlayerHandoff() && Attempts.IsEmpty())) { return false; }
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("Only the identical final command can be reconciled"),
            Attempts.Num() == 1 && Attempts[0].bMutation && Access::PendingBody(Client.Get()).Equals(Original,
                ESearchCase::CaseSensitive))) { return false; }
    }
    if (!TestTrue(TEXT("A terminal receipt still requires the unchanged board"),
        Access::Respond(Client.Get(), 200, Receipt) && State.bLastCommandAccepted && !State.FinalResult &&
        Access::Respond(Client.Get(), 200, Board(true, 17)) && !State.Error.IsEmpty() && NoActions(State) &&
        !State.FinalResult && !Client->CanBeginPlayerHandoff())) { return false; }
    const auto Wider = WiderBoard495(Board(true));
    Client->Refresh();
    if (!TestTrue(TEXT("The closing command also binds the battlefield dimensions"),
        !Wider.IsEmpty() && Access::Respond(Client.Get(), 200, FinalStatus(true)) &&
        Access::Respond(Client.Get(), 200, Wider) && !State.Error.IsEmpty() && NoActions(State) &&
        !State.FinalResult && !Client->CanBeginPlayerHandoff())) { return false; }
    Client->Refresh();
    if (!TestTrue(TEXT("Require matching final metadata, board and audit for B"),
        Access::Respond(Client.Get(), 200, FinalStatus(true)) && Access::Respond(Client.Get(), 200, Board(true)) &&
        Complete(State, true) && Client->BeginPlayerHandoff() && !State.FinalResult && NoActions(State))) { return false; }
    Client->ContinuePlayerHandoff();
    const auto Resized = WiderBoard495(Board(false));
    if (!TestTrue(TEXT("Reject a different battlefield size on the first completed handoff"),
        !Resized.IsEmpty() && Access::Respond(Client.Get(), 200, FinalStatus(false)) &&
        Access::Respond(Client.Get(), 200, Resized) && !State.Error.IsEmpty() &&
        !State.FinalResult && DisplayClearedForHandoff(State))) { return false; }
    Client->ContinuePlayerHandoff();
    if (!TestTrue(TEXT("A receives only A's independently verified result"),
        Access::Respond(Client.Get(), 200, FinalStatus(false)) && Access::Respond(Client.Get(), 200, Board(false)) &&
        Complete(State, false))) { return false; }
    Attempts.Reset();
    Client->SubmitOption(EndShooting);
    if (!TestTrue(TEXT("Completed boards are read-only"), Attempts.IsEmpty())) { return false; }
    Client->Shutdown();
    auto Reopened = MakeShared<FLiveCoreSession>(Selection);
    Access::HoldRequests(Reopened.Get(), Attempts);
    Reopened->OpenExistingSession(Endpoint, Control.Id, TEXT("player-a"));
    if (!TestTrue(TEXT("A completed game can be opened without the previous client's receipt"),
        Access::Respond(Reopened.Get(), 200, FinalStatus(false)) && Access::Respond(Reopened.Get(), 200, Board(false)) &&
        Complete(Reopened->GetState(), false))) { return false; }
    Reopened->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedPairArrival495Test,
    "Warhammer.LiveCore.Unit.Profile.FixedPairArrival495", CreationFlags)
bool FLiveCoreFixedPairArrival495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    const auto& Selected = SecondMovement[5];
    const TArray<FLiveCoreDeploymentPose> Poses = {{ArrivalVehicleId, FVector2D(7, 57), 0}};
    for (bool bMoved : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        Client->OpenExistingSession(Endpoint, Control.Id);
        if (!TestTrue(TEXT("Opening at A's vehicle action offers only the issued Ingress"),
            Access::Respond(Client.Get(), 200, PairStatus(Control, Selected, 137, false)) &&
            Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, Selected, 137, false, bMoved)) &&
            PairRoundBoard(Client.Get(), Selected, false) && State.FiniteOptionLabel(0) == TEXT("Ingress")))
        { return false; }
        Attempts.Reset();
        Client->SubmitOption(HoldScouts);
        Client->SubmitOption(Selected.Option());
        Client->SubmitOption(Selected.Option());
        Wire::FReadError Error;
        Wire::FCommandEnvelope Action, Placed;
        const auto Command = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("Only one finite request uses A's exact action ID"),
            Attempts.Num() == 1 && Attempts[0].bMutation && Access::UsesPlayerACredential(Client.Get()) &&
            Wire::ReadCommandEnvelope(Command, Action, Error, Wire::EWireProfile::Contract49) &&
            Command.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Action.CommandId, 137, LastPlace, TEXT("ingress")),
                ESearchCase::CaseSensitive) &&
            Access::Respond(Client.Get(), 200, ArrivalStatus(Control, 142, false, Action.CommandId)) &&
            State.bLastCommandAccepted && NoActions(State))) { return false; }
        const auto Issued = ArrivalView(*this, Control, 142, false, bMoved);
        for (const auto& Bad : {Issued.Replace(LastPlace, APlace), Issued.Replace(ActionResult, LastPlace),
            Issued.Replace(TEXT("strategic_reserves_placement"), TEXT("deep_strike_placement")),
            Issued.Replace(TEXT("Submit Placement"), TEXT("Submit Paths")),
            Issued.Replace(ArrivalVehicleId, TEXT("new-vehicle")), ArrivalView(*this, Control, 142, false, !bMoved)})
        {
            if (!TestTrue(TEXT("Source, reserve method, inventory and board must survive Ingress"),
                Bad != Issued && Access::Respond(Client.Get(), 200, Bad) && NoActions(State) && !State.Error.IsEmpty() &&
                !Client->CanBeginPlayerHandoff())) { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("Only A receives the one-model placement on the original board"),
            Access::Respond(Client.Get(), 200, Issued) && State.Error.IsEmpty() && State.Deployment &&
            State.Deployment->IsStrategicReserves() && State.Deployment->Members.Num() == 1 &&
            State.Deployment->Members[0].ModelId == ArrivalVehicleId && State.RequestId == RedeployBRequest &&
            State.Models.Num() == 13 && State.UnplacedModelCount == 1 && State.AcceptedActionCount == 1))
        { return false; }
        const auto Old = State.Deployment.GetValue();
        Client->Refresh();
        if (!TestTrue(TEXT("Even a valid alternate result is not a same-revision refresh"),
            Access::Respond(Client.Get(), 200, Issued.Replace(ActionResult,
                TEXT("view-result-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"))) &&
            NoActions(State) && !State.Error.IsEmpty())) { return false; }
        Client->Refresh();
        if (!Access::Respond(Client.Get(), 200, Issued) || !State.Deployment) { return false; }
        if (bMoved)
        {
            if (!Client->BeginPlayerHandoff() || !DisplayClearedForHandoff(State)) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("B waits with a separate projection and cannot submit A's draft"),
                Access::Respond(Client.Get(), 200, ArrivalStatus(Control, 91, true)) &&
                Access::Respond(Client.Get(), 200, ArrivalView(*this, Control, 91, true, true)) &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && NoActions(State) &&
                !Client->SubmitDeployment(Old, Poses) && Client->BeginPlayerHandoff())) { return false; }
            Client->ContinuePlayerHandoff();
            if (!TestTrue(TEXT("A can return to the same placement"),
                Access::Respond(Client.Get(), 200, ArrivalStatus(Control, 142, false)) &&
                Access::Respond(Client.Get(), 200, Issued) && State.Deployment)) { return false; }
        }
        Attempts.Reset();
        const auto Current = State.Deployment.GetValue();
        if (!TestTrue(TEXT("Only the exact refreshed offer can be submitted once"),
            !Client->SubmitDeployment(Old, Poses) && Client->SubmitDeployment(Current, Poses) &&
            !Client->SubmitDeployment(Current, Poses) && Attempts.Num() == 1 && Attempts[0].bMutation &&
            Access::UsesPlayerACredential(Client.Get()) && NoActions(State))) { return false; }
        const auto Body = Access::PendingBody(Client.Get());
        if (!Wire::ReadCommandEnvelope(Body, Placed, Error, Wire::EWireProfile::Contract49) ||
            !Body.Equals(LiveCoreProtocol::MakeDeploymentCommand(Current, Placed.CommandId, Poses), ESearchCase::CaseSensitive))
        { return false; }
        const auto Done = SetupReceipt(Control, Placed.CommandId, true, 151, TEXT("player-a"), TEXT("player-b"),
            HoldDecision(EHold::Overwatch), VehicleReaction.RequestA);
        for (const auto& Wrong : {FString(), Done.Replace(VehicleReaction.RequestA, RedeployBRequest)})
        {
            Attempts.Reset();
            if (!TestTrue(TEXT("Missing or reused placement receipt cannot reopen an editor"),
                Access::Respond(Client.Get(), Wrong.IsEmpty() ? 0 : 200, Wrong) && State.bUnknown && State.bCanReconcile &&
                NoActions(State) && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff())) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Replay requires the original command and poses"),
                Attempts.Num() == 1 && Attempts[0].bMutation && Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
        }
        if (!Access::Respond(Client.Get(), 200, Done) || !NoActions(State)) { return false; }
        const auto ArrivedA = ArrivedView(*this, Control, 151, false, bMoved);
        for (const auto& Bad : {ArrivedView(*this, Control, 151, false, bMoved, 90),
            ArrivedView(*this, Control, 151, false, !bMoved),
            ArrivedA.Replace(TEXT("core:fire-overwatch"), TEXT("core:rapid-ingress")),
            ArrivedA.Replace(TEXT("strategic_reserves"), TEXT("deep_strike"))})
        {
            if (!TestTrue(TEXT("Verify the submitted pose, previous board and exact reaction before publishing"),
                Bad != ArrivedA && Access::Respond(Client.Get(), 200, Bad) && NoActions(State) && !State.Error.IsEmpty()))
            { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("Arrival ends at B's unanswered public reaction"),
            Access::Respond(Client.Get(), 200, ArrivedA) && Arrived(State, false) && Client->BeginPlayerHandoff()))
        { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("B can decline Fire Overwatch for free after inspecting the arrival"),
            Access::Respond(Client.Get(), 200, PairStatus(Control, VehicleReaction, 109, true)) &&
            Access::Respond(Client.Get(), 200, ArrivedView(*this, Control, 109, true, bMoved)) && Arrived(State, true)))
        { return false; }
        Client->Shutdown();
    }
    const TArray<FLiveCoreDeploymentPose> OffEdge = {{ArrivalVehicleId, FVector2D(7, 55), 0}};
    for (const bool bHandoff : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        auto& State = Access::MutableState(Client.Get());
        Client->OpenExistingSession(Endpoint, Control.Id);
        if (!TestTrue(TEXT("A can open directly at the one-vehicle placement"),
            Access::Respond(Client.Get(), 200, ArrivalStatus(Control, 142, false)) &&
            Access::Respond(Client.Get(), 200, ArrivalView(*this, Control, 142, false, bHandoff)) && State.Deployment))
        { return false; }
        const auto Old = State.Deployment.GetValue();
        if (!Client->SubmitDeployment(Old, OffEdge)) { return false; }
        const auto Body = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Failed, SelectionCommand, IngressCommand;
        Wire::FReadError Error;
        if (!Wire::ReadCommandEnvelope(Body, Failed, Error, Wire::EWireProfile::Contract49)) { return false; }
        const auto Rejected = RejectedArrival(Control, 151, false, Failed.CommandId);
        const FString Bare = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
            "error":{"code":"proposal_invalid","message":"Submitted proposal was invalid."}})");
        for (const auto& Bad : {Bare, Bare, Rejected.Replace(RedeployBRequest, LastPlace), Rejected.Replace(ArrivalVehicleId, TEXT("other")),
            Rejected.Replace(TEXT("strategic_reserves"), TEXT("deep_strike")),
            Rejected.Replace(TEXT("reinforcement_placement_invalid"), TEXT("movement_proposal_invalid"))})
        {
            Attempts.Reset();
            if (!TestTrue(TEXT("A mismatched failure never restores the proposal or infers a new selection"),
                Access::Respond(Client.Get(), 422, Bad) && State.bUnknown && State.bCanReconcile &&
                NoActions(State) && Attempts.IsEmpty() && !Client->CanBeginPlayerHandoff() && !Client->CanRefresh()))
            { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Reconciliation uses exactly the reviewed command"),
                Attempts.Num() == 1 && Attempts[0].bMutation && Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
        }
        Attempts.Reset();
        if (!TestTrue(TEXT("Core recorded the failure. Read the projection exactly once."),
            Access::Respond(Client.Get(), 422, Rejected) && !State.bUnknown && !State.bCanReconcile &&
            State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.RecordedCommandError.Contains(TEXT("422")) &&
            State.RecordedCommandError.Contains(TEXT("strategic_reserves_edge_distance")) &&
            Attempts.Num() == 1 && !Attempts[0].bMutation && NoActions(State))) { return false; }
        const auto& VehicleOnly = SecondMovement[4];
        const auto List = PairRoundView(*this, Control, VehicleOnly, 151, false, bHandoff);
        for (const auto& Bad : {List.Replace(APlace, RedeployBRequest), List.Replace(APlace, LastPlace),
            ArrivalView(*this, Control, 151, false, bHandoff), PairRoundView(*this, Control, VehicleOnly, 151, false, !bHandoff)})
        {
            if (!TestTrue(TEXT("Require a fresh unit selection on the unmodified board"),
                Access::Respond(Client.Get(), 200, Bad) && !State.Error.IsEmpty() && NoActions(State) &&
                !Client->CanBeginPlayerHandoff())) { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("Show Core's diagnostic and only a fresh vehicle selection"),
            Access::Respond(Client.Get(), 200, List) && State.FixedMovementOffer && !State.Deployment &&
            State.RequestId == APlace && State.Options.Num() == 1 && State.HasAvailableOption(MoveVehicle) &&
            State.Models.Num() == 13 && State.UnplacedModelCount == 1 && !Client->SubmitDeployment(Old, Poses) &&
            State.Error.Contains(TEXT("strategic_reserves_edge_distance")) && State.Status.Contains(TEXT("Ingress again"))))
        { return false; }
        if (bHandoff)
        {
            for (const bool bViewerB : {true, false})
            {
                const int32 Revision = bViewerB ? 109 : 151;
                if (!Client->BeginPlayerHandoff() || !DisplayClearedForHandoff(State)) { return false; }
                Client->ContinuePlayerHandoff();
                if (!TestTrue(TEXT("The replacement comes from each player's own view. Diagnostics remain private."),
                    Access::Respond(Client.Get(), 200, RejectedArrival(Control, Revision, bViewerB)) &&
                    Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, VehicleOnly, Revision, bViewerB, true)) &&
                    PairRoundBoard(Client.Get(), VehicleOnly, bViewerB) && State.RecordedCommandError.IsEmpty()))
                { return false; }
            }
        }
        Attempts.Reset();
        Client->SubmitOption(TEXT("ingress"));
        Client->SubmitOption(MoveVehicle);
        if (!TestTrue(TEXT("Only a deliberate re-selection of the vehicle dispatches"),
            Attempts.Num() == 1 && Attempts[0].bMutation &&
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), SelectionCommand, Error, Wire::EWireProfile::Contract49)))
        { return false; }
        const auto Reused = PairStatus(Control, Selected, 155, false, SelectionCommand.CommandId);
        if (!TestTrue(TEXT("The action consumed by the rejected placement cannot be reused"),
            Access::Respond(Client.Get(), 200, Reused) && State.bUnknown && NoActions(State))) { return false; }
        Client->ReconcileUnknown();
        if (!TestTrue(TEXT("The new action must be chosen explicitly"),
            Access::Respond(Client.Get(), 200, Reused.Replace(LastPlace, NextRequest)) &&
            Access::Respond(Client.Get(), 200, PairRoundView(*this, Control, Selected, 155, false, bHandoff)
                .Replace(LastPlace, NextRequest)) && State.HasAvailableOption(TEXT("ingress")) && !State.Deployment))
        { return false; }
        Client->SubmitOption(TEXT("ingress"));
        const auto OldResult = ArrivalView(*this, Control, 159, false, bHandoff)
            .Replace(LastPlace, NextRequest).Replace(RedeployBRequest, DeployRequest);
        const auto Replacement = OldResult.Replace(ActionResult,
            TEXT("view-result-cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"));
        if (!TestTrue(TEXT("Fresh request IDs cannot revive a consumed Ingress result"),
            Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), IngressCommand, Error, Wire::EWireProfile::Contract49) &&
            Access::Respond(Client.Get(), 200, ArrivalStatus(Control, 159, false, IngressCommand.CommandId)
                .Replace(RedeployBRequest, DeployRequest)) && Access::Respond(Client.Get(), 200, OldResult) &&
            !State.Error.IsEmpty() && NoActions(State))) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("Only the new Ingress result and placement can be reviewed"),
            Access::Respond(Client.Get(), 200, Replacement) && State.Deployment && State.RequestId == DeployRequest &&
            State.Error.IsEmpty() && !Client->SubmitDeployment(Old, Poses)))
        { return false; }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningTarget495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningTarget495", CreationFlags)
bool FLiveCoreOpeningTarget495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    for (const auto Owner : {EDrawOwner::A, EDrawOwner::B})
    {
        const bool bViewerB = Owner == EDrawOwner::A;
        const auto* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
        const auto* Alias = bViewerB ? BRequest : ARequest;
        const auto* OwnerId = bViewerB ? TEXT("player-a") : TEXT("player-b");
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        const auto& State = Client->GetState();
        Client->OpenExistingSession(Endpoint, Control.Id, Viewer);
        TSharedPtr<FJsonObject> Before;
        Wire::FReadError ParseError;
        if (!Wire::ParseObject(DrawView(*this, Control, EDrawStop::Target, bViewerB, Owner)
            .Replace(TEXT("no-prisoners"), TEXT("beacon")), Before, ParseError)) { return false; }
        const int32 First = bViewerB ? 0 : 2;
        const auto Initial = Before->GetObjectField(TEXT("projection"))->GetArrayField(TEXT("public_secondary_mission_card_states"));
        // Exercise both orders. The shuffled card has a projection-only alias
        // for the opponent. The other card is tied to the visible draw.
        const int32 Shuffled = First + (bViewerB ? 1 : 0);
        Initial[Shuffled]->AsObject()->SetStringField(TEXT("source_result_id"), FString(TEXT("view-result-")) +
            FString::ChrN(64, TEXT('d')));
        const auto Start = DrawJson(Before);
        if (!Access::Respond(Client.Get(), 200, DrawStatus(Control, EDrawStop::Target, bViewerB, {}, Owner))) { return false; }
        // Change only the request, including its option, label, legal list
        // and interaction IDs. Keep the authoritative home markers intact.
        const auto Projection = Before->GetObjectField(TEXT("projection"));
        const auto Issued = DrawJson(Projection->GetObjectField(TEXT("pending_decision")));
        for (const auto* Home : {TEXT("take-and-hold-vs-purge-the-foe-layout-3-attacker-home-01"),
            TEXT("take-and-hold-vs-purge-the-foe-layout-3-defender-home-01")})
        {
            const int32 At = FString(Home).Contains(TEXT("attacker")) ? 0 : 2;
            TSharedPtr<FJsonObject> Substituted;
            if (!Wire::ParseObject(Issued.Replace(TemptingObjectives[At], Home), Substituted, ParseError)) { return false; }
            Projection->SetObjectField(TEXT("pending_decision"), Substituted);
            if (!TestTrue(TEXT("A consistently substituted home marker does not create a choice"),
                Access::Respond(Client.Get(), 200, DrawJson(Before)) && !State.Error.IsEmpty() &&
                NoActions(State) && State.TacticalCards.IsEmpty())) { return false; }
            Client->Refresh();
        }
        if (!TestTrue(TEXT("The opponent receives all four Standard objectives in issued order on the owner's turn"),
            Access::Respond(Client.Get(), 200, Start) && State.OpeningKeepOffer && State.OpeningTacticalOwner == OwnerId &&
            State.ViewerPlayerId == Viewer && State.RequestId == Alias && State.RequestType == TEXT("select_tempting_target_objective") &&
            State.PlayerHeader() == (bViewerB ? TEXT("PLAYER B   /   R1   /   TURN A   /   ACT B") :
                TEXT("PLAYER A   /   R1   /   TURN B   /   ACT A")) && HasTemptingChoices(State))) { return false; }
        const int32 SelectedIndex = bViewerB ? 3 : 1;
        const FString Selected = State.Options[SelectedIndex].Id;
        Attempts.Reset();
        Client->SubmitOption(TEXT("tempting:take-and-hold-vs-purge-the-foe-layout-3-attacker-home-01"));
        Client->SubmitOption(TEXT("tempting:take-and-hold-vs-purge-the-foe-layout-3-defender-home-01"));
        if (!TestTrue(TEXT("Neither home marker is an issued choice"), Attempts.IsEmpty() && HasTemptingChoices(State)))
        { return false; }
        Client->SubmitOption(Selected);
        Client->SubmitOption(Selected);
        Wire::FReadError Error;
        Wire::FCommandEnvelope Envelope;
        const auto Body = Access::PendingBody(Client.Get());
        if (!TestTrue(TEXT("One objective sent under the opponent's request"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && NoActions(State) &&
            (bViewerB ? Access::UsesPlayerBCredential(Client.Get()) : Access::UsesPlayerACredential(Client.Get())) &&
            Wire::ReadCommandEnvelope(Body, Envelope, Error, Wire::EWireProfile::Contract49) &&
            Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Control.Id, Envelope.CommandId, bViewerB ? 127 : 176,
                Alias, Selected), ESearchCase::CaseSensitive))) { return false; }
        TSharedPtr<FJsonObject> Receipt, View;
        if (!Wire::ParseObject(SetupReceipt(Control, Envelope.CommandId, false, 205, Viewer, OwnerId,
            TEXT("hidden_decision"), NextRequest), Receipt, Error) ||
            !Wire::ParseObject(DrawView(*this, Control, EDrawStop::Beacon, bViewerB, Owner, true), View, Error)) { return false; }
        const auto Status = Receipt->GetObjectField(TEXT("session"))->GetObjectField(TEXT("lifecycle_status"));
        Status->SetStringField(TEXT("stage"), TEXT("battle"));
        Status->SetField(TEXT("message"), MakeShared<FJsonValueNull>());
        const auto Private = DrawJson(Receipt).Replace(TEXT("hidden_decision"), TEXT("select_beacon_unit"));
        Status->SetField(TEXT("actor_id"), MakeShared<FJsonValueNull>());
        const auto LeakedAlias = DrawJson(Receipt);
        Status->SetField(TEXT("pending_request_id"), MakeShared<FJsonValueNull>());
        const auto Masked = DrawJson(Receipt);
        Status->SetStringField(TEXT("actor_id"), OwnerId);
        for (const auto& Bad : {Private, LeakedAlias, DrawJson(Receipt)})
        {
            Attempts.Reset();
            if (!TestTrue(TEXT("Reject a disclosed private decision, alias or actor on the receipt"),
                Access::Respond(Client.Get(), 200, Bad) && State.bUnknown && State.bCanReconcile && NoActions(State) &&
                !State.BattleTurn && State.TacticalCards.IsEmpty() && Attempts.IsEmpty())) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Reconcile only the original objective submission"), Attempts.Num() == 1 &&
                Access::PendingBody(Client.Get()).Equals(Body, ESearchCase::CaseSensitive))) { return false; }
        }
        View->SetNumberField(TEXT("session_revision"), 205);
        const auto Cards = View->GetObjectField(TEXT("projection"))->GetArrayField(TEXT("public_secondary_mission_card_states"));
        Cards[First]->AsObject()->SetStringField(TEXT("secondary_mission_id"), TEXT("a-tempting-target"));
        Cards[First + 1]->AsObject()->SetStringField(TEXT("secondary_mission_id"), TEXT("beacon"));
        const auto MergedSources = DrawJson(View);
        Cards[Shuffled]->AsObject()->SetStringField(TEXT("source_result_id"), FString(TEXT("view-result-")) +
            FString::ChrN(64, TEXT('e')));
        const auto Hidden = DrawJson(View);
        Attempts.Reset();
        if (!TestTrue(TEXT("A remap cannot collapse two sources into one"),
            Access::Respond(Client.Get(), 200, Masked) && State.bLastCommandAccepted &&
            Attempts.Num() == 1 && !Attempts[0].bMutation && Access::Respond(Client.Get(), 200, MergedSources) &&
            !State.Error.IsEmpty() && State.TacticalCards.IsEmpty() && NoActions(State))) { return false; }
        Client->Refresh();
        if (!TestTrue(TEXT("The shuffled source can change behind a null actor and alias"),
            Access::Respond(Client.Get(), 200, Hidden) && State.Error.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::OpeningHiddenChoice &&
            State.OpeningTacticalOwner == OwnerId && State.TacticalCards.Num() == 2 && !State.BattleTurn &&
            State.PlayerHeader() == (bViewerB ? TEXT("PLAYER B") : TEXT("PLAYER A")) && NoActions(State))) { return false; }
        Attempts.Reset();
        Client->SubmitOption(Selected);
        Client->SubmitOption(TEXT("beacon:army-beta:scout-redeploy-unit"));
        if (!TestTrue(TEXT("A hidden receipt grants no control and handoff clears the cards"),
            Attempts.IsEmpty() && Client->BeginPlayerHandoff() && NoActions(State) && State.TacticalCards.IsEmpty()))
        { return false; }
        Client->ContinuePlayerHandoff();
        TSharedPtr<FJsonObject> OwnerView, Resolved;
        if (!Wire::ParseObject(DrawView(*this, Control, EDrawStop::Beacon, !bViewerB, Owner, true), OwnerView, Error) ||
            !Wire::ParseObject(TEXT(R"({"beacon_unit_instance_id":null,"guard_selection_battle_round":null,
                "guarded_objective_unit_ids":[],"resolved_guard_objective_ids":[],
                "resolved_objective_control_record_ids":[],"when_drawn_resolved":true})"), Resolved, Error)) { return false; }
        Resolved->SetStringField(TEXT("tempting_objective_id"), TemptingObjectives[SelectedIndex]);
        const auto Hand = OwnerView->GetObjectField(TEXT("projection"))->GetArrayField(TEXT("public_secondary_mission_card_states"));
        Hand[First]->AsObject()->SetStringField(TEXT("secondary_mission_id"), TEXT("a-tempting-target"));
        Hand[Shuffled]->AsObject()->SetStringField(TEXT("source_result_id"), FString(TEXT("view-result-")) +
            FString::ChrN(64, TEXT('a')));
        Hand[First]->AsObject()->SetObjectField(TEXT("selection_payload"), Resolved);
        Hand[First + 1]->AsObject()->SetStringField(TEXT("secondary_mission_id"), TEXT("beacon"));
        if (!TestTrue(TEXT("The owner receives a separate private request"),
            Access::Respond(Client.Get(), 200, DrawStatus(Control, EDrawStop::Beacon, !bViewerB, {}, Owner)) &&
            Access::Respond(Client.Get(), 200, DrawJson(OwnerView)) && State.OpeningKeepOffer &&
            State.RequestType == TEXT("select_beacon_unit") && State.TacticalCards.Num() == 2 &&
            State.TacticalCards[0] == TEXT("A Tempting Target") && State.TacticalCards[1] == TEXT("Beacon"))) { return false; }
        Attempts.Reset();
        if (!TestTrue(TEXT("Clear the owner's private Beacon choice"), Client->BeginPlayerHandoff() &&
            DisplayClearedForHandoff(State) && NoActions(State))) { return false; }
        Client->ContinuePlayerHandoff();
        if (!TestTrue(TEXT("The retired target alias is rejected before requesting another projection"),
            Access::Respond(Client.Get(), 200, DrawStatus(Control, EDrawStop::Target, bViewerB, {}, Owner)) &&
            Attempts.Num() == 1 && !Attempts[0].bMutation && State.Error.Contains(TEXT("current request")) &&
            DisplayClearedForHandoff(State) && NoActions(State) && State.TacticalCards.IsEmpty())) { return false; }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningMetadata495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningMetadata495", CreationFlags)
bool FLiveCoreOpeningMetadata495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    const FString Created = Identity(Control.Created);
    const FString Active = Identity(Control.Active);
    for (const FString& BadCreate : {Control.Created, Identity(Control.Created, Profiles[2], Profiles[1]),
        Identity(Control.Created, Profiles[1], Profiles[2]), Created.Replace(TEXT("engine_build_id"), TEXT("other")),
        Created.Replace(*Control.Game, TEXT("different-game")), OtherCatalog(Created), OtherSourcePackage(Created), FString()})
    {
        int32 Attempts = 0;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::BlockRequests(Client.Get(), Attempts);
        Access::ExpectCreation(Client.Get(), Control.Game);
        Access::CreationReply(Client.Get(), 201, BadCreate);
        Client->ReconcileUnknown();
        Client->CreateAndStart(Endpoint);
        TestTrue(TEXT("Unverified create cannot start, retry or open"), Client->GetState().bUnknown &&
            !Client->GetState().bCanReconcile && !Client->GetState().bHasSession && Attempts == 0);
    }
    for (const FString& BadOpen : {Control.Active, Identity(Control.Active, Profiles[2], Profiles[1]),
        Identity(Control.Active, Profiles[1], Profiles[2]), Active.Replace(TEXT("player-a"), TEXT("player-b")),
        Active.Replace(TEXT("setup"), TEXT("battle")), Active.Replace(TEXT("active"), TEXT("terminal")),
        Active.Replace(TEXT("server_contract_version"), TEXT("other")), OtherCatalog(Active), OtherSourcePackage(Active)})
    {
        TArray<FOpenRequestAttempt> Attempts;
        auto Client = MakeShared<FLiveCoreSession>(Selection);
        Access::HoldRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(Endpoint, Control.Id);
        TestTrue(TEXT("Unverified player metadata stops before projection"), Access::Respond(Client.Get(), 200, BadOpen) &&
            Attempts.Num() == 1 && !Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            !Client->GetState().bHasSession && !Client->GetState().Error.IsEmpty() &&
            Access::CredentialsCleared(Client.Get()));
    }
    const FString PlayerB = Active.Replace(TEXT("player-a"), TEXT("player-b"));
    for (const FString& BadB : {OtherCatalog(PlayerB), OtherSourcePackage(PlayerB)})
    {
        for (bool bHandoff : {false, true})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            if (bHandoff)
            {
                if (!TestTrue(TEXT("Start an authenticated handoff from A"),
                    ReadView(Client.Get(), Control, false, 0, 8) && Client->BeginPlayerHandoff())) { return false; }
                Attempts.Reset();
                Client->ContinuePlayerHandoff();
            }
            else { Client->OpenExistingSession(Endpoint, Control.Id, TEXT("player-b")); }
            if (!TestTrue(TEXT("Receive B metadata"), Access::Respond(Client.Get(), 200, BadB))) { return false; }
            Client->SubmitOption(FixedId);
            const auto& State = Client->GetState();
            TestTrue(TEXT("An unsupported catalog stops B before projection and cannot disclose A's offer"),
                Attempts.Num() == 1 && !Attempts[0].bMutation && !Attempts[0].bAdministrator &&
                State.bHandoffPending == bHandoff && State.ViewerPlayerId.IsEmpty() && !State.Error.IsEmpty() &&
                !State.bHasSession && State.MissionSummary.IsEmpty() && NoActions(State) && Access::CredentialsCleared(Client.Get()));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpeningReceipts495Test,
    "Warhammer.LiveCore.Unit.Profile.OpeningReceipts495", CreationFlags)
bool FLiveCoreOpeningReceipts495Test::RunTest(const FString&)
{
    using namespace Profile495Tests;
    FControl Control;
    if (!Control.Load(*this)) { return false; }
    FScopedOpenCredentials Credentials;
    enum class EOpeningRole { Start, A, B, Declare };
    enum class EReply { Accepted, Recorded, Unrecorded, Reconciled };
    for (const EOpeningRole Role : {EOpeningRole::Start, EOpeningRole::A, EOpeningRole::B, EOpeningRole::Declare})
    {
        const bool bAdmin = Role == EOpeningRole::Start;
        const bool bViewerB = Role == EOpeningRole::B;
        const bool bReserve = Role == EOpeningRole::Declare;
        const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
        const TCHAR* Option = bReserve ? DeclareId : bViewerB ? FixedId : TEXT("tactical");
        const int32 Before = bAdmin ? 0 : bViewerB ? 3 : 8;
        const int32 After = bAdmin ? 1 : bViewerB ? 13 : 11;
        for (const EReply Case : {EReply::Accepted, EReply::Recorded, EReply::Unrecorded, EReply::Reconciled})
        {
            TArray<FOpenRequestAttempt> Attempts;
            auto Client = MakeShared<FLiveCoreSession>(Selection);
            Access::HoldRequests(Client.Get(), Attempts);
            const auto& State = Client->GetState();
            if (bAdmin)
            {
                Access::ExpectCreation(Client.Get(), Control.Game);
                Access::CreationReply(Client.Get(), 201, Identity(Control.Created));
            }
            else
            {
                if (!TestTrue(TEXT("Read the current actor's offer"), ReadView(Client.Get(), Control, bViewerB,
                    bReserve ? 2 : bViewerB ? 1 : 0, Before) &&
                    (bReserve ? State.ReserveOffer.IsValid() : State.SecondaryOffer.IsValid()) && Attempts.Num() == 2)) { return false; }
                Attempts.Reset();
                Client->SubmitOption(Option);
                Client->SubmitOption(Option);
            }
            Wire::FCommandEnvelope Command;
            Wire::FReadError Error;
            const FString Original = Access::PendingBody(Client.Get());
            const auto Posted = [&]()
            {
                return Attempts.Num() == 1 && Attempts[0].bMutation && Attempts[0].bAdministrator == bAdmin &&
                    Attempts[0].Verb == TEXT("POST") && Attempts[0].Path == TEXT("/sessions/") + Control.Id + TEXT("/commands") &&
                    State.bBusy && NoActions(State) && Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive);
            };
            if (!TestTrue(TEXT("One POST uses the issued identity, role and revision"), Posted() &&
                Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
                Command.SessionId == Control.Id && Command.ExpectedSessionRevision == Before &&
                (bAdmin ? Command.SubmissionKind == TEXT("start_session") && !Command.RequestId.IsSet() :
                    Command.SubmissionKind == TEXT("finite_option") && Command.RequestId.IsSet() &&
                    Command.RequestId->Equals(bReserve ? FormationsRequest : bViewerB ? BRequest : ARequest, ESearchCase::CaseSensitive) &&
                    Command.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")).Equals(Option, ESearchCase::CaseSensitive))))
            { return false; }
            const auto& CommandId = Command.CommandId;
            const FString Receipt = Control.Receipt(CommandId, bAdmin, Viewer, After);
            const FString Good = Identity(Receipt);
            if (Case == EReply::Reconciled)
            {
                const auto Uncertain = [&](int32 Status, const FString& Body)
                {
                    Attempts.Reset();
                    if (!Access::Respond(Client.Get(), Status, Body)) { return false; }
                    Client->Refresh();
                    Client->SubmitOption(Option);
                    if (!State.bUnknown || !State.bCanReconcile || !NoActions(State) || State.bLastCommandHasOutcome ||
                        State.AcceptedActionCount != 0 || State.SessionRevision != Before || Client->BeginPlayerHandoff() ||
                        !Attempts.IsEmpty() || !Access::PendingBody(Client.Get()).Equals(Original, ESearchCase::CaseSensitive))
                    { return false; }
                    Client->ReconcileUnknown();
                    Client->ReconcileUnknown();
                    return Posted();
                };
                const FString OtherViewer = bAdmin ? Good.Replace(TEXT("administrator"), TEXT("coach")) :
                    Good.Replace(Viewer, bViewerB ? TEXT("player-a") : TEXT("player-b"));
                if (!bAdmin && !TestTrue(TEXT("An accepted choice must advance the chooser's own revision"),
                    Uncertain(200, Identity(Control.Receipt(CommandId, false, Viewer, Before))))) { return false; }
                if (!bAdmin)
                {
                    const auto Refusal = Identity(Control.Receipt(CommandId, false, Viewer, Before, false, false));
                    if (!TestTrue(TEXT("A refusal with mismatched player permissions remains unresolved"),
                        Uncertain(422, WrongPlayerVisibility(*this, Refusal, TEXT("may_submit_decision"))))) { return false; }
                }
                for (const FString& Mismatch : {Receipt, OtherCatalog(Good), OtherSourcePackage(Good),
                    Identity(Receipt, Profiles[1], Profiles[2]),
                    Identity(Receipt, Profiles[2], Profiles[1]), Good.Replace(*CommandId, TEXT("wrong-command")),
                    Good.Replace(bAdmin ? TEXT("start_session") : TEXT("submit_finite_decision"), TEXT("advance_session")),
                    Identity(Control.Receipt(CommandId, bAdmin, Viewer, After, true, true, TEXT("foreign-game"))),
                    Identity(Control.Receipt(CommandId, bAdmin, Viewer, bAdmin ? 2 : Before - 1)), OtherViewer, FString(TEXT("{"))})
                {
                    if (!TestTrue(TEXT("Malformed or mismatched receipt only allows the same explicit retry"),
                        Uncertain(200, Mismatch))) { return false; }
                }
                if (!TestTrue(TEXT("Bare 422 and transport loss retain the exact command"),
                    Uncertain(422, TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
                        "error":{"code":"proposal_invalid","message":"No receipt"}})")) && Uncertain(0, FString()))) { return false; }
            }
            Attempts.Reset();
            if (Case == EReply::Recorded || Case == EReply::Unrecorded)
            {
                const bool bCommitted = Case == EReply::Recorded;
                const int32 Revision = bCommitted ? After : Before;
                if (!TestTrue(TEXT("Return bound rejection"), Access::Respond(Client.Get(), 422,
                    Identity(Control.Receipt(CommandId, bAdmin, Viewer, Revision, false, bCommitted))))) { return false; }
                Client->ReconcileUnknown();
                Client->Refresh();
                Client->SubmitOption(Option);
                TestTrue(TEXT("Bound 422 disables replay and never counts an acceptance"),
                    State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.bLastCommandCommitted == bCommitted &&
                    !State.bUnknown && !State.bCanReconcile && State.LastHttpStatus == 422 && State.Error.Contains(TEXT("proposal_invalid")) &&
                    State.SessionRevision == Revision && State.AcceptedActionCount == 0 && NoActions(State) &&
                    !Client->BeginPlayerHandoff() && Attempts.IsEmpty());
                continue;
            }
            if (!TestTrue(TEXT("A confirmed command schedules exactly one player GET"), Access::Respond(Client.Get(), 200, Good) &&
                !State.bUnknown && !State.bCanReconcile && State.bLastCommandAccepted && State.bLastCommandCommitted &&
                State.SessionRevision == (bAdmin ? -1 : After) && Access::PendingBody(Client.Get()).IsEmpty() &&
                Attempts.Num() == 1 && !Attempts[0].bAdministrator && !Attempts[0].bMutation &&
                Attempts[0].Path.EndsWith(TEXT("/projection")))) { return false; }
            if (bReserve)
            {
                if (!TestTrue(TEXT("Only the next reserve request is actionable"), Access::Respond(Client.Get(), 200,
                    Profile495Tests::Projection(Control, false, 2, After, ESetupView::AfterStrategic)) &&
                    State.Error.IsEmpty() && State.AcceptedActionCount == 1 && State.ReserveOffer &&
                    State.RequestId == NextRequest && !State.HasAvailableOption(DeclareId))) { return false; }
                Client->SubmitOption(DeclareId);
                if (!TestTrue(TEXT("Pass to B without replay or private actions"), Attempts.Num() == 1 &&
                    Client->BeginPlayerHandoff() && ReadView(Client.Get(), Control, true, 2, 6, true) &&
                    NoActions(State) && Client->BeginPlayerHandoff())) { return false; }
                Attempts.Reset();
                Client->ContinuePlayerHandoff();
                // Both returns have the current board, rows and revision. Vary only the issued request alias.
                const bool bReplay = Case == EReply::Reconciled;
                FString Back = Profile495Tests::Projection(Control, false, 2, After, ESetupView::AfterStrategic);
                if (bReplay) { Back.ReplaceInline(NextRequest, FormationsRequest, ESearchCase::CaseSensitive); }
                if (!TestTrue(TEXT("Read A's handback"), Access::Respond(Client.Get(), 200, Identity(Control.Active)) &&
                    Access::Respond(Client.Get(), 200, Back) && Attempts.Num() == 2)) { return false; }
                Client->SubmitOption(ReserveId);
                if (bReplay)
                {
                    TestTrue(TEXT("Reject an accepted reserve alias even after A to B to A"),
                        State.Error.Contains(TEXT("previously accepted reserve request")) && NoActions(State) &&
                        Attempts.Num() == 2 && Access::PendingBody(Client.Get()).IsEmpty());
                }
                else
                {
                    Wire::FCommandEnvelope Fresh;
                    TestTrue(TEXT("A fresh reserve request after handback may be completed once"),
                        Attempts.Num() == 3 && Attempts.Last().bMutation &&
                        Wire::ReadCommandEnvelope(Access::PendingBody(Client.Get()), Fresh, Error, Wire::EWireProfile::Contract49) &&
                        Fresh.RequestId.IsSet() && Fresh.RequestId->Equals(NextRequest, ESearchCase::CaseSensitive));
                }
                continue;
            }
            const int32 Next = bAdmin ? 0 : bViewerB ? 2 : 1;
            if (!TestTrue(TEXT("Only the new player projection can restore presentation"),
                Access::Respond(Client.Get(), 200, Profile495Tests::Projection(Control, bViewerB, Next, bAdmin ? 0 : After)) &&
                !State.bBusy && State.Error.IsEmpty() && State.AcceptedActionCount == (bAdmin ? 0 : 1) &&
                State.ProjectionRevision == (bAdmin ? 0 : After) &&
                (bAdmin ? State.SecondaryOffer.IsValid() : NoActions(State)))) { return false; }
            Client->ReconcileUnknown();
            if (!bAdmin) { Client->SubmitOption(Option); }
            TestTrue(TEXT("No duplicate effects"), Attempts.Num() == 1 && State.AcceptedActionCount == (bAdmin ? 0 : 1));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWarlordPresetTest,
    "Warhammer.LiveCore.Unit.Creation.WarlordPreset", CreationFlags)
bool FLiveCoreWarlordPresetTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    FScopedOpenCredentials Credentials;
    const TCHAR* Endpoint = TEXT("http://127.0.0.1:8765");
    const TCHAR* OptIn = TEXT("-WarhammerCoreVersion=49.4.0");
    int32 Attempts = 0;
    FLiveCoreWarlordReview Review;
    for (const TCHAR* Launch : {TEXT(""), TEXT("-WarhammerCoreVersion=49.3.0"), TEXT("-WarhammerCoreVersion=49.4"),
        TEXT("-WarhammerCoreVersion=49.5.0"),
        TEXT("-WarhammerCoreVersion=49.4.0 -DelayedSpectator"),
        TEXT("-WarhammerCoreVersion=49.4.0 -WarhammerCoreVersion=49.4.0")})
    {
        const auto Client = MakeShared<FLiveCoreSession>(Launch);
        Access::BlockRequests(Client.Get(), Attempts);
        TestFalse(TEXT("Preset requires one explicit 49.4 player profile"), Client->CanCreateWarlords());
        TestFalse(TEXT("No review on a different profile"), Review.Begin(Client.Get(), Endpoint));
        TestFalse(TEXT("Layout C needs a current player review"), Review.SelectLayout(FLiveCoreWarlordReview::ELayout::C));
        Client->CreateWarlordsAndStart(Endpoint);
        TestTrue(TEXT("No fallback to canonical creation"), Attempts == 0 && Access::CredentialsCleared(Client.Get()));
    }
    const auto Client = MakeShared<FLiveCoreSession>(OptIn);
    Access::BlockRequests(Client.Get(), Attempts);
    Client->InitializeEndpoint(Endpoint);
    TestFalse(TEXT("Cannot review an invalid endpoint"), Review.Begin(Client.Get(), TEXT("http://example.com:8765")));
    Client->CreateWarlordsAndStart(TEXT("http://example.com:8765"));
    TestTrue(TEXT("Invalid address stays local with a diagnostic"), !Client->GetState().Error.IsEmpty() && Attempts == 0);
    TestTrue(TEXT("Review the selected loopback endpoint"), Review.Begin(Client.Get(), Endpoint) &&
        Review.IsOpen() && Review.GetEndpoint() == Endpoint);
    TestFalse(TEXT("Another click cannot replace an open review"), Review.Begin(Client.Get(), Endpoint));
    Review.Cancel();
    Review.Confirm();
    TestTrue(TEXT("Cancel retires confirmation before credential lookup or HTTP"), !Review.IsOpen() &&
        Review.GetEndpoint().IsEmpty() && Access::CredentialsCleared(Client.Get()) && Attempts == 0);
    TestTrue(TEXT("Review again after cancelling"), Review.Begin(Client.Get(), Endpoint));
    Client->InitializeEndpoint(TEXT("http://127.0.0.1:8766"));
    Review.Confirm();
    TestTrue(TEXT("A changed endpoint invalidates confirmation"), !Review.IsOpen() && Attempts == 0);

    for (int32 Case = 0; Case < 7; ++Case)
    {
        const auto Guarded = MakeShared<FLiveCoreSession>(OptIn);
        Access::BlockRequests(Guarded.Get(), Attempts);
        TestTrue(TEXT("Open review before the state changes"), Review.Begin(Guarded.Get(), Endpoint));
        TestTrue(TEXT("Choose C before the state changes"), Review.SelectLayout(FLiveCoreWarlordReview::ELayout::C));
        auto& State = Access::MutableState(Guarded.Get());
        if (Case == 0) { State.bBusy = true; }
        if (Case == 1) { State.bUnknown = true; }
        if (Case == 2) { State.bHasSession = true; }
        if (Case == 3) { State.bHandoffPending = true; }
        if (Case == 4) { Access::RetainPending(Guarded.Get()); }
        if (Case == 5) { Access::SetUnsentActiveRequest(Guarded.Get()); }
        if (Case == 6) { Guarded->Shutdown(); }
        Review.Confirm();
        Guarded->CreateWarlordsAndStart(Endpoint);
        TestTrue(TEXT("Unavailable preset rejects stale and direct starts"), !Guarded->CanCreateWarlords() &&
            !Review.IsOpen() && Attempts == 0 && Access::CredentialsCleared(Guarded.Get()));
        if (Case == 4) { TestTrue(TEXT("Pending command is untouched"), Access::HasExactRetainedCommand(Guarded.Get())); }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWarlordLayoutTest,
    "Warhammer.LiveCore.Unit.Creation.WarlordLayout", CreationFlags)
bool FLiveCoreWarlordLayoutTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    using ELayout = FLiveCoreWarlordReview::ELayout;
    FScopedOpenCredentials Credentials;
    AddInfo(TEXT("Real runtime data with synthetic catalog replies. No HTTP or request body inspection."));
    const TCHAR* Endpoint = TEXT("http://127.0.0.1:8765");
    const TCHAR* OptIn = TEXT("-WarhammerCoreVersion=49.4.0");
    TArray<FOpenRequestAttempt> Attempts;
    const auto First = MakeShared<FLiveCoreSession>(OptIn);
    const auto Second = MakeShared<FLiveCoreSession>(OptIn);
    Access::HoldRequests(First.Get(), Attempts);
    Access::HoldRequests(Second.Get(), Attempts);
    Second->InitializeEndpoint(Endpoint);
    FLiveCoreWarlordReview Review;
    TestTrue(TEXT("Switching both ways and cancelling are local"), Review.Begin(First.Get(), Endpoint) &&
        Review.GetLayout() == ELayout::B && Review.SelectLayout(ELayout::C) && Review.GetLayout() == ELayout::C &&
        Review.SelectLayout(ELayout::B) && Review.GetLayout() == ELayout::B && Review.SelectLayout(ELayout::C));
    Review.Cancel();
    TestTrue(TEXT("Cancellation retires C and its confirmation"), !Review.Confirm(First.Get()) &&
        Review.GetLayout() == ELayout::B && !Review.IsOpen() && Review.GetEndpoint().IsEmpty());
    TestTrue(TEXT("Cannot confirm into another session at the same endpoint"),
        Review.Begin(First.Get(), Endpoint) && Review.GetLayout() == ELayout::B && Review.SelectLayout(ELayout::C) &&
        Second->CanCreateWarlords() && !Review.Confirm(Second.Get()) && !Review.Confirm(First.Get()));
    TestTrue(TEXT("Unknown layouts never fall back to B"), Review.Begin(First.Get(), Endpoint) &&
        !Review.SelectLayout(static_cast<ELayout>(255)) && !Review.Confirm(First.Get()));
    FLiveCoreWarlordReview Newer;
    TestTrue(TEXT("Only the latest review of this session can be confirmed"),
        Review.Begin(First.Get(), Endpoint) && Review.SelectLayout(ELayout::C) &&
        Newer.Begin(First.Get(), Endpoint) && !Review.Confirm(First.Get()) && Newer.GetLayout() == ELayout::B);
    Newer.Cancel();
    TestTrue(TEXT("No credentials or requests during local review"),
        Access::CredentialsCleared(First.Get()) && Access::CredentialsCleared(Second.Get()) && Attempts.IsEmpty());

    for (const bool bC : {true, false})
    {
        auto& Client = bC ? First.Get() : Second.Get();
        Attempts.Reset();
        if (!TestTrue(TEXT("Only the reviewed choice dispatches one catalog read"),
            Review.Begin(Client, Endpoint) && Review.GetLayout() == ELayout::B &&
            (!bC || Review.SelectLayout(ELayout::C)) && Attempts.IsEmpty() && Review.Confirm(Client) &&
            !Review.Confirm(Client) && !Review.IsOpen() && Review.GetLayout() == ELayout::B &&
            Attempts.Num() == 1 && Attempts[0].Verb == TEXT("GET") && Attempts[0].Path == TEXT("/rules-catalog")))
        { return false; }
        TestTrue(TEXT("An in-flight layout cannot change before the privileged create"),
            !Review.SelectLayout(ELayout::B) && !Review.Begin(Client, Endpoint) &&
            Access::Respond(Client, 200, TEXT("{}")) && Attempts.Num() == 2 &&
            Attempts[1].Verb == TEXT("POST") && Attempts[1].Path == TEXT("/sessions") &&
            Attempts[1].bAdministrator && Attempts[1].bMutation &&
            Client.GetState().Status.Contains(bC ? TEXT("Layout C") : TEXT("Layout B")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWarlordDispatchTest,
    "Warhammer.LiveCore.Unit.Creation.WarlordDispatch", CreationFlags)
bool FLiveCoreWarlordDispatchTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    FScopedOpenCredentials Credentials;
    AddInfo(TEXT("Real runtime data, synthetic replies. No request leaves the client."));
    const TCHAR* Endpoint = TEXT("http://127.0.0.1:8765");
    const TCHAR* OptIn = TEXT("-WarhammerCoreVersion=49.4.0");
    for (const TCHAR* Launch : {TEXT(""), OptIn})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(Launch);
        Access::HoldRequests(Client.Get(), Attempts);
        Client->CreateAndStart(Endpoint);
        TestTrue(TEXT("Ordinary Create still loads the canonical game on both profiles"),
            Access::Respond(Client.Get(), 200, TEXT("{}")) && Attempts.Num() == 2 &&
            Attempts[1].Path == TEXT("/sessions") && Client->GetState().Status.Contains(TEXT("canonical")));
    }
    for (bool bMatching : {false, true})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(OptIn);
        Access::HoldRequests(Client.Get(), Attempts);
        FLiveCoreWarlordReview Review;
        TestTrue(TEXT("Preview sends nothing"), Review.Begin(Client.Get(), Endpoint) && Attempts.IsEmpty());
        Review.Confirm();
        Review.Confirm();
        Client->CreateWarlordsAndStart(Endpoint);
        Client->CreateAndStart(Endpoint);
        if (!TestTrue(TEXT("Only one administrator readiness read"), !Review.IsOpen() && Attempts.Num() == 1 &&
            Attempts[0].Verb == TEXT("GET") && Attempts[0].Path == TEXT("/rules-catalog") &&
            Attempts[0].bAdministrator && !Attempts[0].bMutation && Client->GetState().bBusy)) { return false; }
        TestTrue(TEXT("Catalog callback is available"), Access::Respond(Client.Get(), 200, TEXT("{}")));
        Client->CreateWarlordsAndStart(Endpoint);
        Client->NewSession();
        const FString Game = Access::CreatingGame(Client.Get());
        if (!TestTrue(TEXT("Only one privileged preset POST with a fresh game identity"),
            Attempts.Num() == 2 && Attempts[1].Verb == TEXT("POST") && Attempts[1].Path == TEXT("/sessions") &&
            Attempts[1].bMutation && Attempts[1].bAdministrator && Client->GetState().Status.Contains(TEXT("Two Warlords")) &&
            Game.StartsWith(TEXT("unreal-live-")) && Game.Len() == 44 && !Client->CanCreateWarlords())) { return false; }
        const FString Created = FString::Printf(TEXT(R"({
            "schema_version":"session-metadata-v47-contract","server_contract_version":"49.4.0",
            "engine_build_id":"warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021",
            "session_id":"session-synthetic","game_id":"%s","session_revision":0,"session_state":"created",
            "visibility":{"role":"administrator","player_id":null}
        })"), bMatching ? *Game : TEXT("wrong-game"));
        TestTrue(TEXT("Create callback is available"), Access::Respond(Client.Get(), 201, Created));
        Client->CreateWarlordsAndStart(Endpoint);
        Client->CreateAndStart(Endpoint);
        Client->ReconcileUnknown();
        const auto& State = Client->GetState();
        if (bMatching)
        {
            TestTrue(TEXT("Only the matching game starts once as A"), State.bHasSession && !State.bUnknown &&
                State.ViewerPlayerId == TEXT("player-a") && Attempts.Num() == 3 && Attempts[2].bAdministrator &&
                Attempts[2].bMutation && Attempts[2].Verb == TEXT("POST") &&
                Attempts[2].Path == TEXT("/sessions/session-synthetic/commands"));
        }
        else
        {
            TestTrue(TEXT("A different game stays UNKNOWN with no start, retry or recreation"),
                State.bUnknown && !State.bCanReconcile && !State.bHasSession && Attempts.Num() == 2);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreInvalidCreateEndpointTest,
    "Warhammer.LiveCore.Unit.Creation.InvalidEndpointDoesNotRequest", CreationFlags)
bool FLiveCoreInvalidCreateEndpointTest::RunTest(const FString& Parameters)
{
    int32 Requests = 0;
    const TSharedRef<FLiveCoreSession> Client = FLiveCoreSession::Create();
    FLiveCoreSessionCreationTestAccess::BlockRequests(Client.Get(), Requests);
    FLiveCoreSessionCreationTestAccess::CheckRequestBlocker(Client.Get());
    TestEqual(TEXT("Test seam intercepts before HTTP, credentials or busy state"), Requests, 1);
    TestFalse(TEXT("Intercepted request did not enter busy state"), Client->GetState().bBusy);
    Requests = 0;
    Client->InitializeEndpoint(TEXT("http://127.0.0.1:8765"));
    FString Validated, ExpectedDiagnostic;
    TestFalse(TEXT("Invalid requested endpoint is rejected"),
        LiveCoreProtocol::ValidateEndpoint(TEXT("http://example.com:8765"), Validated, ExpectedDiagnostic));
    Client->CreateAndStart(TEXT("http://example.com:8765"));
    TestEqual(TEXT("Invalid creation sends zero requests to the prior valid endpoint"), Requests, 0);
    TestEqual(TEXT("Exact validation diagnostic survives"), Client->GetState().Error, ExpectedDiagnostic);
    TestEqual(TEXT("Existing endpoint is not silently used"), Client->GetState().Endpoint, FString(TEXT("http://127.0.0.1:8765")));
    TestFalse(TEXT("Invalid creation is not busy"), Client->GetState().bBusy);
    TestFalse(TEXT("Invalid local input did not create a session"), Client->GetState().bHasSession);
    TestFalse(TEXT("Local validation failure is not a sent mutation"), Client->GetState().bUnknown);
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCreationErrorUnknownTest,
    "Warhammer.LiveCore.Unit.Creation.ErrorEnvelopeRemainsUnknown", CreationFlags)
bool FLiveCoreCreationErrorUnknownTest::RunTest(const FString& Parameters)
{
    const FString Body(TEXT("{\"schema_version\":\"error-envelope-v2-diagnostics\",\"error\":{\"code\":\"creation_transport_error\",\"message\":\"Actual Core creation diagnostic\"}}"));
    for (int32 Status : {400, 401, 403, 409, 422, 500, 503})
    {
        int32 Requests = 0;
        const TSharedRef<FLiveCoreSession> Client = FLiveCoreSession::Create();
        FLiveCoreSessionCreationTestAccess::BlockRequests(Client.Get(), Requests);
        Client->InitializeEndpoint(TEXT("http://127.0.0.1:8765"));
        FLiveCoreSessionCreationTestAccess::CreationReply(Client.Get(), Status, Body);
        const auto& State = Client->GetState();
        TestTrue(TEXT("Flagless creation errors remain UNKNOWN for 4xx and 5xx"), State.bUnknown);
        TestFalse(TEXT("Creation has no command identity for reconciliation"), State.bCanReconcile);
        TestFalse(TEXT("No created session identity was supplied"), State.bHasSession);
        TestFalse(TEXT("Closed unknown creation is not busy"), State.bBusy);
        TestEqual(TEXT("Actual HTTP status retained"), State.LastHttpStatus, Status);
        TestTrue(TEXT("Error displays actual HTTP"), State.Error.Contains(FString::Printf(TEXT("HTTP %d"), Status)));
        TestTrue(TEXT("Actual Core code retained"), State.Error.Contains(TEXT("creation_transport_error")));
        TestTrue(TEXT("Actual Core message retained"), State.Error.Contains(TEXT("Actual Core creation diagnostic")));
        const FString OriginalError = State.Error;
        Client->NewSession();
        Client->CreateAndStart(TEXT("http://127.0.0.1:8765"));
        Client->ReconcileUnknown();
        TestEqual(TEXT("No recreation or command retry after unknown creation"), Requests, 0);
        TestTrue(TEXT("Unknown disposition survives blocked actions"), Client->GetState().bUnknown);
        TestEqual(TEXT("Original diagnostic survives blocked actions"), Client->GetState().Error, OriginalError);
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreInvalidOpenInputTest,
    "Warhammer.LiveCore.Unit.Open.InvalidInputDoesNotRequest", CreationFlags)
bool FLiveCoreInvalidOpenInputTest::RunTest(const FString& Parameters)
{
    int32 Requests = 0;
    const auto Client = FLiveCoreSession::Create();
    FLiveCoreSessionCreationTestAccess::BlockRequests(Client.Get(), Requests);
    Client->InitializeEndpoint(TEXT("http://127.0.0.1:8765"));
    for (const TCHAR* Id : {TEXT(""), TEXT(" "), TEXT("."), TEXT(".."), TEXT("id/path"), TEXT("id%2fpath"), TEXT("id?query"), TEXT("id#fragment"), TEXT(" id"), TEXT("id "), TEXT("id\r\nheader")})
    {
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id);
        TestEqual(TEXT("Invalid session ID sends no HTTP attempt"), Requests, 0);
        TestFalse(TEXT("Invalid input does not attach or create uncertainty"), Client->GetState().bHasSession || Client->GetState().bUnknown);
    }
    Client->OpenExistingSession(TEXT("http://example.com:8765"), TEXT("session-safe"));
    TestEqual(TEXT("Invalid requested endpoint sends no request to prior valid endpoint"), Requests, 0);
    TestEqual(TEXT("Prior endpoint is not silently replaced or used"), Client->GetState().Endpoint, FString(TEXT("http://127.0.0.1:8765")));
    FString Error;
    TestTrue(TEXT("A literal Core-style session identifier is supported"), LiveCoreProtocol::ValidateSessionId(TEXT("session-a:b.1_2-3"), Error));
    TestTrue(TEXT("A bounded literal ID is accepted"), LiveCoreProtocol::ValidateSessionId(FString::ChrN(256, TEXT('a')), Error));
    TestFalse(TEXT("Overlong ID is refused"), LiveCoreProtocol::ValidateSessionId(FString::ChrN(257, TEXT('a')), Error));
    FScopedOpenCredentials Credentials;
    FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_TOKEN"), TEXT(""));
    Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), TEXT("session-safe"));
    TestEqual(TEXT("An administrator credential is not a fallback for the player read"), Requests, 0);
    TestTrue(TEXT("Missing player credential is explained"), Client->GetState().Error.Contains(TEXT("WH_CORE_PLAYER_TOKEN")));
    Client->Shutdown(); return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpenReadOnlyFlowTest,
    "Warhammer.LiveCore.Unit.Open.ReadOnlyFlowAndErrors", CreationFlags)
bool FLiveCoreOpenReadOnlyFlowTest::RunTest(const FString& Parameters)
{
    FScopedOpenCredentials Credentials;
    FString Metadata, SessionId;
    if (!LoadActivePlayerMetadata(*this, Metadata, SessionId)) { return false; }
    TArray<FOpenRequestAttempt> Attempts;
    const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
    FLiveCoreSessionCreationTestAccess::RecordAndBlockRequests(Client.Get(), Attempts);
    const FString ErrorBody(TEXT("{\"schema_version\":\"error-envelope-v2-diagnostics\",\"error\":{\"code\":\"session_not_found\",\"message\":\"Session was not found.\"}}"));
    for (int32 Status : {401, 403, 404, 500})
    {
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), SessionId);
        FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), Status, ErrorBody, SessionId);
        const auto& Value = Client->GetState();
        TestEqual(TEXT("Actual metadata read HTTP status is retained"), Value.LastHttpStatus, Status);
        TestTrue(TEXT("Actual service code and message are retained"), Value.Error.Contains(TEXT("session_not_found")) && Value.Error.Contains(TEXT("Session was not found.")));
        TestFalse(TEXT("A failed GET is not an unknown mutation"), Value.bUnknown || Value.bCanReconcile);
        TestTrue(TEXT("Failed metadata publishes no attached identity, projection or choices"), !Value.bHasSession && Value.SessionId.IsEmpty() &&
            Value.ProjectionVersion == 0 && Value.Options.IsEmpty() && !Value.bHasPublicArmyRosters && Value.PublicArmyRosters.IsEmpty());
    }
    Attempts.Reset();
    Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), SessionId);
    if (!TestEqual(TEXT("Opening begins with exactly one metadata read"), Attempts.Num(), 1)) { return false; }
    TestEqual(TEXT("Metadata method"), Attempts[0].Verb, FString(TEXT("GET")));
    TestEqual(TEXT("Exact requested metadata route"), Attempts[0].Path, TEXT("/sessions/") + SessionId);
    TestFalse(TEXT("Opening metadata read is not a mutation or admin request"), Attempts[0].bMutation || Attempts[0].bAdministrator);
    TestTrue(TEXT("Opening does not retain the environment's administrator credential"), FLiveCoreSessionCreationTestAccess::HasNoAdminCredential(Client.Get()));
    FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), 200, Metadata, SessionId);
    if (!TestEqual(TEXT("Validated metadata triggers only the player projection read"), Attempts.Num(), 2)) { return false; }
    TestEqual(TEXT("Projection method"), Attempts[1].Verb, FString(TEXT("GET")));
    TestEqual(TEXT("Projection route binds the verified session"), Attempts[1].Path, TEXT("/sessions/") + SessionId + TEXT("/projection"));
    TestFalse(TEXT("Projection read is not a mutation or admin request"), Attempts[1].bMutation || Attempts[1].bAdministrator);
    TestTrue(TEXT("Verified metadata establishes an attached session"), Client->GetState().bHasSession);
    TestEqual(TEXT("Metadata establishes the projection's minimum revision"), Client->GetState().SessionRevision, int64(1));
    TestEqual(TEXT("Metadata is not a successfully applied projection"), Client->GetState().ProjectionVersion, uint64(0));
    TestEqual(TEXT("Opening invents no accepted action history"), Client->GetState().AcceptedActionCount, 0);
    TestFalse(TEXT("Opening invents no previous command outcome"), Client->GetState().bLastCommandHasOutcome);
    for (const auto& Attempt : Attempts)
    { TestTrue(TEXT("The complete reopen path contains no catalog, create or command operation"), Attempt.Verb == TEXT("GET") && !Attempt.bMutation && !Attempt.bAdministrator); }
    Client->Shutdown(); return true;
}

namespace
{
// Match the existing 49.3 synthetic one-model projection to the public metadata control.
struct FDirectOpenViews
{
    const FString Endpoint = TEXT("http://127.0.0.1:8765");
    FString Id, MetadataA, MetadataB, ProjectionA, ProjectionB;

    bool Load(FAutomationTestBase& Test)
    {
        if (!LoadActivePlayerMetadata(Test, MetadataA, Id)) { return false; }
        LiveCoreProtocol::FMetadata Parsed;
        FString Error;
        if (!LiveCoreProtocol::ReadExistingSession(MetadataA, Id, Parsed, Error))
        { Test.AddError(TEXT("Invalid synthetic player metadata.")); return false; }
        MetadataB = MetadataA.Replace(TEXT("player-a"), TEXT("player-b"));
        ProjectionA = LiveCoreDeploymentTest::Projection(1)
            .Replace(TEXT("session-test"), *Id).Replace(TEXT("game-1"), *Parsed.GameId);
        ProjectionB = ProjectionA.Replace(TEXT("player-a"), TEXT("player-b"));
        return true;
    }

    bool PlayerGet(const TArray<FOpenRequestAttempt>& Requests, int32 Index, bool bProjection) const
    {
        if (!Requests.IsValidIndex(Index)) { return false; }
        const auto& Read = Requests[Index];
        const FString Path = TEXT("/sessions/") + Id + (bProjection ? TEXT("/projection") : TEXT(""));
        return !Read.bMutation && !Read.bAdministrator && Read.Verb.Equals(TEXT("GET"), ESearchCase::CaseSensitive) &&
            Read.Path.Equals(Path, ESearchCase::CaseSensitive);
    }
};

const TCHAR* const DirectOpenDenied = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics","error":{"code":"authentication_required","message":"Authentication is required."}})");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDirectOpenPlayersTest,
    "Warhammer.LiveCore.Unit.Open.PlayerRoutesAndHandoff", CreationFlags)
bool FLiveCoreDirectOpenPlayersTest::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    FDirectOpenViews Views;
    if (!Views.Load(*this)) { return false; }
    for (const bool bAsB : {false, true})
    {
        FScopedOpenCredentials Credentials;
        FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_ADMIN_TOKEN"), TEXT(""));
        FPlatformMisc::SetEnvironmentVar(bAsB ? TEXT("WH_CORE_PLAYER_TOKEN") : TEXT("WH_CORE_PLAYER_B_TOKEN"), TEXT(""));
        const FString Player = bAsB ? TEXT("player-b") : TEXT("player-a");
        TArray<FOpenRequestAttempt> Requests;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
        Access::RecordAndBlockRequests(Client.Get(), Requests);
        Client->OpenExistingSession(Views.Endpoint, Views.Id, Player);
        const auto& State = Client->GetState();
        TestTrue(TEXT("First read uses only the selected player's credential and the exact metadata route"),
            Requests.Num() == 1 && Views.PlayerGet(Requests, 0, false) &&
            (bAsB ? Access::UsesPlayerBCredential(Client.Get()) : Access::UsesPlayerACredential(Client.Get())));
        TestTrue(TEXT("No unverified viewer or prior snapshot during metadata read"),
            State.ViewerPlayerId.IsEmpty() && !State.bHasSession && State.ProjectionVersion == 0);
        Access::ExistingReply(Client.Get(), 200, bAsB ? Views.MetadataB : Views.MetadataA, Views.Id);
        TestTrue(TEXT("Only the verified viewer is attached before projection"),
            State.bHasSession && State.ViewerPlayerId == Player && State.LastHttpStatus == 0 &&
            State.SessionRevision == 1 && State.ProjectionVersion == 0 && State.Options.IsEmpty() && !State.Deployment);
        TestTrue(TEXT("Projection uses the same player credential and exact GET route"),
            Requests.Num() == 2 && Views.PlayerGet(Requests, 1, true) &&
            (bAsB ? Access::UsesPlayerBCredential(Client.Get()) : Access::UsesPlayerACredential(Client.Get())));
        Access::ProjectionReply(Client.Get(), 200, bAsB ? Views.ProjectionB : Views.ProjectionA);
        TestTrue(TEXT("The selected player's newer projection has its own actionable offer and no local history"),
            State.SessionId == Views.Id && State.ViewerPlayerId == Player && State.ProjectionVersion == 1 &&
            State.SessionRevision == 29 && State.ProjectionRevision == 29 && State.AcceptedActionCount == 0 &&
            !State.bLastCommandHasOutcome && State.Error.IsEmpty() && State.Deployment && State.Deployment->PlayerId == Player);
        const uint64 Generation = Access::CurrentGeneration(Client.Get());
        TestTrue(TEXT("A direct open can still hand off"), Client->BeginPlayerHandoff());
        Client->OpenExistingSession(Views.Endpoint, Views.Id, TEXT("player-b"));
        TestTrue(TEXT("Only Ready may continue. Handoff clears the viewer, credentials and offer"),
            DisplayClearedForHandoff(State) && Access::CredentialsCleared(Client.Get()) &&
            State.HandoffTargetPlayerId == (bAsB ? TEXT("player-a") : TEXT("player-b")));
        TestFalse(TEXT("A callback from before handoff cannot publish"), Access::ReplyMatchesGeneration(Client.Get(), Generation));
        TestEqual(TEXT("No extra read, command or lifecycle request"), Requests.Num(), 2);
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDirectOpenFailureTest,
    "Warhammer.LiveCore.Unit.Open.PlayerBValidationAndRecovery", CreationFlags)
bool FLiveCoreDirectOpenFailureTest::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    FScopedOpenCredentials Credentials;
    FDirectOpenViews Views;
    if (!Views.Load(*this)) { return false; }
    TArray<FOpenRequestAttempt> Requests;
    const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
    Access::RecordAndBlockRequests(Client.Get(), Requests);
    const auto& State = Client->GetState();
    for (const TCHAR* Invalid : {TEXT(""), TEXT("PLAYER-B"), TEXT("player-c"), TEXT("administrator"), TEXT("delayed_spectator")})
    {
        Client->OpenExistingSession(Views.Endpoint, Views.Id, Invalid);
        TestTrue(TEXT("Only exact player identities are accepted"),
            Requests.IsEmpty() && State.Error.Contains(TEXT("Unsupported player identity")) && Access::CredentialsCleared(Client.Get()));
    }
    Client->OpenExistingSession(Views.Endpoint, TEXT("../bad"), TEXT("player-b"));
    Client->OpenExistingSession(TEXT("http://example.com:8765"), Views.Id, TEXT("player-b"));
    TestTrue(TEXT("B validates both inputs before any request"), Requests.IsEmpty() && Access::CredentialsCleared(Client.Get()));
    Client->OpenExistingSession(Views.Endpoint, Views.Id, TEXT("player-b"));
    Access::ExistingReply(Client.Get(), 401, DirectOpenDenied, Views.Id);
    TestTrue(TEXT("Denied B preserves the status and Core diagnostic without credential fallback"),
        Requests.Num() == 1 && Views.PlayerGet(Requests, 0, false) && State.LastHttpStatus == 401 &&
        State.Error.Contains(TEXT("HTTP 401")) && State.Error.Contains(TEXT("authentication_required")) &&
        State.Error.Contains(TEXT("Authentication is required.")) && Access::CredentialsCleared(Client.Get()));
    TestTrue(TEXT("Denied B leaves an unattached retryable client"),
        !State.bHasSession && !State.bUnknown && !State.bCanReconcile && State.ViewerPlayerId.IsEmpty() &&
        State.SessionId.IsEmpty() && State.Options.IsEmpty() && State.Models.IsEmpty() && State.PublicArmyRosters.IsEmpty());
    for (const TCHAR* Bad : {TEXT(""), TEXT("invalid synthetic value")})
    {
        FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_B_TOKEN"), Bad);
        Client->OpenExistingSession(Views.Endpoint, Views.Id, TEXT("player-b"));
        TestTrue(TEXT("Missing or malformed B never falls back to A or admin or reuses an earlier HTTP status"),
            Requests.Num() == 1 && State.LastHttpStatus == 0 && State.Error.Contains(TEXT("WH_CORE_PLAYER_B_TOKEN")) &&
            !State.Error.Contains(TEXT("invalid synthetic value")) && Access::CredentialsCleared(Client.Get()));
    }
    Requests.Reset();
    Client->OpenExistingSession(Views.Endpoint, Views.Id);
    TestTrue(TEXT("An explicit default retry uses only A"), Access::UsesPlayerACredential(Client.Get()));
    Access::ExistingReply(Client.Get(), 200, Views.MetadataA, Views.Id);
    Access::ProjectionReply(Client.Get(), 200, Views.ProjectionA);
    TestTrue(TEXT("Default open remains A with a fresh local count and no B diagnostic"),
        Requests.Num() == 2 && Views.PlayerGet(Requests, 0, false) && Views.PlayerGet(Requests, 1, true) &&
        State.Error.IsEmpty() && State.ViewerPlayerId == TEXT("player-a") && State.AcceptedActionCount == 0 && State.ProjectionVersion == 1);
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDirectOpenIsolationTest,
    "Warhammer.LiveCore.Unit.Open.PlayerBViewerAndActorIsolation", CreationFlags)
bool FLiveCoreDirectOpenIsolationTest::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    FScopedOpenCredentials Credentials;
    FDirectOpenViews Views;
    if (!Views.Load(*this)) { return false; }
    TArray<FOpenRequestAttempt> Requests;
    const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
    Access::RecordAndBlockRequests(Client.Get(), Requests);
    const auto& State = Client->GetState();
    Client->OpenExistingSession(Views.Endpoint, Views.Id, TEXT("player-b"));
    Access::ExistingReply(Client.Get(), 200, Views.MetadataA, Views.Id);
    TestTrue(TEXT("A metadata cannot authorize B's projection read"),
        Requests.Num() == 1 && Views.PlayerGet(Requests, 0, false) && !State.bHasSession && !State.Error.IsEmpty() &&
        State.ViewerPlayerId.IsEmpty() && Access::CredentialsCleared(Client.Get()));
    Requests.Reset();
    Client->OpenExistingSession(Views.Endpoint, Views.Id, TEXT("player-b"));
    Access::ExistingReply(Client.Get(), 200, Views.MetadataB, Views.Id);
    Access::ProjectionReply(Client.Get(), 200, Views.ProjectionA);
    const auto NoSnapshot = [&State]()
    {
        return State.bHasSession && State.ViewerPlayerId == TEXT("player-b") && State.ProjectionVersion == 0 &&
            State.SessionRevision == 1 && State.ProjectionRevision == -1 && !State.BoardBoundsInches.bIsValid &&
            State.Models.IsEmpty() && State.PublicArmyRosters.IsEmpty() && State.MissionSummary.IsEmpty() &&
            State.Options.IsEmpty() && !State.Deployment && State.RequestId.IsEmpty() && !State.Error.IsEmpty();
    };
    TestTrue(TEXT("Wrong viewer leaves only verified B metadata and no handoff route"),
        NoSnapshot() && !Client->CanBeginPlayerHandoff() && Requests.Num() == 2 &&
        Views.PlayerGet(Requests, 0, false) && Views.PlayerGet(Requests, 1, true));
    Client->OpenExistingSession(Views.Endpoint, Views.Id);
    Client->Refresh();
    Access::ProjectionReply(Client.Get(), 401, DirectOpenDenied);
    TestTrue(TEXT("Explicit Refresh remains B-only after projection failure"),
        NoSnapshot() && Requests.Num() == 3 && Views.PlayerGet(Requests, 2, true) &&
        State.LastHttpStatus == 401 && State.Error.Contains(TEXT("authentication_required")) && Access::UsesPlayerBCredential(Client.Get()));
    Client->Refresh();
    Access::ProjectionReply(Client.Get(), 200, Views.ProjectionB.Replace(TEXT(R"("session_revision":29)"), TEXT(R"("session_revision":0)")));
    TestTrue(TEXT("A projection behind B's own metadata is rejected"),
        NoSnapshot() && Requests.Num() == 4 && Views.PlayerGet(Requests, 3, true));
    Client->Refresh();
    const FString WatchingA = Views.ProjectionA.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    Access::ProjectionReply(Client.Get(), 200, WatchingA);
    TestTrue(TEXT("B may see that A acts without receiving A's controls"),
        State.ViewerPlayerId == TEXT("player-b") && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        State.ProjectionVersion == 1 && State.Error.IsEmpty() && State.Options.IsEmpty() && !State.Deployment);
    Client->SubmitOption(TEXT("submit_parameterized_payload"));
    TestTrue(TEXT("A's option cannot trigger a command or fallback as B"),
        Requests.Num() == 5 && Views.PlayerGet(Requests, 4, true) && State.AcceptedActionCount == 0 &&
        Access::UsesPlayerBCredential(Client.Get()) && Access::PendingBody(Client.Get()).IsEmpty());
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpenGuardTest,
    "Warhammer.LiveCore.Unit.Open.PreservesCurrentOrUnknownSession", CreationFlags)
bool FLiveCoreOpenGuardTest::RunTest(const FString& Parameters)
{
    for (int32 Case = 0; Case < 7; ++Case)
    {
        int32 Requests = 0;
        const auto Client = FLiveCoreSession::Create();
        FLiveCoreSessionCreationTestAccess::BlockRequests(Client.Get(), Requests);
        auto& Value = FLiveCoreSessionCreationTestAccess::MutableState(Client.Get());
        Value.Error = TEXT("retained-diagnostic"); Value.RequestId = TEXT("retained-request"); Value.SessionRevision = 7;
        if (Case == 0) { Value.bBusy = true; }
        if (Case == 1) { Value.bUnknown = true; } // uncertain creation, without a command identity
        if (Case == 2) { Value.bHasSession = true; Value.SessionId = TEXT("session-current"); }
        if (Case == 3 || Case == 4) { FLiveCoreSessionCreationTestAccess::RetainPending(Client.Get()); }
        if (Case == 4) { Value.bUnknown = true; Value.bCanReconcile = true; }
        if (Case == 5) { Client->Shutdown(); }
        if (Case == 6) { FLiveCoreSessionCreationTestAccess::SetUnsentActiveRequest(Client.Get()); }
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), TEXT("session-other"));
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), TEXT("session-other"), TEXT("player-b"));
        TestEqual(TEXT("Busy, attached, pending, unknown or stopped clients send no reopen request"), Requests, 0);
        TestEqual(TEXT("Blocked open preserves the prior diagnostic"), Value.Error, FString(TEXT("retained-diagnostic")));
        TestEqual(TEXT("Blocked open preserves the offered or retained request identity"), Value.RequestId, FString(TEXT("retained-request")));
        TestEqual(TEXT("Blocked open preserves authoritative revision"), Value.SessionRevision, int64(7));
        if (Case == 3 || Case == 4)
        { TestTrue(TEXT("Exact retained command is not discarded to open another session"), FLiveCoreSessionCreationTestAccess::HasExactRetainedCommand(Client.Get())); }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnToStartGuardTest,
    "Warhammer.LiveCore.Unit.ReturnToStart.Guards", CreationFlags)
bool FLiveCoreReturnToStartGuardTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    const auto Block = [this](const TCHAR* Label, auto Change)
    {
        const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
        int32 Requests = 0;
        Access::BlockRequests(Client.Get(), Requests);
        Access::SeedAttachedPlayer(Client.Get());
        auto& View = Access::MutableState(Client.Get());
        const auto Binding = Client->ReturnToStartBinding();
        if (!TestTrue(TEXT("Start with an attached idle player"), Binding.IsSet())) { return; }
        Change(Client.Get(), View);
        const uint64 Before = Access::CurrentGeneration(Client.Get());
        const bool bRetained = Access::HasExactRetainedCommand(Client.Get());
        TestTrue(Label, !Client->ReturnToStartBinding() && !Client->ReturnToStart(*Binding) &&
            Access::CurrentGeneration(Client.Get()) == Before && Requests == 0 &&
            View.MissionSummary == TEXT("old-private-missions") &&
            (!bRetained || Access::HasExactRetainedCommand(Client.Get())));
    };
    Block(TEXT("Busy"), [](auto&, auto& V) { V.bBusy = true; });
    Block(TEXT("Active request"), [](auto& C, auto&) { Access::SetUnsentActiveRequest(C); });
    Block(TEXT("Unknown"), [](auto&, auto& V) { V.bUnknown = true; });
    Block(TEXT("Reconciliation available"), [](auto&, auto& V) { V.bCanReconcile = true; });
    Block(TEXT("Known refusal with retained bytes"), [](auto& C, auto&) { Access::RetainPending(C); });
    Block(TEXT("Uncertain command retains its exact bytes"), [](auto& C, auto& V)
        { Access::RetainPending(C); V.bUnknown = V.bCanReconcile = true; });
    Block(TEXT("Decline snapshot"), [](auto&, auto& V) { V.bDisplayDeclineSnapshot = true; });
    Block(TEXT("Private handoff"), [](auto&, auto& V) { V.bHandoffPending = true; });
    Block(TEXT("Wrong viewer"), [](auto&, auto& V) { V.ViewerPlayerId = TEXT("player-b"); });
    Block(TEXT("Missing ID"), [](auto&, auto& V) { V.SessionId.Reset(); });
    Block(TEXT("No delivery"), [](auto&, auto& V) { V.ProjectionVersion = 0; });
    Block(TEXT("Stale projection"), [](auto&, auto& V) { ++V.SessionRevision; });
    Block(TEXT("Failed refresh"), [](auto&, auto& V) { LiveCoreProtocol::InvalidateProjectionPresentation(V); });
    Block(TEXT("Incomplete final view"), [](auto& C, auto&) { Access::AwaitFinalMetadata(C); });
    Block(TEXT("Unpaired final metadata"), [](auto& C, auto&) { Access::AwaitFinalProjection(C); });
    Block(TEXT("Shutdown"), [](auto& C, auto&) { C.Shutdown(); });
    const auto Spectator = MakeShared<FLiveCoreSession>(TEXT("-DelayedSpectator -WarhammerCoreVersion=49.4.0"));
    Access::SeedAttachedPlayer(Spectator.Get());
    TestTrue(TEXT("Spectator has no player return or preset"), !Spectator->ReturnToStartBinding() &&
        !Spectator->ReturnToStart(Access::CurrentGeneration(Spectator.Get())) && !Spectator->CanCreateWarlords());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnToStartPrivacyTest,
    "Warhammer.LiveCore.Unit.ReturnToStart.PrivacyAndCreation", CreationFlags)
bool FLiveCoreReturnToStartPrivacyTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    FScopedOpenCredentials Credentials;
    for (const bool bFinal : {false, true})
    {
        TArray<FOpenRequestAttempt> Requests;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::HoldRequests(Client.Get(), Requests);
        FLiveCoreWarlordReview OldReview;
        const FString Endpoint = TEXT("http://127.0.0.1:8765");
        TestTrue(TEXT("Local preview before attachment"), OldReview.Begin(Client.Get(), Endpoint));
        Access::SeedAttachedPlayer(Client.Get());
        auto& View = Access::MutableState(Client.Get());
        if (bFinal)
        {
            Access::CompleteGame(Client.Get());
            ++View.FinalResult->ProjectionVersion;
            TestFalse(TEXT("A stale result is not a completed view"), Client->ReturnToStartBinding().IsSet());
            --View.FinalResult->ProjectionVersion;
        }
        const auto Binding = Client->ReturnToStartBinding();
        if (!TestTrue(TEXT("Active or completed player"), Binding.IsSet())) { return false; }
        int32 Changes = 0;
        Client->OnChanged.BindLambda([&]()
        {
            ++Changes;
            TestTrue(TEXT("Observers see a clean start form immediately"), Access::Detached(Client.Get()) &&
                View.Endpoint == Endpoint && !View.bHasSession && !View.bBusy && !View.bUnknown && !View.bCanReconcile &&
                !View.bHandoffPending && View.HandoffTargetPlayerId.IsEmpty() && View.ViewerPlayerId.IsEmpty() &&
                View.SessionId.IsEmpty() && View.Phase.IsEmpty() && View.RequestId.IsEmpty() && View.RequestType.IsEmpty() &&
                View.ProjectionRevision == -1 && View.SessionRevision == -1 && View.ProjectionVersion == 0 &&
                View.AcceptedActionCount == 0 && View.LastHttpStatus == 0 && !View.bLastCommandHasOutcome &&
                View.LastOutcomeCode.IsEmpty() && View.Error.IsEmpty() && View.RecordedCommandError.IsEmpty() &&
                View.TacticalCards.IsEmpty() && View.MissionSummary.IsEmpty() && !View.SaveOutcome &&
                !View.FinalResult && !View.PublicPoints && !View.BoardBoundsInches.bIsValid && View.Models.IsEmpty() &&
                View.Objectives.IsEmpty() && View.Terrain.IsEmpty() && View.Options.IsEmpty() &&
                !View.bHasPublicArmyRosters && View.PublicArmyRosters.IsEmpty() && !Warhammer::LiveCore::CanInspect(View));
        });
        TestTrue(TEXT("One local transition"), Client->ReturnToStart(*Binding) && Changes == 1);
        Client->OnChanged.Unbind();
        OldReview.Confirm();
        Client->Refresh(); Client->ReconcileUnknown(); Client->ContinuePlayerHandoff();
        TestTrue(TEXT("Retire old requests, actions and previews without HTTP"), Requests.IsEmpty() &&
            !Client->ReturnToStart(*Binding) && !Access::ReplyMatchesGeneration(Client.Get(), *Binding) &&
            !Client->CanBeginPlayerHandoff() && Client->CanCreateWarlords());
        Client->CreateAndStart(Endpoint);
        TestTrue(TEXT("Explicit ordinary Create begins fresh as A"), Requests.Num() == 1 &&
            Requests[0].Path == TEXT("/rules-catalog") && Requests[0].Verb == TEXT("GET") &&
            Requests[0].bAdministrator && !Requests[0].bMutation && View.ViewerPlayerId == TEXT("player-a"));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnToStartReopenTest,
    "Warhammer.LiveCore.Unit.ReturnToStart.ReopenBothPlayers", CreationFlags)
bool FLiveCoreReturnToStartReopenTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    FScopedOpenCredentials Credentials;
    FDirectOpenViews Views;
    if (!Views.Load(*this)) { return false; }
    TArray<FOpenRequestAttempt> Requests;
    const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
    Access::HoldRequests(Client.Get(), Requests);
    TOptional<uint64> First;
    for (const bool bAsB : {false, true, false})
    {
        Requests.Reset();
        const auto& View = Client->GetState();
        Client->OpenExistingSession(Views.Endpoint, Views.Id, bAsB ? TEXT("player-b") : TEXT("player-a"));
        if (!TestTrue(TEXT("Only the requested player's two reads"),
            Access::Respond(Client.Get(), 200, bAsB ? Views.MetadataB : Views.MetadataA) &&
            !Client->ReturnToStartBinding() &&
            Access::Respond(Client.Get(), 200, bAsB ? Views.ProjectionB : Views.ProjectionA) &&
            Requests.Num() == 2 && Views.PlayerGet(Requests, 0, false) && Views.PlayerGet(Requests, 1, true) &&
            (bAsB ? Access::UsesPlayerBCredential(Client.Get()) : Access::UsesPlayerACredential(Client.Get())) &&
            View.Deployment && View.SessionRevision == 29 && View.AcceptedActionCount == 0 && View.ProjectionVersion == 1))
        { return false; }
        const auto Binding = Client->ReturnToStartBinding();
        if (!TestTrue(TEXT("An unanswered offer permits a local return"), Binding.IsSet())) { return false; }
        if (First) { TestFalse(TEXT("An old button cannot leave a reopened game"), Client->ReturnToStart(*First)); }
        else { First = Binding; }
        TestTrue(TEXT("Drop the offer, keep the default profile and issue nothing"),
            Client->ReturnToStart(*Binding) && Requests.Num() == 2 && !View.Deployment && !View.bHasSession &&
            View.Endpoint == Views.Endpoint && Access::Detached(Client.Get()) && !Client->CanCreateWarlords());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHandoffClearAndGuardTest,
    "Warhammer.LiveCore.Unit.Handoff.ClearAndGuards", CreationFlags)
bool FLiveCoreHandoffClearAndGuardTest::RunTest(const FString& Parameters)
{
    for (int32 Case = 0; Case < 8; ++Case)
    {
        int32 Requests = 0; const auto Client = FLiveCoreSession::Create();
        FLiveCoreSessionCreationTestAccess::SeedPrivateDisplay(Client.Get());
        FLiveCoreSessionCreationTestAccess::BlockRequests(Client.Get(), Requests);
        auto& Value = FLiveCoreSessionCreationTestAccess::MutableState(Client.Get());
        if (Case == 0) { Value.bBusy = true; }
        if (Case == 1) { Value.bUnknown = true; }
        if (Case == 2) { FLiveCoreSessionCreationTestAccess::RetainPending(Client.Get()); }
        if (Case == 3) { Client->Shutdown(); }
        if (Case == 4) { Value.ProjectionVersion = 0; }
        if (Case == 5) { Value.ViewerPlayerId = TEXT("player-c"); }
        if (Case == 6) { Value.bHasSession = false; }
        if (Case == 7) { FLiveCoreSessionCreationTestAccess::SetUnsentActiveRequest(Client.Get()); }
        TestFalse(TEXT("Unsafe or unverified state cannot begin handoff"), Client->CanBeginPlayerHandoff());
        TestFalse(TEXT("Blocked handoff returns no transition"), Client->BeginPlayerHandoff());
        Client->ContinuePlayerHandoff();
        TestEqual(TEXT("Blocked handoff/Ready sends no request"), Requests, 0);
        TestEqual(TEXT("Blocked handoff retains prior private display rather than discarding command context"), Value.MissionSummary, FString(TEXT("old-private-missions")));
        if (Case == 2) { TestTrue(TEXT("Retained uncertain-command bytes survive blocked switching"), FLiveCoreSessionCreationTestAccess::HasExactRetainedCommand(Client.Get())); }
        Client->Shutdown();
    }
    int32 Requests = 0; const auto Client = FLiveCoreSession::Create();
    FLiveCoreSessionCreationTestAccess::SeedPrivateDisplay(Client.Get());
    FLiveCoreSessionCreationTestAccess::BlockRequests(Client.Get(), Requests);
    const uint64 OldGeneration = FLiveCoreSessionCreationTestAccess::CurrentGeneration(Client.Get());
    bool bChangedSawClearedState = false;
    Client->OnChanged.BindLambda([&]() { bChangedSawClearedState = DisplayClearedForHandoff(Client->GetState()); });
    TestTrue(TEXT("Verified idle player can begin handoff"), Client->CanBeginPlayerHandoff());
    TestTrue(TEXT("Begin performs local handoff transition"), Client->BeginPlayerHandoff());
    TestTrue(TEXT("Change notification exposes only the cleared privacy state"), bChangedSawClearedState);
    TestTrue(TEXT("Entire former player snapshot is cleared before Ready"), DisplayClearedForHandoff(Client->GetState()));
    TestEqual(TEXT("Only intended next development player is identified"), Client->GetState().HandoffTargetPlayerId, FString(TEXT("player-b")));
    TestTrue(TEXT("Old player/admin credentials are dropped"), FLiveCoreSessionCreationTestAccess::CredentialsCleared(Client.Get()));
    TestFalse(TEXT("Obsolete callback generation is rejected by actual HTTP completion gate"), FLiveCoreSessionCreationTestAccess::ReplyMatchesGeneration(Client.Get(), OldGeneration));
    TestTrue(TEXT("Current generation/request still matches completion gate"), FLiveCoreSessionCreationTestAccess::ReplyMatchesGeneration(Client.Get(), FLiveCoreSessionCreationTestAccess::CurrentGeneration(Client.Get())));
    Client->CreateAndStart(TEXT("http://127.0.0.1:8765")); Client->NewSession();
    Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), TEXT("session-other"));
    Client->Refresh(); Client->SubmitOption(TEXT("old-private-option")); Client->ReconcileUnknown();
    TestEqual(TEXT("Begin and all non-Ready actions during curtain send no request"), Requests, 0);
    TestTrue(TEXT("Blocked creation/open/refresh cannot restore prior viewer snapshot"), DisplayClearedForHandoff(Client->GetState()));
    Client->Shutdown(); return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHandoffRetryTest,
    "Warhammer.LiveCore.Unit.Handoff.ReadFailuresKeepPrivacy", CreationFlags)
bool FLiveCoreHandoffRetryTest::RunTest(const FString& Parameters)
{
    FScopedOpenCredentials Credentials;
    FString MetadataA, SessionId;
    if (!LoadActivePlayerMetadata(*this, MetadataA, SessionId)) { return false; }
    FString MetadataB = MetadataA.Replace(TEXT("player-a"), TEXT("player-b"));
    FString ProjectionA;
    const FString ProjectionPath = FPaths::Combine(FPaths::ProjectDir(),
        TEXT("tests/migration/fixtures/5f509724da25a2f6ded0c2739a8e7c84bdf59c91/wire/view_initial/playerA.json"));
    if (!FFileHelper::LoadFileToString(ProjectionA, *ProjectionPath)) { AddError(TEXT("Projection parser control is unavailable.")); return false; }
    Warhammer::Migration::E01::FReadError Error; TSharedPtr<FJsonObject> Projection;
    if (!Warhammer::Migration::E01::ParseObject(ProjectionA, Projection, Error)) { AddError(TEXT("Projection parser control is invalid.")); return false; }
    TSharedPtr<FJsonObject> SessionMetadata;
    if (!Warhammer::Migration::E01::ParseObject(MetadataB, SessionMetadata, Error)) { return false; }
    // Give the game a unique synthetic ID so the negative controls change only game_id.
    SessionMetadata->SetStringField(TEXT("game_id"), TEXT("handoff-only-game"));
    MetadataB.Reset();
    { const auto Writer = TJsonWriterFactory<>::Create(&MetadataB); FJsonSerializer::Serialize(SessionMetadata.ToSharedRef(), Writer); }
    LiveCoreProtocol::FMetadata Verified;
    FString ParseError;
    if (!LiveCoreProtocol::ReadExistingSession(MetadataB, SessionId, Verified, ParseError, TEXT("player-b")))
    { AddError(TEXT("Metadata control is invalid.")); return false; }
    Projection->GetObjectField(TEXT("projection"))->SetStringField(TEXT("game_id"), Verified.GameId);
    Projection->SetStringField(TEXT("session_id"), SessionId);
    Projection->SetStringField(TEXT("schema_version"), TEXT("session-projection-v10-viewer-identities"));
    Projection->GetObjectField(TEXT("projection"))->SetStringField(TEXT("projection_schema"), TEXT("game-view-v14-viewer-identities"));
    Projection->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"))->SetStringField(
        TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities"));
    ProjectionA.Reset();
    { const auto Writer = TJsonWriterFactory<>::Create(&ProjectionA); FJsonSerializer::Serialize(Projection.ToSharedRef(), Writer); }
    // These are synthetic callback controls, not a claim about live Core's private fields.
    const FString ProjectionB = ProjectionA.Replace(TEXT("player-a"), TEXT("player-b"));
    TArray<FOpenRequestAttempt> Attempts; const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
    FLiveCoreSessionCreationTestAccess::SeedPrivateDisplay(Client.Get());
    FLiveCoreSessionCreationTestAccess::MutableState(Client.Get()).SessionId = SessionId;
    FLiveCoreSessionCreationTestAccess::MutableState(Client.Get()).SessionRevision = 87;
    FLiveCoreSessionCreationTestAccess::MutableState(Client.Get()).ProjectionRevision = 87;
    FLiveCoreSessionCreationTestAccess::RecordAndBlockRequests(Client.Get(), Attempts);
    if (!TestTrue(TEXT("Seeded viewer begins privacy transition"), Client->BeginPlayerHandoff())) { return false; }
    FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_B_TOKEN"), TEXT(""));
    Client->ContinuePlayerHandoff();
    TestEqual(TEXT("Missing player-b credential causes zero HTTP; player-a/admin are no fallback"), Attempts.Num(), 0);
    TestTrue(TEXT("Missing credential keeps every prior private value absent"), DisplayClearedForHandoff(Client->GetState()));
    TestTrue(TEXT("Missing credential is named without its value"), Client->GetState().Error.Contains(TEXT("WH_CORE_PLAYER_B_TOKEN")));
    FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_B_TOKEN"), TEXT("synthetic-handoff-player-b"));
    const FString HttpError(TEXT("{\"schema_version\":\"error-envelope-v2-diagnostics\",\"error\":{\"code\":\"authentication_required\",\"message\":\"Authentication is required.\"}}"));
    Client->ContinuePlayerHandoff();
    TestTrue(TEXT("Ready retains only player-b credential"), FLiveCoreSessionCreationTestAccess::UsesPlayerBCredential(Client.Get()));
    FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), 401, HttpError, SessionId);
    TestTrue(TEXT("Real-shaped HTTP failure keeps privacy curtain retryable"), DisplayClearedForHandoff(Client->GetState()));
    TestTrue(TEXT("Actual status/code remains visible"), Client->GetState().Error.Contains(TEXT("HTTP 401")) && Client->GetState().Error.Contains(TEXT("authentication_required")));
    TestEqual(TEXT("Denied handoff retains its own status"), Client->GetState().LastHttpStatus, 401);
    FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_B_TOKEN"), TEXT(""));
    Attempts.Reset(); Client->ContinuePlayerHandoff();
    TestEqual(TEXT("A failed local retry cannot report the prior HTTP 401"), Client->GetState().LastHttpStatus, 0);
    TestEqual(TEXT("A failed local retry sent no reads"), Attempts.Num(), 0);
    TestTrue(TEXT("No credentials on retry keeps the curtain closed"), DisplayClearedForHandoff(Client->GetState()));
    FPlatformMisc::SetEnvironmentVar(TEXT("WH_CORE_PLAYER_B_TOKEN"), TEXT("synthetic-handoff-player-b"));
    Client->ContinuePlayerHandoff();
    FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), 200, MetadataA, SessionId);
    TestTrue(TEXT("Wrong-player metadata cannot publish any prior/new partial state"), DisplayClearedForHandoff(Client->GetState()));
    Attempts.Reset(); Client->ContinuePlayerHandoff();
    FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), 200, MetadataB, SessionId);
    TestTrue(TEXT("Metadata success does not uncover the screen before a validated projection"), DisplayClearedForHandoff(Client->GetState()));
    TestEqual(TEXT("Ready metadata/projection path is exactly two requests"), Attempts.Num(), 2);
    TestEqual(TEXT("A blocked projection request cannot report the metadata HTTP 200"), Client->GetState().LastHttpStatus, 0);
    FLiveCoreSessionCreationTestAccess::ProjectionReply(Client.Get(), 200, ProjectionA);
    TestTrue(TEXT("Wrong-player projection leaves the entire display cleared"), DisplayClearedForHandoff(Client->GetState()));
    Attempts.Reset(); Client->ContinuePlayerHandoff();
    FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), 200, MetadataB, SessionId);
    FLiveCoreSessionCreationTestAccess::ProjectionReply(Client.Get(), 200, ProjectionB.Replace(*Verified.GameId, TEXT("changed-game")));
    TestTrue(TEXT("Mismatched projection cannot release the curtain"), DisplayClearedForHandoff(Client->GetState()));
    Attempts.Reset(); Client->ContinuePlayerHandoff();
    FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), 200, MetadataB.Replace(*Verified.GameId, TEXT("changed-game")), SessionId);
    TestTrue(TEXT("Another game cannot release the curtain"), DisplayClearedForHandoff(Client->GetState()));
    TestEqual(TEXT("No projection fetch for mismatched game metadata"), Attempts.Num(), 1);
    Attempts.Reset(); Client->ContinuePlayerHandoff();
    FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), 200, MetadataB, SessionId);
    const FString RegressedB = ProjectionB.Replace(TEXT("\"session_revision\": 1"), TEXT("\"session_revision\": 0"));
    FLiveCoreSessionCreationTestAccess::ProjectionReply(Client.Get(), 200, RegressedB);
    TestTrue(TEXT("Projection cannot regress the new viewer's own metadata minimum"), DisplayClearedForHandoff(Client->GetState()));
    Attempts.Reset(); Client->ContinuePlayerHandoff();
    FLiveCoreSessionCreationTestAccess::ExistingReply(Client.Get(), 200, MetadataB, SessionId);
    FLiveCoreSessionCreationTestAccess::ProjectionReply(Client.Get(), 200, ProjectionB);
    TestFalse(TEXT("Validated current-player projection releases curtain"), Client->GetState().bHandoffPending);
    TestTrue(TEXT("Recovered snapshot is attached to exactly intended session/viewer"), Client->GetState().bHasSession && Client->GetState().SessionId == SessionId && Client->GetState().ViewerPlayerId == TEXT("player-b"));
    TestEqual(TEXT("Recovered view starts a fresh local count"), Client->GetState().AcceptedActionCount, 0);
    TestEqual(TEXT("Recovered view begins with one new projection delivery"), Client->GetState().ProjectionVersion, uint64(1));
    TestEqual(TEXT("New viewer counter is independent of the old viewer's87 events"), Client->GetState().SessionRevision, int64(1));
    TestTrue(TEXT("No former command receipt/error is replayed"), !Client->GetState().bLastCommandHasOutcome && Client->GetState().Error.IsEmpty());
    for (const auto& Attempt : Attempts)
    { TestTrue(TEXT("Ready uses only non-admin read attempts"), Attempt.Verb == TEXT("GET") && !Attempt.bMutation && !Attempt.bAdministrator); }
    Client->Shutdown(); return true;
}

namespace
{
const TCHAR* const InvalidDeploymentReply =
    TEXT("{\"schema_version\":\"error-envelope-v2-diagnostics\",\"error\":{\"code\":\"proposal_invalid\",\"message\":\"Submitted proposal was invalid.\"}}");

bool SeedDeployment(FAutomationTestBase& Test, FLiveCoreSession& Client, TArray<FOpenRequestAttempt>& Attempts, int32 Count)
{
    FLiveCoreSessionCreationTestAccess::RecordAndBlockRequests(Client, Attempts);
    auto& State = FLiveCoreSessionCreationTestAccess::MutableState(Client);
    State.SessionId = TEXT("session-test"); State.bHasSession = true;
    FLiveCoreSessionCreationTestAccess::ProjectionReply(Client, 200, LiveCoreDeploymentTest::Projection(Count));
    return Test.TestTrue(TEXT("Synthetic player projection offers a complete deployment"),
        State.Deployment.IsSet() && State.Deployment->Members.Num() == Count);
}

TArray<FLiveCoreDeploymentPose> DeploymentPoses(const FLiveCoreDeploymentRequest& Offer)
{
    TArray<FLiveCoreDeploymentPose> Poses;
    for (const auto& Member : Offer.Members)
    {
        Poses.Add(FLiveCoreDeploymentPose{Member.ModelId, FVector2D(20 + Poses.Num(), 10), 30.0 * Poses.Num()});
    }
    return Poses;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounterRetainedTest,
    "Warhammer.LiveCore.Unit.Fight.CounterRetained", CreationFlags)
bool FLiveCoreCounterRetainedTest::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    TArray<FOpenRequestAttempt> Attempts;
    const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
    Access::RecordAndBlockRequests(Client.Get(), Attempts);
    Access::SeedPrivateDisplay(Client.Get());
    auto& State = Access::MutableState(Client.Get());
    State.Options.Reset();
    State.RequestType = TEXT("submit_stratagem_target_proposal");
    State.DecisionPresentation = ELiveCoreDecisionPresentation::Counteroffensive;
    const auto Offer = MakeShared<FLiveCoreCounterOffer>(FLiveCoreCounterOffer{
        {State.SessionId, State.ViewerPlayerId, State.RequestId, State.SessionRevision, State.ProjectionVersion},
        TEXT("Alpha"), 2});
    State.Counteroffensive = Offer;
    const auto NewCore = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
    Access::RecordAndBlockRequests(NewCore.Get(), Attempts);
    Access::MutableState(NewCore.Get()) = State;
    TestFalse(TEXT("A stale 49.3 decline control cannot send a real 49.4 decision"), NewCore->DeclineStratagem(*Offer));
    TestTrue(TEXT("No 49.4 decline request"), Attempts.IsEmpty());
    if (!TestTrue(TEXT("Single diagnostic submission"), Client->DeclineStratagem(*Offer))) { return false; }
    const FString Original = Access::PendingBody(Client.Get());
    TestTrue(TEXT("Dispatch invalidates the offer"), !State.Counteroffensive && !Client->DeclineStratagem(*Offer));
    Access::CommandReply(Client.Get(), 400, TEXT(R"({"schema_version":"error-envelope-v2-diagnostics","error":{
        "code":"canonical_schema_invalid","message":"session command envelope failed canonical schema validation at $.submission."}})"));
    TestTrue(TEXT("Real error fields stay distinct from an accepted command"), State.bUnknown && !State.bCanReconcile &&
        !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
        State.LastHttpStatus == 400 && State.Error.Contains(TEXT("canonical_schema_invalid")) &&
        State.Error.Contains(TEXT("$.submission")) && !State.Status.Contains(TEXT("Movement")) &&
        State.AcceptedActionCount == 9 && State.SessionRevision == Offer->Revision);
    Client->Refresh();
    Client->ReconcileUnknown();
    TestTrue(TEXT("Retain original bytes without retry, handoff or another action"),
        !Client->BeginPlayerHandoff() && !Client->DeclineStratagem(*Offer) && !Original.IsEmpty() &&
        Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive) &&
        Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && Attempts[0].Verb == TEXT("POST"));
    Client->Shutdown();
    return true;
}

namespace LiveCoreCounterTest
{
FString Projection(FAutomationTestBase& Test, const FString& SessionId, const FString& GameId);
}

namespace LiveCoreHeroicTest
{
FString PaidProjection(FAutomationTestBase& Test, const FString& SessionId, const FString& GameId);
bool Single(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
bool ReadSingle(const TSharedPtr<FJsonObject>& Root, FLiveCoreState& State, const FString& Viewer,
    LiveCoreProtocol::ECoreProfile Profile);
}

enum class EPaidReaction494 : uint8 { Overwatch, Counter, IntoTheFray };

static bool CheckPaidStratagem494(FAutomationTestBase& Test, EPaidReaction494 Reaction)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    namespace Wire = Warhammer::Migration::E01;
    FString Legacy, Id;
    if (!LoadActivePlayerMetadata(Test, Legacy, Id)) { return false; }
    const bool bOverwatch = Reaction == EPaidReaction494::Overwatch;
    const bool bFray = Reaction == EPaidReaction494::IntoTheFray;
    const TCHAR* Viewer = bOverwatch ? TEXT("player-b") : TEXT("player-a");
    const TCHAR* Name = bFray ? TEXT("Into the Fray") : bOverwatch ? TEXT("Fire Overwatch") : TEXT("Counteroffensive");
    if (bOverwatch) { Legacy.ReplaceInline(TEXT("player-a"), Viewer); }
    FString Active = Legacy;
    Active.ReplaceInline(TEXT("49.3.0"), TEXT("49.4.0"));
    Active.ReplaceInline(TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"),
        TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    TSharedPtr<FJsonObject> Metadata;
    Wire::FReadError Error;
    if (!Test.TestTrue(TEXT("Synthetic player metadata"), Wire::ParseObject(Active, Metadata, Error))) { return false; }
    const FString Game = Metadata->GetStringField(TEXT("game_id"));
    const FString Projection = bFray ? LiveCoreHeroicTest::PaidProjection(Test, Id, Game) :
        bOverwatch ? LiveCoreOverwatchTest::Projection(Test, Id, Game) :
        LiveCoreCounterTest::Projection(Test, Id, Game);
    if (Projection.IsEmpty()) { return false; }

    FScopedOpenCredentials Credentials;
    enum class EReply { Transport, NoReceipt, DifferentGame, NoAdvance, Recorded, Rejected, Accepted };
    for (const auto Reply : {EReply::Transport, EReply::NoReceipt, EReply::DifferentGame, EReply::NoAdvance,
        EReply::Recorded, EReply::Rejected, EReply::Accepted})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, Viewer);
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, Projection);
        const auto& State = Client->GetState();
        FLiveCoreStratagemReview Review;
        const auto Begin = [&]() { return bFray ? Review.BeginIntoTheFray(State) : Review.Begin(State); };
        if (!Test.TestTrue(TEXT("The responder can review once without submitting"), Attempts.Num() == 2 && !Review.Confirm(*Client) &&
            Begin() && Review.Matches(State) && State.PublicPoints && (bOverwatch ? State.PublicPoints->CommandB == 1 : State.PublicPoints->CommandA == 2)))
        { return false; }
        Review.Cancel();
        Test.TestTrue(TEXT("Cancel spends nothing and sends nothing"), !Review.Confirm(*Client) && Attempts.Num() == 2 &&
            (bOverwatch ? State.PublicPoints->CommandB == 1 : State.PublicPoints->CommandA == 2) && State.CurrentDecline() && State.AcceptedActionCount == 0);
        const auto Previous = State.CurrentDecline();
        if (!Test.TestTrue(TEXT("Review before refresh"), Begin())) { return false; }
        Client->Refresh();
        Access::ProjectionReply(Client.Get(), 200, Projection);
        Test.TestTrue(TEXT("Even an unchanged refresh needs fresh review"), !Review.Confirm(*Client) &&
            State.CurrentDecline() != Previous && !Client->DeclineStratagem(*Previous) && Attempts.Num() == 3);
        Review.Cancel();
        if (Reply == EReply::Transport)
        {
            const auto Default = MakeShared<FLiveCoreSession>(TEXT(""));
            Access::RecordAndBlockRequests(Default.Get(), Attempts);
            Default->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, Viewer);
            Access::ExistingReply(Default.Get(), 200, Legacy, Id);
            Access::MutableState(Default.Get()) = State;
            Test.TestTrue(TEXT("Default client cannot submit the same 49.4 offer"), Begin() &&
                !Review.Confirm(*Default) && Attempts.Num() == 5);
            Default->Shutdown();
        }

        Attempts.Reset();
        const auto Offer = State.CurrentDecline();
        if (!Test.TestTrue(TEXT("One explicit confirmation"), Offer && Begin() && Review.Confirm(*Client)))
        { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Command;
        if (!Test.TestTrue(TEXT("One player command, no stale control"), Attempts.Num() == 1 &&
            Attempts[0].bMutation && !Attempts[0].bAdministrator && Attempts[0].Verb == TEXT("POST") &&
            Attempts[0].Path == TEXT("/sessions/") + Id + TEXT("/commands") && !Review.Confirm(*Client) &&
            !Begin() && !State.CurrentDecline() && !State.PublicPoints && !State.bDisplayDeclineSnapshot &&
            !Client->DeclineStratagem(*Offer) && !Client->BeginPlayerHandoff() &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.ExpectedSessionRevision == Offer->Revision && Command.RequestId &&
            Command.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive) &&
            Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"))->HasField(TEXT("proposal"))))
        { return false; }

        if (Reply == EReply::Transport) { Access::CommandReply(Client.Get(), 503, FString()); }
        else if (Reply == EReply::NoReceipt)
        {
            Access::CommandReply(Client.Get(), 422, TEXT(R"({"schema_version":"error-envelope-v2-diagnostics","error":{
                "code":"proposal_invalid","message":"Unbound test error."}})"));
            Test.TestTrue(TEXT("A bare HTTP error is not a receipt"), State.Error.Contains(TEXT("HTTP 422")) &&
                State.Error.Contains(TEXT("proposal_invalid")));
        }
        else
        {
            const bool bRejected = Reply == EReply::Recorded || Reply == EReply::Rejected;
            const int32 Revision = Reply == EReply::NoAdvance || Reply == EReply::Rejected ? static_cast<int32>(Offer->Revision) : 91;
            Metadata->SetNumberField(TEXT("session_revision"), Revision);
            Metadata->SetStringField(TEXT("game_id"), Reply == EReply::DifferentGame ? FString(TEXT("wrong-game")) : Game);
            FString Session;
            FJsonSerializer::Serialize(Metadata.ToSharedRef(), TJsonWriterFactory<>::Create(&Session));
            const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
            Access::CommandReply(Client.Get(), bRejected ? 422 : 200, FString::Printf(TEXT(R"({
                "schema_version":"session-command-outcome-v47-contract","operation":"submit_parameterized_decision",
                "command_id":"%s","accepted":%s,"committed":%s,"outcome_code":"%s","session":%s,
                "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"%s",
                    "event_cursor":"%s","projection_state_hash":"%s"},
                "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
            })"), *Command.CommandId, bRejected ? TEXT("false") : TEXT("true"),
                Reply == EReply::Rejected ? TEXT("false") : TEXT("true"),
                bRejected ? TEXT("proposal_invalid") : TEXT("command_committed"), *Session, Revision, Viewer, *Cursor,
                *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor));
            if (bRejected)
            {
                Client->Refresh();
                Client->ReconcileUnknown();
                Test.TestTrue(TEXT("Known rejection blocks replay, handoff and refresh"), State.bLastCommandHasOutcome &&
                    !State.bUnknown && !State.bCanReconcile && !State.bLastCommandAccepted &&
                    State.bLastCommandCommitted == (Reply == EReply::Recorded) && State.AcceptedActionCount == 0 &&
                    State.LastHttpStatus == 422 && State.Error.Contains(TEXT("proposal_invalid")) &&
                    State.Status.Contains(Name) && State.SessionRevision == Revision &&
                    !Client->BeginPlayerHandoff() && Attempts.Num() == 1 && !Begin());
                Client->Shutdown();
                continue;
            }
            if (Reply == EReply::Accepted)
            {
                Test.TestTrue(TEXT("Matching newer receipt retires use and requests the responder's projection"),
                    State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
                    State.SessionRevision == Revision && !State.PublicPoints && !State.CurrentDecline() &&
                    Access::PendingBody(Client.Get()).IsEmpty() && Attempts.Num() == 2 &&
                    Attempts.Last().Verb == TEXT("GET") && !Attempts.Last().bAdministrator &&
                    Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection"));
                Client->Shutdown();
                continue;
            }
            Test.TestTrue(TEXT("Unusable success shows HTTP 200 and a specific reason"), State.LastHttpStatus == 200 &&
                State.Error.Contains(TEXT("HTTP 200")) && State.Error.Contains(FString(Name) + TEXT(" receipt")));
        }
        Client->Refresh();
        Test.TestTrue(TEXT("No usable receipt keeps only reconciliation"), State.bUnknown && State.bCanReconcile &&
            !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.AcceptedActionCount == 0 &&
            State.SessionRevision == Offer->Revision && !State.CurrentDecline() && !Begin() &&
            !Client->BeginPlayerHandoff() && Attempts.Num() == 1);
        Client->ReconcileUnknown();
        Test.TestTrue(TEXT("Only explicit reconciliation repeats the original bytes"), Attempts.Num() == 2 &&
            Attempts[1].bMutation && !Attempts[1].bAdministrator && Attempts[1].Path == Attempts[0].Path &&
            Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
        Client->Shutdown();
    }
    return true;
}

namespace LiveCorePledgeTest
{
// Scoped synthetic player view. Keep the real flat request and proposal shapes,
// with unrelated geometry and catalogs reduced to the supported reader fields.
static FString Projection(const FString& SessionId, const FString& GameId)
{
    const FString Context = TEXT(R"(
        "game_id":"GAME","battle_round":1,"model_instance_id":"model-a",
        "source_rule_id":"gw-11e-faction-detachments-2026-27:detachment:emperors-children:coterie-of-the-conceited",
        "hook_id":"warhammer_40000_11th:emperors_children:coterie:pledges:start",
        "label":"Pledge enemy units destroyed this battle round")");
    const auto Pair = [](const FString& Row)
    {
        return Row.Replace(TEXT("@"), TEXT("a")) + TEXT(",") + Row.Replace(TEXT("@"), TEXT("b"));
    };
    const FString Models = Pair(TEXT(R"("model-@":{
        "entity_kind":"model","model_instance_id":"model-@","owner_player_id":"player-@",
        "unit_instance_id":"unit-@","rules_unit_instance_id":"unit-@","state":"placed",
        "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
        "pose":{"position":{"x_inches":4,"y_inches":5,"z_inches":0},"facing_degrees":0},
        "geometry":{"support_shape":{"kind":"circle","radius_inches":2,"length_inches":null,"width_inches":null,
        "center":{"x_inches":0,"y_inches":0},"rotation_degrees":0,"vertices":[]}}})"));
    const FString Cards = Pair(TEXT(R"("model-@":{
        "model_instance_id":"model-@","unit_instance_id":"unit-@","starting_wounds":16,"wounds_remaining":16,
        "visible_status":"visible","redaction":{"hidden":false,"reason":null},
        "datasheet_id":"000004077","model_profile_id":"000004077:fulgrim-epic-hero"})"));
    const FString Units = Pair(TEXT(R"("unit-@":{
        "unit_instance_id":"unit-@","owner_player_id":"player-@","model_instance_ids":["model-@"],
        "datasheet_id":"000004077","visible_status":"visible","redaction":{"hidden":false,"reason":null}})"));
    const FString Rosters = Pair(TEXT(R"({"army_id":"army-@","player_id":"player-@",
        "detachment_selection":{"faction_id":"emperors-children","detachment_ids":["coterie-of-the-conceited"]},
        "unit_selections":[{"unit_selection_id":"hero-@"}],"enhancement_assignments":[],
        "warlord_selection":{"unit_selection_id":"hero-@","model_index":1,
            "model_profile_id":"000004077:fulgrim-epic-hero","source_id":"roster-@"},
        "attachment_declarations":[],"dedicated_transport_manifests":[]})"));
    FString Wire = TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","session_id":"SESSION",
        "game_id":"GAME","session_revision":35,"visibility_role":"player","projection_state_hash":"HASH",
        "projection":{
            "projection_schema":"game-view-v14-viewer-identities","viewer_role":"player","viewer_player_id":"player-a",
            "game_id":"GAME","projection_state_hash":"HASH","current_setup_step":null,"stage":"battle",
            "current_battle_phase":"command","battle_round":1,"active_player_id":"player-a",
            "player_ids":["player-a","player-b"],"nested_interaction_requests":[],
            "battlefield_view":{"coordinate_space":"battlefield_inches_right_handed_z_up",
                "bounds":{"min_x_inches":0,"max_x_inches":44,"min_y_inches":0,"max_y_inches":60},
                "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{MODELS}},
                "interaction":{"request_id":"offer-a","selected_or_acting_entity_ids":["model-a"],
                    "legal_candidate_refs":[],"measurement_overlays":[],"path_overlays":[]}},
            "model_display_by_id":{CARDS},"unit_display_by_id":{UNITS},"public_army_rosters":[ROSTERS],
            "public_command_point_ledgers":[{"player_id":"player-a","command_points":0,"transactions":[]},
                {"player_id":"player-b","command_points":0,"transactions":[]}],
            "public_victory_point_ledgers":[{"player_id":"player-a","victory_points":0,"transactions":[]},
                {"player_id":"player-b","victory_points":0,"transactions":[]}],
            "public_secondary_mission_choices":[],
            "pending_proposal":{"actor_id":"player-a","request_id":"offer-a",
                "decision_type":"submit_faction_rule_battle_round_quantity",CONTEXT},
            "pending_decision":{"actor_id":"player-a","request_id":"offer-a",
                "schema_version":"decision-request-view-v6-viewer-identities","is_parameterized":true,
                "decision_type":"submit_faction_rule_battle_round_quantity","payload":{CONTEXT},
                "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
                    "payload":{"submission_kind":"parameterized"}}],
                "interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"parameterized",
                    "interaction_kind":"quantity_selection","proposal_kind":"battle_round_quantity",
                    "required_inputs":["quantity"],"selected_entity_ids":["model-a"],
                    "display_hints":{"confirm_label":"Confirm Quantity","decline_label":null},
                    "submission_variants":[{"proposal_schema_ref":"proposal-payload.schema.json#/$defs/battle_round_quantity",
                        "interaction_kind":"quantity_selection","required_inputs":["quantity"],
                        "variant_id":"battle_round_quantity","display_label":"Confirm Quantity"}],
                    "constraints":{"candidate_option_ids":["submit_parameterized_payload"],
                        "entity_kinds":[],"exact_model_count":null,"maximum_distance_in":null,"maximum_selections":null,
                        "may_enter_engagement_range":null,"minimum_enemy_distance_in":null,"minimum_selections":null,
                        "must_preserve_coherency":null,"placement_kinds":[],
                        "proposal_schema_ref":"proposal-payload.schema.json#/$defs/battle_round_quantity",
                        "submission_schema_ref":"parameterized-submission.schema.json"}}}}})");
    Wire.ReplaceInline(TEXT("MODELS"), *Models, ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("CARDS"), *Cards, ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("UNITS"), *Units, ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("ROSTERS"), *Rosters, ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("CONTEXT"), *Context, ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("HASH"), *FString::ChrN(64, TEXT('a')), ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("GAME"), *GameId, ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("SESSION"), *SessionId, ESearchCase::CaseSensitive);
    return Wire;
}

static bool Read(FLiveCoreState& State, const FString& Wire,
    LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::ECoreProfile::Core494,
    const FString& Viewer = TEXT("player-a"))
{
    State.bHasSession = true;
    State.SessionId = TEXT("session-test");
    FString Error;
    return LiveCoreProtocol::ReadProjection(Wire, State.SessionId, State, Error, Viewer, TEXT("game-test"),
        nullptr, nullptr, Profile);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePledgeOffer494Test,
    "Warhammer.LiveCore.Unit.Command.PledgeOffer494", CreationFlags)
bool FLiveCorePledgeOffer494Test::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    using LiveCorePledgeTest::Read;
    const FString Wire = LiveCorePledgeTest::Projection(TEXT("session-test"), TEXT("game-test"));
    FLiveCoreState State;
    FLiveCorePledgeReview Review;
    if (!TestTrue(TEXT("One current mandatory quantity, no finite fallback"),
        Read(State, Wire) && State.CoteriePledge && State.Options.IsEmpty() && CanReviewPledge(State) &&
        State.CoteriePledge->ModelId == TEXT("model-a") && State.CoteriePledge->UnitId == TEXT("unit-a") &&
        State.CoteriePledge->Round == 1 && Review.Begin(State, TEXT("1"))))
    { return false; }
    TestTrue(TEXT("Requires the explicit 49.4 profile"), Read(State, Wire, ECoreProfile::Core493) &&
        !State.CoteriePledge && !Review.Matches(State) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
    TestFalse(TEXT("An invalid profile cannot load a projection"), Read(State, Wire, ECoreProfile::Invalid));
    TestTrue(TEXT("A rejected projection cannot restore a pledge"), !State.CoteriePledge && !Review.Matches(State));
    const FString Waiting = Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    TestTrue(TEXT("B sees A acting but cannot pledge"), Read(State, Waiting, ECoreProfile::Core494, TEXT("player-b")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        !State.CoteriePledge && State.Options.IsEmpty() && !CanReviewPledge(State));

    const auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Wire.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Wire, ESearchCase::CaseSensitive) && Read(State, Changed) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !State.CoteriePledge && State.Options.IsEmpty() && !CanReviewPledge(State));
    };
    Block(TEXT(R"("is_parameterized":true)"), TEXT(R"("is_parameterized":false)"));
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("current_battle_phase":"command")"), TEXT(R"("current_battle_phase":"fight")"));
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":1.0)"));
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"));
    Block(TEXT(R"("nested_interaction_requests":[])"), TEXT(R"("nested_interaction_requests":[{}])"));
    Block(TEXT(R"("pending_proposal":{"actor_id":"player-a")"), TEXT(R"("pending_proposal":{"actor_id":"player-b")"));
    Block(TEXT(R"("pending_proposal":{"actor_id":"player-a","request_id":"offer-a")"),
        TEXT(R"("pending_proposal":{"actor_id":"player-a","request_id":"old")"));
    Block(TEXT(R"("payload":{"submission_kind":"parameterized")"), TEXT(R"("payload":{"submission_kind":"finite")"));
    Block(TEXT("submit_parameterized_payload"), TEXT("decline"));
    Block(TEXT("coterie:pledges:start"), TEXT("coterie:pledges:end"));
    Block(TEXT("detachment:emperors-children:"), TEXT("detachment:other:"));
    Block(TEXT("Pledge enemy units"), TEXT("Pledge friendly units"));
    Block(TEXT(R"("label":"Pledge)"), TEXT(R"("proposal_request":{},"label":"Pledge)"));
    Block(TEXT(R"("model_instance_id":"model-a","owner_player_id":"player-a")"),
        TEXT(R"("model_instance_id":"model-a","owner_player_id":"player-b")"));
    Block(TEXT(R"("selected_or_acting_entity_ids":["model-a"])"), TEXT(R"("selected_or_acting_entity_ids":[])"));
    Block(TEXT(R"("selected_entity_ids":["model-a"])"), TEXT(R"("selected_entity_ids":["model-b"])"));
    Block(TEXT(R"("interaction":{"request_id":"offer-a")"), TEXT(R"("interaction":{"request_id":"stale")"));
    Block(TEXT(R"("decline_label":null)"), TEXT(R"("decline_label":"Decline")"));
    Block(TEXT(R"("maximum_selections":null)"), TEXT(R"("maximum_selections":2)"));
    Block(TEXT(R"("required_inputs":["quantity"])"), TEXT(R"("required_inputs":["amount"])"));
    Block(TEXT(R"("variant_id":"battle_round_quantity")"), TEXT(R"("variant_id":"submit_faction_rule_battle_round_quantity")"));
    Block(TEXT("proposal-payload.schema.json"), TEXT("other.schema.json"));
    Block(TEXT(R"("warlord_selection":{"unit_selection_id":"hero-a")"),
        TEXT(R"("warlord_selection":{"unit_selection_id":"other")"));
    Block(TEXT(R"("wounds_remaining":16)"), TEXT(R"("wounds_remaining":15)"));
    Block(TEXT(R"("command_points":0)"), TEXT(R"("command_points":1)"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePledgeReview494Test,
    "Warhammer.LiveCore.Unit.Command.PledgeReview494", CreationFlags)
bool FLiveCorePledgeReview494Test::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    FLiveCorePledgeReview Review;
    FLiveCoreState State;
    const FString Wire = LiveCorePledgeTest::Projection(TEXT("session-test"), TEXT("game-test"));
    if (!TestTrue(TEXT("Initial view"), LiveCorePledgeTest::Read(State, Wire) && CanReviewPledge(State))) { return false; }
    for (const TCHAR* Invalid : {TEXT(""), TEXT(" 1"), TEXT("1 "), TEXT("+1"), TEXT("-1"), TEXT("0.0"), TEXT("1e1"),
        TEXT("1,000"), TEXT("1\n"), TEXT("\u0661"), TEXT("9007199254740992"), TEXT("00000000000000000"),
        TEXT("18446744073709551616")})
    {
        int64 Value = -1;
        TestTrue(TEXT("Reject malformed or out-of-range quantity without a review"),
            !ParsePledgeQuantity(Invalid, Value) && Value == -1 && !Review.Begin(State, Invalid) && !Review.Matches(State));
    }
    TestTrue(TEXT("Zero is an explicit pledge, not a decline"), Review.Begin(State, TEXT("0")) &&
        !Review.Begin(State, TEXT("1")) && Review.GetQuantity() == 0 && Review.Matches(State));
    Review.Cancel();
    TestTrue(TEXT("Cancel is local"), !Review.Matches(State) && State.AcceptedActionCount == 0 && CanReviewPledge(State));
    const auto Held = State.CoteriePledge;
    TestTrue(TEXT("Same revision, new delivery needs review"), Review.Begin(State, TEXT("01")) &&
        Review.GetQuantity() == 1 && LiveCorePledgeTest::Read(State, Wire) && State.CoteriePledge != Held &&
        Held->Revision == State.SessionRevision && !Review.Matches(State));
    Review.Cancel();
    if (!TestTrue(TEXT("Exact largest integer"), Review.Begin(State, TEXT("9007199254740991")) &&
        Review.GetQuantity() == 9007199254740991LL)) { return false; }
    const auto Stale = [&](const TCHAR* Label, auto Change)
    {
        FLiveCoreState Changed = State;
        Change(Changed);
        TestTrue(Label, !Review.Matches(Changed) && !CanReviewPledge(Changed));
    };
    Stale(TEXT("Different request"), [](auto& S) { S.RequestId = TEXT("Offer-a"); });
    Stale(TEXT("Different session"), [](auto& S) { S.SessionId = TEXT("other"); });
    Stale(TEXT("Different viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Stale(TEXT("Updated revision"), [](auto& S) { ++S.SessionRevision; });
    Stale(TEXT("Changed delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Stale(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    Stale(TEXT("Unknown"), [](auto& S) { S.bUnknown = true; });
    Stale(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Stale(TEXT("Conflicting options"), [](auto& S) { S.Options.AddDefaulted(); });
    Stale(TEXT("Missing board"), [](auto& S) { S.Models.Reset(); });
    Stale(TEXT("Lost roster"), [](auto& S) { S.PublicArmyRosters.Reset(); });
    Stale(TEXT("Changed ledger"), [](auto& S) { ++S.PublicPoints->Revision; });
    InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Retire controls on invalidation"), !State.CoteriePledge && !Review.Matches(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePledgeReceipt494Test,
    "Warhammer.LiveCore.Unit.Command.PledgeReceipt494", CreationFlags)
bool FLiveCorePledgeReceipt494Test::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    namespace Wire = Warhammer::Migration::E01;
    FString Legacy, Id;
    if (!LoadActivePlayerMetadata(*this, Legacy, Id)) { return false; }
    TSharedPtr<FJsonObject> Metadata;
    Wire::FReadError Error;
    if (!TestTrue(TEXT("Read synthetic metadata"), Wire::ParseObject(Legacy, Metadata, Error))) { return false; }
    Metadata->SetStringField(TEXT("server_contract_version"), TEXT("49.4.0"));
    Metadata->SetStringField(TEXT("engine_build_id"),
        TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    const auto Serialize = [&]()
    {
        FString Result;
        FJsonSerializer::Serialize(Metadata.ToSharedRef(), TJsonWriterFactory<>::Create(&Result));
        return Result;
    };
    const FString Active = Serialize();
    const FString Game = Metadata->GetStringField(TEXT("game_id"));
    const FString Projection = LiveCorePledgeTest::Projection(Id, Game);
    const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
    FScopedOpenCredentials Credentials;
    enum class EReply { Transport, BareError, WrongGame, NoAdvance, Recorded, Rejected, Accepted };
    for (const auto Reply : {EReply::Transport, EReply::BareError, EReply::WrongGame, EReply::NoAdvance,
        EReply::Recorded, EReply::Rejected, EReply::Accepted})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id);
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, Projection);
        const auto& State = Client->GetState();
        FLiveCorePledgeReview Review;
        if (!TestTrue(TEXT("Only review can authorize submission"), Attempts.Num() == 2 && !Review.Confirm(*Client) &&
            Review.Begin(State, TEXT("0")) && Review.Matches(State))) { return false; }
        Review.Cancel();
        TestTrue(TEXT("Cancel leaves the mandatory request unanswered"), !Review.Confirm(*Client) &&
            Attempts.Num() == 2 && State.AcceptedActionCount == 0 && Review.Begin(State, TEXT("1")));
        const auto Old = State.CoteriePledge;
        Client->Refresh();
        TestTrue(TEXT("Refresh retires the offer immediately"), !State.CoteriePledge && !Review.Matches(State));
        Access::ProjectionReply(Client.Get(), 200, Projection);
        TestTrue(TEXT("A repeat delivery cannot reuse confirmation"),
            State.CoteriePledge != Old && !Review.Confirm(*Client) && Attempts.Num() == 3);
        if (Reply == EReply::Transport)
        {
            const auto Default = MakeShared<FLiveCoreSession>(TEXT(""));
            Access::RecordAndBlockRequests(Default.Get(), Attempts);
            Default->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id);
            Access::ExistingReply(Default.Get(), 200, Legacy, Id);
            Access::MutableState(Default.Get()) = State;
            TestTrue(TEXT("Even an injected offer cannot travel through 49.3"), Review.Begin(State, TEXT("1")) &&
                !Review.Confirm(*Default) && Attempts.Num() == 5);
            Default->Shutdown();
        }

        Attempts.Reset();
        const auto Offer = State.CoteriePledge;
        const int64 Quantity = Reply == EReply::Transport ? 9007199254740991LL : Reply == EReply::BareError ? 0 : 1;
        if (!TestTrue(TEXT("One explicit confirmation"), Offer && Review.Begin(State, LexToString(Quantity)) &&
            Review.Confirm(*Client))) { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Command;
        if (!TestTrue(TEXT("One authenticated player POST with the original request and revision"),
            Attempts.Num() == 1 && Attempts[0].Verb == TEXT("POST") && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            Attempts[0].Path == TEXT("/sessions/") + Id + TEXT("/commands") && !State.CoteriePledge &&
            !Client->BeginPlayerHandoff() && !Review.Confirm(*Client) && !Review.Begin(State, TEXT("2")) &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.ExpectedSessionRevision == Offer->Revision && Command.RequestId &&
            Command.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive) &&
            Command.SessionId == Id && Command.SubmissionKind == TEXT("parameterized_payload"))) { return false; }
        const auto Payload = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        int64 Encoded = -1;
        TestTrue(TEXT("Full submission kind and exact integer token only"), Payload->Values.Num() == 2 &&
            Payload->GetStringField(TEXT("submission_kind")).Equals(TEXT("submit_faction_rule_battle_round_quantity"),
                ESearchCase::CaseSensitive) &&
            Wire::ReadExactRevision(Payload->TryGetField(TEXT("quantity")), Encoded, Error) && Encoded == Quantity);

        const bool bRejected = Reply == EReply::Rejected || Reply == EReply::Recorded;
        const int32 Revision = Reply == EReply::NoAdvance || Reply == EReply::Rejected ? 35 : 43;
        Metadata->SetStringField(TEXT("game_id"), Reply == EReply::WrongGame ? FString(TEXT("other")) : Game);
        Metadata->SetNumberField(TEXT("session_revision"), Revision);
        const FString Receipt = FString::Printf(TEXT(R"({
            "schema_version":"session-command-outcome-v47-contract","operation":"submit_parameterized_decision",
            "command_id":"%s","accepted":%s,"committed":%s,"outcome_code":"%s","session":%s,
            "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"player-a",
                "event_cursor":"%s","projection_state_hash":"%s"},
            "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
        })"), *Command.CommandId, bRejected ? TEXT("false") : TEXT("true"),
            Reply == EReply::Rejected ? TEXT("false") : TEXT("true"),
            bRejected ? TEXT("proposal_invalid") : TEXT("command_committed"), *Serialize(), Revision, *Cursor,
            *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor);
        if (Reply == EReply::Transport) { Access::CommandReply(Client.Get(), 503, FString()); }
        else if (Reply == EReply::BareError)
        {
            Access::CommandReply(Client.Get(), 422, TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
                "error":{"code":"proposal_invalid","message":"Unbound test error."}})"));
            TestTrue(TEXT("Show the bare 422"), State.Error.Contains(TEXT("HTTP 422")) &&
                State.Error.Contains(TEXT("proposal_invalid")));
        }
        else { Access::CommandReply(Client.Get(), bRejected ? 422 : 200, Receipt); }

        if (bRejected)
        {
            Client->Refresh();
            Client->ReconcileUnknown();
            TestTrue(TEXT("Known rejection cannot replay or hand off"), State.bLastCommandHasOutcome &&
                !State.bLastCommandAccepted && State.bLastCommandCommitted == (Reply == EReply::Recorded) &&
                !State.bUnknown && !State.bCanReconcile && State.LastHttpStatus == 422 && !State.CoteriePledge &&
                State.Status.Contains(TEXT("Coterie pledge")) && State.Error.Contains(TEXT("proposal_invalid")) &&
                State.SessionRevision == Revision && State.AcceptedActionCount == 0 &&
                !Client->BeginPlayerHandoff() && Attempts.Num() == 1);
        }
        else
        {
            if (Reply != EReply::Accepted)
            {
                Client->Refresh();
                TestTrue(TEXT("Uncertain completion retains the command and blocks other actions"),
                    State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && !State.CoteriePledge &&
                    State.AcceptedActionCount == 0 && State.SessionRevision == Offer->Revision &&
                    !Client->BeginPlayerHandoff() && Attempts.Num() == 1);
                Client->ReconcileUnknown();
                TestTrue(TEXT("Only explicit reconciliation sends the exact original bytes"),
                    Attempts.Num() == 2 && Attempts[1].bMutation && !Attempts[1].bAdministrator &&
                    Attempts[1].Path == Attempts[0].Path &&
                    Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
                if (Reply != EReply::Transport) { Client->Shutdown(); continue; }
                Access::CommandReply(Client.Get(), 200, Receipt);
            }
            TestTrue(TEXT("Accept once and request a fresh projection for A"),
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
                !State.bUnknown && !State.bCanReconcile && State.SessionRevision == Revision &&
                State.ProjectionRevision == Offer->Revision && !State.CoteriePledge &&
                Access::PendingBody(Client.Get()).IsEmpty() && Attempts.Num() == (Reply == EReply::Transport ? 3 : 2) &&
                Attempts.Last().Verb == TEXT("GET") && !Attempts.Last().bAdministrator &&
                Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection"));
        }
        Client->Shutdown();
    }
    return true;
}

namespace LiveCorePunishmentTest
{
// Reuse the synthetic two-Warlord projection up to the pending request.
static FString Projection(bool bNullKind = false)
{
    FString Wire = LiveCorePledgeTest::Projection(TEXT("session-test"), TEXT("game-test"));
    const int32 Cut = Wire.Find(TEXT(R"("pending_proposal":)"), ESearchCase::CaseSensitive);
    if (Cut == INDEX_NONE) { return {}; }
    Wire.LeftInline(Cut);
    Wire.ReplaceInline(TEXT("army-"), TEXT("court-"), ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("unit-a"), TEXT("court-a:fulgrim"), ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("unit-b"), TEXT("court-b:fulgrim"), ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("hero-a"), TEXT("fulgrim"), ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("hero-b"), TEXT("fulgrim"), ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT(R"("model_instance_ids":[)"), TEXT(R"("unit_display_name":"Fulgrim","model_instance_ids":[)"));
    Wire.ReplaceInline(TEXT(R"("command_points":0)"), TEXT(R"("command_points":1)"));
    Wire.ReplaceInline(TEXT(R"("selected_or_acting_entity_ids":["model-a"])"), TEXT(R"("selected_or_acting_entity_ids":[])"));
    const FString Context = TEXT(R"(
        "game_id":"game-test","choice_kind":"punishment_condemnation","player_id":"player-a",
        "primary_mission_id":"primary-punishment","source_descriptor_id":"punishment-condemn-enemy-units",
        "source_rule_id":"gw-11e-warhammer-event-companion-v1-4-2026-12:primary-choice-rule:punishment-condemn-enemy-units",
        "battle_round":1,"phase":"command","subject_id":null,"source_action_id":null,
        "legal_target_ids":["court-b:fulgrim"],"used_fallback_candidates":true,
        "evidence_ids":["objective-control:round-01:player-a:command:turn_start",
            "primary-rules-unit-turn-start:game-test:round-01:player-a","primary-turn-start:game-test:round-01:player-a"])");
    Wire += TEXT(R"(
        "mission_setup":{"mission_pack_id":"11e-warhammer-event-companion-2026-12",
            "source_id":"gw-11e-warhammer-event-companion-v1-4-2026-12","source_version":"1.4",
            "primary_mission_assignments":[
                {"player_id":"player-a","force_disposition_id":"purge-the-foe","primary_mission_id":"primary-punishment"},
                {"player_id":"player-b","force_disposition_id":"disruption","primary_mission_id":"primary-delaying-action"}]},
        "pending_proposal":null,
        "pending_decision":{"actor_id":"player-a","request_id":"offer-a",
            "schema_version":"decision-request-view-v6-viewer-identities","is_parameterized":false,
            "decision_type":"select_primary_mission_choice","payload":{CONTEXT,"selected_target_ids":[]},
            "options":[{"option_id":"OPTION","label":"Select court-b:fulgrim",
                "payload":{CONTEXT,"selected_target_ids":["court-b:fulgrim"]}}],
            "interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"finite",
                "interaction_kind":"finite_option_list","proposal_kind":null,
                "required_inputs":["selected_option"],"selected_entity_ids":[],
                "display_hints":{"confirm_label":"Confirm Option","decline_label":null},
                "submission_variants":[{"proposal_schema_ref":null,"interaction_kind":"finite_option_list",
                    "required_inputs":["selected_option"],"variant_id":"finite_option","display_label":"Confirm Option"}],
                "constraints":{"candidate_option_ids":["OPTION"],"entity_kinds":[],"exact_model_count":null,
                    "maximum_distance_in":null,"maximum_selections":1,"may_enter_engagement_range":null,
                    "minimum_enemy_distance_in":null,"minimum_selections":1,"must_preserve_coherency":null,
                    "placement_kinds":[],"proposal_schema_ref":null,"submission_schema_ref":"finite-submission.schema.json"}}}}})");
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('b'));
    const FString Option = TEXT("primary-mission-choice:") + FString::ChrN(64, TEXT('c'));
    Wire.ReplaceInline(TEXT("offer-a"), *Request, ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT("OPTION"), *Option, ESearchCase::CaseSensitive);
    if (bNullKind)
    {
        Wire.ReplaceInline(TEXT(R"({CONTEXT,"selected_target_ids":[]})"), TEXT(R"({"choice_kind":null})"));
        Wire.ReplaceInline(TEXT(R"({CONTEXT,"selected_target_ids":["court-b:fulgrim"]})"), TEXT(R"({"choice_kind":null})"));
    }
    Wire.ReplaceInline(TEXT("CONTEXT"), *Context, ESearchCase::CaseSensitive);
    return Wire;
}
}

namespace LiveCoreAbilityModesTest
{
// Synthetic viewer projection. Keep the Command opportunity hints, including
// the generic Decline hint. No such finite option has actually been issued.
static FString Projection(bool bShort = false, bool bOtherHook = false)
{
    FString Wire = LiveCorePunishmentTest::Projection();
    const int32 Start = Wire.Find(TEXT(R"("pending_decision":)"), ESearchCase::CaseSensitive);
    const int32 End = Wire.Find(TEXT(R"("interaction":{"schema_version":)"), ESearchCase::CaseSensitive);
    if (Start == INDEX_NONE || End <= Start) { return {}; }
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('b'));
    const FString Common = TEXT(R"("game_id":"game-test","battle_round":1,"phase":"command",
        "active_player_id":"player-a","player_id":"player-b","submission_kind":"catalog_command_phase_ability_mode",
        "hook_id":"catalog-ir:command-phase-ability-mode","source_model_instance_id":"model-b",
        "source_unit_instance_id":"court-b:fulgrim","source_rules_unit_instance_id":"court-b:fulgrim",
        "catalog_record_id":"record-5","source_rule_id":"rule-5","clause_id":"clause-1","source_rule_ir_hash":"HASH")");
    FString Context = bOtherHook ? FString(TEXT(R"("hook_id":"unrelated")")) :
        Common + TEXT(R"(,"actor_may_be_non_active":true,"available_mode_source_rule_ids":)") +
        (bShort ? TEXT(R"(["rule-7","rule-8"])") : TEXT(R"(["rule-7","rule-8","rule-9"])"));
    const TCHAR* Labels[] = {TEXT("Beguiling Form"), TEXT("Daemonic Speed"), TEXT("Enthralling Hypnosis (Aura)")};
    const TCHAR* Semantic[] = {TEXT("defensive_hit_roll_modifier"), TEXT("fights_first"), TEXT("fall_back_leadership_denial_aura")};
    TArray<FString> Options, Ids;
    for (int32 I = 0; I < (bShort ? 2 : 3); ++I)
    {
        const FString Id = FString::Printf(TEXT("\"issued-%d\""), 7 + I);
        const FString Choice = bOtherHook ? Context : Common + FString::Printf(TEXT(R"(,"selected_mode_source_rule_id":"rule-%d",
            "selected_mode_name":"%s","selected_mode_semantic":"%s")"), 7 + I, Labels[I], Semantic[I]);
        Options.Add(FString::Printf(TEXT(R"({"option_id":%s,"label":"%s","payload":{%s}})"), *Id, Labels[I], *Choice));
        Ids.Add(Id);
    }
    FString Interaction = Wire.Mid(End);
    Interaction.ReplaceInline(TEXT("finite_option_list"), TEXT("opportunity_window"));
    Interaction.ReplaceInline(TEXT("Confirm Option"), TEXT("Resolve Opportunity"));
    Interaction.ReplaceInline(TEXT(R"("decline_label":null)"), TEXT(R"("decline_label":"Decline")"));
    const FString OldId = TEXT("\"primary-mission-choice:") + FString::ChrN(64, TEXT('c')) + TEXT("\"");
    Interaction.ReplaceInline(*OldId, *FString::Join(Ids, TEXT(",")));
    Wire = Wire.Left(Start) + FString::Printf(TEXT(R"("pending_decision":{"request_id":"%s","actor_id":"player-b",
        "schema_version":"decision-request-view-v6-viewer-identities","is_parameterized":false,
        "decision_type":"select_faction_rule_command_phase_start_option","payload":{%s},"options":[%s],)"),
        *Request, *Context, *FString::Join(Options, TEXT(","))) + Interaction;
    Wire.ReplaceInline(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    Wire.ReplaceInline(TEXT("HASH"), *FString::ChrN(64, TEXT('f')), ESearchCase::CaseSensitive);
    return Wire;
}

static FString OffBoard(const FString& Wire, const TCHAR* State, const TCHAR* Reserve, const TCHAR* Transport)
{
    const int32 Start = Wire.Find(TEXT(R"("state":"placed")"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    const int32 End = Wire.Find(TEXT(R"("geometry":)"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (Start == INDEX_NONE || End <= Start) { return {}; }
    return Wire.Left(Start) + FString::Printf(TEXT(R"("state":"%s","pose":null,
        "state_context":{"reserve_kind":%s,"transport_unit_instance_id":%s},)"), State, Reserve, Transport) + Wire.Mid(End);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAbilityModesOffer494Test,
    "Warhammer.LiveCore.Unit.Command.AbilityModesOffer494", CreationFlags)
bool FLiveCoreAbilityModesOffer494Test::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    using LiveCorePledgeTest::Read;
    using LiveCoreAbilityModesTest::Projection;
    constexpr auto B = TEXT("player-b");
    FLiveCoreState State;
    const FString Wire = Projection();
    if (!TestTrue(TEXT("B chooses for their Warlord during A's turn"), Read(State, Wire, ECoreProfile::Core494, B) &&
        State.CurrentAbilityModes() && !State.CurrentPunishment() && State.Options.Num() == 3 &&
        State.AbilityModes->Summary == TEXT("Your Warlord   /   Fulgrim\nUnit   /   court-b:fulgrim\n\n")
            TEXT("Choose one mode during your opponent's Command phase. Submit now sends it immediately.") &&
        State.AbilityModes->Choices[0].Description == TEXT("Defensive Hit roll modifier") &&
        State.AbilityModes->Choices[1].Description == TEXT("Fights First") &&
        State.AbilityModes->Choices[2].Description == TEXT("Fall Back Leadership test aura") &&
        State.FiniteOptionLabel(1) == TEXT("Daemonic Speed") && State.FiniteOptionLabel(3).IsEmpty() &&
        !State.HasAvailableOption(TEXT("decline")))) { return false; }
    const auto Previous = State.AbilityModes;
    TestTrue(TEXT("Another delivery of the same request"), Read(State, Wire, ECoreProfile::Core494, B) &&
        State.CurrentAbilityModes() && State.AbilityModes != Previous);
    State.AbilityModes = Previous;
    TestTrue(TEXT("Stale delivery loses all captions"), !State.CurrentAbilityModes() &&
        State.FiniteOptionLabel(1).IsEmpty() && !State.HasAvailableOption(TEXT("issued-8")));
    InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Refresh clears the source"), !State.AbilityModes && State.Options.IsEmpty());
    const FString Waiting = Wire.Replace(TEXT(R"("viewer_player_id":"player-b")"), TEXT(R"("viewer_player_id":"player-a")"));
    TestTrue(TEXT("A waits without B's choices"), Read(State, Waiting) && !State.AbilityModes && State.Options.IsEmpty() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    const auto Generic = [&]() { return !State.AbilityModes && State.Options.Num() == 3 &&
        !State.Options[1].bRequiresAbilityModes && State.FiniteOptionLabel(1) == TEXT("Daemonic Speed"); };
    TestTrue(TEXT("Default profile unchanged"), Read(State, Wire, ECoreProfile::Core493, B) && Generic());
    TestTrue(TEXT("Names cannot identify a hook"), Read(State, Projection(false, true), ECoreProfile::Core494, B) && Generic());
    const FString Army = TEXT("Court B + ") + FString::ChrN(257, TEXT('x'));
    const FString Model = Army + TEXT(":fulgrim:000004077:fulgrim-epic-hero:001");
    const FString Speed = TEXT("catalog-ir:command-phase-ability-mode:") + Model + TEXT(":000004077:daemonic-speed");
    const FString Custom = Wire.Replace(TEXT("court-b"), *Army).Replace(TEXT("model-b"), *Model)
        .Replace(TEXT("issued-8"), *Speed).Replace(TEXT("coterie-of-the-conceited"), TEXT("other-detachment"))
        .Replace(TEXT(R"("command_points":1)"), TEXT(R"("command_points":0)"));
    TestTrue(TEXT("Issued identities preserve spaces, punctuation and long army names regardless of CP"),
        Read(State, Custom, ECoreProfile::Core494, B) && State.CurrentAbilityModes() &&
        State.AbilityModes->ModelId.Equals(Model, ESearchCase::CaseSensitive) && State.HasAvailableOption(Speed) &&
        State.AbilityModes->Summary.StartsWith(TEXT("Your Warlord")));
    using LiveCoreAbilityModesTest::OffBoard;
    const auto CanChooseOffBoard = [&](const FString& View)
    {
        return Read(State, View, ECoreProfile::Core494, B) && State.CurrentAbilityModes() &&
            !State.AbilityModes->bPlaced && State.HasAvailableOption(TEXT("issued-8"));
    };
    TestTrue(TEXT("Source in reserves"), CanChooseOffBoard(OffBoard(Wire, TEXT("reserves"), TEXT("\"deep_strike\""), TEXT("null"))));
    TestTrue(TEXT("Embarked source"), CanChooseOffBoard(OffBoard(Wire, TEXT("embarked"), TEXT("null"), TEXT("\"transport\""))));
    TestTrue(TEXT("Embarked after arrival"), CanChooseOffBoard(
        OffBoard(Wire, TEXT("embarked"), TEXT("\"strategic_reserves\""), TEXT("\"transport\""))));
    const FString Other = Projection(true).Replace(TEXT("player-a"), TEXT("swap"))
        .Replace(TEXT("player-b"), TEXT("player-a")).Replace(TEXT("swap"), TEXT("player-b"))
        .Replace(TEXT("Daemonic Speed"), TEXT("Quick Strike")).Replace(TEXT("court-b:fulgrim"), TEXT("component"))
        .Replace(TEXT(R"("rules_unit_instance_id":"component")"), TEXT(R"("rules_unit_instance_id":"formation")"))
        .Replace(TEXT(R"("source_rules_unit_instance_id":"component")"), TEXT(R"("source_rules_unit_instance_id":"formation")"))
        .Replace(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":3)"));
    TestTrue(TEXT("Two modes, different actor, round and attached component"), Read(State, Other) &&
        State.CurrentAbilityModes() && State.Options.Num() == 2 && State.AbilityModes->Round == 3 &&
        State.AbilityModes->RulesUnitId == TEXT("formation") && State.AbilityModes->UnitId == TEXT("component") &&
        State.AbilityModes->Summary.StartsWith(TEXT("Your unit")) &&
        State.AbilityModes->Choices[1].Description == TEXT("Fights First") && State.FiniteOptionLabel(1) == TEXT("Quick Strike"));
    const FString Component = OffBoard(Other, TEXT("undeployed"), TEXT("null"), TEXT("null"));
    TestTrue(TEXT("Undeployed component without a reserve root"), Read(State, Component) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedAbilityModes && State.Options.IsEmpty());
    const FString Attached = Component.Replace(TEXT(R"("models_by_id":{)"), TEXT(R"("models_by_id":{
        "root":{"entity_kind":"model","model_instance_id":"root","owner_player_id":"player-a",
            "unit_instance_id":"formation","rules_unit_instance_id":"formation","state":"reserves","pose":null,
            "state_context":{"reserve_kind":"reserves","transport_unit_instance_id":null}},)"));
    TestTrue(TEXT("Reserve status belongs to the rules unit"), Read(State, Attached) &&
        State.CurrentAbilityModes() && !State.AbilityModes->bPlaced && State.HasAvailableOption(TEXT("issued-8")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAbilityModesInvalid494Test,
    "Warhammer.LiveCore.Unit.Command.AbilityModesInvalid494", CreationFlags)
bool FLiveCoreAbilityModesInvalid494Test::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    FLiveCoreState State;
    const FString Wire = LiveCoreAbilityModesTest::Projection();
    const auto Unsupported = [&](const FString& Changed)
    {
        return LiveCorePledgeTest::Read(State, Changed, ECoreProfile::Core494, TEXT("player-b")) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedAbilityModes &&
            State.Options.IsEmpty() && !State.AbilityModes && State.FiniteOptionLabel(1).IsEmpty();
    };
    const auto Block = [&](const TCHAR* Before, const TCHAR* After, bool bLast = false)
    {
        const int32 At = Wire.Find(Before, ESearchCase::CaseSensitive, bLast ? ESearchDir::FromEnd : ESearchDir::FromStart);
        if (!TestTrue(Before, At != INDEX_NONE)) { return; }
        TestTrue(Before, Unsupported(Wire.Left(At) + After + Wire.Mid(At + FCString::Strlen(Before))));
    };
    const FString Other = LiveCoreAbilityModesTest::Projection(false, true);
    TestTrue(TEXT("Only a mode name field remains in the options"), Unsupported(Other.Replace(
        TEXT(R"("label":"Daemonic Speed","payload":{"hook_id":"unrelated")"),
        TEXT(R"("label":"Daemonic Speed","payload":{"selected_mode_name":"Daemonic Speed")"))));
    TestTrue(TEXT("Only a candidate ID identifies a mode"), Unsupported(Other.Replace(
        TEXT(R"("candidate_option_ids":["issued-7")"),
        TEXT(R"("candidate_option_ids":["catalog-ir:command-phase-ability-mode:model-b:ability")"))));
    TestTrue(TEXT("Both ID copies name the wrong physical model"), Unsupported(Wire.Replace(
        TEXT("issued-8"), TEXT("catalog-ir:command-phase-ability-mode:model-a:ability"))));
    TestTrue(TEXT("A literal catalog ID needs an ability"), Unsupported(Wire.Replace(
        TEXT("issued-8"), TEXT("catalog-ir:command-phase-ability-mode:model-b:"))));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"reserves")"), true);
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"embarked")"), true);
    Block(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"transport")"), true);
    using LiveCoreAbilityModesTest::OffBoard;
    TestTrue(TEXT("Reserve kind missing"), Unsupported(OffBoard(Wire, TEXT("reserves"), TEXT("null"), TEXT("null"))));
    TestTrue(TEXT("Transport missing"), Unsupported(OffBoard(Wire, TEXT("embarked"), TEXT("null"), TEXT("null"))));
    Block(TEXT("select_faction_rule_command_phase_start_option"), TEXT("other_type"));
    Block(TEXT("catalog-ir:command-phase-ability-mode"), TEXT("other_hook"));
    Block(TEXT("catalog_command_phase_ability_mode"), TEXT("other_submission"), true);
    Block(TEXT(R"("actor_may_be_non_active":true)"), TEXT(R"("actor_may_be_non_active":false)"));
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("current_battle_phase":"command")"), TEXT(R"("current_battle_phase":"fight")"));
    Block(TEXT(R"("phase":"command")"), TEXT(R"("phase":"fight")"), true);
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"), true);
    Block(TEXT("game-test"), TEXT("game-other"), true);
    Block(TEXT("record-5"), TEXT("record-6"), true);
    Block(TEXT("clause-1"), TEXT("clause-2"), true);
    Block(TEXT("rule-5"), TEXT("rule-6"), true);
    Block(TEXT(R"("source_rule_ir_hash":"f)"), TEXT(R"("source_rule_ir_hash":"z)"));
    Block(TEXT(R"("source_model_instance_id":"model-b")"), TEXT(R"("source_model_instance_id":"model-a")"));
    Block(TEXT(R"("rules_unit_instance_id":"court-b:fulgrim")"), TEXT(R"("rules_unit_instance_id":"other")"));
    Block(TEXT(R"("source_unit_instance_id":"court-b:fulgrim")"), TEXT(R"("source_unit_instance_id":"other")"), true);
    Block(TEXT(R"("hidden":false)"), TEXT(R"("hidden":true)"), true);
    Block(TEXT(R"("rule-7","rule-8")"), TEXT(R"("rule-8","rule-7")"));
    Block(TEXT("rule-8"), TEXT("rule-7"));
    Block(TEXT("rule-9"), TEXT("other_rule"), true);
    Block(TEXT("Daemonic Speed"), TEXT("Different"), true);
    Block(TEXT("fights_first"), TEXT("unknown_effect"));
    Block(TEXT("issued-8"), TEXT("other"), true);
    Block(TEXT("opportunity_window"), TEXT("finite_option_list"));
    Block(TEXT("Resolve Opportunity"), TEXT("Confirm Option"), true);
    Block(TEXT(R"("maximum_selections":1)"), TEXT(R"("maximum_selections":2)"));
    Block(TEXT(R"("selected_or_acting_entity_ids":[])"), TEXT(R"("selected_or_acting_entity_ids":["model-a"])"));
    return true;
}

namespace LiveCoreUnshakeableTest
{
// Synthetic two-Warlord board and finite opportunity descriptor. The catalog
// is reduced to fields used by the reader. The paid target is already issued.
static FString Projection(bool bUse = true, bool bFree = true, bool bAnotherTarget = false,
    bool bPhaseWindow = false, bool bMixed = false, bool bReverse = false)
{
    FString Wire = LiveCoreAbilityModesTest::Projection(true);
    const int32 First = Wire.Find(TEXT(R"("decision_type":)"), ESearchCase::CaseSensitive);
    const int32 Last = Wire.Find(TEXT(R"("interaction":{"schema_version":)"), ESearchCase::CaseSensitive);
    if (First == INDEX_NONE || Last <= First) { return {}; }
    const FString Context = TEXT(R"({"game_id":"game-test","phase":"command","battle_round":1,
        "active_player_id":"player-a","player_id":"player-a","trigger_kind":"during_phase","timing_window_id":"window-a"})");
    TArray<FString> Choices, Ids;
    if (bFree)
    {
        Ids.Add(TEXT(R"("decline_stratagem_window")"));
        Choices.Add(TEXT(R"({"option_id":"decline_stratagem_window","label":"Decline Stratagem Window",
            "payload":{"submission_kind":"decline_stratagem_window"}})"));
    }
    if (bUse)
    {
        Ids.Add(TEXT(R"("use-stratagem:000010015003:target:court-a:fulgrim")"));
        Choices.Add(TEXT(R"({"option_id":"use-stratagem:000010015003:target:court-a:fulgrim","label":"UNSHAKEABLE OPPONENTS",
            "payload":{"submission_kind":"use_stratagem","context":CONTEXT,"effect_selection":null,
                "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-a","target_unit_instance_id":"court-a:fulgrim"},
                "catalog_record":{"record_id":"record-a","disabled":false,"availability_kind":"detachment",
                    "detachment_id":"coterie-of-the-conceited","definition":{"stratagem_id":"000010015003",
                    "name":"UNSHAKEABLE OPPONENTS","handler_id":"generic:rule-ir","command_point_cost":1,
                    "timing":{"phase":"command","trigger_kind":"during_phase","timing_window_id":null},
                    "effect_payload":{"activation_profile_id":"phase17s:stratagem:emperors-children:coterie-of-the-conceited:000010015003"},
                    "target_spec":{"target_kind":"friendly_unit","target_policy_id":"friendly_unit","enumerable":true}}}}})"));
    }
    if (bAnotherTarget && bUse)
    {
        Ids.Add(Ids.Last().Replace(TEXT("court-a:fulgrim"), TEXT("court-a:guard")));
        Choices.Add(Choices.Last().Replace(TEXT("court-a:fulgrim"), TEXT("court-a:guard")));
    }
    if (bPhaseWindow)
    {
        if (Ids.Num() != 2) { return {}; }
        if (bMixed)
        {
            Ids.Add(Ids.Last().Replace(TEXT("000010015003"), TEXT("other")));
            Choices.Add(Choices.Last().Replace(TEXT("000010015003"), TEXT("other"))
                .Replace(TEXT("UNSHAKEABLE OPPONENTS"), TEXT("Another Stratagem")));
        }
        if (bReverse)
        {
            Choices.Swap(0, Choices.Num() - 1);
            Ids.Swap(0, Ids.Num() - 1);
        }
    }
    const FString Participant = bPhaseWindow ? TEXT("") : TEXT(R"(,
        "timing_participant_id":"stratagem:command-stratagems:game-test:1:player-a:player-a:gw-11e-phase17s-faction-stratagem-activation-2026-27:phase17s:stratagem:emperors-children:coterie-of-the-conceited:000010015003:phase:command")");
    Wire = Wire.Left(First) + TEXT(R"("decision_type":"use_stratagem","payload":{"finite":true,"stratagem_context":CONTEXT)") +
        Participant + TEXT(R"(},
        "options":[)") + FString::Join(Choices, TEXT(",")) + TEXT("],") + Wire.Mid(Last);
    // Change variable-length identifiers only after splicing at First and Last.
    if (bAnotherTarget && bUse)
    {
        Wire.ReplaceInline(TEXT("court-b:fulgrim"), TEXT("court-a:guard"));
        Wire.ReplaceInline(TEXT(R"("owner_player_id":"player-b")"), TEXT(R"("owner_player_id":"player-a")"));
    }
    Wire.ReplaceInline(TEXT("CONTEXT"), *Context, ESearchCase::CaseSensitive);
    Wire.ReplaceInline(TEXT(R"("issued-7","issued-8")"), *FString::Join(Ids, TEXT(",")));
    Wire.ReplaceInline(TEXT(R"("viewer_player_id":"player-b")"), TEXT(R"("viewer_player_id":"player-a")"));
    Wire.ReplaceInline(TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"));
    Wire.ReplaceInline(TEXT(R"("command_points":1)"), TEXT(R"("command_points":2)"));
    if (bPhaseWindow)
    {
        Wire.ReplaceInline(*FString::ChrN(64, TEXT('b')), *FString::ChrN(64, TEXT('c')));
        Wire.ReplaceInline(TEXT("window-a"), TEXT("window-after-decline"));
        Wire.ReplaceInline(TEXT(R"("session_revision":35)"), TEXT(R"("session_revision":40)"));
    }
    return Wire;
}

static FString Attached()
{
    return Projection(true, true, true)
        .Replace(TEXT(R"("rules_unit_instance_id":"court-a:fulgrim")"), TEXT(R"("rules_unit_instance_id":"attached-unit:pair")"))
        .Replace(TEXT(R"("rules_unit_instance_id":"court-a:guard")"), TEXT(R"("rules_unit_instance_id":"attached-unit:pair")"));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreUnshakeableOffer494Test,
    "Warhammer.LiveCore.Unit.Command.UnshakeableOffer494", CreationFlags)
bool FLiveCoreUnshakeableOffer494Test::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    using LiveCorePledgeTest::Read;
    const FString Wire = LiveCoreUnshakeableTest::Projection();
    FLiveCoreState State;
    FLiveCoreUnshakeableReview Review;
    if (!TestTrue(TEXT("The friendly Fulgrim is selected by ID despite matching names"), Read(State, Wire) &&
        State.CurrentUnshakeable() && State.Unshakeable->TargetId == TEXT("court-a:fulgrim") &&
        State.Unshakeable->ModelId == TEXT("model-a") && State.Unshakeable->ViewerId == TEXT("player-a") &&
        State.Unshakeable->TargetName == TEXT("Fulgrim") && State.Unshakeable->Cost == 1 &&
        State.Unshakeable->Summary.Contains(TEXT("player-a   /   court-a:fulgrim")) &&
        State.FiniteOptionLabel(0) == TEXT("Decline (free)") && State.FiniteOptionLabel(1) == TEXT("Use (1 CP)") &&
        State.FiniteOptionLabel(2).IsEmpty() && State.HasAvailableOption(State.Unshakeable->UseId) &&
        State.HasAvailableOption(State.Unshakeable->DeclineId))) { return false; }
    const auto First = State.Unshakeable;
    TestTrue(TEXT("Both choices need a deliberate review"), !Review.Begin(State, TEXT("other")) &&
        Review.Begin(State, First->UseId) && Review.SelectedIndex() == 1 && !Review.Begin(State, First->DeclineId));
    Review.Cancel();
    TestTrue(TEXT("Cancel, review decline, then invalidate across equal revisions"), !Review.IsCurrent(State) &&
        Review.Begin(State, First->DeclineId) && Review.SelectedIndex() == 0 && Read(State, Wire) &&
        State.CurrentUnshakeable() && State.Unshakeable != First && !Review.IsCurrent(State));
    State.Unshakeable = First;
    TestTrue(TEXT("Cannot restore earlier delivery"), !State.CurrentUnshakeable() &&
        !State.HasAvailableOption(First->DeclineId) && State.FiniteOptionLabel(1).IsEmpty());
    InvalidateDecisionPresentation(State);
    TestTrue(TEXT("No stale options"), !State.Unshakeable && State.Options.IsEmpty());
    Review.Cancel();
    const FString FollowUp = LiveCoreUnshakeableTest::Projection(true, true, false, true);
    if (!TestTrue(TEXT("Start a decline in the participant window"), Read(State, Wire) &&
        Review.Begin(State, First->DeclineId))) { return false; }
    TestTrue(TEXT("The next phase poll retires the old review and offers the same two actions"),
        Read(State, FollowUp) && !Review.IsCurrent(State) && State.CurrentUnshakeable() &&
        State.RequestId != First->RequestId && State.Unshakeable->Revision > First->Revision &&
        State.FiniteOptionLabel(0) == TEXT("Decline (free)") && State.FiniteOptionLabel(1) == TEXT("Use (1 CP)"));
    Review.Cancel();
    TestTrue(TEXT("Either phase poll option can be reviewed"), Review.Begin(State, First->UseId) && Review.IsCurrent(State));
    Review.Cancel();
    TestTrue(TEXT("Decline remains free on the second window"), Review.Begin(State, First->DeclineId) && Review.IsCurrent(State));
    Review.Cancel();
    TestTrue(TEXT("Order is taken from the request"), Read(State, LiveCoreUnshakeableTest::Projection(
        true, true, false, true, false, true)) && State.CurrentUnshakeable() &&
        State.FiniteOptionLabel(0) == TEXT("Use (1 CP)") && State.FiniteOptionLabel(1) == TEXT("Decline (free)"));
    TestTrue(TEXT("Other catalog entries and decline survive the combined phase offer"),
        Read(State, LiveCoreUnshakeableTest::Projection(true, true, false, true, true, true)) && State.OtherUnshakeable &&
        !State.CurrentUnshakeable() && State.Options.Num() == 3 && State.FiniteOptionLabel(0) == TEXT("Another Stratagem") &&
        State.HasAvailableOption(First->UseId) && State.HasAvailableOption(First->DeclineId));
    State = FLiveCoreState();
    const FString Waiting = Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    TestTrue(TEXT("B cannot review A's offer"), Read(State, Waiting, ECoreProfile::Core494, TEXT("player-b")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && State.Options.IsEmpty() && !State.Unshakeable);
    const auto Generic = [&]() { return !State.Unshakeable && State.Options.Num() == 2 &&
        !State.Options[0].bRequiresUnshakeable && State.FiniteOptionLabel(0) == TEXT("Decline Stratagem Window"); };
    TestTrue(TEXT("Default profile preserves generic finite choices"), Read(State, Wire, ECoreProfile::Core493) && Generic());
    TestTrue(TEXT("Other Command stratagems stay available"), Read(State, Wire.Replace(TEXT("000010015003"), TEXT("other"))
        .Replace(TEXT("UNSHAKEABLE OPPONENTS"), TEXT("Other offer"))) && Generic());
    const FString Sequence = Wire.Left(Wire.Find(TEXT(R"("decision_type":)"), ESearchCase::CaseSensitive)) +
        TEXT(R"("decision_type":"resolve_sequencing_order","payload":{"sequencing_model":"select_next_participant"},
        "options":[{"option_id":"next:stratagem:command-stratagems:test","label":"UNSHAKEABLE OPPONENTS","payload":{}}]}}})");
    TestTrue(TEXT("Sequencing a participant does not buy the Stratagem"), Read(State, Sequence) &&
        !State.Unshakeable && !State.OtherUnshakeable && State.FiniteOptionLabel(0) == TEXT("UNSHAKEABLE OPPONENTS"));
    const FString Other = Wire.Replace(TEXT("court-a:fulgrim"), TEXT("friendly-issued-id"))
        .Replace(TEXT("Fulgrim"), TEXT("Other unit"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("No fixture-specific unit ID or display name"), Read(State, Other) && State.CurrentUnshakeable() &&
        State.Unshakeable->TargetId == TEXT("friendly-issued-id") && State.Unshakeable->TargetName == TEXT("Other unit"));
    Review.Cancel();
    const auto OtherWindow = [&](const FString& Text, int32 Count)
    {
        return Read(State, Text) && !State.Unshakeable && State.OtherUnshakeable && State.Options.Num() == Count &&
            State.FiniteOptionLabel(0) == TEXT("Decline Stratagem Window") &&
            State.FiniteOptionLabel(1) == TEXT("UNSHAKEABLE OPPONENTS") &&
            State.HasAvailableOption(State.Options.Last().Id) && !Review.Begin(State, State.Options[1].Id);
    };
    const FString OddId = Wire.Replace(TEXT("court-a:fulgrim"), TEXT("A's host / Fulgrim #1"));
    TestTrue(TEXT("An issued ID with spaces stays bound to the review"), Read(State, OddId) &&
        State.CurrentUnshakeable() && State.Unshakeable->TargetId == TEXT("A's host / Fulgrim #1") &&
        State.Unshakeable->UseId == TEXT("use-stratagem:000010015003:target:A's host / Fulgrim #1"));
    TestTrue(TEXT("The turn owner can differ from the acting player"), OtherWindow(Wire
        .Replace(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"))
        .Replace(TEXT("game-test:1:player-a:player-a:"), TEXT("game-test:1:player-b:player-a:")), 2));
    TestTrue(TEXT("A second player's offer in A's turn stays generic"),
        Read(State, Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"))
            .Replace(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"))
            .Replace(TEXT(R"("player_id":"player-a","trigger_kind")"), TEXT(R"("player_id":"player-b","trigger_kind")"))
            .Replace(TEXT(R"("target_player_id":"player-a")"), TEXT(R"("target_player_id":"player-b")"))
            .Replace(TEXT("game-test:1:player-a:player-a:"), TEXT("game-test:1:player-a:player-b:"))
            .Replace(TEXT(":target:court-a:fulgrim"), TEXT(":target:court-b:fulgrim"))
            .Replace(TEXT(R"("target_unit_instance_id":"court-a:fulgrim")"), TEXT(R"("target_unit_instance_id":"court-b:fulgrim")")),
            ECoreProfile::Core494, TEXT("player-b")) && State.OtherUnshakeable && !State.Unshakeable &&
            State.Options.Num() == 2 && State.FiniteOptionLabel(1) == TEXT("UNSHAKEABLE OPPONENTS"));
    TestTrue(TEXT("Later rounds keep their finite choices"), OtherWindow(Wire
        .Replace(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"))
        .Replace(TEXT("game-test:1:player-a:"), TEXT("game-test:2:player-a:")), 2));
    TestTrue(TEXT("Two friendly targets retain the original order"), OtherWindow(LiveCoreUnshakeableTest::Projection(true, true, true), 3) &&
        State.Options[2].Id == TEXT("use-stratagem:000010015003:target:court-a:guard"));
    TestTrue(TEXT("Two components of one rules unit retain both physical targets and free decline"),
        OtherWindow(LiveCoreUnshakeableTest::Attached(), 3) && State.HasAvailableOption(First->DeclineId) &&
        State.HasAvailableOption(First->UseId) && State.HasAvailableOption(TEXT("use-stratagem:000010015003:target:court-a:guard")));
    const FString Many = LiveCoreUnshakeableTest::Projection(true, true, true);
    TestTrue(TEXT("An embarked target alongside a placed target retains all options"),
        OtherWindow(LiveCoreAbilityModesTest::OffBoard(Many, TEXT("embarked"), TEXT("null"), TEXT("\"carrier\"")), 3));
    // Keep B's unit intact. Duplicate one visible member of A's unit in both maps.
    TSharedPtr<FJsonObject> Root;
    Warhammer::Migration::E01::FReadError Error;
    if (!Warhammer::Migration::E01::ParseObject(Wire, Root, Error)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Duplicate = [](const TSharedPtr<FJsonObject>& Map)
    {
        const auto Member = MakeShared<FJsonObject>();
        Member->Values = Map->GetObjectField(TEXT("model-a"))->Values;
        Member->SetStringField(TEXT("model_instance_id"), TEXT("model-extra"));
        Map->SetObjectField(TEXT("model-extra"), Member);
    };
    Duplicate(Models);
    Duplicate(View->GetObjectField(TEXT("model_display_by_id")));
    View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("court-a:fulgrim"))
        ->SetArrayField(TEXT("model_instance_ids"), {MakeShared<FJsonValueString>(TEXT("model-a")),
            MakeShared<FJsonValueString>(TEXT("model-extra"))});
    FString Squad;
    FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Squad));
    TestTrue(TEXT("One multi-model target keeps both choices"), OtherWindow(Squad, 2));
    // Add a second component to one of two paid targets. The other is ordinary.
    if (!Warhammer::Migration::E01::ParseObject(Many, Root, Error)) { return false; }
    const auto Mixed = Root->GetObjectField(TEXT("projection"));
    const auto Board = Mixed->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Cards = Mixed->GetObjectField(TEXT("model_display_by_id"));
    Duplicate(Board);
    Duplicate(Cards);
    Board->GetObjectField(TEXT("model-a"))->SetStringField(TEXT("rules_unit_instance_id"), TEXT("attached-unit:pair"));
    Board->GetObjectField(TEXT("model-extra"))->SetStringField(TEXT("rules_unit_instance_id"), TEXT("attached-unit:pair"));
    Board->GetObjectField(TEXT("model-extra"))->SetStringField(TEXT("unit_instance_id"), TEXT("escort"));
    Cards->GetObjectField(TEXT("model-extra"))->SetStringField(TEXT("unit_instance_id"), TEXT("escort"));
    const auto Units = Mixed->GetObjectField(TEXT("unit_display_by_id"));
    auto Escort = MakeShared<FJsonObject>();
    Escort->Values = Units->GetObjectField(TEXT("court-a:fulgrim"))->Values;
    Escort->SetStringField(TEXT("unit_instance_id"), TEXT("escort"));
    Escort->SetArrayField(TEXT("model_instance_ids"), {MakeShared<FJsonValueString>(TEXT("model-extra"))});
    Units->SetObjectField(TEXT("escort"), Escort);
    FString MixedWire;
    FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&MixedWire));
    TestTrue(TEXT("Mixed attached and ordinary targets keep both IDs and decline"), OtherWindow(MixedWire, 3) &&
        State.HasAvailableOption(First->DeclineId) && State.HasAvailableOption(First->UseId));
    InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Generic authorization retires too"), !State.OtherUnshakeable && State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreUnshakeableInvalid494Test,
    "Warhammer.LiveCore.Unit.Command.UnshakeableInvalid494", CreationFlags)
bool FLiveCoreUnshakeableInvalid494Test::RunTest(const FString&)
{
    using LiveCoreUnshakeableTest::Projection;
    const FString Wire = Projection();
    const auto Blocked = [](const FString& Changed)
    {
        // Each corruption is a separate delivery. The later phase poll has
        // a higher revision than the initial offer in the other cases.
        FLiveCoreState State;
        return LiveCorePledgeTest::Read(State, Changed) && !State.Unshakeable && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedUnshakeable;
    };
    const FString Many = Projection(true, true, true);
    const int32 Cost = Many.Find(TEXT(R"("command_point_cost":1)"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    TestTrue(TEXT("A second target cannot hide a changed cost"), Cost != INDEX_NONE && Blocked(Many.Left(Cost) +
        Many.Mid(Cost).Replace(TEXT(R"("command_point_cost":1)"), TEXT(R"("command_point_cost":0)"))));
    TestTrue(TEXT("Every target must belong to the actor"), Blocked(Many.Replace(
        TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"))));
    TestTrue(TEXT("Adding an unverified member cannot bypass review"), Blocked(Wire.Replace(
        TEXT(R"("model_instance_ids":["model-a"])"), TEXT(R"("model_instance_ids":["model-a","phantom"])"))));
    TestTrue(TEXT("A stale timing participant cannot change the turn"), Blocked(Wire.Replace(
        TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"))));
    TestTrue(TEXT("Missing paid choice cannot expose generic decline"), Blocked(Projection(false)));
    TestTrue(TEXT("A paid choice without the issued decline is incomplete"), Blocked(Projection(true, false)));
    TestTrue(TEXT("Both target copies refer to the enemy"), Blocked(Wire
        .Replace(TEXT(":target:court-a:fulgrim"), TEXT(":target:court-b:fulgrim"))
        .Replace(TEXT(R"("target_unit_instance_id":"court-a:fulgrim")"), TEXT(R"("target_unit_instance_id":"court-b:fulgrim")"))));
    const auto Block = [&](const TCHAR* Before, const TCHAR* After, bool bLast = false)
    {
        const int32 At = Wire.Find(Before, ESearchCase::CaseSensitive, bLast ? ESearchDir::FromEnd : ESearchDir::FromStart);
        if (TestTrue(Before, At != INDEX_NONE))
        { TestTrue(Before, Blocked(Wire.Left(At) + After + Wire.Mid(At + FCString::Strlen(Before)))); }
    };
    Block(TEXT(R"("decision_type":"use_stratagem")"), TEXT(R"("decision_type":"other")"));
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"), true);
    Block(TEXT(R"("timing_participant_id")"), TEXT(R"("unexpected_field")"));
    const FString Phase = Projection(true, true, false, true);
    TestTrue(TEXT("A null participant cannot masquerade as a phase poll"), Blocked(Phase.Replace(
        TEXT(R"("finite":true)"), TEXT(R"("finite":true,"timing_participant_id":null)"))));
    TestTrue(TEXT("A follow-up offer cannot change the price"), Blocked(Phase.Replace(
        TEXT(R"("command_point_cost":1)"), TEXT(R"("command_point_cost":0)"))));
    Block(TEXT("game-test:1:player-a"), TEXT("other:1:player-a"));
    Block(TEXT("window-a"), TEXT("window-b"), true);
    Block(TEXT(R"("finite":true)"), TEXT(R"("finite":false)"));
    Block(TEXT("Resolve Opportunity"), TEXT("Confirm Option"));
    Block(TEXT(":target:court-a:fulgrim"), TEXT(":target:wrong"), true);
    Block(TEXT("Decline Stratagem Window"), TEXT("Pay instead"));
    Block(TEXT(R"("submission_kind":"decline_stratagem_window")"), TEXT(R"("submission_kind":"other")"));
    Block(TEXT("UNSHAKEABLE OPPONENTS"), TEXT("Wrong name"), true);
    Block(TEXT(R"("disabled":false)"), TEXT(R"("disabled":true)"));
    Block(TEXT(R"("command_point_cost":1)"), TEXT(R"("command_point_cost":0)"));
    Block(TEXT("generic:rule-ir"), TEXT("other"));
    Block(TEXT("phase17s:stratagem:"), TEXT("wrong:"), true);
    Block(TEXT(R"("effect_selection":null)"), TEXT(R"("effect_selection":{})"));
    Block(TEXT(R"("target_policy_id":"friendly_unit")"), TEXT(R"("target_policy_id":"any_unit")"));
    Block(TEXT(R"("rules_unit_instance_id":"court-a:fulgrim")"), TEXT(R"("rules_unit_instance_id":"attached-unit:unpaired")"));
    Block(TEXT(R"("enumerable":true)"), TEXT(R"("enumerable":false)"));
    Block(TEXT(R"("target_player_id":"player-a")"), TEXT(R"("target_player_id":"player-b")"));
    Block(TEXT(R"("rules_unit_instance_id":"court-a:fulgrim")"), TEXT(R"("rules_unit_instance_id":"court-b:fulgrim")"));
    Block(TEXT(R"("hidden":false)"), TEXT(R"("hidden":true)"));
    Block(TEXT(R"("model_instance_ids":["model-b"])"), TEXT(R"("model_instance_ids":["model-a","model-b"])"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePunishmentOffer494Test,
    "Warhammer.LiveCore.Unit.Command.PunishmentOffer494", CreationFlags)
bool FLiveCorePunishmentOffer494Test::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    using LiveCorePledgeTest::Read;
    const FString Wire = LiveCorePunishmentTest::Projection();
    FLiveCoreState State;
    if (!TestTrue(TEXT("A can condemn the only issued enemy immediately"), Read(State, Wire) &&
        State.CurrentPunishment() && State.Punishment->TargetId == TEXT("court-b:fulgrim") &&
        State.Punishment->ModelId == TEXT("model-b") && !State.CoteriePledge &&
        State.Punishment->Summary == TEXT("Enemy Warlord   /   Fulgrim\nFallback target   /   court-b:fulgrim\n\n")
            TEXT("No preferred targets. Condemn one enemy unit for 0 CP. Submit now sends your choice immediately.") &&
        State.FiniteOptionLabel(0) == TEXT("Select court-b:fulgrim") && State.FiniteOptionLabel(1).IsEmpty()))
    { return false; }
    const auto Old = State.Punishment;
    TestTrue(TEXT("A fresh delivery retires the original target"), Read(State, Wire) && State.CurrentPunishment() &&
        State.Punishment != Old && State.Punishment->ProjectionVersion != Old->ProjectionVersion);
    State.Punishment = Old;
    TestTrue(TEXT("No stale label"), !State.CurrentPunishment() && State.FiniteOptionLabel(0).IsEmpty());
    InvalidateProjectionPresentation(State);
    TestTrue(TEXT("No cached choice"), !State.Punishment && State.Options.IsEmpty());
    const FString Waiting = Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    TestTrue(TEXT("B waits without A's target"), Read(State, Waiting, ECoreProfile::Core494, TEXT("player-b")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !State.Punishment && State.Options.IsEmpty());
    const auto Generic = [&]() { return !State.Punishment && State.Options.Num() == 1 &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        State.FiniteOptionLabel(0) == State.Options[0].Label && State.HasAvailableOption(State.Options[0].Id); };
    TestTrue(TEXT("Default profile keeps the original option"), Read(State, Wire, ECoreProfile::Core493) && Generic());
    const FString Other = Wire.Replace(TEXT("punishment"), TEXT("consecrate"), ESearchCase::CaseSensitive)
        .Replace(TEXT("consecrate_condemnation"), TEXT("consecrate_objective"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("Other primary choices remain generic"), Read(State, Other) && Generic());

    const FString Preferred = Wire.Replace(TEXT(R"("used_fallback_candidates":true)"),
        TEXT(R"("used_fallback_candidates":false)"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("Core can prefer the same target"), Read(State, Preferred) && Generic());
    const FString Later = Wire.Replace(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"))
        .Replace(TEXT("round-01"), TEXT("round-02"));
    TestTrue(TEXT("Later turns retain their finite choice"), Read(State, Later) && Generic());
    TestTrue(TEXT("A different army can face the same target"),
        Read(State, Wire.Replace(TEXT("court-a"), TEXT("court-alpha"), ESearchCase::CaseSensitive)) && Generic());
    TestTrue(TEXT("Other enemy rosters retain their finite choice"),
        Read(State, Wire.Replace(TEXT("court-b"), TEXT("court-beta"), ESearchCase::CaseSensitive)) && Generic());

    // Only the authoritative model row changes. Keep both public unit
    // and model cards so the reader can distinguish reserves from omission.
    const int32 Friendly = Wire.Find(TEXT(R"("models_by_id":{)"), ESearchCase::CaseSensitive);
    if (Friendly == INDEX_NONE) { return false; }
    const int32 Start = Friendly + FCString::Strlen(TEXT(R"("models_by_id":{)"));
    const int32 End = Wire.Find(TEXT(R"(,"model-b":{)"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start);
    if (End == INDEX_NONE) { return false; }
    const FString Reserve = Wire.Left(Start) + TEXT(R"("model-a":{"entity_kind":"model","model_instance_id":"model-a",
        "owner_player_id":"player-a","unit_instance_id":"court-a:fulgrim","rules_unit_instance_id":"court-a:fulgrim",
        "state":"reserves","state_context":{"reserve_kind":"deep_strike","transport_unit_instance_id":null},"pose":null})") +
        Wire.Mid(End);
    TestTrue(TEXT("A in Deep Strike retains the finite option for the deployed enemy"),
        Read(State, Reserve) && State.UnplacedModelCount == 1 && State.Models.Num() == 1 && Generic());
    TestTrue(TEXT("Missing A is not positive evidence of reserves"),
        Read(State, Wire.Left(Start) + Wire.Mid(End + 1)) && State.Options.IsEmpty() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedPunishment);
    TestTrue(TEXT("A reserve requires a consistent location"),
        Read(State, Reserve.Replace(TEXT(R"("reserve_kind":"deep_strike")"), TEXT(R"("reserve_kind":null)"))) &&
        State.Options.IsEmpty() && State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedPunishment);

    const FString Court = Wire.Replace(TEXT(R"("detachment_ids":["coterie-of-the-conceited"])"),
        TEXT(R"("detachment_ids":["court-of-the-phoenician","spectacle-of-slaughter"])"));
    TestTrue(TEXT("The December Court can receive the same mission choice"),
        Court != Wire && Read(State, Court) && State.CurrentPunishment());
    const FString Reversed = Wire.Replace(TEXT(R"("player_ids":["player-a","player-b"])"),
        TEXT(R"("player_ids":["player-b","player-a"])"));
    TestTrue(TEXT("Roster order does not determine the active player"),
        Reversed != Wire && Read(State, Reversed) && State.CurrentPunishment());
    const FString Spent = Wire.Replace(TEXT(R"("command_points":1)"), TEXT(R"("command_points":0)"));
    TestTrue(TEXT("A free choice does not require a specific balance"),
        Spent != Wire && Read(State, Spent) && State.CurrentPunishment());

    const FString July = Wire.Replace(TEXT("11e-warhammer-event-companion-2026-12"), TEXT("11e-warhammer-event-companion-2026-07"))
        .Replace(TEXT("v1-4-2026-12"), TEXT("v1-1-2026-07")).Replace(TEXT(R"("source_version":"1.4")"), TEXT(R"("source_version":"1.1")"));
    TestTrue(TEXT("July Companion retains its issued generic option"), Read(State, July) && Generic());
    const FString Pickup = July.Replace(TEXT("11e-warhammer-event-companion-2026-07"),
        TEXT("stage4-pickup-layout:fractured-fronts-2026-11-30-v2"))
        .Replace(TEXT(R"("source_id":"gw-11e-warhammer-event-companion-v1-1-2026-07")"),
            TEXT(R"("source_id":"stage4-pickup-layout:fractured-fronts-2026-11-30-v2")"))
        .Replace(TEXT(R"("source_version":"1.1")"), TEXT(R"("source_version":"fractured-fronts-2026-11-30-v2")"));
    TestTrue(TEXT("Registered pickup layouts use July choice rules"), Read(State, Pickup) && Generic());
    const int32 LastSource = July.Find(TEXT("v1-1-2026-07:"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    TestTrue(TEXT("Mixed July and December sources stay blocked"), LastSource != INDEX_NONE &&
        Read(State, July.Left(LastSource) + July.Mid(LastSource).Replace(TEXT("v1-1-2026-07"), TEXT("v1-4-2026-12"))) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedPunishment && State.Options.IsEmpty());

    const auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Wire.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Wire, ESearchCase::CaseSensitive) && Read(State, Changed) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedPunishment &&
            !State.Punishment && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty());
    };
    Block(TEXT("select_primary_mission_choice"), TEXT("other_finite"));
    Block(TEXT(R"("payload":{)"), TEXT(R"("payload":null,"other":{)"));
    Block(TEXT(R"("option_id":"primary-mission-choice:c)"), TEXT(R"("option_id":"primary-mission-choice:d)"));
    Block(TEXT(R"("request_id":"view-request-b)"), TEXT(R"("request_id":"not-a-view-request-b)"));
    Block(TEXT(R"("player_id":"player-a","force_disposition_id")"), TEXT(R"("player_id":"player-b","force_disposition_id")"));
    Block(TEXT(R"("game_id":"game-test","choice_kind")"), TEXT(R"("game_id":"other","choice_kind")"));
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("current_battle_phase":"command")"), TEXT(R"("current_battle_phase":"movement")"));
    Block(TEXT(R"("battle_round":1,"phase")"), TEXT(R"("battle_round":1.0,"phase")"));
    Block(TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"));
    Block(TEXT(R"("nested_interaction_requests":[])"), TEXT(R"("nested_interaction_requests":[{}])"));
    Block(TEXT("primary-choice-rule:"), TEXT("wrong-source:"));
    Block(TEXT("purge-the-foe"), TEXT("other"));
    Block(TEXT("punishment_condemnation"), TEXT("consecrate_objective"));
    Block(TEXT(R"("subject_id":null)"), TEXT(R"("subject_id":"extra")"));
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":1.0)"));
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":null)"));
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":0)"));
    Block(TEXT(R"("battle_round":1,)"), TEXT(""));
    Block(TEXT(R"("battle_round":1,"phase")"), TEXT(R"("battle_round":2,"phase")"));
    Block(TEXT(R"("army_id":"court-a")"), TEXT(R"("army_id":"court-alpha")"));
    const TCHAR* Flag = TEXT(R"("used_fallback_candidates":true)");
    const int32 LastFlag = Wire.Find(Flag, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    TestTrue(TEXT("Disagreeing fallback flags cannot enable a generic command"), LastFlag != INDEX_NONE &&
        Read(State, Wire.Left(LastFlag) + Wire.Mid(LastFlag).Replace(Flag, TEXT(R"("used_fallback_candidates":false)"))) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedPunishment && State.Options.IsEmpty());
    Block(TEXT(R"("used_fallback_candidates":true)"), TEXT(R"("used_fallback_candidates":1)"));
    Block(TEXT("primary-turn-start:game-test"), TEXT("primary-turn-start:other"));
    Block(TEXT(R"("selected_target_ids":[])"), TEXT(R"("selected_target_ids":["court-b:fulgrim"])"));
    Block(TEXT(R"("selected_target_ids":["court-b:fulgrim"])"), TEXT(R"("selected_target_ids":["court-a:fulgrim"])"));
    Block(TEXT(R"("legal_target_ids":["court-b:fulgrim"])"), TEXT(R"("legal_target_ids":[])"));
    Block(TEXT(R"("legal_target_ids":[)"), TEXT(R"("legal_target_ids":["court-b:fulgrim",)"));
    Block(TEXT(R"("selected_target_ids":["court-b:fulgrim"])"),
        TEXT(R"("selected_target_ids":["court-b:fulgrim"],"cost_cp":1)"));
    Block(TEXT("Select court-b:fulgrim"), TEXT("Select court-a:fulgrim"));
    Block(TEXT(R"("candidate_option_ids":[)"), TEXT(R"("candidate_option_ids":["other",)"));
    Block(TEXT("primary-mission-choice:"), TEXT("other:"));
    Block(TEXT("finite_option_list"), TEXT("entity_selection"));
    Block(TEXT(R"("decline_label":null)"), TEXT(R"("decline_label":"Decline")"));
    Block(TEXT(R"("maximum_selections":1)"), TEXT(R"("maximum_selections":2)"));
    Block(TEXT(R"("selected_or_acting_entity_ids":[])"), TEXT(R"("selected_or_acting_entity_ids":["model-b"])"));
    Block(TEXT(R"("unit_display_name":"Fulgrim")"), TEXT(R"("unit_display_name":"Other")"));
    Block(TEXT(R"("model_instance_id":"model-b","owner_player_id":"player-b")"),
        TEXT(R"("model_instance_id":"model-b","owner_player_id":"player-a")"));
    Block(TEXT(R"("warlord_selection":{"unit_selection_id":"fulgrim")"),
        TEXT(R"("warlord_selection":{"unit_selection_id":"other")"));
    Block(TEXT(R"("command_points":1)"), TEXT(R"("command_points":null)"));
    Block(TEXT(R"("player_ids":["player-a","player-b"])"), TEXT(R"("player_ids":["player-a","player-a"])"));
    Block(TEXT(R"("unit_selections":[)"), TEXT(R"("unit_selections":[{"unit_selection_id":"phantom"},)"));
    Block(TEXT(R"("wounds_remaining":16)"), TEXT(R"("wounds_remaining":0)"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicSingleDispatchTest,
    "Warhammer.LiveCore.Unit.Charge.HeroicSingleDispatch494", CreationFlags)
bool FLiveCoreHeroicSingleDispatchTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    namespace Wire = Warhammer::Migration::E01;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreHeroicTest::Single(*this, Root)) { return false; }
    TArray<FOpenRequestAttempt> Attempts;
    auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
    Access::RecordAndBlockRequests(Client.Get(), Attempts);
    Access::BindInterruptedCharge(Client.Get());
    auto& State = Access::MutableState(Client.Get());
    auto Deliver = [&]() { return LiveCoreHeroicTest::ReadSingle(Root, State, TEXT("player-a"),
        LiveCoreProtocol::ECoreProfile::Core494) && State.CurrentHeroicCharge(); };
    if (!TestTrue(TEXT("Current interruption"), Deliver())) { return false; }
    const auto Old = State.HeroicCharge;
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto BlockDispatch = [&](const TCHAR* Label, const FString& Viewer)
    {
        Access::BindInterruptedCharge(Client.Get(), Viewer);
        if (!LiveCoreHeroicTest::ReadSingle(Root, State, Viewer, LiveCoreProtocol::ECoreProfile::Core494)) { return false; }
        Client->SelectOfferedOption(Old->UnitId);
        return TestTrue(Label, !Client->SubmitHeroicCharge(*Old) && Attempts.IsEmpty() &&
            State.Options.IsEmpty() && !State.HeroicCharge && !State.HasAvailableOption(Old->UnitId));
    };
    View->SetStringField(TEXT("current_battle_phase"), TEXT("fight"));
    if (!BlockDispatch(TEXT("Conflicting phase cannot send"), TEXT("player-a"))) { return false; }
    View->SetStringField(TEXT("current_battle_phase"), TEXT("charge"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    if (!BlockDispatch(TEXT("Wrong actor cannot send"), TEXT("player-b"))) { return false; }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Hero = Models->TryGetField(TEXT("m2"));
    Models->RemoveField(TEXT("m2"));
    if (!BlockDispatch(TEXT("Missing model cannot send"), TEXT("player-a"))) { return false; }
    Models->SetField(TEXT("m2"), Hero);
    const auto Original = Pending->GetArrayField(TEXT("options"))[0];
    const auto Extra = MakeShared<FJsonObject>();
    const auto ExtraData = MakeShared<FJsonObject>();
    Extra->SetStringField(TEXT("option_id"), TEXT("sentinel:take_to_the_skies"));
    Extra->SetStringField(TEXT("label"), TEXT("Extra choice"));
    Extra->SetObjectField(TEXT("payload"), ExtraData);
    ExtraData->SetStringField(TEXT("submission_kind"), TEXT("select_charging_unit"));
    ExtraData->SetStringField(TEXT("unit_instance_id"), TEXT("sentinel"));
    ExtraData->SetBoolField(TEXT("take_to_the_skies"), true);
    Pending->SetArrayField(TEXT("options"), {Original, MakeShared<FJsonValueObject>(Extra)});
    if (!BlockDispatch(TEXT("Extra flight option cannot send"), TEXT("player-a"))) { return false; }
    ExtraData->SetBoolField(TEXT("take_to_the_skies"), false);
    ExtraData->SetObjectField(TEXT("modifier_ignore_context"), MakeShared<FJsonObject>());
    if (!BlockDispatch(TEXT("Extra modifier option cannot send"), TEXT("player-a"))) { return false; }
    Pending->SetArrayField(TEXT("options"), {Original});
    if (!TestTrue(TEXT("Redelivery"), Deliver())) { return false; }
    const auto Offer = State.HeroicCharge;
    Client->SubmitOption(Offer->UnitId);
    TestTrue(TEXT("An ID alone and a held callback are insufficient"),
        !Client->SubmitHeroicCharge(*Old) && Attempts.IsEmpty() && State.CurrentHeroicCharge() == Offer.Get());
    auto Default = MakeShared<FLiveCoreSession>(TEXT(""));
    Access::RecordAndBlockRequests(Default.Get(), Attempts);
    Access::BindInterruptedCharge(Default.Get());
    Access::MutableState(Default.Get()) = State;
    TestFalse(TEXT("No 49.3 dispatch even with the 49.4 snapshot"), Default->SubmitHeroicCharge(*Offer));
    Default->Shutdown();
    if (!TestTrue(TEXT("Explicit submission locks both controls"), Client->SubmitHeroicCharge(*Offer) &&
        !Client->SubmitHeroicCharge(*Offer) && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
        !State.HeroicCharge && State.Options.IsEmpty() && Attempts.Num() == 1 && Attempts[0].bMutation &&
        !Attempts[0].bAdministrator && Attempts[0].Verb == TEXT("POST"))) { return false; }
    Wire::FCommandEnvelope Command;
    Wire::FReadError Error;
    const FString Body = Access::PendingBody(Client.Get());
    if (!TestTrue(TEXT("The original issued finite identity and revision"),
        Wire::ReadCommandEnvelope(Body, Command, Error, Wire::EWireProfile::Contract49) &&
        Command.ExpectedSessionRevision == Offer->Revision && Command.RequestId &&
        Command.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive))) { return false; }
    const auto Submit = Command.Json->GetObjectField(TEXT("submission"));
    TestTrue(TEXT("No target, roll, payment or proposal in the command"), Submit->Values.Num() == 2 &&
        Submit->GetStringField(TEXT("submission_kind")) == TEXT("finite_option") &&
        Submit->GetStringField(TEXT("option_id")).Equals(Offer->UnitId, ESearchCase::CaseSensitive));
    Access::CommandReply(Client.Get(), 503, FString());
    TestTrue(TEXT("Unknown outcome retains the exact command"), State.bUnknown && State.bCanReconcile &&
        !Client->SubmitHeroicCharge(*Offer) && Attempts.Num() == 1 && State.AcceptedActionCount == 0);
    Client->ReconcileUnknown();
    TestTrue(TEXT("Reconciliation only with original bytes"), Attempts.Num() == 2 &&
        Attempts[1].bMutation && !Attempts[1].bAdministrator &&
        Body.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFrayReceipt494Test,
    "Warhammer.LiveCore.Unit.Charge.IntoTheFrayReceipt494", CreationFlags)
bool FLiveCoreFrayReceipt494Test::RunTest(const FString& Parameters)
{
    return CheckPaidStratagem494(*this, EPaidReaction494::IntoTheFray);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounterUse494Test,
    "Warhammer.LiveCore.Unit.Fight.CounterUse494", CreationFlags)
bool FLiveCoreCounterUse494Test::RunTest(const FString& Parameters)
{
    return CheckPaidStratagem494(*this, EPaidReaction494::Counter);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchUse494Test,
    "Warhammer.LiveCore.Unit.Overwatch.Use494", CreationFlags)
bool FLiveCoreOverwatchUse494Test::RunTest(const FString& Parameters)
{
    return CheckPaidStratagem494(*this, EPaidReaction494::Overwatch);
}

namespace LiveCoreChargeDeclineTest
{
FString Projection(FAutomationTestBase& Test, const FString& SessionId, const FString& GameId);
}

namespace LiveCoreDeclarationTest
{
bool LoadSnap(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& Game);
bool PlaceScoutReserves(const TSharedPtr<FJsonObject>& Root);
FString DeclarationWire(const TSharedPtr<FJsonObject>& Root);
}

namespace LiveCoreReserveShootingTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& Game, const TArray<FString>& Reasons);
}

enum class EReserveShotReceipt { None, Carbines, Cannon, Hold };

static bool CheckScoutShootingReceipts(FAutomationTestBase& Test, FLiveCoreShootingOffer::EInPhaseSquad Mode,
    bool bSecondTurn = false, bool bAfterArrivals = false, EReserveShotReceipt Reserve = EReserveShotReceipt::None)
{
    const bool bInPhase = Mode != FLiveCoreShootingOffer::EInPhaseSquad::None;
    const bool bAssault = Mode == FLiveCoreShootingOffer::EInPhaseSquad::Assault;
    using Access = FLiveCoreSessionCreationTestAccess;
    namespace Wire = Warhammer::Migration::E01;
    FString Legacy, Id;
    if (!LoadActivePlayerMetadata(Test, Legacy, Id)) { return false; }
    const bool bViewerB = !bInPhase || bSecondTurn;
    const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
    if (bViewerB) { Legacy.ReplaceInline(TEXT("player-a"), Viewer); }
    FString Active = Legacy.Replace(TEXT("49.3.0"), TEXT("49.4.0"));
    Active.ReplaceInline(TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"),
        TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    TSharedPtr<FJsonObject> Metadata, Root;
    Wire::FReadError Error;
    if (!Test.TestTrue(TEXT("Synthetic Scout session metadata"), Wire::ParseObject(Active, Metadata, Error))) { return false; }
    const FString Game = Metadata->GetStringField(TEXT("game_id"));
    const bool bReserve = Reserve != EReserveShotReceipt::None;
    const bool bHold = bAfterArrivals || Reserve == EReserveShotReceipt::Hold;
    if (bReserve)
    {
        const TArray<FString> Reasons = Reserve == EReserveShotReceipt::Cannon ? TArray<FString>{TEXT("")} :
            TArray<FString>{TEXT(""), TEXT("not_visible"), TEXT("")};
        if (!LiveCoreReserveShootingTest::Build(Test, Root, Game, Reasons)) { return false; }
    }
    else
    {
        if (!(bInPhase ? LiveCoreDeclarationTest::LoadInPhaseSquad(Test, Root, Game, bAssault, bSecondTurn)
                        : LiveCoreDeclarationTest::LoadSnap(Test, Root, Game))) { return false; }
        if (bAfterArrivals && !LiveCoreDeclarationTest::PlaceScoutReserves(Root)) { return false; }
    }
    const TArray<int32> Selected = bHold ? TArray<int32>{} : Reserve == EReserveShotReceipt::Cannon ? TArray<int32>{0} :
        Reserve == EReserveShotReceipt::Carbines ? TArray<int32>{2, 0} :
        bSecondTurn ? TArray<int32>{1, 0} : TArray<int32>{4};
    Root->SetStringField(TEXT("session_id"), Id);
    const FString Projection = LiveCoreDeclarationTest::DeclarationWire(Root);
    FScopedOpenCredentials Credentials;
    enum class EReply { Transport, WrongGame, NoAdvance, Recorded, Rejected, Accepted };
    for (const auto Reply : {EReply::Transport, EReply::WrongGame, EReply::NoAdvance,
        EReply::Recorded, EReply::Rejected, EReply::Accepted})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, Viewer);
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, Projection);
        const auto& State = Client->GetState();
        const auto Offer = State.Shooting;
        FLiveCoreShootingReview Review;
        if (!Test.TestTrue(TEXT("Current shooting selection"), Attempts.Num() == 2 && Offer &&
            Offer->bReserveShooter == bReserve && Offer->bOverwatchSnap != bInPhase && Offer->InPhaseSquad == Mode &&
            Offer->ViewerId.Equals(Viewer, ESearchCase::CaseSensitive) && !Review.Confirm(*Client) &&
            (!bReserve || (!Client->SubmitShooting(*Offer) && Attempts.Num() == 2)) &&
            (bHold ? Review.Begin(Offer, {}, ELiveCoreShootingChoice::HoldFire) && Review.Holding() :
                Review.Begin(Offer, Selected)))) { return false; }
        if (Reply == EReply::Transport)
        {
            const auto Default = MakeShared<FLiveCoreSession>(TEXT(""));
            Access::RecordAndBlockRequests(Default.Get(), Attempts);
            Default->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, Viewer);
            Access::ExistingReply(Default.Get(), 200, Legacy, Id);
            Access::MutableState(Default.Get()) = State;
            Test.TestTrue(TEXT("Default session blocks injected review"), !Review.Confirm(*Default) && Attempts.Num() == 4);
            Default->Shutdown();
        }
        Attempts.Reset();
        if (!Test.TestTrue(TEXT("One player command clears the review"), Review.Confirm(*Client) &&
            !Review.Confirm(*Client) && !State.Shooting && !State.PublicPoints && !Client->BeginPlayerHandoff() &&
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && Attempts[0].Verb == TEXT("POST")))
        { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Command;
        if (!Test.TestTrue(TEXT("Retained original"), Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.ExpectedSessionRevision == Offer->Revision && Command.RequestId &&
            Command.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive))) { return false; }
        if (bHold)
        {
            const auto Body = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
            Test.TestTrue(TEXT("One explicit Hold fire for A with neither attacks nor a deck selection"),
                Access::UsesPlayerACredential(Client.Get()) && Body->GetNumberField(TEXT("battle_round")) == 2 &&
                Body->GetStringField(TEXT("unit_instance_id")).Equals(Offer->UnitId, ESearchCase::CaseSensitive) &&
                Body->GetArrayField(TEXT("declarations")).IsEmpty() && Body->HasTypedField<EJson::Null>(TEXT("firing_deck_selection")));
        }
        else if (bReserve)
        {
            const auto Body = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
            const auto& Rows = Body->GetArrayField(TEXT("declarations"));
            if (!Test.TestTrue(TEXT("Only A's reviewed reserve weapons"), Access::UsesPlayerACredential(Client.Get()) &&
                Rows.Num() == Selected.Num() && Body->GetNumberField(TEXT("battle_round")) == 2 &&
                Body->GetStringField(TEXT("unit_instance_id")).Equals(Offer->UnitId, ESearchCase::CaseSensitive))) { return false; }
            for (int32 I = 0; I < Rows.Num(); ++I)
            {
                const auto& Shot = Offer->Weapons[Selected[Selected.Num() - 1 - I]];
                Test.TestEqualSensitive(TEXT("Retain physical copies in inventory order"),
                    Rows[I]->AsObject()->GetStringField(TEXT("weapon_instance_id")), Shot.WeaponId);
            }
        }
        const bool bRejected = Reply == EReply::Recorded || Reply == EReply::Rejected;
        const int32 Revision = Reply == EReply::NoAdvance || Reply == EReply::Rejected ? static_cast<int32>(Offer->Revision) : 107;
        Metadata->SetNumberField(TEXT("session_revision"), Revision);
        Metadata->SetStringField(TEXT("game_id"), Reply == EReply::WrongGame ? FString(TEXT("other-game")) : Game);
        const FString Session = LiveCoreDeclarationTest::DeclarationWire(Metadata);
        const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
        if (Reply == EReply::Transport) { Access::CommandReply(Client.Get(), 503, FString()); }
        else
        {
            Access::CommandReply(Client.Get(), bRejected ? 422 : 200, FString::Printf(TEXT(R"({
                "schema_version":"session-command-outcome-v47-contract","operation":"submit_parameterized_decision",
                "command_id":"%s","accepted":%s,"committed":%s,"outcome_code":"%s","session":%s,
                "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"%s",
                    "event_cursor":"%s","projection_state_hash":"%s"},
                "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
            })"), *Command.CommandId, bRejected ? TEXT("false") : TEXT("true"),
                Reply == EReply::Rejected ? TEXT("false") : TEXT("true"),
                bRejected ? TEXT("proposal_invalid") : TEXT("command_committed"), *Session, Revision, Viewer, *Cursor,
                *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor));
        }
        if (Reply == EReply::Accepted)
        {
            Test.TestTrue(TEXT("Committed advance retires the shot and reads the player projection"),
                State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
                State.SessionRevision == Revision && Access::PendingBody(Client.Get()).IsEmpty() && Attempts.Num() == 2 &&
                Attempts.Last().Verb == TEXT("GET") && !Attempts.Last().bAdministrator &&
                Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection"));
        }
        else
        {
            Client->Refresh();
            Test.TestTrue(TEXT("No automatic retry or replacement"), Attempts.Num() == 1 && !Client->BeginPlayerHandoff() &&
                !Review.Confirm(*Client) && !State.Shooting && State.AcceptedActionCount == 0 &&
                Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
            Client->ReconcileUnknown();
            if (bRejected)
            {
                Test.TestTrue(TEXT("Known refusals stay locked"), State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
                    !State.bUnknown && !State.bCanReconcile && State.bLastCommandCommitted == (Reply == EReply::Recorded) &&
                    State.Status.Contains(bAssault ? TEXT("Assault shooting") : bInPhase ? TEXT("Normal shooting") : TEXT("Snap Shooting")) && State.LastHttpStatus == 422 && Attempts.Num() == 1);
            }
            else
            {
                Test.TestTrue(TEXT("Only explicit reconciliation can repeat identical bytes"), State.bUnknown &&
                    State.SessionRevision == Offer->Revision && Attempts.Num() == 2 && Attempts.Last().bMutation &&
                    Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
            }
        }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchSnapReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchSnapReceipts494", CreationFlags)
bool FLiveCoreOverwatchSnapReceiptsTest::RunTest(const FString& Parameters)
{
    return CheckScoutShootingReceipts(*this, FLiveCoreShootingOffer::EInPhaseSquad::None);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalSquadReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalSquadReceipts494", CreationFlags)
bool FLiveCoreNormalSquadReceiptsTest::RunTest(const FString& Parameters)
{
    return CheckScoutShootingReceipts(*this, FLiveCoreShootingOffer::EInPhaseSquad::Normal);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondTurnSquadReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.SecondTurnSquadReceipts494", CreationFlags)
bool FLiveCoreSecondTurnSquadReceiptsTest::RunTest(const FString&)
{
    return CheckScoutShootingReceipts(*this, FLiveCoreShootingOffer::EInPhaseSquad::Normal, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArrivedSquadReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.ArrivedSquadReceipts494", CreationFlags)
bool FLiveCoreArrivedSquadReceiptsTest::RunTest(const FString&)
{
    return CheckScoutShootingReceipts(*this, FLiveCoreShootingOffer::EInPhaseSquad::Normal, false, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveShooterReceipts494Test,
    "Warhammer.LiveCore.Unit.Shooting.ReserveShooterReceipts494", CreationFlags)
bool FLiveCoreReserveShooterReceipts494Test::RunTest(const FString&)
{
    for (const auto Choice : {EReserveShotReceipt::Carbines, EReserveShotReceipt::Cannon, EReserveShotReceipt::Hold})
    {
        if (!CheckScoutShootingReceipts(*this, ELiveCoreInPhaseSquad::Normal, false, false, Choice)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAssaultSquadReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.AssaultSquadReceipts494", CreationFlags)
bool FLiveCoreAssaultSquadReceiptsTest::RunTest(const FString&)
{
    return CheckScoutShootingReceipts(*this, FLiveCoreShootingOffer::EInPhaseSquad::Assault);
}

namespace LiveCoreDeclarationTest
{
bool LoadSnapOrder(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
bool LoadSecondTurnOrder(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
bool LoadResolveTargets(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
bool LoadNormalHit(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face, int32 Attack);
bool LoadScoutWound(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face, int32 Attack);
bool LoadSnapArmour(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face);
bool LoadScoutAllocation(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face);
}

namespace LiveCoreTacticalTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace LiveCoreMissionReplaceTest
{
TSharedPtr<FJsonObject> BeaconSelection();
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace LiveCoreTerrorPairTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
}

namespace LiveCoreImpactPairTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
}

namespace LiveCoreChargePairTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
}

namespace LiveCoreCleanseTest
{
constexpr TCHAR Unit[] = TEXT("army-alpha:scout-redeploy-unit");
constexpr TCHAR Vehicle[] = TEXT("army-alpha:strategic-reserve-unit");
constexpr TCHAR VehicleModel[] = TEXT("army-alpha:strategic-reserve-unit:core-vehicle-monster:001");
constexpr TCHAR Complete[] = TEXT("complete_shooting_phase");
constexpr TCHAR Target[] = TEXT("take-and-hold-vs-purge-the-foe-layout-3-expansion-01");
constexpr TCHAR Skip[] = TEXT("continue_to_shooting");
constexpr TCHAR Start[] = TEXT("start:cleanse-objective:army-alpha:scout-redeploy-unit:")
    TEXT("take-and-hold-vs-purge-the-foe-layout-3-expansion-01");

static bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    namespace Wire = Warhammer::Migration::E01;
    if (!LiveCoreDeclarationTest::LoadInPhaseSquad(Test, Root, TEXT("game-Test"), false, false)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto UI = Board->GetObjectField(TEXT("interaction"));
    UI->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    UI->SetArrayField(TEXT("legal_candidate_refs"), {});
    // Adapt only this synthetic fixture's historical objective source to the current layout.
    const FString Source = FString(TEXT("gw-11e-warhammer-event-companion-layouts-v1-3-2026-10:battlefield-layout:")
        TEXT("take-and-hold-vs-purge-the-foe-layout-3:objective:")) + Target;
    const auto Entities = Board->GetObjectField(TEXT("authoritative"));
    Entities->GetObjectField(TEXT("objectives_by_id"))->GetObjectField(Target)->SetStringField(TEXT("source_id"), Source);
    for (const auto& Marker : View->GetObjectField(TEXT("mission_setup"))->GetArrayField(TEXT("objective_markers")))
    {
        if (Marker->AsObject()->GetStringField(TEXT("objective_marker_id")) == Target)
        { Marker->AsObject()->SetStringField(TEXT("source_id"), Source); }
    }
    const auto& Members = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Unit)->GetArrayField(TEXT("model_instance_ids"));
    if (Members.Num() != 5) { return false; }
    for (int32 I = 0; I < Members.Num(); ++I)
    {
        const auto Row = Entities->GetObjectField(TEXT("models_by_id"))->GetObjectField(Members[I]->AsString());
        const auto Point = Row->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
        Point->SetNumberField(TEXT("x_inches"), I < 3 ? 37.6 : 35.8);
        Point->SetNumberField(TEXT("y_inches"), 40.0 + 1.8 * (I % 3));
    }
    const FString Base = TEXT(R"("game_id":"game-Test","player_id":"player-a","battle_round":1,"phase":"shooting",
        "objective_control_modifier_scope_id":null,"mission_action_opportunity":true,"legal_action_option_ids":["$start"])");
    const FString Data = TEXT(R"cleanse({
        "public_secondary_mission_choices":[
            {"player_id":"player-a","mode":"fixed","fixed_mission_ids":["assassination","cleanse"],"selected":true,"hidden":false},
            {"player_id":"player-b","mode":"fixed","fixed_mission_ids":["assassination","bring_it_down"],"selected":true,"hidden":false}],
        "public_secondary_mission_card_states":[
            {"player_id":"player-a","mode":"fixed","secondary_mission_id":"assassination","battle_round":1,"status":"active","hidden":false},
            {"player_id":"player-a","mode":"fixed","secondary_mission_id":"cleanse","battle_round":1,"status":"active","hidden":false}],
        "pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
            "decision_type":"start_mission_action","is_parameterized":false,"request_id":"$request",
            "payload":{$base,"legal_mission_action_ids":["cleanse-objective"],"legal_option_ids":["continue_to_shooting","$start"]},
            "options":[{"option_id":"continue_to_shooting","label":"Continue to shooting","payload":{$base}},
                {"option_id":"$start","label":"Cleanse \u2014 CORE Intercessor-like Infantry ($unit) \u2014 Expansion Objective 1 ($target)",
                "payload":{$base,"mission_action_id":"cleanse-objective","mission_id":"cleanse","mission_kind":"secondary",
                    "unit_instance_id":"$unit","target_id":"$target","condition_target_id":"$target",
                    "target_kind":"objective_marker","target_policy":"objective_marker","eligible_unit_instance_ids":["$unit"],
                    "start_timing":"shooting_phase_action_start","completion_timing":"turn_end",
                    "interruption_conditions":["unit_destroyed","unit_left_battlefield","unit_moved"],
                    "scoring_source_id":"cleanse","victory_points":0}}],
            "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
                "submission_kind":"finite","proposal_kind":null,"required_inputs":["selected_option"],"selected_entity_ids":[],
                "display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
                "constraints":{"candidate_option_ids":["continue_to_shooting","$start"],"entity_kinds":[],"exact_model_count":null,
                    "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                    "must_preserve_coherency":null,"minimum_selections":1,"maximum_selections":1,"placement_kinds":[],
                    "proposal_schema_ref":null,"submission_schema_ref":"finite-submission.schema.json"},
                "submission_variants":[{"variant_id":"finite_option","display_label":"Resolve Opportunity",
                    "interaction_kind":"opportunity_window","required_inputs":["selected_option"],"proposal_schema_ref":null}]}}
    })cleanse");
    TSharedPtr<FJsonObject> Fields;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Data.Replace(TEXT("$base"), *Base).Replace(TEXT("$start"), Start).Replace(TEXT("$unit"), Unit)
        .Replace(TEXT("$target"), Target).Replace(TEXT("$request"), *UI->GetStringField(TEXT("request_id"))), Fields, Error))
    { return false; }
    for (const auto& Entry : Fields->Values) { View->SetField(Entry.Key, Entry.Value); }
    return true;
}

static bool Read(const TSharedPtr<FJsonObject>& Root, FLiveCoreState& State,
    LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::ECoreProfile::Core494, const TCHAR* Viewer = TEXT("player-a"))
{
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    return LiveCoreProtocol::ReadProjection(LiveCoreDeclarationTest::DeclarationWire(Root), State.SessionId, State,
        Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile);
}

static bool BuildWithVehicle(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    if (!Build(Test, Root)) { return false; }
    const auto Board = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Row = Models->GetObjectField(VehicleModel);
    const auto Point = MakeShared<FJsonObject>();
    Point->SetNumberField(TEXT("x_inches"), 7);
    Point->SetNumberField(TEXT("y_inches"), 57);
    Point->SetNumberField(TEXT("z_inches"), 0);
    const auto Pose = MakeShared<FJsonObject>();
    Pose->SetObjectField(TEXT("position"), Point);
    Pose->SetNumberField(TEXT("facing_degrees"), 0);
    Row->SetObjectField(TEXT("pose"), Pose);
    Row->SetStringField(TEXT("state"), TEXT("placed"));
    Row->GetObjectField(TEXT("state_context"))->SetField(TEXT("reserve_kind"), MakeShared<FJsonValueNull>());
    return true;
}

static bool NextRequest(const TSharedPtr<FJsonObject>& Root, int32 Revision)
{
    namespace Wire = Warhammer::Migration::E01;
    const FString Data = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a","request_id":"$request",
        "decision_type":"select_shooting_unit","is_parameterized":false,
        "payload":{"game_id":"game-Test","battle_round":1,"phase":"shooting","active_player_id":"player-a"},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"entity_selection",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_entities"],
            "display_hints":{"confirm_label":"Confirm Selection","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"entity_selection",
                "required_inputs":["selected_entities"],"proposal_schema_ref":null,"display_label":"Confirm Selection"}],
            "constraints":{"entity_kinds":["unit"],"candidate_option_ids":["$vehicle","complete_shooting_phase"],
                "minimum_selections":1,"maximum_selections":1,"maximum_distance_in":null,"minimum_enemy_distance_in":null,
                "exact_model_count":null,"must_preserve_coherency":null,"may_enter_engagement_range":null,"placement_kinds":[],
                "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null}},
        "options":[{"option_id":"$vehicle","label":"CORE Vehicle Monster","payload":{"unit_instance_id":"$vehicle"}},
            {"option_id":"complete_shooting_phase","label":"Complete Shooting Phase","payload":{
                "submission_kind":"complete_shooting_phase","game_id":"game-Test","battle_round":1,"phase":"shooting",
                "active_player_id":"player-a","phase_body_status":"shooting_phase_complete","skipped_unit_ids":["$vehicle"]}}]
    })");
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('c'));
    TSharedPtr<FJsonObject> Pending;
    Wire::FReadError Error;
    if (!Wire::ParseObject(Data.Replace(TEXT("$request"), *Request).Replace(TEXT("$vehicle"), Vehicle), Pending, Error))
    { return false; }
    Root->SetNumberField(TEXT("session_revision"), Revision);
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->SetStringField(TEXT("request_id"), Request);
    return true;
}

static bool OnlyVehicle(const FLiveCoreState& State)
{
    return !State.Cleanse && State.Options.Num() == 2 && State.Models.Num() == 11 && State.UnplacedModelCount == 3 &&
        State.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive) &&
        !State.HasAvailableOption(Start) && !State.HasAvailableOption(Skip) && !State.HasAvailableOption(Unit) &&
        State.HasAvailableOption(Vehicle) && State.HasAvailableOption(Complete) &&
        State.Options[0].OfferedUnit && State.Options[0].OfferedUnit->ModelIds == TArray<FString>{VehicleModel} &&
        !State.Options[1].OfferedUnit && State.Options[1].SkippedShootingUnitIds == TArray<FString>{Vehicle} &&
        State.FiniteOptionLabel(0).Equals(FString(TEXT("CORE Vehicle Monster\n")) + Vehicle, ESearchCase::CaseSensitive) &&
        State.FiniteOptionLabel(1).Equals(FString(TEXT("End Shooting and skip 1 unit\n")) + Vehicle, ESearchCase::CaseSensitive);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCleanseVehicle494Test,
    "Warhammer.LiveCore.Unit.Shooting.CleanseVehicle494", CreationFlags)
bool FLiveCoreCleanseVehicle494Test::RunTest(const FString&)
{
    using namespace LiveCoreCleanseTest;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!TestTrue(TEXT("The vehicle is deployed but only the Scouts have a Cleanse action"),
        BuildWithVehicle(*this, Root) && Read(Root, State) && State.Cleanse &&
        State.Models.Num() == 11 && State.UnplacedModelCount == 3 && State.Options.Num() == 2 &&
        State.HasAvailableOption(Skip) && State.HasAvailableOption(Start) && !State.HasAvailableOption(Vehicle) &&
        State.FiniteOptionLabel(1).Equals(TEXT("Start Cleanse\nCORE Intercessor-like Infantry\nExpansion Objective 1"),
            ESearchCase::CaseSensitive))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    FLiveCoreState Default;
    TestTrue(TEXT("The default profile retains the issued labels"), Read(Root, Default, LiveCoreProtocol::ECoreProfile::Core493) &&
        !Default.Cleanse && Default.Options.Num() == 2 && Default.HasAvailableOption(Start) &&
        Default.FiniteOptionLabel(1).Equals(State.Options[1].Label, ESearchCase::CaseSensitive));
    const auto Check = [&](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TCHAR* Changed)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetStringField(Key, Changed);
        TestTrue(Key, Read(Root, State) && !State.Cleanse && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            !State.HasAvailableOption(Start) && !State.HasAvailableOption(Skip));
        Row->SetField(Key, Original);
    };
    const auto& Options = View->GetObjectField(TEXT("pending_decision"))->GetArrayField(TEXT("options"));
    Check(Options[1]->AsObject()->GetObjectField(TEXT("payload")), TEXT("unit_instance_id"), Vehicle);
    if (!TestTrue(TEXT("Restored offer"), Read(Root, State) && State.HasAvailableOption(Start))) { return false; }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    FLiveCoreState Waiting;
    if (!TestTrue(TEXT("B cannot start A's action"), Read(Root, Waiting, LiveCoreProtocol::ECoreProfile::Core494, TEXT("player-b")) &&
        Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && Waiting.Options.IsEmpty() && !Waiting.Cleanse))
    { return false; }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    if (!TestTrue(TEXT("The next projection offers only the vehicle and completion"),
        NextRequest(Root, static_cast<int32>(State.SessionRevision) + 3) && Read(Root, State) && OnlyVehicle(State))) { return false; }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("The waiting player cannot select A's vehicle"),
        Read(Root, Waiting, LiveCoreProtocol::ECoreProfile::Core494, TEXT("player-b")) &&
        Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && Waiting.Options.IsEmpty() &&
        !Waiting.Cleanse && !Waiting.HasAvailableOption(Vehicle) && !Waiting.HasAvailableOption(Complete));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    const auto& Next = View->GetObjectField(TEXT("pending_decision"))->GetArrayField(TEXT("options"));
    Next[1]->AsObject()->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("skipped_unit_ids"),
        {MakeShared<FJsonValueString>(Unit)});
    TestTrue(TEXT("An inconsistent skip list does not enable completion"),
        Read(Root, State) && !State.HasAvailableOption(Complete) && State.HasAvailableOption(Vehicle));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCleanseOffer494Test,
    "Warhammer.LiveCore.Unit.Shooting.CleanseOffer494", CreationFlags)
bool FLiveCoreCleanseOffer494Test::RunTest(const FString&)
{
    using namespace LiveCoreCleanseTest;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!TestTrue(TEXT("Synthetic Fixed opportunity"), Build(*this, Root) && Read(Root, State) &&
        State.Cleanse && State.Options.Num() == 2 && State.HasAvailableOption(Skip) && State.HasAvailableOption(Start) &&
        State.FiniteOptionLabel(0) == TEXT("Continue to shooting\nSkip Cleanse") &&
        State.FiniteOptionLabel(1) == TEXT("Start Cleanse\nCORE Intercessor-like Infantry\nExpansion Objective 1"))) { return false; }
    const auto Original = State.Options;
    const auto Held = State.Cleanse;
    if (!TestTrue(TEXT("Same revision gets a fresh binding"), Read(Root, State) && State.Cleanse && Held != State.Cleanse))
    { return false; }
    State.Cleanse = Held;
    TestTrue(TEXT("Retired offer cannot supply controls"), !State.HasAvailableOption(Start) && State.FiniteOptionLabel(0).IsEmpty());
    const auto Generic = [&]()
    {
        return !State.Cleanse && State.Options.Num() == 2 && State.HasAvailableOption(Skip) && State.HasAvailableOption(Start) &&
            State.FiniteOptionLabel(0).Equals(Original[0].Label, ESearchCase::CaseSensitive) &&
            State.FiniteOptionLabel(1).Equals(Original[1].Label, ESearchCase::CaseSensitive);
    };
    using Profile = LiveCoreProtocol::ECoreProfile;
    TestTrue(TEXT("Default profile retains both issued labels"), Read(Root, State, Profile::Core493) && Generic());
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits without A's labels"), Read(Root, State, Profile::Core494, TEXT("player-b")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !State.Cleanse &&
        State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty() && !State.HasAvailableOption(Skip));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto& Rows = Request->GetArrayField(TEXT("options"));
    for (const auto& Copy : {Request->GetObjectField(TEXT("payload")), Rows[0]->AsObject()->GetObjectField(TEXT("payload")),
        Rows[1]->AsObject()->GetObjectField(TEXT("payload"))})
    { Copy->SetStringField(TEXT("objective_control_modifier_scope_id"), TEXT("scope-1")); }
    TestTrue(TEXT("All three modifier scopes agree"), Read(Root, State) && State.Cleanse);
    for (const auto& Copy : {View, Request->GetObjectField(TEXT("payload")), Rows[0]->AsObject()->GetObjectField(TEXT("payload")),
        Rows[1]->AsObject()->GetObjectField(TEXT("payload"))})
    { Copy->SetNumberField(TEXT("battle_round"), 2); }
    TestTrue(TEXT("Later round stays generic"), Read(Root, State) && Generic());
    for (const auto& Copy : {View, Request->GetObjectField(TEXT("payload")), Rows[0]->AsObject()->GetObjectField(TEXT("payload")),
        Rows[1]->AsObject()->GetObjectField(TEXT("payload"))})
    { Copy->SetNumberField(TEXT("battle_round"), 1); }
    const auto Setup = View->GetObjectField(TEXT("mission_setup"));
    Setup->SetStringField(TEXT("mission_pack_id"), TEXT("11e-warhammer-event-companion-2026-12"));
    Setup->SetStringField(TEXT("source_id"), TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12"));
    Setup->SetStringField(TEXT("source_version"), TEXT("1.4"));
    TestTrue(TEXT("December setup cannot use July markers"), Read(Root, State) && State.Options.IsEmpty());
    constexpr TCHAR December[] = TEXT("gw-11e-event-companion-layouts-v14-")
        TEXT("a71bb5889d3b254ce8e76aaee99f0a4fca9b1fe651d5fe8798ad505de135114c:")
        TEXT("battlefield-layout:gw_event_companion_v1_take_and_hold_vs_purge_the_foe_layout_3:objective:expansion-01");
    for (const auto& Value : Setup->GetArrayField(TEXT("objective_markers")))
    {
        const auto Marker = Value->AsObject();
        if (Marker->GetStringField(TEXT("objective_marker_id")) != Target) { continue; }
        Marker->SetStringField(TEXT("source_id"), December);
        Marker->SetNumberField(TEXT("x_inches"), 30.75);
        Marker->SetNumberField(TEXT("y_inches"), 49.25);
    }
    const auto Entity = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("objectives_by_id"))->GetObjectField(Target);
    Entity->SetStringField(TEXT("source_id"), December);
    TestTrue(TEXT("Matching sources still require matching positions"), Read(Root, State) && State.Options.IsEmpty());
    Entity->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 30.75);
    Entity->GetObjectField(TEXT("position"))->SetNumberField(TEXT("y_inches"), 49.25);
    TestTrue(TEXT("December retains both issued IDs and their original labels"), Read(Root, State) && Generic());
    Setup->SetStringField(TEXT("source_version"), TEXT("1.1"));
    TestTrue(TEXT("December marker cannot excuse a mismatched source version"), Read(Root, State) && State.Options.IsEmpty());
    if (!TestTrue(TEXT("Unrelated deployed vehicle does not remove the original Scout options"),
        BuildWithVehicle(*this, Root) && Read(Root, State) && State.Cleanse && State.Models.Num() == 11 &&
        State.UnplacedModelCount == 3 && State.HasAvailableOption(Start) && State.HasAvailableOption(Skip))) { return false; }
    const auto VehicleView = Root->GetObjectField(TEXT("projection"));
    const auto Detail = VehicleView->GetObjectField(TEXT("pending_decision"))->GetArrayField(TEXT("options"))[1]
        ->AsObject()->GetObjectField(TEXT("payload"));
    const auto SetEligible = [&](const TCHAR* First, const TCHAR* Second)
    {
        Detail->SetArrayField(TEXT("eligible_unit_instance_ids"),
            {MakeShared<FJsonValueString>(First), MakeShared<FJsonValueString>(Second)});
        return Read(Root, State) && State.HasAvailableOption(Skip) && State.HasAvailableOption(Start);
    };
    TestTrue(TEXT("Eligibility and target-pair membership are separate Core lists"), SetEligible(Vehicle, Unit));
    TestFalse(TEXT("Eligible list cannot repeat the Scouts"), SetEligible(Unit, Unit));
    TestFalse(TEXT("Opposing units cannot be eligible for A"), SetEligible(Unit, TEXT("army-beta:scout-redeploy-unit")));
    Detail->SetArrayField(TEXT("eligible_unit_instance_ids"), {MakeShared<FJsonValueString>(Vehicle)});
    TestTrue(TEXT("The issued Scout action must name an eligible squad"), Read(Root, State) && !State.Cleanse &&
        !State.HasAvailableOption(Skip) && !State.HasAvailableOption(Start));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCleanseCopies494Test,
    "Warhammer.LiveCore.Unit.Shooting.CleanseCopies494", CreationFlags)
bool FLiveCoreCleanseCopies494Test::RunTest(const FString&)
{
    using namespace LiveCoreCleanseTest;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!TestTrue(TEXT("Synthetic offer"), Build(*this, Root) && Read(Root, State) && State.Cleanse)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto& Rows = Request->GetArrayField(TEXT("options"));
    const auto Detail = Rows[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto Check = [&](const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TCHAR* Changed = TEXT("other"))
    {
        const auto Original = Object->TryGetField(Key);
        Object->SetStringField(Key, Changed);
        TestTrue(Key, Read(Root, State) && !State.Cleanse && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable && !State.HasAvailableOption(Skip));
        Object->SetField(Key, Original);
    };
    Check(Request, TEXT("decision_type"));
    Check(Request->GetObjectField(TEXT("payload")), TEXT("legal_action_option_ids"));
    Check(Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints")), TEXT("candidate_option_ids"));
    Check(View, TEXT("active_player_id"), TEXT("player-b"));
    Check(View, TEXT("battle_round"));
    Check(View, TEXT("pending_proposal"));
    Check(Board->GetObjectField(TEXT("interaction")), TEXT("request_id"));
    Check(View->GetArrayField(TEXT("public_secondary_mission_choices"))[0]->AsObject(), TEXT("selected"));
    Check(View->GetArrayField(TEXT("public_secondary_mission_card_states"))[1]->AsObject(), TEXT("status"));
    Check(View->GetObjectField(TEXT("mission_setup")), TEXT("source_id"));
    Check(Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("objectives_by_id"))->GetObjectField(Target), TEXT("source_id"));
    Check(View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Unit), TEXT("owner_player_id"), TEXT("player-b"));
    for (const auto& Row : Rows)
    {
        Check(Row->AsObject(), TEXT("label"));
        Check(Row->AsObject(), TEXT("option_id"));
        const auto Payload = Row->AsObject()->GetObjectField(TEXT("payload"));
        Check(Payload, TEXT("game_id"));
        Check(Payload, TEXT("player_id"));
        Check(Payload, TEXT("objective_control_modifier_scope_id"));
        Check(Payload, TEXT("mission_action_opportunity"));
    }
    for (const TCHAR* Key : {TEXT("mission_action_id"), TEXT("unit_instance_id"), TEXT("target_id"), TEXT("condition_target_id"),
        TEXT("eligible_unit_instance_ids"), TEXT("scoring_source_id"), TEXT("victory_points"), TEXT("interruption_conditions")})
    { Check(Detail, Key); }
    TestTrue(TEXT("Restored originals"), Read(Root, State) && State.Cleanse);
    const auto Choice = View->GetArrayField(TEXT("public_secondary_mission_choices"))[0]->AsObject();
    Choice->SetArrayField(TEXT("fixed_mission_ids"), {MakeShared<FJsonValueString>(TEXT("bring_it_down")), MakeShared<FJsonValueString>(TEXT("cleanse"))});
    View->GetArrayField(TEXT("public_secondary_mission_card_states"))[0]->AsObject()->SetStringField(TEXT("secondary_mission_id"), TEXT("bring-it-down"));
    TestTrue(TEXT("A different issued pair stays generic"), Read(Root, State) && !State.Cleanse && State.Options.Num() == 2 &&
        State.FiniteOptionLabel(1) == State.Options[1].Label && State.HasAvailableOption(Skip));
    return true;
}

enum class EScoutReceipt { TerrorPair, ImpactPair, ChargeTargets, Group, NormalGroup, SecondTurnGroup, ResolveTargets, AssaultGroup, Keep, Reroll, Allocate, NormalHitKeep, NormalHitReroll, WoundKeep, WoundReroll, Tactical, Orders, Replace, Punishment, AbilityModes, Unshakeable, Cleanse, CleanseStart };
static bool CheckScoutReceipt(FAutomationTestBase& Test, EScoutReceipt Path, int32 Attack = 1)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    using namespace LiveCoreDeclarationTest;
    namespace Wire = Warhammer::Migration::E01;
    const bool bOrders = Path == EScoutReceipt::Orders;
    const bool bReplace = Path == EScoutReceipt::Replace;
    const bool bCard = bReplace || bOrders;
    const bool bDraw = Path == EScoutReceipt::Tactical;
    const bool bPunishment = Path == EScoutReceipt::Punishment;
    const bool bCleanseStart = Path == EScoutReceipt::CleanseStart;
    const bool bCleanse = Path == EScoutReceipt::Cleanse || bCleanseStart;
    const bool bModes = Path == EScoutReceipt::AbilityModes;
    const bool bUnshakeable = Path == EScoutReceipt::Unshakeable;
    const bool bSingle = bDraw || bPunishment;
    const bool bAssault = Path == EScoutReceipt::AssaultGroup;
    const bool bSecondTurn = Path == EScoutReceipt::SecondTurnGroup;
    const bool bResolve = Path == EScoutReceipt::ResolveTargets;
    const bool bInPhase = bAssault || Path == EScoutReceipt::NormalGroup || bSecondTurn;
    const bool bImpact = Path == EScoutReceipt::ImpactPair;
    const bool bTerror = Path == EScoutReceipt::TerrorPair;
    const bool bTargets = Path == EScoutReceipt::ChargeTargets;
    const bool bWound = Path == EScoutReceipt::WoundKeep || Path == EScoutReceipt::WoundReroll;
    const bool bAttackDie = bWound || Path == EScoutReceipt::NormalHitKeep || Path == EScoutReceipt::NormalHitReroll;
    const bool bPay = Path == EScoutReceipt::Reroll || Path == EScoutReceipt::NormalHitReroll ||
        Path == EScoutReceipt::WoundReroll || (bUnshakeable && Attack == 1);
    const bool bSave = Path == EScoutReceipt::Reroll || Path == EScoutReceipt::Keep;
    const bool bDie = bSave || bAttackDie;
    const bool bAllocate = Path == EScoutReceipt::Allocate;
    FString Legacy, Id;
    TSharedPtr<FJsonObject> Metadata, Root;
    Wire::FReadError Error;
    if (!LoadActivePlayerMetadata(Test, Legacy, Id) ||
        !Test.TestTrue(TEXT("Synthetic Scout decision"),
            (bTerror ? LiveCoreTerrorPairTest::Build(Test, Root) :
                bImpact ? LiveCoreImpactPairTest::Build(Test, Root) : bTargets ? LiveCoreChargePairTest::Build(Test, Root) :
                bCleanseStart ? LiveCoreCleanseTest::BuildWithVehicle(Test, Root) :
                bCleanse ? LiveCoreCleanseTest::Build(Test, Root) :
                bPunishment ? Wire::ParseObject(LiveCorePunishmentTest::Projection(), Root, Error) :
                bModes ? Wire::ParseObject(LiveCoreAbilityModesTest::Projection(), Root, Error) :
                bUnshakeable ? Wire::ParseObject(LiveCoreUnshakeableTest::Projection(), Root, Error) :
                bReplace ? LiveCoreMissionReplaceTest::Build(Test, Root, TEXT("game-Test")) :
                bOrders ? LiveCoreOrdersTest::Build(Test, Root, TEXT("game-Test")) :
                bDraw ? LiveCoreTacticalTest::Build(Test, Root, TEXT("game-Test")) :
                bWound ? LoadScoutWound(Test, Root, 4, Attack) : bAttackDie ? LoadNormalHit(Test, Root, 4, Attack) : bAllocate ? LoadScoutAllocation(Test, Root, 5) :
                bSave ? LoadSnapArmour(Test, Root, 4) :
                bSecondTurn ? LoadSecondTurnOrder(Test, Root) :
                bResolve ? LoadResolveTargets(Test, Root) :
                bInPhase ? LoadInPhaseOrder(Test, Root, 2, bAssault) : LoadSnapOrder(Test, Root)) && Wire::ParseObject(Legacy, Metadata, Error)))
    { return false; }
    Root->SetStringField(TEXT("session_id"), Id);
    const auto Pending = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    if (!Test.TestEqual(TEXT("Issued actions"), Options.Num(), (bModes || bCard || bImpact || bTerror) ? 3 : bSingle ? 1 : bAllocate ? 5 : (bDie || bInPhase || bResolve || bUnshakeable || bCleanse) ? 2 : 4)) { return false; }
    // Exercise both option orders. The original offer lists the decline first.
    if (bPay)
    {
        const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
        const auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
        if (!Test.TestEqual(TEXT("Two candidate IDs"), Ids.Num(), 2)) { return false; }
        Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
        Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    }
    // Rotate all three rows so no paired action is at its original index.
    // Compare the wire submission with the original, unrotated issued ID.
    if (bImpact || bTerror)
    {
        const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
        const auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
        if (!Test.TestEqual(TEXT("Two candidates plus decline"), Ids.Num(), 3)) { return false; }
        Pending->SetArrayField(TEXT("options"), {Options[1], Options[2], Options[0]});
        Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[2], Ids[0]});
    }
    const int32 Selection = (bImpact || bTerror) ? (Attack + 2) % 3 :
        (bModes || bCard || bTargets || bCleanse || bResolve) ? Attack : bAllocate ? 3 : (bDie || bSingle || bUnshakeable) ? 0 : bInPhase ? 1 : 2;
    const TCHAR* Viewer = (bImpact || bTargets || bAllocate || bDie || (bInPhase && !bSecondTurn) || bSingle || bCard || bUnshakeable || bCleanse) ?
        TEXT("player-a") : TEXT("player-b");
    const FString Issued = Options[bPay ? 1 : (bImpact || bTerror) ? Attack : Selection]->AsObject()->GetStringField(TEXT("option_id"));
    const FString Game = Root->GetStringField(TEXT("game_id"));
    const int32 Before = static_cast<int32>(Root->GetNumberField(TEXT("session_revision")));
    const int32 Advanced = Before + (bCleanseStart ? 3 : bPay ? 9 : bDie ? 5 : 7);
    Metadata->SetStringField(TEXT("game_id"), Game);
    Metadata->SetNumberField(TEXT("session_revision"), Before);
    Metadata->SetStringField(TEXT("server_contract_version"), TEXT("49.4.0"));
    Metadata->SetStringField(TEXT("engine_build_id"),
        TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    Metadata->GetObjectField(TEXT("visibility"))->SetStringField(TEXT("player_id"), Viewer);
    const FString Active = DeclarationWire(Metadata), Projection = DeclarationWire(Root);
    const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
    FScopedOpenCredentials Credentials;
    if (bUnshakeable)
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, Viewer);
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, LiveCoreUnshakeableTest::Attached()
            .Replace(TEXT("session-test"), *Id));
        auto& Current = Access::MutableState(Client.Get());
        if (!Test.TestTrue(TEXT("The other window remains generic"), Current.OtherUnshakeable &&
            !Current.Unshakeable && Current.Options.Num() == 3)) { return false; }
        Attempts.Reset();
        const auto Held = Current.OtherUnshakeable;
        Current.OtherUnshakeable.Reset();
        Client->SubmitOption(Issued);
        Current.OtherUnshakeable = Held;
        Current.Options.Swap(1, 2);
        Client->SubmitOption(Issued);
        if (!Test.TestTrue(TEXT("Other offers cannot lose or swap their bindings"), Attempts.IsEmpty())) { return false; }
        Current.Options.Swap(1, 2);
        Client->SubmitOption(Issued);
        Test.TestTrue(TEXT("Generic use and decline still send their issued ID"), Attempts.Num() == 1 &&
            Attempts[0].bMutation && Access::PendingBody(Client.Get()).Contains(Issued) && !Current.OtherUnshakeable);
        Client->Shutdown();
    }
    if (bCard && Selection == 0)
    {
        // The old paid ID is still offered after the owner makes a private selection.
        const auto Card = Root->GetObjectField(TEXT("projection"))->GetArrayField(TEXT("public_secondary_mission_card_states"))[3]->AsObject();
        Card->SetObjectField(TEXT("selection_payload"), LiveCoreMissionReplaceTest::BeaconSelection());
        const FString PrivateView = DeclarationWire(Root);
        Card->SetField(TEXT("selection_payload"), MakeShared<FJsonValueNull>());
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, Viewer);
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, PrivateView);
        const auto& Current = Client->GetState();
        if (!Test.TestTrue(TEXT("Only private discard is blocked"), Current.Options.Num() == 3 &&
            Current.Options[0].bAvailable && Current.Options[1].bAvailable && !Current.Options[2].bAvailable)) { return false; }
        Attempts.Reset();
        Client->SelectOfferedOption(Options[2]->AsObject()->GetStringField(TEXT("option_id")));
        Test.TestTrue(TEXT("A disabled target cannot post directly"), Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty());
        Client->SelectOfferedOption(Issued);
        Test.TestTrue(TEXT("The free choice still dispatches"), Attempts.Num() == 1 && Attempts[0].bMutation);
        Client->Shutdown();
    }
    enum class EReply { Rejected, Recorded, Transport, WrongGame, NoAdvance, Uncommitted, Accepted };
    for (const auto First : {EReply::Rejected, EReply::Recorded, EReply::Transport, EReply::WrongGame, EReply::NoAdvance, EReply::Uncommitted})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, Viewer);
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, Projection);
        auto& State = Access::MutableState(Client.Get());
        if (!Test.TestTrue(TEXT("Player has the bound choice"), Attempts.Num() == 2 &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == Options.Num() && State.Options[Selection].bAvailable &&
            State.ProjectionRevision == Before && State.SessionRevision == Before)) { return false; }
        if (bTerror)
        {
            const TCHAR* Labels[] = {TEXT("Do not use this ability"), TEXT("Select Alpha"), TEXT("Select sentinel")};
            if (!Test.TestTrue(TEXT("B sees both enemies and decline after reordering"), State.FightStart &&
                Access::UsesPlayerBCredential(Client.Get()) &&
                State.FiniteOptionLabel(Selection).Equals(Labels[Attack], ESearchCase::CaseSensitive))) { return false; }
        }
        else if (bImpact)
        {
            const TCHAR* Labels[] = {TEXT("Enemy 1 (1 CP)"), TEXT("Enemy 2 (1 CP)"), TEXT("Decline (free)")};
            if (!Test.TestTrue(TEXT("A sees two distinct Impact targets and the free choice"), State.Impact &&
                Access::UsesPlayerACredential(Client.Get()) &&
                State.FiniteOptionLabel(Selection).Equals(Labels[Attack], ESearchCase::CaseSensitive))) { return false; }
        }
        else if (bTargets)
        {
            const TCHAR* Labels[] = {TEXT("Target 1 only"), TEXT("Target 2 only"), TEXT("Both targets"), TEXT("Decline Charge Move")};
            if (!Test.TestTrue(TEXT("A selects an issued Charge target option"), State.ChargeTarget &&
                Access::UsesPlayerACredential(Client.Get()) &&
                State.FiniteOptionLabel(Selection).Equals(Labels[Selection], ESearchCase::CaseSensitive))) { return false; }
        }
        else if (bAllocate)
        {
            if (!Test.TestTrue(TEXT("A sees the position for the fourth offered model"), State.ScoutAllocation &&
                Access::UsesPlayerACredential(Client.Get()) &&
                State.FiniteOptionLabel(Selection).Equals(TEXT("X 6.80   Y 51.00"), ESearchCase::CaseSensitive))) { return false; }
        }
        else if (bCard)
        {
            const TCHAR* Labels[] = {TEXT("Keep both missions"), TEXT("Replace Behind Enemy Lines (1 CP)"),
                TEXT("Replace Beacon (1 CP)")};
            if (!Test.TestTrue(TEXT("A sees the matching action and target"),
                State.NewOrders.IsSet() == bOrders && State.MissionReplacement.IsSet() == bReplace &&
                State.TacticalCards.Num() == 2 && Access::UsesPlayerACredential(Client.Get()) &&
                State.FiniteOptionLabel(Selection).Equals(Labels[Selection], ESearchCase::CaseSensitive)))
            { return false; }
        }
        else if (bUnshakeable)
        {
            if (!Test.TestTrue(TEXT("A can review either issued ID in either order"), State.CurrentUnshakeable() &&
                Access::UsesPlayerACredential(Client.Get()) &&
                State.FiniteOptionLabel(Selection) == (bPay ? TEXT("Use (1 CP)") : TEXT("Decline (free)"))))
            { return false; }
        }
        else if (bModes)
        {
            if (!Test.TestTrue(TEXT("Only B can send this mode"), State.CurrentAbilityModes() &&
                Access::UsesPlayerBCredential(Client.Get()) &&
                State.FiniteOptionLabel(Selection).Equals(Options[Selection]->AsObject()->GetStringField(TEXT("label")),
                    ESearchCase::CaseSensitive))) { return false; }
        }
        else if (bCleanse)
        {
            if (!Test.TestTrue(TEXT("Only A can use the two verified Cleanse choices"), State.Cleanse &&
                Access::UsesPlayerACredential(Client.Get()) && State.HasAvailableOption(Issued))) { return false; }
        }
        else if (bPunishment)
        {
            if (!Test.TestTrue(TEXT("Only A can send the fallback choice"), State.CurrentPunishment() &&
                State.FiniteOptionLabel(0) == TEXT("Select court-b:fulgrim") && Access::UsesPlayerACredential(Client.Get())))
            { return false; }
        }
        else if (bDraw)
        {
            if (!Test.TestTrue(TEXT("A sees how many cards will be drawn"),
                State.TacticalDraw && State.TacticalDraw->Count == 2 && Access::UsesPlayerACredential(Client.Get()) &&
                State.FiniteOptionLabel(Selection).Equals(TEXT("Draw 2 Tactical missions"), ESearchCase::CaseSensitive)))
            { return false; }
        }
        else if (bDie)
        {
            if (!Test.TestTrue(TEXT("A sees the paid and free options in the issued order"),
                State.OverwatchArmour.IsSet() == bSave && State.ScoutAttackRoll.IsSet() == bAttackDie &&
                (!bAttackDie || (State.ScoutAttackRoll->bWound == bWound && State.ScoutAttackRoll->Attack == Attack && State.ScoutAttackRoll->Die == 4)) &&
                Access::UsesPlayerACredential(Client.Get()) &&
                State.FiniteOptionLabel(bPay ? 1 : 0).Equals(TEXT("Keep die"), ESearchCase::CaseSensitive) &&
                State.FiniteOptionLabel(bPay ? 0 : 1).Equals(TEXT("Command Re-roll (1 CP)"), ESearchCase::CaseSensitive))) { return false; }
        }
        else if (bInPhase)
        {
            const TCHAR* Label = bSecondTurn ? TEXT("X 1.00   Y 17.00\n2 attacks   /   5 visible   /   4 in range") :
                TEXT("X 1.00   Y 39.00\n2 attacks   /   5 visible   /   4 in range");
            if (!Test.TestTrue(TEXT("The active player selects pool zero in the permuted pair"),
                (bSecondTurn ? Access::UsesPlayerBCredential(Client.Get()) : Access::UsesPlayerACredential(Client.Get())) &&
                State.WeaponGroups && State.WeaponGroups->IsInPhaseSquad() &&
                State.WeaponGroups->IsAssault() == bAssault &&
                !State.WeaponGroups->bOverwatchSnap && State.FiniteOptionLabel(Selection).Equals(Label, ESearchCase::CaseSensitive)))
            { return false; }
        }
        else if (bResolve)
        {
            if (!Test.TestTrue(TEXT("Only B has a current target order"), Access::UsesPlayerBCredential(Client.Get()) &&
                State.CurrentResolveTargets() && State.HasAvailableOption(Issued))) { return false; }
        }
        else if (!Test.TestTrue(TEXT("B selects the group"), Access::UsesPlayerBCredential(Client.Get()) &&
            State.WeaponGroups && State.WeaponGroups->bOverwatchSnap)) { return false; }
        Attempts.Reset();
        const FString Selected = State.Options[Selection].Id;
        if (bResolve)
        {
            using namespace Warhammer::LiveCore;
            const auto Old = State.ResolveTargets;
            const auto Members = FocusMembers(State, Selection);
            Client->SelectOfferedOption(Selected);
            Client->SubmitOption(State.Options[1 - Selection].Id);
            if (!Test.TestTrue(TEXT("Inspection and IDs alone cannot send"), Members.Num() == (Selection == 0 ? 3 : 5) &&
                FocusForModel(State, Members[0]) == Selection && !Client->SubmitResolveTarget(*Old, INDEX_NONE) &&
                !Client->SubmitResolveTarget(*Old, 2) && Attempts.IsEmpty() && State.AcceptedActionCount == 0)) { return false; }
            Client->Refresh();
            if (!Test.TestTrue(TEXT("The pending read retires both controls"), !State.ResolveTargets && State.Options.IsEmpty() &&
                FocusMembers(State, Selection).IsEmpty() && !Client->SubmitResolveTarget(*Old, Selection))) { return false; }
            Access::ProjectionReply(Client.Get(), 200, Projection);
            if (!Test.TestTrue(TEXT("A fresh copy at the same revision requires a fresh button"), State.CurrentResolveTargets() &&
                !Client->SubmitResolveTarget(*Old, Selection) && Attempts.Num() == 1 && !Attempts[0].bMutation)) { return false; }
            Attempts.Reset();
            const auto Valid = State;
            const auto Block = [&]()
            {
                Client->SelectOfferedOption(State.Options[Selection].Id);
                const bool bBlocked = Test.TestTrue(TEXT("Binding drift blocks both focus and submission"),
                    !State.CurrentResolveTargets() && !State.HasAvailableOption(Selected) &&
                    State.FiniteOptionLabel(Selection).IsEmpty() && FocusMembers(State, Selection).IsEmpty() &&
                    !Client->SubmitResolveTarget(*Valid.ResolveTargets, Selection) && Attempts.IsEmpty() &&
                    Access::PendingBody(Client.Get()).IsEmpty());
                State = Valid;
                return bBlocked;
            };
            State.ResolveTargets.Reset();
            if (!Block()) { return false; }
            State.Options[1 - Selection].bRequiresResolveTarget = false;
            if (!Block()) { return false; }
            State.Options[Selection].OfferedUnit->ModelIds.Swap(0, 1);
            if (!Block()) { return false; }
            State.Options.Swap(0, 1);
            if (!Block()) { return false; }
            State.Options[Selection].Id = TEXT("different");
            if (!Block()) { return false; }
            State.Options[Selection].Label = TEXT("different");
            if (!Block()) { return false; }
            State.Models[Members[0]].PositionInches.X += 1;
            if (!Block()) { return false; }
            State.Models[Members[0]].OwnerPlayerId = TEXT("player-b");
            if (!Block()) { return false; }
            State.Models[Members[0]].PlacedUnitName.Reset();
            if (!Block()) { return false; }
            State.BattleTurn.Reset();
            if (!Block()) { return false; }
            State.PublicPoints->CommandB = 3;
            if (!Block()) { return false; }
            State.ViewerPlayerId = TEXT("player-a");
            if (!Block()) { return false; }
            State.RequestId = TEXT("old");
            if (!Block()) { return false; }
            State.SessionId = TEXT("different");
            if (!Block()) { return false; }
            ++State.ProjectionVersion;
            if (!Block()) { return false; }
            State.bHandoffPending = true;
            if (!Block()) { return false; }
            State.bCanReconcile = true;
            if (!Block()) { return false; }
            auto OtherGame = MakeShared<FLiveCoreResolveTargets>(*State.ResolveTargets);
            OtherGame->GameId = TEXT("other-game");
            State.ResolveTargets = OtherGame;
            if (!Test.TestTrue(TEXT("Only the authenticated game may send"),
                !Client->SubmitResolveTarget(*OtherGame, Selection) && Attempts.IsEmpty())) { return false; }
            State = Valid;
        }
        FLiveCoreUnshakeableReview Review;
        if (bUnshakeable)
        {
            Client->SelectOfferedOption(Selected);
            Client->SubmitOption(State.Options[1].Id);
            if (!Test.TestTrue(TEXT("Neither direct call bypasses review"), Attempts.IsEmpty() &&
                !Review.Confirm(*Client) && Review.Begin(State, Selected))) { return false; }
            Review.Cancel();
            if (!Test.TestTrue(TEXT("Cancelling sends nothing"), !Review.Confirm(*Client) &&
                Attempts.IsEmpty() && Review.Begin(State, Selected))) { return false; }
            const auto Held = State.Unshakeable;
            Client->Refresh();
            if (!Test.TestTrue(TEXT("Refresh retires both choices immediately"),
                !State.Unshakeable && !Review.IsCurrent(State) && State.Options.IsEmpty())) { return false; }
            Access::ProjectionReply(Client.Get(), 200, Projection);
            if (!Test.TestTrue(TEXT("Equal request and revision cannot revive the old confirmation"),
                State.CurrentUnshakeable() && State.Unshakeable != Held && !Review.Confirm(*Client) &&
                Attempts.Num() == 1 && !Attempts[0].bMutation)) { return false; }
            Attempts.Reset();
            const auto Original = State;
            const auto RejectStale = [&]()
            {
                Client->SelectOfferedOption(Selected);
                const bool bBlocked = Test.TestTrue(TEXT("Never send a stale or incomplete choice"),
                    !Review.IsCurrent(State) && !Review.Confirm(*Client) && Attempts.IsEmpty() &&
                    Access::PendingBody(Client.Get()).IsEmpty() && State.FiniteOptionLabel(Selection).IsEmpty());
                State = Original;
                return bBlocked && Review.Begin(State, Selected);
            };
            if (!Review.Begin(State, Selected)) { return false; }
            State.Unshakeable.Reset();
            if (!RejectStale()) { return false; }
            State.BattleTurn.Reset();
            if (!RejectStale()) { return false; }
            auto ChangedCost = MakeShared<FLiveCoreUnshakeable>(*State.Unshakeable);
            ChangedCost->Cost = 0;
            State.Unshakeable = ChangedCost;
            if (!RejectStale()) { return false; }
            State.Options[1].bRequiresUnshakeable = false;
            if (!RejectStale()) { return false; }
            State.Options[1].Id = TEXT("different");
            if (!RejectStale()) { return false; }
            State.Options.Swap(0, 1);
            if (!RejectStale()) { return false; }
            State.RequestId = TEXT("different");
            if (!RejectStale()) { return false; }
            State.ViewerPlayerId = TEXT("player-b");
            if (!RejectStale()) { return false; }
            State.Models.Reset();
            if (!RejectStale()) { return false; }
            State.bHandoffPending = true;
            if (!RejectStale()) { return false; }
            Review.Cancel();
            auto OtherGame = MakeShared<FLiveCoreUnshakeable>(*State.Unshakeable);
            OtherGame->GameId = TEXT("other-game");
            State.Unshakeable = OtherGame;
            if (!Test.TestTrue(TEXT("Only the authenticated game may send this choice"), Review.Begin(State, Selected) &&
                !Review.Confirm(*Client) && Attempts.IsEmpty())) { return false; }
            State = Original;
        }
        if (bModes)
        {
            const auto Original = State;
            const auto RejectStale = [&]()
            {
                Client->SelectOfferedOption(Selected);
                const bool bBlocked = Test.TestTrue(TEXT("Never send a stale mode as a generic option"),
                    Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty() && State.FiniteOptionLabel(Selection).IsEmpty());
                State = Original;
                return bBlocked;
            };
            State.AbilityModes.Reset();
            if (!RejectStale()) { return false; }
            State.Options[(Selection + 1) % 3].bRequiresAbilityModes = false;
            if (!RejectStale()) { return false; }
            State.Options[(Selection + 1) % 3].Label = TEXT("changed");
            if (!RejectStale()) { return false; }
            State.Options.Swap(0, 1);
            if (!RejectStale()) { return false; }
            State.RequestId = TEXT("old");
            if (!RejectStale()) { return false; }
            State.SessionId = TEXT("other");
            if (!RejectStale()) { return false; }
            State.ViewerPlayerId = TEXT("player-a");
            if (!RejectStale()) { return false; }
            ++State.ProjectionVersion;
            if (!RejectStale()) { return false; }
            State.Models.Reset();
            if (!RejectStale()) { return false; }
            for (auto& Model : State.Models) { Model.PlacedUnitId.Reset(); }
            if (!RejectStale()) { return false; }
            auto WrongGame = MakeShared<FLiveCoreAbilityModes>(*State.AbilityModes);
            WrongGame->GameId = TEXT("other-game");
            State.AbilityModes = WrongGame;
            Client->SelectOfferedOption(Selected);
            if (!Test.TestTrue(TEXT("A different game cannot submit"), Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty()))
            { return false; }
            State = Original;
        }
        if (bCleanse)
        {
            const auto Bound = State;
            const auto Block = [&]()
            {
                Client->SelectOfferedOption(Selected);
                const bool bBlocked = Test.TestTrue(TEXT("A stale choice cannot submit as a generic option"),
                    Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty() &&
                    !State.HasAvailableOption(Selected) && State.FiniteOptionLabel(Selection).IsEmpty());
                State = Bound;
                return bBlocked;
            };
            State.Cleanse.Reset();
            if (!Block()) { return false; }
            State.Options[1 - Selection].bRequiresCleanse = false;
            if (!Block()) { return false; }
            State.Options.Swap(0, 1);
            if (!Block()) { return false; }
            State.Options[Selection].Label = TEXT("changed");
            if (!Block()) { return false; }
            ++State.ProjectionVersion;
            if (!Block()) { return false; }
            State.RequestId = TEXT("old");
            if (!Block()) { return false; }
            State.ViewerPlayerId = TEXT("player-b");
            if (!Block()) { return false; }
            State.Objectives.Reset();
            if (!Block()) { return false; }
            if (bCleanseStart)
            {
                const int32 Index = State.Models.IndexOfByPredicate([](const auto& Model)
                { return Model.Id.Equals(LiveCoreCleanseTest::VehicleModel, ESearchCase::CaseSensitive); });
                if (!Test.TestTrue(TEXT("Vehicle in the committed view"), Index != INDEX_NONE)) { return false; }
                State.Models[Index].PositionInches.X += 1.0;
                if (!Block()) { return false; }
                State.Models[Index].PlacedUnitId = LiveCoreCleanseTest::Unit;
                if (!Block()) { return false; }
                State.Models[Index].Id.ToUpperInline();
                if (!Block()) { return false; }
                ++State.UnplacedModelCount;
                if (!Block()) { return false; }
            }
            State.Models.Reset();
            if (!Block()) { return false; }
            State.bHandoffPending = true;
            if (!Block()) { return false; }
        }
        if (bPunishment)
        {
            const auto Original = State;
            const FString Inconsistent = LiveCorePunishmentTest::Projection()
                .Replace(TEXT(R"("unit_selections":[)"), TEXT(R"("unit_selections":[{"unit_selection_id":"phantom"},)"))
                .Replace(TEXT("Select court-b:fulgrim"), TEXT("Select court-a:fulgrim"));
            if (!Test.TestTrue(TEXT("A stray roster row cannot restore a conflicting target"),
                LiveCorePledgeTest::Read(State, Inconsistent) && State.Options.IsEmpty() &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedPunishment)) { return false; }
            Client->SelectOfferedOption(Selected);
            if (!Test.TestTrue(TEXT("A stale click sends no POST for the inconsistent offer"),
                Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty())) { return false; }
            State = Original;
            const FString Missing = LiveCorePunishmentTest::Projection(true);
            for (const TCHAR* Label : {TEXT("Select court-b:fulgrim"), TEXT("Select court-a:fulgrim"), TEXT("Choose")})
            {
                const FString Changed = Missing.Replace(TEXT("Select court-b:fulgrim"), Label, ESearchCase::CaseSensitive);
                if (!Test.TestTrue(TEXT("Assignment identifies the choice even if both payloads and label are bad"),
                    LiveCorePledgeTest::Read(State, Changed) && State.Options.IsEmpty() &&
                    State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedPunishment)) { return false; }
                Client->SelectOfferedOption(Selected);
                if (!Test.TestTrue(TEXT("Missing target context sends no POST"),
                    Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty())) { return false; }
                State = Original;
            }
            const auto RejectStale = [&]()
            {
                const FString Choice = State.Options[0].Id;
                Client->SelectOfferedOption(Choice);
                const bool bBlocked = Test.TestTrue(TEXT("No stale target or generic fallback"), Attempts.IsEmpty() &&
                    Access::PendingBody(Client.Get()).IsEmpty() && State.FiniteOptionLabel(0).IsEmpty());
                State = Original;
                return bBlocked;
            };
            State.Punishment.Reset();
            if (!RejectStale()) { return false; }
            State.Options[0].bRequiresPunishment = false;
            if (!RejectStale()) { return false; }
            State.SessionId = TEXT("other");
            if (!RejectStale()) { return false; }
            State.RequestId = TEXT("old");
            if (!RejectStale()) { return false; }
            State.ViewerPlayerId = TEXT("player-b");
            if (!RejectStale()) { return false; }
            ++State.ProjectionVersion;
            if (!RejectStale()) { return false; }
            State.Options[0].Id = TEXT("other");
            if (!RejectStale()) { return false; }
            State.Options[0].Label = TEXT("Select court-a:fulgrim");
            if (!RejectStale()) { return false; }
            State.Models[0].PlacedUnitId.Reset();
            if (!RejectStale()) { return false; }
            auto WrongGame = MakeShared<FLiveCorePunishment>(*State.Punishment);
            WrongGame->GameId = TEXT("other-game");
            State.Punishment = WrongGame;
            Client->SelectOfferedOption(Selected);
            if (!Test.TestTrue(TEXT("Bind the original game"), Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty()))
            { return false; }
            State = Original;
        }
        if (bInPhase)
        {
            if (bSecondTurn)
            {
                const auto OriginalState = State;
                const auto Block = [&]()
                {
                    Client->SelectOfferedOption(Selected);
                    const bool bBlocked = Test.TestTrue(TEXT("A stale or lost order cannot submit through the finite fallback"),
                        Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty() && !State.HasAvailableOption(Selected) &&
                        State.FiniteOptionLabel(Selection).IsEmpty());
                    State = OriginalState;
                    return bBlocked;
                };
                State.WeaponGroups.Reset();
                if (!Block()) { return false; }
                ++State.ProjectionVersion;
                if (!Block()) { return false; }
                State.Options[Selection].Label = State.Options[0].Label;
                if (!Block()) { return false; }
                State.Options[Selection].bRequiresScoutGroup = false;
                if (!Block()) { return false; }
                State.PublicPoints->CommandB = 1;
                if (!Block()) { return false; }
                State.WeaponGroups->TargetId = State.WeaponGroups->ShooterId;
                if (!Block()) { return false; }
            }
            const auto RejectStale = [&]()
            {
                // Submit the altered ID too. Checking membership alone must not authorize a changed option.
                const FString Choice = State.Options[Selection].Id;
                Client->SelectOfferedOption(Choice);
                return Test.TestTrue(TEXT("Stale group cannot dispatch"), Attempts.IsEmpty() &&
                    Access::PendingBody(Client.Get()).IsEmpty() && State.WeaponGroups && State.Options.Num() == 2);
            };
            auto& Groups = State.WeaponGroups.GetValue();
            const auto Valid = Groups;
            State.ViewerPlayerId = bSecondTurn ? TEXT("player-a") : TEXT("player-b");
            if (!RejectStale()) { return false; }
            State.ViewerPlayerId = Viewer;
            Groups.SquadGameId = TEXT("other-game");
            if (!RejectStale()) { return false; }
            Groups = Valid;
            --Groups.Revision;
            if (!RejectStale()) { return false; }
            Groups = Valid;
            const FString OriginalRequest = State.RequestId;
            State.RequestId = TEXT("view-request-") + FString::ChrN(64, TEXT('d'));
            if (!RejectStale()) { return false; }
            State.RequestId = OriginalRequest;
            State.Options[Selection].Id = TEXT("attack-group:0123456789abcdef");
            if (!RejectStale()) { return false; }
            State.Options[Selection].Id = Selected;
        }
        if (bTerror || bImpact || bTargets || bAllocate || bDie || bDraw || bCard)
        {
            const auto RejectStale = [&]()
            {
                const FString Choice = State.Options[Selection].Id;
                Client->SelectOfferedOption(Choice);
                return Test.TestTrue(TEXT("Stale authority cannot send the command"), Attempts.IsEmpty() &&
                    Access::PendingBody(Client.Get()).IsEmpty() && State.FightStart.IsSet() == bTerror && State.Impact.IsSet() == bImpact && State.ChargeTarget.IsSet() == bTargets && State.ScoutAllocation.IsSet() == bAllocate &&
                    State.OverwatchArmour.IsSet() == bSave && State.ScoutAttackRoll.IsSet() == bAttackDie &&
                    State.TacticalDraw.IsSet() == bDraw && State.NewOrders.IsSet() == bOrders &&
                    State.MissionReplacement.IsSet() == bReplace && State.Options.Num() == Options.Num());
            };
            State.ViewerPlayerId = bTerror ? TEXT("player-a") : TEXT("player-b");
            if (!RejectStale()) { return false; }
            State.ViewerPlayerId = Viewer;
            auto CheckIdentity = [&](auto& Offer)
            {
                const auto Valid = Offer;
                Offer.RequestId = TEXT("old");
                if (!RejectStale()) { return false; }
                Offer = Valid;
                Offer.GameId = TEXT("other");
                if (!RejectStale()) { return false; }
                Offer = Valid;
                --Offer.Revision;
                if (!RejectStale()) { return false; }
                Offer = Valid;
                return true;
            };
            if (bAllocate)
            {
                auto& Allocation = State.ScoutAllocation.GetValue();
                if (!CheckIdentity(Allocation)) { return false; }
                Allocation.ModelIds.Swap(0, Selection);
                if (!RejectStale()) { return false; }
                Allocation.ModelIds.Swap(0, Selection);
            }
            else if (bTerror || bImpact || bTargets || bAttackDie || bDraw || bCard)
            {
                if (bCard)
                {
                    FLiveCoreMissionChoice& Offer = bReplace ? State.MissionReplacement.GetValue() :
                        static_cast<FLiveCoreMissionChoice&>(State.NewOrders.GetValue());
                    if (!CheckIdentity(Offer)) { return false; }
                    const auto Valid = Offer;
                    Offer.OptionIds.Swap(1, 2);
                    if (!RejectStale()) { return false; }
                    Offer = Valid;
                    Offer.Titles.Swap(1, 2);
                    if (!RejectStale()) { return false; }
                    Offer = Valid;
                    if (bOrders)
                    {
                        const auto Window = State.NewOrders->WindowId;
                        State.NewOrders->WindowId.Reset();
                        if (!RejectStale()) { return false; }
                        State.NewOrders->WindowId = Window;
                    }
                }
                else if (bTerror)
                {
                    const auto Current = State.FightStart;
                    State.FightStart.Reset();
                    Client->SelectOfferedOption(Selected);
                    if (!Test.TestTrue(TEXT("A lost Fight binding cannot submit a generic choice"), Attempts.IsEmpty() &&
                        Access::PendingBody(Client.Get()).IsEmpty() && State.FiniteOptionLabel(Selection).IsEmpty())) { return false; }
                    State.FightStart = Current;
                    auto& Offer = State.FightStart.GetValue();
                    if (!CheckIdentity(Offer)) { return false; }
                    const auto Valid = Offer;
                    Swap(Offer.SelectId, Offer.SecondSelectId);
                    if (!RejectStale()) { return false; }
                    Offer = Valid;
                    Offer.Viewer = TEXT("player-a");
                    if (!RejectStale()) { return false; }
                    Offer = Valid;
                    Offer.Modifier = 0;
                    if (!RejectStale()) { return false; }
                    Offer = Valid;
                }
                else if (bImpact)
                {
                    const auto Current = State.Impact;
                    State.Impact.Reset();
                    Client->SelectOfferedOption(Selected);
                    if (!Test.TestTrue(TEXT("A lost binding cannot fall back to a generic submission"), Attempts.IsEmpty() &&
                        Access::PendingBody(Client.Get()).IsEmpty() && State.FiniteOptionLabel(Selection).IsEmpty())) { return false; }
                    State.Impact = Current;
                    auto& Impact = State.Impact.GetValue();
                    if (!CheckIdentity(Impact)) { return false; }
                    const auto Valid = Impact;
                    Swap(Impact.OptionId, Impact.SecondOptionId);
                    if (!RejectStale()) { return false; }
                    Impact = Valid;
                    Impact.Viewer = TEXT("player-b");
                    if (!RejectStale()) { return false; }
                    Impact = Valid;
                    Impact.Cost = 0;
                    if (!RejectStale()) { return false; }
                    Impact = Valid;
                }
                else if (bTargets)
                {
                    auto& Targets = State.ChargeTarget.GetValue();
                    if (!CheckIdentity(Targets)) { return false; }
                    const auto Valid = Targets;
                    Swap(Targets.OptionId, Targets.SecondOptionId);
                    if (!RejectStale()) { return false; }
                    Targets = Valid;
                    Targets.Viewer = TEXT("player-b");
                    if (!RejectStale()) { return false; }
                    Targets = Valid;
                }
                else if (bAttackDie ? !CheckIdentity(State.ScoutAttackRoll.GetValue()) : !CheckIdentity(State.TacticalDraw.GetValue()))
                { return false; }
                // Reused option IDs must not authorize an old request.
                const FString Current = State.RequestId;
                State.RequestId = TEXT("view-request-") + FString::ChrN(64, Current.EndsWith(TEXT("b")) ? TEXT('c') : TEXT('b'));
                if (!RejectStale()) { return false; }
                State.RequestId = Current;
                State.Options[Selection].Id = TEXT("other-option");
                if (!RejectStale()) { return false; }
                State.Options[Selection].Id = Selected;
            }
            else if (!CheckIdentity(State.OverwatchArmour.GetValue())) { return false; }
        }
        State.ProjectionRevision = INDEX_NONE;
        Client->SelectOfferedOption(Selected);
        if (!Test.TestTrue(TEXT("Stale projection cannot dispatch"), Attempts.IsEmpty() && Access::PendingBody(Client.Get()).IsEmpty()))
        { return false; }
        State.ProjectionRevision = Before;
        if (bResolve)
        {
            const auto Delivery = State.ResolveTargets;
            if (!Test.TestTrue(TEXT("Resolve exactly once, without sending a weapon group"),
                Delivery && Client->SubmitResolveTarget(*Delivery, Selection) && !State.ResolveTargets &&
                !Client->SubmitResolveTarget(*Delivery, Selection) && !Client->SubmitResolveTarget(*Delivery, 1 - Selection)))
            { return false; }
        }
        else if (bUnshakeable)
        {
            if (!Test.TestTrue(TEXT("Confirm only once"), Review.Begin(State, Selected) && Review.Confirm(*Client) &&
                !Review.Confirm(*Client) && !State.Unshakeable && !Review.IsCurrent(State))) { return false; }
        }
        else { Client->SelectOfferedOption(Selected); }
        const FString Original = Access::PendingBody(Client.Get());
        Client->SelectOfferedOption(Selected);
        const auto PlayerPost = [&]() { return Attempts.Last().bMutation && !Attempts.Last().bAdministrator &&
            Attempts.Last().Verb == TEXT("POST") && Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/commands"); };
        Wire::FCommandEnvelope Command;
        if (!Test.TestTrue(TEXT("One finite POST retires all controls"), Attempts.Num() == 1 && PlayerPost() &&
            !State.FightStart && !State.Impact && !State.ChargeTarget && !State.WeaponGroups && !State.ScoutAllocation && !State.OverwatchArmour && !State.ScoutAttackRoll &&
            !State.Cleanse && !State.AbilityModes && !State.Punishment && !State.TacticalDraw && !State.NewOrders && !State.MissionReplacement && State.TacticalCards.IsEmpty() && State.Options.IsEmpty() && State.RequestId.IsEmpty() &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.SubmissionKind.Equals(TEXT("finite_option"), ESearchCase::CaseSensitive) &&
            Command.Json->GetObjectField(TEXT("submission"))->Values.Num() == 2 &&
            Command.SessionId.Equals(Id, ESearchCase::CaseSensitive) && Command.ExpectedSessionRevision == Before &&
            Command.RequestId && Command.RequestId->Equals(Pending->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) &&
            Command.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")).Equals(Issued, ESearchCase::CaseSensitive)))
        { return false; }

        const auto Reply = [&](EReply Kind)
        {
            if (Kind == EReply::Transport) { Access::CommandReply(Client.Get(), 503, FString()); return; }
            const bool bRejected = Kind == EReply::Rejected || Kind == EReply::Recorded;
            const int32 Revision = Kind == EReply::Rejected || Kind == EReply::NoAdvance ? Before : Advanced;
            Metadata->SetNumberField(TEXT("session_revision"), Revision);
            Metadata->SetStringField(TEXT("game_id"), Kind == EReply::WrongGame ? FString(TEXT("other-game")) : Game);
            Access::CommandReply(Client.Get(), bRejected ? 422 : 200, FString::Printf(TEXT(R"({
                "schema_version":"session-command-outcome-v47-contract","operation":"submit_finite_decision",
                "command_id":"%s","accepted":%s,"committed":%s,"outcome_code":"%s","session":%s,
                "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"%s",
                    "event_cursor":"%s","projection_state_hash":"%s"},
                "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
            })"), *Command.CommandId, bRejected ? TEXT("false") : TEXT("true"),
                (Kind == EReply::Rejected || Kind == EReply::Uncommitted) ? TEXT("false") : TEXT("true"),
                bRejected ? TEXT("proposal_invalid") : TEXT("command_committed"), *DeclarationWire(Metadata), Revision, Viewer,
                *Cursor, *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor));
        };
        Reply(First);
        Client->Refresh();
        Client->SelectOfferedOption(Selected);
        Test.TestTrue(TEXT("No automatic retry, replacement or handoff"), Attempts.Num() == 1 && !Client->CanRefresh() &&
            !Client->CanBeginPlayerHandoff() && !State.FightStart && !State.Impact && !State.ChargeTarget && !State.WeaponGroups && !State.ScoutAllocation && !State.OverwatchArmour && !State.ScoutAttackRoll &&
            !State.Cleanse && !State.AbilityModes && !State.Punishment && !State.TacticalDraw && !State.NewOrders && !State.MissionReplacement && State.TacticalCards.IsEmpty() && State.Options.IsEmpty() && State.AcceptedActionCount == 0 &&
            Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
        if (First == EReply::Rejected || First == EReply::Recorded)
        {
            Client->ReconcileUnknown();
            Test.TestTrue(TEXT("A known 422 cannot replay, even when recorded"), Attempts.Num() == 1 && !State.bUnknown &&
                !State.bCanReconcile && State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
                State.bLastCommandCommitted == (First == EReply::Recorded) && State.LastHttpStatus == 422 &&
                State.SessionRevision == (First == EReply::Recorded ? Advanced : Before) && State.Error.Contains(TEXT("proposal_invalid")));
        }
        else
        {
            Test.TestTrue(TEXT("Unusable receipt leaves the player at the original revision"), State.bUnknown && State.bCanReconcile &&
                !State.bLastCommandHasOutcome && State.SessionRevision == Before);
            Client->ReconcileUnknown();
            Test.TestTrue(TEXT("Explicit reconciliation keeps the original command"), Attempts.Num() == 2 && PlayerPost() &&
                Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
            Reply(EReply::Accepted);
            Reply(EReply::Accepted); // Late duplicate callback must not count twice or start another read.
            Client->ReconcileUnknown();
            Test.TestTrue(TEXT("Only a matching committed advance clears the lock and reads the player's view"), !State.bUnknown &&
                !State.bCanReconcile && State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
                State.SessionRevision == Advanced && State.ProjectionRevision == Before && Access::PendingBody(Client.Get()).IsEmpty() &&
                Attempts.Num() == 3 && Attempts.Last().Verb == TEXT("GET") && !Attempts.Last().bAdministrator &&
                !Attempts.Last().bMutation && Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection"));
            if (bCleanseStart)
            {
                TSharedPtr<FJsonObject> After;
                if (!Wire::ParseObject(Projection, After, Error) || !LiveCoreCleanseTest::NextRequest(After, Advanced))
                { return false; }
                Access::ProjectionReply(Client.Get(), 200, DeclarationWire(After));
                Test.TestTrue(TEXT("One committed Start leaves the vehicle choice open and retires the original buttons"),
                    Attempts.Num() == 3 && State.ProjectionRevision == Advanced && State.AcceptedActionCount == 1 &&
                    State.bLastCommandAccepted && State.bLastCommandCommitted && State.Error.IsEmpty() &&
                    !State.RequestId.Equals(Pending->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) &&
                    LiveCoreCleanseTest::OnlyVehicle(State));
                Client->SelectOfferedOption(Selected);
                Test.TestTrue(TEXT("An old Start cannot submit under the new request"),
                    Attempts.Num() == 3 && Access::PendingBody(Client.Get()).IsEmpty() && State.AcceptedActionCount == 1);
            }
            if (bTerror && Attack != 0)
            {
                // RequestAttemptForTests intercepts the GET. Deliver its
                // projection callback with the accepted choice but no range.
                LiveCoreAttackOutcome::FRead Missing;
                Missing.Choice.bFightUse = true;
                TSharedPtr<FJsonObject> After;
                if (!Wire::ParseObject(Projection, After, Error)) { return false; }
                After->SetNumberField(TEXT("session_revision"), Advanced);
                Access::ProjectionReply(Client.Get(), 200, DeclarationWire(After), MoveTemp(Missing));
                Test.TestTrue(TEXT("No range keeps acceptance explicit and never fetches unscoped events"),
                    Attempts.Num() == 3 && State.ProjectionRevision == Advanced && State.bLastCommandAccepted &&
                    State.bLastCommandCommitted && !State.ShockOutcome && State.Status.Contains(TEXT("Battle-shock history unavailable")));
            }
        }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCleanseReceipts494Test,
    "Warhammer.LiveCore.Unit.Shooting.CleanseReceipts494", CreationFlags)
bool FLiveCoreCleanseReceipts494Test::RunTest(const FString&)
{
    // Keep both blocked-HTTP checks for the original ten-model board.
    return CheckScoutReceipt(*this, EScoutReceipt::Cleanse, 0) && CheckScoutReceipt(*this, EScoutReceipt::Cleanse, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCleanseStartReceipts494Test,
    "Warhammer.LiveCore.Unit.Shooting.CleanseStartReceipts494", CreationFlags)
bool FLiveCoreCleanseStartReceipts494Test::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::CleanseStart, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreUnshakeableReceipts494Test,
    "Warhammer.LiveCore.Unit.Command.UnshakeableReceipts494", CreationFlags)
bool FLiveCoreUnshakeableReceipts494Test::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::Unshakeable, 0) &&
        CheckScoutReceipt(*this, EScoutReceipt::Unshakeable, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAbilityModesReceipts494Test,
    "Warhammer.LiveCore.Unit.Command.AbilityModesReceipts494", CreationFlags)
bool FLiveCoreAbilityModesReceipts494Test::RunTest(const FString&)
{
    for (int32 Selection = 0; Selection < 3; ++Selection)
    {
        if (!CheckScoutReceipt(*this, EScoutReceipt::AbilityModes, Selection)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePunishmentReceipts494Test,
    "Warhammer.LiveCore.Unit.Command.PunishmentReceipts494", CreationFlags)
bool FLiveCorePunishmentReceipts494Test::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::Punishment);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightPairReceiptsTest,
    "Warhammer.LiveCore.Unit.Fight.TargetPairReceipts494", CreationFlags)
bool FLiveCoreFightPairReceiptsTest::RunTest(const FString&)
{
    for (int32 Selection = 0; Selection != 3; ++Selection)
    {
        if (!CheckScoutReceipt(*this, EScoutReceipt::TerrorPair, Selection)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreImpactPairReceiptsTest,
    "Warhammer.LiveCore.Unit.Charge.ImpactPairReceipts494", CreationFlags)
bool FLiveCoreImpactPairReceiptsTest::RunTest(const FString&)
{
    for (int32 Selection = 0; Selection != 3; ++Selection)
    {
        if (!CheckScoutReceipt(*this, EScoutReceipt::ImpactPair, Selection)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargePairReceiptsTest,
    "Warhammer.LiveCore.Unit.Charge.PairReceipts494", CreationFlags)
bool FLiveCoreChargePairReceiptsTest::RunTest(const FString&)
{
    for (int32 Selection = 0; Selection != 4; ++Selection)
    {
        if (!CheckScoutReceipt(*this, EScoutReceipt::ChargeTargets, Selection)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMissionReplaceReceiptsTest,
    "Warhammer.LiveCore.Unit.Command.MissionReplaceReceipts494", CreationFlags)
bool FLiveCoreMissionReplaceReceiptsTest::RunTest(const FString&)
{
    for (int32 Choice = 0; Choice < 3; ++Choice)
    {
        if (!CheckScoutReceipt(*this, EScoutReceipt::Replace, Choice)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNewOrdersReceiptsTest,
    "Warhammer.LiveCore.Unit.Command.NewOrdersReceipts494", CreationFlags)
bool FLiveCoreNewOrdersReceiptsTest::RunTest(const FString&)
{
    for (int32 Choice = 0; Choice < 3; ++Choice)
    {
        if (!CheckScoutReceipt(*this, EScoutReceipt::Orders, Choice)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalDrawReceiptsTest,
    "Warhammer.LiveCore.Unit.Command.TacticalDrawReceipts494", CreationFlags)
bool FLiveCoreTacticalDrawReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::Tactical);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutWoundReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.ScoutWoundReceipts494", CreationFlags)
bool FLiveCoreScoutWoundReceiptsTest::RunTest(const FString&)
{
    for (int32 Attack : {1, 2})
    {
        if (!CheckScoutReceipt(*this, EScoutReceipt::WoundKeep, Attack) ||
            !CheckScoutReceipt(*this, EScoutReceipt::WoundReroll, Attack)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalHitReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalHitReceipts494", CreationFlags)
bool FLiveCoreNormalHitReceiptsTest::RunTest(const FString&)
{
    for (int32 Attack : {1, 2})
    {
        if (!CheckScoutReceipt(*this, EScoutReceipt::NormalHitKeep, Attack) ||
            !CheckScoutReceipt(*this, EScoutReceipt::NormalHitReroll, Attack)) { return false; }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAssaultOrderReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.AssaultOrderReceipts494", CreationFlags)
bool FLiveCoreAssaultOrderReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::AssaultGroup);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalOrderReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalOrderReceipts494", CreationFlags)
bool FLiveCoreNormalOrderReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::NormalGroup);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondTurnOrderReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.SecondTurnOrderReceipts494", CreationFlags)
bool FLiveCoreSecondTurnOrderReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::SecondTurnGroup);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreResolveTargetReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.ResolveTargetReceipts494", CreationFlags)
bool FLiveCoreResolveTargetReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::ResolveTargets, 0) &&
        CheckScoutReceipt(*this, EScoutReceipt::ResolveTargets, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchOrderReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchOrderReceipts494", CreationFlags)
bool FLiveCoreOverwatchOrderReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::Group);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchKeepReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchKeepReceipts494", CreationFlags)
bool FLiveCoreOverwatchKeepReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::Keep);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchRerollReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchRerollReceipts494", CreationFlags)
bool FLiveCoreOverwatchRerollReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::Reroll);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutAllocationReceiptsTest,
    "Warhammer.LiveCore.Unit.Shooting.ScoutAllocationReceipts494", CreationFlags)
bool FLiveCoreScoutAllocationReceiptsTest::RunTest(const FString&)
{
    return CheckScoutReceipt(*this, EScoutReceipt::Allocate);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeDeclineReceiptTest,
    "Warhammer.LiveCore.Unit.Charge.DeclineReceipts494", CreationFlags)
bool FLiveCoreChargeDeclineReceiptTest::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    using namespace Warhammer::LiveCore;
    namespace Wire = Warhammer::Migration::E01;
    FString Legacy, Id;
    if (!LoadActivePlayerMetadata(*this, Legacy, Id)) { return false; }
    Legacy.ReplaceInline(TEXT("player-a"), TEXT("player-b"));
    FString Active = Legacy.Replace(TEXT("49.3.0"), TEXT("49.4.0"));
    Active.ReplaceInline(TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"),
        TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    TSharedPtr<FJsonObject> Metadata;
    Wire::FReadError Error;
    if (!TestTrue(TEXT("Synthetic B metadata"), Wire::ParseObject(Active, Metadata, Error))) { return false; }
    const FString Game = Metadata->GetStringField(TEXT("game_id"));
    const FString Projection = LiveCoreChargeDeclineTest::Projection(*this, Id, Game);
    if (Projection.IsEmpty()) { return false; }
    const TArray<FDeploymentRow> Rows = {{TEXT("m5"), TEXT(""), TEXT(""), TEXT("180")}};
    FScopedOpenCredentials Credentials;
    enum class EReply { Transport, BareInvalid, WrongGame, NoAdvance, Recorded, Rejected, Accepted };
    for (const auto Reply : {EReply::Transport, EReply::BareInvalid, EReply::WrongGame,
        EReply::NoAdvance, EReply::Recorded, EReply::Rejected, EReply::Accepted})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, TEXT("player-b"));
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, Projection);
        const auto& State = Client->GetState();
        FDeploymentDraft Draft;
        if (!TestTrue(TEXT("Confirmation needs an explicit review"),
            Attempts.Num() == 2 && !Draft.ConfirmChargeDecline(*Client) &&
            Draft.ReviewChargeDecline(State, Rows) && !Draft.ReviewChargeDecline(State, Rows)))
        { return false; }
        Draft = FDeploymentDraft();
        TestTrue(TEXT("Cancel leaves both choices and sends nothing"), !Draft.ConfirmChargeDecline(*Client) &&
            Draft.ReviewChargeDecline(State, Rows) && Attempts.Num() == 2 && State.AcceptedActionCount == 0);
        Client->Refresh();
        Access::ProjectionReply(Client.Get(), 200, Projection);
        if (!TestTrue(TEXT("Stale confirmation cannot dispatch after an unchanged refresh"),
            !Draft.ConfirmChargeDecline(*Client) && Attempts.Num() == 3 && State.Deployment)) { return false; }
        Draft.OnSessionChanged(State);
        if (Reply == EReply::Transport)
        {
            const auto Default = MakeShared<FLiveCoreSession>(TEXT(""));
            Access::RecordAndBlockRequests(Default.Get(), Attempts);
            Default->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, TEXT("player-b"));
            Access::ExistingReply(Default.Get(), 200, Legacy, Id);
            Access::MutableState(Default.Get()) = State;
            TestTrue(TEXT("Even injected controls cannot send through a 49.3 session"),
                Draft.ReviewChargeDecline(State, Rows) && !Draft.ConfirmChargeDecline(*Default) && Attempts.Num() == 5);
            Default->Shutdown();
            Draft = FDeploymentDraft();
        }
        Attempts.Reset();
        const auto Offer = *State.Deployment;
        if (!TestTrue(TEXT("Review with a stray pose cannot send"), Draft.ReviewChargeDecline(State, Rows)))
        { return false; }
        Draft.Poses.AddDefaulted();
        TestTrue(TEXT("Decline cannot include coordinates"), !Draft.ConfirmChargeDecline(*Client) && Attempts.IsEmpty());
        Draft.Poses.Reset();
        if (!TestTrue(TEXT("B confirms once"), Draft.ConfirmChargeDecline(*Client))) { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Command;
        if (!TestTrue(TEXT("One player POST clears the editor and command controls"),
            Attempts.Num() == 1 && Attempts[0].bMutation && !Attempts[0].bAdministrator && Attempts[0].Verb == TEXT("POST") &&
            Attempts[0].Path == TEXT("/sessions/") + Id + TEXT("/commands") && !Draft.ConfirmChargeDecline(*Client) &&
            !State.Deployment && !State.PublicPoints && !State.bDisplayDeclineSnapshot && !Client->BeginPlayerHandoff() &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.ExpectedSessionRevision == Offer.Revision && Command.RequestId &&
            Command.RequestId->Equals(Offer.RequestId, ESearchCase::CaseSensitive))) { return false; }

        const FString Invalid = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics","error":{
            "code":"proposal_invalid","message":"Unbound test error."}})");
        if (Reply == EReply::Transport) { Access::CommandReply(Client.Get(), 503, FString()); }
        else if (Reply == EReply::BareInvalid)
        {
            Access::CommandReply(Client.Get(), 422, Invalid);
            TestTrue(TEXT("Bare 422 stays unresolved"), State.Error.Contains(TEXT("HTTP 422")) &&
                State.Error.Contains(TEXT("proposal_invalid")));
        }
        else
        {
            const bool bRejected = Reply == EReply::Recorded || Reply == EReply::Rejected;
            const int32 Revision = Reply == EReply::NoAdvance || Reply == EReply::Rejected ? 72 : 98;
            Metadata->SetNumberField(TEXT("session_revision"), Revision);
            Metadata->SetStringField(TEXT("game_id"), Reply == EReply::WrongGame ? FString(TEXT("other-game")) : Game);
            FString Session;
            FJsonSerializer::Serialize(Metadata.ToSharedRef(), TJsonWriterFactory<>::Create(&Session));
            const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
            Access::CommandReply(Client.Get(), bRejected ? 422 : 200, FString::Printf(TEXT(R"({
                "schema_version":"session-command-outcome-v47-contract","operation":"submit_parameterized_decision",
                "command_id":"%s","accepted":%s,"committed":%s,"outcome_code":"%s","session":%s,
                "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"player-b",
                    "event_cursor":"%s","projection_state_hash":"%s"},
                "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
            })"), *Command.CommandId, bRejected ? TEXT("false") : TEXT("true"),
                Reply == EReply::Rejected ? TEXT("false") : TEXT("true"),
                bRejected ? TEXT("proposal_invalid") : TEXT("command_committed"), *Session, Revision, *Cursor,
                *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor));
            if (bRejected)
            {
                Client->Refresh();
                Client->ReconcileUnknown();
                TestTrue(TEXT("Known rejection blocks replay, refresh, handoff and a second decision"),
                    State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bUnknown && !State.bCanReconcile &&
                    State.bLastCommandCommitted == (Reply == EReply::Recorded) && State.AcceptedActionCount == 0 &&
                    State.LastHttpStatus == 422 && State.Error.Contains(TEXT("proposal_invalid")) &&
                    State.Status.Contains(TEXT("Charge Move")) && State.SessionRevision == Revision &&
                    !Client->BeginPlayerHandoff() && Attempts.Num() == 1 && !Draft.ConfirmChargeDecline(*Client));
                Client->Shutdown();
                continue;
            }
            if (Reply == EReply::Accepted)
            {
                TestTrue(TEXT("Only a matching newer receipt retires the decline and reads B's projection"),
                    State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
                    State.SessionRevision == Revision && !State.PublicPoints && !State.Deployment &&
                    Access::PendingBody(Client.Get()).IsEmpty() && Attempts.Num() == 2 &&
                    Attempts.Last().Verb == TEXT("GET") && !Attempts.Last().bAdministrator &&
                    Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection"));
                Client->Shutdown();
                continue;
            }
            TestTrue(TEXT("Unusable success retains its HTTP status and a specific reason"),
                State.LastHttpStatus == 200 && State.Error.Contains(TEXT("HTTP 200")) &&
                State.Error.Contains(TEXT("Charge Move decline receipt")));
        }
        Client->Refresh();
        TestTrue(TEXT("No usable receipt keeps only reconciliation"), State.bUnknown && State.bCanReconcile &&
            !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && State.AcceptedActionCount == 0 &&
            State.SessionRevision == Offer.Revision && !State.Deployment && !Draft.ConfirmChargeDecline(*Client) &&
            !Client->BeginPlayerHandoff() && Attempts.Num() == 1);
        Client->ReconcileUnknown();
        TestTrue(TEXT("Only explicit reconciliation repeats the original bytes"), Attempts.Num() == 2 &&
            Attempts[1].bMutation && !Attempts[1].bAdministrator && Attempts[1].Path == Attempts[0].Path &&
            Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
        if (Reply == EReply::BareInvalid)
        {
            Access::CommandReply(Client.Get(), 422, Invalid);
            TestTrue(TEXT("A second bare 422 cannot enter editable path recovery"), State.bUnknown &&
                State.bCanReconcile && Attempts.Num() == 2 && !State.Deployment && !Client->CanRefresh() &&
                Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
        }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounterRetained494Test,
    "Warhammer.LiveCore.Unit.Fight.CounterRetained494", CreationFlags)
bool FLiveCoreCounterRetained494Test::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    TArray<FOpenRequestAttempt> Attempts;
    const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
    Access::RecordAndBlockRequests(Client.Get(), Attempts);
    Access::SeedPrivateDisplay(Client.Get());
    auto& State = Access::MutableState(Client.Get());
    State.Options.Reset();
    State.RequestType = TEXT("submit_stratagem_target_proposal");
    State.DecisionPresentation = ELiveCoreDecisionPresentation::Counteroffensive;
    const auto Offer = MakeShared<FLiveCoreCounterOffer>(FLiveCoreCounterOffer{
        {State.SessionId, State.ViewerPlayerId, State.RequestId, State.SessionRevision, State.ProjectionVersion, false},
        TEXT("Alpha"), 2});
    State.Counteroffensive = Offer;
    const auto Default = MakeShared<FLiveCoreSession>(TEXT(""));
    Access::RecordAndBlockRequests(Default.Get(), Attempts);
    Access::MutableState(Default.Get()) = State;
    TestFalse(TEXT("Default profile blocks the 49.4 offer"), Default->DeclineStratagem(*Offer));
    Default->Shutdown();
    const auto Copy = *Offer;
    TestFalse(TEXT("Matching fields cannot replace the current control"), Client->DeclineStratagem(Copy));
    State.bHandoffPending = true;
    TestFalse(TEXT("Blocked behind the privacy screen"), Client->DeclineStratagem(*Offer));
    State.bHandoffPending = false;
    State.ProjectionRevision++;
    TestFalse(TEXT("Mismatched projection revision"), Client->DeclineStratagem(*Offer));
    State.ProjectionRevision--;
    TestTrue(TEXT("No stale or foreign dispatch"), Attempts.IsEmpty());
    if (!TestTrue(TEXT("A can decline once"), Client->DeclineStratagem(*Offer))) { return false; }
    const FString Original = Access::PendingBody(Client.Get());
    TestTrue(TEXT("Only the player command was sent"), Attempts.Num() == 1 && Attempts[0].bMutation &&
        !Attempts[0].bAdministrator && Attempts[0].Verb == TEXT("POST") &&
        Attempts[0].Path == TEXT("/sessions/") + State.SessionId + TEXT("/commands") &&
        !State.CurrentDecline() && !State.bDisplayDeclineSnapshot && !Client->DeclineStratagem(*Offer));
    Access::CommandReply(Client.Get(), 503, FString());
    Client->Refresh();
    TestTrue(TEXT("Uncertain response retains the original without refresh or retry"), State.bUnknown &&
        State.bCanReconcile && !State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
        !State.bLastCommandCommitted && State.LastHttpStatus == 503 && State.AcceptedActionCount == 9 &&
        !Client->BeginPlayerHandoff() && !Client->DeclineStratagem(*Offer) && !State.CurrentDecline() &&
        State.SessionRevision == Offer->Revision && Attempts.Num() == 1 && !Original.IsEmpty() &&
        Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
    Client->ReconcileUnknown();
    TestTrue(TEXT("Explicit reconciliation reuses the retained bytes"), Attempts.Num() == 2 &&
        Attempts[1].Path == Attempts[0].Path && Attempts[1].bMutation && !Attempts[1].bAdministrator &&
        Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchRetained494Test,
    "Warhammer.LiveCore.Unit.Overwatch.Retained494", CreationFlags)
bool FLiveCoreOverwatchRetained494Test::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    namespace Wire = Warhammer::Migration::E01;
    FString Active, Id;
    if (!LoadActivePlayerMetadata(*this, Active, Id)) { return false; }
    Active.ReplaceInline(TEXT("49.3.0"), TEXT("49.4.0"));
    Active.ReplaceInline(TEXT("c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"),
        TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    FScopedOpenCredentials Credentials;
    enum class EReply { Transport, Schema, WrongGame, SameRevision, Recorded, Rejected, Accepted };
    for (const auto Reply : {EReply::Transport, EReply::Schema, EReply::WrongGame, EReply::SameRevision,
        EReply::Recorded, EReply::Rejected, EReply::Accepted})
    {
        const bool bSchemaError = Reply == EReply::Schema;
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id);
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        if (!TestTrue(TEXT("Verified game before synthetic offer"), Client->GetState().bHasSession)) { return false; }
        Attempts.Reset();
        Access::SeedPrivateDisplay(Client.Get());
        auto& State = Access::MutableState(Client.Get());
        State.SessionId = Id;
        State.Options.Reset();
        State.RequestType = TEXT("submit_stratagem_target_proposal");
        State.DecisionPresentation = ELiveCoreDecisionPresentation::Overwatch;
        const auto Legacy = MakeShared<FLiveCoreDeclineOffer>(FLiveCoreDeclineOffer{
            State.SessionId, State.ViewerPlayerId, State.RequestId, State.SessionRevision, State.ProjectionVersion});
        State.Overwatch = Legacy;
        TestFalse(TEXT("A 49.3 diagnostic cannot make a 49.4 choice"), Client->DeclineStratagem(*Legacy));
        const auto Offer = MakeShared<FLiveCoreDeclineOffer>(*Legacy);
        Offer->bDiagnostic = false;
        State.Overwatch = Offer;
        const auto Default = MakeShared<FLiveCoreSession>(TEXT(""));
        Access::RecordAndBlockRequests(Default.Get(), Attempts);
        Access::MutableState(Default.Get()) = State;
        TestFalse(TEXT("A 49.4 offer cannot dispatch on the default"), Default->DeclineStratagem(*Offer));
        TestTrue(TEXT("Both foreign profiles were blocked before traffic"), Attempts.IsEmpty());
        Default->Shutdown();
        if (!TestTrue(TEXT("Dispatch once"), Client->DeclineStratagem(*Offer))) { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        TestTrue(TEXT("No stale controls or diagnostic snapshot"), !State.CurrentDecline() &&
            !State.bDisplayDeclineSnapshot && !Client->DeclineStratagem(*Offer));
        if (bSchemaError)
        {
            Access::CommandReply(Client.Get(), 400, TEXT(R"({"schema_version":"error-envelope-v2-diagnostics","error":{
                "code":"canonical_schema_invalid","message":"Unexpected schema failure at $.submission."}})"));
            TestTrue(TEXT("Preserve the actual unexpected error"), State.Error.Contains(TEXT("HTTP 400")) &&
                State.Error.Contains(TEXT("canonical_schema_invalid")) && State.Error.Contains(TEXT("$.submission")));
        }
        else if (Reply == EReply::Transport) { Access::CommandReply(Client.Get(), 503, FString()); }
        else
        {
            TSharedPtr<FJsonObject> Metadata, Command;
            Wire::FReadError Error;
            if (!Wire::ParseObject(Active, Metadata, Error) || !Wire::ParseObject(Original, Command, Error))
            { AddError(TEXT("Invalid receipt control.")); return false; }
            const bool bRejection = Reply == EReply::Recorded || Reply == EReply::Rejected;
            const int32 Revision = Reply == EReply::SameRevision || Reply == EReply::Rejected ? 2 : 7;
            Metadata->SetNumberField(TEXT("session_revision"), Revision);
            if (Reply == EReply::WrongGame) { Metadata->SetStringField(TEXT("game_id"), TEXT("different-game")); }
            FString Session;
            FJsonSerializer::Serialize(Metadata.ToSharedRef(), TJsonWriterFactory<>::Create(&Session));
            const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
            Access::CommandReply(Client.Get(), bRejection ? 422 : 200, FString::Printf(TEXT(R"({
                "schema_version":"session-command-outcome-v47-contract","operation":"submit_parameterized_decision",
                "command_id":"%s","accepted":%s,"committed":%s,"outcome_code":"%s","session":%s,
                "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"player-a",
                    "event_cursor":"%s","projection_state_hash":"%s"},
                "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
            })"), *Command->GetStringField(TEXT("command_id")), bRejection ? TEXT("false") : TEXT("true"),
                Reply == EReply::Rejected ? TEXT("false") : TEXT("true"),
                bRejection ? TEXT("proposal_invalid") : TEXT("command_committed"), *Session, Revision, *Cursor,
                *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor));
            if (bRejection)
            {
                Client->Refresh();
                Client->ReconcileUnknown();
                TestTrue(TEXT("Known rejection retains the exact decline without retry or continuation"),
                    !State.bUnknown && !State.bCanReconcile && State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
                    State.bLastCommandCommitted == (Reply == EReply::Recorded) && State.AcceptedActionCount == 9 &&
                    State.SessionRevision == Revision && State.LastHttpStatus == 422 && State.Error.Contains(TEXT("HTTP 422")) &&
                    State.Error.Contains(TEXT("proposal_invalid")) && !Client->CanRefresh() && !Client->BeginPlayerHandoff() &&
                    !Client->DeclineStratagem(*Offer) && Attempts.Num() == 1 &&
                    Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
                Client->Shutdown();
                continue;
            }
            if (Reply == EReply::Accepted)
            {
                TestTrue(TEXT("A matching advance accepts once and requests a fresh view"),
                    !State.bUnknown && State.bLastCommandAccepted && State.bLastCommandCommitted &&
                    State.AcceptedActionCount == 10 && Access::PendingBody(Client.Get()).IsEmpty() &&
                    Attempts.Num() == 2 && Attempts.Last().Verb == TEXT("GET") && Attempts.Last().Path.EndsWith(TEXT("/projection")));
                Client->Shutdown();
                continue;
            }
            TestTrue(TEXT("Contradictory success preserves HTTP status and reason"), State.LastHttpStatus == 200 &&
                State.Error.Contains(TEXT("HTTP 200")) && State.Error.Contains(TEXT("Decline receipt")));
        }
        Client->Refresh();
        TestTrue(TEXT("No receipt, handoff, retry or further action"), State.bUnknown &&
            State.bCanReconcile == !bSchemaError && !State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
            !State.bLastCommandCommitted && !State.bDisplayDeclineSnapshot && State.AcceptedActionCount == 9 &&
            State.SessionRevision == Offer->Revision && !Client->BeginPlayerHandoff() &&
            !Client->DeclineStratagem(*Offer) && Attempts.Num() == 1);
        Client->ReconcileUnknown();
        TestTrue(TEXT("Only explicit reconciliation can resend an uncertain command"), Attempts.Num() == (bSchemaError ? 1 : 2) &&
            !Original.IsEmpty() && Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
        for (const auto& Attempt : Attempts)
        {
            TestTrue(TEXT("Player command only"), Attempt.bMutation && !Attempt.bAdministrator &&
                Attempt.Verb == TEXT("POST") && Attempt.Path == TEXT("/sessions/") + Id + TEXT("/commands"));
        }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchReconcileTest,
    "Warhammer.LiveCore.Unit.Overwatch.RetainedDecline", CreationFlags)
bool FLiveCoreOverwatchReconcileTest::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    for (const bool bSchemaError : {true, false})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT(""));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Access::SeedPrivateDisplay(Client.Get());
        auto& State = Access::MutableState(Client.Get());
        State.Options.Reset();
        State.RequestType = TEXT("submit_stratagem_target_proposal");
        State.DecisionPresentation = ELiveCoreDecisionPresentation::Overwatch;
        const auto Offer = MakeShared<FLiveCoreDeclineOffer>(FLiveCoreDeclineOffer{
            State.SessionId, State.ViewerPlayerId, State.RequestId, State.SessionRevision, State.ProjectionVersion});
        State.Overwatch = Offer;
        const auto Stale = *Offer;
        TestFalse(TEXT("Copied old control cannot submit"), Client->DeclineStratagem(Stale));
        State.bBusy = true;
        TestFalse(TEXT("Busy blocks the current control"), Client->DeclineStratagem(*Offer));
        State.bBusy = false;
        if (!TestTrue(TEXT("Responder confirms once"), Client->DeclineStratagem(*Offer))) { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        const auto Visible = [&]() { return Warhammer::LiveCore::ShowDeclineSnapshot(State, Offer->SessionId, Offer->ViewerId, Offer->ProjectionVersion); };
        // The synthetic request interception returns before the real HTTP busy notification.
        State.bBusy = true;
        TestTrue(TEXT("Dispatch preserves only the current board without picking"), Visible() && !Warhammer::LiveCore::CanInspect(State));
        TestFalse(TEXT("Do not show another session"), Warhammer::LiveCore::ShowDeclineSnapshot(State, TEXT("other"), Offer->ViewerId, 7));
        TestFalse(TEXT("Do not show another viewer"), Warhammer::LiveCore::ShowDeclineSnapshot(State, Offer->SessionId, TEXT("player-b"), 7));
        TestFalse(TEXT("Do not show a previous projection"), Warhammer::LiveCore::ShowDeclineSnapshot(State, Offer->SessionId, Offer->ViewerId, 6));
        State.bHandoffPending = true;
        TestFalse(TEXT("Curtain overrides diagnostic"), Visible());
        State.bHandoffPending = false;
        State.bBusy = false;
        TestTrue(TEXT("No other control survives the post"), !State.Overwatch && State.Options.IsEmpty());
        TestFalse(TEXT("No double dispatch"), Client->DeclineStratagem(*Offer));
        if (bSchemaError)
        {
            Access::CommandReply(Client.Get(), 400, TEXT(R"({"schema_version":"error-envelope-v2-diagnostics","error":{"code":"canonical_schema_invalid","message":"session command envelope failed canonical schema validation at $.submission."}})"));
            TestTrue(TEXT("Unbound error is explicit"), State.Error.Contains(TEXT("HTTP 400")) &&
                State.Error.Contains(TEXT("canonical_schema_invalid")) && State.Error.Contains(TEXT("$.submission")));
        }
        else
        {
            Access::CommandReply(Client.Get(), 503, FString());
        }
        TestTrue(TEXT("Only the known schema error retains a read-only board"), Visible() == bSchemaError &&
            !Warhammer::LiveCore::CanInspect(State));
        TestTrue(TEXT("Uncertain rather than a receipt"), State.bUnknown && State.bCanReconcile == !bSchemaError &&
            !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted);
        TestTrue(TEXT("Same revision and action count"), State.SessionRevision == 2 && State.AcceptedActionCount == 9);
        TestFalse(TEXT("Handoff remains blocked"), Client->BeginPlayerHandoff());
        TestFalse(TEXT("No new decline"), Client->DeclineStratagem(*Offer));
        Client->Refresh();
        if (!TestEqual(TEXT("No automatic replay or read"), Attempts.Num(), 1)) { return false; }
        Client->ReconcileUnknown();
        if (!TestEqual(TEXT("Only a transport failure can be reconciled here"), Attempts.Num(), bSchemaError ? 1 : 2)) { return false; }
        TestTrue(TEXT("Retained exact original request"), !Original.IsEmpty() &&
            Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
        for (const auto& Attempt : Attempts)
        {
            TestTrue(TEXT("Player mutation only"), Attempt.bMutation && !Attempt.bAdministrator &&
                Attempt.Verb == TEXT("POST") && Attempt.Path == TEXT("/sessions/session-synthetic-handoff/commands"));
        }
        Client->Shutdown();
    }
    return true;
}

namespace LiveCoreDeploymentTest
{
FString VehicleAdvanceProjection(bool bOval, int32 Count, int32 Bonus);
FString ArrivalProjection494(int32 Count);
FString SquadProjection494(int32 Count);
}

namespace LiveCoreChargePairTest
{
bool BuildMove(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargePairMoveReceipts494Test,
    "Warhammer.LiveCore.Unit.Charge.PairMoveReceipts494", CreationFlags)
bool FLiveCoreChargePairMoveReceipts494Test::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    using LiveCoreDeclarationTest::DeclarationWire;
    namespace Wire = Warhammer::Migration::E01;
    FString Legacy, Id;
    TSharedPtr<FJsonObject> Metadata, Root;
    Wire::FReadError Error;
    if (!LoadActivePlayerMetadata(*this, Legacy, Id) || !LiveCoreChargePairTest::BuildMove(*this, Root) ||
        !TestTrue(TEXT("Synthetic player metadata"), Wire::ParseObject(Legacy, Metadata, Error))) { return false; }
    Root->SetStringField(TEXT("session_id"), Id);
    const FString Game = Root->GetStringField(TEXT("game_id"));
    const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
    const int32 Before = static_cast<int32>(Root->GetNumberField(TEXT("session_revision")));
    const int32 Advanced = Before + 7;
    Metadata->SetStringField(TEXT("game_id"), Game);
    Metadata->SetNumberField(TEXT("session_revision"), Before);
    Metadata->SetStringField(TEXT("server_contract_version"), TEXT("49.4.0"));
    Metadata->SetStringField(TEXT("engine_build_id"),
        TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    const FString Active = DeclarationWire(Metadata), Projection = DeclarationWire(Root);
    const TArray<FLiveCoreDeploymentPose> Poses = {{TEXT("m1"), FVector2D(8.25, 5), 0.0}};
    FScopedOpenCredentials Credentials;
    enum class EReply { Accepted, Stale, SameRevision, WrongGame, Invalid };
    for (const auto First : {EReply::Accepted, EReply::Stale, EReply::SameRevision, EReply::WrongGame, EReply::Invalid})
    {
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, TEXT("player-a"));
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, Projection);
        const auto& State = Client->GetState();
        if (!TestTrue(TEXT("A can review a move against both selected units"), Attempts.Num() == 2 &&
            State.Deployment && State.Deployment->IsChargeMove() && State.Deployment->bTwoReachable &&
            State.Deployment->ChargeDelivery.IsValid() && State.Deployment->ChargeDelivery->ProjectionVersion == State.ProjectionVersion &&
            State.Deployment->SecondChargeTargetId.Equals(TEXT("sentinel"), ESearchCase::CaseSensitive))) { return false; }
        const auto Old = *State.Deployment;
        // The delivery counter can repeat after passing the game to B and back to A.
        auto OtherDelivery = Old;
        OtherDelivery.ChargeDelivery = MakeShared<FLiveCoreChargeDelivery>(*Old.ChargeDelivery);
        if (!TestTrue(TEXT("A matching counter alone cannot authorize this review"),
            !Client->SubmitDeployment(OtherDelivery, Poses) && Attempts.Num() == 2)) { return false; }
        Client->Refresh();
        Access::ProjectionReply(Client.Get(), 200, Projection);
        if (!TestTrue(TEXT("An unchanged refresh invalidates the previous confirmation"), State.Deployment &&
            State.Deployment->Matches(Old) && State.Deployment->ChargeDelivery != Old.ChargeDelivery &&
            !Client->SubmitDeployment(Old, Poses) && Attempts.Num() == 3 && Access::PendingBody(Client.Get()).IsEmpty()))
        { return false; }
        const auto Offer = *State.Deployment;
        Attempts.Reset();
        if (!TestTrue(TEXT("Confirm the current Charge path"), Client->SubmitDeployment(Offer, Poses))) { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Command;
        if (!TestTrue(TEXT("One player POST retires the review and blocks handoff"),
            !State.Deployment && !Client->SubmitDeployment(Offer, Poses) && !Client->BeginPlayerHandoff() &&
            Attempts.Num() == 1 && Attempts[0].Verb == TEXT("POST") && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            Attempts[0].Path == TEXT("/sessions/") + Id + TEXT("/commands") &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.ExpectedSessionRevision == Before && Command.RequestId &&
            Command.RequestId->Equals(TEXT("view-request-Move"), ESearchCase::CaseSensitive))) { return false; }
        const auto Payload = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto& Targets = Payload->GetArrayField(TEXT("charge_target_unit_instance_ids"));
        if (!TestTrue(TEXT("The command preserves both targets in issued order"), Targets.Num() == 2 &&
            Targets[0]->AsString().Equals(TEXT("carrier"), ESearchCase::CaseSensitive) &&
            Targets[1]->AsString().Equals(TEXT("sentinel"), ESearchCase::CaseSensitive))) { return false; }

        const auto Receipt = [&](EReply Reply)
        {
            const int32 Revision = Reply == EReply::Stale ? Before - 1 : Reply == EReply::SameRevision ? Before : Advanced;
            Metadata->SetNumberField(TEXT("session_revision"), Revision);
            Metadata->SetStringField(TEXT("game_id"), Reply == EReply::WrongGame ? FString(TEXT("other-game")) : Game);
            Access::CommandReply(Client.Get(), 200, FString::Printf(TEXT(R"({
                "schema_version":"session-command-outcome-v47-contract","operation":"submit_parameterized_decision",
                "command_id":"%s","accepted":true,"committed":true,"outcome_code":"command_committed","session":%s,
                "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"player-a",
                    "event_cursor":"%s","projection_state_hash":"%s"},
                "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
            })"), *Command.CommandId, *DeclarationWire(Metadata), Revision, *Cursor,
                *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor));
        };
        if (First == EReply::Invalid) { Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply); }
        else { Receipt(First); }
        if (First != EReply::Accepted)
        {
            Client->Refresh();
            if (!TestTrue(TEXT("Unresolved move cannot refresh, switch players or submit again"),
                State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && !State.Deployment &&
                State.SessionRevision == Before && State.AcceptedActionCount == 0 && !Client->BeginPlayerHandoff() &&
                !Client->SubmitDeployment(Offer, Poses) && Attempts.Num() == 1 &&
                Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Explicit reconciliation repeats the original command"),
                Attempts.Num() == 2 && Attempts.Last().Verb == TEXT("POST") && Attempts.Last().bMutation &&
                !Attempts.Last().bAdministrator && Attempts.Last().Path == Attempts[0].Path &&
                Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive))) { return false; }
            if (First == EReply::Invalid)
            {
                Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
                if (!TestTrue(TEXT("Repeated 422 requests a player projection before editing"), State.bUnknown &&
                    !State.Deployment && Attempts.Num() == 3 && Attempts.Last().Verb == TEXT("GET") &&
                    !Attempts.Last().bAdministrator && Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection")))
                { return false; }
                Access::ProjectionReply(Client.Get(), 200, Projection);
                TestTrue(TEXT("The same offer reopens without restoring the old confirmation or counting a move"),
                    !State.bUnknown && !State.bCanReconcile && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0 &&
                    State.Deployment && State.Deployment->Matches(Offer) && !Client->SubmitDeployment(Offer, Poses) &&
                    Access::PendingBody(Client.Get()).IsEmpty() && Client->BeginPlayerHandoff() &&
                    DisplayClearedForHandoff(State) && Attempts.Num() == 3);
                Client->Shutdown();
                continue;
            }
            Receipt(EReply::Accepted);
        }
        if (!TestTrue(TEXT("Committed move retires the retained command"),
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            !State.bUnknown && !State.bCanReconcile && Access::PendingBody(Client.Get()).IsEmpty())) { return false; }
        Receipt(EReply::Accepted);
        TestTrue(TEXT("A committed same-game advance counts once and reads only the next projection"),
            Attempts.Num() == (First == EReply::Accepted ? 2 : 3) && Attempts.Last().Verb == TEXT("GET") &&
            !Attempts.Last().bAdministrator && Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection") &&
            State.AcceptedActionCount == 1 && State.SessionRevision == Advanced && !State.Deployment);
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreVehicleAdvanceReceiptsTest,
    "Warhammer.LiveCore.Unit.Advance.VehicleReceipts", CreationFlags)
bool FLiveCoreVehicleAdvanceReceiptsTest::RunTest(const FString&)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    using LiveCoreDeclarationTest::DeclarationWire;
    namespace Wire = Warhammer::Migration::E01;
    FString Active, Id;
    TSharedPtr<FJsonObject> Metadata;
    Wire::FReadError Error;
    if (!LoadActivePlayerMetadata(*this, Active, Id) ||
        !TestTrue(TEXT("Synthetic player metadata"), Wire::ParseObject(Active, Metadata, Error))) { return false; }
    const FString Game = Metadata->GetStringField(TEXT("game_id"));
    const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
    FScopedOpenCredentials Credentials;
    for (const bool bOval : {false, true})
    {
        const FString Projection = LiveCoreDeploymentTest::VehicleAdvanceProjection(bOval, 1, 4)
            .Replace(TEXT("session-test"), *Id).Replace(TEXT("game-1"), *Game);
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.3.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, TEXT("player-a"));
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, Projection);
        const auto& State = Client->GetState();
        if (!TestTrue(TEXT("Player A can review the vehicle Advance"), Attempts.Num() == 2 && State.Deployment &&
            (bOval ? State.Deployment->IsEllipticalAdvance() : State.Deployment->IsRectangularAdvance()))) { return false; }
        const auto Offer = *State.Deployment;
        const TArray<FLiveCoreDeploymentPose> Poses = {{TEXT("model-1"), FVector2D(10.5, 8), 123.5}};
        Attempts.Reset();
        if (!TestTrue(TEXT("Confirm the direct Advance"), Client->SubmitDeployment(Offer, Poses))) { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Command;
        if (!TestTrue(TEXT("One player POST submits the issued request at the current revision"),
            !State.Deployment && Attempts.Num() == 1 && Attempts[0].Verb == TEXT("POST") &&
            Attempts[0].bMutation && !Attempts[0].bAdministrator && Attempts[0].Path == TEXT("/sessions/") + Id + TEXT("/commands") &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.RequestId && Command.RequestId->Equals(Offer.RequestId, ESearchCase::CaseSensitive) &&
            Command.ExpectedSessionRevision == Offer.Revision)) { return false; }

        const auto Receipt = [&](const FString& GameId, int32 Revision)
        {
            Metadata->SetNumberField(TEXT("session_revision"), Revision);
            Metadata->SetStringField(TEXT("game_id"), GameId);
            Access::CommandReply(Client.Get(), 200, FString::Printf(TEXT(R"({
                "schema_version":"session-command-outcome-v47-contract","operation":"submit_parameterized_decision",
                "command_id":"%s","accepted":true,"committed":true,"outcome_code":"command_committed","session":%s,
                "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"player-a",
                    "event_cursor":"%s","projection_state_hash":"%s"},
                "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
            })"), *Command.CommandId, *DeclarationWire(Metadata), Revision, *Cursor,
                *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor));
        };
        for (const bool bWrongGame : {true, false})
        {
            const int32 Sent = Attempts.Num();
            if (bWrongGame) { Receipt(TEXT("other-game"), 37); }
            else { Receipt(Game, static_cast<int32>(Offer.Revision)); }
            Client->Refresh();
            if (!TestTrue(TEXT("Wrong game or unchanged revision leaves the Advance unresolved"),
                State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && !State.Deployment &&
                State.SessionRevision == Offer.Revision && State.AcceptedActionCount == 0 && !Client->BeginPlayerHandoff() &&
                !Client->SubmitDeployment(Offer, Poses) && Attempts.Num() == Sent &&
                Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Explicit reconciliation preserves the original command ID and path"),
                Attempts.Num() == Sent + 1 && Attempts.Last().Verb == TEXT("POST") && Attempts.Last().bMutation &&
                !Attempts.Last().bAdministrator && Attempts.Last().Path == Attempts[0].Path &&
                Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive))) { return false; }
        }
        Receipt(Game, 37);
        Receipt(Game, 37);
        TestTrue(TEXT("A matching committed Advance counts once and requests only the next player projection"),
            Attempts.Num() == 4 && Attempts.Last().Verb == TEXT("GET") && !Attempts.Last().bAdministrator &&
            Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection") && !State.bUnknown && !State.bCanReconcile &&
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == 1 && State.SessionRevision == 37 && !State.Deployment &&
            Access::PendingBody(Client.Get()).IsEmpty());
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArrivalReceipts494Test,
    "Warhammer.LiveCore.Unit.StrategicReserves.Receipts494", CreationFlags)
bool FLiveCoreArrivalReceipts494Test::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    using Choice = ELiveCorePlacementChoice;
    using LiveCoreDeclarationTest::DeclarationWire;
    namespace Wire = Warhammer::Migration::E01;
    FString Legacy, Id;
    TSharedPtr<FJsonObject> Metadata;
    Wire::FReadError Error;
    if (!LoadActivePlayerMetadata(*this, Legacy, Id) ||
        !TestTrue(TEXT("Synthetic player metadata"), Wire::ParseObject(Legacy, Metadata, Error))) { return false; }
    const FString Game = Metadata->GetStringField(TEXT("game_id"));
    const FString Cursor = Metadata->GetStringField(TEXT("event_cursor"));
    Metadata->SetStringField(TEXT("server_contract_version"), TEXT("49.4.0"));
    Metadata->SetStringField(TEXT("engine_build_id"),
        TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    const FString Active = DeclarationWire(Metadata);

    FScopedOpenCredentials Credentials;
    for (const auto Method : {Choice::DeepStrike, Choice::StrategicReserves, Choice::Offered})
    {
        const bool bSingle = Method == Choice::Offered;
        const FString Projection = (bSingle ? LiveCoreDeploymentTest::SquadProjection494(3)
            : LiveCoreDeploymentTest::ArrivalProjection494(3)).Replace(TEXT("session-test"), *Id).Replace(TEXT("game-1"), *Game);
        TArray<FOpenRequestAttempt> Attempts;
        const auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Access::RecordAndBlockRequests(Client.Get(), Attempts);
        Client->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, TEXT("player-a"));
        Access::ExistingReply(Client.Get(), 200, Active, Id);
        Access::ProjectionReply(Client.Get(), 200, Projection);
        const auto& State = Client->GetState();
        if (!TestTrue(TEXT("Only player metadata and projection reads"), Attempts.Num() == 2 &&
            State.Deployment && State.Deployment->ArrivalMethods && State.Deployment->RequiresArrivalChoice() == !bSingle)) { return false; }
        const auto Old = *State.Deployment;
        const auto Poses = DeploymentPoses(Old);
        Client->Refresh();
        Access::ProjectionReply(Client.Get(), 200, Projection);
        if (!TestTrue(TEXT("Refresh retires even an identical review"),
            State.Deployment && State.Deployment->Matches(Old) && !Client->SubmitDeployment(Old, Poses, Method) &&
            !Client->SubmitDeployment(*State.Deployment, Poses, bSingle ? Choice::DeepStrike : Choice::Offered) &&
            Attempts.Num() == 3 &&
            Access::PendingBody(Client.Get()).IsEmpty())) { return false; }

        const auto Offer = *State.Deployment;
        const auto Default = MakeShared<FLiveCoreSession>(TEXT(""));
        Access::RecordAndBlockRequests(Default.Get(), Attempts);
        Default->OpenExistingSession(TEXT("http://127.0.0.1:8765"), Id, TEXT("player-a"));
        Access::ExistingReply(Default.Get(), 200, Legacy, Id);
        Access::MutableState(Default.Get()) = State;
        TestTrue(TEXT("Even an injected current offer cannot dispatch on 49.3"),
            !Default->SubmitDeployment(Offer, Poses, Method) && Attempts.Num() == 5 &&
            Access::PendingBody(Default.Get()).IsEmpty());
        Default->Shutdown();
        Attempts.Reset();
        if (!TestTrue(TEXT("One reviewed arrival"), Client->SubmitDeployment(Offer, Poses, Method))) { return false; }
        const FString Original = Access::PendingBody(Client.Get());
        Wire::FCommandEnvelope Command;
        if (!TestTrue(TEXT("One player POST retires the offer and excludes duplicate confirmation"),
            !State.Deployment && !Client->SubmitDeployment(Offer, Poses, Method) && Attempts.Num() == 1 &&
            Attempts[0].Verb == TEXT("POST") && Attempts[0].bMutation && !Attempts[0].bAdministrator &&
            Attempts[0].Path == TEXT("/sessions/") + Id + TEXT("/commands") &&
            Wire::ReadCommandEnvelope(Original, Command, Error, Wire::EWireProfile::Contract49) &&
            Command.RequestId && Command.RequestId->Equals(Offer.RequestId, ESearchCase::CaseSensitive) &&
            Command.ExpectedSessionRevision == Offer.Revision)) { return false; }
        const bool bDrift = Method != Choice::DeepStrike;
        if (bDrift)
        {
            // Repeated bare rejection allows a check of the original scope. Drift
            // rules out restoring that draft, but cannot relax receipt identity.
            Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
            Client->ReconcileUnknown();
            Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
            if (!TestTrue(TEXT("Only explicit replay can trigger a verification read"),
                Attempts.Num() == 3 && Attempts.Last().Verb == TEXT("GET") && !Attempts.Last().bAdministrator &&
                State.bUnknown && !State.Deployment)) { return false; }
            Access::ProjectionReply(Client.Get(), 200, Projection.Replace(TEXT("max_x_inches\":44"), TEXT("max_x_inches\":45")));
            if (!TestTrue(TEXT("Changed board keeps the command unresolved"), State.bUnknown &&
                State.bCanReconcile && !State.Deployment && !State.bLastCommandHasOutcome)) { return false; }
            Client->ReconcileUnknown();
        }
        const auto Receipt = [&](const FString& GameId, int32 Revision)
        {
            Metadata->SetNumberField(TEXT("session_revision"), Revision);
            Metadata->SetStringField(TEXT("game_id"), GameId);
            Access::CommandReply(Client.Get(), 200, FString::Printf(TEXT(R"({
                "schema_version":"session-command-outcome-v47-contract","operation":"submit_parameterized_decision",
                "command_id":"%s","accepted":true,"committed":true,"outcome_code":"command_committed","session":%s,
                "checkpoint":{"session_revision":%d,"visibility_role":"player","viewer_player_id":"player-a",
                    "event_cursor":"%s","projection_state_hash":"%s"},
                "event_range":{"from_cursor":"synthetic-cursor","to_cursor":"%s"}
            })"), *Command.CommandId, *DeclarationWire(Metadata), Revision, *Cursor,
                *Metadata->GetStringField(TEXT("projection_state_hash")), *Cursor));
        };
        if (bDrift) { Receipt(TEXT("other-game"), 37); }
        else { Receipt(Game, 29); }
        const int32 Sent = bDrift ? 4 : 1;
        TestTrue(TEXT("Wrong game or missing visible advance cannot resolve the command"),
            Attempts.Num() == Sent && State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome &&
            State.SessionRevision == Offer.Revision && State.AcceptedActionCount == 0 && !Client->BeginPlayerHandoff());
        Client->ReconcileUnknown();
        TestTrue(TEXT("Explicit replay preserves the chosen method and original command ID"),
            Attempts.Num() == Sent + 1 && Attempts.Last().bMutation && !Attempts.Last().bAdministrator &&
            Attempts.Last().Path == Attempts[0].Path && Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
        Receipt(Game, 37);
        Receipt(Game, 37);
        TestTrue(TEXT("A matching visible advance counts once and reads the next player projection"),
            Attempts.Num() == Sent + 2 && Attempts.Last().Verb == TEXT("GET") && !Attempts.Last().bAdministrator &&
            Attempts.Last().Path == TEXT("/sessions/") + Id + TEXT("/projection") && !State.bUnknown &&
            State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == 1 &&
            State.SessionRevision == 37 && !State.Deployment && Access::PendingBody(Client.Get()).IsEmpty());
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentReconcileTest,
    "Warhammer.LiveCore.Unit.Deployment.ConfirmAndReconcile", CreationFlags)
bool FLiveCoreDeploymentReconcileTest::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    const auto Client = FLiveCoreSession::Create();
    TArray<FOpenRequestAttempt> Attempts;
    if (!SeedDeployment(*this, Client.Get(), Attempts, 5)) { return false; }
    const auto& State = Client->GetState();
    const auto Offer = State.Deployment.GetValue();
    // Selecting the unit already succeeded before this deployment request.
    Access::MutableState(Client.Get()).AcceptedActionCount = 1;
    auto Poses = DeploymentPoses(Offer);
    auto Changed = Offer;
    ++Changed.Revision;
    TestFalse(TEXT("Stale revision blocked"), Client->SubmitDeployment(Changed, Poses));
    Changed = Offer; Changed.Members.Last().ModelId = Offer.Members.Last().ModelId.ToUpper();
    TestFalse(TEXT("Case-changed model blocked"), Client->SubmitDeployment(Changed, Poses));
    Changed = Offer; Changed.Members.Last().RadiusInches += 0.125;
    TestFalse(TEXT("Changed footprint blocked"), Client->SubmitDeployment(Changed, Poses));
    Changed = Offer; Changed.Members.Swap(0, 4); Poses.Swap(0, 4);
    TestFalse(TEXT("Reordered offer and matching poses blocked"), Client->SubmitDeployment(Changed, Poses));
    Poses.Swap(0, 4);
    Changed = Offer; Changed.PlayerId = TEXT("player-b");
    TestFalse(TEXT("Other actor blocked"), Client->SubmitDeployment(Changed, Poses));
    Poses.Last().FacingDegrees = 360;
    TestFalse(TEXT("Invalid facing blocked"), Client->SubmitDeployment(Offer, Poses));
    Poses.RemoveAt(4);
    TestFalse(TEXT("Partial confirmation blocked"), Client->SubmitDeployment(Offer, Poses));
    Poses = DeploymentPoses(Offer);
    TestEqual(TEXT("Blocked submissions make no request"), Attempts.Num(), 0);
    if (!TestTrue(TEXT("Current deployment submitted"), Client->SubmitDeployment(Offer, Poses))) { return false; }
    const FString Original = Access::PendingBody(Client.Get());
    TestFalse(TEXT("Reviewed deployment has an envelope"), Original.IsEmpty());
    TestFalse(TEXT("Dispatch removes controls"), State.Deployment.IsSet());
    TestFalse(TEXT("Duplicate confirmation while pending is blocked"), Client->SubmitDeployment(Offer, Poses));
    Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
    TestTrue(TEXT("Unbound error keeps the command locked"), State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome);
    TestFalse(TEXT("No handoff while uncertain"), Client->BeginPlayerHandoff());
    TestFalse(TEXT("No fresh command while uncertain"), Client->SubmitDeployment(Offer, Poses));
    Client->Refresh();
    if (!TestEqual(TEXT("One dispatch and no automatic retry or refresh"), Attempts.Num(), 1)) { return false; }
    Client->ReconcileUnknown();
    TestTrue(TEXT("Replay retains identical command including ID"), Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
    Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
    if (!TestEqual(TEXT("Only explicit repeated invalidity triggers a verification read"), Attempts.Num(), 3)) { return false; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto& Post = Attempts[Index];
        TestTrue(TEXT("Both attempts are player commands"), Post.Verb == TEXT("POST") && Post.bMutation &&
            !Post.bAdministrator && Post.Path == TEXT("/sessions/session-test/commands"));
    }
    const auto& Read = Attempts[2];
    TestTrue(TEXT("Verification is a player projection GET"), Read.Verb == TEXT("GET") && !Read.bMutation &&
        !Read.bAdministrator && Read.Path == TEXT("/sessions/session-test/projection"));
    TestTrue(TEXT("No draft or outcome while verification is pending"), State.bUnknown && !State.Deployment.IsSet() && !State.bLastCommandHasOutcome);
    Access::ProjectionReply(Client.Get(), 200, LiveCoreDeploymentTest::Projection(5));
    TestTrue(TEXT("Unchanged scope restores the offer"), !State.bUnknown && !State.bCanReconcile && State.Deployment.IsSet() &&
        State.Deployment->Matches(Offer) && Access::PendingBody(Client.Get()).IsEmpty());
    TestTrue(TEXT("The original HTTP error and missing detail survive the read"), State.Error.Contains(TEXT("HTTP 422")) &&
        State.Error.Contains(TEXT("proposal_invalid")) && State.Error.Contains(TEXT("Detailed engine reasons were not supplied")));
    TestTrue(TEXT("No fabricated receipt or accepted action"), !State.bLastCommandHasOutcome && !State.bLastCommandCommitted &&
        !State.bLastCommandAccepted && State.RecordedCommandError.IsEmpty() && State.AcceptedActionCount == 1);
    TestEqual(TEXT("Restoration never submits automatically"), Attempts.Num(), 3);
    Client->Refresh();
    Access::ProjectionReply(Client.Get(), 200, LiveCoreDeploymentTest::Projection(5));
    TestTrue(TEXT("Refresh cannot report an earlier accepted choice as deployment success"),
        !State.Status.Contains(TEXT("accepted")) && State.AcceptedActionCount == 1 && !State.bLastCommandHasOutcome &&
        State.Deployment.IsSet() && State.Deployment->Matches(Offer));
    Poses.Last().PositionInches = FVector2D(7, 57);
    TestTrue(TEXT("Explicit new confirmation can send a corrected group"), Client->SubmitDeployment(Offer, Poses));
    TestEqual(TEXT("One corrected submission"), Attempts.Num(), 5);
    Client->Shutdown();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentUncertaintyTest,
    "Warhammer.LiveCore.Unit.Deployment.KeepAmbiguityLocked", CreationFlags)
bool FLiveCoreDeploymentUncertaintyTest::RunTest(const FString& Parameters)
{
    using Access = FLiveCoreSessionCreationTestAccess;
    {
        const auto Client = FLiveCoreSession::Create();
        int32 Requests = 0;
        Access::BlockRequests(Client.Get(), Requests);
        Access::RetainPending(Client.Get());
        Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
        Client->ReconcileUnknown();
        Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
        TestTrue(TEXT("Identical unbound errors never unlock a finite command or issue a read"),
            Requests == 1 && Client->GetState().bUnknown && Access::HasExactRetainedCommand(Client.Get()));
        Client->Shutdown();
    }
    enum class ECase { Conflict, ChangedError, ReadFailure, WrongViewer, ChangedOffer, NewerRevision, LastFootprint, Reordered };
    for (ECase Case : {ECase::Conflict, ECase::ChangedError, ECase::ReadFailure, ECase::WrongViewer, ECase::ChangedOffer,
        ECase::NewerRevision, ECase::LastFootprint, ECase::Reordered})
    {
        const auto Client = FLiveCoreSession::Create();
        TArray<FOpenRequestAttempt> Attempts;
        const int32 Count = Case == ECase::LastFootprint || Case == ECase::Reordered ? 5 : 1;
        const FString Projection = LiveCoreDeploymentTest::Projection(Count);
        if (!SeedDeployment(*this, Client.Get(), Attempts, Count)) { return false; }
        const auto& State = Client->GetState();
        const auto Offer = State.Deployment.GetValue();
        const auto Poses = DeploymentPoses(Offer);
        if (!Client->SubmitDeployment(Offer, Poses)) { AddError(TEXT("Synthetic submission failed")); return false; }
        const FString Original = Access::PendingBody(Client.Get());
        Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
        Client->ReconcileUnknown();
        if (Case == ECase::Conflict || Case == ECase::ChangedError)
        {
            Access::CommandReply(Client.Get(), Case == ECase::Conflict ? 409 : 422, Case == ECase::Conflict ? FString(InvalidDeploymentReply) :
                FString(InvalidDeploymentReply).Replace(TEXT("proposal_invalid"), TEXT("rule_path_unsupported")));
            TestEqual(TEXT("Different status or diagnostic cannot trigger a GET"), Attempts.Num(), 2);
        }
        else
        {
            Access::CommandReply(Client.Get(), 422, InvalidDeploymentReply);
            if (!TestEqual(TEXT("Replay requested verification"), Attempts.Num(), 3)) { return false; }
            FString Reply = Projection;
            if (Case == ECase::WrongViewer) { Reply = Reply.Replace(TEXT("player-a"), TEXT("player-b")); }
            if (Case == ECase::ChangedOffer) { Reply = Reply.Replace(*Offer.RequestId, TEXT("new-request")); }
            if (Case == ECase::LastFootprint) { Reply = Reply.Replace(TEXT("1.125"), TEXT("1.25")); }
            if (Case == ECase::Reordered) { Reply = Reply.Replace(TEXT(R"("model-2","model-1")"), TEXT(R"("model-1","model-2")")); }
            if (Case == ECase::NewerRevision)
            {
                TSharedPtr<FJsonObject> Root; Warhammer::Migration::E01::FReadError Error;
                if (!Warhammer::Migration::E01::ParseObject(Projection, Root, Error)) { AddError(TEXT("Invalid projection control")); return false; }
                Root->SetNumberField(TEXT("session_revision"), static_cast<double>(Offer.Revision + 1));
                Reply.Reset();
                const auto Writer = TJsonWriterFactory<>::Create(&Reply); FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
            }
            Access::ProjectionReply(Client.Get(), Case == ECase::ReadFailure ? 503 : 200, Reply);
        }
        TestTrue(TEXT("Only the original command can be reconciled"), State.bUnknown && State.bCanReconcile &&
            !State.Deployment.IsSet() && !State.bLastCommandHasOutcome && State.SessionRevision == Offer.Revision &&
            Original.Equals(Access::PendingBody(Client.Get()), ESearchCase::CaseSensitive));
        TestFalse(TEXT("A new deployment stays blocked"), Client->SubmitDeployment(Offer, Poses));
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOptionalHistoryFailure,
    "Warhammer.LiveCore.Unit.Shooting.AttackOutcomeUnavailable", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOptionalHistoryFailure::RunTest(const FString& Parameters)
{
    auto Client = FLiveCoreSession::Create();
    int32 Deliveries = 0;
    Client->OnChanged.BindLambda([&Deliveries]() { ++Deliveries; });
    FLiveCoreState Next;
    Next.bHasSession = true;
    Next.bLastCommandHasOutcome = Next.bLastCommandAccepted = Next.bLastCommandCommitted = true;
    Next.AcceptedActionCount = 1;
    Next.RequestId = TEXT("synthetic-next");
    Next.Options.AddDefaulted();
    Next.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
    FLiveCoreSessionCreationTestAccess::MissingHistoryCredential(Client.Get(), MoveTemp(Next));
    const auto& Published = Client->GetState();
    TestTrue(TEXT("Exactly one delivery even with no optional read"), Deliveries == 1 &&
        !Published.bBusy && !Published.bUnknown && !Published.bCanReconcile && Published.Error.IsEmpty());
    TestTrue(TEXT("Acceptance stands without a result"), Published.bLastCommandHasOutcome &&
        Published.bLastCommandAccepted && Published.bLastCommandCommitted && Published.AcceptedActionCount == 1 &&
        !Published.AttackOutcome.IsSet() && Published.LastHttpStatus == 0);
    TestTrue(TEXT("Next controls preserved"), Published.RequestId == TEXT("synthetic-next") &&
        Published.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && Published.Options.Num() == 1);
    Client->Shutdown();
    return true;
}

#endif
