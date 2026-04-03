#pragma once

#include "CoreMinimal.h"
#include "AI/VEnemyCharacter.h"
#include "VRiftbornCharacter.generated.h"


/**
 * AVRiftbornCharacter
 *
 * Extends AVEnemyCharacter with the Nullrift aura — a passive ability that
 * pulses NullriftStack onto every alive party member at the start of each
 * Riftborn character's turn.
 *
 * WHAT IS A RIFTBORN ENEMY?
 * ──────────────────────────
 * Riftborn are creatures that have been consumed and warped by the Nullrift
 * corruption spreading from the Nine Null Anchors. They appear in zones with
 * high Nullrift levels (VLeyLineSubsystem) and serve as environmental hazards
 * as much as combat threats — the aura punishes the party for letting the
 * fight drag out, pushing them toward Break mechanics and quick kills.
 *
 * THE NULLRIFT AURA
 * ──────────────────
 * At the start of each Riftborn turn (OnTurnBegun fires), the aura applies
 * exactly 1 NullriftStack to every alive party member in the TurnQueue.
 *
 * NullriftStack effects (from VStatusEffectManager / VGameConstants.h):
 *   • Each stack: all stats multiplied by (1 - 0.20) = ×0.80
 *   • Stacks cap at 5 (NullriftMaxStacks = 5)
 *   • At 5 stacks: full Nullrift corruption (special visual state)
 *   • Cleared by: Nullward Tonic (all stacks), Bloodrite Nulldrain (1 stack)
 *
 * DIFFICULTY INTERACTION
 * ───────────────────────
 * On The Woven Path (Easy): the aura fires normally — Nullrift mechanics are
 * present on all difficulties to teach players the system. The lower enemy
 * HP (×0.70) means fights end faster, limiting total aura pulses.
 *
 * On The Nullborn (Hard): stacks accumulate to 5 faster, and with 80% party HP
 * there is very little room for error. Players must Break Riftborn enemies quickly.
 *
 * BLUEPRINT HOOKS
 * ────────────────
 * OnNullriftAuraPulsed() fires immediately after applying stacks.
 * Implement in Blueprint to play the aura VFX (silver-black motes radiating
 * from the Riftborn and landing on each party member's sprite).
 *
 * GDD reference:       § 3.5 — Riftborn Enemy Type, Nullrift Corruption
 * ARCHITECTURE.md ref: § 5 — AI Module, AVRiftbornCharacter
 */
UCLASS()
class VALDRUUN_API AVRiftbornCharacter : public AVEnemyCharacter
{
    GENERATED_BODY()

public:

    AVRiftbornCharacter();

protected:

    /**
     * After Super::BeginPlay() runs InitializeFromData(), bind the Nullrift aura
     * to CombatComponent->OnTurnBegun so it fires automatically each turn.
     *
     * Also validates that the assigned EnemyDataAsset->bIsRiftborn is true —
     * using AVRiftbornCharacter with a non-Riftborn data asset is a config error.
     */
    virtual void BeginPlay() override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called immediately after the Nullrift aura applies stacks to the party.
     *
     * Implement in Blueprint to:
     *   • Play the aura pulse particle effect (silver-black motes).
     *   • Flash a NullriftStack indicator on each affected party member's HUD portrait.
     *   • Play the Nullrift corruption audio sting.
     *
     * The effect should be brief — it fires at the start of every Riftborn turn,
     * so it should not block action or feel repetitive.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Riftborn")
    void OnNullriftAuraPulsed();


private:

    // ─────────────────────────────────────────────────────────────────────
    // AURA LOGIC
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to CombatComponent->OnTurnBegun.
     * Fires at the start of this Riftborn's turn.
     *
     * If the character is this Riftborn (Character == this), applies 1 NullriftStack
     * to every alive party member found in the TurnQueue.
     *
     * Guards:
     *   • Only fires for this Riftborn's turn (Character == this check).
     *   • Skips dead or null entries in the TurnQueue.
     *   • Skips enemy characters (Cast<AVEnemyCharacter> != nullptr).
     *   • Skips party members whose StatusEffectManager is null.
     *
     * @param Character  The character whose turn just began.
     */
    UFUNCTION()
    void ApplyNullriftAura(AVBaseCharacter* Character);
};
