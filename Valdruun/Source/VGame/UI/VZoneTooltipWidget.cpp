#include "UI/VZoneTooltipWidget.h"

// ─────────────────────────────────────────────────────────────────────────────
// ShowTooltip
// ─────────────────────────────────────────────────────────────────────────────

void UVZoneTooltipWidget::ShowTooltip(const FVZoneTooltipData& Data)
{
    // Store the data — Blueprint reads CurrentData inside OnTooltipShown.
    CurrentData       = Data;
    bIsTooltipVisible = true;

    // Let Blueprint position the widget near the cursor and animate it.
    OnTooltipShown(Data);
}

// ─────────────────────────────────────────────────────────────────────────────
// HideTooltip
// ─────────────────────────────────────────────────────────────────────────────

void UVZoneTooltipWidget::HideTooltip()
{
    // Guard — avoid firing the event repeatedly if already hidden.
    if (!bIsTooltipVisible)
    {
        return;
    }

    bIsTooltipVisible = false;

    // Let Blueprint play the fade-out and optionally set Hidden visibility.
    OnTooltipHidden();
}
