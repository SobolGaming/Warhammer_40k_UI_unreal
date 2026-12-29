#pragma once

#if WITH_DEV_AUTOMATION_TESTS && WITH_WARHAMMER_CQTEST

#include "CoreMinimal.h"

struct FLiveCoreScene;
class FLiveCoreSession;
class SButton;

// Owns the off-screen panel and borrows the fixture's synthetic session and OnChanged slot.
class FDefenderPanelPilot
{
public:
    explicit FDefenderPanelPilot(const TSharedRef<FLiveCoreSession>& Session);
    ~FDefenderPanelPilot();

    FString Prompt() const;
    FString Detail() const;
    FString Status() const;
    bool HasNoControls() const;
    bool CanClick() const;
    bool HasHoldButton() const;
    bool Remember();
    bool Click();
    // Invoke the exact callback captured before refresh or dispatch, even after the panel rebuilt.
    bool ReplayClick();

private:
    void BindProjection();
    TSharedPtr<SButton> CurrentButton() const;
    TSharedPtr<SButton> OnlyButton(const TCHAR* ExpectedLabel) const;
    TUniquePtr<FLiveCoreScene> Scene;
    TSharedPtr<SButton> Remembered;
};

#endif
