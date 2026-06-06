// VQuestWaypointSubsystem.h
//
// UGameInstanceSubsystem that manages quest waypoint actors in the world.
// Listens to VQuestManager for objective changes, finds the matching
// AVQuestWaypointActor in the level, and tells the compass HUD widget
// which direction to point.
//
// DESIGN
// ──────
// One subsystem manages all waypoints — actors themselves stay dumb
// (pure positional markers). This follows the same pattern as
// VSpawnManager controlling VSpawnVolume actors.
//
// COMPASS VS 3D MARKER
// ────────────────────
// GDD §5.2: Valdruun uses compass direction hints, not floating yellow
// quest markers. This subsystem provides:
//   • GetActiveWaypointWorldLocation() — for compass arrow direction math
//   • GetActiveZoneHintName()          — for cross-zone text ("Head to Fraterna")
//   • GetActiveWaypointZoneID()        — so compass can check current zone
//   • OnWaypointProximityReached       — fires when protagonist arrives
//
// ZONE CROSS-ZONE LOGIC
// ──────────────────────
// VQuestWaypointWidget compares GetActiveWaypointZoneID() with
// VZoneManager::GetCurrentZoneID(). If zones differ, it shows the
// ZoneHintName text and hides the directional arrow. This subsystem
// provides the data; the widget drives the display.
//
// Phase 107 — Quest Waypoint System

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VQuestWaypointSubsystem.generated.h"

// Forward declarations
class AVQuestWaypointActor;
class UVQuestManager;


// Fires when the protagonist enters the active waypoint's proximity radius.
// Blueprint compass widget binds this to play the "you're here" pulse animation.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnWaypointProximityReached, FName, WaypointID);

// Fires when the active waypoint changes (objective advanced, quest changed, etc.)
// Blueprint compass widget rebinds its display on this event.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnActiveWaypointChanged,
    FName, NewWaypointID,    // NAME_None = no active waypoint (hide compass arrow)
    FName, NewZoneID);       // Which zone the new waypoint is in


/**
 * UVQuestWaypointSubsystem
 *
 * Manages the active quest waypoint. Finds the level-placed AVQuestWaypointActor
 * that matches the current tracked objective's WaypointActorID, activates it,
 * and feeds location/zone data to the compass HUD.
 *
 * Blueprint access: GetGameInstance() → GetSubsystem<UVQuestWaypointSubsystem>()
 * Or query from VQuestWaypointWidget's cached pointer (set in NativeConstruct).
 *
 * Phase 107 — Quest Waypoint System
 */
