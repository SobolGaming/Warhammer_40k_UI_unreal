// Included after the attached test document builders, only in Development Editor.
#include "CQTest.h"
#include "Tests/DefenderPanelPilot.h"

TEST_CLASS_WITH_FLAGS(DefenderSlate495, "Warhammer.TestPilot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
{
    using FDelivery = LiveCoreAttached495Test::FDelivery;
    using FCheckpoint = LiveCoreAttached495::FCheckpoint;
    using EStage = LiveCoreAttached495::EStage;

    TSharedPtr<FLiveCoreSession> Client;
    TUniquePtr<FDefenderPanelPilot> Panel;
    FDelivery Movement, Action;
    TArray<FLiveCoreModel> Board;
    TSharedPtr<const FCheckpoint> Issued;
    FString Id, Body;
    int32 Posts = 0;
    int32 Reads = 0;
    FDelegateHandle EndHandle;

    bool Reply(const FString& Document, int32 Status = 200)
    {
        if (!Client->State.bBusy || !Client->BlockedReplyForTests.GetValue()) { return false; }
        auto Callback = MoveTemp(Client->BlockedReplyForTests.GetValue());
        Client->State.bBusy = false;
        Client->State.LastHttpStatus = Status;
        Callback(Status, Document);
        return true;
    }

    // Reconstruct the two private histories. Production metadata and projection
    // handlers still have to match B's last receipt and publish the new offer.
    bool Prepare()
    {
        using namespace LiveCoreAttached495Test;
        FExample Example;
        if (!Example.Load() || !Example.Candidate.Deployment) { return false; }
        auto Reviewed = MakeShared<FReviewedPlacement>();
        Reviewed->Offer = Example.Candidate.Deployment.GetValue();
        Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
        for (const bool bViewerB : {false, true})
        {
            if (!Example.Load(bViewerB, Reviewed, EStage::ShootingWindow, EEffect::Commander) ||
                !Example.FinishDraught(EDraught::Pass) || !Example.SelectShooter() || !Example.FinishNormal() ||
                !Example.DeclineWindow(EStage::BindingShadow) || !Example.DeclineWindow(EStage::DefenderCommand) ||
                !Example.DeclineWindow(EStage::BeforeShock) || !Example.DeclineWindow(EStage::AfterAbilities) ||
                !Example.Checkpoint.BindTiming(Example.Envelope->GetObjectField(TEXT("projection"))
                    ->GetObjectField(TEXT("pending_decision")))) { return false; }
            Client->AttachedViews.Add(Example.Checkpoint.Viewer, MakeShared<FCheckpoint>(Example.Checkpoint));
        }
        FDelivery Waiting;
        auto Last = MakeShared<FCheckpoint>();
        TSharedPtr<FJsonObject> Header;
        Wire::FReadError Error;
        const auto& Before = Example.Checkpoint;
        if (!Waiting.Load(false, EStage::DefenderMovement) || !Movement.Load(true, EStage::DefenderMovement) ||
            !Action.Load(true, EStage::DefenderAction) || !Wire::ParseObject(Movement.Meta, Header, Error) ||
            !ReadMetadata(Header, Before.Viewer, *Last) || !Last->BindHistory(Before)) { return false; }
        Last->Expected = Reviewed;
        Last->First = Before.First;
        Last->ConfirmedFormIndex = Before.ConfirmedFormIndex;
        Last->DraughtChoice = EDraught::Pass;
        Client->AttachedReceipt = Last;

        const auto& State = Client->GetState();
        Client->HandleExistingReply(200, Waiting.Meta, TEXT("session-test"));
        if (!Reply(Waiting.View) || !DefenderUnitControls(State, false)) { return false; }
        Panel = MakeUnique<FDefenderPanelPilot>(Client.ToSharedRef());
        Board = State.Models;
        if (!Panel->HasNoControls() || Panel->Click() || Posts || !SameBoard(State, Board, 2, 3) ||
            Panel->Prompt() != TEXT("Select a unit to move") ||
            Panel->Detail() != TEXT("Waiting for Player B to select Be'lakor.") || !Client->BeginPlayerHandoff() ||
            !State.bHandoffPending || !State.Models.IsEmpty() || !Panel->HasNoControls()) { return false; }
        Client->HandleExistingReply(200, Movement.Meta, TEXT("session-test"));
        return Reply(Movement.View) && DefenderUnitControls(State, true) && SameBoard(State, Board, 2, 3) &&
            Panel->CanClick() && Panel->Prompt() == TEXT("Select a unit to move") &&
            Panel->Detail() == TEXT("Select Be'lakor for Player B. This does not move the model.") &&
            !State.Status.IsEmpty() && Panel->Status() == State.Status && !Posts && Reads == 2;
    }

    BEFORE_EACH()
    {
        // An external abort can discard CQTest's queued teardown.
        EndHandle = FAutomationTestFramework::Get().OnTestEndEvent.AddLambda([this](FAutomationTestBase* Ending)
        {
            if (Ending == TestRunner) { Cleanup(); }
        });
        Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
        Client->BlockedReplyForTests.Emplace();
        Client->RequestAttemptForTests = [this](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            if (bMutation) { ++Posts; }
            else { ++Reads; }
            TestRunner->TestTrue(TEXT("Only player reads or commands"), !bAdmin &&
                (bMutation ? Verb == TEXT("POST") && Path == TEXT("/sessions/session-test/commands") : Verb == TEXT("GET")));
            Client->Changed(); // The hook intercepts before HTTP would notify the panel.
        };
        if (!Prepare())
        {
            TestRunner->AddError(TEXT("Could not open A then hand off the defender to B. ") + Client->State.Error);
        }
    }

    bool Cleanup()
    {
        FAutomationTestFramework::Get().OnTestEndEvent.Remove(EndHandle);
        EndHandle.Reset();
        if (!Client) { return true; }
        Panel.Reset();
        const bool bDetached = !Client->OnChanged.IsBound();
        Client->RequestAttemptForTests = nullptr;
        Client->BlockedReplyForTests.Reset();
        Client->Shutdown();
        const bool bCleared = Client->bStopped && !Client->PendingCommand && !Client->State.bBusy &&
            !Client->PendingAttached && Client->AttachedViews.IsEmpty();
        TWeakPtr<FLiveCoreSession> Released = Client;
        Client.Reset();
        return bDetached && bCleared && !Released.IsValid();
    }

    AFTER_EACH()
    {
        if (Client && TestRunner->HasAnyErrors())
        {
            const auto& State = Client->GetState();
            TestRunner->AddInfo(FString::Printf(TEXT("Last synthetic state: busy=%d unknown=%d pending=%d reads=%d posts=%d"),
                int32(State.bBusy), int32(State.bUnknown), int32(Client->PendingCommand.IsSet()), Reads, Posts));
        }
        TestRunner->TestTrue(TEXT("Drop held replies, widgets, delegate and session"), Cleanup());
    }

    bool Select()
    {
        const auto& State = Client->GetState();
        Issued = Client->AttachedViews.FindRef(TEXT("player-b"));
        if (!Issued || !Panel->Click() || !Client->PendingCommand || !State.bBusy || Panel->CanClick() ||
            !Panel->HasNoControls() || Panel->Prompt() != TEXT("Updating…") || !Panel->ReplayClick() ||
            Posts != 1 || State.AcceptedActionCount || !State.Models.IsEmpty()) { return false; }
        Id = Client->PendingCommand->Id;
        Body = Client->PendingCommand->Body;
        TSharedPtr<FJsonObject> Root;
        Warhammer::Migration::E01::FReadError Error;
        return !Id.IsEmpty() && Client->PendingCommand->ViewerPlayerId.Equals(Issued->Viewer, ESearchCase::CaseSensitive) &&
            Issued->Viewer.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
            Warhammer::Migration::E01::ParseObject(Body, Root, Error) &&
            Root->GetStringField(TEXT("command_id")).Equals(Id, ESearchCase::CaseSensitive) &&
            Root->GetStringField(TEXT("request_id")).Equals(Issued->RequestId, ESearchCase::CaseSensitive) &&
            Root->GetIntegerField(TEXT("expected_session_revision")) == Issued->Revision &&
            Root->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id"))
                .Equals(TEXT("army-beta:defender"), ESearchCase::CaseSensitive);
    }

    void DeliverAcceptance(int32 ExpectedPosts)
    {
        using namespace LiveCoreAttached495Test;
        const auto& State = Client->GetState();
        const int32 BeforeRead = Reads;
        if (!TestRunner->TestTrue(TEXT("Commit once and request the next projection"),
            Reply(Receipt(Id, Movement.Meta, Action.Meta, true)) && State.bLastCommandAccepted &&
            State.bLastCommandCommitted && State.bLastCommandHasOutcome && State.AcceptedActionCount == 1 &&
            !Client->PendingCommand && Client->PendingAttached && Client->PendingAttached->Stage == EStage::DefenderAction &&
            Client->PendingAttached->RequestId.Equals(CommandRequest(true, EStage::DefenderAction), ESearchCase::CaseSensitive) &&
            Client->PendingAttached->HasPriorRequest(Issued->RequestId) &&
            Client->PendingAttached->HasPriorCursor(Issued->Cursor) && Reads == BeforeRead + 1 && State.bBusy &&
            Panel->HasNoControls() && Panel->ReplayClick() && Posts == ExpectedPosts)) { return; }
        TestRunner->TestTrue(TEXT("Deliver B's action view"), Reply(Action.View));
    }

    bool HasAction(int32 ExpectedPosts) const
    {
        using namespace LiveCoreAttached495Test;
        const auto& State = Client->GetState();
        const auto After = Client->AttachedViews.FindRef(TEXT("player-b"));
        return After && After->Stage == EStage::DefenderAction && After->Revision == 191 && Client->AttachedReceipt &&
            After->ProjectionHash.Equals(Client->AttachedReceipt->ProjectionHash, ESearchCase::CaseSensitive) &&
            After->Cursor.Equals(Client->AttachedReceipt->Cursor, ESearchCase::CaseSensitive) &&
            After->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) &&
            After->RequestId.Equals(Client->AttachedReceipt->RequestId, ESearchCase::CaseSensitive) &&
            State.SessionRevision == After->Revision && State.ProjectionRevision == After->Revision &&
            State.ViewerPlayerId.Equals(After->Viewer, ESearchCase::CaseSensitive) && !State.bUnknown && !State.bBusy && State.Error.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderAction &&
            Panel->Prompt() == TEXT("Choose a movement action") && !State.Status.IsEmpty() && Panel->Status() == State.Status &&
            DefenderHoldControls(State, true) && After->DefenderHoldOffer == State.AttachedDefenderHold &&
            Panel->HasHoldButton() && Panel->Detail().Equals(TEXT("B selected Be'lakor. Remain Stationary is available.\n"
                "Read-only options\nAdvance\nAdvance - Take To Skies\nNormal Move\nNormal Move - Take To Skies"),
                ESearchCase::CaseSensitive) &&
            SameBoard(State, Board, 2, 3) && !Panel->CanClick() && !Client->PendingCommand && !Client->PendingAttached &&
            Posts == ExpectedPosts && State.AcceptedActionCount == 1;
    }

    void ExpectAcceptance(int32 ExpectedPosts)
    {
        TestCommandBuilder.Then([this, ExpectedPosts]() { DeliverAcceptance(ExpectedPosts); })
            .Until(TEXT("B's committed receipt, unchanged board and action prompt"), [this, ExpectedPosts]()
            {
                return HasAction(ExpectedPosts);
            }, FTimespan::FromSeconds(2))
            .Then([this, ExpectedPosts]()
            {
                TestRunner->TestTrue(TEXT("Retired selection cannot act on the new projection"),
                    Panel->ReplayClick() && HasAction(ExpectedPosts));
            });
    }

    TEST_METHOD(Accepted)
    {
        const auto Old = Client->State.AttachedDefenderUnit;
        if (!TestRunner->TestTrue(TEXT("Remember current B button"), Panel->Remember())) { return; }
        Client->Refresh();
        if (!TestRunner->TestTrue(TEXT("Neither an in-flight nor a retired control can act on a refresh"),
            Panel->ReplayClick() && !Posts && Reply(Movement.Meta) && Reply(Movement.View) &&
            Client->State.AttachedDefenderUnit != Old && Panel->CanClick() && Panel->ReplayClick() && !Posts &&
            Reads == 4 && Select())) { return; }
        const uint64 SentFrame = GFrameCounter;
        TestCommandBuilder.Until(TEXT("one held defender command"), [this, SentFrame]()
        {
            return GFrameCounter > SentFrame && Client->State.bBusy && Client->PendingCommand &&
                Client->BlockedReplyForTests.GetValue() &&
                Client->PendingCommand->Id.Equals(Id, ESearchCase::CaseSensitive) && !Client->State.bLastCommandHasOutcome && Posts == 1;
        }, FTimespan::FromSeconds(2));
        ExpectAcceptance(1);
    }

    TEST_METHOD(Cancelled)
    {
        if (!TestRunner->TestTrue(TEXT("Cancel while a command is pending"), Select())) { return; }
        TestRunner->TestTrue(TEXT("Release the session with an outstanding callback"), Cleanup());
    }

    TEST_METHOD(Deadline)
    {
        if (!TestRunner->TestTrue(TEXT("Hold a real handler's command"), Select())) { return; }
        Assert.ExpectErrorRegex(TEXT("^Timed out waiting for withheld defender reply after [0-9]+ milliseconds$"), 1);
        TestCommandBuilder.Until(TEXT("withheld defender reply"), [this]()
        {
            return Client->State.bLastCommandHasOutcome;
        }, FTimespan::Zero()).Then([this]()
        {
            TestRunner->TestTrue(TEXT("The wait expired without dispatching again"),
                Posts == 1 && Client->State.bBusy && Client->PendingCommand && !Client->State.bLastCommandHasOutcome);
        });
    }

    TEST_METHOD(Refused)
    {
        using namespace LiveCoreAttached495Test;
        if (!TestRunner->TestTrue(TEXT("Deliver a committed refusal"), Select() &&
            Reply(Refusal(*TestRunner, Id, Movement), 422))) { return; }
        TestCommandBuilder.Until(TEXT("journalled refusal with no retry"), [this]()
        {
            const auto& State = Client->GetState();
            return !State.bUnknown && !State.bCanReconcile && !State.bBusy && State.bLastCommandHasOutcome &&
                !State.bLastCommandAccepted && State.bLastCommandCommitted && State.LastHttpStatus == 422 &&
                State.LastOutcomeCode == TEXT("rule_path_unsupported") && State.Error.Contains(TEXT("422")) &&
                State.SessionRevision == RefusalRevision && !State.AcceptedActionCount && State.Models.IsEmpty() &&
                State.Status == TEXT("Core rejected the selection of Be'lakor. This preview cannot continue.") &&
                Panel->Status() == State.Status && Panel->HasNoControls() &&
                // A bound rejection retains the command record but has no outstanding request.
                !Client->BlockedReplyForTests.GetValue() && !Client->CanRefresh() && !Client->CanBeginPlayerHandoff();
        }, FTimespan::FromSeconds(2)).Then([this]()
        {
            Client->ReconcileUnknown();
            TestRunner->TestTrue(TEXT("A journalled refusal cannot be retried"), Panel->ReplayClick() &&
                Posts == 1 && Reads == 2 && !Client->BlockedReplyForTests.GetValue());
        });
    }

    TEST_METHOD(LostReply)
    {
        const auto& State = Client->GetState();
        if (!TestRunner->TestTrue(TEXT("Lost reply leaves a hidden, unresolved command"), Select() && Reply({}, 0) &&
            State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && !State.AcceptedActionCount &&
            Panel->Prompt() == TEXT("Command unresolved") && Panel->HasNoControls() && State.Models.IsEmpty() &&
            Panel->ReplayClick() && Posts == 1)) { return; }
        Client->ReconcileUnknown();
        if (TestRunner->TestTrue(TEXT("Only explicit reconciliation reuses the original ID and bytes"),
            Posts == 2 && Client->PendingCommand && Client->PendingCommand->Id.Equals(Id, ESearchCase::CaseSensitive) &&
            Client->PendingCommand->Body.Equals(Body, ESearchCase::CaseSensitive))) { ExpectAcceptance(2); }
    }
};
