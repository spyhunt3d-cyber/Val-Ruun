#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VAchievementData.h"
#include "VAchievementWidget.generated.h"


// =============================================================================
// DELEGATES
// =============================================================================

/** Fired when the popup has finished its dismiss animation and is ready to be removed. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAchievementPopupDismissed);


/**
 * UVAchievementWidget
 *
 * The achievement unlock notification popup.
 *
 * LIFECYCLE
 * ──────────
 * 1. VAchievementManager creates this widget and calls AddToViewport(ZOrder=20).
 * 2. VAchievementManager calls InitializeForAchievement(AchievementData).
 * 3. The widget fires OnAchievementDataReady (BlueprintImplementableEvent).
 *    Blueprint plays the slide-in / Dramatic / Secret animation based on
 *    AchievementData->UnlockAnimationType.
 * 4. NativeTick counts down DismissCountdown (AchievementNotificationDisplaySeconds = 4s).
 *    Countdown is paused while bPauseCountdown is true (e.g. Blueprint sets this
 *    during the Secret dissolve reveal animation so the player sees the full reveal).
 * 5. When the countdown reaches 0, StartDismiss() fires OnDismissRequested
 *    (BlueprintImplementableEvent). Blueprint plays the slide-out animation.
 * 6. Blueprint calls NotifyDismissComplete() when the slide-out finishes.
 *    This broadcasts OnPopupDismissed and calls VAchievementManager::NotifyPopupDismissed.
 *
 * SECRET ACHIEVEMENTS
 * ────────────────────
 * When bIsSecret is true, the popup shows "???" first, then dissolves to the real name.
 * Blueprint should:
 *   - Set bPauseCountdown = true before starting the dissolve sequence
 *   - Set bPauseCountdown = false after the dissolve completes
 *
 * DISPLAY NAME RULE
 * ──────────────────
 * GetDisplayName() returns "???" if bIsSecret && !bRevealComplete,
 * the real DisplayName once bRevealComplete is true.
 * Blueprint calls SetRevealComplete() after the dissolve animation.
 *
 * GDD reference:   § 23 — Achievement System
 * Phase:           21 (Achievement System) / Patch E (Visual Fields)
 */
UCLASS(Abstract)
class VALDRUUN_API UVAchievementWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by VAchievementManager immediately after AddToViewport.
     * Caches the achievement data and fires OnAchievementDataReady.
     * Blueprint then drives the slide-in animation and icon display.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievement Widget")
    void InitializeForAchievement(UVAchievementData* InAchievementData);


    // ─────────────────────────────────────────────────────────────────────
    // DISMISS CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Pauses or resumes the auto-dismiss countdown.
     * Set to true during animated sequences (Secret dissolve) so the timer
     * does not cut them short. Blueprint is responsible for toggling this.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Achievement Widget")
    bool bPauseCountdown = false;

    /**
     * Marks that the secret dissolve reveal has completed.
     * After this point GetDisplayName() returns the real name.
     * Called by Blueprint after the dissolve animation finishes.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievement Widget")
    void SetRevealComplete();

    /**
     * Forces an immediate dismiss, bypassing the countdown.
     * Called by VAchievementManager if the entire queue is force-cleared
     * (e.g. on a hard game-over or quit). Blueprint plays the dismiss animation.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievement Widget")
    void ForceDismiss();

    /**
     * Called by Blueprint when the slide-out dismiss animation is fully complete.
     * Broadcasts OnPopupDismissed and calls VAchievementManager::NotifyPopupDismissed.
     * After this, VAchievementManager will call RemoveFromParent on this widget.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievement Widget")
    void NotifyDismissComplete();


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY DATA ACCESSORS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the achievement's display name.
     * Secret achievements return "???" until SetRevealComplete() is called.
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Achievement Widget")
    FText GetDisplayName() const;

    /**
     * Returns the achievement's description.
     * Secret achievements return an empty FText until SetRevealComplete() is called.
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Achievement Widget")
    FText GetDisplayDescription() const;

    /**
     * Returns the category badge icon for this achievement.
     * Checks AchievementData->CategoryIcon first; falls back to the matching
     * UVAchievementCategoryData::CategoryIcon via VAchievementManager.
     * Returns null if neither is set — Blueprint should handle the null case gracefully.
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Achievement Widget")
    UTexture2D* GetCategoryIcon() const;

    /**
     * Returns the cached achievement DataAsset. Null until InitializeForAchievement is called.
     * Blueprint reads this for icon, color, animation type, and rarity.
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Achievement Widget")
    UVAchievementData* GetAchievementData() const { return CachedAchievementData; }

    /**
     * Returns what fraction of the auto-dismiss countdown has elapsed [0.0–1.0].
     * 0.0 = just started, 1.0 = about to dismiss.
     * Used by Blueprint to drive a countdown progress bar if desired.
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Achievement Widget")
    float GetDismissProgress() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired after InitializeForAchievement. Blueprint should:
     *   - Set icon textures
     *   - Set notification popup color (AchievementData->NotificationColor)
     *   - Play the correct slide-in animation based on UnlockAnimationType
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Achievement Widget")
    void OnAchievementDataReady(UVAchievementData* AchievementData);

    /**
     * Fired when the countdown reaches 0 (or ForceDismiss is called).
     * Blueprint should play the slide-out animation, then call NotifyDismissComplete.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Achievement Widget")
    void OnDismissRequested();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after NotifyDismissComplete — the popup is fully done.
     * VAchievementManager binds to this to call RemoveFromParent and process the queue.
     */
    UPROPERTY(BlueprintAssignable, Category = "Achievement Widget|Delegates")
    FOnAchievementPopupDismissed OnPopupDismissed;


protected:

    // ─────────────────────────────────────────────────────────────────────
    // WIDGET LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Resets countdown state when the widget is constructed.
     */
    virtual void NativeConstruct() override;

    /**
     * Drives the auto-dismiss countdown while the widget is visible.
     * Respects bPauseCountdown. Calls StartDismiss when time runs out.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The achievement this popup is displaying. Set by InitializeForAchievement. */
    UPROPERTY()
    TObjectPtr<UVAchievementData> CachedAchievementData;

    /**
     * Seconds remaining before auto-dismiss fires.
     * Initialised to AchievementNotificationDisplaySeconds (4.0s) in NativeConstruct.
     */
    float DismissCountdown = 0.0f;

    /** True after the secret dissolve reveal animation has completed. */
    bool bRevealComplete = false;

    /** True once the countdown has hit 0 to prevent multiple dismiss calls. */
    bool bDismissStarted = false;

    /** Triggers the dismiss sequence. Fires OnDismissRequested and sets bDismissStarted. */
    void StartDismiss();
};
