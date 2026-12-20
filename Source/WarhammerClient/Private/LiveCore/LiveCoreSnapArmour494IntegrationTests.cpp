#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
class FArmourInspection final : public IAutomationLatentCommand
{
public:
    FArmourInspection(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 140.0) { return Finish(TEXT("Armour inspection timed out.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB;
        if (!Requests.Current(State, Id, bA, false) || !Exact(State.Phase, TEXT("battle / movement")) ||
            !Exact(State.RequestType, TEXT("use_stratagem")) || State.WeaponGroups || State.Shooting ||
            State.AttackCount || State.AttackDice || State.SaveRoll || State.WoundRoll || State.HitRoll || State.Overwatch)
        { return Finish(TEXT("Expected the current paid reaction without a player command or unrelated controls.")); }
        if (!bA)
        {
            if (State.OverwatchArmour || State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("Player B must wait without A's die or options.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        if (!State.OverwatchArmour || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2)
        { return Finish(TEXT("Expected A's Overwatch armour save with two choices.")); }
        const auto& Offer = State.OverwatchArmour.GetValue();
        if (Offer.Die < 1 || Offer.Die > 6 || Offer.Cost != 1 || !Exact(Offer.TargetId, TEXT("army-alpha:scout-redeploy-unit")) ||
            Offer.DeclineId.IsEmpty() || Offer.RerollId.IsEmpty() || Exact(Offer.DeclineId, Offer.RerollId))
        { return Finish(TEXT("Incorrect armour roll, cost, unit or offered identifiers.")); }
        for (const auto& Option : State.Options)
        {
            if (!Option.bAvailable || (!Exact(Option.Id, Offer.DeclineId) && !Exact(Option.Id, Offer.RerollId)))
            { return Finish(TEXT("Expected only the current decline and Command Re-roll options.")); }
        }
        if (Step == EStep::OpenA)
        {
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Face = Offer.Die;
            Decline = Offer.DeclineId;
            Reroll = Offer.RerollId;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || State.OverwatchArmour || !ClearedOffer(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the previous offer or sent a command.")); }
            return false;
        }
        if (Revision != State.ProjectionRevision || !Exact(Request, State.RequestId) || Face != Offer.Die ||
            !Exact(Decline, Offer.DeclineId) || !Exact(Reroll, Offer.RerollId))
        { return Finish(TEXT("Inspection changed the original save decision.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("Expected a fresh projection.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }
        Test->AddInfo(FString::Printf(TEXT("Armour die %d stayed unchanged across refresh and private handoff."), Face));
        return Finish(nullptr);
    }

private:
    enum class EStep { OpenA, RefreshA, WaitB, ReturnA };

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.OverwatchArmour || Requests.Posts)
        { return Finish(TEXT("Private handoff retained a save offer or sent a command.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FString Request, Decline, Reroll;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 Face = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArmourInspectionRealTest,
    "Warhammer.LiveCore.Shooting.OverwatchArmour494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreArmourInspectionRealTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ArmourGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FArmourInspection(this, Id));
    return true;
}
#endif
