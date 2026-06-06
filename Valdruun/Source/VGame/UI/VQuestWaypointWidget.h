// VQuestWaypointWidget.h
//
// HUD compass widget that shows the player which direction to travel for
// the current quest objective.
//
// DESIGN
// ──────
// GDD §5.2 specifies compass hints, not floating 3D quest markers.
// This widget shows a directional arrow at the edge of the screen
// (a "radar-edge" compass style) rotated toward the active waypoint.
//
// TWO DISPLAY MODES
// ──────────────────
// Arrow mode:  Player is in the same zone as the objective.
//              Widget shows a rotating directional arrow + distance text.
// Hint mode:   Player is in a different zone.
//              Widget shows the ZoneHintName text ("Head to Fraterna")
//              and hides the arrow — can't give a compass bearing
//              across zone boundaries.
//
// UPDATING
// ────────
// Arrow angle is computed every WaypointArrowUpdateInterval seconds
// (constant in VGameConstants.h) via a repeating FTimerHandle.
// The angle is projected from protagonist forward vector vs. direction
// to waypoint so it works regardless of camera rotation.
// The update timer is paused during dialogue (VGameSpeedManager lock).
//
// BLUEPRINT RESPONSIBILITY
// ────────────────────────
// C++ computes angle, distance, and mode — Blueprint animates the
// arrow graphic, formats text, and handles show/hide transitions.
//
// Phase 107 — Quest Waypoint System

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VQuestWaypointWidget.generated.h"

// Forward declarations
class UVQuestWaypointSubsystem;


/**
 * UVQuestWaypointWidget
 *
 * Compass HUD widget for quest waypoint direction.
 * Blueprint subclass: WBP_QuestWaypointCompass
 *
 * Displays:
 *   • Directional arrow (same-zone mode) with angle and distance text
 *   • Zone hint text (cross-zone mode) — "Head to Fraterna"
 *   • Hidden entirely when no waypoint is active (no tracked quest or
 *     objective is a waypoint-free type like "Wait until nightfall")
 *
 * Phase 107 — Quest Waypoint System
 */
UCLASS(Abstract)
class VGAME_API UVQuestWaypointWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // C++ calls these — Blueprint implements the visuals
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the compass arrow updates its angle.
     * Blueprint should rotate the arrow graphic to AngleDegrees.
     *
     * @param AngleDegrees  Clockwise degrees from screen top toward the waypoint.
     *                      0 = directly ahead, 90 = right, 180/-180 = behind.
     * @param DistanceMeters  Distance to waypoint in meters (world units / 100).
     *                        Blueprint can display "~42m" next to the arrow.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Waypoint")
    void OnCompassArrowUpdated(float AngleDegrees, float DistanceMeters);

    /**
     * Called when entering arrow mode (same zone as the waypoint).
     * Blueprint should show the arrow graphic and hide the hint text.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Waypoint")
    void OnArrowModeActivated();

    /**
     * Called when entering hint mode (player is in a different zone).
     * Blueprint should hide the arrow graphic and show HintText.
     *
     * @param HintText  e.g. "Head to Fraterna" — show this in the compass bar.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Waypoint")
    void OnHintModeActivated(const FText& HintText);

    /**
     * Called when there is no active waypoint.
     * Blueprint should hide the entire compass widget.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Waypoint")
    void OnWaypointHidden();

    /**
     * Called when the protagonist enters the active waypoint's proximity.
     * Blueprint should play a "destination reached" pulse animation and
     * optionally play a short chime sound (per GDD §5.2).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Waypoint")
    void OnProximityReached();


    // ─────────────────────────────────────────────────────────────────────
    // QUERY (for Blueprint read-only access)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the last computed angle to the waypoint in degrees.
     * Blueprint can read this directly if needed (e.g. for a minimap indicator).
     */
    UFUNCTION(BlueprintPure, Category = "Waypoint")
    float GetLastCompassAngle() const { return LastCompassAngle; }

    /**
     * Returns the last computed distance to the waypoint in meters.
     */
    UFUNCTION(BlueprintPure, Category = "Waypoint")
    float GetLastDistanceMeters() const { return LastDistanceMeters; }

    /**
     * True if the widget is in arrow mode (same zone), false if in hint mode.
     */
    UFUNCTION(BlueprintPure, Category = "Waypoint")
    bool IsInArrowMode() const { return bIsInArrowMode; }


protected:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM CACHE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached pointer to the waypoint subsystem. Set in NativeConstruct. */
    TObjectPtr<UVQuestWaypointSubsystem> CachedWaypointSubsystem;


    // ─────────────────────────────────────────────────────────────────────
    // UPDATE TIMER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Repeating timer that drives the compass angle update.
     * Ticks every WaypointArrowUpdateInterval seconds (VGameConstants.h).
     * Paused by VGameSpeedManager during dialogue lock states.
     */
    FTimerHandle CompassUpdateTimerHandle;

    /** Called each timer tick to recompute the compass angle and distance. */
    void TickCompassUpdate();


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Last angle computed by TickCompassUpdate(), in clockwise degrees from north. */
    float LastCompassAngle = 0.0f;

    /** Last distance to waypoint in meters. */
    float LastDistanceMeters = 0.0f;

    /** True when in arrow mode (same zone), false when in cross-zone hint mode. */
    bool bIsInArrowMode = false;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to UVQuestWaypointSubsystem::OnActiveWaypointChanged.
     * Fires when the tracked objective changes — switches mode and restarts
     * the update timer if needed.
     */
    UFUNCTION()
    void HandleActiveWaypointChanged(FName NewWaypointID, FName NewZoneID);

    /**
     * Bound to UVQuestWaypointSubsystem::OnWaypointProximityReached.
     * Fires the OnProximityReached BIE so Blueprint can play its animation.
     */
    UFUNCTION()
    void HandleProximityReached(FName WaypointID);
};
