#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VGameConstants.h"   // GuildQuestTimerWidgetZOrder, GuildQuestTimerWarnSeconds, etc.
#include "VGuildQuestTimerWidget.generated.h"

// Forward declarations — full includes in .cpp
class UVQuestManager;

/**
 * UVGuildQuestTimerWidget
 *
 * Countdown timer widget for guild commissions with real-time expiry limits.
 * Displayed as a fill bar + days/hours label inside VQuestJournalEntryWidget rows.
 *
 * LIFECYCLE
 * ──────────
 * 1. Blueprint creates this widget and calls InitTimer(QuestID, TotalLimitSeconds).
 * 2. C++ starts a repeating FTimerHandle at QuestExpiryCheckIntervalSeconds (360 s).
 *    Each tick computes time remaining and fires OnTimerTick(DaysRemaining, HoursRemaining, Pct).
 * 3. At warning thresholds (< GuildQuestTimerWarnSeconds / GuildQuestTimerCriticalSeconds):
 *    OnWarningThresholdCrossed(WarnSeconds) fires so Blueprint can show amber/red pulse.
 * 4. On expiry (≤ 0 remaining): VQuestManager::FailQuest is called, then OnQuestExpired.
 * 5. NativeDestruct always clears the FTimerHandle (TIMER_SAFETY_PATTERN).
 *
 * Widget Z-order: GuildQuestTimerWidgetZOrder (60, inside the quest journal).
 * Phase 84 — Quest Journal, Narrative Log
 * GDD reference: § 5.1 — Quest System
 */
UCLASS(Abstract)
class VGAME_API UVGuildQuestTimerWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initialize the timer and start the periodic expiry check.
     * Must be called immediately after creation (before AddChild).
     *
     * @param InQuestID          The quest this timer belongs to.
     * @param InTotalLimitSeconds Total time the player has to complete the quest
     *                           (in real-world seconds; 3600 = 1 in-game hour at normal settings).
     */
    UFUNCTION(BlueprintCallable, Category = "Guild Quest Timer")
    void InitTimer(FName InQuestID, float InTotalLimitSeconds);

    /**
     * Stop the timer and clean up without failing the quest.
     * Call this when the quest journal is closed mid-session so the timer
     * does not fire callbacks on a widget that is no longer visible.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild Quest Timer")
    void StopTimer();

    /** Returns the QuestID this timer was initialized with. */
    UFUNCTION(BlueprintPure, Category = "Guild Quest Timer")
    FName GetQuestID() const { return CachedQuestID; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired each tick (every QuestExpiryCheckIntervalSeconds = 360 s).
     * Blueprint updates the fill bar, days label, and hours label.
     *
     * @param DaysRemaining   Integer days remaining (floor).
     * @param HoursRemaining  Remaining hours after subtracting whole days (0–23).
     * @param TimeRemainingPct Fraction of total time remaining in [0, 1]. Blueprint drives fill bar.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Guild Quest Timer")
    void OnTimerTick(int32 DaysRemaining, int32 HoursRemaining, float TimeRemainingPct);

    /**
     * Fired when the remaining time crosses a warning threshold.
     * Blueprint changes the fill bar color from green → amber (Warn) or amber → red (Critical).
     *
     * @param ThresholdSeconds  The threshold that was just crossed
     *                          (GuildQuestTimerWarnSeconds=300 or GuildQuestTimerCriticalSeconds=60).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Guild Quest Timer")
    void OnWarningThresholdCrossed(float ThresholdSeconds);

    /**
     * Fired when the quest expires (remaining time ≤ 0).
     * Blueprint plays a red flash animation. VQuestManager has already failed the quest.
     *
     * @param QuestID  The quest that just expired.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Guild Quest Timer")
    void OnQuestExpired(FName QuestID);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Timer callback: fires every QuestExpiryCheckIntervalSeconds.
     * Computes remaining time, fires OnTimerTick, checks thresholds, and
     * calls VQuestManager to fail the quest if time has run out.
     */
    UFUNCTION()
    void TickExpiry();

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Repeating timer handle. Cleared in NativeDestruct (TIMER_SAFETY_PATTERN). */
    FTimerHandle ExpiryCheckTimerHandle;

    /** QuestID for VQuestManager calls on expiry. */
    FName CachedQuestID;

    /** Total time limit in real-world seconds, set by InitTimer(). */
    float TotalLimitSeconds = 0.f;

    /** GetWorld()->GetTimeSeconds() value at the moment InitTimer() was called. */
    float StartTimeSeconds = 0.f;

    /**
     * Tracks which warning thresholds have already fired so they do not repeat.
     * True once GuildQuestTimerWarnSeconds threshold has been crossed.
     */
    bool bWarnFired = false;

    /** True once GuildQuestTimerCriticalSeconds threshold has been crossed. */
    bool bCriticalFired = false;

    // Cached quest manager — used to fail the quest on expiry.
    UPROPERTY()
    TObjectPtr<UVQuestManager> CachedQuestMgr;
};
