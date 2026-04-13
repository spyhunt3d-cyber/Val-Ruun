// VTraversalManager.h
// Phase 80 — Guided Traversal System
//
// VTraversalManager is a UGameInstanceSubsystem that drives the protagonist
// along a VTraversalPath spline at a fixed duration. It owns the traversal
// state machine and is the single point of contact for traversal logic.
//
// Tick source: AVProtagonist::Tick() calls TickTraversal(DeltaTime) each frame.
// This avoids a separate FTicker and correctly pauses when the game pauses.
//
// Kingdom coverage:
//   Durmghal   — MineLift (VLiftActor orchestrates; manager drives protagonist movement)
//   Aethori    — WindCurrent (Galeborn +30%), RopeBridge (Galeborn +30%)
//   Lumaveth   — RootClimb
//   Noxvael    — ShadowDescend
//   Rimvael    — IceLedge
//   Ferakhul   — RootClimb, Climb

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VTraversalManager.generated.h"

class AVTraversalPath;
class AVProtagonist;

// ---------------------------------------------------------------------------
// Delegates
// ---------------------------------------------------------------------------

/**
 * Fires when a traversal begins.
 * Blueprint: play start SFX, lock input, begin traversal anim blend.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnTraversalStarted,
    EVTraversalPathType, PathType,
    float, TotalDuration);

/**
 * Fires each tick during traversal with normalized progress [0,1].
 * Blueprint: drive camera, UI progress indicator.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTraversalProgressTick,
    float, NormalizedProgress);

/**
 * Fires when the protagonist reaches the spline end.
 * Blueprint: unlock input, play arrival anim, trigger zone transition if needed.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTraversalCompleted,
    FName, DestinationZoneID);

/**
 * Fires when traversal is aborted mid-path (zone transition, combat, etc.).
 * Blueprint: snap protagonist back to safe position, restore camera.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_NoParams(FOnTraversalCancelled);


// ---------------------------------------------------------------------------
// UVTraversalManager
// ---------------------------------------------------------------------------

/**
 * UVTraversalManager
 *
 * Singleton subsystem that owns the traversal state machine. Only one
 * traversal can be active at a time. The protagonist's Tick() drives this
 * system; no other actor should call TickTraversal().
 *
 * Blueprint subclass: BP_VTraversalManager (optional, only needed if you want
 * to override BlueprintImplementableEvents for custom entry/exit FX).
 */
UCLASS()
class VGAME_API UVTraversalManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem interface
    // ─────────────────────────────────────────────────────────────────────

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // ─────────────────────────────────────────────────────────────────────
    // Public API — called by VTraversalTriggerActor and AVProtagonist
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin a guided traversal along the given path.
     * Called by VTraversalTriggerActor::Interact_Implementation().
     * Returns false and logs a warning if a traversal is already active or
     * if the protagonist reference cannot be found.
     *
     * @param Path         The AVTraversalPath data actor to traverse.
     * @param Protagonist  The protagonist pawn that will be moved.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Traversal")
    bool StartTraversal(AVTraversalPath* Path, AVProtagonist* Protagonist);

    /**
     * Must be called from AVProtagonist::Tick(DeltaTime) every frame.
     * Advances the traversal progress and moves the protagonist along the spline.
     * No-op if no traversal is active (bIsTraversing == false).
     */
    void TickTraversal(float DeltaTime);

    /**
     * Immediately stops the current traversal without completing it.
     * Called automatically on zone transition or combat start.
     * Safe to call when no traversal is active (no-op).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Traversal")
    void CancelTraversal();

    // ─────────────────────────────────────────────────────────────────────
    // Query API — BlueprintPure read-only accessors
    // ─────────────────────────────────────────────────────────────────────

    /** True while a traversal is in progress. */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Traversal")
    bool IsTraversing() const { return bIsTraversing; }

    /** Normalized traversal progress [0,1]. Returns 0.0 when idle. */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Traversal")
    float GetTraversalProgress() const { return TraversalProgress; }

    /** The type of path currently active. Returns Standard when idle. */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Traversal")
    EVTraversalPathType GetCurrentPathType() const { return CurrentPathType; }

    // ─────────────────────────────────────────────────────────────────────
    // Delegates — bind in Blueprint for FX, audio, input lock
    // ─────────────────────────────────────────────────────────────────────

    /** Fires at traversal start. Wire to: disable player input, play start SFX. */
    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Traversal")
    FOnTraversalStarted OnTraversalStarted;

    /**
     * Fires every tick while traversing. Wire to: camera progress, UI bar.
     * Avoid heavy work in this delegate — it fires every frame.
     */
    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Traversal")
    FOnTraversalProgressTick OnTraversalProgressTick;

    /** Fires at traversal end. Wire to: re-enable input, zone transition. */
    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Traversal")
    FOnTraversalCompleted OnTraversalCompleted;

    /** Fires on cancel. Wire to: re-enable input, snap camera back. */
    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Traversal")
    FOnTraversalCancelled OnTraversalCancelled;

private:

    // ─────────────────────────────────────────────────────────────────────
    // Internal state
    // ─────────────────────────────────────────────────────────────────────

    /** True while a traversal is active (path reference is valid). */
    bool bIsTraversing = false;

    /** Normalized progress along the current spline [0,1]. */
    float TraversalProgress = 0.0f;

    /** Effective total duration after passive bonuses are applied. */
    float EffectiveDuration = 0.0f;

    /** Path type cached at StartTraversal() for query methods. */
    EVTraversalPathType CurrentPathType = EVTraversalPathType::Standard;

    /** Reference to the active path. Cleared on complete/cancel. */
    TWeakObjectPtr<AVTraversalPath> ActivePath;

    /** Reference to the protagonist being moved. Cleared on complete/cancel. */
    TWeakObjectPtr<AVProtagonist> ActiveProtagonist;

    // ─────────────────────────────────────────────────────────────────────
    // Private helpers
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Resolves the effective traversal duration from the path data and any
     * applicable passive bonuses (Galeborn). Called once at StartTraversal().
     */
    float ResolveEffectiveDuration(AVTraversalPath* Path, AVProtagonist* Protagonist) const;

    /**
     * Completes the traversal: snaps protagonist to arrival position, clears
     * state, broadcasts OnTraversalCompleted, and calls zone transition if needed.
     */
    void CompleteTraversal();

    // ─────────────────────────────────────────────────────────────────────
    // Delegate handlers — bound in Initialize()
    // ─────────────────────────────────────────────────────────────────────

    /** Cancels active traversal when a zone transition begins. */
    UFUNCTION()
    void HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID);

    /** Cancels active traversal when combat starts (protagonist is seized by AI). */
    UFUNCTION()
    void HandleCombatStarted(FName FirstEnemyID, bool bIsBossEncounter);
};
