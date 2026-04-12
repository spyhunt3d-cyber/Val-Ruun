#include "Companions/VCombatAdvisoryWidget.h"
#include "VGameConstants.h"   // CombatAdvisoryAutoDismissSeconds

// ─────────────────────────────────────────────────────────────────────────────
// NativeTick
// ─────────────────────────────────────────────────────────────────────────────

void UVCombatAdvisoryWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Tick guard — only run while the advisory is visible AND unpinned.
    // This prevents needless updates when the widget is idle.
    if (!bIsShowing || bIsPinned)
    {
        return;
    }

    DismissElapsed += InDeltaTime;

    // Auto-dismiss when the countdown completes.
    if (DismissElapsed >= ValdruunConstants::CombatAdvisoryAutoDismissSeconds)
    {
        DismissAdvisory();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// ShowAdvisory
// ─────────────────────────────────────────────────────────────────────────────

void UVCombatAdvisoryWidget::ShowAdvisory(const FVCombatAdvisory& Advisory)
{
    // Reset timer state whenever the advisory is (re)shown.
    CurrentAdvisory = Advisory;
    DismissElapsed  = 0.0f;
    bIsPinned       = false;
    bIsShowing      = true;

    // Enable tick now that we need per-frame countdown updates.
    SetIsEnabled(true);

    OnAdvisoryShown(Advisory);
}

// ─────────────────────────────────────────────────────────────────────────────
// DismissAdvisory
// ─────────────────────────────────────────────────────────────────────────────

void UVCombatAdvisoryWidget::DismissAdvisory()
{
    // Guard — prevent double-fire from both timer path and player input path.
    if (!bIsShowing)
    {
        return;
    }

    bIsShowing     = false;
    DismissElapsed = 0.0f;

    OnAdvisoryDismissed();
}

// ─────────────────────────────────────────────────────────────────────────────
// TogglePin
// ─────────────────────────────────────────────────────────────────────────────

void UVCombatAdvisoryWidget::TogglePin()
{
    bIsPinned = !bIsPinned;

    if (!bIsPinned)
    {
        // Unpinning resets the countdown so the player gets a full 5 seconds
        // before the advisory disappears after they release the pin.
        DismissElapsed = 0.0f;
    }

    OnPinStateChanged(bIsPinned);
}

// ─────────────────────────────────────────────────────────────────────────────
// GetDismissProgress
// ─────────────────────────────────────────────────────────────────────────────

float UVCombatAdvisoryWidget::GetDismissProgress() const
{
    if (!bIsShowing || bIsPinned)
    {
        return 0.0f;
    }

    const float Total = ValdruunConstants::CombatAdvisoryAutoDismissSeconds;
    if (Total <= 0.0f)
    {
        return 1.0f;
    }

    return FMath::Clamp(DismissElapsed / Total, 0.0f, 1.0f);
}
