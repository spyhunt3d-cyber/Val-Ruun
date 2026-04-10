#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTutorialData.h"
#include "VTutorialWidget.generated.h"


/**
 * UVTutorialWidget
 *
 * Pop-up toast displayed for Tier 1 (forced) and Tier 2 (contextual) tutorials.
 * This widget is NOT used for Tier 3 Tutorial Log entries — those are displayed
 * inside VTutorialLogWidget.
 *
 * DISPLAY MODES
 * ──────────────
 * Tier 1 (forced): Persistent until the player presses the dismiss button.
 *   The game does NOT pause — the tutorial describes the very action the
 *   player is being asked to perform, so they need input available.
 *
 * Tier 2 (contextual): Auto-dismisses after AutoDismissSeconds (default 5s)
 *   OR immediately when the player presses the dismiss button.
 *
 * WIDGET LIFECYCLE
 * ─────────────────
 * 1. VTutorialManager broadcasts OnTutorialTriggered(Data).
 * 2. Blueprint (BP_VTutorialWidget) receives the event and calls ShowTutorial(Data).
 * 3. C++ fires OnTutorialShown(Data, bIsAutoDissmiss) → Blueprint animates the card in.
 * 4a. Player presses dismiss → Blueprint calls Dismiss() → OnTutorialDismissed fires.
 * 4b. Timer fires (Tier 2 only) → C++ calls Dismiss() automatically.
 * 5. Blueprint animates the card out and calls RemoveFromParent() on completion.
 *
 * IMPORTANT — One tutorial at a time:
 * If ShowTutorial() is called while a tutorial is already showing, the new
 * tutorial is queued. The queue drains automatically when each tutorial is dismissed.
 * Queue maximum: TutorialQueueMaxSize (4). Excess entries are dropped with a log.
 *
 * GDD reference: § 16 — Firstaria Opening & Tutorial
 * Phase 62 — Tutorial System
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVTutorialWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show a tutorial entry. If another tutorial is currently showing, the new
     * entry is added to the pending queue and will auto-show when the current one
     * is dismissed. Safe to call multiple times in quick succession.
     *
     * @param TutorialData  The entry to display. Logged and ignored if null.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial")
    void ShowTutorial(UVTutorialData* TutorialData);

    /**
     * Dismiss the currently showing tutorial immediately.
     * If the queue is non-empty, the next entry is shown after a brief gap.
     * Called by the player's dismiss input binding (Blueprint) or by the
     * auto-dismiss timer (C++, Tier 2 entries only).
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial")
    void Dismiss();

    /**
     * Skip the auto-dismiss timer and hold the current Tier 2 hint indefinitely.
     * The player can call this to read the hint at their own pace.
     * The hint is then dismissed only by the explicit dismiss button.
     * No-op if current tier is Tier 1 (already held) or no tutorial is showing.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial")
    void HoldCurrentHint();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** True if a tutorial toast is currently visible on screen. */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    bool IsTutorialShowing() const { return bIsShowing; }

    /** Returns the currently showing tutorial data, or null if nothing is showing. */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    UVTutorialData* GetCurrentTutorial() const { return CurrentTutorial; }

    /**
     * Returns the title text for the currently showing tutorial.
     * Returns FText::GetEmpty() if nothing is showing.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    FText GetCurrentTitle() const;

    /**
     * Returns the body text for the currently showing tutorial.
     * Returns FText::GetEmpty() if nothing is showing.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    FText GetCurrentBodyText() const;

    /**
     * Returns true if the current entry should auto-dismiss.
     * True for Tier 2 entries unless HoldCurrentHint() has been called.
     * Always false for Tier 1 entries (forced, must be manually dismissed).
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    bool IsAutoDissmiss() const;

    /**
     * Returns the normalized timer progress [0.0 – 1.0] for the auto-dismiss
     * countdown. 1.0 = full duration remaining; 0.0 = about to dismiss.
     * Returns 0.0 if no tutorial is showing or auto-dismiss is paused.
     *
     * Blueprint can use this to drive a countdown progress bar.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    float GetAutoDismissProgress() const;

    /** Returns how many tutorials are waiting in the pending queue (not counting current). */
    UFUNCTION(BlueprintPure, Category = "Tutorial")
    int32 GetQueueCount() const { return PendingQueue.Num(); }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when a new tutorial entry begins showing.
     * Blueprint animates the toast card into view and populates text/icon widgets.
     *
     * @param TutorialData    The entry that is now showing.
     * @param bAutoDissmiss   True if the entry will auto-dismiss (Tier 2).
     *                        False if the player must press the dismiss button (Tier 1).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Tutorial")
    void OnTutorialShown(UVTutorialData* TutorialData, bool bAutoDissmiss);

    /**
     * Fired when the currently showing tutorial is dismissed (by player or timer).
     * Blueprint animates the toast card out of view.
     * After the animation, Blueprint should call RemoveFromParent() if QueueCount == 0,
     * or wait — the next ShowTutorial() call fires immediately after Dismiss().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Tutorial")
    void OnTutorialDismissed();


protected:

    // ─────────────────────────────────────────────────────────────────────
    // TICK — used for auto-dismiss countdown
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Ticks the auto-dismiss countdown for Tier 2 entries.
     * Tick is enabled via SetIsEnabled(true) in ShowTutorial() and disabled
     * via SetIsEnabled(false) in Dismiss(). The widget does NOT tick between
     * tutorial events to keep idle overhead zero.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The tutorial currently showing, or null if idle. */
    UPROPERTY()
    TObjectPtr<UVTutorialData> CurrentTutorial;

    /** Whether a tutorial is currently visible on screen. */
    bool bIsShowing = false;

    /** Whether the auto-dismiss timer is running (only meaningful for Tier 2). */
    bool bAutoDissmissActive = false;

    /** Elapsed seconds since the current Tier 2 tutorial started showing. */
    float AutoDismissElapsed = 0.0f;

    /**
     * Queue of tutorials that arrived while another was showing.
     * Max size: TutorialQueueMaxSize. Excess entries dropped with log.
     */
    UPROPERTY()
    TArray<TObjectPtr<UVTutorialData>> PendingQueue;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Internal show path. Pops the next entry from PendingQueue if needed.
     * Sets bIsShowing, starts the auto-dismiss timer if applicable,
     * and fires OnTutorialShown.
     *
     * @param Data  The entry to show. Must not be null.
     */
    void BeginShow(UVTutorialData* Data);

    /**
     * Internal dismiss path. Clears state, fires OnTutorialDismissed,
     * then dequeues the next pending tutorial if one exists.
     */
    void BeginDismiss();
};
