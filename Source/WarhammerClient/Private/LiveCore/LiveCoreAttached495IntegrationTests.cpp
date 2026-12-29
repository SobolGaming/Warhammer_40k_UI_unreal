#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Algo/AllOf.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreDeploymentAim.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

// One fresh prepare_attached495.py game per test. Refresh and hand off at
// each checkpoint. The six form cases stop before unit selection, the two
// unit cases before A holds and the two hold cases before B's Fire Overwatch
// response. The decline cases stop at Draught of Terror. Pass and Use stop
// at A's shooter choice. The two shooter cases leave Normal Shooting unanswered.
// The Normal cases stop at A's untouched Warp Surge. The Warp cases decline
// it for free and leave B's Binding Shadow unanswered in Fight. The Binding
// cases decline it as B and stop at Death Denied in B's first Command phase.
// The Death cases decline three separate offers and stop at B's Movement.
// The defender unit cases select Be'lakor once and leave his action unanswered.
// The defender hold cases choose Remain Stationary and stop at A's Fire Overwatch.
// The defender decline cases let A pass and leave B's shooter selection unanswered.
// The defender end cases skip Be'lakor and leave B's round-two effect order unanswered.
// The second Command cases reverse B's order, change form and stop before A selects a unit.
namespace AttachedDeploymentIntegration
{
using LiveCoreSnap494Integration::Exact;
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;
constexpr const TCHAR* Endpoint = TEXT("http://127.0.0.1:19159");
enum class EAfterForm
{
    Inspect, SelectUnit, Hold, Decline, Pass, Use, PassShooter, UseShooter, PassNormal, PassWarp, PassBinding,
    PassDeath, DefenderUnit, DefenderHold, DefenderDecline, DefenderEnd, SecondCommand
};

class FAttachedSessionCheck final : public IAutomationLatentCommand
{
    // The value is the number of player commands expected at this checkpoint.
    enum class EStep : int32
    {
        Deployment = 0, Order = 1, Form = 2, Unit = 3, Action = 4, Overwatch = 5, Shooting = 6, Shooter = 7,
        ShootingType = 8, WarpSurge = 9, BindingShadow = 10, DefenderCommand = 11,
        BeforeShock = 12, AfterAbilities = 13, DefenderMovement = 14, DefenderAction = 15, DefenderOverwatch = 16,
        DefenderShooting = 17, RoundTwoOrder = 18, RoundTwoForm = 19, RoundTwoMovement = 20
    };

public:
    FAttachedSessionCheck(FAutomationTestBase* InTest, const FString& SessionId, bool bInPlace,
        ELiveCoreAttachedEffect InEffect, int32 InForm, EAfterForm InAfterForm)
        : Test(InTest), Id(SessionId), Started(FPlatformTime::Seconds()), bPlace(bInPlace), Effect(InEffect),
          Form(InForm), AfterForm(InAfterForm) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                const auto& Snapshot = Session->GetState();
                Requests.CaptureReceipt(Snapshot, int32(Step));
                if (Snapshot.bLastCommandHasOutcome && !Exact(Snapshot.ViewerPlayerId,
                    StartsWithA() ? TEXT("player-a") : TEXT("player-b"))) { Requests.bUnexpected = true; }
                Draft.OnSessionChanged(Snapshot);
            });
            Session->OpenExistingSession(Endpoint, Id);
            return false;
        }
        // The final handoff and both streamed histories add loopback reads.
        const double DeadlineSeconds = AfterForm == EAfterForm::SecondCommand ? 900.0 :
            AfterForm == EAfterForm::DefenderEnd ? 780.0 :
            AfterForm == EAfterForm::DefenderDecline ? 720.0 :
            AfterForm == EAfterForm::DefenderHold ? 660.0 :
            AfterForm == EAfterForm::DefenderUnit ? 600.0 :
            AfterForm == EAfterForm::PassDeath ? 540.0 :
            AfterForm == EAfterForm::PassBinding ? 420.0 : 210.0;
        if (FPlatformTime::Seconds() - Started > DeadlineSeconds)
        { return Finish(TEXT("Timed out checking the attached unit. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        // Each view follows one metadata GET or command POST and one projection GET.
        ExpectedRequests += 2;
        const bool bA = (Visit % 2 == 0) == StartsWithA();
        if (Requests.bUnexpected || Requests.RequestsSeen != ExpectedRequests || Requests.Posts != int32(Step))
        { return Finish(TEXT("Expected two HTTP requests per delivery and exactly one POST per answered decision.")); }
        if (!DraftCleared() ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 200 || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? TEXT("player-a") : TEXT("player-b")) ||
            !State.bHasPublicArmyRosters || State.PublicArmyRosters.Num() != 2 || State.MissionSummary.IsEmpty() ||
            !State.SetupPrompt(true, false) || !NoOrdinaryControls(State) ||
            !Session->CanBeginPlayerHandoff() || !Session->CanRefresh() || !SameDefender(State))
        { return Finish(TEXT("Expected a fresh player view, public rosters and B's unchanged defender.")); }

        if (State.Terrain.Num() != 30 || State.TerrainAreas.Num() != 16 || State.Objectives.Num() != 6)
        { return Finish(TEXT("Expected the full Layout 1 terrain and all six objectives.")); }
        for (const auto& Marker : State.Objectives)
        {
            if (!State.TerrainAreas.ContainsByPredicate([&Marker](const FLiveCoreTerrainArea& Area)
                { return Area.ObjectiveId.Equals(Marker.Id, ESearchCase::CaseSensitive) && Area.PolygonInches.Num() >= 3; }))
            { return Finish(TEXT("Missing the linked terrain polygon for an objective.")); }
        }

        // Receipt flags belong to the player who sent the command and expire on handoff.
        const bool bReceipt = Step != EStep::Deployment && Visit == 0;
        if (State.bLastCommandHasOutcome != bReceipt || State.bLastCommandAccepted != bReceipt ||
            State.bLastCommandCommitted != bReceipt || State.AcceptedActionCount != (bReceipt ? 1 : 0) ||
            (bReceipt ? !Exact(State.LastOutcomeCode, TEXT("command_committed")) : !State.LastOutcomeCode.IsEmpty()))
        { return Finish(TEXT("Unexpected command outcome or receipt carried across players.")); }
        if (Step != EStep::Deployment)
        {
            if (Requests.ReceiptStatus != 200 || (bA == StartsWithA() && Requests.ReceiptRevision != State.ProjectionRevision) ||
                !Placed(State, bA))
            { return Finish(TEXT("Expected three unchanged units, both balances and the current decision.")); }
            if (Step == EStep::Shooting && !bA && State.ProjectionRevision <= DeclineRevision)
            { return Finish(TEXT("B's view did not advance after the decline.")); }
            if (Step == EStep::Shooter && bA && State.ProjectionRevision <= DraughtRevision)
            { return Finish(TEXT("A's view did not advance after the Draught of Terror choice.")); }
            if (Step == EStep::ShootingType && bA && State.ProjectionRevision <= ShooterRevision)
            { return Finish(TEXT("A's view did not advance after selecting the attached shooter.")); }
            if (Step == EStep::WarpSurge && bA && State.ProjectionRevision <= NormalRevision)
            { return Finish(TEXT("A's view did not advance after Normal Shooting.")); }
            if (Step == EStep::BindingShadow && State.ProjectionRevision <= WarpRevisions[bA ? 0 : 1])
            { return Finish(TEXT("This player's view did not advance after declining Warp Surge.")); }
            if (Step == EStep::DefenderCommand && State.ProjectionRevision <= BindingRevisions[bA ? 0 : 1])
            { return Finish(TEXT("This player's view did not advance after declining Binding Shadow.")); }
            if (Step > EStep::DefenderCommand && Step <= EStep::DefenderMovement)
            {
                // Count the events visible to this viewer since their own previous checkpoint.
                const int32 Events = Step == EStep::BeforeShock ? 3 : Step == EStep::AfterAbilities ? 7 : 11;
                if (State.ProjectionRevision - DeathRevisions[bA ? 0 : 1] != Events)
                { return Finish(TEXT("Unexpected revision change after declining Death Denied.")); }
            }
            // Recorded choice, movement unit selected, new action requested.
            if (Step == EStep::DefenderAction && State.ProjectionRevision - DefenderRevisions[bA ? 0 : 1] != 3)
            { return Finish(TEXT("Unexpected revision change after selecting Be'lakor.")); }
            if (Step == EStep::DefenderOverwatch && State.ProjectionRevision - DefenderHoldRevisions[bA ? 0 : 1] != 7)
            { return Finish(TEXT("Expected seven visible events for this player after Be'lakor remained stationary.")); }
            if (Step == EStep::DefenderShooting && State.ProjectionRevision - DefenderDeclineRevisions[bA ? 0 : 1] != 10)
            { return Finish(TEXT("Expected ten visible events for this player after A declined Fire Overwatch.")); }
            if (Step == EStep::RoundTwoOrder && State.ProjectionRevision - DefenderEndRevisions[bA ? 0 : 1] != (bA ? 36 : 37))
            { return Finish(TEXT("Unexpected visible event count for this player after B ended Shooting.")); }
            if (Step == EStep::RoundTwoForm)
            {
                const int32 Events = SecondEffect() == ELiveCoreAttachedEffect::Commander ? 4 : 3;
                if (State.ProjectionRevision - CommandRevisions[bA ? 0 : 1] != Events)
                { return Finish(TEXT("Unexpected visible event count after B chose the round-two order.")); }
            }
            if (Step == EStep::RoundTwoMovement)
            {
                // Only A sees the scoring checkpoint. Shadow first defers the Commander gain until now.
                const int32 Events = (bA ? 31 : 30) + (SecondEffect() == ELiveCoreAttachedEffect::Shadow ? 1 : 0);
                if (State.ProjectionRevision - CommandRevisions[bA ? 0 : 1] != Events)
                { return Finish(TEXT("Unexpected visible event count after B chose the round-two Shadow Form.")); }
            }
            // Keep previous buttons across refresh, handoff, handback and
            // acceptance. No retired button may dispatch again.
            if (OldUnit && (OldUnit == State.AttachedUnit || Session->SubmitAttachedUnit(OldUnit) ||
                Requests.Posts != int32(Step)))
            { return Finish(TEXT("A stale attached unit selection was still available.")); }
            if (AfterForm >= EAfterForm::SelectUnit && State.AttachedUnit)
            {
                if (!UnitRequestId.IsEmpty() && !Exact(UnitRequestId, State.RequestId))
                { return Finish(TEXT("A's movement request changed without a command.")); }
                UnitRequestId = State.RequestId;
                OldUnit = State.AttachedUnit;
            }
            if (OldHold && (OldHold == State.AttachedHold || Session->SubmitAttachedHold(OldHold) ||
                Requests.Posts != int32(Step)))
            { return Finish(TEXT("A stale Remain Stationary offer was still available.")); }
            if (State.AttachedHold)
            {
                if (Exact(State.RequestId, UnitRequestId) || (!HoldRequestId.IsEmpty() && !Exact(State.RequestId, HoldRequestId)))
                { return Finish(TEXT("Expected A's distinct, unchanged movement action request.")); }
                HoldRequestId = State.RequestId;
                OldHold = State.AttachedHold;
            }
            if (OldDecline && (OldDecline == State.AttachedDecline || Session->SubmitAttachedDecline(OldDecline) ||
                Requests.Posts != int32(Step)))
            { return Finish(TEXT("A stale Fire Overwatch decline was still available.")); }
            if (State.AttachedDecline)
            {
                if (OldDecline && (!Exact(DeclineRequestId, State.RequestId) ||
                    !Exact(OldDecline->WindowId, State.AttachedDecline->WindowId)))
                { return Finish(TEXT("B's Fire Overwatch request or window changed without a command.")); }
                DeclineRequestId = State.RequestId;
                OldDecline = State.AttachedDecline;
            }
            if (!DraughtRetired(State))
            { return Finish(TEXT("A stale Draught of Terror offer was still available.")); }
            if (State.AttachedDraught)
            {
                if (Exact(State.RequestId, UnitRequestId) || Exact(State.RequestId, HoldRequestId) ||
                    (OldDraught && (!Exact(DraughtRequestId, State.RequestId) ||
                        !Exact(OldDraught->WindowId, State.AttachedDraught->WindowId) ||
                        (bRefreshed && OldDraught->ProjectionVersion == State.ProjectionVersion))))
                { return Finish(TEXT("Expected a fresh delivery of A's same Draught of Terror request and window.")); }
                DraughtRequestId = State.RequestId;
                OldDraught = State.AttachedDraught;
            }
            if (!ShooterRetired(State))
            { return Finish(TEXT("A stale shooter selection was still available.")); }
            if (State.AttachedShooter)
            {
                if (Exact(State.RequestId, UnitRequestId) || Exact(State.RequestId, HoldRequestId) ||
                    Exact(State.RequestId, DraughtRequestId) || (OldShooter && (!Exact(ShooterRequestId, State.RequestId) ||
                        (bRefreshed && OldShooter->ProjectionVersion == State.ProjectionVersion))))
                { return Finish(TEXT("Expected a fresh delivery of A's same shooter request.")); }
                ShooterRequestId = State.RequestId;
                OldShooter = State.AttachedShooter;
            }
            if (!NormalRetired(State))
            { return Finish(TEXT("A stale Normal Shooting choice was still available.")); }
            if (State.AttachedNormal)
            {
                if (Exact(State.RequestId, ShooterRequestId) || Exact(State.RequestId, DraughtRequestId) ||
                    (OldNormal && (!Exact(NormalRequestId, State.RequestId) ||
                        (bRefreshed && OldNormal->ProjectionVersion == State.ProjectionVersion))))
                { return Finish(TEXT("Expected a fresh delivery of A's same Normal Shooting choice.")); }
                NormalRequestId = State.RequestId;
                OldNormal = State.AttachedNormal;
            }
            if (!WarpRetired(State))
            { return Finish(TEXT("A stale Warp Surge decline was still available.")); }
            if (State.AttachedWarp)
            {
                if (!OldDraught || Exact(OldDraught->WindowId, State.AttachedWarp->WindowId) ||
                    Exact(State.RequestId, DraughtRequestId) || Exact(State.RequestId, ShooterRequestId) ||
                    Exact(State.RequestId, NormalRequestId) || (OldWarp && (!Exact(WarpRequestId, State.RequestId) ||
                        !Exact(OldWarp->WindowId, State.AttachedWarp->WindowId) ||
                        (bRefreshed && OldWarp->ProjectionVersion == State.ProjectionVersion))))
                { return Finish(TEXT("Expected a fresh delivery of A's distinct Warp Surge request and window.")); }
                WarpRequestId = State.RequestId;
                OldWarp = State.AttachedWarp;
            }
            if (!BindingRetired(State))
            { return Finish(TEXT("A stale Binding Shadow decline was still available.")); }
            if (State.AttachedBinding)
            {
                if (!OldDecline || !OldWarp || Exact(State.RequestId, DeclineRequestId) || Exact(State.RequestId, WarpRequestId) ||
                    Exact(State.AttachedBinding->WindowId, OldDecline->WindowId) ||
                    Exact(State.AttachedBinding->WindowId, OldWarp->WindowId) ||
                    (OldBinding && (!Exact(BindingRequestId, State.RequestId) ||
                        !Exact(OldBinding->WindowId, State.AttachedBinding->WindowId) ||
                        (bRefreshed && OldBinding->ProjectionVersion == State.ProjectionVersion))))
                { return Finish(TEXT("Expected a fresh delivery of B's distinct Binding Shadow request and window.")); }
                BindingRequestId = State.RequestId;
                OldBinding = State.AttachedBinding;
            }
            if (!DeathRetired(State))
            { return Finish(TEXT("A stale Death Denied decline was still available.")); }
            if (State.AttachedDeath && !RememberDeath(State))
            { return Finish(TEXT("Expected a fresh delivery of B's current Death Denied request and window.")); }
            if (!DefenderUnitRetired(State))
            { return Finish(TEXT("A stale Be'lakor selection was still available.")); }
            if (State.AttachedDefenderUnit && !RememberDefenderUnit(State))
            { return Finish(TEXT("Expected a fresh delivery of B's distinct Movement request.")); }
            if (!DefenderHoldRetired(State))
            { return Finish(TEXT("A stale Remain Stationary offer for Be'lakor was still available.")); }
            if (State.AttachedDefenderHold && !RememberDefenderHold(State))
            { return Finish(TEXT("Expected a fresh delivery of B's distinct movement action request.")); }
            if (!DefenderDeclineRetired(State) || Requests.RequestsSeen != ExpectedRequests)
            { return Finish(TEXT("A stale Fire Overwatch decline for A was still available.")); }
            if (State.AttachedDefenderDecline && !RememberDefenderDecline(State))
            { return Finish(TEXT("Expected a fresh delivery of A's distinct Fire Overwatch request and window.")); }
            if (!DefenderEndRetired(State) || Requests.RequestsSeen != ExpectedRequests)
            { return Finish(TEXT("A stale Complete Shooting Phase offer for B was still available.")); }
            if (State.AttachedDefenderEnd && !RememberDefenderEnd(State))
            { return Finish(TEXT("Expected a fresh delivery of B's distinct Shooting request.")); }
            if (!CommandRetired(State) || Requests.RequestsSeen != ExpectedRequests)
            { return Finish(TEXT("A stale order or Shadow Form delivery was still available.")); }
        }
        else if (!Exact(State.Phase, TEXT("setup / deploy_armies")) || State.Models.Num() != 1 || State.UnplacedModelCount != 11 ||
            (bA ? !Editor(State) : State.DecisionPresentation != ELiveCoreDecisionPresentation::AttachedDeployment ||
                !NoControls(State)))
        { return Finish(TEXT("Only A may edit the eleven off-board models.")); }

        if (!RememberRequest(State))
        { return Finish(TEXT("Expected a fresh delivery of this step's request and choices.")); }
        auto& Prior = Revisions[bA ? 0 : 1];
        if (Prior >= 0 && State.ProjectionRevision != Prior)
        { return Finish(TEXT("This player's checkpoint changed without a command.")); }
        Prior = State.ProjectionRevision;
        if (Step == EStep::Deployment && Visit == 0)
        {
            // Interrupt one incomplete draft with Refresh, then another with handoff.
            auto Rows = Inputs(*State.Deployment);
            Rows.Last().Y.Reset();
            if (Draft.Review(*State.Deployment, MoveTemp(Rows)) || Draft.Rows.Num() != 11 ||
                Draft.Error.IsEmpty() || Draft.Offer || !Draft.Poses.IsEmpty())
            { return Finish(TEXT("An incomplete Leader pose must not produce a review.")); }
        }
        // Pass from A's refreshed view. For Use, go directly from A to B and
        // back to A so a repeated local version cannot revive the first offer.
        const bool bDraught = Step == EStep::Shooting && AfterForm >= EAfterForm::Pass;
        const bool bWarp = Step == EStep::WarpSurge && AfterForm >= EAfterForm::PassWarp;
        const bool bBinding = Step == EStep::BindingShadow && AfterForm >= EAfterForm::PassBinding;
        const bool bDeath = DeathWindow() && AfterForm >= EAfterForm::PassDeath;
        const bool bDefenderUnit = Step == EStep::DefenderMovement && AfterForm >= EAfterForm::DefenderUnit;
        const bool bDefenderHold = Step == EStep::DefenderAction && AfterForm >= EAfterForm::DefenderHold;
        const bool bDefenderDecline = Step == EStep::DefenderOverwatch && AfterForm >= EAfterForm::DefenderDecline;
        const bool bDefenderEnd = Step == EStep::DefenderShooting && AfterForm >= EAfterForm::DefenderEnd;
        const bool bSecondOrder = Step == EStep::RoundTwoOrder && AfterForm == EAfterForm::SecondCommand;
        const bool bSecondForm = Step == EStep::RoundTwoForm;
        const bool bHandoffBeforeRefresh = Effect == ELiveCoreAttachedEffect::Shadow &&
            (((bWarp || bDeath || bDefenderUnit || bDefenderHold || bSecondOrder || bSecondForm) && Visit == 0) ||
                ((bBinding || bDefenderDecline || bDefenderEnd) && Visit == 1));
        if (!bRefreshed && !bHandoffBeforeRefresh && !(bDraught && bA && UsesDraught()))
        {
            bRefreshed = true;
            Session->Refresh();
            if (!State.bBusy || !NoControls(State) || !DraughtRetired(State) || !ShooterRetired(State) ||
                !NormalRetired(State) || !WarpRetired(State) || !BindingRetired(State) || !DeathRetired(State) ||
                !DefenderUnitRetired(State) || !DefenderHoldRetired(State) || !DefenderDeclineRetired(State) ||
                !DefenderEndRetired(State) || !CommandRetired(State) || !DraftCleared() ||
                !BoardCleared(State))
            { return Finish(TEXT("Refresh retained the previous view or controls.")); }
            return false;
        }
        // A switch needs an even number of visits. In round two B answers
        // both prompts on returning from A's view.
        const bool bChooseOrder = Step == EStep::Order && Effect != ELiveCoreAttachedEffect::None;
        const bool bChooseUnit = Step == EStep::Unit && AfterForm >= EAfterForm::SelectUnit;
        const bool bDecline = Step == EStep::Overwatch && AfterForm >= EAfterForm::Decline;
        const bool bSwitchActor = bDecline || bDraught || bBinding || bDefenderDecline || bDefenderEnd;
        const int32 Visits = bSwitchActor && Effect == ELiveCoreAttachedEffect::Commander ? 2 :
            bChooseOrder || bChooseUnit || bSwitchActor ? 4 : 3;
        if (++Visit == Visits)
        {
            if (Step == EStep::Deployment && bPlace) { return Confirm(State); }
            if (bChooseOrder || bSecondOrder)
            {
                const auto Current = State.AttachedOrder;
                const auto First = bSecondOrder ? SecondEffect() : Effect;
                if (bA || !Current || Revisions[0] < 0 || Revisions[1] < 0 ||
                    Session->SubmitAttachedOrder(Current, ELiveCoreAttachedEffect::None) ||
                    Session->SubmitAttachedOrder(MakeShared<FLiveCoreAttachedOrder>(*Current), First) ||
                    Requests.Posts != int32(Step) || Requests.RequestsSeen != ExpectedRequests)
                { return Finish(TEXT("Expected only B's current order delivery after checking both views.")); }
                CommandRevisions[0] = Revisions[0];
                CommandRevisions[1] = Revisions[1];
                BeginStep(bSecondOrder ? EStep::RoundTwoForm : EStep::Form);
                if (!Session->SubmitAttachedOrder(Current, First) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !CommandRetired(State) ||
                    Requests.Posts != int32(Step) || Requests.RequestsSeen != ExpectedRequests + 1)
                { return Finish(TEXT("Expected one order submission and no further controls.")); }
                return false;
            }
            if ((Step == EStep::Form && Form != INDEX_NONE) || bSecondForm)
            {
                const auto Current = State.AttachedForms;
                const int32 Choice = bSecondForm ? SecondForm() : Form;
                if (bA || !Current || Revisions[0] < 0 || Revisions[1] < 0 || !Current->Choices.IsValidIndex(Choice) ||
                    Session->SubmitAttachedForm(Current, INDEX_NONE) || Session->SubmitAttachedForm(Current, Current->Choices.Num()) ||
                    Session->SubmitAttachedForm(MakeShared<FLiveCoreAttachedForms>(*Current), Choice) ||
                    Requests.Posts != int32(Step) || Requests.RequestsSeen != ExpectedRequests)
                { return Finish(TEXT("Expected only B's current form offer and a valid choice.")); }
                CommandRevisions[0] = Revisions[0];
                CommandRevisions[1] = Revisions[1];
                BeginStep(bSecondForm ? EStep::RoundTwoMovement : EStep::Unit);
                if (!Session->SubmitAttachedForm(Current, Choice) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !CommandRetired(State) ||
                    Requests.Posts != int32(Step) || Requests.RequestsSeen != ExpectedRequests + 1)
                { return Finish(TEXT("Expected exactly one form submission.")); }
                return false;
            }
            if (bChooseUnit)
            {
                const auto Current = State.AttachedUnit;
                if (!bA || !Current || Requests.Posts != 3)
                { return Finish(TEXT("Expected A to select the attached unit after handoff.")); }
                BeginStep(EStep::Action);
                if (!Session->SubmitAttachedUnit(Current) || !State.bBusy || !NoControls(State) ||
                    Session->SubmitAttachedUnit(Current) || Requests.Posts != 4)
                { return Finish(TEXT("Expected exactly one attached unit selection and no further controls.")); }
                return false;
            }
            if (Step == EStep::Action && AfterForm >= EAfterForm::Hold)
            {
                const auto Current = State.AttachedHold;
                if (!bA || !Current || Requests.Posts != 4)
                { return Finish(TEXT("Expected A to choose Remain Stationary after handoff.")); }
                BeginStep(EStep::Overwatch);
                if (!Session->SubmitAttachedHold(Current) || !State.bBusy || !NoControls(State) ||
                    Session->SubmitAttachedHold(Current) || Requests.Posts != 5)
                { return Finish(TEXT("Expected exactly one Remain Stationary submission and no further controls.")); }
                return false;
            }
            if (bDecline)
            {
                const auto Current = State.AttachedDecline;
                if (bA || !Current || Requests.Posts != 5)
                { return Finish(TEXT("Expected B's current Fire Overwatch decline.")); }
                DeclineRevision = State.ProjectionRevision;
                BeginStep(EStep::Shooting);
                if (!Session->SubmitAttachedDecline(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || Session->SubmitAttachedDecline(Current) ||
                    Requests.Posts != 6)
                { return Finish(TEXT("Expected exactly one free Fire Overwatch decline and no further controls.")); }
                return false;
            }
            if (bDraught)
            {
                const auto Current = State.AttachedDraught;
                if (!bA || !Current || Requests.Posts != 6)
                { return Finish(TEXT("Expected A's current Draught of Terror offer.")); }
                const auto Choice = UsesDraught() ? ELiveCoreDraughtChoice::Use : ELiveCoreDraughtChoice::Pass;
                DraughtRevision = State.ProjectionRevision;
                BeginStep(EStep::Shooter);
                if (!Session->SubmitAttachedDraught(Current, Choice) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !DraughtRetired(State) || Requests.Posts != 7)
                { return Finish(TEXT("Expected exactly one Draught of Terror choice and no further controls.")); }
                return false;
            }
            if (Step == EStep::Shooter && AfterForm >= EAfterForm::PassShooter)
            {
                const auto Current = State.AttachedShooter;
                if (!bA || !Current || Requests.Posts != 7)
                { return Finish(TEXT("Expected A's current attached shooter after handoff and refresh.")); }
                ShooterRevision = State.ProjectionRevision;
                BeginStep(EStep::ShootingType);
                if (!Session->SubmitAttachedShooter(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !ShooterRetired(State) || Requests.Posts != 8)
                { return Finish(TEXT("Expected exactly one attached shooter selection and no further controls.")); }
                return false;
            }
            if (Step == EStep::ShootingType && AfterForm >= EAfterForm::PassNormal)
            {
                const auto Current = State.AttachedNormal;
                if (!bA || !Current || Requests.Posts != 8)
                { return Finish(TEXT("Expected A's current Normal Shooting choice.")); }
                NormalRevision = State.ProjectionRevision;
                BeginStep(EStep::WarpSurge);
                if (!Session->SubmitAttachedNormal(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !NormalRetired(State) || Requests.Posts != 9)
                { return Finish(TEXT("Expected exactly one Normal Shooting choice and no further controls.")); }
                return false;
            }
            if (bWarp)
            {
                const auto Current = State.AttachedWarp;
                if (!bA || !Current || Requests.Posts != 9 || Revisions[0] < 0 || Revisions[1] < 0)
                { return Finish(TEXT("Expected A's free Warp Surge decline after checking both views.")); }
                WarpRevisions[0] = Revisions[0];
                WarpRevisions[1] = Revisions[1];
                BeginStep(EStep::BindingShadow);
                if (!Session->SubmitAttachedWarp(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !WarpRetired(State) || Requests.Posts != 10)
                { return Finish(TEXT("Expected exactly one free Warp Surge decline and no further controls.")); }
                return false;
            }
            if (bBinding)
            {
                const auto Current = State.AttachedBinding;
                if (bA || !Current || Requests.Posts != 10 || Revisions[0] < 0 || Revisions[1] < 0 ||
                    Session->SubmitAttachedBinding(MakeShared<FLiveCoreAttachedBinding>(*Current)) || Requests.Posts != 10)
                { return Finish(TEXT("Expected only B's issued Binding Shadow decline after checking both views.")); }
                BindingRevisions[0] = Revisions[0];
                BindingRevisions[1] = Revisions[1];
                BeginStep(EStep::DefenderCommand);
                if (!Session->SubmitAttachedBinding(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !BindingRetired(State) || Requests.Posts != 11)
                { return Finish(TEXT("Expected exactly one free Binding Shadow decline and no further controls.")); }
                return false;
            }
            if (bDeath)
            {
                const auto Current = State.AttachedDeath;
                if (bA || !Current || Revisions[0] < 0 || Revisions[1] < 0 ||
                    Session->SubmitAttachedDeath(MakeShared<FLiveCoreAttachedDeath>(*Current)) || Requests.Posts != int32(Step))
                { return Finish(TEXT("Expected only B's issued Death Denied decline after checking both views.")); }
                DeathRevisions[0] = Revisions[0];
                DeathRevisions[1] = Revisions[1];
                BeginStep(Step == EStep::DefenderCommand ? EStep::BeforeShock :
                    Step == EStep::BeforeShock ? EStep::AfterAbilities : EStep::DefenderMovement);
                if (!Session->SubmitAttachedDeath(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !DeathRetired(State) || Requests.Posts != int32(Step))
                { return Finish(TEXT("Expected exactly one free Death Denied decline and no further controls.")); }
                return false;
            }
            if (bDefenderUnit)
            {
                const auto Current = State.AttachedDefenderUnit;
                if (bA || !Current || !OldUnit || Revisions[0] < 0 || Revisions[1] < 0 ||
                    Session->SubmitAttachedUnit(Current) || Session->SubmitAttachedDefenderUnit(OldUnit) ||
                    Session->SubmitAttachedDefenderUnit(MakeShared<FLiveCoreAttachedUnit>(*Current)) || Requests.Posts != 14)
                { return Finish(TEXT("Expected only B's current Be'lakor selection after checking both views.")); }
                DefenderRevisions[0] = Revisions[0];
                DefenderRevisions[1] = Revisions[1];
                BeginStep(EStep::DefenderAction);
                if (!Session->SubmitAttachedDefenderUnit(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !DefenderUnitRetired(State) || Requests.Posts != 15)
                { return Finish(TEXT("Expected exactly one Be'lakor selection and no further controls.")); }
                return false;
            }
            if (bDefenderHold)
            {
                const auto Current = State.AttachedDefenderHold;
                if (bA || !Current || !OldHold || Revisions[0] < 0 || Revisions[1] < 0 ||
                    Session->SubmitAttachedHold(Current) || Session->SubmitAttachedDefenderHold(OldHold) ||
                    Session->SubmitAttachedDefenderHold(MakeShared<FLiveCoreAttachedHold>(*Current)) ||
                    Requests.Posts != 15 || Requests.RequestsSeen != ExpectedRequests)
                { return Finish(TEXT("Expected only B's current Remain Stationary offer after checking both views.")); }
                DefenderHoldRevisions[0] = Revisions[0];
                DefenderHoldRevisions[1] = Revisions[1];
                BeginStep(EStep::DefenderOverwatch);
                if (!Session->SubmitAttachedDefenderHold(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !DefenderHoldRetired(State) ||
                    Requests.Posts != 16 || Requests.RequestsSeen != ExpectedRequests + 1)
                { return Finish(TEXT("Expected one Remain Stationary submission for Be'lakor and no further controls.")); }
                return false;
            }
            if (bDefenderDecline)
            {
                const auto Current = State.AttachedDefenderDecline;
                if (!bA || !Current || !OldDecline || Revisions[0] < 0 || Revisions[1] < 0 ||
                    Session->SubmitAttachedDecline(Current) || Session->SubmitAttachedDefenderDecline(OldDecline) ||
                    Session->SubmitAttachedDefenderDecline(MakeShared<FLiveCoreAttachedDecline>(*Current)) ||
                    Requests.Posts != 16 || Requests.RequestsSeen != ExpectedRequests)
                { return Finish(TEXT("Expected only A's current Fire Overwatch decline after checking both views.")); }
                DefenderDeclineRevisions[0] = Revisions[0];
                DefenderDeclineRevisions[1] = Revisions[1];
                BeginStep(EStep::DefenderShooting);
                if (!Session->SubmitAttachedDefenderDecline(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !DefenderDeclineRetired(State) ||
                    Requests.Posts != 17 || Requests.RequestsSeen != ExpectedRequests + 1)
                { return Finish(TEXT("Expected exactly one free Fire Overwatch decline from A and no further controls.")); }
                return false;
            }
            if (bDefenderEnd)
            {
                const auto Current = State.AttachedDefenderEnd;
                if (bA || !Current || Revisions[0] < 0 || Revisions[1] < 0 ||
                    Session->SubmitAttachedDefenderEnd(MakeShared<FLiveCoreAttachedEnd>(*Current)) ||
                    Requests.Posts != 17 || Requests.RequestsSeen != ExpectedRequests)
                { return Finish(TEXT("Expected only B's current Complete Shooting Phase offer after checking both views.")); }
                DefenderEndRevisions[0] = Revisions[0];
                DefenderEndRevisions[1] = Revisions[1];
                BeginStep(EStep::RoundTwoOrder);
                if (!Session->SubmitAttachedDefenderEnd(Current) || !State.bBusy || !NoControls(State) ||
                    Session->CanBeginPlayerHandoff() || Session->CanRefresh() || !DefenderEndRetired(State) ||
                    Requests.Posts != 18 || Requests.RequestsSeen != ExpectedRequests + 1)
                { return Finish(TEXT("Expected B to complete Shooting exactly once and retire the controls.")); }
                return false;
            }
            if (Step == EStep::RoundTwoMovement)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedSecondCommand495 PASS posts=20 http=200 models=12 units=3 views=2 cp=3,5 first=%s form=%d choice=pass second=%s form2=%d movement_a=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form,
                    SecondEffect() == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), SecondForm()));
                return Finish(nullptr);
            }
            if (Step == EStep::RoundTwoOrder)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedDefenderEnd495 PASS posts=18 http=200 models=12 units=3 views=2 cp=2,3 first=%s form=%d choice=pass round2_b=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::DefenderShooting)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedDefenderDecline495 PASS posts=17 http=200 models=12 units=3 views=2 cp=2,3 first=%s form=%d choice=pass shooting_b=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::DefenderOverwatch)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedDefenderHold495 PASS posts=16 http=200 models=12 units=3 views=2 cp=2,3 first=%s form=%d choice=pass overwatch_a=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::DefenderAction)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedDefenderUnit495 PASS posts=15 http=200 models=12 units=3 views=2 cp=2,3 first=%s form=%d choice=pass action_b=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::DefenderMovement)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedDeath495 PASS posts=14 http=200 models=12 units=3 views=2 cp=2,3 first=%s form=%d choice=pass movement_b=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::DefenderCommand)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedBinding495 PASS posts=11 http=200 models=12 units=3 views=2 cp=2,3 first=%s form=%d choice=pass death_b=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::BindingShadow)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedWarp495 PASS posts=10 http=200 models=12 units=3 views=2 cp=1,2 first=%s form=%d choice=pass binding_b=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::WarpSurge)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedNormal495 PASS posts=9 http=200 models=12 units=3 views=2 cp=1,2 first=%s form=%d choice=pass warp_a=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::ShootingType)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedShooter495 PASS posts=8 http=200 models=12 units=3 views=2 cp=%d,2 first=%s form=%d choice=%s type_a=unanswered"),
                    State.PublicPoints->CommandA, Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"),
                    Form, UsesDraught() ? TEXT("use") : TEXT("pass")));
                return Finish(nullptr);
            }
            if (Step == EStep::Shooter)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedDraught495 PASS posts=7 http=200 models=12 units=3 views=2 cp=%d,2 first=%s form=%d choice=%s shooter_a=unanswered"),
                    State.PublicPoints->CommandA, Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"),
                    Form, UsesDraught() ? TEXT("use") : TEXT("pass")));
                return Finish(nullptr);
            }
            if (Step == EStep::Shooting)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedDecline495 PASS posts=6 http=200 models=12 units=3 views=2 cp=1,2 first=%s form=%d draught_a=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::Overwatch)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedHold495 PASS posts=5 http=200 models=12 units=3 views=2 cp=1,2 first=%s form=%d overwatch_b=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::Action)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedUnit495 PASS posts=4 http=200 models=12 units=3 views=2 cp=1,2 first=%s form=%d action_a=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::Unit)
            {
                Test->AddInfo(FString::Printf(TEXT("AttachedForm495 PASS posts=3 http=200 models=12 units=3 views=2 cp=1,2 first=%s form=%d movement_a=unanswered"),
                    Effect == ELiveCoreAttachedEffect::Commander ? TEXT("Commander") : TEXT("Shadow"), Form));
                return Finish(nullptr);
            }
            if (Step == EStep::Form)
            {
                Test->AddInfo(Effect == ELiveCoreAttachedEffect::Commander
                    ? TEXT("AttachedCommander495 PASS posts=2 http=200 models=12 units=3 views=2 cp=0,1 form_b=unanswered")
                    : TEXT("AttachedShadow495 PASS posts=2 http=200 models=12 units=3 views=2 cp=0,0 form_b=unanswered"));
                return Finish(nullptr);
            }
            Test->AddInfo(Step == EStep::Order
                ? TEXT("AttachedPlace495 PASS posts=1 http=200 models=12 units=3 views=2 sequencing_b=unanswered")
                : TEXT("AttachedView495 PASS posts=0 unplaced=11 views=2"));
            return Finish(nullptr);
        }
        bRefreshed = false;
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !NoControls(State) || !DraughtRetired(State) ||
            !ShooterRetired(State) || !NormalRetired(State) || !WarpRetired(State) || !BindingRetired(State) ||
            !DeathRetired(State) || !DefenderUnitRetired(State) || !DefenderHoldRetired(State) ||
            !DefenderDeclineRetired(State) || !DefenderEndRetired(State) || !CommandRetired(State) || !DraftCleared() ||
            !Exact(State.HandoffTargetPlayerId, bA ? TEXT("player-b") : TEXT("player-a")) ||
            State.bLastCommandHasOutcome || State.bLastCommandAccepted || State.bLastCommandCommitted ||
            State.AcceptedActionCount != 0 || !State.LastOutcomeCode.IsEmpty() || State.PublicPoints ||
            !BoardCleared(State) || !State.SessionId.IsEmpty() ||
            !State.ViewerPlayerId.IsEmpty() || !State.MissionSummary.IsEmpty() || State.SetupPrompt(true, false))
        { return Finish(TEXT("Player handoff did not conceal the previous view.")); }
        Session->ContinuePlayerHandoff();
        return false;
    }

