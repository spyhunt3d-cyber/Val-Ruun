// VCombatSpeedWidget.h
//
// A small battle HUD widget that shows and cycles the combat speed multiplier.
// The player can press a button to toggle between 1×, 2×, and 3× combat speed.
//
// DESIGN
// ──────
// This widget does NOT own the speed state — VGameSpeedManager is the
// single source of truth. The widget reads the current speed from the manager
// and calls SetSpeedMultiplier() to change it. All other systems that care
// about speed (VBattleManager timers, VAnimationStateComponent) already bind
// to VGameSpeedManager::OnGameSpeedChanged so they update automatically.
//
// LOCKED MOMENTS
// ──────────────
// Boss phase transitions, Burst Phase, death sequences, and the Sevenfold
// Motif all lock speed at 1× via VGameSpeedManager. During a lock,
// GetCurrentSpeedMultiplier() returns 1.0 regardless of what the player set,
// and CycleSpeed() is a no-op — the button appears greyed out via the
// OnSpeedLocked/OnSpeedUnlocked BIEs.
//
// BLUEPRINT RESPONSIBILITIES
// ──────────────────────────
// Blueprint creates the button widget, binds events, and handles animation:
//   • OnSpeedChanged(NewMultiplier) — update the label ("1×" / "2×" / "3×")
//   • OnSpeedLocked()              — dim the button (locked moment active)
//   • OnSpeedUnlocked()            — restore the button (lock released)
// Blueprint calls CycleSpeed() on button press (or input action binding).
//
// Phase 106 — Combat Speed Toggle

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VCombatSpeedWidget.generated.h"

// Forward declarations — full headers in the .cpp.
class UVGameSpeedManager;


// =============================================================================
// DELEGATE DECLARATIONS
// =============================================================================

/**
 * Broadcast when the combat speed multiplier changes (player cycled or
 * a locked moment started/ended). Blueprint updates the speed label and
 * animates the button in response.
 *
 * @param NewMultiplier  The new effective multiplier (1.0 / 2.0 / 3.0 or
 *                       always 1.0 while a speed lock is active).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnCombatSpeedChanged, float, NewMultiplier);


// =============================================================================
// WIDGET
// =============================================================================

/**
 * UVCombatSpeedWidget
 *
 * Small battle HUD button that cycles combat speed between 1×, 2×, and 3×.
 *
 * Add one instance to the combat HUD Blueprint at ZOrder 18 (CombatSpeedWidgetZOrder).
 * Call CycleSpeed() from a Button::OnClicked binding or a mapped input action.
 *
 * Phase 106 — Combat Speed Toggle
 */
UCLASS(Abstract)
class VGAME_API UVCombatSpeedWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when the effective speed changes — on player cycle or when a
     * locked moment starts or ends. Blueprint handler updates the label and
     * plays the appropriate button animation.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat Speed")
    FVOnCombatSpeedChanged OnCombatSpeedChanged;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current effective combat speed multiplier.
     *
     * During a locked moment (boss phase, Burst Phase, etc.) this always
     * returns 1.0, even if the player has set a higher speed. Reading the
     * effective multiplier is always correct for display purposes.
     *
     * @return  1.0 / 2.0 / 3.0, or 1.0 during a speed lock.
     */
    UFUNCTION(BlueprintPure, Category = "Combat Speed")
    float GetCurrentSpeedMultiplier() const;

    /**
     * Returns the display label for the current effective speed.
     * Used by Blueprint to set the button text without formatting logic in
     * the widget graph.
     *
     * @return  "1×", "2×", or "3×".
     */
    UFUNCTION(BlueprintPure, Category = "Combat Speed")
    FText GetSpeedDisplayText() const;

    /**
     * Returns true while a speed-locked moment is active.
     * Blueprint disables the button and dims it when this is true.
     */
    UFUNCTION(BlueprintPure, Category = "Combat Speed")
    bool IsSpeedLocked() const;


    // ─────────────────────────────────────────────────────────────────────
    // ACTIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cycle to the next combat speed step: 1× → 2× → 3× → 1× → …
     *
     * Reads the current raw speed from VGameSpeedManager and advances to the
     * next step in CombatSpeedSteps[]. Calls SetSpeedMultiplier(Combat, Next)
     * on the manager, which fires OnGameSpeedChanged automatically.
     *
     * No-op during locked moments — VGameSpeedManager ignores sets during locks.
     * (The setting IS saved, but GetEffectiveMultiplier still returns 1.0 until
     * the lock ends.)
     *
     * Bind this to the speed button's OnClicked event in Blueprint.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Speed")
    void CycleSpeed();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired after CombatSpeed changes — either by the player or when a lock ends.
     * Blueprint overrides this to update the label text and play a brief
     * "tick" animation on the button.
     *
     * @param NewMultiplier  The new effective multiplier (see GetCurrentSpeedMultiplier).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Speed")
    void OnSpeedChanged(float NewMultiplier);

    /**
     * Fired when a speed-locked moment begins (boss phase transition, Burst Phase, etc.).
     * Blueprint overrides this to dim the button and show a lock indicator.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Speed")
    void OnSpeedLocked();

    /**
     * Fired when a speed-locked moment ends and the player's chosen speed resumes.
     * Blueprint overrides this to restore the button to its normal appearance.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Speed")
    void OnSpeedUnlocked();


protected:

    // ─────────────────────────────────────────────────────────────────────
    // WIDGET LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VGameSpeedManager and binds to OnGameSpeedChanged so the widget
     * stays in sync with any external speed changes (locked moments, settings menu).
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds the OnGameSpeedChanged delegate to prevent stale callbacks
     * after the widget is removed from the viewport.
     */
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VGameSpeedManager::OnGameSpeedChanged in NativeConstruct().
     * Filters for EVGameSpeedContext::Combat changes and forwards them to
     * Blueprint via the OnSpeedChanged BIE and OnCombatSpeedChanged delegate.
     * Also fires OnSpeedLocked / OnSpeedUnlocked when the lock state changes.
     *
     * @param Context              Which speed context changed.
     * @param NewEffectiveMultiplier  The new effective multiplier for that context.
     */
    UFUNCTION()
    void HandleGameSpeedChanged(EVGameSpeedContext Context, float NewEffectiveMultiplier);


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached pointer to VGameSpeedManager — set in NativeConstruct().
     * All speed queries and sets go through this reference.
     */
    UPROPERTY()
    TObjectPtr<UVGameSpeedManager> CachedSpeedManager;

    /**
     * Tracks whether a speed lock was active on the last delegate call.
     * Used to detect lock start/end transitions and fire the correct BIE
     * (OnSpeedLocked vs. OnSpeedUnlocked) rather than just OnSpeedChanged.
     */
    bool bWasLockedLastFrame = false;
};
