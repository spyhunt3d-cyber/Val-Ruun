#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VBuffData.h"             // FVBuffData, EVStatType
#include "VBuffStackManager.generated.h"

// Forward declaration — full header in the .cpp.
// VBuffStackManager lives ON VBaseCharacter but only needs the pointer type here.
class AVBaseCharacter;


/**
 * UVBuffStackManager
 *
 * Actor component that tracks, stacks, ticks, and removes all stat-modifying
 * buffs and debuffs on one character. Attach to every AVBaseCharacter
 * (protagonist, companions, and enemies).
 *
 * WHAT THIS SYSTEM DOES
 * ──────────────────────
 * • Stores a TArray<FVBuffData> of every currently active buff and debuff.
 * • ApplyBuff(): adds a new buff entry or refreshes an existing same-source entry.
 *   Enforces stack caps: MaxBuffStacks (5) for buffs, MaxDebuffStacks (3) for debuffs.
 * • TickBuffs(): called at the START of the owner's turn.
 *   Decrements DurationTurns on timed entries; removes those that reach 0.
 *   Permanent entries (DurationTurns == 0) are not ticked.
 * • GetTotalStatModifier(EVStatType): returns the sum of all multiplicative
 *   modifiers for one stat. Called by AVBaseCharacter::GetStatWithModifiers().
 * • GetTotalFlatBonus(EVStatType): returns the sum of all flat (additive) bonuses.
 * • InvertAllBuffs(): Elareth Archon Phase 3 — flips every positive buff to its
 *   negative counterpart (bIsDebuff = true, Modifier = -Modifier). Duration unchanged.
 *
 * FRENZY SPECIAL CASE
 * ─────────────────────
 * Frenzy is a paired buff: ATK +50% (positive) and DEF -30% (negative).
 * These are stored as two entries ("Frenzy_ATK" and "Frenzy_DEF") but are
 * applied and removed together as a single logical unit:
 *   ApplyFrenzyBuff() — adds or refreshes both entries simultaneously.
 *   RemoveFrenzyBuff() — removes both entries simultaneously.
 * Do NOT call ApplyBuff() directly for Frenzy; use ApplyFrenzyBuff() instead.
 *
 * RELATION TO VSTATUSEFFECTMANAGER
 * ──────────────────────────────────
 * VStatusEffectManager: negative timed effects that alter behavior (Bleed, Stun,
 *   Frozen, Frenzy behavior flag, etc.) — these are "status effects".
 * VBuffStackManager:    stat-modifying entries (ATK buffs, DEF debuffs, etc.)
 *   — these are "buff/debuff modifiers". Frenzy's stat modifiers live here;
 *   Frenzy's behavior flag lives in VStatusEffectManager.
 *
 * HOW GetStatWithModifiers USES THIS
 * ────────────────────────────────────
 * AVBaseCharacter::GetStatWithModifiers() calls:
 *   float MultMod  = BuffStackManager->GetTotalStatModifier(EVStatType::ATK);
 *   float FlatMod  = BuffStackManager->GetTotalFlatBonus(EVStatType::ATK);
 *   Modified.ATK  *= (1.0f + MultMod);
 *   Modified.ATK  += FlatMod;
 * (Repeated for each stat.)
 *
 * GDD reference: § 5 — Buff/Debuff System
 * Constants:     VGameConstants.h (MaxBuffStacks, MaxDebuffStacks, FrenzyATKBonus,
 *                FrenzyDEFPenalty)
 * Phase 51 — Party Buff Stack Manager
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VGAME_API UVBuffStackManager : public UActorComponent
{
    GENERATED_BODY()

public:

    UVBuffStackManager();

protected:

    /** Caches the owner pointer and validates it is a VBaseCharacter. */
    virtual void BeginPlay() override;

