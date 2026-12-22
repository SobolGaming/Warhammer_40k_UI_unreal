#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreRosterPresentation.h"
#include "LiveCore/LiveCoreInspection.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

struct FLiveCoreSessionIntegrationTestAccess
{
    static bool IsOpening495(const FLiveCoreSession& Client)
    { return Client.Profile == LiveCoreProtocol::ECoreProfile::Core495; }

    static void ObserveRequests(FLiveCoreSession& Client, TFunction<void(const FString&, const FString&, bool, bool)>&& Observer)
    { Client.RequestObserverForTests = MoveTemp(Observer); }
};

namespace
{
TArray<FString> ArmyIds(const FLiveCoreState& State)
{
    TArray<FString> Ids;
    for (const auto& Roster : State.PublicArmyRosters) { Ids.Add(Roster.ArmyId); }
    return Ids;
}

void CheckRosterSummaryCleared(FAutomationTestBase& Test, const FLiveCoreState& State, const TArray<FString>& FormerArmyIds)
{
    const FString Summary = LiveCorePresentation::BuildPublicRosterSummary(State);
    for (const auto& Id : FormerArmyIds)
    {
        // Private runtime aliases stay in memory, including on assertion failure.
        Test.TestFalse(TEXT("Pending read or handoff summary contains no former army identity"), Summary.Contains(Id, ESearchCase::CaseSensitive));
    }
    Test.TestFalse(TEXT("Pending read or handoff summary publishes no army row"), Summary.Contains(TEXT("Army ID:"), ESearchCase::CaseSensitive));
}

FString CheckPublicRosterSummary(FAutomationTestBase& Test, const FLiveCoreState& State)
{
    const FString Summary = LiveCorePresentation::BuildPublicRosterSummary(State);
    Test.TestTrue(TEXT("Actual Core projection supplies a public roster inventory"), State.bHasPublicArmyRosters && !State.PublicArmyRosters.IsEmpty());
    bool bHasCurrentViewerArmy = false;
    for (const auto& Roster : State.PublicArmyRosters)
    {
        const bool bCurrentViewer = Roster.PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive);
        bHasCurrentViewerArmy |= bCurrentViewer;
        const FString ArmyLine = TEXT("Army ID: ") + Roster.ArmyId +
            (bCurrentViewer ? TEXT(" (current viewer's army)") : TEXT(" (other public army)"));
        const int32 Start = Summary.Find(ArmyLine, ESearchCase::CaseSensitive);
        if (!Test.TestTrue(TEXT("Summary preserves each supplied army ID and its current-viewer label"), Start != INDEX_NONE)) { continue; }
        const int32 End = Summary.Find(TEXT("Army ID: "), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start + ArmyLine.Len());
        const FString Section = End == INDEX_NONE ? Summary.Mid(Start) : Summary.Mid(Start, End - Start);
        const auto ContainsId = [&Test, &Section](const FString& Id)
        { Test.TestTrue(TEXT("Army section preserves a supplied public roster reference"), Section.Contains(Id, ESearchCase::CaseSensitive)); };
        ContainsId(Roster.PlayerId); ContainsId(Roster.FactionId);
        for (const auto& Id : Roster.DetachmentIds) { ContainsId(Id); }
        for (const auto& Id : Roster.UnitSelectionIds) { ContainsId(Id); }
        const auto ContainsBearer = [&ContainsId](const FLiveCoreRosterBearer& Bearer)
        { ContainsId(Bearer.UnitSelectionId); ContainsId(Bearer.ModelProfileId); ContainsId(Bearer.SourceId); };
        if (Roster.Warlord.IsSet()) { ContainsBearer(Roster.Warlord.GetValue()); }
        for (const auto& Enhancement : Roster.Enhancements)
        { ContainsId(Enhancement.EnhancementId); ContainsBearer(Enhancement.Bearer); }
        if (Roster.bAttachmentsDisclosed)
        { Test.TestFalse(TEXT("Actual disclosed attachments are not labelled undisclosed"), Section.Contains(TEXT("Attachment declarations: Not disclosed."), ESearchCase::CaseSensitive)); }
        if (!Roster.bAttachmentsDisclosed)
        {
            Test.TestTrue(TEXT("Actual undisclosed attachments stay explicitly undisclosed"), Section.Contains(TEXT("Attachment declarations: Not disclosed."), ESearchCase::CaseSensitive));
            Test.TestFalse(TEXT("Undisclosed attachments are not labelled empty"), Section.Contains(TEXT("Attachment declarations: None listed."), ESearchCase::CaseSensitive));
        }
        else if (Roster.Attachments.IsEmpty())
        { Test.TestTrue(TEXT("Actual disclosed-empty attachments stay distinct from redaction"), Section.Contains(TEXT("Attachment declarations: None listed."), ESearchCase::CaseSensitive)); }
        else
        {
            for (const auto& Attachment : Roster.Attachments)
            { ContainsId(Attachment.SourceUnitSelectionId); ContainsId(Attachment.BodyguardUnitSelectionId); }
        }
        if (Roster.bStartingCargoDisclosed)
        { Test.TestFalse(TEXT("Actual disclosed cargo is not labelled undisclosed"), Section.Contains(TEXT("Starting cargo manifests: Not disclosed."), ESearchCase::CaseSensitive)); }
        if (!Roster.bStartingCargoDisclosed)
        {
            Test.TestTrue(TEXT("Actual undisclosed cargo stays explicitly undisclosed"), Section.Contains(TEXT("Starting cargo manifests: Not disclosed."), ESearchCase::CaseSensitive));
            Test.TestFalse(TEXT("Undisclosed cargo is not labelled empty"), Section.Contains(TEXT("Starting cargo manifests: None listed."), ESearchCase::CaseSensitive));
        }
        else if (Roster.StartingCargo.IsEmpty())
        { Test.TestTrue(TEXT("Actual disclosed-empty cargo stays distinct from redaction"), Section.Contains(TEXT("Starting cargo manifests: None listed."), ESearchCase::CaseSensitive)); }
        else
        {
            for (const auto& Cargo : Roster.StartingCargo)
            {
                ContainsId(Cargo.TransportUnitSelectionId);
                for (const auto& Id : Cargo.EmbarkedUnitSelectionIds) { ContainsId(Id); }
            }
        }
    }
    Test.TestTrue(TEXT("Supplied roster membership identifies the current viewer's army"), bHasCurrentViewerArmy);
    return Summary;
}

