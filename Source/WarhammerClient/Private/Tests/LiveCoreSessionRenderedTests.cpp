#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST && WITH_E02_AUTOMATION_DRIVER

#include "Tests/SessionFormPilot.h"
#include "WarhammerClientGameMode.h"
#include "Async/AsyncResult.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/MetaData/DriverIdMetaData.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "IAutomationDriver.h"
#include "IAutomationDriverModule.h"
#include "IDriverElement.h"
#include "IDriverSequence.h"
#include "InputCoreTypes.h"
#include "Layout/WidgetPath.h"
#include "LocateBy.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Widgets/SWindow.h"

namespace
{
// One game-thread command owns the platform handler. All Driver operations run asynchronously.
class FSessionFormDriverCommand final : public IAutomationLatentCommand
{
    using FElement = TSharedRef<IAsyncDriverElement, ESPMode::ThreadSafe>;
    using FMatches = TArray<FElement>;
    enum class EStep : uint8
    {
        Start, Locate, CheckCreate, Cover, Covered, CheckBlocked, Uncover, Rebuild,
        Replaced, Reacquire, CheckEndpoint, Click, Type, Verify, InjectFailure
    };

public:
    explicit FSessionFormDriverCommand(FAutomationTestBase& InTest) : Test(InTest) {}

    virtual ~FSessionFormDriverCommand() override
    {
        if (bOwnsDriver)
        {
            // The queue abandoned a dedicated supervised process. Driver has no cancellation API.
            FPlatformMisc::RequestExitWithStatus(true, 1, TEXT("SessionFormDriverProof.Abandoned"));
        }
    }

