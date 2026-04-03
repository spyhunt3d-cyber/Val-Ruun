#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"

/**
 * VElementalTable
 *
 * Static, compile-time lookup table for elemental attack effectiveness.
 *
 * The nine elements in Valdruun form an asymmetric web of strengths and
 * resistances.  The table is indexed [AttackerElement][DefenderElement].
 *
 * Multiplier meanings:
 *   2.0 — Weakness  : attack element is strong against the defender's element
 *   1.0 — Neutral   : no elemental modifier
 *   0.5 — Resist    : defender's element absorbs some of the damage
 *   0.0 — Immune    : not used in current GDD (reserved for future design)
 *
 * Special rules (GDD § 3.3 — Elemental Affinities):
 *   Null  : the Seraphveil anti-element.  A Null attacker ALWAYS returns 1.0
 *            regardless of the defender's element.  It bypasses all resistances
 *            but never gains a weakness bonus either.
 *   None  : non-elemental physical attacks.  No element modifier — always 1.0.
 *
 * Full relationship chart:
 *   Fire  beats Ice  and Earth
 *   Ice   beats Air  and Water
 *   Water beats Fire and Earth
 *   Earth beats Air  (and resists Fire and Water in return)
 *   Air   beats Water and Ice  (circular with Ice; both 2.0)
 *   Light beats Shadow  (circular with Shadow; both 2.0)
 *   Shadow beats Light
 *
 * Usage:
 *   float Mod = VElementalTable::GetMultiplier(AttackElem, DefendElem);
 *
 * GDD reference: § 3.3 — Elemental Affinities
 * Architecture:  ARCHITECTURE.md § 2 — VDamageCalculator
 * Constants:     VGameConstants.h  (no magic numbers in combat code)
 */
struct VElementalTable
{
    // ─────────────────────────────────────────────────────────────────────────
    // ELEMENT COUNT
    // ─────────────────────────────────────────────────────────────────────────

    /** Total number of element types — matches the EVElementType enum value count. */
    static constexpr int32 ElementCount = 9;

    // ─────────────────────────────────────────────────────────────────────────
    // MULTIPLIER CONSTANTS
    // These named values are used when filling the table below so that
    // intent is clear without magic floats.
    // ─────────────────────────────────────────────────────────────────────────

    static constexpr float Weak    = 2.0f;  // Attacker element is strong vs defender
    static constexpr float Neutral = 1.0f;  // No elemental relationship
    static constexpr float Resist  = 0.5f;  // Defender element absorbs damage
    static constexpr float Immune  = 0.0f;  // Reserved — not currently used in GDD

    // ─────────────────────────────────────────────────────────────────────────
    // TABLE
    // Outer index = Attacker element (EVElementType cast to uint8)
    // Inner index = Defender element (EVElementType cast to uint8)
    //
    // Enum order (VTypes.h):
    //   0 = Ice
    //   1 = Fire
    //   2 = Water
    //   3 = Earth
    //   4 = Air
    //   5 = Light
    //   6 = Shadow
    //   7 = Null
    //   8 = None
    // ─────────────────────────────────────────────────────────────────────────

    static constexpr float Table[ElementCount][ElementCount] =
    {
        //       Def:  Ice      Fire    Water   Earth   Air     Light   Shadow  Null    None
        /* Ice    */ { Neutral, Resist, Weak,   Neutral,Weak,   Neutral,Neutral,Neutral,Neutral },
        /* Fire   */ { Weak,    Neutral,Resist, Weak,   Neutral,Neutral,Neutral,Neutral,Neutral },
        /* Water  */ { Resist,  Weak,   Neutral,Weak,   Resist, Neutral,Neutral,Neutral,Neutral },
        /* Earth  */ { Neutral, Resist, Resist, Neutral,Weak,   Neutral,Neutral,Neutral,Neutral },
        /* Air    */ { Weak,    Neutral,Weak,   Resist, Neutral,Neutral,Neutral,Neutral,Neutral },
        /* Light  */ { Neutral, Neutral,Neutral,Neutral,Neutral,Neutral,Weak,   Neutral,Neutral },
        /* Shadow */ { Neutral, Neutral,Neutral,Neutral,Neutral,Weak,   Neutral,Neutral,Neutral },
        /* Null   */ { Neutral, Neutral,Neutral,Neutral,Neutral,Neutral,Neutral,Neutral,Neutral },
        /* None   */ { Neutral, Neutral,Neutral,Neutral,Neutral,Neutral,Neutral,Neutral,Neutral },
    };

    // ─────────────────────────────────────────────────────────────────────────
    // PUBLIC INTERFACE
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Return the elemental effectiveness multiplier for an attack.
     *
     * @param AttackElement   The element of the incoming hit (from skill or weapon).
     * @param DefenderElement The primary element of the defending character or enemy.
     * @return                Multiplier to apply to BaseDamage.
     *                        2.0 = weakness, 1.0 = neutral, 0.5 = resist, 0.0 = immune.
     *
     * Special cases handled internally:
     *   Null attacker  → always returns 1.0 (Null bypasses ALL resistances, gains NO bonuses)
     *   None attacker  → always returns 1.0 (non-elemental physical has no affinity)
     *   Out-of-range   → logs a warning and returns 1.0
     */
    static float GetMultiplier(EVElementType AttackElement, EVElementType DefenderElement)
    {
        const uint8 AttackIdx   = static_cast<uint8>(AttackElement);
        const uint8 DefenderIdx = static_cast<uint8>(DefenderElement);

        // Null bypasses ALL elemental modifiers — return neutral regardless of target.
        // This is the Seraphveil anti-element rule: it erases rather than exploits weakness.
        if (AttackElement == EVElementType::Null)
        {
            return Neutral;
        }

        // Non-elemental physical has no affinity — always neutral.
        if (AttackElement == EVElementType::None)
        {
            return Neutral;
        }

        // Guard against out-of-range enum values (e.g. if the enum is extended without
        // updating this table).
        if (AttackIdx >= ElementCount || DefenderIdx >= ElementCount)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VElementalTable::GetMultiplier — enum index out of range "
                     "(Attack=%d, Defender=%d). Returning neutral 1.0."),
                AttackIdx, DefenderIdx);
            return Neutral;
        }

        return Table[AttackIdx][DefenderIdx];
    }

    /**
     * Returns true if the attack has a weakness bonus (multiplier == 2.0).
     * Convenience check used by VDamageCalculator to populate FVDamageResult::bWasWeakness.
     */
    static bool IsWeakness(EVElementType AttackElement, EVElementType DefenderElement)
    {
        return FMath::IsNearlyEqual(GetMultiplier(AttackElement, DefenderElement), Weak);
    }

    /**
     * Returns true if the attack is resisted (multiplier == 0.5).
     * Convenience check used by VDamageCalculator to populate FVDamageResult::bWasResisted.
     */
    static bool IsResisted(EVElementType AttackElement, EVElementType DefenderElement)
    {
        return FMath::IsNearlyEqual(GetMultiplier(AttackElement, DefenderElement), Resist);
    }
};
