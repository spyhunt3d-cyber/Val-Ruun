// VAOEPreviewWidget.cpp
// Phase 75 — Target Lock, AOE Preview & Interrupts

#include "UI/VAOEPreviewWidget.h"

// ── Display control ───────────────────────────────────────────────────────────

void UVAOEPreviewWidget::ShowAoEPreview(const TArray<FVAOETargetPreview>& Targets)
{
    // Guard: if already visible with the same set, still refresh — the
    // estimated numbers may have changed (different skill hovered).
    CurrentTargets = Targets;
    bPreviewVisible = true;

    // Notify Blueprint to build the per-target card list and animate in.
    OnAoEPreviewShown(CurrentTargets);
}

void UVAOEPreviewWidget::HideAoEPreview()
{
    if (!bPreviewVisible)
    {
        // Already hidden — no redundant Blueprint event.
        return;
    }

    bPreviewVisible = false;
    CurrentTargets.Reset();

    // Notify Blueprint to animate the overlay out.
    OnAoEPreviewHidden();
}

// ── Queries ───────────────────────────────────────────────────────────────────

int32 UVAOEPreviewWidget::GetTotalEstimatedDamageMax() const
{
    // Sum the max damage estimate across all targets.
    // Blueprint uses this for a "Total: ~X" summary line.
    int32 Total = 0;
    for (const FVAOETargetPreview& Entry : CurrentTargets)
    {
        Total += Entry.EstimatedDamageMax;
    }
    return Total;
}

int32 UVAOEPreviewWidget::GetShieldBreakCount() const
{
    // Count how many targets would have their Null Shield broken.
    // Blueprint uses this for a "Breaks N shields" summary label.
    int32 Count = 0;
    for (const FVAOETargetPreview& Entry : CurrentTargets)
    {
        if (Entry.bWouldBreakShield)
        {
            ++Count;
        }
    }
    return Count;
}
