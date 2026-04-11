#include "UI/VWeaponSwapWidget.h"

#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// Trigger
// ─────────────────────────────────────────────────────────────────────────────

void UVWeaponSwapWidget::ShowWeaponSwap(FName OldWeaponID, FName NewWeaponID)
{
    // Reset elapsed time — this also handles being called mid-fade:
    // the fade restarts from the beginning with the new IDs.
    FadeElapsed        = 0.0f;
    CachedOldWeaponID  = OldWeaponID;
    CachedNewWeaponID  = NewWeaponID;
    bIsShowing         = true;

    OnWeaponSwapShown(OldWeaponID, NewWeaponID);
}

// ─────────────────────────────────────────────────────────────────────────────
// Queries
// ─────────────────────────────────────────────────────────────────────────────

float UVWeaponSwapWidget::GetFadeProgress() const
{
    if (!bIsShowing)
    {
        return 0.0f;
    }

    return FMath::Clamp(
        FadeElapsed / ValdruunConstants::WeaponSwapWidgetFadeSeconds,
        0.0f, 1.0f);
}

// ─────────────────────────────────────────────────────────────────────────────
// NativeTick
// ─────────────────────────────────────────────────────────────────────────────

void UVWeaponSwapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Zero-overhead guard — tick does nothing while the widget is not fading.
    // This pattern mirrors VSubtitleWidget (Phase 69) and VWeatherSystem (Phase 10).
    if (!bIsShowing)
    {
        return;
    }

    FadeElapsed += InDeltaTime;

    if (FadeElapsed >= ValdruunConstants::WeaponSwapWidgetFadeSeconds)
    {
        // Fade complete — disable the showing flag before firing the event
        // so that GetFadeProgress() returns 1.0 exactly on the final frame.
        bIsShowing = false;

        // Blueprint plays the final frame and calls RemoveFromParent().
        OnWeaponSwapFadeComplete();
    }
}
