#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"   // FVCharacterStats
#include "VStatRecalculationSystem.generated.h"

// Forward declarations — full headers in the .cpp.
class AVBaseCharacter;


/**
 * UVStatRecalculationSystem
 *
 * A GameInstanceSubsystem that performs the full stat recalculation pipeline
 * for any character whenever their modifiers change.
 *
 * WHEN TO CALL RecalculateAll()
 * ──────────────────────────────
 *   - Level up (VBaseCharacter::LevelUp or VExperienceManager fires this)
 *   - Equip or unequip any item (UVEquipmentComponent calls this automatically)
 *   - Buff added or removed (UVBuffStackManager calls this — Phase 58 hookup stub)
 *   - Difficulty changed (UVDifficultySubsystem calls this — Phase 58 hookup stub)
 *   - Half-race secondary passive activates at Level 15 (VHalfRaceComponent stub)
 *
 * PIPELINE ORDER (must not change — order matters)
 * ─────────────────────────────────────────────────
 *   1. Start from the character's BASE stats (class growth table at current level).
 *      BaseStats are the raw "naked" numbers — never modified in-place here.
 *   2. Apply equipment bonuses (UVEquipmentComponent::GetAggregateStatBonuses).
 *      Phase 58: only weapon ATKBonus is live. Armor/Accessory bonuses are 0.
 *   3. Apply active buff/debuff modifiers (UVBuffStackManager::GetTotalStatModifier
 *      and GetTotalFlatBonus — multiplicative then flat, per stat).
 *   4. Apply half-race racial modifiers (UVHalfRaceComponent::ApplyRacialModifiers).
 *      Only present on VProtagonist — cast-guarded so companions are unaffected.
 *   5. Apply difficulty party HP multiplier (UVDifficultySubsystem::GetPartyHPMultiplier).
 *      Scales MaxHP only — not ATK, DEF, SPD, etc.
 *
 * RESULT STORAGE
 * ──────────────
 * RecalculateAll() DOES NOT write back to BaseStats (those are the raw numbers).
 * Instead it returns a FVCharacterStats with the final live values and the caller
 * or subscriber decides what to do with it. In the current Phase 58 implementation,
 * the result is broadcast via OnStatsRecalculated. GetStatWithModifiers() on
 * VBaseCharacter is the authoritative live-stats path — Phase 58 does not replace
 * that. RecalculateAll() is the bulk "rebuild and cache" path triggered by state
 * changes, whereas GetStatWithModifiers() is the per-frame read path.
 *
 * HOOKUP STUBS (Phase 59)
 * ────────────────────────
 * - VBuffStackManager should call RecalculateAll() in its ApplyBuff() and TickBuffs().
 * - VDifficultySubsystem should call RecalculateAll() for all active party members
 *   in its SetDifficulty() implementation.
 * - VHalfRaceComponent::ActivateSecondaryPassive() should call RecalculateAll().
 * These hookups are noted in each system's IMPORTANT comments.
 *
 * GDD reference: § 5 — Stats and Progression
 * Phase 58 — Equipment System
 */