// Explicit opt-in: this test creates one disposable session on an existing development
// service. It never starts a host or a rendered world and never logs credentials/state.
class FLiveSessionActionCheck final : public IAutomationLatentCommand
{
public:
    FLiveSessionActionCheck(FAutomationTestBase* InTest, FString InEndpoint, bool bInReopenAfterCreate = false)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Started(FPlatformTime::Seconds()), bReopenAfterCreate(bInReopenAfterCreate) {}

    virtual bool Update() override
    {
        if (!Session.IsValid())
        {
            Session = FLiveCoreSession::Create();
            Session->CreateAndStart(Endpoint);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 170.0)
        {
            Test->AddError(TEXT("Real Core session/action check exceeded 170 seconds; completion may be unknown."));
            Session->Shutdown();
            return true;
        }
        const FLiveCoreState& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.Error.IsEmpty() || State.bUnknown)
        {
            // The UI retains the actual error; automation records only classification,
            // avoiding private session data in the distributable test log.
            Test->AddError(FString::Printf(TEXT("Real Core check stopped: HTTP %d, unknown=%d, stage=%d"),
                State.LastHttpStatus, State.bUnknown, Step));
            Session->Shutdown();
            return true;
        }
        if (Step == 0)
        {
            if (!Test->TestTrue(TEXT("Created authenticated player session"), State.bHasSession)
                || !Test->TestEqual(TEXT("Initial public decision family"), State.RequestType, FString(TEXT("select_secondary_missions")))
                || !Test->TestTrue(TEXT("Core supplies finite options"), State.Options.Num() > 0))
            {
                Session->Shutdown();
                return true;
            }
            const FString RosterSummary = CheckPublicRosterSummary(*Test, State);
            if (bReopenAfterCreate && !bReopened)
            {
                // Keep the separately managed service alive; shutting this client
                // cannot stop it or mutate/close the authoritative session.
                ExistingSessionId = State.SessionId; ExistingRequestId = State.RequestId;
                ExistingRevision = State.SessionRevision; ExistingOptionId = State.Options[0].Id;
                ExistingBounds = State.BoardBoundsInches;
                ExistingTerrainCount = State.Terrain.Num(); ExistingObjectiveCount = State.Objectives.Num();
                ExistingRosterCount = State.PublicArmyRosters.Num(); bExistingRostersAvailable = State.bHasPublicArmyRosters;
                ExistingRosterSummary = RosterSummary;
                Session->Shutdown(); Session = FLiveCoreSession::Create(); bReopened = true; bObserveOpening = true;
                FLiveCoreSessionIntegrationTestAccess::ObserveRequests(*Session,
                    [this](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
                    {
                        if (!bObserveOpening) { return; }
                        ++OpenRequestAttempts;
                        bUnexpectedOpenRequest |= Verb != TEXT("GET") || bMutation || bAdministrator;
                        if (Path == TEXT("/sessions/") + ExistingSessionId) { ++OpenMetadataAttempts; }
                        else if (Path == TEXT("/sessions/") + ExistingSessionId + TEXT("/projection")) { ++OpenProjectionAttempts; }
                        else { bUnexpectedOpenRequest = true; }
                    });
                Session->OpenExistingSession(Endpoint, ExistingSessionId);
                return false;
            }
            if (bReopened)
            {
                // Private IDs remain in memory; boolean comparisons avoid writing
                // their values into a failed automation assertion/log.
                Test->TestTrue(TEXT("Fresh client reopens the original exact session identity"), State.SessionId == ExistingSessionId);
                Test->TestEqual(TEXT("Read-only reopen changes no authoritative revision"), State.SessionRevision, ExistingRevision);
                Test->TestTrue(TEXT("Reopen retains the original offered request"), State.RequestId == ExistingRequestId);
                Test->TestTrue(TEXT("Reopen retains a Core-offered option ID"), State.Options.ContainsByPredicate(
                    [this](const FLiveCoreOption& Option) { return Option.Id == ExistingOptionId; }));
                Test->TestTrue(TEXT("Reopen restores the actual board bounds"), State.BoardBoundsInches == ExistingBounds);
                Test->TestEqual(TEXT("Reopen restores actual terrain rows"), State.Terrain.Num(), ExistingTerrainCount);
                Test->TestEqual(TEXT("Reopen restores actual objective rows"), State.Objectives.Num(), ExistingObjectiveCount);
                Test->TestEqual(TEXT("Reopen restores current roster availability"), State.bHasPublicArmyRosters, bExistingRostersAvailable);
                Test->TestEqual(TEXT("Reopen restores only supplied roster rows"), State.PublicArmyRosters.Num(), ExistingRosterCount);
                Test->TestTrue(TEXT("Read-only reopen preserves the complete source-backed roster summary"), RosterSummary == ExistingRosterSummary);
                Test->TestEqual(TEXT("Accepted action count starts at zero in the fresh client"), State.AcceptedActionCount, 0);
                Test->TestFalse(TEXT("Reopen fabricates no previous command receipt"), State.bLastCommandHasOutcome);
                // Exercise inspection while the request observer is still bound.
                const int32 Pick = Warhammer::LiveCore::PickModel(State, FVector(0, 0, 100), FVector(0, 0, -1));
                Test->TestEqual(TEXT("No undeployed token can be picked"), Pick, INDEX_NONE);
                Test->TestEqual(TEXT("Supplied setup inventory is unplaced"), State.UnplacedModelCount, 14);
                Test->TestTrue(TEXT("Setup explains the absence of tokens"),
                    Warhammer::LiveCore::ModelSummary(State, Pick).Contains(TEXT("14 unplaced")));
                Test->TestEqual(TEXT("Opening and local inspection still made only two HTTP attempts"), OpenRequestAttempts, 2);
                Test->TestEqual(TEXT("One metadata attempt"), OpenMetadataAttempts, 1);
                Test->TestEqual(TEXT("One projection attempt"), OpenProjectionAttempts, 1);
                Test->TestFalse(TEXT("Opening attempted no POST, catalog or administrator request"), bUnexpectedOpenRequest);
                bObserveOpening = false;
            }
            Test->TestEqual(TEXT("Viewer is player-a"), State.ViewerPlayerId, FString(TEXT("player-a")));
            Test->TestTrue(TEXT("Core board has positive dimensions"), State.BoardBoundsInches.bIsValid
                && State.BoardBoundsInches.GetSize().X > 0 && State.BoardBoundsInches.GetSize().Y > 0);
            Test->TestTrue(TEXT("Real terrain parsed"), !State.Terrain.IsEmpty());
            Test->TestTrue(TEXT("Real objectives parsed"), !State.Objectives.IsEmpty());
            Test->TestEqual(TEXT("Undeployed models are not given invented poses"), State.Models.Num(), 0);
            Test->TestEqual(TEXT("Initial rendered DTO matches session revision"), State.ProjectionRevision, State.SessionRevision);
            BeforeProjectionVersion = State.ProjectionVersion;
            const TWeakPtr<FLiveCoreSession> WeakSession = Session;
            Session->OnChanged.BindLambda([this, WeakSession]()
                {
                    if (const auto Observed = WeakSession.Pin())
                    {
                        const auto& Value = Observed->GetState();
                        if (Value.bLastCommandHasOutcome && Value.bLastCommandAccepted && Value.ProjectionVersion == BeforeProjectionVersion)
                        { bObservedReceiptBeforeProjection = true; }
                    }
                });
            BeforeRevision = State.SessionRevision;
            BeforeRequest = State.RequestId;
            const FString OptionId = State.Options[0].Id;
            const TArray<FString> PreviousArmyIds = ArmyIds(State);
            Step = 1;
            Session->SubmitOption(OptionId);
            CheckRosterSummaryCleared(*Test, Session->GetState(), PreviousArmyIds);
            return false;
        }
        if (Step == 1)
        {
            CheckPublicRosterSummary(*Test, State);
            Test->TestTrue(TEXT("Actual async receipt observed before matching projection"), bObservedReceiptBeforeProjection);
            Test->TestEqual(TEXT("New DTO revision catches up to accepted receipt"), State.ProjectionRevision, State.SessionRevision);
            Test->TestTrue(TEXT("Actual applied projection changes render cache version"), State.ProjectionVersion > BeforeProjectionVersion);
            Test->TestEqual(TEXT("Exactly one player action accepted"), State.AcceptedActionCount, 1);
            Test->TestTrue(TEXT("Core returned accepted committed outcome"), State.bLastCommandHasOutcome
                && State.bLastCommandAccepted && State.bLastCommandCommitted);
            Test->TestTrue(TEXT("Core's same-viewer visible revision never regresses"), State.SessionRevision >= BeforeRevision);
            Test->TestTrue(TEXT("Consumed request is no longer actionable"), State.RequestId != BeforeRequest);
            Test->TestTrue(TEXT("Authoritative mission choice displayed"), !State.MissionSummary.IsEmpty());
            Test->TestEqual(TEXT("Opposing private options remain absent"), State.Options.Num(), 0);
            AfterProjectionVersion = State.ProjectionVersion;
            AfterRevision = State.SessionRevision;
            const TArray<FString> PreviousArmyIds = ArmyIds(State);
            const FString RefreshSessionId = State.SessionId;
            FLiveCoreSessionIntegrationTestAccess::ObserveRequests(*Session,
                [this, RefreshSessionId](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
                {
                    ++RefreshRequestAttempts;
                    bUnexpectedRefreshRequest |= Verb != TEXT("GET") || bMutation || bAdministrator ||
                        Path != TEXT("/sessions/") + RefreshSessionId + TEXT("/projection");
                });
            Step = 2;
            Session->Refresh();
            CheckRosterSummaryCleared(*Test, Session->GetState(), PreviousArmyIds);
            return false;
        }
        CheckPublicRosterSummary(*Test, State);
        Test->TestEqual(TEXT("Refresh does not submit another action"), State.AcceptedActionCount, 1);
        Test->TestEqual(TEXT("Refresh retains authoritative revision"), State.SessionRevision, AfterRevision);
        Test->TestEqual(TEXT("Refresh keeps DTO/session revisions aligned"), State.ProjectionRevision, State.SessionRevision);
        Test->TestTrue(TEXT("Successful refresh advances only the applied DTO delivery version"), State.ProjectionVersion > AfterProjectionVersion);
        Test->TestEqual(TEXT("Refresh and roster presentation use exactly one real HTTP attempt"), RefreshRequestAttempts, 1);
        Test->TestFalse(TEXT("Refresh and roster presentation send only the player projection read"), bUnexpectedRefreshRequest);
        Session->Shutdown();
        return true;
    }

private:
    FAutomationTestBase* Test;
    FString Endpoint;
    TSharedPtr<FLiveCoreSession> Session;
    double Started;
    int32 Step = 0;
    int64 BeforeRevision = -1;
    int64 AfterRevision = -1;
    FString BeforeRequest;
    uint64 BeforeProjectionVersion = 0;
    uint64 AfterProjectionVersion = 0;
    bool bObservedReceiptBeforeProjection = false;
    bool bReopenAfterCreate = false;
    bool bReopened = false;
    bool bObserveOpening = false;
    bool bUnexpectedOpenRequest = false;
    int32 OpenRequestAttempts = 0;
    int32 OpenMetadataAttempts = 0;
    int32 OpenProjectionAttempts = 0;
    FString ExistingSessionId;
    FString ExistingRequestId;
    FString ExistingOptionId;
    int64 ExistingRevision = -1;
    FBox2D ExistingBounds = FBox2D(ForceInit);
    int32 ExistingTerrainCount = 0;
    int32 ExistingObjectiveCount = 0;
    int32 ExistingRosterCount = 0;
    bool bExistingRostersAvailable = false;
    FString ExistingRosterSummary;
    int32 RefreshRequestAttempts = 0;
    bool bUnexpectedRefreshRequest = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSessionIntegrationTest,
    "Warhammer.LiveCore.Integration.RealSessionAction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FLiveCoreSessionIntegrationTest::RunTest(const FString& Parameters)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    if (Endpoint.IsEmpty())
    {
        AddError(TEXT("Opt-in integration test requires WH_LIVE_CORE_TEST_URL for an owned loopback Core development host."));
        return false;
    }
    FString ValidEndpoint, Error;
    if (!LiveCoreProtocol::ValidateEndpoint(Endpoint, ValidEndpoint, Error))
    {
        AddError(TEXT("Invalid integration-test endpoint."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FLiveSessionActionCheck(this, ValidEndpoint));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSessionReopenIntegrationTest,
    "Warhammer.LiveCore.Integration.ReopenSessionAction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FLiveCoreSessionReopenIntegrationTest::RunTest(const FString& Parameters)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString ValidEndpoint, Error;
    if (Endpoint.IsEmpty() || !LiveCoreProtocol::ValidateEndpoint(Endpoint, ValidEndpoint, Error))
    {
        AddError(TEXT("Reopen integration requires an opted-in owned loopback Core development service."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FLiveSessionActionCheck(this, ValidEndpoint, true));
    return true;
}

namespace
{
class FLocalPlayerHandoffCheck final : public IAutomationLatentCommand
{
public:
    FLocalPlayerHandoffCheck(FAutomationTestBase* InTest, FString InEndpoint)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Started(FPlatformTime::Seconds()) {}
    virtual bool Update() override
    {
        if (!Session.IsValid())
        {
            Session = FLiveCoreSession::Create();
            bOpening495 = FLiveCoreSessionIntegrationTestAccess::IsOpening495(*Session);
            FLiveCoreSessionIntegrationTestAccess::ObserveRequests(*Session,
                [this](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
                {
                    // After creation only A's and B's mission choices may write. Keep
                    // observing through automatic projections, Ready and both refreshes.
                    if (bOpening495 && !SessionId.IsEmpty() && (bMutation || bAdministrator || Verb != TEXT("GET")))
                    {
                        ++OpeningCommands;
                        Test->TestTrue(TEXT("Only the two expected player commands may leave this client"),
                            !bAdministrator && bMutation && Verb == TEXT("POST") &&
                            Path.Equals(TEXT("/sessions/") + SessionId + TEXT("/commands"), ESearchCase::CaseSensitive) &&
                            ((OpeningCommands == 1 && Step == 1) || (OpeningCommands == 2 && Step == 4)));
                    }
                    if (!bObserveReads) { return; }
                    ++ReadAttempts;
                    bUnexpectedRead |= Verb != TEXT("GET") || bMutation || bAdministrator;
                    if (Path == TEXT("/sessions/") + SessionId) { ++MetadataAttempts; }
                    else if (Path == TEXT("/sessions/") + SessionId + TEXT("/projection")) { ++ProjectionAttempts; }
                    else { bUnexpectedRead = true; }
                });
            Session->CreateAndStart(Endpoint); return false;
        }
        if (FPlatformTime::Seconds() - Started > 170.0)
        { Test->AddError(TEXT("Real local handoff exceeded170 seconds; completion may be unknown.")); Session->Shutdown(); return true; }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.Error.IsEmpty() || State.bUnknown)
        {
            Test->AddError(FString::Printf(TEXT("Real handoff stopped: HTTP%d, unknown=%d, stage=%d"), State.LastHttpStatus, State.bUnknown, Step));
            Session->Shutdown(); return true;
        }
        if (Step == 0)
        {
            if (!Test->TestTrue(TEXT("Real player-a setup choice is offered"), State.bHasSession && State.ViewerPlayerId == TEXT("player-a") &&
                State.RequestType == TEXT("select_secondary_missions") && !State.Options.IsEmpty())) { Session->Shutdown(); return true; }
            CheckPublicRosterSummary(*Test, State);
            SessionId = State.SessionId; InitialRevision = State.SessionRevision;
            if (bOpening495 && !CheckOpeningOffer(false)) { Session->Shutdown(); return true; }
            FormerArmyIds = ArmyIds(State);
            const FString Offered = State.Options[0].Id; Step = 1; Session->SubmitOption(Offered);
            CheckRosterSummaryCleared(*Test, Session->GetState(), FormerArmyIds); return false;
        }
        if (Step == 1)
        {
            CheckPublicRosterSummary(*Test, State);
            Test->TestTrue(TEXT("Player-a choice is authoritatively accepted/committed"), State.bLastCommandAccepted && State.bLastCommandCommitted);
            Test->TestTrue(TEXT("Player-a visible-event revision never regresses"), State.SessionRevision >= InitialRevision);
            Test->TestEqual(TEXT("Player-a local action count"), State.AcceptedActionCount, 1);
            Test->TestTrue(TEXT("Player-a sees own missions and no opposing choice controls"), !State.MissionSummary.IsEmpty() && State.Options.IsEmpty());
            if (bOpening495 && !CheckOpeningResult(false, false)) { Session->Shutdown(); return true; }
            PlayerAMissions = State.MissionSummary; LastPlayerARevision = State.SessionRevision;
            FormerArmyIds = ArmyIds(State);
            StartObserving();
            if (!Test->TestTrue(TEXT("Idle verified player-a begins handoff"), Session->BeginPlayerHandoff())) { Session->Shutdown(); return true; }
            CheckCurtain(TEXT("player-b")); Step = 2; return false;
        }
        if (Step == 2 || Step == 5)
        {
            CheckCurtain(Step == 2 ? TEXT("player-b") : TEXT("player-a"));
            Test->TestEqual(TEXT("Waiting for Ready sends zero HTTP attempts"), ReadAttempts, 0);
            Session->ContinuePlayerHandoff();
            CheckRosterSummaryCleared(*Test, Session->GetState(), FormerArmyIds);
            Test->TestFalse(TEXT("In-flight Ready cannot begin another switch"), Session->CanBeginPlayerHandoff());
            ++Step; return false;
        }
        if (Step == 3 || Step == 6)
        {
            CheckPublicRosterSummary(*Test, State);
            const bool bPlayerB = Step == 3;
            Test->TestTrue(TEXT("Ready reopens exactly the same session identity"), State.SessionId == SessionId);
            Test->TestTrue(TEXT("Ready supplies a nonnegative counter for this viewer"), State.SessionRevision >= 0);
            Test->TestEqual(TEXT("Ready uses exactly two real HTTP attempts"), ReadAttempts, 2);
            Test->TestEqual(TEXT("Ready metadata read"), MetadataAttempts, 1);
            Test->TestEqual(TEXT("Ready projection read"), ProjectionAttempts, 1);
            Test->TestFalse(TEXT("No administrator/catalog/create/start/gameplay request during handoff"), bUnexpectedRead);
            bObserveReads = false;
            Test->TestEqual(TEXT("Expected authenticated viewer is restored"), State.ViewerPlayerId, FString(bPlayerB ? TEXT("player-b") : TEXT("player-a")));
            Test->TestEqual(TEXT("Each fresh local view begins at zero accepted actions"), State.AcceptedActionCount, 0);
            Test->TestFalse(TEXT("Old viewer command receipt is absent"), State.bLastCommandHasOutcome);
            Test->TestTrue(TEXT("Only a newly validated projection restores board DTOs"), State.bHasSession && !State.bHandoffPending &&
                State.ProjectionVersion == 1 && State.ProjectionRevision == State.SessionRevision && State.BoardBoundsInches.bIsValid && !State.Terrain.IsEmpty());
            if (!bPlayerB)
            {
                Test->TestTrue(TEXT("Handback cannot regress player-a's own prior visible counter"), State.SessionRevision >= LastPlayerARevision);
                Test->TestTrue(TEXT("Handback restores player-a's own mission state"),
                    State.MissionSummary.Equals(PlayerAMissions, ESearchCase::CaseSensitive));
                Test->TestTrue(TEXT("Handback does not substitute player-b's own mission summary"), State.MissionSummary != PlayerBMissions);
                if (bOpening495) { return RefreshFormations(false); }
                Session->Shutdown(); return true;
            }
            if (!Test->TestTrue(TEXT("Player-b sees own offered secondary choice without inheriting player-a mission text"),
                State.MissionSummary.IsEmpty() && State.RequestType == TEXT("select_secondary_missions") && !State.Options.IsEmpty()))
            { Session->Shutdown(); return true; }
            if (bOpening495 && !CheckOpeningOffer(true)) { Session->Shutdown(); return true; }
            BeforePlayerBRevision = State.SessionRevision;
            FormerArmyIds = ArmyIds(State);
            const FString Offered = State.Options.Last().Id; Step = 4; Session->SubmitOption(Offered);
            CheckRosterSummaryCleared(*Test, Session->GetState(), FormerArmyIds); return false;
        }
        if (Step == 4)
        {
            CheckPublicRosterSummary(*Test, State);
            Test->TestTrue(TEXT("Player-b own option is authoritatively accepted/committed"), State.bLastCommandAccepted && State.bLastCommandCommitted);
            Test->TestTrue(TEXT("Player-b visible-event revision never regresses"), State.SessionRevision >= BeforePlayerBRevision);
            Test->TestEqual(TEXT("Player-b local action count"), State.AcceptedActionCount, 1);
            Test->TestTrue(TEXT("Player-b mission summary is independently projected"), !State.MissionSummary.IsEmpty() && State.MissionSummary != PlayerAMissions);
            PlayerBMissions = State.MissionSummary;
            if (bOpening495) { return RefreshFormations(true); }
            return BeginHandback();
        }
        if (bOpening495 && (Step == AwaitPlayerBRefresh || Step == AwaitPlayerARefresh))
        {
            const bool bPlayerB = Step == AwaitPlayerBRefresh;
            CheckPublicRosterSummary(*Test, State);
            if (!Test->TestTrue(TEXT("Formations refresh reads exactly one projection for the same viewer"),
                    !bUnexpectedRead && ReadAttempts == 1 && ProjectionAttempts == 1 && MetadataAttempts == 0 &&
                    State.SessionRevision == RefreshRevision && State.ProjectionVersion > RefreshVersion) ||
                !CheckOpeningResult(bPlayerB, true))
            { Session->Shutdown(); return true; }
            if (bPlayerB) { return BeginHandback(); }
            Session->Shutdown();
            Test->TestTrue(TEXT("Shutdown clears the opening presentation without another command"),
                State.MissionSummary.IsEmpty() && !State.SecondaryOffer && State.Options.IsEmpty() && OpeningCommands == 2);
            return true;
        }
        Test->AddError(TEXT("Unexpected real handoff stage.")); Session->Shutdown(); return true;
    }
private:
    // The original 0-6 handoff stages stay shared. Only 49.5 refreshes B
    // between stages 4 and 5, then A after stage 6.
    static constexpr int32 AwaitPlayerBRefresh = 7;
    static constexpr int32 AwaitPlayerARefresh = 8;

    bool CheckOpeningOffer(bool bPlayerB)
    {
        const auto& State = Session->GetState();
        return Test->TestTrue(TEXT("Current viewer has the standard mission offer and no prior selection"),
            !SessionId.IsEmpty() && State.SessionId.Equals(SessionId, ESearchCase::CaseSensitive) &&
            State.ViewerPlayerId.Equals(bPlayerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) &&
            State.AcceptedActionCount == 0 && State.MissionSummary.IsEmpty() && !State.RequestId.IsEmpty() &&
            State.Phase == TEXT("setup / select_secondary_missions") &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.SecondaryOffer &&
            State.ProjectionRevision == State.SessionRevision && State.Options.Num() == 4 &&
            State.Options[0].Id.Equals(TEXT("fixed:assassination:bring_it_down"), ESearchCase::CaseSensitive) && State.Options[0].bAvailable &&
            State.Options[0].Label.Equals(TEXT("Fixed assassination bring_it_down"), ESearchCase::CaseSensitive) &&
            State.Options.Last().Id.Equals(TEXT("tactical"), ESearchCase::CaseSensitive) &&
            State.Options.Last().Label.Equals(TEXT("Tactical"), ESearchCase::CaseSensitive) &&
            State.Options.Last().bAvailable && OpeningCommands == (bPlayerB ? 1 : 0));
    }
    bool CheckOpeningResult(bool bPlayerB, bool bFormations)
    {
        const auto& State = Session->GetState();
        const bool bOwnReceipt = bPlayerB || !bFormations;
        const auto Prompt = State.SetupPrompt(Session->CanBeginPlayerHandoff(), false);
        if (!Test->TestTrue(TEXT("The current projection contains only this viewer's mission summary"),
            State.bHasSession && State.SessionId.Equals(SessionId, ESearchCase::CaseSensitive) &&
            State.ViewerPlayerId.Equals(bPlayerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) &&
            State.MissionSummary.Equals(bPlayerB ? TEXT("tactical") : TEXT("fixed: assassination, bring_it_down"), ESearchCase::CaseSensitive) &&
            State.ProjectionRevision == State.SessionRevision)) { return false; }
        if (!Test->TestTrue(TEXT("Only the expected commands ran and each receipt stays with its local viewer"),
            OpeningCommands == (bFormations ? 2 : 1) && State.AcceptedActionCount == (bOwnReceipt ? 1 : 0) &&
            State.bLastCommandHasOutcome == bOwnReceipt && State.bLastCommandAccepted == bOwnReceipt &&
            State.bLastCommandCommitted == bOwnReceipt && !State.bCanReconcile)) { return false; }
        if (!Test->TestTrue(TEXT("A read-only prompt replaces all actionable setup controls"),
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.SecondaryOffer && !State.Deployment && !State.Shooting && !State.Melee && Prompt.IsSet()))
        { return false; }
        if (!bFormations)
        {
            return Test->TestTrue(TEXT("A waits for B without seeing B's private choice"),
                State.Phase == TEXT("setup / select_secondary_missions") &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden &&
                FString(Prompt->Title) == TEXT("Waiting for a decision"));
        }
        return Test->TestTrue(TEXT("The reserve decision remains unanswered in the 49.5 preview"),
            State.Phase == TEXT("setup / declare_battle_formations") &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::SecondaryMissionsComplete &&
            FString(Prompt->Title) == TEXT("Secondary missions selected") &&
            FString(Prompt->Detail).Contains(TEXT("Battle formations remain unanswered")));
    }
    bool RefreshFormations(bool bPlayerB)
    {
        if (!CheckOpeningResult(bPlayerB, true)) { Session->Shutdown(); return true; }
        const auto& State = Session->GetState();
        FormerArmyIds = ArmyIds(State);
        RefreshRevision = State.SessionRevision;
        RefreshVersion = State.ProjectionVersion;
        StartObserving();
        Step = bPlayerB ? AwaitPlayerBRefresh : AwaitPlayerARefresh;
        Session->Refresh();
        CheckRosterSummaryCleared(*Test, State, FormerArmyIds);
        Test->TestTrue(TEXT("Pending formations refresh retires the previous presentation"),
            State.bBusy && State.MissionSummary.IsEmpty() && !State.SecondaryOffer && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable);
        return false;
    }
    bool BeginHandback()
    {
        FormerArmyIds = ArmyIds(Session->GetState());
        StartObserving();
        if (!Test->TestTrue(TEXT("Idle verified player-b begins handback"), Session->BeginPlayerHandoff())) { Session->Shutdown(); return true; }
        CheckCurtain(TEXT("player-a")); Step = 5; return false;
    }
    void StartObserving()
    { bObserveReads = true; bUnexpectedRead = false; ReadAttempts = MetadataAttempts = ProjectionAttempts = 0; }
    void CheckCurtain(const TCHAR* Target)
    {
        const auto& State = Session->GetState();
        CheckRosterSummaryCleared(*Test, State, FormerArmyIds);
        Test->TestTrue(TEXT("Privacy curtain names only intended next player"), State.bHandoffPending && State.HandoffTargetPlayerId == Target);
        Test->TestTrue(TEXT("Former viewer's entire presentation is absent before Ready"), !State.bHasSession && State.SessionId.IsEmpty() &&
            State.ViewerPlayerId.IsEmpty() && State.Phase.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() &&
            State.MissionSummary.IsEmpty() && !State.SecondaryOffer && State.Options.IsEmpty() && State.Terrain.IsEmpty() && State.Objectives.IsEmpty() &&
            State.Models.IsEmpty() && !State.bHasPublicArmyRosters && State.PublicArmyRosters.IsEmpty() && !State.bLastCommandHasOutcome &&
            State.LastOutcomeCode.IsEmpty() && State.RecordedCommandError.IsEmpty() && State.AcceptedActionCount == 0 &&
            State.ProjectionVersion == 0 && State.SessionRevision == -1 && State.ProjectionRevision == -1 && !State.BoardBoundsInches.bIsValid);
    }
    FAutomationTestBase* Test;
    FString Endpoint, SessionId, PlayerAMissions, PlayerBMissions;
    TArray<FString> FormerArmyIds;
    TSharedPtr<FLiveCoreSession> Session;
    double Started;
    int32 Step = 0, ReadAttempts = 0, MetadataAttempts = 0, ProjectionAttempts = 0;
    int64 InitialRevision = -1, LastPlayerARevision = -1, BeforePlayerBRevision = -1;
    bool bObserveReads = false, bUnexpectedRead = false;
    bool bOpening495 = false;
    int32 OpeningCommands = 0;
    int64 RefreshRevision = -1;
    uint64 RefreshVersion = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreLocalHandoffIntegrationTest,
    "Warhammer.LiveCore.Integration.LocalPlayerHandoffAction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreLocalHandoffIntegrationTest::RunTest(const FString& Parameters)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString ValidEndpoint, Error;
    if (Endpoint.IsEmpty() || !LiveCoreProtocol::ValidateEndpoint(Endpoint, ValidEndpoint, Error))
    { AddError(TEXT("Local handoff integration requires an opted-in owned loopback Core service.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FLocalPlayerHandoffCheck(this, ValidEndpoint)); return true;
}

#endif
