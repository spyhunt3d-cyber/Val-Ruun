#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VLoadingScreenWidget.generated.h"

// Forward declarations — full headers in .cpp
class UVKingdomDisplayData;


/**
 * UVLoadingScreenWidget
 *
 * Full-screen loading overlay shown whenever an async level or zone load
 * is in progress (chapter transitions, zone travel, game start).
 *
 * DISPLAY ELEMENTS
 * ─────────────────
 * - Valdruun logo (centered)
 * - Kingdom art piece for the destination zone (one illustration per kingdom)
 * - Loading progress bar (thin, bottom of screen)
 * - Rotating gameplay tip text (cycles every LoadingScreenTipIntervalSeconds)
 * - Kingdom name and zone name text
 *
 * TIMING CONTRACT
 * ────────────────
 * Minimum display time: LoadingScreenMinDisplaySeconds (1.5s).
 * The widget will NOT fade out until BOTH conditions are true:
 *   1. bLoadComplete == true (Blueprint called NotifyLoadComplete)
 *   2. bMinTimeElapsed == true (1.5s has passed since BeginLoad)
 *
 * This two-flag pattern prevents a screen flash on fast SSDs where the
 * level loads before the first frame of the loading screen has settled.
 *
 * HOW TO USE
 * ───────────
 * 1. Create widget + AddToViewport(LoadingScreenWidgetZOrder).
 * 2. Call BeginLoad(ZoneName, KingdomData) to start the timer and tip rotation.
 * 3. Begin async level streaming.
 * 4. When streaming finishes, call NotifyLoadComplete().
 * 5. Widget fires OnLoadReadyToClose when BOTH flags are true — Blueprint fades
 *    out and calls RemoveFromParent().
 *
 * GDD reference: § 7 — Zone Transitions
 * Phase 63 — Loading Screen & Credits
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVLoadingScreenWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called every frame while the widget is in the viewport.
     * Advances the minimum display timer and rotates tip text.
     * Tick is always active for this widget — it's only in the viewport during loads.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the loading screen sequence.
     * Starts the minimum display timer and begins tip rotation.
     * Call this immediately after AddToViewport, before starting level streaming.
     *
     * @param InZoneName      Display name of the destination zone.
     *                        Shown as the destination label on-screen.
     * @param InKingdomData   Kingdom display data for the destination.
     *                        Drives the background art, kingdom name, and accent color.
     *                        Pass null for zones with no kingdom (generic art shown).
     */
    UFUNCTION(BlueprintCallable, Category = "Loading Screen")
    void BeginLoad(FText InZoneName, UVKingdomDisplayData* InKingdomData);

    /**
     * Signal that the async level stream has completed.
     * If the minimum display time (1.5s) has already elapsed, this immediately
     * fires OnLoadReadyToClose so Blueprint can begin the fade-out.
     * If the minimum time has not elapsed, OnLoadReadyToClose fires as soon as
     * the timer expires — the load completion is remembered.
     *
     * Call this from the level streaming completion callback in Blueprint.
     */
    UFUNCTION(BlueprintCallable, Category = "Loading Screen")
    void NotifyLoadComplete();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current gameplay tip text.
     * Blueprint binds this to the tip text widget each tick so the rotation
     * is seamless. The tip changes every LoadingScreenTipIntervalSeconds.
     */
    UFUNCTION(BlueprintPure, Category = "Loading Screen")
    FText GetCurrentTip() const;

    /**
     * Returns the destination zone display name set by BeginLoad().
     * Blueprint shows this as the "heading to" label on the loading screen.
     */
    UFUNCTION(BlueprintPure, Category = "Loading Screen")
    FText GetDestinationZoneName() const { return CachedZoneName; }

    /**
     * Returns the kingdom display data set by BeginLoad().
     * Blueprint reads KingdomData->LoadingScreenArt, KingdomData->KingdomName,
     * and KingdomData->PrimaryColor to drive the art panel and accent color.
     * Returns null if no kingdom data was provided — Blueprint shows generic art.
     */
    UFUNCTION(BlueprintPure, Category = "Loading Screen")
    UVKingdomDisplayData* GetKingdomDisplayData() const { return CachedKingdomData; }

    /**
     * Returns a 0.0–1.0 value representing overall load progress for the thin
     * progress bar at the bottom of the screen.
     *
     * Progress is driven by elapsed time vs. the minimum display seconds:
     *   before load complete: time / LoadingScreenMinDisplaySeconds (capped at 0.9)
     *   after load complete + min time elapsed: 1.0
     *
     * This gives the bar a natural feel — it fills smoothly during the load
     * rather than jumping to 100% the instant streaming completes.
     */
    UFUNCTION(BlueprintPure, Category = "Loading Screen")
    float GetLoadProgressNormalized() const;

    /**
     * Returns true once both the load is complete AND the minimum display time
     * has elapsed. Blueprint polls this each tick to know when to begin fade-out.
     * Alternatively, bind to OnLoadReadyToClose for an event-driven approach.
     */
    UFUNCTION(BlueprintPure, Category = "Loading Screen")
    bool IsReadyToClose() const { return bLoadComplete && bMinTimeElapsed; }

    /**
     * Returns the current tip index (0-based) within the tip pool.
     * Blueprint can use this to animate a tip transition (e.g. fade out old,
     * fade in new) by detecting when this value changes between frames.
     */
    UFUNCTION(BlueprintPure, Category = "Loading Screen")
    int32 GetCurrentTipIndex() const { return ActiveTipIndex; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when both the load is complete AND the minimum display time has elapsed.
     * Blueprint begins the fade-out animation then calls RemoveFromParent().
     * This event fires exactly once per BeginLoad() call.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading Screen")
    void OnLoadReadyToClose();

    /**
     * Fires each time the active gameplay tip rotates to the next entry.
     * Blueprint can play a short fade-in animation on the tip text widget.
     *
     * @param NewTip  The new tip text now showing.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading Screen")
    void OnTipChanged(const FText& NewTip);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** True once NotifyLoadComplete() has been called. */
    bool bLoadComplete = false;

    /**
     * True once LoadingScreenMinDisplaySeconds have elapsed since BeginLoad().
     * Both bLoadComplete and bMinTimeElapsed must be true before OnLoadReadyToClose fires.
     */
    bool bMinTimeElapsed = false;

    /**
     * True if OnLoadReadyToClose has already been broadcast this session.
     * Guards against firing the event twice (e.g. if both flags become true
     * on the same tick).
     */
    bool bReadyEventFired = false;

    /** Time in seconds since BeginLoad() was called. Updated every tick. */
    float ElapsedTime = 0.0f;

    /**
     * Time since the last tip rotation (seconds).
     * Reset to 0 on each rotation. Tips cycle every LoadingScreenTipIntervalSeconds.
     */
    float TipTimer = 0.0f;

    /** Index into the tip pool of the currently displayed tip (0-based). */
    int32 ActiveTipIndex = 0;

    /** Cached zone name passed to BeginLoad(). */
    UPROPERTY()
    FText CachedZoneName;

    /** Cached kingdom data passed to BeginLoad(). May be null for kingdom-less zones. */
    UPROPERTY()
    TObjectPtr<UVKingdomDisplayData> CachedKingdomData = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // GAMEPLAY TIPS POOL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The full set of gameplay tips shown in the loading screen.
     * Defined in .cpp as a static TArray so the strings live in one place.
     * Tips rotate in order (index 0 → 1 → 2 → ... → N → 0).
     * 15 tips ensures roughly one rotation per chapter-length load on slow drives.
     */
    static const TArray<FText>& GetTipPool();


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Advance to the next tip in the pool (wraps around).
     * Resets TipTimer and fires OnTipChanged with the new tip text.
     */
    void AdvanceTip();

    /**
     * Check whether both ready conditions are met and fire OnLoadReadyToClose
     * if so (guarded by bReadyEventFired to prevent double-fire).
     */
    void CheckReadyToClose();
};