private:
    static bool BoardCleared(const FLiveCoreState& State)
    {
        return !State.bHasPublicArmyRosters && State.Models.IsEmpty() && State.Terrain.IsEmpty() &&
            State.TerrainAreas.IsEmpty() && State.Objectives.IsEmpty();
    }

    // The submitting viewer sees the result first. B chooses the order and
    // form, declines Fire Overwatch, Binding Shadow and Death Denied, then selects and holds Be'lakor.
    // A sees the result of declining Fire Overwatch first. B sees round two first after ending Shooting.
    bool StartsWithA() const
    {
        return Step == EStep::DefenderShooting ||
            (Step != EStep::Form && Step != EStep::Unit && Step != EStep::Shooting && Step < EStep::DefenderCommand);
    }

    ELiveCoreAttachedEffect SecondEffect() const
    {
        return Effect == ELiveCoreAttachedEffect::Commander ? ELiveCoreAttachedEffect::Shadow : ELiveCoreAttachedEffect::Commander;
    }

    int32 SecondForm() const
    {
        return SecondEffect() == ELiveCoreAttachedEffect::Shadow ? 1 : 0; // Pall after Shadow, Wreathed after Commander.
    }

    bool DeathWindow() const
    {
        return Step >= EStep::DefenderCommand && Step <= EStep::AfterAbilities;
    }

    bool UsesDraught() const
    {
        return AfterForm == EAfterForm::Use || AfterForm == EAfterForm::UseShooter;
    }

    void BeginStep(EStep Next)
    {
        Step = Next;
        Visit = 0;
        Revisions[0] = Revisions[1] = -1;
        bRefreshed = false;
        Requests.ReceiptStatus = -1;
        Requests.ReceiptRevision = -1;
    }

    static bool NoOrdinaryControls(const FLiveCoreState& State)
    {
        return !State.ScoutUnitOffer && !State.FixedMovementOffer && !State.FixedShootingOffer &&
            !State.MovementOrder && !State.Overwatch && !State.CurrentDecline() && !State.Counteroffensive &&
            !State.RequiresDeclineReview() && !State.ResolveTargets && !State.OverwatchArmour &&
            !State.Shooting && !State.ShootingDie && !State.ShootingAllocation &&
            !State.WeaponGroups && !State.AttackCount && !State.AttackDice && !State.AttackOutcome &&
            !State.ChargeTarget && !State.ChargeRoll && !State.FightStart && !State.FightStratagem && !State.Melee &&
            !State.OpeningButtonOffer() && State.Options.IsEmpty();
    }

    static bool NoEarlierControls(const FLiveCoreState& State)
    {
        return !State.Deployment && !State.AttachedDeployment && !State.AttachedOrder && !State.AttachedForms &&
            !State.AttachedUnit && !State.AttachedHold && !State.AttachedDecline && !State.AttachedDraught &&
            !State.AttachedNormal && !State.AttachedShooter && !State.AttachedWarp && !State.AttachedBinding &&
            !State.AttachedDeath && NoOrdinaryControls(State);
    }

    static bool NoControls(const FLiveCoreState& State)
    {
        return NoEarlierControls(State) && !State.AttachedDefenderUnit && !State.AttachedDefenderHold &&
            !State.AttachedDefenderDecline && !State.AttachedDefenderEnd && State.RequestId.IsEmpty() && State.RequestType.IsEmpty();
    }

    // Keep each round's last delivery, including the actual buttons used to submit.
    // Reusing catalog IDs in a later round must never reactivate an earlier delivery.
    bool CommandRetired(const FLiveCoreState& State) const
    {
        for (const auto& Old : OrderOffers)
        {
            if (Old && (Old == State.AttachedOrder ||
                Session->SubmitAttachedOrder(Old, ELiveCoreAttachedEffect::Commander) ||
                Session->SubmitAttachedOrder(Old, ELiveCoreAttachedEffect::Shadow))) { return false; }
        }
        for (const auto& Old : FormOffers)
        {
            if (!Old) { continue; }
            if (Old == State.AttachedForms) { return false; }
            for (int32 Index = 0; Index < Old->Choices.Num(); ++Index)
            {
                if (Session->SubmitAttachedForm(Old, Index)) { return false; }
            }
        }
        return Requests.Posts == int32(Step);
    }

    bool RememberRequest(const FLiveCoreState& State)
    {
        // Only the acting viewer publishes a request. Its alias is stable on
        // refresh and handback, and must be distinct from every other step.
        if (State.RequestId.IsEmpty()) { return true; }
        for (const auto& Seen : ActingRequests)
        {
            if (Exact(Seen.Value, State.RequestId) != (Seen.Key == Step)) { return false; }
        }
        ActingRequests.Add(Step, State.RequestId);
        const bool bSecond = Step >= EStep::RoundTwoOrder;
        if (const auto& Current = State.AttachedOrder)
        {
            auto& Old = OrderOffers[bSecond ? 1 : 0];
            if (!Current->CommanderId.EndsWith(bSecond ? TEXT(":round:2") : TEXT(":round:1"), ESearchCase::CaseSensitive) ||
                Current->ShadowId.IsEmpty() || Exact(Current->CommanderId, Current->ShadowId) ||
                (bSecond && (!OrderOffers[0] || !Exact(Current->ShadowId, OrderOffers[0]->ShadowId))) ||
                (Old && (!Exact(Old->CommanderId, Current->CommanderId) || !Exact(Old->ShadowId, Current->ShadowId) ||
                    (bRefreshed && Old->ProjectionVersion == State.ProjectionVersion)))) { return false; }
            Old = Current;
        }
        if (const auto& Current = State.AttachedForms)
        {
            auto& Old = FormOffers[bSecond ? 1 : 0];
            if ((bSecond && !FormOffers[0]) || (Old && bRefreshed && Old->ProjectionVersion == State.ProjectionVersion))
            { return false; }
            for (int32 Index = 0; Index < Current->Choices.Num(); ++Index)
            {
                const FString& Option = Current->Choices[Index].Id;
                if (Option.IsEmpty() || (Old && !Exact(Option, Old->Choices[Index].Id)) ||
                    (bSecond && !Exact(Option, FormOffers[0]->Choices[Index].Id))) { return false; }
            }
            Old = Current;
        }
        return true;
    }

    bool DraughtRetired(const FLiveCoreState& State) const
    {
        return !OldDraught || (OldDraught != State.AttachedDraught &&
            !Session->SubmitAttachedDraught(OldDraught, ELiveCoreDraughtChoice::Pass) &&
            !Session->SubmitAttachedDraught(OldDraught, ELiveCoreDraughtChoice::Use) &&
            Requests.Posts == int32(Step));
    }

    bool ShooterRetired(const FLiveCoreState& State) const
    {
        return !OldShooter || (OldShooter != State.AttachedShooter &&
            !Session->SubmitAttachedShooter(OldShooter) && Requests.Posts == int32(Step));
    }

    bool NormalRetired(const FLiveCoreState& State) const
    {
        return !OldNormal || (OldNormal != State.AttachedNormal &&
            !Session->SubmitAttachedNormal(OldNormal) && Requests.Posts == int32(Step));
    }

    bool WarpRetired(const FLiveCoreState& State) const
    {
        return !OldWarp || (OldWarp != State.AttachedWarp &&
            !Session->SubmitAttachedWarp(OldWarp) && Requests.Posts == int32(Step));
    }

    bool BindingRetired(const FLiveCoreState& State) const
    {
        return !OldBinding || (OldBinding != State.AttachedBinding &&
            !Session->SubmitAttachedBinding(OldBinding) && Requests.Posts == int32(Step));
    }

    bool DeathRetired(const FLiveCoreState& State) const
    {
        for (const auto& Old : DeathOffers)
        {
            if (Old && (Old == State.AttachedDeath || Session->SubmitAttachedDeath(Old) || Requests.Posts != int32(Step)))
            { return false; }
        }
        return true;
    }

    bool DefenderUnitRetired(const FLiveCoreState& State) const
    {
        return !OldDefenderUnit || (OldDefenderUnit != State.AttachedDefenderUnit &&
            !Session->SubmitAttachedDefenderUnit(OldDefenderUnit) && Requests.Posts == int32(Step));
    }

    bool DefenderHoldRetired(const FLiveCoreState& State) const
    {
        return !OldDefenderHold || (OldDefenderHold != State.AttachedDefenderHold &&
            !Session->SubmitAttachedDefenderHold(OldDefenderHold) && Requests.Posts == int32(Step));
    }

    bool DefenderDeclineRetired(const FLiveCoreState& State) const
    {
        return !OldDefenderDecline || (OldDefenderDecline != State.AttachedDefenderDecline &&
            !Session->SubmitAttachedDefenderDecline(OldDefenderDecline) && Requests.Posts == int32(Step));
    }

    bool DefenderEndRetired(const FLiveCoreState& State) const
    {
        return !OldDefenderEnd || (OldDefenderEnd != State.AttachedDefenderEnd &&
            !Session->SubmitAttachedDefenderEnd(OldDefenderEnd) && Requests.Posts == int32(Step));
    }

    bool NewDefenderRequest(const FLiveCoreState& State) const
    {
        for (const auto& Prior : DeathRequests)
        {
            if (Prior.IsEmpty() || Exact(State.RequestId, Prior)) { return false; }
        }
        return !Exact(State.RequestId, DeclineRequestId) && !Exact(State.RequestId, BindingRequestId);
    }

    bool RememberDefenderUnit(const FLiveCoreState& State)
    {
        if (!NewDefenderRequest(State) ||
            (OldDefenderUnit && (!Exact(State.RequestId, DefenderRequestId) ||
                (bRefreshed && OldDefenderUnit->ProjectionVersion == State.ProjectionVersion)))) { return false; }
        DefenderRequestId = State.RequestId;
        OldDefenderUnit = State.AttachedDefenderUnit;
        return true;
    }

    bool RememberDefenderHold(const FLiveCoreState& State)
    {
        if (!OldDefenderUnit || !NewDefenderRequest(State) || Exact(State.RequestId, DefenderRequestId) ||
            !Exact(State.AttachedDefenderHold->UnitId, OldDefenderUnit->UnitId) ||
            (OldDefenderHold && (!Exact(State.RequestId, DefenderHoldRequestId) ||
                (bRefreshed && OldDefenderHold->ProjectionVersion == State.ProjectionVersion)))) { return false; }
        DefenderHoldRequestId = State.RequestId;
        OldDefenderHold = State.AttachedDefenderHold;
        return true;
    }

    bool RememberDefenderDecline(const FLiveCoreState& State)
    {
        const auto& Offer = State.AttachedDefenderDecline;
        if (!OldDefenderHold || !OldDecline || !OldDraught || !OldWarp ||
            !Exact(Offer->UnitId, OldDefenderHold->UnitId) || Exact(State.RequestId, DeclineRequestId) ||
            Exact(State.RequestId, UnitRequestId) || Exact(State.RequestId, HoldRequestId) ||
            Exact(State.RequestId, DraughtRequestId) || Exact(State.RequestId, ShooterRequestId) ||
            Exact(State.RequestId, NormalRequestId) || Exact(State.RequestId, WarpRequestId) ||
            Exact(Offer->WindowId, OldDecline->WindowId) || Exact(Offer->WindowId, OldDraught->WindowId) ||
            Exact(Offer->WindowId, OldWarp->WindowId) ||
            (OldDefenderDecline && (!Exact(State.RequestId, DefenderDeclineRequestId) ||
                !Exact(OldDefenderDecline->WindowId, Offer->WindowId) ||
                (bRefreshed && OldDefenderDecline->ProjectionVersion == Offer->ProjectionVersion)))) { return false; }
        DefenderDeclineRequestId = State.RequestId;
        OldDefenderDecline = Offer;
        return true;
    }

    bool RememberDefenderEnd(const FLiveCoreState& State)
    {
        const auto& Offer = State.AttachedDefenderEnd;
        if (!OldDefenderDecline || !NewDefenderRequest(State) || !Exact(Offer->UnitId, OldDefenderDecline->UnitId) ||
            Exact(State.RequestId, DefenderRequestId) || Exact(State.RequestId, DefenderHoldRequestId) ||
            Exact(State.RequestId, DefenderDeclineRequestId) || Exact(State.RequestId, ShooterRequestId) ||
            (OldDefenderEnd && (!Exact(State.RequestId, DefenderEndRequestId) ||
                (bRefreshed && OldDefenderEnd->ProjectionVersion == Offer->ProjectionVersion)))) { return false; }
        DefenderEndRequestId = State.RequestId;
        OldDefenderEnd = Offer;
        return true;
    }

    bool RememberDeath(const FLiveCoreState& State)
    {
        const auto& Offer = State.AttachedDeath;
        const int32 Index = int32(Step) - int32(EStep::DefenderCommand);
        if (!DeathWindow() || Offer->OfferNumber != Index + 1 || !OldBinding || !OldDecline ||
            Exact(State.RequestId, BindingRequestId) || Exact(State.RequestId, DeclineRequestId) ||
            Exact(Offer->WindowId, OldBinding->WindowId) || Exact(Offer->WindowId, OldDecline->WindowId))
        { return false; }
        for (int32 Prior = 0; Prior < Index; ++Prior)
        {
            if (!DeathOffers[Prior] || Exact(State.RequestId, DeathRequests[Prior]) ||
                Exact(Offer->WindowId, DeathOffers[Prior]->WindowId)) { return false; }
        }
        auto& Old = DeathOffers[Index];
        if (Old && (!Exact(State.RequestId, DeathRequests[Index]) || !Exact(Offer->WindowId, Old->WindowId) ||
            (bRefreshed && Old->ProjectionVersion == Offer->ProjectionVersion))) { return false; }
        DeathRequests[Index] = State.RequestId;
        Old = Offer;
        return true;
    }

    bool DraftCleared() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() &&
            !Draft.Offer && Draft.Poses.IsEmpty() && Draft.Error.IsEmpty();
    }

    static bool FullHealth(const FLiveCoreModel& Model, int32 Expected)
    {
        return Model.Wounds && Model.Wounds->Starting == Expected && Model.Wounds->Remaining == Expected;
    }

    bool SameDefender(const FLiveCoreState& State)
    {
        const auto* Model = State.Models.FindByPredicate([](const FLiveCoreModel& Item)
        { return Exact(Item.OwnerPlayerId, TEXT("player-b")); });
        if (!Model || Model->Id.IsEmpty() || Model->PlacedUnitId.IsEmpty() || Model->Rectangle || Model->Ellipse ||
            (Step >= EStep::DefenderAction && !FullHealth(*Model, 20)) ||
            !Model->PositionInches.Equals(FVector(40.8, 2.4, 0), 1.e-9) || Model->FacingDegrees != 0.0 ||
            !FMath::IsNearlyEqual(Model->RadiusInches, 50.0 / 25.4, 1.e-9)) { return false; }
        if (DefenderId.IsEmpty()) { DefenderId = Model->Id; DefenderUnit = Model->PlacedUnitId; }
        return Exact(Model->Id, DefenderId) && Exact(Model->PlacedUnitId, DefenderUnit);
    }

    static bool Editor(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment || !State.Deployment ||
            State.AttachedNormal || State.AttachedShooter || State.AttachedDraught || State.AttachedDecline || State.AttachedHold || State.AttachedUnit ||
            State.AttachedForms || State.AttachedOrder || State.AttachedWarp || State.AttachedBinding || State.AttachedDeath ||
            State.AttachedDefenderUnit || State.AttachedDefenderHold || State.AttachedDefenderDecline || State.AttachedDefenderEnd ||
            !State.AttachedDeployment || State.AttachedDeployment->LeaderCount != 1 ||
            State.AttachedDeployment->BodyguardCount != 10 || !Exact(State.RequestType, TEXT("submit_deployment_placement")))
        { return false; }
        const auto& Offer = *State.Deployment;
        if (!Offer.IsAttachedDeployment() || !Offer.HasPlacementContext() || Offer.Members.Num() != 11 ||
            Offer.AttachedDelivery->ProjectionVersion != State.ProjectionVersion || Offer.Revision != State.ProjectionRevision ||
            !Exact(State.RequestId, Offer.RequestId) || !Exact(State.ViewerPlayerId, Offer.PlayerId)) { return false; }
        for (int32 Index = 0; Index < 10; ++Index)
        {
            const auto& Guard = Offer.Members[Index];
            if (Guard.Ellipse || !FMath::IsNearlyEqual(Guard.RadiusInches, 25.0 / 25.4 / 2, 1.e-9) ||
                !Exact(Guard.PhysicalUnitId, Offer.Members[0].PhysicalUnitId)) { return false; }
        }
        const auto& Leader = Offer.Members.Last();
        return !Exact(Leader.PhysicalUnitId, Offer.Members[0].PhysicalUnitId) && Leader.Ellipse &&
            FMath::IsNearlyEqual(Leader.Ellipse->LengthInches, 60.0 / 25.4, 1.e-9) &&
            FMath::IsNearlyEqual(Leader.Ellipse->WidthInches, 35.5 / 25.4, 1.e-9);
    }

    static TArray<FDeploymentRow> Inputs(const FLiveCoreDeploymentRequest& Offer)
    {
        const TCHAR* X[] = {TEXT("27"), TEXT("28.1"), TEXT("29.2"), TEXT("30.3"), TEXT("31.4")};
        TArray<FDeploymentRow> Rows;
        for (int32 Index = 0; Index < 10; ++Index)
        {
            Rows.Add(FDeploymentRow{Offer.Members[Index].ModelId, X[Index % 5], Index < 5 ? TEXT("55") : TEXT("56.06"), TEXT("0")});
        }
        Rows.Add(FDeploymentRow{Offer.Members.Last().ModelId, TEXT("25"), TEXT("55"), TEXT("0")});
        return Rows;
    }

    bool Confirm(const FLiveCoreState& State)
    {
        const auto& Current = *State.Deployment;
        auto Rows = Inputs(Current);
        Warhammer::LiveCore::FDeploymentAim Aim;
        Rows.Last().X.Reset();
        if (!Aim.Arm(State, 10) || !Aim.Apply(State, FVector2D(25, 55), Rows) ||
            !Draft.Review(Current, MoveTemp(Rows)) || Draft.Poses.Num() != 11)
        { return Finish(TEXT("Could not pick the Leader's position and review all eleven poses.")); }
        Draft.Edit();
        if (!Draft.Review(Current, Draft.Rows) || !Draft.Offer || !Draft.Offer->Matches(Current) ||
            Draft.Poses.Num() != 11 || Requests.Posts != 0)
        { return Finish(TEXT("Review and edit must preserve the input without sending a command.")); }
        for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
        {
            const auto& Pose = Draft.Poses[Index];
            const FVector2D Expected = Index == 10 ? FVector2D(25, 55) :
                FVector2D(27.0 + 1.1 * (Index % 5), Index < 5 ? 55.0 : 56.06);
            if (!Exact(Pose.ModelId, Current.Members[Index].ModelId) || !Pose.PositionInches.Equals(Expected, 1.e-9) ||
                Pose.FacingDegrees != 0.0 || !Pose.Waypoints.IsEmpty())
            { return Finish(TEXT("An edited pose differs from the requested two rows and Leader.")); }
        }
        const auto Offer = *Draft.Offer;
        AttachedUnitId = Offer.UnitId;
        Members = Offer.Members;
        Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        BeginStep(EStep::Order);
        if (!Session->SubmitDeployment(Offer, Poses) || Requests.Posts != 1 || !State.bBusy ||
            !NoControls(State) || !DraftCleared())
        { return Finish(TEXT("Placement did not dispatch once and retire the review.")); }
        return false;
    }

    template <typename TOffer>
    static bool FreeDecline(const FLiveCoreState& State, const TSharedPtr<const TOffer>& Offer)
    {
        return Offer && State.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive) &&
            !State.Deployment && !State.AttachedDeployment && !State.AttachedOrder && !State.AttachedForms &&
            !State.AttachedUnit && !State.AttachedHold && !State.AttachedDecline && !State.AttachedDraught &&
            !State.AttachedShooter && !State.AttachedNormal &&
            Offer->ProjectionVersion == State.ProjectionVersion && State.SessionRevision == State.ProjectionRevision &&
            Offer->WindowId.StartsWith(TEXT("view-window-"), ESearchCase::CaseSensitive) &&
            Exact(Offer->PassId, TEXT("decline_stratagem_window")) && Exact(State.RequestType, TEXT("use_stratagem"));
    }

    bool Controls(const FLiveCoreState& State, bool bA) const
    {
        const bool bActorA = Step == EStep::Unit || Step == EStep::Action || Step == EStep::Shooting || Step == EStep::Shooter;
        if (Step == EStep::RoundTwoMovement) { return NoControls(State); }
        if (Step == EStep::DefenderShooting)
        {
            if (bA) { return NoControls(State); }
            const auto& Offer = State.AttachedDefenderEnd;
            return Offer && NoEarlierControls(State) && !State.AttachedDefenderUnit && !State.AttachedDefenderHold &&
                !State.AttachedDefenderDecline && Offer->ProjectionVersion == State.ProjectionVersion &&
                Exact(Offer->UnitId, DefenderUnit) && Exact(Offer->UnitId, TEXT("army-beta:belakor")) &&
                Exact(Offer->OptionId, TEXT("complete_shooting_phase")) && Exact(State.RequestType, TEXT("select_shooting_unit")) &&
                State.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive);
        }
        if (State.AttachedDefenderEnd) { return false; }
        if (Step == EStep::DefenderOverwatch)
        {
            if (!bA) { return NoControls(State); }
            const auto& Offer = State.AttachedDefenderDecline;
            return Offer && NoEarlierControls(State) && !State.AttachedDefenderUnit && !State.AttachedDefenderHold &&
                Offer->ProjectionVersion == State.ProjectionVersion && Exact(Offer->UnitId, DefenderUnit) &&
                Offer->WindowId.StartsWith(TEXT("view-window-"), ESearchCase::CaseSensitive) &&
                Exact(State.RequestType, TEXT("submit_stratagem_target_proposal")) &&
                State.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive);
        }
        if (State.AttachedDefenderDecline) { return false; }
        if (Step == EStep::DefenderAction)
        {
            if (bA) { return NoControls(State); }
            const auto& Offer = State.AttachedDefenderHold;
            return Offer && NoEarlierControls(State) && !State.AttachedDefenderUnit &&
                Offer->ProjectionVersion == State.ProjectionVersion && Exact(Offer->UnitId, DefenderUnit) &&
                Exact(Offer->OptionId, TEXT("remain_stationary")) && Exact(State.RequestType, TEXT("select_movement_action")) &&
                State.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive);
        }
        if (State.AttachedDefenderHold) { return false; }
        if (Step == EStep::DefenderMovement)
        {
            if (bA) { return NoControls(State); }
            const auto& Offer = State.AttachedDefenderUnit;
            return Offer && NoEarlierControls(State) &&
                Offer->ProjectionVersion == State.ProjectionVersion && Exact(Offer->UnitId, DefenderUnit) &&
                Exact(Offer->UnitId, TEXT("army-beta:belakor")) && Exact(State.RequestType, TEXT("select_movement_unit")) &&
                State.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive);
        }
        if (State.AttachedDefenderUnit) { return false; }
        if (DeathWindow())
        {
            return bA ? NoControls(State) : !State.AttachedWarp && !State.AttachedBinding && FreeDecline(State, State.AttachedDeath);
        }
        if (State.AttachedDeath) { return false; }
        if (Step == EStep::BindingShadow)
        {
            return bA ? NoControls(State) : !State.AttachedWarp && FreeDecline(State, State.AttachedBinding);
        }
        if (State.AttachedBinding) { return false; }
        if (Step == EStep::WarpSurge)
        {
            return bA ? FreeDecline(State, State.AttachedWarp) : NoControls(State);
        }
        if (State.AttachedWarp) { return false; }
        if (Step == EStep::ShootingType && bA && !UsesDraught())
        {
            const auto& Offer = State.AttachedNormal;
            return Offer && !State.RequestId.IsEmpty() && !State.Deployment && !State.AttachedDeployment &&
                !State.AttachedOrder && !State.AttachedForms && !State.AttachedUnit && !State.AttachedHold &&
                !State.AttachedDecline && !State.AttachedDraught && !State.AttachedShooter &&
                Offer->ProjectionVersion == State.ProjectionVersion && Exact(Offer->UnitId, AttachedUnitId) &&
                Exact(Offer->OptionId, TEXT("normal")) && Exact(State.RequestType, TEXT("select_shooting_type"));
        }
        if (State.AttachedNormal) { return false; }
        if (Step == EStep::ShootingType || bA != bActorA) { return NoControls(State); }
        if (State.Deployment || State.AttachedDeployment || State.RequestId.IsEmpty()) { return false; }
        if (Step == EStep::Shooter)
        {
            const auto& Shooter = State.AttachedShooter;
            return !State.AttachedOrder && !State.AttachedForms && !State.AttachedUnit && !State.AttachedHold &&
                !State.AttachedDecline && !State.AttachedDraught && Shooter &&
                Shooter->ProjectionVersion == State.ProjectionVersion && Exact(Shooter->UnitId, AttachedUnitId) &&
                Exact(State.RequestType, TEXT("select_shooting_unit"));
        }
        if (State.AttachedShooter) { return false; }
        if (Step == EStep::Shooting)
        {
            const auto& Offer = State.AttachedDraught;
            return !State.AttachedOrder && !State.AttachedForms && !State.AttachedUnit && !State.AttachedHold &&
                !State.AttachedDecline && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
                Exact(Offer->UnitId, AttachedUnitId) && Offer->WindowId.StartsWith(TEXT("view-window-"), ESearchCase::CaseSensitive) &&
                Exact(Offer->PassId, TEXT("decline_stratagem_window")) &&
                Exact(Offer->UseId, TEXT("use-stratagem:000008437004:target:") + AttachedUnitId) &&
                Exact(State.RequestType, TEXT("use_stratagem"));
        }
        if (State.AttachedDraught) { return false; }
        if (Step == EStep::Overwatch)
        {
            const auto& Decline = State.AttachedDecline;
            return !State.AttachedOrder && !State.AttachedForms && !State.AttachedUnit && !State.AttachedHold &&
                Decline && Decline->ProjectionVersion == State.ProjectionVersion && Exact(Decline->UnitId, AttachedUnitId) &&
                Decline->WindowId.StartsWith(TEXT("view-window-"), ESearchCase::CaseSensitive) &&
                Exact(State.RequestType, TEXT("submit_stratagem_target_proposal"));
        }
        if (State.AttachedDecline) { return false; }
        if (Step == EStep::Action)
        {
            const auto& Hold = State.AttachedHold;
            return !State.AttachedOrder && !State.AttachedForms && !State.AttachedUnit && Hold &&
                Hold->ProjectionVersion == State.ProjectionVersion && Exact(Hold->UnitId, AttachedUnitId) &&
                Exact(Hold->OptionId, TEXT("remain_stationary")) && Exact(State.RequestType, TEXT("select_movement_action"));
        }
        if (State.AttachedHold) { return false; }
        if (Step == EStep::Unit)
        {
            return !State.AttachedOrder && !State.AttachedForms && State.AttachedUnit &&
                State.AttachedUnit->ProjectionVersion == State.ProjectionVersion && !AttachedUnitId.IsEmpty() &&
                Exact(State.AttachedUnit->UnitId, AttachedUnitId) && Exact(State.RequestType, TEXT("select_movement_unit"));
        }
        if (State.AttachedUnit) { return false; }
        if (!State.RequestId.StartsWith(TEXT("view-request-"), ESearchCase::CaseSensitive)) { return false; }
        if (Step == EStep::Order || Step == EStep::RoundTwoOrder)
        {
            return !State.AttachedForms && State.AttachedOrder && State.AttachedOrder->ProjectionVersion == State.ProjectionVersion &&
                Exact(State.RequestType, TEXT("resolve_sequencing_order"));
        }
        if (Step != EStep::Form && Step != EStep::RoundTwoForm) { return false; }
        const auto& Offer = State.AttachedForms;
        return !State.AttachedOrder && Offer && Offer->ProjectionVersion == State.ProjectionVersion &&
            Exact(State.RequestType, TEXT("select_faction_rule_battle_round_option")) &&
            Offer->Choices.Num() == 3 && Exact(Offer->Choices[0].Label, TEXT("Wreathed in Shadows (Aura, Psychic)")) &&
            Exact(Offer->Choices[1].Label, TEXT("Pall of Despair (Aura, Psychic)")) &&
            Exact(Offer->Choices[2].Label, TEXT("Shadow Lord (Aura, Psychic)"));
    }

    bool ExpectedPrompt(const FLiveCoreState& State) const
    {
        using Presentation = ELiveCoreDecisionPresentation;
        const auto Prompt = State.SetupPrompt(true, false);
        if (!Prompt || !Prompt->Detail || !*Prompt->Detail) { return false; }
        const FString Detail(Prompt->Detail);
        switch (Step)
        {
        case EStep::Order:
            return State.DecisionPresentation == Presentation::AttachedPlaced &&
                Detail.Contains(TEXT("Player B")) && Detail.Contains(TEXT("Command"));
        case EStep::Form:
            return State.DecisionPresentation == Presentation::AttachedForm &&
                Detail.Contains(TEXT("Player B")) && Detail.Contains(TEXT("Shadow Form"));
        case EStep::Unit:
            return State.DecisionPresentation == Presentation::AttachedMovement &&
                Detail.Contains(TEXT("Player A")) && Detail.Contains(TEXT("Leader"));
        case EStep::Action:
            return State.DecisionPresentation == Presentation::AttachedAction;
        case EStep::Shooter:
            return State.DecisionPresentation == Presentation::AttachedShootingUnit && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Shooting")) && Detail.Contains(TEXT("Player A")) && Detail.Contains(TEXT("attached unit"));
        case EStep::ShootingType:
            return State.DecisionPresentation == Presentation::AttachedShootingType && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Shooting")) && Detail.Contains(TEXT("Player A")) && Detail.Contains(TEXT("Normal Shooting")) &&
                Detail.Contains(TEXT("HTTP 409")) == UsesDraught();
        case EStep::WarpSurge:
            return State.DecisionPresentation == Presentation::AttachedWarpSurge && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Warp Surge")) && Detail.Contains(TEXT("without attacks"));
        case EStep::BindingShadow:
            return State.DecisionPresentation == Presentation::AttachedBindingShadow && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Binding Shadow")) && Detail.Contains(TEXT("Warp Surge"));
        case EStep::DefenderCommand:
            return State.DecisionPresentation == Presentation::AttachedDefenderCommand && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Death Denied")) && Detail.Contains(TEXT("Binding Shadow"));
        case EStep::BeforeShock:
            return State.DecisionPresentation == Presentation::AttachedBeforeShock && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Death Denied")) && Detail.Contains(TEXT("Battle-shock"));
        case EStep::AfterAbilities:
            return State.DecisionPresentation == Presentation::AttachedAfterAbilities && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Death Denied")) && Detail.Contains(TEXT("abilities"));
        case EStep::DefenderMovement:
            return State.DecisionPresentation == Presentation::AttachedDefenderMovement && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Select a unit to move")) && Detail.Contains(TEXT("Be'lakor"));
        case EStep::DefenderAction:
            return State.DecisionPresentation == Presentation::AttachedDefenderAction && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Choose a movement action")) && Detail.Contains(TEXT("Be'lakor")) &&
                Detail.Contains(TEXT("Advance - Take To Skies")) && Detail.Contains(TEXT("Normal Move - Take To Skies")) &&
                Detail.Contains(TEXT("Remain Stationary"));
        case EStep::DefenderOverwatch:
            return State.DecisionPresentation == Presentation::AttachedDefenderOverwatch && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Fire Overwatch")) && Detail.Contains(TEXT("Be'lakor")) &&
                Detail.Contains(TEXT("remained stationary")) && Detail.Contains(TEXT("Player A"));
        case EStep::DefenderShooting:
            return State.DecisionPresentation == Presentation::AttachedDefenderShooting && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Shooting unit selection")) && Detail.Contains(TEXT("Player B")) &&
                Detail.Contains(TEXT("Be'lakor")) && Detail.Contains(TEXT("Complete Shooting Phase"));
        case EStep::RoundTwoOrder:
            return State.DecisionPresentation == Presentation::AttachedRoundTwoOrder && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Round 2 effect order")) && Detail.Contains(TEXT("Player B")) &&
                Detail.Contains(TEXT("Player A's turn")) &&
                Detail.Contains(TEXT("Strategic Commander")) && Detail.Contains(TEXT("Shadow Form")) &&
                !Detail.Contains(TEXT("read-only"));
        case EStep::RoundTwoForm:
            return State.DecisionPresentation == Presentation::AttachedRoundTwoForm && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Round 2 Shadow Form")) && Detail.Contains(TEXT("Player B")) &&
                Detail.Contains(TEXT("Player A's turn")) &&
                Detail.Contains(TEXT("Shadow Form")) && !Detail.Contains(TEXT("read-only"));
        case EStep::RoundTwoMovement:
            return State.DecisionPresentation == Presentation::AttachedRoundTwoMovement && Prompt->Title &&
                Exact(Prompt->Title, TEXT("Round 2 Movement")) && Detail.Contains(TEXT("Player A")) &&
                Detail.Contains(TEXT("Leader")) && Detail.Contains(TEXT("Bodyguards")) && Detail.Contains(TEXT("read-only"));
        case EStep::Overwatch:
        case EStep::Shooting:
        {
            const FString PromptText = Prompt->Title ? FString(Prompt->Title) + TEXT(" ") + Detail : Detail;
            if (Step == EStep::Shooting)
            {
                return State.DecisionPresentation == Presentation::AttachedShootingWindow &&
                    PromptText.Contains(TEXT("Player A")) && PromptText.Contains(TEXT("Draught of Terror"));
            }
            return State.DecisionPresentation == Presentation::AttachedOverwatch &&
                PromptText.Contains(TEXT("Player B")) && PromptText.Contains(TEXT("Fire Overwatch"));
        }
        default:
            return false;
        }
    }

    bool Placed(const FLiveCoreState& State, bool bA) const
    {
        const bool bAfterCommand = Step >= EStep::Unit;
        const bool bDefenderGains = Step >= EStep::DefenderCommand;
        const bool bSecondCommand = Step == EStep::RoundTwoOrder || Step == EStep::RoundTwoForm;
        const bool bSecondCommander = Step == EStep::RoundTwoForm && SecondEffect() == ELiveCoreAttachedEffect::Commander;
        const int32 ExpectedA = Step == EStep::RoundTwoMovement ? 3 : bDefenderGains ? 2 :
            bAfterCommand && !(Step >= EStep::Shooter && UsesDraught()) ? 1 : 0;
        const int32 ExpectedB = Step == EStep::RoundTwoMovement ? 5 : bSecondCommander ? 4 :
            bDefenderGains ? 3 : bAfterCommand ? 2 :
            Step == EStep::Form && Effect == ELiveCoreAttachedEffect::Commander ? 1 : 0;
        const TCHAR* Phase = Step == EStep::RoundTwoMovement ? TEXT("battle / movement") :
            bSecondCommand ? TEXT("battle / command") :
            Step == EStep::DefenderShooting ? TEXT("battle / shooting") :
            Step >= EStep::DefenderMovement ? TEXT("battle / movement") :
            bDefenderGains ? TEXT("battle / command") : Step == EStep::BindingShadow ? TEXT("battle / fight") :
            Step == EStep::WarpSurge ? TEXT("battle / charge") : Step >= EStep::Shooting ? TEXT("battle / shooting") :
            bAfterCommand ? TEXT("battle / movement") : TEXT("battle / command");
        if (State.SessionRevision != State.ProjectionRevision ||
            !State.PublicPoints || !Exact(State.PublicPoints->ViewerPlayerId, State.ViewerPlayerId) ||
            !Exact(State.PublicPoints->SessionId, Id) || State.PublicPoints->Revision != State.ProjectionRevision ||
            State.PublicPoints->ProjectionVersion != State.ProjectionVersion ||
            State.PublicPoints->CommandA != ExpectedA || State.PublicPoints->CommandB != ExpectedB ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 ||
            !ExpectedPrompt(State) || !Controls(State, bA) ||
            !Exact(State.Phase, Phase) ||
            State.Models.Num() != 12 || State.UnplacedModelCount != 0 ||
            Warhammer::LiveCore::PlacedUnitRows(State).Num() != 3) { return false; }
        for (int32 Index = 0; Index < Poses.Num(); ++Index)
        {
            const auto& Pose = Poses[Index];
            const auto& Member = Members[Index];
            const auto* Model = State.Models.FindByPredicate([&Pose](const FLiveCoreModel& Item)
            { return Exact(Item.Id, Pose.ModelId); });
            if (!Model || !Exact(Model->OwnerPlayerId, TEXT("player-a")) || !Exact(Model->PlacedUnitId, Member.PhysicalUnitId) ||
                (Step >= EStep::DefenderAction && !FullHealth(*Model, Index == 10 ? 3 : 1)) ||
                !Model->PositionInches.Equals(FVector(Pose.PositionInches, 0), 1.e-9) || Model->FacingDegrees != Pose.FacingDegrees ||
                Model->Rectangle || !(Model->Ellipse == Member.Ellipse) ||
                !FMath::IsNearlyEqual(Model->RadiusInches, Member.RadiusInches, 1.e-9)) { return false; }
        }
        return true;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->OnChanged.Unbind();
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    bool bPlace;
    ELiveCoreAttachedEffect Effect;
    int32 Form;
    EAfterForm AfterForm;
    EStep Step = EStep::Deployment;
    FString AttachedUnitId, UnitRequestId, HoldRequestId, DeclineRequestId, DraughtRequestId, ShooterRequestId, NormalRequestId;
    TSharedPtr<const FLiveCoreAttachedUnit> OldUnit;
    TSharedPtr<const FLiveCoreAttachedHold> OldHold;
    TSharedPtr<const FLiveCoreAttachedDecline> OldDecline;
    TSharedPtr<const FLiveCoreAttachedDraught> OldDraught;
    TSharedPtr<const FLiveCoreAttachedShooter> OldShooter;
    TMap<EStep, FString> ActingRequests;
    TSharedPtr<const FLiveCoreAttachedOrder> OrderOffers[2];
    TSharedPtr<const FLiveCoreAttachedForms> FormOffers[2];
    int64 CommandRevisions[2] = {-1, -1};
    FLiveCoreSnap494TestAccess Requests;
    int32 ExpectedRequests = 0;
    FDeploymentDraft Draft;
    FString DefenderId, DefenderUnit;
    TArray<FLiveCoreDeploymentMember> Members;
    TArray<FLiveCoreDeploymentPose> Poses;
    TSharedPtr<FLiveCoreSession> Session;
    int64 DeclineRevision = -1;
    int64 DraughtRevision = -1;
    int64 ShooterRevision = -1;
    int64 NormalRevision = -1;
    TSharedPtr<const FLiveCoreAttachedNormal> OldNormal;
    FString WarpRequestId;
    TSharedPtr<const FLiveCoreAttachedWarp> OldWarp;
    int64 WarpRevisions[2] = {-1, -1};
    FString BindingRequestId;
    TSharedPtr<const FLiveCoreAttachedBinding> OldBinding;
    int64 BindingRevisions[2] = {-1, -1};
    FString DeathRequests[3];
    TSharedPtr<const FLiveCoreAttachedDeath> DeathOffers[3];
    int64 DeathRevisions[2] = {-1, -1};
    FString DefenderRequestId;
    TSharedPtr<const FLiveCoreAttachedUnit> OldDefenderUnit;
    int64 DefenderRevisions[2] = {-1, -1};
    FString DefenderHoldRequestId;
    TSharedPtr<const FLiveCoreAttachedHold> OldDefenderHold;
    int64 DefenderHoldRevisions[2] = {-1, -1};
    FString DefenderDeclineRequestId;
    TSharedPtr<const FLiveCoreAttachedDecline> OldDefenderDecline;
    int64 DefenderDeclineRevisions[2] = {-1, -1};
    FString DefenderEndRequestId;
    TSharedPtr<const FLiveCoreAttachedEnd> OldDefenderEnd;
    int64 DefenderEndRevisions[2] = {-1, -1};
    int64 Revisions[2] = {-1, -1};
    int32 Visit = 0;
    bool bRefreshed = false;
};

