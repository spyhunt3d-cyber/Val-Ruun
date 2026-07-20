// VQuestWaypointActor.h
//
// A level-placed actor that marks a quest objective location.
// Placed by the level designer in the editor at the exact world-space
// position the player needs to travel to.
//
// DESIGN
// ──────
// Each waypoint actor has a WaypointID (FName tag) that matches an entry
// in VQuestData::ObjectiveLocations[i].WaypointActorID.
// VQuestWaypointSubsystem activates the correct actor when the tracked
// objective advances.
//
// COMPONENTS
// ──────────
// • UBillboardComponent — editor-visible sprite so designers can see placement
//   in the viewport. Hidden at runtime.
// • USphereComponent — proximity trigger. VQuestWaypointSubsystem receives
//   OnProximityReached when the protagonist enters WaypointProximityRadius.
//   The subsystem fires OnWaypointProximityReached so Blueprint can pulse the
//   compass arrow and optionally play a "you're here" chime.
//
// RUNTIME VISIBILITY
// ──────────────────
// The actor itself is invisible at runtime — it is a pure positional marker.
// VQuestWaypointSubsystem reads its location and tells the compass HUD widget
// which direction to point. There is no in-world 3D marker by design
// (GDD §5.2 — Valdruun uses compass hints, not floating yellow markers).
//
// Phase 107 — Quest Waypoint System

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VQuestWaypointActor.generated.h"

// Forward declarations
class UBillboardComponent;
class USphereComponent;


// Fires when the protagonist enters WaypointProximityRadius around this actor.
// VQuestWaypointSubsystem is bound to this and broadcasts its own delegate upward.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnQuestWaypointActorProximityReached, FName, WaypointID);


/**
 * AVQuestWaypointActor
 *
 * Invisible level marker for a quest objective location.
 * Place one per objective in the world. Set WaypointID to match the
 * corresponding FVQuestObjectiveLocation::WaypointActorID in the quest DataAsset.
 *
 * VQuestWaypointSubsystem manages show/hide and reads WorldLocation.
 *
 * Phase 107 — Quest Waypoint System
 */
UCLASS(HideCategories=(Input, Physics, Replication, Rendering, Actor), meta=(DisplayName="Quest Waypoint"))
class VGAME_API AVQuestWaypointActor : public AActor
{
    GENERATED_BODY()

public:

    AVQuestWaypointActor();


    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Must match FVQuestObjectiveLocation::WaypointActorID in the quest DataAsset.
     * VQuestWaypointSubsystem uses this to find the correct actor when an
     * objective changes.
     *
     * Convention: "QuestID_ObjectiveIndex" (e.g. "TheMissingMiller_02" for
     * the third objective in TheMissingMiller).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
    FName WaypointID;


    // ─────────────────────────────────────────────────────────────────────
    // PROXIMITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Radius (in cm) around this actor's location where the protagonist is
     * considered "close enough" to trigger OnProximityReached.
     * Default: WaypointProximityRadius from VGameConstants.h (800 cm = 8m).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint",
              meta = (ClampMin = "100.0", UIMin = "100.0"))
    float ProximityRadius = 800.0f;

    /**
     * Fires when the protagonist enters ProximityRadius.
     * VQuestWaypointSubsystem is bound to this and broadcasts OnWaypointProximityReached
     * upward so Blueprint compass can play a "destination reached" pulse.
     */
    UPROPERTY(BlueprintAssignable, Category = "Waypoint")
    FVOnQuestWaypointActorProximityReached OnProximityReached;


    // ─────────────────────────────────────────────────────────────────────
    // ACTIVATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by VQuestWaypointSubsystem when this is the active objective's waypoint.
     * Activates the proximity sphere so it starts firing overlaps.
     * The actor remains invisible at runtime — only the sphere trigger changes.
     */
    UFUNCTION(BlueprintCallable, Category = "Waypoint")
    void ActivateWaypoint();

    /**
     * Called by VQuestWaypointSubsystem when this waypoint is no longer active.
     * Deactivates the proximity sphere to avoid spurious callbacks.
     */
    UFUNCTION(BlueprintCallable, Category = "Waypoint")
    void DeactivateWaypoint();

    /**
     * Returns true if this waypoint is currently the active one.
     * Blueprint compass widget can query this for initial setup.
     */
    UFUNCTION(BlueprintPure, Category = "Waypoint")
    bool IsWaypointActive() const { return bIsActive; }


protected:

    virtual void BeginPlay() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // COMPONENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Editor-only sprite so level designers can see where the waypoint is.
     * Hidden at runtime (bHiddenInGame = true).
     */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UBillboardComponent> BillboardComp;

    /**
     * Proximity trigger sphere. Inactive by default — ActivateWaypoint() enables
     * overlaps; DeactivateWaypoint() disables them.
     * Fires HandleProximityOverlap when the protagonist enters the radius.
     */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<USphereComponent> ProximitySphere;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Whether this waypoint is currently active (proximity sphere enabled). */
    bool bIsActive = false;


    // ─────────────────────────────────────────────────────────────────────
    // OVERLAP HANDLER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to ProximitySphere::OnComponentBeginOverlap in BeginPlay().
     * Checks that the overlapping actor is the protagonist before firing
     * OnProximityReached to avoid NPC triggers.
     */
    UFUNCTION()
    void HandleProximityOverlap(
        UPrimitiveComponent* OverlappedComp,
        AActor*              OtherActor,
        UPrimitiveComponent* OtherComp,
        int32                OtherBodyIndex,
        bool                 bFromSweep,
        const FHitResult&    SweepResult);
};