public:

    // ─────────────────────────────────────────────────────────────────────
    // ACTIVE BUFFS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All currently active buff and debuff entries on this character.
     * Read-only from outside — modify only through Apply / Remove / Invert functions.
     * One entry per source-stack; multiple entries with the same BuffID can exist
     * if they were applied from different sources (each entry is one stack).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buffs")
    TArray<FVBuffData> ActiveBuffs;


    // ─────────────────────────────────────────────────────────────────────
    // APPLYING BUFFS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply a buff or debuff to this character.
     *
     * Stacking behavior:
     *   • Same BuffID + same Source: refresh DurationTurns to InBuff.DurationTurns.
     *     No new stack is added — the existing entry is simply updated.
     *   • Same BuffID + different Source: add a new stack entry.
     *     - Regular buffs (bIsDebuff == false): capped at MaxBuffStacks (5).
     *     - Debuffs (bIsDebuff == true):        capped at MaxDebuffStacks (3).
     *     - If at cap: logs a warning and does nothing.
     *
     * Do NOT call this for Frenzy — use ApplyFrenzyBuff() to correctly add
     * the paired ATK buff + DEF debuff as a single logical unit.
     *
     * @param InBuff  The buff data to apply. BuffID must not be NAME_None.
     */
    UFUNCTION(BlueprintCallable, Category = "Buffs")
    void ApplyBuff(const FVBuffData& InBuff);

    /**
     * Apply the Frenzy paired buff (ATK +50%, DEF -30%) as one logical unit.
     *
     * Internally adds two entries:
     *   "Frenzy_ATK": AffectedStat=ATK, Modifier=+FrenzyATKBonus, bIsDebuff=false
     *   "Frenzy_DEF": AffectedStat=DEF, Modifier=-FrenzyDEFPenalty, bIsDebuff=true
     * Both with Source="Frenzy", bIsMultiplicative=true, DurationTurns=0 (permanent).
     *
     * If Frenzy is already active, both entries are refreshed (DurationTurns reset to 0).
     * Both entries are always cleared together by RemoveFrenzyBuff().
     *
     * Modifier values: ValdruunConstants::FrenzyATKBonus (0.50), FrenzyDEFPenalty (0.30).
     */
    UFUNCTION(BlueprintCallable, Category = "Buffs")
    void ApplyFrenzyBuff();

    /**
     * Remove the Frenzy paired buff (both "Frenzy_ATK" and "Frenzy_DEF" entries).
     * Called when NullriftStacks are cleared and Frenzy stacks deplete.
     *
     * No-op if Frenzy is not currently active (logs a warning to catch logic errors).
     */
    UFUNCTION(BlueprintCallable, Category = "Buffs")
    void RemoveFrenzyBuff();


    // ─────────────────────────────────────────────────────────────────────
    // REMOVING BUFFS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Remove ALL stacks of a buff type regardless of source.
     * Use for full-dispel effects that clear a named buff entirely
     * (e.g., Archon Null Wave clears all ATK buffs by ID).
     *
     * Logs a warning if no entry with this BuffID exists — helps catch
     * incorrect dispel calls during development.
     *
     * @param BuffID  The buff type to fully remove.
     */
    UFUNCTION(BlueprintCallable, Category = "Buffs")
    void RemoveAllStacksOf(FName BuffID);

    /**
     * Remove exactly one stack of a buff applied by a specific source.
     * Used when one particular skill's contribution expires or is selectively dispelled.
     *
     * If no entry matches both BuffID AND Source: logs a warning, does nothing.
     * If multiple entries from the same source exist (unusual): removes the first one.
     *
     * @param BuffID  The buff type to reduce.
     * @param Source  The source whose stack to remove.
     */
    UFUNCTION(BlueprintCallable, Category = "Buffs")
    void RemoveStackBySource(FName BuffID, FName Source);

    /**
     * Remove ALL active buffs and debuffs from this character.
     * Used by full-cleanse effects (e.g., Clearstone+ item) and on battle end.
     *
     * Does NOT affect VStatusEffectManager — status effects like Bleed, Frenzy behavior,
     * or Stagger are separate and must be cleared through VStatusEffectManager.
     */
    UFUNCTION(BlueprintCallable, Category = "Buffs")
    void ClearAllBuffs();


    // ─────────────────────────────────────────────────────────────────────
    // ARCHON PHASE 3 — INVERSION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Elareth Archon Phase 3 special: flip every positive buff into its negative counterpart.
     *
     * Iterates ActiveBuffs. For each entry where bIsDebuff == false:
     *   • bIsDebuff = true        (marks it debuff for UI and stack cap logic)
     *   • Modifier  = -Modifier   (inverts the direction: +0.25 becomes -0.25)
     *   • DurationTurns unchanged (this is not a new application — the clock keeps running)
     *
     * After this call, GetTotalStatModifier() returns negative values for every stat
     * that previously had positive buffs. The protagonist's team suffers on all axes.
     *
     * Does nothing if there are no positive buffs currently active (safe to call).
     * Called by Elareth's boss AI when it transitions into Phase 3.
     */
    UFUNCTION(BlueprintCallable, Category = "Buffs")
    void InvertAllBuffs();


    // ─────────────────────────────────────────────────────────────────────
    // TURN TICKING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Decrement DurationTurns on all timed buff entries and remove expired ones.
     * Must be called at the START of the owner's turn by VCombatComponent::BeginTurn().
     *
     * Processing:
     *   • Entries with DurationTurns > 0: decremented by 1. If it reaches 0: removed.
     *   • Entries with DurationTurns == 0: SKIPPED — these are permanent until
     *     explicitly cleared (Frenzy, racial bonuses, etc.).
     *
     * Iterates in reverse so entries can be safely removed mid-loop.
     */
    UFUNCTION(BlueprintCallable, Category = "Buffs")
    void TickBuffs();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the summed multiplicative modifier for the given stat.
     *
     * Iterates ActiveBuffs and sums the Modifier field for every entry whose:
     *   • AffectedStat == StatType, OR
     *   • AffectedStat == EVStatType::All
     *   AND bIsMultiplicative == true.
     *
     * Return value is the TOTAL FRACTION added to 1.0 before multiplying:
     *   EffectiveStat = BaseStat * (1.0f + GetTotalStatModifier(Stat))
     *
     * Example: two +25% ATK buffs → returns 0.50 → ATK *= 1.50.
     * Example: one -20% DEF debuff → returns -0.20 → DEF *= 0.80.
     *
     * Returns 0.0 if no matching entries are active (no change to the stat).
     *
     * @param StatType  The stat to sum multiplicative modifiers for.
     * @return          Combined fractional modifier. Apply as Stat *= (1.0f + result).
     */
    UFUNCTION(BlueprintPure, Category = "Buffs")
    float GetTotalStatModifier(EVStatType StatType) const;

    /**
     * Returns the summed flat (additive) bonus for the given stat.
     *
     * Iterates ActiveBuffs and sums the Modifier field for every entry whose:
     *   • AffectedStat == StatType, OR
     *   • AffectedStat == EVStatType::All
     *   AND bIsMultiplicative == false.
     *
     * Applied AFTER the multiplicative modifier:
     *   EffectiveStat = BaseStat * (1.0f + GetTotalStatModifier(Stat)) + GetTotalFlatBonus(Stat)
     *
     * Returns 0.0 if no flat modifiers are active for this stat.
     *
     * @param StatType  The stat to sum flat bonuses for.
     * @return          Combined flat bonus. Apply as Stat += result (after multiplier).
     */
    UFUNCTION(BlueprintPure, Category = "Buffs")
    float GetTotalFlatBonus(EVStatType StatType) const;

    /**
     * Returns true if the Frenzy paired buff is currently active.
     * Checks for the presence of a "Frenzy_ATK" entry in ActiveBuffs.
     * Use this before calling RemoveFrenzyBuff() to avoid unnecessary log warnings.
     */
    UFUNCTION(BlueprintPure, Category = "Buffs")
    bool IsFrenzyBuffActive() const;

    /**
     * Returns the total number of active stacks for a given buff type.
     * One stack = one FVBuffData entry with matching BuffID (any source).
     * Returns 0 if no entries with that BuffID are currently active.
     *
     * @param BuffID  The buff type to count stacks for.
     * @return        Number of active stacks (0 if none).
     */
    UFUNCTION(BlueprintPure, Category = "Buffs")
    int32 GetStackCount(FName BuffID) const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached pointer to the owning character.
     * Set in BeginPlay(). Used for log output and any HP-dependent queries.
     * TWeakObjectPtr prevents us from holding a strong reference that would
     * block garbage collection if the character is destroyed.
     */
    UPROPERTY()
    TWeakObjectPtr<AVBaseCharacter> OwnerCharacter;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Find the index of the first entry in ActiveBuffs that matches both
     * the given BuffID AND the given Source.
     *
     * Returns INDEX_NONE if no matching entry is found.
     * Used by ApplyBuff() to locate an existing same-source entry for refreshing.
     *
     * @param BuffID  The buff type to search for.
     * @param Source  The source to match.
     * @return        Index in ActiveBuffs, or INDEX_NONE.
     */
    int32 FindBuffIndexByIDAndSource(FName BuffID, FName Source) const;

    /**
     * Returns true if the given buff entry's AffectedStat matches the query stat.
     * Also returns true if the entry's AffectedStat is EVStatType::All,
     * because an All-entry contributes to every stat.
     *
     * Used by GetTotalStatModifier() and GetTotalFlatBonus() to filter entries.
     *
     * @param BuffEntry  The buff data entry to check.
     * @param QueryStat  The stat being queried.
     * @return           True if the entry contributes to this stat.
     */
    static bool StatMatches(const FVBuffData& BuffEntry, EVStatType QueryStat);

    /**
     * Trigger a full stat recalculation via VStatRecalculationSystem.
     * Called after any change to ActiveBuffs (apply or expire) so stat panels
     * and GetStatWithModifiers() callers see an up-to-date value immediately.
     *
     * Phase 98 hookup — no-op if OwnerCharacter is invalid or subsystem not found.
     */
    void TriggerStatRecalculation();
};
