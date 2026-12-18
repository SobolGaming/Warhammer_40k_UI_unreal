#include "WarhammerClientGameMode.h"

#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreCamera.h"
#include "LiveCore/LiveCoreDeploymentAim.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreDeploymentGround.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreRosterPresentation.h"
#include "Migration/E02InputPolicy.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElementTypes.h"
#include "SceneView.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
using Warhammer::LiveCore::CmPerInch;
using Warhammer::LiveCore::DisplayPoint;
constexpr double CameraHelpHeight = 32.0;
const FLinearColor ModelBlue(0.20f, 0.65f, 0.90f);
const FLinearColor SelectedModelGreen(0.16f, 1.0f, 0.28f);
}

class SLiveCorePanel;
class SLiveCoreCameraSurface;

struct FLiveCoreScene
{
    explicit FLiveCoreScene(AWarhammerClientGameMode* InOwner) : Owner(InOwner)
    {
        Session = FLiveCoreSession::Create();
        FParse::Value(FCommandLine::Get(), TEXT("CoreUrl="), Endpoint);
        Session->InitializeEndpoint(Endpoint);
    }

    TWeakObjectPtr<AWarhammerClientGameMode> Owner;
    TSharedPtr<FLiveCoreSession> Session;
    TSharedPtr<SLiveCorePanel> Panel;
    TSharedPtr<SLiveCoreCameraSurface> CameraSurface;
    TSharedPtr<SWidget> Overlay;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<ADirectionalLight> Light;
    TStrongObjectPtr<UStaticMesh> Cube;
    TStrongObjectPtr<UStaticMesh> Cylinder;
    TStrongObjectPtr<UMaterialInterface> Material;
    TArray<TWeakObjectPtr<AActor>> BoardActors;
    // Parallel to the current projection's placed-model array. Never join by roster position.
    TArray<TWeakObjectPtr<UStaticMeshComponent>> ModelTokens;
    int32 SelectedModel = INDEX_NONE;
    int32 FocusedOption = INDEX_NONE;
    TArray<int32> FocusedModels;
    FString Endpoint = TEXT("http://127.0.0.1:8765");
    FString SceneError;
    FString CameraError;
    FString RenderedSession;
    FString RenderedViewer;
    uint64 RenderedProjectionVersion = 0;
    bool bAttached = false;
    FDelegateHandle ActivationHandle;
    Warhammer::LiveCore::FTabletopCamera CameraNavigation;
#if WITH_DEV_AUTOMATION_TESTS && WITH_E02_AUTOMATION_DRIVER
    TOptional<Warhammer::LiveCore::FTabletopCamera> NavigationBeforeInputProof;
    FTransform CameraBeforeInputProof;
    FText EndpointBeforeInputProof;
    FString CameraErrorBeforeInputProof;
#endif

    UWorld* World() const { return Owner.IsValid() ? Owner->GetWorld() : nullptr; }
    UGameViewportClient* Viewport() const { return World() ? World()->GetGameViewport() : nullptr; }
    void Initialize();
    void Attach();
    void Changed();
    void RebuildBoard();
    void Shutdown();
    void UpdateCameraLayout(const FGeometry& Geometry);
    void UpdateCamera();
    void FrameBoard();

    Warhammer::LiveCore::FDeploymentAim Aim;
    bool bMissedGround = false;
    int32 AimingRow() const { return Aim.ActiveRow(Session->GetState()); }
    FReply BeginAim(int32 Index, int32 Via);
    void CancelAim();
    void ClickAt(const FVector2D& Absolute, bool bAimingAtPress);
    void SetSelectedModel(int32 Index)
    {
        auto TintToken = [this](int32 TokenIndex, const FLinearColor& Colour)
        {
            if (!ModelTokens.IsValidIndex(TokenIndex)) { return; }
            if (const auto Token = ModelTokens[TokenIndex].Get())
            {
                if (auto Tint = Cast<UMaterialInstanceDynamic>(Token->GetMaterial(0)))
                { Tint->SetVectorParameterValue(TEXT("Color"), Colour); }
            }
        };
        for (int32 Member : FocusedModels) { TintToken(Member, ModelBlue); }
        TintToken(SelectedModel, ModelBlue);
        SelectedModel = Index;
        const auto& State = Session->GetState();
        FocusedOption = Warhammer::LiveCore::FocusForModel(State, Index);
        FocusedModels = Warhammer::LiveCore::FocusMembers(State, FocusedOption);
        for (int32 Member : FocusedModels) { TintToken(Member, SelectedModelGreen); }
        TintToken(SelectedModel, SelectedModelGreen);
    }

    // Advisory markers never enter ModelTokens or the camera bounds.
    TArray<TWeakObjectPtr<AActor>> DeploymentPreview;

    int32 PreviewDestinations = 0;

    void ClearPreview()
    {
        for (const auto& Marker : DeploymentPreview)
        {
            BoardActors.Remove(Marker);
            if (Marker.IsValid()) { Marker->Destroy(); }
        }
        DeploymentPreview.Reset();
        PreviewDestinations = 0;
    }

    bool HasFullPreview(int32 Count) const
    {
        return Count > 0 && PreviewDestinations == Count &&
            !DeploymentPreview.ContainsByPredicate([](const auto& Marker) { return !Marker.IsValid(); });
    }

    bool ShowPreview(const Warhammer::LiveCore::FDeploymentDraft& Draft)
    {
        ClearPreview();
        const auto& Bounds = Session->GetState().BoardBoundsInches;
        if (!Bounds.bIsValid || !Draft.Offer.IsSet() || Draft.Offer->Members.Num() != Draft.Poses.Num()) { return false; }
        auto Record = [this](UStaticMeshComponent* Component)
        {
            if (!Component) { return false; }
            DeploymentPreview.Add(Component->GetOwner());
            return true;
        };
        const FLinearColor Amber(1.f, 0.46f, 0.05f);
        for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
        {
            const auto& End = Draft.Poses[Index];
            const auto& Member = Draft.Offer->Members[Index];
            const FVector Location = DisplayPoint(FVector(End.PositionInches, 0), Bounds.GetCenter());
            if (Draft.Offer->IsPathMove())
            {
                FVector From = DisplayPoint(FVector(Member.StartInches, 0), Bounds.GetCenter());
                auto Segment = [&](const FVector& To)
                {
                    const FVector Delta = To - From;
                    // A stationary segment still goes to Core. It has no line to draw.
                    if (Delta.IsNearlyZero()) { return true; }
                    return Record(Mesh(Cube.Get(), (From + To) * 0.5 + FVector(0, 0, 0.14),
                        FVector(Delta.Size(), 0.29, 0.16) / 100.0, Delta.Rotation(), Amber));
                };
                for (const auto& Via : End.Waypoints)
                {
                    const FVector Point = DisplayPoint(FVector(Via.PositionInches, 0), Bounds.GetCenter());
                    if (!Segment(Point) || !Record(Disc(Point + FVector(0, 0, 0.4), 0.23, 0.65, Amber)))
                    {
                        ClearPreview();
                        return false;
                    }
                    From = Point;
                }
                if (!Segment(Location)) { break; }
            }
            if (!Record(Disc(Location + FVector(0, 0, 1.1), Member.RadiusInches,
                2.0, FLinearColor(0.97f, 0.12f, 0.72f)))) { break; }
            ++PreviewDestinations;
        }
        if (HasFullPreview(Draft.Poses.Num())) { return true; }
        ClearPreview();
        return false;
    }

    void ClearBoard()
    {
        ClearPreview();
        SelectedModel = FocusedOption = INDEX_NONE;
        FocusedModels.Reset();
        ModelTokens.Reset();
        for (const auto& Actor : BoardActors) { if (Actor.IsValid()) { Actor->Destroy(); } }
        BoardActors.Empty();
    }

    UStaticMeshComponent* Mesh(UStaticMesh* Asset, const FVector& Position, const FVector& Scale,
        const FRotator& Rotation, const FLinearColor& Colour)
    {
        if (!World() || !Asset || !Material.IsValid()) { return nullptr; }
        AActor* Actor = World()->SpawnActor<AActor>();
        if (!Actor) { SceneError = TEXT("Could not create a board display actor."); return nullptr; }
        Actor->SetFlags(RF_Transient);
        UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Actor, NAME_None, RF_Transient);
        Actor->SetRootComponent(Component);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetStaticMesh(Asset);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCastShadow(false);
        UMaterialInstanceDynamic* Tint = UMaterialInstanceDynamic::Create(Material.Get(), Component);
        if (Tint)
        {
            Tint->SetVectorParameterValue(TEXT("Color"), Colour);
            Component->SetMaterial(0, Tint);
        }
        Component->RegisterComponent();
        Actor->SetActorLocation(Position);
        Actor->SetActorRotation(Rotation);
        Actor->SetActorScale3D(Scale);
        BoardActors.Add(Actor);
        return Component;
    }

    void Box(const FVector& Position, const FVector& SizeCm, const FLinearColor& Colour,
        const FRotator& Rotation = FRotator::ZeroRotator)
    {
        Mesh(Cube.Get(), Position, SizeCm / 100.0, Rotation, Colour);
    }

    UStaticMeshComponent* Disc(const FVector& Position, double RadiusInches, double HeightCm, const FLinearColor& Colour)
    {
        return Mesh(Cylinder.Get(), Position, FVector(2 * RadiusInches * CmPerInch / 100.0,
            2 * RadiusInches * CmPerInch / 100.0, HeightCm / 100.0), FRotator::ZeroRotator, Colour);
    }
};

class SLiveCorePanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SLiveCorePanel) {} SLATE_END_ARGS()
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        // Read-only roster/background clicks must take focus from the board too.
        // Interactive children still handle their own clicks before bubbling here.
        return Event.GetEffectingButton() == EKeys::LeftMouseButton
            ? FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse)
            : SCompoundWidget::OnMouseButtonDown(Geometry, Event);
    }

    void Construct(const FArguments&, FLiveCoreScene* InScene)
    {
        Scene = InScene;
        ChildSlot
        [
            SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(0.025f, 0.035f, 0.055f, 0.97f))
            .Padding(16)
            [
                SNew(SScrollBox)
                + SScrollBox::Slot()
                [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
                [SNew(STextBlock).Text(FText::FromString(TEXT("Warhammer — live Core")))
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 20))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
                [SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(
                    TEXT("Create or open a known active session as player-a. Hand off hides this view until the other local player selects Ready. Keep Core running with Attach when reopening across launches.")))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SAssignNew(EndpointBox, SEditableTextBox).Text(FText::FromString(Scene->Endpoint))
                    .IsEnabled_Lambda([this]() { return !State().bBusy && !State().bHasSession && !State().bUnknown && !State().bHandoffPending; })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SButton).Text(FText::FromString(TEXT("Connect / create session")))
                    .IsEnabled_Lambda([this]() { return !State().bBusy && !State().bHasSession && !State().bUnknown && !State().bHandoffPending; })
                    .OnClicked_Lambda([this]()
                    {
                        if (!Scene || !Scene->Session.IsValid()) { return FReply::Handled(); }
                        Scene->Endpoint = EndpointBox->GetText().ToString();
                        Scene->Session->CreateAndStart(Scene->Endpoint);
                        return FReply::Handled();
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
                [SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("Session ID (opens as player-a)")))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SAssignNew(SessionIdBox, SEditableTextBox)
                    .HintText(FText::FromString(TEXT("Paste a known active session ID")))
                    .IsReadOnly_Lambda([this]() { return State().bBusy || State().bHasSession || State().bUnknown || State().bHandoffPending; })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SButton).Text(FText::FromString(TEXT("Open existing session")))
                    .IsEnabled_Lambda([this]() { return !State().bBusy && !State().bHasSession && !State().bUnknown && !State().bHandoffPending; })
                    .OnClicked_Lambda([this]()
                    {
                        if (!Scene || !Scene->Session.IsValid() || !SessionIdBox.IsValid()) { return FReply::Handled(); }
                        Scene->Endpoint = EndpointBox->GetText().ToString();
                        Scene->Session->OpenExistingSession(Scene->Endpoint, SessionIdBox->GetText().ToString());
                        return FReply::Handled();
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SButton).Text(FText::FromString(TEXT("Hand off to the other local player")))
                    .IsEnabled_Lambda([this]() { return Scene && Scene->Session.IsValid() && Scene->Session->CanBeginPlayerHandoff(); })
                    .OnClicked_Lambda([this]()
                    {
                        if (Scene && Scene->Session.IsValid()) { Scene->Session->BeginPlayerHandoff(); }
                        return FReply::Handled();
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SButton)
                    .Visibility_Lambda([this]() { return State().bHandoffPending ? EVisibility::Visible : EVisibility::Collapsed; })
                    .Text_Lambda([this]() { return FText::FromString(TEXT("Ready: show ") + State().HandoffTargetPlayerId); })
                    .IsEnabled_Lambda([this]() { return State().bHandoffPending && !State().bBusy && !State().bUnknown; })
                    .OnClicked_Lambda([this]()
                    {
                        if (Scene && Scene->Session.IsValid()) { Scene->Session->ContinuePlayerHandoff(); }
                        return FReply::Handled();
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
                    { return FText::FromString(State().Status); })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(1.0f, 0.52f, 0.28f))
                    .Text_Lambda([this]()
                    {
                        if (!Scene) { return FText::GetEmpty(); }
                        return FText::FromString(State().Error +
                            (Scene->SceneError.IsEmpty() ? FString() : TEXT("\n") + Scene->SceneError) +
                            (Scene->CameraError.IsEmpty() ? FString() : TEXT("\n") + Scene->CameraError));
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
                    {
                        const auto& Value = State();
                        if (!Value.bHasSession) { return FText::FromString(TEXT("Awaiting authoritative session state.")); }
                        const FString RevisionText = Value.SessionRevision == Value.ProjectionRevision ?
                            FString::Printf(TEXT("Revision: %lld"), static_cast<long long>(Value.SessionRevision)) :
                            FString::Printf(TEXT("Session revision: %lld; displayed projection: %lld (refresh pending)"),
                                static_cast<long long>(Value.SessionRevision), static_cast<long long>(Value.ProjectionRevision));
                        return FText::FromString(FString::Printf(TEXT("Session: %s\n%s\nPhase: %s\nViewer: %s\nAccepted actions in this view: %d\nLast HTTP: %d"),
                            *Value.SessionId, *RevisionText, *Value.Phase, *Value.ViewerPlayerId,
                            Value.AcceptedActionCount, Value.LastHttpStatus));
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
                    { return FText::FromString(State().MissionSummary); })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
                    {
                        const auto& Value = State();
                        return FText::FromString(Value.bLastCommandHasOutcome
                            ? FString::Printf(TEXT("Core outcome: %s\naccepted=%s, committed=%s"), *Value.LastOutcomeCode,
                                Value.bLastCommandAccepted ? TEXT("true") : TEXT("false"),
                                Value.bLastCommandCommitted ? TEXT("true") : TEXT("false"))
                            : FString());
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
                [SNew(SBorder)
                    .Visibility_Lambda([this]() { return State().bHasSession && !State().bHandoffPending
                        ? EVisibility::Visible : EVisibility::Collapsed; })
                    .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                    .BorderBackgroundColor(FLinearColor(0.035f, 0.075f, 0.10f))
                    .Padding(10)
                    [SNew(STextBlock).AutoWrapText(true)
                        .ColorAndOpacity(FLinearColor(0.72f, 0.94f, 1.0f))
                        .Text_Lambda([this]()
                        {
                            if (!Scene) { return FText::GetEmpty(); }
                            FString Summary = Warhammer::LiveCore::ModelSummary(State(), Scene->SelectedModel);
                            if (State().Options.IsValidIndex(Scene->FocusedOption))
                            {
                                Summary += TEXT("\nHighlighted unit   ");
                                Summary += State().Options[Scene->FocusedOption].Label;
                            }
                            return FText::FromString(Summary);
                        })]]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SButton).Text(FText::FromString(TEXT("Frame board")))
                    .IsEnabled_Lambda([this]() { return Scene && Scene->CameraNavigation.IsReady(); })
                    .OnClicked_Lambda([this]()
                    {
                        if (Scene) { Scene->FrameBoard(); }
                        return FReply::Handled();
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SButton).Text(FText::FromString(TEXT("Refresh viewer state")))
                    .IsEnabled_Lambda([this]() { return State().bHasSession && !State().bBusy && !State().bUnknown; })
                    .OnClicked_Lambda([this]()
                    {
                        if (Scene && Scene->Session.IsValid()) { Scene->Session->Refresh(); }
                        return FReply::Handled();
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SButton).Text(FText::FromString(TEXT("Reconcile unknown command")))
                    .IsEnabled_Lambda([this]() { return State().bCanReconcile && !State().bBusy; })
                    .OnClicked_Lambda([this]()
                    {
                        if (Scene && Scene->Session.IsValid()) { Scene->Session->ReconcileUnknown(); }
                        return FReply::Handled();
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
                    {
                        const auto& Value = State();
                        switch (Value.DecisionPresentation)
                        {
                        case ELiveCoreDecisionPresentation::NoPending:
                            return FText::FromString(TEXT("Core reports no pending decision."));
                        case ELiveCoreDecisionPresentation::Hidden:
                            return FText::FromString(TEXT("Core has hidden the pending decision from this viewer. No hidden details are displayed."));
                        case ELiveCoreDecisionPresentation::ParameterizedUnsupported:
                            if (Value.RequestType == TEXT("submit_placement_proposal"))
                            { return FText::FromString(TEXT("Unsupported placement. Round one supports one passenger using Tactical Disembark before transport movement or Rapid Disembark after a Normal Move. Round two supports ordinary Deep Strike (up to five models) or Strategic Reserves (one model). Use an unattached, unsplit unit with circular bases.")); }
                            if (Value.RequestType == TEXT("submit_movement_proposal"))
                            { return FText::FromString(TEXT("Unsupported movement offer. This editor needs an ordinary Normal Move or unmodified Advance. Use one unsplit unit of up to five placed circular models on the ground without attachments or special grants.")); }
                            if (Value.RequestType == TEXT("submit_scout_move"))
                            { return FText::FromString(TEXT("Unsupported Scout move. This editor needs one standard Scout unit of up to five placed circular models on the ground, without attachments or splits.")); }
                            if (Value.RequestType == TEXT("submit_redeploy_placement"))
                            { return FText::FromString(TEXT("Unsupported redeployment. This editor requires a standard offer for up to five placed circular models in one unattached, unsplit unit on the ground.")); }
                            if (Value.RequestType == TEXT("submit_deployment_placement"))
                            { return FText::FromString(TEXT("This editor supports one unattached, unsplit unit of up to five circular models for ordinary deployment.")); }
                            return FText::FromString(TEXT("This visible decision needs an editor that this preview does not yet support.\nDecision: ") + Value.RequestType);
                        case ELiveCoreDecisionPresentation::OtherActor:
                            return FText::FromString(TEXT("This visible decision belongs to a different actor. This preview cannot submit it."));
                        case ELiveCoreDecisionPresentation::UnsupportedActor:
                            return FText::FromString(TEXT("This visible decision has no supported player actor for this preview."));
                        case ELiveCoreDecisionPresentation::Overwatch:
                            return FText::FromString(TEXT("Fire Overwatch   /   Optional response\nMovement is paused. Target selection is unavailable. Core 49.3.0 rejects declines over HTTP. Test only on a disposable game. The command will remain unresolved."));
                        case ELiveCoreDecisionPresentation::Deployment:
                            if (Value.Deployment.IsSet() && Value.Deployment->IsRapidDisembark())
                            {
                                return FText::FromString(FString::Printf(TEXT("Rapid Disembark from %s after a Normal Move\nPick or type X/Y in inches, then enter facing in degrees. Core checks the position. Success ends this passenger's activation."),
                                    *Value.Deployment->TransportUnitId));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsTacticalDisembark())
                            {
                                return FText::FromString(FString::Printf(TEXT("Tactical Disembark from %s\nPick or type X/Y in inches on the ground, then enter facing in degrees. Core checks distance. Combat Disembark is unavailable here."),
                                    *Value.Deployment->TransportUnitId));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsStrategicReserves())
                            { return FText::FromString(TEXT("Strategic Reserves\nChoose a ground position (Z 0). Type X/Y in inches or choose Pick X/Y and click the board. Enter facing in degrees. Core checks the edge distance.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsDeepStrike())
                            { return FText::FromString(TEXT("Deep Strike from reserves\nChoose each model's ground position (Z 0). Type X/Y in inches or choose Pick X/Y and click the board. Enter facing in degrees.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsAdvance())
                            { return FText::FromString(TEXT("Advance\nCore rolled the bonus shown below. Pick or type each destination in inches and facing in degrees. Add up to 8 waypoints per model on the ground (Z 0). Core checks the paths.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsNormalMove())
                            { return FText::FromString(TEXT("Normal Move\nPick or type each destination in inches and set facing in degrees. Add up to 8 waypoints per model before its destination. All points use Z 0. Core checks the paths.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsScoutMove())
                            { return FText::FromString(FString::Printf(TEXT("Scout move   /   %.15g in\nPick or type each destination in inches and set facing in degrees. Add up to 8 waypoints per model before its destination. All points use Z 0."), Value.Deployment->ScoutDistanceInches)); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsRedeployment())
                            { return FText::FromString(TEXT("Redeploy on the ground (Z 0). Blue tokens show current positions. Type new X/Y in inches or use Pick X/Y, then set facing in degrees.")); }
                            return FText::FromString(TEXT("Ground deployment (Z 0). Type inches or choose Pick X/Y, then click the board. Set facing in degrees. Review before confirming."));
                        case ELiveCoreDecisionPresentation::FiniteOptions:
                            if (Value.Options.ContainsByPredicate([](const FLiveCoreOption& Item) { return Item.MovementUnit.IsSet(); }))
                            {
                                return FText::FromString(TEXT("Choose a unit to move. Show on board highlights the unit locally. Submit now sends your choice to Core."));
                            }
                            return FText::FromString((Value.Options.IsEmpty()
                                ? FString(TEXT("Core currently offers no finite options for this decision."))
                                : FString(TEXT("Choose a Core-offered option below. Submit now sends the choice immediately."))) + TEXT("\n") + Value.RequestType);
                        default:
                            return FText::FromString(TEXT("Decision information is unavailable until an authoritative projection arrives."));
                        }
                    })]
                + SVerticalBox::Slot().AutoHeight()
                [SAssignNew(Options, SVerticalBox)]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
                [SNew(SBorder)
                    .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                    .BorderBackgroundColor(FLinearColor(0.045f, 0.065f, 0.09f))
                    .Padding(10)
                    [SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
                        [SNew(STextBlock).Text(FText::FromString(TEXT("Public roster (read-only)")))
                            .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 12))]
                        + SVerticalBox::Slot().AutoHeight()
                        [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
                        {
                            // Invalidation can clear disclosure without a new version.
                            return FText::FromString(LiveCorePresentation::BuildPublicRosterSummary(State()));
                        })]]]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
                [SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(
                    TEXT("Terrain outlines and tokens are advisory. Pink marks a draft only. Click the board to focus; RMB drag orbits, MMB drag pans, wheel zooms, F frames. Window resizing reframes.")))
                    .ColorAndOpacity(FLinearColor(0.65f, 0.72f, 0.8f))]
                ]
            ]
        ];
        RefreshOptions();
    }

    void RefreshOptions()
    {
        // Keep the attached identity available for ordinary select/copy without
        // replacing an editable draft after a failed read.
        if (SessionIdBox.IsValid() && State().bHasSession)
        { SessionIdBox->SetText(FText::FromString(State().SessionId)); }
        if (SessionIdBox.IsValid() && State().bHandoffPending)
        { SessionIdBox->SetText(FText::GetEmpty()); }
        if (!Options.IsValid()) { return; }
        RebuildDeployment();
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::Overwatch && State().Overwatch.IsValid())
        {
            const TWeakPtr<const FLiveCoreOverwatchOffer> Offer = State().Overwatch;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SNew(SButton)
                .IsEnabled_Lambda([this]() { return !State().bBusy && !State().bUnknown && !State().bHandoffPending; })
                .OnClicked_Lambda([this, Offer]()
                {
                    const auto Pinned = Offer.Pin();
                    if (Pinned && Scene && Scene->Session.IsValid()) { Scene->Session->DeclineOverwatch(*Pinned); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("Send decline now (diagnostic)")))]];
        }
        for (int32 Index = 0; Index < State().Options.Num(); ++Index)
        {
            const auto& Option = State().Options[Index];
            const bool bAvailable = Option.bAvailable;
            if (Option.MovementUnit.IsSet())
            {
                const auto& Unit = Option.MovementUnit.GetValue();
                const bool bPlaced = Unit.Location == ELiveCoreUnitLocation::Battlefield;
                const TCHAR* Where = bPlaced ? TEXT("Battlefield")
                    : Unit.Location == ELiveCoreUnitLocation::Embarked ? TEXT("Embarked") : TEXT("In reserve");
                const FString Detail = FString::Printf(TEXT("%s   /   %d %s"), Where, Unit.ModelIds.Num(),
                    Unit.ModelIds.Num() == 1 ? TEXT("model") : TEXT("models"));
                Options->AddSlot().AutoHeight().Padding(0, 4, 0, 3)
                [SNew(STextBlock).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
                    .Text_Lambda([this, Detail, Index]()
                    {
                        return FText::FromString(Scene && Scene->FocusedOption == Index
                            ? FString(TEXT("Highlighted   /   ")) + Detail : Detail);
                    })];
                if (bPlaced)
                {
                    Options->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
                    [SNew(SButton).Text(FText::FromString(TEXT("Show on board")))
                        .IsEnabled(bAvailable && Warhammer::LiveCore::CanInspect(State()))
                        .OnClicked(this, &SLiveCorePanel::ShowUnit, Index, EditorVersion)];
                }
            }
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SNew(SButton)
                .IsEnabled_Lambda([this, bAvailable]() { return bAvailable && !State().bBusy && !State().bUnknown; })
                .OnClicked(this, &SLiveCorePanel::SubmitOption, Index, EditorVersion)
                [SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("Submit now: ") + Option.Label))]];
        }
    }

#if WITH_DEV_AUTOMATION_TESTS && WITH_E02_AUTOMATION_DRIVER
    TWeakPtr<SEditableTextBox> EndpointForInputProof() const { return EndpointBox; }
#endif

    void ApplyGroundPoint(const FVector2D& Point)
    {
        if (!Scene || Draft.Stage != Warhammer::LiveCore::FDeploymentDraft::EStage::Editing) { return; }
        auto Rows = ReadRows();
        if (!Scene->Aim.Apply(State(), Point, Rows)) { return; }
        // Keep the other edits exactly as typed, including incomplete rows.
        Draft.Rows = MoveTemp(Rows);
        Draft.Error.Reset();
        RebuildDeployment();
    }

    FReply ShowUnit(int32 Index, uint64 Version)
    {
        if (!Scene || Version != EditorVersion || Scene->RenderedProjectionVersion != State().ProjectionVersion ||
            !Scene->RenderedSession.Equals(State().SessionId, ESearchCase::CaseSensitive) ||
            !Scene->RenderedViewer.Equals(State().ViewerPlayerId, ESearchCase::CaseSensitive)) { return FReply::Handled(); }

        const auto Members = Warhammer::LiveCore::FocusMembers(State(), Index);
        if (Members.IsEmpty() || Warhammer::LiveCore::FocusForModel(State(), Members[0]) != Index)
        { return FReply::Handled(); }
        for (int32 Member : Members)
        {
            if (!Scene->ModelTokens.IsValidIndex(Member) || !Scene->ModelTokens[Member].IsValid())
            { return FReply::Handled(); }
        }
        // Preserve the inspected model when it already belongs to this unit.
        Scene->SetSelectedModel(Members.Contains(Scene->SelectedModel) ? Scene->SelectedModel : Members[0]);
        return FReply::Handled();
    }

    FReply SubmitOption(int32 Index, uint64 Version)
    {
        if (Scene && Scene->Session.IsValid() && Version == EditorVersion && State().Options.IsValidIndex(Index))
        {
            // Dispatch can synchronously invalidate the option list.
            const FString Id = State().Options[Index].Id;
            Scene->Session->SelectOfferedOption(Id);
        }
        return FReply::Handled();
    }

    void SessionChanged()
    {
        if (Scene) { Scene->ClearPreview(); }
        Draft.OnSessionChanged(State());
        RefreshOptions();
    }

    void Detach()
    {
        Draft = FDeploymentDraft();
        DeploymentFields.Reset();
        // Slate can retain this widget after it leaves the viewport (for example, focus).
        // Its callbacks must outlive the scene without retaining or dereferencing it.
        Scene = nullptr;
        if (SessionIdBox.IsValid()) { SessionIdBox->SetText(FText::GetEmpty()); }
        if (Options.IsValid()) { Options->ClearChildren(); }
    }

private:
    using FDeploymentDraft = Warhammer::LiveCore::FDeploymentDraft;
    FDeploymentDraft Draft;
    using FDeploymentRow = Warhammer::LiveCore::FDeploymentRow;
    using FWaypointRow = Warhammer::LiveCore::FWaypointRow;
    struct FPointFields
    {
        TSharedPtr<SEditableTextBox> X, Y, Facing;

        FWaypointRow Read() const
        {
            return {X->GetText().ToString(), Y->GetText().ToString(), Facing->GetText().ToString()};
        }
    };
    struct FRowFields
    {
        FString ModelId;
        FPointFields End;
        TArray<FPointFields> Waypoints;
    };
    TArray<FRowFields> DeploymentFields;
    uint64 EditorVersion = 0;
    uint64 EditorProjection = 0;

    TArray<FDeploymentRow> ReadRows() const
    {
        TArray<FDeploymentRow> Rows;
        for (const auto& Fields : DeploymentFields)
        {
            const auto End = Fields.End.Read();
            auto& Row = Rows.Add_GetRef(FDeploymentRow{Fields.ModelId, End.X, End.Y, End.Facing});
            for (const auto& Via : Fields.Waypoints) { Row.Waypoints.Add(Via.Read()); }
        }
        return Rows;
    }

    bool CurrentRow(int32 Index, uint64 Version) const
    {
        return Scene && Draft.Stage == FDeploymentDraft::EStage::Editing && EditorVersion == Version &&
            State().ProjectionVersion == EditorProjection && State().Deployment.IsSet() && DeploymentFields.IsValidIndex(Index) &&
            State().Deployment->Members.IsValidIndex(Index) &&
            DeploymentFields[Index].ModelId.Equals(State().Deployment->Members[Index].ModelId, ESearchCase::CaseSensitive);
    }

    FReply PickCoordinates(int32 Index, int32 Via, uint64 Version)
    {
        if (!CurrentRow(Index, Version) ||
            (Via != INDEX_NONE && !DeploymentFields[Index].Waypoints.IsValidIndex(Via))) { return FReply::Handled(); }
        return Scene->BeginAim(Index, Via);
    }

    FReply ChangeWaypoints(int32 Index, int32 Remove, uint64 Version)
    {
        if (!CurrentRow(Index, Version) || !State().Deployment->IsPathMove()) { return FReply::Handled(); }
        auto Rows = ReadRows();
        auto& Points = Rows[Index].Waypoints;
        if (Remove == INDEX_NONE && Points.Num() < FLiveCoreDeploymentPose::MaxWaypoints)
        {
            Points.AddDefaulted_GetRef().Facing = FString::Printf(TEXT("%.17g"),
                State().Deployment->Members[Index].StartFacingDegrees);
        }
        else if (Points.IsValidIndex(Remove)) { Points.RemoveAt(Remove); }
        else { return FReply::Handled(); }
        Draft.Rows = MoveTemp(Rows);
        Draft.Error.Reset();
        RebuildDeployment();
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    void AddPoint(SVerticalBox& Body, const FWaypointRow& Point, FPointFields* Fields, bool bVia)
    {
        if (!Fields)
        {
            Body.AddSlot().AutoHeight()
            [SNew(SBox).MinDesiredHeight(48)
                [SNew(STextBlock).AutoWrapText(true)
                    .ColorAndOpacity(bVia ? FLinearColor(1.f, 0.78f, 0.35f) : FLinearColor(1.f, 0.65f, 0.88f))
                    .Text(FText::FromString(FString::Printf(TEXT("X %s in    Y %s in    Z 0 in    Facing %s°"),
                        *Point.X, *Point.Y, *Point.Facing)))]];
            return;
        }
        auto Field = [](const TCHAR* Label, const FString& Value, TSharedPtr<SEditableTextBox>& Box)
        {
            return SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 3)
                [SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(FLinearColor(0.66f, 0.8f, 0.91f))]
                + SVerticalBox::Slot().AutoHeight()
                [SAssignNew(Box, SEditableTextBox).SelectAllTextWhenFocused(true).Text(FText::FromString(Value))];
        };
        Body.AddSlot().AutoHeight()
        [SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)[Field(TEXT("X (in)"), Point.X, Fields->X)]
            + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)[Field(TEXT("Y (in)"), Point.Y, Fields->Y)]
            + SHorizontalBox::Slot().FillWidth(1)[Field(TEXT("Facing (°)"), Point.Facing, Fields->Facing)]];
    }

    void AddDeploymentRow(SVerticalBox& Content, const FDeploymentRow& Row, int32 Index, bool bReviewing)
    {
        TSharedPtr<SVerticalBox> Body;
        Content.AddSlot().AutoHeight().Padding(0, 0, 0, 5)
        [SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(0.06f, 0.08f, 0.12f))
            .Padding(7)
            [SAssignNew(Body, SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
                [SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 0, 5, 0)
                    [SNew(STextBlock).AutoWrapText(true)
                        .Text(FText::FromString(FString::Printf(TEXT("%d   %s"), Index + 1, *Row.ModelId)))]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [SNew(SButton).IsFocusable(false)
                        .Visibility(bReviewing ? EVisibility::Hidden : EVisibility::Visible)
                        .Text(FText::FromString(State().Deployment->IsPathMove() ? TEXT("Pick end") : TEXT("Pick X/Y")))
                        .OnClicked(this, &SLiveCorePanel::PickCoordinates, Index, static_cast<int32>(INDEX_NONE), EditorVersion)]
                ]
            ]];
        const auto& Offer = State().Deployment.GetValue();
        if (Offer.IsPathMove())
        {
            const auto& Member = Offer.Members[Index];
            Body->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
            [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.52f, 0.86f, 0.95f))
                .Text(FText::FromString(FString::Printf(TEXT("Start    X %.15g    Y %.15g    Facing %.15g°"),
                    Member.StartInches.X, Member.StartInches.Y, Member.StartFacingDegrees)))];
        }
        FRowFields* Fields = bReviewing ? nullptr : &DeploymentFields.AddDefaulted_GetRef();
        if (Fields) { Fields->ModelId = Row.ModelId; }
        if (Offer.IsPathMove())
        {
            // Reserve the same space in review. A second click must not land on Confirm.
            const auto Controls = bReviewing ? EVisibility::Hidden : EVisibility::Visible;
            for (int32 Via = 0; Via < Row.Waypoints.Num(); ++Via)
            {
                Body->AddSlot().AutoHeight().Padding(0, 4)
                [SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                    [SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("Waypoint %d"), Via + 1)))
                        .ColorAndOpacity(FLinearColor(1.f, 0.78f, 0.35f))]
                    + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
                    [SNew(SButton).Visibility(Controls).IsFocusable(false).Text(FText::FromString(TEXT("Pick X/Y")))
                        .OnClicked(this, &SLiveCorePanel::PickCoordinates, Index, Via, EditorVersion)]
                    + SHorizontalBox::Slot().AutoWidth()
                    [SNew(SButton).Visibility(Controls).Text(FText::FromString(TEXT("Remove")))
                        .OnClicked(this, &SLiveCorePanel::ChangeWaypoints, Index, Via, EditorVersion)]];
                AddPoint(*Body, Row.Waypoints[Via], Fields ? &Fields->Waypoints.AddDefaulted_GetRef() : nullptr, true);
            }
            Body->AddSlot().AutoHeight().Padding(0, 4)
            [SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [SNew(STextBlock).Text(FText::FromString(TEXT("Destination")))]
                + SHorizontalBox::Slot().AutoWidth()
                [SNew(SButton).Visibility(Controls).Text(FText::FromString(TEXT("+ Add waypoint")))
                    .IsEnabled(Row.Waypoints.Num() < FLiveCoreDeploymentPose::MaxWaypoints)
                    .OnClicked(this, &SLiveCorePanel::ChangeWaypoints, Index, static_cast<int32>(INDEX_NONE), EditorVersion)]];
        }
        AddPoint(*Body, {Row.X, Row.Y, Row.Facing}, Fields ? &Fields->End : nullptr, false);
    }

    void RebuildDeployment()
    {
        ++EditorVersion;
        EditorProjection = State().ProjectionVersion;
        if (Scene) { Scene->CancelAim(); }
        Options->ClearChildren();
        DeploymentFields.Reset();
        if (!Scene || !State().Deployment.IsSet() || State().bBusy || State().bUnknown ||
            State().bHandoffPending || Draft.Stage == FDeploymentDraft::EStage::Submitted) { return; }
        const auto& Offer = State().Deployment.GetValue();
        const bool bReviewing = Draft.Stage == FDeploymentDraft::EStage::Review;
        const TCHAR* Title = Offer.IsRapidDisembark() ? TEXT("Rapid Disembark")
            : Offer.IsTacticalDisembark() ? TEXT("Tactical Disembark")
            : Offer.IsStrategicReserves() ? TEXT("Strategic Reserves")
            : Offer.IsDeepStrike() ? TEXT("Deep Strike") : Offer.IsAdvance() ? TEXT("Advance")
            : Offer.IsNormalMove() ? TEXT("Normal Move") : Offer.IsScoutMove() ? TEXT("Scout move")
            : Offer.IsRedeployment() ? TEXT("Redeployment") : TEXT("Deployment");
        const FString Heading = Offer.IsAdvance()
            ? FString::Printf(TEXT("Advance   /   Roll bonus +%d in"), Offer.AdvanceBonusInches)
            : FString(Title);
        const FString ReviewTitle = Offer.IsPathMove()
            ? FString::Printf(TEXT("%s   /   Pink destinations, amber paths. Core checks movement."), *Heading)
            : Offer.IsMovementPlacement() ? FString::Printf(TEXT("%s   /   Pink markers are advisory. Core checks the arrival."), Title)
            : Offer.IsRedeployment() ? TEXT("Pink shows proposed replacements. Core checks placement.")
            : TEXT("Pink preview only. Core checks placement.");
        TSharedPtr<SVerticalBox> Content;
        Options->AddSlot().AutoHeight()
        [SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(0.045f, 0.045f, 0.08f))
            .Padding(8)
            [SAssignNew(Content, SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
                    .Text(FText::FromString(bReviewing ? ReviewTitle
                        : FString::Printf(TEXT("%s  /  %d %s"), *Heading, Offer.Members.Num(), Offer.Members.Num() == 1 ? TEXT("model") : TEXT("models"))))]
            ]];
        for (int32 Index = 0; Index < Offer.Members.Num(); ++Index)
        {
            FDeploymentRow Row;
            Row.ModelId = Offer.Members[Index].ModelId;
            if (Offer.IsPathMove()) { Row.Facing = FString::Printf(TEXT("%.17g"), Offer.Members[Index].StartFacingDegrees); }
            else if (Offer.IsMovementPlacement()) { Row.Facing.Reset(); }
            if (Draft.Rows.IsValidIndex(Index) && Draft.Rows[Index].ModelId.Equals(Row.ModelId, ESearchCase::CaseSensitive))
            { Row = Draft.Rows[Index]; }
            AddDeploymentRow(*Content, Row, Index, bReviewing);
        }
        // Confirm is a separate action below Edit and Cancel.
        Content->AddSlot().AutoHeight()
        [SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)
            [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(bReviewing ? TEXT("Edit draft") : TEXT("Review draft")))
                .OnClicked(this, &SLiveCorePanel::ToggleReview)]
            + SHorizontalBox::Slot().FillWidth(1)
            [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(TEXT("Cancel draft")))
                .OnClicked(this, &SLiveCorePanel::CancelDraft)]];
        if (!bReviewing)
        {
            if (!Draft.Error.IsEmpty())
            {
                Content->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(1.0f, 0.52f, 0.28f))
                    .Text(FText::FromString(Draft.Error))];
            }
        }
        else
        {
            Content->AddSlot().AutoHeight().Padding(0, 10, 0, 0)
            [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(
                Offer.IsPathMove() || Offer.IsMovementPlacement() ? FString::Printf(TEXT("Confirm %s"), Title)
                : Offer.IsRedeployment() ? FString(TEXT("Confirm unit redeployment"))
                : Offer.Members.Num() == 1 ? FString(TEXT("Confirm deployment"))
                    : FString::Printf(TEXT("Confirm all %d placements"), Offer.Members.Num())))
                .OnClicked(this, &SLiveCorePanel::ConfirmDeployment)];
        }
    }

    FReply ToggleReview()
    {
        if (!Scene || !State().Deployment.IsSet()) { return FReply::Handled(); }
        if (Draft.Stage == FDeploymentDraft::EStage::Review)
        {
            Scene->ClearPreview();
            Draft.Edit();
        }
        else
        {
            if (Draft.Review(*State().Deployment, ReadRows()) && !Scene->ShowPreview(Draft))
            {
                Draft.Edit();
                Draft.Error = TEXT("Could not display every marker. Check the board before trying again.");
            }
        }
        RebuildDeployment();
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    FReply CancelDraft()
    {
        if (Scene && State().Deployment.IsSet())
        {
            Scene->ClearPreview();
            Draft = FDeploymentDraft();
            RebuildDeployment();
        }
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    FReply ConfirmDeployment()
    {
        if (!Scene || !Scene->Session || !Scene->HasFullPreview(Draft.Poses.Num()) ||
            Draft.Stage != FDeploymentDraft::EStage::Review || !Draft.Offer.IsSet()) { return FReply::Handled(); }
        // Dispatch can synchronously invalidate the widgets and session offer.
        const auto Offer = *Draft.Offer;
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Scene->ClearPreview();
        if (!Scene->Session->SubmitDeployment(Offer, Poses))
        {
            Draft = FDeploymentDraft();
            Draft.Error = TEXT("Placement was not sent. Review the current offer again.");
            RefreshOptions();
        }
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    const FLiveCoreState& State() const
    {
        if (Scene && Scene->Session.IsValid()) { return Scene->Session->GetState(); }
        static const FLiveCoreState DetachedState = []()
        {
            FLiveCoreState Value;
            Value.bBusy = true;
            Value.Status = TEXT("Client closed.");
            return Value;
        }();
        return DetachedState;
    }
    FLiveCoreScene* Scene = nullptr;
    TSharedPtr<SEditableTextBox> EndpointBox;
    TSharedPtr<SEditableTextBox> SessionIdBox;
    TSharedPtr<SVerticalBox> Options;
};

/** Only this arranged right-hand Slate region owns camera gestures. */
class SLiveCoreCameraSurface : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLiveCoreCameraSurface) {} SLATE_END_ARGS()
    void Construct(const FArguments&, FLiveCoreScene* InScene) { Scene = InScene; SetCanTick(true); }
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100, 100); }
    virtual void Tick(const FGeometry& G, double, float) override { if (Scene) { Scene->UpdateCameraLayout(G); } }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
    {
        const int32 Row = Scene ? Scene->AimingRow() : INDEX_NONE;
        const FString Target = Row != INDEX_NONE && Scene->Aim.ActiveWaypoint() != INDEX_NONE
            ? FString::Printf(TEXT(" waypoint %d"), Scene->Aim.ActiveWaypoint() + 1) : FString();
        const FString Help = Row != INDEX_NONE
            ? FString::Printf(TEXT("%sRow %d%s   |   Click the board for X/Y   |   Esc to cancel"),
                Scene->bMissedGround ? TEXT("Outside the board.   ") : TEXT(""), Row + 1, *Target)
            : HasKeyboardFocus()
            ? TEXT("Board has keyboard focus  |  RMB: orbit  MMB: pan  Wheel: zoom  F: frame")
            : TEXT("Click board for keyboard focus  |  RMB: orbit  MMB: pan  Wheel: zoom  F: frame");
        FSlateDrawElement::MakeText(Elements, Layer, G.ToPaintGeometry(FVector2D(G.GetLocalSize().X, CameraHelpHeight),
            FSlateLayoutTransform(FVector2D(8, 8))), Help,
            FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 11), ESlateDrawEffect::None,
            Row == INDEX_NONE ? FLinearColor::White : FLinearColor(1.0f, 0.65f, 0.88f));
        return Layer + 1;
    }
    void Cancel(bool bDeactivate = true)
    {
        if (Scene) { Scene->CancelAim(); }
        if (bDeactivate) { Policy.FocusChanged(false); } else { Policy.CaptureLost(); }
        if (FSlateApplication::IsInitialized() && HasMouseCaptureByUser(CaptureUser, CapturePointer))
        {
            const auto User = FSlateApplication::Get().GetUser(CaptureUser);
            if (User.IsValid()) { User->ReleaseCapture(CapturePointer); }
        }
    }
    void ApplicationActive(bool bActive)
    {
        if (!bActive) { Cancel(); }
        else { Policy.FocusChanged(HasKeyboardFocus()); }
    }
    void Detach() { Cancel(); Scene = nullptr; }
    virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
    {
        using namespace Warhammer::Migration::E02;
        const FKey Button = E.GetEffectingButton();
        if (Button != EKeys::LeftMouseButton && Button != EKeys::RightMouseButton && Button != EKeys::MiddleMouseButton)
        { return FReply::Unhandled(); }
        if (Policy.Snapshot().Capture.IsSet() && !MatchesCapture(E)) { return FReply::Unhandled(); }
        if (!Scene) { return FReply::Handled(); }
        Policy.FocusChanged(true);
        FReply Reply = FReply::Handled().SetUserFocus(SharedThis(this));
        if (!Scene->CameraNavigation.IsReady()) { return Reply; }
        const auto& State = Scene->Session->GetState();
        // Preserve focus-only primary clicks before setup and during camera proofs.
        const bool bAiming = Scene->AimingRow() != INDEX_NONE;
        if (Button == EKeys::LeftMouseButton && (!Warhammer::LiveCore::CanInspect(State) || (State.Models.IsEmpty() && !bAiming)))
        { return Reply; }
        const auto Pointer = Button == EKeys::LeftMouseButton ? EPointerButton::Primary :
            Button == EKeys::RightMouseButton ? EPointerButton::Secondary : EPointerButton::Middle;
        const auto Effect = Policy.Press(Sample(G, E), Pointer, {});
        if (Effect.bAcquireCapture)
        {
            bAimingAtPress = bAiming;
            CaptureUser = static_cast<int32>(E.GetUserIndex());
            CapturePointer = static_cast<int32>(E.GetPointerIndex());
            Reply.CaptureMouse(SharedThis(this));
        }
        return Reply;
    }
    virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override
    {
        if (!Scene || !Policy.Snapshot().Capture.IsSet()) { return FReply::Unhandled(); }
        if (!MatchesCapture(E)) { return FReply::Unhandled(); }
        if (!HasMouseCaptureByUser(CaptureUser, CapturePointer)) { Policy.FocusChanged(false); return FReply::Handled(); }
        Apply(Policy.Move(Sample(G, E)));
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override
    {
        using namespace Warhammer::Migration::E02;
        if (Policy.Snapshot().Capture.IsSet() && !MatchesCapture(E)) { return FReply::Unhandled(); }
        const FKey Button = E.GetEffectingButton();
        if (Button != EKeys::LeftMouseButton && Button != EKeys::RightMouseButton && Button != EKeys::MiddleMouseButton)
        { return FReply::Handled(); }
        const auto Pointer = Button == EKeys::LeftMouseButton ? EPointerButton::Primary :
            Button == EKeys::RightMouseButton ? EPointerButton::Secondary : EPointerButton::Middle;
        const auto Effect = Policy.Release(Sample(G, E), Pointer, {});
        if (Effect.bRequestWorldPick && Scene && HasMouseCaptureByUser(CaptureUser, CapturePointer))
        { Scene->ClickAt(E.GetScreenSpacePosition(), bAimingAtPress); }
        FReply Reply = FReply::Handled();
        if (Effect.bReleaseCapture) { Reply.ReleaseMouseCapture(); }
        return Reply;
    }
    virtual FReply OnMouseWheel(const FGeometry& G, const FPointerEvent& E) override
    {
        // Editing the endpoint does not silently hand keyboard ownership to the board.
        if (!Scene || !HasKeyboardFocus()) { return FReply::Unhandled(); }
        if (Policy.Snapshot().Capture.IsSet() && !MatchesCapture(E)) { return FReply::Unhandled(); }
        Apply(Policy.Wheel(Sample(G, E), {}, E.GetWheelDelta()));
        return FReply::Handled();
    }
    virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& E) override
    {
        using namespace Warhammer::Migration::E02;
        if (E.GetKey() == EKeys::Escape)
        {
            if (Scene) { Scene->CancelAim(); }
            const auto Effect = Policy.Escape(); FReply Reply = FReply::Handled();
            if (Effect.bReleaseCapture) { Reply.ReleaseMouseCapture(); }
            return Reply;
        }
        if (Scene && E.GetKey() == EKeys::F && !E.IsControlDown() && !E.IsAltDown() && !E.IsShiftDown() && !E.IsCommandDown())
        {
#if WITH_DEV_AUTOMATION_TESTS && WITH_E02_AUTOMATION_DRIVER
            ++FrameKeyEventsForTests;
#endif
            Apply(Policy.KeyCamera(ECameraAction::FrameBoard)); return FReply::Handled();
        }
        return FReply::Unhandled();
    }
    virtual FReply OnFocusReceived(const FGeometry&, const FFocusEvent&) override
    { Policy.FocusChanged(true); Invalidate(EInvalidateWidgetReason::Paint); return FReply::Handled(); }
    virtual void OnFocusLost(const FFocusEvent&) override { Cancel(); Invalidate(EInvalidateWidgetReason::Paint); }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override
    { if (Policy.Snapshot().Capture.IsSet()) { Policy.FocusChanged(false); } }