UCLASS()
class VGAME_API UVStatRecalculationSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // PRIMARY ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Run the full stat recalculation pipeline for one character and return
     * the final live stats.
     *
     * The pipeline (in order):
     *   1. Base stats from class growth table at current level
     *   2. Equipment ATK bonuses (weapon slots)
     *   3. Buff/debuff multipliers and flat bonuses (VBuffStackManager)
     *   4. Half-race racial modifiers (VHalfRaceComponent — protagonist only)
     *   5. Difficulty MaxHP scaling (VDifficultySubsystem)
     *
     * Broadcasts OnStatsRecalculated after the pipeline completes.
     * Logs a warning if Character is null — returns an empty FVCharacterStats.
     *
     * @param Character  The character to recalculate stats for. Must not be null.
     * @return           The fully-modified stat struct for this frame.
     */
    UFUNCTION(BlueprintCallable, Category = "Stat Recalculation")
    FVCharacterStats RecalculateAll(AVBaseCharacter* Character);

    /**
     * Convenience alias for RecalculateAll().
     * Called by UVEquipmentComponent after any equip/unequip to make call
     * sites more readable ("recalculate because equipment changed").
     *
     * @param Character  The character to recalculate. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Stat Recalculation")
    FVCharacterStats RecalculateAfterEquipChange(AVBaseCharacter* Character);

    /**
     * Recalculate only the difficulty HP scaling for one character.
     * Cheaper than the full pipeline — use when only difficulty changed
     * and no other modifiers are different.
     *
     * Applies GetPartyHPMultiplier() to the character's current MaxHP only.
     * Does NOT touch ATK, DEF, SPD, MAG, or RES.
     * Broadcasts OnStatsRecalculated after the change.
     *
     * @param Character  The character to update. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Stat Recalculation")
    void RecalculateDifficulty(AVBaseCharacter* Character);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast after every RecalculateAll() or RecalculateDifficulty() call.
     * VEquipmentWidget and the character stat sheet listen to this to refresh
     * their displayed values without polling every frame.
     *
     * @param Character     The character whose stats were recalculated.
     * @param FinalStats    The finished stat struct from the pipeline.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStatsRecalculated,
        AVBaseCharacter*, Character,
        FVCharacterStats, FinalStats);

    UPROPERTY(BlueprintAssignable, Category = "Stat Recalculation")
    FOnStatsRecalculated OnStatsRecalculated;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PIPELINE STAGES
    // (These are all private — callers only use RecalculateAll)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Stage 1: Get the base stats for this character at their current level.
     * Uses Character->BaseStats directly (set by VExperienceManager/LevelUp).
     * Does NOT call GetStatWithModifiers() — we start from raw base stats here.
     *
     * @param Character  The character to read.
     * @return           A copy of BaseStats as the starting point.
     */
    FVCharacterStats Stage_GetBaseStats(AVBaseCharacter* Character) const;

    /**
     * Stage 2: Apply equipment stat bonuses to the working stat copy.
     * Reads UVEquipmentComponent::GetAggregateStatBonuses() if the component exists.
     * Phase 58: only ATKBonus is live.
     *
     * @param Character     The character to read the equipment component from.
     * @param InOutStats    Working stats struct — modified in place.
     */
    void Stage_ApplyEquipmentBonuses(AVBaseCharacter* Character,
                                     FVCharacterStats& InOutStats) const;

    /**
     * Stage 3: Apply buff and debuff modifiers from VBuffStackManager.
     * For each of ATK, DEF, SPD, MAG, RES:
     *   Stat *= (1.0 + GetTotalStatModifier(Stat))  // multiplicative pass
     *   Stat += GetTotalFlatBonus(Stat)              // additive flat bonus
     *
     * @param Character     The character to read the buff manager from.
     * @param InOutStats    Working stats struct — modified in place.
     */
    void Stage_ApplyBuffModifiers(AVBaseCharacter* Character,
                                  FVCharacterStats& InOutStats) const;

    /**
     * Stage 4: Apply racial stat modifiers from VHalfRaceComponent.
     * Only present on VProtagonist. The Cast<> guard makes this a no-op
     * for companions and enemies without the component.
     *
     * @param Character     The character to check for a VHalfRaceComponent.
     * @param InOutStats    Working stats struct — modified in place.
     */
    void Stage_ApplyRacialModifiers(AVBaseCharacter* Character,
                                    FVCharacterStats& InOutStats) const;

    /**
     * Stage 5: Apply the difficulty HP multiplier to MaxHP.
     * Gets the party HP multiplier from UVDifficultySubsystem.
     * Easy = 1.30, Normal = 1.00, Hard = 0.80 (VGameConstants.h).
     * Only MaxHP is scaled — all other stats are difficulty-independent for players.
     * Enemies are not run through this pipeline; enemy scaling is on VEnemyCharacter.
     *
     * @param Character     Used to reach GetGameInstance() → VDifficultySubsystem.
     * @param InOutStats    Working stats struct — MaxHP modified in place.
     */
    void Stage_ApplyDifficultyHP(AVBaseCharacter* Character,
                                 FVCharacterStats& InOutStats) const;
};