bool Run(FAutomationTestBase& Test, bool bPlace, ELiveCoreAttachedEffect Effect = ELiveCoreAttachedEffect::None,
    int32 Form = INDEX_NONE, EAfterForm AfterForm = EAfterForm::Inspect)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_ATTACHED495_SESSION"));
    const FString Prefix = TEXT("session-attached495-");
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core495 ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL")).Equals(Endpoint, ESearchCase::CaseSensitive) ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !Algo::AllOf(Id.Mid(Prefix.Len()), [](TCHAR C) { return FChar::IsHexDigit(C); }))
    { Test.AddError(TEXT("Use a dedicated local attached deployment game on Core 49.5.0.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FAttachedSessionCheck(&Test, Id, bPlace, Effect, Form, AfterForm));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedView495Test,
    "Warhammer.LiveCore.Setup.AttachedView495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedView495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedPlace495Test,
    "Warhammer.LiveCore.Setup.AttachedPlace495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedPlace495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommander495Test,
    "Warhammer.LiveCore.Setup.AttachedCommander495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommander495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadow495Test,
    "Warhammer.LiveCore.Setup.AttachedShadow495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadow495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathed495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathed495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathed495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderPall495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderPall495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderPall495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderLord495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderLord495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderLord495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 2);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowWreathed495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowWreathed495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowWreathed495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowPall495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowPall495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowPall495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLord495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLord495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLord495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedUnit495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedUnit495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedUnit495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::SelectUnit);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordUnit495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordUnit495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordUnit495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::SelectUnit);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedHold495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedHold495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedHold495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::Hold);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordHold495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordHold495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordHold495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::Hold);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedDecline495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedDecline495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedDecline495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::Decline);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordDecline495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordDecline495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordDecline495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::Decline);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedPass495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedPass495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedPass495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::Pass);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordUse495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordUse495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordUse495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::Use);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedPassShooter495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedPassShooter495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedPassShooter495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::PassShooter);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordUseShooter495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordUseShooter495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordUseShooter495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::UseShooter);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedPassNormal495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedPassNormal495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedPassNormal495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::PassNormal);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordPassNormal495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordPassNormal495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordPassNormal495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::PassNormal);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedPassWarp495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedPassWarp495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedPassWarp495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::PassWarp);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordPassWarp495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordPassWarp495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordPassWarp495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::PassWarp);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedPassBinding495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedPassBinding495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedPassBinding495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::PassBinding);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordPassBinding495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordPassBinding495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordPassBinding495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::PassBinding);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedPassDeath495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedPassDeath495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedPassDeath495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::PassDeath);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordPassDeath495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordPassDeath495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordPassDeath495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::PassDeath);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedDefenderUnit495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedDefenderUnit495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedDefenderUnit495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::DefenderUnit);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordDefenderUnit495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordDefenderUnit495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordDefenderUnit495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::DefenderUnit);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedDefenderHold495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedDefenderHold495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedDefenderHold495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::DefenderHold);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordDefenderHold495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordDefenderHold495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordDefenderHold495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::DefenderHold);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedDefenderDecline495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedDefenderDecline495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedDefenderDecline495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::DefenderDecline);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordDefenderDecline495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordDefenderDecline495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordDefenderDecline495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::DefenderDecline);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedDefenderEnd495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedDefenderEnd495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedDefenderEnd495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::DefenderEnd);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordDefenderEnd495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordDefenderEnd495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordDefenderEnd495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::DefenderEnd);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedCommanderWreathedSecondCommand495Test,
    "Warhammer.LiveCore.Setup.AttachedCommanderWreathedSecondCommand495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedCommanderWreathedSecondCommand495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Commander, 0,
        AttachedDeploymentIntegration::EAfterForm::SecondCommand);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedShadowLordSecondCommand495Test,
    "Warhammer.LiveCore.Setup.AttachedShadowLordSecondCommand495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedShadowLordSecondCommand495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true, ELiveCoreAttachedEffect::Shadow, 2,
        AttachedDeploymentIntegration::EAfterForm::SecondCommand);
}
#endif
