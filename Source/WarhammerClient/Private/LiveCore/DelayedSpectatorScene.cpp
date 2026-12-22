#include "LiveCore/DelayedSpectatorScene.h"

#include "LiveCore/DelayedSpectatorSession.h"
#include "LiveCore/LiveCoreViewport.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
class SDelayedSpectatorPanel final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SDelayedSpectatorPanel) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, const TSharedRef<FDelayedSpectatorSession>& InSession)
    {
        Session = InSession;
        FParse::Value(FCommandLine::Get(), TEXT("CoreUrl="), Endpoint);
        ChildSlot
        [
            SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(0.012f, 0.018f, 0.027f))
            .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24)
            [
                SNew(SBox).WidthOverride(520)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 23))
                        .Text(FText::FromString(TEXT("Delayed spectator")))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 24)
                    [
                        SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 14))
                        .ColorAndOpacity(FLinearColor(0.55f, 0.81f, 0.98f))
                        .Text(FText::FromString(TEXT("Read only  /  One visible boundary behind")))
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SAssignNew(Id, SEditableTextBox)
                        .HintText(FText::FromString(TEXT("Paste the local session ID")))
                        .IsPassword(true)
                        .Visibility(this, &SDelayedSpectatorPanel::EntryVisibility)
                        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 14))
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 14)
                    [
                        SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 15))
                        .AutoWrapText(true).Text(this, &SDelayedSpectatorPanel::StatusText)
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(SButton).ContentPadding(FMargin(20, 8))
                            .Text(FText::FromString(TEXT("Open")))
                            .Visibility(this, &SDelayedSpectatorPanel::EntryVisibility)
                            .IsEnabled(this, &SDelayedSpectatorPanel::CanOpen)
                            .OnClicked(this, &SDelayedSpectatorPanel::Open)
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(SButton).ContentPadding(FMargin(20, 8))
                            .Text(FText::FromString(TEXT("Refresh")))
                            .Visibility(this, &SDelayedSpectatorPanel::RefreshVisibility)
                            .IsEnabled(this, &SDelayedSpectatorPanel::CanRefresh)
                            .OnClicked(this, &SDelayedSpectatorPanel::Refresh)
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(12, 0, 0, 0)
                        [
                            SNew(SButton).ContentPadding(FMargin(20, 8))
                            .Text(FText::FromString(TEXT("Close")))
                            .OnClicked(this, &SDelayedSpectatorPanel::Close)
                        ]
                        + SHorizontalBox::Slot().AutoWidth().Padding(12, 0, 0, 0)
                        [
                            SNew(SButton).ContentPadding(FMargin(20, 8))
                            .Text(FText::FromString(TEXT("Secondary missions")))
                            .Visibility(this, &SDelayedSpectatorPanel::MissionVisibility)
                            .OnClicked(this, &SDelayedSpectatorPanel::ReadMissions)
                        ]
                    ]
                ]
            ]
        ];
    }

    TSharedPtr<SEditableTextBox> Id;

private:
    FString Endpoint;
    TSharedPtr<FDelayedSpectatorSession> Session;

    EVisibility EntryVisibility() const { return Session->CanOpen() ? EVisibility::Visible : EVisibility::Collapsed; }
    EVisibility RefreshVisibility() const { return Session->CanOpen() ? EVisibility::Collapsed : EVisibility::Visible; }
    EVisibility MissionVisibility() const { return Session->CanReadMissions() ? EVisibility::Visible : EVisibility::Collapsed; }
    bool CanOpen() const { return Session->CanOpen() && Id.IsValid() && !Id->GetText().IsEmpty(); }
    bool CanRefresh() const { return Session->CanRefresh(); }

    FText StatusText() const
    {
        const auto& State = Session->GetState();
        if (State.bBusy) { return FText::FromString(TEXT("Reading delayed status...")); }
        if (!State.Error.IsEmpty())
        {
            return FText::FromString(State.LastHttpStatus > 0 ?
                FString::Printf(TEXT("HTTP %d  /  %s"), State.LastHttpStatus, *State.Error) : State.Error);
        }
        if (!State.Details.IsSet()) { return FText::GetEmpty(); }
        const auto& Details = State.Details.GetValue();
        FString Label = FString::Printf(TEXT("Session    %s\nStage    %s\nSpectator revision    %lld"),
            *Details.Lifecycle, *Details.Stage, static_cast<long long>(Details.Revision));
        if (Details.Missions.IsSet())
        {
            const auto& Missions = Details.Missions.GetValue();
            Label += Missions.PlayerA.IsEmpty()
                ? TEXT("\n\nSecondary missions have not been revealed in this delayed view.")
                : FString::Printf(TEXT("\n\nSecondary missions\nPlayer A    %s\nPlayer B    %s"), *Missions.PlayerA, *Missions.PlayerB);
        }
        return FText::FromString(Label);
    }

    FReply Open()
    {
        if (CanOpen())
        {
            Session->Open(Endpoint, Id->GetText().ToString());
            Id->SetText(FText::GetEmpty());
        }
        return FReply::Handled();
    }

    FReply Refresh()
    {
        Session->Refresh();
        return FReply::Handled();
    }

    FReply ReadMissions()
    {
        Session->ReadMissions();
        return FReply::Handled();
    }

    FReply Close()
    {
        Session->Shutdown();
        if (const auto Window = FSlateApplication::Get().FindWidgetWindow(AsShared()))
        { Window->RequestDestroyWindow(); }
        return FReply::Handled();
    }
};
}

void FDelayedSpectatorScene::Attach(UWorld* World)
{
    if (Panel || !World || !World->GetGameViewport() || !World->GetFirstPlayerController()) { return; }
    Viewport = World->GetGameViewport();
    Session = FDelayedSpectatorSession::Create();
    const auto Widget = SNew(SDelayedSpectatorPanel, Session.ToSharedRef());
    Panel = Widget;
    Viewport->AddViewportWidgetContent(Widget, 10);
    CloseHandle = Viewport->OnCloseRequested().AddStatic(&Warhammer::LiveCore::FlushSlateBeforeClose);
    auto* Controller = World->GetFirstPlayerController();
    Controller->bShowMouseCursor = true;
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(Widget->Id);
    Controller->SetInputMode(Input);
}

void FDelayedSpectatorScene::Shutdown()
{
    if (Session) { Session->Shutdown(); }
    if (Viewport.IsValid())
    {
        Viewport->OnCloseRequested().Remove(CloseHandle);
        if (Panel) { Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef()); }
    }
    Panel.Reset();
    Session.Reset();
    Viewport.Reset();
}
