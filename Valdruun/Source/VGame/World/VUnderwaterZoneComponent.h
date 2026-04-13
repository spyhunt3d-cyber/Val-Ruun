#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VUnderwaterZoneComponent.generated.h"

// Forward declarations — full headers in .cpp only.
class UVUnderwaterMovementComponent;
class AVProtagonist;
class AVCompanion;

/**
 * UVUnderwaterZoneComponent
 *
 * Attach this component to the water-arch trigger actor placed at the entrance
 * to every underwater zone (thymerel_approach, thymerel_city,
 * sunken_wound_approach, sunken_wound_arena).
 *
 * HOW IT WORKS
 * ─────────────
 * A collision sphere on the level actor fires OnEnterZoneTrigger (Blueprint) or
 * the level designer calls HandleCharacterEntered/Exited from a Box trigger.
 * This component:
 *   1. Checks VUnderwaterMovementComponent::CheckUnderwaterEligibility()
 *   2. If eligible: calls OnEnterUnderwater() on the protagonist's component
 *   3. Calls UpdateCompanionUnderwaterEligibility() on the protagonist so
 *      all active-party companions receive bForcedEligible if Tidesoul is active
 *   4. Calls OnEnterUnderwater() on each eligible companion's component
 *   5. Shows a one-time hint via Blueprint if the player is ineligible
 *
 * EXIT HANDLING
 * ──────────────
 * When the protagonist crosses the surface-level trigger volume, Blueprint calls
 * HandleCharacterExited(). The component calls OnExitUnderwater() for the
 * protagonist and all companions that are currently underwater.
 *
 * BLUEPRINT SETUP (per water-arch actor)
 * ────────────────────────────────────────
 * 1. Add a Box/Sphere trigger component to the level actor.
 * 2. On overlap begin: call HandleCharacterEntered(HitActor).
 * 3. On overlap end (surface exit trigger at top of water): call HandleCharacterExited(HitActor).
 * 4. Implement OnEligibilityDenied(Protagonist) to show the "Tidestone required" hint.
 *
 * GDD reference: Phase 79 — Underwater Movement & Tidestone System
 */
UCLASS(ClassGroup = "World", meta = (BlueprintSpawnableComponent))
class VGAME_API UVUnderwaterZoneComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UVUnderwaterZoneComponent();

    // ─────────────────────────────────────────────────────────────────────
    // ENTRY / EXIT TRIGGERS
    // (Called by Blueprint overlap events on the water-arch actor)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call this from the water-arch actor's BeginOverlap event when any actor
     * walks into the water trigger volume.
     *
     * Checks eligibility for the protagonist. If eligible, enters underwater
     * state for the protagonist and all eligible companions. If ineligible,
     * fires OnEligibilityDenied so Blueprint can show the Tidestone hint.
     *
     * @param EnteredActor  The actor that triggered the overlap.
     */
    UFUNCTION(BlueprintCallable, Category = "Underwater Zone")
    void HandleCharacterEntered(AActor* EnteredActor);

    /**
     * Call this from the surface-exit trigger (placed at the waterline)
     * when the protagonist breaks the surface.
     *
     * Restores movement speed for the protagonist and all companions currently
     * underwater. Only the protagonist clears the global dispatcher flag.
     *
     * @param ExitedActor  The actor that triggered the exit overlap.
     */
    UFUNCTION(BlueprintCallable, Category = "Underwater Zone")
    void HandleCharacterExited(AActor* ExitedActor);

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the protagonist attempts to enter the water but is ineligible.
     * Blueprint should show a localized hint: "A Tidestone Amulet is required
     * to enter the depths of Thymerel." Only fires once per session per zone.
     *
     * @param Protagonist  The protagonist actor who was denied entry.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Underwater Zone")
    void OnEligibilityDenied(AVProtagonist* Protagonist);

private:

    /**
     * True after OnEligibilityDenied has fired once — prevents the hint from
     * repeating every time the player walks into the trigger without the amulet.
     */
    bool bHintFiredThisSession = false;
};
