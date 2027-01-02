#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreRosterPresentation.h"
#include "LiveCore/LiveCoreInspection.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Http.h"
#include "Misc/AutomationTest.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#if WITH_EDITOR
#include "LiveCore/LiveCoreShootingReview.h"
#include "LiveCore/LiveCoreStratagemReview.h"
#include "Misc/CommandLine.h"
#endif

struct FLiveCoreSessionIntegrationTestAccess
{
    static bool IsOpening495(const FLiveCoreSession& Client)
    { return Client.Profile == LiveCoreProtocol::ECoreProfile::Core495; }

    static bool IsOpening496(const FLiveCoreSession& Client)
    { return Client.Profile == LiveCoreProtocol::ECoreProfile::Core496; }

    static void ObserveRequests(FLiveCoreSession& Client, TFunction<void(const FString&, const FString&, bool, bool)>&& Observer)
    { Client.RequestObserverForTests = MoveTemp(Observer); }

#if WITH_EDITOR
    static bool SameGame(const FLiveCoreSession& Client, const FString& Id)
    {
        return IsOpening495(Client) && Client.VerifiedGameId.StartsWith(TEXT("unreal-live-"), ESearchCase::CaseSensitive) &&
            Id.Equals(TEXT("session-") + Client.VerifiedGameId, ESearchCase::CaseSensitive);
    }

    static bool SingleScoutCheckpoint(const FLiveCoreSession& Client, bool bFirstHit, bool bComplete)
    {
        const auto& View = Client.GetState();
        const auto* Known = Client.MovementViews.Find(View.ViewerPlayerId);
        const bool bObserver = View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive);
        return Known && Known->bPinnedRifleDecision && (bComplete || Known->ReturnView) &&
            Known->bWaitingAutomaticHit == (bFirstHit && bObserver) &&
            Known->bWaitingScoutEnd == (bComplete && bObserver) && !Known->bWaitingDeepType;
    }

    // Keep each player's accepted aliases and battle checkpoint separate.
    // The public mission digest is the only shared value in these checks.
    struct FPlayerJournal
    {
        TSet<FString> Accepted, PlacementSources;
        TSet<FString> ShootingRequests, ScoutRoundTwoRequests;
        TArray<FString> ReturnRequests, CoherencyRequests;
        FString ReturnResult, WaitingCoherencyStep;
        int32 Placements = 0;
        FString ObservedFailure, FailedResult;
        int64 Revision = -1;
        FString Request, ProjectionHash, Digest, Ruleset;
    };

    static bool PairAuthority(const FLiveCoreSession& Client, FPlayerJournal& Journal,
        FString& Missions, int32 SelectedFrom, bool bReselect, bool bScoutFinish, bool bReturn, int32 CleanupAnswers)
    {
        const auto& View = Client.GetState();
        const auto* Accepted = Client.AcceptedSetupRequests.Find(View.ViewerPlayerId);
        const auto* Known = Client.MovementViews.Find(View.ViewerPlayerId);
        // The invalid placement also retires B's own alias for that visible
        // request. B observed the failure without answering it.
        const bool bObserver = bReselect && View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive);
        if (bObserver && Journal.ObservedFailure.IsEmpty()) { Journal.ObservedFailure = Journal.Request; }
        // The live retry route has one recorded rejection. Both viewers
        // retire its result separately from A's original Ingress result.
        if (bReselect)
        {
            if (!Known || !Known->FailedArrivalResult.StartsWith(TEXT("view-result-"), ESearchCase::CaseSensitive) ||
                Journal.PlacementSources.Contains(Known->FailedArrivalResult)) { return false; }
            if (Journal.FailedResult.IsEmpty()) { Journal.FailedResult = Known->FailedArrivalResult; }
            if (!Known->FailedArrivalResult.Equals(Journal.FailedResult, ESearchCase::CaseSensitive)) { return false; }
        }
        const int32 Failures = Journal.FailedResult.IsEmpty() ? 0 : 1;
        const int32 Observed = Journal.ObservedFailure.IsEmpty() ? 0 : 1;
        // A retires observed cleanup aliases and, on that route, B's two Movement
        // aliases. The observer never issues a command for those choices.
        const bool bObservesCleanup = CleanupAnswers >= 0 &&
            View.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive);
        const int32 RetiredCleanup = bObservesCleanup ? CleanupAnswers : 0;
        if (!View.OpeningChoices || Client.VerifiedOpeningChoices.IsEmpty() ||
            !Client.ExpectedViewerPlayerId.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive) ||
            !Client.AcceptedScout || Client.PendingCommand || !Accepted ||
            Accepted->Num() != Journal.Accepted.Num() + Journal.Placements + Observed + Failures + RetiredCleanup ||
            (Failures && !Client.AlreadyAcceptedSetup(Journal.FailedResult)) ||
            (Observed && !Client.AlreadyAcceptedSetup(Journal.ObservedFailure)) ||
            !Known || Known->Revision != View.ProjectionRevision || View.SessionRevision != View.ProjectionRevision ||
            Known->MovementUnitCount != SelectedFrom || Known->Ruleset.IsEmpty() || Known->Digest.IsEmpty() ||
            Known->ProjectionHash.IsEmpty() || Client.AlreadyAcceptedSetup(Known->Request) ||
            !Known->Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) ||
            (!View.RequestId.IsEmpty() && !Known->Request.Equals(View.RequestId, ESearchCase::CaseSensitive))) { return false; }
        if (CleanupAnswers >= 0)
        {
            for (int32 I = 0; I < RetiredCleanup; ++I)
            {
                if (!Journal.CoherencyRequests.IsValidIndex(I) ||
                    !Client.AlreadyAcceptedSetup(Journal.CoherencyRequests[I])) { return false; }
            }
            const bool bBravery = View.DecisionPresentation == ELiveCoreDecisionPresentation::ScoutBraveryPending;
            const bool bWaiting = bBravery || View.DecisionPresentation == ELiveCoreDecisionPresentation::ScoutCoherencyPending;
            if (bWaiting || View.ScoutCoherencyOffer || View.InsaneBravery)
            {
                using EStop = LiveCoreProtocol::EScoutStop;
                if (bObservesCleanup != bWaiting || !Known->bPinnedRifleDecision ||
                    Known->WaitingScoutMovement != (bBravery ? EStop::Bravery : bWaiting ? EStop::Coherency : EStop::None) ||
                    Known->WaitingFinishStep.IsEmpty() == bWaiting) { return false; }
                if (bWaiting)
                {
                    if (Known->WaitingFinishStep.Equals(Journal.WaitingCoherencyStep, ESearchCase::CaseSensitive) !=
                        (Journal.Revision == Known->Revision)) { return false; }
                    Journal.WaitingCoherencyStep = Known->WaitingFinishStep;
                }
            }
        }
        if (bReturn)
        {
            using EStop = LiveCoreProtocol::EScoutStop;
            using EPrompt = ELiveCoreDecisionPresentation;
            const bool bA = View.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive);
            EStop RifleWaiting = EStop::None;
            switch (View.DecisionPresentation)
            {
            case EPrompt::ScoutShootingBPending: RifleWaiting = EStop::ShootingB; break;
            case EPrompt::ReturnTypePending: RifleWaiting = EStop::ReturnTypeB; break;
            case EPrompt::ReturnDeclarationPending:
                if (bA) { RifleWaiting = EStop::ReturnDeclarationB; }
                break;
            case EPrompt::ReturnGroupsPending:
                if (bA) { RifleWaiting = Journal.ReturnRequests.Num() >= 5 ? EStop::ReturnRemainingB : EStop::ReturnGroupsB; }
                break;
            case EPrompt::ReturnHitPending:
                if (bA) { RifleWaiting = View.OpeningScoutGroupCount == 1 ? EStop::ReturnLastB : EStop::ReturnHitB; }
                break;
            case EPrompt::ScoutWoundPending: RifleWaiting = EStop::ReturnHitB; break;
            case EPrompt::ScoutArmourPending: RifleWaiting = EStop::ReturnArmourA; break;
            case EPrompt::ScoutAllocationPending: RifleWaiting = EStop::ReturnAllocateA; break;
            case EPrompt::ScoutTargetReplacementPending:
                if (bA) { RifleWaiting = EStop::ReturnReplacementB; }
                break;
            case EPrompt::OtherActor:
                if (bA || !View.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive)) { return false; }
                RifleWaiting = EStop::ReturnMovementA;
                break;
            case EPrompt::ScoutReturnComplete:
                if (!bA)
                {
                    if (View.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive))
                    { RifleWaiting = EStop::ReturnMovementA; }
                    else if (View.Phase.Equals(TEXT("battle / command"), ESearchCase::CaseSensitive))
                    { RifleWaiting = EStop::ReturnBraveryA; }
                    else if (View.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive))
                    { RifleWaiting = EStop::ReturnCoherencyA; }
                    else { return false; }
                }
                break;
            default: break;
            }
            if (!Known->bPinnedRifleDecision || Known->WaitingScoutMovement != RifleWaiting) { return false; }
            if (View.DecisionPresentation == EPrompt::ScoutMovementPending && !View.OpeningScoutPrompt.IsEmpty() &&
                (Known->ReturnView || Known->bWaitingAutomaticHit || !Known->ReturnSelection.IsEmpty() ||
                    !Known->ReturnResult.IsEmpty())) { return false; }
            if (View.OpeningScoutGroupCount == 1 && (!Known->ReturnView || Known->bWaitingAutomaticHit != bA))
            { return false; }
            // Bind the source to this viewer's own shooter selection, including the
            // inactive viewer who never received a button. Keep the result through declaration.
            if (View.HasOpeningReturnType() || View.DecisionPresentation == EPrompt::ReturnTypePending ||
                View.DecisionPresentation == EPrompt::ReturnDeclarationPending || View.Shooting)
            {
                if (Journal.ReturnRequests.IsEmpty() ||
                    !Known->ReturnSelection.Equals(Journal.ReturnRequests[0], ESearchCase::CaseSensitive) ||
                    !Known->ReturnResult.StartsWith(TEXT("view-result-"), ESearchCase::CaseSensitive)) { return false; }
                if (Journal.ReturnResult.IsEmpty()) { Journal.ReturnResult = Known->ReturnResult; }
                if (!Journal.ReturnResult.Equals(Known->ReturnResult, ESearchCase::CaseSensitive)) { return false; }
            }
            if ((View.HasOpeningReturnGroups() || View.DecisionPresentation == EPrompt::ReturnGroupsPending ||
                View.DecisionPresentation == EPrompt::ReturnHitPending || View.OpeningScoutHit || Journal.ReturnRequests.Num() >= 4) &&
                (!Known->ReturnSelection.IsEmpty() || !Known->ReturnResult.IsEmpty())) { return false; }
        }
        if (bScoutFinish && (!Known->bPinnedRifleDecision ||
            Known->WaitingScoutMovement != (View.RequestId.IsEmpty() ?
                LiveCoreProtocol::EScoutStop::Finish : LiveCoreProtocol::EScoutStop::None))) { return false; }
        if (bReselect && (bObserver ?
            !Known->FailedArrival.Equals(Journal.ObservedFailure, ESearchCase::CaseSensitive) || !Observed :
            !Journal.Accepted.Contains(Known->FailedArrival))) { return false; }
        for (const auto& Id : Journal.Accepted)
        {
            if (!Client.AlreadyAcceptedSetup(Id)) { return false; }
        }
        // A vehicle placement also retires its issued Ingress result alias.
        // Track those identities across reads without counting them as answers.
        for (const auto& Id : Journal.PlacementSources)
        {
            if (!Client.AlreadyAcceptedSetup(Id)) { return false; }
        }
        for (const auto& Entry : *Accepted)
        {
            const auto& Id = Entry.Key;
            if (Id.StartsWith(TEXT("view-result-"), ESearchCase::CaseSensitive) &&
                !Id.Equals(Journal.FailedResult, ESearchCase::CaseSensitive)) { Journal.PlacementSources.Add(Id); }
        }
        if (Journal.PlacementSources.Num() != Journal.Placements) { return false; }
        if (Missions.IsEmpty()) { Missions = Client.VerifiedOpeningChoices; }
        if (!Missions.Equals(Client.VerifiedOpeningChoices, ESearchCase::CaseSensitive) ||
            (Journal.Revision >= 0 && !Journal.Ruleset.Equals(Known->Ruleset, ESearchCase::CaseSensitive))) { return false; }
        if (Journal.Revision == Known->Revision)
        {
            return Journal.Request.Equals(Known->Request, ESearchCase::CaseSensitive) &&
                Journal.ProjectionHash.Equals(Known->ProjectionHash, ESearchCase::CaseSensitive) &&
                Journal.Digest.Equals(Known->Digest, ESearchCase::CaseSensitive);
        }
        if (Journal.Revision > Known->Revision || Journal.Request.Equals(Known->Request, ESearchCase::CaseSensitive))
        { return false; }
        Journal.Revision = Known->Revision;
        Journal.Request = Known->Request;
        Journal.ProjectionHash = Known->ProjectionHash;
        Journal.Digest = Known->Digest;
        Journal.Ruleset = Known->Ruleset;
        return true;
    }

    static bool MatchesSelection(const FLiveCoreSession& Client, const TArray<FString>& SelectedFrom)
    {
        const auto* Known = Client.MovementViews.Find(Client.GetState().ViewerPlayerId);
        if (!Known || SelectedFrom.IsEmpty() || Known->MovementInventory.Num() != SelectedFrom.Num()) { return false; }
        for (int32 Row = 0; Row < SelectedFrom.Num(); ++Row)
        {
            if (!Known->MovementInventory[Row].Equals(SelectedFrom[Row], ESearchCase::CaseSensitive)) { return false; }
        }
        return true;
    }

    static bool FinalReceipt(const FLiveCoreSession& Client)
    {
        const auto& View = Client.GetState();
        const auto& Result = Client.PendingFinalResult;
        return Client.bCompletedSession && !Client.PendingCommand && Result && !View.FinalResult &&
            Result->Revision == View.SessionRevision && Result->BattleRound == 5 && Result->HasPublicOutcome() &&
            Result->SessionId.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
            Result->ViewerPlayerId.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive);
    }

    static bool FinalAuthority(const FLiveCoreSession& Client, const FString& Missions, FPlayerJournal& Journal)
    {
        const auto& View = Client.GetState();
        const auto* Known = Client.MovementViews.Find(View.ViewerPlayerId);
        if (!Client.bCompletedSession || Client.PendingCommand || Client.PendingFinalView || Client.PendingFinalResult ||
            Missions.IsEmpty() || !Client.VerifiedOpeningChoices.Equals(Missions, ESearchCase::CaseSensitive) ||
            !View.FinalResult || !Known || !Known->Request.IsEmpty() || Known->Digest.IsEmpty() ||
            Known->bPinnedRifleDecision || Known->WaitingScoutMovement != LiveCoreProtocol::EScoutStop::None ||
            Known->Revision != View.ProjectionRevision || !Known->Ruleset.Equals(Journal.Ruleset, ESearchCase::CaseSensitive) ||
            !Known->ProjectionHash.Equals(View.FinalResult->ProjectionHash, ESearchCase::CaseSensitive)) { return false; }
        if (Journal.Request.IsEmpty())
        {
            return Known->Revision == Journal.Revision && Known->Digest.Equals(Journal.Digest, ESearchCase::CaseSensitive);
        }
        if (Known->Revision <= Journal.Revision) { return false; }
        Journal.Request.Reset();
        Journal.Revision = Known->Revision;
        Journal.Digest = Known->Digest;
        return true;
    }

    // Keep the command, session and viewer-specific values inside the test.
    static bool PendingChoice(const FLiveCoreSession& Client, const FString& Id, const FString& Viewer,
        int64 Revision, const FString& Request, const FString& Option, bool bBoardChoice, TSet<FString>& Commands)
    {
        const auto& Pending = Client.PendingCommand;
        if (!Pending || Pending->Id.IsEmpty() || Commands.Contains(Pending->Id) || Pending->Scout.IsValid() != bBoardChoice ||
            Pending->Deployment || !Pending->ScoutPoses.IsEmpty() ||
            Pending->Credential != FLiveCoreSession::ECredential::Player || Pending->ExpectedRevision != Revision ||
            !Pending->ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) ||
            !Pending->Operation.Equals(TEXT("submit_finite_decision"), ESearchCase::CaseSensitive) ||
            !Pending->Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Id, Pending->Id, Revision, Request, Option),
                ESearchCase::CaseSensitive)) { return false; }
        // Read the wire envelope independently. A finite completion carries only
        // the issued option ID, even when the UI lists the units it will skip.
        namespace Wire = Warhammer::Migration::E01;
        Wire::FCommandEnvelope Sent;
        Wire::FReadError Error;
        FString Selected;
        if (!Wire::ReadCommandEnvelope(Pending->Body, Sent, Error, Wire::EWireProfile::Contract49) ||
            !Sent.CommandId.Equals(Pending->Id, ESearchCase::CaseSensitive) ||
            !Sent.SessionId.Equals(Id, ESearchCase::CaseSensitive) || Sent.ExpectedSessionRevision != Revision ||
            !Sent.RequestId || !Sent.RequestId->Equals(Request, ESearchCase::CaseSensitive) ||
            !Sent.ResultId || !Sent.ResultId->Equals(Pending->Id + TEXT("-result"), ESearchCase::CaseSensitive) ||
            !Sent.SubmissionKind.Equals(TEXT("finite_option"), ESearchCase::CaseSensitive) ||
            !Sent.Json->GetObjectField(TEXT("submission"))->TryGetStringField(TEXT("option_id"), Selected) ||
            !Selected.Equals(Option, ESearchCase::CaseSensitive)) { return false; }
        Commands.Add(Pending->Id);
        return true;
    }
#endif

    static bool DeclineWire(const FString& Body, const FString& CommandId, const FLiveCoreDeclineOffer& Offer)
    {
        namespace Wire = Warhammer::Migration::E01;
        // Inspect the wire body independently of the decline encoder.
        Wire::FCommandEnvelope Sent;
        Wire::FReadError Error;
        if (!Wire::ReadCommandEnvelope(Body, Sent, Error, Wire::EWireProfile::Contract49) ||
            !Sent.CommandId.Equals(CommandId, ESearchCase::CaseSensitive) ||
            !Sent.SessionId.Equals(Offer.SessionId, ESearchCase::CaseSensitive) ||
            Sent.ExpectedSessionRevision != Offer.Revision || !Sent.RequestId || !Sent.ResultId ||
            !Sent.RequestId->Equals(Offer.RequestId, ESearchCase::CaseSensitive) ||
            !Sent.ResultId->Equals(CommandId + TEXT("-result"), ESearchCase::CaseSensitive) ||
            !Sent.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive)) { return false; }
        const auto Payload = Sent.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        FString Kind;
        if (Payload->Values.Num() != 1 || !Payload->TryGetStringField(TEXT("submission_kind"), Kind) ||
            !Kind.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive)) { return false; }
        return true;
    }

    static bool PendingOpeningDecline(const FLiveCoreSession& Client, const FLiveCoreDeclineOffer& Offer,
        TSet<FString>& Commands, bool bBravery)
    {
        const auto& Pending = Client.PendingCommand;
        if (!Pending || (IsOpening496(Client) ? Pending->Scout || Pending->SetupCursor.IsEmpty() : !Pending->Scout) ||
            !Pending->bStratagemDecline || Pending->bOverwatchUse || Pending->bCounterUse ||
            Pending->bRapidIngressDecline || Pending->bHeroicDecline || Pending->bInsaneBraveryDecline != bBravery ||
            Pending->bInsaneBraveryUse ||
            Pending->Deployment || !Pending->ScoutPoses.IsEmpty() || Pending->Id.IsEmpty() || Commands.Contains(Pending->Id) ||
            Pending->Credential != FLiveCoreSession::ECredential::Player || Pending->ExpectedRevision != Offer.Revision ||
            !Pending->ViewerPlayerId.Equals(Offer.ViewerId, ESearchCase::CaseSensitive) ||
            !Pending->Operation.Equals(TEXT("submit_parameterized_decision"), ESearchCase::CaseSensitive)) { return false; }

        if (!DeclineWire(Pending->Body, Pending->Id, Offer)) { return false; }
        Commands.Add(Pending->Id);
        return true;
    }

#if WITH_EDITOR
    // Inspect the retained command independently of the shooting encoder.
    // Firing preserves Core's order. Holding sends an empty list with no targetless entries.
    static bool PendingDeclaration(const FLiveCoreSession& Client, const FLiveCoreShootingOffer& Offer,
        TSet<FString>& Commands, bool bHoldFire, const TArray<int32>& Picks)
    {
        const auto& Pending = Client.PendingCommand;
        const auto Is = [](const FString& Value, const FString& Expected)
        { return Value.Equals(Expected, ESearchCase::CaseSensitive); };
        if (!Pending || !Pending->Scout || Pending->Scout == Offer.Opening || !Pending->bNormalSquad ||
            Pending->bAssaultSquad || Pending->bOverwatchSnap || Pending->Deployment || !Pending->ScoutPoses.IsEmpty() ||
            Pending->bStratagemDecline || Pending->Id.IsEmpty() || Commands.Contains(Pending->Id) ||
            Pending->Credential != FLiveCoreSession::ECredential::Player || Pending->ExpectedRevision != Offer.Revision ||
            !Is(Pending->ViewerPlayerId, Offer.ViewerId) || !Is(Offer.SquadGameId, Client.VerifiedGameId) ||
            !Is(Pending->Operation, TEXT("submit_parameterized_decision"))) { return false; }

        namespace Wire = Warhammer::Migration::E01;
        Wire::FCommandEnvelope Sent;
        Wire::FReadError Error;
        if (!Wire::ReadCommandEnvelope(Pending->Body, Sent, Error, Wire::EWireProfile::Contract49) ||
            !Is(Sent.CommandId, Pending->Id) || !Is(Sent.SessionId, Offer.SessionId) ||
            Sent.ExpectedSessionRevision != Offer.Revision || !Sent.RequestId || !Is(*Sent.RequestId, Offer.RequestId) ||
            !Sent.ResultId || !Is(*Sent.ResultId, Pending->Id + TEXT("-result")) ||
            !Is(Sent.SubmissionKind, TEXT("parameterized_payload"))) { return false; }
        const auto Payload = Sent.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const TArray<TSharedPtr<FJsonValue>>* Shots = nullptr;
        if (!Payload || Payload->Values.Num() != 10 ||
            !Is(Payload->GetStringField(TEXT("proposal_kind")), TEXT("shooting_declaration")) ||
            !Is(Payload->GetStringField(TEXT("proposal_request_id")), Offer.RequestId) ||
            !Is(Payload->GetStringField(TEXT("player_id")), Offer.ViewerId) ||
            !Payload->HasTypedField<EJson::Number>(TEXT("battle_round")) || Payload->GetNumberField(TEXT("battle_round")) != 1 ||
            !Is(Payload->GetStringField(TEXT("unit_instance_id")), Offer.UnitId) ||
            !Is(Payload->GetStringField(TEXT("source_decision_request_id")), Offer.SourceRequestId) ||
            !Is(Payload->GetStringField(TEXT("source_decision_result_id")), Offer.SourceResultId) ||
            !Is(Payload->GetStringField(TEXT("visibility_cache_key")), Offer.VisibilityKey) ||
            !Payload->HasTypedField<EJson::Null>(TEXT("firing_deck_selection")) ||
            !Payload->TryGetArrayField(TEXT("declarations"), Shots) || !Shots) { return false; }
        if (bHoldFire)
        {
            const bool bOpening = Is(Offer.ViewerId, TEXT("player-a")) && Offer.EligibleCount == 5;
            const bool bReturn = Is(Offer.ViewerId, TEXT("player-b")) && Offer.EligibleCount >= 2 && Offer.AllowsReturnSubset();
            if ((!bOpening && !bReturn) || !Picks.IsEmpty() || !Shots->IsEmpty()) { return false; }
            Commands.Add(Pending->Id);
            return true;
        }
        const bool bOpeningSubset = Is(Offer.ViewerId, TEXT("player-a")) && Offer.EligibleCount == 5 &&
            Offer.AllowsOpeningSubset();
        const bool bReturnSubset = Is(Offer.ViewerId, TEXT("player-b")) && Offer.AllowsReturnSubset();
        if (Shots->Num() != Picks.Num() || Shots->IsEmpty() || Offer.EligibleCount < 2 || Shots->Num() > Offer.EligibleCount ||
            (Shots->Num() != Offer.EligibleCount && !bOpeningSubset && !bReturnSubset))
        { return false; }
        // Compact only the chosen physical copies in issued order, even after a reverse selection.
        int32 Row = 0;
        for (int32 I = 0; I < Offer.Weapons.Num(); ++I)
        {
            if (!Picks.Contains(I)) { continue; }
            const auto& Rifle = Offer.Weapons[I];
            if (!Rifle.UnavailableReason.IsEmpty() || !Shots->IsValidIndex(Row)) { return false; }
            const auto& Entry = (*Shots)[Row++];
            if (!Entry || Entry->Type != EJson::Object) { return false; }
            const auto Data = Entry->AsObject();
            const TArray<TSharedPtr<FJsonValue>>* Abilities = nullptr;
            if (!Data || Data->Values.Num() != 9 ||
                !Is(Data->GetStringField(TEXT("attacker_model_instance_id")), Rifle.AttackerModelId) ||
                !Is(Data->GetStringField(TEXT("weapon_instance_id")), Rifle.WeaponId) ||
                !Is(Data->GetStringField(TEXT("wargear_id")), Rifle.WargearId) ||
                !Is(Data->GetStringField(TEXT("weapon_profile_id")), Rifle.ProfileId) ||
                !Is(Data->GetStringField(TEXT("target_unit_instance_id")), Offer.TargetUnitId) ||
                !Is(Data->GetStringField(TEXT("shooting_type")), TEXT("normal")) ||
                !Data->HasTypedField<EJson::Null>(TEXT("firing_deck_source_unit_instance_id")) ||
                !Data->HasTypedField<EJson::Null>(TEXT("firing_deck_source_model_instance_id")) ||
                !Data->TryGetArrayField(TEXT("selected_weapon_ability_ids"), Abilities) ||
                !Abilities || !Abilities->IsEmpty()) { return false; }
        }
        if (Row != Shots->Num()) { return false; }
        Commands.Add(Pending->Id);
        return true;
    }
#endif

    static bool PendingFinite496(const FLiveCoreSession& Client, const TCHAR* Actor, int64 Revision,
        const FString& Request, const FString& Choice)
    {
        const auto& Pending = Client.PendingCommand;
        return Pending && !Pending->Id.IsEmpty() && !Pending->Deployment && Pending->ScoutPoses.IsEmpty() &&
            Pending->Credential == FLiveCoreSession::ECredential::Player && Pending->ExpectedRevision == Revision &&
            Pending->ViewerPlayerId.Equals(Actor, ESearchCase::CaseSensitive) &&
            Pending->Operation.Equals(TEXT("submit_finite_decision"), ESearchCase::CaseSensitive) &&
            Pending->Body.Equals(LiveCoreProtocol::MakeFiniteCommand(Client.GetState().SessionId,
                Pending->Id, Revision, Request, Choice), ESearchCase::CaseSensitive);
    }

    static bool PendingPlacement(const FLiveCoreSession& Client, const FLiveCoreDeploymentRequest& Offer,
        const TArray<FLiveCoreDeploymentPose>& Poses, FString& Id, FString& Body)
    {
        const auto& Pending = Client.PendingCommand;
        // The retained editor request always points to the reviewed delivery.
        // 49.6 uses its setup checkpoint. Only 49.5 fills the Scout command
        // field, with a separate ruleset-bound copy for movement.
        if (!Pending || Pending->Id.IsEmpty() || Pending->Body.IsEmpty() || !Pending->Deployment ||
            !Pending->Deployment->Matches(Offer) || Pending->Deployment->ScoutDelivery != Offer.ScoutDelivery ||
            (IsOpening496(Client) ? Pending->Scout.IsValid() : (Offer.IsNormalMove() || Offer.IsStrategicReserves()) ?
                !Pending->Scout || Pending->Scout == Offer.ScoutDelivery : Pending->Scout != Offer.ScoutDelivery) ||
            Pending->Credential != FLiveCoreSession::ECredential::Player || Pending->ExpectedRevision != Offer.Revision ||
            !Pending->ViewerPlayerId.Equals(Offer.PlayerId, ESearchCase::CaseSensitive) ||
            !Pending->Operation.Equals(TEXT("submit_parameterized_decision"), ESearchCase::CaseSensitive) ||
            !Pending->Body.Equals(LiveCoreProtocol::MakeDeploymentCommand(Offer, Pending->Id, Poses),
                ESearchCase::CaseSensitive)) { return false; }
        if (!Offer.GameId.Equals(Client.VerifiedGameId, ESearchCase::CaseSensitive) ||
            Pending->ScoutPoses.Num() != Poses.Num()) { return false; }
        for (int32 Row = 0; Row < Poses.Num(); ++Row)
        {
            const auto& Retained = Pending->ScoutPoses[Row];
            if (!Retained.ModelId.Equals(Poses[Row].ModelId, ESearchCase::CaseSensitive) ||
                Retained.PositionInches != Poses[Row].PositionInches || Retained.FacingDegrees != Poses[Row].FacingDegrees ||
                Retained.Waypoints.Num() != Poses[Row].Waypoints.Num() ||
                (!Offer.IsNormalMove() && !Offer.IsAdvance() && !Retained.Waypoints.IsEmpty())) { return false; }
            for (int32 Via = 0; Via < Retained.Waypoints.Num(); ++Via)
            {
                if (Retained.Waypoints[Via].PositionInches != Poses[Row].Waypoints[Via].PositionInches ||
                    Retained.Waypoints[Via].FacingDegrees != Poses[Row].Waypoints[Via].FacingDegrees) { return false; }
            }
        }
        Id = Pending->Id;
        Body = Pending->Body;
        return true;
    }
};

namespace LiveCoreFormations495Integration
{
constexpr TCHAR Complete[] = TEXT("complete_reserve_declarations");
constexpr TCHAR Deep[] = TEXT("declare_deep_strike:army-alpha:deep-strike-unit");
constexpr TCHAR Strategic[] = TEXT("declare_strategic_reserves:army-alpha:strategic-reserve-unit");
constexpr TCHAR ScoutChoice[] = TEXT("deploy:army-beta:scout-redeploy-unit");
constexpr TCHAR Draw[] = TEXT("draw");
constexpr TCHAR Normal[] = TEXT("normal_move");
bool Same(const FString& Value, const FString& Expected);
bool NoChoice(const FLiveCoreState& View);
bool Waiting(const FLiveCoreState& View, bool bFormations);
bool ReserveRows(const FLiveCoreState& View, bool bAfterStrategic, bool bAfterDeep = false);

// Check the actual submission independently of the encoder. Every path starts
// on the delivered board, with just the reviewed intermediate and final poses.
bool MovementWire(const FString& Body, const FString& CommandId, const FLiveCoreDeploymentRequest& Path,
    const TArray<FLiveCoreDeploymentPose>& Reviewed, bool bAdvance)
{
    namespace Wire = Warhammer::Migration::E01;
    Wire::FCommandEnvelope Sent;
    Wire::FReadError Error;
    if (!Wire::ReadCommandEnvelope(Body, Sent, Error, Wire::EWireProfile::Contract49) ||
        !Same(Sent.CommandId, CommandId) || !Same(Sent.SessionId, Path.SessionId) ||
        Sent.ExpectedSessionRevision != Path.Revision || !Sent.RequestId || !Same(*Sent.RequestId, Path.RequestId) ||
        !Sent.ResultId || !Same(*Sent.ResultId, CommandId + TEXT("-result")) ||
        !Same(Sent.SubmissionKind, TEXT("parameterized_payload"))) { return false; }
    const auto Payload = Sent.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Witness = Payload->GetObjectField(TEXT("witness"));
    using FValues = TArray<TSharedPtr<FJsonValue>>;
    const FValues* Paths = nullptr;
    const TCHAR* ExpectedAction = bAdvance ? TEXT("advance") : Normal;
    const TCHAR* ExpectedMode = bAdvance ? TEXT("advance") : TEXT("normal");
    if (Payload->Values.Num() != 6 || !Same(Payload->GetStringField(TEXT("proposal_request_id")), Path.RequestId) ||
        !Same(Payload->GetStringField(TEXT("proposal_kind")), ExpectedAction) ||
        !Same(Payload->GetStringField(TEXT("unit_instance_id")), Path.UnitId) ||
        !Same(Payload->GetStringField(TEXT("movement_phase_action")), ExpectedAction) ||
        !Same(Payload->GetStringField(TEXT("movement_mode")), ExpectedMode) ||
        !Witness || Witness->Values.Num() != 1 || !Witness->TryGetArrayField(TEXT("model_paths"), Paths) ||
        !Paths || Paths->IsEmpty() || Paths->Num() != Path.Members.Num() || Reviewed.Num() != Path.Members.Num()) { return false; }
    const auto IsPose = [](const TSharedPtr<FJsonValue>& Value, FVector2D Point, double FacingDegrees)
    {
        if (!Value || Value->Type != EJson::Object) { return false; }
        const auto Pose = Value->AsObject();
        if (!Pose || Pose->Values.Num() != 2) { return false; }
        const auto Position = Pose->GetObjectField(TEXT("position"));
        const auto Facing = Pose->GetObjectField(TEXT("facing"));
        return Position && Facing && Position->Values.Num() == 3 && Facing->Values.Num() == 1 &&
            Position->HasTypedField<EJson::Number>(TEXT("x")) && Position->HasTypedField<EJson::Number>(TEXT("y")) &&
            Position->HasTypedField<EJson::Number>(TEXT("z")) && Facing->HasTypedField<EJson::Number>(TEXT("degrees")) &&
            FMath::IsNearlyEqual(Position->GetNumberField(TEXT("x")), Point.X, 1.e-9) &&
            FMath::IsNearlyEqual(Position->GetNumberField(TEXT("y")), Point.Y, 1.e-9) &&
            Position->GetNumberField(TEXT("z")) == 0 && Facing->GetNumberField(TEXT("degrees")) == FacingDegrees;
    };
    for (int32 Row = 0; Row < Paths->Num(); ++Row)
    {
        if (!(*Paths)[Row] || (*Paths)[Row]->Type != EJson::Object) { return false; }
        const auto Entry = (*Paths)[Row]->AsObject();
        const auto& Start = Path.Members[Row];
        const auto& Endpoint = Reviewed[Row];
        const FValues* Points = nullptr;
        if (!Entry || Entry->Values.Num() != 2 || !Same(Start.ModelId, Endpoint.ModelId) ||
            !Same(Entry->GetStringField(TEXT("model_id")), Endpoint.ModelId) ||
            !Entry->TryGetArrayField(TEXT("poses"), Points) || !Points || Points->Num() != 2 + Endpoint.Waypoints.Num() ||
            !IsPose((*Points)[0], Start.StartInches, Start.StartFacingDegrees) ||
            !IsPose(Points->Last(), Endpoint.PositionInches, Endpoint.FacingDegrees)) { return false; }
        for (int32 Via = 0; Via < Endpoint.Waypoints.Num(); ++Via)
        {
            const auto& Waypoint = Endpoint.Waypoints[Via];
            if (!IsPose((*Points)[Via + 1], Waypoint.PositionInches, Waypoint.FacingDegrees)) { return false; }
        }
    }
    return true;
}

// Both standard games use the same public titles. The actual pair varies with the game.
static bool KnownTacticalTitle(const FString& Card)
{
    static const TCHAR* Known[] = {
        TEXT("A Grievous Blow"), TEXT("A Tempting Target"), TEXT("Assassination"), TEXT("Beacon"),
        TEXT("Behind Enemy Lines"), TEXT("Bring It Down"), TEXT("Burden of Trust"), TEXT("Centre Ground"),
        TEXT("Cleanse"), TEXT("Defend Stronghold"), TEXT("Display of Might"), TEXT("Engage on All Fronts"),
        TEXT("Forward Position"), TEXT("No Prisoners"), TEXT("Outflank"), TEXT("Overwhelming Force"),
        TEXT("Plunder"), TEXT("Secure No Man's Land")
    };
    for (const auto* Title : Known) { if (Same(Card, Title)) { return true; } }
    return false;
}
}

namespace LiveCoreSetup496Integration
{
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;

// The standard session uses tournament Fixed missions. Check all issued rows
// before selecting any ID from the delivered options.
struct FMission
{
    const TCHAR* Id;
    const TCHAR* Label;
    const TCHAR* Summary;
};
constexpr FMission Missions[] = {
    {TEXT("fixed:a-grievous-blow:assassination"), TEXT("Fixed a-grievous-blow assassination"), TEXT("fixed: a-grievous-blow, assassination")},
    {TEXT("fixed:a-grievous-blow:bring-it-down"), TEXT("Fixed a-grievous-blow bring-it-down"), TEXT("fixed: a-grievous-blow, bring-it-down")},
    {TEXT("fixed:assassination:bring-it-down"), TEXT("Fixed assassination bring-it-down"), TEXT("fixed: assassination, bring-it-down")},
    {TEXT("tactical"), TEXT("Tactical"), TEXT("tactical")}
};

// On the reopen route B takes the third Fixed pair and A draws. The other two routes keep A Fixed.
static int32 MissionRow(int32 FixedRow, bool bPlayerB)
{
    if (FixedRow == 2) { return bPlayerB ? FixedRow : 3; }
    return bPlayerB ? 3 : FixedRow;
}

enum class EDeploymentView
{
    None, SelectB, PlacementB, SelectA, PlacementA, RedeployA, RedeployB, PrebattleA, PrebattleB, Movement, DrawA, DrawnMovement,
    CardAction, CardActionB, MovementPathA, FireOverwatch, Shooting, DrawB, FollowingDrawResult,
    FollowingMovement, FollowingReaction, FollowingShooting, LaterReaction, LaterShooting
};
constexpr TCHAR FinishRedeployment[] = TEXT("complete_redeploys");
constexpr TCHAR FinishPrebattle[] = TEXT("complete_prebattle_actions");
constexpr TCHAR DeclineOrders[] = TEXT("decline_stratagem_window");
constexpr TCHAR DeclineReplacement[] = TEXT("decline_tactical_secondary_replacement");
constexpr TCHAR WhenDrawn[] = TEXT("resolve_tactical_secondary_when_drawn");
constexpr TCHAR MoveUnit496[] = TEXT("select_movement_unit");
constexpr TCHAR MoveAction496[] = TEXT("select_movement_action");
constexpr TCHAR Stationary496[] = TEXT("remain_stationary");
constexpr TCHAR Normal496[] = TEXT("normal_move");
constexpr TCHAR Advance496[] = TEXT("advance");
constexpr TCHAR ShootUnit496[] = TEXT("select_shooting_unit");
constexpr TCHAR ShootType496[] = TEXT("select_shooting_type");
constexpr TCHAR NormalShot496[] = TEXT("normal");
constexpr TCHAR EndShooting496[] = TEXT("complete_shooting_phase");

// Compare only the public kind across the two deliveries. An opaque prompt
// never identifies which of A's private choices is pending.
enum class ECardView { Unknown, PrivateA, TargetB, Orders, Replacement, Movement };

static ECardView CardView496(const FLiveCoreState& View, bool bB)
{
    using LiveCoreFormations495Integration::Same;
    using Presentation = ELiveCoreDecisionPresentation;
    if (Same(View.Phase, TEXT("battle / movement"))) { return ECardView::Movement; }
    if (View.DecisionPresentation == Presentation::PrebattleComplete)
    { return bB ? ECardView::PrivateA : ECardView::TargetB; }
    if (bB)
    {
        if (View.DecisionPresentation == Presentation::OpeningNewOrders) { return ECardView::Orders; }
        if (View.DecisionPresentation == Presentation::OpeningReplacement) { return ECardView::Replacement; }
        return Same(View.RequestType, TEXT("select_tempting_target_objective")) ? ECardView::TargetB : ECardView::Unknown;
    }
    if (Same(View.RequestType, TEXT("use_stratagem"))) { return ECardView::Orders; }
    if (Same(View.RequestType, TEXT("replace_tactical_secondary_mission"))) { return ECardView::Replacement; }
    return Same(View.RequestType, WhenDrawn) || Same(View.RequestType, TEXT("select_beacon_unit")) ||
        Same(View.RequestType, TEXT("select_burden_of_trust_guard")) ? ECardView::PrivateA : ECardView::Unknown;
}

// Match the standard display abbreviations or the bracketed ID for a new card.
static const FString* ActiveTitle496(const FLiveCoreState& View, const FString& Id)
{
    using LiveCoreFormations495Integration::Same;
    const FString Fallback = TEXT("[") + Id + TEXT("]");
    return View.TacticalCards.FindByPredicate([&](const FString& Card)
    { return Same(Card, Fallback) || Same(Card.ToLower().Replace(TEXT("'"), TEXT("")).Replace(TEXT(" "), TEXT("-")), Id); });
}

// Check all issued rows. Keep is the preferred test input, wherever it appears.
static bool WhenDrawnRows496(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt, int32& KeepIndex)
{
    using LiveCoreFormations495Integration::Same;
    if (!Same(Prompt.Title, TEXT("When Drawn")) || !Prompt.Detail ||
        !Same(Prompt.Detail, TEXT("Choose what to do with this mission.")))
    { return false; }
    FString Mission;
    KeepIndex = INDEX_NONE;
    for (int32 Index = 0; Index < View.Options.Num(); ++Index)
    {
        const auto& Row = View.Options[Index];
        FString Action, Id;
        if (!Row.Id.Split(TEXT(":"), &Action, &Id) || Id.IsEmpty() || (Index > 0 && !Same(Mission, Id)) ||
            !Row.bAvailable || !View.HasAvailableOption(Row.Id) || Row.ReserveFigures) { return false; }
        Mission = Id;
        const bool bKeep = Same(Action, TEXT("keep"));
        const TCHAR* Verb = bKeep ? TEXT("Keep ") : Same(Action, TEXT("shuffle")) ? TEXT("Shuffle ") :
            Same(Action, TEXT("discard")) ? TEXT("Discard ") : nullptr;
        const auto* Title = ActiveTitle496(View, Id);
        if (!Verb || !Title || !Same(Row.Label, Verb + Id) || !Same(View.FiniteOptionLabel(Index), Verb + *Title))
        { return false; }
        if (bKeep)
        {
            if (KeepIndex != INDEX_NONE) { return false; }
            KeepIndex = Index;
        }
    }
    return !View.Options.IsEmpty();
}

// Check the same buttons for either actor. The caller can request the first
// issued target or the explicit decline, independent of display order.
static bool PriceRows496(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt, bool bOrders,
    int32& ChoiceIndex, FString* BuyTitle = nullptr)
{
    using LiveCoreFormations495Integration::Same;
    if (!Same(View.ViewerPlayerId, View.OpeningTacticalOwner) ||
        !Same(Prompt.Title, bOrders ? TEXT("New Orders") : TEXT("Tactical replacement")) ||
        !Same(View.RequestType, bOrders ? TEXT("use_stratagem") : TEXT("replace_tactical_secondary_mission")))
    { return false; }
    int32 FreeIndex = INDEX_NONE, TargetIndex = INDEX_NONE;
    for (int32 Index = 0; Index < View.Options.Num(); ++Index)
    {
        const auto& Row = View.Options[Index];
        const FString Button = View.FiniteOptionLabel(Index);
        if (Same(Row.Id, bOrders ? DeclineOrders : DeclineReplacement))
        {
            if (FreeIndex != INDEX_NONE ||
                !Same(Row.Label, bOrders ? TEXT("Decline Stratagem Window") : TEXT("Decline tactical secondary replacement")) ||
                !Same(Button, bOrders ? TEXT("Decline New Orders (free)") : TEXT("Decline replacement (free)")))
            { return false; }
            FreeIndex = Index;
            continue;
        }
        FString Id = Row.Id;
        if (!Id.RemoveFromStart(bOrders ? TEXT("use-stratagem:new-orders:target:") : TEXT("replace:"),
            ESearchCase::CaseSensitive) || Id.IsEmpty()) { return false; }
        const auto* Title = ActiveTitle496(View, Id);
        const int32 PriceEnd = Button.Find(TEXT(" CP"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
        if (!Title || !Button.Contains(*Title, ESearchCase::CaseSensitive) ||
            PriceEnd <= 0 || !FChar::IsDigit(Button[PriceEnd - 1])) { return false; }
        if (TargetIndex == INDEX_NONE)
        {
            TargetIndex = Index;
            if (BuyTitle) { *BuyTitle = *Title; }
        }
    }
    ChoiceIndex = BuyTitle && TargetIndex != INDEX_NONE ? TargetIndex : FreeIndex;
    return FreeIndex != INDEX_NONE && (!bOrders || TargetIndex != INDEX_NONE);
}

// A public objective names the other actor. Private prompts name no choice.
static bool CardPrompt496(const FLiveCoreActionPrompt& Prompt, bool bB, bool bTarget)
{
    using LiveCoreFormations495Integration::Same;
    if (!Prompt.Detail) { return false; }
    const FString Detail(Prompt.Detail);
    if (bTarget)
    {
        return Same(Prompt.Title, TEXT("A Tempting Target")) &&
            Same(Detail, bB ? TEXT("Player A chooses an objective. Read only.") :
                TEXT("Player B chooses an objective. Read only."));
    }
    return Same(Prompt.Title, TEXT("Private choice")) &&
        Same(Detail, bB ? TEXT("Player A has a private decision. Read only.") :
            TEXT("Player B has a private decision. Read only."));
}

// Retain each actor's own request identities. Check unit choices by exact ID
// even if their presentation or order changes after a fresh read.
struct FFiniteRequests496
{
    TArray<FString> Requests, Options, Buttons;
    FString Type;

    bool Matches(const FLiveCoreState& View, bool bNew)
    {
        using LiveCoreFormations495Integration::Same;
        if (View.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || View.Options.IsEmpty() ||
            !View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive)) { return false; }
        if (bNew)
        {
            if (Requests.ContainsByPredicate([&](const auto& Id) { return Same(Id, View.RequestId); })) { return false; }
            Requests.Add(View.RequestId);
            Type = View.RequestType;
            Options.Reset();
            Buttons.Reset();
        }
        else if (Requests.IsEmpty() || !Same(Requests.Last(), View.RequestId) || !Same(Type, View.RequestType) ||
            Options.Num() != View.Options.Num()) { return false; }
        const bool bUnits = Same(Type, MoveUnit496) || Same(Type, ShootUnit496) || Same(Type, ShootType496);
        TArray<FString> Current;
        for (int32 Index = 0; Index < View.Options.Num(); ++Index)
        {
            const auto& Row = View.Options[Index];
            const bool bEnabled = !Same(Type, MoveAction496) || Same(Row.Id, Stationary496) ||
                Same(Row.Id, Normal496) || Same(Row.Id, Advance496);
            const auto MatchesId = [&](const auto& Id) { return Same(Id, Row.Id); };
            if (Row.Id.IsEmpty() || Row.Label.IsEmpty() || Row.bAvailable != bEnabled ||
                View.HasAvailableOption(Row.Id) != bEnabled || Row.ReserveFigures ||
                Current.ContainsByPredicate(MatchesId) ||
                (!bNew && (bUnits ? !Options.ContainsByPredicate(MatchesId) : !Same(Options[Index], Row.Id)))) { return false; }
            const FString Button = View.FiniteOptionLabel(Index);
            if (Button.IsEmpty() || (!bNew && !bUnits && !Same(Buttons[Index], Button))) { return false; }
            Current.Add(Row.Id);
            if (bNew && !bUnits) { Buttons.Add(Button); }
        }
        if (bNew) { Options = MoveTemp(Current); }
        return true;
    }
};

// These are display abbreviations on the standard board. They do not
// determine which units or markers Core should offer.
static FString SelectionName496(const FLiveCoreState& View, const FString& Unit)
{
    using LiveCoreFormations495Integration::Same;
    if (Same(Unit, TEXT("army-alpha:deep-strike-unit"))) { return TEXT("Deep Strike"); }
    if (Same(Unit, TEXT("army-alpha:scout-redeploy-unit"))) { return TEXT("Scouts"); }
    if (Same(Unit, TEXT("army-alpha:strategic-reserve-unit"))) { return TEXT("Vehicle"); }
    const auto* Model = View.Models.FindByPredicate([&](const auto& Row)
    { return Same(Row.OwnerPlayerId, View.ViewerPlayerId) && Same(Row.PlacedUnitId, Unit); });
    return Model && !Model->PlacedUnitName.IsEmpty() && !Same(Model->PlacedUnitName, Unit) ?
        FString::Printf(TEXT("%s (%s)"), *Model->PlacedUnitName, *Unit) : Unit;
}

static FString MarkerName496(FString Id)
{
    Id.RemoveFromStart(TEXT("take-and-hold-vs-purge-the-foe-layout-3-"), ESearchCase::CaseSensitive);
    return Id;
}

struct FSelection496
{
    FString Id, Objective, Unit;
    int32 Index = INDEX_NONE;
};

static bool SelectionRows496(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt,
    bool bPreferSkip, FSelection496& Selected)
{
    using LiveCoreFormations495Integration::Same;
    const bool bTarget = Same(View.RequestType, TEXT("select_tempting_target_objective"));
    const bool bBeacon = Same(View.RequestType, TEXT("select_beacon_unit"));
    const bool bGuard = Same(View.RequestType, TEXT("select_burden_of_trust_guard"));
    const bool bOwnerB = Same(View.OpeningTacticalOwner, TEXT("player-b"));
    const bool bActorB = Same(View.ViewerPlayerId, TEXT("player-b"));
    const TCHAR* Actor = bActorB ? TEXT("B") : TEXT("A");
    if ((!bTarget && !bBeacon && !bGuard) || !Prompt.Detail || (bOwnerB != bActorB) != bTarget ||
        !Same(Prompt.Title, bTarget ? TEXT("A Tempting Target") : bBeacon ? TEXT("Beacon") : TEXT("Burden of Trust")) ||
        !Same(View.PlayerHeader(), FString::Printf(TEXT("PLAYER %s   /   R1   /   TURN %s   /   ACT %s"),
            Actor, bOwnerB ? TEXT("B") : TEXT("A"), Actor))) { return false; }

    bool bHasSkip = false, bHasUnit = false;
    for (int32 Index = 0; Index < View.Options.Num(); ++Index)
    {
        const auto& Row = View.Options[Index];
        FString Value = Row.Id;
        const bool bSkip = bGuard && Value.RemoveFromStart(TEXT("skip:"), ESearchCase::CaseSensitive);
        if (!bSkip && !Value.RemoveFromStart(bTarget ? TEXT("tempting:") : bBeacon ? TEXT("beacon:") : TEXT("guard:"),
            ESearchCase::CaseSensitive)) { return false; }
        FSelection496 Item;
        Item.Id = Row.Id;
        Item.Index = Index;
        if (bTarget || bSkip) { Item.Objective = Value; }
        else if (bBeacon) { Item.Unit = Value; }
        // Layout 3 marker IDs have no colons. Keep the entire unit ID after the first separator.
        else if (!Value.Split(TEXT(":"), &Item.Objective, &Item.Unit)) { return false; }
        if (!bBeacon && !View.Objectives.ContainsByPredicate([&](const auto& Marker)
            { return Same(Marker.Id, Item.Objective); })) { return false; }
        // These games deploy the selecting owner's units. Check the reference
        // on the authenticated board without constructing a list of legal units.
        if (!bTarget && !bSkip && !View.Models.ContainsByPredicate([&](const auto& Model)
            { return Same(Model.OwnerPlayerId, View.ViewerPlayerId) && Same(Model.PlacedUnitId, Item.Unit); })) { return false; }
        if (bGuard && Index > 0 && !Same(Item.Objective, Selected.Objective)) { return false; }
        const FString Marker = MarkerName496(Item.Objective);
        const FString Unit = SelectionName496(View, Item.Unit);
        const FString Label = bTarget ? TEXT("Select ") + Item.Objective : bBeacon ? TEXT("Beacon ") + Item.Unit :
            bSkip ? TEXT("Skip ") + Item.Objective : TEXT("Guard ") + Item.Objective + TEXT(" with ") + Item.Unit;
        const FString Button = bTarget ? Label : bBeacon ? TEXT("Beacon ") + Unit :
            bSkip ? TEXT("Skip ") + Marker : TEXT("Guard ") + Marker + TEXT(" with ") + Unit;
        if (!Same(Row.Label, Label) || !Same(View.FiniteOptionLabel(Index), Button)) { return false; }
        if (Index == 0 || (bGuard && (bPreferSkip ? bSkip : !bSkip && !bHasUnit))) { Selected = MoveTemp(Item); }
        bHasSkip |= bSkip;
        bHasUnit |= !bTarget && !bSkip;
    }
    const TCHAR* Detail = bTarget ? TEXT("Select the objective for your opponent.") :
        bBeacon ? TEXT("Choose the unit that will carry the Beacon.") :
        !bHasUnit ? TEXT("Choose Skip for this objective.") :
        bHasSkip ? TEXT("Choose a unit to guard this objective or skip it.") : TEXT("Choose a unit to guard this objective.");
    return Selected.Index != INDEX_NONE && Same(Prompt.Detail, Detail);
}

static bool GuardHistory496(const FLiveCoreState& View, const TArray<FSelection496>& Submitted, bool bOwner,
    FString& GuardLines, FString& Summary)
{
    const auto Choices = View.GuardChoices496();
    if (!bOwner || Submitted.IsEmpty()) { return Choices.IsEmpty(); }
    if (!ActiveTitle496(View, TEXT("burden-of-trust")))
    {
        // Historical rows retain the owner's last verified display, but do
        // not repopulate the active selection accessor.
        Summary += TEXT("\nPrevious guards") + GuardLines;
        return Choices.IsEmpty() && !GuardLines.IsEmpty();
    }
    if (Choices.Num() != Submitted.Num()) { return false; }
    GuardLines.Reset();
    // Check membership independently of result ordering. Render the exact
    // sequence Core returned, including each explicitly skipped marker.
    TSet<FString> Seen;
    for (const auto& Choice : Choices)
    {
        const auto* Answer = Submitted.FindByPredicate([&](const auto& Row)
        { return LiveCoreFormations495Integration::Same(Choice, Row.Id); });
        if (!Answer || Seen.Contains(Answer->Objective)) { return false; }
        Seen.Add(Answer->Objective);
        GuardLines += TEXT("\n") + MarkerName496(Answer->Objective) + TEXT(": ") +
            (Answer->Unit.IsEmpty() ? FString(TEXT("Skip")) : SelectionName496(View, Answer->Unit));
    }
    Summary += FString::Printf(TEXT("\nGuard decisions: %d"), Choices.Num()) + GuardLines;
    return true;
}

// Compare public titles separately from the owner's private selections
// and the objective the other actor may remember from a local receipt.
static bool SelectionHistory496(const FLiveCoreState& View, bool bFollowing, const FString& Target,
    const FString& Beacon, const TArray<FSelection496>& Guards, FString& GuardLines, FString& PublicSummary)
{
    using LiveCoreFormations495Integration::Same;
    const bool bOwner = Same(View.ViewerPlayerId, View.OpeningTacticalOwner);
    const bool bActiveTarget = !Target.IsEmpty() && ActiveTitle496(View, TEXT("a-tempting-target"));
    const bool bActiveBeacon = bOwner && !Beacon.IsEmpty() && ActiveTitle496(View, TEXT("beacon"));
    FString Selections;
    if (!Target.IsEmpty()) { Selections += (bActiveTarget ? TEXT("\nTarget: ") : TEXT("\nPrevious target: ")) + Target; }
    if (bOwner && !Beacon.IsEmpty())
    { Selections += (bActiveBeacon ? TEXT("\nBeacon: ") : TEXT("\nPrevious Beacon: ")) + SelectionName496(View, Beacon); }
    return Same(View.TemptingObjective496(bFollowing), bActiveTarget ? Target : FString()) &&
        View.TemptingObjective496(!bFollowing).IsEmpty() && Same(View.BeaconUnit496(), bActiveBeacon ? Beacon : FString()) &&
        GuardHistory496(View, Guards, bOwner, GuardLines, Selections) &&
        (Selections.IsEmpty() || PublicSummary.RemoveFromEnd(Selections, ESearchCase::CaseSensitive));
}

// Independent expectations for the standard Layout 3, including distinct
// physical pieces that share a logical area. Check every accepted live read.
static bool StandardTerrain(const FLiveCoreState& View)
{
    constexpr int32 Counts[] = {14, 11, 14, 15, 14, 14, 11, 9, 9, 11, 14, 14, 15, 14, 11, 14};
    constexpr const TCHAR* Links[] = {
        TEXT("attacker-home-01"), nullptr, nullptr, nullptr, nullptr, TEXT("expansion-01"), nullptr, TEXT("central-01"),
        TEXT("central-02"), nullptr, TEXT("expansion-02"), nullptr, nullptr, nullptr, nullptr, TEXT("defender-home-01")};
    static_assert(UE_ARRAY_COUNT(Counts) == UE_ARRAY_COUNT(Links));
    if (View.Terrain.Num() != 30 || View.Objectives.Num() != 6 ||
        View.TerrainAreas.Num() != static_cast<int32>(UE_ARRAY_COUNT(Counts))) { return false; }
    const FString Prefix = TEXT("take-and-hold-vs-purge-the-foe-layout-3-");
    for (int32 Index = 0; Index < View.TerrainAreas.Num(); ++Index)
    {
        const auto& Area = View.TerrainAreas[Index];
        if (Area.Id != Prefix + FString::Printf(TEXT("terrain-area-%02d"), Index + 1) ||
            Area.PolygonInches.Num() != Counts[Index] ||
            Area.ObjectiveId != (Links[Index] ? Prefix + Links[Index] : FString())) { return false; }
    }
    return true;
}

bool SetupView(const FLiveCoreState& View, bool bPlayerB, bool bRevealed,
    EDeploymentView Deployment = EDeploymentView::None, int32 AlphaPlaced = 0)
{
    const bool bDeployment = Deployment != EDeploymentView::None;
    const bool bBetaPlaced = bDeployment && Deployment != EDeploymentView::SelectB && Deployment != EDeploymentView::PlacementB;
    const int32 Placed = bBetaPlaced ? 5 + AlphaPlaced : 0;
    const bool bChoosing = bPlayerB ? Deployment == EDeploymentView::SelectB : Deployment == EDeploymentView::SelectA;
    const bool bPath = !bPlayerB && Deployment == EDeploymentView::MovementPathA;
    const bool bEditing = bPlayerB ? Deployment == EDeploymentView::PlacementB : Deployment == EDeploymentView::PlacementA || bPath;
    const bool bRedeploying = bPlayerB ? Deployment == EDeploymentView::RedeployB : Deployment == EDeploymentView::RedeployA;
    const bool bPrebattle = bPlayerB ? Deployment == EDeploymentView::PrebattleB : Deployment == EDeploymentView::PrebattleA;
    const bool bDrawing = Deployment == (bPlayerB ? EDeploymentView::DrawB : EDeploymentView::DrawA);
    const bool bMoving = bPlayerB ? Deployment == EDeploymentView::FollowingMovement :
        Deployment == EDeploymentView::Movement || Deployment == EDeploymentView::DrawnMovement;
    const bool bResponding = bPlayerB ? Deployment == EDeploymentView::FireOverwatch || Deployment == EDeploymentView::LaterReaction :
        Deployment == EDeploymentView::FollowingReaction;
    const bool bShooting = bPlayerB ? Deployment == EDeploymentView::FollowingShooting :
        Deployment == EDeploymentView::Shooting || Deployment == EDeploymentView::LaterShooting;
    const bool bDrawn = Deployment == EDeploymentView::DrawnMovement || Deployment == EDeploymentView::CardAction ||
        Deployment == EDeploymentView::CardActionB || Deployment == EDeploymentView::FollowingDrawResult ||
        Deployment == EDeploymentView::FollowingMovement || Deployment == EDeploymentView::FollowingReaction ||
        Deployment == EDeploymentView::FollowingShooting || Deployment == EDeploymentView::LaterReaction ||
        Deployment == EDeploymentView::LaterShooting;
    const bool bCardAction = bPlayerB ? Deployment == EDeploymentView::CardActionB : Deployment == EDeploymentView::CardAction;
    if (!View.Setup496 || !StandardTerrain(View) || !View.bHasSession || View.bHandoffPending ||
        View.LastHttpStatus != 200 || View.bCanReconcile ||
        !View.ViewerPlayerId.Equals(bPlayerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) ||
        View.SessionRevision < 0 || View.ProjectionRevision != View.SessionRevision ||
        View.OpeningChoices.IsValid() != bRevealed ||
        (!bDrawn && (!View.TacticalCards.IsEmpty() || !View.OpeningTacticalOwner.IsEmpty() || !View.OpeningTacticalSummary().IsEmpty() ||
            !View.BeaconUnit496().IsEmpty() || !View.GuardChoices496().IsEmpty())) ||
        View.OpeningDrawOffer.IsValid() != bDrawing || View.TacticalDraw.IsSet() != bDrawing ||
        View.OpeningKeepOffer.IsValid() != bCardAction || View.NewOrders || View.MissionReplacement ||
        View.ReserveOffer.IsValid() != (bRevealed && !bPlayerB && !bDeployment) ||
        View.ScoutUnitOffer.IsValid() != bChoosing ||
        View.RedeployOffer.IsValid() != bRedeploying || View.PrebattleOffer.IsValid() != bPrebattle ||
        View.Deployment.IsSet() != bEditing ||
        View.FixedMovementOffer.IsValid() != bMoving || View.FixedShootingOffer.IsValid() != bShooting ||
        View.ScoutCoherencyOffer || View.Shooting || View.Melee ||
        View.OpeningScoutHit || View.OpeningScoutWound || View.OpeningScoutSave || View.OpeningScoutAttack != 0 ||
        View.Overwatch.IsValid() != bResponding || View.CurrentDecline() != View.Overwatch || View.bDisplayDeclineSnapshot ||
        View.MovementOrder || View.FinalResult ||
        View.BattleTurn.IsValid() != (bDrawing || bCardAction || bMoving || bPath || bResponding || bShooting) ||
        View.Models.Num() != Placed || View.UnplacedModelCount != 14 - Placed ||
        !View.bHasPublicArmyRosters || View.PublicArmyRosters.Num() != 2) { return false; }
    const auto HasArmy = [&View, bDeployment](const TCHAR* Player, const TCHAR* Army, int32 Units)
    {
        return View.PublicArmyRosters.ContainsByPredicate([&](const FLiveCorePublicArmyRoster& Row)
        {
            const bool bDisclosed = bDeployment || Row.PlayerId.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive);
            return Row.PlayerId.Equals(Player, ESearchCase::CaseSensitive) && Row.ArmyId.Equals(Army, ESearchCase::CaseSensitive) &&
                Row.UnitSelectionIds.Num() == Units && Row.bAttachmentsDisclosed == bDisclosed && Row.bStartingCargoDisclosed == bDisclosed &&
                Row.Attachments.IsEmpty() && Row.StartingCargo.IsEmpty();
        });
    };
    return HasArmy(TEXT("player-a"), TEXT("army-alpha"), 3) && HasArmy(TEXT("player-b"), TEXT("army-beta"), 1);
}

bool CurrentOffer(const FLiveCoreState& View, bool bPlayerB)
{
    if (!SetupView(View, bPlayerB, false) || !View.MissionSummary.IsEmpty() || View.AcceptedActionCount != 0 ||
        View.bLastCommandHasOutcome || !View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) ||
        !View.RequestType.Equals(TEXT("select_secondary_missions"), ESearchCase::CaseSensitive) ||
        !View.Phase.Equals(TEXT("setup / select_secondary_missions"), ESearchCase::CaseSensitive) ||
        View.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || !View.SecondaryOffer ||
        View.OpeningButtonOffer() != View.SecondaryOffer || View.Options.Num() != static_cast<int32>(UE_ARRAY_COUNT(Missions)))
    { return false; }
    for (int32 Index = 0; Index < View.Options.Num(); ++Index)
    {
        const auto& Row = View.Options[Index];
        if (!Row.bAvailable || !View.HasAvailableOption(Row.Id) || !Row.Id.Equals(Missions[Index].Id, ESearchCase::CaseSensitive) ||
            !Row.Label.Equals(Missions[Index].Label, ESearchCase::CaseSensitive)) { return false; }
    }
    return true;
}

// Keep observing through client replacement, refresh, the curtain and shutdown.
// Creation and start are distinct administrator POSTs. All player choices
// must use the original session, including after a fresh open.
struct FRequests
{
    void Observe(const FLiveCoreState& View, const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
    {
        if (Verb.Equals(TEXT("GET"), ESearchCase::CaseSensitive) && !bMutation)
        {
            if (bAdministrator)
            {
                ++Catalogs;
                bUnexpected |= Catalogs != 1 || Creates != 0 || !Path.Equals(TEXT("/rules-catalog"), ESearchCase::CaseSensitive);
            }
            else
            {
                bUnexpected |= Starts != 1;
                if (Path.Equals(SessionPath, ESearchCase::CaseSensitive)) { ++Metadata; }
                else if (Path.Equals(SessionPath + TEXT("/projection"), ESearchCase::CaseSensitive)) { ++Projections; }
                else { bUnexpected = true; }
            }
            return;
        }
        bUnexpected |= !Verb.Equals(TEXT("POST"), ESearchCase::CaseSensitive) || !bMutation;
        if (bAdministrator && Path.Equals(TEXT("/sessions"), ESearchCase::CaseSensitive))
        {
            ++Creates;
            bUnexpected |= Creates != 1 || Catalogs != 1;
            return;
        }
        if (bAdministrator)
        {
            ++Starts;
            SessionPath = TEXT("/sessions/") + View.SessionId;
            bUnexpected |= Creates != 1 || View.SessionId.IsEmpty();
        }
        else { ++PlayerPosts; }
        bUnexpected |= Starts != 1 || !Path.Equals(SessionPath + TEXT("/commands"), ESearchCase::CaseSensitive);
    }
    bool Matches(const FLiveCoreState& View, int32 ExpectedPosts) const
    {
        return !bUnexpected && Catalogs == 1 && Creates == 1 && Starts == 1 && PlayerPosts == ExpectedPosts &&
            SessionPath.Equals(TEXT("/sessions/") + View.SessionId, ESearchCase::CaseSensitive);
    }
    FString SessionPath;
    int32 Catalogs = 0, Creates = 0, Starts = 0, PlayerPosts = 0;
    int32 Metadata = 0, Projections = 0;
    bool bUnexpected = false;
};

struct FAlphaUnit
{
    const TCHAR* Id;
    const TCHAR* Label;
    int32 Count;
    const TCHAR* PlacementSummary;
};
constexpr FAlphaUnit AlphaScouts{TEXT("deploy:army-alpha:scout-redeploy-unit"), TEXT("Deploy army-alpha:scout-redeploy-unit"), 5,
    TEXT("Scouts / 5 models. Hand off to Player A for placement.")};
constexpr FAlphaUnit AlphaVehicle{TEXT("deploy:army-alpha:strategic-reserve-unit"), TEXT("Deploy army-alpha:strategic-reserve-unit"), 1,
    TEXT("Vehicle / 1 model. Hand off to Player A for placement.")};
constexpr FAlphaUnit AlphaDeep{TEXT("deploy:army-alpha:deep-strike-unit"), TEXT("Deploy army-alpha:deep-strike-unit"), 3,
    TEXT("Deep Strike / 3 models. Hand off to Player A for placement.")};

bool AlphaRows(const FLiveCoreState& View, bool bExpectDeep, bool bExpectVehicle)
{
    using LiveCoreFormations495Integration::Same;
    int32 Index = 0;
    const auto Issued = [&](const FAlphaUnit& Unit)
    {
        if (!View.Options.IsValidIndex(Index)) { return false; }
        const auto& Row = View.Options[Index++];
        return Same(Row.Id, Unit.Id) && Same(Row.Label, Unit.Label) && Row.bAvailable &&
            View.HasAvailableOption(Row.Id) && !Row.ReserveFigures;
    };
    return (!bExpectDeep || Issued(AlphaDeep)) && Issued(AlphaScouts) &&
        (!bExpectVehicle || Issued(AlphaVehicle)) && Index == View.Options.Num();
}

// Continue each live game from its existing A mission row. The handoff test
// (0) plays Strategic then Deep. RealSessionAction (1) plays Deep then Complete.
// ReopenSessionAction (2) completes immediately. After placing B's Scouts,
// A deploys Deep Strike (2 only), the vehicle (1 and 2), then Scouts (all).
// Share fresh opens and refreshes across games. Correct one pose for B in
// RealSessionAction and one for A in ReopenSessionAction. A and then B
// complete redeployment, then pre-battle, without moving. Advance Scouts and
// inspect a reserve (0). After a Normal Move and a reserve hold, B declines
// Fire Overwatch. A chooses the Scouts, then ends Shooting on the refreshed
// list. B draws, follows the issued choices and holds the Scouts. After any
// issued decline, use B's End Shooting. Follow the next Movement offers,
// prefer a deployed shooter and Normal, then inspect the next interaction
// on both views (1). No mission opportunity or further draw is answered.
// Tactical A follows the choices to Movement (2).
struct FReserveRoute
{
    enum class EStep
    {
        Start, ChooseB, HiddenB, FirstA, RemainingA, WaitingB, ReopenA, DeployA, DeployB, ReopenChoiceB,
        PlacementB, ReopenPlacementB, PlacementA, ReopenPlacementA, ReturnB, RefreshB, LockedB, RecoveredB,
        PlacedB, RefreshPlacedB, ReopenPlacedB, PlacedA, ReopenPlacedA,
        SelectedA, RefreshSelectedA, BSeesSelection, ReturnSelectedA, LockedA, RecoveredA,
        AlphaPlaced, RefreshAlpha, ReopenAlpha, BSeesBoard, RefreshBoardB,
        ReturnRedeployA, CompletedA, RedeployB, RefreshRedeployB, ReopenRedeployB,
        CompletedB, PrebattleA, RefreshPrebattleA, ReopenPrebattleA,
        PassedA, PrebattleB, RefreshPrebattleB, ReopenPrebattleB,
        PassedB, RefreshBattleB, BattleA, RefreshBattleA, ReopenBattleA,
        DrawnA, RefreshDrawnA, DrawnB, RefreshDrawnB, ReturnDrawnA, ReopenDrawnA, ReopenDrawnB, ResumeDrawnA,
        ResumeTargetB, TargetedB, RefreshTargetedB, TargetedA, RefreshTargetedA,
        SelectedMoveA, StationaryA, RefreshStationaryA, WatchMoveB, ReturnMoveA,
        SelectedVehicleA, ReviewPathA, RefreshPathA, MovedA, RefreshMovedA,
        SelectedDeepA, OverwatchA, OverwatchB, RefreshOverwatchB,
        ShootingB, RefreshShootingB, ShootingA, RefreshShootingA,
        ShotTypeA, WatchTypeB, ReturnTypeA, RemainingShooterA, EndedA, RefreshEndedA, CommandB, RefreshCommandB,
        FollowingDrawB, RefreshReceiptB, FollowingDrawA, RefreshFollowingDrawA, InspectChoiceA, ReturnChoiceB,
        FollowingTargetA, RefreshReceiptA, ReturnOwnerB, RefreshOwnerB,
        ReturnMoveB, SelectedMoveB, StationaryB, ReactionA, RefreshReactionA, DeclinedA,
        LaterResultB, RefreshLaterResultB, LaterA, RefreshLaterA, LaterMoveA, RefreshLaterMoveA,
        LaterReactionB, RefreshLaterReactionB, InspectLaterB, RefreshInspectLaterB,
        ReturnLaterShooterA, LaterShotA, RefreshLaterShotA
    };
    EStep Step = EStep::Start;
    int32 Posts = 0, Metadata = 0, Projections = 0;
    int64 Before = -1, WaitingRevision = -1, BoardRevisionA = -1, BoardRevisionB = -1;
    FString PreviousRequest, PreviousChoice, AlphaChoiceRequest;
    TSharedPtr<const FLiveCoreOpeningOffer> PreviousOffer, FirstShooters, FirstShotType, FirstMove, FirstAction;
    TSharedPtr<const FLiveCoreDeclineOffer> PreviousDecline, FirstReaction;
    // Retain each review as an independent expectation for both public boards.
    FDeploymentDraft Beta, Alpha, MovementPath;
    TArray<FDeploymentDraft> PlacedAlpha;
    TArray<FLiveCoreTerrainArea> OriginalAreas;
    int32 DrawCount = 0;
    TArray<FString> DrawnTitles;
    FString FollowingSummary, FollowingPhase, FollowingTitle, FollowingDetail;
    FString SelectedShooter;
    int32 LaterMovement = 0, LaterReaction = 0, LaterShooting = 0;
    FFiniteRequests496 CardRequestsA, CardRequestsB, TurnRequestsA, TurnRequestsB;
    TArray<FSelection496> GuardAnswers;
    ECardView PublicCardView = ECardView::Unknown;
    FString TargetObjective, BeaconUnit, GuardLines, PaidTitle;
    int32 PaidCommandPoints = INDEX_NONE;
    bool bPaidOrders = false, bInspectedPayment = false, bDeclinedA = false;
    bool bInspectShooting = false, bDeclarationStop = false;
    int32 Kept = 0, Declined = 0, LastPostsB = 0, TurnPosts = 0, FollowingWhen = 0, FollowingAccepted = 0;
    bool bMandatoryRedraw = false, bMaskedB = false;
    TSharedPtr<FLiveCoreSession> ReceiptClient;
    FString InvalidId, InvalidBody, Diagnostic;

    bool Active() const { return Step != EStep::Start; }
    bool Recovered() const { return Step == EStep::RecoveredB || Step == EStep::RecoveredA; }
    bool CheckingRejection() const { return Step == EStep::LockedB || Step == EStep::LockedA || Recovered(); }

    bool SameAreas(const FLiveCoreState& View) const
    {
        using LiveCoreFormations495Integration::Same;
        if (OriginalAreas.Num() != View.TerrainAreas.Num()) { return false; }
        for (int32 Index = 0; Index < OriginalAreas.Num(); ++Index)
        {
            const auto& Area = View.TerrainAreas[Index];
            const auto& Original = OriginalAreas[Index];
            if (!Same(Area.Id, Original.Id) || !Same(Area.LogicalId, Original.LogicalId) ||
                !Same(Area.Classification, Original.Classification) || !Same(Area.TemplateId, Original.TemplateId) ||
                !Same(Area.ObjectiveId, Original.ObjectiveId) || Area.CenterInches != Original.CenterInches ||
                Area.RotationDegrees != Original.RotationDegrees || Area.PolygonInches != Original.PolygonInches)
            { return false; }
        }
        return true;
    }

    bool ReviewPlacement(const FLiveCoreState& View, FDeploymentDraft& Draft, const TCHAR* UnitChoice,
        int32 Count, bool bPlayerB, bool bInvalid) const
    {
        using LiveCoreFormations495Integration::Same;
        const auto& Current = *View.Deployment;
        if (!Current.ScoutDelivery || Current.Action != ELiveCoreGroundAction::Deployment || !Current.HasPlacementContext() ||
            !Same(Current.SessionId, View.SessionId) || Current.Revision != View.ProjectionRevision ||
            !Same(Current.PlayerId, View.ViewerPlayerId) || !Same(Current.RequestId, View.RequestId) ||
            !Same(Current.ArmyId, bPlayerB ? TEXT("army-beta") : TEXT("army-alpha")) ||
            !Same(TEXT("deploy:") + Current.UnitId, UnitChoice) || Current.Members.Num() != Count ||
            (Draft.Offer && (Current.ScoutDelivery == Draft.Offer->ScoutDelivery || !Current.Matches(*Draft.Offer))))
        { return false; }

        // Use the editor's decimal rows in the exact issued order. Only Core judges the endpoint.
        constexpr const TCHAR* AlphaY[] = {TEXT("57"), TEXT("55.2"), TEXT("53.4")};
        constexpr const TCHAR* BetaY[] = {TEXT("3"), TEXT("4.8"), TEXT("6.6")};
        constexpr const TCHAR* Columns[][2] = {{TEXT("3"), TEXT("4.8")}, {TEXT("11"), TEXT("12.8")}, {TEXT("19"), TEXT("20.8")}};
        const int32 Slot = bPlayerB ? 0 : PlacedAlpha.Num();
        if (Slot >= static_cast<int32>(UE_ARRAY_COUNT(Columns))) { return false; }
        TArray<FDeploymentRow> Rows;
        Rows.Reserve(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const auto& Member = Current.Members[Index];
            if (Member.ModelId.IsEmpty() || Member.Rectangle || Member.Ellipse ||
                !FMath::IsNearlyEqual(Member.RadiusInches, (Count == 1 ? 60.0 : 16.0) / 25.4, 1.e-9) ||
                Rows.ContainsByPredicate([&](const auto& Row) { return Same(Row.ModelId, Member.ModelId); })) { return false; }
            Rows.Add(FDeploymentRow{Member.ModelId, Columns[Slot][Index / 3],
                bPlayerB ? BetaY[Index % 3] : AlphaY[Index % 3], bPlayerB ? TEXT("180") : TEXT("0")});
        }
        const TCHAR* Outside = bPlayerB ? TEXT("45") : TEXT("15");
        if (Recovered())
        {
            Draft.OnSessionChanged(View);
            if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer || !Draft.Poses.IsEmpty() ||
                !Draft.Error.IsEmpty() || Draft.Rows.Num() != Count) { return false; }
            for (int32 Index = 0; Index < Count; ++Index)
            {
                const auto& Restored = Draft.Rows[Index];
                if (!Same(Restored.ModelId, Rows[Index].ModelId) || !Same(Restored.X, Rows[Index].X) ||
                    !Same(Restored.Y, Index == Count - 1 ? Outside : *Rows[Index].Y) ||
                    !Same(Restored.Facing, Rows[Index].Facing) || !Restored.Waypoints.IsEmpty()) { return false; }
            }
            Draft.Rows.Last().Y = Rows.Last().Y;
            Rows = MoveTemp(Draft.Rows);
        }
        else
        {
            Draft = FDeploymentDraft();
            if (Step == EStep::SelectedA)
            {
                auto Incomplete = Rows;
                Incomplete.Last().Y.Reset();
                if (Draft.Review(Current, MoveTemp(Incomplete)) || Draft.Error.IsEmpty() || Draft.Offer ||
                    !Draft.Poses.IsEmpty() || Draft.Stage != FDeploymentDraft::EStage::Editing) { return false; }
            }
            if (bInvalid) { Rows.Last().Y = Outside; }
        }
        return Draft.Review(Current, MoveTemp(Rows)) && Draft.Stage == FDeploymentDraft::EStage::Review &&
            Draft.Offer && Draft.Offer->ScoutDelivery == Current.ScoutDelivery && Draft.Offer->Matches(Current) &&
            Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered && Draft.Poses.Num() == Count && Draft.Error.IsEmpty();
    }

    bool ReviewMovementPath(const FLiveCoreState& View, bool bAdvance)
    {
        using LiveCoreFormations495Integration::Same;
        if (!View.Deployment || View.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment ||
            View.OpeningButtonOffer() || !View.Options.IsEmpty() || !Same(View.RequestType, TEXT("submit_movement_proposal")) ||
            !View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) ||
            TurnRequestsA.Requests.Contains(View.RequestId)) { return false; }
        const auto& Current = *View.Deployment;
        const auto& Fixture = bAdvance ? AlphaScouts : AlphaVehicle;
        if (Current.Action != (bAdvance ? ELiveCoreGroundAction::Advance : ELiveCoreGroundAction::NormalMove) ||
            !Current.ScoutDelivery || Current.ArrivalMethods || !Current.HasPlacementContext() ||
            !Current.SupportsWaypoints() || Current.Members.Num() != Fixture.Count ||
            (bAdvance ? Current.AdvanceBonusInches <= 0 || Current.AdvanceRollDigest.IsEmpty() :
                Current.AdvanceBonusInches != 0 || !Current.AdvanceRollDigest.IsEmpty()) ||
            !Same(Current.PlayerId, View.ViewerPlayerId) || !Same(Current.ArmyId, TEXT("army-alpha")) ||
            !Same(TEXT("deploy:") + Current.UnitId, Fixture.Id) || !Same(Current.RequestId, View.RequestId) ||
            !Same(Current.SessionId, View.SessionId) || !Same(TEXT("session-") + Current.GameId, View.SessionId) ||
            Current.Revision != View.ProjectionRevision || (MovementPath.Offer &&
                (Current.ScoutDelivery == MovementPath.Offer->ScoutDelivery || !Current.Matches(*MovementPath.Offer))))
        { return false; }

        // OnBoard already checked the deployment coordinates. Keep this input independent
        // of the random Advance bonus and include an intermediate pose on the first path.
        const FVector2D Shift(bAdvance ? -0.5 : 1.0, 0);
        TArray<FDeploymentRow> Rows;
        Rows.Reserve(Current.Members.Num());
        for (const auto& Start : Current.Members)
        {
            const auto* Model = View.Models.FindByPredicate([&](const auto& Row) { return Same(Row.Id, Start.ModelId); });
            if (!Model || !Same(Model->PlacedUnitId, Current.UnitId) || !Same(Model->OwnerPlayerId, Current.PlayerId) ||
                Start.PlacedPoseDigest.IsEmpty() || Start.StartFacingDegrees != 0 ||
                Model->PositionInches != FVector(Start.StartInches, 0) || Model->FacingDegrees != Start.StartFacingDegrees ||
                Model->RadiusInches != Start.RadiusInches) { return false; }
            FDeploymentRow Input{Start.ModelId, FString::SanitizeFloat(Start.StartInches.X + Shift.X),
                FString::SanitizeFloat(Start.StartInches.Y)};
            if (Rows.IsEmpty())
            {
                Input.Waypoints.Add(Warhammer::LiveCore::FWaypointRow{
                    FString::SanitizeFloat(Start.StartInches.X + Shift.X / 2), Input.Y});
            }
            Rows.Add(MoveTemp(Input));
        }
        MovementPath = FDeploymentDraft();
        if (!MovementPath.Review(Current, MoveTemp(Rows)) || MovementPath.Stage != FDeploymentDraft::EStage::Review ||
            !MovementPath.Offer || MovementPath.Offer->ScoutDelivery != Current.ScoutDelivery ||
            !MovementPath.Offer->Matches(Current) || MovementPath.PlacementChoice() != ELiveCorePlacementChoice::Offered ||
            !MovementPath.Error.IsEmpty() || MovementPath.Poses.Num() != Current.Members.Num()) { return false; }
        for (int32 Index = 0; Index < Current.Members.Num(); ++Index)
        {
            const auto& Start = Current.Members[Index];
            const auto& End = MovementPath.Poses[Index];
            if (!Same(End.ModelId, Start.ModelId) || !End.PositionInches.Equals(Start.StartInches + Shift, 1.e-9) ||
                End.FacingDegrees != 0 || End.Waypoints.Num() != (Index == 0 ? 1 : 0) ||
                (Index == 0 && (!End.Waypoints[0].PositionInches.Equals(Start.StartInches + Shift * 0.5, 1.e-9) ||
                    End.Waypoints[0].FacingDegrees != 0))) { return false; }
        }
        return true;
    }

    bool OnBoard(const FLiveCoreState& View, const FDeploymentDraft& Draft, int32 Slot) const
    {
        using LiveCoreFormations495Integration::Same;
        if (!Draft.Offer || Draft.Stage != FDeploymentDraft::EStage::Submitted ||
            Draft.Poses.Num() != Draft.Offer->Members.Num()) { return false; }
        const auto& Offer = *Draft.Offer;
        const bool bPlayerB = Same(Offer.PlayerId, TEXT("player-b"));
        for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
        {
            const auto& Pose = Draft.Poses[Index];
            const auto* Model = View.Models.FindByPredicate([&](const auto& Row) { return Same(Row.Id, Pose.ModelId); });
            const auto* Moved = MovementPath.Stage == FDeploymentDraft::EStage::Submitted ?
                MovementPath.Poses.FindByPredicate([&](const auto& Row) { return Same(Row.ModelId, Pose.ModelId); }) : nullptr;
            const auto& Expected = Moved ? *Moved : Pose;
            const double Offset = 1.8 * (Index % 3);
            const FVector2D Input(3.0 + 8.0 * Slot + 1.8 * (Index / 3), bPlayerB ? 3.0 + Offset : 57.0 - Offset);
            if (!Model || !Same(Pose.ModelId, Offer.Members[Index].ModelId) || !Same(Model->OwnerPlayerId, Offer.PlayerId) ||
                !Same(Model->PlacedUnitId, Offer.UnitId) || !Pose.PositionInches.Equals(Input, 1.e-9) ||
                Pose.FacingDegrees != (bPlayerB ? 180.0 : 0.0) || !Pose.Waypoints.IsEmpty() ||
                Model->Rectangle || Model->Ellipse || Model->RadiusInches != Offer.Members[Index].RadiusInches ||
                Model->FacingDegrees != Expected.FacingDegrees || !Model->PositionInches.Equals(FVector(Expected.PositionInches, 0), 1.e-9))
            { return false; }
        }
        return true;
    }

    // Join each issued unit to the original submitted placement and the current
    // inspector by owner, unit and physical model IDs. OnBoard checks the poses,
    // including accepted movement. An unplaced unit must never focus a model.
    bool UnitRows(const FLiveCoreState& View, int32 Completion = INDEX_NONE) const
    {
        using LiveCoreFormations495Integration::Same;
        using namespace Warhammer::LiveCore;
        const auto Roster = PlacedUnitRows(View);
        for (int32 Index = 0; Index < View.Options.Num(); ++Index)
        {
            if (Index == Completion) { continue; }
            const auto& Row = View.Options[Index];
            if (!Row.OfferedUnit || Row.OfferedUnit->ModelIds.IsEmpty() ||
                (Completion == INDEX_NONE && !Same(View.FiniteOptionLabel(Index), Row.Label))) { return false; }
            const auto& Unit = *Row.OfferedUnit;
            const auto Matches = [&](const FDeploymentDraft& Draft)
            {
                return Draft.Offer && Same(Draft.Offer->PlayerId, View.ViewerPlayerId) &&
                    Same(Draft.Offer->UnitId, Row.Id);
            };
            const auto* Review = Matches(Beta) ? &Beta : PlacedAlpha.FindByPredicate(Matches);
            const auto* Placed = Roster.FindByPredicate([&](const auto& Item)
            { return Same(Item.OwnerPlayerId, View.ViewerPlayerId) && Same(Item.UnitId, Row.Id); });
            const auto Members = FocusMembers(View, Index);
            if (Unit.Location != ELiveCoreUnitLocation::Battlefield)
            {
                if (Completion != INDEX_NONE || Review || Placed || !Members.IsEmpty() ||
                    Unit.ModelIds.ContainsByPredicate([&](const auto& Id)
                    { return View.Models.ContainsByPredicate([&](const auto& Model) { return Same(Model.Id, Id); }); }))
                { return false; }
                continue;
            }
            if (!Review || !Placed || Placed->Label.IsEmpty() || Review->Poses.Num() != Unit.ModelIds.Num() ||
                Placed->ModelIds.Num() != Unit.ModelIds.Num() || Members.Num() != Unit.ModelIds.Num() ||
                !Members.Contains(InspectPlacedUnit(View, *Placed, INDEX_NONE))) { return false; }
            for (const auto& Pose : Review->Poses)
            {
                const auto IsMember = [&](const auto& Id) { return Same(Id, Pose.ModelId); };
                if (!Unit.ModelIds.ContainsByPredicate(IsMember) || !Placed->ModelIds.ContainsByPredicate(IsMember))
                { return false; }
            }
            for (int32 Model = 0; Model < View.Models.Num(); ++Model)
            {
                const bool bMember = Same(View.Models[Model].OwnerPlayerId, View.ViewerPlayerId) &&
                    Same(View.Models[Model].PlacedUnitId, Row.Id);
                if (Members.Contains(Model) != bMember || (FocusForModel(View, Model) == Index) != bMember) { return false; }
            }
        }
        return true;
    }

    bool MovementRows(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt, bool bB, bool bFollowing, bool bLater)
    {
        using namespace LiveCoreFormations495Integration;
        if (!Same(Prompt.Title, TEXT("Movement")) || !Prompt.Detail || !*Prompt.Detail) { return false; }
        if (bB != bFollowing)
        {
            return NoChoice(View) && !View.OpeningButtonOffer() &&
                (!bLater || Same(View.PlayerHeader(), bB ? TEXT("PLAYER B   /   R2") : TEXT("PLAYER A   /   R2"))) &&
                ((!bFollowing && !bLater) || (View.DecisionPresentation == ELiveCoreDecisionPresentation::PrebattleComplete &&
                    Same(Prompt.Detail, bFollowing ? TEXT("Hand off to Player B for Movement.") :
                        TEXT("Hand off to Player A for Movement."))));
        }
        auto& Issued = bFollowing ? TurnRequestsB : TurnRequestsA;
        const auto& Cards = bFollowing ? CardRequestsB : CardRequestsA;
        const bool bSelected = Step == EStep::SelectedMoveA || Step == EStep::SelectedVehicleA ||
            Step == EStep::SelectedDeepA || Step == EStep::SelectedMoveB ||
            ((Step == EStep::LaterMoveA || Step == EStep::RefreshLaterMoveA) && !Same(PreviousChoice, Stationary496));
        const bool bNew = bLater ? Step == EStep::LaterA || Step == EStep::LaterMoveA || Step == EStep::InspectLaterB :
            Issued.Requests.IsEmpty() || bSelected || Step == EStep::StationaryA || Step == EStep::MovedA;
        if (!View.FixedMovementOffer || View.OpeningButtonOffer() != View.FixedMovementOffer ||
            View.FixedMovementOffer == PreviousOffer || Cards.Requests.Contains(View.RequestId) ||
            (!bFollowing && MovementPath.Offer && Same(View.RequestId, MovementPath.Offer->RequestId)) ||
            (bLater && !Same(View.PlayerHeader(), bB ? TEXT("PLAYER B   /   R2   /   TURN B   /   ACT B") :
                TEXT("PLAYER A   /   R2   /   TURN A   /   ACT A"))) ||
            !Issued.Matches(View, bNew)) { return false; }
        if (Same(View.RequestType, MoveAction496)) { return bFollowing || bLater ? bSelected : TurnPosts != 0; }
        return Same(View.RequestType, MoveUnit496) && !bSelected && UnitRows(View);
    }

    bool ShootingRows(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt, bool bB, bool bLater)
    {
        using namespace LiveCoreFormations495Integration;
        using Warhammer::LiveCore::FocusMembers;
        const bool bType = Same(View.RequestType, ShootType496);
        auto& Issued = bB ? TurnRequestsB : TurnRequestsA;
        const bool bNew = bLater ? Step == EStep::LaterA || Step == EStep::LaterMoveA || Step == EStep::LaterShotA :
            bB ? !Same(Issued.Type, ShootUnit496) :
            Step == EStep::ShootingA || Step == EStep::ShotTypeA || Step == EStep::RemainingShooterA;
        const TCHAR* Player = bB ? TEXT("B") : TEXT("A");
        if (!View.FixedShootingOffer || View.OpeningButtonOffer() != View.FixedShootingOffer ||
            View.FixedShootingOffer == PreviousOffer || !Issued.Matches(View, bNew) ||
            !Same(View.PlayerHeader(), FString::Printf(TEXT("PLAYER %s   /   R%d   /   TURN %s   /   ACT %s"),
                Player, bLater ? 2 : 1, Player, Player)) ||
            (!bType && !Same(View.RequestType, ShootUnit496)) ||
            !Same(Prompt.Title, bType ? TEXT("Choose a shooting type") : TEXT("Choose a shooting unit")) ||
            !Prompt.Detail || !*Prompt.Detail) { return false; }
        if (bType)
        {
            if (!Same(Prompt.Detail, SelectedShooter)) { return false; }
            for (int32 Index = 0; Index < View.Options.Num(); ++Index)
            {
                const auto& Row = View.Options[Index];
                if (Row.OfferedUnit || Row.bShowShootingUnitId || !Row.SkippedShootingUnitIds.IsEmpty() ||
                    !FocusMembers(View, Index).IsEmpty() || !Same(View.FiniteOptionLabel(Index), Row.Label)) { return false; }
            }
            return true;
        }

        // Compare each live board preview, then check the completion against the
        // current rows. Its ID recurs even though its skipped units have changed.
        const int32 End = View.Options.IndexOfByPredicate([](const auto& Row) { return Same(Row.Id, EndShooting496); });
        if (End == INDEX_NONE || View.Options[End].OfferedUnit || View.Options[End].bShowShootingUnitId ||
            !FocusMembers(View, End).IsEmpty() || !UnitRows(View, End)) { return false; }
        const auto& Skipped = View.Options[End].SkippedShootingUnitIds;
        for (int32 Index = 0; Index < View.Options.Num(); ++Index)
        {
            if (Index == End) { continue; }
            const auto& Row = View.Options[Index];
            if (!Skipped.ContainsByPredicate([&](const auto& Id) { return Same(Id, Row.Id); }) ||
                !Row.SkippedShootingUnitIds.IsEmpty() || !Row.bShowShootingUnitId ||
                !Same(View.FiniteOptionLabel(Index), Row.Label + TEXT("\n") + Row.Id)) { return false; }
        }
        const int32 Listed = View.Options.Num() - 1;
        return Listed == Skipped.Num() &&
            Same(View.FiniteOptionLabel(End), FString::Printf(TEXT("End Shooting and skip %d unit%s\n%s"),
                Listed, Listed == 1 ? TEXT("") : TEXT("s"), *FString::Join(Skipped, TEXT("\n"))));
    }

    // The live route prefers the deployed infantry, then other placed units, then reserves.
    // Each selection is the current row's ID, even if Core reorders the list.
    static FString PreferredChoice(const FLiveCoreState& View)
    {
        using LiveCoreFormations495Integration::Same;
        if (Same(View.RequestType, MoveAction496))
        { return View.HasAvailableOption(Stationary496) ? FString(Stationary496) : FString(); }
        const bool bType = Same(View.RequestType, ShootType496);
        const FLiveCoreOption* Best = nullptr;
        bool bPlaced = false;
        for (const auto& Row : View.Options)
        {
            if (!Row.bAvailable || (!bType && !Row.OfferedUnit)) { continue; }
            if (bType ? Same(Row.Id, NormalShot496) : Same(TEXT("deploy:") + Row.Id, AlphaScouts.Id)) { return Row.Id; }
            const bool bOnBoard = Row.OfferedUnit && Row.OfferedUnit->Location == ELiveCoreUnitLocation::Battlefield;
            if (!Best || (bOnBoard != bPlaced ? bOnBoard : Row.Id.Compare(Best->Id, ESearchCase::CaseSensitive) < 0))
            {
                Best = &Row;
                bPlaced = bOnBoard;
            }
        }
        return Best ? Best->Id : FString();
    }

    bool LaterStop(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt, bool bB) const
    {
        using namespace LiveCoreFormations495Integration;
        const bool bShooting = Same(View.Phase, TEXT("battle / shooting"));
        if (bShooting != bInspectShooting || (!bShooting && !Same(View.Phase, TEXT("battle / command"))) ||
            !Same(Prompt.Title, bShooting ? TEXT("Shooting") : TEXT("Command")) || !Prompt.Detail ||
            !Same(View.PlayerHeader(), bB ? TEXT("PLAYER B") : TEXT("PLAYER A")) ||
            View.DecisionPresentation != ELiveCoreDecisionPresentation::PrebattleComplete || !NoChoice(View) ||
            View.OpeningButtonOffer() || View.BattleTurn) { return false; }
        FString Detail(Prompt.Detail);
        const bool bDrawB = !bShooting && LaterShooting > 0;
        if (!Detail.RemoveFromStart(bDrawB ? TEXT("Round 2   /   Player B   /   Read only") :
            TEXT("Round 2   /   Player A   /   Read only"), ESearchCase::CaseSensitive)) { return false; }
        if (bB != bDrawB) { return Detail.IsEmpty(); }
        if (!Detail.RemoveFromStart(TEXT("\n"), ESearchCase::CaseSensitive) || Detail.IsEmpty()) { return false; }
        if (!bShooting)
        {
            if (!Detail.RemoveFromStart(TEXT("Draw tactical secondary missions   /   "), ESearchCase::CaseSensitive))
            { return false; }
            const int32 Count = FCString::Atoi(*Detail);
            return Count > 0 && Same(Detail, FString::FromInt(Count));
        }
        if (bDeclarationStop)
        {
            return !SelectedShooter.IsEmpty() &&
                Same(Detail, TEXT("Shooting declaration   /   ") + SelectedShooter);
        }
        // Unsupported mission actions are inspection text only. Check their
        // displayed IDs separately from finite options and never submit one.
        return Detail.Contains(TEXT("continue_to_shooting"), ESearchCase::CaseSensitive) &&
            PlacedAlpha.ContainsByPredicate([&](const auto& Review)
            {
                return Review.Offer && Same(Review.Offer->PlayerId, View.ViewerPlayerId) &&
                    Detail.Contains(TEXT(":") + Review.Offer->UnitId + TEXT(":"), ESearchCase::CaseSensitive);
            });
    }

    bool Advance(FAutomationTestBase& Test, TSharedPtr<FLiveCoreSession>& Client, FRequests& Network,
        const FString& Endpoint, int32 FixedRow)
    {
        using namespace LiveCoreFormations495Integration;
        const auto& View = Client->GetState();
        const bool bStrategicFirst = FixedRow == 0;
        const bool bCompleteNow = FixedRow == 2;
        const bool bCorrectB = FixedRow == 1;
        const bool bTacticalA = MissionRow(FixedRow, false) == 3;
        const auto Observe = [&]()
        {
            FLiveCoreSessionIntegrationTestAccess::ObserveRequests(*Client,
                [this, &Client, &Network](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
                {
                    const auto& State = Client->GetState();
                    Network.Observe(State, Verb, Path, bMutation, bAdministrator);
                    if (!Recovered()) { return; }
                    if (bMutation)
                    {
                        const auto& Draft = Step == EStep::RecoveredB ? Beta : Alpha;
                        FString Id, Body;
                        Network.bUnexpected |= Network.Metadata != Metadata || Network.Projections != Projections - 1 ||
                            !Draft.Offer || !FLiveCoreSessionIntegrationTestAccess::PendingPlacement(*Client, *Draft.Offer, Draft.Poses, Id, Body) ||
                            !Same(Id, InvalidId) || !Same(Body, InvalidBody);
                    }
                    else if (Network.Projections == Projections)
                    {
                        Network.bUnexpected |= Network.PlayerPosts != Posts || State.LastHttpStatus != 422 ||
                            !State.bUnknown || !Same(State.Error, Diagnostic);
                    }
                });
        };
        const auto Stop = [&]() { Client->Shutdown(); return true; };
        const auto Reopen = [&](EStep Next, const TCHAR* Viewer, bool bKeepReceipt = false)
        {
            const FString SessionId = View.SessionId;
            if (bKeepReceipt) { ReceiptClient = MoveTemp(Client); }
            else { Client->Shutdown(); }
            Client = FLiveCoreSession::Create();
            Observe();
            Step = Next;
            ++Metadata;
            ++Projections;
            Client->OpenExistingSession(Endpoint, SessionId, Viewer);
            return false;
        };
        const auto Cleared = [&]()
        {
            return !View.Setup496 && !View.OpeningChoices && !View.OpeningButtonOffer() && NoChoice(View) &&
                !View.Overwatch && !View.CurrentDecline() && !View.bDisplayDeclineSnapshot &&
                View.TacticalCards.IsEmpty() && View.OpeningTacticalOwner.IsEmpty() && View.OpeningTacticalSummary().IsEmpty() &&
                View.TemptingObjective496().IsEmpty() && View.TemptingObjective496(true).IsEmpty() &&
                View.BeaconUnit496().IsEmpty() && View.GuardChoices496().IsEmpty() &&
                !View.BattleTurn && View.MissionSummary.IsEmpty() && !View.bHasPublicArmyRosters && View.PublicArmyRosters.IsEmpty() &&
                !View.PublicPoints && View.TerrainAreas.IsEmpty() && View.Models.IsEmpty() && View.UnplacedModelCount == 0;
        };
        const auto Refresh = [&](EStep Next)
        {
            Step = Next;
            ++Metadata;
            ++Projections;
            Client->Refresh();
            if (!Test.TestTrue(TEXT("Refresh retires the editor and board before fetching the same viewer's metadata"),
                View.bBusy && Cleared() && Network.Matches(View, Posts) && Network.Metadata == Metadata &&
                Network.Projections == Projections - 1)) { return Stop(); }
            return false;
        };
        const auto Handoff = [&](EStep Next, const TCHAR* Target)
        {
            if (!Test.TestTrue(TEXT("Handoff hides all prior choices, points, roster and receipt before Ready"),
                Client->BeginPlayerHandoff() && View.bHandoffPending && Same(View.HandoffTargetPlayerId, Target) &&
                Cleared() && !View.bLastCommandHasOutcome && Network.Metadata == Metadata &&
                Network.Projections == Projections && Network.PlayerPosts == Posts)) { return Stop(); }
            Step = Next;
            ++Metadata;
            ++Projections;
            Client->ContinuePlayerHandoff();
            return false;
        };
        const auto Submit = [&](EStep Next, const TCHAR* Id)
        {
            const auto* Row = View.Options.FindByPredicate([Id](const auto& Option) { return Same(Option.Id, Id); });
            if (!Test.TestTrue(TEXT("Only the authenticated live button may send this option"),
                Row && View.HasAvailableOption(Row->Id) && View.OpeningButtonOffer())) { return Stop(); }
            const FString Choice = Row->Id;
            PreviousRequest = View.RequestId;
            PreviousChoice = Choice;
            PreviousOffer = View.OpeningButtonOffer();
            Before = View.SessionRevision;
            Step = Next;
            ++Posts;
            ++Projections;
            const bool bTurn = View.FixedMovementOffer || View.FixedShootingOffer;
            if (bTurn) { ++TurnPosts; }
            if (Next == EStep::SelectedMoveA) { FirstMove = PreviousOffer; }
            if (Next == EStep::StationaryA) { FirstAction = PreviousOffer; }
            if (Same(View.RequestType, ShootUnit496) && Row->OfferedUnit) { SelectedShooter = Choice; }
            if (Next == EStep::LaterMoveA) { ++LaterMovement; }
            if (Next == EStep::LaterShotA) { ++LaterShooting; }
            const bool bTurnB = Next == EStep::SelectedMoveB || Next == EStep::StationaryB || Next == EStep::LaterResultB;
            const bool bFollowing = Next == EStep::FollowingDrawB || Next == EStep::FollowingTargetA ||
                bTurnB || Next == EStep::LaterMoveA || Next == EStep::LaterShotA;
            if (bFollowing) { FollowingAccepted = View.AcceptedActionCount + 1; }
            Client->SubmitOption(Choice, PreviousOffer);
            if (bTurn || Next == EStep::DrawnA || Next == EStep::TargetedB || bFollowing)
            { Client->SubmitOption(Choice, PreviousOffer); }
            if (!Test.TestTrue(TEXT("One live button retires its entire delivery and issues one player POST"),
                View.bBusy && Cleared() && Network.Matches(View, Posts))) { return Stop(); }
            const bool bActorB = Next == EStep::PlacementB || Next == EStep::CompletedB || Next == EStep::PassedB ||
                Next == EStep::TargetedB || Next == EStep::FollowingDrawB || bTurnB;
            if ((bActorB || Next == EStep::SelectedA || Next == EStep::CompletedA || Next == EStep::PassedA ||
                    Next == EStep::DrawnA || Next == EStep::FollowingTargetA || bTurn) &&
                !Test.TestTrue(TEXT("The actor sends the exact issued finite decision without poses"),
                    FLiveCoreSessionIntegrationTestAccess::PendingFinite496(*Client,
                        bActorB ? TEXT("player-b") : TEXT("player-a"), Before, PreviousRequest, Choice)))
            { return Stop(); }
            return false;
        };
        const auto SubmitReview = [&](EStep Next, FDeploymentDraft& Draft, bool bInvalid)
        {
            const auto& Offer = *Draft.Offer;
            const auto& Poses = Draft.Poses;
            PreviousRequest = Offer.RequestId;
            Before = Offer.Revision;
            Step = Next;
            Draft.Stage = FDeploymentDraft::EStage::Submitted;
            ++Posts;
            if (Offer.IsPathMove()) { ++TurnPosts; }
            if (!bInvalid) { ++Projections; }
            FString Id, Body;
            if (!Test.TestTrue(TEXT("Confirm sends one new player command with every reviewed pose and retires the editor"),
                Client->SubmitDeployment(Offer, Poses) && View.bBusy && Cleared() && Network.Matches(View, Posts) &&
                FLiveCoreSessionIntegrationTestAccess::PendingPlacement(*Client, Offer, Poses, Id, Body) &&
                (!Offer.IsPathMove() || MovementWire(Body, Id, Offer, Poses, bStrategicFirst)) &&
                !Same(Id, InvalidId) && !Same(Body, InvalidBody) && !Client->SubmitDeployment(Offer, Poses)))
            { return Stop(); }
            if (bInvalid) { InvalidId = MoveTemp(Id); InvalidBody = MoveTemp(Body); }
            return false;
        };
        if (!Active())
        {
            Observe();
            OriginalAreas = View.TerrainAreas;
            Posts = bStrategicFirst ? 2 : 1;
            Metadata = Network.Metadata;
            Projections = Network.Projections;
            if (!Test.TestTrue(TEXT("Continue the same 49.6 game after the opening checks"), Network.Matches(View, Posts)))
            { return Stop(); }
            if (!bStrategicFirst) { return Handoff(EStep::ChooseB, TEXT("player-b")); }
            Step = EStep::FirstA;
        }
        if (Step == EStep::LockedB || Step == EStep::LockedA)
        {
            auto& Draft = Step == EStep::LockedB ? Beta : Alpha;
            Draft.OnSessionChanged(View);
            if (!Test.TestTrue(TEXT("The bare 422 locks the reviewed placement without consuming the request or reading the board"),
                Network.Matches(View, Posts) && Network.Metadata == Metadata && Network.Projections == Projections &&
                View.bUnknown && View.bCanReconcile && View.LastHttpStatus == 422 && Same(View.LastOutcomeCode, TEXT("proposal_invalid")) &&
                View.Error.Contains(TEXT("HTTP 422")) && View.Error.Contains(TEXT("proposal_invalid")) &&
                Cleared() && !View.bLastCommandHasOutcome && !View.bLastCommandAccepted && !View.bLastCommandCommitted &&
                Draft.Stage == FDeploymentDraft::EStage::Submitted && Draft.Offer && !Client->CanBeginPlayerHandoff() &&
                !Client->CanRefresh() && !Client->SubmitDeployment(*Draft.Offer, Draft.Poses) &&
                View.SessionRevision == Draft.Offer->Revision && View.ProjectionRevision == Draft.Offer->Revision &&
                View.AcceptedActionCount == 0))
            { return Stop(); }
            Diagnostic = View.Error;
            Step = Step == EStep::LockedB ? EStep::RecoveredB : EStep::RecoveredA;
            ++Metadata;
            ++Posts;
            ++Projections;
            Client->ReconcileUnknown();
            if (!Test.TestTrue(TEXT("Explicit reconciliation checks the original host before replaying the retained command"),
                View.bBusy && View.bUnknown && Network.Matches(View, Posts - 1) && Network.Metadata == Metadata &&
                Network.Projections == Projections - 1)) { return Stop(); }
            return false;
        }
        const bool bStationary = Step == EStep::StationaryA || Step == EStep::RefreshStationaryA;
        const bool bPath = Step == EStep::ReviewPathA || Step == EStep::RefreshPathA;
        const bool bMoved = Step == EStep::MovedA || Step == EStep::RefreshMovedA;
        const bool bResponding = Step == EStep::OverwatchB || Step == EStep::RefreshOverwatchB;
        const bool bOverwatch = Step == EStep::OverwatchA || bResponding;
        const bool bShootingB = Step == EStep::ShootingB || Step == EStep::RefreshShootingB;
        const bool bShotType = Step == EStep::ShotTypeA || Step == EStep::WatchTypeB || Step == EStep::ReturnTypeA;
        const bool bShooting = bShootingB || Step == EStep::ShootingA || Step == EStep::RefreshShootingA ||
            bShotType || Step == EStep::RemainingShooterA;
        const bool bEndedA = Step == EStep::EndedA || Step == EStep::RefreshEndedA;
        const bool bDrawingB = Step == EStep::CommandB || Step == EStep::RefreshCommandB;
        const bool bCardPost = Step == EStep::FollowingDrawB || Step == EStep::FollowingTargetA;
        const bool bLaterReaction = Step == EStep::LaterReactionB || Step == EStep::RefreshLaterReactionB;
        const bool bLaterB = bLaterReaction || Step == EStep::LaterResultB || Step == EStep::RefreshLaterResultB ||
            Step == EStep::InspectLaterB || Step == EStep::RefreshInspectLaterB;
        const bool bRoundTwo = bLaterB || Step == EStep::LaterA || Step == EStep::RefreshLaterA ||
            Step == EStep::LaterMoveA || Step == EStep::RefreshLaterMoveA || Step == EStep::ReturnLaterShooterA ||
            Step == EStep::LaterShotA || Step == EStep::RefreshLaterShotA;
        const bool bFollowingPost = bCardPost || Step == EStep::SelectedMoveB || Step == EStep::StationaryB ||
            Step == EStep::DeclinedA || Step == EStep::LaterResultB || Step == EStep::LaterMoveA || Step == EStep::LaterShotA;
        const bool bFollowingReaction = Step == EStep::ReactionA || Step == EStep::RefreshReactionA;
        const bool bFollowingReceipt = bFollowingPost || Step == EStep::RefreshReceiptB || Step == EStep::RefreshReceiptA ||
            Step == EStep::RefreshLaterResultB || Step == EStep::RefreshLaterMoveA || Step == EStep::RefreshLaterShotA;
        const bool bFollowingB = bLaterB || Step == EStep::FollowingDrawB || Step == EStep::RefreshReceiptB ||
            Step == EStep::ReturnChoiceB || Step == EStep::ReturnOwnerB || Step == EStep::RefreshOwnerB ||
            Step == EStep::ReturnMoveB || Step == EStep::SelectedMoveB || Step == EStep::StationaryB;
        const bool bFollowingResult = bFollowingB || bFollowingReceipt || bFollowingReaction || bRoundTwo ||
            Step == EStep::FollowingDrawA || Step == EStep::RefreshFollowingDrawA || Step == EStep::InspectChoiceA;
        const bool bCommandB = bEndedA || bDrawingB || bFollowingResult;
        const bool bReceipt = Step == EStep::HiddenB || Step == EStep::RemainingA || Step == EStep::DeployA ||
            Step == EStep::PlacementB || Step == EStep::PlacedB || Step == EStep::RefreshPlacedB ||
            Step == EStep::SelectedA || Step == EStep::RefreshSelectedA ||
            Step == EStep::AlphaPlaced || Step == EStep::RefreshAlpha ||
            Step == EStep::CompletedA || Step == EStep::CompletedB ||
            Step == EStep::PassedA || Step == EStep::PassedB || Step == EStep::RefreshBattleB ||
            Step == EStep::DrawnA || Step == EStep::RefreshDrawnA ||
            Step == EStep::TargetedB || Step == EStep::RefreshTargetedB || Step == EStep::SelectedMoveA || bStationary ||
            Step == EStep::SelectedVehicleA || bPath || bMoved || Step == EStep::SelectedDeepA ||
            Step == EStep::OverwatchA || bShootingB || Step == EStep::ShotTypeA || Step == EStep::RemainingShooterA ||
            bEndedA || bFollowingReceipt;
        // Count consecutive commands on the same local viewer through refresh, up to the next handoff.
        const bool bConsecutive = bStationary || bPath || Step == EStep::OverwatchA || bEndedA ||
            (Step == EStep::DeployA && bCorrectB) ||
            (Step == EStep::SelectedA && bCompleteNow && PlacedAlpha.Num() == 2);
        // Receipts count only commands since the last handoff, for either actor.
        const int32 Accepted = bFollowingReceipt ? FollowingAccepted :
            bMoved ? 3 : bReceipt ? (bConsecutive ? 2 : 1) : 0;
        if (!Test.TestTrue(TEXT("Each read and command matches this viewer's expected requests and receipt"),
            Network.Matches(View, Posts) && Network.Metadata == Metadata && Network.Projections == Projections &&
            View.AcceptedActionCount == Accepted && View.bLastCommandHasOutcome == bReceipt &&
            View.bLastCommandAccepted == bReceipt && View.bLastCommandCommitted == bReceipt &&
            (!bReceipt || (View.SessionRevision > Before && !Same(View.RequestId, PreviousRequest)))))
        { return Stop(); }
        if (Step == EStep::ChooseB)
        {
            if (!Test.TestTrue(TEXT("B sees a fresh secondary offer without A's choice"), CurrentOffer(View, true)))
            { return Stop(); }
            return Submit(EStep::HiddenB, Missions[MissionRow(FixedRow, true)].Id);
        }
        if (Step == EStep::AlphaPlaced)
        {
            PlacedAlpha.Add(MoveTemp(Alpha));
            Alpha = FDeploymentDraft();
        }
        const int32 Remaining = FixedRow + 1 - PlacedAlpha.Num();
        const auto& AlphaUnit = Remaining == 3 ? AlphaDeep : Remaining == 2 ? AlphaVehicle : AlphaScouts;
        const bool bPlacedB = Step == EStep::PlacedB || Step == EStep::RefreshPlacedB || Step == EStep::ReopenPlacedB;
        const bool bSelectedA = Step == EStep::SelectedA || Step == EStep::RefreshSelectedA ||
            Step == EStep::BSeesSelection || Step == EStep::ReturnSelectedA || Step == EStep::RecoveredA;
        const bool bRedeployB = Step == EStep::CompletedA || Step == EStep::RedeployB ||
            Step == EStep::RefreshRedeployB || Step == EStep::ReopenRedeployB;
        const bool bPrebattleB = Step == EStep::PassedA || Step == EStep::PrebattleB ||
            Step == EStep::RefreshPrebattleB || Step == EStep::ReopenPrebattleB;
        const bool bPrebattle = bPrebattleB || Step == EStep::CompletedB || Step == EStep::PrebattleA ||
            Step == EStep::RefreshPrebattleA || Step == EStep::ReopenPrebattleA;
        const bool bDrawnB = Step == EStep::DrawnB || Step == EStep::RefreshDrawnB || Step == EStep::ReopenDrawnB ||
            Step == EStep::ResumeTargetB || Step == EStep::TargetedB || Step == EStep::RefreshTargetedB;
        const bool bDrawn = bDrawnB || Step == EStep::DrawnA || Step == EStep::RefreshDrawnA ||
            Step == EStep::ReturnDrawnA || Step == EStep::ReopenDrawnA || Step == EStep::ResumeDrawnA ||
            Step == EStep::TargetedA || Step == EStep::RefreshTargetedA;
        const bool bBattleB = Step == EStep::PassedB || Step == EStep::RefreshBattleB || bDrawnB ||
            Step == EStep::WatchMoveB || bResponding || bShootingB || Step == EStep::WatchTypeB || bDrawingB ||
            bFollowingB;
        const bool bBattle = bBattleB || bDrawn || TurnPosts > 0 || Step == EStep::BattleA ||
            Step == EStep::RefreshBattleA || Step == EStep::ReopenBattleA;
        const bool bAlphaPlaced = Step == EStep::AlphaPlaced || Step == EStep::RefreshAlpha ||
            Step == EStep::ReopenAlpha || Step == EStep::BSeesBoard || Step == EStep::RefreshBoardB ||
            Step == EStep::ReturnRedeployA || bRedeployB || bPrebattle || bBattle;
        const bool bEditing = Step == EStep::PlacementB || Step == EStep::ReopenPlacementB || Step == EStep::ReturnB ||
            Step == EStep::RefreshB || Step == EStep::RecoveredB;
        const bool bB = Step == EStep::HiddenB || Step == EStep::WaitingB || Step == EStep::DeployB ||
            Step == EStep::ReopenChoiceB || bEditing || bPlacedB || Step == EStep::BSeesSelection ||
            Step == EStep::BSeesBoard || Step == EStep::RefreshBoardB ||
            (bRedeployB && Step != EStep::CompletedA) || Step == EStep::CompletedB ||
            (bPrebattleB && Step != EStep::PassedA) || bBattleB;
        const bool bChoosingA = Step == EStep::PlacedA || Step == EStep::ReopenPlacedA ||
            (bAlphaPlaced && !bB && Remaining > 0);
        const bool bPlaced = bPlacedB || bChoosingA || bSelectedA || bAlphaPlaced;
        const bool bSelecting = Step == EStep::DeployA || Step == EStep::DeployB || Step == EStep::ReopenChoiceB;
        const bool bSelected = bEditing || Step == EStep::PlacementA || Step == EStep::ReopenPlacementA;
        const auto CardView = bDrawn ? CardView496(View, bB) : ECardView::Unknown;
        if (Step == EStep::DrawnA || Step == EStep::TargetedB)
        {
            PublicCardView = CardView;
            // On this Keep-only route a changed public hand after Keep is an
            // automatic change. Observe it for the log, never to choose an action.
            if (Step == EStep::DrawnA && PreviousChoice.StartsWith(TEXT("keep:"), ESearchCase::CaseSensitive))
            { bMandatoryRedraw |= DrawnTitles != View.TacticalCards; }
            DrawnTitles = View.TacticalCards;
        }
        if (bFollowingPost) { FollowingPhase = View.Phase; }
        // Keep B's last confirmed hand through Movement, any reaction, Shooting and the round change.
        if (bCardPost) { DrawnTitles = View.TacticalCards; }
        if (bDrawn && !Test.TestTrue(TEXT("Each delivery agrees on the public prompt returned by Core"),
            CardView != ECardView::Unknown && CardView == PublicCardView)) { return Stop(); }
        const bool bAtMovement = bBattle && !bOverwatch && !bShooting && !bCommandB && (!bTacticalA || CardView == ECardView::Movement);
        const bool bTargeted = !TargetObjective.IsEmpty();
        const bool bBeaconSelected = !BeaconUnit.IsEmpty();
        const bool bTarget = CardView == ECardView::TargetB;
        const bool bPrivateCard = CardView == ECardView::PrivateA;
        const bool bOrders = CardView == ECardView::Orders;
        const bool bReplacement = CardView == ECardView::Replacement;
        const bool bWhenB = bFollowingResult && bB && Same(View.RequestType, WhenDrawn);
        const bool bBeaconB = bFollowingResult && bB && Same(View.RequestType, TEXT("select_beacon_unit"));
        const bool bGuardB = bFollowingResult && bB && Same(View.RequestType, TEXT("select_burden_of_trust_guard"));
        const bool bPrivateB = bWhenB || bBeaconB || bGuardB;
        const bool bOrdersB = bFollowingResult && bB && Same(View.RequestType, TEXT("use_stratagem"));
        const bool bPaymentB = bOrdersB || (bFollowingResult && bB && Same(View.RequestType, TEXT("replace_tactical_secondary_mission")));
        const bool bTargetA = bFollowingResult && !bB && Same(View.RequestType, TEXT("select_tempting_target_objective"));
        const bool bFollowingMove = bFollowingResult && !bRoundTwo && Same(FollowingPhase, TEXT("battle / movement")) &&
            Step != EStep::StationaryB && !bFollowingReaction;
        const bool bFollowingShoot = bFollowingResult && !bRoundTwo && Same(FollowingPhase, TEXT("battle / shooting"));
        const auto Prompt = View.SetupPrompt(true, true);
        const bool bWaitReaction = (Step == EStep::StationaryB || Step == EStep::LaterMoveA) &&
            Prompt && Same(Prompt->Title, TEXT("Fire Overwatch"));
        const bool bLaterMove = bRoundTwo && !bWaitReaction && !bLaterReaction &&
            Same(FollowingPhase, TEXT("battle / movement"));
        const bool bLaterShoot = bRoundTwo && Same(FollowingPhase, TEXT("battle / shooting"));
        // Core can skip a draw. Inspect the new player's Movement on both
        // views without treating it as a continuation of A's earlier turn.
        const bool bNextMove = bLaterMove && LaterShooting > 0;
        if ((bFollowingShoot || bLaterShoot) && bFollowingPost)
        {
            bInspectShooting = Prompt && Prompt->Detail &&
                FString(Prompt->Detail).StartsWith(bLaterShoot ? TEXT("Round 2   /   Player A   /   Read only") :
                    TEXT("Player B's Shooting is read only."), ESearchCase::CaseSensitive);
            bDeclarationStop = bInspectShooting && bLaterShoot && !bB &&
                FString(Prompt->Detail).Contains(TEXT("\nShooting declaration   /   "), ESearchCase::CaseSensitive);
        }
        const auto Deployment = bPrivateB || bPaymentB || bTarget ? EDeploymentView::CardActionB :
            bTargetA ? EDeploymentView::CardAction :
            bNextMove ? EDeploymentView::FollowingMovement : bLaterMove ? EDeploymentView::DrawnMovement :
            bLaterReaction ? EDeploymentView::LaterReaction :
            bFollowingMove ? EDeploymentView::FollowingMovement : bFollowingReaction ? EDeploymentView::FollowingReaction :
            bFollowingShoot && !bInspectShooting ? EDeploymentView::FollowingShooting :
            bLaterShoot && !bInspectShooting ? EDeploymentView::LaterShooting :
            bFollowingResult ? EDeploymentView::FollowingDrawResult : bCommandB ? EDeploymentView::DrawB :
            bOverwatch ? EDeploymentView::FireOverwatch : bShooting ? EDeploymentView::Shooting :
            bPath ? EDeploymentView::MovementPathA :
            bPrivateCard || bOrders || bReplacement ? EDeploymentView::CardAction :
            bDrawn ? EDeploymentView::DrawnMovement : bBattle && bTacticalA ? EDeploymentView::DrawA :
            bBattle ? EDeploymentView::Movement : bPrebattleB ? EDeploymentView::PrebattleB :
            bPrebattle ? EDeploymentView::PrebattleA : bRedeployB ? EDeploymentView::RedeployB :
            bAlphaPlaced && Remaining == 0 ? EDeploymentView::RedeployA :
            bSelectedA ? EDeploymentView::PlacementA : bPlaced ? EDeploymentView::SelectA :
            bSelecting ? EDeploymentView::SelectB : bSelected ? EDeploymentView::PlacementB : EDeploymentView::None;
        int32 AlphaModels = 0;
        for (const auto& Review : PlacedAlpha) { AlphaModels += Review.Poses.Num(); }
        if (!Test.TestTrue(TEXT("Both selected missions persist, with only this viewer's summary and permitted disclosures"),
            Remaining >= 0 && SetupView(View, bB, true, Deployment, AlphaModels) &&
            Same(View.MissionSummary, Missions[MissionRow(FixedRow, bB)].Summary)))
        { return Stop(); }
        if (Deployment != EDeploymentView::None)
        {
            using Presentation = ELiveCoreDecisionPresentation;
            const int32 Rejected = Recovered() || (bCorrectB && bPlaced) || (bCompleteNow && !PlacedAlpha.IsEmpty()) ? 2 : 0;
            const int32 Completions = bBattle ? 4 : bPrebattleB ? 3 : bPrebattle ? 2 : bRedeployB ? 1 : 0;
            const TCHAR* Phase = bFollowingResult ? *FollowingPhase : bShooting ? TEXT("battle / shooting") :
                bBattle ? (bCommandB || (bTacticalA && !bAtMovement) ? TEXT("battle / command") : TEXT("battle / movement")) :
                bPrebattle ? TEXT("setup / resolve_prebattle_actions") :
                Remaining == 0 ? TEXT("setup / redeploy_units") : TEXT("setup / deploy_armies");
            if (!Test.TestTrue(TEXT("Count every setup, replay, Tactical, Movement, reaction and Shooting command"),
                Same(View.Phase, Phase) && (bPath || bResponding || bFollowingReaction || bLaterReaction || Prompt) &&
                Posts == (bCompleteNow ? 3 : 4) + (bSelecting ? 0 : 1) + (bPlaced ? 1 : 0) +
                    2 * PlacedAlpha.Num() + (bSelectedA ? 1 : 0) + Rejected + Completions + (bDrawn ? 1 : 0) +
                    Kept + int32(bTargeted) + int32(bBeaconSelected) + GuardAnswers.Num() + Declined + TurnPosts +
                    int32(bShooting || bCommandB) + int32(bFollowingResult) + FollowingWhen + int32(!PaidTitle.IsEmpty()) +
                    int32(bDeclinedA) + LaterReaction))
            { return Stop(); }
            if (Step == EStep::DeployA)
            {
                if (!Test.TestTrue(TEXT("A sees no actionable choice while B selects a deployment unit"),
                    View.DecisionPresentation == Presentation::OtherActor && NoChoice(View) && !View.OpeningButtonOffer() &&
                    Same(Prompt->Title, TEXT("Waiting for a decision")))) { return Stop(); }
                return Handoff(EStep::DeployB, TEXT("player-b"));
            }
            const auto LiveButton = View.OpeningButtonOffer();
            if (bSelecting)
            {
                if (!Test.TestTrue(TEXT("B sees exactly the issued Scout row bound to this delivery"),
                    View.DecisionPresentation == Presentation::FiniteOptions && Same(Prompt->Title, TEXT("Choose a unit to deploy")) &&
                    Same(View.RequestType, TEXT("select_deployment_unit")) &&
                    View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
                    !View.SecondaryOffer && View.OpeningButtonOffer() == View.ScoutUnitOffer &&
                    View.Options.Num() == 1 && Same(View.Options[0].Id, ScoutChoice) && View.HasAvailableOption(ScoutChoice) &&
                    Same(View.Options[0].Label, TEXT("Deploy army-beta:scout-redeploy-unit")) && !View.Options[0].ReserveFigures))
                { return Stop(); }
                if (bCompleteNow && Step == EStep::DeployB)
                {
                    PreviousRequest = View.RequestId;
                    PreviousOffer = View.OpeningButtonOffer();
                    Before = View.SessionRevision;
                    return Reopen(EStep::ReopenChoiceB, TEXT("player-b"));
                }
                Client->SubmitOption(ScoutChoice);
                Client->SubmitOption(ScoutChoice, PreviousOffer);
                if (!Test.TestTrue(TEXT("Neither a bare ID nor a previous delivery can answer B's Scout selection"),
                    !View.bBusy && View.Error.IsEmpty() && Network.Matches(View, Posts) &&
                    LiveButton == View.OpeningButtonOffer() && PreviousOffer != LiveButton && (Step != EStep::ReopenChoiceB ||
                        (View.SessionRevision == Before && Same(View.RequestId, PreviousRequest))))) { return Stop(); }
                return Submit(EStep::PlacementB, ScoutChoice);
            }
            Client->SubmitOption(PreviousChoice, PreviousOffer);
            if (!Test.TestTrue(TEXT("Retired selections and reviews cannot send another command or change the current delivery"),
                LiveButton == View.OpeningButtonOffer() && !View.SecondaryOffer &&
                (bChoosingA || View.RedeployOffer || View.PrebattleOffer || View.OpeningDrawOffer || View.OpeningKeepOffer ||
                    View.FixedMovementOffer || View.FixedShootingOffer || (!LiveButton && View.Options.IsEmpty())) &&
                (!Beta.Offer || !Client->SubmitDeployment(*Beta.Offer, Beta.Poses)) &&
                (!MovementPath.Offer || !Client->SubmitDeployment(*MovementPath.Offer, MovementPath.Poses)) &&
                (!Alpha.Offer || !Client->SubmitDeployment(*Alpha.Offer, Alpha.Poses)) && !View.bBusy &&
                (Recovered() ? Same(View.Error, Diagnostic) && !View.bUnknown &&
                    Same(View.LastOutcomeCode, TEXT("proposal_invalid")) : View.Error.IsEmpty()) &&
                Network.Matches(View, Posts) && Client->CanBeginPlayerHandoff() &&
                Network.Metadata == Metadata && Network.Projections == Projections)) { return Stop(); }
            if (bPlaced)
            {
                int64& BoardRevision = bB ? BoardRevisionB : BoardRevisionA;
                const bool bChanged = Step == EStep::SelectedA || Step == EStep::BSeesSelection ||
                    Step == EStep::AlphaPlaced || Step == EStep::BSeesBoard ||
                    Step == EStep::CompletedA || Step == EStep::RedeployB ||
                    Step == EStep::CompletedB || Step == EStep::PrebattleA ||
                    Step == EStep::PassedA || Step == EStep::PrebattleB ||
                    Step == EStep::PassedB || Step == EStep::BattleA || Step == EStep::SelectedMoveA ||
                    Step == EStep::StationaryA || Step == EStep::WatchMoveB || Step == EStep::SelectedVehicleA ||
                    Step == EStep::ReviewPathA || Step == EStep::MovedA || Step == EStep::SelectedDeepA ||
                    Step == EStep::OverwatchA || Step == EStep::OverwatchB || Step == EStep::ShootingB || Step == EStep::ShootingA ||
                    Step == EStep::ShotTypeA || Step == EStep::WatchTypeB || Step == EStep::RemainingShooterA ||
                    Step == EStep::EndedA || Step == EStep::CommandB || Step == EStep::FollowingDrawA ||
                    Step == EStep::InspectChoiceA || Step == EStep::ReactionA;
                // Successive masked deliveries can show changed cards at the
                // same visible revision. B already saw its own Target receipt.
                // Without a reaction B has already seen the new Shooting request before the handoff to A.
                const bool bSawCommand = bFollowingPost || (Step == EStep::ReturnOwnerB && (!bFollowingShoot || bDeclinedA)) ||
                    Step == EStep::LaterA || Step == EStep::LaterReactionB || Step == EStep::InspectLaterB ||
                    Step == EStep::DrawnA || Step == EStep::TargetedB ||
                    Step == EStep::TargetedA ||
                    (Step == EStep::DrawnB && Posts != LastPostsB && !(bMaskedB && bPrivateCard));
                if (bDrawnB)
                {
                    LastPostsB = Posts;
                    bMaskedB = bPrivateCard;
                }
                for (int32 Slot = 0; Slot < PlacedAlpha.Num(); ++Slot)
                {
                    const auto& Review = PlacedAlpha[Slot];
                    if (!Test.TestTrue(TEXT("Earlier A reviews match the public poses and cannot answer a later request"),
                        OnBoard(View, Review, Slot) && !Client->SubmitDeployment(*Review.Offer, Review.Poses) &&
                        !View.bBusy && Network.Matches(View, Posts) && Network.Metadata == Metadata &&
                        Network.Projections == Projections)) { return Stop(); }
                }
                if (!Test.TestTrue(TEXT("Each board preserves the original areas, B's five Scouts and the latest accepted poses for A"),
                    SameAreas(View) && OnBoard(View, Beta, 0) &&
                    (!bReceipt || Same(View.LastOutcomeCode, TEXT("command_committed"))) &&
                    (bSawCommand ? View.SessionRevision > BoardRevision :
                        BoardRevision < 0 || (bChanged ? View.SessionRevision >= BoardRevision : View.SessionRevision == BoardRevision))))
                { return Stop(); }
                BoardRevision = View.SessionRevision;
                if (bPlacedB)
                {
                    if (!Test.TestTrue(TEXT("B waits without A's request or choices after placing the Scouts"),
                        View.DecisionPresentation == Presentation::OpeningFirstUnitPlaced && NoChoice(View) &&
                        Same(Prompt->Title, TEXT("Scouts deployed")) && Prompt->Detail &&
                        Same(Prompt->Detail, TEXT("Hand off to Player A to choose a unit to deploy.")))) { return Stop(); }
                    if (Step == EStep::PlacedB && bCorrectB) { return Refresh(EStep::RefreshPlacedB); }
                    if (Step == EStep::PlacedB && bCompleteNow) { return Reopen(EStep::ReopenPlacedB, TEXT("player-b")); }
                    return Handoff(EStep::PlacedA, TEXT("player-a"));
                }
                if (bChoosingA)
                {
                    if (!Test.TestTrue(TEXT("Only A receives every remaining unreserved deployment option in Core order"),
                        View.DecisionPresentation == Presentation::FiniteOptions && Same(Prompt->Title, TEXT("Choose a unit to deploy")) &&
                        Prompt->Detail && Same(Prompt->Detail, TEXT("Select a unit, then review its positions before confirming placement.")) &&
                        Same(View.RequestType, TEXT("select_deployment_unit")) &&
                        View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
                        LiveButton == View.ScoutUnitOffer && AlphaRows(View, Remaining == 3, Remaining >= 2) &&
                        (Step == EStep::AlphaPlaced ? !Same(View.RequestId, AlphaChoiceRequest) :
                            AlphaChoiceRequest.IsEmpty() || Same(View.RequestId, AlphaChoiceRequest))))
                    { return Stop(); }
                    AlphaChoiceRequest = View.RequestId;
                    Client->SubmitOption(AlphaUnit.Id);
                    if (!Same(PreviousChoice, AlphaUnit.Id)) { Client->SubmitOption(AlphaUnit.Id, PreviousOffer); }
                    if (!Test.TestTrue(TEXT("A's bare ID and expired button cannot select a unit"),
                        !View.bBusy && View.Error.IsEmpty() && Network.Matches(View, Posts) &&
                        Network.Metadata == Metadata && Network.Projections == Projections &&
                        LiveButton == View.OpeningButtonOffer() && PreviousOffer != LiveButton &&
                        Same(View.RequestId, AlphaChoiceRequest))) { return Stop(); }
                    if (bAlphaPlaced)
                    {
                        // Select again immediately after placing the vehicle.
                        // B checks the vehicle on the board while A's Scouts are selected.
                        if (bCompleteNow && PlacedAlpha.Num() == 2) { return Submit(EStep::SelectedA, AlphaUnit.Id); }
                        PreviousChoice = AlphaUnit.Id;
                        PreviousOffer = LiveButton;
                        if (Step == EStep::AlphaPlaced && PlacedAlpha.Num() == 1)
                        {
                            return bCorrectB ? Refresh(EStep::RefreshAlpha) : Reopen(EStep::ReopenAlpha, TEXT("player-a"));
                        }
                        return Handoff(EStep::BSeesBoard, TEXT("player-b"));
                    }
                    if (Step == EStep::PlacedA && bStrategicFirst)
                    {
                        PreviousChoice = AlphaUnit.Id;
                        PreviousOffer = LiveButton;
                        return Reopen(EStep::ReopenPlacedA, TEXT("player-a"));
                    }
                    return Submit(EStep::SelectedA, AlphaUnit.Id);
                }
                if (bAlphaPlaced && Remaining > 0)
                {
                    const TCHAR* Detail = Remaining == 2 ? TEXT("Hand off to Player A to deploy one of 2 remaining units.") :
                        TEXT("Hand off to Player A to deploy the remaining unit.");
                    if (!Test.TestTrue(TEXT("B waits between units without controls"),
                        bB && View.DecisionPresentation == Presentation::OpeningAlphaPlaced && NoChoice(View) &&
                        Same(Prompt->Title, TEXT("Player A deployed a unit")) && Prompt->Detail &&
                        Same(Prompt->Detail, Detail))) { return Stop(); }
                    return Handoff(EStep::PlacedA, TEXT("player-a"));
                }
                if (bPrebattle || bBattle)
                {
                    const auto& Points = View.PublicPoints;
                    const bool bNextTurn = bNextMove || (LaterShooting > 0 && Same(View.Phase, TEXT("battle / command")));
                    const int32 CommandPoints = bNextTurn ? 4 : bRoundTwo ? 3 : bCommandB ? 2 : bBattle ? 1 : 0;
                    // Observe the actual debit once. Both viewers must keep this
                    // balance and the corresponding receipt through later reads.
                    if (Points && !PaidTitle.IsEmpty() && PaidCommandPoints == INDEX_NONE)
                    { PaidCommandPoints = CommandPoints - Points->CommandB; }
                    const int32 Spent = PaidTitle.IsEmpty() ? 0 : PaidCommandPoints;
                    if (!Test.TestTrue(TEXT("Both viewers retain B's debit and the public CP and VP balances across turns"),
                        Points && Same(Points->SessionId, View.SessionId) && Same(Points->ViewerPlayerId, View.ViewerPlayerId) &&
                        Points->Revision == View.ProjectionRevision && Points->ProjectionVersion == View.ProjectionVersion &&
                        Spent >= 0 && Points->CommandA == CommandPoints && Points->CommandB == CommandPoints - Spent &&
                        Points->VictoryA == 0 && Points->VictoryB == 0 && Points->TurnEndAwards.IsEmpty())) { return Stop(); }
                }
                if (Deployment == EDeploymentView::DrawA || Deployment == EDeploymentView::DrawB)
                {
                    Client->SubmitOption(Draw);
                    if (!Test.TestTrue(TEXT("The draw ID alone cannot answer a decision for either player"),
                        !View.bBusy && View.Error.IsEmpty() && Network.Matches(View, Posts) &&
                        LiveButton == View.OpeningButtonOffer() && Warhammer::LiveCore::CanInspect(View))) { return Stop(); }
                    if (bEndedA)
                    {
                        if (!Test.TestTrue(TEXT("A can hand off to B without seeing a draw control or request"),
                            View.DecisionPresentation == Presentation::PrebattleComplete && NoChoice(View) && !LiveButton &&
                            Prompt->Detail && FString(Prompt->Detail).Contains(TEXT("Player B"), ESearchCase::CaseSensitive)))
                        { return Stop(); }
                        if (Step == EStep::EndedA) { return Refresh(EStep::RefreshEndedA); }
                        return Handoff(EStep::CommandB, TEXT("player-b"));
                    }
                    if (bB && !bDrawingB)
                    {
                        if (!Test.TestTrue(TEXT("B waits for A without a draw button or request"),
                            NoChoice(View) && !LiveButton && Same(Prompt->Title, TEXT("Waiting for Player A"))))
                        { return Stop(); }
                        return Handoff(EStep::BattleA, TEXT("player-a"));
                    }
                    const auto& Choice = View.TacticalDraw;
                    if (!Test.TestTrue(TEXT("Only the actor receives the issued draw count on a fresh, bound button"),
                        View.DecisionPresentation == Presentation::FiniteOptions && Same(Prompt->Title, TEXT("Tactical missions")) &&
                        LiveButton && LiveButton == View.OpeningDrawOffer && LiveButton != PreviousOffer &&
                        Same(View.RequestType, TEXT("draw_tactical_secondary_missions")) &&
                        View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
                        Choice && Choice->Count > 0 && Same(Choice->RequestId, View.RequestId) &&
                        Same(Choice->Viewer, View.ViewerPlayerId) && Same(TEXT("session-") + Choice->GameId, View.SessionId) &&
                        Choice->Revision == View.ProjectionRevision && Choice->ProjectionVersion == View.ProjectionVersion &&
                        View.Options.Num() == 1 && Same(View.Options[0].Id, Draw) && View.HasAvailableOption(Draw) &&
                        Same(View.Options[0].Label, TEXT("Draw tactical secondary missions")) &&
                        Same(View.FiniteOptionLabel(0), FString::Printf(TEXT("Draw %d Tactical mission%s"),
                            Choice->Count, Choice->Count == 1 ? TEXT("") : TEXT("s"))) &&
                        (Step == EStep::BattleA || Step == EStep::CommandB ||
                            (Choice->Count == DrawCount && Same(View.RequestId, PreviousRequest)))))
                    { return Stop(); }
                    if (Step == EStep::RefreshBattleA || Step == EStep::RefreshCommandB)
                    { return Submit(bB ? EStep::FollowingDrawB : EStep::DrawnA, *View.Options[0].Id); }
                    // The stale-button check above must reject this very same choice after each read.
                    DrawCount = Choice->Count;
                    PreviousOffer = LiveButton;
                    PreviousRequest = View.RequestId;
                    PreviousChoice = View.Options[0].Id;
                    if (Step == EStep::CommandB) { return Refresh(EStep::RefreshCommandB); }
                    return Step == EStep::BattleA ? Reopen(EStep::ReopenBattleA, TEXT("player-a")) : Refresh(EStep::RefreshBattleA);
                }
                if (bBattle)
                {
                    if (bPath)
                    {
                        if (!Test.TestTrue(TEXT("A reviews fresh paths with the same starts and settled roll, without a POST"),
                            ReviewMovementPath(View, bStrategicFirst) && !View.bBusy && Network.Matches(View, Posts)))
                        { return Stop(); }
                        if (Step == EStep::ReviewPathA) { return Refresh(EStep::RefreshPathA); }
                        return SubmitReview(EStep::MovedA, MovementPath, false);
                    }
                    // Check the visible hand before taking another action, including a reaction.
                    if (bDrawn || bFollowingResult)
                    {
                        const auto& Cards = View.TacticalCards;
                        if (!Test.TestTrue(TEXT("Refresh, handoff and reopen show the same active titles as the authoritative response"),
                            Same(View.OpeningTacticalOwner, bFollowingResult ? TEXT("player-b") : TEXT("player-a")) &&
                            Cards.Num() == DrawnTitles.Num()))
                        { return Stop(); }
                        for (int32 Index = 0; Index < Cards.Num(); ++Index)
                        {
                            if (!Test.TestTrue(TEXT("Every active title is nonempty and retains its position"),
                                !Cards[Index].IsEmpty() && Same(Cards[Index], DrawnTitles[Index]))) { return Stop(); }
                        }
                        const FString ExpectedTarget = Step == EStep::ReopenDrawnB ? FString() : TargetObjective;
                        FString PublicSummary = View.OpeningTacticalSummary();
                        if (!PaidTitle.IsEmpty() && (bPaidOrders || PaidCommandPoints > 0))
                        {
                            const FString Debit = bPaidOrders ?
                                FString::Printf(TEXT("\nNew Orders: %s, %d CP spent"), *PaidTitle, PaidCommandPoints) :
                                FString::Printf(TEXT("\nPlayer B spent %d CP"), PaidCommandPoints);
                            if (!Test.TestTrue(TEXT("B's public payment matches the confirmed balance"),
                                PublicSummary.RemoveFromEnd(Debit, ESearchCase::CaseSensitive))) { return Stop(); }
                        }
                        if (!Test.TestTrue(TEXT("Only the owner sees carrier and guard history. Target stays with the correct hand"),
                            SelectionHistory496(View, bFollowingResult, ExpectedTarget, BeaconUnit, GuardAnswers, GuardLines, PublicSummary)))
                        { return Stop(); }
                        if (bCardPost) { FollowingSummary = PublicSummary; }
                        if (!Test.TestTrue(TEXT("Refresh and handoff preserve the public hand without private details"),
                            Same(PublicSummary, bFollowingResult ? FollowingSummary :
                                TEXT("Player A's active Tactical missions\n") + FString::Join(Cards, TEXT("\n")))))
                        { return Stop(); }
                    }
                    if ((bAtMovement || bFollowingMove || bLaterMove) &&
                        !Test.TestTrue(TEXT("Only the Movement actor receives a fresh binding and the issued rows"),
                            MovementRows(View, Prompt.GetValue(), bB, bFollowingMove || bNextMove, bLaterMove))) { return Stop(); }
                    if (Step == EStep::OverwatchA || bWaitReaction)
                    {
                        if (!Test.TestTrue(TEXT("The moving player sees only the issued Fire Overwatch handoff"),
                            Same(View.Phase, TEXT("battle / movement")) &&
                            View.DecisionPresentation == Presentation::PrebattleComplete && NoChoice(View) && !LiveButton &&
                            Same(Prompt->Title, TEXT("Fire Overwatch")) && Prompt->Detail &&
                            Same(Prompt->Detail, bB ? TEXT("Hand off to Player A for Fire Overwatch.") :
                                TEXT("Hand off to Player B for Fire Overwatch.")))) { return Stop(); }
                        return bB ? Handoff(EStep::ReactionA, TEXT("player-a")) :
                            Handoff(bRoundTwo ? EStep::LaterReactionB : EStep::OverwatchB, TEXT("player-b"));
                    }
                    if (bResponding || bFollowingReaction || bLaterReaction)
                    {
                        const auto Offer = View.CurrentDecline();
                        if (!Test.TestTrue(TEXT("Only the responder can decline this issued window without choosing a target"),
                            View.DecisionPresentation == Presentation::Overwatch && !LiveButton && View.Options.IsEmpty() &&
                            Same(View.RequestType, TEXT("submit_stratagem_target_proposal")) &&
                            View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
                            Offer && !Offer->bDiagnostic && !Offer->Binding && !View.RequiresDeclineReview() &&
                            !LiveCoreProtocol::ReviewableStratagem(View) && Same(Offer->SessionId, View.SessionId) &&
                            Same(Offer->ViewerId, View.ViewerPlayerId) && Same(Offer->RequestId, View.RequestId) &&
                            Offer->Revision == View.SessionRevision && Offer->ProjectionVersion == View.ProjectionVersion))
                        { return Stop(); }
                        if (bLaterReaction && !Test.TestTrue(TEXT("B's earlier decline cannot answer the new round's reaction"),
                            Same(View.PlayerHeader(), TEXT("PLAYER B   /   R2   /   TURN A   /   ACT B")) &&
                            FirstReaction && !Same(FirstReaction->RequestId, Offer->RequestId) &&
                            !Client->DeclineStratagem(*FirstReaction) && !View.bBusy && View.CurrentDecline() == Offer &&
                            Network.Matches(View, Posts))) { return Stop(); }
                        if (Step == EStep::OverwatchB || Step == EStep::ReactionA || Step == EStep::LaterReactionB)
                        {
                            PreviousDecline = Offer;
                            return Refresh(bLaterReaction ? EStep::RefreshLaterReactionB :
                                bFollowingReaction ? EStep::RefreshReactionA : EStep::RefreshOverwatchB);
                        }
                        if (!Test.TestTrue(TEXT("Refresh rebinds the same window and retires the old decline button"),
                            PreviousDecline && PreviousDecline != Offer && Same(PreviousDecline->RequestId, Offer->RequestId) &&
                            !Client->DeclineStratagem(*PreviousDecline) && View.CurrentDecline() == Offer && !View.bBusy &&
                            Network.Matches(View, Posts))) { return Stop(); }
                        Before = View.SessionRevision;
                        PreviousRequest = View.RequestId;
                        PreviousDecline = Offer;
                        if (bResponding) { FirstReaction = Offer; }
                        else { FollowingAccepted = View.AcceptedActionCount + 1; }
                        if (bFollowingReaction) { bDeclinedA = true; }
                        if (bLaterReaction) { ++LaterReaction; }
                        Step = bLaterReaction ? EStep::LaterResultB : bFollowingReaction ? EStep::DeclinedA : EStep::ShootingB;
                        ++Posts;
                        ++Projections;
                        TSet<FString> Commands;
                        if (!Test.TestTrue(TEXT("Decline sends the exact one-key response once and retires the reaction"),
                            Client->DeclineStratagem(*Offer) && View.bBusy && Cleared() && !Client->DeclineStratagem(*Offer) &&
                            Network.Matches(View, Posts) &&
                            FLiveCoreSessionIntegrationTestAccess::PendingOpeningDecline(*Client, *Offer, Commands, false)))
                        { return Stop(); }
                        return false;
                    }
                    if ((bShooting || bFollowingShoot || bLaterShoot) &&
                        !Test.TestTrue(TEXT("The consumed decline cannot answer a Shooting decision"),
                            PreviousDecline && !Client->DeclineStratagem(*PreviousDecline) && !View.bBusy &&
                            Network.Matches(View, Posts))) { return Stop(); }
                    if ((bShooting || bFollowingShoot || bLaterShoot) && !bInspectShooting)
                    {
                        if (bB != bFollowingShoot)
                        {
                            if (!Test.TestTrue(TEXT("Only the Shooting actor can see the issued unit and type choices"),
                                View.DecisionPresentation == Presentation::PrebattleComplete && NoChoice(View) && !LiveButton &&
                                (!bLaterShoot || Same(View.PlayerHeader(), TEXT("PLAYER B   /   R2"))) &&
                                Same(Prompt->Title, TEXT("Shooting")) && Prompt->Detail &&
                                Same(Prompt->Detail, bB ? TEXT("Hand off to Player A for Shooting.") :
                                    TEXT("Hand off to Player B for Shooting.")))) { return Stop(); }
                            if (bB && !bLaterShoot)
                            {
                                if (Step == EStep::ShootingB) { return Refresh(EStep::RefreshShootingB); }
                                return Handoff(bShotType ? EStep::ReturnTypeA : EStep::ShootingA, TEXT("player-a"));
                            }
                        }
                        else
                        {
                            const bool bType = Same(View.RequestType, ShootType496);
                            if (!Test.TestTrue(TEXT("Each Shooting control matches its issued type or deployed unit, models and skip list"),
                                (bLaterShoot || bShotType == bType) && ShootingRows(View, Prompt.GetValue(), bB, bLaterShoot)))
                            { return Stop(); }
                            // Use B's completion as the complementary case. On A's
                            // turns select a unit and type if issued, then end only
                            // on a fresh unit list with that explicit option.
                            const bool bEnd = !bType && (bB || Step == EStep::RemainingShooterA ||
                                (bLaterShoot && LaterShooting > 0));
                            const FString Choice = bEnd ? FString(EndShooting496) : PreferredChoice(View);
                            const auto& Retired = bType ? FirstShotType : FirstShooters;
                            if (!Test.TestTrue(TEXT("The selected ID belongs to this offer, on a fresh binding across rounds"),
                                View.HasAvailableOption(Choice) && (!bLaterShoot || (Retired && LiveButton != Retired))))
                            { return Stop(); }
                            Client->SubmitOption(Choice);
                            if (bEnd || bLaterShoot) { Client->SubmitOption(Choice, Retired); }
                            if (!Test.TestTrue(TEXT("Bare IDs and a stale or other player's skip list cannot submit Shooting"),
                                !View.bBusy && View.Error.IsEmpty() && LiveButton == View.OpeningButtonOffer() &&
                                Network.Matches(View, Posts) && Network.Metadata == Metadata && Network.Projections == Projections))
                            { return Stop(); }
                            if (bLaterShoot)
                            {
                                if (Step == EStep::LaterMoveA || Step == EStep::LaterA || Step == EStep::ReturnLaterShooterA)
                                {
                                    PreviousOffer = LiveButton;
                                    PreviousChoice = Choice;
                                    // Without a reaction, B hasn't seen the waiting view yet.
                                    if (Step == EStep::LaterMoveA) { return Handoff(EStep::InspectLaterB, TEXT("player-b")); }
                                    return Refresh(EStep::RefreshLaterA);
                                }
                                return Submit(EStep::LaterShotA, *Choice);
                            }
                            if (!bB)
                            {
                                if (Step == EStep::ShootingA || Step == EStep::ShotTypeA)
                                {
                                    PreviousOffer = LiveButton;
                                    PreviousChoice = Choice;
                                    return bShotType ? Handoff(EStep::WatchTypeB, TEXT("player-b")) : Refresh(EStep::RefreshShootingA);
                                }
                                if (Step == EStep::RefreshShootingA)
                                {
                                    FirstShooters = LiveButton;
                                    return Submit(EStep::ShotTypeA, *Choice);
                                }
                                if (bShotType) { FirstShotType = LiveButton; }
                                return Submit(bShotType ? EStep::RemainingShooterA : EStep::EndedA, *Choice);
                            }
                        }
                    }
                    if (bFollowingResult)
                    {
                        // Compare public cards across viewers, never their private request aliases.
                        const FString ActiveSummary = TEXT("Player B's active Tactical missions\n") +
                            (DrawnTitles.IsEmpty() ? FString(TEXT("None")) : FString::Join(DrawnTitles, TEXT("\n")));
                        FString Suffix = FollowingSummary;
                        const bool bListed = Suffix.RemoveFromStart(ActiveSummary, ESearchCase::CaseSensitive) &&
                            (Suffix.IsEmpty() ? !DrawnTitles.IsEmpty() :
                                Suffix.RemoveFromStart(TEXT("\nDiscarded: "), ESearchCase::CaseSensitive) &&
                                !Suffix.IsEmpty() && !Suffix.Contains(TEXT("\n")));
                        if (!Test.TestTrue(TEXT("Both viewers can inspect B's authoritative active and discarded missions"),
                            bListed && FollowingPhase.StartsWith(TEXT("battle / "), ESearchCase::CaseSensitive) &&
                            Prompt->Title && *Prompt->Title && Prompt->Detail && *Prompt->Detail && Warhammer::LiveCore::CanInspect(View)))
                        { return Stop(); }
                        if (!PaidTitle.IsEmpty())
                        {
                            TArray<FString> Discarded;
                            Suffix.ParseIntoArray(Discarded, TEXT(", "));
                            const auto IsPaid = [&](const FString& Title) { return Same(Title, PaidTitle); };
                            if (!Test.TestTrue(TEXT("The selected mission is recorded as discarded and no longer active"),
                                Discarded.ContainsByPredicate(IsPaid) && !DrawnTitles.ContainsByPredicate(IsPaid))) { return Stop(); }
                        }
                        if (bFollowingMove && Step == EStep::FollowingDrawA)
                        { return Handoff(EStep::ReturnMoveB, TEXT("player-b")); }
                        if (bFollowingMove && bB)
                        {
                            const bool bAction = Step == EStep::SelectedMoveB;
                            const FString Choice = bAction ? FString(Stationary496) : Beta.Offer->UnitId;
                            Client->SubmitOption(Choice);
                            if (!Test.TestTrue(TEXT("B's issued Movement choice needs a fresh binding after refresh or handoff"),
                                !View.bBusy && View.Error.IsEmpty() && LiveButton == View.OpeningButtonOffer() &&
                                Network.Matches(View, Posts) && Network.Metadata == Metadata && Network.Projections == Projections &&
                                View.HasAvailableOption(Choice))) { return Stop(); }
                            if (bAction || Step == EStep::ReturnMoveB)
                            { return Submit(bAction ? EStep::StationaryB : EStep::SelectedMoveB, *Choice); }
                            PreviousOffer = LiveButton;
                            PreviousChoice = Choice;
                            if (Step == EStep::FollowingDrawB) { return Refresh(EStep::RefreshReceiptB); }
                            if (Step == EStep::ReturnOwnerB) { return Refresh(EStep::RefreshOwnerB); }
                            return Handoff(EStep::FollowingDrawA, TEXT("player-a"));
                        }
                        if (bLaterMove && !bNextMove && !bB)
                        {
                            const bool bAction = Same(View.RequestType, MoveAction496);
                            const FString Choice = PreferredChoice(View);
                            const auto& Retired = bAction ? FirstAction : FirstMove;
                            if (!Test.TestTrue(TEXT("A sees the current unit or modes and retains a retired first-round binding"),
                                Retired && LiveButton != Retired && (bAction || !Choice.IsEmpty()))) { return Stop(); }
                            if (!Choice.IsEmpty())
                            {
                                Client->SubmitOption(Choice, Retired);
                                Client->SubmitOption(Choice);
                            }
                            for (int32 Index = 0; Index < View.Options.Num(); ++Index)
                            {
                                const auto& Row = View.Options[Index];
                                if (!Row.bAvailable) { Client->SubmitOption(Row.Id, LiveButton); }
                            }
                            if (!Test.TestTrue(TEXT("Earlier buttons, bare IDs and unsupported Movement rows cannot submit"),
                                !View.bBusy && View.Error.IsEmpty() && LiveButton == View.OpeningButtonOffer() &&
                                Network.Matches(View, Posts) && Network.Metadata == Metadata && Network.Projections == Projections))
                            { return Stop(); }
                            if (Step == EStep::LaterA)
                            {
                                PreviousOffer = LiveButton;
                                PreviousChoice = Choice;
                                return Refresh(EStep::RefreshLaterA);
                            }
                            if (!Choice.IsEmpty()) { return Submit(EStep::LaterMoveA, *Choice); }
                            // No stationary option. Inspect the issued modes on refresh and leave this choice unanswered.
                            return Step == EStep::LaterMoveA ? Refresh(EStep::RefreshLaterMoveA) :
                                Handoff(EStep::InspectLaterB, TEXT("player-b"));
                        }
                        if (bRoundTwo && !bLaterMove && (!bLaterShoot || bInspectShooting))
                        {
                            if (bLaterShoot) { Client->SubmitOption(EndShooting496, FirstShooters); }
                            if (!Test.TestTrue(TEXT("A declaration, mission opportunity or later draw shows details only to its actor and cannot be submitted"),
                                !View.bBusy && Network.Matches(View, Posts) && LaterStop(View, Prompt.GetValue(), bB)))
                            { return Stop(); }
                        }
                        if (bFollowingShoot && !bInspectShooting && bB)
                        {
                            if (Step == EStep::RefreshOwnerB) { return Submit(EStep::LaterResultB, EndShooting496); }
                            PreviousOffer = LiveButton;
                            PreviousChoice = EndShooting496;
                            if (Step == EStep::StationaryB) { return Refresh(EStep::RefreshReceiptB); }
                            if (Step == EStep::RefreshReceiptB) { return Handoff(EStep::FollowingDrawA, TEXT("player-a")); }
                            return Refresh(EStep::RefreshOwnerB);
                        }
                        if (bFollowingShoot && bInspectShooting)
                        {
                            const FString Notice = TEXT("Player B's Shooting is read only.");
                            const FString Detail = Prompt->Detail;
                            if (!Test.TestTrue(TEXT("Only B sees mission opportunities before Shooting, without controls"),
                                Same(Prompt->Title, TEXT("Shooting")) && (bB ?
                                    Detail.StartsWith(Notice + TEXT("\n"), ESearchCase::CaseSensitive) &&
                                    Detail.Contains(TEXT("continue_to_shooting"), ESearchCase::CaseSensitive) &&
                                    Detail.Contains(Beta.Offer->UnitId, ESearchCase::CaseSensitive) :
                                    Same(Detail, Notice)))) { return Stop(); }
                        }
                        if (!bFollowingShoot && Step == EStep::FollowingDrawA &&
                            !Test.TestTrue(TEXT("B's public waiting notice matches A's objective offer"),
                            bTargetA == Same(FollowingTitle, TEXT("A Tempting Target")))) { return Stop(); }
                        if (Step == EStep::ReturnOwnerB && (bPrivateB || bPaymentB) &&
                            !Test.TestTrue(TEXT("A saw only the appropriate waiting notice for B's current choices"),
                                Same(FollowingTitle, bPaymentB ? Prompt->Title : TEXT("Private choice")))) { return Stop(); }
                        if (bPrivateB || bPaymentB || bTargetA)
                        {
                            const bool bNew = bFollowingPost || Step == EStep::ReturnOwnerB || Step == EStep::FollowingDrawA;
                            auto& Issued = bB ? CardRequestsB : CardRequestsA;
                            if (!Test.TestTrue(TEXT("Only the actor receives the issued answers in order on fresh buttons"),
                                (bNew || Step == EStep::ReturnChoiceB || Step == EStep::RefreshFollowingDrawA ||
                                    Step == EStep::RefreshReceiptA ||
                                    (bPaymentB && (Step == EStep::RefreshReceiptB || Step == EStep::RefreshOwnerB))) &&
                                LiveButton && LiveButton == View.OpeningKeepOffer && LiveButton != PreviousOffer &&
                                Issued.Matches(View, bNew))) { return Stop(); }
                            FSelection496 Selection;
                            FString BuyTitle;
                            if (bPaymentB)
                            {
                                if (!Test.TestTrue(TEXT("B sees the issued targets, prices and explicit decline"),
                                    PriceRows496(View, Prompt.GetValue(), bOrdersB, Selection.Index,
                                        PaidTitle.IsEmpty() ? &BuyTitle : nullptr))) { return Stop(); }
                            }
                            else if (bWhenB)
                            {
                                if (!Test.TestTrue(TEXT("B sees every issued When Drawn answer"),
                                    WhenDrawnRows496(View, Prompt.GetValue(), Selection.Index))) { return Stop(); }
                                if (Selection.Index == INDEX_NONE) { Selection.Index = 0; }
                            }
                            else if (!Test.TestTrue(TEXT("The selecting actor sees the offered objectives, units or Skip"),
                                SelectionRows496(View, Prompt.GetValue(), !GuardAnswers.IsEmpty(), Selection))) { return Stop(); }
                            const FString Choice = View.Options[Selection.Index].Id;
                            Client->SubmitOption(Choice);
                            if (!Test.TestTrue(TEXT("A bare ID cannot answer the current or rebound request"),
                                !View.bBusy && View.Error.IsEmpty() && LiveButton == View.OpeningButtonOffer() &&
                                Network.Matches(View, Posts) && Network.Metadata == Metadata && Network.Projections == Projections &&
                                (bNew || Same(PreviousChoice, Choice)))) { return Stop(); }
                            const bool bFirstPrivate = bPrivateB && FollowingWhen == 0 && !bBeaconSelected && GuardAnswers.IsEmpty();
                            if (bNew && (bTargetA || bPaymentB || bFirstPrivate))
                            {
                                // Observe the first private choice and the purchase
                                // across the curtain. Rebind other public offers on refresh.
                                PreviousOffer = LiveButton;
                                PreviousChoice = Choice;
                                if (bTargetA)
                                {
                                    return Refresh(bFollowingPost ? EStep::RefreshReceiptA : EStep::RefreshFollowingDrawA);
                                }
                                if (bPaymentB && (Step == EStep::ReturnOwnerB || BuyTitle.IsEmpty()))
                                { return Refresh(bFollowingPost ? EStep::RefreshReceiptB : EStep::RefreshOwnerB); }
                                bInspectedPayment |= bPaymentB;
                                return Handoff(EStep::InspectChoiceA, TEXT("player-a"));
                            }
                            if (bPaymentB)
                            {
                                if (BuyTitle.IsEmpty()) { ++Declined; }
                                else { PaidTitle = MoveTemp(BuyTitle); bPaidOrders = bOrdersB; }
                            }
                            else if (bWhenB) { ++FollowingWhen; }
                            else if (bTargetA) { TargetObjective = Selection.Objective; }
                            else if (bBeaconB) { BeaconUnit = Selection.Unit; }
                            else { GuardAnswers.Add(MoveTemp(Selection)); }
                            return Submit(bB ? EStep::FollowingDrawB : EStep::FollowingTargetA, *Choice);
                        }
                        const bool bWaitingTarget = Same(Prompt->Title, TEXT("A Tempting Target"));
                        const bool bMasked = Same(Prompt->Title, TEXT("Private choice"));
                        const bool bWaitingPayment = Same(Prompt->Title, TEXT("New Orders")) ||
                            Same(Prompt->Title, TEXT("Tactical replacement"));
                        if (bNextMove && bB)
                        {
                            if (Step == EStep::InspectLaterB) { PreviousOffer = LiveButton; }
                        }
                        else if (!Test.TestTrue(TEXT("Masked and unsupported prompts have no request alias or controls"),
                            Step != EStep::ReturnChoiceB && !Same(Prompt->Title, TEXT("When Drawn")) &&
                            !Same(Prompt->Title, TEXT("Beacon")) && !Same(Prompt->Title, TEXT("Burden of Trust")) &&
                            (!bWaitingTarget || (bB && CardPrompt496(Prompt.GetValue(), true, true))) &&
                            (!bMasked || (!bB && CardPrompt496(Prompt.GetValue(), false, false))) &&
                            (!bWaitingPayment || (!bB && Same(Prompt->Detail,
                                TEXT("Player B chooses next. Read only. Open Session to review missions.")))) &&
                            View.DecisionPresentation == Presentation::PrebattleComplete && NoChoice(View) && !LiveButton))
                        { return Stop(); }
                        if (Step == EStep::InspectChoiceA)
                        {
                            const TCHAR* Notice = Same(CardRequestsB.Type, TEXT("use_stratagem")) ? TEXT("New Orders") :
                                Same(CardRequestsB.Type, TEXT("replace_tactical_secondary_mission")) ?
                                    TEXT("Tactical replacement") : TEXT("Private choice");
                            if (!Test.TestTrue(TEXT("A sees only B's waiting notice"), Same(Prompt->Title, Notice))) { return Stop(); }
                            return Handoff(EStep::ReturnChoiceB, TEXT("player-b"));
                        }
                        if (bFollowingPost || Step == EStep::ReturnOwnerB || Step == EStep::FollowingDrawA ||
                            Step == EStep::LaterA || Step == EStep::InspectLaterB)
                        {
                            FollowingTitle = Prompt->Title;
                            FollowingDetail = Prompt->Detail;
                            if (Step == EStep::LaterResultB) { return Refresh(EStep::RefreshLaterResultB); }
                            if (Step == EStep::LaterA) { return Refresh(EStep::RefreshLaterA); }
                            if (Step == EStep::LaterMoveA) { return Refresh(EStep::RefreshLaterMoveA); }
                            if (Step == EStep::LaterShotA) { return Refresh(EStep::RefreshLaterShotA); }
                            if (Step == EStep::InspectLaterB) { return Refresh(EStep::RefreshInspectLaterB); }
                            if (bFollowingPost) { return Refresh(bB ? EStep::RefreshReceiptB : EStep::RefreshReceiptA); }
                            if (Step == EStep::ReturnOwnerB) { return Refresh(EStep::RefreshOwnerB); }
                            return Refresh(EStep::RefreshFollowingDrawA);
                        }
                        if (!Test.TestTrue(TEXT("Refresh preserves this viewer's read-only prompt"),
                            Same(Prompt->Title, FollowingTitle) && Same(Prompt->Detail, FollowingDetail))) { return Stop(); }
                        if (Step == EStep::RefreshLaterResultB) { return Handoff(EStep::LaterA, TEXT("player-a")); }
                        if (Step == EStep::RefreshLaterMoveA || Step == EStep::RefreshLaterShotA)
                        { return Handoff(EStep::InspectLaterB, TEXT("player-b")); }
                        if (Step == EStep::RefreshInspectLaterB && bLaterShoot && !bInspectShooting)
                        { return Handoff(EStep::ReturnLaterShooterA, TEXT("player-a")); }
                        if (Step == EStep::RefreshReceiptA || (bFollowingShoot && !bInspectShooting))
                        { return Handoff(EStep::ReturnOwnerB, TEXT("player-b")); }
                        if (bB && !bRoundTwo && !(bInspectShooting && Step == EStep::RefreshOwnerB))
                        { return Handoff(EStep::FollowingDrawA, TEXT("player-a")); }
                    }
                    else if (bDrawn)
                    {
                        if (View.Options.IsEmpty()) { Client->SubmitOption(PreviousChoice); }
                        for (int32 Index = 0; Index < View.Options.Num(); ++Index)
                        { Client->SubmitOption(View.Options[Index].Id); }
                        Client->SubmitOption(DeclineOrders);
                        Client->SubmitOption(DeclineReplacement);
                        if (!Test.TestTrue(TEXT("No bare card, objective, unit, skip or decline ID can answer a bound decision"),
                            !View.bBusy && View.Error.IsEmpty() && Network.Matches(View, Posts) &&
                            Network.Metadata == Metadata && Network.Projections == Projections && LiveButton == View.OpeningButtonOffer()))
                        { return Stop(); }
                        if (bTarget && bB)
                        {
                            FSelection496 Target;
                            if (!Test.TestTrue(TEXT("Only B receives fresh buttons for the same issued objectives in order"),
                                LiveButton && LiveButton == View.OpeningKeepOffer && LiveButton != PreviousOffer &&
                                CardRequestsB.Matches(View, Step == EStep::DrawnB) &&
                                SelectionRows496(View, Prompt.GetValue(), false, Target) &&
                                (Step == EStep::DrawnB || Same(Target.Id, PreviousChoice))))
                            { return Stop(); }
                            if (Step == EStep::ResumeTargetB)
                            {
                                TargetObjective = Target.Objective;
                                return Submit(EStep::TargetedB, *Target.Id);
                            }
                            if (Step != EStep::ReopenDrawnB)
                            {
                                PreviousOffer = LiveButton;
                                PreviousChoice = Target.Id;
                            }
                            if (Step == EStep::RefreshDrawnB) { return Reopen(EStep::ReopenDrawnA, TEXT("player-a"), true); }
                        }
                        else if (Deployment == EDeploymentView::CardAction && !bB)
                        {
                            const bool bNewCard = Step == EStep::DrawnA || Step == EStep::TargetedA;
                            const bool bKeep = Same(View.RequestType, WhenDrawn);
                            const bool bBeacon = Same(View.RequestType, TEXT("select_beacon_unit"));
                            const bool bGuard = Same(View.RequestType, TEXT("select_burden_of_trust_guard"));
                            if (!Test.TestTrue(TEXT("Only A receives fresh buttons for the same issued card options in order"),
                                LiveButton && LiveButton == View.OpeningKeepOffer && LiveButton != PreviousOffer &&
                                CardRequestsA.Matches(View, bNewCard)))
                            { return Stop(); }
                            int32 ChoiceIndex = INDEX_NONE;
                            if ((bOrders || bReplacement) && !Test.TestTrue(TEXT("Each paid row names its target and price. Select the free answer by ID"),
                                PriceRows496(View, Prompt.GetValue(), bOrders, ChoiceIndex))) { return Stop(); }
                            if (bKeep && !Test.TestTrue(TEXT("When Drawn displays every issued answer. Select Keep by ID"),
                                WhenDrawnRows496(View, Prompt.GetValue(), ChoiceIndex))) { return Stop(); }
                            FSelection496 Selection;
                            if (bBeacon || bGuard)
                            {
                                if (!Test.TestTrue(TEXT("Each issued unit or Skip matches its button, marker and viewer"),
                                    SelectionRows496(View, Prompt.GetValue(), !GuardAnswers.IsEmpty(), Selection)))
                                { return Stop(); }
                                ChoiceIndex = Selection.Index;
                            }
                            if (!Test.TestTrue(TEXT("The selected option exists in this delivery"), View.Options.IsValidIndex(ChoiceIndex)))
                            { return Stop(); }
                            const auto& Row = View.Options[ChoiceIndex];
                            if (Step == EStep::ResumeDrawnA ||
                                (Step == EStep::ReopenDrawnA && bReplacement && !bTargeted))
                            {
                                if (bKeep) { ++Kept; }
                                else if (bBeacon) { BeaconUnit = Selection.Unit; }
                                else if (bGuard) { GuardAnswers.Add(MoveTemp(Selection)); }
                                else { ++Declined; }
                                return Submit(EStep::DrawnA, *Row.Id);
                            }
                            if (Step != EStep::ReopenDrawnA)
                            {
                                PreviousOffer = LiveButton;
                                PreviousChoice = Row.Id;
                            }
                            if (Step == EStep::ReturnDrawnA)
                            {
                                // Keep A's original client through private choices
                                // and preserve any local Target receipt on B.
                                return Reopen(EStep::ReopenDrawnB, TEXT("player-b"),
                                    bPrivateCard || bOrders || bTargeted);
                            }
                        }
                        else if (!bAtMovement)
                        {
                            const auto Expected = bOrders && bB ? Presentation::OpeningNewOrders :
                                bReplacement && bB ? Presentation::OpeningReplacement : Presentation::PrebattleComplete;
                            const TCHAR* Title = bOrders ? TEXT("New Orders") : bReplacement ? TEXT("Tactical replacement") : nullptr;
                            if (!Test.TestTrue(TEXT("Waiting card prompts have no controls or request aliases"),
                                NoChoice(View) && !LiveButton && View.DecisionPresentation == Expected &&
                                (Title ? Same(Prompt->Title, Title) : CardPrompt496(Prompt.GetValue(), bB, bTarget))))
                            { return Stop(); }
                        }
                        else if (!bB)
                        {
                            PreviousOffer = LiveButton;
                            PreviousChoice = View.Options[0].Id;
                        }
                        const bool bResumeTarget = bTarget && Step == EStep::ReopenDrawnB;
                        if (bResumeTarget ||
                            (Step == EStep::ReopenDrawnA && (bPrivateCard || bOrders || (bTargeted && bReplacement))))
                        {
                            if (!Test.TestTrue(TEXT("The actor's original session retains its verified hand and button through separate opens"),
                                ReceiptClient.IsValid() && ReceiptClient->GetState().OpeningButtonOffer() == PreviousOffer))
                            { return Stop(); }
                            Client->Shutdown();
                            Client = MoveTemp(ReceiptClient);
                            PreviousOffer.Reset();
                            Step = bResumeTarget ? EStep::ResumeTargetB : EStep::ResumeDrawnA;
                            return false;
                        }
                        if (Step == EStep::TargetedB) { return Refresh(EStep::RefreshTargetedB); }
                        if (Step == EStep::RefreshTargetedB) { return Handoff(EStep::TargetedA, TEXT("player-a")); }
                        if (Step == EStep::TargetedA) { return Refresh(EStep::RefreshTargetedA); }
                        if (Step == EStep::DrawnA) { return Refresh(EStep::RefreshDrawnA); }
                        if (Step == EStep::RefreshDrawnA || Step == EStep::RefreshTargetedA)
                        { return Handoff(EStep::DrawnB, TEXT("player-b")); }
                        if (Step == EStep::DrawnB) { return Refresh(EStep::RefreshDrawnB); }
                        if (Step == EStep::RefreshDrawnB) { return Handoff(EStep::ReturnDrawnA, TEXT("player-a")); }
                        if (Step == EStep::ReopenDrawnB && (bPrivateCard || bOrders || bReplacement))
                        { return Reopen(EStep::ReopenDrawnA, TEXT("player-a")); }
                        if (Step == EStep::ReturnDrawnA) { return Reopen(EStep::ReopenDrawnA, TEXT("player-a")); }
                        if (Step == EStep::ReopenDrawnA) { return Reopen(EStep::ReopenDrawnB, TEXT("player-b")); }
                    }
                    else
                    {
                        if (Step == EStep::PassedB && bCorrectB) { return Refresh(EStep::RefreshBattleB); }
                        if (Step == EStep::WatchMoveB) { return Handoff(EStep::ReturnMoveA, TEXT("player-a")); }
                        if (bB) { return Handoff(EStep::BattleA, TEXT("player-a")); }
                        const auto* Disabled = View.Options.FindByPredicate([](const FLiveCoreOption& Row) { return !Row.bAvailable; });
                        const auto* Enabled = View.Options.FindByPredicate([](const FLiveCoreOption& Row) { return Row.bAvailable; });
                        const FString Probe = Enabled ? Enabled->Id : View.Options[0].Id;
                        const FString DisabledId = Disabled ? Disabled->Id : FString();
                        Client->SubmitOption(Probe);
                        if (!DisabledId.IsEmpty()) { Client->SubmitOption(DisabledId, LiveButton); }
                        if (!Test.TestTrue(TEXT("Neither a bare ID nor a disabled Movement row can issue a command"),
                            !View.bBusy && View.Error.IsEmpty() && Network.Matches(View, Posts) &&
                            Network.Metadata == Metadata && Network.Projections == Projections &&
                            LiveButton == View.OpeningButtonOffer())) { return Stop(); }
                        PreviousOffer = LiveButton;
                        PreviousChoice = Probe;
                        if (Step == EStep::BattleA && bStrategicFirst) { return Refresh(EStep::RefreshBattleA); }
                        // Both games exercise the Scouts before the vehicle. Only the
                        // Normal Move route continues to the Deep Strike reserve.
                        const bool bSelectNext = Step == EStep::ReturnMoveA && Same(View.RequestType, MoveUnit496);
                        if (Step == EStep::BattleA || Step == EStep::RefreshBattleA || bSelectNext)
                        {
                            const bool bDeep = bSelectNext && bCorrectB && MovementPath.Offer;
                            const bool bReserve = bDeep || (bSelectNext && bStrategicFirst);
                            const auto& Fixture = bDeep ? AlphaDeep : bSelectNext ? AlphaVehicle : AlphaScouts;
                            const auto* Issued = View.Options.FindByPredicate([&](const auto& Row)
                                { return Same(TEXT("deploy:") + Row.Id, Fixture.Id); });
                            if (!Test.TestTrue(TEXT("Choose an issued reserve or deployed unit by ID and verify its location"),
                                Issued && Issued->OfferedUnit && Issued->OfferedUnit->Location ==
                                    (bReserve ? ELiveCoreUnitLocation::Reserve : ELiveCoreUnitLocation::Battlefield)))
                            { return Stop(); }
                            return Submit(bDeep ? EStep::SelectedDeepA : bSelectNext ? EStep::SelectedVehicleA : EStep::SelectedMoveA,
                                *Issued->Id);
                        }
                        if (Step == EStep::SelectedMoveA)
                        {
                            return bStrategicFirst ? Submit(EStep::ReviewPathA, Advance496) :
                                Submit(EStep::StationaryA, Stationary496);
                        }
                        if (Step == EStep::StationaryA) { return Refresh(EStep::RefreshStationaryA); }
                        if (Step == EStep::SelectedVehicleA && bCorrectB) { return Submit(EStep::ReviewPathA, Normal496); }
                        if (Step == EStep::SelectedDeepA) { return Submit(EStep::OverwatchA, Stationary496); }
                        if (Step == EStep::MovedA) { return Refresh(EStep::RefreshMovedA); }
                        if (Step != EStep::ReturnMoveA) { return Handoff(EStep::WatchMoveB, TEXT("player-b")); }
                    }
                    // Count only answered offers. The final inspection deliberately leaves one pending.
                    const int32 AnsweredB = TurnRequestsB.Requests.Num() - int32(bNextMove);
                    const int32 ExpectedAccepted = (bCorrectB ? 26 : 16) + CardRequestsA.Requests.Num() +
                        CardRequestsB.Requests.Num() + AnsweredB + int32(bDeclinedA) +
                        LaterMovement + LaterReaction + LaterShooting;
                    Client->Shutdown();
                    if (!Test.TestTrue(TEXT("Shutdown clears the board and hand without answering the pending decision"),
                        Cleared() && !Network.bUnexpected && Network.PlayerPosts == Posts && Posts == ExpectedAccepted + Rejected &&
                        (bCorrectB ? (bRoundTwo ? Step == EStep::RefreshLaterA || Step == EStep::RefreshInspectLaterB :
                            bInspectShooting && bFollowingShoot && Same(PreviousChoice, Stationary496) &&
                            Step == (bDeclinedA ? EStep::RefreshOwnerB : EStep::RefreshFollowingDrawA)) :
                            bAtMovement && Step == (bTacticalA ? EStep::ReopenDrawnB : EStep::ReturnMoveA)) &&
                        Network.Metadata == Metadata && Network.Projections == Projections)) { return true; }
                    if (bCorrectB)
                    {
                        int32 Skipped = 0;
                        for (const auto& Answer : GuardAnswers) { Skipped += int32(Answer.Unit.IsEmpty()); }
                        Test.AddInfo(FString::Printf(
                            TEXT("RoundShoot496 when=%d targeted=%d beacon=%d guards=%d skipped=%d orders=%d replacement=%d ")
                            TEXT("declined=%d spent=%d inspected=%d movement=%d reaction=%d shooting=%d round=%d phase=%s ")
                            TEXT("laterMovement=%d laterReaction=%d laterShooting=%d mission=%d declaration=%d accepted=%d metadata=%d projections=%d"),
                            FollowingWhen, int32(bTargeted), int32(bBeaconSelected), GuardAnswers.Num(), Skipped,
                            int32(bPaidOrders), int32(!PaidTitle.IsEmpty() && !bPaidOrders), Declined,
                            PaidTitle.IsEmpty() ? 0 : PaidCommandPoints, int32(bInspectedPayment),
                            AnsweredB - int32(bRoundTwo), int32(bDeclinedA), int32(bRoundTwo), bRoundTwo ? 2 : 1,
                            bLaterShoot || bFollowingShoot ? TEXT("shooting") : bLaterMove ? TEXT("movement") : TEXT("command"),
                            LaterMovement, LaterReaction, LaterShooting, int32(bInspectShooting && !bDeclarationStop),
                            int32(bDeclarationStop), ExpectedAccepted,
                            Network.Metadata, Network.Projections));
                    }
                    if (bTacticalA)
                    {
                        Test.AddInfo(FString::Printf(TEXT("TacticalReopen496 kept=%d targeted=%d beacon=%d guards=%d declined=%d accepted=%d"),
                            Kept, int32(bTargeted), int32(bBeaconSelected), GuardAnswers.Num(), Declined, ExpectedAccepted));
                        Test.AddInfo(FString::Printf(TEXT("TacticalReopen496 mandatory=%d"), int32(bMandatoryRedraw)));
                    }
                    return true;
                }
                if (bAlphaPlaced)
                {
                    if (bB != (bPrebattle ? bPrebattleB : bRedeployB))
                    {
                        if (bPrebattle)
                        {
                            if (!Test.TestTrue(TEXT("The waiting player has no pre-battle controls or request aliases"),
                                View.DecisionPresentation == Presentation::RedeploymentComplete && NoChoice(View) && !LiveButton &&
                                Same(Prompt->Title, TEXT("Pre-battle actions")) &&
                                Prompt->Detail && Same(Prompt->Detail,
                                    bPrebattleB ? TEXT("Hand off to Player B for pre-battle actions.") :
                                        TEXT("Hand off to Player A for pre-battle actions.")))) { return Stop(); }
                            return bPrebattleB ? Handoff(EStep::PrebattleB, TEXT("player-b")) : Handoff(EStep::PrebattleA, TEXT("player-a"));
                        }
                        if (!Test.TestTrue(TEXT("The waiting viewer sees only a named handoff for redeployment"),
                            View.DecisionPresentation == Presentation::DeploymentComplete && NoChoice(View) && !LiveButton &&
                            Same(Prompt->Title, TEXT("Deployment complete")) && Prompt->Detail && Same(Prompt->Detail,
                                bRedeployB ? TEXT("Hand off to Player B for redeployment.") : TEXT("Hand off to Player A for redeployment."))))
                        { return Stop(); }
                        if (Step == EStep::BSeesBoard && bStrategicFirst) { return Refresh(EStep::RefreshBoardB); }
                        return bRedeployB ? Handoff(EStep::RedeployB, TEXT("player-b")) : Handoff(EStep::ReturnRedeployA, TEXT("player-a"));
                    }
                    const bool bRenewed = Step == EStep::ReturnRedeployA || Step == EStep::RefreshRedeployB || Step == EStep::ReopenRedeployB ||
                        Step == EStep::RefreshPrebattleA || Step == EStep::ReopenPrebattleA ||
                        Step == EStep::RefreshPrebattleB || Step == EStep::ReopenPrebattleB;
                    const TCHAR* Choice = bPrebattle ? FinishPrebattle : FinishRedeployment;
                    const TCHAR* Label = bPrebattle ? TEXT("Complete Pre-battle Actions") : TEXT("Complete Redeploys");
                    Client->SubmitOption(Choice);
                    if (!Test.TestTrue(TEXT("Only the actor's current button may complete the step and must warn that Scouts stay in place"),
                        View.DecisionPresentation == Presentation::FiniteOptions &&
                        Same(Prompt->Title, bPrebattle ? TEXT("Pre-battle actions") : TEXT("Redeploy units")) &&
                        Prompt->Detail && Same(Prompt->Detail, bPrebattle
                            ? TEXT("Submit now leaves your Scouts in place and completes your pre-battle actions. This preview does not support Scout moves.")
                            : TEXT("Submit now skips your redeployment and leaves your Scouts in place. This preview does not support repositioning.")) &&
                        Same(View.RequestType, bPrebattle ? TEXT("select_prebattle_action") : TEXT("select_redeploy_unit")) &&
                        View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
                        LiveButton && LiveButton == (bPrebattle ? View.PrebattleOffer : View.RedeployOffer) && LiveButton != PreviousOffer &&
                        Same(View.RequestId, PreviousRequest) == bRenewed &&
                        View.Options.Num() == 1 && Same(View.Options[0].Id, Choice) && Same(View.Options[0].Label, Label) &&
                        Same(View.FiniteOptionLabel(0), Label) && !View.Options[0].ReserveFigures &&
                        View.HasAvailableOption(Choice) && !View.bBusy && View.Error.IsEmpty() &&
                        Network.Matches(View, Posts) && Network.Metadata == Metadata && Network.Projections == Projections))
                    { return Stop(); }
                    if (Step == EStep::AlphaPlaced || (Step == EStep::RedeployB && !bStrategicFirst) ||
                        (Step == EStep::PrebattleA && !bCorrectB) || (Step == EStep::PrebattleB && !bStrategicFirst))
                    {
                        PreviousChoice = View.Options[0].Id;
                        PreviousOffer = LiveButton;
                        PreviousRequest = View.RequestId;
                        if (Step == EStep::PrebattleA)
                        { return bCompleteNow ? Reopen(EStep::ReopenPrebattleA, TEXT("player-a")) : Refresh(EStep::RefreshPrebattleA); }
                        if (Step == EStep::PrebattleB)
                        { return bCompleteNow ? Reopen(EStep::ReopenPrebattleB, TEXT("player-b")) : Refresh(EStep::RefreshPrebattleB); }
                        if (!bB) { return Handoff(EStep::BSeesBoard, TEXT("player-b")); }
                        return bCompleteNow ? Reopen(EStep::ReopenRedeployB, TEXT("player-b")) : Refresh(EStep::RefreshRedeployB);
                    }
                    if (bPrebattle) { return Submit(bB ? EStep::PassedB : EStep::PassedA, Choice); }
                    return Submit(bB ? EStep::CompletedB : EStep::CompletedA, Choice);
                }
                if (Step == EStep::BSeesSelection)
                {
                    if (!Test.TestTrue(TEXT("B sees A's selected unit and count without request aliases or placement controls"),
                        View.DecisionPresentation == Presentation::OpeningAlphaPlacementPending && NoChoice(View) &&
                        Same(Prompt->Title, TEXT("Player A selected a unit")) && Prompt->Detail &&
                        Same(Prompt->Detail, AlphaUnit.PlacementSummary))) { return Stop(); }
                    return bCompleteNow ? Reopen(EStep::ReturnSelectedA, TEXT("player-a")) :
                        Handoff(EStep::ReturnSelectedA, TEXT("player-a"));
                }
            }
            else if (!bB)
            {
                if (!Test.TestTrue(TEXT("A waits without seeing B's request or editor before placement"),
                    View.DecisionPresentation == Presentation::OpeningPlacementPending && NoChoice(View) &&
                    Same(Prompt->Title, TEXT("Unit selected for deployment")) &&
                    (Step != EStep::ReopenPlacementA || View.SessionRevision == Before))) { return Stop(); }
                if (Step == EStep::PlacementA && bCorrectB)
                {
                    Before = View.SessionRevision;
                    return Reopen(EStep::ReopenPlacementA, TEXT("player-a"));
                }
                return Handoff(EStep::ReturnB, TEXT("player-b"));
            }
            if (!Test.TestTrue(TEXT("Only the current actor has a placement editor for the selected unit"),
                View.DecisionPresentation == Presentation::Deployment && View.Deployment &&
                Same(Prompt->Title, TEXT("Place models")) && Same(View.RequestType, TEXT("submit_deployment_placement")) &&
                View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive))) { return Stop(); }
            auto& Draft = bB ? Beta : Alpha;
            const bool bInvalid = (Step == EStep::ReturnB && bCorrectB) ||
                (Step == EStep::ReturnSelectedA && bCompleteNow && PlacedAlpha.IsEmpty());
            if (!Test.TestTrue(TEXT("The same placement has fresh authority after handoff, refresh, reopen and recovery"),
                ReviewPlacement(View, Draft, bB ? ScoutChoice : AlphaUnit.Id, bB ? 5 : AlphaUnit.Count, bB, bInvalid) &&
                !View.bBusy && Network.Matches(View, Posts) && Network.Metadata == Metadata && Network.Projections == Projections))
            { return Stop(); }
            if (Step == EStep::PlacementB && bStrategicFirst) { return Reopen(EStep::ReopenPlacementB, TEXT("player-b")); }
            if (Step == EStep::PlacementB || Step == EStep::ReopenPlacementB)
            { return Handoff(EStep::PlacementA, TEXT("player-a")); }
            if (Step == EStep::ReturnB && bCompleteNow) { return Refresh(EStep::RefreshB); }
            if (Step == EStep::SelectedA && bCorrectB && PlacedAlpha.IsEmpty()) { return Refresh(EStep::RefreshSelectedA); }
            if (Step == EStep::SelectedA || Step == EStep::RefreshSelectedA)
            { return Handoff(EStep::BSeesSelection, TEXT("player-b")); }
            const auto Next = bB ? (bInvalid ? EStep::LockedB : EStep::PlacedB) : (bInvalid ? EStep::LockedA : EStep::AlphaPlaced);
            return SubmitReview(Next, Draft, bInvalid);
        }
        if (bB)
        {
            if (!Test.TestTrue(TEXT("B sees no reserve request, prices or choice while A declares privately"),
                Waiting(View, true) && !View.OpeningButtonOffer() &&
                (Step == EStep::HiddenB || View.SessionRevision == WaitingRevision))) { return Stop(); }
            if (Step == EStep::HiddenB) { return Handoff(EStep::FirstA, TEXT("player-a")); }
            return Reopen(EStep::ReopenA, TEXT("player-a"));
        }
        const bool bFirst = Step == EStep::FirstA;
        if (!Test.TestTrue(TEXT("A has exactly the remaining private rows and the Core-supplied points"),
            ReserveRows(View, !bFirst && bStrategicFirst, !bFirst && !bStrategicFirst))) { return Stop(); }
        if (bFirst)
        {
            if (bCompleteNow) { return Submit(EStep::DeployA, Complete); }
            return Submit(EStep::RemainingA, bStrategicFirst ? Strategic : Deep);
        }
        if (Step == EStep::RemainingA && bStrategicFirst)
        {
            PreviousRequest = View.RequestId;
            PreviousOffer = View.OpeningButtonOffer();
            Before = View.SessionRevision;
            return Handoff(EStep::WaitingB, TEXT("player-b"));
        }
        if (Step == EStep::ReopenA)
        {
            Client->SubmitOption(Deep, PreviousOffer);
            if (!Test.TestTrue(TEXT("Only the fresh client's button can answer the exact same remaining request"),
                !View.bBusy && Network.Matches(View, Posts) && View.SessionRevision == Before &&
                Same(View.RequestId, PreviousRequest) && PreviousOffer != View.OpeningButtonOffer())) { return Stop(); }
        }
        return Submit(EStep::DeployA, bStrategicFirst ? Deep : Complete);
    }
};
}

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
            bOpening496 = FLiveCoreSessionIntegrationTestAccess::IsOpening496(*Session);
            if (bOpening496)
            {
                FLiveCoreSessionIntegrationTestAccess::ObserveRequests(*Session,
                    [this](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
                    { Requests.Observe(Session->GetState(), Verb, Path, bMutation, bAdministrator); });
            }
            Session->CreateAndStart(Endpoint);
            return false;
        }
        // The repeated Movement game can still be receiving valid replies
        // at 240 s. Keep the slow-run signal and the individual HTTP limits.
        const double Elapsed = FPlatformTime::Seconds() - Started;
        const bool bExtendedGame = bOpening496 && !bReopenAfterCreate;
        const int32 GameSeconds = bExtendedGame ? 360 : 170;
        if (bExtendedGame && !bReportedSlowGame && Elapsed > 240.0)
        {
            bReportedSlowGame = true;
            Test->AddInfo(FString::Printf(
                TEXT("Extended 49.6 game crossed 240 s. Requests sent: player posts=%d metadata=%d projections=%d"),
                Requests.PlayerPosts, Requests.Metadata, Requests.Projections));
        }
        if (Elapsed > GameSeconds)
        {
            Test->AddError(FString::Printf(
                TEXT("Real Core session/action check exceeded %d seconds. Completion may be unknown."), GameSeconds));
            Session->Shutdown();
            return true;
        }
        const FLiveCoreState& State = Session->GetState();
        if (State.bBusy) { return false; }
        if ((!State.Error.IsEmpty() || State.bUnknown) && !Reserves.CheckingRejection())
        {
            // The UI retains the actual error; automation records only classification,
            // avoiding private session data in the distributable test log.
            Test->AddError(FString::Printf(TEXT("Real Core check stopped: HTTP %d, unknown=%d, stage=%d, reserve step=%d"),
                State.LastHttpStatus, State.bUnknown, Step, static_cast<int32>(Reserves.Step)));
            Session->Shutdown();
            return true;
        }
        if (Reserves.Active()) { return Reserves.Advance(*Test, Session, Requests, Endpoint, FixedRow496()); }
        if (Step == AwaitWaitingB)
        {
            CheckPublicRosterSummary(*Test, State);
            if (!Test->TestTrue(TEXT("B opens before A chooses using only player metadata and projection reads"),
                    OpenRequestAttempts == 2 && OpenMetadataAttempts == 1 && OpenProjectionAttempts == 1 &&
                    !bUnexpectedOpenRequest && Requests.Matches(State, 0)) ||
                !Test->TestTrue(TEXT("B waits without seeing A's private request or inheriting a receipt"),
                    LiveCoreSetup496Integration::SetupView(State, true, false) && State.MissionSummary.IsEmpty() &&
                    State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome &&
                    LiveCoreFormations495Integration::Waiting(State, false)))
            { Session->Shutdown(); return true; }
            Reopen(false);
            return false;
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
            if (bOpening496 && !Test->TestTrue(TEXT("A receives Tactical and all three Fixed pairs after one create and one start"),
                    Requests.Matches(State, 0) && LiveCoreSetup496Integration::CurrentOffer(State, false)))
            { Session->Shutdown(); return true; }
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
                if (bOpening496) { ExpiredOffer = State.SecondaryOffer; }
                Reopen(bOpening496);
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
            const FString OptionId = State.Options[bOpening496 ? LiveCoreSetup496Integration::MissionRow(FixedRow496(), false) : 0].Id;
            const TArray<FString> PreviousArmyIds = ArmyIds(State);
            if (bOpening496 && bReopened)
            {
                // Same viewer, request, revision and option. Only the delivery changed.
                Session->SubmitOption(OptionId, ExpiredOffer);
                if (!Test->TestTrue(TEXT("The previous client's button cannot answer the reopened offer"),
                    ExpiredOffer && ExpiredOffer != State.SecondaryOffer && !State.bBusy && Requests.Matches(State, 0) &&
                    LiveCoreSetup496Integration::CurrentOffer(State, false)))
                { Session->Shutdown(); return true; }
                ExpiredOffer.Reset();
            }
            Step = 1;
            if (bOpening496) { Session->SubmitOption(OptionId, State.OpeningButtonOffer()); }
            else { Session->SubmitOption(OptionId); }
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
            if (bOpening496 && !CheckSelection496(State)) { Session->Shutdown(); return true; }
            AfterProjectionVersion = State.ProjectionVersion;
            AfterRevision = State.SessionRevision;
            const TArray<FString> PreviousArmyIds = ArmyIds(State);
            const FString RefreshSessionId = State.SessionId;
            FLiveCoreSessionIntegrationTestAccess::ObserveRequests(*Session,
                [this, RefreshSessionId](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
                {
                    ++RefreshRequestAttempts;
                    if (bOpening496)
                    {
                        Requests.Observe(Session->GetState(), Verb, Path, bMutation, bAdministrator);
                        if (RefreshRequestAttempts == 1)
                        {
                            bUnexpectedRefreshRequest |= Verb != TEXT("GET") || bMutation || bAdministrator ||
                                Path != TEXT("/sessions/") + RefreshSessionId;
                            return;
                        }
                    }
                    bUnexpectedRefreshRequest |= Verb != TEXT("GET") || bMutation || bAdministrator ||
                        Path != TEXT("/sessions/") + RefreshSessionId + TEXT("/projection");
                });
            Step = 2;
            Session->Refresh();
            CheckRosterSummaryCleared(*Test, Session->GetState(), PreviousArmyIds);
            if (bOpening496)
            {
                Test->TestTrue(TEXT("Player metadata refresh retires the private choice immediately"),
                    State.bBusy && !State.Setup496 && !State.OpeningChoices && State.MissionSummary.IsEmpty() &&
                    LiveCoreFormations495Integration::NoChoice(State));
            }
            return false;
        }
        CheckPublicRosterSummary(*Test, State);
        Test->TestEqual(TEXT("Refresh does not submit another action"), State.AcceptedActionCount, 1);
        Test->TestEqual(TEXT("Refresh retains authoritative revision"), State.SessionRevision, AfterRevision);
        Test->TestEqual(TEXT("Refresh keeps DTO/session revisions aligned"), State.ProjectionRevision, State.SessionRevision);
        Test->TestTrue(TEXT("Successful refresh advances only the applied DTO delivery version"), State.ProjectionVersion > AfterProjectionVersion);
        if (bOpening496)
        {
            if (!Test->TestTrue(TEXT("Refresh checks player metadata before reading the projection"),
                RefreshRequestAttempts == 2 && !bUnexpectedRefreshRequest) || !CheckSelection496(State))
            { Session->Shutdown(); return true; }
            return Reserves.Advance(*Test, Session, Requests, Endpoint, FixedRow496());
        }
        else
        {
            Test->TestEqual(TEXT("Refresh and roster presentation use exactly one real HTTP attempt"), RefreshRequestAttempts, 1);
            Test->TestFalse(TEXT("Refresh and roster presentation send only the player projection read"), bUnexpectedRefreshRequest);
        }
        Session->Shutdown();
        return true;
    }

private:
    static constexpr int32 AwaitWaitingB = 3;
    int32 FixedRow496() const { return bReopenAfterCreate ? 2 : 1; }
    bool CheckSelection496(const FLiveCoreState& State)
    {
        const int32 Row = LiveCoreSetup496Integration::MissionRow(FixedRow496(), false);
        return Test->TestTrue(TEXT("A sees only the selected missions and waits after exactly one player POST"),
            Requests.Matches(State, 1) && LiveCoreSetup496Integration::SetupView(State, false, false) &&
            State.SessionRevision > BeforeRevision && State.MissionSummary.Equals(
                LiveCoreSetup496Integration::Missions[Row].Summary, ESearchCase::CaseSensitive) &&
            LiveCoreFormations495Integration::Waiting(State, false));
    }
    void Reopen(bool bWaitingB)
    {
        Session->Shutdown();
        Session = FLiveCoreSession::Create();
        Step = bWaitingB ? AwaitWaitingB : 0;
        bReopened = !bWaitingB;
        bObserveOpening = true;
        OpenRequestAttempts = OpenMetadataAttempts = OpenProjectionAttempts = 0;
        bUnexpectedOpenRequest = false;
        FLiveCoreSessionIntegrationTestAccess::ObserveRequests(*Session,
            [this](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
            {
                if (bOpening496) { Requests.Observe(Session->GetState(), Verb, Path, bMutation, bAdministrator); }
                if (!bObserveOpening) { return; }
                ++OpenRequestAttempts;
                bUnexpectedOpenRequest |= Verb != TEXT("GET") || bMutation || bAdministrator;
                if (Path == TEXT("/sessions/") + ExistingSessionId)
                {
                    ++OpenMetadataAttempts;
                    bUnexpectedOpenRequest |= bOpening496 && OpenRequestAttempts != 1;
                }
                else if (Path == TEXT("/sessions/") + ExistingSessionId + TEXT("/projection")) { ++OpenProjectionAttempts; }
                else { bUnexpectedOpenRequest = true; }
            });
        if (bWaitingB) { Session->OpenExistingSession(Endpoint, ExistingSessionId, TEXT("player-b")); }
        else { Session->OpenExistingSession(Endpoint, ExistingSessionId); }
    }
    bool bOpening496 = false;
    LiveCoreSetup496Integration::FRequests Requests;
    LiveCoreSetup496Integration::FReserveRoute Reserves;
    TSharedPtr<const FLiveCoreOpeningOffer> ExpiredOffer;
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
    bool bReportedSlowGame = false;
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

namespace LiveCoreFormations495Integration
{
using Presentation = ELiveCoreDecisionPresentation;

bool Same(const FString& Value, const FString& Expected)
{ return Value.Equals(Expected, ESearchCase::CaseSensitive); }

bool NoDecisionControls(const FLiveCoreState& View)
{
    return View.RequestId.IsEmpty() && View.RequestType.IsEmpty() && View.Options.IsEmpty() &&
        !View.SecondaryOffer && !View.ReserveOffer && !View.ScoutUnitOffer && !View.RedeployOffer &&
        !View.PrebattleOffer && !View.FixedMovementOffer && !View.FixedShootingOffer && !View.ScoutCoherencyOffer &&
        !View.OpeningDrawOffer && !View.OpeningKeepOffer && !View.TacticalDraw && !View.NewOrders && !View.MissionReplacement &&
        !View.Deployment && !View.Shooting && !View.Melee;
}

bool NoChoice(const FLiveCoreState& View)
{
    return NoDecisionControls(View) && !View.OpeningScoutHit && !View.OpeningScoutWound &&
        !View.OpeningScoutSave && View.OpeningScoutAttack == 0;
}

bool Waiting(const FLiveCoreState& View, bool bFormations)
{
    const auto Prompt = View.SetupPrompt(true, false);
    return NoChoice(View) && View.DecisionPresentation == Presentation::Hidden &&
        Same(View.Phase, bFormations ? TEXT("setup / declare_battle_formations") : TEXT("setup / select_secondary_missions")) &&
        Prompt && Same(Prompt->Title, TEXT("Waiting for a decision")) && Prompt->Detail &&
        Same(Prompt->Detail, TEXT("Choose Hand off to hide this view. Pass the controls, then let the next player choose Ready."));
}

// The canonical game supplies these rows and totals. Never use them to build an option.
bool ReserveRows(const FLiveCoreState& View, bool bAfterStrategic, bool bAfterDeep)
{
    const auto Prompt = View.SetupPrompt(true, false);
    if (View.DecisionPresentation != Presentation::FiniteOptions || !View.ReserveOffer ||
        View.SecondaryOffer || View.ScoutUnitOffer || View.RedeployOffer || View.PrebattleOffer ||
        !Same(View.Phase, TEXT("setup / declare_battle_formations")) || !Same(View.ViewerPlayerId, TEXT("player-a")) ||
        !Same(View.RequestType, TEXT("select_reserve_declaration")) || View.RequestId.IsEmpty() ||
        View.Deployment || View.Shooting || View.Melee || !Prompt || !Same(Prompt->Title, TEXT("Declare reserves")) ||
        View.Options.Num() != (bAfterStrategic || bAfterDeep ? 2 : 3) || !Same(View.Options[0].Id, Complete) ||
        !Same(View.Options[0].Label, TEXT("Complete Reserve Declarations")) || View.Options[0].ReserveFigures ||
        !View.HasAvailableOption(Complete) || !Prompt->Detail ||
        (View.Setup496 ? View.OpeningButtonOffer() != View.ReserveOffer :
            !FString(Prompt->Detail).Contains(bAfterStrategic ? TEXT("Complete Reserve Declarations now") :
                TEXT("Declare Strategic Reserves for the vehicle")))) { return false; }
    const auto Check = [&](int32 Index, const TCHAR* Id, const TCHAR* Label, int64 Now, int64 Contribution, int64 After)
    {
        const auto& Row = View.Options[Index];
        const auto& Points = Row.ReserveFigures;
        return Same(Row.Id, Id) && Same(Row.Label, Label) && View.HasAvailableOption(Row.Id) && Points &&
            Same(Points->ViewerId, View.ViewerPlayerId) && Same(Points->RequestId, View.RequestId) &&
            Same(Points->OptionId, Row.Id) && Points->Current == Now && Points->Contribution == Contribution &&
            Points->After == After && Points->Limit == 1000 && View.FiniteOptionLabel(Index).Contains(TEXT(" pts after"));
    };
    const int64 Current = bAfterStrategic ? 300 : 0;
    return (bAfterDeep || Check(1, Deep, TEXT("Declare Deep Strike army-alpha:deep-strike-unit"), Current, 0, Current)) &&
        (bAfterStrategic || Check(bAfterDeep ? 1 : 2, Strategic,
            TEXT("Declare Strategic Reserves army-alpha:strategic-reserve-unit"), 0, 300, 300));
}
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
            bOpening496 = FLiveCoreSessionIntegrationTestAccess::IsOpening496(*Session);
            bCheckOpening = bOpening496 || FLiveCoreSessionIntegrationTestAccess::IsOpening495(*Session);
            FLiveCoreSessionIntegrationTestAccess::ObserveRequests(*Session,
                [this](const FString& Verb, const FString& Path, bool bMutation, bool bAdministrator)
                {
                    if (bOpening496) { Requests.Observe(Session->GetState(), Verb, Path, bMutation, bAdministrator); }
                    // Until the 49.6 reserve route takes over, only A's and B's
                    // mission choices may write, including during both refreshes.
                    if (bCheckOpening && !SessionId.IsEmpty() && (bMutation || bAdministrator || Verb != TEXT("GET")))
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
                    if (Path == TEXT("/sessions/") + SessionId)
                    {
                        ++MetadataAttempts;
                        bUnexpectedRead |= bOpening496 && ReadAttempts != 1;
                    }
                    else if (Path == TEXT("/sessions/") + SessionId + TEXT("/projection")) { ++ProjectionAttempts; }
                    else { bUnexpectedRead = true; }
                });
            Session->CreateAndStart(Endpoint); return false;
        }
        if (FPlatformTime::Seconds() - Started > 170.0)
        { Test->AddError(TEXT("Real local handoff exceeded 170 seconds. Completion may be unknown.")); Session->Shutdown(); return true; }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.Error.IsEmpty() || State.bUnknown)
        {
            Test->AddError(FString::Printf(TEXT("Real handoff stopped: HTTP %d, unknown=%d, stage=%d, reserve step=%d"),
                State.LastHttpStatus, State.bUnknown, Step, static_cast<int32>(Reserves.Step)));
            Session->Shutdown(); return true;
        }
        if (Reserves.Active()) { return Reserves.Advance(*Test, Session, Requests, Endpoint, 0); }
        if (Step == 0)
        {
            if (!Test->TestTrue(TEXT("Real player-a setup choice is offered"), State.bHasSession && State.ViewerPlayerId == TEXT("player-a") &&
                State.RequestType == TEXT("select_secondary_missions") && !State.Options.IsEmpty())) { Session->Shutdown(); return true; }
            CheckPublicRosterSummary(*Test, State);
            SessionId = State.SessionId; InitialRevision = State.SessionRevision;
            if (bCheckOpening && !CheckOpeningOffer(false)) { Session->Shutdown(); return true; }
            FormerArmyIds = ArmyIds(State);
            const FString Offered = State.Options[0].Id; Step = 1;
            if (bOpening496) { Session->SubmitOption(Offered, State.OpeningButtonOffer()); }
            else { Session->SubmitOption(Offered); }
            CheckRosterSummaryCleared(*Test, Session->GetState(), FormerArmyIds); return false;
        }
        if (Step == 1)
        {
            CheckPublicRosterSummary(*Test, State);
            Test->TestTrue(TEXT("Player-a choice is authoritatively accepted/committed"), State.bLastCommandAccepted && State.bLastCommandCommitted);
            Test->TestTrue(TEXT("Player-a visible-event revision never regresses"), State.SessionRevision >= InitialRevision);
            Test->TestEqual(TEXT("Player-a local action count"), State.AcceptedActionCount, 1);
            Test->TestTrue(TEXT("Player-a sees own missions and no opposing choice controls"), !State.MissionSummary.IsEmpty() && State.Options.IsEmpty());
            if (bCheckOpening && !CheckOpeningResult(false, false)) { Session->Shutdown(); return true; }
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
                if (bCheckOpening) { return RefreshFormations(false); }
                Session->Shutdown(); return true;
            }
            if (!Test->TestTrue(TEXT("Player-b sees own offered secondary choice without inheriting player-a mission text"),
                State.MissionSummary.IsEmpty() && State.RequestType == TEXT("select_secondary_missions") && !State.Options.IsEmpty()))
            { Session->Shutdown(); return true; }
            if (bCheckOpening && !CheckOpeningOffer(true)) { Session->Shutdown(); return true; }
            BeforePlayerBRevision = State.SessionRevision;
            FormerArmyIds = ArmyIds(State);
            const FString Offered = State.Options.Last().Id; Step = 4;
            if (bOpening496) { Session->SubmitOption(Offered, State.OpeningButtonOffer()); }
            else { Session->SubmitOption(Offered); }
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
            if (bCheckOpening) { return RefreshFormations(true); }
            return BeginHandback();
        }
        if (bCheckOpening && (Step == AwaitPlayerBRefresh || Step == AwaitPlayerARefresh))
        {
            const bool bPlayerB = Step == AwaitPlayerBRefresh;
            CheckPublicRosterSummary(*Test, State);
            const int32 ExpectedMetadata = bOpening496 ? 1 : 0;
            if (!Test->TestTrue(TEXT("Formations refresh reads exactly one projection for the same viewer"),
                    !bUnexpectedRead && ReadAttempts == 1 + ExpectedMetadata && ProjectionAttempts == 1 &&
                    MetadataAttempts == ExpectedMetadata &&
                    State.SessionRevision == RefreshRevision && State.ProjectionVersion > RefreshVersion) ||
                !CheckOpeningResult(bPlayerB, true))
            { Session->Shutdown(); return true; }
            if (bPlayerB)
            {
                Reserves.WaitingRevision = State.SessionRevision;
                return BeginHandback();
            }
            if (bOpening496) { return Reserves.Advance(*Test, Session, Requests, Endpoint, 0); }
            Session->Shutdown();
            Test->TestTrue(TEXT("Shutdown clears the opening presentation without another command"),
                State.MissionSummary.IsEmpty() && LiveCoreFormations495Integration::NoChoice(State) && OpeningCommands == 2);
            return true;
        }
        Test->AddError(TEXT("Unexpected real handoff stage.")); Session->Shutdown(); return true;
    }
private:
    // The original 0-6 handoff stages stay shared. 49.5 and 49.6 refresh B
    // between stages 4 and 5, then A after stage 6.
    static constexpr int32 AwaitPlayerBRefresh = 7;
    static constexpr int32 AwaitPlayerARefresh = 8;

    bool CheckOpeningOffer(bool bPlayerB)
    {
        const auto& State = Session->GetState();
        if (bOpening496)
        {
            return Test->TestTrue(TEXT("Only the current player receives the four bound 49.6 mission rows before reveal"),
                Requests.Matches(State, bPlayerB ? 1 : 0) && LiveCoreSetup496Integration::CurrentOffer(State, bPlayerB));
        }
        return Test->TestTrue(TEXT("Current viewer has the standard mission offer and no prior selection"),
            !SessionId.IsEmpty() && State.SessionId.Equals(SessionId, ESearchCase::CaseSensitive) &&
            State.ViewerPlayerId.Equals(bPlayerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) &&
            State.AcceptedActionCount == 0 && State.MissionSummary.IsEmpty() && !State.RequestId.IsEmpty() &&
            State.Phase == TEXT("setup / select_secondary_missions") &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.SecondaryOffer && !State.ReserveOffer &&
            !State.ScoutUnitOffer && !State.RedeployOffer && !State.PrebattleOffer &&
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
        const TCHAR* ExpectedSummary = bOpening496 ? LiveCoreSetup496Integration::Missions[bPlayerB ? 3 : 0].Summary :
            (bPlayerB ? TEXT("tactical") : TEXT("fixed: assassination, bring_it_down"));
        if (!Test->TestTrue(TEXT("The current projection contains only this viewer's mission summary"),
            State.bHasSession && State.SessionId.Equals(SessionId, ESearchCase::CaseSensitive) &&
            State.ViewerPlayerId.Equals(bPlayerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) &&
            State.MissionSummary.Equals(ExpectedSummary, ESearchCase::CaseSensitive) &&
            State.ProjectionRevision == State.SessionRevision)) { return false; }
        if (!Test->TestTrue(TEXT("Only the expected commands ran and each receipt stays with its local viewer"),
            OpeningCommands == (bFormations ? 2 : 1) && State.AcceptedActionCount == (bOwnReceipt ? 1 : 0) &&
            State.bLastCommandHasOutcome == bOwnReceipt && State.bLastCommandAccepted == bOwnReceipt &&
            State.bLastCommandCommitted == bOwnReceipt && !State.bCanReconcile)) { return false; }
        if (bOpening496 && !Test->TestTrue(TEXT("The viewer sees an advanced revision and only the expected player POSTs"),
            LiveCoreSetup496Integration::SetupView(State, bPlayerB, bFormations) && Requests.Matches(State, bFormations ? 2 : 1) &&
            State.SessionRevision > (bPlayerB ? BeforePlayerBRevision : InitialRevision))) { return false; }
        if (bFormations && !bPlayerB)
        {
            return Test->TestTrue(TEXT("A sees the first reserve offer without submitting it"),
                LiveCoreFormations495Integration::ReserveRows(State, false) && (!bOpening496 || Session->CanBeginPlayerHandoff()));
        }
        return Test->TestTrue(TEXT("The waiting player has no access to the other player's secret choice"),
            Session->CanBeginPlayerHandoff() && LiveCoreFormations495Integration::Waiting(State, bFormations));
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
            State.bBusy && State.MissionSummary.IsEmpty() && LiveCoreFormations495Integration::NoChoice(State) &&
            (!bOpening496 || (!State.Setup496 && !State.OpeningChoices)) &&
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
            State.MissionSummary.IsEmpty() && !State.SecondaryOffer &&
            (!bCheckOpening || (!State.ReserveOffer && !State.ScoutUnitOffer && !State.RedeployOffer && !State.PrebattleOffer)) &&
            (!bOpening496 || (!State.Setup496 && !State.OpeningChoices && State.TacticalCards.IsEmpty() && !State.OpeningButtonOffer())) &&
            State.Options.IsEmpty() && State.Terrain.IsEmpty() && State.Objectives.IsEmpty() &&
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
    bool bCheckOpening = false, bOpening496 = false;
    LiveCoreSetup496Integration::FRequests Requests;
    LiveCoreSetup496Integration::FReserveRoute Reserves;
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

#if WITH_EDITOR
namespace LiveCoreFormations495Integration
{
using Access = FLiveCoreSessionIntegrationTestAccess;
constexpr TCHAR A[] = TEXT("player-a");
constexpr TCHAR B[] = TEXT("player-b");
struct FMission
{
    const TCHAR* Choice;
    const TCHAR* Summary;
};
constexpr FMission Tactical{TEXT("tactical"), TEXT("tactical")};
constexpr FMission Fixed{TEXT("fixed:bring_it_down:cleanse"), TEXT("fixed: bring_it_down, cleanse")};
constexpr FMission FixedOpening{TEXT("fixed:assassination:bring_it_down"), TEXT("fixed: assassination, bring_it_down")};

constexpr TCHAR ADeepChoice[] = TEXT("deploy:army-alpha:deep-strike-unit");
constexpr TCHAR AScoutChoice[] = TEXT("deploy:army-alpha:scout-redeploy-unit");
constexpr TCHAR CompleteRedeploys[] = TEXT("complete_redeploys");
constexpr TCHAR CompletePrebattle[] = TEXT("complete_prebattle_actions");
constexpr TCHAR MoveScouts[] = TEXT("army-alpha:scout-redeploy-unit");
constexpr TCHAR MoveScoutsB[] = TEXT("army-beta:scout-redeploy-unit");
constexpr TCHAR MoveDeep[] = TEXT("army-alpha:deep-strike-unit");
constexpr TCHAR MoveVehicle[] = TEXT("army-alpha:strategic-reserve-unit");
constexpr TCHAR VehicleModel[] = TEXT("army-alpha:strategic-reserve-unit:core-vehicle-monster:001");
constexpr TCHAR Stay[] = TEXT("remain_stationary");
constexpr TCHAR Ingress[] = TEXT("ingress");
constexpr TCHAR EndShooting[] = TEXT("complete_shooting_phase");
constexpr TCHAR ShootNormal[] = TEXT("normal");
constexpr TCHAR KeepDie[] = TEXT("decline_stratagem_window");
constexpr TCHAR AllocateModel[] = TEXT("select_damage_allocation_model");
constexpr TCHAR RemoveScout[] = TEXT("select_coherency_casualty");
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;

// FirstA and SecondA name the unit at their stop. *First names A's first group.
enum class EStop
{
    Formations, ScoutDeployment, FirstADeep, FirstAScouts, SecondADeep, SecondAScouts,
    FixedDeploymentDeepFirst, FixedDeploymentScoutFirst,
    PairDeploymentDeepFirst, PairDeploymentScoutFirst,
    RedeployDeepFirst, RedeployScoutFirst, PrebattleDeepFirst, PrebattleScoutFirst,
    TacticalDrawADeepFirst, TacticalDrawAScoutFirst,
    FixedMovementDeepFirst, FixedMovementScoutFirst,
    MixedTacticalDeepFirst, MixedTacticalScoutFirst,
    MixedFixedDeepFirst, MixedFixedScoutFirst,
    PairMovementDeepFirst, PairMovementScoutFirst,
    PairOrderDSV, PairOrderDVS, PairOrderVSD, PairOrderVDS,
    PairNormalDeepFirst, PairNormalScoutFirst,
    PairNormalHoldsDeepFirst, PairNormalHoldsScoutFirst,
    PairScoutTypeDeepFirst, PairScoutTypeScoutFirst,
    PairScoutRangeDeepFirst, PairScoutRangeScoutFirst,
    PairScoutDeclareDeepFirst, PairScoutDeclareScoutFirst,
    PairScoutSubsetDeepFirst, PairScoutSubsetScoutFirst,
    PairScoutResolveDeepFirst, PairScoutResolveScoutFirst,
    PairScoutOneDeepFirst, PairScoutOneScoutFirst,
    PairScoutPartialEndDeepFirst, PairScoutPartialEndScoutFirst,
    PairHoldFireDeepFirst, PairHoldFireScoutFirst,
    PairScoutGroupDeepFirst, PairScoutGroupScoutFirst,
    PairScoutHitsDeepFirst, PairScoutHitsScoutFirst,
    PairScoutWoundsDeepFirst, PairScoutWoundsScoutFirst,
    PairScoutSavesDeepFirst, PairScoutSavesScoutFirst,
    PairScoutAllocateDeepFirst, PairScoutAllocateScoutFirst,
    PairScoutSecondDeepFirst, PairScoutSecondScoutFirst,
    PairScoutLoopDeepFirst, PairScoutLoopScoutFirst,
    PairScoutAutoDeepFirst, PairScoutAutoScoutFirst,
    PairScoutLastDeepFirst, PairScoutLastScoutFirst,
    PairScoutEndDeepFirst, PairScoutEndScoutFirst,
    PairScoutCoherencyDeepFirst, PairScoutCoherencyScoutFirst,
    PairScoutRepeatDeepFirst, PairScoutRepeatScoutFirst,
    PairScoutBraveryDeepFirst, PairScoutBraveryScoutFirst,
    PairScoutRecoveryDeepFirst, PairScoutRecoveryScoutFirst,
    PairScoutDeepDeepFirst, PairScoutDeepScoutFirst,
    PairBHoldDeepFirst, PairBHoldScoutFirst,
    PairAOverwatchDeepFirst, PairAOverwatchScoutFirst,
    PairBEndDeepFirst, PairBEndScoutFirst,
    PairScoutReturnDeepFirst, PairScoutReturnScoutFirst,
    PairReturnDeclareDeepFirst, PairReturnDeclareScoutFirst,
    PairReturnGroupDeepFirst, PairReturnGroupScoutFirst,
    PairReturnRifleDeepFirst, PairReturnRifleScoutFirst,
    PairReturnVolleyDeepFirst, PairReturnVolleyScoutFirst,
    PairReturnSubsetDeepFirst, PairReturnSubsetScoutFirst,
    PairReturnOneDeepFirst, PairReturnOneScoutFirst,
    PairReturnHoldDeepFirst, PairReturnHoldScoutFirst,
    PairTwoSquadsDeepFirst, PairTwoSquadsScoutFirst,
    PairScoutRoundTwoDeepFirst, PairScoutRoundTwoScoutFirst,
    PairScoutArrivalDeepFirst, PairScoutArrivalScoutFirst,
    PairScoutTurnDeepFirst, PairScoutTurnScoutFirst,
    PairScoutFinishDeepFirst, PairScoutFinishScoutFirst,
    PairRoundTwoDeepFirst, PairRoundTwoScoutFirst,
    PairBNormalDeepFirst, PairBNormalScoutFirst,
    PairBNormalEndDeepFirst, PairBNormalEndScoutFirst,
    PairNormalRoundTwoDeepFirst, PairNormalRoundTwoScoutFirst,
    PairSecondDeepFirst, PairSecondScoutFirst,
    PairArrivalDeepFirst, PairArrivalScoutFirst,
    PairCompleteDeepFirst, PairCompleteScoutFirst,
    PairScoutCoherencyRangeDeepFirst, PairScoutCoherencyRangeScoutFirst
};
enum class EView
{
    Missions, SecretMission, SecretReserves, InitialReserves, RemainingReserves,
    WaitingForB, ScoutUnit, Placement, Locked, Recovered, BPlaced, AUnit, WaitingForA, APlaced,
    RemainingAUnit, SecondPlacement, WaitingForSecond, RedeployA, RedeployB, PrebattleA, PrebattleB,
    TacticalDrawA, AfterDrawA,
    MovementUnit, MovementAction, SecondUnit, SecondAction, LastUnit, LastAction, FireOverwatch, Shooting,
    ScoutType, DeepShooter, ScoutDeclaration, AfterHoldFire, ScoutGroups, ScoutHit, ScoutSecondHit, AfterScoutHits,
    AfterFirstWound, AfterSecondWound,
    AfterSaveFromOneWound, AfterSaveFromTwoWounds, AfterSecondSave,
    AfterAllocationOneWound, AfterAllocationTwoWounds, AfterAllocationTwoSaves, AfterSecondAllocation,
    DeepType, AfterScoutEnd, AfterCoherency, AfterBravery,
    NormalPath, NormalCorrection, NormalPathB, NormalCorrectionB,
    TacticalDrawB, AfterDrawB,
    MovementUnitB, MovementActionB, FireOverwatchA, ShootingB, ReturnType, AfterReturn, AfterReturnHold, ReturnGroups, ReturnRifle,
    RoundTwo, RoundTwoScoutAction, RoundTwoDeep, RoundTwoDeepAction, RoundTwoVehicle, RoundTwoVehicleAction,
    VehiclePlacement, ReselectVehicle, RetryIngress, CorrectedPlacement, ArrivalReaction,
    RoundTwoShooting, RoundTwoMovementB, GameComplete
};

bool ArrivalEditor(EView Stage)
{
    return Stage == EView::VehiclePlacement || Stage == EView::CorrectedPlacement;
}

bool VehicleAction(EView Stage)
{
    return Stage == EView::RoundTwoVehicleAction || Stage == EView::RetryIngress;
}

bool VehicleArrived(EView Stage)
{
    return Stage == EView::ArrivalReaction || Stage == EView::RoundTwoShooting || Stage == EView::RoundTwoMovementB;
}

// Count recorded answers, including the consumed rejection. The Deep Strike
// first route takes three extra answers to select, choose Ingress and place again.
int32 RoundTwoAnswers(EView Stage, bool bDeepFirst = false)
{
    switch (Stage)
    {
    case EView::RoundTwo: return 0;
    case EView::RoundTwoScoutAction: return 1;
    case EView::RoundTwoDeep: return 2;
    case EView::RoundTwoDeepAction: return 3;
    case EView::RoundTwoVehicle: return 4;
    case EView::RoundTwoVehicleAction: return 5;
    case EView::VehiclePlacement: return 6;
    case EView::ReselectVehicle: return 7;
    case EView::RetryIngress: return 8;
    case EView::CorrectedPlacement: return 9;
    case EView::ArrivalReaction: return bDeepFirst ? 10 : 7;
    case EView::RoundTwoShooting: return bDeepFirst ? 11 : 8;
    case EView::RoundTwoMovementB: return bDeepFirst ? 12 : 9;
    default: return INDEX_NONE;
    }
}

// A placement consumes its own request, without a finite button delivery.
int32 RoundTwoPlacements(EView Stage, bool bDeepFirst)
{
    if (VehicleArrived(Stage)) { return bDeepFirst ? 2 : 1; }
    return Stage == EView::ReselectVehicle || Stage == EView::RetryIngress || Stage == EView::CorrectedPlacement ? 1 : 0;
}

bool Prebattle(EView Stage)
{
    return Stage == EView::PrebattleA || Stage == EView::PrebattleB;
}

bool NormalEditor(EView Stage)
{
    return Stage == EView::NormalPath || Stage == EView::NormalCorrection ||
        Stage == EView::NormalPathB || Stage == EView::NormalCorrectionB;
}

bool Movement(EView Stage)
{
    return Stage == EView::MovementUnit || Stage == EView::MovementAction ||
        NormalEditor(Stage) ||
        Stage == EView::SecondUnit || Stage == EView::SecondAction ||
        Stage == EView::LastUnit || Stage == EView::LastAction ||
        Stage == EView::MovementUnitB || Stage == EView::MovementActionB ||
        (Stage != EView::ArrivalReaction && Stage != EView::RoundTwoShooting && RoundTwoAnswers(Stage) >= 0);
}

bool OverwatchStage(EView Stage)
{
    return Stage == EView::FireOverwatch || Stage == EView::FireOverwatchA || Stage == EView::ArrivalReaction;
}

int32 ScoutAttack(EView Stage)
{
    return Stage == EView::ScoutHit ? 1 : Stage == EView::ScoutSecondHit ? 2 : 0;
}

// Count answers, never successes. Core may issue just the second attack's wound.
int32 WoundsKept(EView Stage)
{
    switch (Stage)
    {
    case EView::AfterScoutHits: return 0;
    case EView::AfterFirstWound:
    case EView::AfterAllocationOneWound:
    case EView::AfterSaveFromOneWound: return 1;
    case EView::AfterSecondWound:
    case EView::AfterAllocationTwoWounds:
    case EView::AfterAllocationTwoSaves:
    case EView::AfterSecondAllocation:
    case EView::AfterSaveFromTwoWounds:
    case EView::AfterSecondSave: return 2;
    default: return INDEX_NONE;
    }
}

int32 SavesKept(EView Stage)
{
    switch (Stage)
    {
    case EView::AfterAllocationOneWound:
    case EView::AfterAllocationTwoWounds:
    case EView::AfterSaveFromOneWound:
    case EView::AfterSaveFromTwoWounds: return 1;
    case EView::AfterAllocationTwoSaves:
    case EView::AfterSecondAllocation:
    case EView::AfterSecondSave: return 2;
    default: return 0;
    }
}

// Count player choices only. Core can resolve the other die in the first command.
int32 ScoutAllocations(EView Stage)
{
    if (Stage == EView::AfterSecondAllocation) { return 2; }
    return (Stage == EView::AfterAllocationOneWound || Stage == EView::AfterAllocationTwoWounds ||
        Stage == EView::AfterAllocationTwoSaves) ? 1 : 0;
}

int32 DefenderAnswers(EView Stage)
{
    return SavesKept(Stage) + ScoutAllocations(Stage);
}

bool ScoutsWithoutAttacks(EView Stage)
{
    return Stage == EView::DeepShooter || Stage == EView::AfterHoldFire;
}

bool ShootingStageA(EView Stage)
{
    return Stage == EView::Shooting ||
        Stage == EView::ScoutType || ScoutsWithoutAttacks(Stage) || Stage == EView::DeepType ||
        Stage == EView::ScoutDeclaration || Stage == EView::ScoutGroups || ScoutAttack(Stage) || WoundsKept(Stage) >= 0;
}

bool ShootingStage(EView Stage)
{
    return ShootingStageA(Stage) || Stage == EView::ShootingB || Stage == EView::ReturnType ||
        Stage == EView::ReturnGroups || Stage == EView::ReturnRifle || Stage == EView::RoundTwoShooting;
}

int32 ScoutShootingAnswers(EView Stage)
{
    if (WoundsKept(Stage) >= 0) { return 6 + WoundsKept(Stage) + DefenderAnswers(Stage); }
    switch (Stage)
    {
    case EView::Shooting: return 0;
    case EView::ScoutType: return 1;
    case EView::DeepShooter:
    case EView::ScoutDeclaration: return 2;
    case EView::AfterHoldFire:
    case EView::ScoutGroups: return 3;
    case EView::ScoutHit: return 4;
    case EView::ScoutSecondHit: return 5;
    default: return INDEX_NONE;
    }
}

// Totals for completely resolved rifles. The current rifle still uses
// the original per-answer stages, including the shorter early-stop tests.
struct FScoutTotals
{
    int32 Rifles = 0, Wounds = 0, Saves = 0, Allocations = 0, Defended = 0;

    // Core selects the final declared rifle. Its two hit answers still count.
    int32 Answers(int32 Declared) const
    { return FMath::Min(Rifles, Declared - 1) + 2 * Rifles + Wounds + Saves + Allocations; }

    // Only stages from the first hit onward include a group selection.
    // The only rifle, like the last of several, has no such command.
    int32 StageOffset(int32 Declared, EView Stage) const
    {
        const bool bIncludesGroup = ScoutAttack(Stage) || WoundsKept(Stage) >= 0 || Stage == EView::DeepType;
        return Answers(Declared) - (bIncludesGroup && Rifles == Declared - 1 ? 1 : 0);
    }

    void Record(EView Stage)
    {
        ++Rifles;
        Wounds += WoundsKept(Stage);
        Saves += SavesKept(Stage);
        Allocations += ScoutAllocations(Stage);
        if (SavesKept(Stage)) { ++Defended; }
    }
};

bool DrawPending(EView Stage)
{
    return Stage == EView::TacticalDrawA || Stage == EView::TacticalDrawB;
}

bool AfterDraw(EView Stage)
{
    return Stage == EView::AfterDrawA || Stage == EView::AfterDrawB;
}

bool CommandB(EView Stage)
{
    return Stage == EView::TacticalDrawB || Stage == EView::AfterDrawB;
}

bool TurnB(EView Stage)
{
    return CommandB(Stage) || Stage == EView::MovementUnitB || Stage == EView::MovementActionB ||
        Stage == EView::NormalPathB || Stage == EView::NormalCorrectionB ||
        Stage == EView::FireOverwatchA || Stage == EView::ShootingB || Stage == EView::ReturnType;
}

bool AfterReturnType(EView Stage)
{
    return Stage == EView::AfterReturn || Stage == EView::AfterReturnHold ||
        Stage == EView::ReturnGroups || Stage == EView::ReturnRifle;
}

bool CoherencyStage(EView Stage)
{
    return Stage == EView::AfterScoutEnd || Stage == EView::AfterCoherency;
}

bool AfterScoutShooting(EView Stage)
{
    return CoherencyStage(Stage) || Stage == EView::AfterBravery || AfterReturnType(Stage);
}

bool Battle(EView Stage)
{
    return Movement(Stage) || OverwatchStage(Stage) || ShootingStage(Stage) ||
        AfterScoutShooting(Stage) || DrawPending(Stage) || AfterDraw(Stage);
}

bool AfterDeployment(EView Stage)
{
    return Stage == EView::RedeployA || Stage == EView::RedeployB || Prebattle(Stage) || Battle(Stage) || Stage == EView::GameComplete;
}

enum class EAction { Submit, HandOff, Refresh, SubmitInvalid, Reconcile, Confirm, Detour, BeyondEdge, Reopen, Stop };

bool RecordedRejection(EAction Action)
{
    return Action == EAction::Detour || Action == EAction::BeyondEdge;
}
struct FStep
{
    const TCHAR* Player;
    EView View;
    EAction Action;
    const TCHAR* Choice = nullptr;
    int32 PlacedRound = 0; // Stationary continuation after the vehicle arrives.
};

// Inspect B's unchanged private view between A's declaration and explicit completion.
// This roster gives B no reserve choice. Formations495 stops before B selects.
constexpr FStep SetupRoute[] = {
    {A, EView::Missions, EAction::Submit},
    {A, EView::SecretMission, EAction::HandOff},
    {B, EView::Missions, EAction::Submit},
    {B, EView::SecretReserves, EAction::HandOff},
    {A, EView::InitialReserves, EAction::Submit, Strategic},
    {A, EView::RemainingReserves, EAction::Refresh},
    {A, EView::RemainingReserves, EAction::HandOff},
    {B, EView::SecretReserves, EAction::HandOff},
    {A, EView::RemainingReserves, EAction::Submit, Complete},
    {A, EView::WaitingForB, EAction::Refresh},
    {A, EView::WaitingForB, EAction::HandOff},
    {B, EView::ScoutUnit, EAction::Refresh},
    {B, EView::ScoutUnit, EAction::Submit, ScoutChoice},
    {B, EView::Placement, EAction::Refresh},
    {B, EView::Placement, EAction::SubmitInvalid},
    {B, EView::Locked, EAction::Reconcile},
    {B, EView::Recovered, EAction::Confirm},
    {B, EView::BPlaced, EAction::Refresh},
    {B, EView::BPlaced, EAction::HandOff},
    {A, EView::AUnit, EAction::Refresh},
    // ScoutDeployment495 stops here. A explicitly chooses one of the two issued rows.
    {A, EView::AUnit, EAction::Submit},
    {A, EView::Placement, EAction::Refresh},
    {A, EView::Placement, EAction::HandOff},
    {B, EView::WaitingForA, EAction::HandOff},
    {A, EView::Placement, EAction::Confirm},
    {A, EView::APlaced, EAction::Refresh},
    {A, EView::APlaced, EAction::HandOff},
    {B, EView::APlaced, EAction::Refresh},
    // FirstADeepDeployment495 and FirstAScoutDeployment495 stop here.
    {B, EView::APlaced, EAction::HandOff},
    {A, EView::RemainingAUnit, EAction::Refresh},
    {A, EView::RemainingAUnit, EAction::Submit},
    {A, EView::SecondPlacement, EAction::Refresh},
    {A, EView::SecondPlacement, EAction::HandOff},
    {B, EView::WaitingForSecond, EAction::HandOff},
    {A, EView::SecondPlacement, EAction::Confirm},
    {A, EView::RedeployA, EAction::Refresh},
    {A, EView::RedeployA, EAction::HandOff},
    {B, EView::RedeployA, EAction::Refresh},
    // Deployment tests stop here, while B waits for A's decision.
    {B, EView::RedeployA, EAction::HandOff},
    {A, EView::RedeployA, EAction::Refresh},
    {A, EView::RedeployA, EAction::Submit, CompleteRedeploys},
    {A, EView::RedeployB, EAction::Refresh},
    {A, EView::RedeployB, EAction::HandOff},
    {B, EView::RedeployB, EAction::Refresh},
    {B, EView::RedeployB, EAction::HandOff},
    {A, EView::RedeployB, EAction::Refresh},
    {A, EView::RedeployB, EAction::HandOff},
    {B, EView::RedeployB, EAction::Refresh},
    {B, EView::RedeployB, EAction::Submit, CompleteRedeploys},
    {B, EView::PrebattleA, EAction::Refresh},
    {B, EView::PrebattleA, EAction::HandOff},
    {A, EView::PrebattleA, EAction::Refresh},
    // Both redeployment tests stop here, before A answers the first pre-battle request.
    {A, EView::PrebattleA, EAction::HandOff},
    {B, EView::PrebattleA, EAction::Refresh},
    {B, EView::PrebattleA, EAction::HandOff},
    {A, EView::PrebattleA, EAction::Refresh},
    {A, EView::PrebattleA, EAction::Submit, CompletePrebattle},
    {A, EView::PrebattleB, EAction::Refresh},
    {A, EView::PrebattleB, EAction::HandOff},
    {B, EView::PrebattleB, EAction::Refresh},
    {B, EView::PrebattleB, EAction::HandOff},
    {A, EView::PrebattleB, EAction::Refresh},
    {A, EView::PrebattleB, EAction::HandOff},
    {B, EView::PrebattleB, EAction::Refresh},
    {B, EView::PrebattleB, EAction::Submit, CompletePrebattle}
};

void AppendHandoff(TArray<FStep>& Route, EView Stage, const TCHAR* Player)
{
    Route.Add(FStep{Player, Stage, EAction::Refresh});
    Route.Add(FStep{Player, Stage, EAction::HandOff});
}

// Read both views, then return to a fresh delivery before submitting or stopping.
void AppendCheckedChoice(TArray<FStep>& Route, EView Stage, const TCHAR* Player, EAction Action,
    const TCHAR* Choice = nullptr)
{
    AppendHandoff(Route, Stage, Player);
    AppendHandoff(Route, Stage, Same(Player, A) ? B : A);
    Route.Add(FStep{Player, Stage, EAction::Refresh});
    Route.Add(FStep{Player, Stage, Action, Choice});
}

// Both routes start with the Fixed player looking at the unanswered draw.
// CompletePrebattle stops on A's first refreshed offer. The draw tests return
// to the same player for a fresh offer and verify both views after submission.
void AppendDrawRoute(TArray<FStep>& Route, EView Stage, bool bSubmit)
{
    const TCHAR* Actor = CommandB(Stage) ? B : A;
    const TCHAR* WaitingPlayer = CommandB(Stage) ? A : B;
    const EView Result = CommandB(Stage) ? EView::AfterDrawB : EView::AfterDrawA;
    Route.Add(FStep{WaitingPlayer, Stage, EAction::Refresh});
    Route.Add(FStep{WaitingPlayer, Stage, EAction::HandOff});
    Route.Add(FStep{Actor, Stage, EAction::Refresh});
    if (!bSubmit)
    {
        Route.Add(FStep{Actor, Stage, EAction::Stop});
        return;
    }
    Route.Add(FStep{Actor, Stage, EAction::HandOff});
    Route.Add(FStep{WaitingPlayer, Stage, EAction::Refresh});
    Route.Add(FStep{WaitingPlayer, Stage, EAction::HandOff});
    Route.Add(FStep{Actor, Stage, EAction::Refresh});
    Route.Add(FStep{Actor, Stage, EAction::Submit, Draw});
    AppendCheckedChoice(Route, Result, Actor, EAction::Stop);
}

// Deployment order and the three explicit unit choices are independent.
struct FOpeningOrder
{
    const TCHAR* First;
    const TCHAR* Second;
    const TCHAR* Last;
    const TCHAR* Holds;
};

FOpeningOrder ScoutsFirstOrder(bool bDeepFirst)
{
    return bDeepFirst ? FOpeningOrder{MoveScouts, MoveDeep, MoveVehicle, TEXT("scouts,deep,vehicle")} :
        FOpeningOrder{MoveScouts, MoveVehicle, MoveDeep, TEXT("scouts,vehicle,deep")};
}

void AppendRemainingHolds(TArray<FStep>& Route, const FOpeningOrder& Order, EAction Reaction)
{
    AppendCheckedChoice(Route, EView::SecondUnit, A, EAction::Submit, Order.Second);
    AppendCheckedChoice(Route, EView::SecondAction, A, EAction::Submit, Stay);
    AppendCheckedChoice(Route, EView::LastUnit, A, EAction::Submit, Order.Last);
    AppendCheckedChoice(Route, EView::LastAction, A, EAction::Submit, Stay);

    // Return to B and refresh again, so even the delivery number repeats.
    AppendHandoff(Route, EView::FireOverwatch, A);
    AppendCheckedChoice(Route, EView::FireOverwatch, B, Reaction);
}

void AppendStationaryRoute(TArray<FStep>& Route, const FOpeningOrder& Order, EAction Reaction)
{
    AppendCheckedChoice(Route, EView::MovementUnit, A, EAction::Submit, Order.First);
    AppendCheckedChoice(Route, EView::MovementAction, A, EAction::Submit, Stay);
    AppendRemainingHolds(Route, Order, Reaction);
}

void AppendNormalRoute(TArray<FStep>& Route, bool bDeepFirst, bool bHoldRemaining, EAction Reaction,
    bool bDirectOnly = false)
{
    AppendCheckedChoice(Route, EView::MovementUnit, A, EAction::Submit, MoveScouts);
    AppendCheckedChoice(Route, EView::MovementAction, A, EAction::Submit, Normal);
    // A recorded distance rejection consumes this request. Only a new review
    // of Core's replacement can send the five direct paths.
    const bool bDetour = !bDeepFirst && !bDirectOnly;
    AppendCheckedChoice(Route, EView::NormalPath, A, bDetour ? EAction::Detour : EAction::Confirm);
    if (bDetour) { AppendCheckedChoice(Route, EView::NormalCorrection, A, EAction::Confirm); }
    if (bHoldRemaining) { AppendRemainingHolds(Route, ScoutsFirstOrder(bDeepFirst), Reaction); }
    else { AppendCheckedChoice(Route, EView::SecondUnit, A, EAction::Stop); }
}

void AppendScoutShots(TArray<FStep>& Route, bool bFirstHitKept = false)
{
    if (!bFirstHitKept) { AppendCheckedChoice(Route, EView::ScoutHit, A, EAction::Submit, KeepDie); }
    AppendCheckedChoice(Route, EView::ScoutSecondHit, A, EAction::Submit, KeepDie);
    AppendCheckedChoice(Route, EView::AfterScoutHits, A, EAction::Stop);
}

void AppendScoutType(TArray<FStep>& Route, EView Last, bool bOneRifle)
{
    AppendHandoff(Route, EView::Shooting, B);
    AppendCheckedChoice(Route, EView::Shooting, A, EAction::Submit, MoveScouts);
    AppendCheckedChoice(Route, EView::ScoutType, A, EAction::Submit, ShootNormal);
    // Only the out-of-range game completes without a declaration.
    if (Last != EView::DeepShooter) { AppendCheckedChoice(Route, EView::ScoutDeclaration, A, EAction::Submit); }
    if (ScoutsWithoutAttacks(Last))
    {
        AppendCheckedChoice(Route, Last, A, EAction::Stop);
        return;
    }
    if (!bOneRifle)
    { AppendCheckedChoice(Route, EView::ScoutGroups, A, Last == EView::ScoutGroups ? EAction::Stop : EAction::Submit); }
    if (Last == EView::ScoutHit) { AppendCheckedChoice(Route, EView::ScoutHit, A, EAction::Stop); }
    if (Last == EView::AfterScoutHits)
    {
        AppendScoutShots(Route);
    }
}

void AppendEndOfTurnB(TArray<FStep>& Route)
{
    AppendHandoff(Route, EView::FireOverwatchA, B);
    AppendCheckedChoice(Route, EView::FireOverwatchA, A, EAction::Submit);
    AppendHandoff(Route, EView::ShootingB, A);
    AppendCheckedChoice(Route, EView::ShootingB, B, EAction::Submit, EndShooting);
}

void AppendTurnB(TArray<FStep>& Route, bool bScoutsSelected = false)
{
    if (!bScoutsSelected)
    {
        AppendHandoff(Route, EView::MovementUnitB, A);
        AppendCheckedChoice(Route, EView::MovementUnitB, B, EAction::Submit, MoveScoutsB);
    }
    AppendCheckedChoice(Route, EView::MovementActionB, B, EAction::Submit, Stay);
    AppendEndOfTurnB(Route);
}

// The intact route starts after arrival. The rifle route already checked
// the reaction and A's skip and selected B's survivors in round two.
// Every answer follows handback and a new read of the acting player's offer.
void AppendCompletion(TArray<FStep>& Route, bool bScoutsSelected = false)
{
    for (int32 Round = 2; Round <= 5; ++Round)
    {
        const int32 First = Route.Num();
        if (Round > 2)
        {
            AppendHandoff(Route, EView::MovementUnit, B);
            AppendCheckedChoice(Route, EView::MovementUnit, A, EAction::Submit, MoveScouts);
            AppendCheckedChoice(Route, EView::MovementAction, A, EAction::Submit, Stay);
            AppendCheckedChoice(Route, EView::SecondUnit, A, EAction::Submit, MoveDeep);
            AppendCheckedChoice(Route, EView::SecondAction, A, EAction::Submit, Stay);
            AppendCheckedChoice(Route, EView::LastUnit, A, EAction::Submit, MoveVehicle);
            AppendCheckedChoice(Route, EView::LastAction, A, EAction::Submit, Stay);
        }
        const bool bResumeB = Round == 2 && bScoutsSelected;
        if (!bResumeB)
        {
            const auto Reaction = Round == 2 ? EView::ArrivalReaction : EView::FireOverwatch;
            AppendHandoff(Route, Reaction, A);
            AppendCheckedChoice(Route, Reaction, B, EAction::Submit);
            AppendHandoff(Route, EView::Shooting, B);
            AppendCheckedChoice(Route, EView::Shooting, A, EAction::Submit, EndShooting);
        }
        AppendTurnB(Route, bResumeB);
        for (int32 Index = First; Index < Route.Num(); ++Index) { Route[Index].PlacedRound = Round; }
    }

    // B sees the result on the last receipt. Check B -> A -> B, then
    // reopen with independent clients so neither can rely on that history.
    AppendCheckedChoice(Route, EView::GameComplete, B, EAction::Reopen);
    Route.Add(FStep{A, EView::GameComplete, EAction::Refresh});
    Route.Add(FStep{A, EView::GameComplete, EAction::Reopen});
    Route.Add(FStep{B, EView::GameComplete, EAction::Refresh});
    Route.Add(FStep{B, EView::GameComplete, EAction::Stop});
}

// Start at A's offer. After a return volley, A may already be the viewer.
void AppendRoundTwo(TArray<FStep>& Route, bool bPlaySecondMovement, bool bPlaceVehicle, bool bDeepFirst,
    bool bComplete, bool bScoutTurn = false)
{
    if (!bPlaySecondMovement)
    {
        AppendCheckedChoice(Route, EView::RoundTwo, A, EAction::Stop);
        return;
    }
    AppendCheckedChoice(Route, EView::RoundTwo, A, EAction::Submit, MoveScouts);
    AppendCheckedChoice(Route, EView::RoundTwoScoutAction, A, EAction::Submit, Stay);
    AppendCheckedChoice(Route, EView::RoundTwoDeep, A, EAction::Submit, MoveDeep);
    AppendCheckedChoice(Route, EView::RoundTwoDeepAction, A, EAction::Submit, Stay);
    AppendCheckedChoice(Route, EView::RoundTwoVehicle, A, EAction::Submit, MoveVehicle);
    if (!bPlaceVehicle)
    {
        AppendCheckedChoice(Route, EView::RoundTwoVehicleAction, A, EAction::Stop);
        return;
    }
    AppendCheckedChoice(Route, EView::RoundTwoVehicleAction, A, EAction::Submit, Ingress);
    AppendCheckedChoice(Route, EView::VehiclePlacement, A, bDeepFirst ? EAction::BeyondEdge : EAction::Confirm);
    if (bDeepFirst)
    {
        // Order 101 consumes the placement. Only a fresh unit selection and
        // another issued Ingress can open the corrected review.
        AppendCheckedChoice(Route, EView::ReselectVehicle, A, EAction::Submit, MoveVehicle);
        AppendCheckedChoice(Route, EView::RetryIngress, A, EAction::Submit, Ingress);
        AppendCheckedChoice(Route, EView::CorrectedPlacement, A, EAction::Confirm);
    }
    if (bScoutTurn)
    {
        AppendHandoff(Route, EView::ArrivalReaction, A);
        AppendCheckedChoice(Route, EView::ArrivalReaction, B, EAction::Submit);
        AppendHandoff(Route, EView::RoundTwoShooting, B);
        AppendCheckedChoice(Route, EView::RoundTwoShooting, A, EAction::Submit, EndShooting);
        AppendHandoff(Route, EView::RoundTwoMovementB, A);
        AppendCheckedChoice(Route, EView::RoundTwoMovementB, B, bComplete ? EAction::Submit : EAction::Stop, MoveScoutsB);
        if (bComplete) { AppendCompletion(Route, true); }
    }
    else if (bComplete) { AppendCompletion(Route); }
    else { AppendCheckedChoice(Route, EView::ArrivalReaction, A, EAction::Stop); }
}

enum class EScoutRouteB { Stationary, MoveToReaction, MoveToRoundTwo };

void AppendAfterDecline(TArray<FStep>& Route, bool bBothFixed, bool bPlaySecondMovement,
    bool bPlaceVehicle, bool bDeepFirst, bool bComplete, EScoutRouteB ScoutRouteB)
{
    AppendHandoff(Route, EView::Shooting, B);
    AppendCheckedChoice(Route, EView::Shooting, A, EAction::Submit, EndShooting);
    if (!bBothFixed)
    {
        AppendDrawRoute(Route, EView::TacticalDrawB, true);
        return;
    }
    if (ScoutRouteB != EScoutRouteB::Stationary)
    {
        AppendHandoff(Route, EView::MovementUnitB, A);
        AppendCheckedChoice(Route, EView::MovementUnitB, B, EAction::Submit, MoveScoutsB);
        AppendCheckedChoice(Route, EView::MovementActionB, B, EAction::Submit, Normal);
        AppendCheckedChoice(Route, EView::NormalPathB, B, bDeepFirst ? EAction::Confirm : EAction::Detour);
        if (!bDeepFirst) { AppendCheckedChoice(Route, EView::NormalCorrectionB, B, EAction::Confirm); }
        if (ScoutRouteB == EScoutRouteB::MoveToReaction)
        {
            AppendHandoff(Route, EView::FireOverwatchA, B);
            AppendCheckedChoice(Route, EView::FireOverwatchA, A, EAction::Stop);
            return;
        }
        AppendEndOfTurnB(Route);
    }
    else { AppendTurnB(Route); }
    AppendHandoff(Route, EView::RoundTwo, B);
    AppendRoundTwo(Route, bPlaySecondMovement, bPlaceVehicle, bDeepFirst, bComplete);
}

bool NoReceipt(const FLiveCoreState& View)
{
    return View.AcceptedActionCount == 0 && !View.bLastCommandHasOutcome && !View.bLastCommandAccepted &&
        !View.bLastCommandCommitted && View.LastOutcomeCode.IsEmpty();
}

bool RejectionReceipt(const FLiveCoreState& View, bool bArrival)
{
    return View.bLastCommandHasOutcome && !View.bLastCommandAccepted && View.bLastCommandCommitted &&
        Same(View.LastOutcomeCode, TEXT("proposal_invalid")) && Same(View.Error, View.RecordedCommandError) &&
        View.Error.Contains(TEXT("HTTP 422")) && View.Error.Contains(TEXT("proposal_invalid"), ESearchCase::CaseSensitive) &&
        View.Error.Contains(bArrival ? TEXT("strategic_reserves_edge_distance") :
            TEXT("movement_distance_exceeded [witness]"), ESearchCase::CaseSensitive) &&
        !View.bUnknown && !View.bCanReconcile && View.AcceptedActionCount == 0;
}

// Check the ordinary, unpaid placement independently of the command writer.
// In particular it carries no movement path, stratagem or CP payment.
bool ArrivalWire(const FString& Body, const FString& CommandId, const FLiveCoreDeploymentRequest& Current,
    const TArray<FLiveCoreDeploymentPose>& Reviewed)
{
    namespace Wire = Warhammer::Migration::E01;
    Wire::FCommandEnvelope Sent;
    Wire::FReadError Error;
    if (!Wire::ReadCommandEnvelope(Body, Sent, Error, Wire::EWireProfile::Contract49) ||
        !Same(Sent.CommandId, CommandId) || !Same(Sent.SessionId, Current.SessionId) ||
        Sent.ExpectedSessionRevision != Current.Revision || !Sent.RequestId || !Same(*Sent.RequestId, Current.RequestId) ||
        !Sent.ResultId || !Same(*Sent.ResultId, CommandId + TEXT("-result")) ||
        !Same(Sent.SubmissionKind, TEXT("parameterized_payload")) || Reviewed.Num() != 1) { return false; }
    const auto Payload = Sent.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    if (!Payload || Payload->Values.Num() != 5 ||
        !Same(Payload->GetStringField(TEXT("proposal_request_id")), Current.RequestId) ||
        !Same(Payload->GetStringField(TEXT("proposal_kind")), TEXT("strategic_reserves_placement")) ||
        !Same(Payload->GetStringField(TEXT("unit_instance_id")), MoveVehicle) ||
        !Same(Payload->GetStringField(TEXT("placement_kind")), TEXT("strategic_reserves"))) { return false; }
    const auto Owner = [](const TSharedPtr<FJsonObject>& Item)
    {
        return Item && Same(Item->GetStringField(TEXT("army_id")), TEXT("army-alpha")) &&
            Same(Item->GetStringField(TEXT("player_id")), A) &&
            Same(Item->GetStringField(TEXT("unit_instance_id")), MoveVehicle);
    };
    const auto Attempt = Payload->GetObjectField(TEXT("attempted_placement"));
    const TArray<TSharedPtr<FJsonValue>>* Members = nullptr;
    if (!Owner(Attempt) || Attempt->Values.Num() != 4 ||
        !Attempt->TryGetArrayField(TEXT("model_placements"), Members) || !Members || Members->Num() != 1 ||
        !(*Members)[0] || (*Members)[0]->Type != EJson::Object) { return false; }
    const auto Model = (*Members)[0]->AsObject();
    if (!Owner(Model) || Model->Values.Num() != 5 ||
        !Same(Model->GetStringField(TEXT("model_instance_id")), VehicleModel)) { return false; }
    const auto Pose = Model->GetObjectField(TEXT("pose"));
    if (!Pose || Pose->Values.Num() != 2) { return false; }
    const auto Position = Pose->GetObjectField(TEXT("position"));
    const auto Facing = Pose->GetObjectField(TEXT("facing"));
    return Position && Facing && Position->Values.Num() == 3 && Facing->Values.Num() == 1 &&
        Position->HasTypedField<EJson::Number>(TEXT("x")) && Position->HasTypedField<EJson::Number>(TEXT("y")) &&
        Position->HasTypedField<EJson::Number>(TEXT("z")) && Facing->HasTypedField<EJson::Number>(TEXT("degrees")) &&
        Position->GetNumberField(TEXT("x")) == Reviewed[0].PositionInches.X &&
        Position->GetNumberField(TEXT("y")) == Reviewed[0].PositionInches.Y &&
        Position->GetNumberField(TEXT("z")) == 0 && Facing->GetNumberField(TEXT("degrees")) == 0;
}

bool NoReactionControls(const FLiveCoreState& View)
{
    return !View.Overwatch && !View.Counteroffensive && !View.RequiresDeclineReview() &&
        !View.RapidPlacement && !View.CurrentDecline() && !View.bDisplayDeclineSnapshot;
}

bool Retired(const FLiveCoreState& View)
{
    return NoChoice(View) && NoReactionControls(View) && !View.OpeningScoutsBattleShocked.IsSet() &&
        View.OpeningScoutShockSummary().IsEmpty() && View.DecisionPresentation == Presentation::Unavailable &&
        !View.WeaponGroups &&
        !View.bOpeningDeployment && !View.bHasPublicArmyRosters && View.PublicArmyRosters.IsEmpty() && !View.DeploymentZones &&
        !View.PublicPoints && !View.BattleTurn && !View.OpeningChoices && !View.FinalResult &&
        View.TacticalCards.IsEmpty() && View.OpeningTacticalOwner.IsEmpty() &&
        View.UnplacedModelCount == 0 && View.Models.IsEmpty() &&
        View.OpeningDestroyedScoutIds.IsEmpty() && View.OpeningDestroyedAlphaScoutIds.IsEmpty() &&
        View.OpeningScoutGroupCount == 0 &&
        View.OpeningScoutPrompt.IsEmpty() && View.OpeningReturnRifles == 0 && View.OpeningReturnTargets.IsEmpty();
}

bool Curtain(const FLiveCoreState& View, const TCHAR* Target)
{
    return View.bHandoffPending && Same(View.HandoffTargetPlayerId, Target) && Retired(View) && NoReceipt(View) &&
        View.Error.IsEmpty() && View.RecordedCommandError.IsEmpty() &&
        !View.bHasSession && View.SessionId.IsEmpty() && View.ViewerPlayerId.IsEmpty() &&
        View.Phase.IsEmpty() && View.MissionSummary.IsEmpty() && View.TacticalCards.IsEmpty() &&
        View.Terrain.IsEmpty() && View.Objectives.IsEmpty() && !View.BoardBoundsInches.bIsValid &&
        View.SessionRevision == -1 && View.ProjectionRevision == -1 && View.ProjectionVersion == 0;
}

FVector2D ScoutEnd(FVector2D Start, bool bDeepFirst, bool bInRange, bool bForB = false)
{
    // Move from each issued start, independent of the path editor's row order.
    if (bForB) { return Start - FVector2D(bDeepFirst ? 1.0 : 1.5, 0); }
    if (bInRange) { return FVector2D(Start.X, Start.Y - (Start.X == 1.0 ? 5.8 : 4.0)); }
    // Area 01 blocks two +X endpoints when Scouts deploy in the second slot.
    return Start + FVector2D(bDeepFirst ? -1.0 : 4.0, 0);
}

struct FMovementGroups
{
    const TArray<FLiveCoreDeploymentMember>& Scouts;
    const TArray<FLiveCoreDeploymentMember>& DeepStrike;
    const TArray<FLiveCoreDeploymentMember>& ScoutsB;
    bool bDeepFirst;
    bool bCanDecline;
    bool bBothFixed;
    bool bInRange;
    bool bCoherencyBoard;
    bool bCleanupAnswered;
    bool bBraveryDeclined;
    bool bReturnDamage;
    int32 PathSubmissions;
    int32 BPathSubmissions;
    int32 PlacedRound;
    int32 OpeningSubsetCount;
    FOpeningOrder Order;

    bool MatchesNormalEditor(const FLiveCoreState& View, bool bForB) const
    {
        if (PlacedRound || View.DecisionPresentation != Presentation::Deployment || !View.Deployment ||
            View.FixedMovementOffer || !View.Options.IsEmpty() || !Same(View.RequestType, TEXT("submit_movement_proposal")) ||
            !View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive)) { return false; }
        const auto& Path = *View.Deployment;
        const auto& Unit = bForB ? ScoutsB : Scouts;
        if (!Same(Path.PlayerId, bForB ? B : A) || !Same(Path.ArmyId, bForB ? TEXT("army-beta") : TEXT("army-alpha")) ||
            !Same(Path.UnitId, bForB ? MoveScoutsB : MoveScouts) ||
            !Same(Path.RequestId, View.RequestId) || !Same(Path.SessionId, View.SessionId) ||
            !Same(TEXT("session-") + Path.GameId, View.SessionId) || Path.Revision != View.ProjectionRevision ||
            Path.Action != ELiveCoreGroundAction::NormalMove || !Path.ScoutDelivery || Path.ArrivalMethods ||
            !Path.HasPlacementContext() || !Path.SupportsWaypoints() || Path.Members.Num() != 5 || Unit.Num() != 5)
        { return false; }
        // The editor follows the model map. Join back to the original
        // deployment by issued identity, independently of presentation order.
        for (const auto& Member : Path.Members)
        {
            const auto* Deployed = Unit.FindByPredicate([&](const auto& Item) { return Same(Item.ModelId, Member.ModelId); });
            const auto* Model = View.Models.FindByPredicate([&](const auto& Item) { return Same(Item.Id, Member.ModelId); });
            if (!Model || !Deployed || !Same(Model->OwnerPlayerId, Path.PlayerId) ||
                Member.Rectangle || Member.Ellipse || Member.RadiusInches != Deployed->RadiusInches ||
                Member.PlacedPoseDigest.IsEmpty() || Model->PositionInches != FVector(Member.StartInches, 0) ||
                Member.StartFacingDegrees != (bForB ? 180.0 : 0.0) || Model->FacingDegrees != Member.StartFacingDegrees) { return false; }
        }
        return true;
    }

    bool MatchesArrivalEditor(const FLiveCoreState& View) const
    {
        if (!bBothFixed || View.DecisionPresentation != Presentation::Deployment || !View.Deployment ||
            View.FixedMovementOffer || !View.Options.IsEmpty() || !Same(View.RequestType, TEXT("submit_placement_proposal")) ||
            !View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive)) { return false; }
        const auto& Current = *View.Deployment;
        return Current.IsStrategicReserves() && !Current.ArrivalMethods && !Current.RapidPlacement &&
            Current.ScoutDelivery && Current.HasPlacementContext() && !Current.SupportsWaypoints() &&
            Current.Revision == View.ProjectionRevision && Same(Current.RequestId, View.RequestId) &&
            Same(Current.SessionId, View.SessionId) && Same(TEXT("session-") + Current.GameId, View.SessionId) &&
            Same(Current.ArmyId, TEXT("army-alpha")) && Same(Current.PlayerId, A) && Same(Current.UnitId, MoveVehicle) &&
            Current.Members.Num() == 1 && Same(Current.Members[0].ModelId, VehicleModel) && Current.Members[0].HasSupport();
    }

    bool MatchesSurvivors(const FLiveCoreState& View, const TCHAR* Expected = MoveScoutsB) const
    {
        const bool bAlpha = Same(Expected, MoveScouts);
        const auto& Members = bAlpha ? Scouts : ScoutsB;
        const auto& Missing = bAlpha ? View.OpeningDestroyedAlphaScoutIds : View.OpeningDestroyedScoutIds;
        const int32 Living = Members.Num() - Missing.Num();
        const int32 Option = View.Options.IndexOfByPredicate([&](const auto& Item) { return Same(Item.Id, Expected); });
        if (Option == INDEX_NONE || (!bAlpha && Option != 0)) { return false; }
        const auto& Row = View.Options[Option];
        const auto Focused = Warhammer::LiveCore::FocusMembers(View, Option);
        if (Members.Num() != 5 || Living < 1 || (Living < 3) != bBraveryDeclined ||
            !Same(Row.Label, TEXT("CORE Intercessor-like Infantry")) || !Row.OfferedUnit ||
            Row.OfferedUnit->bRemainingCombat || Row.OfferedUnit->Location != ELiveCoreUnitLocation::Battlefield ||
            Row.OfferedUnit->ModelIds.Num() != Living || Focused.Num() != Living) { return false; }
        for (const auto& Member : Members)
        {
            const auto MatchesId = [&](const FString& Id) { return Same(Id, Member.ModelId); };
            const bool bLost = Missing.ContainsByPredicate(MatchesId);
            if (Row.OfferedUnit->ModelIds.ContainsByPredicate(MatchesId) == bLost) { return false; }
        }
        for (int32 I = 0; I < View.Models.Num(); ++I)
        {
            const bool bMember = Same(View.Models[I].PlacedUnitId, Expected);
            const int32 Focus = Warhammer::LiveCore::FocusForModel(View, I);
            if (Focused.Contains(I) != bMember || (Focus == Option) != bMember ||
                (!bMember && (!bAlpha || View.Options.Num() == 1) && Focus != INDEX_NONE)) { return false; }
        }
        return true;
    }

    bool MatchesUnit(const FLiveCoreOption& Row, const TCHAR* Expected) const
    {
        if (!Same(Row.Id, Expected) || !Row.OfferedUnit || Row.OfferedUnit->bRemainingCombat) { return false; }
        const auto& Unit = *Row.OfferedUnit;
        if (Same(Row.Id, MoveVehicle))
        {
            return Same(Row.Label, TEXT("CORE Vehicle Monster")) &&
                Unit.Location == (PlacedRound ? ELiveCoreUnitLocation::Battlefield : ELiveCoreUnitLocation::Reserve) &&
                Unit.ModelIds.Num() == 1 && Same(Unit.ModelIds[0], VehicleModel);
        }
        const bool bScout = Same(Row.Id, MoveScouts) || Same(Row.Id, MoveScoutsB);
        const auto& Group = Same(Row.Id, MoveScoutsB) ? ScoutsB : bScout ? Scouts : DeepStrike;
        if (!Same(Row.Label, bScout ? TEXT("CORE Intercessor-like Infantry") : TEXT("CORE Deep Strike Unit")) ||
            Unit.Location != ELiveCoreUnitLocation::Battlefield || Group.Num() != (bScout ? 5 : 3) ||
            Unit.ModelIds.Num() != Group.Num()) { return false; }
        for (const auto& Member : Group)
        {
            if (!Unit.ModelIds.ContainsByPredicate([&](const FString& Id) { return Same(Id, Member.ModelId); }))
            { return false; }
        }
        return true;
    }

    bool MatchesOpeningUnits(const FLiveCoreState& View, EView Stage) const
    {
        // Core keeps its original row order after each activation, including
        // the unplaced vehicle. Only the remaining deployed models can focus.
        int32 Index = 0;
        for (const TCHAR* Unit : {MoveDeep, MoveScouts, MoveVehicle})
        {
            if ((Stage != EView::MovementUnit && Same(Unit, Order.First)) ||
                (Stage == EView::LastUnit && Same(Unit, Order.Second))) { continue; }
            const int32 Placed = Same(Unit, MoveScouts) ? 5 : Same(Unit, MoveDeep) ? 3 : 0;
            if (!View.Options.IsValidIndex(Index) || !MatchesUnit(View.Options[Index], Unit) ||
                Warhammer::LiveCore::FocusMembers(View, Index).Num() != Placed) { return false; }
            ++Index;
        }
        if (Index != View.Options.Num()) { return false; }
        for (int32 I = 0; I < View.Models.Num(); ++I)
        {
            const auto& Model = View.Models[I];
            const int32 Expected = View.Options.IndexOfByPredicate([&](const FLiveCoreOption& Row)
            { return Same(Row.Id, Model.PlacedUnitId); });
            if (Warhammer::LiveCore::FocusForModel(View, I) != Expected) { return false; }
        }
        return true;
    }
};

// The current delivery determines the next explicit test action. Compare
// public titles across viewers, never their request IDs or revisions.
struct FTacticalCommand
{
    static constexpr int32 MaxChoices = 12; // Includes both free declines.
    int32 Submitted = 0, ExtraHandoffs = 0;
    Presentation WaitingFor = Presentation::Unavailable;
    Presentation First = Presentation::Unavailable;
    TArray<FString> Titles;
    TSet<FString> UsedOptions, Objectives, Guards;
    FString Choice, Objective, Guard;
    bool bSawA = false, bSawB = false;
    bool bOrders = false, bReplacement = false, bBeacon = false, bTempting = false;
    bool bAfterKeep = false;

    bool MatchesCards(const FLiveCoreState& View, bool bOwnerA)
    {
        const auto& Cards = View.TacticalCards;
        const TCHAR* Owner = bOwnerA ? A : B;
        if (!Same(View.OpeningTacticalOwner, Owner) || Cards.Num() != 2 || Same(Cards[0], Cards[1]) ||
            !Same(View.OpeningTacticalSummary(), FString::Printf(TEXT("Player %s's active Tactical missions\n%s\n%s"),
                bOwnerA ? TEXT("A") : TEXT("B"), *Cards[0], *Cards[1]))) { return false; }
        if (!Titles.IsEmpty() && Same(Cards[0], Titles[0]) && Same(Cards[1], Titles[1])) { return true; }
        if (bReplacement || bSawA || bSawB || !Same(View.ViewerPlayerId, Owner) || View.AcceptedActionCount != 1)
        { return false; }

        // Core alone shuffles Defend Stronghold. It can still be waiting
        // behind a Keep, then disappear before the next delivery.
        if (!Titles.IsEmpty())
        {
            const FString Mandatory = TEXT("Defend Stronghold");
            if (!bAfterKeep || !Titles.Contains(Mandatory) || Cards.Contains(Mandatory) ||
                !Cards.Contains(Same(Titles[0], Mandatory) ? Titles[1] : Titles[0])) { return false; }
        }
        if (!KnownTacticalTitle(Cards[0]) || !KnownTacticalTitle(Cards[1])) { return false; }
        Titles = Cards;
        return true;
    }

    bool MatchesOptions(const FLiveCoreState& View, const FString& Title, bool bOwnerA)
    {
        const auto& Rows = View.Options;
        if (View.DecisionPresentation != Presentation::FiniteOptions || !View.OpeningKeepOffer ||
            !View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) || Rows.IsEmpty())
        { return false; }
        const auto Row = [&](int32 Index, const FString& Id, const FString& Label, const FString& Display)
        {
            return Rows.IsValidIndex(Index) && Same(Rows[Index].Id, Id) && Same(Rows[Index].Label, Label) &&
                View.HasAvailableOption(Id) && Same(View.FiniteOptionLabel(Index), Display);
        };

        FString NextObjective, NextGuard;
        const auto& Type = View.RequestType;
        if (Same(Type, TEXT("use_stratagem")))
        {
            if (!Same(Title, TEXT("New Orders")) || Rows.Num() != 1 ||
                !Row(0, TEXT("decline_stratagem_window"), TEXT("Decline Stratagem Window"), TEXT("Decline New Orders (free)")))
            { return false; }
        }
        else if (Same(Type, TEXT("replace_tactical_secondary_mission")))
        {
            if (!Same(Title, TEXT("Tactical replacement")) || Rows.Num() != 1 ||
                !Row(0, TEXT("decline_tactical_secondary_replacement"), TEXT("Decline tactical secondary replacement"),
                    TEXT("Decline replacement (free)"))) { return false; }
        }
        else if (Same(Type, TEXT("resolve_tactical_secondary_when_drawn")))
        {
            if (!Same(Title, TEXT("When Drawn")) || Rows.Num() != 1 ||
                !Titles.ContainsByPredicate([&](const FString& Card)
                {
                    const auto Id = Card.ToLower().Replace(TEXT("'"), TEXT("")).Replace(TEXT(" "), TEXT("-"));
                    return Row(0, TEXT("keep:") + Id, TEXT("Keep ") + Id, TEXT("Keep ") + Card);
                })) { return false; }
        }
        else if (Same(Type, TEXT("select_tempting_target_objective")))
        {
            if (bTempting || !Same(Title, TEXT("A Tempting Target")) || !Titles.Contains(Title) || Rows.Num() != 4)
            { return false; }
            TSet<FString> Targets;
            for (int32 Index = 0; Index < Rows.Num(); ++Index)
            {
                const FString Target = Rows[Index].Id.RightChop(FCString::Strlen(TEXT("tempting:")));
                const FString Label = TEXT("Select ") + Target;
                if (!Row(Index, TEXT("tempting:") + Target, Label, Label) || Targets.Contains(Target) ||
                    !View.Objectives.ContainsByPredicate([&](const auto& Item)
                    { return Same(Item.Id, Target) && (Same(Item.Role, TEXT("central")) || Same(Item.Role, TEXT("expansion"))); }))
                { return false; }
                Targets.Add(Target);
            }
        }
        else
        {
            const bool bBurden = Same(Type, TEXT("select_burden_of_trust_guard"));
            if (!Titles.Contains(Title)) { return false; }
            if (bBurden)
            {
                NextObjective = Rows.Last().Id.RightChop(FCString::Strlen(TEXT("skip:")));
                const FString Label = TEXT("Skip ") + NextObjective;
                if (!Same(Title, TEXT("Burden of Trust")) || Objectives.Contains(NextObjective) ||
                    !View.Objectives.ContainsByPredicate([&](const auto& Item) { return Same(Item.Id, NextObjective); }) ||
                    !Row(Rows.Num() - 1, TEXT("skip:") + NextObjective, Label, Label)) { return false; }
            }
            else if (bBeacon || !Same(Type, TEXT("select_beacon_unit")) || !Same(Title, TEXT("Beacon"))) { return false; }

            // Issued guards precede Skip. Choose the first available unit,
            // or the sole Skip row once all guards are assigned.
            int32 Index = 0;
            const auto Unit = [&](const FString& Id, const FString& Name)
            {
                if (bBurden && Guards.Contains(Id)) { return true; }
                if (!bBurden) { return Row(Index++, TEXT("beacon:") + Id, TEXT("Beacon ") + Id, TEXT("Beacon ") + Name); }
                if (Index == 0) { NextGuard = Id; }
                const FString GuardLabel = TEXT("Guard ") + NextObjective + TEXT(" with ");
                return Row(Index++, TEXT("guard:") + NextObjective + TEXT(":") + Id, GuardLabel + Id, GuardLabel + Name);
            };
            if ((bOwnerA && !Unit(MoveDeep, TEXT("Deep Strike"))) ||
                !Unit(bOwnerA ? MoveScouts : TEXT("army-beta:scout-redeploy-unit"), TEXT("Scouts")) ||
                Rows.Num() != Index + (bBurden ? 1 : 0)) { return false; }
        }
        // Bind to an actual row again on every refresh and handback.
        if (UsedOptions.Contains(Rows[0].Id) || (!Choice.IsEmpty() && !Same(Choice, Rows[0].Id)))
        { return false; }
        Choice = Rows[0].Id;
        Objective = NextObjective;
        Guard = NextGuard;
        return true;
    }

    bool Matches(const FLiveCoreState& View, const TOptional<FLiveCoreActionPrompt>& Setup, bool bOwnerA)
    {
        if (View.Objectives.Num() != 6 || !MatchesCards(View, bOwnerA)) { return false; }
        const bool bActor = View.OpeningKeepOffer.IsValid();
        const bool bA = Same(View.ViewerPlayerId, A);
        if (bA) { bSawA = true; } else { bSawB = true; }
        // After A's last decline, MatchesBattle verifies the different
        // presentations, including A's path editor without a setup prompt.
        // Both viewers must retain the resolved pair at every step.
        if (bOwnerA && bReplacement)
        { return bOrders && !bActor && WaitingFor == Presentation::Unavailable; }
        if (!Setup) { return false; }
        const auto& Prompt = *Setup;
        const Presentation Kind = !bActor ? View.DecisionPresentation :
            Same(View.RequestType, TEXT("select_tempting_target_objective")) ? Presentation::OpeningTemptingTarget :
            Same(View.RequestType, TEXT("use_stratagem")) ? Presentation::OpeningNewOrders :
            Same(View.RequestType, TEXT("replace_tactical_secondary_mission")) ? Presentation::OpeningReplacement :
            Presentation::OpeningHiddenChoice;
        if (WaitingFor != Presentation::Unavailable && Kind != WaitingFor) { return false; }
        WaitingFor = Kind;
        if (Submitted == 0) { First = Kind; }

        if (bReplacement)
        {
            return Kind == Presentation::OpeningCommandComplete && NoChoice(View) && Same(Prompt.Title, TEXT("Command complete")) &&
                Same(Prompt.Detail, TEXT("The Core 49.5.0 preview ends here. The first Movement choice remains unanswered."));
        }
        const bool bOwnsTurn = bA == bOwnerA;
        if (bOrders != (Kind == Presentation::OpeningReplacement) ||
            bActor != (Kind == Presentation::OpeningTemptingTarget ? !bOwnsTurn : bOwnsTurn)) { return false; }
        if (Kind == Presentation::OpeningNewOrders &&
            (Titles.Contains(TEXT("Defend Stronghold")) || Titles.Contains(TEXT("Beacon")) != bBeacon ||
                Titles.Contains(TEXT("A Tempting Target")) != bTempting ||
                Objectives.Num() != (Titles.Contains(TEXT("Burden of Trust")) ? View.Objectives.Num() : 0))) { return false; }
        if (bActor) { return MatchesOptions(View, Prompt.Title, bOwnerA); }
        if (!NoChoice(View)) { return false; }
        if (Kind == Presentation::OpeningHiddenChoice)
        {
            return !View.BattleTurn && Same(Prompt.Title, TEXT("Tactical missions drawn")) &&
                Same(Prompt.Detail, TEXT("Hand off to the other player for a private choice."));
        }
        return (Kind == Presentation::OpeningTemptingTarget && Same(Prompt.Title, TEXT("A Tempting Target"))) ||
            (Kind == Presentation::OpeningNewOrders && Same(Prompt.Title, TEXT("New Orders"))) ||
            (Kind == Presentation::OpeningReplacement && Same(Prompt.Title, TEXT("Tactical replacement")));
    }

    bool Advance(const FLiveCoreState& View)
    {
        if (!bSawA || !bSawB || Submitted >= MaxChoices || Choice.IsEmpty() ||
            !View.OpeningKeepOffer || !View.HasAvailableOption(Choice) || !NoReceipt(View)) { return false; }
        bAfterKeep = Same(View.RequestType, TEXT("resolve_tactical_secondary_when_drawn"));
        bBeacon |= Same(View.RequestType, TEXT("select_beacon_unit"));
        bTempting |= WaitingFor == Presentation::OpeningTemptingTarget;
        bOrders |= WaitingFor == Presentation::OpeningNewOrders;
        bReplacement |= WaitingFor == Presentation::OpeningReplacement;
        if (!Objective.IsEmpty()) { Objectives.Add(Objective); }
        if (!Guard.IsEmpty()) { Guards.Add(Guard); }
        UsedOptions.Add(Choice);
        Choice.Reset();
        WaitingFor = Presentation::Unavailable;
        bSawA = bSawB = false;
        ++Submitted;
        return true;
    }
};

// A single remaining rifle has no group request. Its first hit is still
// B's decision, even when the face matches an earlier roll.
enum class EReturnPrompt { None, Hit, Wound, Save, Allocation, Groups, Automatic, Replacement, Complete };

EReturnPrompt ReturnPrompt(const FLiveCoreState& View)
{
    switch (View.DecisionPresentation)
    {
    case Presentation::FiniteOptions:
        if (View.HasOpeningReturnGroups()) { return EReturnPrompt::Groups; }
        if (Same(View.RequestType, AllocateModel)) { return EReturnPrompt::Allocation; }
        if (!Same(View.RequestType, TEXT("use_stratagem"))) { return EReturnPrompt::None; }
        if (View.OpeningScoutHit)
        { return View.OpeningScoutGroupCount == 1 ? EReturnPrompt::Automatic : EReturnPrompt::Hit; }
        if (View.OpeningScoutWound) { return EReturnPrompt::Wound; }
        return View.OpeningScoutSave ? EReturnPrompt::Save : EReturnPrompt::None;
    case Presentation::ReturnHitPending:
        return View.OpeningScoutGroupCount == 1 ? EReturnPrompt::Automatic : EReturnPrompt::Hit;
    case Presentation::ScoutWoundPending: return EReturnPrompt::Wound;
    case Presentation::ScoutArmourPending: return EReturnPrompt::Save;
    case Presentation::ScoutAllocationPending: return EReturnPrompt::Allocation;
    case Presentation::ReturnGroupsPending: return EReturnPrompt::Groups;
    case Presentation::ScoutTargetReplacementPending: return EReturnPrompt::Replacement;
    case Presentation::ScoutReturnComplete: return EReturnPrompt::Complete;
    default: return EReturnPrompt::None;
    }
}

// Match the public prompt Core actually issued. The test never chooses an
// outcome from the rolls, wounds or a local coherency calculation.
struct FAfterScoutEnd
{
    const TCHAR* Marker;
    const TCHAR* Phase;
    const TCHAR* Title;
    const TCHAR* Detail;
    int32 Round;
    const TCHAR* Turn;
    const TCHAR* Actor;
    int32 CommandPoints;
    bool bReadOnlyMovement = false;

    // B's stationary and recovery routes both start from this issued unit choice.
    bool StartsMovementB() const { return !bReadOnlyMovement && Same(Turn, B) && Same(Phase, TEXT("battle / movement")); }
    bool CoherencyB() const { return Same(Actor, B) && Same(Phase, TEXT("battle / fight")); }
    bool BraveryB() const { return Same(Actor, B) && Same(Phase, TEXT("battle / command")); }

    static const FAfterScoutEnd* Read(const FLiveCoreState& View, EView Current, bool bPartial)
    {
        static constexpr FAfterScoutEnd MovementB{TEXT("movement-b-unanswered"), TEXT("battle / movement"),
            nullptr, nullptr, 1, B, B, 2};
        static constexpr FAfterScoutEnd ReadOnlyMovementB{TEXT("movement-b-unanswered"), TEXT("battle / movement"),
            TEXT("Movement"), TEXT("Player B's round one Movement choice is unanswered."), 1, B, B, 2, true};
        static constexpr FAfterScoutEnd Bravery{TEXT("insane-bravery-unanswered"), TEXT("battle / command"),
            TEXT("Insane Bravery"), TEXT("Player B's Insane Bravery decision is unanswered."), 1, B, B, 2};
        static constexpr FAfterScoutEnd Coherency{TEXT("coherency-casualty-unanswered"), TEXT("battle / fight"),
            TEXT("Unit coherency"), TEXT("Player B's coherency casualty choice is unanswered."), 1, A, B, 1};
        static constexpr FAfterScoutEnd MovementA{TEXT("movement-a-unanswered"), TEXT("battle / movement"),
            TEXT("Movement"), TEXT("Player A's round two Movement choice is unanswered."), 2, A, A, 3};
        static constexpr FAfterScoutEnd HeldFireB{TEXT("movement-a-unanswered"), TEXT("battle / movement"),
            TEXT("Movement"), TEXT("Player B's Scouts held fire. Player A's round two Movement choice is unanswered."), 2, A, A, 3};
        static constexpr FAfterScoutEnd BraveryA{TEXT("insane-bravery-a-unanswered"), TEXT("battle / command"),
            TEXT("Insane Bravery"), TEXT("Player A's Insane Bravery decision is unanswered."), 2, A, A, 3};
        static constexpr FAfterScoutEnd CoherencyA{TEXT("coherency-casualty-a-unanswered"), TEXT("battle / fight"),
            TEXT("Unit coherency"), TEXT("Player A's coherency casualty choice is unanswered."), 1, B, A, 2};
        static constexpr FAfterScoutEnd DeclarationB{TEXT("declaration-b-unanswered"), TEXT("battle / shooting"),
            TEXT("Scout targets"), TEXT("Player B's target declaration is unanswered."), 1, B, B, 2};
        static constexpr FAfterScoutEnd GroupsB{TEXT("weapon-group-b-unanswered"), TEXT("battle / shooting"),
            TEXT("Scout rifle groups"), nullptr, 1, B, B, 2};
        static constexpr FAfterScoutEnd HitB{TEXT("first-hit-reroll-b-unanswered"), TEXT("battle / shooting"),
            TEXT("Scout hit rolls"), TEXT("Player B's first hit roll is unanswered."), 1, B, B, 2};
        static constexpr FAfterScoutEnd WoundB{TEXT("wound-b"), TEXT("battle / shooting"),
            TEXT("Scout wound rolls"), nullptr, 1, B, B, 2};
        static constexpr FAfterScoutEnd ArmourA{TEXT("armour-a"), TEXT("battle / shooting"),
            TEXT("Scout armour save"), nullptr, 1, B, A, 2};
        static constexpr FAfterScoutEnd AllocationA{TEXT("allocation-a"), TEXT("battle / shooting"),
            TEXT("Scout damage allocation"), nullptr, 1, B, A, 2};
        static constexpr FAfterScoutEnd AutomaticB{TEXT("automatic-hit-reroll-b-unanswered"), TEXT("battle / shooting"),
            TEXT("Scout hit rolls"), nullptr, 1, B, B, 2};
        static constexpr FAfterScoutEnd ReplacementB{TEXT("target-replacement-b-unanswered"), TEXT("battle / shooting"),
            TEXT("Scout target replacement"), nullptr, 1, B, B, 2};
        static constexpr FAfterScoutEnd RoundTwoB{TEXT("movement-b-unanswered"), TEXT("battle / movement"),
            nullptr, nullptr, 2, B, B, 4};
        const int32 Lost = View.OpeningDestroyedScoutIds.Num();
        if (bPartial)
        {
            // Even a valid first Movement or cleanup request has no continuation on this route.
            if (Current != EView::AfterScoutEnd || !NoChoice(View) || !NoReactionControls(View) ||
                View.OpeningButtonOffer() || View.InsaneBravery || View.HasOpeningScoutMovement()) { return nullptr; }
            switch (View.DecisionPresentation)
            {
            case Presentation::ScoutMovementPending:
                return Lost <= 2 ? &ReadOnlyMovementB : Lost == 5 ? &MovementA : nullptr;
            case Presentation::ScoutBraveryPending: return Lost == 3 || Lost == 4 ? &Bravery : nullptr;
            case Presentation::ScoutCoherencyPending: return Lost > 0 && Lost <= 3 ? &Coherency : nullptr;
            default: return nullptr;
            }
        }
        const bool bMovementB = Same(View.Phase, MovementB.Phase) && (Same(View.ViewerPlayerId, A) ?
            View.DecisionPresentation == Presentation::OtherActor :
            View.DecisionPresentation == Presentation::FiniteOptions && View.HasOpeningScoutMovement() &&
                Same(View.RequestType, TEXT("select_movement_unit")));
        if (Current == EView::AfterBravery)
        {
            return (Lost == 3 || Lost == 4) && View.OpeningScoutsBattleShocked.IsSet() && bMovementB ?
                &MovementB : nullptr;
        }
        if (CoherencyStage(Current) && View.InsaneBravery)
        {
            return (Lost == 3 || Lost == 4) && Same(View.ViewerPlayerId, B) &&
                View.DecisionPresentation == Presentation::InsaneBravery ? &Bravery : nullptr;
        }
        if (CoherencyStage(Current) && View.ScoutCoherencyOffer)
        {
            return Lost >= (Current == EView::AfterCoherency ? 2 : 1) && Lost <= 3 && Same(View.ViewerPlayerId, B) &&
                Same(View.RequestType, RemoveScout) && View.DecisionPresentation == Presentation::FiniteOptions ?
                &Coherency : nullptr;
        }
        if (Current == EView::AfterCoherency)
        {
            // B alone may select the three survivors if Command ended without a test.
            if (bMovementB && Lost == 2) { return &MovementB; }
            switch (View.DecisionPresentation)
            {
            case Presentation::ScoutCoherencyPending:
                return Same(View.ViewerPlayerId, A) && (Lost == 2 || Lost == 3) ? &Coherency : nullptr;
            case Presentation::ScoutBraveryPending: return Lost == 3 || Lost == 4 ? &Bravery : nullptr;
            default: return nullptr;
            }
        }
        if (Current == EView::ReturnGroups)
        {
            return Lost <= 2 && (Same(View.ViewerPlayerId, A) ?
                View.DecisionPresentation == Presentation::ReturnGroupsPending :
                View.DecisionPresentation == Presentation::FiniteOptions && View.HasOpeningReturnGroups()) ? &GroupsB : nullptr;
        }
        if (Current == EView::ReturnRifle)
        {
            if (Lost > 2) { return nullptr; }
            switch (ReturnPrompt(View))
            {
            case EReturnPrompt::Hit: return &HitB;
            case EReturnPrompt::Wound: return &WoundB;
            case EReturnPrompt::Save: return &ArmourA;
            case EReturnPrompt::Allocation: return &AllocationA;
            case EReturnPrompt::Groups: return &GroupsB;
            case EReturnPrompt::Automatic: return &AutomaticB;
            case EReturnPrompt::Replacement: return &ReplacementB;
            case EReturnPrompt::Complete:
            {
                const int32 LostA = View.OpeningDestroyedAlphaScoutIds.Num();
                if (Same(View.Phase, MovementA.Phase)) { return &MovementA; }
                if (Same(View.Phase, BraveryA.Phase)) { return LostA == 3 || LostA == 4 ? &BraveryA : nullptr; }
                return Same(View.Phase, CoherencyA.Phase) && LostA > 0 && LostA <= 3 ? &CoherencyA : nullptr;
            }
            default: return nullptr;
            }
        }
        if (Current == EView::AfterReturnHold)
        {
            // A no-target activation reaches the same phase without a declaration or a hold.
            return Lost <= 2 && View.DecisionPresentation == Presentation::ScoutMovementPending &&
                Same(View.OpeningScoutPrompt, HeldFireB.Detail) ? &HeldFireB : nullptr;
        }
        if (Current == EView::AfterReturn)
        {
            if (Lost > 2) { return nullptr; }
            if (View.DecisionPresentation == Presentation::ReturnDeclarationPending ||
                (View.DecisionPresentation == Presentation::Shooting && Same(View.ViewerPlayerId, B))) { return &DeclarationB; }
            // Require an actual read-only Movement request. An absent target list is insufficient.
            return View.DecisionPresentation == Presentation::ScoutMovementPending ? &MovementA : nullptr;
        }
        if (Current == EView::RoundTwoMovementB)
        {
            return Lost <= 2 && Same(View.Phase, RoundTwoB.Phase) &&
                (Same(View.ViewerPlayerId, A) ? View.DecisionPresentation == Presentation::OtherActor :
                    View.HasOpeningScoutMovement() && Same(View.RequestType, TEXT("select_movement_unit"))) ? &RoundTwoB : nullptr;
        }
        // A wipe can reach round two directly and remains read-only. After B's
        // own Shooting answer the new offer must retain three to five survivors.
        if (Current == EView::RoundTwo)
        {
            return Lost <= 2 && Same(View.Phase, MovementA.Phase) &&
                (Same(View.ViewerPlayerId, B) ? View.DecisionPresentation == Presentation::OtherActor :
                    View.HasOpeningScoutMovement() && Same(View.RequestType, TEXT("select_movement_unit"))) ? &MovementA : nullptr;
        }
        switch (View.DecisionPresentation)
        {
        case Presentation::ScoutMovementPending: return Lost == 5 ? &MovementA : nullptr;
        case Presentation::OtherActor:
        case Presentation::FiniteOptions:
            return Lost <= 2 && bMovementB ? &MovementB : nullptr;
        case Presentation::ScoutBraveryPending: return Lost == 3 || Lost == 4 ? &Bravery : nullptr;
        case Presentation::ScoutCoherencyPending: return Lost > 0 && Lost <= 3 ? &Coherency : nullptr;
        default: return nullptr;
        }
    }
};

bool DeepOnly(const FLiveCoreState& View)
{
    return View.DecisionPresentation == Presentation::DeepShooterPending ||
        (Same(View.RequestType, TEXT("select_shooting_unit")) &&
            (View.Options.Num() == 1 || (View.Options.Num() == 2 && Same(View.Options[0].Id, MoveDeep))) &&
            Same(View.Options.Last().Id, EndShooting) && View.Options.Last().SkippedShootingUnitIds.Num() == 1 &&
            Same(View.Options.Last().SkippedShootingUnitIds[0], MoveDeep));
}

// Replay only the observed damage, never roll thresholds. A previously
// wounded or lone defender may take a save without a player decision.
bool MatchesScoutDamage(TArray<int32> Expected, const TArray<int32>& Health,
    const TArray<FLiveCoreDeploymentMember>& Members, const TArray<FString>& Chosen,
    int32 Saves, bool bAwaiting, int32& Last, bool bFirstChoiceUnhurt = false)
{
    if (Expected.Num() != 5 || Health.Num() != 5 || Members.Num() != 5) { return false; }
    // The batch of saves must finish before allocation starts.
    int32 ToWalk = Saves;
    const int32 Wounded = Expected.IndexOfByKey(1);
    if (ToWalk && Wounded != INDEX_NONE)
    {
        // Core walks the lowest save first. If the wounded Scout falls,
        // the second die can go to another model, even without an offer.
        if (Health[Wounded] > 1) { return false; }
        Expected[Wounded] = Health[Wounded];
        ToWalk = Health[Wounded] == 0 ? ToWalk - 1 : 0;
    }
    if (ToWalk)
    {
        // A lone healthy Scout receives the entire remaining batch.
        int32 Healthy = 0, Survivor = INDEX_NONE;
        for (int32 Row = 0; Row < Expected.Num(); ++Row)
        {
            if (Expected[Row] == 2) { ++Healthy; Survivor = Row; }
        }
        if (Healthy == 1)
        {
            if (Health[Survivor] < 2 - ToWalk) { return false; }
            Expected[Survivor] = Health[Survivor];
            ToWalk = 0;
        }
    }
    const int32 Choices = Chosen.Num();
    if (Choices > ToWalk) { return false; }
    // Two distinct allocation requests may name the same model. Only the
    // second die can change its health if the first choice left it unhurt.
    if (Choices == 2 && Same(Chosen[0], Chosen[1]))
    {
        if (!bFirstChoiceUnhurt || ToWalk != 2 || bAwaiting) { return false; }
        Last = Members.IndexOfByPredicate([&](const auto& Member) { return Same(Member.ModelId, Chosen[0]); });
        if (Last == INDEX_NONE || Expected[Last] != 2 || Health[Last] < 1 || Health[Last] > 2) { return false; }
        Expected[Last] = Health[Last];
        return Expected == Health;
    }
    bool bNeedsChoice = ToWalk > 0;
    Last = INDEX_NONE;
    for (const auto& Choice : Chosen)
    {
        const int32 Row = Members.IndexOfByPredicate([&](const auto& Member) { return Same(Member.ModelId, Choice); });
        if (!bNeedsChoice || Row == INDEX_NONE || Expected[Row] != 2 || Row == Last ||
            (ToWalk == 1 && Health[Row] == 0)) { return false; }
        Expected[Row] = Health[Row];
        Last = Row;
        // If wounded, the selected Scout takes the next die automatically.
        --ToWalk;
        bNeedsChoice = ToWalk > 0 && Health[Row] == 2;
    }
    return bNeedsChoice == bAwaiting && Expected == Health;
}

// This is separate from A's completed volley. Count only issued responses,
// never deduce a success, target eligibility or cover from a face or a pose.
struct FReturnRifle
{
    struct FDie
    {
        int32 Attack = 0;
        int32 Face = 0;
    };

    EReturnPrompt Next = EReturnPrompt::None;
    int32 Hits = 0;
    TArray<int32> Wounds;
    TArray<FDie> Saves;
    TArray<FString> Defenders, Chosen;
    TArray<int32> Before = {2, 2, 2, 2, 2};
    TArray<int32> Health;
    TArray<FString> Selected, CurrentOrder;
    FScoutTotals Earlier;
    TOptional<bool> ReplacementDeep;
    FDie Pending;
    int32 ActorReads = 0, ObserverReads = 0;
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> Offers;

    int32 HitsKept() const { return 2 * Earlier.Rifles + Hits; }
    int32 WoundsKept() const { return Earlier.Wounds + Wounds.Num(); }
    int32 SavesKept() const { return Earlier.Saves + Saves.Num(); }
    int32 Allocations() const { return Earlier.Allocations + Chosen.Num(); }
    int32 Defended() const { return Earlier.Defended + (Saves.IsEmpty() ? 0 : 1); }
    int32 ByA() const { return SavesKept() + Allocations(); }
    int32 ByB() const { return Selected.Num() + HitsKept() + WoundsKept(); }
    int32 Answers() const { return ByA() + ByB(); }
    int32 RollOffers() const { return 4 * (Answers() - Selected.Num()); }
    // Each earlier rifle with saves required a handoff to A and back to B.
    // On completion the unanswered request belongs to A, even after no saves.
    int32 Changes(bool bAtA) const { return 2 * Earlier.Defended + (bAtA ? 1 : Saves.IsEmpty() ? 0 : 2); }
    bool Terminal() const { return Next == EReturnPrompt::Replacement || Next == EReturnPrompt::Complete; }
    // An automatic first hit starts the only rifle or follows a manually chosen rifle.
    bool StartsLast() const { return Next == EReturnPrompt::Automatic && !Selected.IsEmpty(); }
    bool Done() const { return Next == EReturnPrompt::Groups || StartsLast() || Terminal(); }

    bool CheckHealth(const FLiveCoreState& View, const TArray<int32>& Current,
        const TArray<FLiveCoreDeploymentMember>& Members)
    {
        if (!Health.IsEmpty() && Current != Health) { return false; }
        const auto Kind = ReturnPrompt(View);
        int32 Last = INDEX_NONE;
        if (!MatchesScoutDamage(Before, Current, Members, Chosen, Kind == EReturnPrompt::Save ? 0 : Saves.Num(),
            Kind == EReturnPrompt::Allocation, Last)) { return false; }
        if (Kind == EReturnPrompt::Replacement)
        {
            // Only a newly lost target can interrupt this rifle's successor.
            bool bNewLoss = false;
            for (int32 I = 0; I < Before.Num(); ++I) { bNewLoss |= Before[I] && !Current[I]; }
            if (!bNewLoss) { return false; }
        }
        Health = Current;
        return true;
    }

    FString Damage(const FLiveCoreState& View) const
    {
        FString Detail;
        const auto Append = [&](const TCHAR* Player, const TArray<FString>& Lost, bool bWounded)
        {
            if (Lost.Num() == 1) { Detail += FString::Printf(TEXT(" Player %s's Scout %s was destroyed."), Player, *Lost[0]); }
            else if (Lost.Num()) { Detail += FString::Printf(TEXT(" %d of Player %s's Scouts were destroyed."), Lost.Num(), Player); }
            if (bWounded) { Detail += FString::Printf(TEXT(" One of Player %s's Scouts has 1 of 2 wounds left."), Player); }
        };
        Append(TEXT("B"), View.OpeningDestroyedScoutIds, View.Models.ContainsByPredicate([](const auto& Model)
        { return Same(Model.PlacedUnitId, MoveScoutsB) && Model.Wounds && Model.Wounds->Remaining == 1; }));
        Append(TEXT("A"), View.OpeningDestroyedAlphaScoutIds, Health.Contains(1));
        return Detail;
    }

    bool CheckAllocation(const FLiveCoreState& View)
    {
        const int32 Living = 5 - View.OpeningDestroyedAlphaScoutIds.Num();
        const bool bForcedFirst = Before.Contains(1);
        if (Living < 2 || Health.Contains(1) || View.Options.Num() != Living ||
            (!Defenders.IsEmpty() && Defenders.Num() != Living) || !View.OpeningScoutSave ||
            Saves.IsEmpty() || Chosen.Num() >= Saves.Num() ||
            (bForcedFirst && (Saves.Num() != 2 || !Chosen.IsEmpty()))) { return false; }
        // Keep the original attack on ties. An isolated attack 002 stays 002.
        const int32 First = Saves.Num() == 2 && Saves[1].Face < Saves[0].Face ? 1 : 0;
        const auto& Sorted = Saves[Chosen.IsEmpty() && !bForcedFirst ? First : 1 - First];
        if (Sorted.Attack != View.OpeningScoutAttack || Sorted.Face != *View.OpeningScoutSave) { return false; }
        TArray<FString> Rows;
        for (int32 I = 0; I < View.Options.Num(); ++I)
        {
            const auto& Row = View.Options[I];
            const auto* Model = View.Models.FindByPredicate([&](const auto& Item) { return Same(Item.Id, Row.Id); });
            if (!Model || !Same(Model->OwnerPlayerId, A) || !Same(Model->PlacedUnitId, MoveScouts) ||
                !Model->Wounds || Model->Wounds->Starting != 2 || Model->Wounds->Remaining != 2 ||
                Rows.Contains(Row.Id) || !View.HasAvailableOption(Row.Id) || Row.bRequiresScoutGroup ||
                Row.bRequiresScoutDefence || Row.OfferedUnit || Row.bShowShootingUnitId || !Row.SkippedShootingUnitIds.IsEmpty() ||
                !Same(View.FiniteOptionLabel(I), Row.Label) || !Same(Row.Label, FString::Printf(
                    TEXT("X %.2f   Y %.2f"), Model->PositionInches.X, Model->PositionInches.Y)) ||
                (!Defenders.IsEmpty() && !Same(Defenders[I], Row.Id))) { return false; }
            Rows.Add(Row.Id);
        }
        Defenders = MoveTemp(Rows);
        return true;
    }

    bool Check(const FLiveCoreState& View, int32 Count, const FAfterScoutEnd& PromptForBoth, bool bMovement)
    {
        const auto Kind = bMovement ? EReturnPrompt::Complete : ReturnPrompt(View);
        if (Kind == EReturnPrompt::None || (Next != EReturnPrompt::None && Kind != Next) ||
            Count < 1 || Count > 5 || Health.Num() != 5 ||
            Selected.Num() != Earlier.Rifles + (Count > 1 ? 1 : 0)) { return false; }
        Next = Kind;
        const bool bHit = Kind == EReturnPrompt::Hit;
        const bool bWound = Kind == EReturnPrompt::Wound;
        const bool bSave = Kind == EReturnPrompt::Save;
        const bool bChoose = Kind == EReturnPrompt::Allocation;
        const bool bLast = Kind == EReturnPrompt::Automatic;
        const bool bOnly = Count == 1 && Earlier.Rifles == 0 && Hits == 0;
        const bool bGroup = Kind == EReturnPrompt::Groups;
        const bool bActing = Same(View.ViewerPlayerId, PromptForBoth.Actor);
        const bool bButton = bActing && !Terminal();
        // The two hit requests precede all wounds. Core finishes all saves
        // before issuing allocations. A used pool must never be selectable again.
        if ((bOnly ? !bLast : bHit != (Hits < 2)) || (bWound && (Wounds.Num() == 2 || !Saves.IsEmpty())) ||
            (bSave && (Saves.Num() >= Wounds.Num() || !Chosen.IsEmpty())) ||
            (bGroup && Count < 3) || (bLast && !bOnly && Count != 2) ||
            (Kind == EReturnPrompt::Replacement && (Count < 2 || Saves.IsEmpty())) ||
            (Kind == EReturnPrompt::Complete && Count != 1) ||
            View.OpeningScoutGroupCount != (bLast ? 1 : bGroup ? Count - 1 : 0) ||
            View.WeaponGroups.IsSet() != (bActing && bGroup) || !NoReactionControls(View) ||
            View.FixedShootingOffer.IsValid() != bButton ||
            (View.DecisionPresentation == Presentation::FiniteOptions) != (bButton || (bMovement && bActing)) ||
            View.OpeningScoutHit.IsSet() != (bActing && (bHit || bLast)) ||
            View.OpeningScoutWound.IsSet() != (bActing && bWound) ||
            View.OpeningScoutSave.IsSet() != (bActing && (bSave || bChoose))) { return false; }
        if (bActing) { ++ActorReads; }
        else { ++ObserverReads; }
        if (ActorReads > 4 || ObserverReads > 4) { return false; }
        // MatchesBattle checks the exact issued Movement row and its prompt.
        if (bMovement)
        {
            return View.HasOpeningScoutMovement() == bActing && View.OpeningScoutAttack == 0 &&
                View.OpeningScoutPrompt.IsEmpty() && !View.HasAvailableOption(KeepDie) &&
                !View.HasAvailableOption(TEXT("decline_target_replacement")) && (bActing || NoChoice(View));
        }
        const auto Prompt = View.SetupPrompt(true, true);
        // MatchesBattle also requires the full PlayerHeader. It checks that
        // the turn's request fields agree with these cleared or actionable IDs.
        if (!Prompt || (!bButton && (!NoChoice(View) || View.HasAvailableOption(KeepDie))) ||
            !View.BattleTurn || View.HasAvailableOption(TEXT("decline_target_replacement"))) { return false; }
        if (Done() || bOnly)
        {
            FString Detail;
            const FString Losses = Damage(View);
            if (bGroup)
            {
                Detail = bActing ? FString::Printf(
                    TEXT("Choose one of %d rifles by position in inches. Submit now fires that rifle at Player A's Scouts."), Count - 1) :
                    FString::Printf(TEXT("Player B has %d rifle groups. The weapon group choice is read-only."), Count - 1);
                Detail += Losses;
            }
            else if (bOnly)
            {
                Detail = (bActing ? TEXT("Core selected the only Scout rifle. Submit now keeps this die for free. ")
                    TEXT("Command Re-roll costs 1 CP and is unavailable in this preview.") :
                    TEXT("Core selected the only rifle. Player B's first hit roll is unanswered.")) + Losses;
            }
            else if (bLast)
            {
                Detail = (bActing ? TEXT("Core selected the last Scout rifle. Submit now keeps this die for free. ")
                    TEXT("Command Re-roll costs 1 CP and is unavailable in this preview.") :
                    TEXT("Core selected the last rifle. Player B's first hit roll is unanswered.")) + Losses;
            }
            else if (Kind == EReturnPrompt::Replacement)
            {
                Detail = TEXT("Core interrupted the attack.") + Losses +
                    TEXT(" Player B's target replacement decision is unanswered. This view is read-only.");
                const bool bDeep = Same(Prompt->Detail, Detail + TEXT(" Core offered Deep Strike as a replacement."));
                if (ReplacementDeep && *ReplacementDeep != bDeep) { return false; }
                ReplacementDeep = bDeep;
                if (bDeep) { Detail += TEXT(" Core offered Deep Strike as a replacement."); }
            }
            else { Detail = PromptForBoth.Detail + Losses; }
            if (!Same(Prompt->Detail, Detail) || (!(bLast && bActing) && !Same(View.OpeningScoutPrompt, Detail)))
            { return false; }
            if (bGroup || !bButton) { return View.OpeningScoutAttack == 0; }
        }
        else if (!bActing)
        {
            const int32 Living = 5 - View.OpeningDestroyedAlphaScoutIds.Num();
            const TCHAR* Number = Living == 5 ? TEXT("five") : Living == 4 ? TEXT("four") :
                Living == 3 ? TEXT("three") : TEXT("two");
            const FString Waiting = bHit ? (Hits ? TEXT("Player B's second hit roll is unanswered.") :
                TEXT("Player B's first hit roll is unanswered.")) :
                bWound ? TEXT("Player B's wound roll is unanswered. Hand off to Player B.") :
                bSave ? TEXT("Player A's armour save is unanswered. Hand off to Player A.") :
                FString::Printf(TEXT("Player A has %s Scouts to choose from. This allocation is read-only."), Number);
            return Same(Prompt->Detail, Waiting) && (!bHit || Hits || View.OpeningScoutPrompt.IsEmpty());
        }
        else if (!View.OpeningScoutPrompt.IsEmpty()) { return false; }
        const auto& Face = bSave || bChoose ? View.OpeningScoutSave :
            bWound ? View.OpeningScoutWound : View.OpeningScoutHit;
        const int32 Attack = View.OpeningScoutAttack;
        if (!Face || *Face < 1 || *Face > 6 || Attack < 1 || Attack > 2 ||
            (Pending.Attack && (Pending.Attack != Attack || Pending.Face != *Face))) { return false; }
        Pending = FDie{Attack, *Face};
        if (bLast && Attack != 1) { return false; }
        if (!View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) ||
            View.Options.IsEmpty() || Offers.Contains(View.FixedShootingOffer)) { return false; }
        if (bChoose)
        {
            return Same(Prompt->Detail,
                TEXT("Choose by position in inches. Submit now allocates this armour die to that Scout.")) &&
                CheckAllocation(View);
        }
        const auto& Row = View.Options[0];
        const auto* Label = bHit || bLast ? TEXT("Keep hit die (free)") :
            bWound ? TEXT("Keep wound die (free)") : TEXT("Keep armour die (free)");
        return View.Options.Num() == 1 && Same(Row.Id, KeepDie) && Same(Row.Label, Label) &&
            Same(View.FiniteOptionLabel(0), Label) && View.HasAvailableOption(KeepDie) &&
            !Row.bRequiresScoutGroup && !Row.bRequiresScoutDefence && !Row.OfferedUnit &&
            !Row.bShowShootingUnitId && Row.SkippedShootingUnitIds.IsEmpty() &&
            (bLast || Same(Prompt->Detail, TEXT("Submit now keeps this die for free. ")
                TEXT("Command Re-roll costs 1 CP and is unavailable in this preview."))) &&
            (!bHit || Attack == Hits + 1) &&
            (!bWound || Wounds.IsEmpty() || Attack > Wounds.Last()) &&
            (!bSave || (Wounds.Contains(Attack) && (Saves.IsEmpty() || Attack > Saves.Last().Attack)));
    }

    bool Select(const FString& Option, bool bDeep)
    {
        if (CurrentOrder.Num() < 2 || Selected.Contains(Option) ||
            !Same(Option, bDeep ? CurrentOrder.Last() : CurrentOrder[0])) { return false; }
        Selected.Add(Option);
        CurrentOrder.Reset();
        return true;
    }

    bool Record(const FString& Option, bool bDeep)
    {
        const bool bGroup = Next == EReturnPrompt::Groups;
        if (ActorReads != 4 || Offers.Num() != RollOffers() + (bGroup ? 0 : 4) ||
            (!bGroup && !Pending.Attack) ||
            (!bGroup && Next != EReturnPrompt::Allocation && !Same(Option, KeepDie))) { return false; }
        if (bGroup || StartsLast())
        {
            // Carry the board into the next rifle. The automatic rifle starts
            // with this very first hit answer, without a group command.
            if (Hits != 2 || Health.Num() != 5) { return false; }
            ++Earlier.Rifles;
            Earlier.Wounds += Wounds.Num();
            Earlier.Saves += Saves.Num();
            Earlier.Allocations += Chosen.Num();
            if (!Saves.IsEmpty()) { ++Earlier.Defended; }
            Before = Health;
            Hits = 0;
            Wounds.Reset();
            Saves.Reset();
            Defenders.Reset();
            Chosen.Reset();
        }
        switch (Next)
        {
        case EReturnPrompt::Groups:
            if (!Select(Option, bDeep)) { return false; }
            break;
        case EReturnPrompt::Automatic:
        case EReturnPrompt::Hit: ++Hits; break;
        case EReturnPrompt::Wound: Wounds.Add(Pending.Attack); break;
        case EReturnPrompt::Save:
            Saves.Add(Pending);
            Health.Reset(); // Core can already have assigned a die to a wounded or lone Scout.
            break;
        case EReturnPrompt::Allocation:
            if (Defenders.Num() < 2 || Chosen.Contains(Option) ||
                !Same(Option, bDeep != (Chosen.Num() == 1) ? Defenders.Last() : Defenders[0])) { return false; }
            Chosen.Add(Option);
            Health.Reset();
            break;
        default: return false;
        }
        Next = EReturnPrompt::None;
        Pending = FDie{};
        ActorReads = ObserverReads = 0;
        return true;
    }
};

// Track only successive deliveries to one viewer. Each visible decision advances
// that viewer's revision. Refresh and handback must rebind the unchanged choice.
struct FAfterDeploymentView
{
    EView Stage = EView::RedeployA;
    int64 Revision = -1;
    FString Request;
    TSharedPtr<const FLiveCoreOpeningOffer> Offer;
    TArray<FLiveCoreModel> StartingBoard;
    TSet<FString> MovementRequests, CommandRequests;
    TOptional<FLiveCoreWeaponGroups> FirstGroups;
    TArray<FString> FiredGroups, CurrentOrder;
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> GroupOffers;
    // In the order of B's reviewed placement, including zero for any casualty.
    TArray<int32> BeforeRifle = {2, 2, 2, 2, 2};
    TArray<int32> Health;
    int32 Remaining = 5;
    TOptional<int32> FirstHit, SecondHit, LastRifleHit;
    TOptional<int32> WoundDice[2], SaveDice[2];
    int32 WoundAttacks[2] = {}, SaveAttacks[2] = {};
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> RollOffers;
    // One checkpoint after both hits, then up to two wound and two save answers.
    Presentation NextAfterHits[5] = {Presentation::Unavailable, Presentation::Unavailable,
        Presentation::Unavailable, Presentation::Unavailable, Presentation::Unavailable};
    Presentation NextAfterAllocation[2] = {Presentation::Unavailable, Presentation::Unavailable};
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> AllocationOffers;
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> EndOffers, DeepTypeOffers;
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> CoherencyOffers;
    TArray<TArray<FString>> CoherencyRows;
    TSharedPtr<const FLiveCoreOpeningOffer> ScoutTypeOffer;
    TArray<FString> ReturnTargets;
    const FAfterScoutEnd* EndPrompt = nullptr;
    TArray<FString> AllocationIds;
    TArray<int32> SelectedWounds;
    FString ScoutRoster;
    int32 CommandStep = -1;
    bool bWasHidden = false;
    FString FinalHash;

    bool MatchesFinal(const FLiveCoreState& View)
    {
        const auto& Result = View.FinalResult;
        if (View.DecisionPresentation != Presentation::GameComplete || !Result || !Result->HasPublicOutcome() ||
            !Same(View.Status, TEXT("Game complete. The final board is read-only.")) || !Same(View.Phase, TEXT("complete")) ||
            !Same(View.PlayerHeader(), Same(View.ViewerPlayerId, A) ? TEXT("PLAYER A") : TEXT("PLAYER B")) ||
            !NoChoice(View) || !NoReactionControls(View) || View.BattleTurn || View.SetupPrompt(true, true) ||
            View.HasAvailableOption(Stay) || View.HasAvailableOption(EndShooting) || View.bEndTurnScoring ||
            !Same(Result->SessionId, View.SessionId) || !Same(TEXT("session-") + Result->GameId, View.SessionId) ||
            !Same(Result->ViewerPlayerId, View.ViewerPlayerId) || Result->Revision != View.ProjectionRevision ||
            Result->ProjectionVersion != View.ProjectionVersion || Result->ProjectionHash.IsEmpty() ||
            Result->BattleRound != 5 || !Result->bDraw || Result->WinnerPlayerIds.Num() != 2 ||
            !Result->WinnerPlayerIds.ContainsByPredicate([](const FString& Id) { return Same(Id, A); }) ||
            !Result->WinnerPlayerIds.ContainsByPredicate([](const FString& Id) { return Same(Id, B); }) ||
            Result->RawVictoryA != 0 || Result->RawVictoryB != 0 || Result->VictoryA != 0 || Result->VictoryB != 0 ||
            !Same(Warhammer::LiveCore::PublicPointsSummary(View), TEXT("Draw    /    Final VP    A 0    B 0")) ||
            !Same(Warhammer::LiveCore::FinalResultDetails(View),
                TEXT("Draw    /    Final VP    A 0    B 0\nRound 5    /    A 10 CP    B 10 CP"))) { return false; }
        if (Stage == EView::GameComplete)
        { return Revision == View.ProjectionRevision && Same(FinalHash, Result->ProjectionHash); }
        if (Stage != EView::ShootingB || View.ProjectionRevision <= Revision) { return false; }
        Revision = View.ProjectionRevision;
        FinalHash = Result->ProjectionHash;
        Stage = EView::GameComplete;
        return true;
    }

    void StartRifle()
    {
        // Retain all delivered offer objects and this viewer's previous board.
        // Attack ordinals, dice, allocations and checkpoints restart per rifle.
        --Remaining;
        BeforeRifle = Health;
        CurrentOrder.Reset();
        // Core offers the first hit of an automatic rifle before StartRifle.
        FirstHit = LastRifleHit;
        SecondHit.Reset();
        for (int32 I = 0; I < 2; ++I)
        {
            WoundDice[I].Reset();
            SaveDice[I].Reset();
            WoundAttacks[I] = SaveAttacks[I] = 0;
            NextAfterAllocation[I] = Presentation::Unavailable;
        }
        for (auto& Next : NextAfterHits) { Next = Presentation::Unavailable; }
        AllocationIds.Reset();
        SelectedWounds.Reset();
    }

    bool MatchesScoutGroups(const FLiveCoreState& View, bool bCoherencyBoard)
    {
        const auto& Current = View.WeaponGroups;
        if (Remaining < 2 || (FirstGroups && Remaining != FirstGroups->OptionIds.Num() - FiredGroups.Num()) ||
            View.OpeningScoutGroupCount != Remaining ||
            !Offer || GroupOffers.Contains(Offer) || !Current || !Same(View.ViewerPlayerId, A) ||
            View.DecisionPresentation != Presentation::FiniteOptions ||
            !Same(View.RequestType, TEXT("select_attack_weapon_group")) || MovementRequests.Contains(Request) ||
            !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) || View.Options.Num() != Remaining ||
            Current->InPhaseSquad != ELiveCoreInPhaseSquad::Normal || Current->bOverwatchSnap ||
            !Same(Current->RequestId, Request) || !Same(Current->ViewerId, A) || !Same(Current->SessionId, View.SessionId) ||
            !Same(TEXT("session-") + Current->SquadGameId, View.SessionId) || Current->Revision != Revision ||
            Current->ProjectionVersion != View.ProjectionVersion || !Same(Current->ShooterId, MoveScouts) ||
            !Same(Current->TargetId, MoveScoutsB) || Current->OptionIds.Num() != Remaining ||
            Current->OptionLabels.Num() != Remaining || (!CurrentOrder.IsEmpty() && CurrentOrder.Num() != Remaining))
        { return false; }
        // Check this board's five positions independently of display order.
        // Keep each issued ID with its label across Refresh and both handoffs.
        const TCHAR* Expected[] = {
            TEXT("X 1.00   Y 37.20\n2 attacks   /   5 visible   /   5 in range"),
            TEXT("X 1.00   Y 39.00\n2 attacks   /   5 visible   /   4 in range"),
            TEXT("X 1.00   Y 40.80\n2 attacks   /   5 visible   /   2 in range"),
            TEXT("X 2.80   Y 39.00\n2 attacks   /   3 visible   /   4 in range"),
            TEXT("X 2.80   Y 40.80\n2 attacks   /   3 visible   /   2 in range")
        };
        // Rows may be reordered between groups. Subtract only the selected
        // IDs from A's original groups and keep declaration-time sight labels.
        TSet<FString> Ids, Labels;
        TSet<FString> Positions;
        for (int32 I = 0; I < Remaining; ++I)
        {
            const auto& Row = View.Options[I];
            bool bExpected = false;
            if (bCoherencyBoard)
            {
                // One target moved. Bind the issued sight counts to each original rifle
                // without assuming they match the earlier formation or recalculating them.
                FString Position, Counts, Visible, InRange;
                if (!Row.Label.Split(TEXT("\n2 attacks   /   "), &Position, &Counts, ESearchCase::CaseSensitive) ||
                    Positions.Contains(Position) ||
                    !Counts.Split(TEXT(" visible   /   "), &Visible, &InRange, ESearchCase::CaseSensitive) ||
                    !InRange.RemoveFromEnd(TEXT(" in range"), ESearchCase::CaseSensitive) ||
                    Visible.Len() != 1 || Visible[0] < '1' || Visible[0] > '5' ||
                    InRange.Len() != 1 || InRange[0] < '1' || InRange[0] > '5') { return false; }
                Positions.Add(Position);
                for (const TCHAR* Label : Expected)
                { bExpected |= FString(Label).StartsWith(Position + TEXT("\n"), ESearchCase::CaseSensitive); }
            }
            else { for (const TCHAR* Label : Expected) { bExpected |= Same(Row.Label, Label); } }
            if (!bExpected || Labels.Contains(Row.Label) || Ids.Contains(Row.Id) || FiredGroups.Contains(Row.Id) ||
                !Row.Id.StartsWith(TEXT("attack-group:"), ESearchCase::CaseSensitive) ||
                !Row.bRequiresScoutGroup || Row.bRequiresScoutDefence ||
                !View.HasAvailableOption(Row.Id) || !Same(View.FiniteOptionLabel(I), Row.Label) ||
                !Same(Current->OptionIds[I], Row.Id) || !Same(Current->OptionLabels[I], Row.Label) ||
                Row.OfferedUnit || Row.bShowShootingUnitId || !Row.SkippedShootingUnitIds.IsEmpty() ||
                (!CurrentOrder.IsEmpty() && !Same(CurrentOrder[I], Row.Id))) { return false; }
            if (FirstGroups)
            {
                const int32 Original = FirstGroups->OptionIds.IndexOfByPredicate(
                    [&](const FString& Id) { return Same(Id, Row.Id); });
                if (Original == INDEX_NONE || !Same(FirstGroups->OptionLabels[Original], Row.Label)) { return false; }
            }
            Ids.Add(Row.Id);
            Labels.Add(Row.Label);
        }
        CurrentOrder = Current->OptionIds;
        GroupOffers.Add(Offer);
        if (!FirstGroups) { FirstGroups = Current; }
        return true;
    }

    bool MatchesScoutRoll(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt,
        const FMovementGroups& Groups, bool bSave = false)
    {
        const bool bOne = Groups.OpeningSubsetCount == 1;
        const bool bLastHit = View.OpeningScoutGroupCount == 1;
        const FString Selection = !bLastHit ? TEXT("") : bOne ?
            TEXT("Core selected the only Scout rifle. ") : TEXT("Core selected the last Scout rifle. ");
        const int32 Kept = bLastHit ? INDEX_NONE : bSave ? SavesKept(Stage) : WoundsKept(Stage);
        const bool bWound = !bSave && Kept >= 0;
        const auto Title = bSave ? TEXT("Scout armour save") : bWound ? TEXT("Scout wound rolls") : TEXT("Scout hit rolls");
        if ((bSave && Kept < 0) || Kept >= 2 || !Same(Prompt.Title, Title)) { return false; }
        if (Same(View.ViewerPlayerId, bSave ? A : B))
        {
            if (bSave)
            {
                return NoChoice(View) && View.DecisionPresentation == Presentation::ScoutArmourPending &&
                    Same(Prompt.Detail, TEXT("Player B's armour save is unanswered. Hand off to Player B."));
            }
            return NoChoice(View) && View.DecisionPresentation ==
                (bWound ? Presentation::ScoutWoundPending : Presentation::ScoutHitPending) &&
                Same(Prompt.Detail, bLastHit
                    ? Selection + TEXT("Hand off to Player A for the first hit die.")
                    : bWound
                    ? TEXT("Player A's wound roll is awaiting a decision. Hand off to Player A.")
                    : TEXT("Player A's hit roll is awaiting a decision. Hand off to Player A."));
        }
        // The faces can match. Each delivery must bind the repeated decline
        // ID to a fresh offer, even when handback restarts the delivery counter.
        const auto& Die = bSave ? View.OpeningScoutSave : bWound ? View.OpeningScoutWound : View.OpeningScoutHit;
        const auto Label = bSave ? TEXT("Keep armour die (free)") :
            bWound ? TEXT("Keep wound die (free)") : TEXT("Keep hit die (free)");
        if (FirstGroups.IsSet() != (!bOne && Same(View.ViewerPlayerId, A)) || !Offer || RollOffers.Contains(Offer) ||
            !Die || *Die < 1 || *Die > 6 ||
            View.DecisionPresentation != Presentation::FiniteOptions || !Same(View.RequestType, TEXT("use_stratagem")) ||
            !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) || MovementRequests.Contains(Request) ||
            View.Options.Num() != 1 || !Same(View.Options[0].Id, KeepDie) || !View.HasAvailableOption(KeepDie) ||
            View.Options[0].bRequiresScoutGroup || View.Options[0].OfferedUnit ||
            !Same(View.Options[0].Label, Label) || !Same(View.FiniteOptionLabel(0), Label))
        { return false; }
        if (bSave || bWound)
        {
            const int32 Attack = View.OpeningScoutAttack;
            auto& Attacks = bSave ? SaveAttacks : WoundAttacks;
            if (Attack < 1 || Attack > 2 || (Attacks[Kept] && Attacks[Kept] != Attack) ||
                (Kept == 1 && (!Attacks[0] || Attack <= Attacks[0]))) { return false; }
            Attacks[Kept] = Attack;
        }
        auto& SeenDie = bLastHit ? LastRifleHit : bSave ? SaveDice[Kept] : bWound ? WoundDice[Kept] :
            Stage == EView::ScoutHit ? FirstHit : SecondHit;
        if (SeenDie && *SeenDie != *Die) { return false; }
        SeenDie = Die;
        RollOffers.Add(Offer);
        return Same(Prompt.Detail, Selection +
            TEXT("Submit now keeps this die for free. Command Re-roll costs 1 CP and is unavailable in this preview."));
    }

    Presentation& ScoutCheckpoint(EView At)
    {
        const int32 Allocations = ScoutAllocations(At);
        return Allocations ? NextAfterAllocation[Allocations - 1] : NextAfterHits[WoundsKept(At) + SavesKept(At)];
    }

    Presentation& ScoutCheckpoint() { return ScoutCheckpoint(Stage); }

    bool MatchesAllocation(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt)
    {
        const int32 Living = 5 - View.OpeningDestroyedScoutIds.Num();
        if (Living < 2 || Living > 5 || Health.Contains(1)) { return false; }
        if (Same(View.ViewerPlayerId, A))
        {
            const TCHAR* Number = Living == 5 ? TEXT("five") : Living == 4 ? TEXT("four") :
                Living == 3 ? TEXT("three") : TEXT("two");
            return NoChoice(View) && View.DecisionPresentation == Presentation::ScoutAllocationPending &&
                Same(Prompt.Title, TEXT("Scout damage allocation")) &&
                Same(Prompt.Detail, FString::Printf(
                    TEXT("Player B has %s Scouts to choose from. This allocation is read-only."), Number));
        }
        // Core walks the lowest kept die first, breaking ties by attack index.
        // The roll's representative does not determine B's choice of Scout.
        const int32 Saves = SavesKept(Stage);
        if (!Saves || !SaveDice[0] || (Saves == 2 && !SaveDice[1])) { return false; }
        const int32 First = Saves == 2 && *SaveDice[1] < *SaveDice[0] ? 1 : 0;
        const bool bSecond = Stage == EView::AfterAllocationTwoSaves;
        // A wounded Scout can take the first sorted die automatically.
        // If it was destroyed, B's first choice concerns the other die.
        const bool bForcedFirst = BeforeRifle.Contains(1);
        const int32 Die = bSecond || bForcedFirst ? 1 - First : First;
        if ((bForcedFirst && (bSecond || Saves != 2)) ||
            (!AllocationIds.IsEmpty() && AllocationIds.Num() != Living) ||
            (bSecond && (AllocationIds.Num() != Living || SelectedWounds.Num() != 1 || SelectedWounds[0] != 2)))
        { return false; }
        if (!Offer || RollOffers.Contains(Offer) || AllocationOffers.Contains(Offer) ||
            View.DecisionPresentation != Presentation::FiniteOptions || !Same(View.RequestType, AllocateModel) ||
            !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) || MovementRequests.Contains(Request) ||
            !View.OpeningScoutSave || *View.OpeningScoutSave != *SaveDice[Die] ||
            View.OpeningScoutAttack != SaveAttacks[Die] || View.Options.Num() != Living ||
            !Same(Prompt.Title, TEXT("Choose a defending Scout")) ||
            !Same(Prompt.Detail, TEXT("Choose by position in inches. Submit now allocates this armour die to that Scout.")))
        { return false; }
        TArray<FString> Current;
        for (int32 I = 0; I < View.Options.Num(); ++I)
        {
            const auto& Row = View.Options[I];
            const auto* Scout = View.Models.FindByPredicate([&](const auto& Model) { return Same(Model.Id, Row.Id); });
            if (!Scout || !Same(Scout->OwnerPlayerId, B) || !Same(Scout->PlacedUnitId, MoveScoutsB) ||
                !Scout->Wounds || Scout->Wounds->Starting != 2 || Scout->Wounds->Remaining != 2 ||
                Current.Contains(Row.Id) || !View.HasAvailableOption(Row.Id) || Row.bRequiresScoutGroup || Row.OfferedUnit ||
                Row.bRequiresScoutDefence || Row.bShowShootingUnitId || !Row.SkippedShootingUnitIds.IsEmpty() ||
                (!AllocationIds.IsEmpty() && !Same(AllocationIds[I], Row.Id))) { return false; }
            const FString Label = FString::Printf(TEXT("X %.2f   Y %.2f"), Scout->PositionInches.X, Scout->PositionInches.Y);
            if (!Same(Row.Label, Label) || !Same(View.FiniteOptionLabel(I), Label)) { return false; }
            Current.Add(Row.Id);
        }
        AllocationIds = MoveTemp(Current);
        AllocationOffers.Add(Offer);
        return true;
    }

    FString ScoutDamageDetail(const FLiveCoreState& View) const
    {
        FString Detail;
        const int32 Destroyed = View.OpeningDestroyedScoutIds.Num();
        if (Destroyed == 1)
        {
            Detail += FString::Printf(TEXT(" Player B's Scout %s was destroyed."), *View.OpeningDestroyedScoutIds[0]);
        }
        else if (Destroyed > 1) { Detail += FString::Printf(TEXT(" %d of Player B's Scouts were destroyed."), Destroyed); }
        if (Health.Contains(1)) { Detail += TEXT(" One of Player B's Scouts has 1 of 2 wounds left."); }
        return Detail;
    }

    bool MatchesDeepShooter(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt,
        const FMovementGroups& Groups)
    {
        if (!Same(Prompt.Title, TEXT("Shooting")) || !Warhammer::LiveCore::FocusMembers(View, 1).IsEmpty()) { return false; }
        const bool bPartial = Groups.OpeningSubsetCount != 0;
        const bool bWaiting = Same(View.ViewerPlayerId, B);
        if (bPartial)
        {
            const FString Expected = (Groups.OpeningSubsetCount == 1 ? FString(TEXT("Player A fired one Scout rifle.")) :
                FString::Printf(TEXT("Player A fired %d Scout rifles."), Groups.OpeningSubsetCount)) +
                ScoutDamageDetail(View) + (bWaiting ? TEXT(" Hand off to Player A to end Shooting and skip only Deep Strike.") :
                    TEXT(" End Shooting skips only Deep Strike."));
            if (!Same(View.OpeningScoutPrompt, Expected) || !Same(Prompt.Detail, Expected) ||
                View.InsaneBravery || !Warhammer::LiveCore::FocusMembers(View, 0).IsEmpty()) { return false; }
        }
        if (bWaiting)
        {
            return NoChoice(View) && !View.OpeningButtonOffer() && View.DecisionPresentation == Presentation::DeepShooterPending &&
                (bPartial || Same(Prompt.Detail, TEXT("Hand off to Player A to select Deep Strike or end Shooting.")));
        }
        if (!DeepOnly(View) || !View.HasOpeningScoutEnd() || !Offer || EndOffers.Contains(Offer) ||
            RollOffers.Contains(Offer) || GroupOffers.Contains(Offer) ||
            View.DecisionPresentation != Presentation::FiniteOptions || !Same(View.RequestType, TEXT("select_shooting_unit")) ||
            !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) || MovementRequests.Contains(Request) ||
            View.Options.Num() != (bPartial ? 1 : 2) || !View.HasAvailableOption(EndShooting) ||
            View.HasAvailableOption(MoveDeep) == bPartial) { return false; }
        if (!bPartial)
        {
            const auto& Unit = View.Options[0];
            if (!Same(Prompt.Detail, TEXT("Select Deep Strike to choose a shooting type, or end Shooting and skip it.")) ||
                !Groups.MatchesUnit(Unit, MoveDeep) || !Unit.bShowShootingUnitId || !Unit.SkippedShootingUnitIds.IsEmpty() ||
                Unit.bRequiresScoutGroup || Unit.bRequiresScoutDefence ||
                !Same(View.FiniteOptionLabel(0), TEXT("CORE Deep Strike Unit\narmy-alpha:deep-strike-unit")) ||
                Warhammer::LiveCore::FocusMembers(View, 0).Num() != 3) { return false; }
        }
        for (int32 I = 0; I < View.Models.Num(); ++I)
        {
            const int32 Expected = !bPartial && Same(View.Models[I].PlacedUnitId, MoveDeep) ? 0 : INDEX_NONE;
            if (Warhammer::LiveCore::FocusForModel(View, I) != Expected) { return false; }
        }
        EndOffers.Add(Offer);
        const auto& Row = View.Options.Last();
        return Same(Row.Id, EndShooting) && Same(Row.Label, TEXT("Complete Shooting Phase")) &&
            !Row.OfferedUnit && !Row.bShowShootingUnitId && !Row.bRequiresScoutGroup && !Row.bRequiresScoutDefence &&
            Same(View.FiniteOptionLabel(bPartial ? 0 : 1), TEXT("End Shooting and skip 1 unit\narmy-alpha:deep-strike-unit"));
    }

    bool MatchesAfterHits(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt,
        const FMovementGroups& Groups)
    {
        // Only the acting viewer gets the die and the free decline. Compare
        // public steps across views without comparing aliases or revisions.
        const int32 Kept = WoundsKept(Stage);
        const int32 Saves = SavesKept(Stage);
        const int32 Answered = Kept + Saves;
        const bool bA = Same(View.ViewerPlayerId, A);
        const auto Prior = Saves ? Presentation::ScoutArmourPending : Presentation::ScoutWoundPending;
        if (Kept < 0 || (Answered && NextAfterHits[Answered - 1] != Prior) ||
            (bA && (!FirstHit || !SecondHit || (Kept && !WoundDice[Kept - 1]))) ||
            (!bA && Saves && !SaveDice[Saves - 1])) { return false; }
        const auto Next = DeepOnly(View) ? Presentation::DeepShooterPending :
            View.OpeningScoutGroupCount > 1 ? Presentation::ScoutGroupsRemaining :
            View.OpeningScoutGroupCount == 1 ? Presentation::ScoutHitPending :
            Same(View.RequestType, AllocateModel) ? Presentation::ScoutAllocationPending :
            View.OpeningScoutWound ? Presentation::ScoutWoundPending :
            View.OpeningScoutSave ? Presentation::ScoutArmourPending : View.DecisionPresentation;
        auto& Seen = ScoutCheckpoint();
        if (Seen != Presentation::Unavailable && Seen != Next) { return false; }
        Seen = Next;
        const int32 Allocations = ScoutAllocations(Stage);
        if (Allocations)
        {
            if (NextAfterHits[Answered] != Presentation::ScoutAllocationPending || SelectedWounds.Num() != Allocations)
            { return false; }
            if (Allocations == 1 && Saves == 2 && !BeforeRifle.Contains(1) && SelectedWounds[0] == 2)
            { return Next == Presentation::ScoutAllocationPending && MatchesAllocation(View, Prompt); }
            if (Allocations == 2 && (NextAfterAllocation[0] != Presentation::ScoutAllocationPending || SelectedWounds[0] != 2))
            { return false; }
        }
        else
        {
            if (Next == Presentation::ScoutWoundPending) { return !Saves && MatchesScoutRoll(View, Prompt, Groups); }
            if (Next == Presentation::ScoutArmourPending) { return Saves < Kept && MatchesScoutRoll(View, Prompt, Groups, true); }
            if (Saves && Next == Presentation::ScoutAllocationPending) { return MatchesAllocation(View, Prompt); }
        }
        if (View.OpeningScoutGroupCount == 1) { return Remaining == 1 && MatchesScoutRoll(View, Prompt, Groups); }
        if (Next == Presentation::DeepShooterPending) { return Remaining == 0 && MatchesDeepShooter(View, Prompt, Groups); }
        if (Next == Presentation::ScoutTargetReplacementPending)
        {
            return Saves > 0 && Remaining > 0 && NoChoice(View) && !View.OpeningDestroyedScoutIds.IsEmpty() &&
                Same(Prompt.Title, TEXT("Scout target replacement")) &&
                FString(Prompt.Detail).StartsWith(TEXT("Core interrupted the attack."), ESearchCase::CaseSensitive) &&
                FString(Prompt.Detail).EndsWith(TEXT(" Player A's target replacement decision is unanswered. This view is read-only."),
                    ESearchCase::CaseSensitive);
        }
        if (Next != Presentation::ScoutGroupsRemaining || View.OpeningScoutGroupCount != Remaining ||
            Remaining < 2 || Remaining > 4) { return false; }
        FString Detail = Remaining == 4 ? TEXT("Four rifle groups remain.") :
            Remaining == 3 ? TEXT("Three rifle groups remain.") : TEXT("Two rifle groups remain.");
        Detail += ScoutDamageDetail(View);
        Detail += bA ? TEXT(" Choose by position in inches. Submit now fires that rifle.") :
            TEXT(" Hand off to Player A to choose the next rifle.");
        return Same(Prompt.Title, bA ? TEXT("Choose a Scout rifle") : TEXT("Scout shooting")) &&
            Same(Prompt.Detail, Detail) && (bA ? MatchesScoutGroups(View, Groups.bCoherencyBoard) :
                NoChoice(View) && View.DecisionPresentation == Presentation::ScoutGroupsRemaining);
    }

    bool MatchesReturn(const FLiveCoreState& View, const TOptional<FLiveCoreActionPrompt>& Setup, const FMovementGroups& Groups)
    {
        const bool bA = Same(View.ViewerPlayerId, A);
        const bool bChoose = Stage == EView::ShootingB;
        const bool bDone = Stage == EView::AfterReturn;
        const int32 Living = 5 - View.OpeningDestroyedScoutIds.Num();
        if (Living < 3 || !Groups.bBothFixed || !Groups.bInRange || Groups.PathSubmissions != 1 ||
            !EndPrompt || !NoReactionControls(View) || View.InsaneBravery || View.HasAvailableOption(MoveScouts) ||
            View.HasAvailableOption(MoveDeep) || View.HasAvailableOption(MoveScoutsB) != (!bA && bChoose) ||
            View.HasAvailableOption(EndShooting) != (!bA && bChoose) ||
            View.HasAvailableOption(ShootNormal) != (!bA && Stage == EView::ReturnType) ||
            ((!bChoose || bA) && !Warhammer::LiveCore::FocusMembers(View, 0).IsEmpty())) { return false; }
        if (bDone && View.Shooting)
        {
            return !bA && !Setup && EndPrompt->Round == 1 && View.DecisionPresentation == Presentation::Shooting &&
                View.OpeningScoutPrompt.IsEmpty() && !View.OpeningButtonOffer() && View.Options.IsEmpty() &&
                Same(View.RequestType, TEXT("submit_shooting_declaration")) &&
                Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) && !MovementRequests.Contains(Request);
        }
        if (!Setup) { return false; }
        const auto& Prompt = *Setup;
        if (Stage == EView::AfterReturnHold)
        {
            return NoChoice(View) && !View.OpeningButtonOffer() && Same(Prompt.Title, EndPrompt->Title) &&
                Same(Prompt.Detail, EndPrompt->Detail);
        }
        if (Stage == EView::ReturnGroups)
        {
            const int32 Count = View.OpeningScoutGroupCount;
            if (Count < 2 || Count > Living || !Same(Prompt.Detail, View.OpeningScoutPrompt)) { return false; }
            if (bA)
            {
                return NoChoice(View) && !View.OpeningButtonOffer() && Same(Prompt.Title, EndPrompt->Title) &&
                    Same(Prompt.Detail, FString::Printf(
                        TEXT("Player B has %d rifle groups. The weapon group choice is read-only."), Count));
            }
            return Offer && View.Options.Num() == Count && Same(View.RequestType, TEXT("select_attack_weapon_group")) &&
                Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) && !MovementRequests.Contains(Request) &&
                Same(Prompt.Title, TEXT("Choose a Scout rifle")) && Same(Prompt.Detail, FString::Printf(
                    TEXT("Choose one of %d rifles by position in inches. Submit now fires that rifle at Player A's Scouts."), Count));
        }
        if (Stage == EView::ReturnRifle)
        {
            const bool bChooseModel = Same(View.RequestType, AllocateModel);
            return Same(Prompt.Title, View.HasOpeningReturnGroups() ? TEXT("Choose a Scout rifle") :
                bChooseModel ? TEXT("Choose a defending Scout") : EndPrompt->Title) &&
                Prompt.Detail && *Prompt.Detail;
        }
        if (bDone)
        {
            if (!NoChoice(View) || View.OpeningButtonOffer() || !Same(Prompt.Title, EndPrompt->Title)) { return false; }
            if (bA || EndPrompt->Round == 2) { return View.OpeningScoutPrompt.IsEmpty() && Same(Prompt.Detail, EndPrompt->Detail); }
            const auto& Targets = View.OpeningReturnTargets;
            const bool bScouts = Targets.ContainsByPredicate([](const FString& Id) { return Same(Id, MoveScouts); });
            const bool bDeep = Targets.ContainsByPredicate([](const FString& Id) { return Same(Id, MoveDeep); });
            if (View.OpeningReturnRifles != Living || Targets.IsEmpty() ||
                Targets.Num() != (bScouts ? 1 : 0) + (bDeep ? 1 : 0)) { return false; }
            if (ReturnTargets.IsEmpty()) { ReturnTargets = Targets; }
            const TCHAR* Names = bScouts ? (bDeep ? TEXT("Scouts and Deep Strike") : TEXT("Scouts")) : TEXT("Deep Strike");
            return ReturnTargets == Targets && Same(Prompt.Detail, FString::Printf(
                TEXT("%d rifles. Player B can target %s. The declaration is read-only."), Living, Names));
        }
        if (!View.OpeningScoutPrompt.IsEmpty() || !EndPrompt->StartsMovementB() ||
            !Same(Prompt.Title, bChoose ? TEXT("Shooting") : TEXT("Scout shooting")))
        { return false; }
        if (bA)
        {
            return NoChoice(View) && View.DecisionPresentation ==
                (bChoose ? Presentation::ScoutShootingBPending : Presentation::ReturnTypePending) &&
                Same(Prompt.Detail, bChoose ? TEXT("Player B's Shooting choice is unanswered. End Shooting skips only the Scouts.") :
                    TEXT("Player B's shooting type is unanswered."));
        }
        if (!Offer || View.DecisionPresentation != Presentation::FiniteOptions || View.Options.Num() != (bChoose ? 2 : 1) ||
            !Same(View.RequestType, bChoose ? TEXT("select_shooting_unit") : TEXT("select_shooting_type")) ||
            !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) || MovementRequests.Contains(Request))
        { return false; }
        const auto& First = View.Options[0];
        if (First.bRequiresScoutGroup || First.bRequiresScoutDefence || !First.SkippedShootingUnitIds.IsEmpty()) { return false; }
        if (!bChoose)
        {
            return Same(First.Id, ShootNormal) && Same(First.Label, TEXT("Normal Shooting")) &&
                Same(View.FiniteOptionLabel(0), First.Label) && !First.OfferedUnit && !First.bShowShootingUnitId &&
                Same(Prompt.Detail, TEXT("Choose Normal Shooting. Core will offer targets if any are available."));
        }
        const auto& Skip = View.Options[1];
        return NoReceipt(View) && Groups.MatchesSurvivors(View) && First.bShowShootingUnitId &&
            Same(View.FiniteOptionLabel(0), TEXT("CORE Intercessor-like Infantry\narmy-beta:scout-redeploy-unit")) &&
            Same(Skip.Id, EndShooting) && Same(Skip.Label, TEXT("Complete Shooting Phase")) &&
            !Skip.OfferedUnit && !Skip.bShowShootingUnitId && !Skip.bRequiresScoutGroup && !Skip.bRequiresScoutDefence &&
            Skip.SkippedShootingUnitIds.Num() == 1 && Same(Skip.SkippedShootingUnitIds[0], MoveScoutsB) &&
            Warhammer::LiveCore::FocusMembers(View, 1).IsEmpty() &&
            Same(View.FiniteOptionLabel(1), TEXT("End Shooting and skip 1 unit\narmy-beta:scout-redeploy-unit")) &&
            Same(Prompt.Detail, TEXT("Select the Scouts to choose a shooting type, or end Shooting and skip them."));
    }

    bool MatchesCoherency(const FLiveCoreState& View, const FLiveCoreActionPrompt& Prompt)
    {
        const int32 Living = 5 - View.OpeningDestroyedScoutIds.Num();
        if (!CoherencyStage(Stage) || !EndPrompt || !EndPrompt->CoherencyB() ||
            !Same(View.ViewerPlayerId, B) || View.DecisionPresentation != Presentation::FiniteOptions ||
            !Offer || Offer != View.ScoutCoherencyOffer || Offer != View.OpeningButtonOffer() ||
            CoherencyOffers.Contains(Offer) || AllocationOffers.Contains(Offer) ||
            (Stage == EView::AfterScoutEnd && !NoReceipt(View)) ||
            !Same(View.RequestType, RemoveScout) || !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) ||
            MovementRequests.Contains(Request) || Living < 2 || Living > 4 || View.Options.Num() != Living ||
            !Same(Prompt.Title, TEXT("Unit coherency")) ||
            !Same(Prompt.Detail, TEXT("Choose one of your surviving Scouts by position in inches. Submit now removes that Scout.")))
        { return false; }
        TArray<FString> Current;
        for (int32 I = 0; I < Living; ++I)
        {
            const auto& Row = View.Options[I];
            const auto* Scout = View.Models.FindByPredicate([&](const auto& Model) { return Same(Model.Id, Row.Id); });
            if (!Scout || !Same(Scout->OwnerPlayerId, B) || !Same(Scout->PlacedUnitId, MoveScoutsB) ||
                !Scout->Wounds || Current.Contains(Row.Id) || View.OpeningDestroyedScoutIds.Contains(Row.Id) ||
                !View.HasAvailableOption(Row.Id) || Row.OfferedUnit || Row.bRequiresScoutGroup || Row.bRequiresScoutDefence ||
                Row.bShowShootingUnitId || !Row.SkippedShootingUnitIds.IsEmpty()) { return false; }
            const FString Label = FString::Printf(TEXT("Remove Scout at X %.2f   Y %.2f\nWounds %d of %d"),
                Scout->PositionInches.X, Scout->PositionInches.Y, Scout->Wounds->Remaining, Scout->Wounds->Starting);
            if (!Same(Row.Label, Label) || !Same(View.FiniteOptionLabel(I), Label)) { return false; }
            Current.Add(Row.Id);
        }
        // The issued order must survive refresh and handback within this request.
        if (CoherencyRows.Num() == CommandStep)
        {
            if (CommandStep && CoherencyRows.Last().Num() != Living + 1) { return false; }
            CoherencyRows.Add(MoveTemp(Current));
        }
        else if (CoherencyRows.Num() != CommandStep + 1 || CoherencyRows.Last() != Current) { return false; }
        CoherencyOffers.Add(Offer);
        return true;
    }

    bool MatchesBattle(const FLiveCoreState& View, const TOptional<FLiveCoreActionPrompt>& Setup,
        const FMovementGroups& Groups)
    {
        const bool bA = Same(View.ViewerPlayerId, A);
        const bool bLater = Groups.PlacedRound > 0;
        const bool bReaction = OverwatchStage(Stage);
        const bool bShooting = ShootingStage(Stage);
        const int32 Answers = RoundTwoAnswers(Stage, Groups.bDeepFirst);
        const bool bRoundTwo = Answers >= 0;
        const bool bAfterEnd = AfterScoutShooting(Stage);
        const bool bBravery = CoherencyStage(Stage) && !bA && View.InsaneBravery.IsValid();
        const bool bTurnB = EndPrompt && !bLater ? Same(EndPrompt->Turn, B) : TurnB(Stage);
        const bool bCommandB = CommandB(Stage);
        const bool bCommand = DrawPending(Stage) ||
            (AfterDraw(Stage) && View.DecisionPresentation != Presentation::OpeningCommandComplete);
        // A Tempting Target asks the opponent to choose on the drawing player's
        // turn. A hidden request gives the waiting player no actor to display.
        const bool bTempting = View.DecisionPresentation == Presentation::OpeningTemptingTarget ||
            Same(View.RequestType, TEXT("select_tempting_target_objective"));
        const bool bAfterHits = WoundsKept(Stage) >= 0;
        const bool bAllocation = bAfterHits && !bA && Same(View.RequestType, AllocateModel);
        const bool bSave = bAfterHits && !bA && !bAllocation && View.DecisionPresentation == Presentation::FiniteOptions;
        const bool bDefending = bAfterHits && (bSave || bAllocation || View.DecisionPresentation == Presentation::ScoutArmourPending ||
            View.DecisionPresentation == Presentation::ScoutAllocationPending);
        const bool bActorB = EndPrompt && bAfterEnd ? Same(EndPrompt->Actor, B) :
            bTurnB != (bReaction || bTempting || bDefending);
        const bool bActing = bA != bActorB;
        const bool bLastHit = bAfterHits && View.OpeningScoutGroupCount == 1;
        const bool bReturnRifle = Stage == EView::ReturnRifle;
        const int32 Attack = bActing ? (bLastHit ? 1 : ScoutAttack(Stage)) : 0;
        const bool bGroups = Stage == EView::ScoutGroups || (bAfterHits && View.OpeningScoutGroupCount != 0);
        const bool bSubset = Stage == EView::ScoutGroups && Groups.OpeningSubsetCount > 0;
        const bool bOneRifleStart = Stage == EView::ScoutHit && Groups.OpeningSubsetCount == 1;
        const int32 ExpectedGroups = bOneRifleStart ? 1 : bSubset ? Groups.OpeningSubsetCount : bGroups ? Remaining : 0;
        const bool bChooseGroup = bA ? bGroups && !bLastHit : Stage == EView::ReturnGroups ||
            (bReturnRifle && ReturnPrompt(View) == EReturnPrompt::Groups);
        const bool bEnd = bA && (ScoutsWithoutAttacks(Stage) || bAfterHits) && DeepOnly(View);
        const bool bWound = bAfterHits && !bGroups && !bEnd && bA && View.DecisionPresentation == Presentation::FiniteOptions;
        // Only intact two-Fixed games offer B a path before any Scout attack.
        const bool bCanMove = !bLater && ((bA && Stage == EView::MovementAction && Same(Groups.Order.First, MoveScouts)) ||
            (!bA && Stage == EView::MovementActionB && Groups.bBothFixed && !EndPrompt));
        const int32 Round = bLater ? Groups.PlacedRound : EndPrompt ? EndPrompt->Round : bRoundTwo ? 2 : 1;
        const FString Header = View.DecisionPresentation == Presentation::OpeningHiddenChoice ?
            (bA ? TEXT("PLAYER A") : TEXT("PLAYER B")) :
            FString::Printf(TEXT("PLAYER %s   /   R%d   /   TURN %s   /   ACT %s"),
                bA ? TEXT("A") : TEXT("B"), Round, bTurnB ? TEXT("B") : TEXT("A"), bActorB ? TEXT("B") : TEXT("A"));
        const TCHAR* Phase = bAfterEnd && EndPrompt ? EndPrompt->Phase :
            bCommand ? TEXT("battle / command") : bShooting ? TEXT("battle / shooting") : TEXT("battle / movement");
        if (!Same(View.Phase, Phase) || View.HasOpeningScoutEnd() != bEnd ||
            View.HasOpeningScoutEndB() != (EndPrompt && Stage == EView::ShootingB && !bA) ||
            View.HasOpeningScoutEndA() != (bA && (Stage == EView::RoundTwoShooting ||
                (bLater && EndPrompt && Stage == EView::Shooting))) ||
            View.HasOpeningDeepType() != (bA && Stage == EView::DeepType) ||
            View.HasOpeningReturnType() != (!bA && Stage == EView::ReturnType) ||
            View.HasOpeningReturnGroups() != (!bA && bChooseGroup) ||
            !Same(View.PlayerHeader(), Header) || View.Cleanse || View.ResolveTargets ||
            View.WeaponGroups.IsSet() != bChooseGroup ||
            // Return fire checks the reversed actors and the automatic last rifle in FReturnRifle.
            (!bReturnRifle && ((Stage != EView::ReturnGroups && View.OpeningScoutGroupCount != ExpectedGroups) ||
                View.OpeningScoutHit.IsSet() != (Attack != 0) || View.OpeningScoutWound.IsSet() != bWound ||
                View.OpeningScoutSave.IsSet() != (bSave || bAllocation) ||
                (!bWound && !bSave && !bAllocation && View.OpeningScoutAttack != Attack))) ||
            View.ShootingDie || View.ShootingAllocation || View.AttackDice || View.AttackOutcome || View.ChargeTarget ||
            View.ChargeRoll || View.FightStart || View.FightStratagem || View.bEndTurnScoring ||
            View.RapidPlacement || View.RequiresDeclineReview() != bBravery || View.bDisplayDeclineSnapshot ||
            LiveCoreProtocol::ReviewableStratagem(View) || LiveCoreProtocol::CanReviewDecline(View) != bBravery ||
            View.OpeningScoutsBattleShocked.IsSet() != Groups.bBraveryDeclined ||
            (!Groups.bBraveryDeclined && !View.OpeningScoutShockSummary().IsEmpty()) ||
            View.HasAvailableOption(Normal) != bCanMove || View.HasAvailableOption(TEXT("advance")) ||
            View.HasAvailableOption(Ingress) != (bA && VehicleAction(Stage))) { return false; }

        // BoardMatches checks the placements and any selected casualty against
        // the editor inputs. Compare survivors with this viewer's original board.
        if (StartingBoard.IsEmpty() && (Stage == EView::MovementUnit || Stage == EView::TacticalDrawA))
        { StartingBoard = View.Models; }
        if (StartingBoard.Num() != 13) { return false; }
        int32 Moved = 0;
        for (const auto& Start : StartingBoard)
        {
            const auto* Model = View.Models.FindByPredicate([&](const auto& Item) { return Same(Item.Id, Start.Id); });
            if (View.OpeningDestroyedScoutIds.ContainsByPredicate([&](const FString& Id) { return Same(Start.Id, Id); }))
            {
                if (Model || !Same(Start.OwnerPlayerId, B) || !Same(Start.PlacedUnitId, MoveScoutsB)) { return false; }
                continue;
            }
            const bool bTarget = Groups.bReturnDamage && Same(Start.OwnerPlayerId, A) && Same(Start.PlacedUnitId, MoveScouts);
            if (bTarget && View.OpeningDestroyedAlphaScoutIds.ContainsByPredicate(
                [&](const FString& Lost) { return Same(Start.Id, Lost); }))
            {
                if (Model) { return false; }
                continue;
            }
            if (!Model || Model->FacingDegrees != Start.FacingDegrees) { return false; }
            if ((bShooting || EndPrompt) && Groups.bInRange)
            {
                if (!Same(Model->OwnerPlayerId, Start.OwnerPlayerId) || !Same(Model->PlacedUnitId, Start.PlacedUnitId))
                { return false; }
                if (!bTarget && Same(Start.OwnerPlayerId, A) && (Model->Wounds.IsSet() != Start.Wounds.IsSet() ||
                    (Model->Wounds && (Model->Wounds->Starting != Start.Wounds->Starting ||
                        Model->Wounds->Remaining != Start.Wounds->Remaining)))) { return false; }
            }
            if ((Groups.PathSubmissions || Groups.BPathSubmissions) &&
                (Groups.BPathSubmissions ? Groups.ScoutsB : Groups.Scouts).ContainsByPredicate(
                    [&](const auto& Member) { return Same(Member.ModelId, Start.Id); }))
            {
                const FVector2D Initial(Start.PositionInches.X, Start.PositionInches.Y);
                const auto End = ScoutEnd(Initial, Groups.bDeepFirst, Groups.bInRange, Groups.BPathSubmissions > 0);
                if (!Model->PositionInches.Equals(FVector(End, 0), 1.e-9)) { return false; }
                ++Moved;
            }
            else if (Model->PositionInches != Start.PositionInches) { return false; }
        }
        if (Moved != (Groups.BPathSubmissions ? 5 : Groups.PathSubmissions > 0 ? 5 - View.OpeningDestroyedAlphaScoutIds.Num() : 0)) { return false; }
        if (NormalEditor(Stage) && bActing)
        { return !Setup && NoReactionControls(View) && Groups.MatchesNormalEditor(View, bTurnB); }
        const bool bMovedB = Stage == EView::FireOverwatchA || Stage == EView::ShootingB ||
            Stage == EView::ReturnType || AfterReturnType(Stage) || bRoundTwo;
        if (!bLater && Stage == EView::SecondUnit && MovementRequests.Num() != (bA ? 3 + Groups.PathSubmissions : 0))
        { return false; }
        // Count visible Movement requests separately from each new reaction and Shooting offer.
        // A's recorded rejection adds another selection, action and placement.
        const int32 NewRequests = bLater || VehicleArrived(Stage) ?
            RoundTwoAnswers(EView::ArrivalReaction, Groups.bDeepFirst) + 6 * (Round - 2) : bRoundTwo ? Answers + 1 : 0;
        const bool bSelectB = Stage == EView::RoundTwoMovementB;
        const int32 RequestsB = bLater ? 2 * (Round - (bTurnB ? 0 : 1)) : bSelectB ? 3 : bMovedB ? 2 + Groups.BPathSubmissions : 0;
        if ((bReaction || bShooting || bCommandB || bRoundTwo || AfterReturnType(Stage)) &&
            MovementRequests.Num() != (bA ? 6 + Groups.PathSubmissions + NewRequests : RequestsB)) { return false; }
        if ((DrawPending(Stage) || AfterDraw(Stage)) && !bCommandB && !MovementRequests.IsEmpty()) { return false; }
        if (EndPrompt && (EndPrompt->StartsMovementB() || bRoundTwo || AfterReturnType(Stage)))
        {
            const bool bControls = bLater ? bActing && Movement(Stage) : bSelectB ? !bA :
                bRoundTwo ? bA && !ArrivalEditor(Stage) && !VehicleArrived(Stage) :
                !bA && (Stage == EView::MovementUnitB || Stage == EView::MovementActionB);
            if (View.HasOpeningScoutMovement() != bControls ||
                View.OpeningButtonOffer() != (bShooting ? View.FixedShootingOffer : View.FixedMovementOffer) ||
                View.ScoutAllocation || View.ScoutArmour || View.ScoutAttackRoll || View.OverwatchArmour ||
                View.AttackCount || View.HitRoll || View.WoundRoll || View.SaveRoll ||
                View.HitOutcome || View.WoundOutcome || View.SaveOutcome) { return false; }
            if (bLater || bSelectB)
            {
                if (!Groups.bInRange || !Groups.bBothFixed || Groups.PathSubmissions != 1 ||
                    !EndPrompt->StartsMovementB() || EndPrompt->Round != 2 || View.OpeningDestroyedScoutIds.Num() > 2 ||
                    View.InsaneBravery || View.HasAvailableOption(EndShooting) != (bActing && bShooting) ||
                    View.HasAvailableOption(MoveScoutsB) != (!bA && (bSelectB || Stage == EView::MovementUnitB)) ||
                    ((bShooting || bReaction || !bActing) && !Warhammer::LiveCore::FocusMembers(View, 0).IsEmpty()))
                { return false; }
            }
            else if (bRoundTwo)
            {
                const int32 Focused = !bA ? 0 : Stage == EView::RoundTwo ?
                    5 - View.OpeningDestroyedAlphaScoutIds.Num() : Stage == EView::RoundTwoDeep ? 3 : 0;
                if (!Groups.bInRange || !Groups.bBothFixed || Groups.PathSubmissions != 1 ||
                    EndPrompt->Round != 2 || View.OpeningDestroyedScoutIds.Num() > 2 || View.InsaneBravery ||
                    View.HasAvailableOption(EndShooting) != (bA && Stage == EView::RoundTwoShooting) ||
                    View.HasAvailableOption(MoveScoutsB) || Warhammer::LiveCore::FocusMembers(View, 0).Num() != Focused)
                { return false; }
                if (Stage == EView::ArrivalReaction && bA)
                {
                    return Setup && NoChoice(View) && NoReactionControls(View) && !View.OpeningButtonOffer() &&
                        View.DecisionPresentation == Presentation::ScoutOverwatchPending &&
                        Same(Setup->Title, TEXT("Fire Overwatch")) &&
                        Same(Setup->Detail, TEXT("Player B's Fire Overwatch decision is unanswered."));
                }
            }
            if (!bLater && (Stage == EView::ShootingB || Stage == EView::ReturnType || AfterReturnType(Stage)))
            {
                return MatchesReturn(View, Setup, Groups);
            }
            if (!bLater && Stage == EView::FireOverwatchA && (!bA || Groups.bCleanupAnswered))
            {
                return Setup && NoChoice(View) && NoReactionControls(View) && !View.InsaneBravery &&
                    View.DecisionPresentation == Presentation::ScoutOverwatchPending &&
                    Same(Setup->Title, TEXT("Fire Overwatch")) &&
                    Same(Setup->Detail, TEXT("Player A's Fire Overwatch decision is unanswered."));
            }
        }
        if (ArrivalEditor(Stage) && bA) { return !Setup && NoReactionControls(View) && Groups.MatchesArrivalEditor(View); }
        if (bReaction && bActing && Groups.bCanDecline)
        {
            // Only the reacting viewer gets an immediate decline.
            const auto& Current = View.Overwatch;
            return !Setup && NoReceipt(View) && View.Options.IsEmpty() && !Offer && !View.Counteroffensive &&
                View.DecisionPresentation == Presentation::Overwatch && Current && View.CurrentDecline() == Current &&
                Current->Opening && !Current->bDiagnostic && !Current->Binding && Same(Current->SessionId, View.SessionId) &&
                Same(Current->ViewerId, View.ViewerPlayerId) && Same(Current->RequestId, Request) &&
                Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
                Same(View.RequestType, TEXT("submit_stratagem_target_proposal")) &&
                Current->Revision == Revision && Current->ProjectionVersion == View.ProjectionVersion;
        }
        if (!bBravery && !NoReactionControls(View)) { return false; }
        if (bAfterEnd)
        {
            if (!EndPrompt || View.ScoutAllocation || View.ScoutArmour || View.ScoutAttackRoll ||
                View.OverwatchArmour || View.AttackCount || View.HitRoll || View.WoundRoll || View.SaveRoll ||
                View.HitOutcome || View.WoundOutcome || View.SaveOutcome) { return false; }
            if (bBravery)
            {
                const auto& Current = View.InsaneBravery;
                return EndPrompt->BraveryB() && !Setup && !View.OpeningButtonOffer() && View.Options.IsEmpty() &&
                    !View.Overwatch && View.CurrentDecline() == Current && Current->Opening && !Current->AutoPass &&
                    !Current->Binding && !Current->bDiagnostic && Current->BaseCost == 1 && Same(Current->UnitId, MoveScoutsB) &&
                    Same(Current->SessionId, View.SessionId) && Same(Current->ViewerId, B) && Same(Current->RequestId, Request) &&
                    Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) && !MovementRequests.Contains(Request) &&
                    Same(View.RequestType, TEXT("submit_stratagem_target_proposal")) && Current->Revision == Revision &&
                    Current->ProjectionVersion == View.ProjectionVersion && LiveCoreProtocol::CanDeclineInsaneBravery(View) &&
                    !LiveCoreProtocol::ReviewableInsaneBravery(View);
            }
            if (!Setup || View.InsaneBravery) { return false; }
            if (View.ScoutCoherencyOffer) { return MatchesCoherency(View, *Setup); }
            return NoChoice(View) && !View.OpeningButtonOffer() &&
                Same(Setup->Title, EndPrompt->Title) && Same(Setup->Detail, EndPrompt->Detail);
        }
        if (Stage == EView::ScoutDeclaration || Stage == EView::AfterHoldFire ||
            Stage == EView::ScoutGroups || ScoutAttack(Stage) || bAfterHits)
        {
            if (!Groups.bInRange || !Groups.bBothFixed || Groups.PathSubmissions != 1 || bLater ||
                Offer.IsValid() != (bChooseGroup || Attack != 0 || bWound || bSave || bAllocation || bEnd) ||
                View.ScoutAllocation || View.ScoutAttackRoll || View.ScoutArmour || View.OverwatchArmour ||
                View.AttackCount || View.HitRoll || View.WoundRoll || View.SaveRoll ||
                View.HitOutcome || View.WoundOutcome || View.SaveOutcome ||
                View.HasAvailableOption(MoveScouts) || View.HasAvailableOption(MoveDeep) != (bEnd && !Groups.OpeningSubsetCount) ||
                View.HasAvailableOption(EndShooting) != bEnd ||
                (!bEnd && !Warhammer::LiveCore::FocusMembers(View, 0).IsEmpty())) { return false; }
            if (Stage == EView::ScoutDeclaration && bActing)
            {
                return !Setup && View.DecisionPresentation == Presentation::Shooting && View.Options.IsEmpty() &&
                    Same(View.RequestType, TEXT("submit_shooting_declaration")) && View.Shooting &&
                    Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) && !MovementRequests.Contains(Request);
            }
            if (!Setup) { return false; }
            if (Stage == EView::AfterHoldFire) { return MatchesDeepShooter(View, *Setup, Groups); }
            if (ScoutAttack(Stage)) { return MatchesScoutRoll(View, *Setup, Groups); }
            if (bAfterHits) { return MatchesAfterHits(View, *Setup, Groups); }
            if (bSubset)
            {
                if (bActing)
                {
                    return MatchesScoutGroups(View, false) && Same(Setup->Title, TEXT("Choose a Scout rifle")) &&
                        Same(Setup->Detail, FString::Printf(
                            TEXT("Choose one of %d rifles by position in inches. Submit now fires that rifle at Player B's Scouts."),
                            ExpectedGroups));
                }
                return NoChoice(View) && !View.OpeningButtonOffer() && !View.InsaneBravery &&
                    View.DecisionPresentation == Presentation::ScoutGroupsPending &&
                    Same(Setup->Title, TEXT("Scout rifle groups")) && Same(Setup->Detail, FString::Printf(
                        TEXT("Player A has %d rifle groups. Hand off to Player A to choose the first rifle."), ExpectedGroups));
            }
            if (Stage == EView::ScoutGroups && bActing)
            {
                return MatchesScoutGroups(View, Groups.bCoherencyBoard) && Same(Setup->Title, TEXT("Choose a Scout rifle")) &&
                    Same(Setup->Detail, TEXT("Choose one of five Scouts by position in inches. Submit now fires that rifle at Player B's Scouts."));
            }
            if (!NoChoice(View) || !Same(Setup->Title, TEXT("Scout shooting"))) { return false; }
            if (Stage == EView::ScoutDeclaration)
            {
                return View.DecisionPresentation == Presentation::ScoutDeclarationPending &&
                    Same(Setup->Detail, TEXT("Hand off to Player A to fire one to five Scout rifles or hold fire."));
            }
            return View.DecisionPresentation == Presentation::ScoutGroupsPending &&
                Same(Setup->Detail, TEXT("Hand off to Player A to choose one of the five Scout rifles."));
        }
        if (!Setup) { return false; }
        const auto& Prompt = *Setup;
        if (AfterDraw(Stage)) { return true; } // FTacticalCommand checks the issued choice and prompt.
        if (DrawPending(Stage))
        {
            if (!Same(Prompt.Title, TEXT("Tactical missions"))) { return false; }
            const TCHAR* Actor = bCommandB ? B : A;
            if (!Same(View.ViewerPlayerId, Actor))
            {
                return NoChoice(View) && View.DecisionPresentation ==
                    (bCommandB ? Presentation::FixedShootingComplete : Presentation::PrebattleComplete) &&
                    Same(Prompt.Detail, bCommandB ? TEXT("Hand off to Player B to draw Tactical missions.") :
                        TEXT("Hand off to Player A to draw Tactical missions."));
            }
            const auto& Choice = View.TacticalDraw;
            return Offer && Choice && NoReceipt(View) && View.DecisionPresentation == Presentation::FiniteOptions &&
                Same(View.RequestType, TEXT("draw_tactical_secondary_missions")) &&
                Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
                Same(Choice->RequestId, Request) && Same(Choice->Viewer, Actor) && Choice->Revision == Revision &&
                Choice->ProjectionVersion == View.ProjectionVersion &&
                Same(TEXT("session-") + Choice->GameId, View.SessionId) && Choice->Count == 2 &&
                View.Options.Num() == 1 && Same(View.Options[0].Id, Draw) && View.HasAvailableOption(Draw) &&
                Same(View.Options[0].Label, TEXT("Draw tactical secondary missions")) &&
                Same(View.FiniteOptionLabel(0), TEXT("Draw 2 Tactical missions")) &&
                Same(Prompt.Detail, bCommandB ? TEXT("Draw two Tactical missions for Player B.") :
                    TEXT("Draw two Tactical missions for Player A."));
        }
        if (Stage == EView::ScoutType || Stage == EView::DeepShooter || Stage == EView::DeepType)
        {
            if (!Groups.bBothFixed || bLater || !Groups.PathSubmissions || View.HasAvailableOption(MoveScouts) ||
                View.HasAvailableOption(MoveDeep) != bEnd || View.HasAvailableOption(EndShooting) != bEnd ||
                (!bEnd && !Warhammer::LiveCore::FocusMembers(View, 0).IsEmpty())) { return false; }
            if (Stage == EView::DeepShooter)
            {
                // The no-target test still stops before A selects or skips Deep Strike.
                return MatchesDeepShooter(View, Prompt, Groups);
            }
            const bool bDeepType = Stage == EView::DeepType;
            if (!Same(Prompt.Title, bDeepType ? TEXT("Deep Strike shooting") : TEXT("Scout shooting"))) { return false; }
            if (bDeepType && (!Groups.bInRange || Remaining || View.ScoutAllocation || View.ScoutAttackRoll ||
                View.ScoutArmour || View.OverwatchArmour || View.AttackCount || View.HitRoll || View.WoundRoll ||
                View.SaveRoll || View.HitOutcome || View.WoundOutcome || View.SaveOutcome)) { return false; }
            if (!bActing)
            {
                return NoChoice(View) && View.DecisionPresentation ==
                    (bDeepType ? Presentation::DeepTypePending : Presentation::ScoutTypePending) &&
                    Same(Prompt.Detail, bDeepType ? TEXT("Hand off to Player A to choose a shooting type.") :
                        TEXT("Hand off to Player A to choose a shooting type for the Scouts."));
            }
            if (!Offer || View.DecisionPresentation != Presentation::FiniteOptions || View.Options.Num() != 1 ||
                !Same(View.RequestType, TEXT("select_shooting_type")) || MovementRequests.Contains(Request) ||
                !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive)) { return false; }
            if (bDeepType)
            {
                if (!ScoutTypeOffer || ScoutTypeOffer == Offer || DeepTypeOffers.Contains(Offer) ||
                    EndOffers.Contains(Offer) || RollOffers.Contains(Offer) || GroupOffers.Contains(Offer)) { return false; }
                DeepTypeOffers.Add(Offer);
            }
            else { ScoutTypeOffer = Offer; }
            const auto& Type = View.Options[0];
            return Same(Type.Id, ShootNormal) && View.HasAvailableOption(Type.Id) &&
                !Type.bRequiresScoutGroup && !Type.bRequiresScoutDefence &&
                Same(Type.Label, TEXT("Normal Shooting")) && Same(View.FiniteOptionLabel(0), Type.Label) &&
                !Type.OfferedUnit && !Type.bShowShootingUnitId && Type.SkippedShootingUnitIds.IsEmpty() &&
                Same(Prompt.Detail, TEXT("Choose Normal Shooting. Core will offer targets if any are available."));
        }
        if (bShooting)
        {
            const bool bScouts = !bLater && !bRoundTwo && Groups.bBothFixed && !bTurnB;
            if (!bActing)
            {
                return NoChoice(View) && View.DecisionPresentation == Presentation::FixedShooting &&
                    Same(Prompt.Title, TEXT("Shooting")) &&
                    Same(Prompt.Detail, bTurnB ? TEXT("Hand off to Player B to end Shooting.") :
                        bScouts ? TEXT("Hand off to Player A to choose a shooter or end Shooting.") :
                        TEXT("Hand off to Player A to end Shooting."));
            }
            if (!Offer || !NoReceipt(View) || View.DecisionPresentation != Presentation::FiniteOptions ||
                !Same(View.RequestType, TEXT("select_shooting_unit")) || MovementRequests.Contains(Request) ||
                !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) || View.Options.Num() != (bScouts ? 2 : 1))
            { return false; }
            if (bScouts && (!Groups.MatchesUnit(View.Options[0], MoveScouts) || !View.HasAvailableOption(MoveScouts) ||
                !Same(View.FiniteOptionLabel(0), TEXT("CORE Intercessor-like Infantry\narmy-alpha:scout-redeploy-unit")) ||
                !Warhammer::LiveCore::FocusMembers(View, 1).IsEmpty() ||
                !View.Options[0].bShowShootingUnitId || View.HasAvailableOption(MoveDeep) ||
                !View.Options[0].SkippedShootingUnitIds.IsEmpty() || Warhammer::LiveCore::FocusMembers(View, 0).Num() != 5))
            { return false; }
            const auto& Row = View.Options.Last();
            const auto& Skipped = Row.SkippedShootingUnitIds;
            if (!Same(Row.Id, EndShooting) || !Same(Row.Label, TEXT("Complete Shooting Phase")) ||
                !View.HasAvailableOption(EndShooting) || Row.OfferedUnit || Row.bShowShootingUnitId ||
                !Same(Prompt.Title, bScouts ? TEXT("Shooting") : TEXT("End Shooting"))) { return false; }
            if (bLater || Stage == EView::RoundTwoShooting)
            {
                const auto Listed = [&](const TCHAR* Id)
                { return Skipped.ContainsByPredicate([&](const FString& Unit) { return Same(Unit, Id); }); };
                if (bTurnB ? Skipped.Num() != 1 || !Listed(MoveScoutsB) :
                    Skipped.Num() != 3 || !Listed(MoveDeep) || !Listed(MoveScouts) || !Listed(MoveVehicle)) { return false; }
                const FString Prefix = bTurnB ? TEXT("End Shooting and skip 1 unit\n") : TEXT("End Shooting and skip 3 units\n");
                return Same(View.FiniteOptionLabel(0), Prefix + FString::Join(Skipped, TEXT("\n"))) &&
                    Same(Prompt.Detail, TEXT("Submit now skips the listed units. No unit will fire."));
            }
            if (bTurnB)
            {
                return Skipped.Num() == 1 && Same(Skipped[0], MoveScoutsB) &&
                    !Row.bRequiresScoutGroup && !Row.bRequiresScoutDefence &&
                    Same(View.FiniteOptionLabel(0), TEXT("End Shooting and skip 1 unit\narmy-beta:scout-redeploy-unit")) &&
                    Same(Prompt.Detail, TEXT("Submit now skips the Scouts. No unit will fire."));
            }
            return Skipped.Num() == 2 && Same(Skipped[0], MoveDeep) && Same(Skipped[1], MoveScouts) &&
                Same(View.FiniteOptionLabel(bScouts ? 1 : 0), TEXT("End Shooting and skip 2 units\narmy-alpha:deep-strike-unit\narmy-alpha:scout-redeploy-unit")) &&
                Same(Prompt.Detail, bScouts ? TEXT("Select the Scouts to choose a shooting type, or end Shooting and skip both units.") :
                    TEXT("Submit now skips Deep Strike and the Scouts. No unit will fire."));
        }
        if (bReaction)
        {
            return NoChoice(View) && View.DecisionPresentation == Presentation::FixedMovementComplete &&
                Same(Prompt.Title, TEXT("Fire Overwatch")) &&
                Same(Prompt.Detail, Groups.bCanDecline
                    ? (bTurnB ? TEXT("Hand off to Player A for Fire Overwatch.") : TEXT("Hand off to Player B for Fire Overwatch."))
                    : TEXT("The Core 49.5.0 preview ends here. Player B's Fire Overwatch decision remains unanswered."));
        }
        if (!bActing)
        {
            return NoChoice(View) && View.DecisionPresentation == Presentation::OtherActor &&
                Same(Prompt.Title, TEXT("Waiting for a decision")) &&
                Same(Prompt.Detail, TEXT("Choose Hand off to hide this view. Pass the controls, then let the next player choose Ready."));
        }
        const int32 Count = (bLater || Groups.bBothFixed) && Stage == EView::MovementUnit ? 3 :
            Stage == EView::SecondUnit || bCanMove ? 2 : 1;
        if (!Offer || View.DecisionPresentation != Presentation::FiniteOptions || View.Options.Num() != Count ||
            !Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive)) { return false; }
        for (int32 Index = 0; Index < View.Options.Num(); ++Index)
        {
            const auto& Item = View.Options[Index];
            if (!View.HasAvailableOption(Item.Id) || !Same(View.FiniteOptionLabel(Index), Item.Label)) { return false; }
        }
        const auto& Row = View.Options[0];
        if (VehicleAction(Stage))
        {
            return Same(View.RequestType, TEXT("select_movement_action")) && Same(Row.Id, Ingress) &&
                Same(Row.Label, TEXT("Ingress")) && !Row.OfferedUnit && !View.HasAvailableOption(Stay) &&
                Same(Prompt.Title, TEXT("Bring in the vehicle")) &&
                Same(Prompt.Detail, TEXT("Submit now selects Ingress. Review its placement before confirming."));
        }
        const TCHAR* OpeningUnit = Stage == EView::MovementAction ? Groups.Order.First :
            Stage == EView::SecondAction ? Groups.Order.Second : Stage == EView::LastAction ? Groups.Order.Last : nullptr;
        const bool bScoutAction = Stage == EView::MovementActionB || Stage == EView::RoundTwoScoutAction ||
            (OpeningUnit && Same(OpeningUnit, MoveScouts));
        if (bScoutAction || OpeningUnit || Stage == EView::RoundTwoDeepAction)
        {
            const auto& Hold = View.Options.Last();
            if (!Same(View.RequestType, TEXT("select_movement_action")) || !Same(Hold.Id, Stay) ||
                !Same(Hold.Label, TEXT("Remain Stationary")) || Hold.OfferedUnit) { return false; }
            if ((Stage == EView::MovementActionB && EndPrompt) ||
                (Stage == EView::RoundTwoScoutAction && !View.OpeningDestroyedAlphaScoutIds.IsEmpty()))
            {
                return EndPrompt && (Stage == EView::RoundTwoScoutAction || EndPrompt->StartsMovementB()) &&
                    Warhammer::LiveCore::FocusMembers(View, 0).IsEmpty() &&
                    !Hold.ReserveMovement && View.ReserveMovementSummary().IsEmpty() &&
                    Same(Prompt.Title, TEXT("Keep the Scouts in place")) &&
                    Same(Prompt.Detail, TEXT("Submit now chooses Remain Stationary for the surviving Scouts."));
            }
            if (bLater)
            {
                const TCHAR* Detail = bScoutAction ? TEXT("Keep the Scouts in place.") :
                    Stage == EView::SecondAction ? TEXT("Keep the Deep Strike unit in place.") :
                    TEXT("Keep the vehicle on the battlefield in its current position.");
                return !Hold.ReserveMovement && View.ReserveMovementSummary().IsEmpty() &&
                    Same(Prompt.Title, TEXT("Remain Stationary")) && Same(Prompt.Detail, Detail);
            }
            if (bCanMove)
            {
                return Same(Row.Id, Normal) && Same(Row.Label, TEXT("Normal Move")) && !Row.OfferedUnit &&
                    Same(Prompt.Title, TEXT("Move the Scouts")) &&
                    Same(Prompt.Detail, TEXT("Normal Move opens a path editor for five Scouts. Remain Stationary ends their activation."));
            }
            if (bScoutAction)
            {
                return Same(Prompt.Title, TEXT("Keep the Scouts in place")) &&
                    Same(Prompt.Detail, TEXT("Submit now chooses Remain Stationary for the five Scouts."));
            }
            const bool bDeep = Stage == EView::RoundTwoDeepAction || Same(OpeningUnit, MoveDeep);
            return Same(Prompt.Title, bDeep ? TEXT("Keep Deep Strike in place") : TEXT("Keep the vehicle in reserve")) &&
                Same(Prompt.Detail, bDeep ? TEXT("Submit now chooses Remain Stationary for the Deep Strike unit.") :
                    TEXT("Submit now leaves the vehicle in Strategic Reserves."));
        }
        if (!Same(View.RequestType, TEXT("select_movement_unit"))) { return false; }
        if (((Stage == EView::MovementUnitB || bSelectB) && EndPrompt) ||
            (Stage == EView::RoundTwo && !View.OpeningDestroyedAlphaScoutIds.IsEmpty()))
        {
            return EndPrompt && (Stage == EView::RoundTwo || EndPrompt->StartsMovementB()) &&
                Groups.MatchesSurvivors(View, bTurnB ? MoveScoutsB : MoveScouts) &&
                Same(Prompt.Title, TEXT("Select the Scouts")) &&
                Same(Prompt.Detail, TEXT("Submit now selects the surviving Scouts. Only Remain Stationary is available in this preview."));
        }
        if (bLater)
        {
            if (!Same(Prompt.Title, TEXT("Select a unit")) ||
                !Same(Prompt.Detail, TEXT("Choose a unit to activate. Only Remain Stationary is available in this preview.")))
            { return false; }
            const auto Offered = [&](const TCHAR* Unit)
            {
                if (Groups.bReturnDamage && Same(Unit, MoveScouts)) { return Groups.MatchesSurvivors(View, MoveScouts); }
                return View.Options.ContainsByPredicate([&](const FLiveCoreOption& Item)
                { return Groups.MatchesUnit(Item, Unit); });
            };
            // Core chooses row order. Require the exact remaining unit and model sets.
            if (Stage == EView::MovementUnitB) { return Offered(MoveScoutsB); }
            if (Stage == EView::LastUnit) { return Offered(MoveVehicle); }
            return (Stage == EView::SecondUnit || (Stage == EView::MovementUnit && Offered(MoveScouts))) &&
                Offered(MoveDeep) && Offered(MoveVehicle);
        }
        if (Groups.bBothFixed && (Stage == EView::MovementUnit || Stage == EView::SecondUnit || Stage == EView::LastUnit))
        {
            if (!Groups.MatchesOpeningUnits(View, Stage)) { return false; }
            if (Stage == EView::MovementUnit)
            {
                const FString Detail(Prompt.Detail);
                return Same(Prompt.Title, TEXT("Choose the first unit")) && Detail.Contains(TEXT("Scout")) &&
                    Detail.Contains(TEXT("Normal Move")) && Detail.Contains(TEXT("Remain Stationary"));
            }
            return Same(Prompt.Title, Stage == EView::SecondUnit ? TEXT("Select the next unit") : TEXT("Select the last unit")) &&
                Same(Prompt.Detail, TEXT("Submit now selects this unit. Only Remain Stationary is available in this preview."));
        }
        if (Stage == EView::MovementUnit || Stage == EView::MovementUnitB || Stage == EView::RoundTwo)
        {
            return (Groups.bReturnDamage ? Groups.MatchesSurvivors(View, MoveScouts) :
                Groups.MatchesUnit(Row, bTurnB ? MoveScoutsB : MoveScouts)) && Same(Prompt.Title, TEXT("Select the Scouts")) &&
                Same(Prompt.Detail, !bLater && !bRoundTwo && (!bTurnB || Groups.bBothFixed)
                    ? TEXT("Submit now selects the five Scouts. Choose Normal Move or Remain Stationary next.")
                    : TEXT("Submit now selects the five Scouts. Only Remain Stationary is available in this preview."));
        }
        if (Stage == EView::RoundTwoDeep)
        {
            return Groups.MatchesUnit(Row, MoveDeep) && Same(Prompt.Title, TEXT("Select Deep Strike")) &&
                Same(Prompt.Detail, TEXT("Submit now selects Deep Strike before the vehicle. Only Remain Stationary is available in this preview."));
        }
        if (Stage == EView::RoundTwoVehicle || Stage == EView::ReselectVehicle)
        {
            return Groups.MatchesUnit(Row, MoveVehicle) && Same(Prompt.Title, TEXT("Select the vehicle")) &&
                Same(Prompt.Detail, TEXT("Submit now selects the vehicle in Strategic Reserves. Choose Ingress next."));
        }
        if (!Same(Prompt.Detail, TEXT("Submit now selects this unit. Only Remain Stationary is available in this preview.")))
        { return false; }
        if (Stage == EView::SecondUnit)
        {
            return Same(Prompt.Title, TEXT("Select the next unit")) &&
                Groups.MatchesUnit(Row, MoveDeep) && Groups.MatchesUnit(View.Options[1], MoveVehicle);
        }
        return Stage == EView::LastUnit && Same(Prompt.Title, TEXT("Select the last unit")) &&
            Groups.MatchesUnit(Row, Groups.bDeepFirst ? MoveVehicle : MoveDeep);
    }

    bool Matches(const FLiveCoreState& View, EView Current, const TOptional<FLiveCoreActionPrompt>& Setup,
        const FMovementGroups& Groups, int32 Submitted)
    {
        const auto& Points = View.PublicPoints;
        const bool bAfterBEnd = Groups.bInRange && Current == EView::RoundTwo;
        const bool bAfterAEnd = Current == EView::RoundTwoMovementB;
        if (AfterScoutShooting(Current) || bAfterBEnd || bAfterAEnd)
        {
            const auto* Result = FAfterScoutEnd::Read(View, Current, Groups.OpeningSubsetCount != 0);
            if (!Result) { return false; }
            // A delivered unit choice stays MovementUnitB across refresh and handback.
            const bool bSameUnit = Stage == EView::MovementUnitB && Result->StartsMovementB() && CommandStep == Submitted;
            if (Current == EView::AfterBravery && !bSameUnit)
            {
                if (!CoherencyStage(Stage) || !EndPrompt || !EndPrompt->BraveryB() ||
                    !Result->StartsMovementB() || Submitted != CommandStep + 1) { return false; }
            }
            else if (Current == EView::AfterCoherency && !bSameUnit && (Stage != Current || CommandStep != Submitted))
            {
                if (!EndPrompt || !EndPrompt->CoherencyB() || Submitted < 1 || Submitted > 3 ||
                    Submitted != CommandStep + 1 || Stage != (Submitted == 1 ? EView::AfterScoutEnd : Current))
                { return false; }
            }
            else if (Current == EView::AfterReturn && Stage != Current)
            {
                if (Stage != EView::ReturnType || !EndPrompt || !EndPrompt->StartsMovementB()) { return false; }
            }
            else if ((Current == EView::ReturnGroups || Current == EView::AfterReturnHold) && Stage != Current)
            {
                if (Stage != EView::AfterReturn || !EndPrompt || EndPrompt->Round != 1) { return false; }
            }
            else if (Current == EView::ReturnRifle && (Stage != Current || CommandStep != Submitted))
            {
                if (!EndPrompt || EndPrompt->Round != 1 ||
                    (Stage == EView::AfterReturn ? Submitted != 0 || ReturnPrompt(View) != EReturnPrompt::Automatic :
                        Stage == EView::ReturnGroups ? Submitted != 1 :
                        Stage != Current || Submitted != CommandStep + 1)) { return false; }
            }
            else if (bAfterAEnd && Stage != Current)
            {
                if (Stage != EView::RoundTwoShooting || !EndPrompt || EndPrompt->Round != 2 ||
                    !Same(EndPrompt->Turn, A)) { return false; }
            }
            else if (bAfterBEnd && Stage != Current)
            {
                if (!EndPrompt || EndPrompt->Round != 1 ||
                    (Groups.bReturnDamage ? Stage != EView::ReturnRifle || Submitted != CommandStep + 1 :
                        Stage != EView::ShootingB || !EndPrompt->StartsMovementB())) { return false; }
            }
            else if (EndPrompt && EndPrompt != Result) { return false; }
            EndPrompt = Result;
            if (!bAfterAEnd && Result->StartsMovementB()) { Current = EView::MovementUnitB; }
        }
        const int32 CommandPoints = Current == EView::GameComplete ? 10 :
            Groups.PlacedRound ? 2 * Groups.PlacedRound - (TurnB(Current) ? 0 : 1) :
            EndPrompt ? EndPrompt->CommandPoints : RoundTwoAnswers(Current) >= 0 ? 3 :
            TurnB(Current) ? 2 : Battle(Current) ? 1 : 0;
        if (!Points || !Same(Points->SessionId, View.SessionId) || !Same(Points->ViewerPlayerId, View.ViewerPlayerId) ||
            Points->Revision != View.ProjectionRevision || Points->ProjectionVersion != View.ProjectionVersion ||
            Points->CommandA != CommandPoints || Points->CommandB != CommandPoints ||
            Points->VictoryA != 0 || Points->VictoryB != 0 || !Points->TurnEndAwards.IsEmpty() ||
            View.ScoutUnitOffer || View.NewOrders ||
            View.MissionReplacement || View.MovementOrder) { return false; }
        if (Current == EView::GameComplete) { return MatchesFinal(View); }
        if (View.FinalResult) { return false; }

        const bool bPrebattle = Prebattle(Current);
        const auto& CurrentOffer = CoherencyStage(Current) ? View.ScoutCoherencyOffer :
            AfterDraw(Current) ? View.OpeningKeepOffer :
            DrawPending(Current) ? View.OpeningDrawOffer :
            ShootingStage(Current) ? View.FixedShootingOffer : Movement(Current) ? View.FixedMovementOffer :
            bPrebattle ? View.PrebattleOffer : View.RedeployOffer;
        const bool bHidden = View.DecisionPresentation == Presentation::OpeningHiddenChoice;
        const bool bSameStep = Stage == Current && CommandStep == Submitted;
        if (Revision >= 0)
        {
            if (bSameStep)
            {
                if (View.ProjectionRevision != Revision || !Same(View.RequestId, Request) ||
                    (Offer && CurrentOffer == Offer)) { return false; }
            }
            // No event in a private-to-private transition is visible to the waiting viewer.
            else if (bWasHidden && bHidden ? View.ProjectionRevision != Revision : View.ProjectionRevision <= Revision)
            { return false; }
        }
        bWasHidden = bHidden;
        CommandStep = Submitted;
        if (!bSameStep && (DrawPending(Current) || AfterDraw(Current)) && !View.RequestId.IsEmpty())
        {
            if (CommandRequests.Contains(View.RequestId) || MovementRequests.Contains(View.RequestId)) { return false; }
            CommandRequests.Add(View.RequestId);
        }
        if (Current != Stage && Movement(Current) && !View.RequestId.IsEmpty())
        {
            if (MovementRequests.Contains(View.RequestId) || CommandRequests.Contains(View.RequestId)) { return false; }
            MovementRequests.Add(View.RequestId);
        }
        Stage = Current;
        Revision = View.ProjectionRevision;
        Request = View.RequestId;
        Offer = CurrentOffer;

        if (Battle(Stage)) { return MatchesBattle(View, Setup, Groups); }
        if (!Setup) { return false; }
        const auto& Prompt = *Setup;
        if (!Same(View.Phase, bPrebattle ? TEXT("setup / resolve_prebattle_actions") : TEXT("setup / redeploy_units")))
        { return false; }
        const bool bActorA = Stage == EView::RedeployA || Stage == EView::PrebattleA;
        if (!Same(View.ViewerPlayerId, bActorA ? A : B))
        {
            if (bPrebattle)
            {
                return NoChoice(View) && View.DecisionPresentation == Presentation::RedeploymentComplete &&
                    Same(Prompt.Title, TEXT("Redeployment complete")) && Same(Prompt.Detail, bActorA
                        ? TEXT("Hand off to Player A for pre-battle actions.") : TEXT("Hand off to Player B for pre-battle actions."));
            }
            return NoChoice(View) && View.DecisionPresentation == Presentation::DeploymentComplete &&
                Same(Prompt.Title, TEXT("Deployment complete")) && Same(Prompt.Detail, bActorA
                    ? TEXT("Hand off to Player A for redeployment.") : TEXT("Hand off to Player B for redeployment."));
        }
        const TCHAR* Choice = bPrebattle ? CompletePrebattle : CompleteRedeploys;
        const TCHAR* Label = bPrebattle ? TEXT("Complete Pre-battle Actions") : TEXT("Complete Redeploys");
        return View.DecisionPresentation == Presentation::FiniteOptions && Offer &&
            Same(View.RequestType, bPrebattle ? TEXT("select_prebattle_action") : TEXT("select_redeploy_unit")) &&
            Request.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
            View.Options.Num() == 1 && Same(View.Options[0].Id, Choice) && Same(View.Options[0].Label, Label) &&
            View.HasAvailableOption(Choice) && Same(View.FiniteOptionLabel(0), Label) &&
            Same(Prompt.Title, bPrebattle ? TEXT("Pre-battle actions") : TEXT("Redeploy units")) &&
            Same(Prompt.Detail, bPrebattle
                ? TEXT("Submit now leaves your Scouts in place and completes your pre-battle actions. This preview does not support Scout moves.")
                : TEXT("Submit now skips your redeployment and leaves your Scouts in place. This preview does not support repositioning."));
    }
};

// Per viewer from A's draw inclusive. Every answer triggers a projection
// and a Refresh for the sender. Each handoff also reads metadata, projects
// and refreshes for its recipient. These counts never use Core revisions.
struct FTacticalTraffic
{
    int32 Posts = 0, Metadata = 0, Projections = 0;

    bool Matches(int32 Sent, int32 Received) const
    {
        return Posts == Sent && Metadata == Received && Projections == 2 * (Sent + Received);
    }
};

class FFormationsCheck final : public IAutomationLatentCommand
{
public:
    FFormationsCheck(FAutomationTestBase* InTest, FString InEndpoint, EStop InStop)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Started(FPlatformTime::Seconds()), Stop(InStop)
    {
        AfterDeploymentA.Remaining = AfterDeploymentB.Remaining = OpeningGroupCount();
        Route.Append(SetupRoute, UE_ARRAY_COUNT(SetupRoute));
        if (UsesFixedOpening())
        {
            const auto Reaction = DeclinesOverwatch() ? EAction::Submit : EAction::Stop;
            AppendHandoff(Route, EView::MovementUnit, B);
            if (MovesScouts()) { AppendNormalRoute(Route, DeepFirst(), HoldsAfterNormal(), Reaction, DeclaresScouts()); }
            else { AppendStationaryRoute(Route, OpeningOrder(), Reaction); }
            if (ChoosesScoutType()) { AppendScoutType(Route, ScoutStop(), PlaysScoutOne()); }
            else if (DeclinesOverwatch())
            { AppendAfterDecline(Route, BothFixed(), PlaysSecondMovement(), PlacesVehicle(), DeepFirst(), CompletesGame(), RouteB()); }
        }
        else { AppendDrawRoute(Route, EView::TacticalDrawA, DrawsA()); }
    }

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->CreateAndStart(Endpoint);
            return false;
        }
        // Two-view checks through five rounds include long Core responses and over
        // 400 steps. This bounds the whole test, not an individual request.
        const double Limit = FinishesTwoSquads() ? 9000.0 : PlaysReturnVolley() ? 2200.0 :
            FinishesScoutGame() ? 4500.0 : CompletesGame() ? 2400.0 :
            (PlaysScoutTurn() || ChoosesReturnType() || PlaysScoutCoherency()) ? 1200.0 :
            (MixedMove() || PlaysScoutLoop()) ? 600.0 : PlacesVehicle() ? 330.0 : 240.0;
        if (FPlatformTime::Seconds() - Started > Limit)
        { return Finish(TEXT("Timeout. Discard this disposable game without retrying.")); }
        const auto& View = Session->GetState();
        if (bUnexpected) { return Finish(TEXT("Unexpected request, receipt or stale viewer data during dispatch.")); }
        if (View.bBusy) { return false; }
        if (Index == 0)
        {
            Id = View.SessionId;
            // Administrator creation and start are complete. Observe only the scripted player actions.
            if (Stop != EStop::Formations)
            {
                Session->OnChanged.BindLambda([this]
                {
                    Draft.OnSessionChanged(Session->GetState());
                    RifleReview.Cancel();
                });
            }
            StartObserving();
        }
        auto Step = Route[Index];
        // The receipt can belong to either player. Only the issued second
        // Movement list for two surviving squads can continue the quiet route.
        // All other successors still go through the return rifle stop checks.
        if (Step.View == EView::ReturnRifle && PlaysReturnVolley() && !OmitsReturnRifles() &&
            Same(View.Phase, TEXT("battle / movement")) && View.OpeningDestroyedScoutIds.Num() <= 2 &&
            View.OpeningDestroyedAlphaScoutIds.Num() <= 2)
        {
            // The RoundTwo view below checks the public header for round, turn and actor.
            if (!View.BattleTurn ||
                !ReturnGroups || ReturnRifle.Next != EReturnPrompt::None || ReturnRifle.Hits != 2 ||
                ReturnGroups->OptionIds.Num() != ReturnRifle.Earlier.Rifles + 1 ||
                ReturnRifle.Selected.Num() != ReturnRifle.Earlier.Rifles ||
                Step.Action != EAction::Refresh || Index == 0 || Route[Index - 1].View != EView::ReturnRifle ||
                Route[Index - 1].Action != EAction::Submit || !Same(Step.Player, ReturnRifle.Saves.IsEmpty() ? B : A))
            { return Finish(TEXT("Expected Core's round two Movement choice after the automatic last rifle.")); }
            // Replace only the as-yet unread final rifle views. Even the
            // shorter return-volley test verifies both views of A's offer.
            Route.SetNum(Index);
            if (Same(Step.Player, B)) { AppendHandoff(Route, EView::RoundTwo, B); }
            AppendRoundTwo(Route, PlaysScoutRoundTwo(), PlaysScoutArrival(), DeepFirst(), FinishesScoutGame(), PlaysScoutTurn());
            Step = Route[Index];
        }
        const bool bLater = Step.PlacedRound > 0;
        const bool bHidden = AfterDraw(Step.View) && Same(Step.Player, CommandB(Step.View) ? A : B) &&
            View.DecisionPresentation == Presentation::OpeningHiddenChoice;
        // The mover's committed 422 survives Refresh. Handoff clears it for both players.
        const bool bReplacement = Index > 0 && RecordedRejection(Route[Index - 1].Action);
        const bool bReselect = Step.View == EView::ReselectVehicle;
        const bool bRecorded = (Step.View == EView::NormalCorrection || Step.View == EView::NormalCorrectionB ||
            bReselect) && Same(Step.Player, TurnB(Step.View) ? B : A) &&
            (bReplacement || Step.Action == EAction::HandOff);
        if (!View.bHasSession || View.bHandoffPending || !Same(View.Endpoint, Endpoint) || !Same(View.SessionId, Id) ||
            !Access::SameGame(*Session, Id) || !Same(View.ViewerPlayerId, Step.Player))
        { return Finish(TEXT("Expected the original verified game and current player.")); }
        if (bRecorded ? !RejectionReceipt(View, bReselect) : !View.RecordedCommandError.IsEmpty())
        { return Finish(TEXT("Only the moving player may see a recorded rejection before handoff.")); }
        if (bRecorded && bReselect && !View.Status.Contains(TEXT("Select the vehicle and Ingress again")))
        { return Finish(TEXT("The rejected arrival must explain how to reselect the vehicle.")); }
        if (Step.View == EView::Locked)
        {
            if (!Locked(View, true)) { return Finish(TEXT("Expected one unbound proposal_invalid and a locked placement.")); }
            Diagnostic = View.Error;
        }
        else if (CoherencyStage(Step.View) && !View.Error.IsEmpty())
        {
            // Keep private payloads and error details out of the test report.
            if (View.Error.Contains(TEXT("Unsupported Core 49.5.0 opening")))
            { return Finish(TEXT("Core returned an unsupported projection after Shooting or a coherency choice.")); }
            if (View.Error.Contains(TEXT("verified opening checkpoint")))
            { return Finish(TEXT("The post-Shooting projection disagreed with the verified opening checkpoint.")); }
            return Finish(TEXT("The post-Shooting response failed validation before board checks."));
        }
        else if (AfterDraw(Step.View) && !View.Error.IsEmpty())
        {
            if (View.Error.Contains(TEXT("Unsupported Core 49.5.0 opening")))
            { return Finish(TEXT("Core returned an unsupported post-draw projection.")); }
            if (View.Error.Contains(TEXT("verified opening checkpoint")))
            { return Finish(TEXT("The post-draw projection did not match the command checkpoint.")); }
            return Finish(TEXT("The post-draw view failed validation before board checks."));
        }
        else if (!Warhammer::LiveCore::CanInspect(View) || View.bCanReconcile || View.LastHttpStatus != 200 ||
            !(Step.View == EView::Recovered ? Same(View.Error, Diagnostic) : bRecorded || View.Error.IsEmpty()) ||
            !Session->CanBeginPlayerHandoff() || !Session->CanRefresh() ||
            View.BattleTurn.IsValid() != (Battle(Step.View) && !bHidden) ||
            !View.bHasPublicArmyRosters || View.PublicArmyRosters.Num() != 2 ||
            View.Deployment.IsSet() != (Step.View == EView::Placement || Step.View == EView::SecondPlacement ||
                Step.View == EView::Recovered || (NormalEditor(Step.View) && Same(Step.Player, TurnB(Step.View) ? B : A)) ||
                (ArrivalEditor(Step.View) && Same(Step.Player, A))) ||
            !BoardMatches(View, Step))
        { return Finish(TEXT("Expected the current setup board and only the permitted editor.")); }
        if (!TransitionMatches(View, bRecorded)) { return Finish(TEXT("The delivered projection differs from its verified transition.")); }
        if (!MatchesStep(View, Step)) { return Finish(TEXT("Unexpected setup choice, mission, disclosure or prompt.")); }
        if ((BothFixed() || MixedMove()) && !MovementJournal(Step))
        { return Finish(TEXT("Expected this viewer's accepted requests and unchanged authority on each fresh delivery.")); }
        const bool bSubsetAttack = OpeningSubsetCount() &&
            (Step.View == EView::ScoutGroups || ScoutAttack(Step.View) || WoundsKept(Step.View) >= 0);
        const bool bAfterPartialEnd = EndsPartialVolley() && Step.View == EView::AfterScoutEnd;
        const bool bRetiredSubset = bSubsetAttack || bAfterPartialEnd || (OpeningSubsetCount() &&
            (Step.View == EView::ScoutDeclaration && Same(Step.Player, B)));
        if ((Step.View == EView::AfterHoldFire || bRetiredSubset) &&
            (!LastDeclaration || RifleReview.Holding() || RifleReview.Matches(LastDeclaration) ||
                !LiveCoreProtocol::MakeShootingCommand(View, *LastDeclaration, TEXT("stale-hold"), {},
                    ELiveCoreShootingChoice::HoldFire).IsEmpty() ||
                (bRetiredSubset && !LiveCoreProtocol::MakeShootingCommand(View, *LastDeclaration, TEXT("stale-subset"),
                    RifleClicks(*LastDeclaration)).IsEmpty()) ||
                !LiveCoreProtocol::MakeShootingCommand(View, *LastDeclaration, TEXT("stale-fire"), {0, 1, 2, 3, 4}).IsEmpty()))
        { return Finish(TEXT("Neither player may reuse a retired Scout declaration.")); }
        if (bRetiredSubset)
        {
            for (int32 I = 0; I < 5; ++I)
            {
                if (RifleReview.Includes(I) ||
                    Warhammer::LiveCore::FScoutRifleRow{LastDeclaration, I}.BearerIndex(View) != INDEX_NONE)
                { return Finish(TEXT("The previous rifle selection and bearer controls must be cleared.")); }
            }
        }
        if (bSubsetAttack && !CheckOpeningSubsetOffer(View, Step))
        { return Finish(TEXT("Expected only this viewer's current subset controls, with all earlier offers retired.")); }
        if (bAfterPartialEnd)
        {
            if (AfterDeploymentA.EndOffers.Num() != 4 || !AfterDeploymentB.EndOffers.IsEmpty())
            { return Finish(TEXT("Only A may receive the partial volley's End Shooting offer.")); }
            const int32 Before = Seen;
            Session->SubmitOption(EndShooting, AfterDeploymentA.EndOffers.Last());
            Session->SubmitOption(MoveDeep, AfterDeploymentA.EndOffers.Last());
            if (Seen != Before || View.bBusy || !View.Error.IsEmpty() || !NoChoice(View))
            { return Finish(TEXT("The retired End Shooting offer must be inert in both views.")); }
        }
        if (Same(Step.Player, A) && (View.HasOpeningScoutEnd() || View.HasOpeningDeepType()))
        {
            // The Scouts and Deep Strike share the same Normal option ID.
            // A stale button must be inert even after the same request returns.
            const bool bType = View.HasOpeningDeepType();
            const auto& Offers = bType ? AfterDeploymentA.DeepTypeOffers : AfterDeploymentA.EndOffers;
            const int32 Before = Seen;
            if (bType) { Session->SubmitOption(ShootNormal, AfterDeploymentA.ScoutTypeOffer); }
            if (Offers.Num() > 1)
            {
                const auto& Old = Offers[Offers.Num() - 2];
                Session->SubmitOption(bType ? ShootNormal : MoveDeep, Old);
                if (!bType) { Session->SubmitOption(EndShooting, Old); }
            }
            if (Seen != Before || View.bBusy || !View.Error.IsEmpty() ||
                View.HasAvailableOption(bType ? ShootNormal : MoveDeep) != (OpeningSubsetCount() == 0) ||
                View.HasAvailableOption(EndShooting) == bType ||
                Offers.IsEmpty() || View.FixedShootingOffer != Offers.Last() || !Same(View.RequestId, AfterDeploymentA.Request) ||
                ((Step.Action == EAction::Stop || Step.Action == EAction::Submit) && Offers.Num() != 4))
            { return Finish(TEXT("Expected only A's current Deep Strike or completion controls to work.")); }
        }
        const bool bScoutFinish = ChecksScoutFinish(Step);
        if (!bLater && ChecksScoutRoundTwo() && Step.View == EView::MovementUnit && Step.Action == EAction::Submit)
        { RoundOneScoutOffer = View.FixedMovementOffer; }
        if (bScoutFinish)
        {
            if (!CheckFinishOffer(View, Step))
            { return Finish(TEXT("Expected a fresh offer for the current player only, with earlier buttons retired.")); }
        }
        else if (View.HasOpeningScoutMovement() && RoundTwoAnswers(Step.View) >= 0)
        {
            // Each finite choice is delivered four times to A across refresh and handback.
            const int32 Prior = 4 * (RoundTwoAnswers(Step.View, DeepFirst()) - RoundTwoPlacements(Step.View, DeepFirst()));
            const auto Current = View.OpeningButtonOffer();
            if (!ChecksScoutRoundTwo() || !Same(Step.Player, A) || !RoundOneScoutOffer || !Current ||
                Current == RoundOneScoutOffer || Current != View.FixedMovementOffer || View.Options.Num() != 1 ||
                ScoutRoundTwoOffers.Contains(Current) || ScoutRoundTwoOffers.Num() < Prior ||
                ScoutRoundTwoOffers.Num() >= Prior + 4 || Prior >= 32)
            { return Finish(TEXT("Expected a fresh round two Movement offer for A.")); }
            // Repeated option IDs cannot revive a first-round or pre-refresh button.
            const int32 Before = Seen;
            const FString Choice = View.Options[0].Id;
            const FString PriorError = View.Error;
            if (!Prior) { Session->SubmitOption(Choice, RoundOneScoutOffer); }
            // The corrected selection and Ingress repeat the previous pair of
            // option IDs. Both original buttons must stay retired after the 422.
            if (Step.View == EView::ReselectVehicle || Step.View == EView::RetryIngress)
            {
                const auto Original = Step.View == EView::ReselectVehicle ? EView::RoundTwoVehicle : EView::RoundTwoVehicleAction;
                const int32 LastButton = 4 * (RoundTwoAnswers(Original) + 1) - 1;
                Session->SubmitOption(Choice, ScoutRoundTwoOffers[LastButton]);
            }
            if (ScoutRoundTwoOffers.Num() > Prior) { Session->SubmitOption(Choice, ScoutRoundTwoOffers.Last()); }
            if (Seen != Before || View.bBusy || !Same(View.Error, PriorError) || Current != View.OpeningButtonOffer() ||
                !View.HasAvailableOption(Choice) || !Same(View.RequestId, AfterDeploymentA.Request))
            { return Finish(TEXT("A stale button changed A's round two Movement choice.")); }
            ScoutRoundTwoOffers.Add(Current);
        }
        else if (View.HasOpeningScoutMovement())
        {
            const bool bSelection = Same(View.RequestType, TEXT("select_movement_unit"));
            const auto Current = View.OpeningButtonOffer();
            const int32 Prior = bSelection ? 0 : 4;
            if (!Same(Step.Player, B) || !Current || ScoutMovementOffers.Contains(Current) ||
                ScoutMovementOffers.Num() < Prior || ScoutMovementOffers.Num() >= Prior + 4)
            { return Finish(TEXT("Expected a fresh Movement offer for B's surviving Scouts.")); }
            if (ScoutMovementOffers.Num() > Prior)
            {
                // A refresh or handback must retire the previous button even
                // when the request alias and option ID are unchanged.
                const int32 Before = Seen;
                Session->SubmitOption(bSelection ? MoveScoutsB : Stay, ScoutMovementOffers.Last());
                if (Seen != Before || View.bBusy || !View.Error.IsEmpty() || Current != View.OpeningButtonOffer())
                { return Finish(TEXT("A stale Scout Movement button changed the current decision.")); }
            }
            ScoutMovementOffers.Add(Current);
        }
        if (!bScoutFinish && View.HasOpeningScoutEndA())
        {
            // Completion reuses the option ID offered to A and B in round one.
            // Neither old button nor a pre-refresh delivery can answer this prompt.
            const auto Current = View.OpeningButtonOffer();
            if (!PlaysScoutTurn() || Step.View != EView::RoundTwoShooting || !Same(Step.Player, A) ||
                !Current || ScoutEndOffersA.Contains(Current) || ScoutEndOffersA.Num() >= 4 ||
                AfterDeploymentA.EndOffers.Num() != 4 || ScoutEndOffersB.Num() != 4)
            { return Finish(TEXT("Expected a fresh End Shooting offer for A after vehicle arrival.")); }
            const int32 Before = Seen;
            Session->SubmitOption(EndShooting, AfterDeploymentA.EndOffers.Last());
            Session->SubmitOption(EndShooting, ScoutEndOffersB.Last());
            if (!ScoutEndOffersA.IsEmpty()) { Session->SubmitOption(EndShooting, ScoutEndOffersA.Last()); }
            if (Seen != Before || View.bBusy || !View.Error.IsEmpty() || Current != View.OpeningButtonOffer() ||
                !View.HasAvailableOption(EndShooting) || !Same(View.RequestId, AfterDeploymentA.Request))
            { return Finish(TEXT("A stale End Shooting button changed A's round two choice.")); }
            ScoutEndOffersA.Add(Current);
        }
        if (ChecksReturn(Step) && !CheckReturnOffer(View, Step))
        { return Finish(TEXT("Expected only the acting player's current Scout Shooting controls.")); }
        if (PlaysScoutCoherency() && (View.ScoutCoherencyOffer || Step.View == EView::AfterCoherency) &&
            !CheckCoherencyOffer(View, Step))
        { return Finish(TEXT("Expected only B's fresh coherency offer after the Scout volley.")); }
        if (PlaysScoutBravery() && CoherencyStage(Step.View) &&
            (View.InsaneBravery || View.DecisionPresentation == Presentation::ScoutBraveryPending))
        {
            if (!CheckBraveryOffer(View, Step))
            { return Finish(TEXT("Expected only B to review the current free Insane Bravery decline.")); }
            if (Step.Action == EAction::Stop)
            {
                auto Totals = FinishedRifles;
                Totals.Record(LastRifleStage);
                const bool bDirect = Step.View == EView::AfterScoutEnd;
                if (!Same(Step.Player, bDirect ? A : B) || !NoReceipt(View) || Index + 1 != Route.Num() ||
                    AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                    AfterDeploymentA.EndPrompt != AfterDeploymentB.EndPrompt || !ScoutMovementOffers.IsEmpty() ||
                    BraveryOffers.Num() != (bDirect ? 2 : 4) ||
                    !MatchesRifleTraffic(Totals, 1, CoherencyChoices.Num(), bDirect ? 0 : 1))
                { return Finish(TEXT("Expected both refreshed views of B's unanswered Insane Bravery choice.")); }
                // After a casualty B already has the fresh handback. Directly after A's skip, hand back to B first.
                Step.Action = bDirect ? EAction::HandOff : EAction::Submit;
                Route[Index] = Step;
                if (bDirect)
                {
                    Route.Add(FStep{B, Step.View, EAction::Refresh});
                    Route.Add(FStep{B, Step.View, EAction::Submit});
                }
                AppendCheckedChoice(Route, EView::AfterBravery, B, EAction::Stop);
            }
        }
        if (bDeclinedBravery)
        {
            const int32 Before = Seen;
            const auto Current = View.OpeningButtonOffer();
            if (BraveryOffers.Num() != 4 || !View.OpeningScoutsBattleShocked.IsSet() ||
                View.InsaneBravery || !NoReactionControls(View) ||
                BraveryReview.Confirm(*Session) || Session->DeclineStratagem(*BraveryOffers.Last()) ||
                !LiveCoreProtocol::MakeStratagemDecline(View, *BraveryOffers.Last(), TEXT("answered-bravery")).IsEmpty() ||
                Seen != Before || View.bBusy || !View.Error.IsEmpty() || Current != View.OpeningButtonOffer())
            { return Finish(TEXT("The answered Insane Bravery offer must stay retired during B's Movement.")); }
            if (!BattleShocked.IsSet()) { BattleShocked = View.OpeningScoutsBattleShocked; }
            if (*BattleShocked != *View.OpeningScoutsBattleShocked || !Same(View.OpeningScoutShockSummary(),
                *BattleShocked ? TEXT("B's Scouts are Battle-shocked.") : TEXT("B's Scouts passed Battle-shock.")))
            { return Finish(TEXT("Expected the same public Battle-shock result through B's Movement and handoffs.")); }
        }
        if ((Step.View == EView::AfterBravery || Step.View == EView::AfterCoherency) && Step.Action == EAction::Stop &&
            AfterDeploymentA.EndPrompt && AfterDeploymentA.EndPrompt->StartsMovementB())
        {
            auto Totals = FinishedRifles;
            Totals.Record(LastRifleStage);
            if (!PlaysScoutCoherency() || !Same(Step.Player, B) || !NoReceipt(View) || Index + 1 != Route.Num() ||
                bDeclinedBravery != (Step.View == EView::AfterBravery) || !CleanupCount() ||
                AfterDeploymentA.Stage != EView::MovementUnitB || AfterDeploymentB.Stage != EView::MovementUnitB ||
                AfterDeploymentA.EndPrompt != AfterDeploymentB.EndPrompt || ScoutMovementOffers.Num() != 4 ||
                !View.HasOpeningScoutMovement() || ScoutMovementOffers.Last() != View.OpeningButtonOffer() ||
                !MatchesRifleTraffic(Totals, 1, CleanupCount(), 1))
            { return Finish(TEXT("Expected both players at B's refreshed Scout selection after cleanup.")); }
            if (!PlaysScoutRecovery()) { return Finish(nullptr); }
            // B already received the handback. Use this viewer's current button once.
            Step = FStep{B, EView::MovementUnitB, EAction::Submit, MoveScoutsB};
            Route[Index] = Step;
            AppendScoutHold();
        }
        if (Step.View == EView::AfterCoherency && Step.Action == EAction::Stop)
        {
            auto Totals = FinishedRifles;
            Totals.Record(LastRifleStage);
            const auto* Result = AfterDeploymentA.EndPrompt;
            const int32 Answers = CoherencyChoices.Num();
            const bool bAgain = Result && Result->CoherencyB();
            const int32 Requests = Answers + (bAgain ? 1 : 0);
            if (!PlaysScoutCoherency() || !Same(Step.Player, B) || !NoReceipt(View) || Index + 1 != Route.Num() ||
                AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                !Result || Result != AfterDeploymentB.EndPrompt || !ScoutMovementOffers.IsEmpty() ||
                Answers < 1 || Requests > 3 || AfterDeploymentB.CoherencyRows.Num() != Requests ||
                AfterDeploymentB.CoherencyOffers.Num() != 4 * Requests || View.ScoutCoherencyOffer.IsValid() != bAgain ||
                !MatchesRifleTraffic(Totals, 1, Answers, 1))
            { return Finish(TEXT("Expected both refreshed views and one B answer per verified coherency casualty.")); }
            // The original pair stops after one answer even if B has another offer.
            if (!bAgain || !RepeatsScoutCoherency()) { return Finish(nullptr); }
            Step.Action = EAction::Submit;
            Route[Index] = Step;
            AppendCheckedChoice(Route, EView::AfterCoherency, B, EAction::Stop);
        }
        if (PlaysScoutCoherency() && Step.View == EView::AfterScoutEnd && Step.Action == EAction::Stop &&
            AfterDeploymentA.EndPrompt && AfterDeploymentA.EndPrompt->CoherencyB())
        {
            auto Totals = FinishedRifles;
            Totals.Record(LastRifleStage);
            if (!Same(Step.Player, A) || Index + 1 != Route.Num() || !NoReceipt(View) ||
                AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                AfterDeploymentA.EndPrompt != AfterDeploymentB.EndPrompt || !ScoutMovementOffers.IsEmpty() ||
                !CoherencyChoices.IsEmpty() || AfterDeploymentB.CoherencyRows.Num() != 1 ||
                AfterDeploymentB.CoherencyOffers.Num() != 2 || !MatchesRifleTraffic(Totals, 1))
            { return Finish(TEXT("Expected both players at B's first coherency choice after A skipped Deep Strike.")); }
            Step.Action = EAction::HandOff;
            Route[Index] = Step;
            Route.Add(FStep{B, Step.View, EAction::Refresh});
            Route.Add(FStep{B, Step.View, EAction::Submit});
            AppendCheckedChoice(Route, EView::AfterCoherency, B, EAction::Stop);
        }
        if (Step.View == EView::AfterScoutEnd && Step.Action == EAction::Stop)
        {
            const auto* Result = AfterDeploymentA.EndPrompt;
            const bool bMovementB = Result && Result->StartsMovementB();
            const auto ExpectedStage = bMovementB ? EView::MovementUnitB : Step.View;
            if (!EndsScoutShooting() || !Same(Step.Player, A) || Index + 1 != Route.Num() || !NoReceipt(View) ||
                !Result || Result != AfterDeploymentB.EndPrompt || ScoutMovementOffers.Num() != (bMovementB ? 2 : 0) ||
                AfterDeploymentA.Stage != ExpectedStage || AfterDeploymentB.Stage != ExpectedStage)
            { return Finish(TEXT("Expected both refreshed viewers at the same unanswered decision after Shooting.")); }
            if (!HoldsScoutsB() || !bMovementB) { return Finish(nullptr); }
            auto Totals = FinishedRifles;
            Totals.Record(LastRifleStage);
            if (!MatchesRifleTraffic(Totals, ShootsDeep() ? 2 : 1))
            { return Finish(TEXT("Expected no answer to B's Movement request after Shooting.")); }
            // Both views have checked the same prompt. Hand back to B and
            // refresh once more before submitting the issued Scout unit.
            Step.Action = EAction::HandOff;
            Route[Index] = Step;
            Route.Add(FStep{B, EView::MovementUnitB, EAction::Refresh});
            Route.Add(FStep{B, EView::MovementUnitB, EAction::Submit, MoveScoutsB});
            AppendScoutHold();
            if (DeclinesAfterScoutHold())
            {
                AppendHandoff(Route, EView::ShootingB, A);
                if (ChoosesReturnType())
                {
                    AppendCheckedChoice(Route, EView::ShootingB, B, EAction::Submit, MoveScoutsB);
                    AppendCheckedChoice(Route, EView::ReturnType, B, EAction::Submit, ShootNormal);
                    AppendCheckedChoice(Route, EView::AfterReturn, B, EAction::Stop);
                }
                else if (EndsShootingB())
                {
                    AppendCheckedChoice(Route, EView::ShootingB, B, EAction::Submit, EndShooting);
                    AppendHandoff(Route, EView::RoundTwo, B);
                    AppendRoundTwo(Route, PlaysScoutRoundTwo(), PlaysScoutArrival(), DeepFirst(), FinishesScoutGame(), PlaysScoutTurn());
                }
                else { AppendCheckedChoice(Route, EView::ShootingB, B, EAction::Stop); }
            }
        }

        if (Step.View == EView::ScoutUnit && Step.Action == EAction::Submit)
        {
            if (Commands.Num() != 4 || Posts != 4 || Metadata != 5 || Projections != 12)
            { return Finish(TEXT("Expected four player choices, five handoffs and three extra refreshes.")); }
            if (Stop == EStop::Formations) { return Finish(nullptr); }
        }
        if (Step.View == EView::AUnit && Step.Action == EAction::Submit)
        {
            if (Commands.Num() != 7 || Posts != 8 || Metadata != 6 || Projections != 19)
            { return Finish(TEXT("Expected five finite choices, two placements, one exact replay and six handoffs.")); }
            if (Stop == EStop::ScoutDeployment) { return Finish(nullptr); }
        }
        if (Step.View == EView::APlaced && Same(Step.Player, B) && Step.Action == EAction::HandOff)
        {
            if (Commands.Num() != 9 || Posts != 10 || Metadata != 9 || Projections != 27)
            { return Finish(TEXT("Expected only A's unit choice and placement after B's Scouts, plus three handoffs and three refreshes.")); }
            if (Stop == EStop::FirstADeep || Stop == EStop::FirstAScouts) { return Finish(nullptr); }
        }
        if (Step.View == EView::RedeployA && Same(Step.Player, B) && Step.Action == EAction::HandOff)
        {
            if (Commands.Num() != 11 || Posts != 12 || Metadata != 13 || Projections != 37)
            { return Finish(TEXT("Expected only A's remaining choice and placement, four handoffs and four refreshes before redeployment.")); }
            if (RangeBoard() && (!Same(FirstAUnit, DeepFirst() ? MoveDeep : MoveScouts) ||
                !Same(Offer.UnitId, DeepFirst() ? MoveScouts : MoveDeep) ||
                JournalA.Accepted.Num() != 6 || JournalB.Accepted.Num() != 2))
            { return Finish(TEXT("Expected both issued A groups in the requested deployment order before redeployment.")); }
            if (Stop == EStop::SecondADeep || Stop == EStop::SecondAScouts || StopsAfterFixedDeployment())
            { return Finish(nullptr); }
        }
        if (Step.View == EView::RedeployB && Step.Action == EAction::Submit)
        {
            if (Commands.Num() != 12 || Posts != 13 || Metadata != 17 || Projections != 47)
            { return Finish(TEXT("Only A should have completed redeployment before B's confirmation.")); }
        }
        if (Step.View == EView::PrebattleA && Same(Step.Player, A) && Step.Action == EAction::HandOff)
        {
            if (Commands.Num() != 13 || Posts != 14 || Metadata != 18 || Projections != 51)
            { return Finish(TEXT("Expected one pass per player and no answer to the first pre-battle action.")); }
            if (Stop == EStop::RedeployDeepFirst || Stop == EStop::RedeployScoutFirst) { return Finish(nullptr); }
        }
        if (Step.View == EView::PrebattleB && Step.Action == EAction::Submit)
        {
            if (Commands.Num() != 14 || Posts != 15 || Metadata != 23 || Projections != 63)
            { return Finish(TEXT("Only A should have completed pre-battle actions before B's confirmation.")); }
        }
        if ((bLater || bScoutFinish) && Step.Action == EAction::Submit)
        {
            int32 Before = DeepFirst() ? 38 : 36;
            if (bScoutFinish)
            {
                auto Totals = FinishedRifles;
                Totals.Record(LastRifleStage);
                const auto Opening = BeforeSecondRound();
                Before = 26 + Totals.Answers(OpeningGroupCount()) + Opening.ByA + Opening.ByB +
                    RoundTwoAnswers(EView::RoundTwoMovementB, DeepFirst());
                if (OverwatchStage(Step.View)) { ++LateDeclines; }
            }
            if (!(bScoutFinish ? FinishesScoutGame() : CompletesGame()) || !NoReceipt(View) ||
                AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                Commands.Num() != Before + LateAnswers || Posts != Commands.Num() + 1 ||
                LateAnswers >= (bScoutFinish ? 40 : 42))
            { return Finish(TEXT("Expected both viewers and a single current choice after the vehicle arrived.")); }
            ++LateAnswers;
        }
        if (Step.View == EView::GameComplete)
        {
            const bool bFinished = FinishesScoutGame() ?
                LateAnswers == 40 && LateDeclines == 7 && ScoutFinishOffers.Num() == 4 * 33 :
                CompletesGame() && LateAnswers == 42;
            if (!bFinished || !Session->ReturnToStartBinding() ||
                !View.OpeningChoices || !Access::FinalAuthority(*Session, RevealedMissions, Same(Step.Player, A) ? JournalA : JournalB))
            { return Finish(TEXT("Expected the same public Fixed missions and a verified read-only result.")); }
            if (FinishesScoutGame())
            {
                // Even B's last genuine End Shooting button is inert after the
                // terminal receipt, throughout refresh, handoff and fresh opens.
                const int32 Before = Seen;
                Session->SubmitOption(EndShooting, ScoutFinishOffers.Last());
                if (Seen != Before || View.bBusy || !View.Error.IsEmpty() || !View.FinalResult ||
                    View.OpeningButtonOffer() || View.WeaponGroups || View.OpeningScoutGroupCount ||
                    View.ScoutAllocation || View.ScoutArmour || View.ScoutAttackRoll || View.InsaneBravery ||
                    !NoChoice(View) || !NoReactionControls(View))
                { return Finish(TEXT("A completed game must never restore the last Shooting choice.")); }
            }
            if (Step.Action == EAction::Stop)
            {
                if (Index + 1 != Route.Num() || !NoReceipt(View) || (CompletesGame() && !CompletionCounts()))
                { return Finish(TEXT("Expected only read-only refreshes, handoffs and fresh opens after the final submission.")); }
                return Finish(nullptr);
            }
        }
        if (!bLater && Step.View == EView::MovementUnit && Step.Action == EAction::Submit)
        {
            if (!NoReceipt(View) || !MovementCounts(0))
            { return Finish(TEXT("Expected the original unanswered Movement choice after Refresh and handback.")); }
        }
        if (!bLater && Step.View == EView::MovementAction && Step.Action == EAction::Submit)
        {
            if (!NoReceipt(View) || !MovementCounts(1))
            { return Finish(TEXT("Expected one unit selection and no answer to A's movement action.")); }
        }
        if (NormalEditor(Step.View) && (Step.Action == EAction::Detour || Step.Action == EAction::Confirm))
        {
            if (!NoReceipt(View) || (TurnB(Step.View) ? !PostMovementCounts(Step) :
                    !MovementCounts(Step.View == EView::NormalPath ? 2 : 3)))
            { return Finish(TEXT("Expected the current five-Scout offer after Refresh and handback, without extra commands.")); }
        }
        if (!bLater && Step.View == EView::SecondUnit && (Step.Action == EAction::Submit || Step.Action == EAction::Stop))
        {
            const bool bStop = MovesScouts() && !HoldsAfterNormal();
            if (!Same(Step.Player, A) || !NoReceipt(View) || !MovementCounts(2) ||
                AfterDeploymentB.Stage != EView::SecondUnit || (Step.Action == EAction::Stop) != bStop ||
                (bStop && Index + 1 != Route.Num()))
            { return Finish(TEXT("Expected A's refreshed, unanswered choice between the two remaining units.")); }
            if (MovesScouts() && !NormalCounts(Step, 10))
            { return Finish(TEXT("Expected only A's Scout selection, Normal Move and reviewed paths.")); }
            if (bStop) { return Finish(nullptr); }
        }
        if (!bLater && Step.View == EView::SecondAction && Step.Action == EAction::Submit)
        {
            if (!MovementCounts(3))
            { return Finish(TEXT("Expected only A's second selection before holding that unit.")); }
        }
        if (!bLater && Step.View == EView::LastUnit && Step.Action == EAction::Submit)
        {
            if (!MovementCounts(4))
            { return Finish(TEXT("Expected the last unit to await an explicit selection.")); }
        }
        if (!bLater && Step.View == EView::LastAction && Step.Action == EAction::Submit)
        {
            if (!MovementCounts(5))
            { return Finish(TEXT("Expected only A's last selection before holding that unit.")); }
        }
        if (PlaysScoutRecovery() && Step.View == EView::FireOverwatchA && CleanupCount())
        {
            const int32 Before = Seen;
            if (ScoutMovementOffers.Num() != 8 || !NoChoice(View) || !NoReactionControls(View))
            { return Finish(TEXT("The Fire Overwatch decision after cleanup must remain read-only.")); }
            Session->SubmitOption(MoveScoutsB, ScoutMovementOffers[3]);
            Session->SubmitOption(Stay, ScoutMovementOffers.Last());
            if (Seen != Before || View.bBusy || !View.Error.IsEmpty() || !NoChoice(View) || !NoReactionControls(View))
            { return Finish(TEXT("Retired Movement controls changed the unanswered Fire Overwatch choice.")); }
        }
        else if (OverwatchStage(Step.View) &&
            UsesFixedOpening() && Same(Step.Player, TurnB(Step.View) ? A : B))
        {
            // Exercise stale offers locally even when stopping before the current decline.
            const auto Stale = [&](const TSharedPtr<const FLiveCoreDeclineOffer>& Old)
            {
                return Old && View.Overwatch && Old != View.Overwatch && Old->Opening != View.Overwatch->Opening &&
                    Old->Revision == View.ProjectionRevision && Same(Old->RequestId, View.RequestId) &&
                    Same(Old->ViewerId, View.ViewerPlayerId) &&
                    LiveCoreProtocol::MakeStratagemDecline(View, *Old, TEXT("stale-decline")).IsEmpty();
            };
            if (LastDecline && !Stale(LastDecline))
            { return Finish(TEXT("A refreshed Fire Overwatch decision must retire the previous offer.")); }
            if (Step.Action == EAction::HandOff) { BeforeHandOff = View.Overwatch; }
            if (Step.Action == EAction::Submit || Step.Action == EAction::Stop)
            {
                if (!Stale(BeforeHandOff) || BeforeHandOff->ProjectionVersion != View.ProjectionVersion ||
                    (!bLater && Step.View == EView::FireOverwatch && !MovementCounts(6)))
                { return Finish(TEXT("Expected a fresh Fire Overwatch offer after Refresh and handback.")); }
            }
            if (PlaysScoutArrival() && Step.View == EView::ArrivalReaction)
            {
                if (!RoundOneDeclineB || !View.Overwatch || RoundOneDeclineB->Revision >= View.ProjectionRevision ||
                    Same(RoundOneDeclineB->RequestId, View.RequestId) ||
                    !LiveCoreProtocol::MakeStratagemDecline(View, *RoundOneDeclineB, TEXT("stale-round")).IsEmpty())
                { return Finish(TEXT("B's first Fire Overwatch window must stay retired in round two.")); }
            }
            LastDecline = View.Overwatch;
            if (MovesB() && Step.View == EView::FireOverwatchA &&
                (Step.Action == EAction::Stop || Step.Action == EAction::Submit))
            {
                const bool bStop = RouteB() == EScoutRouteB::MoveToReaction;
                if ((Step.Action == EAction::Stop) != bStop || (Index + 1 == Route.Num()) != bStop ||
                    !NoReceipt(View) || AfterDeploymentB.Stage != Step.View || !PostMovementCounts(Step) ||
                    JournalA.Accepted.Num() != 15 || JournalB.Accepted.Num() != 7 + BPathSubmissions(Step))
                { return Finish(TEXT("Expected both views at A's free decline after one accepted move by B.")); }
                if (bStop) { return Finish(nullptr); }
            }
        }
        if (Step.View == EView::FireOverwatch && !DeclinesOverwatch())
        {
            if (Step.Action == EAction::Submit) { return Finish(TEXT("This opening must leave Fire Overwatch unanswered.")); }
            if (Step.Action == EAction::Stop)
            {
                if (!Same(Step.Player, B) || !NoReceipt(View) || !MovementCounts(6) ||
                    AfterDeploymentA.Stage != EView::FireOverwatch || Index + 1 != Route.Num())
                { return Finish(TEXT("Expected both refreshed views and B's unanswered Fire Overwatch.")); }
                if (HoldsAfterNormal() && !NormalCounts(Step, 14))
                { return Finish(TEXT("Expected only A's two selections and two holds after moving the Scouts.")); }
                if (HoldsAfterNormal() && UsesFixedOpening())
                {
                    // Check the current free decline locally. Never dispatch it.
                    const FString Unsent = TEXT("unsubmitted-decline");
                    if (!View.Overwatch || !Access::DeclineWire(
                        LiveCoreProtocol::MakeStratagemDecline(View, *View.Overwatch, Unsent), Unsent, *View.Overwatch))
                    { return Finish(TEXT("Expected a free decline with no target or payment.")); }
                }
                return Finish(nullptr);
            }
        }
        if (!bLater && Step.View == EView::Shooting && Same(Step.Player, A))
        {
            if (Step.Action == EAction::HandOff && !PostMovementCounts(Step))
            { return Finish(TEXT("Expected one free Fire Overwatch decline and no answer to A's Shooting choice.")); }
            if (Step.Action == EAction::Submit && !PostMovementCounts(Step))
            { return Finish(TEXT("Expected the same unanswered Shooting choice after Refresh and handback.")); }
        }
        if (Step.View == EView::DeepType && Step.Action == EAction::Submit)
        {
            // A has selected the last shooter. Its type is still unanswered.
            auto Totals = FinishedRifles;
            Totals.Record(LastRifleStage);
            if (!ShootsDeep() || !Same(Step.Player, A) || !NoReceipt(View) || !Step.Choice || !Same(Step.Choice, ShootNormal) ||
                AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                AfterDeploymentA.EndOffers.Num() != 4 || AfterDeploymentA.DeepTypeOffers.Num() != 4 ||
                !MatchesRifleTraffic(Totals, 1))
            { return Finish(TEXT("Expected one Deep Strike selection before choosing Normal Shooting.")); }
        }
        else if (!bLater && ChoosesScoutType() && ShootingStageA(Step.View) &&
            (Step.Action == EAction::Submit || Step.Action == EAction::Stop))
        {
            const int32 Kept = WoundsKept(Step.View);
            const int32 Saves = SavesKept(Step.View);
            const int32 Defences = DefenderAnswers(Step.View);
            const int32 Allocations = ScoutAllocations(Step.View);
            const bool bDefender = Same(Step.Player, B);
            const bool bCheckpoint = Step.View == ScoutStop() || (KeepsScoutWounds() && Kept > 0);
            const int32 Declared = OpeningGroupCount();
            const int32 Answers = FinishedRifles.StageOffset(Declared, Step.View) + ScoutShootingAnswers(Step.View);
            const int32 ByB = FinishedRifles.Saves + FinishedRifles.Allocations + Defences;
            const bool bRifleComplete = Kept >= 0 && (View.OpeningScoutGroupCount > 0 || DeepOnly(View));
            const int32 GroupDeliveries = Step.View == EView::ScoutGroups ? 4 :
                (Kept >= 0 || ScoutAttack(Step.View)) ? 4 * FMath::Min(Declared - 1, FinishedRifles.Rifles + 1) +
                    (bRifleComplete && View.OpeningScoutGroupCount > 1 ? (bDefender ? 2 : 4) : 0) : 0;
            if ((bDefender ? !KeepsScoutSaves() || Kept <= 0 : Defences != 0 && !(PlaysScoutLoop() && bRifleComplete)) ||
                AfterDeploymentA.GroupOffers.Num() != GroupDeliveries || !AfterDeploymentB.GroupOffers.IsEmpty() ||
                AfterDeploymentA.Health != AfterDeploymentB.Health ||
                (Allocations && (!AllocatesScout() || AfterDeploymentA.SelectedWounds != AfterDeploymentB.SelectedWounds)) ||
                !NoReceipt(View) || AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                (Step.Action == EAction::Stop) != bCheckpoint || !PostMovementCounts(Step) ||
                JournalA.Accepted.Num() != 14 + PathSubmissions(Step) + Answers - ByB ||
                JournalB.Accepted.Num() != 5 + ByB)
            { return Finish(TEXT("Expected both refreshed views and one command per answered Shooting choice.")); }
            const int32 PriorRolls = 2 * FinishedRifles.Rifles + FinishedRifles.Wounds;
            if (ScoutAttack(Step.View) && AfterDeploymentA.RollOffers.Num() != 4 * (PriorRolls + ScoutAttack(Step.View)))
            { return Finish(TEXT("Expected four fresh offers per hit across Refresh and handback.")); }
            if (Kept >= 0)
            {
                const auto Next = AfterDeploymentA.ScoutCheckpoint();
                const bool bWound = Next == Presentation::ScoutWoundPending;
                const bool bSave = Next == Presentation::ScoutArmourPending;
                const bool bAllocate = Next == Presentation::ScoutAllocationPending;
                // On A's return, B has seen the first save twice. Two more
                // deliveries on B's handback must carry fresh offer objects.
                const int32 SaveOffers = 4 * (FinishedRifles.Saves + Saves) + (bSave ? (bDefender ? 4 : 2) : 0);
                const int32 LastHitOffers = View.OpeningScoutGroupCount == 1 ? (bDefender ? 2 : 4) : 0;
                if (Next != AfterDeploymentB.ScoutCheckpoint() || bWound != View.OpeningScoutWound.IsSet() ||
                    (bDefender && (bSave || bAllocate)) != View.OpeningScoutSave.IsSet() ||
                    (bAllocate && (!bDefender || !Saves || !Same(View.RequestType, AllocateModel))) ||
                    !AfterDeploymentA.AllocationOffers.IsEmpty() ||
                    AfterDeploymentB.AllocationOffers.Num() != 4 * (FinishedRifles.Allocations + Allocations + (bAllocate ? 1 : 0)) ||
                    AfterDeploymentA.RollOffers.Num() != 4 * (PriorRolls + 2 + Kept + (bWound ? 1 : 0)) + LastHitOffers ||
                    AfterDeploymentB.RollOffers.Num() != SaveOffers)
                { return Finish(TEXT("Expected both histories to agree and fresh offers only for the acting player.")); }
                if (Next == Presentation::ScoutTargetReplacementPending)
                {
                    if (HoldsScoutsB())
                    {
                        return Finish(*FString::Printf(TEXT("%s-INCOMPLETE order=%s next=target-replacement-unanswered round=1 b-answers=0"),
                            ScoutHoldMarker(), DeepFirst() ? TEXT("deep-first") : TEXT("scout-first")));
                    }
                    return Finish(TEXT("Core interrupted Scout shooting with select_target_replacement. Both views remain read-only and the rifle series is incomplete."));
                }
                if (bSave)
                {
                    // Core rolls the batch before either answer. Check the
                    // attack number on each issued window, including two alone.
                    if (Saves >= Kept || Saves >= 2 || !AfterDeploymentB.SaveDice[Saves])
                    { return Finish(TEXT("Expected at most one armour choice per issued wound.")); }
                    const int32 Attack = AfterDeploymentB.SaveAttacks[Saves];
                    if (Attack != AfterDeploymentA.WoundAttacks[0] && (Kept != 2 || Attack != AfterDeploymentA.WoundAttacks[1]))
                    { return Finish(TEXT("B's armour die must refer to an issued wound for the selected rifle.")); }
                }
                // Extend the route only after the current request survives
                // both handoffs. The hit-only tests leave this offer unanswered.
                if (KeepsScoutWounds() && bWound)
                {
                    if (Kept >= 2 || Index + 1 != Route.Num())
                    { return Finish(TEXT("Unexpected extra Scout wound request.")); }
                    Step.Action = EAction::Submit;
                    Step.Choice = KeepDie;
                    Route[Index] = Step;
                    AppendCheckedChoice(Route, Kept == 0 ? EView::AfterFirstWound : EView::AfterSecondWound, A, EAction::Stop);
                }
                else if (KeepsScoutSaves() && bSave)
                {
                    if (Index + 1 != Route.Num()) { return Finish(TEXT("Unexpected queued answer to B's armour save.")); }
                    if (!bDefender)
                    {
                        Step.Action = EAction::HandOff;
                        Route[Index] = Step;
                        Route.Add(FStep{B, Step.View, EAction::Refresh});
                        Route.Add(FStep{B, Step.View, EAction::Stop});
                    }
                    else
                    {
                        Step.Action = EAction::Submit;
                        Step.Choice = KeepDie;
                        Route[Index] = Step;
                        const EView Result = Saves ? EView::AfterSecondSave :
                            Kept == 1 ? EView::AfterSaveFromOneWound : EView::AfterSaveFromTwoWounds;
                        AppendCheckedChoice(Route, Result, B, EAction::Stop);
                    }
                }
                else if (bAllocate && (Allocations == 0 ? AllocatesScout() : AllocatesSecondScout()))
                {
                    if (Index + 1 != Route.Num() || ChosenScouts.Num() != Allocations ||
                        (Allocations && (Step.View != EView::AfterAllocationTwoSaves ||
                            AfterDeploymentB.SelectedWounds.Num() != 1 || AfterDeploymentB.SelectedWounds[0] != 2)))
                    { return Finish(TEXT("Expected B's first choice or a new offer after an intact first Scout.")); }
                    Step.Action = EAction::Submit;
                    Route[Index] = Step;
                    const EView Result = Allocations ? EView::AfterSecondAllocation : Saves == 2 ? EView::AfterAllocationTwoSaves :
                        Kept == 1 ? EView::AfterAllocationOneWound : EView::AfterAllocationTwoWounds;
                    AppendCheckedChoice(Route, Result, B, EAction::Stop);
                }
                else if (PlaysScoutLoop() && bRifleComplete)
                {
                    const int32 Groups = View.OpeningScoutGroupCount;
                    if (Index + 1 != Route.Num() || Next != AfterRifle(Groups) ||
                        Groups != Declared - 1 - FinishedRifles.Rifles || Groups < ScoutGroupsAtStop())
                    { return Finish(TEXT("Expected exactly one fewer group after resolving a rifle.")); }
                    // Finish each rifle with A's refreshed view, even if B
                    // answered last or the next decision is read-only.
                    if (bDefender)
                    {
                        Step.Action = EAction::HandOff;
                        Route[Index] = Step;
                        Route.Add(FStep{A, Step.View, EAction::Refresh});
                        Route.Add(FStep{A, Step.View, EAction::Stop});
                    }
                    else if (Groups > ScoutGroupsAtStop())
                    {
                        Step.Action = EAction::Submit;
                        if (Groups == 1) { Step.Choice = KeepDie; }
                        Route[Index] = Step;
                        AppendScoutShots(Route, Groups == 1);
                    }
                    else if (EndsScoutShooting())
                    {
                        if (Groups != 0 || FinishedRifles.Rifles != Declared - 1 || !View.HasOpeningScoutEnd() ||
                            (EndsPartialVolley() && (ShootsDeep() || !View.HasAvailableOption(EndShooting) ||
                                View.HasAvailableOption(MoveDeep))))
                        { return Finish(TEXT("Expected A's End Shooting offer after the last declared rifle.")); }
                        LastRifleStage = Step.View;
                        Step.Action = EAction::Submit;
                        Step.Choice = ShootsDeep() ? MoveDeep : EndShooting;
                        Route[Index] = Step;
                        if (ShootsDeep()) { AppendCheckedChoice(Route, EView::DeepType, A, EAction::Submit, ShootNormal); }
                        AppendCheckedChoice(Route, EView::AfterScoutEnd, A, EAction::Stop);
                    }
                }
            }
            if (Step.Action == EAction::Stop)
            {
                if (Index + 1 != Route.Num()) { return Finish(TEXT("The next Shooting decision must stay unanswered.")); }
                return Finish(nullptr);
            }
            if (Step.View == EView::Shooting) { ShooterSelection = View.RequestId; }
        }
        if (!bLater && (TurnB(Step.View) || AfterReturnType(Step.View)) && BothFixed() &&
            (Step.Action == EAction::Submit || (HoldsScoutsB() && Step.Action == EAction::Stop)))
        {
            if (!NoReceipt(View)) { return Finish(TEXT("Expected a fresh delivery after handback.")); }
            if (HoldsScoutsB())
            {
                auto Totals = FinishedRifles;
                Totals.Record(LastRifleStage);
                if (Step.View == EView::FireOverwatchA)
                {
                    const bool bReadOnly = PlaysScoutRecovery() && CleanupCount() > 0;
                    if (!Same(Step.Player, A) || View.Overwatch.IsValid() == bReadOnly ||
                        (Step.Action == EAction::Submit) != DeclinesAfterScoutHold() ||
                        AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                        ScoutMovementOffers.Num() != 8 || AfterDeploymentB.MovementRequests.Num() != 2 ||
                        !MatchesRifleTraffic(Totals, ShootsDeep() ? 2 : 1, CleanupCount() + 2, 2))
                    { return Finish(TEXT("Expected A's Fire Overwatch after B holds the surviving Scouts.")); }
                    if (Step.Action == EAction::Stop)
                    {
                        if (bReadOnly)
                        {
                            return Finish(Index + 1 == Route.Num() ? nullptr :
                                TEXT("Unexpected continuation after B's stationary action."));
                        }
                        // On the direct route verify the available decline without dispatching it.
                        const FString Unsent = TEXT("unsubmitted-decline");
                        if (Index + 1 != Route.Num() || !Access::DeclineWire(
                            LiveCoreProtocol::MakeStratagemDecline(View, *View.Overwatch, Unsent), Unsent, *View.Overwatch))
                        { return Finish(TEXT("Expected A's unanswered Fire Overwatch with no target or payment.")); }
                        return Finish(nullptr);
                    }
                }
                else if (Step.View == EView::ShootingB)
                {
                    const bool bSubmit = EndsShootingB() || ChoosesReturnType();
                    if (!DeclinesAfterScoutHold() || !Same(Step.Player, B) || !View.HasOpeningScoutEndB() ||
                        AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                        ScoutEndOffersB.Num() != 4 || ScoutEndOffersB.Last() != View.OpeningButtonOffer() ||
                        !MatchesRifleTraffic(Totals, 3, 2, 3) || (Step.Action == EAction::Submit) != bSubmit ||
                        (bSubmit ? !Step.Choice || !Same(Step.Choice, ChoosesReturnType() ? MoveScoutsB : EndShooting) :
                            Index + 1 != Route.Num()))
                    { return Finish(TEXT("Expected B's current Scouts and End Shooting choices after A's free decline.")); }
                    if (Step.Action == EAction::Stop) { return Finish(nullptr); }
                }
                else if (Step.View == EView::ReturnRifle)
                {
                    const auto* Prompt = AfterDeploymentA.EndPrompt;
                    const bool bActing = Prompt && Same(Step.Player, Prompt->Actor);
                    const TCHAR* LastActor = ReturnRifle.Saves.IsEmpty() ? B : A;
                    const bool bActorSwitch = Prompt && !Same(Prompt->Actor, LastActor);
                    const bool bGroups = ReturnRifle.Next == EReturnPrompt::Groups;
                    const int32 ActiveReads = bActing ? 4 : 2;
                    if (!ChecksReturnRifle() || !Prompt || Prompt != AfterDeploymentB.EndPrompt ||
                        ReturnTypeOffers.Num() != 4 ||
                        ReturnGroupOffers.Num() != 4 * ReturnRifle.Selected.Num() + (bGroups ? ActiveReads : 0) ||
                        ReturnRifle.Offers.Num() != ReturnRifle.RollOffers() +
                            (bGroups || ReturnRifle.Terminal() ? 0 : ActiveReads) ||
                        AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                        Step.Action != EAction::Stop || Index + 1 != Route.Num() ||
                        ReturnRifle.ActorReads != ActiveReads ||
                        ReturnRifle.ObserverReads != (bActorSwitch ? 4 : 2) ||
                        !MatchesRifleTraffic(Totals, 3 + ReturnRifle.ByA(), 5 + ReturnRifle.ByB(),
                            3 + ReturnRifle.Changes(Same(Step.Player, A))))
                    { return Finish(TEXT("Expected both views of the same return rifle choice and one command per answer.")); }
                    if (!bActing)
                    {
                        // Return to the actual actor even when the new choice
                        // is a read-only interruption or A's next phase.
                        if (!bActorSwitch) { return Finish(TEXT("Unexpected change of actor during B's rifle.")); }
                        Step.Action = EAction::HandOff;
                        Route[Index] = Step;
                        Route.Add(FStep{Prompt->Actor, Step.View, EAction::Refresh});
                        Route.Add(FStep{Prompt->Actor, Step.View, EAction::Stop});
                    }
                    else if (ReturnRifle.Terminal() || !PlaysReturnRifle() || (ReturnRifle.Done() && !PlaysReturnVolley()))
                    {
                        if (PlaysReturnRifle() ? ReturnRifle.Hits != 2 :
                            ReturnRifle.Answers() != 1 || ReturnRifle.Next != EReturnPrompt::Hit ||
                            ReturnRifle.Offers.Last() != View.FixedShootingOffer)
                        { return Finish(TEXT("Unexpected stop after selecting B's rifle.")); }
                        return Finish(nullptr);
                    }
                    else
                    {
                        Step.Action = EAction::Submit;
                        Step.Choice = bGroups || ReturnRifle.Next == EReturnPrompt::Allocation ? nullptr : KeepDie;
                        Route[Index] = Step;
                        AppendCheckedChoice(Route, Step.View, Step.Player, EAction::Stop);
                    }
                }
                else if (Step.View == EView::ReturnType || AfterReturnType(Step.View))
                {
                    const bool bType = Step.View == EView::ReturnType;
                    const bool bGroups = Step.View == EView::ReturnGroups;
                    const bool bHeld = Step.View == EView::AfterReturnHold;
                    if (!ChoosesReturnType() || !Same(Step.Player, B) || AfterDeploymentA.Stage != Step.View ||
                        AfterDeploymentB.Stage != Step.View || ReturnTypeOffers.Num() != 4 ||
                        !MatchesRifleTraffic(Totals, 3, bType ? 3 : (bGroups || bHeld) ? 5 : 4, 3) ||
                        Step.Action != (bType ? EAction::Submit : EAction::Stop) ||
                        (bType && (!Step.Choice || !Same(Step.Choice, ShootNormal) ||
                            ReturnTypeOffers.Last() != View.OpeningButtonOffer())) ||
                        (bGroups && (!DeclaresReturn() || ReturnGroupOffers.Num() != 4 ||
                            ReturnGroupOffers.Last() != View.OpeningButtonOffer())) ||
                        (View.Shooting && ReturnDeclarations.Num() != 4) || (!bType && Index + 1 != Route.Num()))
                    { return Finish(TEXT("Expected only B's issued Scout choices through the requested stop.")); }
                    if (bHeld) { return Finish(nullptr); }
                    if (!bType)
                    {
                        if (!DeclaresReturn() || (bGroups && !ChecksReturnRifle())) { return Finish(nullptr); }
                        if (!bGroups && (!View.Shooting || ReturnDeclarations.Last() != View.Shooting))
                        {
                            return Finish(*FString::Printf(
                                TEXT("%s-INCOMPLETE B has no supported Scout declaration."), ScoutHoldMarker()));
                        }
                        Step.Action = EAction::Submit;
                        Route[Index] = Step;
                        // The empty declaration and the single automatic group both bypass group selection.
                        const auto NextView = HoldsReturnFire() ? EView::AfterReturnHold :
                            bGroups || PlaysReturnOne() ? EView::ReturnRifle : EView::ReturnGroups;
                        AppendCheckedChoice(Route, NextView, B, EAction::Stop);
                    }
                }
                else
                {
                    const int32 Answers = Step.View == EView::MovementActionB ? 1 : 0;
                    if (Step.Action != EAction::Submit || !View.HasOpeningScoutMovement() || !Same(Step.Player, B) ||
                        (Step.View != EView::MovementUnitB && Step.View != EView::MovementActionB) ||
                        ScoutMovementOffers.Num() != 4 * (Answers + 1) ||
                        !MatchesRifleTraffic(Totals, ShootsDeep() ? 2 : 1, CleanupCount() + Answers, 1))
                    { return Finish(TEXT("Expected only B's current Scout selection or stationary action.")); }
                }
            }
            else if (!PostMovementCounts(Step))
            { return Finish(TEXT("Expected one answer per issued choice before the next action on B's turn.")); }
        }
        const int32 SecondRound = RoundTwoAnswers(Step.View, DeepFirst());
        const bool bRoundTwoChoice = !bLater && SecondRound >= 0 && (Step.Action == EAction::Submit ||
            Step.Action == EAction::Stop || Step.Action == EAction::Confirm || Step.Action == EAction::BeyondEdge);
        if (ChecksScoutRoundTwo() && bRoundTwoChoice)
        {
            auto Totals = FinishedRifles;
            Totals.Record(LastRifleStage);
            const auto Opening = BeforeSecondRound();
            if (PlaysReturnVolley() && (ReturnRifle.Next != EReturnPrompt::Complete ||
                ReturnRifle.ActorReads != 4 || ReturnRifle.ObserverReads != (ReturnRifle.Saves.IsEmpty() ? 4 : 2) ||
                ReturnRifle.Offers.Num() != ReturnRifle.RollOffers() ||
                ReturnGroupOffers.Num() != 4 * ReturnRifle.Selected.Num() ||
                JournalA.ReturnRequests.Num() != 4 + ReturnRifle.Answers() ||
                JournalB.ReturnRequests.Num() != 4 + ReturnRifle.Answers()))
            { return Finish(TEXT("Expected both players to verify the final return rifle and A's Movement offer.")); }
            const bool bReaction = Step.View == EView::ArrivalReaction;
            const bool bShooting = Step.View == EView::RoundTwoShooting;
            const bool bMovementB = Step.View == EView::RoundTwoMovementB;
            const bool bStop = PlaysScoutTurn() ? bMovementB && !FinishesScoutGame() : PlaysScoutArrival() ? bReaction :
                PlaysScoutRoundTwo() ? Step.View == EView::RoundTwoVehicleAction : Step.View == EView::RoundTwo;
            const int32 Placements = RoundTwoPlacements(Step.View, DeepFirst());
            const bool bFiniteMove = !ArrivalEditor(Step.View) && !VehicleArrived(Step.View);
            const int32 Moves = VehicleArrived(Step.View) ? RoundTwoAnswers(EView::ArrivalReaction, DeepFirst()) : SecondRound;
            // The extended route changes actor at the reaction, Shooting and the unanswered Movement choice.
            const int32 Changes = PlaysScoutTurn() && VehicleArrived(Step.View) ? 1 + SecondRound - Moves : 0;
            const int32 ByB = bShooting || bMovementB ? 1 : 0;
            if (!Same(Step.Player, PlaysScoutTurn() && (bReaction || bMovementB) ? B : A) || !NoReceipt(View) ||
                AfterDeploymentA.Stage != Step.View || AfterDeploymentB.Stage != Step.View ||
                (Step.Action == EAction::Stop) != bStop || JournalA.Placements != Placements || JournalB.Placements != 0 ||
                (!JournalB.ObservedFailure.IsEmpty() != (DeepFirst() && Placements > 0)) ||
                ScoutRoundTwoOffers.Num() != 4 * (Moves - Placements + (bFiniteMove ? 1 : 0)) ||
                ScoutEndOffersA.Num() != 4 * ByB ||
                (bReaction && PlaysScoutTurn() && (Step.Action != EAction::Submit || !View.Overwatch)) ||
                (bShooting && (Step.Action != EAction::Submit || !Step.Choice || !Same(Step.Choice, EndShooting))) ||
                (bMovementB && (!View.HasOpeningScoutMovement() || !Step.Choice || !Same(Step.Choice, MoveScoutsB) ||
                    ScoutFinishOffers.Num() != 4 || ScoutFinishOffers.Last() != View.OpeningButtonOffer())) ||
                (bFiniteMove ? ScoutRoundTwoOffers.Last() != View.OpeningButtonOffer() :
                    bShooting ? ScoutEndOffersA.Last() != View.OpeningButtonOffer() :
                    !bMovementB && View.OpeningButtonOffer().IsValid()) ||
                !MatchesRifleTraffic(Totals, Opening.ByA + SecondRound - ByB, Opening.ByB + ByB, Opening.Changes + Changes) ||
                (bStop && Index + 1 != Route.Num()))
            { return Finish(TEXT("Expected exactly the issued round two answers after B completed Shooting.")); }
            if (bStop) { return Finish(nullptr); }
        }
        else if (bRoundTwoChoice)
        {
            const bool bStop = !PlaysSecondMovement() || (Step.View == EView::RoundTwoVehicleAction && !PlacesVehicle()) ||
                Step.View == EView::ArrivalReaction;
            if (!PlaysToRoundTwo() || !Same(Step.Player, A) || !NoReceipt(View) ||
                AfterDeploymentB.Stage != Step.View || !PostMovementCounts(Step) ||
                (Step.Action == EAction::Stop) != bStop || (bStop && Index + 1 != Route.Num()) ||
                JournalA.Accepted.Num() != 16 + PathSubmissions(Step) + SecondRound ||
                JournalB.Accepted.Num() != 8 + BPathSubmissions(Step))
            { return Finish(TEXT("Expected both refreshed views and exactly one command per round-two Movement answer.")); }
            if (bStop) { return Finish(nullptr); }
        }
        if (DrawPending(Step.View) && Same(Step.Player, CommandB(Step.View) ? B : A))
        {
            if (Step.Action == EAction::HandOff) { BeforeDrawHandOff = View.OpeningDrawOffer; }
            if (Step.Action == EAction::Submit &&
                (!BeforeDrawHandOff || BeforeDrawHandOff == View.OpeningDrawOffer || !NoReceipt(View)))
            { return Finish(TEXT("Expected a fresh draw offer after Refresh and handback.")); }
            if (Step.Action == EAction::Submit && CommandB(Step.View) &&
                (Commands.Num() != 23 || Posts != 24 || Metadata != 45 || Projections != 125))
            { return Finish(TEXT("Expected one End Shooting command and no answer to B's draw.")); }
            if (Step.Action == EAction::Submit && !CommandB(Step.View) &&
                (Commands.Num() != 15 || Posts != 16 || Metadata != 26 || Projections != 71))
            { return Finish(TEXT("Expected both pre-battle completions and no answer to A's draw.")); }
        }
        if (AfterDraw(Step.View) && Step.Action == EAction::Stop)
        {
            // Preserve the exact draw checkpoint. Each answer then adds a POST,
            // its projection, two handoffs and three refreshes. An actor change
            // adds one more handoff and refresh before the next submission.
            const int32 Expected = (DrawsA() ? 16 : 24) + Command.Submitted;
            if (!NoReceipt(View) || !Command.bSawA || !Command.bSawB ||
                Commands.Num() != Expected || Posts != Expected + 1 ||
                Metadata != (DrawsA() ? 28 : 47) + 2 * Command.Submitted + Command.ExtraHandoffs ||
                Projections != (DrawsA() ? 77 : 131) + 6 * Command.Submitted + 2 * Command.ExtraHandoffs)
            { return Finish(TEXT("Expected both refreshed views and exactly one command per answered request.")); }
            if (Command.bReplacement)
            {
                if (DrawsA() || !Command.bOrders || !Same(Step.Player, B) ||
                    Command.WaitingFor != Presentation::OpeningCommandComplete)
                { return Finish(TEXT("Expected two separate declines and no answer to the first Movement request.")); }
                return Finish(nullptr);
            }
            if (Command.Submitted >= FTacticalCommand::MaxChoices || Command.Choice.IsEmpty())
            { return Finish(TEXT("Missing or excessive Command choices. Discard the disposable game.")); }
            if (View.OpeningKeepOffer) { Step.Action = EAction::Submit; }
            else
            {
                Step.Action = EAction::HandOff;
                const TCHAR* Actor = Same(Step.Player, A) ? B : A;
                Route.Add(FStep{Actor, Step.View, EAction::Refresh});
                Route.Add(FStep{Actor, Step.View, EAction::Submit});
                ++Command.ExtraHandoffs;
            }
            Route[Index].Action = Step.Action;
        }
        if (Step.Action == EAction::Stop)
        {
            if (Step.View != EView::TacticalDrawA || !Same(Step.Player, A) || !NoReceipt(View) ||
                Commands.Num() != 15 || Posts != 16 || Metadata != 24 || Projections != 67)
            { return Finish(TEXT("Expected one pre-battle completion per player and no answer to A's Tactical draw.")); }
            return Finish(nullptr);
        }
        PreviousRequest = View.RequestId;
        Revision = View.ProjectionRevision;
        Delivery = View.ProjectionVersion;
        LocalCount = View.AcceptedActionCount;
        Seen = 0;
        ++Index;
        if (NormalEditor(Step.View) && Same(Step.Player, TurnB(Step.View) ? B : A) &&
            !ReviewNormal(*View.Deployment, Step.Action == EAction::Detour, bReplacement))
        { return Finish(TEXT("Expected a fresh review of the five current Scout paths with no dispatch.")); }
        if (ArrivalEditor(Step.View) && Same(Step.Player, A) && !ReviewArrival(*View.Deployment, Step.View))
        { return Finish(TEXT("Expected a single current Strategic Reserves review and no stale submission.")); }
        if (Step.View == EView::AfterReturn && PlaysReturnSubset() && View.Shooting && View.Shooting->EligibleCount < 3)
        { return Finish(TEXT("P5-RETURN-SUBSET495-INCOMPLETE B needs at least three eligible Scout rifles.")); }
        if (View.Shooting && (Step.View == EView::ScoutDeclaration || DeclaresReturn()) && !ReviewRifles(View, Step))
        { return Finish(TEXT("Expected a fresh review of the issued Scout shooting choice.")); }
        if (Step.Action == EAction::Reopen)
        {
            Session->Shutdown();
            if (Seen || !Retired(View) || !View.MissionSummary.IsEmpty())
            { return Finish(TEXT("Closing a completed view must discard the result without dispatching.")); }
            Session = FLiveCoreSession::Create();
            StartObserving();
            Session->OpenExistingSession(Endpoint, Id, Route[Index].Player);
        }
        else if (Step.Action == EAction::HandOff)
        {
            if (View.Deployment && !NormalEditor(Step.View) && !ArrivalEditor(Step.View) &&
                (!RejectOldReview(*View.Deployment) || !Review(*View.Deployment)))
            { return Finish(TEXT("Refresh must retire the old review before A can review the fresh delivery.")); }
            if (!Session->BeginPlayerHandoff() || Seen != 0 || !Curtain(View, Route[Index].Player) ||
                !DraftCleared() || RifleReview.Holding() || View.bBusy)
            { return Finish(TEXT("Handoff must clear the entire view before Ready and send nothing.")); }
            Session->ContinuePlayerHandoff();
        }
        else if (Step.Action == EAction::Refresh)
        {
            if (View.Deployment && !NormalEditor(Step.View) && !ArrivalEditor(Step.View) &&
                !PrepareReview(*View.Deployment, Step.View == EView::SecondPlacement))
            { return Finish(TEXT("A partial row or cancelled review must leave the original offer unanswered.")); }
            Session->Refresh();
        }
        else if (Step.Action == EAction::Reconcile) { Session->ReconcileUnknown(); }
        else if (NormalEditor(Step.View))
        {
            if (!Same(Step.Player, TurnB(Step.View) ? B : A) ||
                (Step.Action != EAction::Detour && Step.Action != EAction::Confirm))
            { return Finish(TEXT("Only the moving player may confirm a Scout path review.")); }
            Draft.Stage = FDeploymentDraft::EStage::Submitted;
            if (!Session->SubmitDeployment(NormalOffer, NormalPoses))
            { return Finish(TEXT("Expected one explicit confirmation of the reviewed paths.")); }
        }
        else if (ArrivalEditor(Step.View))
        {
            if (!Same(Step.Player, A) || (Step.Action != EAction::BeyondEdge && Step.Action != EAction::Confirm) ||
                (Step.Action == EAction::BeyondEdge) != (DeepFirst() && Step.View == EView::VehiclePlacement))
            { return Finish(TEXT("Only A may confirm the reviewed vehicle. Only the Deep Strike first route tries Y 55.")); }
            Draft.Stage = FDeploymentDraft::EStage::Submitted;
            if (!Session->SubmitDeployment(ArrivalOffer, ArrivalPoses))
            { return Finish(TEXT("Expected one explicit Strategic Reserves confirmation.")); }
        }
        else if (Step.Action == EAction::SubmitInvalid || Step.Action == EAction::Confirm)
        {
            if (!SubmitPlacement(*View.Deployment, Step.View))
            { return Finish(TEXT("Expected a fresh review of the current player's complete issued group.")); }
        }
        else if (OverwatchStage(Step.View))
        {
            if (!LastDecline || LastDecline != View.Overwatch || !Session->DeclineStratagem(*LastDecline) ||
                !Access::PendingOpeningDecline(*Session, *LastDecline, Commands, false))
            { return Finish(TEXT("Expected the reacting player's retained one-key decline without a target.")); }
            if (!bLater && PlaysScoutArrival() && Step.View == EView::FireOverwatch) { RoundOneDeclineB = LastDecline; }
            LastDecline.Reset();
            BeforeHandOff.Reset();
        }
        else if (View.InsaneBravery)
        {
            if (!PlaysScoutBravery() || bDeclinedBravery || !Same(Step.Player, B) || Step.Action != EAction::Submit ||
                !NoReceipt(View) || BraveryOffers.Num() != 4 || BraveryOffers.Last() != View.InsaneBravery ||
                !BraveryReview.Matches(View) || !BraveryReview.Confirm(*Session) ||
                !Access::PendingOpeningDecline(*Session, *BraveryOffers.Last(), Commands, true) ||
                BraveryReview.Confirm(*Session))
            { return Finish(TEXT("Expected one confirmed Insane Bravery decline with no target or payment.")); }
            bDeclinedBravery = true;
        }
        else if (Step.View == EView::ScoutDeclaration || Step.View == EView::AfterReturn)
        {
            const auto Reviewed = View.Shooting;
            const bool bReturn = Step.View == EView::AfterReturn;
            const bool bHold = bReturn ? HoldsReturnFire() : HoldsFire();
            if (!Same(Step.Player, bReturn ? B : A) || Step.Action != EAction::Submit || !Reviewed ||
                (bReturn && !DeclaresReturn()) || !RifleReview.Matches(Reviewed) ||
                RifleReview.Holding() != bHold || !RifleReview.Confirm(*Session) ||
                !Access::PendingDeclaration(*Session, *Reviewed, Commands, bHold,
                    bHold ? TArray<int32>{} : RifleClicks(*Reviewed)) ||
                RifleReview.Confirm(*Session) ||
                (bHold && Session->SubmitShooting(*Reviewed, {}, ELiveCoreShootingChoice::HoldFire)))
            { return Finish(TEXT("Expected one retained declaration matching the reviewed Scout choice.")); }
        }
        else
        {
            const TCHAR* Expected = AfterDraw(Step.View) ? *Command.Choice : Step.Choice;
            if (Step.View == EView::Missions) { Expected = MissionFor(Step.Player).Choice; }
            if (Step.View == EView::AUnit) { Expected = DeepFirst() ? ADeepChoice : AScoutChoice; }
            if (Step.View == EView::RemainingAUnit) { Expected = DeepFirst() ? AScoutChoice : ADeepChoice; }
            const bool bReturnGroup = Step.View == EView::ReturnGroups ||
                (Step.View == EView::ReturnRifle && ReturnRifle.Next == EReturnPrompt::Groups);
            const bool bGroup = !bReturnGroup && View.OpeningScoutGroupCount > 1;
            const bool bLastHit = Step.View != EView::ReturnRifle && View.OpeningScoutGroupCount == 1;
            if (bReturnGroup)
            {
                // B's selected rifle must not advance A's completed rifle history.
                if (!ChecksReturnRifle() || PlaysReturnOne() || !Same(Step.Player, B) || Step.Action != EAction::Submit ||
                    !View.HasOpeningReturnGroups() || !ReturnGroups || View.Options.Num() < 2 ||
                    ReturnGroups->OptionIds.Num() - ReturnRifle.Selected.Num() != View.Options.Num() ||
                    ReturnGroupOffers.Num() != 4 * (ReturnRifle.Selected.Num() + 1) ||
                    ReturnGroupOffers.Last() != View.OpeningButtonOffer())
                { return Finish(TEXT("Expected B's refreshed choice of a declared Scout rifle.")); }
                Expected = *(DeepFirst() ? View.Options.Last().Id : View.Options[0].Id);
            }
            if (bLastHit && (!PlaysScoutLast() || !Same(Step.Player, A) || Step.Action != EAction::Submit ||
                !Step.Choice || !Same(Step.Choice, KeepDie) || AfterDeploymentA.FiredGroups.Num() != OpeningGroupCount() - 1 ||
                AfterDeploymentA.RollOffers.IsEmpty() || AfterDeploymentA.RollOffers.Last() != View.FixedShootingOffer))
            { return Finish(TEXT("Expected A's fresh offer to keep the first hit of the automatic rifle.")); }
            if (bGroup)
            {
                const int32 Count = View.OpeningScoutGroupCount;
                if (!ChoosesScoutGroup() || !Same(Step.Player, A) || Step.Action != EAction::Submit ||
                    Count <= ScoutGroupsAtStop() || Count != OpeningGroupCount() - AfterDeploymentA.FiredGroups.Num() ||
                    View.Options.Num() != Count || (Count != OpeningGroupCount() && !PlaysScoutLoop()) ||
                    AfterDeploymentA.GroupOffers.IsEmpty() ||
                    AfterDeploymentA.GroupOffers.Last() != View.FixedShootingOffer)
                { return Finish(TEXT("Expected A's fresh choice of at least two rifles before the requested stop.")); }
                Expected = *View.Options[DeepFirst() ? Count - 1 : 0].Id;
            }
            if (Step.View == EView::ReturnRifle && !bReturnGroup)
            {
                if (!PlaysReturnRifle() || ReturnRifle.Terminal() || ReturnRifle.Offers.IsEmpty() ||
                    ReturnRifle.Offers.Last() != View.FixedShootingOffer)
                { return Finish(TEXT("Only a fresh return rifle offer can be answered.")); }
                if (ReturnRifle.Next == EReturnPrompt::Allocation)
                {
                    const bool bLast = DeepFirst() != (ReturnRifle.Chosen.Num() == 1);
                    Expected = *(bLast ? View.Options.Last().Id : View.Options[0].Id);
                }
            }
            else if (Same(View.RequestType, AllocateModel))
            {
                const int32 Allocations = ScoutAllocations(Step.View);
                const int32 Living = 5 - View.OpeningDestroyedScoutIds.Num();
                if (!AllocatesScout() || !Same(Step.Player, B) || Step.Action != EAction::Submit ||
                    ChosenScouts.Num() != Allocations || Living < 2 || View.Options.Num() != Living ||
                    AfterDeploymentB.AllocationIds.Num() != Living ||
                    AfterDeploymentB.AllocationOffers.Num() != 4 * (FinishedRifles.Allocations + Allocations + 1) ||
                    AfterDeploymentB.AllocationOffers.Last() != View.FixedShootingOffer)
                { return Finish(TEXT("Expected B's refreshed choice among the surviving Scouts.")); }
                // The original routes alternate ends of the list. Only the new
                // formation prefers the fifth Scout across successive rifles.
                const int32 Position = PlaysScoutCoherency() ? CoherencyDefender(View) :
                    DeepFirst() != (Allocations == 1) ? Living - 1 : 0;
                if (!View.Options.IsValidIndex(Position)) { return Finish(TEXT("Expected an issued defender.")); }
                const auto& IdOffered = View.Options[Position].Id;
                if (!Same(IdOffered, AfterDeploymentB.AllocationIds[Position]) ||
                    (!RepeatsScoutCoherency() && ChosenScouts.Contains(IdOffered)))
                { return Finish(TEXT("Expected the selected Scout from B's current issued list.")); }
                ChosenScouts.Add(IdOffered);
                Expected = *ChosenScouts.Last();
            }
            else if (CoherencyStage(Step.View))
            {
                const int32 Answers = CoherencyChoices.Num();
                if (!PlaysScoutCoherency() || !Same(Step.Player, B) || Step.Action != EAction::Submit ||
                    !Same(View.RequestType, RemoveScout) || !View.ScoutCoherencyOffer || !NoReceipt(View) ||
                    BMembers.Num() != 5 || Answers >= (RepeatsScoutCoherency() ? 3 : 1) ||
                    (Step.View == EView::AfterScoutEnd) != (Answers == 0) ||
                    AfterDeploymentB.CoherencyRows.Num() != Answers + 1 ||
                    AfterDeploymentB.CoherencyOffers.Num() != 4 * (Answers + 1) ||
                    AfterDeploymentB.CoherencyOffers.Last() != View.OpeningButtonOffer())
                { return Finish(TEXT("Expected one fresh choice from B's issued survivors.")); }
                const auto& Issued = AfterDeploymentB.CoherencyRows.Last();
                if (Issued.Num() < 2) { return Finish(TEXT("Expected at least two surviving Scouts.")); }
                // Only the original Scout-first game prefers the rear Scout.
                // The repeat tests leave it in place when Core offers another survivor.
                const bool bRear = !RepeatsScoutCoherency() && !DeepFirst();
                const auto* Preferred = Issued.FindByPredicate([&](const FString& Candidate)
                { return Same(Candidate, BMembers[2].ModelId) == bRear; });
                CoherencyChoices.Add(Preferred ? *Preferred : Issued[0]);
                Expected = *CoherencyChoices.Last();
            }
            const auto* Row = View.Options.FindByPredicate([&](const auto& Item) { return Same(Item.Id, Expected); });
            if (!Row || !View.HasAvailableOption(Row->Id)) { return Finish(TEXT("Missing issued choice.")); }
            const FString Offered = Row->Id;
            if (AfterDraw(Step.View))
            {
                if (!Command.Advance(View))
                { return Finish(TEXT("Expected a fresh issued Command option for the current player.")); }
                if (DrawsA() && Command.bReplacement)
                {
                    if (MovesScouts()) { AppendNormalRoute(Route, DeepFirst(), true, EAction::Stop); }
                    else { AppendStationaryRoute(Route, OpeningOrder(), EAction::Stop); }
                }
                else { AppendCheckedChoice(Route, Step.View, Step.Player, EAction::Stop); }
            }
            if (bGroup ? OpeningSubsetCount() > 0 :
                ScoutAttack(Step.View) || WoundsKept(Step.View) >= 0 || Step.View == EView::DeepType)
            {
                const auto Current = View.FixedShootingOffer;
                Session->SubmitOption(Offered, Current);
            }
            else if (View.ScoutCoherencyOffer || View.HasOpeningScoutMovement() || View.HasOpeningScoutEndB() ||
                View.HasOpeningScoutEndA() || View.HasOpeningReturnType() || bReturnGroup || Step.View == EView::ReturnRifle)
            { Session->SubmitOption(Offered, View.OpeningButtonOffer()); }
            else { Session->SubmitOption(Offered); }
            const bool bBoardChoice = Step.View == EView::ScoutUnit || Step.View == EView::AUnit ||
                Step.View == EView::RemainingAUnit || AfterDeployment(Step.View);
            if (!Access::PendingChoice(*Session, Id, Step.Player, Revision, PreviousRequest, Offered, bBoardChoice, Commands))
            { return Finish(TEXT("Expected a fresh retained command for the exact viewer, revision and issued IDs.")); }
            if (Step.View == EView::ReturnGroups && !ReturnRifle.Select(Offered, DeepFirst()))
            { return Finish(TEXT("Expected the requested end of B's original group list.")); }
            if (Step.View == EView::ReturnRifle && !ReturnRifle.Record(Offered, DeepFirst()))
            { return Finish(TEXT("Unexpected die or recipient for the selected return rifle.")); }
            if (bGroup || bLastHit)
            {
                // A singleton goes directly from declaration to its first hit. No prior rifle finished.
                if (WoundsKept(Step.View) >= 0) { FinishedRifles.Record(Step.View); }
                if (bGroup) { AfterDeploymentA.FiredGroups.Add(Offered); }
                AfterDeploymentA.StartRifle();
                AfterDeploymentB.StartRifle();
                ChosenScouts.Reset();
            }
        }
        const auto& Pending = Session->GetState(); // A fresh reopen replaced the previous session.
        if (!Pending.bBusy || !Retired(Pending) || Seen != 1 || bUnexpected || Session->CanBeginPlayerHandoff() ||
            RifleReview.Matches(LastDeclaration) ||
            (!ReturnDeclarations.IsEmpty() && RifleReview.Matches(ReturnDeclarations.Last())))
        { return Finish(TEXT("Expected one initial dispatch and immediate retirement of the old controls.")); }
        return false;
    }

private:
    void AppendScoutHold()
    {
        AppendCheckedChoice(Route, EView::MovementActionB, B, EAction::Submit, Stay);
        AppendHandoff(Route, EView::FireOverwatchA, B);
        AppendCheckedChoice(Route, EView::FireOverwatchA, A, DeclinesAfterScoutHold() ? EAction::Submit : EAction::Stop);
    }

    int32 CoherencyDefender(const FLiveCoreState& View) const
    {
        // Prefer the Scout at (2.8, 15.2) while keeping the rear one for cleanup.
        // Core may force other allocations. Never submit a choice for those.
        if (BMembers.Num() != 5) { return INDEX_NONE; }
        int32 First = INDEX_NONE, Rear = INDEX_NONE;
        for (int32 I = 0; I < View.Options.Num(); ++I)
        {
            const auto& Candidate = View.Options[I].Id;
            // In the repeat route, apply the same preference to every fresh offer.
            if (!RepeatsScoutCoherency() && ChosenScouts.Contains(Candidate)) { continue; }
            if (Same(Candidate, BMembers[4].ModelId)) { return I; }
            if (Same(Candidate, BMembers[2].ModelId)) { Rear = I; }
            else if (First == INDEX_NONE) { First = I; }
        }
        return First == INDEX_NONE ? Rear : First;
    }

    bool CheckBraveryOffer(const FLiveCoreState& View, const FStep& Step)
    {
        const int32 Before = Seen;
        // Keep a review from the previous delivery and try it again after Refresh and handoff.
        if (bDeclinedBravery || BraveryReview.Matches(View) || BraveryReview.Confirm(*Session)) { return false; }
        BraveryReview.Cancel();
        const auto& Current = View.InsaneBravery;
        for (const auto& Old : BraveryOffers)
        {
            if ((Current && (Old == Current || Old->Opening == Current->Opening || Old->Revision != Current->Revision ||
                    !Same(Old->RequestId, Current->RequestId))) ||
                !LiveCoreProtocol::MakeStratagemDecline(View, *Old, TEXT("stale-bravery")).IsEmpty()) { return false; }
        }
        if (Same(Step.Player, A))
        {
            return !Current && NoChoice(View) && NoReactionControls(View) && !BraveryReview.Begin(View) &&
                Seen == Before && !View.bBusy && View.Error.IsEmpty();
        }
        if (!Current || BraveryOffers.Num() >= 4 || Session->DeclineStratagem(*Current) ||
            BraveryReview.BeginInsaneBravery(View) || !BraveryReview.Begin(View) || !BraveryReview.Matches(View))
        { return false; }
        BraveryReview.Cancel();
        if (BraveryReview.Confirm(*Session) || !BraveryReview.Begin(View) || BraveryReview.Begin(View) ||
            Seen != Before || View.bBusy || !View.Error.IsEmpty()) { return false; }
        BraveryOffers.Add(Current);
        return true;
    }

    bool CheckCoherencyOffer(const FLiveCoreState& View, const FStep& Step)
    {
        const auto Current = View.OpeningButtonOffer();
        const auto& Offers = AfterDeploymentB.CoherencyOffers;
        const int32 Prior = 4 * CoherencyChoices.Num();
        const int32 Before = Seen;
        if (!View.ScoutCoherencyOffer)
        {
            // A handoff or the end of cleanup must leave the last button inert.
            const auto Bravery = View.InsaneBravery;
            const bool bSelect = View.HasOpeningScoutMovement();
            if (!Prior || !Offers.IsValidIndex(Prior - 1) || Current.IsValid() != bSelect ||
                (!Bravery && !bSelect && !NoChoice(View))) { return false; }
            Session->SubmitOption(CoherencyChoices.Last(), Offers[Prior - 1]);
            return Seen == Before && !View.bBusy && View.Error.IsEmpty() &&
                (Bravery ? View.InsaneBravery == Bravery : bSelect ?
                    Current == View.OpeningButtonOffer() && View.HasAvailableOption(MoveScoutsB) : NoChoice(View));
        }
        const int32 DeliveryCount = Offers.Num() - Prior;
        if (!Same(Step.Player, B) || !CoherencyStage(Step.View) || !Current ||
            DeliveryCount < 1 || DeliveryCount > 4 || Offers.Last() != Current || View.Options.IsEmpty() ||
            AfterDeploymentB.CoherencyRows.Num() != CoherencyChoices.Num() + 1 ||
            NoReceipt(View) != (Prior == 0 || DeliveryCount > 2)) { return false; }
        // The allocation and cleanup may offer exactly the same model ID.
        // Neither a retired allocation nor a previous delivery may remove it.
        const FString Choice = View.Options[0].Id;
        if (!AfterDeploymentB.AllocationOffers.IsEmpty())
        { Session->SubmitOption(Choice, AfterDeploymentB.AllocationOffers.Last()); }
        if (Prior) { Session->SubmitOption(Choice, Offers[Prior - 1]); }
        if (DeliveryCount > 1) { Session->SubmitOption(Choice, Offers[Offers.Num() - 2]); }
        return Seen == Before && !View.bBusy && View.Error.IsEmpty() && View.OpeningButtonOffer() == Current &&
            View.HasAvailableOption(Choice) && Same(View.RequestId, AfterDeploymentB.Request);
    }

    bool ChecksReturn(const FStep& Step) const
    {
        return !Step.PlacedRound && DeclinesAfterScoutHold() && (Step.View == EView::ShootingB ||
            Step.View == EView::ReturnType || AfterReturnType(Step.View) ||
            (Step.View == EView::RoundTwo && PlaysReturnVolley()));
    }

    bool CheckReturnGroups(const FLiveCoreState& View)
    {
        const auto& Groups = View.WeaponGroups;
        const int32 Count = View.Options.Num();
        if (!Groups || !View.HasOpeningReturnGroups() || Count < 2 || Count > 5 || ReturnDeclarations.Num() != 4 ||
            JournalB.ReturnRequests.Num() != 4 + ReturnRifle.Answers() ||
            !Same(View.RequestId, JournalB.ReturnRequests.Last()) || !Same(View.RequestType, TEXT("select_attack_weapon_group")) ||
            !Same(Groups->RequestId, View.RequestId) || !Same(Groups->ViewerId, B) || !Same(Groups->SessionId, Id) ||
            !Same(TEXT("session-") + Groups->SquadGameId, Id) || Groups->Revision != View.ProjectionRevision ||
            Groups->ProjectionVersion != View.ProjectionVersion || Groups->bOverwatchSnap ||
            Groups->InPhaseSquad != ELiveCoreInPhaseSquad::Normal || !Same(Groups->ShooterId, MoveScoutsB) ||
            !Same(Groups->TargetId, MoveScouts) || Groups->OptionIds.Num() != Count || Groups->OptionLabels.Num() != Count ||
            (ReturnGroups && ReturnGroups->OptionIds.Num() != Count + ReturnRifle.Selected.Num()) ||
            (!ReturnRifle.CurrentOrder.IsEmpty() && ReturnRifle.CurrentOrder.Num() != Count)) { return false; }

        // Core may reorder group options, but no omitted bearer may appear.
        TArray<FString> Positions;
        TSet<FString> Ids;
        const auto& Declaration = *ReturnDeclarations.Last();
        for (const int32 Pick : RifleClicks(Declaration))
        {
            const auto& Rifle = Declaration.Weapons[Pick];
            const auto* Model = View.Models.FindByPredicate([&](const auto& Item)
                { return Same(Item.Id, Rifle.AttackerModelId); });
            if (!Model || !Same(Model->OwnerPlayerId, B) || !Same(Model->PlacedUnitId, MoveScoutsB)) { return false; }
            Positions.AddUnique(FString::Printf(TEXT("X %.2f   Y %.2f"), Model->PositionInches.X, Model->PositionInches.Y));
        }
        if (Positions.Num() != Count + ReturnRifle.Selected.Num()) { return false; }
        for (int32 I = 0; I < Count; ++I)
        {
            const auto& Row = View.Options[I];
            FString Position, Detail;
            if (!Row.Label.Split(TEXT("\n"), &Position, &Detail) ||
                Positions.RemoveAll([&](const auto& Entry) { return Same(Position, Entry); }) != 1 ||
                !Row.Id.StartsWith(TEXT("attack-group:"), ESearchCase::CaseSensitive) || Ids.Contains(Row.Id) ||
                !Row.bRequiresScoutGroup || Row.bRequiresScoutDefence || Row.OfferedUnit || Row.bShowShootingUnitId ||
                !Row.SkippedShootingUnitIds.IsEmpty() || !View.HasAvailableOption(Row.Id) ||
                !Same(View.FiniteOptionLabel(I), Row.Label) || !Same(Groups->OptionIds[I], Row.Id) ||
                !Same(Groups->OptionLabels[I], Row.Label) || ReturnRifle.Selected.Contains(Row.Id) ||
                (!ReturnRifle.CurrentOrder.IsEmpty() && !Same(ReturnRifle.CurrentOrder[I], Row.Id))) { return false; }
            // Reordering between groups is legal. Keep the original label,
            // including both declaration-time sight counts, with each ID.
            if (ReturnGroups)
            {
                const int32 Original = ReturnGroups->OptionIds.IndexOfByPredicate(
                    [&](const FString& IdOffered) { return Same(IdOffered, Row.Id); });
                if (Original == INDEX_NONE || !Same(ReturnGroups->OptionLabels[Original], Row.Label)) { return false; }
            }
            // Check the two reported sight counts against the size of A's
            // squad. Do not calculate visibility or range from the positions.
            FString Visible, InRange;
            if (!Detail.Split(TEXT(" visible   /   "), &Visible, &InRange, ESearchCase::CaseSensitive) ||
                !Visible.RemoveFromStart(TEXT("2 attacks   /   "), ESearchCase::CaseSensitive) ||
                !InRange.RemoveFromEnd(TEXT(" in range"), ESearchCase::CaseSensitive) ||
                Visible.Len() != 1 || Visible[0] < '1' || Visible[0] > '5' ||
                InRange.Len() != 1 || InRange[0] < '1' || InRange[0] > '5') { return false; }
            Ids.Add(Row.Id);
        }
        if (!ReturnGroups) { ReturnGroups = Groups; }
        ReturnRifle.CurrentOrder = Groups->OptionIds;
        return Positions.Num() == ReturnRifle.Selected.Num();
    }

    bool CheckOpeningSubsetOffer(const FLiveCoreState& View, const FStep& Step)
    {
        const auto& First = AfterDeploymentA.FirstGroups;
        const auto Current = View.OpeningButtonOffer();
        if (Current != View.FixedShootingOffer || Current.IsValid() == View.Options.IsEmpty()) { return false; }
        if (PlaysScoutOne())
        {
            // Both viewers must go directly to the automatic first hit. No manual group is ever issued.
            if (!Access::SingleScoutCheckpoint(*Session, Step.View == EView::ScoutHit, DeepOnly(View)) ||
                !LastDeclaration || Step.View == EView::ScoutGroups || First || AfterDeploymentB.FirstGroups ||
                View.WeaponGroups || !NoReactionControls(View) ||
                !AfterDeploymentA.GroupOffers.IsEmpty() || !AfterDeploymentB.GroupOffers.IsEmpty() ||
                View.OpeningScoutGroupCount != (Step.View == EView::ScoutHit ? 1 : 0)) { return false; }
        }
        else if (!First || First->OptionIds.Num() != OpeningSubsetCount()) { return false; }
        // Match the original group labels to exactly the selected bearers in
        // A's declaration. Core may present the groups in a different order.
        if (Step.View == EView::ScoutGroups && Same(Step.Player, A))
        {
            if (!LastDeclaration || !Current || LastDeclaration->Weapons.Num() != 5) { return false; }
            for (const int32 Pick : RifleClicks(*LastDeclaration))
            {
                const auto& Bearer = LastDeclaration->Weapons[Pick].AttackerModelId;
                const auto* Model = View.Models.FindByPredicate([&](const auto& Item) { return Same(Item.Id, Bearer); });
                if (!Model || !Same(Model->PlacedUnitId, MoveScouts)) { return false; }
                const auto Position = FString::Printf(TEXT("X %.2f   Y %.2f\n"), Model->PositionInches.X, Model->PositionInches.Y);
                if (!First->OptionLabels.ContainsByPredicate([&](const FString& Label)
                    { return Label.StartsWith(Position, ESearchCase::CaseSensitive); })) { return false; }
            }
        }
        // A repeated group, die or defender ID must never revive an old
        // button, including on handoff, refresh and the read-only successor.
        const int32 Before = Seen;
        const FString Choice = Current ? (DeepFirst() ? View.Options.Last().Id : View.Options[0].Id) :
            First ? First->OptionIds[0] : FString(KeepDie);
        Session->SubmitOption(Choice);
        for (const auto* Offers : {&AfterDeploymentA.GroupOffers, &AfterDeploymentA.RollOffers,
            &AfterDeploymentB.RollOffers, &AfterDeploymentB.AllocationOffers})
        {
            for (const auto& Old : *Offers)
            {
                if (Old != Current) { Session->SubmitOption(Choice, Old); }
            }
        }
        if (DeepOnly(View))
        {
            Session->SubmitOption(MoveDeep);
            Session->SubmitOption(EndShooting);
            if (Current) { Session->SubmitOption(MoveDeep, Current); }
        }
        return Seen == Before && !View.bBusy && View.Error.IsEmpty() && Current == View.OpeningButtonOffer() &&
            View.HasAvailableOption(Choice) == Current.IsValid();
    }

    bool CheckReturnOffer(const FLiveCoreState& View, const FStep& Step)
    {
        const bool bChoose = Step.View == EView::ShootingB;
        const bool bType = Step.View == EView::ReturnType;
        const bool bMovement = Step.View == EView::RoundTwo;
        const bool bRifle = Step.View == EView::ReturnRifle || bMovement;
        const auto& Player = Same(Step.Player, B) ? AfterDeploymentB : AfterDeploymentA;
        if (bRifle && (!ChecksReturnRifle() || !Player.EndPrompt || ReturnDeclarations.Num() != 4 ||
            (PlaysReturnOne() ? bMovement || ReturnGroups || !ReturnGroupOffers.IsEmpty() || !ReturnRifle.Selected.IsEmpty() ||
                ReturnRifle.Earlier.Rifles != 0 || ReturnGroupCount() != 1 :
                !ReturnGroups || ReturnRifle.Selected.IsEmpty()) ||
            !ReturnRifle.Check(View, ReturnGroupCount() - ReturnRifle.Earlier.Rifles, *Player.EndPrompt, bMovement)))
        { return false; }
        const bool bGroups = Step.View == EView::ReturnGroups || (bRifle && ReturnRifle.Next == EReturnPrompt::Groups);
        const bool bActive = bRifle ? (bMovement || !ReturnRifle.Terminal()) && Same(Step.Player, Player.EndPrompt->Actor) :
            Same(Step.Player, B) && (bChoose || bType || bGroups);
        const auto Current = View.OpeningButtonOffer();
        if (Current.IsValid() != bActive || ScoutMovementOffers.Num() != 8 ||
            AfterDeploymentA.EndOffers.Num() != 4 || AfterDeploymentA.DeepTypeOffers.Num() != 4 ||
            (!bChoose && ScoutEndOffersB.Num() != 4) || (!bChoose && !bType && ReturnTypeOffers.Num() != 4))
        { return false; }
        if (bGroups && bActive && (AfterDeploymentA.GroupOffers.Num() != 16 || !CheckReturnGroups(View))) { return false; }
        const FString Choice = bActive && bGroups ? (DeepFirst() ? View.Options.Last().Id : View.Options[0].Id) :
            bRifle && bActive ? View.Options[0].Id : FString(bChoose ? MoveScoutsB : ShootNormal);
        // Reuse the same unit ID from Movement and the same Normal and skip IDs from A.
        // Try previous B deliveries on both sides of the handoff, including the final read-only views.
        const int32 Before = Seen;
        if (bActive) { Session->SubmitOption(Choice); }
        Session->SubmitOption(MoveScoutsB, ScoutMovementOffers[3]);
        Session->SubmitOption(EndShooting, AfterDeploymentA.EndOffers.Last());
        Session->SubmitOption(ShootNormal, AfterDeploymentA.DeepTypeOffers.Last());
        if (!ScoutEndOffersB.IsEmpty())
        {
            Session->SubmitOption(MoveScoutsB, ScoutEndOffersB.Last());
            Session->SubmitOption(EndShooting, ScoutEndOffersB.Last());
        }
        if (!ReturnTypeOffers.IsEmpty()) { Session->SubmitOption(ShootNormal, ReturnTypeOffers.Last()); }
        if (bGroups && bActive) { Session->SubmitOption(Choice, AfterDeploymentA.GroupOffers.Last()); }
        if (!ReturnGroupOffers.IsEmpty())
        {
            // Try an ID still present on later offers, as well as the one
            // already fired. Neither can revive a stale delivery.
            if (!ReturnGroups || ReturnGroups->OptionIds.Num() < 2) { return false; }
            const auto& Old = DeepFirst() ? ReturnGroups->OptionIds.Last() : ReturnGroups->OptionIds[0];
            for (const auto& Previous : ReturnGroupOffers)
            {
                Session->SubmitOption(Old, Previous);
                if (bGroups && bActive) { Session->SubmitOption(Choice, Previous); }
            }
        }
        if (bRifle)
        {
            // Repeated free declines and same-model choices must bind to this
            // delivery. Exercise stale buttons on each handoff and at the stop.
            if (AfterDeploymentA.RollOffers.IsEmpty() || AfterDeploymentA.RollOffers.Contains(Current) ||
                AfterDeploymentB.RollOffers.Contains(Current) || AfterDeploymentB.AllocationOffers.Contains(Current))
            { return false; }
            Session->SubmitOption(KeepDie, AfterDeploymentA.RollOffers.Last());
            if (!AfterDeploymentB.RollOffers.IsEmpty())
            { Session->SubmitOption(KeepDie, AfterDeploymentB.RollOffers.Last()); }
            for (const auto& Old : ReturnRifle.Offers)
            {
                Session->SubmitOption(KeepDie, Old);
                if (bActive && ReturnRifle.Next == EReturnPrompt::Allocation)
                {
                    Session->SubmitOption(View.Options[0].Id, Old);
                    Session->SubmitOption(View.Options.Last().Id, Old);
                }
            }
        }
        if (!LastDeclaration || RifleReview.Matches(LastDeclaration) ||
            !LiveCoreProtocol::MakeShootingCommand(View, *LastDeclaration, TEXT("stale-rifles"), {0, 1, 2, 3, 4}).IsEmpty())
        { return false; }
        if (Seen != Before || View.bBusy || !View.Error.IsEmpty() || Current != View.OpeningButtonOffer()) { return false; }
        if (!ReturnDeclarations.IsEmpty())
        {
            // These rows are stale even when the same viewer gets the same
            // request and delivery number back after handoff.
            const auto& Old = ReturnDeclarations.Last();
            TArray<int32> Eligible;
            for (int32 I = 0; I < Old->Weapons.Num(); ++I)
            {
                if (RifleReview.Includes(I)) { return false; }
                if (Old->Weapons[I].UnavailableReason.IsEmpty()) { Eligible.Add(I); }
            }
            if (RifleReview.Holding() || RifleReview.Matches(Old) || Eligible.Num() < 2 || Eligible.Num() != Old->EligibleCount ||
                Warhammer::LiveCore::FScoutRifleRow{Old, Eligible[0]}.BearerIndex(View) != INDEX_NONE ||
                !LiveCoreProtocol::MakeShootingCommand(View, *Old, TEXT("stale-return"), Eligible).IsEmpty() ||
                !LiveCoreProtocol::MakeShootingCommand(View, *Old, TEXT("stale-return-hold"), {},
                    ELiveCoreShootingChoice::HoldFire).IsEmpty() ||
                (HoldsReturnFire() && (Session->SubmitShooting(*Old, {}, ELiveCoreShootingChoice::HoldFire) ||
                    Seen != Before || View.bBusy || !View.Error.IsEmpty())) ||
                (OmitsReturnRifles() &&
                    !LiveCoreProtocol::MakeShootingCommand(View, *Old, TEXT("stale-subset"), RifleClicks(*Old)).IsEmpty()))
            { return false; }
        }
        if (Step.View == EView::ReturnGroups && (ReturnDeclarations.Num() != 4 ||
            View.OpeningScoutGroupCount != RifleClicks(*ReturnDeclarations.Last()).Num())) { return false; }
        if (bRifle && !bGroups)
        {
            if (!bActive) { return NoDecisionControls(View); }
            if (bMovement)
            {
                return Same(Choice, MoveScouts) && Same(Step.Player, A) &&
                    !ScoutRoundTwoOffers.IsEmpty() && Current == ScoutRoundTwoOffers.Last();
            }
            if (!Same(View.RequestId, Player.Request) || !View.HasAvailableOption(Choice) ||
                Current != View.FixedShootingOffer || ReturnGroupOffers.Contains(Current) ||
                ScoutEndOffersB.Contains(Current) || ReturnTypeOffers.Contains(Current)) { return false; }
            ReturnRifle.Offers.Add(Current);
            return true;
        }
        if (View.Shooting)
        {
            const auto& Rifles = View.Shooting;
            if (Step.View != EView::AfterReturn || !Same(Step.Player, B) || ReturnDeclarations.Num() >= 4 ||
                ReturnDeclarations.Contains(Rifles) || JournalB.ReturnRequests.Num() != 3 ||
                !Same(Rifles->RequestId, JournalB.ReturnRequests[2]) ||
                !Same(Rifles->SourceRequestId, JournalB.ReturnRequests[0]) || !Same(Rifles->SourceResultId, JournalB.ReturnResult) ||
                Rifles->EligibleCount < 2 || Rifles->EligibleCount > Rifles->Weapons.Num() ||
                Rifles->Weapons.Num() != 5 - View.OpeningDestroyedScoutIds.Num() ||
                !Same(Rifles->UnitId, MoveScoutsB) || !Same(Rifles->TargetUnitId, MoveScouts) || Rifles->UsesSplitFire())
            { return false; }
            ReturnDeclarations.Add(Rifles);
            return true;
        }
        if (!bActive) { return NoChoice(View) && NoReactionControls(View); }
        auto& Offers = bChoose ? ScoutEndOffersB : bGroups ? ReturnGroupOffers : ReturnTypeOffers;
        if (Offers.Num() >= (bGroups ? 4 * (ReturnRifle.Selected.Num() + 1) : 4) ||
            ScoutEndOffersB.Contains(Current) || ReturnTypeOffers.Contains(Current) || ReturnRifle.Offers.Contains(Current) ||
            ReturnGroupOffers.Contains(Current) || !Same(View.RequestId, AfterDeploymentB.Request) || !View.HasAvailableOption(Choice) ||
            View.HasAvailableOption(EndShooting) != bChoose) { return false; }
        Offers.Add(Current);
        return true;
    }

    bool ChecksScoutFinish(const FStep& Step) const
    {
        return Step.View == EView::RoundTwoMovementB || (Step.PlacedRound && FinishesScoutGame());
    }

    bool CheckFinishOffer(const FLiveCoreState& View, const FStep& Step)
    {
        if (OverwatchStage(Step.View) || View.RequestId.IsEmpty())
        { return !View.OpeningButtonOffer() && View.Options.IsEmpty(); }
        const auto Current = View.OpeningButtonOffer();
        const int32 Prior = 4 * (LateAnswers - LateDeclines);
        const int32 Count = ScoutFinishOffers.Num();
        if (!Current || View.Options.IsEmpty() || ScoutFinishOffers.Contains(Current) ||
            Count < Prior || Count >= Prior + 4 || Count >= 4 * 33 ||
            ((Step.Action == EAction::Submit || Step.Action == EAction::Stop) && Count != Prior + 3))
        { return false; }
        // Exercise an old equal-ID choice across turns and the previous
        // delivery of this very request. Neither may create a command.
        const bool bA = Same(Step.Player, A);
        const bool bShooting = ShootingStage(Step.View);
        const bool bUnit = Same(View.RequestType, TEXT("select_movement_unit"));
        const auto& PriorTurn = bShooting ? (bA ? ScoutEndOffersA : ScoutEndOffersB) :
            bA ? ScoutRoundTwoOffers : ScoutMovementOffers;
        const FString Choice = Step.Choice ? FString(Step.Choice) : View.Options[0].Id;
        const int32 Old = bShooting ? 3 : !bUnit ? 7 :
            Same(Choice, MoveVehicle) ? 19 : Same(Choice, MoveDeep) ? 11 : 3;
        if (!PriorTurn.IsValidIndex(Old)) { return false; }
        const int32 Before = Seen;
        Session->SubmitOption(Choice, PriorTurn[Old]);
        if (Count > Prior) { Session->SubmitOption(Choice, ScoutFinishOffers.Last()); }
        if (Seen != Before || View.bBusy || !View.Error.IsEmpty() || Current != View.OpeningButtonOffer() ||
            !View.HasAvailableOption(Choice) || !Same(View.RequestId, bA ? AfterDeploymentA.Request : AfterDeploymentB.Request))
        { return false; }
        ScoutFinishOffers.Add(Current);
        return true;
    }

    bool DraftCleared() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && !Draft.Offer && Draft.Error.IsEmpty() &&
            Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty();
    }

    bool Review(const FLiveCoreDeploymentRequest& Current)
    {
        if (!Draft.Review(Current, Rows) || Draft.Stage != FDeploymentDraft::EStage::Review ||
            !Draft.Offer || Draft.Offer->ScoutDelivery != Current.ScoutDelivery || Draft.Poses.Num() != Current.Members.Num() ||
            Draft.PlacementChoice() != ELiveCorePlacementChoice::Offered || Seen != 0) { return false; }
        Offer = *Draft.Offer;
        Poses = Draft.Poses;
        return true;
    }

    bool PrepareReview(const FLiveCoreDeploymentRequest& Current, bool bSecond)
    {
        // These are advisory inputs. Only B's fifth Y deliberately starts outside the zone.
        const bool bA = Same(Current.PlayerId, A);
        constexpr const TCHAR* AX[] = {TEXT("2"), TEXT("2"), TEXT("2"), TEXT("3.8"), TEXT("3.8")};
        constexpr const TCHAR* AY[] = {TEXT("50"), TEXT("51.8"), TEXT("53.6"), TEXT("50"), TEXT("51.8")};
        constexpr const TCHAR* SecondY[] = {TEXT("44"), TEXT("45.8"), TEXT("47.6"), TEXT("44"), TEXT("45.8")};
        constexpr const TCHAR* BX[] = {TEXT("3"), TEXT("3"), TEXT("3"), TEXT("4.8"), TEXT("4.8")};
        constexpr const TCHAR* BY[] = {TEXT("3"), TEXT("4.8"), TEXT("6.6"), TEXT("3"), TEXT("45")};
        // Both deployment orders on this board put the same units in the same positions.
        constexpr const TCHAR* ScoutX[] = {TEXT("1"), TEXT("1"), TEXT("1"), TEXT("2.8"), TEXT("2.8")};
        constexpr const TCHAR* ScoutAY[] = {TEXT("43"), TEXT("44.8"), TEXT("46.6"), TEXT("43"), TEXT("44.8")};
        constexpr const TCHAR* ScoutBY[] = {TEXT("17"), TEXT("15.2"), TEXT("13.4"), TEXT("17"), TEXT("45")};
        const auto* X = bA ? AX : BX;
        const auto* Y = bA ? AY : BY;
        if (RangeBoard() && !Same(Current.UnitId, MoveDeep))
        {
            X = ScoutX;
            Y = bA ? ScoutAY : ScoutBY;
        }
        else if (bSecond && !RangeBoard()) { Y = SecondY; }
        if (!DraftCleared()) { return false; }
        Rows.Reset();
        for (int32 Row = 0; Row < Current.Members.Num(); ++Row)
        {
            Rows.Add(FDeploymentRow{Current.Members[Row].ModelId, X[Row], Y[Row], bA ? TEXT("0") : TEXT("180")});
            if (!bA && CoherencyBoard() && Row == 2)
            {
                Rows.Last().X = TEXT("2.8");
                Rows.Last().Y = TEXT("12.2");
            }
        }
        auto Incomplete = Rows;
        Incomplete.Last().Y.Reset();
        if (Draft.Review(Current, Incomplete) || Draft.Error.IsEmpty() || !Draft.Poses.IsEmpty() || !Review(Current))
        { return false; }
        Draft.Edit();
        if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer || !Draft.Poses.IsEmpty() ||
            Draft.Rows.Num() != Rows.Num() || !Review(Current)) { return false; }
        // Mirror CancelDraft's local reset. The live test does not exercise Slate.
        Draft = FDeploymentDraft();
        const auto& View = Session->GetState();
        return DraftCleared() && View.Deployment && Same(View.RequestId, PreviousRequest) &&
            View.ProjectionRevision == Revision && View.ProjectionVersion == Delivery &&
            View.AcceptedActionCount == LocalCount && Review(Current);
    }

    bool RejectOldReview(const FLiveCoreDeploymentRequest& Current)
    {
        // Refresh, recovery and returning to the same player all deliver fresh authority.
        return Current.Matches(Offer) && Current.ScoutDelivery != Offer.ScoutDelivery &&
            !Session->SubmitDeployment(Offer, Poses) && Seen == 0;
    }

    bool ReviewNormal(const FLiveCoreDeploymentRequest& Current, bool bDetour, bool bReplacement)
    {
        if (!DraftCleared() || Current.Members.Num() != 5) { return false; }
        if (bReplacement && (!NormalOffer.ScoutDelivery || Same(Current.RequestId, NormalOffer.RequestId) ||
            Current.Revision <= NormalOffer.Revision || Current.Members != NormalOffer.Members)) { return false; }
        if (NormalOffer.ScoutDelivery)
        {
            // Refresh and handback keep the same request. Even then the
            // previous review must fail locally without another POST.
            if (Current.ScoutDelivery == NormalOffer.ScoutDelivery || (!bReplacement && !Current.Matches(NormalOffer)) ||
                Session->SubmitDeployment(NormalOffer, NormalPoses) || Seen != 0) { return false; }
        }
        const bool bForB = MovesB();
        const TCHAR* Facing = bForB ? TEXT("180") : TEXT("0");
        const auto FirstStart = bForB ? FVector2D(3, 3) : FVector2D(2, 50);
        const auto Detour = bForB ? FVector2D(13, 1) : FVector2D(12, 50);
        if (bDetour && (DeepFirst() || Current.Members[0].StartInches != FirstStart)) { return false; }
        TArray<FDeploymentRow> Inputs;
        for (const auto& Member : Current.Members)
        {
            const auto End = ScoutEnd(Member.StartInches, DeepFirst(), RangeBoard(), bForB);
            Inputs.Add(FDeploymentRow{Member.ModelId, FString::Printf(TEXT("%.1f"), End.X),
                FString::Printf(TEXT("%.1f"), End.Y), Facing});
        }
        if (bDetour)
        {
            Inputs[0].Waypoints.Add(Warhammer::LiveCore::FWaypointRow{
                bForB ? TEXT("13") : TEXT("12"), bForB ? TEXT("1") : TEXT("50"), Facing});
        }
        if (!Draft.Review(Current, MoveTemp(Inputs)) || Draft.Stage != FDeploymentDraft::EStage::Review ||
            Draft.PlacementChoice() != ELiveCorePlacementChoice::Offered || !Draft.Offer ||
            Draft.Offer->ScoutDelivery != Current.ScoutDelivery || !Draft.Offer->Matches(Current) ||
            !Draft.Error.IsEmpty() || Draft.Poses.Num() != 5 || Seen != 0) { return false; }
        for (int32 Row = 0; Row < 5; ++Row)
        {
            const auto& Start = Current.Members[Row];
            const auto& End = Draft.Poses[Row];
            if (!Same(End.ModelId, Start.ModelId) || End.FacingDegrees != Start.StartFacingDegrees ||
                !End.PositionInches.Equals(ScoutEnd(Start.StartInches, DeepFirst(), RangeBoard(), bForB), 1.e-9) ||
                End.Waypoints.Num() != (bDetour && Row == 0 ? 1 : 0)) { return false; }
        }
        if (bDetour && (Draft.Poses[0].Waypoints[0].PositionInches != Detour ||
            Draft.Poses[0].Waypoints[0].FacingDegrees != Current.Members[0].StartFacingDegrees)) { return false; }
        NormalOffer = *Draft.Offer;
        NormalPoses = Draft.Poses;
        return true;
    }

    TArray<int32> RifleClicks(const FLiveCoreShootingOffer& OfferForPlayer) const
    {
        if (HoldsReturnFire() && Same(OfferForPlayer.ViewerId, B)) { return {}; }
        if (OpeningSubsetCount() && Same(OfferForPlayer.ViewerId, A))
        {
            // The pending wire check walks Core's inventory independently of this click order.
            if (PlaysScoutOne()) { return {DeepFirst() ? 4 : 0}; }
            if (EndsPartialVolley()) { return {4, 3, 1, 0}; }
            if (DeepFirst()) { return {4, 2, 0}; }
            return {4, 0};
        }
        const bool bSubset = OmitsReturnRifles() && Same(OfferForPlayer.ViewerId, B);
        const bool bReverse = HoldsReturnFire() ? !DeepFirst() : DeepFirst();
        TArray<int32> Eligible;
        for (int32 I = 0; I < OfferForPlayer.Weapons.Num(); ++I)
        {
            const int32 Pick = !bSubset && bReverse ? OfferForPlayer.Weapons.Num() - 1 - I : I;
            if (OfferForPlayer.Weapons[Pick].UnavailableReason.IsEmpty()) { Eligible.Add(Pick); }
        }
        if (!bSubset) { return Eligible; }
        // Count only issued rifles that can target the Scouts. Always omit at least one.
        if (PlaysReturnOne())
        {
            if (Eligible.Num() < 2) { return {}; }
            return {DeepFirst() ? Eligible.Last() : Eligible[0]};
        }
        if (Eligible.Num() < 3) { return {}; }
        if (!DeepFirst()) { return {Eligible.Last(), Eligible[0]}; }
        if (Eligible.Num() == 3) { return {Eligible[0], Eligible.Last()}; }
        return {Eligible[0], Eligible[2], Eligible.Last()};
    }

    bool ReviewRifles(const FLiveCoreState& View, const FStep& Step)
    {
        const auto& Current = View.Shooting;
        const bool bReturn = Step.View == EView::AfterReturn;
        const bool bSubset = bReturn ? OmitsReturnRifles() : OpeningSubsetCount() > 0;
        const auto* Player = bReturn ? B : A;
        const auto* Unit = bReturn ? MoveScoutsB : MoveScouts;
        const int32 Living = bReturn ? 5 - View.OpeningDestroyedScoutIds.Num() : 5;
        if (bReturn && (JournalB.ReturnRequests.Num() != 3 || ReturnDeclarations.IsEmpty() ||
            ReturnDeclarations.Last() != Current)) { return false; }
        const auto& Source = bReturn ? JournalB.ReturnRequests[0] : ShooterSelection;
        TSharedPtr<const FLiveCoreShootingOffer> Prior;
        if (!bReturn) { Prior = LastDeclaration; }
        else if (ReturnDeclarations.Num() > 1) { Prior = ReturnDeclarations[ReturnDeclarations.Num() - 2]; }
        if (!Current || !Current->bOpeningScoutDeclaration || !Current->Opening ||
            Current->InPhaseSquad != ELiveCoreInPhaseSquad::Normal ||
            !Current->UsesScoutRifles() || !Current->UsesExplicitSelection() || Current->UsesSplitFire() ||
            Current->bOverwatchSnap || Current->bRangerRifle || Current->Round != 1 || Current->EligibleIndex != INDEX_NONE ||
            Current->EligibleCount < (bReturn ? 2 : 5) || Current->EligibleCount > Living ||
            Current->AllowsReturnSubset() != (bReturn && ShootsDeep()) || Current->AllowsOpeningSubset() == bReturn ||
            Current->Weapons.Num() != Living || !Current->OutOfRangeTargetIds.IsEmpty() ||
            !Same(Current->UnitId, Unit) || !Same(Current->TargetUnitId, bReturn ? MoveScouts : MoveScoutsB) ||
            !Same(Current->ViewerId, Player) || !Same(Current->SessionId, Id) || !Same(TEXT("session-") + Current->SquadGameId, Id) ||
            !Same(Current->RequestId, View.RequestId) || Current->Revision != Revision || Current->ProjectionVersion != Delivery ||
            Source.IsEmpty() || !Same(Current->SourceRequestId, Source) ||
            !Current->SourceResultId.StartsWith(TEXT("view-result-"), ESearchCase::CaseSensitive) ||
            Current->VisibilityKey.IsEmpty()) { return false; }

        // A delivery can be replaced under exactly the same request and revision.
        // Old rows must no longer inspect a bearer or encode another declaration.
        if (Prior && (Prior == Current || Prior->Opening == Current->Opening || Prior->Weapons.Num() != Living ||
            !Same(Prior->RequestId, Current->RequestId) || !Same(Prior->SourceResultId, Current->SourceResultId) ||
            !Same(Prior->VisibilityKey, Current->VisibilityKey) ||
            Warhammer::LiveCore::FScoutRifleRow{Prior, 0}.BearerIndex(View) != INDEX_NONE))
        { return false; }
        TSet<FString> Copies;
        TSet<int32> Bearers;
        TArray<int32> Selected;
        TArray<FLiveCoreRifleTarget> Targets;
        constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
        if (RifleReview.Holding() || RifleReview.Matches(Current) || RifleReview.Begin(Current, {}) ||
            Current->AllowsSelection(Hold, 0) != (!bReturn || ShootsDeep()) ||
            (Prior && !LiveCoreProtocol::MakeShootingCommand(View, *Prior, TEXT("stale-hold"), {}, Hold).IsEmpty()) ||
            !LiveCoreProtocol::MakeShootingCommand(View, *Current, TEXT("implicit-rifles")).IsEmpty()) { return false; }
        int32 Eligible = 0;
        for (int32 Pick = 0; Pick < Living; ++Pick)
        {
            const auto& Shot = Current->Weapons[Pick];
            const Warhammer::LiveCore::FScoutRifleRow Row{Current, Pick};
            const int32 Bearer = Row.BearerIndex(View);
            const FString Label = FString::Printf(TEXT("%s\n%d. Core bolt rifle"), *Shot.AttackerModelId, Pick + 1);
            if (!View.Models.IsValidIndex(Bearer) || Bearers.Contains(Bearer) || !Row.Highlights(View, Bearer) ||
                !Same(Current->WeaponLabel(Pick), Label) ||
                !Same(View.Models[Bearer].Id, Shot.AttackerModelId) || !Same(View.Models[Bearer].PlacedUnitId, Unit) ||
                !Same(View.Models[Bearer].OwnerPlayerId, Player) || Shot.WeaponId.IsEmpty() || Copies.Contains(Shot.WeaponId) ||
                !Same(Shot.WargearId, TEXT("core-bolt-rifle")) || !Same(Shot.ProfileId, TEXT("core-bolt-rifle:standard")) ||
                !Shot.SecondUnavailableReason.IsEmpty() || Current->ToggleTarget(Targets, Pick, MoveDeep) ||
                (Prior && (!Same(Prior->Weapons[Pick].WeaponId, Shot.WeaponId) ||
                    !Same(Prior->Weapons[Pick].AttackerModelId, Shot.AttackerModelId) ||
                    !Same(Prior->Weapons[Pick].UnavailableReason, Shot.UnavailableReason)))) { return false; }
            Copies.Add(Shot.WeaponId);
            Bearers.Add(Bearer);
            if (!Shot.UnavailableReason.IsEmpty())
            {
                if (!bReturn || (!Same(Shot.UnavailableReason, TEXT("out_of_range")) &&
                    !Same(Shot.UnavailableReason, TEXT("not_visible"))) ||
                    Current->ToggleSelection(Selected, Pick) || !Selected.IsEmpty()) { return false; }
            }
            else { ++Eligible; }
        }
        const auto Picks = RifleClicks(*Current);
        if (bReturn && HoldsReturnFire())
        {
            // Review with no clicks. Even one otherwise eligible rifle invalidates a hold.
            const int32 First = Current->Weapons.IndexOfByPredicate([](const auto& Shot)
            { return Shot.UnavailableReason.IsEmpty(); });
            if (Eligible != Current->EligibleCount || First == INDEX_NONE || !Picks.IsEmpty() ||
                RifleReview.Begin(Current, {First}, Hold) || RifleReview.Begin(Current, {}, Hold, {{First, MoveScouts}}) ||
                !LiveCoreProtocol::MakeShootingCommand(View, *Current, TEXT("mixed-hold"), {First}, Hold).IsEmpty() ||
                !RifleReview.Begin(Current, {}, Hold) || !RifleReview.Holding() || !RifleReview.Matches(Current) ||
                RifleReview.Begin(Current, {}, Hold)) { return false; }
            for (int32 I = 0; I < Living; ++I) { if (RifleReview.Includes(I)) { return false; } }
            // Scout-first cancels before refresh. Deep-first hands off with the review open.
            if (!DeepFirst() && Step.Action != EAction::Submit)
            {
                RifleReview.Cancel();
                if (RifleReview.Holding() || RifleReview.Matches(Current) || RifleReview.Confirm(*Session)) { return false; }
            }
            return !Seen && !View.bBusy && View.Error.IsEmpty();
        }
        const int32 Expected = !bSubset ? Eligible : !bReturn ? OpeningSubsetCount() :
            PlaysReturnOne() ? 1 : DeepFirst() && Eligible >= 4 ? 3 : 2;
        if (Eligible != Current->EligibleCount || Picks.Num() != Expected || (bSubset && Expected >= Eligible))
        { return false; }
        for (const int32 Pick : Picks)
        {
            const int32 Before = Selected.Num();
            if (!Current->ToggleSelection(Selected, Pick) || Selected.Num() != Before + 1 || Selected.Last() != Pick)
            { return false; }
            if (Selected.Num() < Expected)
            {
                FLiveCoreShootingReview Trial;
                if (!Trial.Begin(Current, Selected) ||
                    LiveCoreProtocol::MakeShootingCommand(View, *Current, TEXT("partial-rifles"), Selected).IsEmpty())
                { return false; }
            }
        }
        if (Selected.IsEmpty() || Selected != Picks || (Prior &&
            !LiveCoreProtocol::MakeShootingCommand(View, *Prior, TEXT("stale-rifles"), Selected).IsEmpty())) { return false; }
        auto Repeated = Selected;
        if (Repeated.Num() == 1) { Repeated.Add(Selected[0]); }
        else { Repeated.Last() = Selected[0]; }
        const bool bHold = HoldsFire();
        const auto BeginReview = [&]()
        {
            return bHold ? RifleReview.Begin(Current, {}, Hold) : RifleReview.Begin(Current, Selected);
        };
        if (RifleReview.Begin(Current, Selected, Hold) || RifleReview.Begin(Current, Repeated) ||
            RifleReview.BeginTargets(Current, {{Selected[0], MoveDeep}}) ||
            !LiveCoreProtocol::MakeShootingCommand(View, *Current, TEXT("duplicate-rifles"), Repeated).IsEmpty() ||
            !BeginReview() || RifleReview.Holding() != bHold || !RifleReview.Matches(Current)) { return false; }
        for (int32 I = 0; I < Living; ++I)
        {
            if (RifleReview.Includes(I) != (!bHold && Picks.Contains(I))) { return false; }
        }
        if (!bReturn) { LastDeclaration = Current; }
        // V2 hands off during review. V1 cancels before refreshing. Both must rebuild on a fresh delivery.
        if (bSubset && (DeepFirst() || Step.Action == EAction::Submit)) { return !Seen && !View.bBusy; }
        RifleReview.Cancel();
        if (RifleReview.Holding() || RifleReview.Matches(Current) || RifleReview.Confirm(*Session) || Seen || View.bBusy)
        { return false; }
        if (bSubset)
        {
            for (const int32 Pick : Picks) { if (RifleReview.Includes(Pick)) { return false; } }
            return true;
        }
        const int32 LastPick = Selected.Last();
        if (!Current->ToggleSelection(Selected, LastPick) || Selected.Num() != Current->EligibleCount - 1 ||
            !RifleReview.Begin(Current, Selected) ||
            LiveCoreProtocol::MakeShootingCommand(View, *Current, TEXT("partial-rifles"), Selected).IsEmpty())
        { return false; }
        RifleReview.Cancel();
        if (!Current->ToggleSelection(Selected, LastPick) || Selected != Picks ||
            !BeginReview() || RifleReview.Holding() != bHold) { return false; }
        return RifleReview.Matches(Current) && Seen == 0 && !View.bBusy;
    }

    bool ReviewArrival(const FLiveCoreDeploymentRequest& Current, EView Stage)
    {
        if (!DraftCleared() || !Current.IsStrategicReserves() || Current.Members.Num() != 1) { return false; }
        const bool bCorrection = Stage == EView::CorrectedPlacement;
        if (bCorrection && (!DeepFirst() || !ArrivalOffer.ScoutDelivery)) { return false; }
        if (ArrivalOffer.ScoutDelivery)
        {
            // Across rejection, the fresh review follows two more finite answers.
            // Across refresh or handback, only the delivery changes.
            if (ArrivalOffer.ScoutDelivery == Current.ScoutDelivery ||
                Session->SubmitDeployment(ArrivalOffer, ArrivalPoses) || Seen != 0) { return false; }
            if (bCorrection && ArrivalPoses.Num() == 1 && ArrivalPoses[0].PositionInches.Y == 55)
            {
                if (Same(ArrivalOffer.RequestId, Current.RequestId) || Current.Revision <= ArrivalOffer.Revision ||
                    Current.Members != ArrivalOffer.Members) { return false; }
            }
            else if (!ArrivalOffer.Matches(Current)) { return false; }
        }
        const bool bInvalid = DeepFirst() && !bCorrection;
        TArray<FDeploymentRow> Inputs;
        Inputs.Add(FDeploymentRow{Current.Members[0].ModelId, TEXT("7"), bInvalid ? TEXT("55") : TEXT("57"), TEXT("0")});
        if (!Draft.Review(Current, Inputs) || Draft.Stage != FDeploymentDraft::EStage::Review ||
            Draft.PlacementChoice() != ELiveCorePlacementChoice::Offered || !Draft.Offer ||
            Draft.Offer->ScoutDelivery != Current.ScoutDelivery || !Draft.Offer->Matches(Current) ||
            !Draft.Error.IsEmpty() || Draft.Poses.Num() != 1 || Seen != 0) { return false; }
        const auto& Pose = Draft.Poses[0];
        if (!Same(Pose.ModelId, VehicleModel) || Pose.PositionInches != FVector2D(7, bInvalid ? 55 : 57) ||
            Pose.FacingDegrees != 0 || !Pose.Waypoints.IsEmpty()) { return false; }
        ArrivalOffer = *Draft.Offer;
        ArrivalPoses = Draft.Poses;
        return true;
    }

    bool SubmitPlacement(const FLiveCoreDeploymentRequest& Current, EView Step)
    {
        if (!RejectOldReview(Current)) { return false; }
        const bool bRecovered = Step == EView::Recovered;
        if (bRecovered)
        {
            if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer || !Draft.Poses.IsEmpty() ||
                !Draft.Error.IsEmpty() || Draft.Rows.Num() != Rows.Num()) { return false; }
            for (int32 Row = 0; Row < Rows.Num(); ++Row)
            {
                const auto& Restored = Draft.Rows[Row];
                if (!Same(Restored.ModelId, Rows[Row].ModelId) || !Same(Restored.X, Rows[Row].X) ||
                    !Same(Restored.Y, Rows[Row].Y) || !Same(Restored.Facing, Rows[Row].Facing) ||
                    !Restored.Waypoints.IsEmpty()) { return false; }
            }
            Rows = Draft.Rows;
            Rows.Last().Y = RangeBoard() ? TEXT("15.2") : TEXT("4.8");
        }
        else if (!DraftCleared()) { return false; }
        if (!Review(Current)) { return false; }
        if (bRecovered)
        {
            BMembers = Current.Members;
            BPoses = Poses;
        }
        else if (Step == EView::Placement && Same(Current.PlayerId, A))
        {
            // Preserve the first group independently when the editor switches to the other one.
            FirstAUnit = Current.UnitId;
            FirstAMembers = Current.Members;
            FirstAPoses = Poses;
        }
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        return Session->SubmitDeployment(Offer, Poses);
    }

    bool CheckPlacementCommand(EAction Action)
    {
        FString CommandId, Body;
        const bool bPath = NormalEditor(Route[Index - 1].View);
        const bool bArrival = ArrivalEditor(Route[Index - 1].View);
        const auto& ReviewedOffer = bArrival ? ArrivalOffer : bPath ? NormalOffer : Offer;
        const auto& ReviewedPoses = bArrival ? ArrivalPoses : bPath ? NormalPoses : Poses;
        if (!Access::PendingPlacement(*Session, ReviewedOffer, ReviewedPoses, CommandId, Body) ||
            (bPath && !MovementWire(Body, CommandId, NormalOffer, NormalPoses, false)) ||
            (bArrival && !ArrivalWire(Body, CommandId, ArrivalOffer, ArrivalPoses))) { return false; }
        if (Action == EAction::Reconcile) { return Same(CommandId, InvalidId) && Same(Body, InvalidBody); }
        if (Commands.Contains(CommandId)) { return false; }
        Commands.Add(CommandId);
        if (Action == EAction::SubmitInvalid)
        {
            InvalidId = MoveTemp(CommandId);
            InvalidBody = MoveTemp(Body);
        }
        return true;
    }

    bool Locked(const FLiveCoreState& View, bool bRetryAvailable)
    {
        return View.bUnknown && View.bCanReconcile == bRetryAvailable && Retired(View) && View.LastHttpStatus == 422 &&
            Same(View.LastOutcomeCode, TEXT("proposal_invalid")) && View.Error.Contains(TEXT("HTTP 422")) &&
            View.Error.Contains(TEXT("proposal_invalid")) && !View.bLastCommandHasOutcome &&
            !View.bLastCommandAccepted && !View.bLastCommandCommitted && !Session->CanRefresh() &&
            !Session->CanBeginPlayerHandoff() && View.SessionRevision == Revision && View.ProjectionRevision == Revision &&
            View.ProjectionVersion == Delivery && View.AcceptedActionCount == LocalCount &&
            Draft.Stage == FDeploymentDraft::EStage::Submitted && CheckPlacementCommand(EAction::Reconcile);
    }

    bool CompletesGame() const
    {
        return Stop == EStop::PairCompleteDeepFirst || Stop == EStop::PairCompleteScoutFirst;
    }

    bool PlacesVehicle() const
    {
        return Stop == EStop::PairArrivalDeepFirst || Stop == EStop::PairArrivalScoutFirst || CompletesGame();
    }

    bool PlaysSecondMovement() const
    {
        return Stop == EStop::PairSecondDeepFirst || Stop == EStop::PairSecondScoutFirst || PlacesVehicle();
    }

    EScoutRouteB RouteB() const
    {
        if (Stop == EStop::PairBNormalDeepFirst || Stop == EStop::PairBNormalScoutFirst)
        { return EScoutRouteB::MoveToReaction; }
        if (Stop == EStop::PairBNormalEndDeepFirst || Stop == EStop::PairBNormalEndScoutFirst)
        { return EScoutRouteB::MoveToRoundTwo; }
        return EScoutRouteB::Stationary;
    }

    bool MovesB() const { return RouteB() != EScoutRouteB::Stationary; }

    // Both attempts are journaled, but the board moves only on acceptance.
    int32 BPathSubmissions(const FStep& Step) const
    {
        const bool bMoved = Step.View == EView::FireOverwatchA || Step.View == EView::ShootingB || Step.View == EView::RoundTwo;
        return MovesB() && bMoved ? (DeepFirst() ? 1 : 2) : 0;
    }

    bool NormalRoundTwo() const
    {
        return Stop == EStop::PairNormalRoundTwoDeepFirst || Stop == EStop::PairNormalRoundTwoScoutFirst ||
            PlaysSecondMovement();
    }

    bool PlaysToRoundTwo() const
    {
        return Stop == EStop::PairRoundTwoDeepFirst || Stop == EStop::PairRoundTwoScoutFirst ||
            RouteB() == EScoutRouteB::MoveToRoundTwo || NormalRoundTwo();
    }

    bool MixedFixed() const
    {
        return Stop == EStop::MixedFixedDeepFirst || Stop == EStop::MixedFixedScoutFirst;
    }

    bool MixedTactical() const
    {
        return Stop == EStop::MixedTacticalDeepFirst || Stop == EStop::MixedTacticalScoutFirst;
    }

    bool MixedMove() const { return MixedFixed() || MixedTactical(); }

    bool FinishesTwoSquads() const
    {
        return Stop == EStop::PairTwoSquadsDeepFirst || Stop == EStop::PairTwoSquadsScoutFirst;
    }

    bool FinishesScoutGame() const
    {
        return Stop == EStop::PairScoutFinishDeepFirst || Stop == EStop::PairScoutFinishScoutFirst || FinishesTwoSquads();
    }

    bool PlaysScoutTurn() const
    {
        return Stop == EStop::PairScoutTurnDeepFirst || Stop == EStop::PairScoutTurnScoutFirst || FinishesScoutGame();
    }

    bool PlaysScoutArrival() const
    {
        return Stop == EStop::PairScoutArrivalDeepFirst || Stop == EStop::PairScoutArrivalScoutFirst || PlaysScoutTurn();
    }

    bool PlaysScoutRoundTwo() const
    {
        return Stop == EStop::PairScoutRoundTwoDeepFirst || Stop == EStop::PairScoutRoundTwoScoutFirst || PlaysScoutArrival();
    }

    bool EndsShootingB() const
    {
        return Stop == EStop::PairBEndDeepFirst || Stop == EStop::PairBEndScoutFirst ||
            (PlaysScoutRoundTwo() && !FinishesTwoSquads());
    }

    bool PlaysReturnSubset() const
    {
        return Stop == EStop::PairReturnSubsetDeepFirst || Stop == EStop::PairReturnSubsetScoutFirst;
    }

    bool PlaysReturnOne() const
    {
        return Stop == EStop::PairReturnOneDeepFirst || Stop == EStop::PairReturnOneScoutFirst;
    }

    bool HoldsReturnFire() const
    {
        return Stop == EStop::PairReturnHoldDeepFirst || Stop == EStop::PairReturnHoldScoutFirst;
    }

    bool OmitsReturnRifles() const { return PlaysReturnSubset() || PlaysReturnOne(); }

    int32 ReturnGroupCount() const
    {
        // For a single selected copy Core skips the group list. Check the declaration's
        // count against the automatic first hit in each view before keeping any die.
        if (PlaysReturnOne() && ReturnDeclarations.Num() == 4) { return RifleClicks(*ReturnDeclarations.Last()).Num(); }
        return ReturnGroups ? ReturnGroups->OptionIds.Num() : 0;
    }

    bool PlaysReturnVolley() const
    {
        return Stop == EStop::PairReturnVolleyDeepFirst || Stop == EStop::PairReturnVolleyScoutFirst ||
            OmitsReturnRifles() || FinishesTwoSquads();
    }

    bool ChecksScoutRoundTwo() const { return EndsShootingB() || PlaysReturnVolley(); }

    // Count from A's last rifle to the first round-two list. Both routes
    // include Deep Strike, B's hold and A's free decline. B either skips
    // Shooting or chooses a shooter, type and declaration before the dice.
    struct FOpeningTraffic { int32 ByA, ByB, Changes; };
    FOpeningTraffic BeforeSecondRound() const
    {
        if (!PlaysReturnVolley()) { return {3, 3, 4}; }
        return {3 + ReturnRifle.ByA(), 5 + ReturnRifle.ByB(), 3 + ReturnRifle.Changes(true)};
    }

    bool PlaysReturnRifle() const
    {
        return Stop == EStop::PairReturnRifleDeepFirst || Stop == EStop::PairReturnRifleScoutFirst || PlaysReturnVolley();
    }

    bool ChecksReturnRifle() const
    {
        return Stop == EStop::PairReturnGroupDeepFirst || Stop == EStop::PairReturnGroupScoutFirst || PlaysReturnRifle();
    }

    bool DeclaresReturn() const
    {
        return Stop == EStop::PairReturnDeclareDeepFirst || Stop == EStop::PairReturnDeclareScoutFirst ||
            HoldsReturnFire() || ChecksReturnRifle();
    }

    bool ChoosesReturnType() const
    {
        return Stop == EStop::PairScoutReturnDeepFirst || Stop == EStop::PairScoutReturnScoutFirst || DeclaresReturn();
    }

    bool DeclinesAfterScoutHold() const
    {
        return Stop == EStop::PairAOverwatchDeepFirst || Stop == EStop::PairAOverwatchScoutFirst ||
            EndsShootingB() || ChoosesReturnType();
    }

    bool PlaysScoutRecovery() const
    {
        return Stop == EStop::PairScoutRecoveryDeepFirst || Stop == EStop::PairScoutRecoveryScoutFirst;
    }

    int32 CleanupCount() const { return CoherencyChoices.Num() + (bDeclinedBravery ? 1 : 0); }

    bool HoldsScoutsB() const
    {
        return Stop == EStop::PairBHoldDeepFirst || Stop == EStop::PairBHoldScoutFirst ||
            DeclinesAfterScoutHold() || PlaysScoutRecovery();
    }

    const TCHAR* ScoutHoldMarker() const
    {
        if (PlaysScoutRecovery()) { return TEXT("P4-SCOUT-RECOVERY495"); }
        if (FinishesTwoSquads()) { return TEXT("P5-TWO-SQUADS495"); }
        if (HoldsReturnFire()) { return TEXT("P5-RETURN-HOLD495"); }
        if (PlaysReturnOne()) { return TEXT("P5-RETURN-ONE495"); }
        if (PlaysReturnSubset()) { return TEXT("P5-RETURN-SUBSET495"); }
        if (PlaysReturnVolley()) { return TEXT("P5-RETURN-VOLLEY495"); }
        if (PlaysReturnRifle()) { return TEXT("P5-RETURN-RIFLE495"); }
        if (ChecksReturnRifle()) { return TEXT("P5-RETURN-GROUP495"); }
        if (DeclaresReturn()) { return TEXT("P5-RETURN-DECLARE495"); }
        if (ChoosesReturnType()) { return TEXT("P5-RETURN495"); }
        if (FinishesScoutGame()) { return TEXT("P5-SCOUT-FINISH495"); }
        if (PlaysScoutTurn()) { return TEXT("P5-SCOUT-TURN495"); }
        if (PlaysScoutArrival()) { return TEXT("P4-SCOUT-ARRIVAL495"); }
        if (PlaysScoutRoundTwo()) { return TEXT("P4-SCOUT-ROUND-TWO495"); }
        return EndsShootingB() ? TEXT("P5-B-END495") : DeclinesAfterScoutHold() ? TEXT("P5-A-OW495") : TEXT("P4-B-HOLD495");
    }

    bool ShootsDeep() const
    {
        return Stop == EStop::PairScoutDeepDeepFirst || Stop == EStop::PairScoutDeepScoutFirst ||
            (HoldsScoutsB() && !PlaysScoutRecovery());
    }

    bool PlaysScoutBravery() const
    {
        return Stop == EStop::PairScoutBraveryDeepFirst || Stop == EStop::PairScoutBraveryScoutFirst ||
            PlaysScoutRecovery();
    }

    bool RepeatsScoutCoherency() const
    {
        return Stop == EStop::PairScoutRepeatDeepFirst || Stop == EStop::PairScoutRepeatScoutFirst || PlaysScoutBravery();
    }

    bool PlaysScoutCoherency() const
    {
        return Stop == EStop::PairScoutCoherencyDeepFirst || Stop == EStop::PairScoutCoherencyScoutFirst ||
            RepeatsScoutCoherency();
    }

    bool PreparesScoutCoherency() const
    {
        return Stop == EStop::PairScoutCoherencyRangeDeepFirst || Stop == EStop::PairScoutCoherencyRangeScoutFirst;
    }

    // The preparation tests share the volley formation but stop before A redeploys.
    bool CoherencyBoard() const { return PreparesScoutCoherency() || PlaysScoutCoherency(); }

    bool EndsPartialVolley() const
    {
        return Stop == EStop::PairScoutPartialEndDeepFirst || Stop == EStop::PairScoutPartialEndScoutFirst;
    }

    bool EndsScoutShooting() const
    {
        return Stop == EStop::PairScoutEndDeepFirst || Stop == EStop::PairScoutEndScoutFirst || ShootsDeep() ||
            PlaysScoutCoherency() || EndsPartialVolley();
    }

    bool PlaysScoutOne() const
    {
        return Stop == EStop::PairScoutOneDeepFirst || Stop == EStop::PairScoutOneScoutFirst ||
            Stop == EStop::PairScoutPartialEndScoutFirst;
    }

    bool PlaysScoutLast() const
    {
        return PlaysScoutOne() || Stop == EStop::PairScoutLastDeepFirst || Stop == EStop::PairScoutLastScoutFirst ||
            Stop == EStop::PairScoutResolveDeepFirst || Stop == EStop::PairScoutResolveScoutFirst || EndsScoutShooting();
    }

    bool PlaysScoutAuto() const
    {
        return Stop == EStop::PairScoutAutoDeepFirst || Stop == EStop::PairScoutAutoScoutFirst || PlaysScoutLast();
    }

    int32 ScoutGroupsAtStop() const { return PlaysScoutLast() ? 0 : PlaysScoutAuto() ? 1 : 2; }

    static Presentation AfterRifle(int32 Groups)
    {
        return Groups == 0 ? Presentation::DeepShooterPending :
            Groups == 1 ? Presentation::ScoutHitPending : Presentation::ScoutGroupsRemaining;
    }

    bool PlaysScoutLoop() const
    {
        return Stop == EStop::PairScoutLoopDeepFirst || Stop == EStop::PairScoutLoopScoutFirst || PlaysScoutAuto();
    }

    bool AllocatesSecondScout() const
    {
        return Stop == EStop::PairScoutSecondDeepFirst || Stop == EStop::PairScoutSecondScoutFirst || PlaysScoutLoop();
    }

    bool AllocatesScout() const
    {
        return Stop == EStop::PairScoutAllocateDeepFirst || Stop == EStop::PairScoutAllocateScoutFirst || AllocatesSecondScout();
    }

    bool KeepsScoutSaves() const
    {
        return Stop == EStop::PairScoutSavesDeepFirst || Stop == EStop::PairScoutSavesScoutFirst || AllocatesScout();
    }

    bool KeepsScoutWounds() const
    {
        return Stop == EStop::PairScoutWoundsDeepFirst || Stop == EStop::PairScoutWoundsScoutFirst || KeepsScoutSaves();
    }

    bool KeepsScoutHits() const
    {
        return Stop == EStop::PairScoutHitsDeepFirst || Stop == EStop::PairScoutHitsScoutFirst || KeepsScoutWounds();
    }

    bool ChoosesScoutGroup() const
    {
        return Stop == EStop::PairScoutGroupDeepFirst || Stop == EStop::PairScoutGroupScoutFirst || KeepsScoutHits();
    }

    bool HoldsFire() const
    {
        return Stop == EStop::PairHoldFireDeepFirst || Stop == EStop::PairHoldFireScoutFirst;
    }

    int32 OpeningSubsetCount() const
    {
        if (PlaysScoutOne()) { return 1; }
        if (Stop == EStop::PairScoutPartialEndDeepFirst) { return 4; }
        if (Stop == EStop::PairScoutSubsetDeepFirst || Stop == EStop::PairScoutResolveDeepFirst) { return 3; }
        if (Stop == EStop::PairScoutSubsetScoutFirst || Stop == EStop::PairScoutResolveScoutFirst) { return 2; }
        return 0;
    }

    int32 OpeningGroupCount() const { return OpeningSubsetCount() ? OpeningSubsetCount() : 5; }

    bool DeclaresScouts() const
    {
        return Stop == EStop::PairScoutDeclareDeepFirst || Stop == EStop::PairScoutDeclareScoutFirst ||
            OpeningSubsetCount() || HoldsFire() || ChoosesScoutGroup();
    }

    EView ScoutStop() const
    {
        if (HoldsFire()) { return EView::AfterHoldFire; }
        if (KeepsScoutHits()) { return EView::AfterScoutHits; }
        if (ChoosesScoutGroup()) { return EView::ScoutHit; }
        return DeclaresScouts() ? EView::ScoutGroups : EView::DeepShooter;
    }

    bool RangeBoard() const
    {
        return Stop == EStop::PairScoutRangeDeepFirst || Stop == EStop::PairScoutRangeScoutFirst ||
            PreparesScoutCoherency() || DeclaresScouts();
    }

    bool ChoosesScoutType() const
    {
        return Stop == EStop::PairScoutTypeDeepFirst || Stop == EStop::PairScoutTypeScoutFirst || DeclaresScouts();
    }

    bool HoldsAfterNormal() const
    {
        return MixedMove() || Stop == EStop::PairNormalHoldsDeepFirst || Stop == EStop::PairNormalHoldsScoutFirst ||
            NormalRoundTwo() || ChoosesScoutType();
    }

    bool MovesScouts() const
    {
        return Stop == EStop::PairNormalDeepFirst || Stop == EStop::PairNormalScoutFirst || HoldsAfterNormal();
    }

    // The five Scouts keep their reviewed displacement for this deployment order.
    // The rejected detour consumes a separate request before the direct paths.
    int32 PathSubmissions(const FStep& Step) const
    {
        if (!MovesScouts()) { return 0; }
        const EView Stage = Step.View;
        if (RoundTwoAnswers(Stage) >= 0 || Stage == EView::GameComplete || Step.PlacedRound)
        { return DeepFirst() || DeclaresScouts() ? 1 : 2; }
        switch (Stage)
        {
        case EView::SecondUnit:
        case EView::SecondAction:
        case EView::LastUnit:
        case EView::LastAction:
        case EView::FireOverwatch:
        case EView::Shooting:
        case EView::ScoutType:
        case EView::ScoutDeclaration:
        case EView::AfterHoldFire:
        case EView::ScoutGroups:
        case EView::ScoutHit:
        case EView::ScoutSecondHit:
        case EView::AfterScoutHits:
        case EView::AfterFirstWound:
        case EView::AfterSecondWound:
        case EView::AfterSaveFromOneWound:
        case EView::AfterSaveFromTwoWounds:
        case EView::AfterSecondSave:
        case EView::AfterAllocationOneWound:
        case EView::AfterAllocationTwoWounds:
        case EView::AfterAllocationTwoSaves:
        case EView::AfterSecondAllocation:
        case EView::AfterScoutEnd:
        case EView::AfterCoherency:
        case EView::AfterBravery:
        case EView::DeepShooter:
        case EView::DeepType:
        case EView::MovementUnitB:
        case EView::MovementActionB:
        case EView::FireOverwatchA:
        case EView::ReturnType:
        case EView::AfterReturn:
        case EView::AfterReturnHold:
        case EView::ReturnGroups:
        case EView::ReturnRifle:
        case EView::ShootingB: return DeepFirst() || DeclaresScouts() ? 1 : 2;
        default: return 0;
        }
    }

    bool DeclinesOverwatch() const
    {
        return Stop == EStop::FixedMovementDeepFirst || Stop == EStop::FixedMovementScoutFirst ||
            MovesB() || PlaysToRoundTwo() || ChoosesScoutType();
    }

    bool StopsAfterFixedDeployment() const
    {
        return PreparesScoutCoherency() || Stop == EStop::FixedDeploymentDeepFirst || Stop == EStop::FixedDeploymentScoutFirst ||
            Stop == EStop::PairScoutRangeDeepFirst || Stop == EStop::PairScoutRangeScoutFirst ||
            Stop == EStop::PairDeploymentDeepFirst || Stop == EStop::PairDeploymentScoutFirst;
    }

    FOpeningOrder OpeningOrder() const
    {
        switch (Stop)
        {
        case EStop::PairOrderDSV: return {MoveDeep, MoveScouts, MoveVehicle, TEXT("deep,scouts,vehicle")};
        case EStop::PairOrderDVS: return {MoveDeep, MoveVehicle, MoveScouts, TEXT("deep,vehicle,scouts")};
        case EStop::PairOrderVSD: return {MoveVehicle, MoveScouts, MoveDeep, TEXT("vehicle,scouts,deep")};
        case EStop::PairOrderVDS: return {MoveVehicle, MoveDeep, MoveScouts, TEXT("vehicle,deep,scouts")};
        default: return ScoutsFirstOrder(DeepFirst());
        }
    }

    bool BothFixed() const
    {
        return !Same(OpeningOrder().First, MoveScouts) || RangeBoard() ||
            Stop == EStop::PairDeploymentDeepFirst || Stop == EStop::PairDeploymentScoutFirst ||
            Stop == EStop::PairMovementDeepFirst || Stop == EStop::PairMovementScoutFirst || MovesB() || PlaysToRoundTwo() ||
            (MovesScouts() && !MixedMove());
    }

    bool UsesFixedOpening() const
    {
        return MixedFixed() || StopsAfterFixedDeployment() || DeclinesOverwatch() || BothFixed();
    }

    FMission MissionFor(const TCHAR* Player) const
    {
        if (Same(Player, A)) { return UsesFixedOpening() ? FixedOpening : Tactical; }
        if (BothFixed()) { return FixedOpening; }
        return UsesFixedOpening() ? Tactical : Fixed;
    }

    bool DrawsA() const
    {
        return MixedTactical() || Stop == EStop::TacticalDrawADeepFirst || Stop == EStop::TacticalDrawAScoutFirst;
    }

    bool MovementCounts(int32 Completed) const
    {
        // All openings reach their first battle choice at 15 unique commands,
        // plus one exact replay. Each answer adds two handoffs and six reads
        // of the projection. At the reaction B receives one more handoff.
        // Count the path submissions separately once we reach the second unit.
        const int32 Answers = Completed + PathSubmissions(Route[Index]) + (DrawsA() ? 1 + Command.Submitted : 0);
        const int32 FinalHandoff = Completed == 6 ? 1 : 0;
        const int32 Extra = FinalHandoff + (DrawsA() ? Command.ExtraHandoffs : 0);
        if (Commands.Num() != 15 + Answers || Posts != 16 + Answers ||
            Metadata != 26 + 2 * Answers + Extra || Projections != 71 + 6 * Answers + 2 * Extra)
        { return false; }
        if (!DrawsA()) { return true; }

        // Only A Tempting Target can pass a Command answer to B. Its
        // round trip adds one extra handoff in each direction.
        const int32 ByB = Command.bTempting ? 1 : 0;
        return Command.bOrders && Command.bReplacement && Command.bSawA && Command.bSawB &&
            Command.ExtraHandoffs == 2 * ByB && TrafficA.Matches(Answers - ByB, Answers + ByB) &&
            TrafficB.Matches(ByB, Answers + ByB + FinalHandoff);
    }

    bool NormalCounts(const FStep& Step, int32 ExpectedA) const
    {
        // Count the draw separately. A Tempting Target adds one answer to
        // B's journal on A's turn. All other card choices belong to A.
        const int32 DrawAndChoices = DrawsA() ? 1 + Command.Submitted : 0;
        const int32 ByB = Command.bTempting ? 1 : 0;
        return JournalA.Accepted.Num() == ExpectedA + PathSubmissions(Step) + DrawAndChoices - ByB &&
            JournalB.Accepted.Num() == 4 + ByB;
    }

    bool MovementJournal(const FStep& Step)
    {
        const bool bA = Same(Step.Player, A);
        auto& Journal = bA ? JournalA : JournalB;
        if (Index > 0)
        {
            const auto& Prior = Route[Index - 1];
            // B's unbound deployment rejection leaves its request active.
            // A recorded movement rejection consumes the submitted request.
            if ((Prior.Action == EAction::Submit || Prior.Action == EAction::Confirm || RecordedRejection(Prior.Action)) &&
                Prior.View != EView::Missions)
            {
                if (!Same(Step.Player, Prior.Player) || PreviousRequest.IsEmpty() || Journal.Accepted.Contains(PreviousRequest))
                { return false; }
                Journal.Accepted.Add(PreviousRequest);
                if (ArrivalEditor(Prior.View)) { ++Journal.Placements; }
            }
        }
        // Track the issuer of every Command answer, including private ones.
        // Only public Movement and later steps have visible aliases for both.
        if (!Battle(Step.View) || DrawPending(Step.View) || AfterDraw(Step.View)) { return true; }
        // Preserve the complete source inventory, even when this
        // preview exposes only one of the issued units in round two.
        const int32 SelectedFrom = bA && (Step.View == EView::MovementAction || Step.View == EView::RoundTwoScoutAction) ? 3 :
            bA && (Step.View == EView::SecondAction || Step.View == EView::RoundTwoDeepAction) ? 2 :
            bA && (Step.View == EView::LastAction || VehicleAction(Step.View)) ? 1 :
            !bA && Step.View == EView::MovementActionB ? 1 : 0;
        const bool bScoutFinish = ChecksScoutFinish(Step);
        const bool bOpeningSelection = bA && BothFixed() &&
            (Step.View == EView::MovementUnit || Step.View == EView::MovementAction ||
             Step.View == EView::SecondUnit || Step.View == EView::SecondAction ||
             Step.View == EView::LastUnit || Step.View == EView::LastAction);
        if (Step.PlacedRound || bScoutFinish || bOpeningSelection)
        {
            // The acting player must retain the full issued list while
            // refreshing, handing off and returning to a pending hold.
            auto& Inventory = bA ? InventoryA : InventoryB;
            const auto& View = Session->GetState();
            if (Step.Action == EAction::Submit && Same(View.RequestType, TEXT("select_movement_unit")))
            {
                Inventory.Reset();
                for (const auto& Row : View.Options) { Inventory.Add(Row.Id); }
            }
            if (SelectedFrom && (Inventory.Num() != SelectedFrom || !Access::MatchesSelection(*Session, Inventory)))
            { return false; }
        }
        const bool bReturn = ChecksReturn(Step);
        const bool bCleanup = PlaysScoutCoherency() && (CoherencyStage(Step.View) || Step.View == EView::AfterBravery ||
            (PlaysScoutRecovery() && TurnB(Step.View)));
        const int32 MovementAnswers = Step.View == EView::FireOverwatchA ? 2 : Step.View == EView::MovementActionB ? 1 : 0;
        const int32 CleanupAnswers = CleanupCount();
        // On the original uninterrupted route the waiting player keeps no retired Movement aliases.
        const int32 RetiredAliases = CleanupAnswers ? CleanupAnswers + MovementAnswers : 0;
        if (!Access::PairAuthority(*Session, Journal, RevealedMissions, SelectedFrom,
            Step.View == EView::ReselectVehicle, bScoutFinish, bReturn, bCleanup ? RetiredAliases : INDEX_NONE))
        { return false; }
        if (bReturn)
        {
            // Each player sees a new alias even for a prompt that has no public controls.
            Journal.ReturnRequests.AddUnique(Journal.Request);
            const int32 Expected = Step.View == EView::ShootingB ? 1 : Step.View == EView::ReturnType ? 2 :
                Step.View == EView::AfterReturn ? 3 : (Step.View == EView::ReturnGroups || Step.View == EView::AfterReturnHold) ?
                    4 : 4 + ReturnRifle.Answers();
            if (Journal.ShootingRequests.Contains(Journal.Request) || Journal.ReturnRequests.Num() != Expected) { return false; }
            // The final rifle's successor is also the first round-two request.
            if (Step.View != EView::RoundTwo) { return true; }
        }
        else if (Journal.ReturnRequests.Contains(Journal.Request)) { return false; }
        if (bScoutFinish)
        {
            // Both players must see a fresh alias for every new choice,
            // including the observer whose public view has no controls.
            Journal.ScoutRoundTwoRequests.Add(Journal.Request);
            return !Journal.ShootingRequests.Contains(Journal.Request) &&
                Journal.ScoutRoundTwoRequests.Num() ==
                    1 + RoundTwoAnswers(EView::RoundTwoMovementB, DeepFirst()) + LateAnswers;
        }
        if (ChoosesScoutType() && ShootingStageA(Step.View))
        {
            // Check the verified alias even when the waiting viewer has no controls.
            Journal.ShootingRequests.Add(Journal.Request);
            const int32 Answers = Step.View == EView::DeepType ? ScoutShootingAnswers(LastRifleStage) + 1 :
                ScoutShootingAnswers(Step.View);
            return Journal.ShootingRequests.Num() == 1 + FinishedRifles.StageOffset(OpeningGroupCount(), Step.View) + Answers;
        }
        if (ChecksScoutRoundTwo() && RoundTwoAnswers(Step.View) >= 0)
        {
            // Include the rejected placement, fresh selection and Ingress, and
            // every subsequent request even when the viewer has no visible buttons.
            Journal.ScoutRoundTwoRequests.Add(Journal.Request);
            return !Journal.ShootingRequests.Contains(Journal.Request) &&
                Journal.ScoutRoundTwoRequests.Num() == 1 + RoundTwoAnswers(Step.View, DeepFirst());
        }
        if (bCleanup)
        {
            // Each viewer must see one fresh alias per removal, free decline
            // and Movement answer, then one for the unanswered successor.
            Journal.CoherencyRequests.AddUnique(Journal.Request);
            return !Journal.ShootingRequests.Contains(Journal.Request) &&
                Journal.CoherencyRequests.Num() == 1 + CleanupAnswers + MovementAnswers;
        }
        if (CoherencyStage(Step.View) || (HoldsScoutsB() && TurnB(Step.View)))
        { return !Journal.ShootingRequests.Contains(Journal.Request); }
        return true;
    }

    bool PostMovementCounts(const FStep& Step) const
    {
        // Start with the stationary route. B's invalid deployment adds one
        // distinct command and one exact replay. Every path, including either player's
        // recorded detour, adds one command, two handoffs and six projections.
        const int32 Paths = PathSubmissions(Step) + BPathSubmissions(Step);
        const auto Counts = [&](int32 StationaryAccepted, int32 Handoffs, int32 Reads)
        {
            const int32 Unique = StationaryAccepted + 1 + Paths;
            return Commands.Num() == Unique && Posts == Unique + 1 &&
                Metadata == Handoffs + 2 * Paths && Projections == Reads + 6 * Paths;
        };
        // The last rifle contributes no group choice. A rifle with saves
        // adds one handoff to B and one back to A.
        const int32 Prior = FinishedRifles.StageOffset(OpeningGroupCount(), Step.View);
        const int32 PriorHandoffs = 2 * FinishedRifles.Defended;
        const int32 Answers = RoundTwoAnswers(Step.View, DeepFirst());
        if (Answers >= 0)
        {
            // Each additional answer includes two handoffs, three
            // refreshes and the projection following the POST.
            return Counts(26 + Answers, 56 + 2 * Answers, 155 + 6 * Answers);
        }
        switch (Step.View)
        {
        case EView::Shooting:
            return Step.Action == EAction::HandOff ? Counts(21, 40, 113) :
                Step.Action == EAction::Submit && Counts(21, 42, 117);
        // Each further Shooting choice by A adds two handoffs and six reads.
        case EView::ScoutType: return Step.Action == EAction::Submit && Counts(22, 44, 123);
        case EView::DeepShooter: return Step.Action == EAction::Stop && Counts(23, 46, 129);
        case EView::ScoutDeclaration: return Step.Action == EAction::Submit && Counts(23, 46, 129);
        case EView::AfterHoldFire: return Step.Action == EAction::Stop && Counts(24, 48, 135);
        case EView::ScoutGroups:
            return Step.Action == (ChoosesScoutGroup() ? EAction::Submit : EAction::Stop) && Counts(24, 48, 135);
        case EView::ScoutHit:
        case EView::ScoutSecondHit:
        {
            const int32 Added = Prior + ScoutAttack(Step.View) - 1;
            return Step.Action == (KeepsScoutHits() ? EAction::Submit : EAction::Stop) &&
                Counts(25 + Added, 50 + 2 * Added + PriorHandoffs, 141 + 6 * Added + 2 * PriorHandoffs);
        }
        case EView::AfterScoutHits:
        case EView::AfterFirstWound:
        case EView::AfterSecondWound:
        case EView::AfterSaveFromOneWound:
        case EView::AfterSaveFromTwoWounds:
        case EView::AfterSecondSave:
        case EView::AfterAllocationOneWound:
        case EView::AfterAllocationTwoWounds:
        case EView::AfterAllocationTwoSaves:
        case EView::AfterSecondAllocation:
        {
            const int32 Answered = Prior + WoundsKept(Step.View) + DefenderAnswers(Step.View);
            const int32 Extra = PriorHandoffs + (Same(Step.Player, B) ? 1 : SavesKept(Step.View) ? 2 : 0);
            return Step.Action == EAction::Stop &&
                Counts(27 + Answered, 54 + 2 * Answered + Extra, 153 + 6 * Answered + 2 * Extra);
        }
        case EView::MovementUnitB: return Counts(22, 45, 125);
        case EView::MovementActionB: return Counts(23, 47, 131);
        case EView::NormalPathB: return Counts(24, 49, 137);
        case EView::NormalCorrectionB: return Counts(25, 51, 143);
        case EView::FireOverwatchA: return Counts(24, 50, 139);
        case EView::ShootingB: return Counts(25, 53, 147);
        default: return false;
        }
    }

    // A skips Deep Strike in one answer or selects it and then answers the
    // type request. Each answer includes a round trip through B's waiting view.
    // Repeat that check for B's selection, B's hold, A's free decline and B's skip.
    // Switching the actor adds one handoff and two reads in each direction.
    bool MatchesRifleTraffic(const FScoutTotals& Totals, int32 AAnswers, int32 BAnswers = 0,
        int32 ActorChanges = 0, bool bFinal = false) const
    {
        const int32 Added = Totals.Answers(OpeningGroupCount()) + AAnswers + BAnswers;
        // Count recorded answers here, including any failed arrival. The unbound
        // deployment and its exact replay add one command and two POSTs.
        const int32 Recorded = 25 + Added;
        const int32 ByB = Totals.Saves + Totals.Allocations + BAnswers;
        // A completed result adds metadata to the three final refreshes.
        // Two fresh clients each open and refresh, adding four reads of each kind.
        return Commands.Num() == Recorded + 1 && Posts == Recorded + 2 &&
            Metadata == 50 + 2 * Added + 2 * Totals.Defended + ActorChanges + (bFinal ? 7 : 0) &&
            Projections == 141 + 6 * Added + 4 * Totals.Defended + 2 * ActorChanges + (bFinal ? 4 : 0) &&
            JournalA.Accepted.Num() == 18 + Added - ByB && JournalB.Accepted.Num() == 5 + ByB;
    }

    bool CompletionCounts() const
    {
        // From ArrivalReaction add 42 answers, each followed by a projection,
        // two handoffs and three refreshes. There are 23 additional handoffs
        // with a refresh when the actor changes. The two reopens each refresh.
        const int32 Extra = DeepFirst() ? 2 : 0;
        return JournalA.Accepted.Num() == 51 + Extra && JournalB.Accepted.Num() == 24 &&
            AfterDeploymentA.Stage == EView::GameComplete && AfterDeploymentB.Stage == EView::GameComplete &&
            Commands.Num() == 78 + Extra && Posts == 79 + Extra &&
            Metadata == 188 + 2 * Extra && Projections == 511 + 6 * Extra;
    }

    bool DeepFirst() const
    {
        return Stop == EStop::FirstADeep || Stop == EStop::SecondAScouts ||
            Stop == EStop::RedeployDeepFirst || Stop == EStop::PrebattleDeepFirst ||
            Stop == EStop::FixedDeploymentDeepFirst || Stop == EStop::FixedMovementDeepFirst ||
            Stop == EStop::MixedTacticalDeepFirst || Stop == EStop::MixedFixedDeepFirst ||
            Stop == EStop::PairDeploymentDeepFirst || Stop == EStop::PairMovementDeepFirst ||
            Stop == EStop::PairOrderDSV || Stop == EStop::PairOrderDVS ||
            Stop == EStop::PairNormalDeepFirst || Stop == EStop::PairNormalHoldsDeepFirst ||
            Stop == EStop::PairScoutTypeDeepFirst || Stop == EStop::PairScoutRangeDeepFirst ||
            Stop == EStop::PairHoldFireDeepFirst || Stop == EStop::PairScoutSubsetDeepFirst ||
            Stop == EStop::PairScoutResolveDeepFirst || Stop == EStop::PairScoutOneDeepFirst ||
            Stop == EStop::PairScoutPartialEndDeepFirst ||
            Stop == EStop::PairScoutDeclareDeepFirst || Stop == EStop::PairScoutGroupDeepFirst ||
            Stop == EStop::PairScoutHitsDeepFirst || Stop == EStop::PairScoutWoundsDeepFirst ||
            Stop == EStop::PairScoutSavesDeepFirst || Stop == EStop::PairScoutAllocateDeepFirst ||
            Stop == EStop::PairScoutSecondDeepFirst || Stop == EStop::PairScoutLoopDeepFirst ||
            Stop == EStop::PairScoutAutoDeepFirst || Stop == EStop::PairScoutLastDeepFirst ||
            Stop == EStop::PairScoutEndDeepFirst || Stop == EStop::PairScoutDeepDeepFirst ||
            Stop == EStop::PairScoutCoherencyDeepFirst || Stop == EStop::PairScoutCoherencyRangeDeepFirst ||
            Stop == EStop::PairScoutRepeatDeepFirst || Stop == EStop::PairScoutBraveryDeepFirst ||
            Stop == EStop::PairScoutRecoveryDeepFirst || Stop == EStop::PairBHoldDeepFirst ||
            Stop == EStop::PairAOverwatchDeepFirst ||
            Stop == EStop::PairBEndDeepFirst || Stop == EStop::PairScoutRoundTwoDeepFirst ||
            Stop == EStop::PairScoutArrivalDeepFirst || Stop == EStop::PairScoutTurnDeepFirst ||
            Stop == EStop::PairScoutFinishDeepFirst || Stop == EStop::PairScoutReturnDeepFirst ||
            Stop == EStop::PairReturnDeclareDeepFirst || Stop == EStop::PairReturnGroupDeepFirst ||
            Stop == EStop::PairReturnRifleDeepFirst || Stop == EStop::PairReturnVolleyDeepFirst ||
            Stop == EStop::PairReturnSubsetDeepFirst || Stop == EStop::PairReturnOneDeepFirst ||
            Stop == EStop::PairReturnHoldDeepFirst || Stop == EStop::PairTwoSquadsDeepFirst ||
            Stop == EStop::PairBNormalDeepFirst || Stop == EStop::PairBNormalEndDeepFirst ||
            Stop == EStop::PairNormalRoundTwoDeepFirst || Stop == EStop::PairRoundTwoDeepFirst ||
            Stop == EStop::PairSecondDeepFirst || Stop == EStop::PairArrivalDeepFirst ||
            Stop == EStop::PairCompleteDeepFirst || Stop == EStop::TacticalDrawADeepFirst;
    }

    // Resolve no dice here. Check the observed changes against the only
    // models touched by the explicit choices or Core's forced allocations.
    bool ScoutHealthMatches(const FLiveCoreState& View, const FStep& Step, const TArray<int32>& Health)
    {
        auto& History = Same(Step.Player, A) ? AfterDeploymentA : AfterDeploymentB;
        if (History.Stage == Step.View && History.Health != Health) { return false; }
        const bool bSave = View.DecisionPresentation == Presentation::ScoutArmourPending ||
            (View.OpeningScoutSave && Same(View.RequestType, TEXT("use_stratagem")));
        const bool bAwaiting = View.DecisionPresentation == Presentation::ScoutAllocationPending ||
            Same(View.RequestType, AllocateModel);
        int32 Last = INDEX_NONE;
        if (!MatchesScoutDamage(History.BeforeRifle, Health, BMembers, ChosenScouts,
            bSave ? 0 : SavesKept(Step.View), bAwaiting, Last,
            RepeatsScoutCoherency() && History.SelectedWounds.IsValidIndex(0) && History.SelectedWounds[0] == 2))
        { return false; }
        const int32 Choices = ChosenScouts.Num();
        if (Choices)
        {
            auto& Outcomes = History.SelectedWounds;
            if (Outcomes.Num() == Choices - 1) { Outcomes.Add(Health[Last]); }
            if (Outcomes.Num() != Choices || Outcomes.Last() != Health[Last]) { return false; }
        }
        History.Health = Health;
        return true;
    }

    bool CarriesReturnDamage(const FStep& Step) const
    {
        return Step.View == EView::ReturnRifle || (PlaysReturnVolley() &&
            (RoundTwoAnswers(Step.View) >= 0 || Step.PlacedRound || Step.View == EView::GameComplete));
    }

    bool BoardMatches(const FLiveCoreState& View, const FStep& Step)
    {
        const bool bEnded = AfterScoutShooting(Step.View);
        const bool bReturnDamage = CarriesReturnDamage(Step);
        const bool bAfterRifles = bEnded || bReturnDamage || Step.View == EView::DeepType || (HoldsScoutsB() && TurnB(Step.View)) ||
            (EndsShootingB() && (RoundTwoAnswers(Step.View) >= 0 || Step.PlacedRound || Step.View == EView::GameComplete));
        const bool bRifle = bAfterRifles || Step.View == EView::ScoutGroups || ScoutAttack(Step.View) || WoundsKept(Step.View) >= 0;
        const auto& Missing = View.OpeningDestroyedScoutIds;
        const int32 Destroyed = Missing.Num();
        const auto& MissingA = View.OpeningDestroyedAlphaScoutIds;
        const auto& ScoutsA = DeepFirst() ? Offer.Members : FirstAMembers;
        for (int32 I = 0; I < MissingA.Num(); ++I)
        {
            if (!bReturnDamage || (I && MissingA[I - 1].Compare(MissingA[I], ESearchCase::CaseSensitive) >= 0) ||
                !ScoutsA.ContainsByPredicate([&](const auto& Member) { return Same(Member.ModelId, MissingA[I]); }))
            { return false; }
        }
        if (ScoutAllocations(bAfterRifles ? LastRifleStage : Step.View) != ChosenScouts.Num() || (!bRifle && Destroyed)) { return false; }
        for (int32 I = 0; I < Destroyed; ++I)
        {
            if ((I && Missing[I - 1].Compare(Missing[I], ESearchCase::CaseSensitive) >= 0) ||
                !BMembers.ContainsByPredicate([&](const auto& Member) { return Same(Member.ModelId, Missing[I]); }))
            { return false; }
        }
        const bool bComplete = AfterDeployment(Step.View);
        if (bComplete && ChoosesScoutGroup() && (!View.BoardBoundsInches.bIsValid ||
            View.BoardBoundsInches.Min != FVector2D(0, 0) || View.BoardBoundsInches.Max != FVector2D(44, 60)))
        { return false; }
        const bool bAfterA = Step.View == EView::APlaced || Step.View == EView::RemainingAUnit ||
            Step.View == EView::SecondPlacement || Step.View == EView::WaitingForSecond || bComplete;
        if (Step.View != EView::BPlaced && Step.View != EView::AUnit && Step.View != EView::WaitingForA &&
            !(Step.View == EView::Placement && Same(Step.Player, A)) && !bAfterA)
        { return View.Models.IsEmpty() && View.UnplacedModelCount == 14; }
        const int32 FirstCount = DeepFirst() ? 3 : 5;
        const bool bArrived = VehicleArrived(Step.View) || Step.PlacedRound || Step.View == EView::GameComplete;
        const int32 Count = bArrived ? 9 : bComplete ? 8 : bAfterA ? FirstCount : 0;
        // Unplaced includes a destroyed model as well as the reserve vehicle.
        if (!DraftCleared() || View.Models.Num() != 5 + Count - Destroyed - MissingA.Num() ||
            View.UnplacedModelCount != 9 - Count + Destroyed + MissingA.Num()) { return false; }
        const auto* Vehicle = View.Models.FindByPredicate([](const auto& Model) { return Same(Model.Id, VehicleModel); });
        if ((Vehicle != nullptr) != bArrived) { return false; }
        if (Vehicle && (!Same(Vehicle->OwnerPlayerId, A) || Vehicle->PositionInches != FVector(7, 57, 0) ||
            Vehicle->FacingDegrees != 0 || ArrivalPoses.Num() != 1 || !Same(Vehicle->Id, ArrivalPoses[0].ModelId)))
        { return false; }
        TArray<int32> Health, HealthA;
        TSet<FString> Checked;
        const auto Group = [&](const TCHAR* Owner, const TArray<FLiveCoreDeploymentMember>& Members,
            const TArray<FLiveCoreDeploymentPose>& Expected, int32 Size, double StartY)
        {
            if (Members.Num() != Size || Expected.Num() != Size) { return false; }
            for (int32 Row = 0; Row < Size; ++Row)
            {
                const auto& Pose = Expected[Row];
                const auto* Model = View.Models.FindByPredicate([&](const auto& Item) { return Same(Item.Id, Pose.ModelId); });
                const bool bA = Same(Owner, A);
                const bool bRangeScouts = RangeBoard() && Size == 5;
                const double Offset = 1.8 * (Row % 3);
                const FVector2D Input = !bA && CoherencyBoard() && Row == 2 ? FVector2D(2.8, 12.2) : bRangeScouts ?
                    FVector2D(1.0 + 1.8 * (Row / 3), bA ? 43.0 + Offset : 17.0 - Offset) :
                    FVector2D((bA ? 2.0 : 3.0) + 1.8 * (Row / 3), (RangeBoard() ? 50.0 : StartY) + Offset);
                const bool bMoved = Size == 5 && (bA ? PathSubmissions(Step) : BPathSubmissions(Step)) > 0;
                constexpr double EndY[] = {37.2, 39.0, 40.8, 39.0, 40.8};
                const FVector2D End = !bMoved ? Input : bRangeScouts ?
                    FVector2D(Input.X, EndY[Row]) : ScoutEnd(Input, DeepFirst(), false, !bA);
                if (!Pose.PositionInches.Equals(Input, 1.e-9) || Pose.FacingDegrees != (bA ? 0.0 : 180.0) ||
                    !Same(Pose.ModelId, Members[Row].ModelId) || Checked.Contains(Pose.ModelId)) { return false; }
                Checked.Add(Pose.ModelId);
                if (bA && Size == 5 && bReturnDamage)
                {
                    if (MissingA.ContainsByPredicate([&](const FString& Lost) { return Same(Lost, Pose.ModelId); }))
                    {
                        if (Model) { return false; }
                        HealthA.Add(0);
                        continue;
                    }
                    if (!Model || !Same(Model->PlacedUnitId, MoveScouts) || !Model->Wounds ||
                        Model->Wounds->Starting != 2 || Model->Wounds->Remaining < 1 || Model->Wounds->Remaining > 2)
                    { return false; }
                    HealthA.Add(Model->Wounds->Remaining);
                }
                if (!bA && Missing.ContainsByPredicate([&](const FString& Lost) { return Same(Lost, Pose.ModelId); }))
                {
                    if (Model) { return false; }
                    Health.Add(0);
                    continue;
                }
                if (!Model || !Same(Model->OwnerPlayerId, Owner) || Model->Rectangle || Model->Ellipse ||
                    !FMath::IsNearlyEqual(Model->RadiusInches, 16.0 / 25.4, 1.e-9) ||
                    Model->RadiusInches != Members[Row].RadiusInches || Model->FacingDegrees != Pose.FacingDegrees ||
                    !Model->PositionInches.Equals(FVector(End, 0), 1.e-9)) { return false; }
                const bool bIntact = (HoldsFire() || (OpeningSubsetCount() && (bA || !bRifle || Step.View == EView::ScoutGroups))) &&
                    ShootingStageA(Step.View);
                if ((bIntact || (HoldsReturnFire() && bA && AfterReturnType(Step.View))) &&
                    (!Model->Wounds || Model->Wounds->Starting != 2 || Model->Wounds->Remaining != 2)) { return false; }
                if (bA && bAfterRifles && Step.View == EView::GameComplete && !(Size == 5 && bReturnDamage))
                {
                    const auto& Initial = Same(Step.Player, A) ? AfterDeploymentA.StartingBoard : AfterDeploymentB.StartingBoard;
                    const auto* Start = Initial.FindByPredicate([&](const auto& Item) { return Same(Item.Id, Model->Id); });
                    if (!Start || !Same(Model->PlacedUnitId, Start->PlacedUnitId) || !Model->Wounds || !Start->Wounds ||
                        Model->Wounds->Starting != Start->Wounds->Starting || Model->Wounds->Remaining != Start->Wounds->Remaining)
                    { return false; }
                }
                if (!bA && bRifle)
                {
                    if (!Same(Model->PlacedUnitId, MoveScoutsB) || !Model->Wounds || Model->Wounds->Starting != 2 ||
                        Model->Wounds->Remaining < 1 || Model->Wounds->Remaining > 2) { return false; }
                    Health.Add(Model->Wounds->Remaining);
                }
            }
            return true;
        };
        if (!Group(B, BMembers, BPoses, 5, 3.0) ||
            (bAfterA && !Group(A, FirstAMembers, FirstAPoses, FirstCount, 50.0)) ||
            (bComplete && !Group(A, Offer.Members, Poses, 8 - FirstCount, 44.0))) { return false; }
        if (bReturnDamage)
        {
            // Bind the last assignment to the Movement receipt even if A
            // answered it. Freeze the per-member ledger before any hold.
            if (Step.View == EView::ReturnRifle || Step.View == EView::RoundTwo)
            {
                if (!ReturnRifle.CheckHealth(View, HealthA, ScoutsA)) { return false; }
            }
            else if (ReturnRifle.Next != EReturnPrompt::Complete || HealthA != ReturnRifle.Health) { return false; }
        }
        if (bAfterRifles)
        {
            // Keep the same five IDs in deployment order, including a zero
            // for each destroyed Scout, even on the fresh terminal opens.
            if (AfterDeploymentA.Health != AfterDeploymentB.Health) { return false; }
            auto Expected = AfterDeploymentA.Health;
            if (Step.View == EView::AfterCoherency || (!CoherencyChoices.IsEmpty() &&
                (Step.View == EView::AfterBravery || (PlaysScoutRecovery() && TurnB(Step.View)))))
            {
                if (!PlaysScoutCoherency() || CoherencyChoices.IsEmpty()) { return false; }
                for (int32 I = 0; I < CoherencyChoices.Num(); ++I)
                {
                    const auto& Choice = CoherencyChoices[I];
                    const int32 Removed = BMembers.IndexOfByPredicate([&](const auto& Member)
                    { return Same(Member.ModelId, Choice); });
                    if (!Expected.IsValidIndex(Removed) || Expected[Removed] <= 0 || !Missing.Contains(Choice) ||
                        !AfterDeploymentB.CoherencyRows.IsValidIndex(I) || !AfterDeploymentB.CoherencyRows[I].Contains(Choice))
                    { return false; }
                    Expected[Removed] = 0;
                }
            }
            if (Health != Expected) { return false; }
        }
        else if (bRifle && !ScoutHealthMatches(View, Step, Health)) { return false; }
        if (AllocatesSecondScout() && bRifle)
        {
            // The recorded army selections stay fixed. The placed roster
            // follows the current delivery and excludes a confirmed casualty.
            auto& Roster = (Same(Step.Player, A) ? AfterDeploymentA : AfterDeploymentB).ScoutRoster;
            const auto Current = LiveCorePresentation::BuildPublicRosterSummary(View);
            if (Roster.IsEmpty()) { Roster = Current; }
            const auto Placed = Warhammer::LiveCore::PlacedUnitRows(View);
            const auto* Squad = Placed.FindByPredicate([](const auto& Unit)
            { return Same(Unit.OwnerPlayerId, B) && Same(Unit.UnitId, MoveScoutsB); });
            if (Current.IsEmpty() || !Same(Roster, Current)) { return false; }
            if (bReturnDamage)
            {
                const auto* Target = Placed.FindByPredicate([](const auto& Unit)
                { return Same(Unit.OwnerPlayerId, A) && Same(Unit.UnitId, MoveScouts); });
                if (MissingA.Num() == 5 ? Target != nullptr :
                    !Target || Target->ModelIds.Num() != 5 - MissingA.Num() ||
                    Target->Members.Num() != Target->ModelIds.Num()) { return false; }
                for (const auto& Member : ScoutsA)
                {
                    const bool bPresent = Target && Target->ModelIds.ContainsByPredicate(
                        [&](const auto& Model) { return Same(Member.ModelId, Model); });
                    if (bPresent == MissingA.ContainsByPredicate(
                        [&](const FString& Lost) { return Same(Member.ModelId, Lost); })) { return false; }
                }
            }
            if (Destroyed == 5)
            {
                return PlaysScoutLast() && (bEnded ? View.DecisionPresentation == Presentation::ScoutMovementPending :
                    Step.View == EView::DeepType || DeepOnly(View)) &&
                    Placed.Num() == 2 && !Squad;
            }
            if (bArrived)
            {
                const auto* Reserve = Placed.FindByPredicate([](const auto& Unit)
                { return Same(Unit.OwnerPlayerId, A) && Same(Unit.UnitId, MoveVehicle); });
                if (!Vehicle || !Same(Vehicle->PlacedUnitId, MoveVehicle) || !Vehicle->Wounds ||
                    Vehicle->Wounds->Starting != 12 || Vehicle->Wounds->Remaining != 12 ||
                    !Reserve || Reserve->ModelIds.Num() != 1 || !Same(Reserve->ModelIds[0], VehicleModel) ||
                    Reserve->Members.Num() != 1) { return false; }
            }
            if (Placed.Num() != (bArrived ? 4 : MissingA.Num() == 5 ? 2 : 3) || !Squad ||
                Squad->ModelIds.Num() != 5 - Destroyed || Squad->Members.Num() != Squad->ModelIds.Num()) { return false; }
            for (const auto& Member : BMembers)
            {
                const bool bPresent = Squad->ModelIds.ContainsByPredicate([&](const auto& Model)
                { return Same(Model, Member.ModelId); });
                if (bPresent == Missing.ContainsByPredicate([&](const FString& Lost) { return Same(Member.ModelId, Lost); }))
                { return false; }
            }
        }
        return true;
    }

    void StartObserving()
    {
        Access::ObserveRequests(*Session, [this](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        { Observe(Verb, Path, bMutation, bAdmin); });
    }

    void Observe(const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
    {
        if (Index == 0) { bUnexpected = true; return; }
        const auto& View = Session->GetState();
        const auto Action = Route[Index - 1].Action;
        const FString Base = TEXT("/sessions/") + Id;
        ++Seen;
        bUnexpected |= bAdmin || !View.bBusy || !Retired(View);
        const auto& Next = Route[Index];
        if (DrawsA() && (Next.View == EView::AfterDrawA || Movement(Next.View) || Next.View == EView::FireOverwatch))
        {
            auto& Traffic = Same(Next.Player, A) ? TrafficA : TrafficB;
            if (bMutation) { ++Traffic.Posts; }
            else if (Same(Path, Base)) { ++Traffic.Metadata; }
            else { ++Traffic.Projections; }
        }
        if (Action == EAction::HandOff) { bUnexpected |= !Curtain(View, Route[Index].Player); }
        else if (Action == EAction::Reopen && Seen == 1)
        { bUnexpected |= !View.ViewerPlayerId.IsEmpty() || View.bHasSession; }
        else { bUnexpected |= !Same(View.ViewerPlayerId, Route[Index].Player); }
        const bool bPlacement = Action == EAction::SubmitInvalid || Action == EAction::Reconcile ||
            Action == EAction::Confirm || RecordedRejection(Action);
        if ((Action == EAction::Submit || bPlacement) && Seen == 1)
        {
            ++Posts;
            bUnexpected |= !bMutation || !Same(Verb, TEXT("POST")) || !Same(Path, Base + TEXT("/commands"));
            if (bPlacement) { bUnexpected |= !CheckPlacementCommand(Action); }
            return;
        }
        bUnexpected |= bMutation || !Same(Verb, TEXT("GET")) || !View.MissionSummary.IsEmpty();
        const bool bFinal = Next.View == EView::GameComplete;
        if (Seen == 1 && (Action == EAction::HandOff || Action == EAction::Reopen ||
            (bFinal && Action == EAction::Refresh)))
        {
            ++Metadata;
            bUnexpected |= !Same(Path, Base);
            return;
        }
        ++Projections;
        bUnexpected |= Seen != (Action == EAction::Refresh && !bFinal ? 1 : 2) || !Same(Path, Base + TEXT("/projection"));
        if (Action == EAction::SubmitInvalid) { bUnexpected = true; }
        if (Action == EAction::Reconcile)
        {
            // The repeated unbound 422 can authorize only this read. Expect no command receipt.
            bUnexpected |= !Locked(View, false) || !Same(View.Error, Diagnostic);
        }
        if (RecordedRejection(Action))
        {
            Receipt = View.SessionRevision;
            bUnexpected |= View.LastHttpStatus != 422 || !RejectionReceipt(View, Action == EAction::BeyondEdge);
        }
        if (Action == EAction::Submit || Action == EAction::Confirm)
        {
            // The final POST supplies the result. Its projection GET starts
            // with no HTTP status and must not publish the result early.
            Receipt = View.SessionRevision;
            bUnexpected |= bFinal ? View.LastHttpStatus != 0 || !Access::FinalReceipt(*Session) : View.LastHttpStatus != 200;
            bUnexpected |= !View.bLastCommandHasOutcome ||
                !View.bLastCommandAccepted || !View.bLastCommandCommitted || !Same(View.LastOutcomeCode, TEXT("command_committed"));
        }
    }

    bool TransitionMatches(const FLiveCoreState& View, bool bRecorded) const
    {
        if (Index == 0) { return View.AcceptedActionCount == 0 && View.ProjectionVersion == 1; }
        const auto Action = Route[Index - 1].Action;
        if (Action == EAction::HandOff || Action == EAction::Reopen)
        { return Seen == 2 && NoReceipt(View) && View.ProjectionVersion == 1; }
        if (Action == EAction::SubmitInvalid) { return Seen == 1; }
        if (View.ProjectionVersion <= Delivery) { return false; }
        if (bRecorded)
        {
            if (View.AcceptedActionCount != LocalCount || View.ProjectionRevision != Receipt) { return false; }
            return RecordedRejection(Action)
                ? Seen == 2 && Receipt > Revision && !Same(View.RequestId, PreviousRequest)
                : Action == EAction::Refresh && Seen == 1 && Receipt == Revision && Same(View.RequestId, PreviousRequest);
        }
        if (Action == EAction::Reconcile)
        {
            return Seen == 2 && View.ProjectionRevision == Revision && Same(View.RequestId, Offer.RequestId) &&
                View.AcceptedActionCount == LocalCount && Same(View.LastOutcomeCode, TEXT("proposal_invalid")) &&
                !View.bLastCommandHasOutcome && !View.bLastCommandAccepted && !View.bLastCommandCommitted;
        }
        if (Action == EAction::Refresh)
        {
            return Seen == (View.FinalResult ? 2 : 1) &&
                View.ProjectionRevision == Revision && Same(View.RequestId, PreviousRequest) &&
                View.AcceptedActionCount == LocalCount && (LocalCount == 0 ? NoReceipt(View) :
                    View.bLastCommandHasOutcome && View.bLastCommandAccepted && View.bLastCommandCommitted);
        }
        return Seen == 2 && Receipt > Revision && View.ProjectionRevision == Receipt &&
            !Same(View.RequestId, PreviousRequest) && View.AcceptedActionCount == LocalCount + 1 &&
            View.bLastCommandHasOutcome && View.bLastCommandAccepted && View.bLastCommandCommitted &&
            Same(View.LastOutcomeCode, TEXT("command_committed"));
    }

    bool MatchesStep(const FLiveCoreState& View, const FStep& Step)
    {
        if (!(Step.View == EView::AfterReturn && Same(Step.Player, B) &&
            View.DecisionPresentation == Presentation::ReturnDeclarationPending) &&
            (View.OpeningReturnRifles || !View.OpeningReturnTargets.IsEmpty())) { return false; }
        if (Step.View == EView::Locked) { return true; } // Locked() checked the retired presentation.
        const bool bDraw = DrawPending(Step.View) && Same(Step.Player, CommandB(Step.View) ? B : A);
        const bool bTacticalMovement = DrawsA() && (Movement(Step.View) || Step.View == EView::FireOverwatch);
        const bool bHasCards = AfterDraw(Step.View) || bTacticalMovement;
        if (View.OpeningDrawOffer.IsValid() != bDraw || View.TacticalDraw.IsSet() != bDraw ||
            (!AfterDraw(Step.View) && View.OpeningKeepOffer) ||
            (!bHasCards && (!View.TacticalCards.IsEmpty() || !View.OpeningTacticalOwner.IsEmpty())) ||
            (bTacticalMovement && !Command.bReplacement)) { return false; }
        const bool bDeploy = Step.View == EView::WaitingForB || Step.View == EView::ScoutUnit ||
            Step.View == EView::Placement || Step.View == EView::Recovered || Step.View == EView::BPlaced ||
            Step.View == EView::AUnit || Step.View == EView::WaitingForA || Step.View == EView::APlaced ||
            Step.View == EView::RemainingAUnit || Step.View == EView::SecondPlacement ||
            Step.View == EView::WaitingForSecond || AfterDeployment(Step.View);
        const bool bFinal = Step.View == EView::GameComplete;
        if ((!bFinal && View.bOpeningDeployment != bDeploy) || (View.PrebattleOffer && !Prebattle(Step.View)) ||
            (View.FixedMovementOffer && !Movement(Step.View) && !CoherencyStage(Step.View) &&
                Step.View != EView::AfterBravery) ||
            (View.ScoutCoherencyOffer && (!CoherencyStage(Step.View) || !Same(Step.Player, B))) ||
            (View.FixedShootingOffer && !ShootingStage(Step.View)) ||
            (View.RedeployOffer && Step.View != EView::RedeployA && Step.View != EView::RedeployB)) { return false; }
        for (const auto& Army : View.PublicArmyRosters)
        {
            const bool bDisclosed = bDeploy || Same(Army.PlayerId, Step.Player);
            if (Army.bAttachmentsDisclosed != bDisclosed || Army.bStartingCargoDisclosed != bDisclosed ||
                !Army.Attachments.IsEmpty() || !Army.StartingCargo.IsEmpty()) { return false; }
        }
        if (Step.View == EView::Missions)
        {
            const auto Prompt = View.SetupPrompt(true, false);
            return Prompt && Prompt->Detail && FString(Prompt->Detail).Contains(TEXT("Fixed / Assassination and Bring It Down")) &&
                View.DecisionPresentation == Presentation::FiniteOptions && View.SecondaryOffer &&
                !View.ReserveOffer && !View.ScoutUnitOffer &&
                View.MissionSummary.IsEmpty() && Same(View.Phase, TEXT("setup / select_secondary_missions")) &&
                Same(View.RequestType, TEXT("select_secondary_missions")) && !View.RequestId.IsEmpty() && View.Options.Num() == 4;
        }
        if (!Same(View.MissionSummary, MissionFor(Step.Player).Summary)) { return false; }
        if (Step.View == EView::SecretMission) { return Waiting(View, false); }
        if (Step.View == EView::SecretReserves)
        {
            if (HiddenB < 0) { HiddenB = View.ProjectionRevision; }
            return Waiting(View, true) && View.ProjectionRevision == HiddenB;
        }
        if (bDeploy)
        {
            const bool bRifles = (Step.View == EView::ScoutDeclaration && Same(Step.Player, A)) ||
                (Step.View == EView::AfterReturn && Same(Step.Player, B) && View.DecisionPresentation == Presentation::Shooting);
            if (View.SecondaryOffer || View.ReserveOffer || View.Shooting.IsValid() != bRifles ||
                View.Melee || !View.DeploymentZones)
            { return false; }
            const auto Prompt = View.SetupPrompt(true, true);
            const bool bA = Same(Step.Player, A);
            if (AfterDeployment(Step.View))
            {
                const auto& Scouts = DeepFirst() ? Offer.Members : FirstAMembers;
                const auto& DeepStrike = DeepFirst() ? FirstAMembers : Offer.Members;
                return (bA ? AfterDeploymentA : AfterDeploymentB).Matches(View, Step.View, Prompt,
                    FMovementGroups{Scouts, DeepStrike, BMembers, DeepFirst(), UsesFixedOpening(), BothFixed(), RangeBoard(),
                        CoherencyBoard(), CleanupCount() > 0, bDeclinedBravery, CarriesReturnDamage(Step),
                        PathSubmissions(Step), BPathSubmissions(Step), Step.PlacedRound, OpeningSubsetCount(), OpeningOrder()},
                    Step.View == EView::ReturnRifle || (Step.View == EView::RoundTwo && PlaysReturnVolley()) ? ReturnRifle.Answers() :
                        Step.View == EView::AfterBravery ? CoherencyChoices.Num() + 1 :
                        CoherencyStage(Step.View) ? CoherencyChoices.Num() : Command.Submitted) &&
                    (!bHasCards || Command.Matches(View, Prompt, DrawsA()));
            }
            if (!Prompt || !Same(View.Phase, TEXT("setup / deploy_armies"))) { return false; }
            if (Step.View == EView::WaitingForB || Step.View == EView::WaitingForA || Step.View == EView::WaitingForSecond)
            {
                return NoChoice(View) && View.DecisionPresentation == Presentation::OtherActor &&
                    Same(Prompt->Title, TEXT("Waiting for a decision"));
            }
            if (Step.View == EView::APlaced && !bA)
            {
                return NoChoice(View) && NoReceipt(View) && View.DecisionPresentation == Presentation::FirstADeployed &&
                    Same(Prompt->Title, TEXT("Player A deployed one unit")) &&
                    Same(Prompt->Detail, TEXT("Hand off to Player A to deploy the remaining unit."));
            }
            const bool bRemaining = Step.View == EView::APlaced || Step.View == EView::RemainingAUnit;
            if (Step.View == EView::ScoutUnit || Step.View == EView::AUnit || bRemaining)
            {
                if (View.DecisionPresentation != Presentation::FiniteOptions || !View.ScoutUnitOffer ||
                    (Step.View == EView::APlaced ? View.AcceptedActionCount != 1 : !NoReceipt(View)) ||
                    !Same(View.RequestType, TEXT("select_deployment_unit")) ||
                    !View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) ||
                    !Same(Prompt->Title, TEXT("Choose a unit to deploy"))) { return false; }
                const auto Issued = [&](int32 Row, const TCHAR* Choice, const TCHAR* Label)
                {
                    return Same(View.Options[Row].Id, Choice) && Same(View.Options[Row].Label, Label) &&
                        View.HasAvailableOption(Choice);
                };
                if (!bA)
                { return View.Options.Num() == 1 && Issued(0, ScoutChoice, TEXT("Deploy army-beta:scout-redeploy-unit")); }
                if (bRemaining)
                {
                    // Only compare A's deliveries. Refresh and return bind a fresh offer to the same unanswered request.
                    if (LastARequest.IsEmpty())
                    {
                        LastARequest = View.RequestId;
                        LastARevision = View.ProjectionRevision;
                    }
                    if (!Same(View.RequestId, LastARequest) || View.ProjectionRevision != LastARevision ||
                        View.ScoutUnitOffer == LastAOffer) { return false; }
                    LastAOffer = View.ScoutUnitOffer;
                    return View.Options.Num() == 1 && (DeepFirst()
                        ? Issued(0, AScoutChoice, TEXT("Deploy army-alpha:scout-redeploy-unit"))
                        : Issued(0, ADeepChoice, TEXT("Deploy army-alpha:deep-strike-unit")));
                }
                return View.Options.Num() == 2 && Issued(0, ADeepChoice, TEXT("Deploy army-alpha:deep-strike-unit")) &&
                    Issued(1, AScoutChoice, TEXT("Deploy army-alpha:scout-redeploy-unit"));
            }
            if (Step.View == EView::BPlaced)
            {
                return NoChoice(View) && View.DecisionPresentation == Presentation::ScoutDeployed &&
                    View.AcceptedActionCount == 2 && Same(Prompt->Title, TEXT("Scouts deployed")) &&
                    Same(Prompt->Detail, TEXT("Hand off to Player A to choose a unit to deploy."));
            }
            if (!View.Deployment) { return false; }
            const auto& Current = *View.Deployment;
            const bool bDeep = bA && (Step.View == EView::SecondPlacement ? !DeepFirst() : DeepFirst());
            const TCHAR* Unit = !bA ? TEXT("army-beta:scout-redeploy-unit") :
                bDeep ? TEXT("army-alpha:deep-strike-unit") : TEXT("army-alpha:scout-redeploy-unit");
            const bool bReturned = bA && Step.Action == EAction::Confirm;
            return View.DecisionPresentation == Presentation::Deployment && Same(Prompt->Title, TEXT("Place models")) &&
                (bReturned ? NoReceipt(View) : View.AcceptedActionCount == 1) && View.Options.IsEmpty() && !View.ScoutUnitOffer &&
                Same(View.RequestType, TEXT("submit_deployment_placement")) &&
                View.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
                Same(Current.RequestId, View.RequestId) && Same(Current.SessionId, Id) && Current.Revision == View.ProjectionRevision &&
                Same(Current.PlayerId, Step.Player) && Same(Current.ArmyId, bA ? TEXT("army-alpha") : TEXT("army-beta")) &&
                Same(Current.UnitId, Unit) && Current.ScoutDelivery && !Current.ArrivalMethods &&
                Current.Action == ELiveCoreGroundAction::Deployment && Current.HasPlacementContext() &&
                Current.Members.Num() == (bDeep ? 3 : 5) &&
                !Current.Members.ContainsByPredicate([](const auto& Member)
                { return Member.ModelId.IsEmpty() || Member.Rectangle || Member.Ellipse || !Member.HasSupport(); });
        }
        if (Step.View == EView::InitialReserves) { return ReserveRows(View, false); }
        if (Remaining.IsEmpty()) { Remaining = View.RequestId; RemainingRevision = View.ProjectionRevision; }
        return ReserveRows(View, true) && Same(View.RequestId, Remaining) && View.ProjectionRevision == RemainingRevision;
    }

    bool Finish(const TCHAR* Error)
    {
        const auto& View = Session->GetState();
        const int32 Before = Seen;
        Session->Shutdown();
        if (Error)
        { Test->AddError(FString::Printf(TEXT("49.5 setup step %d (HTTP %d). %s"), Index, View.LastHttpStatus, Error)); }
        else if (bUnexpected || Seen != Before || !Retired(View) || !View.MissionSummary.IsEmpty())
        { Test->AddError(TEXT("Shutdown must clear the setup view without making another request.")); }
        else if (HoldsReturnFire() && (AfterDeploymentA.Stage != EView::AfterReturnHold ||
            AfterDeploymentB.Stage != EView::AfterReturnHold || Index + 1 != Route.Num()))
        {
            Test->AddError(TEXT("P5-RETURN-HOLD495-INCOMPLETE Expected A's unanswered Movement after B held fire."));
        }
        else if (PlaysReturnOne() && (AfterDeploymentA.Stage != EView::ReturnRifle ||
            AfterDeploymentB.Stage != EView::ReturnRifle || ReturnRifle.Next != EReturnPrompt::Complete ||
            !AfterDeploymentA.EndPrompt || AfterDeploymentA.EndPrompt->Round != 2 ||
            !Same(AfterDeploymentA.EndPrompt->Phase, TEXT("battle / movement")) || Index + 1 != Route.Num()))
        {
            Test->AddError(TEXT("P5-RETURN-ONE495-INCOMPLETE Expected A's unanswered Movement after B's only rifle."));
        }
        else if (FinishesTwoSquads() && (AfterDeploymentA.Stage != EView::GameComplete ||
            AfterDeploymentB.Stage != EView::GameComplete || ReturnRifle.Next != EReturnPrompt::Complete ||
            LateAnswers != 40 || Index + 1 != Route.Num()))
        {
            Test->AddError(FString::Printf(TEXT("P5-TWO-SQUADS495-INCOMPLETE order=%s next=%s late-answers=%d"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"),
                AfterDeploymentA.EndPrompt ? AfterDeploymentA.EndPrompt->Marker : TEXT("unverified"), LateAnswers));
        }
        else if (RouteB() == EScoutRouteB::MoveToRoundTwo)
        {
            Test->AddInfo(FString::Printf(TEXT("P5-B-NORMAL-END495 order=%s holds-a=%s rejected=%d moved-b=5 ")
                TEXT("declines=2 skipped-a=2 skipped-b=1 accepted=27 round=2 turn=A movement=unanswered ")
                TEXT("placed=13 reserve=1 cp-each=3 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"),
                DeepFirst() ? TEXT("scouts,deep,vehicle") : TEXT("scouts,vehicle,deep"), DeepFirst() ? 0 : 1));
        }
        else if (MovesB())
        {
            Test->AddInfo(FString::Printf(TEXT("P4-B-NORMAL495 order=%s holds-a=%s declined-b=1 skipped-a=2 ")
                TEXT("rejected=%d moved-b=5 accepted=25 round=1 turn=B overwatch-a=unanswered ")
                TEXT("placed=13 reserve=1 cp-each=2 vp-each=0 decline=A"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"),
                DeepFirst() ? TEXT("scouts,deep,vehicle") : TEXT("scouts,vehicle,deep"), DeepFirst() ? 0 : 1));
        }
        else if (CompletesGame())
        {
            Test->AddInfo(FString::Printf(TEXT("P5-PAIR-END495 order=%s accepted=%d after-arrival=42 moved=5 ")
                TEXT("declines=10 shooting-ends=10 shots=0 round=5 placed=14 reserve=0 cp-each=10 vp-each=0 ")
                TEXT("result=draw read-only=both reopens=2"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), DeepFirst() ? 78 : 76));
        }
        else if (PlacesVehicle())
        {
            Test->AddInfo(FString::Printf(TEXT("P4-PAIR-ARRIVAL495 order=%s rejected-arrival=%d moved=5 round=2 turn=A ")
                TEXT("holds=scouts,deep accepted=%d overwatch=unanswered placed=14 reserve=0 cp-each=3 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), DeepFirst() ? 1 : 0, DeepFirst() ? 36 : 34));
        }
        else if (PlaysSecondMovement())
        {
            Test->AddInfo(FString::Printf(TEXT("P4-PAIR-SECOND495 order=%s rejected=%d moved=5 round=2 turn=A ")
                TEXT("holds=scouts,deep accepted=32 vehicle-action=unanswered placed=13 reserve=1 cp-each=3 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), DeepFirst() ? 0 : 1));
        }
        else if (NormalRoundTwo())
        {
            Test->AddInfo(FString::Printf(TEXT("P5-NORMAL-ROUND495 order=%s rejected=%d moved=5 holds-a=%s holds-b=scouts ")
                TEXT("declines=2 skipped-a=2 skipped-b=1 accepted=27 round=2 turn=A movement=unanswered ")
                TEXT("placed=13 reserve=1 cp-each=3 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), DeepFirst() ? 0 : 1,
                DeepFirst() ? TEXT("deep,vehicle") : TEXT("vehicle,deep")));
        }
        else if (PlaysToRoundTwo())
        {
            Test->AddInfo(FString::Printf(TEXT("P5-PAIR-ROUND495 order=%s holds-a=%s holds-b=scouts ")
                TEXT("declines=2 skipped-a=2 skipped-b=1 accepted=26 round=2 turn=A movement=unanswered ")
                TEXT("placed=13 reserve=1 cp-each=3 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"),
                DeepFirst() ? TEXT("scouts,deep,vehicle") : TEXT("scouts,vehicle,deep")));
        }
        else if (MixedMove())
        {
            Test->AddInfo(FString::Printf(TEXT("P4-MIXED-NORMAL495 a=%s order=%s draws=%d tactical-choices=%d extra-handoffs=%d ")
                TEXT("rejected=%d moved=5 holds=%s overwatch=unanswered placed=13 reserve=1 cp-each=1 vp-each=0 ")
                TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                DrawsA() ? TEXT("tactical") : TEXT("fixed"), DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"),
                DrawsA() ? 1 : 0, Command.Submitted, Command.ExtraHandoffs, DeepFirst() ? 0 : 1,
                DeepFirst() ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), Commands.Num(), Posts, Metadata, Projections));
        }
        else if (RangeBoard())
        {
            const bool bDeep = Same(FirstAUnit, MoveDeep);
            const TCHAR* Order = bDeep ? TEXT("deep-first") : TEXT("scout-first");
            if (PlaysScoutLoop())
            {
                const bool bEnded = EndsScoutShooting();
                const auto Stage = bEnded ? LastRifleStage : AfterDeploymentA.Stage;
                const int32 Left = ScoutGroupsAtStop();
                const int32 Declared = OpeningGroupCount();
                const int32 Fired = Declared - Left;
                const auto Next = AfterRifle(Left);
                auto Totals = FinishedRifles;
                // Four fresh deliveries per group offer down to the pair.
                // Core never offers a single group.
                if (WoundsKept(Stage) < 0 || AfterDeploymentA.Stage != AfterDeploymentB.Stage || Totals.Rifles != Fired - 1 ||
                    AfterDeploymentA.Remaining != Left || AfterDeploymentB.Remaining != Left ||
                    AfterDeploymentA.FiredGroups.Num() != FMath::Min(Declared - 1, Fired) ||
                    AfterDeploymentA.GroupOffers.Num() != 4 * (Declared - 1) ||
                    AfterDeploymentA.ScoutCheckpoint(Stage) != Next || AfterDeploymentB.ScoutCheckpoint(Stage) != Next ||
                    AfterDeploymentA.LastRifleHit.IsSet() != PlaysScoutAuto() || AfterDeploymentB.LastRifleHit ||
                    AfterDeploymentA.Health != AfterDeploymentB.Health || AfterDeploymentA.Health.Num() != 5)
                {
                    Test->AddError(TEXT("Expected both viewers at the requested Scout rifle stop with no extra answer."));
                    return true;
                }
                Totals.Record(Stage);
                const bool bTwoSquads = FinishesTwoSquads();
                const bool bReturnMovement = PlaysReturnVolley() && AfterDeploymentA.Stage == EView::RoundTwo;
                const bool bReturned = ChoosesReturnType() &&
                    (AfterReturnType(AfterDeploymentA.Stage) || bReturnMovement || bTwoSquads);
                const bool bDeclared = bReturned && DeclaresReturn();
                const bool bSelected = bDeclared && ChecksReturnRifle();
                const bool bHeld = HoldsScoutsB() && AfterDeploymentA.EndPrompt &&
                    (bReturned || AfterDeploymentA.EndPrompt->StartsMovementB() || RoundTwoAnswers(AfterDeploymentA.Stage) >= 0);
                const bool bDeclined = bHeld && DeclinesAfterScoutHold();
                const bool bSkippedB = bHeld && EndsShootingB();
                const bool bIngress = (bSkippedB || bTwoSquads) && PlaysScoutRoundTwo();
                const bool bArrived = bIngress && PlaysScoutArrival();
                const bool bTurn = bArrived && PlaysScoutTurn();
                const bool bFinal = bTurn && FinishesScoutGame();
                // From B's round two selection: four B turns of four answers
                // and three A turns of eight, with the opponent declining each time.
                // Twenty changes of actor precede the final receipt.
                const auto Opening = BeforeSecondRound();
                const int32 AAnswers = bArrived ? Opening.ByA + RoundTwoAnswers(EView::ArrivalReaction, bDeep) +
                    (bTurn ? 1 : 0) + (bFinal ? 25 : 0) : bIngress ? 8 :
                    bDeclined ? 3 + ReturnRifle.ByA() : ShootsDeep() ? 2 : bEnded ? 1 : 0;
                const int32 CoherencyAnswers = CoherencyChoices.Num();
                const bool bRemoved = CoherencyAnswers > 0;
                // The first casualty or direct Bravery decline needs an extra handoff and refresh.
                // Further answers stay with B after the usual two-view check.
                const int32 CleanupAnswers = CleanupCount();
                const bool bRecovery = PlaysScoutRecovery();
                const int32 BAnswers = bRecovery ? CleanupAnswers + 2 : CleanupAnswers ? CleanupAnswers :
                    bFinal ? Opening.ByB + 16 : bSelected ? 5 + ReturnRifle.ByB() :
                    bDeclared ? 5 : (bTurn || bReturned) ? 4 : bSkippedB ? 3 : bHeld ? 2 : 0;
                const int32 ActorChanges = bRecovery ? 2 : CleanupAnswers ? 1 : bFinal ? Opening.Changes + 23 :
                    bTurn ? 7 : bSkippedB ? 4 :
                    bDeclined ? 3 + ReturnRifle.Changes(ReturnRifle.Next == EReturnPrompt::Complete) : bHeld ? 2 : 0;
                // The committed 422 counts in traffic and retires the request, but Core rejected the placement.
                const int32 RejectedArrival = bArrived && bDeep ? 1 : 0;
                const int32 Accepted = 25 + Totals.Answers(Declared) + AAnswers + BAnswers - RejectedArrival;
                const int32 Automatic = Totals.Saves - Totals.Allocations;
                const int32 HitOffers = 2 * Fired + (Left == 1 ? 1 : 0);
                if (Automatic < 0 || Totals.Saves > Totals.Wounds || Totals.Wounds > 2 * Fired ||
                    AfterDeploymentA.RollOffers.Num() != 4 * (HitOffers + Totals.Wounds) ||
                    !MatchesRifleTraffic(Totals, AAnswers, BAnswers, ActorChanges, bFinal))
                {
                    Test->AddError(TEXT("Expected one command per player answer, excluding Core's automatic choices."));
                    return true;
                }
                int32 Destroyed = 0, Wounded = 0;
                for (const int32 Health : AfterDeploymentA.Health)
                {
                    if (!Health) { ++Destroyed; }
                    if (Health == 1) { ++Wounded; }
                }
                if (bEnded)
                {
                    const auto* Result = AfterDeploymentA.EndPrompt;
                    const bool bReturnHold = HoldsReturnFire();
                    const auto ExpectedStage = bReturnHold ? EView::AfterReturnHold :
                        bFinal ? EView::GameComplete : bReturnMovement ? EView::RoundTwo :
                        bRecovery ? EView::FireOverwatchA :
                        CleanupAnswers && Result && Result->StartsMovementB() ? EView::MovementUnitB :
                        bRemoved ? EView::AfterCoherency : bSelected ? EView::ReturnRifle :
                        bDeclared ? EView::ReturnGroups : bReturned ? EView::AfterReturn :
                        bTurn ? EView::RoundTwoMovementB :
                        bArrived ? EView::ArrivalReaction :
                        bIngress ? EView::RoundTwoVehicleAction : bSkippedB ? EView::RoundTwo :
                        bDeclined ? EView::ShootingB : bHeld ? EView::FireOverwatchA :
                        Result && Result->StartsMovementB() ? EView::MovementUnitB : EView::AfterScoutEnd;
                    const bool bComplete = ReturnRifle.Next == EReturnPrompt::Complete;
                    const bool bNextGroup = ReturnRifle.Next == EReturnPrompt::Groups;
                    const int32 Picks = ReturnRifle.Selected.Num();
                    const bool bManualGroups = bDeclared && !bReturnHold && !PlaysReturnOne();
                    const int32 GroupRequests = Picks + (bManualGroups && (!bSelected || bNextGroup) ? 1 : 0);
                    const int32 Resolved = ReturnRifle.Earlier.Rifles + (ReturnRifle.Done() ? 1 : 0);
                    const int32 Outstanding = ReturnGroupCount() - Resolved;
                    if (!Result || Result != AfterDeploymentB.EndPrompt || AfterDeploymentA.Stage != ExpectedStage ||
                        (bHeld && (Destroyed > (bDeclinedBravery ? 4 : 2) ||
                            (bSkippedB ? Result->Round != 2 : !bReturned && !Result->StartsMovementB()))) ||
                        (bHeld && ChoosesReturnType() != bReturned) || ReturnTypeOffers.Num() != (bReturned ? 4 : 0) ||
                        !AfterDeploymentA.ReturnTargets.IsEmpty() ||
                        (bDeclared && ReturnDeclarations.Num() != 4) ||
                        ReturnGroupOffers.Num() != 4 * GroupRequests || ReturnGroups.IsSet() != bManualGroups ||
                        (Picks > 0) != (bSelected && !PlaysReturnOne()) ||
                        (bReturnHold && (!bDeclared || bDeep != DeepFirst() || Fired != 5 || !ShootsDeep() ||
                            Result->Round != 2 || !Same(Result->Actor, A) || !Same(Result->Turn, A) ||
                            Result->CommandPoints != 3 || JournalA.ReturnRequests.Num() != 4 || JournalB.ReturnRequests.Num() != 4 ||
                            !JournalB.Accepted.Contains(JournalB.ReturnRequests[2]) ||
                            JournalA.Accepted.Contains(JournalA.Request) || JournalB.Accepted.Contains(JournalB.Request) ||
                            ReturnRifle.Next != EReturnPrompt::None || ReturnRifle.Answers() || !ReturnRifle.Offers.IsEmpty() ||
                            ReturnRifle.ReplacementDeep.IsSet() || !ScoutRoundTwoOffers.IsEmpty())) ||
                        (PlaysReturnOne() && (!bSelected || !bComplete || Resolved != 1 || Picks != 0 ||
                            ReturnRifle.ReplacementDeep.IsSet() || !ScoutRoundTwoOffers.IsEmpty())) ||
                        (bSelected && (ReturnRifle.Health.Num() != 5 || ReturnRifle.Done() != PlaysReturnRifle() ||
                            !Same(Result->Actor, bComplete && !bFinal ? A : B) ||
                            JournalA.ReturnRequests.Num() != 4 + ReturnRifle.Answers() ||
                            JournalB.ReturnRequests.Num() != 4 + ReturnRifle.Answers() ||
                            (PlaysReturnVolley() ? !ReturnRifle.Terminal() : bComplete) ||
                            (PlaysReturnRifle() && (Picks != Resolved - (bComplete ? 1 : 0) || bComplete != (Outstanding == 0) ||
                                ReturnRifle.HitsKept() != 2 * Resolved || ReturnRifle.WoundsKept() > ReturnRifle.HitsKept() ||
                                ReturnRifle.SavesKept() > ReturnRifle.WoundsKept() ||
                                ReturnRifle.Allocations() > ReturnRifle.SavesKept())))) ||
                        (!ReturnDeclarations.IsEmpty() && (!bReturned || ReturnDeclarations.Num() != 4 ||
                            (!bComplete && !bReturnHold && Result->Round != 1))) ||
                        AfterDeploymentB.ReturnTargets.IsEmpty() != (!bReturned || Result->Round == 2 || !ReturnDeclarations.IsEmpty()) ||
                        ScoutEndOffersB.Num() != (bDeclined ? 4 : 0) || ScoutEndOffersA.Num() != (bTurn ? 4 : 0) ||
                        (bTurn && (!Result->StartsMovementB() || Result->CommandPoints != 4)) ||
                        AfterDeploymentA.EndOffers.Num() != 4 || AfterDeploymentA.DeepTypeOffers.Num() != (ShootsDeep() ? 4 : 0) ||
                        !AfterDeploymentB.EndOffers.IsEmpty() || !AfterDeploymentB.DeepTypeOffers.IsEmpty())
                    {
                        Test->AddError(TEXT("Expected A's refreshed Shooting offers and the verified successor in both views."));
                        return true;
                    }
                    if (EndsPartialVolley())
                    {
                        // Each journal includes the request to end Shooting. The first request
                        // after the skip must be new in that viewer's own history.
                        const int32 Requests = 4 + Totals.Answers(Declared);
                        if (bDeep != DeepFirst() || Fired != (bDeep ? 4 : 1) || Left || Index + 1 != Route.Num() ||
                            !AfterDeploymentA.FirstHit || !AfterDeploymentA.SecondHit ||
                            AfterDeploymentA.FirstHit != AfterDeploymentA.LastRifleHit ||
                            JournalA.ShootingRequests.Num() != Requests || JournalB.ShootingRequests.Num() != Requests ||
                            JournalA.ShootingRequests.Contains(JournalA.Request) || JournalB.ShootingRequests.Contains(JournalB.Request) ||
                            !JournalA.ReturnRequests.IsEmpty() || !JournalB.ReturnRequests.IsEmpty() ||
                            !ScoutMovementOffers.IsEmpty() || !AfterDeploymentB.CoherencyOffers.IsEmpty() || CleanupAnswers)
                        {
                            Test->AddError(TEXT("Expected the automatic last rifle, one skip and both views at a new unanswered decision."));
                            return true;
                        }
                        Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-PARTIAL-END495 order=%s moved=5 holds=%s declines=1 ")
                            TEXT("scouts=normal target=B-scouts eligible=5 selected=%d picks=%s declarations=1 groups=%s ")
                            TEXT("pick=%s group-answers=%d attacks=%d hits-kept=%d wounds-kept=%d saves-kept=%d ")
                            TEXT("allocations=%d automatic=%d defended-rifles=%d shooting-ends=1 skipped=deep ")
                            TEXT("accepted=%d next=%s round=%d turn=%s actor=%s read-only=both ")
                            TEXT("placed=%d reserve=1 destroyed=%d wounded=%d cp-each=%d vp-each=0 ")
                            TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                            Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), Fired,
                            bDeep ? TEXT("5,4,2,1") : TEXT("1"), bDeep ? TEXT("4,3,2,automatic") : TEXT("automatic"),
                            bDeep ? TEXT("last") : TEXT("automatic"), Fired - 1, 2 * Fired, HitOffers, Totals.Wounds,
                            Totals.Saves, Totals.Allocations, Automatic, Totals.Defended, Accepted, Result->Marker, Result->Round,
                            Same(Result->Turn, B) ? TEXT("B") : TEXT("A"), Same(Result->Actor, B) ? TEXT("B") : TEXT("A"),
                            13 - Destroyed, Destroyed, Wounded, Result->CommandPoints, Commands.Num(), Posts, Metadata, Projections));
                        return true;
                    }
                    if (PlaysScoutCoherency())
                    {
                        const auto& Issued = AfterDeploymentB.CoherencyRows;
                        const int32 Offered = Issued.IsEmpty() ? 0 : Issued[0].Num();
                        const int32 AttackLosses = Destroyed;
                        const bool bPending = Result->CoherencyB();
                        if (!AfterDeploymentA.CoherencyOffers.IsEmpty() || !AfterDeploymentA.CoherencyRows.IsEmpty() ||
                            Issued.Num() != CoherencyAnswers + (bPending ? 1 : 0) ||
                            AfterDeploymentB.CoherencyOffers.Num() != 4 * Issued.Num() ||
                            Offered != (bRemoved ? 5 - AttackLosses : 0) ||
                            (bPending && (RepeatsScoutCoherency() || CoherencyAnswers != 1)) ||
                            ((bRemoved || RepeatsScoutCoherency()) && (Result->Round != 1 || !Same(Result->Actor, B))))
                        {
                            Test->AddError(TEXT("Expected only B's issued cleanup choices and the verified unanswered successor."));
                            return true;
                        }
                        for (const auto& Choice : CoherencyChoices)
                        {
                            const int32 Removed = BMembers.IndexOfByPredicate([&](const auto& Member)
                            { return Same(Member.ModelId, Choice); });
                            if (!AfterDeploymentA.Health.IsValidIndex(Removed) || AfterDeploymentA.Health[Removed] <= 0)
                            {
                                Test->AddError(TEXT("Expected a surviving Scout from the verified attack result."));
                                return true;
                            }
                            ++Destroyed;
                            if (AfterDeploymentA.Health[Removed] == 1) { --Wounded; }
                        }
                        FString BraverySummary;
                        if (PlaysScoutBravery())
                        {
                            const int32 Requests = 1 + CleanupAnswers + (bRecovery ? 2 : 0);
                            if (!Result->StartsMovementB() || Result->CommandPoints != 2 ||
                                (bRecovery && (!bHeld || AfterDeploymentB.MovementRequests.Num() != 2 ||
                                    ScoutMovementOffers.Num() != 8)) ||
                                BraveryOffers.Num() != (bDeclinedBravery ? 4 : 0) ||
                                BattleShocked.IsSet() != bDeclinedBravery ||
                                (bDeclinedBravery ? Destroyed < 3 || Destroyed > 4 : Destroyed > 2) ||
                                JournalA.CoherencyRequests.Num() != Requests || JournalB.CoherencyRequests.Num() != Requests)
                            {
                                Test->AddError(TEXT("Expected both Movement histories and a free decline only if offered."));
                                return true;
                            }
                            if (!bDeclinedBravery)
                            { Test->AddInfo(TEXT("Core did not offer Insane Bravery. The free decline was not exercised.")); }
                            BraverySummary = bDeclinedBravery ?
                                FString::Printf(TEXT("bravery-offered=1 bravery-declines=1 bravery=declined-free battle-shock=%s "),
                                    *BattleShocked ? TEXT("failed") : TEXT("passed")) :
                                TEXT("bravery-offered=0 bravery-declines=0 bravery=not-exercised battle-shock=not-exercised ");
                            if (bRecovery) { BraverySummary += TEXT("b-selected=scouts holds-b=scouts "); }
                        }
                        else if (RepeatsScoutCoherency() && CoherencyAnswers < 2)
                        { Test->AddInfo(TEXT("Core issued fewer than two coherency choices. Repeated selection remains untested.")); }
                        Test->AddInfo(FString::Printf(TEXT("%s order=%s moved=5 holds=%s declines=1 ")
                            TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5,4,3,2 selected=%s attacks=10 ")
                            TEXT("hits-kept=10 wounds-kept=%d saves-kept=%d allocations=%d automatic=%d defended-rifles=%d ")
                            TEXT("shooting-ends=1 skipped=deep attack-destroyed=%d offered=%d coherency-answers=%d ")
                            TEXT("%saccepted=%d next=%s round=%d turn=%s actor=%s placed=%d reserve=1 destroyed=%d ")
                            TEXT("survivors=%d wounded=%d cp-each=%d vp-each=0 read-only=%s ")
                            TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                            bRecovery ? ScoutHoldMarker() : PlaysScoutBravery() ? TEXT("P5-SCOUT-BRAVERY495") :
                                RepeatsScoutCoherency() ? TEXT("P5-SCOUT-REPEAT495") : TEXT("P5-SCOUT-COHERENCY495"),
                            Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                            Totals.Wounds, Totals.Saves, Totals.Allocations, Automatic, Totals.Defended,
                            AttackLosses, Offered, CoherencyAnswers, *BraverySummary, Accepted,
                            bRecovery ? TEXT("fire-overwatch-a-unanswered") : Result->Marker, Result->Round,
                            Same(Result->Turn, B) ? TEXT("B") : TEXT("A"), !bRecovery && Same(Result->Actor, B) ? TEXT("B") : TEXT("A"),
                            13 - Destroyed, Destroyed, 5 - Destroyed, Wounded, Result->CommandPoints,
                            bRecovery ? (CleanupAnswers ? TEXT("both") : TEXT("B")) :
                                bPending || Result->BraveryB() || Result->StartsMovementB() ? TEXT("A") : TEXT("both"),
                            Commands.Num(), Posts, Metadata, Projections));
                        return true;
                    }
                    if (HoldsScoutsB() && !bHeld)
                    {
                        Test->AddError(FString::Printf(TEXT("%s-INCOMPLETE order=%s next=%s round=%d ")
                            TEXT("survivors=%d destroyed=%d wounded=%d b-answers=0"),
                            ScoutHoldMarker(), Order, Result->Marker, Result->Round,
                            5 - Destroyed, Destroyed, Wounded));
                        return true;
                    }
                    if (bFinal)
                    {
                        int32 LostA = 0;
                        FString ReturnSummary;
                        FString Survivors = FString::Printf(TEXT("survivors=%d"), 5 - Destroyed);
                        FString Damage = FString::Printf(TEXT("destroyed=%d wounded=%d"), Destroyed, Wounded);
                        if (bTwoSquads)
                        {
                            for (const int32 Health : ReturnRifle.Health) { if (!Health) { ++LostA; } }
                            if (!bComplete || !bSelected || !ReturnGroups || Resolved != ReturnGroups->OptionIds.Num() ||
                                LostA > 2 || Destroyed > 2 || ReturnRifle.ReplacementDeep.IsSet() ||
                                JournalA.ScoutRoundTwoRequests.Num() != RoundTwoAnswers(EView::RoundTwoMovementB, bDeep) + 40 ||
                                JournalB.ScoutRoundTwoRequests.Num() != JournalA.ScoutRoundTwoRequests.Num())
                            {
                                Test->AddError(TEXT("Expected both complete volleys, two surviving squads and both histories."));
                                return true;
                            }
                            ReturnSummary = FString::Printf(
                                TEXT("return-shooter=scouts return-type=normal return-target=A-scouts return-rifles=%d ")
                                TEXT("return-declarations=1 return-groups=%d return-selected=%s return-group-answers=%d ")
                                TEXT("return-resolved=%d return-last=automatic return-last-defended=%d return-complete=1 ")
                                TEXT("return-attacks=%d return-hits-kept=%d return-wounds-kept=%d return-saves-kept=%d ")
                                TEXT("return-allocations=%d return-automatic=%d return-defended-rifles=%d return-remaining=0 "),
                                ReturnDeclarations.Last()->EligibleCount, ReturnGroups->OptionIds.Num(),
                                bDeep ? TEXT("last") : TEXT("first"), Picks, Resolved, ReturnRifle.Saves.IsEmpty() ? 0 : 1,
                                2 * Resolved, ReturnRifle.HitsKept(), ReturnRifle.WoundsKept(), ReturnRifle.SavesKept(),
                                ReturnRifle.Allocations(), ReturnRifle.SavesKept() - ReturnRifle.Allocations(), ReturnRifle.Defended());
                            Survivors = FString::Printf(TEXT("a-survivors=%d b-survivors=%d"), 5 - LostA, 5 - Destroyed);
                            Damage = FString::Printf(TEXT("a-destroyed=%d a-wounded=%d b-destroyed=%d b-wounded=%d"),
                                LostA, ReturnRifle.Health.Contains(1) ? 1 : 0, Destroyed, Wounded);
                        }
                        Test->AddInfo(FString::Printf(TEXT("%s order=%s moved=5 holds=%s declines=10 ")
                            TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5,4,3,2 selected=%s attacks=10 ")
                            TEXT("hits-kept=10 wounds-kept=%d saves-kept=%d allocations=%d automatic=%d defended-rifles=%d ")
                            TEXT("deep=normal deep-attacks=0 %sshooting-ends=%d skipped=%d round-two-holds=scouts,deep ")
                            TEXT("vehicle=arrived rejected-arrival=%d after-b2-start=40 late-holds-a=9 late-holds-b=4 ")
                            TEXT("%s accepted=%d round=5 placed=%d reserve=0 %s ")
                            TEXT("cp-each=10 vp-each=0 result=draw read-only=both reopens=2 ")
                            TEXT("commands=%d player-posts=%d handoffs=%d metadata-reads=%d projection-reads=%d"),
                            ScoutHoldMarker(), Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"),
                            bDeep ? TEXT("last") : TEXT("first"), Totals.Wounds, Totals.Saves, Totals.Allocations,
                            Automatic, Totals.Defended, *ReturnSummary, bTwoSquads ? 8 : 9, bTwoSquads ? 16 : 17,
                            RejectedArrival, *Survivors, Accepted, 14 - Destroyed - LostA, *Damage,
                            Commands.Num(), Posts, Metadata - 7, Metadata, Projections));
                        return true;
                    }
                    if (bHeld)
                    {
                        int32 LostA = 0;
                        for (const int32 Health : ReturnRifle.Health) { if (!Health) { ++LostA; } }
                        const FString VolleySummary = PlaysReturnVolley() ? FString::Printf(
                            TEXT("return-resolved=%d return-group-answers=%d return-defended-rifles=%d ")
                            TEXT("return-last=%s return-last-defended=%d return-complete=%d replacement-deep=%d "),
                            Resolved, Picks, ReturnRifle.Defended(), bComplete ? TEXT("automatic") : TEXT("pending"),
                            ReturnRifle.Saves.IsEmpty() ? 0 : 1, bComplete ? 1 : 0,
                            ReturnRifle.ReplacementDeep.Get(false) ? 1 : 0) : FString();
                        const FString GroupSummary = bReturnHold ?
                            TEXT("return-selected=hold-fire return-attacks=0 return-dice=0 a-destroyed=0 a-wounded=0 read-only=both") :
                            PlaysReturnRifle() ? FString::Printf(
                            TEXT("return-selected=%s return-attacks=%d return-hits-kept=%d return-wounds-kept=%d ")
                            TEXT("return-saves-kept=%d return-allocations=%d return-automatic=%d return-remaining=%d ")
                            TEXT("a-destroyed=%d a-wounded=%d %sread-only=%s"),
                            PlaysReturnOne() ? TEXT("automatic") : bDeep ? TEXT("last") : TEXT("first"),
                            2 * Resolved, ReturnRifle.HitsKept(), ReturnRifle.WoundsKept(),
                            ReturnRifle.SavesKept(), ReturnRifle.Allocations(), ReturnRifle.SavesKept() - ReturnRifle.Allocations(),
                            Outstanding, LostA, ReturnRifle.Health.Contains(1) ? 1 : 0, *VolleySummary,
                            bReturnMovement ? TEXT("B") : ReturnRifle.Terminal() ? TEXT("both") : TEXT("A")) :
                            bSelected ? FString::Printf(TEXT("return-selected=%s return-attacks=2 return-hits-kept=0 read-only=A"),
                                bDeep ? TEXT("last") : TEXT("first")) : TEXT("return-attacks=0 read-only=A");
                        const FString EligibleSummary = bDeclared && (OmitsReturnRifles() || bReturnHold) ?
                            FString::Printf(TEXT("return-eligible=%d "), ReturnDeclarations.Last()->EligibleCount) : FString();
                        const FString ReturnSummary = bDeclared ? FString::Printf(
                            TEXT("shooting-ends=0 skipped=none return-shooter=scouts return-type=normal return-target=%s ")
                            TEXT("%sreturn-rifles=%d return-declarations=1 return-groups=%d %s"),
                            bReturnHold ? TEXT("none") : TEXT("A-scouts"), *EligibleSummary,
                            RifleClicks(*ReturnDeclarations.Last()).Num(), ReturnGroupCount(), *GroupSummary) :
                            FString::Printf(TEXT("shooting-ends=0 skipped=none return-shooter=scouts return-type=normal ")
                                TEXT("return-declarations=0 return-attacks=0 read-only=%s"),
                                ReturnDeclarations.IsEmpty() ? TEXT("both") : TEXT("A"));
                        const FString NextPrompt = bArrived ? FString::Printf(
                            TEXT("%s round-two-holds=scouts,deep vehicle=arrived rejected-arrival=%d"),
                            bTurn ? Result->Marker : TEXT("fire-overwatch-b-unanswered"), RejectedArrival) :
                            bIngress ? TEXT("ingress-unanswered round-two-holds=scouts,deep vehicle=selected") :
                            (bReturned || bSkippedB) ? Result->Marker :
                            bDeclined ? TEXT("b-shooting") : TEXT("fire-overwatch-a-unanswered");
                        Test->AddInfo(FString::Printf(TEXT("%s order=%s moved=5 holds=%s declines=%d ")
                            TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5,4,3,2 selected=%s attacks=10 ")
                            TEXT("hits-kept=10 wounds-kept=%d saves-kept=%d allocations=%d automatic=%d defended-rifles=%d ")
                            TEXT("deep=normal deep-attacks=0 %s b-selected=scouts holds-b=scouts ")
                            TEXT("survivors=%d accepted=%d next=%s round=%d turn=%s actor=%s ")
                            TEXT("placed=%d reserve=%d destroyed=%d wounded=%d cp-each=%d vp-each=0 ")
                            TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                            ScoutHoldMarker(), Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"),
                            bTurn ? 3 : bDeclined ? 2 : 1,
                            bDeep ? TEXT("last") : TEXT("first"), Totals.Wounds, Totals.Saves, Totals.Allocations,
                            Automatic, Totals.Defended,
                            bReturned ? *ReturnSummary :
                            bTurn ? TEXT("shooting-ends=2 skipped=b-scouts,a-scouts,a-deep,a-vehicle") :
                            bSkippedB ? TEXT("shooting-ends=1 skipped=b-scouts") : TEXT("shooting-ends=0 skipped=none"),
                            5 - Destroyed, Accepted, *NextPrompt,
                            Result->Round, Same(Result->Turn, B) ? TEXT("B") : TEXT("A"),
                            bArrived || (bDeclined && !bSkippedB && !bComplete && Result->Round == 1) ? TEXT("B") : TEXT("A"),
                            (bArrived ? 14 : 13) - Destroyed - LostA, bArrived ? 0 : 1, Destroyed, Wounded, Result->CommandPoints,
                            Commands.Num(), Posts, Metadata, Projections));
                        return true;
                    }
                    Test->AddInfo(FString::Printf(TEXT("%s order=%s moved=5 holds=%s declines=1 ")
                        TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5,4,3,2 selected=%s attacks=10 ")
                        TEXT("hits-kept=10 wounds-kept=%d saves-kept=%d allocations=%d automatic=%d defended-rifles=%d ")
                        TEXT("%s accepted=%d next=%s round=%d turn=%s actor=%s ")
                        TEXT("placed=%d reserve=1 destroyed=%d wounded=%d cp-each=%d vp-each=0 ")
                        TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                        ShootsDeep() ? TEXT("P5-SCOUT-DEEP495") : TEXT("P5-SCOUT-END495"),
                        Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                        Totals.Wounds, Totals.Saves, Totals.Allocations, Automatic, Totals.Defended,
                        ShootsDeep() ? TEXT("deep=normal deep-attacks=0 shooting-ends=0 skipped=none") : TEXT("shooting-ends=1 skipped=deep"),
                        Accepted, Result->Marker, Result->Round, Same(Result->Turn, B) ? TEXT("B") : TEXT("A"),
                        Same(Result->Actor, B) ? TEXT("B") : TEXT("A"), 13 - Destroyed, Destroyed, Wounded,
                        Result->CommandPoints, Commands.Num(), Posts, Metadata, Projections));
                    return true;
                }
                if (OpeningSubsetCount())
                {
                    if (Left || Fired != OpeningSubsetCount() || AfterDeploymentA.EndOffers.Num() != 4 ||
                        !AfterDeploymentB.EndOffers.IsEmpty() || !AfterDeploymentA.DeepTypeOffers.IsEmpty() ||
                        !AfterDeploymentB.DeepTypeOffers.IsEmpty() || Index + 1 != Route.Num())
                    {
                        Test->AddError(TEXT("Expected only A's End Shooting to remain unanswered after the subset."));
                        return true;
                    }
                    if (PlaysScoutOne())
                    {
                        const int32 Requests = 4 + Totals.Answers(1); // shooter, type, declaration, rolls and unanswered successor
                        if (bDeep != DeepFirst() || !AfterDeploymentA.FirstHit || !AfterDeploymentA.SecondHit ||
                            AfterDeploymentA.FirstHit != AfterDeploymentA.LastRifleHit ||
                            JournalA.ShootingRequests.Num() != Requests || JournalB.ShootingRequests.Num() != Requests ||
                            !JournalA.ReturnRequests.IsEmpty() || !JournalB.ReturnRequests.IsEmpty())
                        {
                            Test->AddError(TEXT("Expected one automatic Scout rifle and no follow-up after its two attacks."));
                            return true;
                        }
                        Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-ONE495 order=%s moved=5 holds=%s declines=1 ")
                            TEXT("scouts=normal target=B-scouts eligible=5 selected=1 declarations=1 groups=automatic ")
                            TEXT("pick=%s group-answers=0 attacks=2 hits-kept=%d wounds-kept=%d saves-kept=%d allocations=%d ")
                            TEXT("automatic=%d defended-rifles=%d accepted=%d next=deep-or-end-unanswered ")
                            TEXT("placed=%d reserve=1 destroyed=%d wounded=%d cp-each=1 vp-each=0 ")
                            TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                            Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                            HitOffers, Totals.Wounds, Totals.Saves, Totals.Allocations, Automatic, Totals.Defended, Accepted,
                            13 - Destroyed, Destroyed, Wounded, Commands.Num(), Posts, Metadata, Projections));
                        return true;
                    }
                    Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-RESOLVE495 order=%s moved=5 holds=%s declines=1 ")
                        TEXT("scouts=normal target=B-scouts eligible=5 selected=%d declarations=1 groups=%s pick=%s attacks=%d ")
                        TEXT("hits-kept=%d wounds-kept=%d saves-kept=%d allocations=%d automatic=%d defended-rifles=%d ")
                        TEXT("accepted=%d next=deep-or-end-unanswered placed=%d reserve=1 destroyed=%d wounded=%d cp-each=1 vp-each=0 ")
                        TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                        Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), Fired,
                        bDeep ? TEXT("3,2") : TEXT("2"), bDeep ? TEXT("last") : TEXT("first"), 2 * Fired, HitOffers,
                        Totals.Wounds, Totals.Saves, Totals.Allocations, Automatic, Totals.Defended, Accepted,
                        13 - Destroyed, Destroyed, Wounded, Commands.Num(), Posts, Metadata, Projections));
                    return true;
                }
                if (PlaysScoutLast())
                {
                    Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-LAST495 order=%s moved=5 holds=%s declines=1 ")
                        TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5,4,3,2 selected=%s attacks=10 ")
                        TEXT("hits-kept=10 wounds-kept=%d saves-kept=%d allocations=%d automatic=%d accepted=%d ")
                        TEXT("next=deep-shooter-unanswered placed=%d reserve=1 destroyed=%d wounded=%d cp-each=1 vp-each=0"),
                        Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                        Totals.Wounds, Totals.Saves, Totals.Allocations, Automatic, Accepted, 13 - Destroyed, Destroyed, Wounded));
                    return true;
                }
                if (PlaysScoutAuto())
                {
                    Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-AUTO495 order=%s moved=5 holds=%s declines=1 ")
                        TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5,4,3,2 selected=%s attacks=8 ")
                        TEXT("hits-kept=8 wounds-kept=%d saves-kept=%d allocations=%d automatic=%d accepted=%d ")
                        TEXT("next=fifth-hit-unanswered placed=%d reserve=1 destroyed=%d wounded=%d cp-each=1 vp-each=0"),
                        Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                        Totals.Wounds, Totals.Saves, Totals.Allocations, Automatic, Accepted, 13 - Destroyed, Destroyed, Wounded));
                    return true;
                }
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-LOOP495 order=%s moved=5 holds=%s declines=1 ")
                    TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5,4,3 selected=%s attacks=6 ")
                    TEXT("hits-kept=6 wounds-kept=%d saves-kept=%d allocations=%d automatic=%d accepted=%d ")
                    TEXT("next=two-groups-unanswered placed=%d reserve=1 destroyed=%d wounded=%d cp-each=1 vp-each=0"),
                    Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                    Totals.Wounds, Totals.Saves, Totals.Allocations, Automatic, Accepted, 13 - Destroyed, Destroyed, Wounded));
                return true;
            }
            if (KeepsScoutWounds())
            {
                const int32 Kept = WoundsKept(AfterDeploymentA.Stage);
                const int32 Saves = SavesKept(AfterDeploymentA.Stage);
                const int32 Allocations = ScoutAllocations(AfterDeploymentA.Stage);
                if (Kept < 0 || AfterDeploymentA.Stage != AfterDeploymentB.Stage ||
                    Commands.Num() != 29 + Kept + Saves + Allocations)
                {
                    Test->AddError(TEXT("The Scout wound route stopped before both players reached its final request."));
                    return true;
                }
                const auto Next = AfterDeploymentA.ScoutCheckpoint();
                if (AllocatesScout())
                {
                    const auto& Health = AfterDeploymentA.SelectedWounds;
                    const int32 Wounds = Health.IsEmpty() ? INDEX_NONE : Health.Last();
                    const int32 Destroyed = Wounds == 0 ? 1 : 0;
                    const bool bSecond = Saves == 2 && !Health.IsEmpty() && Health[0] == 2;
                    const bool bPending = bSecond && !AllocatesSecondScout();
                    const int32 Expected = !Saves ? 0 : bSecond && AllocatesSecondScout() ? 2 : 1;
                    if (Allocations != Expected || Allocations != ChosenScouts.Num() ||
                        Health.Num() != Allocations || Health != AfterDeploymentB.SelectedWounds ||
                        Next != AfterDeploymentB.ScoutCheckpoint() ||
                        Next != (bPending ? Presentation::ScoutAllocationPending : Presentation::ScoutGroupsRemaining))
                    {
                        Test->AddError(TEXT("Expected both players to stop on the same unanswered choice after the first rifle."));
                        return true;
                    }
                    const TCHAR* Position = bDeep ? TEXT("last") : TEXT("first");
                    const TCHAR* Result = !Allocations ? TEXT("none") : Destroyed ? TEXT("destroyed") :
                        Wounds == 1 ? TEXT("wounded") : TEXT("intact");
                    if (AllocatesSecondScout())
                    {
                        const TCHAR* Second = Allocations == 2 ? (bDeep ? TEXT("first") : TEXT("last")) : TEXT("none");
                        Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-SECOND495 order=%s moved=5 holds=%s declines=1 ")
                            TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5 selected=%s attacks=2 ")
                            TEXT("hits-kept=2 wounds-kept=%d saves-kept=%d allocations=%d defender=%s second=%s result=%s ")
                            TEXT("accepted=%d next=four-groups-unanswered placed=%d reserve=1 destroyed=%d cp-each=1 vp-each=0"),
                            Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), Position,
                            Kept, Saves, Allocations, Allocations ? Position : TEXT("none"), Second, Result,
                            Commands.Num() - 1, 13 - Destroyed, Destroyed));
                        return true;
                    }
                    Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-ALLOCATE495 order=%s moved=5 holds=%s declines=1 ")
                        TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5 selected=%s attacks=2 ")
                        TEXT("hits-kept=2 wounds-kept=%d saves-kept=%d allocations=%d defender=%s result=%s accepted=%d ")
                        TEXT("next=%s placed=%d reserve=1 destroyed=%d cp-each=1 vp-each=0"),
                        Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), Position,
                        Kept, Saves, Allocations, Allocations ? Position : TEXT("none"), Result, Commands.Num() - 1,
                        bPending ? TEXT("allocation-unanswered") : TEXT("four-groups-unanswered"), 13 - Destroyed, Destroyed));
                    return true;
                }
                if (KeepsScoutSaves())
                {
                    if (Next != (Saves ? Presentation::ScoutAllocationPending : Presentation::ScoutGroupsRemaining))
                    {
                        Test->AddError(TEXT("Expected four remaining groups or B's unanswered allocation after all saves."));
                        return true;
                    }
                    Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-SAVES495 order=%s moved=5 holds=%s declines=1 ")
                        TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5 selected=%s attacks=2 ")
                        TEXT("hits-kept=2 wounds-kept=%d saves-kept=%d accepted=%d next=%s placed=13 reserve=1 cp-each=1 vp-each=0"),
                        Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                        Kept, Saves, Commands.Num() - 1, Saves ? TEXT("allocation-unanswered") : TEXT("four-groups-unanswered")));
                    return true;
                }
                if (Next != Presentation::ScoutGroupsRemaining && !(Kept > 0 && Next == Presentation::ScoutArmourPending))
                {
                    Test->AddError(TEXT("Expected four remaining groups or an unanswered armour save after a wound."));
                    return true;
                }
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-WOUNDS495 order=%s moved=5 holds=%s declines=1 ")
                    TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5 selected=%s attacks=2 ")
                    TEXT("hits-kept=2 wounds-kept=%d accepted=%d next=%s placed=13 reserve=1 cp-each=1 vp-each=0"),
                    Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                    Kept, Commands.Num() - 1, Next == Presentation::ScoutArmourPending ?
                        TEXT("armour-unanswered") : TEXT("four-groups-unanswered")));
            }
            else if (KeepsScoutHits())
            {
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-HITS495 order=%s moved=5 holds=%s declines=1 ")
                    TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5 selected=%s attacks=2 ")
                    TEXT("kept=2 accepted=28 next=%s placed=13 reserve=1 cp-each=1 vp-each=0"),
                    Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first"),
                    AfterDeploymentA.NextAfterHits[0] == Presentation::ScoutWoundPending ?
                        TEXT("wound-unanswered") : TEXT("four-groups-unanswered")));
            }
            else if (ChoosesScoutGroup())
            {
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-GROUP495 order=%s moved=5 holds=%s declines=1 ")
                    TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 groups=5 selected=%s attacks=2 ")
                    TEXT("accepted=26 first-hit-reroll=unanswered placed=13 reserve=1 cp-each=1 vp-each=0"),
                    Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), bDeep ? TEXT("last") : TEXT("first")));
            }
            else if (HoldsFire())
            {
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-HOLD495 order=%s moved=5 holds=%s declines=1 ")
                    TEXT("scouts=normal offered-target=B-scouts eligible=5 declarations=1 selected=0 attacks=0 accepted=25 ")
                    TEXT("next=deep-or-end-unanswered placed=13 reserve=1 wounded=0 cp-each=1 vp-each=0 ")
                    TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                    Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), Commands.Num(), Posts, Metadata, Projections));
            }
            else if (OpeningSubsetCount())
            {
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-SUBSET495 order=%s moved=5 holds=%s declines=1 ")
                    TEXT("scouts=normal target=B-scouts eligible=5 selected=%d declarations=1 accepted=25 groups=%d ")
                    TEXT("next=weapon-group-unanswered placed=13 reserve=1 wounded=0 cp-each=1 vp-each=0 ")
                    TEXT("commands=%d player-posts=%d handoffs=%d projection-reads=%d"),
                    Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep"), OpeningSubsetCount(), OpeningSubsetCount(),
                    Commands.Num(), Posts, Metadata, Projections));
            }
            else if (DeclaresScouts())
            {
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-DECLARE495 order=%s moved=5 holds=%s declines=1 ")
                    TEXT("scouts=normal target=B-scouts rifles=5 declarations=1 accepted=25 groups=unanswered ")
                    TEXT("placed=13 reserve=1 cp-each=1 vp-each=0"),
                    Order, bDeep ? TEXT("deep,vehicle") : TEXT("vehicle,deep")));
            }
            else if (PreparesScoutCoherency())
            {
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-COHERENCY-RANGE495 order=%s accepted=10 placed=13 reserve=1 ")
                    TEXT("redeploy=unanswered"), Order));
            }
            else
            {
                Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-RANGE495 order=%s accepted=10 placed=13 reserve=1 ")
                    TEXT("redeploy=unanswered"), Order));
            }
        }
        else if (ChoosesScoutType())
        {
            Test->AddInfo(FString::Printf(TEXT("P5-SCOUT-TYPE495 order=%s rejected=%d moved=5 holds=%s declines=1 ")
                TEXT("scouts=normal next=deep-unanswered declarations=0 accepted=24 placed=13 reserve=1 cp-each=1 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), DeepFirst() ? 0 : 1,
                DeepFirst() ? TEXT("deep,vehicle") : TEXT("vehicle,deep")));
        }
        else if (HoldsAfterNormal())
        {
            Test->AddInfo(FString::Printf(TEXT("P4-NORMAL-HOLDS495 order=%s rejected=%d moved=5 holds=%s ")
                TEXT("overwatch=unanswered placed=13 reserve=1 cp-each=1 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), DeepFirst() ? 0 : 1,
                DeepFirst() ? TEXT("deep,vehicle") : TEXT("vehicle,deep")));
        }
        else if (MovesScouts())
        {
            Test->AddInfo(FString::Printf(TEXT("P4-NORMAL495 order=%s rejected=%d moved=5 next=unanswered ")
                TEXT("placed=13 reserve=1 cp-each=1 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), DeepFirst() ? 0 : 1));
        }
        else if (!Same(OpeningOrder().First, MoveScouts))
        {
            Test->AddInfo(FString::Printf(TEXT("P4-PAIR-ORDER495 player=A order=%s holds=%s ")
                TEXT("overwatch=unanswered placed=13 reserve=1 cp-each=1 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), OpeningOrder().Holds));
        }
        else if (BothFixed() && !StopsAfterFixedDeployment())
        {
            Test->AddInfo(FString::Printf(TEXT("P4-PAIR495 player=A order=%s holds=%s ")
                TEXT("overwatch=unanswered placed=13 reserve=1 cp-each=1 vp-each=0"),
                DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), OpeningOrder().Holds));
        }
        else if (DrawsA() || DeclinesOverwatch())
        {
            const bool bA = DrawsA();
            const TCHAR* Branch = Command.First == Presentation::OpeningNewOrders ?
                (bA ? TEXT("public-new-orders-a") : TEXT("public-new-orders-b")) :
                Command.First == Presentation::OpeningTemptingTarget ?
                    (bA ? TEXT("public-tempting-target-b") : TEXT("public-tempting-target-a")) :
                    (bA ? TEXT("private-a") : TEXT("private-b"));
            Test->AddInfo(FString::Printf(TEXT("Two Tactical cards drawn once. Both players refreshed at the draw checkpoint. %s next=%s"),
                bA ? TEXT("P5-ADRAW495") : TEXT("P5-DRAW495"), Branch));
            Test->AddInfo(FString::Printf(TEXT("P5-KEEP495 player=%s order=%s cards=2 new-orders=declined replacement=declined ")
                TEXT("movement=unanswered placed=13 reserve=1 cp-each=%d vp-each=0%s"),
                bA ? TEXT("A") : TEXT("B"), DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"), bA ? 1 : 2,
                bA ? TEXT(" checkpoint=before-scout-selection") : TEXT("")));
            if (bA)
            {
                Test->AddInfo(FString::Printf(TEXT("P4-TACTICAL-HOLDS495 player=A order=%s holds=%s ")
                    TEXT("overwatch=unanswered placed=13 reserve=1 cp-each=1 vp-each=0"),
                    DeepFirst() ? TEXT("deep-first") : TEXT("scout-first"),
                    DeepFirst() ? TEXT("scouts,deep,vehicle") : TEXT("scouts,vehicle,deep")));
            }
        }
        return true;
    }

    FAutomationTestBase* Test;
    FString Endpoint, Id, PreviousRequest, Remaining;
    double Started;
    EStop Stop;
    TArray<FStep> Route;
    FDeploymentDraft Draft;
    TArray<FDeploymentRow> Rows;
    FLiveCoreDeploymentRequest Offer;
    TArray<FLiveCoreDeploymentPose> Poses, BPoses, FirstAPoses;
    FLiveCoreDeploymentRequest ArrivalOffer;
    TArray<FLiveCoreDeploymentPose> ArrivalPoses;
    FLiveCoreDeploymentRequest NormalOffer;
    TArray<FLiveCoreDeploymentPose> NormalPoses;
    TArray<FLiveCoreDeploymentMember> BMembers, FirstAMembers;
    FString FirstAUnit, ShooterSelection;
    FScoutTotals FinishedRifles;
    EView LastRifleStage = EView::Shooting;
    TArray<FString> ChosenScouts;
    TArray<FString> CoherencyChoices;
    TArray<TSharedPtr<const FLiveCoreInsaneBraveryOffer>> BraveryOffers;
    FLiveCoreStratagemReview BraveryReview;
    TOptional<bool> BattleShocked;
    bool bDeclinedBravery = false;
    FLiveCoreShootingReview RifleReview;
    TSharedPtr<const FLiveCoreShootingOffer> LastDeclaration;
    TArray<TSharedPtr<const FLiveCoreShootingOffer>> ReturnDeclarations;
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> ReturnGroupOffers;
    TOptional<FLiveCoreWeaponGroups> ReturnGroups;
    FReturnRifle ReturnRifle;
    FString LastARequest;
    int64 LastARevision = -1;
    TSharedPtr<const FLiveCoreOpeningOffer> LastAOffer;
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> ScoutMovementOffers, ScoutEndOffersB, ScoutEndOffersA;
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> ReturnTypeOffers;
    TSharedPtr<const FLiveCoreOpeningOffer> RoundOneScoutOffer;
    TArray<TSharedPtr<const FLiveCoreOpeningOffer>> ScoutRoundTwoOffers, ScoutFinishOffers;
    FAfterDeploymentView AfterDeploymentA, AfterDeploymentB;
    Access::FPlayerJournal JournalA, JournalB;
    TArray<FString> InventoryA, InventoryB;
    FString RevealedMissions;
    TSharedPtr<const FLiveCoreOpeningOffer> BeforeDrawHandOff;
    FTacticalCommand Command;
    FTacticalTraffic TrafficA, TrafficB;
    TSharedPtr<const FLiveCoreDeclineOffer> LastDecline, BeforeHandOff, RoundOneDeclineB;
    FString InvalidId, InvalidBody, Diagnostic;
    TSharedPtr<FLiveCoreSession> Session;
    TSet<FString> Commands;
    int32 Index = 0, Seen = 0, Posts = 0, Metadata = 0, Projections = 0, LocalCount = 0;
    int32 LateAnswers = 0, LateDeclines = 0;
    int64 Revision = -1, Receipt = -1, HiddenB = -1, RemainingRevision = -1;
    uint64 Delivery = 0;
    bool bUnexpected = false;
};

bool StartSetup495(FAutomationTestBase* Test, EStop Stop)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core495 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { Test->AddError(TEXT("Select Core 49.5.0 and set WH_LIVE_CORE_TEST_URL for a dedicated disposable server on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FFormationsCheck(Test, Valid, Stop));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutRepeatAllocation495Test,
    "Warhammer.LiveCore.Unit.Profile.ScoutRepeatAllocation495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreScoutRepeatAllocation495Test::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    TArray<FLiveCoreDeploymentMember> Members;
    for (int32 I = 0; I < 5; ++I) { Members.AddDefaulted_GetRef().ModelId = FString::FromInt(I + 1); }
    const TArray<int32> Full{2, 2, 2, 2, 2};
    const TArray<FString> Twice{Members[4].ModelId, Members[4].ModelId};
    int32 Last = INDEX_NONE;
    return TestTrue(TEXT("Two fresh choices may both resolve on the fifth Scout"),
        MatchesScoutDamage(Full, Full, Members, Twice, 2, false, Last, true) && Last == 4 &&
        MatchesScoutDamage(Full, {2, 2, 2, 2, 1}, Members, Twice, 2, false, Last, true) && Last == 4) &&
        TestTrue(TEXT("Require an unhurt first result and damage only to the chosen Scout"),
            !MatchesScoutDamage(Full, Full, Members, Twice, 2, false, Last) &&
            !MatchesScoutDamage(Full, Full, Members, Twice, 1, false, Last, true) &&
            !MatchesScoutDamage(Full, Full, Members, Twice, 2, true, Last, true) &&
            !MatchesScoutDamage(Full, {1, 2, 2, 2, 2}, Members, Twice, 2, false, Last, true) &&
            !MatchesScoutDamage(Full, {2, 2, 2, 2, 0}, Members, Twice, 2, false, Last, true));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFormations495RealTest,
    "Warhammer.LiveCore.Setup.Formations495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFormations495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::Formations);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutDeployment495RealTest,
    "Warhammer.LiveCore.Setup.ScoutDeployment495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreScoutDeployment495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::ScoutDeployment);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFirstADeep495RealTest,
    "Warhammer.LiveCore.Setup.FirstADeepDeployment495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFirstADeep495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::FirstADeep);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFirstAScouts495RealTest,
    "Warhammer.LiveCore.Setup.FirstAScoutDeployment495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFirstAScouts495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::FirstAScouts);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondADeep495RealTest,
    "Warhammer.LiveCore.Setup.SecondADeepDeployment495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSecondADeep495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::SecondADeep);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondAScouts495RealTest,
    "Warhammer.LiveCore.Setup.SecondAScoutDeployment495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSecondAScouts495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::SecondAScouts);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedDeploymentDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.FixedDeploymentDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFixedDeploymentDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::FixedDeploymentDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedDeploymentScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.FixedDeploymentScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFixedDeploymentScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::FixedDeploymentScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCompleteRedeploysDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.CompleteRedeploysDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCompleteRedeploysDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::RedeployDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCompleteRedeploysScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.CompleteRedeploysScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCompleteRedeploysScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::RedeployScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCompletePrebattleDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.CompletePrebattleDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCompletePrebattleDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PrebattleDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCompletePrebattleScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.CompletePrebattleScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCompletePrebattleScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PrebattleScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalDrawADeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.TacticalDrawADeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreTacticalDrawADeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::TacticalDrawADeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalDrawAScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.TacticalDrawAScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreTacticalDrawAScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::TacticalDrawAScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedMovementDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.FixedMovementDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFixedMovementDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::FixedMovementDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFixedMovementScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.FixedMovementScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFixedMovementScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::FixedMovementScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMixedTacticalScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.MixedTacticalScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreMixedTacticalScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::MixedTacticalScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMixedTacticalDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.MixedTacticalDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreMixedTacticalDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::MixedTacticalDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMixedFixedScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.MixedFixedScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreMixedFixedScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::MixedFixedScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMixedFixedDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.MixedFixedDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreMixedFixedDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::MixedFixedDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairDeploymentDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairDeploymentDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairDeploymentDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairDeploymentDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairDeploymentScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairDeploymentScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairDeploymentScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairDeploymentScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairMovementDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairMovementDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairMovementDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairMovementDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairMovementScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairMovementScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairMovementScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairMovementScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairOrderDSV495RealTest,
    "Warhammer.LiveCore.Setup.PairOrderDSV495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairOrderDSV495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairOrderDSV);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairOrderDVS495RealTest,
    "Warhammer.LiveCore.Setup.PairOrderDVS495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairOrderDVS495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairOrderDVS);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairOrderVSD495RealTest,
    "Warhammer.LiveCore.Setup.PairOrderVSD495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairOrderVSD495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairOrderVSD);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairOrderVDS495RealTest,
    "Warhammer.LiveCore.Setup.PairOrderVDS495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairOrderVDS495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairOrderVDS);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairNormalScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairNormalScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairNormalScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairNormalScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairNormalDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairNormalDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairNormalDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairNormalDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairNormalHoldsScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairNormalHoldsScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairNormalHoldsScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairNormalHoldsScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairNormalHoldsDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairNormalHoldsDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairNormalHoldsDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairNormalHoldsDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutTypeScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutTypeScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutTypeScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutTypeScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutTypeDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutTypeDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutTypeDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutTypeDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutRangeScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutRangeScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutRangeScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutRangeScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutRangeDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutRangeDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutRangeDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutRangeDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutCoherencyRangeScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutCoherencyRangeScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutCoherencyRangeScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutCoherencyRangeScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutCoherencyRangeDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutCoherencyRangeDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutCoherencyRangeDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutCoherencyRangeDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutDeclareScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutDeclareScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutDeclareScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutDeclareScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutDeclareDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutDeclareDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutDeclareDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutDeclareDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutSubsetScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutSubsetScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutSubsetScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutSubsetScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutSubsetDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutSubsetDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutSubsetDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutSubsetDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutResolveScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutResolveScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutResolveScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutResolveScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutResolveDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutResolveDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutResolveDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutResolveDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutOneScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutOneScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutOneScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutOneScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutOneDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutOneDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutOneDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutOneDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutPartialEndScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutPartialEndScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutPartialEndScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutPartialEndScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutPartialEndDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutPartialEndDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutPartialEndDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutPartialEndDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairHoldFireScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairHoldFireScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairHoldFireScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairHoldFireScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairHoldFireDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairHoldFireDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairHoldFireDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairHoldFireDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutGroupScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutGroupScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutGroupScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutGroupScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutGroupDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutGroupDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutGroupDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutGroupDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutHitsScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutHitsScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutHitsScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutHitsScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutHitsDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutHitsDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutHitsDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutHitsDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutWoundsScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutWoundsScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutWoundsScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutWoundsScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutWoundsDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutWoundsDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutWoundsDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutWoundsDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutSavesScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutSavesScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutSavesScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutSavesScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutSavesDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutSavesDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutSavesDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutSavesDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutAllocateScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutAllocateScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutAllocateScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutAllocateScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutAllocateDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutAllocateDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutAllocateDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutAllocateDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutSecondScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutSecondScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutSecondScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutSecondScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutSecondDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutSecondDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutSecondDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutSecondDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutLoopScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutLoopScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutLoopScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutLoopScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutLoopDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutLoopDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutLoopDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutLoopDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutAutoScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutAutoScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutAutoScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutAutoScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutAutoDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutAutoDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutAutoDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutAutoDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutLastScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutLastScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutLastScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutLastScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutLastDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutLastDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutLastDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutLastDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutEndScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutEndScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutEndScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutEndScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutEndDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutEndDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutEndDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutEndDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutCoherencyScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutCoherencyScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutCoherencyScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutCoherencyScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutCoherencyDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutCoherencyDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutCoherencyDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutCoherencyDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutRepeatScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutRepeatScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutRepeatScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutRepeatScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutRepeatDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutRepeatDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutRepeatDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutRepeatDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutBraveryScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutBraveryScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutBraveryScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutBraveryScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutBraveryDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutBraveryDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutBraveryDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutBraveryDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutRecoveryScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutRecoveryScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutRecoveryScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutRecoveryScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutRecoveryDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutRecoveryDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutRecoveryDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutRecoveryDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutDeepScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutDeepScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutDeepScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutDeepScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutDeepDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutDeepDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutDeepDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutDeepDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairBHoldDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairBHoldDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairBHoldDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairBHoldDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairBHoldScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairBHoldScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairBHoldScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairBHoldScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairAOverwatchDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairAOverwatchDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairAOverwatchDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairAOverwatchDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairAOverwatchScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairAOverwatchScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairAOverwatchScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairAOverwatchScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairBEndDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairBEndDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairBEndDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairBEndDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairBEndScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairBEndScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairBEndScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairBEndScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutReturnScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutReturnScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutReturnScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutReturnScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutReturnDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutReturnDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutReturnDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutReturnDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnDeclareScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnDeclareScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnDeclareScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnDeclareScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnDeclareDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnDeclareDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnDeclareDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnDeclareDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnGroupScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnGroupScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnGroupScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnGroupScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnGroupDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnGroupDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnGroupDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnGroupDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnRifleScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnRifleScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnRifleScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnRifleScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnRifleDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnRifleDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnRifleDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnRifleDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnVolleyScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnVolleyScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnVolleyScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnVolleyScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnVolleyDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnVolleyDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnVolleyDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnVolleyDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnSubsetScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnSubsetScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnSubsetScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnSubsetScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnSubsetDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnSubsetDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnSubsetDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnSubsetDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnOneScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnOneScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnOneScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnOneScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnOneDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnOneDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnOneDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnOneDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnHoldScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnHoldScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnHoldScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnHoldScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairReturnHoldDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairReturnHoldDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairReturnHoldDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairReturnHoldDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairTwoSquadsScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairTwoSquadsScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairTwoSquadsScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairTwoSquadsScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairTwoSquadsDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairTwoSquadsDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairTwoSquadsDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairTwoSquadsDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutRoundTwoDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutRoundTwoDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutRoundTwoDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutRoundTwoDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutRoundTwoScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutRoundTwoScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutRoundTwoScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutRoundTwoScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutArrivalDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutArrivalDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutArrivalDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutArrivalDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutArrivalScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutArrivalScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutArrivalScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutArrivalScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutTurnScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutTurnScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutTurnScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutTurnScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutTurnDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutTurnDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutTurnDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutTurnDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutFinishScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutFinishScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutFinishScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutFinishScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairScoutFinishDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairScoutFinishDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairScoutFinishDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairScoutFinishDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairBNormalDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairBNormalDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairBNormalDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairBNormalDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairBNormalScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairBNormalScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairBNormalScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairBNormalScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairBNormalEndDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairBNormalEndDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairBNormalEndDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairBNormalEndDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairBNormalEndScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairBNormalEndScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairBNormalEndScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairBNormalEndScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairRoundTwoDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairRoundTwoDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairRoundTwoDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairRoundTwoDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairRoundTwoScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairRoundTwoScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairRoundTwoScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairRoundTwoScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairNormalRoundTwoDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairNormalRoundTwoDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairNormalRoundTwoDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairNormalRoundTwoDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairNormalRoundTwoScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairNormalRoundTwoScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairNormalRoundTwoScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairNormalRoundTwoScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairSecondDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairSecondDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairSecondDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairSecondDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairSecondScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairSecondScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairSecondScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairSecondScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairArrivalDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairArrivalDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairArrivalDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairArrivalDeepFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairArrivalScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairArrivalScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairArrivalScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairArrivalScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairCompleteScoutFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairCompleteScoutFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairCompleteScoutFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairCompleteScoutFirst);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairCompleteDeepFirst495RealTest,
    "Warhammer.LiveCore.Setup.PairCompleteDeepFirst495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairCompleteDeepFirst495RealTest::RunTest(const FString&)
{
    using namespace LiveCoreFormations495Integration;
    return StartSetup495(this, EStop::PairCompleteDeepFirst);
}
// The coordinator owns a silent, loopback-only listener. No real session or credentials.
class FPlayerTimeout496 final : public IAutomationLatentCommand
{
public:
    FPlayerTimeout496(FAutomationTestBase* InTest, const FString& InEndpoint)
        : Test(InTest), Endpoint(InEndpoint) {}

    virtual bool Update() override
    {
        if (!Client)
        {
            Start = FPlatformTime::Seconds();
            Client = FLiveCoreSession::Create();
            Client->OpenExistingSession(Endpoint, TEXT("session-synthetic-player-transport-check"));
            Test->TestTrue(TEXT("Player metadata entered HTTP transport"), Client->GetState().bBusy);
            return false;
        }
        const auto& State = Client->GetState();
        const double Elapsed = FPlatformTime::Seconds() - Start;
        if (State.bBusy && Elapsed < 45.0) { return false; }
        Test->TestTrue(TEXT("Silent host reaches the metadata timeout without exposing a session"),
            Elapsed >= 29.0 && !State.bBusy && !State.bHasSession && State.LastHttpStatus <= 0 &&
            !State.Error.IsEmpty() && State.Options.IsEmpty());
        Client->Shutdown();
        Test->TestTrue(TEXT("Player URL warnings remain suppressed through shutdown"),
            LogHttp.IsSuppressed(ELogVerbosity::Warning));
        return true;
    }

private:
    FAutomationTestBase* Test;
    FString Endpoint;
    double Start = 0;
    TSharedPtr<FLiveCoreSession> Client;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerTransportTimeout496Test, "Warhammer.LiveCore.Session.PlayerTransportTimeout496",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlayerTransportTimeout496Test::RunTest(const FString&)
{
    const FString Port = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P7WATCH_TEST_PORT"));
    int32 Number = 0;
    if (!LexTryParseString(Number, *Port) || Number < 1024 || Number > 65535 || FString::FromInt(Number) != Port ||
        LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core496 ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_TOKEN")).Equals(
            TEXT("synthetic-player-transport-credential"), ESearchCase::CaseSensitive))
    {
        AddError(TEXT("Run Test-DelayedSpectatorTransport.ps1 -PlayerTimeout496 in isolation."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FPlayerTimeout496(this, TEXT("http://127.0.0.1:") + Port));
    return true;
}
#endif // WITH_EDITOR

#endif