#if WITH_DEV_AUTOMATION_TESTS && WITH_E02_AUTOMATION_DRIVER
    void BeginInputProof() { PolicyBeforeInputProof = Policy; }
    void EndInputProof()
    {
        Cancel();
        if (PolicyBeforeInputProof.IsSet()) { Policy = PolicyBeforeInputProof.GetValue(); PolicyBeforeInputProof.Reset(); }
    }
    void ObserveInputProof(FLiveCoreCameraInputObservation& Out) const
    {
        const auto& State = Policy.Snapshot();
        Out.bFocused = HasKeyboardFocus(); Out.bPolicyActive = State.bActive;
        Out.bPolicyCapture = State.Capture.IsSet();
        Out.bSlateCapture = HasMouseCaptureByUser(CaptureUser, CapturePointer);
        Out.CaptureOwner = State.Capture.IsSet() ? static_cast<int32>(State.Capture->Owner) : -1;
        Out.CaptureUser = CaptureUser; Out.CapturePointer = CapturePointer;
        Out.FrameKeyEvents = FrameKeyEventsForTests; Out.ConfirmAttempts = State.ConfirmAttempts;
    }
#endif
private:
    bool bAimingAtPress = false;
    bool MatchesCapture(const FPointerEvent& E) const
    { return CaptureUser == static_cast<int32>(E.GetUserIndex()) && CapturePointer == static_cast<int32>(E.GetPointerIndex()); }
    Warhammer::Migration::E02::FPointerSample Sample(const FGeometry& G, const FPointerEvent& E) const
    {
        const FVector2D P = G.AbsoluteToLocal(E.GetScreenSpacePosition());
        Warhammer::Migration::E02::FPointerSample Value;
        Value.ScreenPhysical = E.GetScreenSpacePosition(); Value.ViewportPhysical = P; Value.Logical = P;
        Value.bInsideViewport = P.X >= 0 && P.Y >= CameraHelpHeight && P.X < G.GetLocalSize().X && P.Y < G.GetLocalSize().Y;
        return Value;
    }
    void Apply(const Warhammer::Migration::E02::FInputEffects& Effect)
    {
        using namespace Warhammer::Migration::E02;
        if (!Scene) { return; }
        switch (Effect.CameraAction)
        {
        case ECameraAction::Orbit: Scene->CameraNavigation.Orbit(Effect.LogicalDelta); break;
        case ECameraAction::Pan: Scene->CameraNavigation.Pan(Effect.LogicalDelta); break;
        case ECameraAction::Dolly: Scene->CameraNavigation.Zoom(Effect.DollyDelta); break;
        case ECameraAction::FrameBoard: Scene->FrameBoard(); return;
        default: return;
        }
        Scene->UpdateCamera();
    }
    FLiveCoreScene* Scene = nullptr;
    Warhammer::Migration::E02::FInputPolicy Policy;
    int32 CaptureUser = 0;
    int32 CapturePointer = 0;
