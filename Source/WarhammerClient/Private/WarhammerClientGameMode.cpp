#include "WarhammerClientGameMode.h"

#include "LiveCore/DelayedSpectatorScene.h"
#include "LiveCore/LiveCoreViewport.h"
#include "LiveCore/LiveCoreShootingReview.h"
#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreStratagemReview.h"
#include "LiveCore/LiveCoreArcadePreferences.h"
#include "LiveCore/LiveCoreCamera.h"
#include "LiveCore/LiveCoreDeploymentAim.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreDeploymentGround.h"
#include "LiveCore/LiveCoreDisplayPreferences.h"
#include "LiveCore/LiveCorePreferenceStore.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreGrid.h"
#include "LiveCore/LiveCoreZones.h"
#include "LiveCore/LiveCoreHudLayout.h"
#include "LiveCore/SLiveActionScrollBox.h"
#include "LiveCore/SLiveHudMark.h"
#include "Brushes/SlateColorBrush.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "LiveCore/LiveCoreRosterPresentation.h"
#include "Migration/E02InputPolicy.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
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
#include "Layout/WidgetPath.h"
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
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#endif
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST
#include "Tests/DefenderPanelPilot.h"
#endif
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST && WITH_E02_AUTOMATION_DRIVER
#include "Framework/MetaData/DriverMetaData.h"
#include "Tests/SessionFormPilot.h"
#endif

namespace
{
using Warhammer::LiveCore::CmPerInch;
using Warhammer::LiveCore::DisplayPoint;
constexpr double CameraHelpHeight = Warhammer::LiveCore::HudHelpHeight;
const FLinearColor ObjectiveGold(0.95f, 0.68f, 0.12f);

// The verified attached formation has one oval Leader and circular Bodyguards.
FString AttachedBaseLabel(const TOptional<FLiveCoreEllipse>& Ellipse, double RadiusInches)
{
    return Ellipse
        ? FString::Printf(TEXT("Leader   /   %.4g × %.4g mm oval"), Ellipse->LengthInches * 25.4, Ellipse->WidthInches * 25.4)
        : FString::Printf(TEXT("Bodyguard   /   %.4g mm circle"), 2.0 * RadiusInches * 25.4);
}
}

class SLiveCorePanel;
class SLiveCoreCameraSurface;

struct FLiveCoreScene
{
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST && WITH_E02_AUTOMATION_DRIVER
    static FLiveCoreScene* SessionFormForTests(AWarhammerClientGameMode& Game) { return Game.Scene.Get(); }
#endif
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST
    explicit FLiveCoreScene(const TSharedRef<FLiveCoreSession>& InSession)
        : Session(InSession), Endpoint(InSession->GetState().Endpoint) {}
#endif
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
    // Kept outside the camera fit and the model/preview collections.
    AActor* DrawBoardStrips(const TArray<FTransform>& Strips, const FLinearColor& Colour);
    void DrawTerrainAreas(const FLiveCoreState& State, const FVector2D& Centre);
    TWeakObjectPtr<AActor> ZoneAActor;
    TWeakObjectPtr<AActor> ZoneBActor;
    bool bZonesUnavailable = false;
    bool CanDrawZones() const;
    bool ZonesVisible() const { return ZoneAActor.IsValid() && ZoneBActor.IsValid(); }
    void ClearZones();
    void ToggleZones();
    TWeakObjectPtr<AActor> GridActor;
    int32 GridSpacing = 0;
    bool bGridUnavailable = false;
    bool CanDrawGrid() const;
    void ClearGrid();
    void ChooseGrid(int32 SpacingInches);
    void UpdateGridVisibility();
    // Keep the same local indices as State.Objectives, including failed mesh creation.
    TArray<TWeakObjectPtr<UStaticMeshComponent>> ObjectiveTokens;
    // Parallel to the current projection's placed-model array. Never join by roster position.
    struct FModelToken
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        Warhammer::LiveCore::FModelOwnerCue OwnerCue;
        bool IsVisible() const { return Mesh.IsValid() && Mesh->IsVisible(); }
    };
    TArray<FModelToken> ModelTokens;
    TWeakObjectPtr<AActor> OwnerStripes;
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
    TWeakObjectPtr<UGameViewportClient> CloseSource;
    FDelegateHandle CloseHandle;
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
    void RebuildBoard(const FLiveCoreState& State);
    void Shutdown();
    bool UpdateCameraLayout(const FGeometry& Geometry);
    void UpdateCamera();
    void ResetCameraPose()
    {
        const FVector Start(0, -220, 260);
        if (Camera.IsValid()) { Camera->SetActorLocationAndRotation(Start, (-Start).Rotation()); }
    }
    void FrameBoard();

    Warhammer::LiveCore::FDeploymentAim Aim;
    bool bMissedGround = false;
    int32 AimingRow() const { return Aim.ActiveRow(Session->GetState()); }
    FReply BeginAim(int32 Index, int32 Via);
    void CancelAim();
    bool BoardRay(const FVector2D& Absolute, FVector& Origin, FVector& Ray) const;
    int32 PickMarker(const FVector& Origin, const FVector& Ray) const;
    int32 PickToken(const FVector& Origin, const FVector& Ray, int32& HitCount) const;
    void ClickAt(const FVector2D& Absolute, bool bAimingAtPress);
    Warhammer::LiveCore::FDisplayPreferences DisplayPreferences;
    Warhammer::LiveCore::FPreferenceStore PreferenceStore;
    void SetDisplayPreferences(const Warhammer::LiveCore::FDisplayPreferences& Updated);
    Warhammer::LiveCore::FModelPickCycle PickCycle;
    int32 PickForSelection(const FVector& Origin, const FVector& Ray)
    {
        return PickCycle.Pick(Session->GetState(), Origin, Ray, DisplayPreferences.bCycleOverlappingBases);
    }
    void SetSelectedModel(int32 Index, bool bBoardPick = false)
    {
        if (!bBoardPick) { PickCycle.Reset(); }
        auto TintToken = [this](int32 TokenIndex, bool bSelected)
        {
            if (!ModelTokens.IsValidIndex(TokenIndex)) { return; }
            const auto& Displayed = ModelTokens[TokenIndex];
            if (const auto Token = Displayed.Mesh.Get())
            {
                if (auto Tint = Cast<UMaterialInstanceDynamic>(Token->GetMaterial(0)))
                { Tint->SetVectorParameterValue(TEXT("Color"), Displayed.OwnerCue.Tint(bSelected)); }
            }
        };
        for (int32 Member : FocusedModels) { TintToken(Member, false); }
        TintToken(SelectedModel, false);
        SelectedModel = Index;
        const auto& State = Session->GetState();
        FocusedOption = Warhammer::LiveCore::FocusForModel(State, Index);
        FocusedModels = Warhammer::LiveCore::FocusMembers(State, FocusedOption);
        for (int32 Member : FocusedModels) { TintToken(Member, true); }
        TintToken(SelectedModel, true);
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
                // Even a complete path can fit inside the destination marker on a short move.
                // Raise the advisory line above the pink marker (top at 2.1 cm).
                const double LiftCm = (Member.Rectangle.IsSet() || Member.Ellipse.IsSet() ||
                    Draft.Offer->RequiresSingleMover() || Draft.Offer->IsRangerMove() ||
                    Draft.Offer->IsNormalMove() || Draft.Offer->IsAdvance()) ? 2.2 : 0.0;
                auto Segment = [&](const FVector& To)
                {
                    const FVector Delta = To - From;
                    // A stationary segment still goes to Core. It has no line to draw.
                    if (Delta.IsNearlyZero()) { return true; }
                    return Record(Mesh(Cube.Get(), (From + To) * 0.5 + FVector(0, 0, LiftCm + 0.14),
                        FVector(Delta.Size(), 0.29, 0.16) / 100.0, Delta.Rotation(), Amber));
                };
                for (const auto& Via : End.Waypoints)
                {
                    const FVector Point = DisplayPoint(FVector(Via.PositionInches, 0), Bounds.GetCenter());
                    if (!Segment(Point) || !Record(Disc(Point + FVector(0, 0, LiftCm + 0.4), 0.23, 0.65, Amber)))
                    {
                        ClearPreview();
                        return false;
                    }
                    From = Point;
                }
                if (!Segment(Location)) { break; }
            }
            const FLinearColor Pink(0.97f, 0.12f, 0.72f);
            if (Member.Rectangle.IsSet())
            {
                const auto& Support = Member.Rectangle.GetValue();
                const auto Size = Warhammer::LiveCore::SupportSizeCm(Support.LengthInches, Support.WidthInches);
                const auto Rotation = Warhammer::LiveCore::SupportRotation(End.FacingDegrees, Support.RotationDegrees);
                if (!Record(Box(Location + FVector(0, 0, 1.1), Size, Pink, Rotation))) { break; }
            }
            else if (Member.Ellipse.IsSet())
            {
                if ((!Draft.Offer->IsEllipticalDeployment() && !Draft.Offer->IsEllipticalNormalMove() &&
                     !Draft.Offer->IsEllipticalAdvance() && !Draft.Offer->IsFurySurge() && !Draft.Offer->IsAttachedDeployment()) ||
                    !Record(EllipticalDisc(Location + FVector(0, 0, 1.1), *Member.Ellipse, End.FacingDegrees, Pink))) { break; }
            }
            else if (!Record(Disc(Location + FVector(0, 0, 1.1), Member.RadiusInches, 2.0, Pink))) { break; }
            ++PreviewDestinations;
        }
        if (HasFullPreview(Draft.Poses.Num())) { return true; }
        ClearPreview();
        return false;
    }

    void ClearBoard()
    {
        ClearGrid();
        ClearZones();
        ClearPreview();
        PickCycle.Reset();
        SelectedModel = FocusedOption = INDEX_NONE;
        FocusedModels.Reset();
        ObjectiveTokens.Reset();
        ModelTokens.Reset();
        if (OwnerStripes.IsValid()) { OwnerStripes->Destroy(); }
        OwnerStripes.Reset();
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

    UStaticMeshComponent* Box(const FVector& Position, const FVector& SizeCm, const FLinearColor& Colour,
        const FRotator& Rotation = FRotator::ZeroRotator)
    {
        return Mesh(Cube.Get(), Position, SizeCm / 100.0, Rotation, Colour);
    }

    UStaticMeshComponent* EllipticalDisc(const FVector& Position, const FLiveCoreEllipse& Support,
        double FacingDegrees, const FLinearColor& Colour)
    {
        const FVector SizeCm = Warhammer::LiveCore::SupportSizeCm(Support.LengthInches, Support.WidthInches);
        return Mesh(Cylinder.Get(), Position, SizeCm / 100.0,
            Warhammer::LiveCore::SupportRotation(FacingDegrees, Support.RotationDegrees), Colour);
    }

    UStaticMeshComponent* Disc(const FVector& Position, double RadiusInches, double HeightCm, const FLinearColor& Colour)
    {
        return Mesh(Cylinder.Get(), Position, FVector(2 * RadiusInches * CmPerInch / 100.0,
            2 * RadiusInches * CmPerInch / 100.0, HeightCm / 100.0), FRotator::ZeroRotator, Colour);
    }
};

namespace LiveHud
{
using namespace Warhammer::LiveCore;
const FLinearColor Ink(0.008f, 0.014f, 0.021f);
const FLinearColor Panel(0.015f, 0.026f, 0.036f);
const FLinearColor Layer(0.028f, 0.047f, 0.061f);
const FLinearColor Edge(0.061f, 0.101f, 0.116f);
const FLinearColor Brass(0.94f, 0.637f, 0.278f);
const FLinearColor Ice(0.88f, 0.929f, 0.939f);
const FLinearColor Muted(0.462f, 0.587f, 0.645f);
const FLinearColor Mint(0.217f, 0.874f, 0.733f);
const FLinearColor Warning(1.f, 0.461f, 0.255f);

const FSlateBrush* White()
{
    return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
}

FSlateFontInfo Font(int32 Size, bool bBold = false)
{
    return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
}

TSharedRef<STextBlock> Label(const FString& Text, int32 Size, FLinearColor Color, bool bBold = false)
{
    return SNew(STextBlock).Text(FText::FromString(Text)).ColorAndOpacity(Color).Font(Font(Size, bBold));
}

const FButtonStyle* Button(bool bPrimary = false)
{
    static const auto Make = [](FLinearColor Rest, FLinearColor Hover, FLinearColor Down, FLinearColor Text)
    {
        FButtonStyle Style;
        Style.SetNormal(FSlateColorBrush(Rest)).SetHovered(FSlateColorBrush(Hover))
            .SetPressed(FSlateColorBrush(Down)).SetNormalForeground(Text)
            .SetHoveredForeground(Text).SetPressedForeground(Text)
            .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0, 1, 0, -1));
        return Style;
    };
    static const FButtonStyle Secondary = Make(Edge, FLinearColor(.10f,.19f,.22f), Layer, Ice);
    static const FButtonStyle Primary = Make(Brass, FLinearColor(1.f,.78f,.46f), FLinearColor(.77f,.48f,.16f), Ink);
    return bPrimary ? &Primary : &Secondary;
}

FString Player(const FString& Id)
{
    if (Id.Equals(TEXT("player-a"), ESearchCase::CaseSensitive)) { return TEXT("Player A"); }
    if (Id.Equals(TEXT("player-b"), ESearchCase::CaseSensitive)) { return TEXT("Player B"); }
    return Id;
}
}

// A focus cue inside the existing padding leaves every hit target in place.
class SLiveSessionButton final : public SButton
{
public:
    void Construct(const FArguments& InArgs)
    {
        SButton::Construct(InArgs);
        SetCanTick(false);
    }

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
        FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle& PaintStyle, bool bParentEnabled) const override
    {
        const int32 Last = SButton::OnPaint(Args, Geometry, Cull, Elements, LayerId, PaintStyle, bParentEnabled);
        if (!ShouldBeEnabled(bParentEnabled) || HasAnyUserFocus().Get(EFocusCause::SetDirectly) != EFocusCause::Navigation)
        { return Last; }

        const FVector2f Inset(2.f, 2.f);
        const FVector2f Size = Geometry.GetLocalSize();
        if (Size.X <= 4.f || Size.Y <= 4.f) { return Last; }
        FSlateDrawElement::MakeGeometryOutline(Elements, Last + 1,
            Geometry.ToPaintGeometry(Size - 2.f * Inset, FSlateLayoutTransform(Inset)),
            LiveHud::Brass, ESlateDrawEffect::None, false, 2.f);
        return Last + 1;
    }
};

template <>
struct TWidgetTypeTraits<SLiveSessionButton> : TWidgetTypeTraits<SButton> {};

class SLiveSessionScrollBox final : public SScrollBox
{
public:
    void RevealNavigation(const FWidgetPath& Path)
    {
        const auto Box = Path.FindArrangedWidget(AsShared());
        if (!Box) { return; }
        const auto Target = Path.GetLastWidget();
        if (!Target->IsEnabled() || !Target->SupportsKeyboardFocus()) { return; }

        // Only use the current subtree. A refresh can replace the buttons at the same revision.
        auto Parent = Target->GetParentWidget();
        while (Parent && Parent.Get() != this) { Parent = Parent->GetParentWidget(); }
        if (!Parent) { return; }
        // Use the arranged geometry now. Never queue an old button for the next viewer.
        InternalScrollDescendantIntoView(Box->Geometry, Target, false, EDescendantScrollDestination::IntoView, 4.f);
    }
};

