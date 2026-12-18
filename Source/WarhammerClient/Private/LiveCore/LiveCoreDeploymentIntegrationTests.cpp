#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
// Explicit opt-in only. prepare_p3c_session.py creates a disposable game on
// this dedicated host. No session identifiers or response bodies in reports.
class FDeploymentSessionCheck final : public IAutomationLatentCommand
{
public:
    FDeploymentSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        auto End = [this](const TCHAR* Error)
        {
            if (Error) { Test->AddError(Error); }
            Session->Shutdown();
            return true;
        };
        if (FPlatformTime::Seconds() - Started > 150.0) { return End(TEXT("Timed out. Do not retry this game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        switch (Step++)
        {
        case 0:
        {
            const FString Choice = TEXT("deploy:army-alpha:strategic-reserve-unit");
            if (!State.Error.IsEmpty() || State.Models.Num() != 5 || State.UnplacedModelCount != 9 ||
                !State.Options.ContainsByPredicate([&](const FLiveCoreOption& Item)
                    { return Item.bAvailable && Item.Id.Equals(Choice, ESearchCase::CaseSensitive); }))
            { return End(TEXT("Expected fresh five-scout fixture with the single-model option.")); }
            Session->SelectOfferedOption(Choice);
            return false;
        }
        case 1:
            if (State.AcceptedActionCount != 1 || !State.Deployment.IsSet() || State.Deployment->Members.Num() != 1 ||
                !State.Options.IsEmpty())
            { return End(TEXT("Expected a player-owned single-model deployment.")); }
            Offer = State.Deployment.GetValue();
            if (!Session->SubmitDeployment(Offer, {FLiveCoreDeploymentPose{Offer.Members[0].ModelId, FVector2D(20, 10), 0}}))
            { return End(TEXT("Initial submission did not start.")); }
            return false;
        case 2:
            if (!State.bUnknown || !State.bCanReconcile || State.LastHttpStatus != 422 ||
                State.LastOutcomeCode != TEXT("proposal_invalid") || State.Deployment.IsSet() ||
                State.bLastCommandHasOutcome || State.AcceptedActionCount != 1)
            { return End(TEXT("Expected an unbound 422 with controls locked.")); }
            Session->ReconcileUnknown();
            return false;
        case 3:
            if (State.bUnknown || !State.Deployment.IsSet() || !State.Deployment->Matches(Offer) ||
                State.bLastCommandHasOutcome || State.AcceptedActionCount != 1 || !State.Error.Contains(TEXT("422")) ||
                State.Models.Num() != 5 || State.UnplacedModelCount != 9)
            { return End(TEXT("Expected unchanged verified offer and retained HTTP diagnostic.")); }
            if (!Session->SubmitDeployment(Offer, {FLiveCoreDeploymentPose{Offer.Members[0].ModelId, FVector2D(7, 57), 0}}))
            { return End(TEXT("Corrected deployment did not start.")); }
            return false;
        default:
            if (State.bUnknown || !State.Error.IsEmpty() || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != 2 || State.Models.Num() != 6 || State.UnplacedModelCount != 8 ||
                State.SessionRevision != State.ProjectionRevision || State.ProjectionRevision <= Offer.Revision ||
                !State.Models.ContainsByPredicate([this](const FLiveCoreModel& Model)
                {
                    return Model.Id.Equals(Offer.Members[0].ModelId, ESearchCase::CaseSensitive) &&
                        Model.OwnerPlayerId == Offer.PlayerId && Model.PositionInches == FVector(7, 57, 0) &&
                        Model.FacingDegrees == 0;
                }))
            { return End(TEXT("Expected a committed command and authoritative sixth model.")); }
            return End(nullptr);
        }
    }

private:
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreDeploymentRequest Offer;
    int32 Step = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentRealTest,
    "Warhammer.LiveCore.Deployment.RealSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreDeploymentRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4D_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3c-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Prepare a fresh disposable P3c position on dedicated loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FDeploymentSessionCheck(this, Id));
    return true;
}
#endif