    virtual bool Update() override
    {
        if (bFinishing) { return Finish(); }
        if (FPlatformTime::Seconds() - Started > 30)
        {
            return Fail(FString::Printf(TEXT("SessionFormDriverProof timed out after 30s at step %d"), int32(Step)));
        }
        if (Step == EStep::Start) { return Start(); }
        if (!FSlateApplication::IsInitialized() || !Game.IsValid() || !ActiveWindow() ||
            !IAutomationDriverModule::Get().IsEnabled())
        { return Fail(TEXT("Lost the dedicated active game window or Automation Driver")); }

        FSessionFormObservation State;
        if (!Pilot.Observe(State) || !State.bDisconnected || State.RequestAttempts != 0)
        { return Fail(TEXT("Expected the disconnected form and zero session request attempts")); }
        const auto Field = State.Endpoint.Pin();
        const auto Create = State.Create.Pin();
        if (!Tagged(Field, FSessionFormPilot::EndpointId) || !Tagged(Create, FSessionFormPilot::CreateId))
        { return Fail(TEXT("The actual endpoint and Create controls must carry their respective Driver IDs")); }

        if (!Ready()) { return false; }
        if (Action.GetFuture().IsValid())
        {
            if (Action.GetFuture().Get() != bExpected) { return Fail(ActionError); }
            Action = {};
        }
        switch (Step)
        {
        case EStep::Locate:
            if (!Hit(Field) || !Hit(Create)) { return false; }
            if (State.bEndpointFocused) { return Fail(TEXT("Endpoint already has focus before routed input")); }
            OriginalField = Field;
            OriginalText = State.EndpointText;
            FindControls(EStep::CheckCreate);
            break;
        case EStep::CheckCreate:
            if (!UniqueControls()) { return false; }
            Expect(CreateMatches.GetFuture().Get()[0]->IsInteractable(), EStep::Cover,
                TEXT("The unique Create control must be reachable without pressing it"));
            break;
        case EStep::Cover:
            if (!Pilot.SetObstructed(true)) { return Fail(TEXT("Could not cover the endpoint")); }
            Step = EStep::Covered;
            break;
        case EStep::Covered:
            if (!State.Obstruction.IsValid() || !Hit(Field, State.Obstruction.Pin())) { return false; }
            Expect(Endpoint()->Exists(), EStep::CheckBlocked, TEXT("Covered endpoint must still resolve"));
            break;
        case EStep::CheckBlocked:
            Expect(Endpoint()->IsInteractable(), EStep::Uncover, TEXT("Driver allowed an obstructed endpoint"), false);
            break;
        case EStep::Uncover:
            if (!State.Obstruction.IsValid() || !Hit(Field, State.Obstruction.Pin()) || !Hit(Create) ||
                State.bEndpointFocused || State.EndpointText != OriginalText)
            { return Fail(TEXT("Expected only the obstruction in the endpoint hit path and no input effect")); }
            Test.AddInfo(TEXT("SessionFormDriverProof obstruction owns the Slate hit path and Driver rejects interaction"));
            if (!Pilot.SetObstructed(false)) { return Fail(TEXT("Could not uncover the endpoint")); }
            Step = EStep::Rebuild;
            break;
        case EStep::Rebuild:
            if (!Hit(Field)) { return false; }
            if (Field != OriginalField.Pin() || !Pilot.RebuildEndpoint())
            { return Fail(TEXT("Expected the original endpoint to recover before rebuilding it")); }
            Step = EStep::Replaced;
            break;
        case EStep::Replaced:
        {
            if (!Hit(Field)) { return false; }
            const auto OldField = OriginalField.Pin();
            if (!OldField || Field == OldField || OldField->GetParentWidget().IsValid() ||
                OldField->HasKeyboardFocus() || State.bEndpointFocused)
            { return Fail(TEXT("The old endpoint must be detached and the new one unfocused")); }
            // GetElements returns a widget-specific handle. A fresh By::Id query would follow the replacement.
            Expect(Endpoint()->Exists(), EStep::Reacquire, TEXT("Stale endpoint still resolves after rebuild"), false);
            break;
        }
        case EStep::Reacquire:
            FindControls(EStep::CheckEndpoint);
            break;
        case EStep::CheckEndpoint:
            if (!UniqueControls()) { return false; }
            Expect(Endpoint()->IsInteractable(), EStep::Click, TEXT("Rebuilt endpoint is not interactable"));
            break;
        case EStep::Click:
            if (State.bEndpointFocused || !Hit(Field) || !Hit(Create))
            { return Fail(TEXT("Expected both controls in their own hit paths and the endpoint unfocused")); }
            Test.AddInfo(TEXT("SessionFormDriverProof stale handle rejected and both IDs reacquired uniquely"));
            Expect(Endpoint()->Click(), EStep::Type, TEXT("Routed endpoint click failed"));
            break;
        case EStep::Type:
        {
            if (!State.bEndpointFocused || State.EndpointText != OriginalText)
            { return Fail(TEXT("Routed click must focus the endpoint without editing it")); }
            // Use the current keyboard focus. Element.Type would silently repair a focus failure.
            const auto Sequence = Driver->CreateSequence();
            Sequence->Actions().Type(EKeys::End).Type(TEXT("281"));
            Expect(Sequence->Perform(), EStep::Verify, TEXT("Routed text sequence failed"));
            break;
        }
        case EStep::Verify:
            if (!State.bEndpointFocused || !State.EndpointText.Equals(OriginalText + TEXT("281"), ESearchCase::CaseSensitive))
            { return Fail(TEXT("Routed input must append exactly the test digits and retain endpoint focus")); }
            Test.AddInfo(TEXT("SessionFormDriverProof routed focus and text verified with zero request attempts"));
            if (!FParse::Param(FCommandLine::Get(), TEXT("SessionFormDriverProofInjectFailure"))) { return Finish(); }
            if (!Pilot.SetObstructed(true)) { return Fail(TEXT("Could not arm the teardown exercise")); }
            Step = EStep::InjectFailure;
            break;
        case EStep::InjectFailure:
            if (!State.Obstruction.IsValid() || !Hit(Field, State.Obstruction.Pin())) { return false; }
            return Fail(TEXT("SessionFormDriverProof injected failure after routed text entry"));
        default:
            return Fail(TEXT("Unexpected session form test step"));
        }
        return false;
    }

private:
    bool Fail(const FString& Reason)
    {
        Test.AddError(Reason);
        bFinishing = true;
        return false;
    }

    bool ActiveWindow() const
    {
        const auto Window = GameWindow.Pin();
        return Window && Window->GetNativeWindow() && Window->GetWindowMode() == EWindowMode::Windowed &&
            FSlateApplication::Get().IsActive() && FSlateApplication::Get().GetActiveTopLevelWindow() == Window;
    }