template <>
struct TWidgetTypeTraits<SLiveSessionScrollBox> : TWidgetTypeTraits<SScrollBox> {};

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

    using FHudSize = Warhammer::LiveCore::FLiveHudLayout;
    FHudSize HudSize;
    enum class EPage : uint8 { Orders, Roster, Session };
    EPage Page = EPage::Orders;
    TSharedPtr<SScrollBox> OrdersScroll;
    TSharedPtr<SScrollBox> RosterScroll;
    TSharedPtr<SScrollBox> IntelScroll;
    TSharedPtr<SLiveSessionScrollBox> SessionScroll;
    FLiveCoreWarlordReview ReviewingWarlords;
    TSharedPtr<SVerticalBox> WarlordControls;
    uint64 WarlordVersion = 0;

    virtual void Tick(const FGeometry& G, const double Time, const float Delta) override
    {
        SCompoundWidget::Tick(G, Time, Delta);
        HudSize = Warhammer::LiveCore::ComputeLiveHudLayout(G.GetLocalSize(), G.GetAccumulatedLayoutTransform().GetScale());
    }

    static EVisibility Visible(bool bShow)
    {
        return bShow ? EVisibility::Visible : EVisibility::Collapsed;
    }

    EVisibility PhaseVisibility() const
    {
        // The empty phase is the setup notice. Player, turn and actor have their own line.
        return Visible(Scene && (State().Phase.IsEmpty() || Scene->DisplayPreferences.bShowPhase));
    }

    TSharedRef<SWidget> Header()
    {
        using namespace LiveHud;
        return SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Panel).Padding(16, 8)
        [SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SLiveHudMark)]
            + SHorizontalBox::Slot().AutoWidth().Padding(12, 0, 26, 0).VAlign(VAlign_Center)
            [SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[Label(TEXT("WARHAMMER"), 14, Ice, true)]
                + SVerticalBox::Slot().AutoHeight()[Label(TEXT("TACTICAL TABLE"), 9, Brass, true)]]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 3, 18, 3)
            [SNew(SBox).WidthOverride(1)[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Edge)]]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()
                [SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Mint)
                    .Text_Lambda([this]() { return FText::FromString(State().PlayerHeader()); })]
                + SVerticalBox::Slot().AutoHeight()
                [SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(Ice)
                    .Visibility(this, &SLiveCorePanel::PhaseVisibility)
                    .Text_Lambda([this]() { return FText::FromString(State().Phase.IsEmpty()
                        ? FString(TEXT("Session setup")) : State().Phase.Replace(TEXT("_"), TEXT(" ")).ToUpper()); })]]
            + SHorizontalBox::Slot().FillWidth(1).Padding(16, 0).VAlign(VAlign_Center)
            [SNew(SVerticalBox).Clipping(EWidgetClipping::ClipToBounds)
                + SVerticalBox::Slot().AutoHeight()
                [SNew(STextBlock).ColorAndOpacity(Brass).Font(Font(10, true))
                    .Visibility_Lambda([this]() { return Visible(State().PublicPoints.IsSet() || State().FinalResult.IsSet()); })
                    .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                    .Text_Lambda([this]() { return FText::FromString(Warhammer::LiveCore::PublicPointsSummary(State())); })]
                + SVerticalBox::Slot().AutoHeight()
                [SNew(STextBlock).ColorAndOpacity(Muted).Font(Font(11))
                    .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                    .Text_Lambda([this]()
                    {
                        const auto& Value = State();
                        if (Value.bOpeningDeployment && !Value.TacticalCards.IsEmpty())
                        {
                            const TCHAR* Prefix = Value.OpeningTacticalOwner == TEXT("player-a") ? TEXT("A   /   ") : TEXT("B   /   ");
                            return FText::FromString(Value.ViewerPlayerId == Value.OpeningTacticalOwner
                                ? Prefix + FString::Join(Value.TacticalCards, TEXT("  /  "))
                                : Value.MissionSummary.Replace(TEXT("_"), TEXT(" ")));
                        }
                        return FText::FromString(Value.TacticalCards.IsEmpty()
                            ? Value.MissionSummary.Replace(TEXT("_"), TEXT(" "))
                            : FString::Join(Value.TacticalCards, TEXT("  /  ")));
                    })]]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SHorizontalBox).Visibility_Lambda([this]() { return Visible(State().bHasSession); })
                + SHorizontalBox::Slot().AutoWidth()
                [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(12, 9))
                    .IsEnabled_Lambda([this]() { return Scene && Scene->CameraNavigation.IsReady(); })
                    .OnClicked_Lambda([this]() { if (Scene) { Scene->FrameBoard(); } return FReply::Handled(); })
                    [Label(TEXT("Frame board"), 10, Ice, true)]]
                + SHorizontalBox::Slot().AutoWidth().Padding(6, 0)
                [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(12, 9))
                    .IsEnabled_Lambda([this]() { return Scene && Scene->Session && Scene->Session->CanRefresh(); })
                    .OnClicked_Lambda([this]() { if (Scene && Scene->Session) { Scene->Session->Refresh(); } return FReply::Handled(); })
                    [Label(TEXT("Refresh"), 10, Ice, true)]]
                + SHorizontalBox::Slot().AutoWidth()
                [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(12, 9))
                    .IsEnabled_Lambda([this]() { return Scene && Scene->Session && Scene->Session->CanBeginPlayerHandoff(); })
                    .OnClicked_Lambda([this]() { if (Scene && Scene->Session) { Scene->Session->BeginPlayerHandoff(); } return FReply::Handled(); })
                    [Label(TEXT("Hand off"), 10, Brass, true)]]]];
    }

    TSharedRef<SWidget> Tab(EPage Target, const TCHAR* Name)
    {
        using namespace LiveHud;
        return SNew(SButton).ButtonStyle(Button()).ContentPadding(0)
            .OnClicked_Lambda([this, Target]()
            {
                if (Page != Target) { ArcadeResult.Reset(); }
                Page = Target;
                if (Scene) { Scene->CancelAim(); }
                return FReply::Handled();
            })
            [SNew(SBorder).BorderImage(White()).Padding(8, 11).HAlign(HAlign_Center)
                .BorderBackgroundColor_Lambda([this, Target]() { return Page == Target ? LiveHud::Layer : LiveHud::Ink; })
                [SNew(STextBlock).Text(FText::FromString(Name)).Font(Font(10, true))
                    .ColorAndOpacity_Lambda([this, Target]() { return FSlateColor(Page == Target ? LiveHud::Brass : LiveHud::Muted); })]];
    }

    TOptional<FLiveCoreActionPrompt> SetupPrompt() const
    {
        const auto& View = State();
        const bool bWaiting = View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDeployment ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor;
        const bool bDeploying = View.RequestType.Equals(TEXT("select_deployment_unit"), ESearchCase::CaseSensitive) ||
            View.RequestType.Equals(TEXT("submit_deployment_placement"), ESearchCase::CaseSensitive);
        return View.SetupPrompt(bWaiting && Scene && Scene->Session && Scene->Session->CanBeginPlayerHandoff(),
            bDeploying && Scene && !Scene->bZonesUnavailable && !Scene->ZonesVisible() && Scene->CanDrawZones());
    }

    TSharedRef<SWidget> Orders()
    {
        using namespace LiveHud;
        return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
            [SNew(STextBlock).Font(Font(11, true)).AutoWrapText(true).ColorAndOpacity(Brass)
                .Visibility_Lambda([this]() { return Visible(State().AttackOutcome.IsSet() || State().ChargeOutcome.IsSet() || State().HeroicChargeRoll.IsSet() || State().ShockOutcome.IsSet() || State().HitOutcome.IsSet() || State().WoundOutcome.IsSet() || State().SaveOutcome.IsSet()); })
                .Text_Lambda([this]()
                {
                    if (State().SaveOutcome.IsSet())
                    {
                        const auto& Save = State().SaveOutcome.GetValue();
                        return FText::FromString(FString::Printf(
                            TEXT("Save re-roll   /   %d to %d   /   %s   /   %d CP spent"),
                            Save.Original, Save.Replacement, Save.bSuccessful ? TEXT("Saved") : TEXT("Failed save"), Save.Cost));
                    }
                    if (State().WoundOutcome.IsSet())
                    {
                        const auto& Wound = State().WoundOutcome.GetValue();
                        const TCHAR* LabelText = Wound.bCritical ? TEXT("Critical wound") :
                            (Wound.bSuccessful ? TEXT("Wound") : TEXT("Failed wound"));
                        return FText::FromString(FString::Printf(
                            TEXT("Wound re-roll   /   %d to %d   /   %s   /   %d CP spent"),
                            Wound.Original, Wound.Replacement, LabelText, Wound.Cost));
                    }
                    if (State().HitOutcome.IsSet())
                    {
                        const auto& Hit = State().HitOutcome.GetValue();
                        const TCHAR* LabelText = Hit.bCritical ? TEXT("Critical hit") :
                            (Hit.bSuccessful ? TEXT("Hit") : TEXT("Miss"));
                        return FText::FromString(FString::Printf(TEXT("Previous hit die   /   %d   /   %s"), Hit.Face, LabelText));
                    }
                    if (State().ShockOutcome.IsSet())
                    {
                        const auto& Shock = State().ShockOutcome.GetValue();
                        return FText::FromString(FString::Printf(
                            TEXT("Battle-shock    /    %s\n%s\n%d + %d   %d = %d    /    Leadership %d"),
                            Shock.bPassed ? TEXT("Passed") : TEXT("Failed"), *Shock.UnitId,
                            Shock.Values[0], Shock.Values[1], Shock.Modifier, Shock.Total, Shock.Leadership));
                    }
                    if (State().HeroicChargeRoll)
                    {
                        const auto& Roll = *State().HeroicChargeRoll;
                        return FText::FromString(FString::Printf(
                            TEXT("Into the Fray   /   %d + %d   /   Charge value %d (cap 6)\n%s\n%s"),
                            Roll.First, Roll.Second, Roll.Value, *Roll.UnitId,
                            Roll.bMoveAvailable ? TEXT("Choose a Charge target next.") : TEXT("No Charge Move possible.")));
                    }
                    if (State().ChargeOutcome.IsSet())
                    {
                        const auto& Miss = State().ChargeOutcome.GetValue();
                        return FText::FromString(FString::Printf(
                            TEXT("Charge missed    /    %d + %d = %d\n%s\nNo Charge Move possible."),
                            Miss.Values[0], Miss.Values[1], Miss.Total, *Miss.UnitId));
                    }
                    const auto& Last = State().AttackOutcome;
                    if (!Last.IsSet()) { return FText::GetEmpty(); }
                    return FText::FromString(FString::Printf(
                        TEXT("Re-roll    /    Die %d    %d to %d\nRoll total   %d      Attacks   %d"),
                        Last->Die, Last->Before, Last->After, Last->RollTotal, Last->Attacks));
                })]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
            [Label(TEXT("CURRENT ACTION"), 10, Brass, true)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST
            [SAssignNew(PromptForTests, STextBlock)
#else
            [SNew(STextBlock)
#endif
                .Font(Font(17, true)).AutoWrapText(true).ColorAndOpacity(Ice)
                .Text_Lambda([this]()
                {
                    const auto& V = State();
                    if (V.bBusy) { return FText::FromString(TEXT("Updating…")); }
                    if (V.bUnknown) { return FText::FromString(TEXT("Command unresolved")); }
                    if (V.DecisionPresentation == ELiveCoreDecisionPresentation::GameComplete && V.FinalResult)
                    { return FText::FromString(FString::Printf(TEXT("Game complete   /   Round %lld"), static_cast<long long>(V.FinalResult->BattleRound))); }
                    if (const auto Prompt = SetupPrompt()) { return FText::FromString(Prompt->Title); }
                    if (V.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor ||
                        V.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden)
                    { return FText::FromString(TEXT("Waiting for a decision")); }
                    if (V.RequestType == TEXT("select_movement_unit")) { return FText::FromString(TEXT("Choose a unit to move")); }
                    if (V.RequestType.Equals(TEXT("select_fight_activation"), ESearchCase::CaseSensitive))
                    { return FText::FromString(TEXT("Choose a fighter")); }
                    if (V.CurrentHeroicCharge()) { return FText::FromString(TEXT("Into the Fray   /   Charge")); }
                    if (V.RequestType.Equals(TEXT("select_charging_unit"), ESearchCase::CaseSensitive))
                    { return FText::FromString(TEXT("Choose a charging unit")); }
                    if (V.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive))
                    { return FText::FromString(TEXT("Choose a shooter")); }
                    if (V.RequestType.Equals(TEXT("select_shooting_type"), ESearchCase::CaseSensitive))
                    { return FText::FromString(TEXT("Choose a shooting type")); }
                    if (V.RequestType == TEXT("select_movement_action")) { return FText::FromString(TEXT("Choose movement")); }
                    if (V.BattleFocus) { return FText::FromString(TEXT("Battle Focus")); }
                    if (V.Deployment && V.Deployment->IsFurySurge()) { return FText::FromString(TEXT("Surge move")); }
                    if (V.FuryReaction.IsSet())
                    { return FText::FromString(V.FuryReaction->DistanceInches > 0 ? TEXT("Surge target") : TEXT("Goaded to Fury")); }
                    if (V.RangerReaction.IsSet()) { return FText::FromString(TEXT("Path of the Outcast")); }
                    if (V.CurrentMovementOrder()) { return FText::FromString(TEXT("Choose the first reaction")); }
                    if (V.bEndTurnScoring) { return FText::FromString(TEXT("End of turn scoring")); }
                    if (V.CurrentResolveTargets()) { return FText::FromString(TEXT("Which target resolves first?")); }
                    if (V.WeaponGroups.IsSet()) { return FText::FromString(TEXT("Choose a weapon to resolve")); }
                    if (V.AttackDice.IsSet()) { return FText::FromString(TEXT("Re-roll one attack die")); }
                    if (V.FightStart.IsSet()) { return FText::FromString(V.FightStart->Ability); }
                    if (V.FightStratagem.IsSet())
                    {
                        if (V.FightStratagem->bResilience) { return FText::FromString(TEXT("Frenzied Resilience")); }
                        return FText::FromString(V.FightStratagem->bClarity ? TEXT("Apoplectic Clarity") : TEXT("Hack and Slash"));
                    }
                    if (V.Impact.IsSet()) { return FText::FromString(TEXT("Crushing Impact")); }
                    if (V.ChargeTarget.IsSet())
                    { return FText::FromString(V.ChargeTarget->BothOptionId.IsEmpty() ? TEXT("Choose a Charge target") : TEXT("Choose Charge targets")); }
                    if (V.ScoutAllocation.IsSet()) { return FText::FromString(TEXT("Choose a defending Scout")); }
                    if (V.MissionReplacement.IsSet()) { return FText::FromString(TEXT("End of Command")); }
                    if (V.NewOrders.IsSet()) { return FText::FromString(TEXT("New Orders")); }
                    if (V.CurrentBlessings()) { return FText::FromString(TEXT("Blessings of Khorne")); }
                    if (V.CurrentPunishment()) { return FText::FromString(TEXT("Punishment")); }
                    if (V.CurrentAbilityModes()) { return FText::FromString(TEXT("Choose an ability mode")); }
                    if (V.CurrentUnshakeable()) { return FText::FromString(TEXT("Unshakeable Opponents")); }
                    if (V.TacticalDraw.IsSet()) { return FText::FromString(TEXT("Draw Tactical missions")); }
                    if (const auto* Die = V.CurrentShootingDie()) { return FText::FromString(Die->Title); }
                    if (const auto* Choice = V.CurrentShootingAllocation()) { return FText::FromString(Choice->Title); }
                    if (V.ScoutAttackRoll.IsSet())
                    { return FText::FromString(V.ScoutAttackRoll->bWound ? TEXT("Bolt rifle wound roll") : TEXT("Bolt rifle hit roll")); }
                    if (V.OverwatchArmour.IsSet() || V.ScoutArmour.IsSet()) { return FText::FromString(TEXT("Armour save")); }
                    if (V.SaveRoll.IsSet()) { return FText::FromString(TEXT("Invulnerable save")); }
                    if (V.WoundRoll.IsSet()) { return FText::FromString(TEXT("Melee wound roll")); }
                    if (V.HitRoll.IsSet()) { return FText::FromString(TEXT("Melee hit roll")); }
                    if (V.ChargeRoll.IsSet()) { return FText::FromString(TEXT("Charge roll")); }
                    if (V.AttackCount.IsSet()) { return FText::FromString(TEXT("Number of attacks")); }
                    if (V.DecisionPresentation == ELiveCoreDecisionPresentation::CoteriePledge)
                    { return FText::FromString(ReviewingPledge.Matches(V) ? TEXT("Review pledge") : TEXT("Coterie pledge")); }
                    if (LiveCoreProtocol::CanDeclineInsaneBravery(V))
                    {
                        if (ReviewingStratagem.MatchesInsaneBravery(V)) { return FText::FromString(TEXT("Review Insane Bravery")); }
                        return FText::FromString(ReviewingStratagem.Matches(V) ? TEXT("Review decline") : TEXT("Insane Bravery"));
                    }
                    if (LiveCoreProtocol::CanDeclineRapidIngress(V))
                    {
                        if (ReviewingStratagem.MatchesRapidIngress(V)) { return FText::FromString(TEXT("Review Rapid Ingress")); }
                        return FText::FromString(ReviewingStratagem.Matches(V) ? TEXT("Review decline") : TEXT("Rapid Ingress"));
                    }
                    if (V.RapidPlacement) { return FText::FromString(TEXT("Rapid Ingress   /   Place vehicle")); }
                    if (V.HeroicIntervention)
                    {
                        if (ReviewingStratagem.MatchesIntoTheFray(V)) { return FText::FromString(TEXT("Review Into the Fray")); }
                        return FText::FromString(ReviewingStratagem.Matches(V) ? TEXT("Review decline") : TEXT("Heroic Intervention"));
                    }
                    if (V.Overwatch && LiveCoreProtocol::ReviewableStratagem(V))
                    { return FText::FromString(ReviewingStratagem.Matches(V) ? TEXT("Review Fire Overwatch") : TEXT("Fire Overwatch")); }
                    if (V.Counteroffensive && LiveCoreProtocol::ReviewableStratagem(V))
                    { return FText::FromString(ReviewingStratagem.Matches(V) ? TEXT("Review Counteroffensive") : TEXT("Counteroffensive")); }
                    if (V.Melee)
                    { return FText::FromString(ReviewingMelee.Pin() == V.Melee ? TEXT("Review melee") : TEXT("Declare melee")); }
                    if (V.Shooting)
                    { return FText::FromString(ReviewingShot.Matches(V.Shooting) ? TEXT("Review shooting") : TEXT("Declare shooting")); }
                    if (V.Deployment.IsSet() && V.Deployment->IsConsolidate()) { return FText::FromString(TEXT("Consolidate")); }
                    if (V.Deployment.IsSet()) { return FText::FromString(V.Deployment->IsPathMove() ? TEXT("Plan a path") : TEXT("Place models")); }
                    return FText::FromString(V.Options.IsEmpty() ? TEXT("Decision status") : TEXT("Choose an option"));
                })]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST
            [SAssignNew(DetailForTests, STextBlock)
#else
            [SNew(STextBlock)
#endif
                .Font(Font(11)).ColorAndOpacity(Muted).AutoWrapText(true).Text_Lambda([this]()
                {
                    const auto& Value = State();
                    if (const auto Prompt = SetupPrompt())
                    {
                        if (Value.OpeningScoutsBattleShocked.IsSet() &&
                            Value.DecisionPresentation != ELiveCoreDecisionPresentation::ScoutMovementPending)
                        {
                            return FText::FromString(Value.OpeningScoutShockSummary() + TEXT("\n\n") + Prompt->Detail);
                        }
                        if (Value.HasOpeningScoutDie())
                        {
                            const auto& Die = Value.OpeningScoutSave ? Value.OpeningScoutSave :
                                Value.OpeningScoutWound ? Value.OpeningScoutWound : Value.OpeningScoutHit;
                            return FText::FromString(FString::Printf(TEXT("Attack %d   /   %s die   /   %d\n\n%s"),
                                Value.OpeningScoutAttack, Value.OpeningScoutSave ? TEXT("Armour") : Value.OpeningScoutWound ? TEXT("Wound") : TEXT("Hit"),
                                Die.GetValue(), Prompt->Detail));
                        }
                        const FString TacticalSummary = Value.OpeningTacticalSummary();
                        if (!TacticalSummary.IsEmpty())
                        {
                            return FText::FromString(TacticalSummary + TEXT("\n\n") + Prompt->Detail);
                        }
                        return FText::FromString(Prompt->Detail);
                    }
                        switch (Value.DecisionPresentation)
                        {
                        case ELiveCoreDecisionPresentation::GameComplete:
                            return FText::FromString(Warhammer::LiveCore::FinalResultDetails(Value) +
                                TEXT("\nRead-only. Inspect the final board or hand off to the other player."));
                        case ELiveCoreDecisionPresentation::OpeningFirstUnitPlaced:
                            return FText::FromString(TEXT("Inspect the five deployed Scouts. Player A's selection is pending."));
                        case ELiveCoreDecisionPresentation::OpeningAlphaPlacementPending:
                            return FText::FromString(TEXT("Hand off to Player A for placement."));
                        case ELiveCoreDecisionPresentation::OpeningAlphaPlaced:
                            return FText::FromString(TEXT("Player A deployed a unit. Inspect the board."));
                        case ELiveCoreDecisionPresentation::OpeningPlacementPending:
                            return FText::FromString(TEXT("Hand off to Player B to place the five Scouts."));
                        case ELiveCoreDecisionPresentation::BattleFormationsComplete:
                            return FText::FromString(TEXT("Player B deploys first. No deployment request has been submitted."));
                        case ELiveCoreDecisionPresentation::NoPending:
                            return FText::FromString(TEXT("Core reports no pending decision."));
                        case ELiveCoreDecisionPresentation::Hidden:
                            return FText::FromString(TEXT("Core has hidden the pending decision from this viewer. No hidden details are displayed."));
                        case ELiveCoreDecisionPresentation::Melee:
                            return FText::FromString(ReviewingMelee.Pin() == Value.Melee
                                ? TEXT("Confirm to send the selected profile and all its attacks to Core.")
                                : TEXT("Choose one profile. All attacks go to the engaged target."));
                        case ELiveCoreDecisionPresentation::Shooting:
                            if (Value.Shooting && Value.Shooting->IsInPhaseSquad() && !ReviewingShot.Matches(Value.Shooting))
                            {
                                if (Value.Shooting->bOpeningScoutDeclaration)
                                {
                                    if (Value.Shooting->ViewerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive))
                                    {
                                        if (Value.Shooting->AllowsReturnSubset())
                                        {
                                            return FText::FromString(FString::Printf(
                                                TEXT("Normal shooting   /   Choose rifles to target Player A's Scouts or hold fire. Selected %d of %d."),
                                                SelectedShots.Num(), Value.Shooting->EligibleCount));
                                        }
                                        return FText::FromString(FString::Printf(
                                            TEXT("Normal shooting   /   Select all eligible rifles to target Player A's Scouts. Selected %d of %d."),
                                            SelectedShots.Num(), Value.Shooting->EligibleCount));
                                    }
                                    return FText::FromString(FString::Printf(
                                        TEXT("Normal shooting   /   Choose one to five rifles to target Player B's Scouts or hold fire. Selected %d of 5."),
                                        SelectedShots.Num()));
                                }
                                if (Value.Shooting->bReserveShooter)
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("Normal shooting   /   Choose weapons or hold fire. Selected %d of %d."),
                                        SelectedShots.Num(), Value.Shooting->EligibleCount));
                                }
                                if (Value.Shooting->UsesSplitFire())
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("Normal shooting   /   Choose one target per rifle, or hold fire. Select again to remove. Selected %d of %d."),
                                        TargetedShots.Num(), Value.Shooting->EligibleCount));
                                }
                                if (Value.Shooting->EligibleCount == 1)
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("Normal shooting   /   Select the rifle or hold fire. Selected %d of 1."), SelectedShots.Num()));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("%s shooting   /   Select rifles by position or hold fire. Selected %d of %d."),
                                    Value.Shooting->IsAssault() ? TEXT("Assault") : TEXT("Normal"), SelectedShots.Num(), Value.Shooting->EligibleCount));
                            }
                            if (Value.Shooting && Value.Shooting->bOverwatchSnap)
                            {
                                return FText::FromString(ReviewingShot.Matches(Value.Shooting)
                                    ? FString::Printf(TEXT("Snap Shooting   /   Check your selection (%d of %d) before confirming."),
                                        SelectedShots.Num(), Value.Shooting->EligibleCount)
                                    : FString::Printf(TEXT("Fire Overwatch   /   Toggle rifles for Snap Shooting. Selected %d of %d."),
                                        SelectedShots.Num(), Value.Shooting->EligibleCount));
                            }
                            return FText::FromString(ReviewingShot.Matches(Value.Shooting)
                                ? (ReviewingShot.Holding()
                                    ? TEXT("Confirm to declare no attacks for this shooter.")
                                    : TEXT("Confirm to send this declaration to Core."))
                                : (Value.Shooting && Value.Shooting->EligibleCount > 1
                                    ? TEXT("Choose weapons or hold fire. Review before sending.")
                                    : TEXT("Review the available shot or hold fire.")));
                        case ELiveCoreDecisionPresentation::CoteriePledge:
                            if (!LiveCoreProtocol::CanReviewPledge(Value)) { return FText::GetEmpty(); }
                            return FText::FromString(FString::Printf(
                                TEXT("Coterie of the Conceited   /   Round %lld\n%s."),
                                static_cast<long long>(Value.CoteriePledge->Round), *Value.CoteriePledge->Label));
                        case ELiveCoreDecisionPresentation::ParameterizedUnsupported:
                            if (Value.RequestType.Equals(TEXT("submit_faction_rule_battle_round_quantity"), ESearchCase::CaseSensitive))
                            { return FText::FromString(TEXT("Unsupported quantity request. This client needs Player A's round-one Coterie pledge on Core 49.4.0.")); }
                            if (Value.BattleFocus && Value.BattleFocus->bPathPending)
                            {
                                const auto& Focus = Value.BattleFocus.GetValue();
                                const TCHAR* Choice = !Focus.ShadowsDigest.IsEmpty() ? TEXT("Flitting Shadows") : TEXT("Swift as the Wind");
                                return FText::FromString(FString::Printf(
                                    TEXT("%s   /   Normal Move\n%s selected for %s.\nCore awaits paths. The editor cannot submit this granted move."),
                                    *Value.ViewerPlayerId, Choice, *Focus.UnitId));
                            }
                            if (Value.RangerReaction.IsSet() && Value.RangerReaction->bPathPending)
                            {
                                const auto& Reaction = Value.RangerReaction.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("%s    /    Normal Move up to %d in\nCore awaits a path (surge_move). This path is outside the supported editor."),
                                    *Reaction.UnitId, Reaction.DistanceInches));
                            }
                            if (Value.RequestType == TEXT("submit_melee_declaration"))
                            { return FText::FromString(TEXT("Unsupported melee offer. This editor needs one fighter with two fixed profiles on one weapon and one engaged target, without extra selections.")); }
                            if (Value.RequestType == TEXT("submit_shooting_declaration") &&
                                Value.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive))
                            { return FText::FromString(TEXT("Core requests a shooting declaration during Movement. This editor cannot submit it.")); }
                            if (Value.RequestType == TEXT("submit_shooting_declaration"))
                            { return FText::FromString(TEXT("Unsupported declaration. Normal shooting supports one to three weapons between single models, or one eligible long rifle from A’s five Rangers against B’s Forgefiend. On 49.4, a supported five-model Scout squad can also declare Normal or Assault shooting against another Scout squad. B’s round-two Normal reply can split fire between Scouts and Deep Strike. A’s arriving drop carbines or heavy cannon can fire at B’s Scouts in round two.")); }
                            if (Value.RequestType == TEXT("submit_placement_proposal"))
                            { return FText::FromString(TEXT("Unsupported placement. Round one supports one passenger using Tactical Disembark before transport movement or Rapid Disembark after a Normal Move. In round two, Deep Strike and Strategic Reserves support up to five models on 49.4. Use an unattached, unsplit unit with circular bases.")); }
                            if (Value.RequestType == TEXT("submit_movement_proposal"))
                            { return FText::FromString(TEXT("Unsupported movement offer. Normal Move and Advance support ordinary ground models with circular bases. Both also support one centered rectangle or ellipse on a direct ground path. Fall Back needs A's ordinary round-two offer with one ground vehicle per player. Charge Move supports one ground model with one committed target. On Core 49.4.0 a single rectangular vehicle can commit to one or both of two reachable enemies. Pile In requires a 3-inch offer and one ground model per side. Consolidate supports staying in place for two surviving vehicles or for B after A loses its vehicle. Five Rangers can use Flitting Shadows or Swift as the Wind for a Normal Move. Attachments are unsupported.")); }
                            if (Value.RequestType == TEXT("submit_scout_move"))
                            { return FText::FromString(TEXT("Unsupported Scout move. This editor needs one standard Scout unit of up to five placed circular models on the ground, without attachments or splits.")); }
                            if (Value.RequestType == TEXT("submit_redeploy_placement"))
                            { return FText::FromString(TEXT("Unsupported redeployment. This editor requires a standard offer for up to five placed circular models in one unattached, unsplit unit on the ground.")); }
                            if (Value.RequestType == TEXT("submit_deployment_placement"))
                            { return FText::FromString(TEXT("Ordinary deployment supports one unattached, unsplit unit with up to five circular models or a single model with a centered rectangle or ellipse. Rectangles and ellipses require matching polygonal zones without cutouts.")); }
                            return FText::FromString(TEXT("This visible decision needs an editor that this preview does not yet support.\nDecision: ") + Value.RequestType);
                        case ELiveCoreDecisionPresentation::OtherActor:
                            return FText::FromString(TEXT("This visible decision belongs to a different actor. This preview cannot submit it."));
                        case ELiveCoreDecisionPresentation::UnsupportedActor:
                            return FText::FromString(TEXT("This visible decision has no supported player actor for this preview."));
                        case ELiveCoreDecisionPresentation::InsaneBravery:
                        {
                            if (!LiveCoreProtocol::CanDeclineInsaneBravery(Value)) { return FText::GetEmpty(); }
                            const auto& Offer = *Value.InsaneBravery;
                            if (Offer.Opening)
                            {
                                return FText::FromString(Value.OpeningScoutPrompt + (ReviewingStratagem.Matches(Value)
                                    ? TEXT("\nDecline Insane Bravery for 0 CP? Core resolves Battle-shock. Cancel to go back.")
                                    : TEXT("\nOnly the free decline is available. Core will resolve Battle-shock.")));
                            }
                            const FString Leader = FString::Printf(TEXT("%s    /    %d of %d wounds remaining\n"),
                                *Offer.UnitName, Offer.Wounds.Remaining, Offer.Wounds.Starting);
                            if (ReviewingStratagem.MatchesInsaneBravery(Value))
                            {
                                return FText::FromString(Leader + TEXT("Spend 1 CP to pass this Leader's Battle-shock test automatically?\n")
                                    TEXT("Once per battle. Core checks the target and cost. Cancel to go back."));
                            }
                            if (ReviewingStratagem.Matches(Value))
                            {
                                return FText::FromString(Leader + TEXT("Decline Insane Bravery for 0 CP?\n")
                                    TEXT("Core resolves Battle-shock. Cancel to go back."));
                            }
                            if (LiveCoreProtocol::ReviewableInsaneBravery(Value))
                            {
                                return FText::FromString(Leader + TEXT("B's Command phase. Use once per battle to pass this Leader's ")
                                    TEXT("Battle-shock test automatically for 1 CP, or decline for 0 CP."));
                            }
                            return FText::FromString(Leader + FString::Printf(
                                TEXT("B's Command phase. Insane Bravery automatically passes a Battle-shock test for a base cost of %d CP.\n")
                                TEXT("Only the free decline is available here."), Offer.BaseCost));
                        }
                        case ELiveCoreDecisionPresentation::RapidIngress:
                            if (!LiveCoreProtocol::CanDeclineRapidIngress(Value)) { return FText::GetEmpty(); }
                            if (ReviewingStratagem.MatchesRapidIngress(Value))
                            {
                                return FText::FromString(TEXT("Propose CORE Vehicle Monster from Strategic Reserves?\n")
                                    TEXT("If Core accepts, you spend 1 CP now, before placement.\n")
                                    TEXT("You must then place the vehicle before B can continue."));
                            }
                            if (ReviewingStratagem.Matches(Value))
                            {
                                return FText::FromString(TEXT("Decline Rapid Ingress for this window?\n")
                                    TEXT("You spend 0 CP and bring in no unit. Cancel to go back."));
                            }
                            if (LiveCoreProtocol::ReviewableRapidIngress(Value))
                            {
                                return FText::FromString(TEXT("End of B's Movement. Decline for free or propose CORE Vehicle Monster.\n")
                                    TEXT("Core checks the target. Acceptance spends 1 CP before a required placement."));
                            }
                            return FText::FromString(FString::Printf(
                                TEXT("End of B's Movement. A may decline for 0 CP.\n")
                                TEXT("Rapid Ingress brings in a unit from Strategic Reserves for a base cost of %d CP. ")
                                TEXT("This client cannot select or place the unit here."), Value.RapidIngress->BaseCost));
                        case ELiveCoreDecisionPresentation::HeroicIntervention:
                            if (!Value.HeroicIntervention) { return FText::GetEmpty(); }
                            if (ReviewingStratagem.MatchesIntoTheFray(Value))
                            {
                                return FText::FromString(TEXT("Propose Khârn the Betrayer for Into the Fray?\n")
                                    TEXT("1 CP base + 1 CP for this mode. If accepted, you spend 2 CP and have 0 CP left.\n")
                                    TEXT("Core checks eligibility. You choose the charge separately."));
                            }
                            if (ReviewingStratagem.Matches(Value))
                            {
                                return FText::FromString(TEXT("Decline Heroic Intervention for this window?\n")
                                    TEXT("You spend 0 CP. Core resumes the opponent's Charge phase. Cancel to go back."));
                            }
                            if (LiveCoreProtocol::ReviewableIntoTheFray(Value))
                            {
                                return FText::FromString(TEXT("End of the opponent's Charge phase.\n")
                                    TEXT("Propose Khârn the Betrayer for 2 CP or decline for free.\n")
                                    TEXT("Core checks eligibility. Leap to Defend is unavailable in this client."));
                            }
                            return FText::FromString(FString::Printf(
                                TEXT("End of the opponent's Charge phase.\nBase cost to use is %d CP. Paid choices are unavailable here.\n")
                                TEXT("Declining costs 0 CP."), Value.HeroicIntervention->BaseCost));
                        case ELiveCoreDecisionPresentation::Counteroffensive:
                            if (!Value.Counteroffensive) { return FText::GetEmpty(); }
                            if (!Value.Counteroffensive->bDiagnostic)
                            {
                                if (LiveCoreProtocol::ReviewableStratagem(Value))
                                {
                                    const auto& Offer = *Value.Counteroffensive;
                                    return FText::FromString(FString::Printf(
                                        TEXT("B's Fight phase. B has fought. A's Lord of Skulls can fight next.\n")
                                        TEXT("Target    %s\nA has %d CP    /    Cost %d CP\n%s"),
                                        *Offer.EligibleUnitId, Value.PublicPoints->CommandA, Offer.Cost,
                                        ReviewingStratagem.Matches(Value)
                                            ? TEXT("Confirm to spend the CP on this unit. Cancel to go back.")
                                            : TEXT("Review before spending. Decline to keep your CP.")));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("Counteroffensive   /   %d CP\nB's Fight phase. B has fought. A may respond.\n")
                                    TEXT("A's eligible Lord of Skulls    %s\n")
                                    TEXT("Decline without spending CP. Target selection is unavailable."),
                                    Value.Counteroffensive->Cost, *Value.Counteroffensive->EligibleUnitId));
                            }
                            return FText::FromString(TEXT("This Counteroffensive response requires a retired Core version."));
                        case ELiveCoreDecisionPresentation::Overwatch:
                            if (!Value.Overwatch) { return FText::GetEmpty(); }
                            if (!Value.Overwatch->bDiagnostic)
                            {
                                if (const auto* Target = LiveCoreProtocol::ReviewableStratagem(Value))
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("End of A's Movement. B may respond.\nProposed shooter    %s\n")
                                        TEXT("B has %d CP    /    Cost %d CP\nCore checks eligibility on submission.\n%s"),
                                        *Target->UnitId, Value.PublicPoints->CommandB, Target->Cost,
                                        ReviewingStratagem.Matches(Value)
                                            ? TEXT("Confirm to propose this unit. Cancel to go back.")
                                            : TEXT("Review before spending. Decline to keep your CP.")));
                                }
                                return FText::FromString(TEXT("Fire Overwatch   /   Optional response\n")
                                    TEXT("Movement is paused. Decline without spending CP. Target selection is unavailable."));
                            }
                            return FText::FromString(TEXT("This Fire Overwatch response requires a retired Core version."));
                        case ELiveCoreDecisionPresentation::Deployment:
                            if (Value.RapidPlacement)
                            {
                                return FText::FromString(TEXT("CORE Vehicle Monster   /   1 CP already spent. B waits.\n")
                                    TEXT("Pick or type X/Y in inches and facing in degrees. Review the advisory preview, then confirm. Core checks placement."));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsRapidDisembark())
                            {
                                return FText::FromString(FString::Printf(TEXT("Rapid Disembark from %s after a Normal Move\nPick or type X/Y in inches, then enter facing in degrees. Core checks the position. Success ends this passenger's activation."),
                                    *Value.Deployment->TransportUnitId));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsTacticalDisembark())
                            {
                                return FText::FromString(FString::Printf(TEXT("Disembark from %s\nEnter X/Y in inches and facing in degrees. Core checks Tactical availability before allowing Combat."),
                                    *Value.Deployment->TransportUnitId));
                            }
                            if (Value.Deployment && Value.Deployment->RequiresArrivalChoice())
                            {
                                return FText::FromString(TEXT("Choose how to arrive, then pick or type each X/Y in inches and facing in degrees. Changing methods clears every position. Core checks the arrival."));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsStrategicReserves())
                            { return FText::FromString(TEXT("Strategic Reserves\nChoose each model's ground position (Z 0). Type X/Y in inches or choose Pick X/Y and click the board. Enter facing in degrees. Core checks the edge distance.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsDeepStrike())
                            { return FText::FromString(TEXT("Deep Strike from reserves\nChoose each model's ground position (Z 0). Type X/Y in inches or choose Pick X/Y and click the board. Enter facing in degrees.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsConsolidate())
                            {
                                const auto& Move = Value.Deployment.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("Unit    %s\n%s    /    %.2f in limit\nOnly staying in place is supported here. Cancel clears the draft without submitting."),
                                    *Move.UnitId, Move.bOngoingConsolidation ? TEXT("Ongoing Consolidation") : TEXT("Objective Consolidation"),
                                    Move.ConsolidateLimitInches));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsPileIn())
                            {
                                const auto& Move = Value.Deployment.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("Pile In    /    %.2f in limit\nUnit    %s\nEnemy    %s\nReview a direct path or stay in place. Cancel only clears your draft."),
                                    Move.PileInLimitInches, *Move.UnitId, *Move.PileInTargetId));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsChargeMove())
                            {
                                const auto& Move = Value.Deployment.GetValue();
                                if (LiveCoreProtocol::CanDeclineChargeMove(Value, Move))
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("Charge Move   /   %s\nTarget   /   %s\nLimit   /   %.2f in\nPlan a path or review declining the move. Cancel only clears the draft."),
                                        *Move.UnitId, *Move.ChargeTargetSummary(), Move.ChargeLimitInches));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("Charge Move   /   %s\nTarget   /   %s\nLimit   /   %.2f in\nEnter the destination and facing. Core checks the path. Cancel only discards the draft."),
                                    *Move.UnitId, *Move.ChargeTargetSummary(), Move.ChargeLimitInches));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsFallBack())
                            {
                                return FText::FromString(FString::Printf(
                                    TEXT("Unit    %s\nPick or type one destination in inches and a facing in degrees. %s"),
                                    *Value.Deployment->UnitId, Value.Deployment->IsDesperateEscape()
                                    ? TEXT("Core checks the path and resolves hazard damage and Battle-shock if required.")
                                    : TEXT("Core checks the direct ground path.")));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsAdvance() && Value.Deployment->RequiresOrdinaryBoard())
                            { return FText::FromString(TEXT("Advance\nPick or type one destination in inches and facing in degrees. Core checks the direct ground path.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsAdvance())
                            { return FText::FromString(TEXT("Advance\nThe roll adds inches to movement. Pick or type destinations and facing. Add optional ground waypoints in order (Z 0). Core checks the paths.")); }
                            if (Value.Deployment && Value.Deployment->IsBattleFocusMove())
                            {
                                const TCHAR* Effect = Value.Deployment->IsSwiftAsTheWind()
                                    ? TEXT("Swift as the Wind adds 2 inches until phase end.")
                                    : TEXT("Flitting Shadows blocks Fire Overwatch against this unit until turn end.");
                                return FText::FromString(FString::Printf(
                                    TEXT("%s   /   %s\n%s\nPick or type each destination in inches and facing in degrees. Core checks the direct paths."),
                                    *Value.ViewerPlayerId, *Value.Deployment->UnitId, Effect));
                            }
                            if (Value.Deployment && Value.Deployment->IsFurySurge())
                            {
                                const auto& Move = Value.Deployment.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("%s    /    Surge up to %d in\nTowards %s\nPick or type one destination and facing. Get as close as possible. Core checks the path."),
                                    *Move.UnitId, Move.FuryLimitInches, *Move.FuryTargetId));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsRangerMove())
                            {
                                return FText::FromString(FString::Printf(
                                    TEXT("%s    /    Normal Move up to %d in\nPick or type each destination in inches and facing in degrees. Core checks the straight ground paths."),
                                    *Value.Deployment->UnitId, Value.Deployment->RangerLimitInches));
                            }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsEllipticalNormalMove())
                            { return FText::FromString(TEXT("Normal Move\nPick or enter a destination in inches and facing in degrees. Core checks the direct ground path for this elliptical model.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsRectangularNormalMove())
                            { return FText::FromString(TEXT("Normal Move\nPick or enter a destination in inches and facing in degrees. Core checks the direct ground path for this rectangular model.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsNormalMove())
                            { return FText::FromString(TEXT("Normal Move\nPick or type each destination in inches and set facing in degrees. Add optional waypoints before each destination. All points use Z 0. Core checks the paths.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsScoutReserveSetup())
                            { return FText::FromString(TEXT("Place each Scout from Strategic Reserves in your deployment zone. Pick or enter X/Y in inches and set facing in degrees. Core checks the placement.")); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsScoutMove())
                            { return FText::FromString(FString::Printf(TEXT("Scout move   /   %.15g in\nPick or type each destination in inches and set facing in degrees. Add up to 8 waypoints per model before its destination. All points use Z 0."), Value.Deployment->ScoutDistanceInches)); }
                            if (Value.Deployment.IsSet() && Value.Deployment->IsRedeployment())
                            { return FText::FromString(TEXT("Redeploy on the ground (Z 0). Board tokens show current positions. Type new X/Y in inches or use Pick X/Y, then set facing in degrees.")); }
                            return FText::FromString(TEXT("Ground deployment (Z 0). Type inches or choose Pick X/Y, then click the board. Set facing in degrees. Review before confirming."));
                        case ELiveCoreDecisionPresentation::UnsupportedBattleFocus:
                            return FText::FromString(TEXT("Unsupported Battle Focus offer. Refresh to check the current choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedFuryReaction:
                            return FText::FromString(TEXT("Unsupported or incomplete Goaded to Fury reaction. Refresh to check the choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedScoutAllocation:
                            return FText::FromString(TEXT("Cannot verify these Scouts. Refresh to check the current model choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedPunishment:
                            return FText::FromString(TEXT("Cannot verify the Punishment target. Refresh to check the current choice."));
                        case ELiveCoreDecisionPresentation::UnsupportedAbilityModes:
                            return FText::FromString(TEXT("Cannot verify the ability source or modes. Refresh to check the current choice."));
                        case ELiveCoreDecisionPresentation::UnsupportedHeroicCharge:
                            return FText::FromString(TEXT("Cannot verify the interrupted Charge. Refresh to check the unit and payment."));
                        case ELiveCoreDecisionPresentation::UnsupportedUnshakeable:
                            return FText::FromString(TEXT("Cannot verify Unshakeable Opponents. Refresh to check the target and cost."));
                        case ELiveCoreDecisionPresentation::UnsupportedMissionReplacement:
                            return FText::FromString(TEXT("Cannot verify the replacement. Refresh to check your missions."));
                        case ELiveCoreDecisionPresentation::UnsupportedNewOrders:
                            return FText::FromString(TEXT("Cannot verify New Orders. Refresh to check your missions."));
                        case ELiveCoreDecisionPresentation::UnsupportedTacticalDraw:
                            return FText::FromString(TEXT("Cannot verify the mission draw. Refresh to check the current choice."));
                        case ELiveCoreDecisionPresentation::UnsupportedFightTargets:
                            return FText::FromString(TEXT("Cannot verify both Terror of Khorne targets. Refresh to check the offer."));
                        case ELiveCoreDecisionPresentation::UnsupportedImpactTargets:
                            return FText::FromString(TEXT("Cannot verify these Crushing Impact choices. Refresh to check the offered targets."));
                        case ELiveCoreDecisionPresentation::UnsupportedChargeTargets:
                            return FText::FromString(TEXT("Cannot verify these Charge targets. Refresh to check the current choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedScoutAttackRoll:
                            return FText::FromString(TEXT("Cannot verify this Scout attack roll. Refresh to check the current choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedScoutArmour:
                        case ELiveCoreDecisionPresentation::UnsupportedOverwatchArmour:
                            return FText::FromString(TEXT("Cannot verify this armour save. Refresh to check the current choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedResolveTargets:
                            return FText::FromString(TEXT("Cannot verify both declared targets. Refresh to check the current order choice."));
                        case ELiveCoreDecisionPresentation::UnsupportedNormalGroups:
                            return FText::FromString(TEXT("Cannot verify these shooting groups. Refresh to check the current choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedSnapGroups:
                            return FText::FromString(TEXT("Cannot verify these Fire Overwatch groups. Refresh to check the current choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedRangerReaction:
                            return FText::FromString(TEXT("Unsupported or incomplete Ranger reaction. Refresh to check the current choices."));
                        case ELiveCoreDecisionPresentation::UnsupportedScoringOrder:
                            return FText::FromString(TEXT("This end of turn order is unsupported or incomplete. Refresh to check the current choices."));
                        case ELiveCoreDecisionPresentation::FiniteOptions:
                            if (Value.BattleFocus)
                            {
                                const auto& Focus = Value.BattleFocus.GetValue();
                                FString Summary = FString::Printf(TEXT("%s   /   Normal Move\n%s\nChoose one for 1 Battle Focus token or decline."),
                                    *Value.ViewerPlayerId, *Focus.UnitId);
                                if (!Focus.ShadowsDigest.IsEmpty())
                                { Summary += TEXT("\nFlitting Shadows blocks Fire Overwatch against this unit until turn end. Supports direct paths."); }
                                if (!Focus.SwiftDigest.IsEmpty())
                                { Summary += TEXT("\nSwift as the Wind adds 2 inches until phase end. Supports direct paths."); }
                                return FText::FromString(Summary);
                            }
                            if (Value.FuryReaction.IsSet())
                            {
                                const auto& Offer = Value.FuryReaction.GetValue();
                                if (Offer.DistanceInches > 0)
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("%s    /    Surge up to %d in\nTowards %s\nChoose the target to commit it, then review a direct path."),
                                        *Offer.UnitId, Offer.DistanceInches, *Offer.OpponentId));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("Shooter    /    %s\nTarget    /    %s\nSpend %d CP for a Surge opportunity. Core rolls the distance."),
                                    *Offer.OpponentId, *Offer.UnitId, Offer.Cost));
                            }
                            if (Value.RangerReaction.IsSet())
                            {
                                const auto& Reaction = Value.RangerReaction.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("React during the opposing turn\n%s    /    Normal Move up to %d in\nChoose the unit or decline. Choosing opens a path request. The ground editor supports up to five models."),
                                    *Reaction.UnitId, Reaction.DistanceInches));
                            }
                            if (Value.CurrentMovementOrder())
                            {
                                return FText::FromString(TEXT("End of B's Movement. Pick which offer A sees first. ")
                                    TEXT("Choosing the order spends no CP. This client supports declining both offers."));
                            }
                            if (Value.bEndTurnScoring)
                            {
                                return FText::FromString(TEXT("Primary    /    Outmanoeuvre\nFixed secondary    /    Bring It Down\n")
                                    TEXT("Choose which mission resolves first. Core handles scoring."));
                            }
                            if (Value.RequestType.Equals(TEXT("select_movement_action"), ESearchCase::CaseSensitive))
                            {
                                const FString Reserve = Value.ReserveMovementSummary();
                                if (!Reserve.IsEmpty()) { return FText::FromString(Reserve); }
                                if (Value.Options.ContainsByPredicate([](const FLiveCoreOption& Item) { return Item.OffersDesperateEscape(); }))
                                {
                                    return FText::FromString(TEXT("Submit now commits your choice. Desperate Escape risks mortal wounds from a Hazard Roll and may trigger Battle-shock. Core resolves both."));
                                }
                                if (Value.Options.ContainsByPredicate([](const FLiveCoreOption& Item) { return !Item.bAvailable; }))
                                {
                                    return FText::FromString(TEXT("Submit now sends your choice immediately. Disabled Fall Back choices are unsupported. This editor handles A's ordinary round-two ground move with one vehicle per side."));
                                }
                            }
                            if (Value.CurrentResolveTargets())
                            {
                                return FText::FromString(TEXT("Your Scouts declared attacks against both enemy units. Show on board highlights a unit. Submit now tells Core to resolve attacks against that unit first."));
                            }
                            if (Value.WeaponGroups.IsSet())
                            {
                                const auto& Groups = Value.WeaponGroups.GetValue();
                                if (Groups.IsInPhaseSquad())
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("%s shooting   /   Bolt rifles\nShooter   /   %s\nTarget   /   %s\n\nChoose the first of %d rifles by position (in). Submit now fires immediately."),
                                        Groups.IsAssault() ? TEXT("Assault") : TEXT("Normal"),
                                        *Groups.ShooterId, *Groups.TargetId, Value.Options.Num()));
                                }
                                if (Groups.bOverwatchSnap)
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("Fire Overwatch   /   Snap Shooting\nShooter   /   %s\nTarget   /   %s\n\n%d Core bolt rifles left. Choose by position (in). Submit now fires immediately.%s"),
                                        *Groups.ShooterId, *Groups.TargetId, Value.Options.Num(),
                                        Value.Options.Num() == 2 ? TEXT("\nCore handles the last rifle automatically if play continues.") : TEXT("")));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("Shooter   /   %s\nTarget   /   %s\n\nPick the first weapon to resolve. Core handles the attack rolls."),
                                    *Groups.ShooterId, *Groups.TargetId));
                            }
                            if (Value.AttackDice.IsSet())
                            {
                                const auto& Dice = Value.AttackDice.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("%s\n\nNumber of attacks   /   %d  +  %d\n\nCommand Re-roll is active. Pick one die to replace now. The other die stays as rolled."),
                                    *Dice.UnitId, Dice.Faces[0], Dice.Faces[1]));
                            }
                            if (Value.FightStart.IsSet())
                            {
                                const auto& Offer = Value.FightStart.GetValue();
                                if (!Offer.SecondTargetId.IsEmpty())
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("Fight start   /   Optional ability\nUnit   /   %s\n\nChoose one enemy for a Battle-shock test at %d or skip the ability. Each button submits immediately."),
                                        *Offer.UnitId, Offer.Modifier));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("Fight start    /    Optional ability\nUnit    %s\nEnemy    %s\nSelect the enemy to force a Battle-shock test at %d.\nSubmit now sends your choice to Core."),
                                    *Offer.UnitId, *Offer.TargetId, Offer.Modifier));
                            }
                            if (Value.FightStratagem.IsSet())
                            {
                                const auto& Offer = Value.FightStratagem.GetValue();
                                if (Offer.bResilience)
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("After target selection    /    Base cost %d CP\nAttacker    %s\nFriendly target    %s\n")
                                        TEXT("Reduce Damage by 1 for attacks allocated to models in this unit until the phase ends."),
                                        Offer.Cost, *Offer.AttackerUnitId, *Offer.UnitId));
                                }
                                if (Offer.bClarity)
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("Selected to fight    /    Base cost %d CP\nFriendly unit    %s\nWhen attacking this phase, this Daemon Vehicle may ignore any or all BS, WS, Hit and Wound modifiers."),
                                        Offer.Cost, *Offer.UnitId));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("Fights First    /    Base cost %d CP\nFriendly unit    %s\nImprove melee AP by 1 for this Fight phase.\nDecline to keep your CP."),
                                    Offer.Cost, *Offer.UnitId));
                            }
                            if (Value.Impact.IsSet())
                            {
                                const auto& Impact = Value.Impact.GetValue();
                                if (!Impact.SecondTargetId.IsEmpty())
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("After Charge Move   /   Base cost %d CP\nUnit   /   %s\nModel   /   %s\n\nEnemy 1   /   %s\nEnemy 2   /   %s\n\nChoose one enemy or decline for free. Submit now sends the choice to Core."),
                                        Impact.Cost, *Impact.UnitId, *Impact.ModelId, *Impact.TargetId, *Impact.SecondTargetId));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("After Charge Move    /    Base cost %d CP\nUnit    %s\nModel    %s\nEnemy    %s\nSubmit now sends the choice to Core."),
                                    Impact.Cost, *Impact.UnitId, *Impact.ModelId, *Impact.TargetId));
                            }
                            if (Value.ChargeTarget.IsSet())
                            {
                                const auto& Target = Value.ChargeTarget.GetValue();
                                if (!Target.BothOptionId.IsEmpty())
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("Charging   /   %s\nRoll   /   %d     Move limit   /   %.2f in\n\n1   /   %s\nDistance   /   %.2f in\n2   /   %s\nDistance   /   %.2f in\n\nSubmit now applies your choice immediately. A path needs a separate confirmation."),
                                        *Target.UnitId, Target.Roll, Target.Limit, *Target.TargetId, Target.Distance,
                                        *Target.SecondTargetId, Target.SecondDistance));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("Charging   /   %s\nRoll   /   %d     Move limit   /   %.2f in\n\nTarget   /   %s\nDistance   /   %.2f in\n\nChoose the target to proceed to movement, or decline."),
                                    *Target.UnitId, Target.Roll, Target.Limit, *Target.TargetId, Target.Distance));
                            }
                            if (Value.ScoutAllocation.IsSet())
                            {
                                const auto& Choice = Value.ScoutAllocation.GetValue();
                                const FString Save = Choice.OriginalDie > 0
                                    ? FString::Printf(TEXT("Command Re-roll\nArmour die %d re-rolled to %d"), Choice.OriginalDie, Choice.Die)
                                    : FString::Printf(TEXT("Armour die %d"), Choice.Die);
                                return FText::FromString(FString::Printf(
                                    TEXT("%s   /   %s\n\nChoose one Scout by board position in inches. Submit now sends your choice immediately. Core then resolves the save."),
                                    Choice.bInPhase ? TEXT("Shooting") : TEXT("Fire Overwatch"), *Save));
                            }
                            if (Value.MissionReplacement.IsSet())
                            {
                                return FText::FromString(TEXT("Your mission pack offers a separate replacement after New Orders. Keep your missions for free or spend 1 CP to discard one and draw another. Submit now applies your choice immediately."));
                            }
                            if (Value.NewOrders.IsSet())
                            {
                                return FText::FromString(TEXT("Keep your missions for free or use New Orders once per battle to discard one and draw another. Base cost 1 CP. Submit now applies your choice immediately."));
                            }
                            if (const auto* Offer = Value.CurrentBlessings()) { return FText::FromString(Offer->Summary); }
                            if (const auto* Offer = Value.CurrentPunishment()) { return FText::FromString(Offer->Summary); }
                            if (const auto* Offer = Value.CurrentAbilityModes()) { return FText::FromString(Offer->Summary); }
                            if (const auto* Charge = Value.CurrentHeroicCharge())
                            {
                                return FText::FromString(FString::Printf(
                                    TEXT("A acts during B’s Charge. The 2 CP are paid.\nEnemy candidate   /   %s\n")
                                    TEXT("Show on board only highlights your unit. Confirm Charge asks Core to roll."), *Charge->TargetId));
                            }
                            if (const auto* Offer = Value.CurrentUnshakeable()) { return FText::FromString(Offer->Summary); }
                            if (Value.TacticalDraw.IsSet())
                            {
                                return FText::FromString(TEXT("Submit now draws your missions immediately. Open Session to read the full names of your active cards."));
                            }
                            if (const auto* Die = Value.CurrentShootingDie()) { return FText::FromString(Die->Summary); }
                            if (const auto* Choice = Value.CurrentShootingAllocation()) { return FText::FromString(Choice->Summary); }
                            if (Value.ScoutAttackRoll.IsSet())
                            {
                                const auto& Die = Value.ScoutAttackRoll.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("Shooter   /   %s\nAttack %d   /   %s die   /   %d\n\nKeep this die for free or spend %d CP to re-roll it. Submit now applies the choice immediately."),
                                    *Die.TargetId, Die.Attack, Die.bWound ? TEXT("Wound") : TEXT("Hit"), Die.Die, Die.Cost));
                            }
                            if (Value.ScoutArmour.IsSet())
                            {
                                const auto& Save = Value.ScoutArmour.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("Defender   /   %s\nAttack %d   /   Armour die   /   %d\n\nKeep this die for free or spend %d CP to re-roll it. Submit now applies the choice immediately."),
                                    *Save.TargetId, Save.Attack, Save.Die, Save.Cost));
                            }
                            if (Value.OverwatchArmour.IsSet())
                            {
                                const auto& Save = Value.OverwatchArmour.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("Fire Overwatch   /   Snap Shooting\nDefender   /   %s\nArmour die   /   %d\n\nCommand Re-roll costs %d CP. Decline to keep this die. Submit now sends your choice immediately."),
                                    *Save.TargetId, Save.Die, Save.Cost));
                            }
                            if (Value.SaveRoll.IsSet())
                            {
                                const auto& Save = Value.SaveRoll.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("Player B's turn\nDefender   /   %s\nSave die   /   %d\n\nCommand Re-roll   /   Offered cost %d CP. Decline to keep this die."),
                                    *Save.UnitId, Save.First, Save.Cost));
                            }
                            if (Value.HitRoll.IsSet() || Value.WoundRoll.IsSet())
                            {
                                const auto& Roll = Value.HitRoll.IsSet() ? Value.HitRoll.GetValue() : Value.WoundRoll.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("Fighter   /   %s\n%s die   /   %d\n\nCommand Re-roll   /   Offered cost %d CP. Decline to keep this die."),
                                    *Roll.UnitId, Value.HitRoll.IsSet() ? TEXT("Hit") : TEXT("Wound"), Roll.First, Roll.Cost));
                            }
                            if (Value.ChargeRoll.IsSet())
                            {
                                const auto& Roll = Value.ChargeRoll.GetValue();
                                return FText::FromString(FString::Printf(
                                    TEXT("%s\n\nDice   /   %d  +  %d\nPending total   /   %d\n\nCommand Re-roll replaces both dice together for %d CP. Decline to keep this roll."),
                                    *Roll.UnitId, Roll.First, Roll.Second, Roll.Total, Roll.Cost));
                            }
                            if (Value.AttackCount.IsSet())
                            {
                                const auto& Roll = Value.AttackCount.GetValue();
                                if (Roll.Sides == 3)
                                {
                                    return FText::FromString(FString::Printf(
                                        TEXT("%s\n\nD3 face   /   %d\nPending total   /   %d\n\nCommand Re-roll   /   Offered cost %d CP. Decline to keep this roll."),
                                        *Roll.UnitId, Roll.First, Roll.Total, Roll.Cost));
                                }
                                return FText::FromString(FString::Printf(
                                    TEXT("%s\n\nDice   /   %d  +  %d\nPending total   /   %d\n\nCommand Re-roll   /   Offered cost %d CP. Core may ask about modifiers before you pick a die. Decline to keep this roll."),
                                    *Roll.UnitId, Roll.First, Roll.Second, Roll.Total, Roll.Cost));
                            }
                            if (Value.RequestType.Equals(TEXT("select_fight_activation"), ESearchCase::CaseSensitive))
                            {
                                const bool bNormal = Value.Options.Num() == 1 && Value.Options[0].OfferedUnit.IsSet();
                                if (!bNormal) { return FText::FromString(TEXT("Submit now sends the chosen Fight option to Core.")); }
                                const TCHAR* Band = Value.Options[0].OfferedUnit->bRemainingCombat
                                    ? TEXT("Remaining Combats    /    Player B's turn") : TEXT("Fights First");
                                return FText::FromString(FString::Printf(
                                    TEXT("%s    /    Normal activation\nShow on board previews the unit. Submit now selects it to fight."), Band));
                            }
                            if (Value.RequestType.Equals(TEXT("select_charging_unit"), ESearchCase::CaseSensitive))
                            {
                                const bool bPreview = Value.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
                                { return Option.OfferedUnit.IsSet(); });
                                return FText::FromString(bPreview
                                    ? TEXT("Show on board previews the unit. Submit now selects it to charge or ends the phase. Core determines the roll and any targets.")
                                    : TEXT("Submit now sends the chosen Charge option to Core."));
                            }
                            if (Value.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive))
                            {
                                if (Value.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
                                    { return !Option.SkippedShootingUnitIds.IsEmpty(); }))
                                {
                                    return FText::FromString(TEXT("Show on board previews a unit when available. Submit now selects a shooter or ends Shooting immediately, skipping the listed units."));
                                }
                                return FText::FromString(TEXT("Use Show on board when available. Submit now selects the shooter or ends the phase."));
                            }
                            if (Value.RequestType.Equals(TEXT("select_shooting_type"), ESearchCase::CaseSensitive))
                            {
                                return FText::FromString(TEXT("Submit now sends the shooting type. Core may finish without attacks if there are no targets."));
                            }
                            if (Value.Options.ContainsByPredicate([](const FLiveCoreOption& Item) { return Item.OfferedUnit.IsSet(); }))
                            {
                                return FText::FromString(TEXT("Show on board previews the squad. Submit now commits your choice."));
                            }
                            if (!Value.Options.IsEmpty() && (Value.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
                                Value.RequestType.Equals(TEXT("select_movement_action"), ESearchCase::CaseSensitive)))
                            { return FText::FromString(TEXT("Submit now sends the chosen Movement option immediately.")); }
                            return FText::FromString((Value.Options.IsEmpty()
                                ? FString(TEXT("Core currently offers no finite options for this decision."))
                                : FString(TEXT("Submit now sends your choice immediately."))) + TEXT("\n") + Value.RequestType);
                        default:
                            return FText::FromString(TEXT("Decision information is unavailable until an authoritative projection arrives."));
                        }
                })]
            + SVerticalBox::Slot().AutoHeight()[SAssignNew(Options, SVerticalBox)];
    }

    TSharedPtr<SHorizontalBox> ZoneChoices;
    TSharedPtr<SHorizontalBox> GridChoices;
    TSharedPtr<SVerticalBox> PreferenceControls;
    TSharedPtr<SVerticalBox> ReturnControls;
    uint64 SessionControlVersion = 0;

    FReply ChooseGrid(int32 Inches, uint64 Version)
    {
        if (!Scene || Version != SessionControlVersion || Page != EPage::Session || !Scene->CanDrawGrid())
        { return FReply::Handled(); }
        Scene->ChooseGrid(Inches);
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
    }

    FReply ToggleZones(uint64 Version)
    {
        if (!Scene || Version != SessionControlVersion || Page != EPage::Session || !Scene->CanDrawZones())
        { return FReply::Handled(); }
        Scene->ToggleZones();
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
    }

    bool CurrentSessionControls(uint64 Version) const
    {
        return Scene && Scene->Session && Version == SessionControlVersion && Page == EPage::Session &&
            Scene->RenderedProjectionVersion == State().ProjectionVersion &&
            Scene->RenderedSession.Equals(State().SessionId, ESearchCase::CaseSensitive) &&
            Scene->RenderedViewer.Equals(State().ViewerPlayerId, ESearchCase::CaseSensitive);
    }

    bool CanReturnToStart(uint64 Version, uint64 Binding) const
    {
        if (!CurrentSessionControls(Version)) { return false; }
        const auto Current = Scene->Session->ReturnToStartBinding();
        return Current && *Current == Binding && !HasLocalDraft();
    }

    FReply ReturnToStart(uint64 Version, uint64 Binding)
    {
        if (!CanReturnToStart(Version, Binding) || !Scene->Session->ReturnToStart(Binding))
        { return FReply::Handled(); }
        // The button is gone. Leave keyboard focus on the panel, away from Create.
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    enum class EPreferenceAction : uint8 { Phase, Overlap, Reset, ImportArcade, ExportArcade, Save };
    TFunction<bool(Warhammer::LiveCore::FDisplayPreferences&, FString&)> ReadArcade;
    TFunction<bool(const Warhammer::LiveCore::FDisplayPreferences&, FString&)> ExportCopy;
    enum class EArcadeOutcome : uint8 { Failed, Imported, Exported };
    struct FArcadeResult
    {
        EArcadeOutcome Outcome;
        FString Message;
    };
    TOptional<FArcadeResult> ArcadeResult;

    bool CanChangePreferences(uint64 Version) const
    {
        return CurrentSessionControls(Version) && Warhammer::LiveCore::CanInspect(State()) &&
            !State().bCanReconcile && !State().bDisplayDeclineSnapshot;
    }

    virtual void OnFocusChanging(const FWeakWidgetPath& Previous, const FWidgetPath& Next, const FFocusEvent& Event) override
    {
        SCompoundWidget::OnFocusChanging(Previous, Next, Event);
        // Slate routes Tab and Shift+Tab. Mouse clicks and direct focus transfers must not move the form.
        if (Event.GetCause() == EFocusCause::Navigation && SessionScroll && CanChangePreferences(SessionControlVersion))
        { SessionScroll->RevealNavigation(Next); }
    }

    FReply ChangePreference(EPreferenceAction Action, uint64 Version)
    {
        if (!CanChangePreferences(Version) ||
            (Action == EPreferenceAction::ImportArcade && !ReadArcade) ||
            (Action == EPreferenceAction::ExportArcade && !ExportCopy))
        { return FReply::Handled(); }
        ArcadeResult.Reset();
        auto Updated = Scene->DisplayPreferences;
        switch (Action)
        {
        case EPreferenceAction::Phase: Updated.bShowPhase = !Updated.bShowPhase; break;
        case EPreferenceAction::Overlap: Updated.bCycleOverlappingBases = !Updated.bCycleOverlappingBases; break;
        case EPreferenceAction::Reset: Updated = {}; break;
        case EPreferenceAction::ImportArcade:
        {
            FString Error;
            if (!ReadArcade(Updated, Error))
            {
                ArcadeResult = FArcadeResult{EArcadeOutcome::Failed, TEXT("Settings unchanged. ") + Error};
                return FReply::Handled();
            }
            ArcadeResult = FArcadeResult{EArcadeOutcome::Imported,
                TEXT("Applied both settings for both players in this window. No file written.")};
            break;
        }
        case EPreferenceAction::ExportArcade:
        {
            FString Error;
            ArcadeResult = ExportCopy(Updated, Error)
                ? FArcadeResult{EArcadeOutcome::Exported, TEXT("Created arcade-export.json. Local settings unchanged.")}
                : FArcadeResult{EArcadeOutcome::Failed, TEXT("Could not export. ") + Error};
            return FReply::Handled();
        }
        case EPreferenceAction::Save:
            Scene->PreferenceStore.Save(Updated);
            return FReply::Handled();
        default: return FReply::Handled();
        }
        Scene->SetDisplayPreferences(Updated);
        return FReply::Handled();
    }

    FText PreferenceLabel(EPreferenceAction Action) const
    {
        if (!Scene) { return FText::GetEmpty(); }
        const auto& Prefs = Scene->DisplayPreferences;
        switch (Action)
        {
        case EPreferenceAction::Phase:
            return FText::FromString(Prefs.bShowPhase ? TEXT("Phase in header   /   On") : TEXT("Phase in header   /   Off"));
        case EPreferenceAction::Overlap:
            return FText::FromString(Prefs.bCycleOverlappingBases
                ? TEXT("Cycle overlapping models   /   On") : TEXT("Cycle overlapping models   /   Off"));
        case EPreferenceAction::Reset: return FText::FromString(TEXT("Reset both to defaults"));
        case EPreferenceAction::ImportArcade: return FText::FromString(TEXT("Import from Arcade"));
        case EPreferenceAction::ExportArcade: return FText::FromString(TEXT("Export Arcade copy"));
        case EPreferenceAction::Save: return FText::FromString(TEXT("Save preferences"));
        default: return FText::GetEmpty();
        }
    }

    FString PreferenceNotice() const
    {
        if (!Scene) { return {}; }
        const auto& Store = Scene->PreferenceStore;
        if (!ArcadeResult) { return Store.Notice(Scene->DisplayPreferences); }
        // Keep save conflicts visible alongside the latest import or export.
        if (Store.HasError()) { return ArcadeResult->Message + TEXT("\n") + Store.Notice(Scene->DisplayPreferences); }
        if (ArcadeResult->Outcome == EArcadeOutcome::Imported && Store.CanSave())
        { return ArcadeResult->Message + TEXT(" Choose Save preferences to keep changes."); }
        return ArcadeResult->Message;
    }

    void AddPreferenceControls()
    {
        using namespace LiveHud;
        const TWeakPtr<SLiveCorePanel> WeakPanel = SharedThis(this);
        PreferenceControls->AddSlot().AutoHeight().Padding(0, 4, 0, 8)
            [Label(TEXT("PREFERENCES"), 10, Brass, true)];
        for (const auto Action : {EPreferenceAction::Phase, EPreferenceAction::Overlap,
            EPreferenceAction::Reset, EPreferenceAction::ImportArcade, EPreferenceAction::ExportArcade, EPreferenceAction::Save})
        {
            if (Action == EPreferenceAction::ImportArcade)
            {
                if (!ReadArcade) { continue; }
                PreferenceControls->AddSlot().AutoHeight().Padding(0, 4, 0, 6)
                [SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Muted).AutoWrapText(true)
                    .Text(FText::FromString(TEXT("Copy an Arcade JSON export to Saved/Preferences/arcade.json. ")
                        TEXT("Import changes only the phase label in the header and cycling through overlapping models. ")
                        TEXT("Other settings and HUD layouts stay unchanged.")))];
            }
            if (Action == EPreferenceAction::ExportArcade)
            {
                if (!ExportCopy) { continue; }
                PreferenceControls->AddSlot().AutoHeight().Padding(0, 4, 0, 6)
                [SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Muted).AutoWrapText(true)
                    .Text(FText::FromString(TEXT("Export reads Saved/Preferences/arcade.json each time. ")
                        TEXT("It creates arcade-export.json beside it with both current settings and all other content unchanged. ")
                        TEXT("It never overwrites a file.")))];
            }
            if (Action == EPreferenceAction::Save && Scene->PreferenceStore.Status() == EPreferenceFileStatus::Disabled)
            { continue; }
            TSharedPtr<SButton> Control;
            PreferenceControls->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(Control, SLiveSessionButton).ButtonStyle(Button()).ContentPadding(FMargin(8, 9)).HAlign(HAlign_Center)
                .IsEnabled_Lambda([WeakPanel, Action, Version = SessionControlVersion]()
                {
                    const auto Pinned = WeakPanel.Pin();
                    return Pinned && Pinned->CanChangePreferences(Version) &&
                        (Action != EPreferenceAction::Save || Pinned->Scene->PreferenceStore.CanSave());
                })
                .OnClicked(this, &SLiveCorePanel::ChangePreference, Action, SessionControlVersion)
                [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(Ice).AutoWrapText(true)
                    .Text_Lambda([WeakPanel, Action]()
                    {
                        const auto Pinned = WeakPanel.Pin();
                        return Pinned ? Pinned->PreferenceLabel(Action) : FText::GetEmpty();
                    })]];
            ConsumeDoubleClicks(*Control);
        }
        PreferenceControls->AddSlot().AutoHeight().Padding(0, 0, 0, 12)
            [SNew(STextBlock).Font(Font(10)).AutoWrapText(true)
                .ColorAndOpacity_Lambda([WeakPanel]()
                {
                    const auto Pinned = WeakPanel.Pin();
                    return FSlateColor(Pinned && Pinned->Scene && (Pinned->Scene->PreferenceStore.HasError() ||
                        (Pinned->ArcadeResult && Pinned->ArcadeResult->Outcome == EArcadeOutcome::Failed))
                        ? LiveHud::Warning : LiveHud::Muted);
                })
                .Text_Lambda([WeakPanel]()
                {
                    const auto Pinned = WeakPanel.Pin();
                    return Pinned ? FText::FromString(Pinned->PreferenceNotice()) : FText::GetEmpty();
                })];
    }

    void RefreshSessionControls()
    {
        using namespace LiveHud;
        ++SessionControlVersion;
        ArcadeResult.Reset();
        GridChoices->ClearChildren();
        ZoneChoices->ClearChildren();
        PreferenceControls->ClearChildren();
        ReturnControls->ClearChildren();
        if (!CanInspect(State())) { return; }
        AddPreferenceControls();
        const TWeakPtr<SLiveCorePanel> WeakPanel = SharedThis(this);
        if (const auto Binding = Scene->Session->ReturnToStartBinding())
        {
            TSharedPtr<SButton> ReturnButton;
            ReturnControls->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(ReturnButton, SButton).ButtonStyle(Button()).ContentPadding(FMargin(12,10)).HAlign(HAlign_Center)
                .Text(FText::FromString(TEXT("Return to start")))
                .IsEnabled_Lambda([WeakPanel, Version = SessionControlVersion, Key = *Binding]()
                {
                    const auto Pinned = WeakPanel.Pin();
                    return Pinned && Pinned->CanReturnToStart(Version, Key);
                })
                .OnClicked(this, &SLiveCorePanel::ReturnToStart, SessionControlVersion, uint64(*Binding))];
            ConsumeDoubleClicks(*ReturnButton);
            ReturnControls->AddSlot().AutoHeight().Padding(0, 0, 0, 12)
            [SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Muted).AutoWrapText(true)
                .Text_Lambda([WeakPanel]()
                {
                    const auto Pinned = WeakPanel.Pin();
                    if (!Pinned || !Pinned->Scene) { return FText::GetEmpty(); }
                    return FText::FromString(Pinned->HasLocalDraft()
                        ? TEXT("An unfinished draft is open. Continue in Action or use Refresh to discard it.")
                        : TEXT("Copy the session ID first to reopen this game. Returning leaves the game on the running server."));
                })];
        }
        ZoneChoices->AddSlot().FillWidth(1).Padding(3, 0)
        [SNew(SLiveSessionButton).ButtonStyle(Button()).ContentPadding(FMargin(8, 9)).HAlign(HAlign_Center)
            .OnClicked(this, &SLiveCorePanel::ToggleZones, SessionControlVersion)
            .IsEnabled_Lambda([WeakPanel, Version = SessionControlVersion]()
            {
                const auto Pinned = WeakPanel.Pin();
                return Pinned && Pinned->Scene && Pinned->SessionControlVersion == Version && Pinned->Scene->CanDrawZones();
            })
            [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(Ice)
                .Text_Lambda([WeakPanel]()
                {
                    const auto Pinned = WeakPanel.Pin();
                    return FText::FromString(Pinned && Pinned->Scene && Pinned->Scene->ZonesVisible()
                        ? TEXT("Hide zones") : TEXT("Show zones"));
                })]];
        ZoneChoices->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0)
            [Label(TEXT("Player A"), 11, PlayerAColour, true)];
        ZoneChoices->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0)
            [Label(TEXT("Player B"), 11, PlayerBColour, true)];
        for (int32 Inches : {0, 1, 5})
        {
            GridChoices->AddSlot().FillWidth(1).Padding(3, 0)
            [SNew(SLiveSessionButton).ButtonStyle(Button()).ContentPadding(FMargin(8, 9)).HAlign(HAlign_Center)
                .OnClicked(this, &SLiveCorePanel::ChooseGrid, Inches, SessionControlVersion)
                [SNew(STextBlock).Font(Font(11, true))
                    .Text(FText::FromString(Inches ? FString::Printf(TEXT("%d in"), Inches) : FString(TEXT("Off"))))
                    .ColorAndOpacity_Lambda([WeakPanel, Inches, Version = SessionControlVersion]()
                    {
                        const auto Pinned = WeakPanel.Pin();
                        return FSlateColor(Pinned && Pinned->Scene && Pinned->SessionControlVersion == Version &&
                            Pinned->Scene->GridSpacing == Inches ? Mint : Ice);
                    })]];
        }
    }

    TSharedRef<SWidget> BoardAidControls()
    {
        using namespace LiveHud;
        const TWeakPtr<SLiveCorePanel> WeakPanel = SharedThis(this);
        return SNew(SVerticalBox)
            .Visibility_Lambda([WeakPanel]()
            {
                const auto Pinned = WeakPanel.Pin();
                return Visible(Pinned && Pinned->Scene && Pinned->Scene->CanDrawGrid());
            })
            + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 8)
            [Label(TEXT("ADVISORY GRID"), 10, Brass, true)]
            + SVerticalBox::Slot().AutoHeight()[SAssignNew(GridChoices, SHorizontalBox)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 12)
            [SNew(STextBlock).Font(Font(10)).AutoWrapText(true).ColorAndOpacity(Muted)
                .Text_Lambda([WeakPanel]()
                {
                    const auto Pinned = WeakPanel.Pin();
                    if (!Pinned || !Pinned->Scene) { return FText::GetEmpty(); }
                    const auto& View = *Pinned->Scene;
                    if (View.bGridUnavailable) { return FText::FromString(TEXT("Grid unavailable on this board.")); }
                    if (View.GridActor.IsValid() && View.GridActor->IsHidden())
                    { return FText::FromString(TEXT("Grid hidden at this scale. Zoom in to show it.")); }
                    return FText::FromString(TEXT("No snapping. Resets when the session updates."));
                })]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
            [Label(TEXT("DEPLOYMENT ZONES"), 10, Brass, true)]
            + SVerticalBox::Slot().AutoHeight()[SAssignNew(ZoneChoices, SHorizontalBox)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 12)
            [SNew(STextBlock).Font(Font(10)).AutoWrapText(true).ColorAndOpacity(Muted)
                .Text_Lambda([WeakPanel]()
                {
                    const auto Pinned = WeakPanel.Pin();
                    if (!Pinned || !Pinned->Scene) { return FText::GetEmpty(); }
                    if (!Pinned->Scene->CanDrawZones())
                    { return FText::FromString(TEXT("Zone outlines unavailable for this board.")); }
                    if (Pinned->Scene->bZonesUnavailable)
                    { return FText::FromString(TEXT("Could not draw both outlines. Try again.")); }
                    return FText::FromString(TEXT("Advisory only. Core checks placement."));
                })];
    }

    TSharedRef<SWidget> OpenSessionButton(const TCHAR* Caption, const FString& ViewerPlayerId)
    {
        using namespace LiveHud;
        const auto Control = SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(12,10)).HAlign(HAlign_Center)
            .Text(FText::FromString(Caption))
            .IsEnabled_Lambda([this]() { return !State().bBusy && !State().bHasSession && !State().bUnknown && !State().bHandoffPending; })
            .OnClicked_Lambda([this, ViewerPlayerId]()
            {
                if (!Scene || !Scene->Session || !EndpointBox || !SessionIdBox || ReviewingWarlords.IsOpen())
                { return FReply::Handled(); }
                Scene->Endpoint = EndpointBox->GetText().ToString();
                Scene->Session->OpenExistingSession(Scene->Endpoint, SessionIdBox->GetText().ToString(), ViewerPlayerId);
                return FReply::Handled();
            });
        ConsumeDoubleClicks(*Control);
        return Control;
    }

    enum class EWarlordAction : uint8 { Preview, LayoutB, LayoutC, Cancel, Confirm };

    void RefreshWarlordControls()
    {
        // A click on the previous layout's confirmation must never create the new one.
        ++WarlordVersion;
        if (!WarlordControls) { return; }
        WarlordControls->ClearChildren();
        if (ReviewingWarlords.IsOpen()) { WarlordControls->AddSlot().AutoHeight()[WarlordPreview()]; }
    }

    FReply WarlordAction(EWarlordAction Action, uint64 Version)
    {
        using ELayout = FLiveCoreWarlordReview::ELayout;
        if (!Scene || !Scene->Session || !EndpointBox) { return FReply::Handled(); }
        if (Action == EWarlordAction::Preview)
        {
            if (!ReviewingWarlords.Begin(*Scene->Session, EndpointBox->GetText().ToString()))
            { return FReply::Handled(); }
        }
        else if (!ReviewingWarlords.IsOpen() || Version != WarlordVersion) { return FReply::Handled(); }
        else if (Action == EWarlordAction::Cancel) { ReviewingWarlords.Cancel(); }
        else if (Action == EWarlordAction::LayoutB || Action == EWarlordAction::LayoutC)
        {
            ReviewingWarlords.SelectLayout(Action == EWarlordAction::LayoutC ? ELayout::C : ELayout::B);
        }
        else if (Action == EWarlordAction::Confirm)
        {
            const auto Current = Scene->Session;
            const FString Endpoint = ReviewingWarlords.GetEndpoint();
            if (ReviewingWarlords.Confirm(*Current) && Scene && Scene->Session == Current)
            { Scene->Endpoint = Endpoint; }
        }
        RefreshWarlordControls();
        if (SessionScroll) { SessionScroll->ScrollToStart(); }
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
    }

    TSharedRef<SWidget> WarlordButton(const TCHAR* Caption, EWarlordAction Action)
    {
        using namespace LiveHud;
        const bool bLayoutC = ReviewingWarlords.GetLayout() == FLiveCoreWarlordReview::ELayout::C;
        const bool bSelected = Action == (bLayoutC ? EWarlordAction::LayoutC : EWarlordAction::LayoutB);
        const TWeakPtr<SLiveCorePanel> WeakPanel = SharedThis(this);
        const auto Control = SNew(SButton).ButtonStyle(Button(bSelected || Action == EWarlordAction::Confirm))
            .ContentPadding(FMargin(12, 10)).HAlign(HAlign_Center)
            .Visibility_Lambda([WeakPanel, Action]()
            {
                const auto Pinned = WeakPanel.Pin();
                return Visible(Pinned && Pinned->Scene && Pinned->Scene->Session &&
                    (Action != EWarlordAction::Preview || Pinned->Scene->Session->CanCreateWarlords()));
            })
            .Text(FText::FromString(Caption)).OnClicked(this, &SLiveCorePanel::WarlordAction, Action, WarlordVersion);
        ConsumeDoubleClicks(*Control);
        return Control;
    }

    TSharedRef<SWidget> WarlordPreview()
    {
        using namespace LiveHud;
        const bool bLayoutC = ReviewingWarlords.GetLayout() == FLiveCoreWarlordReview::ELayout::C;
        return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 6)
            [Label(TEXT("CREATE AS PLAYER A   /   CORE 49.4.0"), 10, Brass, true)]
            + SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(TEXT("Two Warlords"), 17, Ice, true)]
                + SHorizontalBox::Slot().AutoWidth()[WarlordButton(TEXT("Cancel"), EWarlordAction::Cancel)]]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 4)
            [Label(TEXT("315 points per player"), 12, Mint, true)]
            + SVerticalBox::Slot().AutoHeight()
            [SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Ice).AutoWrapText(true)
                .Text(FText::FromString(TEXT("Each player fields Fulgrim as their Warlord.")))]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 5)
            [Label(TEXT("BATTLEFIELD"), 10, Brass, true)]
            + SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 3, 0)
                [WarlordButton(TEXT("Layout B"), EWarlordAction::LayoutB)]
                + SHorizontalBox::Slot().FillWidth(1).Padding(3, 0, 0, 0)
                [WarlordButton(TEXT("Layout C"), EWarlordAction::LayoutC)]]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 0)
            [Label(bLayoutC ? TEXT("Layout C   /   A west, B east") : TEXT("Layout B   /   A north, B south"), 11, Mint, true)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 4)
            [Label(TEXT("PLAYER A   /   Primary   /   Punishment"), 10, Brass, true)]
            + SVerticalBox::Slot().AutoHeight()
            [Label(TEXT("Coterie of the Conceited"), 11, Ice)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 4)
            [Label(TEXT("PLAYER B   /   Primary   /   Delaying Action"), 10, Brass, true)]
            + SVerticalBox::Slot().AutoHeight()
            [SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Ice).AutoWrapText(true)
                .Text(FText::FromString(TEXT("Court of the Phoenician and Spectacle of Slaughter")))]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 8)
            [SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Muted).AutoWrapText(true)
                .Text(FText::FromString(TEXT("Choose Fixed or Tactical secondaries in Action after creation.")))]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
            [Label(ReviewingWarlords.GetEndpoint(), 10, Muted)]
            + SVerticalBox::Slot().AutoHeight()
            [WarlordButton(TEXT("Confirm and create"), EWarlordAction::Confirm)];
    }

    TSharedRef<SWidget> SessionIdField()
    {
        const TWeakPtr<SLiveCorePanel> WeakPanel = SharedThis(this);
        return SAssignNew(SessionIdBox, SEditableTextBox).Padding(FMargin(9,9))
            .HintText(FText::FromString(TEXT("Paste an active or completed session ID")))
            .IsReadOnly_Lambda([WeakPanel]()
            {
                const auto Pinned = WeakPanel.Pin();
                if (!Pinned) { return true; }
                const auto& View = Pinned->State();
                return View.bBusy || View.bHasSession || View.bUnknown || View.bHandoffPending;
            });
    }

    TSharedRef<STextBlock> SessionDetails()
    {
        return SNew(STextBlock).AutoWrapText(true).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
            .Text_Lambda([this]()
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
            });
    }

    TSharedRef<SWidget> EndpointField(const FText& InitialText)
    {
        return SAssignNew(EndpointBox, SEditableTextBox).Padding(FMargin(9,9)).Text(InitialText)
            .IsEnabled_Lambda([this]() { return !State().bBusy && !State().bHasSession && !State().bUnknown && !State().bHandoffPending; });
    }

    TSharedRef<SWidget> SessionForm()
    {
        using namespace LiveHud;
        TSharedPtr<SButton> CreateButton;
        const auto Form = SNew(SVerticalBox).Visibility_Lambda([this]() { return Visible(!ReviewingWarlords.IsOpen()); })
            + SVerticalBox::Slot().AutoHeight()[BoardAidControls()]
            + SVerticalBox::Slot().AutoHeight()[SAssignNew(PreferenceControls, SVerticalBox)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 6)[Label(TEXT("CORE CONNECTION"), 10, Brass, true)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
            [SNew(STextBlock).Font(Font(17, true)).ColorAndOpacity(Ice)
                .Text_Lambda([this]() { return FText::FromString(State().bHasSession ? TEXT("Session details") : TEXT("Start a game")); })]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
            [SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Muted).AutoWrapText(true)
                .Text(FText::FromString(TEXT("Create a game as Player A and follow Action. Reopen as A or B. Use Attach to keep the game between launches.")))]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[Label(TEXT("Server address"), 11, Ice, true)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST && WITH_E02_AUTOMATION_DRIVER
                .Expose(EndpointSlotForTests)
#endif
                [EndpointField(FText::FromString(Scene->Endpoint))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SAssignNew(CreateButton, SButton).ButtonStyle(Button(true)).ContentPadding(FMargin(12,10)).HAlign(HAlign_Center).Text(FText::FromString(TEXT("Create a game")))
                    .IsEnabled_Lambda([this]() { return !State().bBusy && !State().bHasSession && !State().bUnknown && !State().bHandoffPending; })
                    .OnClicked_Lambda([this]()
                    {
                        if (!Scene || !Scene->Session.IsValid() || ReviewingWarlords.IsOpen()) { return FReply::Handled(); }
                        Scene->Endpoint = EndpointBox->GetText().ToString();
                        Scene->Session->CreateAndStart(Scene->Endpoint);
                        return FReply::Handled();
                    })]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
                [SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("Session ID")))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SAssignNew(SessionIdSlot, SBox)[SessionIdField()]]
                + SVerticalBox::Slot().AutoHeight()[SAssignNew(ReturnControls, SVerticalBox)]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [OpenSessionButton(TEXT("Open existing session"), TEXT("player-a"))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [OpenSessionButton(TEXT("Open as B"), TEXT("player-b"))]
                + SVerticalBox::Slot().AutoHeight()
                [WarlordButton(TEXT("Two Warlords"), EWarlordAction::Preview)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 6)
            [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Muted)
                .Text_Lambda([this]() { return FText::FromString(State().Status); })]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SessionDetails()]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
                    {
                        const auto& Value = State();
                        const FString TacticalSummary = Value.OpeningTacticalSummary();
                        if (!TacticalSummary.IsEmpty())
                        {
                            const FString Fixed = Value.ViewerPlayerId != Value.OpeningTacticalOwner
                                ? Value.MissionSummary.Replace(TEXT("_"), TEXT(" ")) + TEXT("\n\n") : FString();
                            return FText::FromString(Fixed + TacticalSummary);
                        }
                        return FText::FromString(Value.TacticalCards.IsEmpty() ? Value.MissionSummary :
                            TEXT("Active Tactical missions\n") + FString::Join(Value.TacticalCards, TEXT("\n")));
                    })]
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
            + SVerticalBox::Slot().AutoHeight()
            [SNew(STextBlock).Font(Font(11, true)).AutoWrapText(true).ColorAndOpacity(Mint)
                .Visibility_Lambda([this]() { return Visible(!Warhammer::LiveCore::TurnEndAwardsSummary(State()).IsEmpty()); })
                .Text_Lambda([this]() { return FText::FromString(Warhammer::LiveCore::TurnEndAwardsSummary(State())); })]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
            [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Muted)
                .Text(FText::FromString(TEXT("Terrain and tokens are advisory. Pink marks a draft. Click the board to focus. Use F to frame after zooming.")))];
        // The form can move under a second click when the Session tab disappears.
        ConsumeDoubleClicks(*CreateButton);
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST && WITH_E02_AUTOMATION_DRIVER
        CreateForTests = CreateButton;