#if WITH_DEV_AUTOMATION_TESTS && WITH_E02_AUTOMATION_DRIVER
    uint64 FrameKeyEventsForTests = 0;
    TOptional<Warhammer::Migration::E02::FInputPolicy> PolicyBeforeInputProof;
#endif
};

void FLiveCoreScene::Initialize()
{
    Cube.Reset(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Cylinder.Reset(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    Material.Reset(LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
    if (!Cube.IsValid() || !Cylinder.IsValid() || !Material.IsValid())
    {
        SceneError = TEXT("Required engine display meshes/material are unavailable.");
    }
    else
    {
        TArray<FMaterialParameterInfo> Parameters;
        TArray<FGuid> ParameterIds;
        Material->GetAllVectorParameterInfo(Parameters, ParameterIds);
        if (!Parameters.ContainsByPredicate([](const FMaterialParameterInfo& Value) { return Value.Name == TEXT("Color"); }))
        {
            SceneError = TEXT("Engine display material lacks its required Color parameter.");
        }
    }
    Camera = World()->SpawnActor<ACameraActor>();
    Light = World()->SpawnActor<ADirectionalLight>();
    if (Camera.IsValid())
    {
        Camera->SetFlags(RF_Transient);
        UCameraComponent* Component = Camera->GetCameraComponent();
        Component->ProjectionMode = ECameraProjectionMode::Perspective;
        Component->SetFieldOfView(55.0f);
        Component->SetConstraintAspectRatio(false);
        Component->bOverrideAspectRatioAxisConstraint = true;
        Component->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
        auto& Exposure = Component->PostProcessSettings;
        Exposure.bOverride_AutoExposureMethod = true;
        Exposure.AutoExposureMethod = AEM_Manual;
        Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
        Exposure.AutoExposureApplyPhysicalCameraExposure = false;
        Exposure.bOverride_AutoExposureBias = true;
        Exposure.AutoExposureBias = 0.0f;
        Exposure.bOverride_AutoExposureMinBrightness = true;
        Exposure.AutoExposureMinBrightness = 1.0f;
        Exposure.bOverride_AutoExposureMaxBrightness = true;
        Exposure.AutoExposureMaxBrightness = 1.0f;
        Component->PostProcessBlendWeight = 1.0f;
        Camera->SetActorLocation(FVector(0, -220, 260));
        Camera->SetActorRotation((FVector::ZeroVector - Camera->GetActorLocation()).Rotation());
    }
    else { SceneError = TEXT("Could not create the board camera."); }
    if (Light.IsValid())
    {
        Light->SetFlags(RF_Transient);
        Light->SetActorRotation(FRotator(-55, -35, 0));
        UDirectionalLightComponent* Component = Cast<UDirectionalLightComponent>(Light->GetLightComponent());
        if (Component) { Component->SetIntensity(6.0f); Component->SetCastShadows(false); }
    }
    const TWeakObjectPtr<AWarhammerClientGameMode> WeakOwner = Owner;
    Session->OnChanged.BindLambda([WeakOwner]()
    {
        if (WeakOwner.IsValid())
        {
            // The session client delivers state changes on the game thread.
            AWarhammerClientGameMode* GameMode = WeakOwner.Get();
            if (GameMode->Scene) { GameMode->Scene->Changed(); }
        }
    });
}

void FLiveCoreScene::Attach()
{
    if (bAttached || !Viewport() || !World()->GetFirstPlayerController()) { return; }
    APlayerController* Controller = World()->GetFirstPlayerController();
    Controller->bShowMouseCursor = true;
    Controller->SetIgnoreMoveInput(true);
    Controller->SetIgnoreLookInput(true);
    if (Camera.IsValid()) { Controller->SetViewTarget(Camera.Get()); }
    Panel = SNew(SLiveCorePanel, this);
    const TWeakPtr<FLiveCoreSession> WeakSession = Session;
    CameraSurface = SNew(SLiveCoreCameraSurface, this)
        .Visibility_Lambda([WeakSession]()
        {
            const auto Current = WeakSession.Pin();
            return Current.IsValid() && !Current->GetState().bHandoffPending ? EVisibility::Visible : EVisibility::Hidden;
        });
    Overlay = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(410)[Panel.ToSharedRef()]]
        + SHorizontalBox::Slot().FillWidth(1)
        [SNew(SOverlay)
            + SOverlay::Slot()[CameraSurface.ToSharedRef()]
            + SOverlay::Slot()
            [SNew(SBorder)
                .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                .BorderBackgroundColor(FLinearColor(0.025f, 0.035f, 0.055f, 1.0f))
                .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24)
                .Visibility_Lambda([WeakSession]()
                {
                    const auto Current = WeakSession.Pin();
                    return Current.IsValid() && Current->GetState().bHandoffPending ? EVisibility::Visible : EVisibility::Collapsed;
                })
                [SNew(STextBlock).AutoWrapText(true)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 20))
                    .Text(FText::FromString(TEXT("Private view hidden\nPass control to the next player, then select Ready.")))]]];
    Viewport()->AddViewportWidgetContent(Overlay.ToSharedRef(), 10);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(Panel);
    Controller->SetInputMode(Input);
    const TWeakPtr<SLiveCoreCameraSurface> WeakSurface = CameraSurface;
    ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddLambda([WeakSurface](bool bActive)
    { if (const auto Surface = WeakSurface.Pin()) { Surface->ApplicationActive(bActive); } });
    bAttached = true;
}

