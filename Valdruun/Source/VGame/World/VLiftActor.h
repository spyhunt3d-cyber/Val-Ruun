// VLiftActor.h
// Phase 80 — Guided Traversal System
//
// VLiftActor is an AActor placed in Durmghal mine zones. It owns the visual
// lift platform mesh and drives the EVLiftState machine. When the protagonist
// boards and activates it, VLiftActor drives the platform geometry up/down
// and calls VTraversalManager::StartTraversal() to move the character along
// the companion VTraversalPath spline.
//
// State machine:
//   AtBottom → [ActivateLift()] → Ascending → [timer] → AtTop
//   AtTop    → [ActivateLift()] → Descending → [timer] → AtBottom
//
// Tick is enabled only while Ascending or Descending (zero cost when idle).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VTypes.h"
#include "VLiftActor.generated.h"

class AVTraversalPath;
class AVValdruunPlayerController;

// ---------------------------------------------------------------------------
// Delegates
// ---------------------------------------------------------------------------

/** Fires when the lift starts moving. Blueprint plays motor SFX, starts vibration. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnLiftMovementStarted,
    EVLiftState, NewState,
    float, MovementDuration);

/** Fires each tick while the lift moves, with normalized progress [0,1]. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnLiftMovementTick,
    float, NormalizedProgress);

/** Fires when the lift arrives at a platform. Blueprint stops SFX, plays arrival clank. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnLiftArrived,
    EVLiftState, ArrivedState);


/**
 * AVLiftActor
 *
 * Mine lift platform actor. Placed by Brenden in Durmghal mine zones.
 * Links to a companion VTraversalPath (PathType = MineLift) that VTraversalManager
 * uses to move the protagonist. VLiftActor independently moves the platform
 * mesh for visual fidelity.
 *
 * Blueprint subclass: BP_VLiftActor
 * Interaction: Triggered via a separate BP_VTraversalTrigger placed at the lift base.
 * VTraversalTrigger calls ActivateLift() when the protagonist boards.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API AVLiftActor : public AActor
{
    GENERATED_BODY()

public:

    AVLiftActor();

    // ─────────────────────────────────────────────────────────────────────
    // Designer properties
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The VTraversalPath (PathType = MineLift) this lift uses.
     * Must be set in the level editor. VTraversalManager drives the protagonist
     * along this spline while the lift platform moves visually.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lift")
    TObjectPtr<AVTraversalPath> LiftPath;

    /**
     * World-space position of the bottom platform stop.
     * Set to match the floor of the mine shaft entrance.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lift")
    FVector BottomPosition = FVector::ZeroVector;

    /**
     * World-space position of the top platform stop.
     * Set to match the upper mine level floor.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lift")
    FVector TopPosition = FVector(0.0f, 0.0f, 500.0f);

    // ─────────────────────────────────────────────────────────────────────
    // Public API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Starts the lift moving in the direction dictated by the current state.
     * AtBottom → begin Ascending; AtTop → begin Descending.
     * No-op with a log if the lift is already moving (bLiftMoving guard).
     * Called by BP_VTraversalTrigger when the protagonist confirms boarding.
     *
     * @param PC  The player controller, used to get the protagonist for StartTraversal().
     */
    UFUNCTION(BlueprintCallable, Category = "Lift")
    void ActivateLift(AVValdruunPlayerController* PC);

    /** Current EVLiftState. BlueprintPure accessor for UI and Blueprint logic. */
    UFUNCTION(BlueprintPure, Category = "Lift")
    EVLiftState GetLiftState() const { return LiftState; }

    /** True while the lift is in motion (Ascending or Descending). */
    UFUNCTION(BlueprintPure, Category = "Lift")
    bool IsLiftMoving() const { return bLiftMoving; }

    /** Normalized movement progress [0,1]. Returns 0 when idle. */
    UFUNCTION(BlueprintPure, Category = "Lift")
    float GetLiftProgress() const { return LiftProgress; }

    // ─────────────────────────────────────────────────────────────────────
    // Delegates
    // ─────────────────────────────────────────────────────────────────────

    UPROPERTY(BlueprintAssignable, Category = "Lift")
    FOnLiftMovementStarted OnLiftMovementStarted;

    UPROPERTY(BlueprintAssignable, Category = "Lift")
    FOnLiftMovementTick OnLiftMovementTick;

    UPROPERTY(BlueprintAssignable, Category = "Lift")
    FOnLiftArrived OnLiftArrived;

    // ─────────────────────────────────────────────────────────────────────
    // AActor interface
    // ─────────────────────────────────────────────────────────────────────

    virtual void Tick(float DeltaTime) override;

private:

    // ─────────────────────────────────────────────────────────────────────
    // State machine
    // ─────────────────────────────────────────────────────────────────────

    /** Current position in the AtBottom / Ascending / AtTop / Descending cycle. */
    EVLiftState LiftState = EVLiftState::AtBottom;

    /** True while the lift is actively moving. Prevents re-activation mid-ride. */
    bool bLiftMoving = false;

    /** Normalized movement progress [0,1]. Driven by Tick. */
    float LiftProgress = 0.0f;

    /** Effective movement duration for the current direction (ascent is slower). */
    float EffectiveMovementDuration = 0.0f;

    // ─────────────────────────────────────────────────────────────────────
    // Private helpers
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begins a movement phase from CurrentState toward the target state.
     * Sets bLiftMoving, resolves EffectiveMovementDuration, enables Tick,
     * broadcasts OnLiftMovementStarted.
     */
    void BeginMovement(EVLiftState TargetState, AVValdruunPlayerController* PC);

    /**
     * Called when LiftProgress >= 1.0. Snaps platform to final position,
     * updates LiftState, disables Tick, broadcasts OnLiftArrived.
     */
    void OnArrivalComplete(EVLiftState ArrivedState);

    /**
     * Returns the base duration from LiftPath (or a default 5s fallback).
     * Applies TraversalLiftAscendMultiplier for ascending, TraversalLiftDescendMultiplier
     * for descending. Always returns at least 0.1s to avoid divide-by-zero.
     */
    float ResolveMovementDuration(bool bAscending) const;
};
