// VTurnInterruptSystem.h
// Wraps VCombatComponent's turn-queue manipulation with validation and preview text.
// One instance owned by the battle manager Blueprint.
//
// Phase 75 — Target Lock, AOE Preview & Interrupts

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"  // EVInterruptType
#include "VTurnInterruptSystem.generated.h"

class AVBaseCharacter;
class UVCombatComponent;

/**
 * UVTurnInterruptSystem
 *
 * High-level interrupt API used by skill effects and chain-reaction triggers.
 * Routes Delay/Advance/InsertNow actions through VCombatComponent's queue
 * manipulation methods, adding validation (clamps to constants, checks
 * character is alive) and providing localized preview text for the skill
 * menu pre-confirm panel.
 *
 * Battle manager creates one instance with NewObject<>(this) and calls
 * Initialize(). Skills and chain-reaction handlers call ApplyInterrupt().
 *
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
UCLASS()
class VGAME_API UVTurnInterruptSystem : public UObject
{
    GENERATED_BODY()

public:

    // ── Setup ─────────────────────────────────────────────────────────────────

    /**
     * Cache the canonical combat component (the one whose TurnQueue is authoritative
     * for this encounter). This is typically the protagonist's VCombatComponent
     * since the battle manager holds a reference to it.
     *
     * Must be called before ApplyInterrupt().
     *
     * @param CanonicalComponent  The VCombatComponent whose TurnQueue is shared.
     */
    UFUNCTION(BlueprintCallable, Category = "Interrupt")
    void Initialize(UVCombatComponent* CanonicalComponent);

    /**
     * Release the cached component reference. Call when combat ends.
     */
    UFUNCTION(BlueprintCallable, Category = "Interrupt")
    void Shutdown();

    // ── Interrupt application ─────────────────────────────────────────────────

    /**
     * Apply a turn-order interrupt to TargetCharacter.
     * Routes to the correct VCombatComponent method based on InterruptType.
     *
     * Delay:      ShiftTurnQueueEntry(Target, +Positions), clamped to TurnDelayMaxPositions (3).
     * Advance:    ShiftTurnQueueEntry(Target, -Positions), clamped to TurnAdvanceMaxPositions (3).
     * InsertNow:  InsertTurnAfterCurrent(Target). Positions param ignored.
     *
     * All types: no-op with Warning if TargetCharacter is null or dead.
     *
     * @param InterruptType    What kind of modification to make.
     * @param TargetCharacter  The combatant whose turn to modify.
     * @param Positions        Number of queue positions to shift (Delay/Advance only).
     */
    UFUNCTION(BlueprintCallable, Category = "Interrupt")
    void ApplyInterrupt(EVInterruptType InterruptType,
                        AVBaseCharacter* TargetCharacter,
                        int32 Positions = 1);

    // ── Preview text ──────────────────────────────────────────────────────────

    /**
     * Returns a short description of what an interrupt would do.
     * Used by VInCombatSkillMenuWidget to populate the pre-confirm skill preview panel.
     *
     * Examples:
     *   "Delays [EnemyName] by 2 turns"
     *   "Advances [AllyName] by 1 turn"
     *   "[EnemyName] acts next"
     *
     * @param InterruptType    The interrupt to describe.
     * @param TargetCharacter  The character who would be affected.
     * @param Positions        Positions to shift (Delay/Advance only).
     * @return                 Localized description FText.
     */
    UFUNCTION(BlueprintPure, Category = "Interrupt")
    static FText GetInterruptPreviewText(EVInterruptType InterruptType,
                                         AVBaseCharacter* TargetCharacter,
                                         int32 Positions);

private:

    /** The authoritative VCombatComponent for TurnQueue manipulation. */
    UPROPERTY()
    TObjectPtr<UVCombatComponent> CachedComponent;
};