FReply FLiveCoreScene::BeginAim(int32 Index, int32 Via)
{
    CancelAim();
    if (!CameraSurface.IsValid() || !CameraNavigation.IsReady() || !CameraError.IsEmpty() ||
        !Aim.Arm(Session->GetState(), Index, Via)) { return FReply::Handled(); }
    // The next board click is a coordinate even when there are no placed tokens.
    return FReply::Handled().SetUserFocus(CameraSurface.ToSharedRef(), EFocusCause::SetDirectly);
}

void FLiveCoreScene::CancelAim()
{
    Aim.Reset();
    bMissedGround = false;
    if (CameraSurface.IsValid()) { CameraSurface->Invalidate(EInvalidateWidgetReason::Paint); }
}

void FLiveCoreScene::ClickAt(const FVector2D& Absolute, bool bAimingAtPress)
{
    const auto& State = Session->GetState();
    if (!Warhammer::LiveCore::CanInspect(State) || !CameraNavigation.IsReady() || !CameraError.IsEmpty()
        || RenderedProjectionVersion != State.ProjectionVersion || RenderedSession != State.SessionId
        || !Viewport() || !Viewport()->Viewport) { return; }
    const auto Widget = Viewport()->GetGameViewportWidget();
    APlayerController* Controller = World()->GetFirstPlayerController();
    if (!Widget.IsValid() || !Controller) { return; }
    const auto& Root = Widget->GetCachedGeometry();
    const FVector2D Size = Root.GetLocalSize();
    if (Size.X <= 0 || Size.Y <= 0) { return; }
    // Use the whole viewport's pixel space, including the panel offset and DPI.
    const FVector2D Pixel = Root.AbsoluteToLocal(Absolute) * FVector2D(Viewport()->Viewport->GetSizeXY()) / Size;
    FVector Origin, Ray;
    if (!Controller->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Origin, Ray)) { return; }
    const bool bAiming = AimingRow() != INDEX_NONE;
    if (bAimingAtPress != bAiming) { return; }
    if (bAiming)
    {
        const auto Point = Warhammer::LiveCore::DeploymentGroundInches(State.BoardBoundsInches, Origin, Ray);
        if (!Point.IsSet())
        {
            bMissedGround = true;
            CameraSurface->Invalidate(EInvalidateWidgetReason::Paint);
            return;
        }
        if (Panel.IsValid()) { Panel->ApplyGroundPoint(*Point); }
        CancelAim();
        return;
    }
    const int32 Hit = Warhammer::LiveCore::PickModel(State, Origin, Ray);
    SetSelectedModel(ModelTokens.IsValidIndex(Hit) && ModelTokens[Hit].IsValid() ? Hit : INDEX_NONE);
}

