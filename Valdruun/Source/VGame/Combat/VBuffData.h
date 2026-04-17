#pragma once

#include "CoreMinimal.h"
#include "VBuffData.generated.h"


// =============================================================================
// STAT TARGET ENUM
// =============================================================================

/**
 * EVStatType
 *
 * Identifies which combat stat a buff or debuff modifies.
 * Used by FVBuffData::AffectedStat and UVBuffStackManager::GetTotalStatModifier().
 *
 * EVStatType::All means the modifier applies to every stat at once
 * (e.g., Primal Surge: +25% to ATK, DEF, SPD, MAG, RES simultaneously).
 * VBuffStackManager::GetTotalStatModifier() handles the All case by treating
 * every All-entry as contributing to every specific stat query.
 *
 * Note: This is distinct from EVBuffStatTarget (VTypes.h), which is used by
 * the Phase 50 skill effect system and does not include an "All" option.
 *
 * GDD reference: § 5 — Buff/Debuff System
 * Phase 51 — Party Buff Stack Manager
 */
UENUM(BlueprintType)
enum class EVStatType : uint8
{
    ATK  UMETA(DisplayName = "ATK"),   // Physical attack power
    DEF  UMETA(DisplayName = "DEF"),   // Physical defense
    SPD  UMETA(DisplayName = "SPD"),   // Speed (turn order)
    MAG  UMETA(DisplayName = "MAG"),   // Magic attack power
    RES  UMETA(DisplayName = "RES"),   // Magic / elemental resistance
    HP   UMETA(DisplayName = "HP"),    // Max HP — used by accessories/buff effects
    MP   UMETA(DisplayName = "MP"),    // Max MP — used by accessories/buff effects
    All  UMETA(DisplayName = "All")    // All stats — modifier applies to every stat at once
};


// =============================================================================
// BUFF DATA STRUCT
// =============================================================================

/**
 * FVBuffData
 *
 * Defines one active buff or debuff instance on a character.
 * Stored in UVBuffStackManager::ActiveBuffs on every AVBaseCharacter.
 *
 * WHAT EACH FIELD DOES
 * ─────────────────────
 * BuffID      — unique name per buff TYPE (e.g., "Warcry_ATK", "Frenzy_ATK").
 *               Same-source re-applications use this to find the existing entry.
 * AffectedStat — which stat this entry modifies.  EVStatType::All = every stat.
 * Modifier    — the numeric change to apply (see bIsMultiplicative for how).
 * bIsMultiplicative — true:  Stat *= (1.0 + Modifier).  false: Stat += Modifier.
 * DurationTurns     — turns remaining.  0 = permanent until explicitly removed.
 * Source      — skill or system that applied this (e.g., "Warcry", "Stonemarked").
 * bIsDebuff   — true if this is a negative modifier applied from an enemy or penalty.
 *
 * STACKING RULES (enforced by UVBuffStackManager — values in VGameConstants.h)
 * ─────────────────────────────────────────────────────────────────────────────
 *   Same BuffID + same Source   → refresh DurationTurns only (no new stack).
 *   Same BuffID + diff Source   → new stack, capped at MaxBuffStacks (5).
 *   bIsDebuff == true           → capped at MaxDebuffStacks (3) instead.
 *   Modifiers from stacks are summed additively by GetTotalStatModifier().
 *
 * MULTIPLICATIVE vs ADDITIVE
 * ───────────────────────────
 *   bIsMultiplicative = true  → fractional: 0.25 = +25%,  -0.20 = -20%.
 *   bIsMultiplicative = false → flat add:   18.0 = +18 DEF (Stonemarked racial bonus).
 *
 * INVERSION (Elareth Archon Phase 3)
 * ─────────────────────────────────────
 *   UVBuffStackManager::InvertAllBuffs() flips bIsDebuff and negates Modifier on
 *   every positive entry, turning buffs into debuffs without changing duration.
 *
 * GDD reference: § 5 — Buff/Debuff System
 * Phase 51 — Party Buff Stack Manager
 */
USTRUCT(BlueprintType)
struct VGAME_API FVBuffData
{
    GENERATED_BODY()

    /**
     * Unique identifier for this buff type.
     * Convention: SkillName_StatName (e.g., "Warcry_ATK", "Frenzy_DEF").
     * Same-source re-application searches for an existing entry by BuffID + Source
     * to decide whether to refresh duration or add a new stack.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    FName BuffID;

    /**
     * Which stat this buff modifies.
     * EVStatType::All applies the modifier to every combat stat simultaneously.
     * When querying GetTotalStatModifier(EVStatType::ATK), entries with AffectedStat::All
     * are included in the result.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    EVStatType AffectedStat = EVStatType::ATK;

    /**
     * The modifier value to apply to the affected stat.
     *
     * When bIsMultiplicative is true (most skill buffs):
     *   Stat *= (1.0 + Modifier).
     *   Example:  0.25 → +25% ATK.   -0.20 → -20% DEF.
     *
     * When bIsMultiplicative is false (flat racial / equipment bonuses):
     *   Stat += Modifier.
     *   Example:  18.0 → +18 flat DEF (Stonemarked).
     *
     * InvertAllBuffs() negates this value on every positive buff entry.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    float Modifier = 0.0f;

    /**
     * Controls how the Modifier is applied to the stat.
     * True  → fractional multiplier:  Stat *= (1.0 + Modifier).
     * False → flat additive:          Stat += Modifier.
     *
     * Most skill buffs and debuffs are multiplicative.
     * Racial / landmark bonuses that grant flat stat gains are additive.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    bool bIsMultiplicative = true;

    /**
     * Turns remaining before this buff expires.
     * Decremented by UVBuffStackManager::TickBuffs() at the start of the owner's turn.
     * 0 = permanent — will NOT be ticked down and must be removed explicitly
     *     (e.g., RemoveFrenzyBuff(), ClearAllBuffs(), or dispel effects).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    int32 DurationTurns = 0;

    /**
     * The skill or system that applied this buff.
     * Examples: "Warcry", "Frenzy", "Stonemarked", "PrimalSurge", "EnemyDebuff_Blind".
     *
     * Used in the stacking check:
     *   Same BuffID + same Source → refresh DurationTurns (no new stack).
     *   Same BuffID + diff Source → add a new stack if under the cap.
     *
     * Also used by RemoveFrenzyBuff() and RemoveStackBySource() for targeted removal.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    FName Source;

    /**
     * True if this is a negative effect (debuff) applied by an enemy or penalty mechanic.
     * Used for:
     *   • UI color coding — debuffs display in red, buffs in blue.
     *   • Stack cap selection — debuffs cap at MaxDebuffStacks (3), buffs at MaxBuffStacks (5).
     *   • InvertAllBuffs() — flips bIsDebuff and negates Modifier on all positive entries.
     *
     * Note: a buff with a negative Modifier value (e.g., self-applied DEF penalty from
     * Frenzy) may have bIsDebuff = true even though the character applied it to themselves,
     * because it is still mechanically a negative modifier.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    bool bIsDebuff = false;
};