    bool Start()
    {
        if (!GEngine || !FSlateApplication::IsInitialized()) { return false; }
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            UWorld* World = Context.World();
            if (World && World->IsGameWorld() && World->GetGameViewport())
            {
                Game = Cast<AWarhammerClientGameMode>(World->GetAuthGameMode());
                GameWindow = World->GetGameViewport()->GetWindow();
                break;
            }
        }
        auto& Slate = FSlateApplication::Get();
        if (!Game.IsValid() || !ActiveWindow() || !Slate.GetKeyboardFocusedWidget()) { return false; }
        auto& Module = IAutomationDriverModule::Get();
        if (Module.IsEnabled() || Slate.HasAnyMouseCaptor() || !Slate.GetPressedMouseButtons().IsEmpty())
        { return Fail(TEXT("Refusing a borrowed Driver, mouse capture or held button")); }
        OriginalFocus = Slate.GetKeyboardFocusedWidget();
        OriginalSize = GameWindow.Pin()->GetClientSizeInScreen();
        OriginalCursor = Slate.GetCursorPos();
        Platform = Slate.GetPlatformApplication();
        OriginalHandler = Platform->GetMessageHandler();
        FString Error;
        if (!Pilot.Begin(*Game.Get(), Error)) { return Fail(Error); }
        bOwnsForm = true;
        Module.Enable();
        bOwnsDriver = Module.IsEnabled();
        if (!bOwnsDriver) { return Fail(TEXT("Automation Driver did not enable")); }
        Driver = Module.CreateAsyncDriver();
        Step = EStep::Locate;
        return false;
    }

    static bool Tagged(const TSharedPtr<SWidget>& Widget, const TCHAR* Id)
    {
        const auto Tag = Widget ? Widget->GetMetaData<FDriverIdMetaData>() : nullptr;
        return Tag && Tag->Id == FName(Id);
    }

    bool Hit(const TSharedPtr<SWidget>& Widget, const TSharedPtr<SWidget>& Cover = nullptr) const
    {
        const FGeometry& Geometry = Widget->GetCachedGeometry();
        const FVector2D Size = Geometry.GetLocalSize();
        if (Size.X <= 0 || Size.Y <= 0) { return false; }
        auto& Slate = FSlateApplication::Get();
        const FWidgetPath Path = Slate.LocateWindowUnderMouse(Geometry.LocalToAbsolute(Size * 0.5),
            Slate.GetInteractiveTopLevelWindows(), false);
        if (!Path.IsValid() || Path.GetWindow() != GameWindow.Pin()) { return false; }
        return Cover ? Path.ContainsWidget(Cover.Get()) && !Path.ContainsWidget(Widget.Get()) :
            Path.ContainsWidget(Widget.Get());
    }

    void FindControls(EStep Next)
    {
        FieldMatches = Driver->FindElements(By::Id(FSessionFormPilot::EndpointId))->GetElements();
        CreateMatches = Driver->FindElements(By::Id(FSessionFormPilot::CreateId))->GetElements();
        Step = Next;
    }

    bool UniqueControls()
    {
        if (FieldMatches.GetFuture().Get().Num() != 1 || CreateMatches.GetFuture().Get().Num() != 1)
        { return Fail(TEXT("Expected exactly one endpoint and one Create control by Driver ID")); }
        return true;
    }

    FElement Endpoint() const { return FieldMatches.GetFuture().Get()[0]; }

    void Expect(TAsyncResult<bool>&& Result, EStep Next, const TCHAR* Error, bool bValue = true)
    {
        Action = MoveTemp(Result);
        Step = Next;
        ActionError = Error;
        bExpected = bValue;
    }

    bool Ready() const
    {
        const auto Settled = [](const auto& Result)
        { return !Result.GetFuture().IsValid() || Result.GetFuture().IsReady(); };
        return Settled(FieldMatches) && Settled(CreateMatches) && Settled(Action);
    }