void FLiveCoreScene::Changed()
{
    // Never carry a click or a token index across a session notification, even
    // when a failed read or a same-revision refresh retains the previous version.
    if (CameraSurface.IsValid()) { CameraSurface->Cancel(false); }
    SetSelectedModel(INDEX_NONE);
    if (Panel.IsValid()) { Panel->SessionChanged(); }
    const auto& State = Session->GetState();
    if (State.bHandoffPending)
    {
        // Privacy is physical presentation teardown as well as an opaque curtain.
        // No old viewer actor, navigation state or capture can survive a handoff.
        if (CameraSurface.IsValid()) { CameraSurface->Cancel(); }
        ClearBoard();
        RenderedSession.Reset(); RenderedViewer.Reset(); RenderedProjectionVersion = 0;
        CameraNavigation = Warhammer::LiveCore::FTabletopCamera(); CameraError.Reset();
        return;
    }
    if (!Warhammer::LiveCore::CanInspect(State))
    {
        const bool bKeepVisible = Warhammer::LiveCore::ShowDeclineSnapshot(
            State, RenderedSession, RenderedViewer, RenderedProjectionVersion);
        for (const auto& Token : ModelTokens) { if (Token.IsValid()) { Token->SetVisibility(bKeepVisible); } }
        return;
    }
    if (RenderedSession != State.SessionId || RenderedProjectionVersion != State.ProjectionVersion)
    {
        RebuildBoard();
    }
}

