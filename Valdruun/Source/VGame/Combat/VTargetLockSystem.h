// VTargetLockSystem.h
// Per-battle target focus tracker.
// One instance owned by the battle manager Blueprint.
//
// Phase 75 — Target Lock, AOE Preview & Interrupts

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTargetLockSystem.generated.h"

class AVBaseCharacter;

/**
 * Broadcast when the focused target changes.
 * VHUD binds this to redraw the targeting reticle.
 * VInCombatSkillMenuWidget binds this to call SetCurrentTarget().
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTargetLockChanged,
    AVBaseCharacter*, OldTarget,
    AVBaseCharacter*, NewTarget);

/**
 * UVTargetLockSystem
 *
 * Tracks which enemy the player currently has focused in battle.
 * The battle manager creates one instance at combat start, initialises it with
 * all living enemies, and calls Shutdown() at combat end.
 *
 * This system owns target cycling (L/R input → CycleTargetForward/Back) and
 * auto-advances the lock when the current target dies.
 *
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
UCLASS()
class VGAME_API UVTargetLockSystem : public UObject
{
    GENERATED_BODY()

public:

    // ── Setup ─────────────────────────────────────────────────────────────────

    /**
     * Register all enemies at battle start. Automatically locks the first enemy.
     * Call before any other method.
     *
     * @param Enemies  All living enemy characters in this encounter.
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void InitializeTargets(const TArray<AVBaseCharacter*>& Enemies);

    /**
     * Clear all state. Call when combat ends (victory, defeat, escape).
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void Shutdown();

    // ── Target control ────────────────────────────────────────────────────────

    /**
     * Lock onto a specific enemy directly.
     * Silent no-op if TargetCharacter is not in the living enemies list.
     *
     * @param TargetCharacter  Enemy to focus.
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void SetLockedTarget(AVBaseCharacter* TargetCharacter);

    /**
     * Cycle the lock to the next living enemy (wraps around).
     * Bound to L/R or L1/R1 in the battle manager input binding.
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void CycleTargetForward();

    /** Cycle the lock to the previous living enemy (wraps around). */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void CycleTargetBack();

    /**
     * Notify the system that an enemy has died.
     * If it was the locked target, the lock advances to the next living enemy.
     * If no living enemies remain, the lock clears to null.
     *
     * @param DeadCharacter  The enemy that just died.
     */
    UFUNCTION(BlueprintCallable, Category = "Target Lock")
    void NotifyEnemyDied(AVBaseCharacter* DeadCharacter);

    // ── Queries ───────────────────────────────────────────────────────────────

    /** Returns the currently locked target, or null if none. */
    UFUNCTION(BlueprintPure, Category = "Target Lock")
    AVBaseCharacter* GetLockedTarget() const { return LockedTarget.Get(); }

    /** Returns true while a target is locked. */
    UFUNCTION(BlueprintPure, Category = "Target Lock")
    bool HasLockedTarget() const { return LockedTarget.IsValid(); }

    /**
     * Returns a [0, N-1] index into the living enemy list for the current locked target.
     * Used by VHUD to know which portrait in the turn queue to draw the reticle on.
     * Returns -1 if no target is locked.
     */
    UFUNCTION(BlueprintPure, Category = "Target Lock")
    int32 GetLockedTargetIndex() const;

    // ── Delegate ─────────────────────────────────────────────────────────────

    /** Fires whenever the locked target changes. */
    UPROPERTY(BlueprintAssignable, Category = "Target Lock")
    FOnTargetLockChanged OnTargetLockChanged;

private:

    /** All living enemies for this encounter. */
    TArray<TWeakObjectPtr<AVBaseCharacter>> LivingEnemies;

    /** The currently focused enemy. */
    TWeakObjectPtr<AVBaseCharacter> LockedTarget;

    /** Index into LivingEnemies for the current lock. Used by cycle methods. */
    int32 CurrentEnemyIndex = 0;

    /**
     * Internal method that sets LockedTarget and broadcasts OnTargetLockChanged.
     * Always goes through this rather than writing LockedTarget directly.
     */
    void ApplyLock(AVBaseCharacter* NewTarget, AVBaseCharacter* OldTarget);
};
