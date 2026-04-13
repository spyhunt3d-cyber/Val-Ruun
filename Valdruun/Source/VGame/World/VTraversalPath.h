// VTraversalPath.h
// Phase 80 — Guided Traversal System
//
// VTraversalPath is an AActor placed by the level designer in each zone that
// has kingdom-specific traversal routes. It holds a USplineComponent that
// defines the exact path the protagonist walks and a data block describing
// what kind of traversal it is, how long it takes, and any gating conditions.
//
// VTraversalManager reads these fields and drives character position along
// the spline each tick. Brenden places BP_VTraversalPath actors in the level
// and configures them via EditAnywhere properties in the UE5 editor.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/SplineComponent.h"
#include "VTypes.h"
#include "VTraversalPath.generated.h"

/**
 * UVTraversalPath
 *
 * Data-holder AActor placed in the level by the designer. One actor per
 * traversal route. The spline component defines the world-space path;
 * the remaining properties gate and configure the traversal.
 *
 * Blueprint subclass: BP_VTraversalPath
 * Folder: Content/World/Traversal/
 *
 * Design rule: This actor never drives gameplay logic itself. It is pure
 * data. VTraversalManager reads it. VTraversalTriggerActor references it.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API AVTraversalPath : public AActor
{
    GENERATED_BODY()

public:

    AVTraversalPath();

    // ─────────────────────────────────────────────────────────────────────
    // Spline Component
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The actual world-space path the protagonist follows.
     * Brenden edits this spline in the level editor. The start of the spline
     * should be at the trigger actor's position; the end at the destination.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traversal|Path")
    TObjectPtr<USplineComponent> PathSpline;

    // ─────────────────────────────────────────────────────────────────────
    // Path Identity
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which type of traversal this path represents.
     * Drives animation state (EVAnimationState) via VAnimationStateComponent
     * and determines whether the Galeborn bonus applies (WindCurrent / RopeBridge).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Path")
    EVTraversalPathType PathType = EVTraversalPathType::Climb;

    /**
     * How many seconds the traversal takes at base speed (no Galeborn bonus).
     * VTraversalManager divides elapsed time by this to get normalized progress [0,1].
     * For lifts: ascent actual_duration = TraversalDuration / TraversalLiftAscendMultiplier.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Path", meta = (ClampMin = "0.5", ClampMax = "30.0"))
    float TraversalDuration = 3.0f;

    /**
     * If true, the player can hold left/right input to lean during the traversal
     * (cosmetic only — does not change speed or path). Used for rope-cross animations.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Path")
    bool bAllowsDirectionalInput = false;

    // ─────────────────────────────────────────────────────────────────────
    // Gating Conditions
    // ─────────────────────────────────────────────────────────────────────

    /**
     * ItemID that the protagonist must have equipped or in inventory to use
     * this path. NAME_None = no item gate (path is always accessible).
     * Example: "item_climbing_spikes" for ice ledge paths in Rimvael.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Gate")
    FName RequiredItemID = NAME_None;

    /**
     * Chapter index before which this path is blocked (0 = always open).
     * Lets Brenden lock traversal routes until the story reaches a given point
     * without needing a separate Blueprint trigger — the trigger actor checks this.
     * Example: BlockedUntilChapter = 3 means path is inaccessible in Chapters 0–2.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Gate", meta = (ClampMin = "0"))
    int32 BlockedUntilChapter = 0;

    // ─────────────────────────────────────────────────────────────────────
    // Destination
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Zone ID to transition to when the traversal completes.
     * NAME_None = same zone (path is within one zone; just repositions the character).
     * When set, VTraversalManager calls VZoneManager::TransitionToZone after arrival.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Destination")
    FName DestinationZoneID = NAME_None;

    /**
     * World-space position the protagonist snaps to at traversal end.
     * Should be just past the spline's end point so they clear the path geometry.
     * Ignored when DestinationZoneID is set (zone transition repositions the character).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Destination")
    FVector ArrivalPosition = FVector::ZeroVector;

    // ─────────────────────────────────────────────────────────────────────
    // Passive Overrides
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Speed multiplier applied on top of TraversalSpeedMultiplierBase when the
     * protagonist has the Galeborn passive active. Only applies on WindCurrent and
     * RopeBridge path types — VTraversalManager enforces this gate.
     * Default matches TraversalGalbornWindBonus constant (1.3f).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Passives", meta = (ClampMin = "1.0", ClampMax = "3.0"))
    float GalbornBonusSpeed = 1.3f;

    // ─────────────────────────────────────────────────────────────────────
    // Helpers
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the world-space position along the spline at normalized progress [0,1].
     * Uses distance-based sampling for consistent linear speed regardless of keyframe
     * density — equivalent to GetWorldLocationAtDistanceAlongSpline(Alpha * SplineLength).
     */
    UFUNCTION(BlueprintPure, Category = "Traversal|Path")
    FVector GetPositionAtProgress(float Alpha) const;

    /**
     * Returns true if the Galeborn bonus applies to this path type.
     * Only WindCurrent and RopeBridge qualify.
     */
    UFUNCTION(BlueprintPure, Category = "Traversal|Path")
    bool IsGalbornBonusPath() const;
};
