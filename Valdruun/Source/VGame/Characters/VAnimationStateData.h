#pragma once

#include "CoreMinimal.h"
#include "VAnimationStateData.generated.h"


/**
 * EVAnimationState
 *
 * Every discrete animation state a Valdruun character can occupy.
 * UVAnimationStateComponent maintains CurrentState and resolves
 * the correct value via UpdateFromCharacter().
 *
 * PRIORITY ORDER (when multiple conditions are true simultaneously)
 * ─────────────────────────────────────────────────────────────────
 * 1. Death           — character HP == 0 (overrides everything)
 * 2. BurstPhase*     — active burst window
 * 3. Swim* / Water*  — bIsUnderwater == true
 * 4. Traversal*      — bIsTraversing == true (non-underwater)
 * 5. Stagger         — bIsStaggered
 * 6. Guard           — bIsGuarding
 * 7. Walk / Idle     — based on MovementSpeed threshold
 *
 * SPINE ANIMATION NAME MAPPING
 * ─────────────────────────────
 * Call UVAnimationStateComponent::GetAnimationNameForState(State)
 * to get the exact FString name to pass to the Spine runtime.
 * Attack names embed the weapon type: "attack_longsword", "attack_shortbow", etc.
 * Shadow variants: bIsShadow=true returns "shadow_idle" / "shadow_walk"
 *                  for Idle and Walk states respectively.
 *
 * GDD reference: § 3.1 — ATB+ System (animation state machine)
 * Phase 60 — Animation State Driver
 */
UENUM(BlueprintType)
enum class EVAnimationState : uint8
{
    // ─ Ground states ──────────────────────────────────────────────────────
    /** Standing still — default out-of-combat resting state. */
    Idle            UMETA(DisplayName = "Idle"),

    /** Walking at normal traversal speed. */
    Walk            UMETA(DisplayName = "Walk"),

    /** Running — higher MovementSpeed threshold than Walk. */
    Run             UMETA(DisplayName = "Run"),

    /** In-combat idle stance — weapon drawn, awaiting turn. */
    CombatStance    UMETA(DisplayName = "Combat Stance"),

    /** Physical attack — animation name includes weapon type suffix. */
    Attack          UMETA(DisplayName = "Attack"),

    /** Spell or skill cast (MAG-based skills). */
    CastSpell       UMETA(DisplayName = "Cast Spell"),

    /** Hit react — plays on Track 1 (overlay). */
    TakeDamage      UMETA(DisplayName = "Take Damage"),

    /** Stagger state — enemy-only, loses next turn. */
    Stagger         UMETA(DisplayName = "Stagger"),

    /** Guard stance — reduces damage received; parry-capable classes only. */
    Guard           UMETA(DisplayName = "Guard"),

    /** Death — HP == 0. Plays once; character stays in this state. */
    Death           UMETA(DisplayName = "Death"),

    /** Post-battle celebration (plays after all enemies defeated). */
    Victory         UMETA(DisplayName = "Victory"),

    /** NPC interaction or chest open animation. */
    Interact        UMETA(DisplayName = "Interact"),

    /** Sleeping at camp / inn. */
    Sleep           UMETA(DisplayName = "Sleep"),


    // ─ Burst Phase states ─────────────────────────────────────────────────
    /** Burst bar hits 100 — entry flash animation (plays once). */
    BurstPhaseEntry  UMETA(DisplayName = "Burst Phase Entry"),

    /** Active burst window — looping burst idle. */
    BurstPhaseActive UMETA(DisplayName = "Burst Phase Active"),

    /** Burst window closing — exit animation (plays once). */
    BurstPhaseExit   UMETA(DisplayName = "Burst Phase Exit"),


    // ─ Underwater states ──────────────────────────────────────────────────
    /** Treading water, no movement. Requires bIsUnderwater == true. */
    SwimIdle        UMETA(DisplayName = "Swim Idle"),

    /** Swimming in a direction. */
    SwimMove        UMETA(DisplayName = "Swim Move"),

    /** In-combat swim stance. */
    SwimCombat      UMETA(DisplayName = "Swim Combat"),

    /** Underwater melee or ranged attack. */
    SwimAttack      UMETA(DisplayName = "Swim Attack"),

    /** Underwater spell cast. */
    SwimCast        UMETA(DisplayName = "Swim Cast"),

    /** Underwater hit react (Track 1 overlay). */
    SwimHit         UMETA(DisplayName = "Swim Hit"),

    /** Transition from surface to underwater. Plays once on entry. */
    WaterEntry      UMETA(DisplayName = "Water Entry"),

    /** Transition from underwater back to surface. Plays once on exit. */
    WaterExit       UMETA(DisplayName = "Water Exit"),


    // ─ Traversal states ───────────────────────────────────────────────────
    /** Climbing a vertical surface or cliff face. */
    ClimbUp         UMETA(DisplayName = "Climb Up"),

    /** Descending a vertical surface. */
    ClimbDown       UMETA(DisplayName = "Climb Down"),

    /** Crossing a rope or horizontal cable. */
    RopeCross       UMETA(DisplayName = "Rope Cross"),

    /** Aerial glide — wind-carried traversal (Aethori zones).
     *  Galeborn secondary passive plays "wind_float_fast" instead. */
    WindFloat       UMETA(DisplayName = "Wind Float"),

    /** Riding a lift or gondola platform. */
    LiftRide        UMETA(DisplayName = "Lift Ride"),

    /** Climbing ancient roots or overgrown ruins. */
    RootClimb       UMETA(DisplayName = "Root Climb"),

    /** Traversing icy ledges — careful foot-placement animation. */
    IceLedge        UMETA(DisplayName = "Ice Ledge"),

    /** Shadow protagonist descending from a high point (narrative moment). */
    ShadowDescend   UMETA(DisplayName = "Shadow Descend"),

    /** Waiting at a traversal waypoint (looping idle for traversal contexts). */
    TraversalIdle   UMETA(DisplayName = "Traversal Idle")
};
