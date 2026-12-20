#pragma once

#include "Widgets/Layout/SScrollBox.h"

namespace Warhammer::LiveCore
{
class SLiveActionScrollBox final : public SScrollBox
{
public:
    void Construct(const FArguments& InArgs)
    {
        SScrollBox::Construct(InArgs);
        // Auto-wrapped orders measure against the previous paint width. Keep that width
        // stable as the editor switches between short forms and scrollable reviews.
        ScrollBar->SetScrollbarDisabledVisibility(EVisibility::Hidden);
    }
};
}

template <>
struct TWidgetTypeTraits<Warhammer::LiveCore::SLiveActionScrollBox> : TWidgetTypeTraits<SScrollBox> {};
