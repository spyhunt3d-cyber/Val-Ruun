#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VNPCSchedule.h"             // FVScheduleSlot
#include "VNPCNavigationComponent.generated.h"

// Forward declarations
class AVNPCCharacter;
class UVAnimationStateComponent;


/**
 * UVNPCNavigationComponent
 *
 * Actor component that drives navigation and movement for AVNPCCharacter.
 * Handles pathfinding via UNavigationSystemV1, RVO crowd avoidance, and
 * animation state transitions when an NPC walks between schedule positions.
 *
 * MOVEMENT FLOW
 * ─────────────
 * 1. VNPCScheduleExecutor calls MoveToSchedulePosition(Slot) when the
 *    time zone changes.
 * 2. Component looks up the destination actor by Slot.LocationTag using
 *    GetAllActorsWithTag() in the NPC's current world.
 * 3. NavMesh path is checked synchronously via UNavigationSystemV1.
 *    If no path exists, the NPC teleports directly to avoid getting stuck.
 * 4. SimpleMoveToLocation() starts the move using UCharacterMovementComponent.
 *    VAnimationStateComponent is notified to play the Walk animation.
 * 5. When the NPC arrives (distance < ArrivalTolerance), OnArrived() fires:
 *    walking stops, the idle animation resumes, and OnMoveCompleted delegate
 *    broadcasts (VNPCScheduleExecutor listens for logging/debug).
 *
 * DIALOGUE INTERRUPTION
 * ──────────────────────
 * PauseNavigation() stops movement while the player is in a dialogue scene.
 * ResumeNavigation() restarts the queued move after the dialogue ends.
 * VNPCCharacter::Interact() calls PauseNavigation(). VDialogueManager's
 * OnDialogueEnded delegate (or Blueprint) calls ResumeNavigation().
 *
 * COLLISION SETUP
 * ────────────────
 * NPCs use the UE5 RVO avoidance layer built into UCharacterMovementComponent.
 * Set bUseRVOAvoidance = true on every NPC's CharacterMovement (Blueprint).
 * NPC capsule collision channel should be set to Overlap vs Player so NPCs
 * never physically block the protagonist.
 *
 * GDD reference: § 7 — NPC System, city life
 * Phase 61 — NPC Navigation System
 */
UCLASS(ClassGroup = "NPC", meta = (BlueprintSpawnableComponent))
class VGAME_API UVNPCNavigationComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVNPCNavigationComponent();

protected:

    /** Cache the owner as AVNPCCharacter and begin proximity checking tick. */
    virtual void BeginPlay() override;

    /** Unbind delegates and stop any active move. */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /**
     * Called every tick to check whether the NPC has arrived at its destination.
     * Tick is disabled while no move is in progress (bIsMoving == false).
     */
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;