#endif
        return Form;
    }

    TSharedPtr<SVerticalBox> RosterUnits;
    TSharedPtr<SVerticalBox> IntelUnits;
    TArray<Warhammer::LiveCore::FPlacedUnitRow> PlacedRows;
    TArray<Warhammer::LiveCore::FReserveUnitRow> ReserveRows;
    uint64 RosterVersion = 0;

    template <typename RowType>
    bool CurrentRosterRow(const TArray<RowType>& Rows, int32 Index, uint64 Version) const
    {
        if (!Scene || !Scene->Session || RosterVersion != Version || !Rows.IsValidIndex(Index)) { return false; }
        const auto& Row = Rows[Index];
        const auto& View = State();
        return Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            Row.ProjectionVersion == View.ProjectionVersion && Row.Revision == View.ProjectionRevision &&
            Row.SessionId.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
            Row.ViewerPlayerId.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive) &&
            Scene->RenderedProjectionVersion == View.ProjectionVersion &&
            Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
            Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive);
    }

    bool CurrentPlacedRow(int32 Index, uint64 Version) const
    {
        return CurrentRosterRow(PlacedRows, Index, Version);
    }

    bool CurrentReserveRow(int32 Index, uint64 Version) const
    {
        return CurrentRosterRow(ReserveRows, Index, Version) &&
            ReserveRows[Index].RequestId.Equals(State().RequestId, ESearchCase::CaseSensitive);
    }

    enum class EReserveSurface : uint8 { Action, Roster, Intel };

    FReply InspectReserve(int32 Index, uint64 Version, EReserveSurface Surface, uint64 ActionVersion)
    {
        if (!CurrentReserveRow(Index, Version) ||
            (Surface == EReserveSurface::Action && (Page != EPage::Orders || ActionVersion != EditorVersion)) ||
            (Surface == EReserveSurface::Roster && Page != EPage::Roster) ||
            (Surface == EReserveSurface::Intel && !HudSize.bWide)) { return FReply::Handled(); }
        const int32 Option = Warhammer::LiveCore::InspectReserveUnit(State(), ReserveRows[Index]);
        if (Option == INDEX_NONE) { return FReply::Handled(); }

        // Retire the placed selection, tint and overlap cycle. A reserve has no board token.
        Scene->CancelAim();
        Scene->SetSelectedModel(INDEX_NONE);
        Scene->FocusedOption = Option;
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    FReply InspectRosterRow(int32 Index, uint64 Version, bool bIntel)
    {
        if ((bIntel ? !HudSize.bWide : Page != EPage::Roster) || !CurrentPlacedRow(Index, Version))
        { return FReply::Handled(); }
        const auto& Row = PlacedRows[Index];
        const int32 Model = Warhammer::LiveCore::InspectPlacedUnit(State(), Row, Scene->SelectedModel);
        if (Model == INDEX_NONE) { return FReply::Handled(); }
        for (int32 Member : Row.Members)
        {
            if (!Scene->ModelTokens.IsValidIndex(Member) || !Scene->ModelTokens[Member].Mesh.IsValid())
            { return FReply::Handled(); }
        }
        Scene->CancelAim();
        Scene->SetSelectedModel(Model);
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    void RefreshRosterUnits()
    {
        using namespace LiveHud;
        // A projection counter can start over on a new session or return handoff.
        // A retained button must also match this panel's own generation.
        ++RosterVersion;
        PlacedRows = Warhammer::LiveCore::PlacedUnitRows(State());
        ReserveRows = Warhammer::LiveCore::ReserveUnitRows(State());
        const TWeakPtr<SLiveCorePanel> WeakPanel = SharedThis(this);
        for (bool bIntel : {false, true})
        {
            const auto& List = bIntel ? IntelUnits : RosterUnits;
            List->ClearChildren();
            if (PlacedRows.IsEmpty() && ReserveRows.IsEmpty()) { continue; }
            if (!PlacedRows.IsEmpty())
            { List->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Label(TEXT("PLACED UNITS"), 10, Mint, true)]; }
            for (int32 Index = 0; Index < PlacedRows.Num(); ++Index)
            {
                List->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
                [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(9, 7)).HAlign(HAlign_Fill)
                    .OnClicked(this, &SLiveCorePanel::InspectRosterRow, Index, RosterVersion, bIntel)
                    [SNew(STextBlock).AutoWrapText(true).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                        .Font(Font(10, true))
                        .ColorAndOpacity_Lambda([WeakPanel, Index, Version = RosterVersion]()
                        {
                            const auto Pinned = WeakPanel.Pin();
                            const bool bSelected = Pinned && Pinned->CurrentPlacedRow(Index, Version) &&
                                Pinned->PlacedRows[Index].Members.Contains(Pinned->Scene->SelectedModel);
                            return FSlateColor(bSelected ? Mint : Ice);
                        })
                        .Text_Lambda([WeakPanel, Index, Version = RosterVersion]()
                        {
                            const auto Pinned = WeakPanel.Pin();
                            if (!Pinned || !Pinned->CurrentPlacedRow(Index, Version)) { return FText::GetEmpty(); }
                            const auto& Row = Pinned->PlacedRows[Index];
                            const bool bSelected = Row.Members.Contains(Pinned->Scene->SelectedModel);
                            return FText::FromString(FString::Printf(TEXT("%s   /   %s   /   %d placed\n%s"),
                                bSelected ? TEXT("Selected") : TEXT("Inspect"), *Player(Row.OwnerPlayerId),
                                Row.Members.Num(), *Row.Label));
                        })]];
            }
            if (!ReserveRows.IsEmpty())
            { List->AddSlot().AutoHeight().Padding(0, 10, 0, 8)[Label(TEXT("RESERVE CHOICES"), 10, Mint, true)]; }
            const auto Surface = bIntel ? EReserveSurface::Intel : EReserveSurface::Roster;
            for (int32 Index = 0; Index < ReserveRows.Num(); ++Index)
            {
                List->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
                [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(9, 7)).HAlign(HAlign_Fill)
                    .OnClicked(this, &SLiveCorePanel::InspectReserve, Index, RosterVersion, Surface, uint64(0))
                    [SNew(STextBlock).AutoWrapText(true).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                        .Font(Font(10, true))
                        .ColorAndOpacity_Lambda([WeakPanel, Index, Version = RosterVersion]()
                        {
                            const auto Pinned = WeakPanel.Pin();
                            const bool bSelected = Pinned && Pinned->CurrentReserveRow(Index, Version) &&
                                Pinned->ReserveRows[Index].OptionIndex == Pinned->Scene->FocusedOption;
                            return FSlateColor(bSelected ? Mint : Ice);
                        })
                        .Text_Lambda([WeakPanel, Index, Version = RosterVersion]()
                        {
                            const auto Pinned = WeakPanel.Pin();
                            if (!Pinned || !Pinned->CurrentReserveRow(Index, Version)) { return FText::GetEmpty(); }
                            const auto& Row = Pinned->ReserveRows[Index];
                            const bool bSelected = Row.OptionIndex == Pinned->Scene->FocusedOption;
                            return FText::FromString(FString::Printf(TEXT("%s   /   %s   /   %d %s\n%s\n%s"),
                                bSelected ? TEXT("Selected") : TEXT("Inspect"), *Player(Row.ViewerPlayerId),
                                Row.ModelIds.Num(), Row.ModelIds.Num() == 1 ? TEXT("model") : TEXT("models"),
                                *Row.Label, *Row.UnitId));
                        })]];
            }
            List->AddSlot().AutoHeight().Padding(0, 10, 0, 6)[Label(TEXT("ORIGINAL SELECTIONS"), 10, Brass, true)];
        }
    }

    TSharedRef<SWidget> RosterText()
    {
        using namespace LiveHud;
        return SNew(STextBlock).Font(Font(11)).AutoWrapText(true).ColorAndOpacity(Muted)
            .Text_Lambda([this]() { return FText::FromString(LiveCorePresentation::BuildPublicRosterSummary(State())); });
    }

    const Warhammer::LiveCore::FReserveUnitRow* FocusedReserve() const
    {
        if (!Scene || Scene->SelectedModel != INDEX_NONE || Scene->FocusedOption == INDEX_NONE) { return nullptr; }
        const int32 Index = ReserveRows.IndexOfByPredicate([this](const auto& Row)
            { return Row.OptionIndex == Scene->FocusedOption; });
        return CurrentReserveRow(Index, RosterVersion) ? &ReserveRows[Index] : nullptr;
    }

    FText InspectionDetails() const
    {
        if (!Scene) { return FText::GetEmpty(); }
        if (const auto* Row = FocusedReserve())
        {
            return FText::FromString(FString::Printf(
                TEXT("%s   /   %d %s in reserve\nNo board position.\nUnit   %s\n%s\nClick empty space to clear."),
                *LiveHud::Player(Row->ViewerPlayerId), Row->ModelIds.Num(),
                Row->ModelIds.Num() == 1 ? TEXT("model") : TEXT("models"),
                *Row->UnitId, *FString::Join(Row->ModelIds, TEXT("\n"))));
        }
        const auto& View = State();
        FString Summary = Warhammer::LiveCore::ModelSummary(View, Scene->SelectedModel, Scene->FocusedOption,
            Scene->OwnerStripes.IsValid() && !Scene->OwnerStripes->IsHidden());
        if ((View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedPlaced ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedForm ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedMovement ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedAction ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedOverwatch ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingWindow ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingUnit ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedWarpSurge ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedBindingShadow ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderCommand ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedBeforeShock ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedAfterAbilities ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderMovement ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderAction ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderOverwatch ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderShooting ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedRoundTwoOrder ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedRoundTwoForm ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedRoundTwoMovement ||
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingType) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.Models.IsValidIndex(Scene->SelectedModel))
        {
            const auto& Model = View.Models[Scene->SelectedModel];
            if (Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive))
            { Summary = AttachedBaseLabel(Model.Ellipse, Model.RadiusInches) + TEXT("\n") + Summary; }
        }
        return FText::FromString(Summary);
    }

    TSharedRef<SWidget> Inspector()
    {
        using namespace LiveHud;
        return SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Layer).Padding(15, 10)
        [SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
            [SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Mint)
                .Text_Lambda([this]()
                {
                    if (FocusedReserve()) { return FText::FromString(TEXT("RESERVE UNIT")); }
                    if (Scene && State().Options.IsValidIndex(Scene->FocusedOption))
                    { return FText::FromString(TEXT("HIGHLIGHTED UNIT")); }
                    return FText::FromString(TEXT("MODEL INSPECTOR"));
                })]
            + SVerticalBox::Slot().FillHeight(1)
            [SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)
                + SScrollBox::Slot()
                [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(Ice).AutoWrapText(true)
                    .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                    .Visibility_Lambda([this]() { return Visible(Scene && State().Options.IsValidIndex(Scene->FocusedOption)); })
                    .Text_Lambda([this]() { return Scene && State().Options.IsValidIndex(Scene->FocusedOption)
                        ? FText::FromString(State().Options[Scene->FocusedOption].Label) : FText::GetEmpty(); })]
                + SScrollBox::Slot()
                [SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Ice).AutoWrapText(true)
                    .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                    .Text(this, &SLiveCorePanel::InspectionDetails)]]];
    }

    TSharedRef<SWidget> Intel()
    {
        using namespace LiveHud;
        return SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(HudSize.IntelWidth); })
            .Visibility_Lambda([this]() { return Visible(HudSize.bWide && State().bHasSession); })
            [SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Panel).Padding(0)
                [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(210)[Inspector()]]
                    + SVerticalBox::Slot().AutoHeight().Padding(16, 20, 12, 8)[Label(TEXT("PUBLIC ROSTER"), 10, Brass, true)]
                    + SVerticalBox::Slot().FillHeight(1).Padding(16, 6, 8, 12)
                    [SAssignNew(IntelScroll, SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)
                        + SScrollBox::Slot().Padding(0, 0, 7, 0)[SAssignNew(IntelUnits, SVerticalBox)]
                        + SScrollBox::Slot().Padding(0, 0, 7, 0)[RosterText()]]]];
    }

    TSharedRef<SWidget> Side()
    {
        using namespace LiveHud;
        return SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(HudSize.ActionWidth); })
        [SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Panel).Padding(0)
        [SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [SNew(SHorizontalBox).Visibility_Lambda([this]() { return Visible(State().bHasSession); })
                + SHorizontalBox::Slot().FillWidth(1)[Tab(EPage::Orders, TEXT("Action"))]
                + SHorizontalBox::Slot().FillWidth(1)[Tab(EPage::Roster, TEXT("Roster"))]
                + SHorizontalBox::Slot().FillWidth(1)[Tab(EPage::Session, TEXT("Session"))]]
            + SVerticalBox::Slot().AutoHeight()
            [SNew(SBox).MaxDesiredHeight(112)
                .Visibility_Lambda([this]() { return Visible(!State().Error.IsEmpty() || State().bCanReconcile ||
                    (Scene && (!Scene->SceneError.IsEmpty() || !Scene->CameraError.IsEmpty()))); })
                [SNew(SScrollBox)
                    + SScrollBox::Slot().Padding(14, 10)
                    [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Warning)
                        .Text_Lambda([this]()
                        {
                            if (!Scene) { return FText::GetEmpty(); }
                            return FText::FromString(State().Error +
                                (Scene->SceneError.IsEmpty() ? FString() : TEXT("\n") + Scene->SceneError) +
                                (Scene->CameraError.IsEmpty() ? FString() : TEXT("\n") + Scene->CameraError));
                        })]
                    + SScrollBox::Slot().Padding(14, 0, 14, 6)
                    [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(8, 6))
                        .Visibility_Lambda([this]() { return Visible(State().bCanReconcile); })
                        .IsEnabled_Lambda([this]() { return State().bCanReconcile && !State().bBusy; })
                        .OnClicked_Lambda([this]()
                        {
                            if (Scene && Scene->Session) { Scene->Session->ReconcileUnknown(); }
                            return FReply::Handled();
                        })
                        [Label(TEXT("Reconcile unknown command"), 10, Warning, true)]]]]
            + SVerticalBox::Slot().FillHeight(1).Padding(16, 14, 7, 10)
            [SNew(SOverlay)
                + SOverlay::Slot()
                [SAssignNew(OrdersScroll, SLiveActionScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)
                    .Visibility_Lambda([this]() { return Visible(State().bHasSession && Page == EPage::Orders); })
                    + SScrollBox::Slot().Padding(0, 0, 9, 0)[Orders()]]
                + SOverlay::Slot()
                [SAssignNew(RosterScroll, SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)
                    .Visibility_Lambda([this]() { return Visible(State().bHasSession && Page == EPage::Roster); })
                    + SScrollBox::Slot().Padding(0, 0, 9, 12)[Label(TEXT("Public roster"), 16, Ice, true)]
                    + SScrollBox::Slot().Padding(0, 0, 9, 0)[SAssignNew(RosterUnits, SVerticalBox)]
                    + SScrollBox::Slot().Padding(0, 0, 9, 0)[RosterText()]]
                + SOverlay::Slot()
                [SAssignNew(SessionScroll, SLiveSessionScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)
                    .Visibility_Lambda([this]() { return Visible(!State().bHasSession || Page == EPage::Session); })
                    + SScrollBox::Slot().Padding(0, 0, 9, 0)[SAssignNew(WarlordControls, SVerticalBox)]
                    + SScrollBox::Slot().Padding(0, 0, 9, 0)[SessionForm()]]]]];
    }

    TSharedRef<SWidget> Footer()
    {
        using namespace LiveHud;
        return SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Panel).Padding(16, 0)
        [SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(STextBlock).ColorAndOpacity(Mint).Font(Font(10, true))
                .Text_Lambda([this]() { return FText::FromString(State().bBusy ? TEXT("SYNCING") :
                    State().bUnknown ? TEXT("UNRESOLVED") : State().FinalResult.IsSet() ? TEXT("FINAL") :
                    State().bHasSession ? TEXT("LIVE") : TEXT("OFFLINE")); })]
            + SHorizontalBox::Slot().FillWidth(1).Padding(16, 0).VAlign(VAlign_Center)
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST
            [SAssignNew(StatusForTests, STextBlock)
#else
            [SNew(STextBlock)
#endif
                .ColorAndOpacity(Muted).Font(Font(10)).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                .Text_Lambda([this]() { return FText::FromString(State().Status); })]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(STextBlock).ColorAndOpacity(Ice).Font(Font(10, true))
                .Text_Lambda([this]()
                {
                    const auto& V = State();
                    return V.bHasSession ? FText::FromString(FString::Printf(TEXT("REV  %lld      /      ACCEPTED  %d      /      HTTP  %d"),
                        static_cast<long long>(V.SessionRevision), V.AcceptedActionCount, V.LastHttpStatus)) : FText::GetEmpty();
                })]];
    }

    void Construct(const FArguments&, FLiveCoreScene* InScene, TSharedRef<SWidget> Board)
    {
        using namespace LiveHud;
        Scene = InScene;
        // Only interactive player windows have file access. Read staged JSON only on a guarded click.
        if (Scene->PreferenceStore.Status() != EPreferenceFileStatus::Disabled)
        {
            ReadArcade = &Warhammer::LiveCore::ReadArcadePreferences;
            ExportCopy = &Warhammer::LiveCore::ExportArcadePreferences;
        }
        ChildSlot
        [SNew(SDPIScaler).DPIScale_Lambda([this]() { return HudSize.Scale; })
        [SNew(SOverlay)
            + SOverlay::Slot()
            [SNew(SVerticalBox).Visibility_Lambda([this]() { return Visible(!State().bHandoffPending); })
                + SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(HudHeaderHeight)[Header()]]
                + SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(HudDividerHeight)[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Brass)]]
                + SVerticalBox::Slot().FillHeight(1)
                [SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth()[Side()]
                    + SHorizontalBox::Slot().FillWidth(1)
                    [SNew(SVerticalBox)
                        + SVerticalBox::Slot().FillHeight(1)[Board]
                        + SVerticalBox::Slot().AutoHeight()
                        [SNew(SBox).HeightOverride(HudInspectorHeight)
                            .Visibility_Lambda([this]() { return Visible(!HudSize.bWide && State().bHasSession); })[Inspector()]]]
                    + SHorizontalBox::Slot().AutoWidth()[Intel()]]
                + SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(HudFooterHeight)[Footer()]]]
            + SOverlay::Slot()
            [SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Ink).HAlign(HAlign_Center).VAlign(VAlign_Center)
                .Visibility_Lambda([this]() { return Visible(State().bHandoffPending); })
                [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SLiveHudMark)]
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 20)
                    [Label(TEXT("Private view hidden"), 22, Ice, true)]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 20)
                    [SNew(STextBlock).WrapTextAt(460).Justification(ETextJustify::Center).Font(Font(13))
                        .ColorAndOpacity_Lambda([this]() { return FSlateColor(State().Error.IsEmpty() || State().bBusy
                            ? LiveHud::Muted : LiveHud::Warning); })
                        .Text_Lambda([this]() { return FText::FromString(Warhammer::LiveCore::HandoffNotice(
                            State().bBusy, !State().Error.IsEmpty(), State().LastHttpStatus)); })]
                    + SVerticalBox::Slot().AutoHeight()
                    [SNew(SButton).ButtonStyle(Button(true)).ContentPadding(FMargin(16, 12)).HAlign(HAlign_Center)
                        .IsEnabled_Lambda([this]() { return State().bHandoffPending && !State().bBusy && !State().bUnknown; })
                        .OnClicked_Lambda([this]()
                        {
                            if (Scene && Scene->Session) { Scene->Session->ContinuePlayerHandoff(); }
                            return FReply::Handled();
                        })
                        [SNew(STextBlock).ColorAndOpacity(Ink).Font(Font(12, true))
                            .Text_Lambda([this]()
                            {
                                const FString Verb = State().Error.IsEmpty() || State().bBusy ? TEXT("Ready") : TEXT("Retry");
                                return FText::FromString(Verb + TEXT("   /   ") + LiveHud::Player(State().HandoffTargetPlayerId));
                            })]]]]]];
        RefreshRosterUnits();
        RefreshSessionControls();
        RefreshOptions();
    }

    void AddUnitChoice(const FLiveCoreOption& Option, int32 Index)
    {
        using namespace LiveHud;
        const auto& Unit = Option.OfferedUnit.GetValue();
        const bool bPlaced = Unit.Location == ELiveCoreUnitLocation::Battlefield;
        const TCHAR* Where = bPlaced ? TEXT("Battlefield")
            : Unit.Location == ELiveCoreUnitLocation::Embarked ? TEXT("Embarked") : TEXT("In reserve");
        const FString Detail = FString::Printf(TEXT("%s   /   %d %s"), Where, Unit.ModelIds.Num(),
            Unit.ModelIds.Num() == 1 ? TEXT("model") : TEXT("models"));
        TSharedPtr<SHorizontalBox> Buttons;
        Options->AddSlot().AutoHeight().Padding(0, 0, 0, 10)
        [SNew(SBorder).BorderImage(White()).Padding(3, 0, 0, 0)
            .BorderBackgroundColor_Lambda([this, Index]()
            { return Scene && Scene->FocusedOption == Index ? LiveHud::Mint : LiveHud::Edge; })
            [SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Layer).Padding(12, 10)
                [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [SNew(STextBlock).AutoWrapText(true).Font(Font(12, true)).ColorAndOpacity(Ice)
                        .WrappingPolicy(Option.bShowShootingUnitId ? ETextWrappingPolicy::AllowPerCharacterWrapping :
                            ETextWrappingPolicy::DefaultWrapping)
                        .Text(FText::FromString(Option.bShowShootingUnitId || Option.bRequiresResolveTarget
                            ? State().FiniteOptionLabel(Index) : Option.Label))]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 10)
                    [SNew(STextBlock).AutoWrapText(true).Font(Font(10)).ColorAndOpacity(Mint)
                        .Text_Lambda([this, Detail, Index, bPlaced]()
                        {
                            if (!Scene || Scene->FocusedOption != Index) { return FText::FromString(Detail); }
                            return FText::FromString(FString(bPlaced ? TEXT("Highlighted   /   ") : TEXT("Selected   /   ")) + Detail);
                        })]
                    + SVerticalBox::Slot().AutoHeight()[SAssignNew(Buttons, SHorizontalBox)]]]];
        if (bPlaced)
        {
            Buttons->AddSlot().FillWidth(1).Padding(0, 0, 6, 0)
            [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(4, 8)).HAlign(HAlign_Center)
                .IsEnabled(Option.bAvailable && Warhammer::LiveCore::CanInspect(State()))
                .OnClicked(this, &SLiveCorePanel::ShowUnit, Index, EditorVersion)
                [Label(TEXT("Show on board"), 10, Ice, true)]];
        }
        else if (Unit.Location == ELiveCoreUnitLocation::Reserve)
        {
            const int32 RowIndex = ReserveRows.IndexOfByPredicate([Index](const auto& Row)
                { return Row.OptionIndex == Index; });
            if (RowIndex != INDEX_NONE)
            {
                Buttons->AddSlot().FillWidth(1).Padding(0, 0, 6, 0)
                [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(4, 8)).HAlign(HAlign_Center)
                    .OnClicked(this, &SLiveCorePanel::InspectReserve, RowIndex, RosterVersion,
                        EReserveSurface::Action, EditorVersion)
                    [Label(TEXT("Inspect reserve"), 10, Ice, true)]];
            }
        }
        if (State().ResolveTargets || Option.bRequiresResolveTarget)
        {
            const TWeakPtr<const FLiveCoreResolveTargets> Delivery = State().ResolveTargets;
            TSharedPtr<SButton> Resolve;
            Buttons->AddSlot().FillWidth(1)
            [SAssignNew(Resolve, SButton).ButtonStyle(Button(true)).ContentPadding(FMargin(4, 8)).HAlign(HAlign_Center)
                .IsEnabled(State().CurrentResolveTargets() != nullptr)
                .OnClicked_Lambda([this, Delivery, Index, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        EditorProjection == State().ProjectionVersion && Offer)
                    { Scene->Session->SubmitResolveTarget(*Offer, Index); }
                    return FReply::Handled();
                })
                [Label(TEXT("Submit now"), 10, Ink, true)]];
            ConsumeDoubleClicks(*Resolve);
            return;
        }
        if (State().HeroicCharge || Option.bRequiresHeroicCharge)
        {
            const TWeakPtr<const FLiveCoreHeroicCharge> Delivery = State().HeroicCharge;
            TSharedPtr<SButton> Confirm;
            Buttons->AddSlot().FillWidth(1)
            [SAssignNew(Confirm, SButton).ButtonStyle(Button(true)).ContentPadding(FMargin(4, 8)).HAlign(HAlign_Center)
                .IsEnabled(State().CurrentHeroicCharge() != nullptr)
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        EditorProjection == State().ProjectionVersion && Offer && Offer.Get() == State().CurrentHeroicCharge())
                    { Scene->Session->SubmitHeroicCharge(*Offer); }
                    return FReply::Handled();
                })
                [Label(TEXT("Confirm Charge"), 10, Ink, true)]];
            ConsumeDoubleClicks(*Confirm);
            return;
        }
        const TWeakPtr<const FLiveCoreOpeningOffer> ButtonOffer = State().OpeningButtonOffer();
        TSharedPtr<SButton> Submit;
        Buttons->AddSlot().FillWidth(1)
        [SAssignNew(Submit, SButton).ButtonStyle(Button(true)).ContentPadding(FMargin(4, 8)).HAlign(HAlign_Center)
            .IsEnabled(Option.bAvailable && !State().bBusy && !State().bUnknown)
            .OnClicked(this, &SLiveCorePanel::SubmitOption, Index, EditorVersion, ButtonOffer)
            [Label(TEXT("Submit now"), 10, Ink, true)]];
        // A fast Command or Heroic Intervention receipt can put this choice under the second press on Confirm.
        if ((State().Setup496 && State().FixedShootingOffer) || State().HasOpeningScoutEnd() ||
            State().RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
            State().RequestType.Equals(TEXT("select_charge_targets"), ESearchCase::CaseSensitive) || State().CurrentBlessings())
        { ConsumeDoubleClicks(*Submit); }
    }

    enum class EDeclarationAction { Toggle, Review, Cancel, Confirm };
    enum class EShotAction { Toggle, FirstTarget, SecondTarget, Review, HoldFire, Cancel, Confirm };
    TArray<int32> SelectedShots;
    TArray<FLiveCoreRifleTarget> TargetedShots;
    FLiveCoreShootingReview ReviewingShot;

    FReply ShotAction(EShotAction Action, uint64 Version, int32 WeaponIndex)
    {
        if (!Scene || !Scene->Session || Version != EditorVersion || State().bBusy || State().bHandoffPending ||
            State().bUnknown || State().bCanReconcile ||
            State().DecisionPresentation != ELiveCoreDecisionPresentation::Shooting) { return FReply::Handled(); }
        const auto Offer = State().Shooting;
        const bool bReview = Action == EShotAction::Confirm || Action == EShotAction::Cancel;
        if (!Offer || bReview != (ReviewingShot.Matches(Offer)) || EditorProjection != State().ProjectionVersion)
        { return FReply::Handled(); }
        if (Action == EShotAction::Toggle)
        {
            if (!Offer->ToggleSelection(SelectedShots, WeaponIndex)) { return FReply::Handled(); }
        }
        else if (Action == EShotAction::FirstTarget || Action == EShotAction::SecondTarget)
        {
            const FString& Target = Action == EShotAction::FirstTarget ? Offer->TargetUnitId : Offer->SecondTargetUnitId;
            if (!Offer->ToggleTarget(TargetedShots, WeaponIndex, Target)) { return FReply::Handled(); }
            RefreshOptions();
            return FReply::Handled();
        }
        else if (Action == EShotAction::Review)
        {
            const bool bStarted = Offer->UsesSplitFire() ? ReviewingShot.BeginTargets(Offer, TargetedShots) :
                ReviewingShot.Begin(Offer, SelectedShots);
            if (!bStarted) { return FReply::Handled(); }
        }
        else if (Action == EShotAction::HoldFire)
        {
            if (Offer->bOverwatchSnap || !ReviewingShot.Begin(Offer, {}, ELiveCoreShootingChoice::HoldFire)) { return FReply::Handled(); }
        }
        else if (Action == EShotAction::Cancel)
        {
            ReviewingShot.Cancel();
        }
        else if (Action == EShotAction::Confirm)
        {
            ReviewingShot.Confirm(*Scene->Session);
            return FReply::Handled();
        }
        RefreshOptions();
        OrdersScroll->ScrollToStart();
        return FReply::Handled();
    }

    bool CurrentRifleView(uint64 Version) const
    {
        if (!Scene || !Scene->Session || Version != EditorVersion) { return false; }
        const auto& View = State();
        return EditorProjection == View.ProjectionVersion && !ReviewingShot.Matches(View.Shooting) &&
            Scene->RenderedProjectionVersion == View.ProjectionVersion &&
            Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
            Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive);
    }

    FReply ShowBearer(Warhammer::LiveCore::FScoutRifleRow Row, uint64 Version)
    {
        if (Page != EPage::Orders || !CurrentRifleView(Version)) { return FReply::Handled(); }
        const int32 Model = Row.BearerIndex(State());
        if (!Scene->ModelTokens.IsValidIndex(Model) || !Scene->ModelTokens[Model].IsVisible()) { return FReply::Handled(); }
        Scene->SetSelectedModel(Model);
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    TSharedRef<SWidget> WithBearer(int32 Index, const TSharedRef<SWidget>& Content)
    {
        using namespace LiveHud;
        if (Index == INDEX_NONE) { return Content; }
        const FScoutRifleRow Row{State().Shooting, Index};
        if (Row.BearerIndex(State()) == INDEX_NONE) { return Content; }

        // The board may rebuild after the panel. Resolve selection on demand,
        // without rebuilding the editor or moving the firing controls.
        const TWeakPtr<SLiveCorePanel> WeakPanel = SharedThis(this);
        const auto Inspecting = [WeakPanel, Row, Version = EditorVersion]()
        {
            const auto Pinned = WeakPanel.Pin();
            return Pinned && Pinned->CurrentRifleView(Version) &&
                Row.Highlights(Pinned->State(), Pinned->Scene->SelectedModel);
        };
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 3, 0)
            [SNew(SBox).WidthOverride(3)
                [SNew(SBorder).BorderImage(White()).Padding(0)
                    .BorderBackgroundColor_Lambda([Inspecting]() { return Inspecting() ? Brass : Edge; })]]
            + SHorizontalBox::Slot().FillWidth(1)[Content]
            + SHorizontalBox::Slot().AutoWidth().Padding(5, 0, 0, 0)
            [SNew(SBox).WidthOverride(98)
                [SNew(SButton).ButtonStyle(Button()).HAlign(HAlign_Center).ContentPadding(FMargin(3, 7))
                    .OnClicked(this, &SLiveCorePanel::ShowBearer, Row, EditorVersion)
                    [SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Brass)
                        .Text_Lambda([Inspecting]() { return FText::FromString(
                            Inspecting() ? TEXT("Inspecting") : TEXT("Show bearer")); })]]];
    }

    void AddShooting()
    {
        using namespace LiveHud;
        const auto& Offer = *State().Shooting;
        const bool bExplicit = Offer.UsesExplicitSelection();
        const bool bReview = ReviewingShot.Matches(State().Shooting);
        const auto Line = [this](const FString& Text, FLinearColor Color, bool bBold = false, int32 WeaponIndex = INDEX_NONE)
        {
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
            [WithBearer(WeaponIndex, SNew(STextBlock).AutoWrapText(true).Font(Font(11, bBold)).ColorAndOpacity(Color)
                .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping).Text(FText::FromString(Text)))];
        };
        const auto WeaponLabel = [this, &Offer](int32 Index)
        {
            const FString Name = Offer.WeaponLabel(Index);
            if (!Offer.UsesBearerRows()) { return Name; }
            const FString& Bearer = Offer.Weapons[Index].AttackerModelId;
            const FLiveCoreModel* Model = State().Models.FindByPredicate([&Bearer](const FLiveCoreModel& Row)
            { return Row.Id.Equals(Bearer, ESearchCase::CaseSensitive); });
            if (!Model) { return Name; }
            if (Offer.IsInPhaseSquad())
            {
                return FString::Printf(TEXT("%d. %s\nPosition (in)   X %.2f   Y %.2f"), Index + 1,
                    *Offer.Weapons[Index].WeaponName, Model->PositionInches.X, Model->PositionInches.Y);
            }
            return FString::Printf(TEXT("%s\nPosition (in)   X %.2f   Y %.2f"),
                *Name, Model->PositionInches.X, Model->PositionInches.Y);
        };
        Line(TEXT("Shooter   /   ") + Offer.UnitId, Ice);
        const bool bHolding = bReview && ReviewingShot.Holding();
        if (bHolding)
        {
            Line(Offer.AllowsReturnSubset() ?
                TEXT("Hold fire   /   Player B's Scouts will finish Shooting. No weapons will fire.") :
                TEXT("Hold fire   /   No weapons will fire. This completes the declaration for this unit."), Ice, true);
        }
        else if (Offer.UsesSplitFire())
        {
            Line(TEXT("Scouts   /   ") + Offer.TargetUnitId, Ice);
            Line(TEXT("Deep Strike   /   ") + Offer.SecondTargetUnitId, Ice);
        }
        else { Line(TEXT("Target   /   ") + Offer.TargetUnitId, Ice); }
        if (bReview && !bHolding && (Offer.AllowsOpeningSubset() || Offer.AllowsReturnSubset()) &&
            SelectedShots.Num() < Offer.EligibleCount)
        {
            Line(FString::Printf(TEXT("Fire %d of %d eligible rifles. The others will not fire this phase."),
                SelectedShots.Num(), Offer.EligibleCount), Ice, true);
            if (SelectedShots.Num() == 1)
            { Line(TEXT("2 attacks. Core selects the target and rifle group automatically."), Ice); }
        }
        for (int32 Index = 0; !bHolding && Index < Offer.Weapons.Num(); ++Index)
        {
            const auto& Weapon = Offer.Weapons[Index];
            if (Offer.UsesSplitFire())
            {
                if (!bReview) { Line(WeaponLabel(Index), Ice, true, Index); }
                const auto TargetRow = [&](const TCHAR* Title, const FString& Unit, const FString& Reason, EShotAction Action)
                {
                    if (bReview)
                    {
                        if (ReviewingShot.IncludesTarget(Index, Unit))
                        {
                            Line(WeaponLabel(Index) + TEXT("\nNormal   /   ") + Title, Mint, true);
                            Line(TEXT("Weapon copy   /   ") + Weapon.WeaponId, Ice);
                        }
                        return;
                    }
                    if (!Reason.IsEmpty())
                    {
                        Line(FString(Title) + TEXT("   /   Unavailable — ") + Reason.Replace(TEXT("_"), TEXT(" ")), Muted);
                        return;
                    }
                    const bool bChosen = TargetedShots.ContainsByPredicate(
                        [&](const FLiveCoreRifleTarget& Row) { return Row.Matches(Index, Unit); });
                    const FString Caption = FString(bChosen ? TEXT("[x]   ") : TEXT("[ ]   ")) + Title;
                    Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
                    [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(10, 8))
                        .OnClicked(this, &SLiveCorePanel::ShotAction, Action, EditorVersion, Index)
                        [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(bChosen ? Mint : Ice)
                            .Text(FText::FromString(Caption))]];
                };
                TargetRow(TEXT("Scouts"), Offer.TargetUnitId, Weapon.UnavailableReason, EShotAction::FirstTarget);
                TargetRow(TEXT("Deep Strike"), Offer.SecondTargetUnitId, Weapon.SecondUnavailableReason, EShotAction::SecondTarget);
                continue;
            }
            if (!Weapon.UnavailableReason.IsEmpty()) { continue; }
            const bool bSelected = bReview ? ReviewingShot.Includes(Index) : SelectedShots.Contains(Index);
            const FString Name = WeaponLabel(Index);
            if (bReview || !bExplicit)
            {
                if (bSelected)
                {
                    Line(Name + (Offer.bOverwatchSnap ? TEXT("   /   Snap") : Offer.IsAssault() ? TEXT("   /   Assault") : TEXT("   /   Normal")), Mint, true);
                    if ((Offer.bRangerRifle || Offer.UsesBearerRows()) && bReview) { Line(TEXT("Weapon copy   /   ") + Weapon.WeaponId, Ice); }
                }
                continue;
            }
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [WithBearer(Index, SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(10, 8))
                .OnClicked(this, &SLiveCorePanel::ShotAction, EShotAction::Toggle, EditorVersion, Index)
                [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(bSelected ? Mint : Ice).AutoWrapText(true)
                    .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                    .Text(FText::FromString((bSelected ? TEXT("[x]   ") : TEXT("[ ]   ")) + Name))])];
        }
        if (!bReview)
        {
            for (const FString& UnitId : Offer.OutOfRangeTargetIds)
            {
                const FString Title = Offer.UsesSplitFire() ? TEXT("Reserve vehicle   /   ") + UnitId : UnitId;
                Line(Title + TEXT("   /   All rifles out of range"), Muted);
            }
            for (int32 Index = 0; !Offer.UsesSplitFire() && Index < Offer.Weapons.Num(); ++Index)
            {
                const auto& Other = Offer.Weapons[Index];
                if (!Other.UnavailableReason.IsEmpty())
                {
                    const FString Name = WeaponLabel(Index);
                    Line(Name + TEXT("   /   Unavailable — ") +
                        Other.UnavailableReason.Replace(TEXT("_"), TEXT(" ")), Muted, false, Index);
                }
            }
        }
        const FString ConfirmLabel = Offer.bOverwatchSnap ? TEXT("Confirm Snap Shooting") : bHolding ? TEXT("Confirm hold fire") : bExplicit ? TEXT("Confirm shooting") : TEXT("Confirm shot");
        const int32 SelectionCount = Offer.UsesSplitFire() ? TargetedShots.Num() : SelectedShots.Num();
        const FString ReviewLabel = Offer.bOverwatchSnap ? FString::Printf(TEXT("Review Snap Shooting (%d)"), SelectionCount) :
            bExplicit ? FString::Printf(TEXT("Review selected (%d)"), SelectionCount)
            : TEXT("Review ") + Offer.Weapons[Offer.EligibleIndex].WeaponName;
        TSharedPtr<SButton> SendButton;
        Options->AddSlot().AutoHeight().Padding(0, 4, 0, 6)
        [SAssignNew(SendButton, SButton).ButtonStyle(Button(true)).ContentPadding(FMargin(10, 10)).HAlign(HAlign_Center)
            .IsEnabled(bHolding || (Offer.bOpeningScoutDeclaration ?
                Offer.AllowsSelection(ELiveCoreShootingChoice::Fire, SelectionCount) : SelectionCount > 0))
            .OnClicked(this, &SLiveCorePanel::ShotAction, bReview ? EShotAction::Confirm : EShotAction::Review,
                EditorVersion, int32(INDEX_NONE))
            [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(Ink).AutoWrapText(true)
                .Text(FText::FromString(bReview ? ConfirmLabel : ReviewLabel))]];
        if (bReview)
        {
            // Reflow can put Confirm under a double click on either review button.
            SendButton->SetOnMouseDoubleClick(FPointerEventHandler::CreateLambda(
                [](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); }));
        }
        if (!bReview && !Offer.AllowsSelection(ELiveCoreShootingChoice::HoldFire, 0)) { return; }
        if (!bReview)
        {
            Options->AddSlot().AutoHeight()
            [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(10, 10)).HAlign(HAlign_Center)
                .OnClicked(this, &SLiveCorePanel::ShotAction, EShotAction::HoldFire, EditorVersion, int32(INDEX_NONE))
                [Label(TEXT("Review holding fire"), 11, Ice, true)]];
        }
        else
        {
            Options->AddSlot().AutoHeight()
            [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(10, 10)).HAlign(HAlign_Center)
                .OnClicked(this, &SLiveCorePanel::ShotAction, EShotAction::Cancel, EditorVersion, int32(INDEX_NONE))
                [Label(TEXT("Cancel"), 11, Ice, true)]];
        }
    }

    int32 SelectedProfile = INDEX_NONE;
    TWeakPtr<const FLiveCoreMeleeOffer> ReviewingMelee;

    FReply MeleeAction(EDeclarationAction Action, uint64 Version, int32 ProfileIndex)
    {
        if (!Scene || !Scene->Session || Version != EditorVersion || State().bBusy || State().bHandoffPending ||
            State().bUnknown || State().bCanReconcile ||
            State().DecisionPresentation != ELiveCoreDecisionPresentation::Melee) { return FReply::Handled(); }
        const auto Offer = State().Melee;
        const bool bReview = Action == EDeclarationAction::Confirm || Action == EDeclarationAction::Cancel;
        if (!Offer || bReview != (ReviewingMelee.Pin() == Offer) || EditorProjection != State().ProjectionVersion)
        { return FReply::Handled(); }
        if (Action == EDeclarationAction::Toggle)
        {
            if (!Offer->Profiles.IsValidIndex(ProfileIndex)) { return FReply::Handled(); }
            SelectedProfile = ProfileIndex;
        }
        else if (Action == EDeclarationAction::Review)
        {
            if (!Offer->Profiles.IsValidIndex(SelectedProfile)) { return FReply::Handled(); }
            ReviewingMelee = Offer;
        }
        else if (Action == EDeclarationAction::Cancel) { ReviewingMelee.Reset(); }
        else
        {
            Scene->Session->SubmitMelee(*Offer, SelectedProfile);
            return FReply::Handled();
        }
        RefreshOptions();
        OrdersScroll->ScrollToStart();
        return FReply::Handled();
    }

    void AddMelee()
    {
        using namespace LiveHud;
        const auto& Offer = *State().Melee;
        const bool bReview = ReviewingMelee.Pin() == State().Melee;
        const auto Line = [this](const FString& Text, FLinearColor Color, bool bBold = false)
        {
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
            [SNew(STextBlock).AutoWrapText(true).Font(Font(11, bBold)).ColorAndOpacity(Color)
                .Text(FText::FromString(Text))];
        };
        Line(TEXT("Fighter   /   ") + Offer.UnitId, Ice);
        Line(TEXT("Target   /   ") + Offer.TargetUnitId, Ice);
        for (int32 Index = 0; Index < Offer.Profiles.Num(); ++Index)
        {
            const auto& Profile = Offer.Profiles[Index];
            const bool bSelected = SelectedProfile == Index;
            const FString Detail = FString::Printf(TEXT("%s   /   %d attacks"), *Profile.WeaponName, Profile.Attacks);
            if (bReview)
            {
                if (bSelected) { Line(Detail, Mint, true); }
                continue;
            }
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(10, 8))
                .OnClicked(this, &SLiveCorePanel::MeleeAction, EDeclarationAction::Toggle, EditorVersion, Index)
                [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(bSelected ? Mint : Ice).AutoWrapText(true)
                    .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                    .Text(FText::FromString((bSelected ? TEXT("Selected   /   ") : TEXT("")) + Detail))]];
        }
        Options->AddSlot().AutoHeight().Padding(0, 4, 0, 6)
        [SNew(SButton).ButtonStyle(Button(true)).ContentPadding(FMargin(10, 10)).HAlign(HAlign_Center)
            .IsEnabled(Offer.Profiles.IsValidIndex(SelectedProfile))
            .OnClicked(this, &SLiveCorePanel::MeleeAction, bReview ? EDeclarationAction::Confirm : EDeclarationAction::Review,
                EditorVersion, int32(INDEX_NONE))
            [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(Ink).AutoWrapText(true)
                .Text(FText::FromString(bReview ? TEXT("Confirm melee") : TEXT("Review melee")))]];
        if (bReview)
        {
            Options->AddSlot().AutoHeight()
            [SNew(SButton).ButtonStyle(Button()).ContentPadding(FMargin(10, 10)).HAlign(HAlign_Center)
                .OnClicked(this, &SLiveCorePanel::MeleeAction, EDeclarationAction::Cancel, EditorVersion, int32(INDEX_NONE))
                [Label(TEXT("Edit"), 11, Ice, true)]];
        }
    }

    FLiveCorePledgeReview ReviewingPledge;
    TSharedPtr<SEditableTextBox> PledgeInput;
    bool bPledgeNotSent = false;
    enum class EPledgeAction : uint8 { Review, Cancel, Confirm };

    static void ConsumeDoubleClicks(SButton& Control)
    {
        Control.SetOnMouseDoubleClick(FPointerEventHandler::CreateLambda(
            [](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); }));
    }

    void ClearPledgeInput()
    {
        if (PledgeInput) { PledgeInput->SetText(FText::GetEmpty()); PledgeInput.Reset(); }
    }

    FReply PledgeAction(EPledgeAction Action, uint64 Version, TWeakPtr<const FLiveCorePledgeOffer> Offer)
    {
        if (!Scene || !Scene->Session || Page != EPage::Orders || Version != EditorVersion ||
            EditorProjection != State().ProjectionVersion || !LiveCoreProtocol::CanReviewPledge(State()) ||
            Offer.Pin() != State().CoteriePledge ||
            (Action != EPledgeAction::Review) != ReviewingPledge.Matches(State()))
        { return FReply::Handled(); }

        bPledgeNotSent = false;
        if (Action == EPledgeAction::Review)
        {
            if (!PledgeInput || !ReviewingPledge.Begin(State(), PledgeInput->GetText().ToString()))
            { return FReply::Handled(); }
        }
        else if (Action == EPledgeAction::Cancel) { ReviewingPledge.Cancel(); }
        else
        {
            // Dispatch can synchronously retire this offer and rebuild the panel.
            if (ReviewingPledge.Confirm(*Scene->Session)) { return FReply::Handled(); }
            bPledgeNotSent = true;
        }
        RefreshOptions();
        OrdersScroll->ScrollToStart();
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    void AddPledge()
    {
        using namespace LiveHud;
        const TWeakPtr<const FLiveCorePledgeOffer> Offer = State().CoteriePledge;
        const bool bReview = ReviewingPledge.Matches(State());
        Options->AddSlot().AutoHeight().Padding(0, 0, 0, 12)
        [SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Ice).AutoWrapText(true)
            .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
            .Text(FText::FromString(TEXT("Warlord   /   ") + State().CoteriePledge->ModelId))];
        if (bReview)
        {
            const int64 Amount = ReviewingPledge.GetQuantity();
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(Mint).AutoWrapText(true)
                .Text(FText::FromString(FString::Printf(TEXT("%lld enemy %s"),
                    static_cast<long long>(Amount), Amount == 1 ? TEXT("unit") : TEXT("units"))))];
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 12)
            [SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Muted).AutoWrapText(true)
                .Text(FText::FromString(TEXT("Confirm sends this pledge. Cancel clears the draft.")))];
        }
        else
        {
            if (bPledgeNotSent)
            {
                Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
                [SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Warning).AutoWrapText(true)
                    .Text(FText::FromString(TEXT("Pledge was not sent. Refresh to check the current request.")))];
            }
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [Label(TEXT("Required   /   Zero is a pledge."), 11, Ice, true)];
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
            [SAssignNew(PledgeInput, SEditableTextBox).Padding(FMargin(9, 9)).SelectAllTextWhenFocused(true)
                .HintText(FText::FromString(TEXT("Number of enemy units")))];
        }

        const TWeakPtr<SEditableTextBox> Field = PledgeInput;
        const auto Valid = [Field]()
        {
            const auto Input = Field.Pin();
            int64 Quantity = 0;
            return Input && LiveCoreProtocol::ParsePledgeQuantity(Input->GetText().ToString(), Quantity);
        };
        if (!bReview)
        {
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
            [SNew(STextBlock).Font(Font(10)).ColorAndOpacity(Warning).AutoWrapText(true)
                .Visibility_Lambda([Field, Valid]()
                {
                    const auto Input = Field.Pin();
                    return Visible(Input && !Input->GetText().IsEmpty() && !Valid());
                })
                .Text(FText::FromString(TEXT("Use 1 to 16 digits. This client accepts 0 to 9007199254740991.")))];
        }

        // Keep Confirm outside the Review column even if the content scrolls or rewraps.
        TSharedPtr<SButton> First, Confirm;
        Options->AddSlot().AutoHeight()
        [SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)
            [SAssignNew(First, SButton).ButtonStyle(Button(!bReview)).ContentPadding(FMargin(8, 10)).HAlign(HAlign_Center)
                .IsEnabled_Lambda([bReview, Valid]() { return bReview || Valid(); })
                .OnClicked(this, &SLiveCorePanel::PledgeAction, bReview ? EPledgeAction::Cancel : EPledgeAction::Review,
                    EditorVersion, Offer)
                [Label(bReview ? TEXT("Cancel") : TEXT("Review"), 11, bReview ? Ice : Ink, true)]]
            + SHorizontalBox::Slot().FillWidth(1)
            [SAssignNew(Confirm, SButton).Visibility(bReview ? EVisibility::Visible : EVisibility::Hidden).ButtonStyle(Button(true))
                .ContentPadding(FMargin(8, 10)).HAlign(HAlign_Center)
                .OnClicked(this, &SLiveCorePanel::PledgeAction, EPledgeAction::Confirm, EditorVersion, Offer)
                [Label(TEXT("Confirm"), 11, Ink, true)]]];
        ConsumeDoubleClicks(*First);
        ConsumeDoubleClicks(*Confirm);
    }

    FLiveCoreStratagemReview ReviewingStratagem;

    enum class EStratagemAction : uint8
    {
        Review, ReviewFray, ReviewRapid, ReviewBravery, Cancel, Confirm, ConfirmFray, ConfirmRapid, ConfirmBravery, Decline
    };

    FReply StratagemAction(EStratagemAction Action, uint64 Version)
    {
        if (!Scene || !Scene->Session || Version != EditorVersion || EditorProjection != State().ProjectionVersion ||
            (!LiveCoreProtocol::ReviewableStratagem(State()) && !LiveCoreProtocol::CanReviewDecline(State())))
        { return FReply::Handled(); }
        if ((Action == EStratagemAction::ReviewRapid || Action == EStratagemAction::ConfirmRapid ||
            State().InsaneBravery) && Page != EPage::Orders)
        { return FReply::Handled(); }
        const bool bConfirm = Action == EStratagemAction::Confirm || Action == EStratagemAction::ConfirmFray ||
            Action == EStratagemAction::ConfirmRapid || Action == EStratagemAction::ConfirmBravery;
        if ((bConfirm || Action == EStratagemAction::Cancel) != ReviewingStratagem.Matches(State()))
        { return FReply::Handled(); }
        if (bConfirm)
        {
            if ((Action == EStratagemAction::ConfirmFray) != ReviewingStratagem.MatchesIntoTheFray(State()) ||
                (Action == EStratagemAction::ConfirmBravery) != ReviewingStratagem.MatchesInsaneBravery(State()) ||
                (Action == EStratagemAction::ConfirmRapid) != ReviewingStratagem.MatchesRapidIngress(State()))
            { return FReply::Handled(); }
            ReviewingStratagem.Confirm(*Scene->Session);
            return FReply::Handled();
        }
        if (Action == EStratagemAction::Decline)
        {
            if (State().RequiresDeclineReview()) { return FReply::Handled(); }
            const auto Current = State().CurrentDecline();
            Scene->Session->DeclineStratagem(*Current);
            return FReply::Handled();
        }
        if (Action == EStratagemAction::Cancel) { ReviewingStratagem.Cancel(); }
        else if (Action == EStratagemAction::ReviewBravery)
        {
            if (!ReviewingStratagem.BeginInsaneBravery(State())) { return FReply::Handled(); }
        }
        else if (Action == EStratagemAction::ReviewRapid)
        {
            if (!ReviewingStratagem.BeginRapidIngress(State())) { return FReply::Handled(); }
        }
        else if (Action == EStratagemAction::ReviewFray)
        {
            if (!ReviewingStratagem.BeginIntoTheFray(State())) { return FReply::Handled(); }
        }
        else if (!ReviewingStratagem.Begin(State())) { return FReply::Handled(); }
        RefreshOptions();
        OrdersScroll->ScrollToStart();
        return FReply::Handled();
    }

    void AddStratagem(int32 Cost)
    {
        using namespace LiveHud;
        const auto Choice = [this](const FString& Text, EStratagemAction Action, bool bPrimary)
        {
            TSharedPtr<SButton> ActionButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(ActionButton, SButton).ButtonStyle(Button(bPrimary)).ContentPadding(FMargin(10, 10)).HAlign(HAlign_Center)
                .OnClicked(this, &SLiveCorePanel::StratagemAction, Action, EditorVersion)
                [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(bPrimary ? Ink : Ice).AutoWrapText(true)
                    .Text(FText::FromString(Text))]];
            // Reflow can put a rebuilt button under the second press.
            if (State().RequiresDeclineReview())
            {
                ActionButton->SetOnMouseDoubleClick(FPointerEventHandler::CreateLambda(
                    [](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); }));
            }
        };
        if (State().RequiresDeclineReview())
        {
            if (ReviewingStratagem.Matches(State()))
            {
                // Keep Cancel in the slot used to open the review. Decline
                // occupies the first slot when no paid target is available.
                const bool bPaid = ReviewingStratagem.MatchesIntoTheFray(State());
                const bool bRapid = ReviewingStratagem.MatchesRapidIngress(State());
                const bool bBravery = ReviewingStratagem.MatchesInsaneBravery(State());
                const bool bCancelLast = !bPaid && !bRapid && !bBravery && (LiveCoreProtocol::ReviewableIntoTheFray(State()) ||
                    LiveCoreProtocol::ReviewableRapidIngress(State()) || LiveCoreProtocol::ReviewableInsaneBravery(State()));
                if (!bCancelLast) { Choice(TEXT("Cancel"), EStratagemAction::Cancel, false); }
                if (bPaid) { Choice(TEXT("Confirm Into the Fray • 2 CP"), EStratagemAction::ConfirmFray, true); }
                else if (bRapid) { Choice(TEXT("Confirm target • Spend 1 CP"), EStratagemAction::ConfirmRapid, true); }
                else if (bBravery) { Choice(TEXT("Confirm Insane Bravery • 1 CP"), EStratagemAction::ConfirmBravery, true); }
                else { Choice(TEXT("Confirm decline • 0 CP"), EStratagemAction::Confirm, true); }
                if (bCancelLast) { Choice(TEXT("Cancel"), EStratagemAction::Cancel, false); }
            }
            else
            {
                if (LiveCoreProtocol::ReviewableIntoTheFray(State()))
                { Choice(TEXT("Review Into the Fray • 2 CP"), EStratagemAction::ReviewFray, true); }
                if (LiveCoreProtocol::ReviewableRapidIngress(State()))
                { Choice(TEXT("Review target • 1 CP"), EStratagemAction::ReviewRapid, true); }
                if (LiveCoreProtocol::ReviewableInsaneBravery(State()))
                { Choice(TEXT("Review Insane Bravery • 1 CP"), EStratagemAction::ReviewBravery, true); }
                Choice(TEXT("Review decline • 0 CP"), EStratagemAction::Review, false);
            }
            return;
        }
        if (ReviewingStratagem.Matches(State()))
        {
            // Keep confirmation away from the original Use button.
            Choice(TEXT("Cancel"), EStratagemAction::Cancel, false);
            Choice(FString::Printf(TEXT("Confirm • Spend %d CP"), Cost), EStratagemAction::Confirm, true);
        }
        else if (State().Overwatch)
        {
            Choice(FString::Printf(TEXT("Review Fire Overwatch • %d CP"), Cost), EStratagemAction::Review, true);
            Choice(TEXT("Decline Fire Overwatch"), EStratagemAction::Decline, false);
        }
        else
        {
            Choice(FString::Printf(TEXT("Use Counteroffensive • %d CP"), Cost), EStratagemAction::Review, true);
            Choice(TEXT("Decline Counteroffensive"), EStratagemAction::Decline, false);
        }
    }

    FLiveCoreUnshakeableReview ReviewingUnshakeable;

    void AddUnshakeable()
    {
        using namespace LiveHud;
        if (!State().CurrentUnshakeable()) { return; }
        const TWeakPtr<const FLiveCoreUnshakeable> Delivery = State().Unshakeable;
        const bool bReview = ReviewingUnshakeable.IsCurrent(State());
        const auto Control = [this, Delivery, bReview](const FString& Text, int32 Index, bool bConfirm)
        {
            auto ButtonWidget = SNew(SButton).ButtonStyle(Button(bConfirm)).ContentPadding(FMargin(8, 10)).HAlign(HAlign_Center)
                .OnClicked_Lambda([this, Delivery, bReview, Index, bConfirm, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    if (!Scene || !Scene->Session || Page != EPage::Orders || Version != EditorVersion ||
                        EditorProjection != State().ProjectionVersion || !Offer || Offer.Get() != State().CurrentUnshakeable() ||
                        bReview != ReviewingUnshakeable.IsCurrent(State())) { return FReply::Handled(); }
                    if (bConfirm)
                    {
                        // Dispatch may synchronously invalidate the panel.
                        if (bReview && ReviewingUnshakeable.Confirm(*Scene->Session)) { return FReply::Handled(); }
                    }
                    else if (bReview) { ReviewingUnshakeable.Cancel(); }
                    else if (!ReviewingUnshakeable.Begin(State(), State().Options[Index].Id)) { return FReply::Handled(); }
                    RefreshOptions();
                    OrdersScroll->ScrollToStart();
                    return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
                })
                [SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(bConfirm ? Ink : Ice).AutoWrapText(true)
                    .Text(FText::FromString(Text))];
            ConsumeDoubleClicks(*ButtonWidget);
            return ButtonWidget;
        };
        // Both review buttons stay left of Confirm, even after wrapping or scrolling.
        if (bReview)
        {
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 10)
            [Label(State().FiniteOptionLabel(ReviewingUnshakeable.SelectedIndex()), 13, Mint, true)];
            Options->AddSlot().AutoHeight()
            [SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(2).Padding(0, 0, 6, 0)[Control(TEXT("Cancel"), INDEX_NONE, false)]
                + SHorizontalBox::Slot().FillWidth(1)[Control(TEXT("Confirm"), INDEX_NONE, true)]];
            return;
        }
        for (int32 I = 0; I < State().Options.Num(); ++I)
        {
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(2).Padding(0, 0, 6, 0)
                [Control(TEXT("Review   /   ") + State().FiniteOptionLabel(I), I, false)]
                + SHorizontalBox::Slot().FillWidth(1)[SNew(SBox)]];
        }
    }

    void AddAbilityModes()
    {
        const auto* Offer = State().CurrentAbilityModes();
        if (!Offer) { return; }
        const TWeakPtr<const FLiveCoreAbilityModes> Delivery = State().AbilityModes;
        for (int32 Index = 0; Index < Offer->Choices.Num(); ++Index)
        {
            const auto& Choice = Offer->Choices[Index];
            TSharedPtr<SButton> Button;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(Button, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12,11))
                .OnClicked_Lambda([this, Delivery, Index, Version = EditorVersion]()
                {
                    const auto Original = Delivery.Pin();
                    if (Scene && Scene->Session.IsValid() && Version == EditorVersion && Original &&
                        Original.Get() == State().CurrentAbilityModes())
                    { Scene->Session->SelectOfferedOption(Original->Choices[Index].Id); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                    .Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Submit now: ") + Choice.Label + TEXT("\n") + Choice.Description))]];
            ConsumeDoubleClicks(*Button);
        }
    }

    bool HasCurrentAttachedShooter() const
    {
        const auto& View = State();
        return View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingUnit &&
            View.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedShooter && View.AttachedShooter->ProjectionVersion == View.ProjectionVersion &&
            !View.AttachedShooter->UnitId.IsEmpty() && EditorProjection == View.ProjectionVersion;
    }

    bool HasCurrentAttachedNormal() const
    {
        const auto& View = State();
        return View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingType &&
            View.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedNormal && View.AttachedNormal->ProjectionVersion == View.ProjectionVersion &&
            !View.AttachedNormal->UnitId.IsEmpty() &&
            View.AttachedNormal->OptionId.Equals(TEXT("normal"), ESearchCase::CaseSensitive) && EditorProjection == View.ProjectionVersion;
    }

    bool HasCurrentAttachedWarp() const
    {
        const auto& View = State();
        return View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedWarpSurge &&
            View.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedWarp && View.AttachedWarp->ProjectionVersion == View.ProjectionVersion &&
            !View.AttachedWarp->WindowId.IsEmpty() &&
            View.AttachedWarp->PassId.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) && EditorProjection == View.ProjectionVersion;
    }

    bool HasCurrentAttachedBinding() const
    {
        const auto& View = State();
        return View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedBindingShadow &&
            View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedBinding && View.AttachedBinding->ProjectionVersion == View.ProjectionVersion &&
            !View.AttachedBinding->WindowId.IsEmpty() &&
            View.AttachedBinding->PassId.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) && EditorProjection == View.ProjectionVersion;
    }

    bool HasCurrentDefenderUnit() const
    {
        const auto& View = State();
        return View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderMovement &&
            View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedDefenderUnit && !View.AttachedDefenderUnit->UnitId.IsEmpty() &&
            View.AttachedDefenderUnit->ProjectionVersion == View.ProjectionVersion && EditorProjection == View.ProjectionVersion;
    }

    bool HasCurrentDefenderDecline() const
    {
        const auto& View = State();
        return View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderOverwatch &&
            View.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedDefenderDecline && !View.AttachedDefenderDecline->UnitId.IsEmpty() &&
            !View.AttachedDefenderDecline->WindowId.IsEmpty() &&
            View.AttachedDefenderDecline->ProjectionVersion == View.ProjectionVersion && EditorProjection == View.ProjectionVersion;
    }

    bool HasCurrentDefenderEnd() const
    {
        const auto& View = State();
        return View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderShooting &&
            View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedDefenderEnd && !View.AttachedDefenderEnd->UnitId.IsEmpty() &&
            View.AttachedDefenderEnd->OptionId.Equals(TEXT("complete_shooting_phase"), ESearchCase::CaseSensitive) &&
            View.AttachedDefenderEnd->ProjectionVersion == View.ProjectionVersion && EditorProjection == View.ProjectionVersion;
    }

    bool HasCurrentDefenderHold() const
    {
        const auto& View = State();
        return View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderAction &&
            View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedDefenderHold && !View.AttachedDefenderHold->UnitId.IsEmpty() &&
            View.AttachedDefenderHold->OptionId.Equals(TEXT("remain_stationary"), ESearchCase::CaseSensitive) &&
            View.AttachedDefenderHold->ProjectionVersion == View.ProjectionVersion && EditorProjection == View.ProjectionVersion;
    }

    bool HasCurrentAttachedDeath() const
    {
        const auto& View = State();
        const int32 Number = View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderCommand ? 1 :
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedBeforeShock ? 2 :
            View.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedAfterAbilities ? 3 : 0;
        return Number > 0 && View.AttachedDeath && View.AttachedDeath->OfferNumber == Number &&
            View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
            Warhammer::LiveCore::CanInspect(View) && !View.bCanReconcile && !View.bDisplayDeclineSnapshot &&
            View.AttachedDeath->ProjectionVersion == View.ProjectionVersion &&
            !View.AttachedDeath->WindowId.IsEmpty() &&
            View.AttachedDeath->PassId.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) && EditorProjection == View.ProjectionVersion;
    }

    void RefreshOptions()
    {
        // Keep the attached identity available for ordinary select/copy without
        // replacing an editable draft after a failed read.
        if (SessionIdBox.IsValid() && State().bHasSession)
        { SessionIdBox->SetText(FText::FromString(State().SessionId)); }
        if (SessionIdBox.IsValid() && State().bHandoffPending)
        { SessionIdBox->SetText(FText::GetEmpty()); }
        bShowingSessionId = State().bHasSession;
        if (!Options.IsValid()) { return; }
        ClearPledgeInput();
        RebuildDeployment();
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedRoundTwoMovement) { return; }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderShooting)
        {
            if (!HasCurrentDefenderEnd()) { return; }
            const TWeakPtr<const FLiveCoreAttachedEnd> Delivery = State().AttachedDefenderEnd;
            TSharedPtr<SButton> DefenderButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(DefenderButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedDefenderEnd && HasCurrentDefenderEnd() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedDefenderEnd(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Complete Shooting Phase")))]];
            ConsumeDoubleClicks(*DefenderButton);
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderOverwatch)
        {
            if (!HasCurrentDefenderDecline()) { return; }
            const TWeakPtr<const FLiveCoreAttachedDecline> Delivery = State().AttachedDefenderDecline;
            TSharedPtr<SButton> DefenderButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(DefenderButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedDefenderDecline && HasCurrentDefenderDecline() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedDefenderDecline(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Decline Fire Overwatch (free)")))]];
            ConsumeDoubleClicks(*DefenderButton);
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderAction)
        {
            if (!HasCurrentDefenderHold()) { return; }
            const TWeakPtr<const FLiveCoreAttachedHold> Delivery = State().AttachedDefenderHold;
            TSharedPtr<SButton> DefenderButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(DefenderButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedDefenderHold && HasCurrentDefenderHold() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedDefenderHold(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Remain Stationary")))]];
            ConsumeDoubleClicks(*DefenderButton);
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderMovement)
        {
            if (!HasCurrentDefenderUnit()) { return; }
            const TWeakPtr<const FLiveCoreAttachedUnit> Delivery = State().AttachedDefenderUnit;
            TSharedPtr<SButton> DefenderButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(DefenderButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedDefenderUnit && HasCurrentDefenderUnit() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedDefenderUnit(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Select Be'lakor")))]];
            ConsumeDoubleClicks(*DefenderButton);
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedDefenderCommand ||
            State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedBeforeShock ||
            State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedAfterAbilities)
        {
            if (!HasCurrentAttachedDeath()) { return; }
            const TWeakPtr<const FLiveCoreAttachedDeath> Delivery = State().AttachedDeath;
            TSharedPtr<SButton> DeathButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(DeathButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedDeath && HasCurrentAttachedDeath() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedDeath(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(FString::Printf(TEXT("Decline Death Denied %d (0 CP)"),
                        State().AttachedDeath->OfferNumber)))]];
            ConsumeDoubleClicks(*DeathButton);
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedBindingShadow)
        {
            if (!HasCurrentAttachedBinding()) { return; }
            const TWeakPtr<const FLiveCoreAttachedBinding> Delivery = State().AttachedBinding;
            TSharedPtr<SButton> BindingButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(BindingButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedBinding && HasCurrentAttachedBinding() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedBinding(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Decline Binding Shadow (0 CP)")))]];
            ConsumeDoubleClicks(*BindingButton);
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedWarpSurge)
        {
            if (!HasCurrentAttachedWarp()) { return; }
            const TWeakPtr<const FLiveCoreAttachedWarp> Delivery = State().AttachedWarp;
            TSharedPtr<SButton> WarpButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(WarpButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedWarp && HasCurrentAttachedWarp() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedWarp(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Decline Warp Surge (0 CP)")))]];
            ConsumeDoubleClicks(*WarpButton);
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingType)
        {
            if (!HasCurrentAttachedNormal()) { return; }
            const TWeakPtr<const FLiveCoreAttachedNormal> Delivery = State().AttachedNormal;
            TSharedPtr<SButton> NormalButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(NormalButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedNormal && HasCurrentAttachedNormal() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedNormal(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Confirm Normal Shooting")))]];
            ConsumeDoubleClicks(*NormalButton);
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingUnit)
        {
            if (!HasCurrentAttachedShooter()) { return; }
            const TWeakPtr<const FLiveCoreAttachedShooter> Delivery = State().AttachedShooter;
            TSharedPtr<SButton> ShooterButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(ShooterButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery, Version = EditorVersion]()
                {
                    const auto Offer = Delivery.Pin();
                    const auto& View = State();
                    if (Scene && Scene->Session && Page == EPage::Orders && Version == EditorVersion &&
                        Offer && Offer == View.AttachedShooter && HasCurrentAttachedShooter() &&
                        Scene->RenderedProjectionVersion == View.ProjectionVersion &&
                        Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) &&
                        Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive))
                    { Scene->Session->SubmitAttachedShooter(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Select attached unit")))]];
            ConsumeDoubleClicks(*ShooterButton);
            return;
        }
        if (State().Unshakeable || State().Options.ContainsByPredicate([](const auto& Row) { return Row.bRequiresUnshakeable; }))
        {
            AddUnshakeable();
            return;
        }
        if (State().AbilityModes || State().Options.ContainsByPredicate([](const auto& Row) { return Row.bRequiresAbilityModes; }))
        {
            AddAbilityModes();
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::CoteriePledge)
        {
            if (LiveCoreProtocol::CanReviewPledge(State())) { AddPledge(); }
            return;
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::Melee && State().Melee &&
            !State().bBusy && !State().bUnknown && !State().bHandoffPending && !State().bCanReconcile)
        {
            AddMelee();
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::Shooting && State().Shooting &&
            !State().bBusy && !State().bUnknown && !State().bHandoffPending && !State().bCanReconcile)
        {
            AddShooting();
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedMovement && State().AttachedUnit)
        {
            const TWeakPtr<const FLiveCoreAttachedUnit> Delivery = State().AttachedUnit;
            TSharedPtr<SButton> UnitButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(UnitButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery]()
                {
                    const auto Offer = Delivery.Pin();
                    if (Offer && Scene && Scene->Session) { Scene->Session->SubmitAttachedUnit(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Select Daemonettes + Infernal Enrapturess")))]];
            ConsumeDoubleClicks(*UnitButton);
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedShootingWindow && State().AttachedDraught)
        {
            const TWeakPtr<const FLiveCoreAttachedDraught> Delivery = State().AttachedDraught;
            for (const auto Choice : {ELiveCoreDraughtChoice::Pass, ELiveCoreDraughtChoice::Use})
            {
                const auto Caption = Choice == ELiveCoreDraughtChoice::Use ?
                    TEXT("Use Draught of Terror (1 CP)") : TEXT("Decline (0 CP)");
                TSharedPtr<SButton> ChoiceButton;
                Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
                [SAssignNew(ChoiceButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                    .OnClicked_Lambda([this, Delivery, Choice]()
                    {
                        const auto Offer = Delivery.Pin();
                        if (Offer && Scene && Scene->Session) { Scene->Session->SubmitAttachedDraught(Offer, Choice); }
                        return FReply::Handled();
                    })
                    [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                        .Text(FText::FromString(Caption))]];
                ConsumeDoubleClicks(*ChoiceButton);
            }
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedOverwatch && State().AttachedDecline)
        {
            const TWeakPtr<const FLiveCoreAttachedDecline> Delivery = State().AttachedDecline;
            TSharedPtr<SButton> PassButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(PassButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery]()
                {
                    const auto Offer = Delivery.Pin();
                    if (Offer && Scene && Scene->Session) { Scene->Session->SubmitAttachedDecline(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Decline Fire Overwatch (0 CP)")))]];
            ConsumeDoubleClicks(*PassButton);
        }
        if (State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedAction && State().AttachedHold)
        {
            const TWeakPtr<const FLiveCoreAttachedHold> Delivery = State().AttachedHold;
            TSharedPtr<SButton> HoldButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(HoldButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                .OnClicked_Lambda([this, Delivery]()
                {
                    const auto Offer = Delivery.Pin();
                    if (Offer && Scene && Scene->Session) { Scene->Session->SubmitAttachedHold(Offer); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .Text(FText::FromString(TEXT("Remain Stationary")))]];
            ConsumeDoubleClicks(*HoldButton);
        }
        if ((State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedForm ||
            State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedRoundTwoForm) && State().AttachedForms)
        {
            const auto& Forms = State().AttachedForms;
            const TWeakPtr<const FLiveCoreAttachedForms> Delivery = Forms;
            for (int32 Index = 0; Index < Forms->Choices.Num(); ++Index)
            {
                TSharedPtr<SButton> FormButton;
                Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
                [SAssignNew(FormButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                    .OnClicked_Lambda([this, Delivery, Index]()
                    {
                        const auto Offer = Delivery.Pin();
                        if (Offer && Scene && Scene->Session) { Scene->Session->SubmitAttachedForm(Offer, Index); }
                        return FReply::Handled();
                    })
                    [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                        .Text(FText::FromString(Forms->Choices[Index].Label))]];
                ConsumeDoubleClicks(*FormButton);
            }
        }
        if ((State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedPlaced ||
            State().DecisionPresentation == ELiveCoreDecisionPresentation::AttachedRoundTwoOrder) && State().AttachedOrder)
        {
            const TWeakPtr<const FLiveCoreAttachedOrder> Delivery = State().AttachedOrder;
            for (const auto First : {ELiveCoreAttachedEffect::Commander, ELiveCoreAttachedEffect::Shadow})
            {
                const TCHAR* Label = First == ELiveCoreAttachedEffect::Commander ?
                    TEXT("Strategic Commander first") : TEXT("Shadow Form first");
                TSharedPtr<SButton> EffectButton;
                Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
                [SAssignNew(EffectButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12, 11))
                    .OnClicked_Lambda([this, Delivery, First]()
                    {
                        const auto Offer = Delivery.Pin();
                        if (Offer && Scene && Scene->Session) { Scene->Session->SubmitAttachedOrder(Offer, First); }
                        return FReply::Handled();
                    })
                    [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                        .Text(FText::FromString(Label))]];
                ConsumeDoubleClicks(*EffectButton);
            }
        }
        if (State().RequiresDeclineReview())
        {
            if (LiveCoreProtocol::CanReviewDecline(State())) { AddStratagem(0); }
        }
        else if (const auto* Target = LiveCoreProtocol::ReviewableStratagem(State()))
        {
            AddStratagem(Target->Cost);
        }
        else if (const auto Decline = State().CurrentDecline(); Decline && !Decline->bDiagnostic)
        {
            const TWeakPtr<const FLiveCoreDeclineOffer> Offer = Decline;
            const TCHAR* DeclineLabel = State().Counteroffensive ? TEXT("Decline Counteroffensive") : TEXT("Decline Fire Overwatch");
            TSharedPtr<SButton> DeclineButton;
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(DeclineButton, SButton)
                .IsEnabled_Lambda([this]() { return !State().bBusy && !State().bUnknown && !State().bHandoffPending; })
                .OnClicked_Lambda([this, Offer]()
                {
                    const auto Pinned = Offer.Pin();
                    if (Pinned && Scene && Scene->Session.IsValid()) { Scene->Session->DeclineStratagem(*Pinned); }
                    return FReply::Handled();
                })
                [SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(DeclineLabel))]];
            // An order click can be followed immediately by a new Overwatch button.
            if (State().Overwatch) { ConsumeDoubleClicks(*DeclineButton); }
        }
        for (int32 Index = 0; Index < State().Options.Num(); ++Index)
        {
            const auto& Option = State().Options[Index];
            const bool bAvailable = Option.bAvailable;
            const bool bBlockedDiscard = !bAvailable && (
                State().RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
                State().RequestType.Equals(TEXT("replace_tactical_secondary_mission"), ESearchCase::CaseSensitive) ||
                State().RequestType.Equals(TEXT("discard_tactical_secondary_mission"), ESearchCase::CaseSensitive));
            const TCHAR* Prefix = bBlockedDiscard ? TEXT("Unavailable because Core may reveal private choices\n") : TEXT("Submit now: ");
            if (!bAvailable && State().RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive))
            { Prefix = TEXT("Unavailable   /   "); }
            if (!bAvailable && State().RequestType.Equals(TEXT("select_movement_action"), ESearchCase::CaseSensitive))
            { Prefix = TEXT("Preview only   /   "); }
            if (Option.OfferedUnit.IsSet())
            {
                AddUnitChoice(Option, Index);
                continue;
            }
            TSharedPtr<SButton> OptionButton;
            const TWeakPtr<const FLiveCoreOpeningOffer> ButtonOffer = State().OpeningButtonOffer();
            Options->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
            [SAssignNew(OptionButton, SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(12,11))
                .IsEnabled_Lambda([this, bAvailable]() { return bAvailable && !State().bBusy && !State().bUnknown; })
                .OnClicked(this, &SLiveCorePanel::SubmitOption, Index, EditorVersion, ButtonOffer)
                [SNew(STextBlock).AutoWrapText(true).Font(LiveHud::Font(11, true)).ColorAndOpacity(LiveHud::Ice)
                    .WrappingPolicy(Option.bShowShootingUnitId || !Option.SkippedShootingUnitIds.IsEmpty() ?
                        ETextWrappingPolicy::AllowPerCharacterWrapping : ETextWrappingPolicy::DefaultWrapping)
                    .Text(FText::FromString(Prefix + State().FiniteOptionLabel(Index)))]];
            // Protect the first pass button after placement and the other finite controls below.
            if (State().Setup496 || State().RedeployOffer || State().PrebattleOffer || State().FixedMovementOffer || State().FixedShootingOffer ||
                State().ScoutCoherencyOffer || State().OpeningDrawOffer || State().OpeningKeepOffer ||
                State().RequestType.Equals(TEXT("select_primary_mission_choice"), ESearchCase::CaseSensitive) ||
                State().RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
                State().RequestType.Equals(TEXT("select_charge_targets"), ESearchCase::CaseSensitive) ||
                State().CurrentMovementOrder() || State().CurrentBlessings() || State().CurrentShootingDie() || State().CurrentShootingAllocation())
            { ConsumeDoubleClicks(*OptionButton); }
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
        if (!Scene || Page != EPage::Orders || Version != EditorVersion || Scene->RenderedProjectionVersion != State().ProjectionVersion ||
            !Scene->RenderedSession.Equals(State().SessionId, ESearchCase::CaseSensitive) ||
            !Scene->RenderedViewer.Equals(State().ViewerPlayerId, ESearchCase::CaseSensitive)) { return FReply::Handled(); }

        const auto Members = Warhammer::LiveCore::FocusMembers(State(), Index);
        if (Members.IsEmpty() || Warhammer::LiveCore::FocusForModel(State(), Members[0]) != Index)
        { return FReply::Handled(); }
        for (int32 Member : Members)
        {
            if (!Scene->ModelTokens.IsValidIndex(Member) || !Scene->ModelTokens[Member].Mesh.IsValid())
            { return FReply::Handled(); }
        }
        // Preserve the inspected model when it already belongs to this unit.
        Scene->SetSelectedModel(Members.Contains(Scene->SelectedModel) ? Scene->SelectedModel : Members[0]);
        return FReply::Handled();
    }

    FReply SubmitOption(int32 Index, uint64 Version, TWeakPtr<const FLiveCoreOpeningOffer> ButtonOffer)
    {
        if (Scene && Scene->Session.IsValid() && Version == EditorVersion && State().Options.IsValidIndex(Index))
        {
            // Dispatch can synchronously invalidate the option list.
            const FString Id = State().Options[Index].Id;
            Scene->Session->SelectOfferedOption(Id, ButtonOffer.Pin());
        }
        return FReply::Handled();
    }

    void SessionChanged()
    {
        ReviewingWarlords.Cancel();
        RefreshWarlordControls();
        if (Scene) { Scene->ClearPreview(); }
        if (bShowingSessionId && !State().bHasSession)
        {
            // Do not let Undo or the old selection carry a session ID into a new open.
            SessionIdBox->SetText(FText::GetEmpty());
            SessionIdSlot->SetContent(SessionIdField());
            SessionScroll->ScrollToStart();
            OrdersScroll->ScrollToStart();
            if (!State().bHandoffPending)
            {
                Scene->Endpoint = State().Endpoint;
                EndpointBox->SetText(FText::FromString(Scene->Endpoint));
            }
        }
        if (State().bHandoffPending || !State().bHasSession)
        {
            Page = EPage::Orders;
            RosterScroll->ScrollToStart();
            IntelScroll->ScrollToStart();
        }
        if (State().bBusy || State().bHandoffPending) { OrdersScroll->ScrollToStart(); }
        ReviewingPledge.Cancel();
        bPledgeNotSent = false;
        ReviewingUnshakeable.Cancel();
        ReviewingStratagem.Cancel();
        ReviewingMelee.Reset();
        SelectedProfile = INDEX_NONE;
        ReviewingShot.Cancel();
        SelectedShots.Reset();
        TargetedShots.Reset();
        if (State().Shooting && State().Shooting->EligibleCount == 1 && !State().Shooting->UsesExplicitSelection())
        { SelectedShots.Add(State().Shooting->EligibleIndex); }
        RefreshRosterUnits();
        RefreshSessionControls();
        Draft.OnSessionChanged(State());
        RefreshOptions();
    }

    void Detach()
    {
        ReviewingShot.Cancel();
        SelectedShots.Reset();
        TargetedShots.Reset();
        ReviewingWarlords.Cancel();
        RefreshWarlordControls();
        ReviewingPledge.Cancel();
        ReviewingUnshakeable.Cancel();
        ClearPledgeInput();
        Draft = FDeploymentDraft();
        DeploymentFields.Reset();
        // Slate can retain this widget after it leaves the viewport (for example, focus).
        // Its callbacks must outlive the scene without retaining or dereferencing it.
        Scene = nullptr;
        ++SessionControlVersion;
        ArcadeResult.Reset();
        ReadArcade = nullptr;
        ExportCopy = nullptr;
        if (ReturnControls) { ReturnControls->ClearChildren(); }
        if (PreferenceControls) { PreferenceControls->ClearChildren(); }
        if (GridChoices) { GridChoices->ClearChildren(); }
        if (ZoneChoices) { ZoneChoices->ClearChildren(); }
        ++RosterVersion;
        PlacedRows.Reset();
        ReserveRows.Reset();
        if (RosterUnits) { RosterUnits->ClearChildren(); }
        if (IntelUnits) { IntelUnits->ClearChildren(); }
        if (SessionIdBox.IsValid()) { SessionIdBox->SetText(FText::GetEmpty()); }
        if (Options.IsValid()) { Options->ClearChildren(); }
    }

private:
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST && WITH_E02_AUTOMATION_DRIVER
    friend class FSessionFormPilot;
    SVerticalBox::FSlot* EndpointSlotForTests = nullptr;
    TWeakPtr<SButton> CreateForTests;
#endif
#if WITH_DEV_AUTOMATION_TESTS
    friend class FLiveCoreReturnPanelTest;
#endif
#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST
    friend class FDefenderPanelPilot;
    TWeakPtr<STextBlock> PromptForTests;
    TWeakPtr<STextBlock> DetailForTests;
    TWeakPtr<STextBlock> StatusForTests;
#endif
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
        FString InitialFacing;
        FPointFields End;
        TArray<FPointFields> Waypoints;
    };
    TArray<FRowFields> DeploymentFields;
    uint64 EditorVersion = 0;
    uint64 EditorProjection = 0;

    bool HasLocalDraft() const
    {
        const auto& View = State();
        if (ReviewingWarlords.IsOpen() || ReviewingPledge.GetQuantity() >= 0 || bPledgeNotSent ||
            (PledgeInput && !PledgeInput->GetText().IsEmpty()) || ReviewingUnshakeable.SelectedIndex() != INDEX_NONE ||
            ReviewingStratagem.Matches(View) || ReviewingMelee.IsValid() || SelectedProfile != INDEX_NONE ||
            ReviewingShot.Matches(View.Shooting) || !TargetedShots.IsEmpty() || Scene->AimingRow() != INDEX_NONE || !Scene->DeploymentPreview.IsEmpty() ||
            Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer || !Draft.Rows.IsEmpty() ||
            !Draft.Poses.IsEmpty() || !Draft.Error.IsEmpty() || Draft.PlacementChoice() != ELiveCorePlacementChoice::Offered)
        { return true; }
        // A single automatically selected weapon and untouched facing fields are defaults.
        if (!SelectedShots.IsEmpty() && (!View.Shooting || View.Shooting->UsesExplicitSelection() ||
            View.Shooting->EligibleCount != 1 || SelectedShots.Num() != 1 || SelectedShots[0] != View.Shooting->EligibleIndex))
        { return true; }
        return DeploymentFields.ContainsByPredicate([](const FRowFields& Row)
        {
            return !Row.End.X || !Row.End.Y || !Row.End.Facing || !Row.Waypoints.IsEmpty() ||
                !Row.End.X->GetText().IsEmpty() || !Row.End.Y->GetText().IsEmpty() ||
                !Row.End.Facing->GetText().ToString().Equals(Row.InitialFacing, ESearchCase::CaseSensitive);
        });
    }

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
        if (!CurrentRow(Index, Version) || !State().Deployment->SupportsWaypoints()) { return FReply::Handled(); }
        auto Rows = ReadRows();
        auto& Points = Rows[Index].Waypoints;
        if (Remove == INDEX_NONE && State().Deployment->SupportsWaypointIndex(Points.Num()))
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
        const auto& Offer = State().Deployment.GetValue();
        const auto& Member = Offer.Members[Index];
        const FString MemberLabel = Offer.AttachedDelivery
            ? AttachedBaseLabel(Member.Ellipse, Member.RadiusInches) + TEXT("\n") + Row.ModelId
            : Row.ModelId;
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
                    [SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("Model %d"), Index + 1)))]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [SNew(SButton).IsFocusable(false)
                        // Keep review controls aligned even in a scrolled group draft.
                        .Visibility(bReviewing ? EVisibility::Hidden : EVisibility::Visible)
                        .Text(FText::FromString(State().Deployment->IsPathMove() ? TEXT("Pick end") : TEXT("Pick X/Y")))
                        .OnClicked(this, &SLiveCorePanel::PickCoordinates, Index, static_cast<int32>(INDEX_NONE), EditorVersion)]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
                [SNew(STextBlock).AutoWrapText(true).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
                    .Text(FText::FromString(MemberLabel))]
            ]];
        if (Offer.IsPathMove())
        {
            Body->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
            [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.52f, 0.86f, 0.95f))
                .Text(FText::FromString(FString::Printf(TEXT("Start    X %.15g    Y %.15g    Facing %.15g°"),
                    Member.StartInches.X, Member.StartInches.Y, Member.StartFacingDegrees)))];
        }
        FRowFields* Fields = bReviewing ? nullptr : &DeploymentFields.AddDefaulted_GetRef();
        if (Fields) { Fields->ModelId = Row.ModelId; Fields->InitialFacing = Row.Facing; }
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
                [SNew(SButton).Visibility(Offer.SupportsWaypoints() ? Controls : EVisibility::Collapsed).Text(FText::FromString(TEXT("+ Add waypoint")))
                    .IsEnabled(Offer.SupportsWaypointIndex(Row.Waypoints.Num()))
                    .OnClicked(this, &SLiveCorePanel::ChangeWaypoints, Index, static_cast<int32>(INDEX_NONE), EditorVersion)]];
        }
        AddPoint(*Body, {Row.X, Row.Y, Row.Facing}, Fields ? &Fields->End : nullptr, false);
    }

    FReply SelectArrivalMethod(ELiveCorePlacementChoice Method, uint64 Version)
    {
        if (!IsCurrentDraft(Version) || !Draft.SelectArrivalMethod(*State().Deployment, Method))
        { return FReply::Handled(); }
        Scene->ClearPreview();
        RebuildDeployment(); // Cancels picking and drops all fields for the previous method.
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    FReply ToggleDisembark(uint64 Version)
    {
        if (!CurrentRow(0, Version) || State().bBusy || State().bUnknown || State().bHandoffPending ||
            !Draft.ToggleDisembark(*State().Deployment)) { return FReply::Handled(); }
        Draft.Rows = ReadRows();
        Draft.Error.Reset();
        RebuildDeployment();
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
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
        if (Offer.Members.Num() > Offer.MemberLimit() || (Offer.AttachedDelivery &&
            (!Offer.IsAttachedDeployment() || !State().AttachedDeployment || State().bCanReconcile ||
             State().DecisionPresentation != ELiveCoreDecisionPresentation::Deployment ||
             !State().ViewerPlayerId.Equals(Offer.PlayerId, ESearchCase::CaseSensitive) ||
             Offer.AttachedDelivery->ProjectionVersion != EditorProjection))) { return; }
        const bool bReviewing = Draft.Stage == FDeploymentDraft::EStage::Review;
        const bool bStay = Draft.PlacementChoice() == ELiveCorePlacementChoice::Stay;
        const bool bDecline = Draft.PlacementChoice() == ELiveCorePlacementChoice::DeclineCharge;
        const bool bCombat = Draft.PlacementChoice() == ELiveCorePlacementChoice::Combat;
        const TCHAR* Title = bCombat ? TEXT("Combat Disembark")
            : Offer.IsRapidDisembark() ? TEXT("Rapid Disembark")
            : Offer.IsTacticalDisembark() ? TEXT("Tactical Disembark")
            : Offer.RequiresArrivalChoice() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered ? TEXT("Choose arrival method")
            : Draft.PlacementChoice() == ELiveCorePlacementChoice::DeepStrike ? TEXT("Deep Strike")
            : Offer.RapidPlacement ? TEXT("Rapid Ingress placement")
            : Offer.IsStrategicReserves() ? TEXT("Strategic Reserves")
            : Offer.IsDeepStrike() ? TEXT("Deep Strike") : Offer.IsAdvance() ? TEXT("Advance")
            : Offer.IsConsolidate() ? TEXT("Consolidate")
            : Offer.IsPileIn() ? TEXT("Pile In")
            : Offer.IsFallBack() ? Offer.FallBackLabel()
            : Offer.IsChargeMove() ? TEXT("Charge Move")
            : Offer.IsFlittingShadows() ? TEXT("Flitting Shadows")
            : Offer.IsSwiftAsTheWind() ? TEXT("Swift as the Wind")
            : Offer.IsFurySurge() ? TEXT("Surge")
            : Offer.IsRangerMove() ? TEXT("Path of the Outcast")
            : Offer.IsNormalMove() ? TEXT("Normal Move") : Offer.IsScoutMove() ? TEXT("Scout move")
            : Offer.IsScoutReserveSetup() ? TEXT("Scout reserve setup")
            : Offer.IsRedeployment() ? TEXT("Redeployment")
            : Offer.AttachedDelivery ? TEXT("Attached deployment") : TEXT("Deployment");
        const FString Heading = Offer.IsChargeMove()
            ? FString::Printf(TEXT("Charge Move   /   %.2f in limit   /   %s"), Offer.ChargeLimitInches, *Offer.ChargeTargetSummary())
            : Offer.IsFurySurge()
            ? FString::Printf(TEXT("Surge   /   %d in limit   /   Towards %s"), Offer.FuryLimitInches, *Offer.FuryTargetId)
            : Offer.IsBattleFocusMove() ? FString::Printf(TEXT("%s   /   Normal Move"), Title)
            : Offer.IsRangerMove()
            ? FString::Printf(TEXT("Rangers   /   Normal Move up to %d in"), Offer.RangerLimitInches)
            : (Offer.IsEllipticalDeployment() || Offer.IsEllipticalNormalMove())
            ? FString::Printf(TEXT("%s   /   Ellipse %.4g × %.4g in   /   Local rotation %.3f°"), Title,
                Offer.Members[0].Ellipse->LengthInches, Offer.Members[0].Ellipse->WidthInches,
                Offer.Members[0].Ellipse->RotationDegrees)
            : (Offer.IsRectangularNormalMove() || Offer.IsRectangularDeployment())
            ? FString::Printf(TEXT("%s   /   %.4g × %.4g in"), Title, Offer.Members[0].Rectangle->LengthInches,
                Offer.Members[0].Rectangle->WidthInches)
            : Offer.IsEllipticalAdvance()
            ? FString::Printf(TEXT("Advance   /   Roll bonus +%d in\nEllipse %.4g × %.4g in   /   Local rotation %.3f°"),
                Offer.AdvanceBonusInches, Offer.Members[0].Ellipse->LengthInches, Offer.Members[0].Ellipse->WidthInches,
                Offer.Members[0].Ellipse->RotationDegrees)
            : Offer.IsRectangularAdvance()
            ? FString::Printf(TEXT("Advance   /   Roll bonus +%d in\nRectangle %.4g × %.4g in"),
                Offer.AdvanceBonusInches, Offer.Members[0].Rectangle->LengthInches, Offer.Members[0].Rectangle->WidthInches)
            : Offer.IsAdvance()
            ? FString::Printf(TEXT("Advance   /   Roll bonus +%d in"), Offer.AdvanceBonusInches)
            : Offer.IsFallBack()
            ? FString::Printf(TEXT("%s   /   %s   /   %s"), Title, Offer.MovementMode(), *Offer.FallBackMode)
            : FString(Title);
        const FString ReviewTitle = bDecline
            ? FString::Printf(TEXT("Decline Charge Move?\n%s stays in place and gains no Fights First from this charge.\nTarget   /   %s"),
                *Offer.UnitId, *Offer.ChargeTargetSummary())
            : bStay
            ? FString::Printf(TEXT("Stay in place   /   %s will finish %s without moving."), *Offer.UnitId, Title)
            : Offer.IsPathMove()
            ? FString::Printf(TEXT("%s   /   Pink destinations, amber paths. Core checks movement."), *Heading)
            : (Offer.IsMovementPlacement() || Offer.IsScoutReserveSetup()) ? FString::Printf(TEXT("%s   /   Pink markers are advisory. Core checks the arrival."), Title)
            : Offer.AttachedDelivery ? TEXT("Review all 11 placements. Pink markers are advisory. Core checks placement.")
            : Offer.IsEllipticalDeployment()
            ? FString::Printf(TEXT("%s\nPink preview only. Core checks placement."), *Heading)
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
        if (Offer.RequiresArrivalChoice() && !bReviewing)
        {
            auto AddMethod = [&](ELiveCorePlacementChoice Method, const TCHAR* Label)
            {
                Content->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(8, 6)).HAlign(HAlign_Center)
                    .IsEnabled(Draft.PlacementChoice() != Method)
                    .OnClicked(this, &SLiveCorePanel::SelectArrivalMethod, Method, EditorVersion)
                    [LiveHud::Label(Label, 10, LiveHud::Ice, true)]];
            };
            AddMethod(ELiveCorePlacementChoice::DeepStrike, TEXT("Deep Strike"));
            AddMethod(ELiveCorePlacementChoice::StrategicReserves, TEXT("Strategic Reserves"));
            if (!Offer.AllowsArrivalMethod(Draft.PlacementChoice())) { return; }
        }
        if (Offer.AllowsStay())
        {
            // Reserve this slot through review so the same pointer press cannot confirm.
            Content->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
            [SNew(SButton).Visibility(bReviewing ? EVisibility::Hidden : EVisibility::Visible)
                .HAlign(HAlign_Center).Text(FText::FromString(TEXT("Review staying in place")))
                .OnClicked(this, &SLiveCorePanel::ReviewStay, EditorVersion)];
        }
        if (!bReviewing && LiveCoreProtocol::CanDeclineChargeMove(State(), Offer))
        {
            Content->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
            [SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)
                [SNew(SButton).HAlign(HAlign_Center)
                    .OnClicked(this, &SLiveCorePanel::ReviewChargeDecline, EditorVersion)
                    [SNew(STextBlock).AutoWrapText(true).Justification(ETextJustify::Center)
                        .Text(FText::FromString(TEXT("Review decline")))]]
                + SHorizontalBox::Slot().FillWidth(1)[SNew(SBox)]];
        }
        if (Offer.AllowsCombatDisembark() && !bReviewing)
        {
            Content->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
            [SNew(SButton).ButtonStyle(LiveHud::Button()).ContentPadding(FMargin(8, 6)).HAlign(HAlign_Center)
                .OnClicked(this, &SLiveCorePanel::ToggleDisembark, EditorVersion)
                [LiveHud::Label(bCombat ? TEXT("Switch to Tactical") : TEXT("Switch to Combat"), 10, LiveHud::Ice, true)]];
        }
        for (int32 Index = 0; !Offer.IsConsolidate() && !bStay && !bDecline && Index < Offer.Members.Num(); ++Index)
        {
            FDeploymentRow Row;
            Row.ModelId = Offer.Members[Index].ModelId;
            if (Offer.IsPathMove()) { Row.Facing = FString::Printf(TEXT("%.17g"), Offer.Members[Index].StartFacingDegrees); }
            else if (Offer.IsMovementPlacement()) { Row.Facing.Reset(); }
            if (Draft.Rows.IsValidIndex(Index) && Draft.Rows[Index].ModelId.Equals(Row.ModelId, ESearchCase::CaseSensitive))
            { Row = Draft.Rows[Index]; }
            AddDeploymentRow(*Content, Row, Index, bReviewing);
        }
        TSharedPtr<SButton> ReviewButton;
        // Consolidate offers only Review staying in place until a draft exists.
        Content->AddSlot().AutoHeight()
        [SNew(SHorizontalBox)
            .Visibility(Offer.IsConsolidate() && !bReviewing ? EVisibility::Collapsed : EVisibility::Visible)
            + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)
            [SAssignNew(ReviewButton, SButton).HAlign(HAlign_Center).Text(FText::FromString(bReviewing ? TEXT("Edit draft") : TEXT("Review draft")))
                .OnClicked(this, &SLiveCorePanel::ToggleReview, EditorVersion)]
            + SHorizontalBox::Slot().FillWidth(1)
            [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(TEXT("Cancel draft")))
                .OnClicked(this, &SLiveCorePanel::CancelDraft, EditorVersion)]];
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
            // A scrolled list can jump when its content changes. Keep Confirm
            // entirely to the right of Review even if the last row shifts up.
            const FString ConfirmLabel =
                bDecline ? FString(TEXT("Confirm decline"))
                : bStay ? FString(TEXT("Confirm stay in place"))
                : Offer.IsPathMove() || Offer.IsMovementPlacement() || Offer.IsScoutReserveSetup() ? FString::Printf(TEXT("Confirm %s"), Title)
                : Offer.IsRedeployment() ? FString(TEXT("Confirm unit redeployment"))
                : Offer.Members.Num() == 1 ? FString(TEXT("Confirm deployment"))
                    : FString::Printf(TEXT("Confirm all %d placements"), Offer.Members.Num());
            TSharedPtr<SButton> ConfirmButton;
            Content->AddSlot().AutoHeight().Padding(0, 10, 0, 0)
            [SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1)[SNew(SBox)]
                + SHorizontalBox::Slot().FillWidth(1)
                [SAssignNew(ConfirmButton, SButton).HAlign(HAlign_Center)
                    .OnClicked(this, &SLiveCorePanel::ConfirmDeployment, EditorVersion)
                    [SNew(STextBlock).AutoWrapText(true).Justification(ETextJustify::Center).Text(FText::FromString(ConfirmLabel))]
                ]
            ];
            // SButton otherwise treats a double click as another press on the rebuilt control.
            const auto ConsumeDoubleClick = FPointerEventHandler::CreateLambda(
                [](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); });
            ReviewButton->SetOnMouseDoubleClick(ConsumeDoubleClick);
            ConfirmButton->SetOnMouseDoubleClick(ConsumeDoubleClick);
        }
    }

    bool IsCurrentDraft(uint64 Version) const
    {
        return Scene && Version == EditorVersion && EditorProjection == State().ProjectionVersion &&
            State().Deployment.IsSet() && !State().bBusy && !State().bUnknown &&
            !State().bHandoffPending && Draft.Stage != FDeploymentDraft::EStage::Submitted;
    }

    FReply ReviewChargeDecline(uint64 Version)
    {
        if (!IsCurrentDraft(Version) || !Draft.ReviewChargeDecline(State(), ReadRows())) { return FReply::Handled(); }
        Scene->ClearPreview();
        RebuildDeployment();
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    FReply ReviewStay(uint64 Version)
    {
        if (!IsCurrentDraft(Version) || !Draft.ReviewStay(*State().Deployment, ReadRows())) { return FReply::Handled(); }
        Scene->ClearPreview();
        RebuildDeployment();
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    FReply ToggleReview(uint64 Version)
    {
        if (!IsCurrentDraft(Version)) { return FReply::Handled(); }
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

    FReply CancelDraft(uint64 Version)
    {
        if (!IsCurrentDraft(Version)) { return FReply::Handled(); }
        Scene->ClearPreview();
        Draft = FDeploymentDraft();
        RebuildDeployment();
        return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
    }

    FReply ConfirmDeployment(uint64 Version)
    {
        if (!IsCurrentDraft(Version) || !Scene->Session || Draft.Stage != FDeploymentDraft::EStage::Review ||
            !Draft.Offer.IsSet() || Draft.Offer->AttachedDelivery != State().Deployment->AttachedDelivery ||
            !Draft.Offer->Matches(*State().Deployment)) { return FReply::Handled(); }
        const bool bStay = Draft.PlacementChoice() == ELiveCorePlacementChoice::Stay;
        if (Draft.PlacementChoice() == ELiveCorePlacementChoice::DeclineCharge)
        {
            Scene->ClearPreview();
            if (!Draft.ConfirmChargeDecline(*Scene->Session))
            {
                Draft = FDeploymentDraft();
                Draft.Error = TEXT("Decline was not sent. Review the current offer again.");
                RefreshOptions();
            }
            return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::SetDirectly);
        }
        if (bStay ? (!Draft.Offer->AllowsStay() || !Draft.Poses.IsEmpty())
                  : (Draft.Offer->IsConsolidate() || !Scene->HasFullPreview(Draft.Poses.Num())))
        { return FReply::Handled(); }
        // Dispatch can synchronously invalidate the widgets and session offer.
        const auto Offer = *Draft.Offer;
        const auto Poses = Draft.Poses;
        const auto Choice = Draft.PlacementChoice();
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Scene->ClearPreview();
        if (!Scene->Session->SubmitDeployment(Offer, Poses, Choice))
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
    bool bShowingSessionId = false;
    TSharedPtr<SBox> SessionIdSlot;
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
    // The card is a sibling over the board, outside both scrolling inspectors.
    // It never intercepts pointer input or changes the arranged camera area.
    TSharedRef<SWidget> MakeHoverLayer()
    {
        using namespace LiveHud;
        return SAssignNew(HoverLayer, SBox).Visibility(EVisibility::Collapsed)
            .HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(12, CameraHelpHeight + 8, 12, 8))
            .Clipping(EWidgetClipping::ClipToBounds)
            [SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Layer).Padding(14, 9)
                [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Label(TEXT("HOVER"), 10, Brass, true)]
                    + SVerticalBox::Slot().AutoHeight()
                    [SAssignNew(HoverText, STextBlock).Font(Font(11)).ColorAndOpacity(Ice)
                        .WrapTextAt(480).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)]]];
    }
    void ClearHover()
    {
        if (!Hover.Clear()) { return; }
        HoverLayer->SetVisibility(EVisibility::Collapsed);
        HoverText->SetText(FText::GetEmpty());
    }
    virtual void Tick(const FGeometry& G, double, float) override
    {
        if (!Scene) { return; }
        if (!Scene->UpdateCameraLayout(G) || !IsHovered() || !Hover.IsCurrent(Scene->Session->GetState()))
        { ClearHover(); }
    }
    virtual void OnMouseLeave(const FPointerEvent& E) override
    {
        ClearHover();
        SLeafWidget::OnMouseLeave(E);
    }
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
            ? TEXT("Board focused     /     RMB orbit     MMB pan     Wheel zoom     F frame")
            : TEXT("Click to focus     /     RMB orbit     MMB pan     Wheel zoom     F frame");
        FSlateDrawElement::MakeText(Elements, Layer, G.ToPaintGeometry(FVector2D(G.GetLocalSize().X, CameraHelpHeight),
            FSlateLayoutTransform(FVector2D(8, 8))), Help,
            FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 11), ESlateDrawEffect::None,
            Row == INDEX_NONE ? LiveHud::Muted : FLinearColor(1.0f, 0.65f, 0.88f));
        return Layer + 1;
    }
    void Cancel(bool bDeactivate = true)
    {
        ClearHover();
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
        ClearHover();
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
        if (Button == EKeys::LeftMouseButton && (!Warhammer::LiveCore::CanInspect(State) ||
            (State.Models.IsEmpty() && !bAiming && Scene->FocusedOption == INDEX_NONE)))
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
        if (!Scene) { return FReply::Unhandled(); }
        if (!Policy.Snapshot().Capture.IsSet())
        {
            const auto Cursor = Sample(G, E);
            if (!Cursor.bInsideViewport || E.IsTouchEvent() || !E.GetPressedButtons().IsEmpty() ||
                !FSlateApplication::Get().IsActive() || Scene->AimingRow() != INDEX_NONE)
            { ClearHover(); }
            // A stationary synthetic move after refresh or cancellation must not repopulate the card.
            else if (!E.GetCursorDelta().IsZero())
            {
                FVector Origin, Ray;
                const bool bHasRay = Scene->BoardRay(Cursor.ScreenPhysical, Origin, Ray);
                int32 HitCount = 0;
                const int32 Hit = bHasRay ? Scene->PickToken(Origin, Ray, HitCount) : INDEX_NONE;
                const int32 Marker = bHasRay && Hit == INDEX_NONE ? Scene->PickMarker(Origin, Ray) : INDEX_NONE;
                const auto& State = Scene->Session->GetState();
                if (Hover.Update(State, Hit, Marker, HitCount))
                {
                    const FString Details = Hover.Details(State, Scene->DisplayPreferences.bCycleOverlappingBases);
                    HoverText->SetText(FText::FromString(Details));
                    HoverLayer->SetVisibility(Details.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
                }
                if (Hit != INDEX_NONE || Marker != INDEX_NONE)
                {
                    HoverLayer->SetVAlign(Cursor.Logical.Y * 2 > G.GetLocalSize().Y + CameraHelpHeight
                        ? VAlign_Top : VAlign_Bottom);
                }
            }
            return FReply::Unhandled();
        }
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
        ClearHover();
        Apply(Policy.Wheel(Sample(G, E), {}, E.GetWheelDelta()));
        return FReply::Handled();
    }
    virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& E) override
    {
        using namespace Warhammer::Migration::E02;
        if (E.GetKey() == EKeys::Escape)
        {
            ClearHover();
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
    {
        ClearHover();
        if (Policy.Snapshot().Capture.IsSet()) { Policy.FocusChanged(false); }
    }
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
    Warhammer::LiveCore::FBoardHover Hover;
    TSharedPtr<SBox> HoverLayer;
    TSharedPtr<STextBlock> HoverText;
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

#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST && WITH_E02_AUTOMATION_DRIVER
bool FSessionFormPilot::IsAllowedLaunch()
{
    const TCHAR* Args = FCommandLine::Get();
    FString TestExit, SuppliedCoreUrl;
    return FParse::Param(Args, TEXT("SessionFormDriverProof")) &&
        FParse::Param(Args, TEXT("SessionFormDriverProofOwnedProcess")) &&
        FParse::Param(Args, TEXT("game")) && FParse::Param(Args, TEXT("unattended")) &&
        FParse::Value(Args, TEXT("TestExit="), TestExit) &&
        TestExit.Equals(TEXT("Automation Test Queue Empty"), ESearchCase::CaseSensitive) &&
        !FParse::Param(Args, TEXT("NullRHI")) && !FParse::Param(Args, TEXT("RenderOffscreen")) &&
        !FParse::Param(Args, TEXT("LiveCoreCameraInputProof")) && !FParse::Param(Args, TEXT("DelayedSpectator")) &&
        !FParse::Value(Args, TEXT("CoreUrl="), SuppliedCoreUrl) &&
        FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_SPECTATOR_TOKEN")).IsEmpty() &&
        FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_ADMIN_TOKEN")).IsEmpty() &&
        FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_TOKEN")).IsEmpty() &&
        FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_B_TOKEN")).IsEmpty();
}

bool FSessionFormPilot::IsDisconnected(const FLiveCoreSession& Client)
{
    const auto& State = Client.GetState();
    return Client.CanCreateSession() && State.Error.IsEmpty() && State.SessionId.IsEmpty() &&
        State.RequestId.IsEmpty() && !State.bLastCommandHasOutcome && State.LastHttpStatus == 0 &&
        State.SessionRevision == -1 && State.ProjectionRevision == -1 && State.ProjectionVersion == 0 &&
        State.AcceptedActionCount == 0;
}

bool FSessionFormPilot::Begin(AWarhammerClientGameMode& Game, FString& OutError)
{
    check(IsInGameThread());
    if (Session || !IsAllowedLaunch() || !FSlateApplication::IsInitialized())
    { OutError = TEXT("The form requires its own disconnected rendered proof process."); return false; }
    const auto* Scene = FLiveCoreScene::SessionFormForTests(Game);
    if (!Scene || !Scene->bAttached || !Scene->Panel || !Scene->Session || Scene->NavigationBeforeInputProof ||
        Scene->Session->RequestAttemptForTests || Scene->Session->BlockedReplyForTests ||
        !IsDisconnected(*Scene->Session))
    { OutError = TEXT("The startup form is absent, in use or no longer disconnected."); return false; }
    const auto& Form = Scene->Panel;
    if (!Form->EndpointSlotForTests || !Form->EndpointBox || !Form->CreateForTests.IsValid() ||
        Form->EndpointSlotForTests->GetWidget() != Form->EndpointBox ||
        Form->EndpointBox->GetText().ToString() != Scene->Session->GetState().Endpoint)
    { OutError = TEXT("The original session controls are unavailable or already edited."); return false; }

    Panel = Form;
    Session = Scene->Session;
    RequestAttempts = 0;
    // Block even an unexpected request before transport. Never retain the verb, path or payload.
    Session->RequestAttemptForTests = [this](const FString&, const FString&, bool, bool) { ++RequestAttempts; };
    OriginalEndpoint = Form->EndpointBox;
    OriginalText = OriginalEndpoint->GetText();
    Create = Form->CreateForTests.Pin();
    EndpointTag = FDriverMetaData::Id(EndpointId);
    CreateTag = FDriverMetaData::Id(CreateId);
    OriginalEndpoint->AddMetadata(EndpointTag.ToSharedRef());
    Create->AddMetadata(CreateTag.ToSharedRef());
    OutError.Reset();
    return true;
}

bool FSessionFormPilot::Observe(FSessionFormObservation& Out) const
{
    check(IsInGameThread());
    Out = {};
    if (!Panel || !Panel->Scene || !Panel->Scene->bAttached || Panel->Scene->Panel != Panel ||
        Panel->Scene->Session != Session || Panel->CreateForTests.Pin() != Create) { return false; }
    Out.Endpoint = Panel->EndpointBox;
    Out.Create = Create;
    Out.Obstruction = Obstruction;
    Out.EndpointText = Panel->EndpointBox->GetText().ToString();
    Out.bEndpointFocused = Panel->EndpointBox->HasKeyboardFocus();
    Out.bDisconnected = IsDisconnected(*Session) && Session->GetState().Endpoint == OriginalText.ToString();
    Out.RequestAttempts = RequestAttempts;
    return true;
}

bool FSessionFormPilot::SetObstructed(bool bObstructed)
{
    check(IsInGameThread());
    if (!Panel) { return false; }
    if (Cover.IsValid() == bObstructed) { return true; }
    auto& Slot = *Panel->EndpointSlotForTests;
    if (bObstructed)
    {
        if (!Panel->Scene || !IsDisconnected(*Session) || Slot.GetWidget() != Panel->EndpointBox) { return false; }
        Slot.DetachWidget();
        Obstruction = SNew(SBorder).Visibility(EVisibility::Visible).Padding(0)
            .BorderImage(LiveHud::White()).BorderBackgroundColor(LiveHud::Panel);
        Cover = SNew(SOverlay)
            + SOverlay::Slot()[Panel->EndpointBox.ToSharedRef()]
            + SOverlay::Slot()[Obstruction.ToSharedRef()];
        Slot.AttachWidget(Cover.ToSharedRef());
    }
    else
    {
        Cover->ClearChildren();
        Slot.AttachWidget(Panel->EndpointBox.ToSharedRef());
        Cover.Reset();
        Obstruction.Reset();
    }
    return true;
}

bool FSessionFormPilot::RebuildEndpoint()
{
    check(IsInGameThread());
    if (!Panel || !Panel->Scene || Cover || !IsDisconnected(*Session) || Panel->EndpointBox != OriginalEndpoint ||
        Panel->EndpointSlotForTests->GetWidget() != OriginalEndpoint) { return false; }
    if (OriginalEndpoint->HasKeyboardFocus()) { FSlateApplication::Get().ClearKeyboardFocus(EFocusCause::SetDirectly); }
    if (OriginalEndpoint->RemoveMetaData(EndpointTag.ToSharedRef()) != 1) { return false; }
    // Keep the detached field alive to prove a retained reference cannot still receive routed input.
    Panel->EndpointSlotForTests->AttachWidget(Panel->EndpointField(OriginalEndpoint->GetText()));
    Panel->EndpointBox->AddMetadata(EndpointTag.ToSharedRef());
    return !OriginalEndpoint->GetParentWidget().IsValid() && !OriginalEndpoint->HasKeyboardFocus();
}

FSessionFormPilot::~FSessionFormPilot()
{
    End();
}

bool FSessionFormPilot::End()
{
    if (!Session) { return true; }
    check(IsInGameThread());
    if (FSlateApplication::IsInitialized() && Panel->EndpointBox->HasKeyboardFocus())
    { FSlateApplication::Get().ClearKeyboardFocus(EFocusCause::SetDirectly); }
    SetObstructed(false);
    const bool bRemovedEndpoint = Panel->EndpointBox->RemoveMetaData(EndpointTag.ToSharedRef()) == 1;
    const bool bRemovedCreate = Create->RemoveMetaData(CreateTag.ToSharedRef()) == 1;
    if (Panel->EndpointBox != OriginalEndpoint)
    {
        Panel->EndpointBox->SetEnabled(false);
        Panel->EndpointBox = OriginalEndpoint;
        Panel->EndpointSlotForTests->AttachWidget(OriginalEndpoint.ToSharedRef());
    }
    OriginalEndpoint->SetText(OriginalText);
    FSessionFormObservation Restored;
    const bool bRestored = Observe(Restored) && Restored.bDisconnected && Session->RequestAttemptForTests &&
        Restored.RequestAttempts == 0 && Restored.EndpointText == OriginalText.ToString() &&
        Panel->EndpointSlotForTests->GetWidget() == OriginalEndpoint && Create->GetParentWidget().IsValid();
    Session->RequestAttemptForTests = nullptr;
    const bool bReleased = !Session->RequestAttemptForTests;
    Session.Reset();
    Panel.Reset();
    OriginalEndpoint.Reset();
    Create.Reset();
    EndpointTag.Reset();
    CreateTag.Reset();
    return bRestored && bRemovedEndpoint && bRemovedCreate && bReleased;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST
FDefenderPanelPilot::FDefenderPanelPilot(const TSharedRef<FLiveCoreSession>& Session)
{
    if (!FSlateApplication::IsInitialized() || Session->OnChanged.IsBound()) { return; }
    Scene = MakeUnique<FLiveCoreScene>(Session);
    BindProjection();
    const TSharedRef<SWidget> EmptyBoard = SNew(SBox);
    Scene->Panel = SNew(SLiveCorePanel, Scene.Get(), EmptyBoard);
    Session->OnChanged.BindLambda([this]()
    {
        Scene->Panel->SessionChanged();
        BindProjection();
    });
}

FDefenderPanelPilot::~FDefenderPanelPilot()
{
    if (!Scene) { return; }
    Scene->Session->OnChanged.Unbind();
    // The retained button's lambda captures the panel by raw pointer.
    Remembered.Reset();
    Scene->Panel->Detach();
}

void FDefenderPanelPilot::BindProjection()
{
    // Stand in for the board's delivery acknowledgement without creating any world actors.
    const auto& View = Scene->Session->GetState();
    if (Warhammer::LiveCore::CanInspect(View))
    {
        Scene->RenderedSession = View.SessionId;
        Scene->RenderedViewer = View.ViewerPlayerId;
        Scene->RenderedProjectionVersion = View.ProjectionVersion;
    }
    else
    {
        Scene->RenderedSession.Reset();
        Scene->RenderedViewer.Reset();
        Scene->RenderedProjectionVersion = 0;
    }
}

FString FDefenderPanelPilot::Prompt() const
{
    const auto Text = Scene ? Scene->Panel->PromptForTests.Pin() : nullptr;
    return Text ? Text->GetText().ToString() : FString();
}

FString FDefenderPanelPilot::Detail() const
{
    const auto Text = Scene ? Scene->Panel->DetailForTests.Pin() : nullptr;
    return Text ? Text->GetText().ToString() : FString();
}

FString FDefenderPanelPilot::Status() const
{
    const auto Text = Scene ? Scene->Panel->StatusForTests.Pin() : nullptr;
    return Text ? Text->GetText().ToString() : FString();
}

bool FDefenderPanelPilot::HasNoControls() const
{
    return Scene && Scene->Panel->Options->GetChildren()->Num() == 0;
}

TSharedPtr<SButton> FDefenderPanelPilot::CurrentButton() const
{
    return Scene && Scene->Panel->HasCurrentDefenderUnit() ? OnlyButton(TEXT("Select Be'lakor")) : nullptr;
}

bool FDefenderPanelPilot::HasHoldButton() const
{
    return Scene && Scene->Panel->HasCurrentDefenderHold() && OnlyButton(TEXT("Remain Stationary")).IsValid();
}

TSharedPtr<SButton> FDefenderPanelPilot::OnlyButton(const TCHAR* ExpectedLabel) const
{
    const auto& View = Scene->Session->GetState();
    FChildren* Controls = Scene->Panel->Options->GetChildren();
    if (Controls->Num() != 1 || Scene->Panel->Page != SLiveCorePanel::EPage::Orders ||
        !View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
        !Scene->RenderedViewer.Equals(View.ViewerPlayerId, ESearchCase::CaseSensitive) ||
        !Scene->RenderedSession.Equals(View.SessionId, ESearchCase::CaseSensitive) ||
        Scene->RenderedProjectionVersion != View.ProjectionVersion)
    { return nullptr; }

    const auto Control = Controls->GetChildAt(0);
    if (Control->GetType() != TEXT("SButton")) { return nullptr; }
    const auto Button = StaticCastSharedRef<SButton>(Control);
    const auto& Label = Button->GetContent();
    // SimulateClick bypasses Slate routing. Update bound attributes without a window or paint pass.
    Label->UpdateAllAttributes();
    if (Label->GetType() != TEXT("STextBlock") || !Label->GetVisibility().IsVisible() ||
        !StaticCastSharedRef<STextBlock>(Label)->GetText().ToString().Equals(ExpectedLabel, ESearchCase::CaseSensitive))
    { return nullptr; }

    for (TSharedPtr<SWidget> Widget = Button; Widget; Widget = Widget->GetParentWidget())
    {
        Widget->UpdateAllAttributes();
        if (!Widget->IsEnabled() || !Widget->GetVisibility().IsVisible()) { return nullptr; }
        if (Widget == Scene->Panel) { return Button; }
    }
    return nullptr;
}

bool FDefenderPanelPilot::CanClick() const
{
    return CurrentButton().IsValid();
}

bool FDefenderPanelPilot::Remember()
{
    Remembered = CurrentButton();
    return Remembered.IsValid();
}

bool FDefenderPanelPilot::Click()
{
    return Remember() && ReplayClick();
}

bool FDefenderPanelPilot::ReplayClick()
{
    if (!Remembered) { return false; }
    Remembered->SimulateClick();
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWarlordPanelTest,
    "Warhammer.LiveCore.Unit.Creation.WarlordLayoutPanel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreWarlordPanelTest::RunTest(const FString&)
{
    using EAction = SLiveCorePanel::EWarlordAction;
    using ELayout = FLiveCoreWarlordReview::ELayout;
    int32 Requests = 0;
    FLiveCoreScene Local(nullptr);
    Local.Endpoint = TEXT("http://127.0.0.1:8765");
    Local.Session = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
    Local.Session->RequestAttemptForTests = [&Requests](const FString&, const FString&, bool, bool) { ++Requests; };
    const TSharedRef<SWidget> EmptyBoard = SNew(SBox);
    Local.Panel = SNew(SLiveCorePanel, &Local, EmptyBoard);
    Local.Session->OnChanged.BindLambda([&Local]() { Local.Panel->SessionChanged(); });
    auto& Panel = *Local.Panel;
    Panel.WarlordAction(EAction::Preview, 0);
    const uint64 Original = Panel.WarlordVersion;
    TestTrue(TEXT("Initial preview shows B locally"), Panel.ReviewingWarlords.IsOpen() &&
        Panel.ReviewingWarlords.GetLayout() == ELayout::B && Requests == 0);
    Panel.WarlordAction(EAction::LayoutC, Original);
    const uint64 Revised = Panel.WarlordVersion;
    Panel.WarlordAction(EAction::Confirm, Original);
    TestTrue(TEXT("The old B confirmation cannot start C"), Revised != Original &&
        Panel.ReviewingWarlords.IsOpen() && Panel.ReviewingWarlords.GetLayout() == ELayout::C && Requests == 0);
    Panel.WarlordAction(EAction::Cancel, Revised);
    Panel.WarlordAction(EAction::Preview, 0);
    Panel.WarlordAction(EAction::LayoutC, Revised);
    Panel.WarlordAction(EAction::Confirm, Revised);
    TestTrue(TEXT("Reopening on B retires the last C controls"), Panel.ReviewingWarlords.IsOpen() &&
        Panel.ReviewingWarlords.GetLayout() == ELayout::B && Requests == 0);
    Local.Session->OnChanged.Unbind();
    const uint64 BeforeDetach = Panel.WarlordVersion;
    Panel.Detach();
    Panel.WarlordAction(EAction::Confirm, BeforeDetach);
    TestTrue(TEXT("Detached controls cannot dispatch"), !Panel.ReviewingWarlords.IsOpen() && Requests == 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnPanelTest,
    "Warhammer.LiveCore.Unit.ReturnToStart.Panel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreReturnPanelTest::RunTest(const FString&)
{
    // Synthetic panel and camera state. No viewport, world, rendering or service.
    int32 Requests = 0;
    FLiveCoreScene Local(nullptr);
    Local.Session = MakeShared<FLiveCoreSession>(TEXT(""));
    Local.Session->RequestAttemptForTests = [&Requests](const FString&, const FString&, bool, bool) { ++Requests; };
    Local.Session->VerifiedGameId = TEXT("synthetic-game");
    auto& View = Local.Session->State;
    View.Endpoint = TEXT("http://127.0.0.1:8765");
    View.bHasSession = true;
    View.SessionId = TEXT("session-p5bravery494-") + FString::ChrN(32, TEXT('8'));
    View.ProjectionVersion = 3; View.SessionRevision = View.ProjectionRevision = 12;
    View.BoardBoundsInches = FBox2D(FVector2D(0, 0), FVector2D(44, 60));
    View.DecisionPresentation = ELiveCoreDecisionPresentation::Deployment;
    View.Deployment.Emplace();
    View.Deployment->Members.AddDefaulted_GetRef().ModelId = TEXT("synthetic-model");
    Local.RenderedSession = View.SessionId; Local.RenderedViewer = View.ViewerPlayerId;
    Local.RenderedProjectionVersion = View.ProjectionVersion;
    const TSharedRef<SWidget> EmptyBoard = SNew(SBox);
    Local.Panel = SNew(SLiveCorePanel, &Local, EmptyBoard);
    Local.Session->OnChanged.BindLambda([&Local]() { Local.Changed(); });
    auto& Panel = *Local.Panel;
    const auto Binding = Local.Session->ReturnToStartBinding();
    if (!TestTrue(TEXT("Attached deployment editor"), Binding.IsSet() && Panel.DeploymentFields.Num() == 1))
    { return false; }
    const uint64 Version = Panel.SessionControlVersion;
    const auto CanLeave = [&]() { return Panel.CanReturnToStart(Version, *Binding); };
    TestFalse(TEXT("Only the Session tab can return"), CanLeave());
    using EPreference = SLiveCorePanel::EPreferenceAction;
    using EOutcome = SLiveCorePanel::EArcadeOutcome;
    const auto& Prefs = Local.DisplayPreferences;
    TestTrue(TEXT("Synthetic panels start without Arcade file access"), !Panel.ReadArcade && !Panel.ExportCopy);
    Panel.Page = SLiveCorePanel::EPage::Session;
    Panel.ChangePreference(EPreference::ExportArcade, Version);
    TestTrue(TEXT("A missing exporter blocks a valid control"), Panel.CanChangePreferences(Version) &&
        !Panel.ArcadeResult && Prefs.bShowPhase && Prefs.bCycleOverlappingBases && Requests == 0);
    Panel.Page = SLiveCorePanel::EPage::Orders;
    int32 Exports = 0;
    bool bRejectExport = false;
    Warhammer::LiveCore::FDisplayPreferences Exported;
    Panel.ExportCopy = [&](const Warhammer::LiveCore::FDisplayPreferences& Values, FString& Error)
    {
        ++Exports;
        if (bRejectExport) { Error = TEXT("Copy already exists."); return false; }
        Exported = Values;
        return true;
    };
    int32 Reads = 0;
    bool bReject = false;
    Warhammer::LiveCore::FDisplayPreferences Staged{true, false};
    Panel.ReadArcade = [&](Warhammer::LiveCore::FDisplayPreferences& Out, FString& Error)
    {
        ++Reads;
        Out.bShowPhase = Staged.bShowPhase;
        if (bReject) { Error = TEXT("Synthetic error."); return false; }
        Out.bCycleOverlappingBases = Staged.bCycleOverlappingBases;
        return true;
    };
    const auto Blocked = [&](const TCHAR* Reason)
    {
        const int32 BeforeReads = Reads, BeforeExports = Exports;
        Panel.ChangePreference(EPreference::Phase, Version);
        Panel.ChangePreference(EPreference::ImportArcade, Version);
        Panel.ChangePreference(EPreference::ExportArcade, Version);
        TestTrue(Reason, Prefs.bShowPhase && !Panel.CanChangePreferences(Version) &&
            Reads == BeforeReads && Exports == BeforeExports && Requests == 0);
    };
    Blocked(TEXT("The Action tab cannot change preferences"));
    Panel.Page = SLiveCorePanel::EPage::Session;
    Panel.ChangePreference(EPreference::Save, Version);
    TestTrue(TEXT("Synthetic panels have no preference file"),
        Local.PreferenceStore.Status() == Warhammer::LiveCore::EPreferenceFileStatus::Disabled &&
        !Local.PreferenceStore.CanSave() && Requests == 0);
    Local.RenderedViewer = TEXT("player-b");
    Blocked(TEXT("Do not change preferences for another viewer"));
    Local.RenderedViewer = View.ViewerPlayerId;
    ++Local.RenderedProjectionVersion;
    Blocked(TEXT("Require the rendered projection"));
    Local.RenderedProjectionVersion = View.ProjectionVersion;
    Local.RenderedSession = View.SessionId.ToUpper();
    Blocked(TEXT("Require the same session, including case"));
    Local.RenderedSession = View.SessionId;
    View.bHandoffPending = true;
    Blocked(TEXT("Curtain blocks callbacks"));
    View.bHandoffPending = false;
    View.bBusy = true;
    Blocked(TEXT("Busy view blocks callbacks"));
    View.bBusy = false;
    View.bUnknown = true;
    Blocked(TEXT("Unknown outcome blocks callbacks"));
    View.bUnknown = false;
    View.bCanReconcile = true;
    Blocked(TEXT("Reconciliation blocks callbacks"));
    View.bCanReconcile = false;
    View.bDisplayDeclineSnapshot = true;
    Blocked(TEXT("Decline snapshot blocks callbacks"));
    View.bDisplayDeclineSnapshot = false;
    View.Phase = TEXT("deployment");
    const FString Player = View.PlayerHeader();
    TestTrue(TEXT("Both preferences start enabled"), Prefs.bShowPhase && Prefs.bCycleOverlappingBases &&
        Panel.PhaseVisibility() == EVisibility::Visible && Panel.CanChangePreferences(Version));
    Panel.ChangePreference(EPreference::Phase, Version);
    TestTrue(TEXT("Only the phase line hides"), !Prefs.bShowPhase && Prefs.bCycleOverlappingBases &&
        Panel.PhaseVisibility() == EVisibility::Collapsed && Panel.PreferenceLabel(EPreference::Phase).ToString().EndsWith(TEXT("Off")) &&
        View.PlayerHeader() == Player && View.Phase == TEXT("deployment"));
    View.Phase.Reset();
    TestTrue(TEXT("Keep the setup notice"), Panel.PhaseVisibility() == EVisibility::Visible);
    TestTrue(TEXT("Untouched placement defaults are not edits"), CanLeave());
    Panel.DeploymentFields[0].End.X->SetText(FText::FromString(TEXT("3.")));
    View.Models.Add(FLiveCoreModel{TEXT("rear"), TEXT("player-b"), FVector(22, 30, 0), 1, 0, {}});
    View.Models.Add(FLiveCoreModel{TEXT("front"), TEXT("player-b"), FVector(22, 30, 1), 1, 0, {}});
    const auto Pick = [&]() { return Local.PickForSelection(FVector(0, 0, 100), FVector::DownVector); };
    TestEqual(TEXT("Scene picks the nearer model first"), Pick(), 1);
    Panel.ChangePreference(EPreference::Overlap, Version);
    Panel.ChangePreference(EPreference::Overlap, Version);
    TestEqual(TEXT("Off then on restarts even without a click in between"), Pick(), 1);
    TestEqual(TEXT("Re-enabled scene cycles"), Pick(), 0);
    Local.SelectedModel = 0;
    TestEqual(TEXT("Cycle to the front before exporting"), Pick(), 1);
    Panel.ChangePreference(EPreference::ExportArcade, Version);
    TestTrue(TEXT("Export sends the live pair without an import or save"), Reads == 0 && Exports == 1 &&
        Panel.PreferenceLabel(EPreference::ExportArcade).ToString() == TEXT("Export Arcade copy") &&
        Panel.ArcadeResult && Panel.ArcadeResult->Outcome == EOutcome::Exported &&
        Panel.PreferenceNotice().Contains(TEXT("Created arcade-export.json")) &&
        !Exported.bShowPhase && Exported.bCycleOverlappingBases && !Prefs.bShowPhase && Prefs.bCycleOverlappingBases &&
        Local.PreferenceStore.Status() == Warhammer::LiveCore::EPreferenceFileStatus::Disabled && Requests == 0);
    TestEqual(TEXT("Export preserves the pick sequence"), Pick(), 0);
    TestEqual(TEXT("Return to the front before retrying"), Pick(), 1);
    bRejectExport = true;
    Panel.ChangePreference(EPreference::ExportArcade, Version);
    TestTrue(TEXT("A refused second export replaces success and leaves settings and edits alone"),
        Reads == 0 && Exports == 2 && Panel.ArcadeResult && Panel.ArcadeResult->Outcome == EOutcome::Failed &&
        Panel.PreferenceNotice().Contains(TEXT("Copy already exists.")) &&
        !Prefs.bShowPhase && Prefs.bCycleOverlappingBases && Local.SelectedModel == 0 &&
        Panel.DeploymentFields[0].End.X->GetText().ToString() == TEXT("3.") && Requests == 0);
    TestEqual(TEXT("Failed export also preserves the pick sequence"), Pick(), 0);
    TestEqual(TEXT("Cycle back to the front before importing"), Pick(), 1);
    Panel.ChangePreference(EPreference::ImportArcade, Version);
    TestTrue(TEXT("One click applies both settings in memory"), Reads == 1 && Panel.ArcadeResult &&
        Panel.ArcadeResult->Outcome == EOutcome::Imported && Panel.PreferenceNotice().Contains(TEXT("No file written")) &&
        Prefs.bShowPhase && !Prefs.bCycleOverlappingBases &&
        Local.PreferenceStore.Status() == Warhammer::LiveCore::EPreferenceFileStatus::Disabled && Requests == 0);
    bRejectExport = false;
    Panel.ChangePreference(EPreference::ExportArcade, Version);
    TestTrue(TEXT("Retry uses the changed switches and replaces import feedback"),
        Reads == 1 && Exports == 3 && Exported.bShowPhase && !Exported.bCycleOverlappingBases &&
        Prefs.bShowPhase && !Prefs.bCycleOverlappingBases && Panel.ArcadeResult &&
        Panel.ArcadeResult->Outcome == EOutcome::Exported && Requests == 0);
    Staged = {false, true};
    Panel.ChangePreference(EPreference::ImportArcade, Version);
    TestTrue(TEXT("A second click reads the new pair"), Reads == 2 && !Prefs.bShowPhase && Prefs.bCycleOverlappingBases);
    TestEqual(TEXT("Import restarts cycling even without an intervening pick"), Pick(), 1);
    bReject = true;
    Staged = {true, false};
    Panel.ChangePreference(EPreference::ImportArcade, Version);
    TestTrue(TEXT("Failed read replaces success and discards partial values"), Reads == 3 && Panel.ArcadeResult &&
        Panel.ArcadeResult->Outcome == EOutcome::Failed && Panel.PreferenceNotice().Contains(TEXT("Synthetic error.")) &&
        !Prefs.bShowPhase && Prefs.bCycleOverlappingBases && Requests == 0);
    TestEqual(TEXT("Failed import leaves the pick sequence alone"), Pick(), 0);
    Panel.ChangePreference(EPreference::Overlap, Version);
    TestTrue(TEXT("Editing clears import feedback"), !Panel.ArcadeResult &&
        Panel.PreferenceNotice() == Local.PreferenceStore.Notice(Prefs));
    TestEqual(TEXT("Disabled scene selects the nearest"), Pick(), 1);
    TestEqual(TEXT("Repeated disabled scene pick"), Pick(), 1);
    TestTrue(TEXT("Overlap switch preserves the unfinished draft"), !Prefs.bShowPhase && !Prefs.bCycleOverlappingBases &&
        Panel.PreferenceLabel(EPreference::Overlap).ToString().EndsWith(TEXT("Off")) &&
        Local.SelectedModel == 0 && Panel.DeploymentFields[0].End.X->GetText().ToString() == TEXT("3.") && Requests == 0);
    Local.SelectedModel = INDEX_NONE;
    View.Models.Reset();
    Panel.ReturnToStart(Version, *Binding);
    TestTrue(TEXT("Even partial input survives a blocked return"), View.bHasSession && !CanLeave());
    Panel.CancelDraft(Panel.EditorVersion);
    Panel.Draft.Stage = Warhammer::LiveCore::FDeploymentDraft::EStage::Review;
    TestFalse(TEXT("Placement review"), CanLeave());
    Panel.Draft.Stage = Warhammer::LiveCore::FDeploymentDraft::EStage::Submitted;
    TestFalse(TEXT("Unresolved placement"), CanLeave());
    Panel.Draft = Warhammer::LiveCore::FDeploymentDraft();
    Panel.SelectedShots.Add(0);
    TestFalse(TEXT("Unsubmitted shooting choices"), CanLeave());
    Panel.SelectedShots.Reset();
    Panel.TargetedShots.Add(FLiveCoreRifleTarget{0, TEXT("synthetic-target")});
    TestFalse(TEXT("Unsubmitted rifle target"), CanLeave());
    Panel.TargetedShots.Reset();
    Panel.PledgeInput = SNew(SEditableTextBox).Text(FText::FromString(TEXT("0")));
    TestFalse(TEXT("Zero is a pledge draft"), CanLeave());
    Panel.ClearPledgeInput();
    Local.RenderedViewer = TEXT("player-b");
    TestFalse(TEXT("A different rendered viewer blocks return"), CanLeave());
    Local.RenderedViewer = View.ViewerPlayerId;
    Panel.ChangePreference(EPreference::ImportArcade, Version);
    Panel.RefreshSessionControls();
    Panel.ChangePreference(EPreference::ImportArcade, Version);
    Panel.ChangePreference(EPreference::ExportArcade, Version);
    TestTrue(TEXT("Rebuild retires import feedback and both old callbacks without file access"),
        Reads == 4 && Exports == 3 && !Panel.ArcadeResult);
    // Exercise the actual nested Session form without opening a window or taking system focus.
    // The fake Arcade callbacks add Import and Export. Automated runs have no local Save button.
    {
        const auto Scroll = Panel.SessionScroll;
        const auto Area = FGeometry::MakeRoot(FVector2f(308.f, 104.f), FSlateLayoutTransform(1.25f));
        const auto LayoutForm = [&]()
        {
            Scroll->SlatePrepass(Area.GetAccumulatedLayoutTransform().GetScale());
            Scroll->Tick(Area, 0.0, 1.f / 60.f);
            Scroll->SlatePrepass(Area.GetAccumulatedLayoutTransform().GetScale());
        };
        LayoutForm();
        TArray<TSharedRef<SWidget>> Buttons;
        FChildren* Rows = Panel.PreferenceControls->GetChildren();
        for (int32 Index = 0; Index < Rows->Num(); ++Index)
        {
            const auto Row = Rows->GetChildAt(Index);
            if (Row->SupportsKeyboardFocus()) { Buttons.Add(Row); }
        }
        if (!TestEqual(TEXT("Five keyboard targets, no Save in automation"), Buttons.Num(), 5)) { return false; }
        const auto PathTo = [&](const TSharedRef<SWidget>& Target)
        {
            FWidgetPath Path;
            Path.Widgets.AddWidget(FArrangedWidget(Scroll.ToSharedRef(), Area));
            if (!Path.ExtendPathTo(FWidgetMatcher(Target))) { AddError(TEXT("Missing Session control")); }
            return Path;
        };
        const auto Navigate = [&](const FWidgetPath& Path, EFocusCause Cause)
        {
            Panel.OnFocusChanging(FWeakWidgetPath(), Path, FFocusEvent(Cause, 0));
            LayoutForm();
        };
        const auto InView = [&](const TSharedRef<SWidget>& Button)
        {
            const auto Path = PathTo(Button);
            const auto& Bounds = Path.Widgets.Last().Geometry;
            const float Y = Area.AbsoluteToLocal(Bounds.GetAbsolutePosition()).Y;
            return Path.GetLastWidget() == Button && Y >= 0.f && Y + Bounds.GetLocalSize().Y <= Area.GetLocalSize().Y;
        };
        const auto ExportPath = PathTo(Buttons.Last());
        TestFalse(TEXT("Export begins below the fold"), InView(Buttons.Last()));
        Navigate(ExportPath, EFocusCause::Mouse);
        Navigate(ExportPath, EFocusCause::SetDirectly);
        View.bHandoffPending = true;
        Navigate(ExportPath, EFocusCause::Navigation);
        View.bHandoffPending = false;
        LayoutForm();
        TestEqual(TEXT("Pointer, direct focus and handoff never scroll"), Scroll->GetScrollOffset(), 0.f);

        for (const EUINavigation Direction : {EUINavigation::Next, EUINavigation::Previous})
        {
            const int32 Step = Direction == EUINavigation::Next ? 1 : -1;
            int32 Index = Step > 0 ? 0 : Buttons.Num() - 1;
            Navigate(PathTo(Buttons[Index]), EFocusCause::Navigation);
            TestTrue(TEXT("Initial control is fully visible"), InView(Buttons[Index]));
            for (; Buttons.IsValidIndex(Index + Step); Index += Step)
            {
                auto Path = PathTo(Buttons[Index]);
                if (!TestTrue(TEXT("Slate reaches the next enabled preference"),
                    Path.Widgets.Num() >= 2 && Path.MoveFocus(Path.Widgets.Num() - 2, Direction) &&
                    Path.GetLastWidget() == Buttons[Index + Step])) { return false; }
                Navigate(Path, EFocusCause::Navigation);
                TestTrue(TEXT("Entire button is visible after traversal"), InView(Buttons[Index + Step]));
            }
        }
        const float Before = Scroll->GetScrollOffset();
        Navigate(PathTo(Buttons[0]), EFocusCause::Navigation);
        TestEqual(TEXT("An already visible button stays still"), Scroll->GetScrollOffset(), Before);
        Buttons[1]->SetEnabled(false);
        LayoutForm();
        auto FromPhase = PathTo(Buttons[0]);
        TestTrue(TEXT("Slate skips the disabled overlap switch"),
            FromPhase.Widgets.Num() >= 2 && FromPhase.MoveFocus(FromPhase.Widgets.Num() - 2, EUINavigation::Next) &&
            FromPhase.GetLastWidget() == Buttons[2]);
        Panel.RefreshSessionControls();
        Scroll->ScrollToStart();
        LayoutForm();
        Navigate(ExportPath, EFocusCause::Navigation);
        TestEqual(TEXT("A retired focus path cannot scroll its replacement"), Scroll->GetScrollOffset(), 0.f);
        TestTrue(TEXT("Traversal never activates a control or sends a request"),
            Reads == 4 && Exports == 3 && Requests == 0 && !Panel.ArcadeResult && !Prefs.bShowPhase &&
            !Prefs.bCycleOverlappingBases && Local.PreferenceStore.Status() == Warhammer::LiveCore::EPreferenceFileStatus::Disabled);
    }
    Panel.ChangePreference(EPreference::Reset, Version);
    TestTrue(TEXT("Rebuild retains both settings and expires the old reset"), !Prefs.bShowPhase && !Prefs.bCycleOverlappingBases);
    Panel.ChangePreference(EPreference::ExportArcade, Panel.SessionControlVersion);
    TestTrue(TEXT("New controls export the current pair"), Reads == 4 && Exports == 4 &&
        !Exported.bShowPhase && !Exported.bCycleOverlappingBases && Panel.ArcadeResult && Requests == 0);
    Panel.ChangePreference(EPreference::Reset, Panel.SessionControlVersion);
    TestTrue(TEXT("Reset clears export feedback"), !Panel.ArcadeResult);
    TestTrue(TEXT("Current reset restores both defaults without Core"), Prefs.bShowPhase && Prefs.bCycleOverlappingBases &&
        Panel.PreferenceLabel(EPreference::Phase).ToString().EndsWith(TEXT("On")) &&
        Panel.PreferenceLabel(EPreference::Overlap).ToString().EndsWith(TEXT("On")) && Requests == 0);
    Panel.ReturnToStart(Version, *Binding);
    TestTrue(TEXT("Rebuilt controls expire at the same projection"), View.bHasSession && !CanLeave());
    Warhammer::LiveCore::FCameraLayout Layout;
    Layout.ViewportPixels = FVector2D(1280, 720);
    Layout.SurfacePixels = FBox2D(FVector2D(410, 32), Layout.ViewportPixels);
    Local.CameraNavigation.SetBounds(FBox(FVector(-56, -77, -2), FVector(56, 77, 12)));
    Local.CameraNavigation.SetLayout(Layout);
    const auto OldField = Panel.SessionIdBox;
    TestTrue(TEXT("ID and camera present before return"), !OldField->GetText().IsEmpty() && Local.CameraNavigation.IsReady());
    // Without a paint pass, give Slate a width that forces the 32-character suffix to split.
    const auto Details = Panel.SessionDetails();
    constexpr float NarrowWidth = 160.f;
    Details->SetWrapTextAt(NarrowWidth);
    Details->SlatePrepass(1.f);
    const auto WordOnly = SNew(STextBlock).WrapTextAt(NarrowWidth).Text(Details->GetText());
    WordOnly->SlatePrepass(1.f);
    TestTrue(TEXT("An unbroken session ID wraps onto extra lines"),
        Details->GetDesiredSize().X < WordOnly->GetDesiredSize().X &&
        Details->GetDesiredSize().Y > WordOnly->GetDesiredSize().Y);
    OldField->SlatePrepass(1.f);
    OldField->SelectAllText();
    TestTrue(TEXT("Session details and read-only selection preserve the exact ID"),
        Details->GetText().ToString().StartsWith(TEXT("Session: ") + View.SessionId + TEXT("\n"), ESearchCase::CaseSensitive) &&
        OldField->IsReadOnly() && OldField->GetSelectedText().ToString().Equals(View.SessionId, ESearchCase::CaseSensitive));
    Local.GridSpacing = 5; Local.SelectedModel = 0; Local.ModelTokens.AddDefaulted();
    const auto Reply = Panel.ReturnToStart(Panel.SessionControlVersion, *Binding);
    TestTrue(TEXT("Focus returns to the panel"), Reply.ShouldSetUserFocus() &&
        Reply.GetUserFocusRecepient().Get() == Local.Panel.Get());
    TestTrue(TEXT("Start form drops the old ID, editor, selection and navigation without requests"),
        !View.bHasSession && Requests == 0 && OldField->GetText().IsEmpty() && OldField != Panel.SessionIdBox &&
        Panel.SessionIdBox->GetText().IsEmpty() && Panel.EndpointBox->GetText().ToString() == View.Endpoint &&
        Panel.DeploymentFields.IsEmpty() && Panel.Page == SLiveCorePanel::EPage::Orders &&
        !Local.CameraNavigation.IsReady() && Local.ModelTokens.IsEmpty() && Local.GridSpacing == 0 &&
        Local.SelectedModel == INDEX_NONE && Local.RenderedSession.IsEmpty() && Local.RenderedViewer.IsEmpty() &&
        Local.RenderedProjectionVersion == 0);
    Local.Session->OnChanged.Unbind();
    Panel.Detach();
    Blocked(TEXT("Detached callbacks are harmless"));
    TestTrue(TEXT("Detach drops both Arcade callbacks and feedback"),
        !Panel.ReadArcade && !Panel.ExportCopy && !Panel.ArcadeResult && Panel.PreferenceNotice().IsEmpty());
    TestTrue(TEXT("Detached preference labels clear"), Panel.PreferenceLabel(EPreference::Phase).IsEmpty());
    return true;
}
#endif

void FLiveCoreScene::Initialize()
{
    // The delayed spectator has a separate launch path. Synthetic panels never initialize a world.
    if (World()->WorldType == EWorldType::Game) { DisplayPreferences = PreferenceStore.LoadForPlayer(); }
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
        ResetCameraPose();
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
    const TWeakPtr<FLiveCoreSession> WeakSession = Session;
    CameraSurface = SNew(SLiveCoreCameraSurface, this)
        .Visibility_Lambda([WeakSession]()
        {
            const auto Current = WeakSession.Pin();
            return Current.IsValid() && !Current->GetState().bHandoffPending ? EVisibility::Visible : EVisibility::Hidden;
        });
    const auto Board = SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
        + SOverlay::Slot()[CameraSurface.ToSharedRef()]
        + SOverlay::Slot()[CameraSurface->MakeHoverLayer()];
    Panel = SNew(SLiveCorePanel, this, StaticCastSharedRef<SWidget>(Board));
    Overlay = Panel;
    Viewport()->AddViewportWidgetContent(Overlay.ToSharedRef(), 10);
    CloseSource = Viewport();
    CloseHandle = CloseSource->OnCloseRequested().AddStatic(&Warhammer::LiveCore::FlushSlateBeforeClose);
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
    CameraSurface->ClearHover();
    // The next board click is a coordinate even when there are no placed tokens.
    return FReply::Handled().SetUserFocus(CameraSurface.ToSharedRef(), EFocusCause::SetDirectly);
}

void FLiveCoreScene::CancelAim()
{
    Aim.Reset();
    bMissedGround = false;
    if (CameraSurface.IsValid()) { CameraSurface->Invalidate(EInvalidateWidgetReason::Paint); }
}

bool FLiveCoreScene::BoardRay(const FVector2D& Absolute, FVector& Origin, FVector& Ray) const
{
    const auto& State = Session->GetState();
    if (!Warhammer::LiveCore::CanInspect(State) || !CameraNavigation.IsReady() || !CameraError.IsEmpty() ||
        RenderedProjectionVersion != State.ProjectionVersion ||
        !RenderedSession.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
        !RenderedViewer.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
        !Viewport() || !Viewport()->Viewport) { return false; }
    const auto Widget = Viewport()->GetGameViewportWidget();
    APlayerController* Controller = World()->GetFirstPlayerController();
    if (!Widget.IsValid() || !Controller) { return false; }
    const auto& Root = Widget->GetCachedGeometry();
    const FVector2D Size = Root.GetLocalSize();
    const FVector2D Pixels(Viewport()->Viewport->GetSizeXY());
    if (Size.X <= 0 || Size.Y <= 0 || !Pixels.Equals(CameraNavigation.GetLayout().ViewportPixels, 0.1))
    { return false; }
    // The event is in desktop Slate space. Deprojection expects full viewport pixels,
    // including the HUD offset and DPI. The surface's logical coordinates are only for input bounds.
    const FVector2D Pixel = Root.AbsoluteToLocal(Absolute) * Pixels / Size;
    if (Pixel.ContainsNaN() || Pixel.X < 0 || Pixel.Y < 0 || Pixel.X >= Pixels.X || Pixel.Y >= Pixels.Y)
    { return false; }
    return Controller->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Origin, Ray);
}

int32 FLiveCoreScene::PickMarker(const FVector& Origin, const FVector& Ray) const
{
    const int32 Hit = Warhammer::LiveCore::PickObjective(Session->GetState(), Origin, Ray);
    return ObjectiveTokens.IsValidIndex(Hit) && ObjectiveTokens[Hit].IsValid() && ObjectiveTokens[Hit]->IsVisible()
        ? Hit : INDEX_NONE;
}

int32 FLiveCoreScene::PickToken(const FVector& Origin, const FVector& Ray, int32& HitCount) const
{
    const int32 Hit = Warhammer::LiveCore::PickModel(Session->GetState(), Origin, Ray, &HitCount);
    return ModelTokens.IsValidIndex(Hit) && ModelTokens[Hit].IsVisible()
        ? Hit : INDEX_NONE;
}

void FLiveCoreScene::SetDisplayPreferences(const Warhammer::LiveCore::FDisplayPreferences& Updated)
{
    if (DisplayPreferences.bCycleOverlappingBases != Updated.bCycleOverlappingBases)
    {
        // Restart even if cycling was switched off and on without an intervening pick.
        PickCycle.Reset();
        if (CameraSurface) { CameraSurface->ClearHover(); }
    }
    DisplayPreferences = Updated;
}

void FLiveCoreScene::ClickAt(const FVector2D& Absolute, bool bAimingAtPress)
{
    FVector Origin, Ray;
    if (!BoardRay(Absolute, Origin, Ray)) { return; }
    const auto& State = Session->GetState();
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
    const int32 Hit = PickForSelection(Origin, Ray);
    if (!ModelTokens.IsValidIndex(Hit) || !ModelTokens[Hit].IsVisible())
    { SetSelectedModel(INDEX_NONE); return; }
    SetSelectedModel(Hit, true);
}

AActor* FLiveCoreScene::DrawBoardStrips(const TArray<FTransform>& Strips, const FLinearColor& Colour)
{
    if (Strips.IsEmpty() || !World() || !Cube.IsValid() || !Material.IsValid() ||
        !Material->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes)) { return nullptr; }

    AActor* Actor = World()->SpawnActor<AActor>();
    if (!Actor) { return nullptr; }
    Actor->SetFlags(RF_Transient);
    auto* Batch = NewObject<UInstancedStaticMeshComponent>(Actor, NAME_None, RF_Transient);
    Actor->SetRootComponent(Batch);
    Batch->SetMobility(EComponentMobility::Movable);
    Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Batch->SetGenerateOverlapEvents(false);
    Batch->SetCanEverAffectNavigation(false);
    Batch->SetCastShadow(false);
    auto* Tint = UMaterialInstanceDynamic::Create(Material.Get(), Batch);
    if (!Tint || !Batch->SetStaticMesh(Cube.Get())) { Actor->Destroy(); return nullptr; }
    Tint->SetVectorParameterValue(TEXT("Color"), Colour);
    Batch->SetMaterial(0, Tint);
    Batch->AddInstances(Strips, false, false, false);
    Batch->RegisterComponent();
    if (!Batch->IsRegistered() || Batch->GetInstanceCount() != Strips.Num()) { Actor->Destroy(); return nullptr; }
    return Actor;
}

void FLiveCoreScene::DrawTerrainAreas(const FLiveCoreState& State, const FVector2D& Centre)
{
    TArray<FTransform> LayoutEdges, ObjectiveEdges;
    for (const auto& Area : State.TerrainAreas)
    {
        // The projected vertices already include placement and rotation. Keep each physical ring intact.
        const auto& Ring = Area.PolygonInches;
        const bool bObjective = !Area.ObjectiveId.IsEmpty();
        auto& Edges = bObjective ? ObjectiveEdges : LayoutEdges;
        // Separate the two layers above the grid and zones, below markers and raised features.
        const double HeightCm = bObjective ? 0.11 : 0.08;
        const double WidthCm = bObjective ? 0.60 : 0.45;
        for (int32 Index = 0; Index < Ring.Num(); ++Index)
        {
            const FVector From = DisplayPoint(FVector(Ring[Index], 0), Centre);
            const FVector To = DisplayPoint(FVector(Ring[(Index + 1) % Ring.Num()], 0), Centre);
            const FVector Delta = To - From;
            Edges.Emplace(Delta.ToOrientationQuat(), (From + To) * 0.5 + FVector(0, 0, HeightCm),
                FVector(Delta.Size(), WidthCm, 0.02) / 100.0);
        }
    }
    const auto DrawEdges = [this](const TArray<FTransform>& Edges, const FLinearColor& Colour)
    {
        if (Edges.IsEmpty()) { return; }
        if (AActor* Batch = DrawBoardStrips(Edges, Colour))
        {
            BoardActors.Add(Batch);
            return;
        }
        // Preserve the footprints even if the packaged material cannot draw instances.
        for (const auto& Edge : Edges)
        {
            Mesh(Cube.Get(), Edge.GetLocation(), Edge.GetScale3D(), Edge.Rotator(), Colour);
        }
    };
    DrawEdges(LayoutEdges, FLinearColor(0.18f, 0.50f, 0.40f));
    DrawEdges(ObjectiveEdges, ObjectiveGold);
}

bool FLiveCoreScene::CanDrawZones() const
{
    return Session && SceneError.IsEmpty() && Warhammer::LiveCore::CanShowDeploymentZones(
        Session->GetState(), RenderedSession, RenderedViewer, RenderedProjectionVersion);
}

void FLiveCoreScene::ClearZones()
{
    if (ZoneAActor.IsValid()) { ZoneAActor->Destroy(); }
    if (ZoneBActor.IsValid()) { ZoneBActor->Destroy(); }
    ZoneAActor.Reset();
    ZoneBActor.Reset();
    bZonesUnavailable = false;
}

void FLiveCoreScene::ToggleZones()
{
    if (!CanDrawZones()) { return; }
    const bool bHide = ZonesVisible();
    ClearZones();
    if (bHide) { return; }

    using Warhammer::LiveCore::DeploymentZoneTransforms;
    const auto& State = Session->GetState();
    ZoneAActor = DrawBoardStrips(DeploymentZoneTransforms(State, TEXT("player-a")), Warhammer::LiveCore::PlayerAColour);
    ZoneBActor = DrawBoardStrips(DeploymentZoneTransforms(State, TEXT("player-b")), Warhammer::LiveCore::PlayerBColour);
    if (!ZonesVisible())
    {
        ClearZones();
        bZonesUnavailable = true;
    }
}

bool FLiveCoreScene::CanDrawGrid() const
{
    return Session && SceneError.IsEmpty() && Warhammer::LiveCore::CanShowBoardGrid(
        Session->GetState(), RenderedSession, RenderedViewer, RenderedProjectionVersion);
}

void FLiveCoreScene::ClearGrid()
{
    if (GridActor.IsValid()) { GridActor->Destroy(); }
    GridActor.Reset();
    GridSpacing = 0;
    bGridUnavailable = false;
}

void FLiveCoreScene::ChooseGrid(int32 SpacingInches)
{
    if (!CanDrawGrid() || (SpacingInches != 0 && SpacingInches != 1 && SpacingInches != 5)) { return; }
    ClearGrid();
    if (!SpacingInches) { return; }

    bGridUnavailable = true;
    const auto Strips = Warhammer::LiveCore::BoardGridTransforms(Session->GetState(), SpacingInches);
    GridActor = DrawBoardStrips(Strips, FLinearColor(0.024f, 0.058f, 0.066f));
    if (!GridActor.IsValid()) { return; }
    GridSpacing = SpacingInches;
    bGridUnavailable = false;
    UpdateGridVisibility();
}

void FLiveCoreScene::UpdateGridVisibility()
{
    if (!GridSpacing) { return; }
    if (!CanDrawGrid() || !GridActor.IsValid()) { ClearGrid(); return; }
    const bool bHide = !Camera.IsValid() || !CameraError.IsEmpty() ||
        !Warhammer::LiveCore::GridReadable(CameraNavigation, GridSpacing);
    if (GridActor->IsHidden() != bHide) { GridActor->SetActorHiddenInGame(bHide); }
}

void FLiveCoreScene::Changed()
{
    ClearGrid();
    ClearZones();
    // Never carry a click or a token index across a session notification, even
    // when a failed read or a same-revision refresh retains the previous version.
    if (CameraSurface.IsValid()) { CameraSurface->Cancel(false); }
    SetSelectedModel(INDEX_NONE);
    if (Panel.IsValid()) { Panel->SessionChanged(); }
    const auto& State = Session->GetState();
    if (State.bHandoffPending || (!State.bHasSession && RenderedProjectionVersion != 0))
    {
        // Returning to the start form and handing off both retire the entire board.
        if (CameraSurface.IsValid()) { CameraSurface->Cancel(); }
        ClearBoard();
        RenderedSession.Reset(); RenderedViewer.Reset(); RenderedProjectionVersion = 0;
        CameraNavigation = Warhammer::LiveCore::FTabletopCamera(); CameraError.Reset();
        ResetCameraPose();
        return;
    }
    if (!Warhammer::LiveCore::CanInspect(State))
    {
        const bool bKeepVisible = Warhammer::LiveCore::ShowDeclineSnapshot(
            State, RenderedSession, RenderedViewer, RenderedProjectionVersion);
        for (const auto& Token : ModelTokens) { if (Token.Mesh.IsValid()) { Token.Mesh->SetVisibility(bKeepVisible); } }
        if (OwnerStripes.IsValid()) { OwnerStripes->SetActorHiddenInGame(!bKeepVisible); }
        return;
    }
    if (!RenderedSession.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
        !RenderedViewer.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
        RenderedProjectionVersion != State.ProjectionVersion)
    {
        RebuildBoard(State);
    }
}

void FLiveCoreScene::RebuildBoard(const FLiveCoreState& State)
{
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
        constexpr double Height = Warhammer::LiveCore::ObjectiveHeightCm;
        ObjectiveTokens.Add(Disc(DisplayPoint(Objective.PositionInches, Centre) + FVector(0, 0, Height * 0.5),
            Objective.RadiusInches, Height, ObjectiveGold));
    }
    TArray<FTransform> Stripes;
    for (int32 Index = 0; Index < State.Models.Num(); ++Index)
    {
        const auto& Model = State.Models[Index];
        const auto Cue = Warhammer::LiveCore::ModelOwnerCue(State, Index);
        constexpr double Height = Warhammer::LiveCore::TokenHeightCm;
        const FVector Location = DisplayPoint(Model.PositionInches, Centre) + FVector(0, 0, Height * 0.5);
        UStaticMeshComponent* Token = nullptr;
        if (Model.Rectangle.IsSet())
        {
            const auto& Support = Model.Rectangle.GetValue();
            Token = Box(Location, Warhammer::LiveCore::SupportSizeCm(Support.LengthInches, Support.WidthInches),
                Cue.Colour, Warhammer::LiveCore::SupportRotation(Model.FacingDegrees, Support.RotationDegrees));
        }
        else if (Model.Ellipse.IsSet())
        {
            Token = EllipticalDisc(Location, *Model.Ellipse, Model.FacingDegrees, Cue.Colour);
        }
        else
        {
            Token = Disc(Location, Model.RadiusInches, Height, Cue.Colour);
        }
        ModelTokens.Add(FModelToken{Token, Cue});
        if (Token) { Cue.AppendStripes(Model, Location, Stripes); }
    }
    // One optional batch. It belongs to this board only and never contributes to camera fit or picking.
    OwnerStripes = DrawBoardStrips(Stripes, LiveHud::Ink);
    FBox DisplayBounds(FVector(-Size.X * CmPerInch * 0.5, -Size.Y * CmPerInch * 0.5, -2),
        FVector(Size.X * CmPerInch * 0.5, Size.Y * CmPerInch * 0.5, 2));
    for (const auto& Actor : BoardActors) { if (Actor.IsValid()) { DisplayBounds += Actor->GetComponentsBoundingBox(true); } }
    CameraNavigation.SetBounds(DisplayBounds);
    DrawTerrainAreas(State, Centre);
    UpdateCamera();
    RenderedSession = State.SessionId;
    RenderedViewer = State.ViewerPlayerId;
    RenderedProjectionVersion = State.ProjectionVersion;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTerrainSceneTest,
    "Warhammer.LiveCore.Unit.Terrain.FootprintScene",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreTerrainSceneTest::RunTest(const FString&)
{
    // Exercise the real board rebuild and its registered meshes without a viewport, Core host or world tick.
    UWorld::InitializationValues Settings;
    Settings.AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).ShouldSimulatePhysics(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false).SetTransactional(false);
    UWorld* Preview = UWorld::CreateWorld(EWorldType::EditorPreview, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("Terrain preview world"), Preview)) { return false; }
    // Keep the world registered through scene shutdown, including actor removal.
    GEngine->CreateNewWorldContext(Preview->WorldType).SetCurrentWorld(Preview);
    ON_SCOPE_EXIT
    {
        Preview->DestroyWorld(false);
        GEngine->DestroyWorldContext(Preview);
    };
    auto* Owner = Preview->SpawnActor<AWarhammerClientGameMode>();
    if (!TestNotNull(TEXT("Terrain scene owner"), Owner)) { return false; }
    FLiveCoreScene Local(Owner);
    Local.Initialize();
    ON_SCOPE_EXIT { Local.Shutdown(); };
    if (!TestTrue(TEXT("Engine display assets available"), Local.SceneError.IsEmpty())) { return false; }

    FLiveCoreState View;
    View.BoardBoundsInches = FBox2D(FVector2D(0, 0), FVector2D(44, 60));
    View.TerrainAreas.SetNum(2);
    View.TerrainAreas[0].PolygonInches = {{4, 6}, {14, 6}, {14, 12}, {4, 12}};
    View.TerrainAreas[1].ObjectiveId = TEXT("objective-1");
    View.TerrainAreas[1].RotationDegrees = 45;
    View.TerrainAreas[1].PolygonInches = {{26, 32}, {29, 35}, {25, 39}, {22, 36}};
    Local.RebuildBoard(View);

    TArray<FTransform> Layout, Linked;
    int32 BoardCount = 0;
    for (const auto& Actor : Local.BoardActors)
    {
        if (!TestTrue(TEXT("Board actor alive and visible"), Actor.IsValid() && !Actor->IsHidden())) { continue; }
        auto* Mesh = Cast<UStaticMeshComponent>(Actor->GetRootComponent());
        if (!TestNotNull(TEXT("Board mesh"), Mesh)) { continue; }
        TestTrue(TEXT("Registered visible cube"), Mesh->IsRegistered() && Mesh->IsVisible() &&
            Mesh->GetStaticMesh() == Local.Cube.Get());
        if (Mesh->GetComponentLocation().Z < 0)
        {
            ++BoardCount;
            TestTrue(TEXT("Board surface below both layers"), FMath::IsNearlyZero(
                Mesh->GetComponentTransform().TransformPosition(FVector(0, 0, 50)).Z, 0.001));
            continue;
        }
        TestTrue(TEXT("Footprints do not block picking"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        auto* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
        if (!TestNotNull(TEXT("Footprint material"), Material)) { continue; }
        const FLinearColor Tint = Material->K2_GetVectorParameterValue(TEXT("Color"));
        const bool bLinked = Tint.Equals(FLinearColor(0.95f, 0.68f, 0.12f));
        TestTrue(TEXT("Gold or teal footprint"), bLinked || Tint.Equals(FLinearColor(0.18f, 0.50f, 0.40f)));
        auto& Edges = bLinked ? Linked : Layout;
        if (auto* Batch = Cast<UInstancedStaticMeshComponent>(Mesh))
        {
            for (int32 Index = 0; Index < Batch->GetInstanceCount(); ++Index)
            {
                FTransform Edge;
                if (TestTrue(TEXT("World-space strip"), Batch->GetInstanceTransform(Index, Edge, true))) { Edges.Add(Edge); }
            }
        }
        else { Edges.Add(Mesh->GetComponentTransform()); }
    }

    // The engine cube spans 100 cm. Check its end faces against Core's already-rotated vertices,
    // including the closing edge, independently of the production point conversion.
    auto CheckRing = [this](const TCHAR* Label, const TArray<FTransform>& Edges, const TArray<FVector2D>& Ring,
        double HeightCm, double WidthCm)
    {
        if (!TestEqual(Label, Edges.Num(), Ring.Num())) { return; }
        auto Point = [HeightCm](FVector2D P) { return FVector((P.X - 22) * 2.54, (30 - P.Y) * 2.54, HeightCm); };
        for (int32 Index = 0; Index < Edges.Num(); ++Index)
        {
            const auto& Edge = Edges[Index];
            TestTrue(FString::Printf(TEXT("%s edge %d at board position and height"), Label, Index),
                Edge.TransformPosition(FVector(-50, 0, 0)).Equals(Point(Ring[Index]), 0.001) &&
                Edge.TransformPosition(FVector(50, 0, 0)).Equals(Point(Ring[(Index + 1) % Ring.Num()]), 0.001));
            TestTrue(TEXT("Footprint width and thickness"), FMath::IsNearlyEqual(Edge.GetScale3D().Y * 100, WidthCm, 0.001) &&
                FMath::IsNearlyEqual(Edge.GetScale3D().Z * 100, 0.02, 0.001));
        }
    };
    TestEqual(TEXT("One board slab"), BoardCount, 1);
    CheckRing(TEXT("Layout"), Layout, View.TerrainAreas[0].PolygonInches, 0.08, 0.45);
    CheckRing(TEXT("Objective"), Linked, View.TerrainAreas[1].PolygonInches, 0.11, 0.60);
    const auto OldActors = Local.BoardActors;
    View.TerrainAreas.Reset();
    Local.RebuildBoard(View);
    TestEqual(TEXT("Only the board remains without areas"), Local.BoardActors.Num(), 1);
    TestFalse(TEXT("No stale footprints"), OldActors.ContainsByPredicate([](const auto& Actor) { return Actor.IsValid(); }));
    return true;
}
#endif

void FLiveCoreScene::Shutdown()
{
    if (UGameViewportClient* Source = CloseSource.Get())
    {
        Source->OnCloseRequested().Remove(CloseHandle);
    }
    CloseSource.Reset();
    CloseHandle.Reset();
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

bool FLiveCoreScene::UpdateCameraLayout(const FGeometry& G)
{
    if (Session->GetState().bHandoffPending) { return false; }
    if (!Viewport() || !Viewport()->Viewport || !Camera.IsValid() || !World()->GetFirstPlayerController()) { return false; }
    const auto ViewportWidget = Viewport()->GetGameViewportWidget();
    if (!ViewportWidget.IsValid()) { return false; }
    const FGeometry& Root = ViewportWidget->GetCachedGeometry();
    const FVector2D Logical = Root.GetLocalSize();
    const FIntPoint Pixels = Viewport()->Viewport->GetSizeXY();
    if (Logical.X <= 0 || Logical.Y <= 0 || Pixels.X <= 0 || Pixels.Y <= 0) { return false; }
    const FVector2D Scale(Pixels.X / Logical.X, Pixels.Y / Logical.Y);
    const FVector2D Min = Root.AbsoluteToLocal(G.LocalToAbsolute(FVector2D(0, CameraHelpHeight)));
    const FVector2D Max = Root.AbsoluteToLocal(G.LocalToAbsolute(G.GetLocalSize()));
    FSceneViewProjectionData Data;
    ULocalPlayer* Player = World()->GetFirstPlayerController()->GetLocalPlayer();
    if (!Player || !Player->GetProjectionData(Viewport()->Viewport, Data) || !Data.IsValidViewRectangle()) { return false; }
    if (!Data.IsPerspectiveProjection() || Data.GetConstrainedViewRect().Min != FIntPoint::ZeroValue || Data.GetConstrainedViewRect().Size() != Pixels)
    { CameraError = TEXT("Camera: a full single-player perspective viewport is required."); return false; }
    Warhammer::LiveCore::FCameraLayout Layout;
    Layout.ViewportPixels = FVector2D(Pixels); Layout.PixelsPerLogicalUnit = Scale.Y *
        G.GetAccumulatedLayoutTransform().GetScale() / Root.GetAccumulatedLayoutTransform().GetScale();
    Layout.SurfacePixels = FBox2D(Min * Scale, Max * Scale);
    Layout.NearClipCm = Data.GetNearPlaneFromProjectionMatrix();
    const auto& Previous = CameraNavigation.GetLayout();
    if (CameraSurface.IsValid() && (!Previous.ViewportPixels.Equals(Layout.ViewportPixels, 0.1) ||
        !Previous.SurfacePixels.Min.Equals(Layout.SurfacePixels.Min, 0.1) || !Previous.SurfacePixels.Max.Equals(Layout.SurfacePixels.Max, 0.1) ||
        !FMath::IsNearlyEqual(Previous.PixelsPerLogicalUnit, Layout.PixelsPerLogicalUnit, 1.e-6)))
    { CameraSurface->Cancel(false); }
    CameraNavigation.SetLayout(Layout);
    CameraError = CameraNavigation.GetError(); UpdateCamera();
    return CameraNavigation.IsReady();
}

void FLiveCoreScene::UpdateCamera()
{
    UpdateGridVisibility();
    if ((ZoneAActor.IsValid() || ZoneBActor.IsValid()) && (!ZonesVisible() || !CanDrawZones())) { ClearZones(); }
    if (Camera.IsValid() && CameraNavigation.IsReady())
    { Camera->SetActorLocationAndRotation(CameraNavigation.GetLocation(), CameraNavigation.GetRotation()); }
}

void FLiveCoreScene::FrameBoard()
{
    if (CameraSurface.IsValid()) { CameraSurface->ClearHover(); }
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
        FParse::Param(FCommandLine::Get(), TEXT("DelayedSpectator")) ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_SPECTATOR_TOKEN")).IsEmpty() ||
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
    if (FParse::Param(FCommandLine::Get(), TEXT("DelayedSpectator")))
    {
        Spectator = MakeUnique<FDelayedSpectatorScene>();
        Spectator->Attach(GetWorld());
        return;
    }
    Scene = MakeUnique<FLiveCoreScene>(this);
    Scene->Initialize();
}

void AWarhammerClientGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Spectator) { Spectator->Attach(GetWorld()); return; }
    if (Scene)
    {
        Scene->Attach();
    }
}

void AWarhammerClientGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (Spectator) { Spectator->Shutdown(); Spectator.Reset(); }
    if (Scene) { Scene->Shutdown(); Scene.Reset(); }
    Super::EndPlay(EndPlayReason);
}
