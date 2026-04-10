#include "VStatusTooltipWidget.h"
#include "VGameConstants.h"     // StatusTooltipHoverDelaySeconds
#include "TimerManager.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVStatusTooltipWidget::NativeConstruct()
{
    Super::NativeConstruct();
    // No subsystem caches needed — this widget only uses a timer and EVStatusEffect data.
}

void UVStatusTooltipWidget::NativeDestruct()
{
    Super::NativeDestruct();

    // Clear the timer so the callback does not fire into a destroyed widget.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(HoverDelayHandle);
    }
}


// =============================================================================
// HOVER TIMER CONTROL
// =============================================================================

void UVStatusTooltipWidget::StartHoverTimer(EVStatusEffect Effect, int32 TurnsRemaining)
{
    // Store the pending values before restarting the timer.
    // If the timer is already running for a different icon, it restarts cleanly.
    PendingEffect        = Effect;
    PendingTurnsRemaining = TurnsRemaining;

    if (!GetWorld())
    {
        return;
    }

    // ClearTimer is safe to call on an inactive handle — it is a no-op.
    GetWorld()->GetTimerManager().ClearTimer(HoverDelayHandle);

    // Fire OnHoverDelayExpired after the configured hover delay.
    GetWorld()->GetTimerManager().SetTimer(
        HoverDelayHandle,
        this,
        &UVStatusTooltipWidget::OnHoverDelayExpired,
        ValdruunConstants::StatusTooltipHoverDelaySeconds,
        /*bLoop*/ false);
}

void UVStatusTooltipWidget::CancelHoverTimer()
{
    // Clear the pending delay so the callback does not fire late.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(HoverDelayHandle);
    }

    PendingEffect         = EVStatusEffect::None;
    PendingTurnsRemaining = 0;

    // Hide immediately — no animation delay on dismiss.
    if (bIsVisible)
    {
        bIsVisible = false;
        OnTooltipHide();
    }
}

void UVStatusTooltipWidget::ShowImmediately(EVStatusEffect Effect, int32 TurnsRemaining)
{
    // Cancel any pending hover timer to avoid a double-show.
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(HoverDelayHandle);
    }

    // Show without delay — controller navigation uses this path.
    ShowTooltip(Effect, TurnsRemaining);
}


// =============================================================================
// INTERNAL
// =============================================================================

void UVStatusTooltipWidget::ShowTooltip(EVStatusEffect Effect, int32 TurnsRemaining)
{
    // Populate cached state before Blueprint reads it in OnTooltipShow.
    CurrentEffect         = Effect;
    CurrentTurnsRemaining = TurnsRemaining;
    bIsCurrentEffectBuff  = IsEffectBuff(Effect);
    bIsVisible            = true;

    // Blueprint reads CurrentEffect, CurrentTurnsRemaining, bIsCurrentEffectBuff
    // and fills text blocks, then plays its fade-in animation.
    OnTooltipShow();
}

bool UVStatusTooltipWidget::IsEffectBuff(EVStatusEffect Effect)
{
    // Only Frenzy is a buff in the current 14-effect registry (GDD § 3.6).
    // If new buffs are added, extend this switch.
    return (Effect == EVStatusEffect::Frenzy);
}

void UVStatusTooltipWidget::OnHoverDelayExpired()
{
    // Timer fired — show the tooltip for the effect that was pending.
    ShowTooltip(PendingEffect, PendingTurnsRemaining);
}
