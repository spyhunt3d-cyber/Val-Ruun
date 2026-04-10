#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"     // EVStatusEffect
#include "VStatusTooltipWidget.generated.h"

/**
 * UVStatusTooltipWidget
 *
 * A hover tooltip that appears when the player rests the cursor on a
 * status effect icon for StatusTooltipHoverDelaySeconds (0.5s).
 *
 * REUSE
 * ─────
 * One instance lives in VHUD and is shared by all status icon consumers.
 * The same widget is reused by VTurnOrderWidget and VBestiaryWidget — they
 * call ShowTooltipForEffect() / HideTooltip() directly on the shared instance
 * rather than creating their own copies.
 *
 * LIFECYCLE
 * ─────────
 * 1. Status icon widget notifies host (VHUD, VTurnOrderWidget, etc.) of hover.
 * 2. Host calls StartHoverTimer(Effect, TurnsRemaining).
 * 3. After 0.5s delay, C++ calls ShowTooltip() which fires OnTooltipShow
 *    for Blueprint to animate in.
 * 4. When cursor leaves the icon, host calls CancelHoverTimer() which
 *    fires OnTooltipHide immediately (no delay on dismiss).
 *
 * CONTENT
 * ───────
 * Blueprint populates three text blocks using the cached UPROPERTY values:
 *   • StatusName           — localized display name
 *   • StatusDescription    — one-line effect description
 *   • TurnsRemainingText   — "3 turns remaining" or "Permanent" for persistent effects
 *
 * GDD reference: § 3.6 — Status Effect Registry
 * Phase 55
 */
UCLASS(Abstract)
class VGAME_API UVStatusTooltipWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // HOVER TIMER CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start the hover delay timer for a status effect icon.
     * If the cursor stays over the icon for StatusTooltipHoverDelaySeconds,
     * the tooltip becomes visible. If CancelHoverTimer() is called first, nothing shows.
     *
     * Safe to call while the timer is already running — it restarts for the new effect.
     *
     * @param Effect         The status effect the icon represents.
     * @param TurnsRemaining Turns left (0 = permanent / no counter, shown as "Permanent").
     */
    UFUNCTION(BlueprintCallable, Category = "Status Tooltip")
    void StartHoverTimer(EVStatusEffect Effect, int32 TurnsRemaining);

    /**
     * Cancel the pending hover timer and hide the tooltip immediately.
     * Call this when the cursor leaves a status icon, regardless of whether
     * the tooltip was already visible or still waiting for the delay.
     */
    UFUNCTION(BlueprintCallable, Category = "Status Tooltip")
    void CancelHoverTimer();

    /**
     * Show the tooltip immediately for the given effect, bypassing the hover delay.
     * Used by controller navigation — when D-pad focus lands on a status icon,
     * the tooltip appears with no delay (gamepad UX expectation).
     *
     * @param Effect         The status effect to describe.
     * @param TurnsRemaining Turns left (0 = permanent).
     */
    UFUNCTION(BlueprintCallable, Category = "Status Tooltip")
    void ShowImmediately(EVStatusEffect Effect, int32 TurnsRemaining);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (populated before OnTooltipShow fires)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The status effect this tooltip is currently describing.
     * Blueprint reads this to look up icon texture and display name.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Tooltip")
    EVStatusEffect CurrentEffect = EVStatusEffect::None;

    /**
     * Turns remaining on the active effect. 0 = permanent (NullriftStack, Frenzy).
     * Blueprint renders "X turns remaining" or "Permanent" based on this value.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Tooltip")
    int32 CurrentTurnsRemaining = 0;

    /**
     * True if CurrentEffect is a buff (Frenzy). False for all debuffs.
     * Blueprint uses this to color-tint the tooltip panel border
     * (gold for buffs, ember-red for debuffs — art direction § 4).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Tooltip")
    bool bIsCurrentEffectBuff = false;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the hover delay expires and the tooltip should become visible.
     * Blueprint reads CurrentEffect and CurrentTurnsRemaining, populates the
     * three text blocks, and plays the fade-in animation.
     *
     * All three text blocks must be set before any animation runs.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Status Tooltip")
    void OnTooltipShow();

    /**
     * Fired by CancelHoverTimer() when the cursor leaves a status icon.
     * Blueprint hides the tooltip instantly (no fade — dismissal should be immediate
     * so the tooltip does not linger over unrelated content).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Status Tooltip")
    void OnTooltipHide();


protected:

    /** NativeConstruct — nothing to cache; subsystems are fetched lazily. */
    virtual void NativeConstruct() override;

    /** NativeDestruct — clear any active timer to prevent a dangling callback. */
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate CurrentEffect / CurrentTurnsRemaining / bIsCurrentEffectBuff
     * for a given effect, then fire OnTooltipShow.
     * Called both by the delay timer callback and by ShowImmediately().
     *
     * @param Effect         The status effect to show.
     * @param TurnsRemaining Turns left (0 = permanent).
     */
    void ShowTooltip(EVStatusEffect Effect, int32 TurnsRemaining);

    /**
     * Returns true if the given status effect is classified as a buff.
     * Buffs: Frenzy (ATK boost). Everything else is a debuff.
     * Used to set bIsCurrentEffectBuff for Blueprint border coloring.
     *
     * @param Effect  Effect to classify.
     */
    static bool IsEffectBuff(EVStatusEffect Effect);

    /**
     * Timer callback fired after StatusTooltipHoverDelaySeconds.
     * Calls ShowTooltip() with PendingEffect and PendingTurnsRemaining.
     */
    UFUNCTION()
    void OnHoverDelayExpired();

    /** Pending effect while the hover timer is counting down. */
    EVStatusEffect PendingEffect = EVStatusEffect::None;

    /** Pending turns remaining while the hover timer is counting down. */
    int32 PendingTurnsRemaining = 0;

    /** Timer handle for the hover delay. Cleared by CancelHoverTimer(). */
    FTimerHandle HoverDelayHandle;

    /** True while the tooltip is currently visible (between Show and Hide). */
    bool bIsVisible = false;
};
