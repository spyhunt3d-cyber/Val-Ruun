#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VWeaponSwapWidget.generated.h"

/**
 * UVWeaponSwapWidget
 *
 * Short-lived overlay shown whenever the player swaps their equipped weapon.
 * Displays the old weapon icon fading into the new weapon icon over
 * WeaponSwapWidgetFadeSeconds (1.5 seconds).
 *
 * Usage:
 *   1. Blueprint calls ShowWeaponSwap(OldWeaponID, NewWeaponID).
 *   2. OnWeaponSwapShown fires — Blueprint resolves weapon icons via VDataRegistry
 *      and begins the cross-fade animation.
 *   3. NativeTick increments FadeElapsed.
 *   4. Blueprint reads GetFadeProgress() each tick to drive the opacity curves.
 *   5. At WeaponSwapWidgetFadeSeconds, OnWeaponSwapFadeComplete fires.
 *      Blueprint plays the final frame and calls RemoveFromParent().
 *
 * ShowWeaponSwap() can be called a second time before the first fade completes.
 * In that case FadeElapsed resets and OnWeaponSwapShown fires again with the
 * new weapon IDs — the cross-fade restarts from the beginning.
 *
 * NativeTick is disabled at rest (bIsShowing guard → zero overhead).
 *
 * Phase 71 — Hotbar & Control Layout
 */
UCLASS(Abstract)
class VGAME_API UVWeaponSwapWidget : public UUserWidget
{
    GENERATED_BODY()

protected:

    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

public:

    // ── Trigger ───────────────────────────────────────────────────────────────

    /**
     * Begin the weapon swap overlay.
     * If a previous fade is still in progress, it is interrupted and restarted
     * with the new weapon IDs (FadeElapsed resets to 0).
     *
     * Fires OnWeaponSwapShown(OldWeaponID, NewWeaponID) and enables Tick.
     *
     * @param OldWeaponID — FName key of the weapon the player is swapping FROM.
     * @param NewWeaponID — FName key of the weapon the player is swapping TO.
     */
    UFUNCTION(BlueprintCallable, Category = "Weapon Swap")
    void ShowWeaponSwap(FName OldWeaponID, FName NewWeaponID);

    // ── Queries ───────────────────────────────────────────────────────────────

    /**
     * Returns the normalised fade progress from 0.0 (just shown) to 1.0 (done).
     * Blueprint drives the opacity cross-fade animation from this value each tick.
     * Returns 0.0 when the widget is not currently fading.
     */
    UFUNCTION(BlueprintPure, Category = "Weapon Swap")
    float GetFadeProgress() const;

    /**
     * Returns true while a weapon swap fade is in progress.
     * Blueprint can use this to decide whether to accept another swap request.
     */
    UFUNCTION(BlueprintPure, Category = "Weapon Swap")
    bool IsFading() const { return bIsShowing; }

    // ── Blueprint Events ──────────────────────────────────────────────────────

    /**
     * Fires when ShowWeaponSwap() is called.
     * Blueprint resolves both weapon icons via VDataRegistry and begins the
     * cross-fade animation. Use GetFadeProgress() on Tick to drive opacity.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Weapon Swap")
    void OnWeaponSwapShown(FName OldWeaponID, FName NewWeaponID);

    /**
     * Fires when the fade-out duration has elapsed.
     * Blueprint plays any final frame effects and calls RemoveFromParent().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Weapon Swap")
    void OnWeaponSwapFadeComplete();

private:

    /** True while the fade is active. Guards NativeTick to zero cost at rest. */
    bool bIsShowing = false;

    /** Seconds elapsed since ShowWeaponSwap() was called. */
    float FadeElapsed = 0.0f;

    /** Weapon ID the player is swapping from. Used by Blueprint to load the icon. */
    UPROPERTY()
    FName CachedOldWeaponID;

    /** Weapon ID the player is swapping to. */
    UPROPERTY()
    FName CachedNewWeaponID;
};