void FLiveCoreScene::RebuildBoard()
{
    const auto& State = Session->GetState();
    if (!State.BoardBoundsInches.bIsValid) { return; }
    ClearBoard();
    const FVector2D Centre = State.BoardBoundsInches.GetCenter();
    const FVector2D Size = State.BoardBoundsInches.GetSize();
    Box(FVector(0, 0, -1), FVector(Size.X * CmPerInch, Size.Y * CmPerInch, 2), FLinearColor(0.11f, 0.18f, 0.20f));
    for (const auto& Terrain : State.Terrain)
    {
        for (int32 Index = 0; Index < Terrain.PolygonInches.Num(); ++Index)
        {
            const FVector2D A = Terrain.PolygonInches[Index];
            const FVector2D B = Terrain.PolygonInches[(Index + 1) % Terrain.PolygonInches.Num()];
            const FVector From = DisplayPoint(FVector(A.X, A.Y, 0), Centre);
            const FVector To = DisplayPoint(FVector(B.X, B.Y, 0), Centre);
            const FVector Delta = To - From;
            // Thin raised outlines preserve the real polygon boundary; their thickness is cosmetic.
            Box((From + To) * 0.5 + FVector(0, 0, 0.6), FVector(Delta.Size(), 0.8, 1.2),
                FLinearColor(0.45f, 0.53f, 0.60f), Delta.Rotation());
        }
    }
    for (const auto& Objective : State.Objectives)
    {
        Disc(DisplayPoint(Objective.PositionInches, Centre) + FVector(0, 0, 0.35),
            Objective.RadiusInches, 0.7, FLinearColor(0.95f, 0.68f, 0.12f));
    }
    for (const auto& Model : State.Models)
    {
        constexpr double Height = Warhammer::LiveCore::TokenHeightCm;
        ModelTokens.Add(Disc(DisplayPoint(Model.PositionInches, Centre) + FVector(0, 0, Height * 0.5),
            Model.RadiusInches, Height, ModelBlue));
    }
    FBox DisplayBounds(FVector(-Size.X * CmPerInch * 0.5, -Size.Y * CmPerInch * 0.5, -2),
        FVector(Size.X * CmPerInch * 0.5, Size.Y * CmPerInch * 0.5, 2));
    for (const auto& Actor : BoardActors) { if (Actor.IsValid()) { DisplayBounds += Actor->GetComponentsBoundingBox(true); } }
    CameraNavigation.SetBounds(DisplayBounds);
    UpdateCamera();
    RenderedSession = State.SessionId;
    RenderedViewer = State.ViewerPlayerId;
    RenderedProjectionVersion = State.ProjectionVersion;
}

void FLiveCoreScene::Shutdown()
{
    Session->OnChanged.Unbind();
    Session->Shutdown();
    if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle); }
    if (CameraSurface.IsValid()) { CameraSurface->Detach(); }
    if (Panel.IsValid()) { Panel->Detach(); }
    if (Overlay.IsValid() && Viewport()) { Viewport()->RemoveViewportWidgetContent(Overlay.ToSharedRef()); }
    Overlay.Reset();
    Panel.Reset();
    CameraSurface.Reset();
    ClearBoard();
    if (Camera.IsValid()) { Camera->Destroy(); }
    if (Light.IsValid()) { Light->Destroy(); }
}

void FLiveCoreScene::UpdateCameraLayout(const FGeometry& G)
{
    if (Session->GetState().bHandoffPending) { return; }
    if (!Viewport() || !Viewport()->Viewport || !Camera.IsValid() || !World()->GetFirstPlayerController()) { return; }
    const auto ViewportWidget = Viewport()->GetGameViewportWidget();
    if (!ViewportWidget.IsValid()) { return; }
    const FGeometry& Root = ViewportWidget->GetCachedGeometry();
    const FVector2D Logical = Root.GetLocalSize();
    const FIntPoint Pixels = Viewport()->Viewport->GetSizeXY();
    if (Logical.X <= 0 || Logical.Y <= 0 || Pixels.X <= 0 || Pixels.Y <= 0) { return; }
    const FVector2D Scale(Pixels.X / Logical.X, Pixels.Y / Logical.Y);
    const FVector2D Min = Root.AbsoluteToLocal(G.LocalToAbsolute(FVector2D(0, CameraHelpHeight)));
    const FVector2D Max = Root.AbsoluteToLocal(G.LocalToAbsolute(G.GetLocalSize()));
    FSceneViewProjectionData Data;
    ULocalPlayer* Player = World()->GetFirstPlayerController()->GetLocalPlayer();
    if (!Player || !Player->GetProjectionData(Viewport()->Viewport, Data) || !Data.IsValidViewRectangle()) { return; }
    if (!Data.IsPerspectiveProjection() || Data.GetConstrainedViewRect().Min != FIntPoint::ZeroValue || Data.GetConstrainedViewRect().Size() != Pixels)
    { CameraError = TEXT("Camera: a full single-player perspective viewport is required."); return; }
    Warhammer::LiveCore::FCameraLayout Layout;
    Layout.ViewportPixels = FVector2D(Pixels); Layout.PixelsPerLogicalUnit = Scale.Y;
    Layout.SurfacePixels = FBox2D(Min * Scale, Max * Scale);
    Layout.NearClipCm = Data.GetNearPlaneFromProjectionMatrix();
    const auto& Previous = CameraNavigation.GetLayout();
    if (CameraSurface.IsValid() && (!Previous.ViewportPixels.Equals(Layout.ViewportPixels, 0.1) ||
        !Previous.SurfacePixels.Min.Equals(Layout.SurfacePixels.Min, 0.1) || !Previous.SurfacePixels.Max.Equals(Layout.SurfacePixels.Max, 0.1) ||
        !FMath::IsNearlyEqual(Previous.PixelsPerLogicalUnit, Layout.PixelsPerLogicalUnit, 1.e-6)))
    { CameraSurface->Cancel(false); }
    CameraNavigation.SetLayout(Layout);
    CameraError = CameraNavigation.GetError(); UpdateCamera();
}