UCLASS()
class VGAME_API UVQuestWaypointSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // QUERY — called by VQuestWaypointWidget for compass math
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the world-space location of the active waypoint actor.
     * VQuestWaypointWidget uses this to compute the compass arrow angle.
     * Returns FVector::ZeroVector if no waypoint is currently active.
     */
    UFUNCTION(BlueprintPure, Category = "Quest|Waypoint")
    FVector GetActiveWaypointWorldLocation() const;

    /**
     * Returns the WaypointID of the active waypoint.
     * NAME_None = no waypoint active (objective has no map marker, or no quest tracked).
     */
    UFUNCTION(BlueprintPure, Category = "Quest|Waypoint")
    FName GetActiveWaypointID() const { return ActiveWaypointID; }

    /**
     * Returns the ZoneID the active waypoint is located in.
     * Compare against VZoneManager::GetCurrentZoneID() to decide whether
     * to show the directional arrow or the cross-zone hint text.
     * NAME_None = waypoint has no zone restriction (always show arrow).
     */
    UFUNCTION(BlueprintPure, Category = "Quest|Waypoint")
    FName GetActiveWaypointZoneID() const { return ActiveWaypointZoneID; }

    /**
     * Returns the human-readable zone hint text for cross-zone objectives.
     * e.g. FText "Head to Fraterna" when the player is in the wrong zone.
     * Empty FText if the current zone matches the waypoint zone (show arrow instead).
     */
    UFUNCTION(BlueprintPure, Category = "Quest|Waypoint")
    FText GetActiveZoneHintName() const { return ActiveZoneHintName; }

    /**
     * Returns true if there is an active waypoint to navigate to.
     * Blueprint compass widget calls this to decide whether to show itself.
     */
    UFUNCTION(BlueprintPure, Category = "Quest|Waypoint")
    bool HasActiveWaypoint() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the protagonist enters the active waypoint's proximity radius.
     * Blueprint compass widget binds this to play the "destination reached" pulse.
     */
    UPROPERTY(BlueprintAssignable, Category = "Quest|Waypoint")
    FVOnWaypointProximityReached OnWaypointProximityReached;

    /**
     * Fires when the tracked objective changes (new quest, objective advanced).
     * Blueprint compass widget rebinds its display data when this fires.
     * NewWaypointID == NAME_None means hide the compass arrow entirely.
     */
    UPROPERTY(BlueprintAssignable, Category = "Quest|Waypoint")
    FVOnActiveWaypointChanged OnActiveWaypointChanged;


    // ─────────────────────────────────────────────────────────────────────
    // MANUAL CONTROL (for BP-driven quest systems)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Forces the subsystem to re-scan the level and activate the waypoint
     * that matches the given WaypointActorID. Call this after placing a new
     * waypoint actor at runtime (e.g. from a Blueprint scripted sequence).
     * Pass NAME_None to hide the compass arrow (no active waypoint).
     */
    UFUNCTION(BlueprintCallable, Category = "Quest|Waypoint")
    void SetActiveWaypointByID(FName WaypointActorID, FName ZoneID, FText ZoneHint);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The ID of the currently active waypoint. NAME_None = none active. */
    FName ActiveWaypointID = NAME_None;

    /** Zone the active waypoint is in. NAME_None = no zone restriction. */
    FName ActiveWaypointZoneID = NAME_None;

    /** Human-readable cross-zone hint. Empty = same zone, show arrow. */
    FText ActiveZoneHintName;

    /**
     * Weak pointer to the currently active AVQuestWaypointActor.
     * Weak because the actor is placed in the level (not owned by this subsystem)
     * and may be destroyed or GC'd during a level transition.
     */
    TWeakObjectPtr<AVQuestWaypointActor> ActiveWaypointActor;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Deactivates the previous waypoint actor (if any) and activates the new one.
     * Handles the full transition: deactivate old → clear state → find new actor
     * by WaypointID → activate it → bind proximity delegate → broadcast changed.
     *
     * Called by OnTrackedQuestObjectiveChanged (from VQuestManager) and
     * by SetActiveWaypointByID (manual control).
     */
    void TransitionToWaypoint(FName NewWaypointID, FName ZoneID, FText ZoneHint);

    /**
     * Iterates all AVQuestWaypointActors in the current world (those with the
     * "QuestWaypoint" actor tag) and returns the first one whose WaypointID
     * matches the given ID. Returns nullptr if not found.
     *
     * Uses TActorIterator — called only on objective change, not every frame.
     */
    AVQuestWaypointActor* FindWaypointActorByID(FName WaypointID) const;

    /**
     * Bound to the active AVQuestWaypointActor::OnProximityReached.
     * Re-broadcasts OnWaypointProximityReached upward so Blueprint can respond.
     */
    UFUNCTION()
    void HandleWaypointProximityReached(FName WaypointID);

    /**
     * Bound to VQuestManager::OnTrackedQuestChanged.
     * Reads the quest's current active objective index, looks up
     * ObjectiveLocations[index], and calls TransitionToWaypoint().
     *
     * VQuestManager broadcasts this when the player changes which quest
     * is tracked OR when an objective advances (which also re-broadcasts
     * because the tracked quest is still the same quest — the
     * active objective index changes).
     */
    UFUNCTION()
    void HandleTrackedQuestChanged(FName QuestID);
};
