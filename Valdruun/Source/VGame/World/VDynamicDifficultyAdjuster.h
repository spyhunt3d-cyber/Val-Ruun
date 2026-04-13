#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VDynamicDifficultyAdjuster.generated.h"

/**
 * UVDynamicDifficultyAdjuster
 *
 * Invisible WovenPath difficulty cushion (Phase 81).
 *
 * WHY THIS EXISTS
 * ────────────────
 * WovenPath (Easy) is designed for players who want the story without
 * a mechanical barrier. After a configurable number of consecutive full-party
 * wipes in the same encounter, this system quietly reduces enemy ATK and
 * increases party HP so the player can proceed without being aware that
 * a hidden system is helping them. No UI is shown; no flag is set in saves.
 *
 * DESIGN PRINCIPLES
 * ──────────────────
 * • Invisible — no toast, no log-level message the player can see.
 * • WovenPath only — Unveiled and Nullborn are never touched.
 * • Temporary — adjustments reset after the encounter is cleared or the
 *   player changes difficulty via the inn.
 * • Bounded — reductions are capped so combat remains meaningful
 *   (DDAEnemyATKReductionMax, DDAPartyHPBonusMax).
 * • Counter-reset on success — winning an encounter resets the death counter
 *   so the next encounter starts fresh.
 *
 * BLUEPRINT INTEGRATION
 * ──────────────────────
 * Blueprint battle manager must call:
 *   NotifyPartyWipe()       — every time a full-party wipe happens.
 *   NotifyCombatVictory()   — every time the party wins a combat.
 *   NotifyCombatStarted()   — resets per-encounter wipe counter (optional;
 *                              NotifyPartyWipe auto-increments from 0).
 *
 * Call GetCurrentEnemyATKMultiplier() and GetCurrentPartyHPMultiplier()
 * inside VDamageCalculator and VValdruunPlayerController HP calculations
 * ONLY when OnDDA_Active flag is raised. Both return 1.0 when DDA is inactive.
 *
 * GDD reference: Phase 81
 */
UCLASS()
class VGAME_API UVDynamicDifficultyAdjuster : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    // ─────────────────────────────────────────────────────────────────────
    // COMBAT EVENT NOTIFICATIONS — call from Blueprint battle manager
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call when the full party is wiped in the current encounter.
     * Increments the consecutive-wipe counter and evaluates whether
     * DDA adjustments should activate or deepen.
     */
    UFUNCTION(BlueprintCallable, Category = "Dynamic Difficulty")
    void NotifyPartyWipe();

    /**
     * Call when the party wins a combat encounter.
     * Resets the consecutive-wipe counter and clears any active DDA state.
     * Active multipliers return to 1.0 for the next encounter.
     */
    UFUNCTION(BlueprintCallable, Category = "Dynamic Difficulty")
    void NotifyCombatVictory();

    /**
     * Optional: call at the start of a new encounter to reset the wipe counter.
     * If not called, the counter persists from the previous encounter —
     * correct behaviour for respawn-at-last-checkpoint retries.
     */
    UFUNCTION(BlueprintCallable, Category = "Dynamic Difficulty")
    void NotifyCombatStarted();

    // ─────────────────────────────────────────────────────────────────────
    // MULTIPLIER QUERIES — call from damage and HP calculation paths
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Enemy ATK multiplier for the current encounter.
     * Returns a value in [DDAEnemyATKReductionMax, 1.0] — never above 1.0.
     * Returns 1.0 when DDA is inactive or on any difficulty other than WovenPath.
     */
    UFUNCTION(BlueprintPure, Category = "Dynamic Difficulty")
    float GetCurrentEnemyATKMultiplier() const;

    /**
     * Party HP multiplier applied on top of the base WovenPath bonus.
     * Returns a value in [1.0, DDAPartyHPBonusMax].
     * Returns 1.0 when DDA is inactive.
     */
    UFUNCTION(BlueprintPure, Category = "Dynamic Difficulty")
    float GetCurrentPartyHPMultiplier() const;

    /**
     * True when DDA adjustments are currently active (at least one wipe tier
     * has been reached). Blueprint can use this to gate multiplier queries —
     * avoids unnecessary subsystem calls when DDA is off.
     */
    UFUNCTION(BlueprintPure, Category = "Dynamic Difficulty")
    bool IsDDAActive() const { return bDDAActive; }

    /**
     * Current consecutive wipe count for this encounter.
     * Exposed for debug tooling and analytics; not used in gameplay logic.
     */
    UFUNCTION(BlueprintPure, Category = "Dynamic Difficulty")
    int32 GetConsecutiveWipeCount() const { return ConsecutiveWipeCount; }

private:

    /** Whether any DDA tier is currently active. */
    bool bDDAActive = false;

    /** Number of full-party wipes in the current encounter without a victory. */
    int32 ConsecutiveWipeCount = 0;

    /** Current enemy ATK multiplier [DDAEnemyATKReductionMax, 1.0]. */
    float CurrentEnemyATKMultiplier = 1.0f;

    /** Current party HP multiplier [1.0, DDAPartyHPBonusMax]. */
    float CurrentPartyHPMultiplier = 1.0f;

    /**
     * Recalculate both multipliers based on ConsecutiveWipeCount.
     * Each wipe tier reduces enemy ATK and increases party HP by a fixed step,
     * clamped to the configured maximums.
     */
    void RecalculateMultipliers();

    /**
     * Returns true when the current difficulty is WovenPath.
     * All other difficulties disable DDA entirely.
     */
    bool IsWovenPathDifficulty() const;
};