void FLiveCoreScene::UpdateCamera()
{
    if (Camera.IsValid() && CameraNavigation.IsReady())
    { Camera->SetActorLocationAndRotation(CameraNavigation.GetLocation(), CameraNavigation.GetRotation()); }
}

void FLiveCoreScene::FrameBoard()
{
    if (CameraNavigation.FrameBoard()) { UpdateCamera(); }
    CameraError = CameraNavigation.GetError();
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_E02_AUTOMATION_DRIVER
bool AWarhammerClientGameMode::BeginCameraInputProofForTests(FString& OutError)
{
    check(IsInGameThread());
    FString SuppliedCoreUrl, TestExit;
    if (!FParse::Param(FCommandLine::Get(), TEXT("LiveCoreCameraInputProof")) ||
        !FParse::Param(FCommandLine::Get(), TEXT("LiveCoreCameraInputProofOwnedProcess")) ||
        !FParse::Param(FCommandLine::Get(), TEXT("game")) || !FParse::Param(FCommandLine::Get(), TEXT("unattended")) ||
        !FParse::Value(FCommandLine::Get(), TEXT("TestExit="), TestExit) ||
        !TestExit.Equals(TEXT("Automation Test Queue Empty"), ESearchCase::CaseSensitive) ||
        FParse::Value(FCommandLine::Get(), TEXT("CoreUrl="), SuppliedCoreUrl) ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_ADMIN_TOKEN")).IsEmpty() ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_TOKEN")).IsEmpty() ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_B_TOKEN")).IsEmpty())
    { OutError = TEXT("Camera input proof requires both dedicated-process opt-ins, -game -unattended, exact TestExit, no CoreUrl and no Core credentials."); return false; }
    if (!Scene || !Scene->bAttached || !Scene->Camera.IsValid() || !Scene->CameraSurface.IsValid() ||
        !Scene->Panel.IsValid() || Scene->NavigationBeforeInputProof.IsSet())
    { OutError = TEXT("Live camera surface is unavailable or already owned by an input proof."); return false; }
    const auto& State = Scene->Session->GetState();
    if (State.bHasSession || State.bBusy || State.bUnknown || !State.SessionId.IsEmpty() ||
        !State.RequestId.IsEmpty() || State.AcceptedActionCount != 0)
    { OutError = TEXT("Camera input proof refuses a real, busy or uncertain Core session."); return false; }
    FLiveCoreCameraInputObservation Input;
    Scene->CameraSurface->ObserveInputProof(Input);
    if (Input.bPolicyCapture || Input.bSlateCapture)
    { OutError = TEXT("Camera input proof refuses pre-existing camera capture."); return false; }
    const auto Endpoint = Scene->Panel->EndpointForInputProof().Pin();
    if (!Endpoint.IsValid()) { OutError = TEXT("Endpoint widget is unavailable."); return false; }
    Scene->NavigationBeforeInputProof = Scene->CameraNavigation;
    Scene->CameraBeforeInputProof = Scene->Camera->GetActorTransform();
    Scene->EndpointBeforeInputProof = Endpoint->GetText();
    Scene->CameraErrorBeforeInputProof = Scene->CameraError;
    Scene->CameraSurface->BeginInputProof();
    // Synthetic/advisory presentation bounds only. No Session/DTO/command is created.
    if (!Scene->CameraNavigation.SetBounds(FBox(FVector(-90, -60, -2), FVector(90, 60, 2))) ||
        !Scene->CameraNavigation.IsReady())
    { OutError = TEXT("Synthetic camera layout is not ready."); EndCameraInputProofForTests(); return false; }
    Scene->UpdateCamera(); OutError.Reset(); return true;
}

void AWarhammerClientGameMode::EndCameraInputProofForTests()
{
    check(IsInGameThread());
    if (!Scene || !Scene->NavigationBeforeInputProof.IsSet()) { return; }
    if (Scene->CameraSurface.IsValid()) { Scene->CameraSurface->EndInputProof(); }
    if (Scene->Panel.IsValid())
    {
        if (const auto Endpoint = Scene->Panel->EndpointForInputProof().Pin())
        { Endpoint->SetText(Scene->EndpointBeforeInputProof); }
    }
    Scene->CameraNavigation = Scene->NavigationBeforeInputProof.GetValue();
    Scene->NavigationBeforeInputProof.Reset();
    if (Scene->Camera.IsValid()) { Scene->Camera->SetActorTransform(Scene->CameraBeforeInputProof); }
    Scene->CameraError = Scene->CameraErrorBeforeInputProof;
}

bool AWarhammerClientGameMode::ObserveCameraInputProofForTests(FLiveCoreCameraInputObservation& Out) const
{
    check(IsInGameThread());
    if (!Scene || !Scene->bAttached || !Scene->Camera.IsValid() || !Scene->CameraSurface.IsValid() || !Scene->Panel.IsValid())
    { return false; }
    Out = FLiveCoreCameraInputObservation();
    Out.Surface = Scene->CameraSurface; Out.Endpoint = Scene->Panel->EndpointForInputProof();
    Out.Viewport = Scene->Viewport() ? Scene->Viewport()->GetGameViewportWidget() : TSharedPtr<SViewport>();
    Out.ActorLocation = Scene->Camera->GetActorLocation(); Out.ActorRotation = Scene->Camera->GetActorRotation();
    const auto* Controller = Scene->World()->GetFirstPlayerController();
    Out.bViewTarget = Controller && Controller->GetViewTarget() == Scene->Camera.Get();
    if (const auto Endpoint = Scene->Panel->EndpointForInputProof().Pin())
    { Out.bEndpointFocused = Endpoint->HasKeyboardFocus(); Out.EndpointText = Endpoint->GetText().ToString(); }
    Out.CameraError = Scene->CameraError;
    Out.Focus = Scene->CameraNavigation.GetFocus(); Out.Distance = Scene->CameraNavigation.GetDistance();
    Out.MinimumDistance = Scene->CameraNavigation.GetMinimumDistance();
    Out.MaximumDistance = Scene->CameraNavigation.GetMaximumDistance();
    Out.Azimuth = Scene->CameraNavigation.GetAzimuth(); Out.Elevation = Scene->CameraNavigation.GetElevation();
    const auto& Layout = Scene->CameraNavigation.GetLayout();
    Out.LayoutViewportPixels = Layout.ViewportPixels;
    Out.LayoutSurfaceMin = Layout.SurfacePixels.Min; Out.LayoutSurfaceMax = Layout.SurfacePixels.Max;
    Out.bReady = Scene->CameraNavigation.IsReady(); Scene->CameraSurface->ObserveInputProof(Out);
    const auto& State = Scene->Session->GetState();
    Out.bBusy = State.bBusy; Out.bHasSession = State.bHasSession; Out.bUnknown = State.bUnknown;
    Out.bHasCommandOutcome = State.bLastCommandHasOutcome; Out.bCommandAccepted = State.bLastCommandAccepted;
    Out.bCommandCommitted = State.bLastCommandCommitted; Out.LastHttpStatus = State.LastHttpStatus;
    Out.SessionId = State.SessionId; Out.RequestId = State.RequestId;
    Out.RequestType = State.RequestType;
    for (const auto& Option : State.Options)
    {
        FLiveCoreCameraChoiceObservation Choice;
        Choice.Id = Option.Id; Choice.Label = Option.Label; Choice.bAvailable = Option.bAvailable;
        Out.Options.Add(MoveTemp(Choice));
    }
    Out.SessionStatus = State.Status; Out.SessionError = State.Error; Out.LastOutcomeCode = State.LastOutcomeCode;
    Out.SessionRevision = State.SessionRevision; Out.ProjectionRevision = State.ProjectionRevision;
    Out.ProjectionVersion = State.ProjectionVersion; Out.AcceptedActionCount = State.AcceptedActionCount;
    return true;
}
#endif

AWarhammerClientGameMode::AWarhammerClientGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = nullptr;
    HUDClass = nullptr;
}

AWarhammerClientGameMode::AWarhammerClientGameMode(FVTableHelper& Helper) : Super(Helper) {}
AWarhammerClientGameMode::~AWarhammerClientGameMode() = default;

void AWarhammerClientGameMode::BeginPlay()
{
    Super::BeginPlay();
    Scene = MakeUnique<FLiveCoreScene>(this);
    Scene->Initialize();
}

void AWarhammerClientGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Scene)
    {
        Scene->Attach();
    }
}

void AWarhammerClientGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (Scene) { Scene->Shutdown(); Scene.Reset(); }
    Super::EndPlay(EndPlayReason);
}