    bool Finish()
    {
        bFinishing = true;
        if (bOwnsDriver && !FSlateApplication::IsInitialized())
        {
            Test.AddError(TEXT("Slate shut down before Driver restoration"));
            FPlatformMisc::RequestExitWithStatus(true, 1, TEXT("SessionFormDriverProof.SlateShutdown"));
            return true;
        }
        if (!Ready())
        {
            if (DrainStarted == 0) { DrainStarted = FPlatformTime::Seconds(); }
            if (FPlatformTime::Seconds() - DrainStarted < 5) { return false; }
            Test.AddError(TEXT("Driver could not quiesce safely in the dedicated session form process"));
            FPlatformMisc::RequestExitWithStatus(true, 1, TEXT("SessionFormDriverProof.DriverDidNotQuiesce"));
            return true;
        }
        if (Driver && !bReleasing)
        {
            const auto Release = Driver->CreateSequence();
            Release->Actions().Release(EMouseButtons::Left).Release(EKeys::End)
                .Release(TEXT('2')).Release(TEXT('8')).Release(TEXT('1'));
            Action = Release->Perform();
            bReleasing = true;
            DrainStarted = FPlatformTime::Seconds();
            return false;
        }
        const bool bReleased = bReleasing && Action.GetFuture().Get();
        FieldMatches = {};
        CreateMatches = {};
        Driver.Reset();
        const bool bRestoredForm = bOwnsForm && Pilot.End();
        bOwnsForm = false;
        if (!bOwnsDriver) { return true; }
        auto& Module = IAutomationDriverModule::Get();
        Module.Disable();
        bOwnsDriver = false;
        auto& Slate = FSlateApplication::Get();
        if (const auto Focus = OriginalFocus.Pin()) { Slate.SetKeyboardFocus(Focus, EFocusCause::SetDirectly); }
        Slate.SetCursorPos(OriginalCursor);
        if (!bReleased || !bRestoredForm || Module.IsEnabled() || Platform != Slate.GetPlatformApplication() ||
            Platform->GetMessageHandler() != OriginalHandler || Slate.HasAnyMouseCaptor() ||
            !Slate.GetPressedMouseButtons().IsEmpty() || !OriginalFocus.IsValid() ||
            Slate.GetKeyboardFocusedWidget() != OriginalFocus.Pin() || !ActiveWindow() ||
            !FVector2D(GameWindow.Pin()->GetClientSizeInScreen()).Equals(OriginalSize, 1.0) ||
            !FVector2D(Slate.GetCursorPos()).Equals(OriginalCursor, 1.0))
        { Test.AddError(TEXT("Session form, delegates, platform input, focus, cursor or window restoration failed")); }
        else { UE_LOG(LogTemp, Display, TEXT("SessionFormDriverProof cleanup complete")); }
        return true;
    }

    FAutomationTestBase& Test;
    FSessionFormPilot Pilot;
    TWeakObjectPtr<AWarhammerClientGameMode> Game;
    TWeakPtr<SWindow> GameWindow;
    TWeakPtr<SWidget> OriginalFocus, OriginalField;
    TSharedPtr<GenericApplication> Platform;
    TSharedPtr<FGenericApplicationMessageHandler> OriginalHandler;
    TSharedPtr<IAsyncAutomationDriver, ESPMode::ThreadSafe> Driver;
    TAsyncResult<FMatches> FieldMatches, CreateMatches;
    TAsyncResult<bool> Action;
    FString OriginalText;
    FVector2D OriginalSize, OriginalCursor;
    EStep Step = EStep::Start;
    const TCHAR* ActionError = nullptr;
    const double Started = FPlatformTime::Seconds();
    double DrainStarted = 0;
    bool bExpected = true, bOwnsForm = false, bOwnsDriver = false, bFinishing = false, bReleasing = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSessionFormDriverTest, "Warhammer.Rendered.SessionForm.Driver",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSessionFormDriverTest::RunTest(const FString&)
{
    if (!FSessionFormPilot::IsAllowedLaunch() || !FApp::CanEverRender())
    {
        AddError(TEXT("Session form proof requires both dedicated process opt-ins, rendered -game -unattended, queue exit and no Core URL or credentials"));
        return false;
    }
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FSessionFormDriverCommand>(*this));
    return true;
}
#endif
