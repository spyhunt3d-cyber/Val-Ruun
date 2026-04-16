#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"          // EVFormationType
#include "VGameConstants.h"  // FollowFormation* constants
#include "VCompanionFollowFormation.generated.h"

// Forward declarations — full headers in .cpp
class AVProtagonist;

// ─────────────────────────────────────────────────────────────────────────────
// Delegates (BEFORE UCLASS — UHT ordering requirement)
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fires when the companion's formation type changes — either by a Blueprint
 * call to SetFormationType() or by the auto-narrow-corridor detection.
 * Blueprint can play a brief shuffle animation when this fires.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnFormationTypeChanged,
    EVFormationType, NewFormationType);


/**
 * UVCompanionFollowFormation
 *
 * UActorComponent attached to AVCompanion that drives companion-formation
 * following during Exploration mode.
 *
 * DESIGN
 * ───────
 * Each companion gets one of these components. It holds a TWeakObjectPtr
 * to the protagonist and knows its own PartySlotIndex (0 or 1), which
 * determines which of the two available formation offsets it uses.
 *
 * TICK DISCIPLINE
 * ────────────────
 * PrimaryComponentTick is disabled at construction.
 * AVCompanion::Tick() calls TickFollow(DeltaTime) directly — this avoids
 * a second tick registration and keeps the execution order explicit.
 * Mirror: COMPONENT_TICK_DISCIPLINE pattern (VCompanionExplorationAbility.h).
 *
 * FORMATION OFFSETS
 * ──────────────────
 * Offsets are defined in LOCAL space relative to the protagonist's forward
 * vector and converted to world space inside GetTargetFormationOffset().
 *
 *   Loose formation (default):
 *     Slot 0: behind + right  → FVector(-150, +100, 0)
 *     Slot 1: behind + left   → FVector(-150, -100, 0)
 *
 *   Single File (auto-selected in narrow corridors):
 *     Slot 0: directly behind → FVector(-150, 0, 0)
 *     Slot 1: further behind  → FVector(-300, 0, 0)
 *
 *   V-Formation: reserved enum value; behaves as Loose.
 *
 * EMERGENCY TELEPORT
 * ───────────────────
 * If SimpleMoveToLocation() cannot find a path for FollowFormationTeleportSeconds
 * (3 s), the companion is teleported directly to the target position and a
 * Warning is logged so designers can investigate blocked NavMesh geometry.
 *
 * Phase 85 — Follow Formation
 * GDD reference: § 3 — Companion System
 */
UCLASS(ClassGroup = (Companions), meta = (BlueprintSpawnableComponent))
class VGAME_API UVCompanionFollowFormation : public UActorComponent
{
    GENERATED_BODY()

public:

    UVCompanionFollowFormation();


    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bind this component to the protagonist and the companion's party slot.
     * Must be called by VCompanionManager (or AVCompanion::BeginPlay) before
     * the companion enters Exploration mode.
     *
     * @param Protagonist   The protagonist actor to follow. Must not be null.
     * @param InPartySlot   0 = first companion, 1 = second companion.
     *                      Values > 1 are clamped to 1 with a Warning log.
     */
    void InitializeForProtagonist(AVProtagonist* Protagonist, int32 InPartySlot);

    /**
     * Detach from the protagonist. Called when the companion leaves the active
     * party so the weak pointer is explicitly cleared.
     */
    void Deinitialize();


    // ─────────────────────────────────────────────────────────────────────
    // FORMATION CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Manually override the formation type.
     * Blueprint can call this if the player unlocks a formation ability.
     * The component may override back to SingleFile if a narrow corridor is
     * detected on the next tick.
     *
     * @param NewType  The formation type to use.
     */
    UFUNCTION(BlueprintCallable, Category = "Follow Formation")
    void SetFormationType(EVFormationType NewType);

    /** Returns the formation type this component is currently using. */
    UFUNCTION(BlueprintPure, Category = "Follow Formation")
    EVFormationType GetCurrentFormationType() const { return CurrentFormationType; }

    /**
     * Returns true if a NavMesh failure is accumulating toward an emergency
     * teleport. Blueprint can use this to show a brief "off-path" indicator.
     */
    UFUNCTION(BlueprintPure, Category = "Follow Formation")
    bool IsEmergencyTeleportPending() const;


    // ─────────────────────────────────────────────────────────────────────
    // TICK ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by AVCompanion::Tick() each frame when in Exploration mode.
     * Handles corridor width detection, formation offset calculation, nav
     * path requests, lag accumulation, and emergency teleport fallback.
     *
     * Not a UE tick function — PrimaryComponentTick is disabled to prevent
     * double-ticking since AVCompanion already ticks.
     *
     * @param DeltaTime  Frame delta from AVCompanion::Tick().
     */
    void TickFollow(float DeltaTime);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the formation type changes (manual override or corridor detection).
     * Blueprint can respond with a brief shuffle animation.
     */
    UPROPERTY(BlueprintAssignable, Category = "Follow Formation")
    FVOnFormationTypeChanged OnFormationTypeChanged;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the world-space target position this companion should move to,
     * based on the protagonist's current position/rotation, the current
     * formation type, and this companion's party slot index.
     *
     * Converts a LOCAL offset (relative to protagonist forward) to world space
     * using the protagonist's rotation matrix.
     */
    FVector GetTargetFormationOffset() const;

    /**
     * Projects test points to the NavMesh to estimate available corridor width.
     * Returns true when the corridor is narrower than FollowFormationNavNarrowThreshold,
     * meaning the component should switch to SingleFile.
     *
     * Uses UNavigationSystemV1::ProjectPointToNavigation with a radius equal to
     * half the narrow threshold. If only one of the two lateral test points
     * projects successfully (left vs right of protagonist), the corridor is narrow.
     */
    bool DetectNarrowCorridor() const;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Weak pointer to the protagonist — the companion does NOT own the protagonist.
     * Must be TWeakObjectPtr because level streaming can temporarily unload the
     * protagonist from the world during seamless travel.
     */
    TWeakObjectPtr<AVProtagonist> CachedProtagonist;

    /** Which party slot this companion occupies: 0 or 1 (clamped). */
    int32 PartySlotIndex = 0;

    /** The formation type currently active for this component. */
    EVFormationType CurrentFormationType = EVFormationType::Loose;

    /**
     * Counts the number of seconds the NavMesh path request has been failing.
     * Resets to 0 on any successful move or after emergency teleport fires.
     * When this reaches FollowFormationTeleportSeconds (3 s), teleport occurs.
     */
    float NavFailTimer = 0.0f;

    /**
     * True if the protagonist was moving last tick — used to detect the
     * "protagonist just stopped" transition so the companion can idle-align
     * to face the protagonist's forward direction.
     */
    bool bProtagonistWasMoving = false;

    /**
     * Accumulates time since the protagonist started moving.
     * Following only begins once this reaches FollowFormationFollowLagSeconds (0.3 s)
     * — prevents companions from jerking every frame on short protagonist nudges.
     */
    float FollowLagAccumulator = 0.0f;
};