public:

    // =========================================================================
    // MOVEMENT SETTINGS
    // =========================================================================

    /**
     * Walk speed (cm/s) for schedule-driven NPC movement.
     * NPCs walk between positions, never run. This overrides the character's
     * default MaxWalkSpeed on BeginPlay.
     * Exposed so designers can tune individual NPC movement feel in Blueprint.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Navigation",
              meta = (ClampMin = "50.0", ClampMax = "400.0"))
    float WalkSpeed = 150.0f;

    /**
     * Distance (cm) from the destination at which the NPC is considered arrived.
     * Larger values help NPCs reach loosely-placed anchor points without
     * oscillating at the goal.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Navigation",
              meta = (ClampMin = "20.0", ClampMax = "200.0"))
    float ArrivalTolerance = 60.0f;


    // =========================================================================
    // MOVEMENT INTERFACE
    // =========================================================================

    /**
     * Start navigating to the destination defined by Slot.LocationTag.
     * Finds the target actor by tag in the current world, resolves a nav path,
     * and begins movement via SimpleMoveToLocation. If no nav path is found,
     * teleports the NPC directly (logs a designer warning).
     * No-op if the NPC is already moving to the same destination.
     *
     * @param Slot  The schedule slot containing the LocationTag destination.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC Navigation")
    void MoveToSchedulePosition(const FVScheduleSlot& Slot);

    /**
     * Stop the current navigation move and freeze the NPC in place.
     * Called by AVNPCCharacter::Interact() when the player starts a dialogue.
     * The pending destination is preserved so ResumeNavigation() can restart.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC Navigation")
    void PauseNavigation();

    /**
     * Resume a previously paused move if a pending destination exists.
     * Called by Blueprint (or VDialogueManager's OnDialogueEnded binding)
     * after dialogue ends. No-op if there was no active move when paused.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC Navigation")
    void ResumeNavigation();

    /**
     * Immediately stop all navigation and clear the pending destination.
     * Use this for forced teleports or when an NPC is despawned mid-move.
     */
    UFUNCTION(BlueprintCallable, Category = "NPC Navigation")
    void StopNavigation();


    // =========================================================================
    // STATE QUERIES
    // =========================================================================

    /** True while the NPC is actively walking toward a destination. */
    UFUNCTION(BlueprintPure, Category = "NPC Navigation")
    bool IsMoving() const { return bIsMoving; }

    /** True if navigation was paused mid-move (e.g. during dialogue). */
    UFUNCTION(BlueprintPure, Category = "NPC Navigation")
    bool IsPaused() const { return bIsPaused; }

    /** Returns the LocationTag of the current or last requested destination. */
    UFUNCTION(BlueprintPure, Category = "NPC Navigation")
    FName GetDestinationTag() const { return PendingDestinationTag; }


    // =========================================================================
    // DELEGATE
    // =========================================================================

    /**
     * Fired when the NPC successfully arrives at its scheduled destination.
     * VNPCScheduleExecutor listens to this for debug logging.
     * Blueprint can also bind to it for arrival-triggered events (e.g. an NPC
     * sitting down at a table, playing an idle-specific animation).
     *
     * @param LocationTag  The tag of the destination that was reached.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNPCMoveCompleted, FName, LocationTag);

    UPROPERTY(BlueprintAssignable, Category = "NPC Navigation")
    FOnNPCMoveCompleted OnMoveCompleted;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached owner as AVNPCCharacter.
     * Set in BeginPlay. Null means this component was placed on a non-NPC actor
     * — which is unexpected and causes all movement calls to be no-ops.
     */
    UPROPERTY()
    TObjectPtr<AVNPCCharacter> CachedOwner;

    /** True while the NPC is walking toward PendingDestination. */
    bool bIsMoving = false;

    /** True if PauseNavigation() was called during an active move. */
    bool bIsPaused = false;

    /**
     * World-space destination currently being navigated to.
     * Preserved when paused so ResumeNavigation() can restart the move.
     */
    FVector PendingDestination = FVector::ZeroVector;

    /**
     * The LocationTag of the pending destination.
     * Used by GetDestinationTag() and the OnMoveCompleted broadcast.
     */
    FName PendingDestinationTag = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Look up the world-space location for a LocationTag by finding the first
     * actor in the current world whose Tags array contains LocationTag.
     * Returns false and leaves OutLocation unchanged if no actor is found.
     *
     * Designers place invisible Target Points with the correct tag in each city level.
     *
     * @param LocationTag   The tag to search for.
     * @param OutLocation   Filled with the actor's world location on success.
     * @return              True if a matching actor was found.
     */
    bool FindLocationForTag(FName LocationTag, FVector& OutLocation) const;

    /**
     * Check whether UNavigationSystemV1 can find a valid path from the NPC's
     * current location to the destination.
     *
     * @param Destination  The world-space target location.
     * @return             True if a nav path exists.
     */
    bool HasNavPathTo(const FVector& Destination) const;

    /**
     * Issue the actual movement command via UAIBlueprintHelperLibrary::SimpleMoveToLocation.
     * Sets bIsMoving = true, enables Tick, and notifies VAnimationStateComponent.
     *
     * @param Destination  World-space target.
     */
    void BeginMove(const FVector& Destination);

    /**
     * Called when the arrival distance check passes in TickComponent.
     * Stops movement, disables Tick, notifies animation, and broadcasts OnMoveCompleted.
     */
    void OnArrived();

    /**
     * Notify the VAnimationStateComponent on this NPC to update animation state.
     * Called when movement starts (Walk) and when it ends (Idle).
     *
     * @param bWalking  True to request Walk state; false to request Idle.
     */
    void SetWalkingAnimation(bool bWalking);
};
