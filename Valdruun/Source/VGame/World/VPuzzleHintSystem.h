#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VGameConstants.h"  // PuzzleHint* constants
#include "VPuzzleHintSystem.generated.h"

// ─────────────────────────────────────────────────────────────────────────────
// Delegates (BEFORE UCLASS — UHT ordering requirement)
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fires when the elapsed time for a puzzle crosses a hint threshold and the
 * system is ready to offer a hint. Blueprint presents a non-intrusive prompt
 * ("Need a hint?") — the player must accept before hint text is delivered.
 *
 * @param PuzzleID   The puzzle that has a hint ready.
 * @param HintLevel  The hint tier available: 1, 2, or 3.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnPuzzleHintAvailable,
    FName, PuzzleID,
    int32, HintLevel);

/**
 * Fires when DeliverHint() is called after the player accepts the offer.
 * Blueprint displays the localized hint text in a tooltip or journal entry.
 *
 * @param PuzzleID   The puzzle the hint is for.
 * @param HintLevel  Which tier of hint was delivered: 1, 2, or 3.
 * @param HintText   The localized hint text.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnPuzzleHintDelivered,
    FName, PuzzleID,
    int32, HintLevel,
    FText, HintText);


/**
 * UVPuzzleHintSystem
 *
 * UGameInstanceSubsystem that tracks how long the player has been attempting
 * each puzzle zone and offers opt-in hints when configurable thresholds are reached.
 *
 * HINT GATING
 * ────────────
 * Hints are offered in tiers 1 → 2 → 3. Each tier only becomes available
 * after the previous tier has been shown (CheckThresholdsForPuzzle gates on
 * HintLevelsGiven). This prevents jumping straight to a full spoiler.
 *
 * DIFFICULTY GATING
 * ──────────────────
 * On Nullborn (Hard) difficulty, ShouldHint() returns false and no hints
 * are ever offered — the fairness design rule in the GDD.
 *
 * Woven Path (Easy):  L1=3 min,  L2=7 min,  L3=12 min
 * Unveiled (Normal):  L1=5 min,  L2=10 min, L3=15 min
 * Nullborn (Hard):    Never offered.
 *
 * TRANSIENCE
 * ───────────
 * Hint state is NOT saved. If the player loads a save inside a puzzle zone,
 * their hint timer resets. This is intentional — reloading a save should be
 * a fresh attempt, not a hint bypass.
 *
 * TICK EFFICIENCY
 * ────────────────
 * A single repeating FTimerHandle fires every PuzzleHintTickInterval (30 s).
 * The tick increments all active puzzle timers and checks thresholds.
 * 30-second precision is more than sufficient for 3–15 minute thresholds.
 *
 * Phase 85 — Puzzle Hint System
 * GDD reference: § 7 — Puzzles (opt-in hint design)
 */
UCLASS()
class VGAME_API UVPuzzleHintSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start tracking elapsed time for a puzzle zone.
     * Call when the protagonist enters the puzzle trigger volume.
     * If the puzzle is already being tracked (re-entered without solving),
     * this is idempotent — the existing timer continues unchanged.
     *
     * @param PuzzleID  The unique identifier for the puzzle zone.
     */
    UFUNCTION(BlueprintCallable, Category = "Puzzle Hints")
    void NotifyPuzzleEntered(FName PuzzleID);

    /**
     * Stop tracking elapsed time for a puzzle the player left without solving.
     * The elapsed time is discarded — if the player re-enters, timing restarts.
     *
     * @param PuzzleID  The puzzle zone the player exited.
     */
    UFUNCTION(BlueprintCallable, Category = "Puzzle Hints")
    void NotifyPuzzleExited(FName PuzzleID);

    /**
     * Mark a puzzle as solved and clear all hint state for it.
     * No hint delegates fire; Blueprint handles the solved visual.
     *
     * @param PuzzleID  The puzzle that was solved.
     */
    UFUNCTION(BlueprintCallable, Category = "Puzzle Hints")
    void NotifyPuzzleSolved(FName PuzzleID);

    /**
     * Deliver the next hint tier for a puzzle after the player accepts the offer.
     * Increments HintLevelsGiven and broadcasts OnPuzzleHintDelivered with the hint text.
     * No-op if no hint is pending or the puzzle is not active.
     *
     * @param PuzzleID  The puzzle to deliver the next hint for.
     */
    UFUNCTION(BlueprintCallable, Category = "Puzzle Hints")
    void DeliverHint(FName PuzzleID);

    /**
     * Returns the localized hint text for a puzzle at a specific level.
     * Pure query — no delegates fire and no state changes.
     * Useful for Blueprint to pre-load hint text before the player accepts.
     *
     * @param PuzzleID   The puzzle.
     * @param HintLevel  1, 2, or 3.
     * @return           Localized hint text, or a generic fallback for unknown puzzles.
     */
    UFUNCTION(BlueprintPure, Category = "Puzzle Hints")
    FText GetHintText(FName PuzzleID, int32 HintLevel) const;

    /**
     * Returns how many hint tiers have already been delivered for this puzzle.
     * 0 = no hints yet, 1–3 = that many tiers have been shown.
     *
     * @param PuzzleID  The puzzle to query.
     * @return          0–3. Returns 0 if the puzzle is not being tracked.
     */
    UFUNCTION(BlueprintPure, Category = "Puzzle Hints")
    int32 GetCurrentHintLevel(FName PuzzleID) const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Fires when a hint tier becomes available (player must accept to receive it). */
    UPROPERTY(BlueprintAssignable, Category = "Puzzle Hints")
    FVOnPuzzleHintAvailable OnPuzzleHintAvailable;

    /** Fires when the player accepts a hint and DeliverHint() delivers the text. */
    UPROPERTY(BlueprintAssignable, Category = "Puzzle Hints")
    FVOnPuzzleHintDelivered OnPuzzleHintDelivered;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Repeating timer callback fired every PuzzleHintTickInterval (30 s).
     * Increments each puzzle's elapsed time and checks whether any hint
     * threshold has been crossed.
     */
    UFUNCTION()
    void TickPuzzleTimers();

    /**
     * Check whether any hint threshold has been crossed for a puzzle given
     * the total elapsed seconds. Broadcasts OnPuzzleHintAvailable if a new
     * tier is unlocked.
     *
     * @param PuzzleID       The puzzle to check.
     * @param ElapsedSeconds Total seconds the player has been in this puzzle.
     */
    void CheckThresholdsForPuzzle(FName PuzzleID, float ElapsedSeconds);

    /**
     * Returns the threshold in seconds for a given hint level, taking
     * the current difficulty into account.
     * Returns FLT_MAX for Nullborn (never triggers).
     *
     * @param Level  1, 2, or 3.
     */
    float GetThresholdForLevel(int32 Level) const;

    /**
     * Returns false on Nullborn difficulty — hints are never offered.
     * All other difficulties return true.
     */
    bool ShouldHint() const;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Active puzzle timers. Key = PuzzleID, Value = elapsed seconds.
     * An entry is present only while the player is inside the puzzle zone.
     * TMap::FindRef returns 0.0f for absent keys — safe default.
     */
    TMap<FName, float> PuzzleTimers;

    /**
     * Hint tiers already delivered per puzzle.
     * Key = PuzzleID, Value = 0 (none), 1, 2, or 3.
     * TMap::FindRef returns 0 for absent keys.
     */
    TMap<FName, int32> HintLevelsGiven;

    /** Repeating 30-second tick handle. Cleared in Deinitialize(). */
    FTimerHandle TickTimerHandle;
};
