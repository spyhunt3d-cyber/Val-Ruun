#pragma once

#include "CoreMinimal.h"

// Forward declarations
class AVBaseCharacter;
class AVProtagonist;
class AVCompanion;
class AVEnemyCharacter;

/**
 * VTurnTiebreaker
 *
 * Static utility class that resolves ties in the ATB+ turn queue.
 *
 * When two characters have the same SPD stat the turn queue has no natural
 * ordering. VCombatComponent calls ResolveTie() to produce a deterministic,
 * consistent ordering so the same fight always plays out the same way.
 *
 * TIE-BREAKING PRIORITY (applied in order, stop at the first rule that fires):
 *   1. Party member beats enemy          (player characters always go first on ties)
 *   2. Protagonist beats companions      (protagonist is the PC, so they go first)
 *   3. Lower companion slot beats higher (slot 0 > slot 1 > slot 2)
 *   4. Lower spawn index beats higher    (for enemy-vs-enemy ties)
 *
 * All rules use data that is set once (at combat start or spawn) and never
 * changes mid-fight — the ordering is therefore fully deterministic.
 *
 * DESIGN NOTE — No command queue:
 * This header is consulted by VCombatComponent's priority queue sort. It has
 * no state of its own. Never cache tiebreaker results between turns — call it
 * fresh each time the queue is sorted (sorting only happens when a new character
 * enters the queue or a character's SPD changes mid-combat).
 *
 * Phase 64 — Combat Utility Systems
 */
class VGAME_API VTurnTiebreaker
{
public:

    // ─────────────────────────────────────────────────────────────────────
    // MAIN API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Resolve a tie between two characters with equal SPD.
     *
     * Used as the comparator's secondary key inside VCombatComponent's
     * turn-order priority queue. The returned value matches standard
     * C++ comparator semantics (negative, zero, positive).
     *
     * @param A  First character.
     * @param B  Second character.
     * @return   Negative → A goes before B.
     *           Zero     → truly unresolvable tie (treated as A first).
     *           Positive → B goes before A.
     */
    static int32 ResolveTie(const AVBaseCharacter* A, const AVBaseCharacter* B);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY HELPERS (also used by VCombatComponent in other contexts)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the character is a party member (protagonist or companion).
     * False for enemy actors.
     *
     * Implementation: checks for cast to AVProtagonist first, then AVCompanion.
     * Avoids adding a bIsPartyMember field to AVBaseCharacter.
     */
    static bool IsPartyMember(const AVBaseCharacter* Char);

    /**
     * Returns the companion slot index (0, 1, 2) for a companion character.
     * Returns -1 for the protagonist (slot not applicable) and for enemies.
     * VCompanionManager assigns slot indices at the start of combat.
     */
    static int32 GetCompanionSlotIndex(const AVBaseCharacter* Char);

    /**
     * Returns the spawn index of an enemy (set by VSpawnVolume when the enemy
     * is placed in the encounter). Returns -1 for party members.
     * Lower spawn index = goes first on enemy-vs-enemy ties.
     */
    static int32 GetEnemySpawnIndex(const AVBaseCharacter* Char);


private:

    // Static utility class — no instances.
    VTurnTiebreaker() = delete;
};


// =============================================================================
// INLINE IMPLEMENTATIONS
// (Header-only: no .cpp needed for a stateless static utility class)
// =============================================================================

inline bool VTurnTiebreaker::IsPartyMember(const AVBaseCharacter* Char)
{
    if (!IsValid(Char))
    {
        return false;
    }

    // AVProtagonist and AVCompanion are both party members.
    // AVEnemyCharacter and its subclasses are not.
    // The cleanest authoritative test is the class hierarchy.
    return (Cast<const AVProtagonist>(Char) != nullptr)
        || (Cast<const AVCompanion>(Char)   != nullptr);
}

inline int32 VTurnTiebreaker::GetCompanionSlotIndex(const AVBaseCharacter* Char)
{
    if (!IsValid(Char))
    {
        return -1;
    }

    const AVCompanion* Companion = Cast<const AVCompanion>(Char);
    if (!Companion)
    {
        return -1;   // Protagonist or enemy.
    }

    // PartySlotIndex is set by VCompanionManager when the companion is placed
    // into the active party at combat start. 0 = first companion slot.
    return Companion->PartySlotIndex;
}

inline int32 VTurnTiebreaker::GetEnemySpawnIndex(const AVBaseCharacter* Char)
{
    if (!IsValid(Char))
    {
        return -1;
    }

    const AVEnemyCharacter* Enemy = Cast<const AVEnemyCharacter>(Char);
    if (!Enemy)
    {
        return -1;   // Party member.
    }

    // SpawnIndex is set by VEncounterManager/VSpawnVolume when this enemy
    // is spawned into the encounter. 0 = first enemy spawned.
    return Enemy->SpawnIndex;
}

inline int32 VTurnTiebreaker::ResolveTie(const AVBaseCharacter* A, const AVBaseCharacter* B)
{
    if (!IsValid(A) || !IsValid(B))
    {
        // Null safety — treat as a tie.
        return 0;
    }

    const bool bAIsParty = IsPartyMember(A);
    const bool bBIsParty = IsPartyMember(B);

    // ── Rule 1: Party member beats enemy ──────────────────────────────────
    if (bAIsParty != bBIsParty)
    {
        // bAIsParty true → A wins (negative), bBIsParty true → B wins (positive).
        return bAIsParty ? -1 : 1;
    }

    // ── Both are party members (protagonist or companions) ────────────────
    if (bAIsParty && bBIsParty)
    {
        const bool bAIsProtagonist = (Cast<const AVProtagonist>(A) != nullptr);
        const bool bBIsProtagonist = (Cast<const AVProtagonist>(B) != nullptr);

        // ── Rule 2: Protagonist beats companions ──────────────────────────
        if (bAIsProtagonist != bBIsProtagonist)
        {
            return bAIsProtagonist ? -1 : 1;
        }

        // Both are companions — use slot index.
        // ── Rule 3: Lower companion slot index wins ───────────────────────
        const int32 SlotA = GetCompanionSlotIndex(A);
        const int32 SlotB = GetCompanionSlotIndex(B);

        if (SlotA != SlotB && SlotA >= 0 && SlotB >= 0)
        {
            return SlotA - SlotB;   // Negative = A is lower = A goes first.
        }
    }

    // ── Both are enemies ──────────────────────────────────────────────────
    if (!bAIsParty && !bBIsParty)
    {
        // ── Rule 4: Lower spawn index wins ───────────────────────────────
        const int32 SpawnA = GetEnemySpawnIndex(A);
        const int32 SpawnB = GetEnemySpawnIndex(B);

        if (SpawnA != SpawnB && SpawnA >= 0 && SpawnB >= 0)
        {
            return SpawnA - SpawnB;   // Negative = A spawned first = A goes first.
        }
    }

    // Truly unresolvable — treat as equal.
    return 0;
}
