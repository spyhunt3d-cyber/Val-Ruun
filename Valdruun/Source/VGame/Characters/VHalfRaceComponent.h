#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VHalfRaceComponent.generated.h"


/**
 * UVHalfRaceComponent
 *
 * An ActorComponent that manages the dual racial passive system for the protagonist.
 * Attach to AVProtagonist only — companions have fixed racial passives handled
 * via their class stat profiles, not this component.
 *
 * THE TWO-PASSIVE SYSTEM (GDD § 5.2)
 * ────────────────────────────────────
 * The protagonist has two racial passives:
 *
 * PRIMARY PASSIVE — from PrimaryRace (chosen on Character Creation Screen 1).
 *   Active from the START of the game, before character creation resolves
 *   (the protagonist's racial traits exist even in shadow form).
 *
 * SECONDARY PASSIVE — from SecondaryRace / HalfRaceType (Screen 2).
 *   Dormant until Level 15. At Level 15, AVProtagonist::ApplyLandmarkBonus()
 *   calls ActivateSecondaryPassive(), and it becomes permanently active.
 *
 * HOW PASSIVES ARE APPLIED
 * ─────────────────────────
 * AVBaseCharacter::GetStatWithModifiers() should call
 * HalfRaceComponent->ApplyRacialModifiers(InOutStats) to fold in all active
 * racial bonuses. Stat-modifying passives are additive on top of equipment
 * and difficulty multipliers.
 *
 * Non-stat passives (dodge chance, bonus action, etc.) are read as query
 * functions: GetDodgeChanceBonus(), HasBonusActionAtFullHP(), etc.
 * The combat system reads these at the moment they are needed.
 *
 * RACE → PASSIVE MAPPING  (GDD § 5.3, VGameConstants.h for values)
 * ─────────────────────────────────────────────────────────────────
 * Primary passives (full race):
 *   Rimvael     — Ice resistance (flat RES bonus vs Ice damage)
 *   Aethori     — Wind stride (flat SPD bonus)
 *   Maren       — Tidal grace (Water resistance + minor RES vs all)
 *   Embral      — Ashblood base (Fire dealt +6%, Fire taken -10%)
 *   Dwarf       — Stonemarked base (flat DEF bonus, lower value than half-race)
 *   LuminaeFae  — Auric glow (Light resistance, minor HP bonus)
 *   Umbrel      — Shadow veil (Shadow resistance, minor evasion)
 *   Ferali      — Beastkin vigor (flat ATK bonus, minor HP bonus)
 *
 * Secondary passives (half-race — activate at Level 15):
 *   Frostkin    — Ice immunity (full; replaces Ice resistance from Rimvael primary)
 *   Galeborn    — Gale step (enhanced SPD + first turn initiative bonus)
 *   Tidesoul    — Phase dodge (TidesoulPhaseDodgeChance = 15% physical dodge)
 *   Ashblood    — Full Ashblood (AshbloodFireDamageBonus +12%, AshbloodFireResistance -20%)
 *   Stonemarked — Full Stonemarked (StonemarkedDefenseBonus flat DEF +18)
 *   Glimmerborn — Bonus action at full HP (GlimbornFullHPBonusActions = +1 Quick Action)
 *   Veilborn    — Shadow step (enhanced Shadow resistance + first action surprise bonus)
 *   Wildheart   — Primal Surge (ATK+25% DEF+25% for 2 turns when HP < 30%)
 *
 * GDD reference:       § 5.2 — Race / Half-Race Passives
 * ARCHITECTURE.md ref: § 3 — VHalfRaceComponent
 */
UCLASS(ClassGroup = "Character", meta = (BlueprintSpawnableComponent))
class VGAME_API UVHalfRaceComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVHalfRaceComponent();

protected:

    /**
     * Called at game start. Validates that Initialize() was called after
     * character creation. Logs a warning if the component is uninitialized.
     */
    virtual void BeginPlay() override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the protagonist's primary and secondary races after character creation completes.
     * Called by AVProtagonist::CompleteCharacterCreation().
     *
     * Activates the primary passive immediately.
     * The secondary passive remains dormant until ActivateSecondaryPassive() is called at Lv15.
     *
     * @param InPrimaryRace    The full race (Screen 1 of character creation).
     * @param InSecondaryRace  The half-race variant (Screen 2 of character creation).
     */
    UFUNCTION(BlueprintCallable, Category = "Racial Passives")
    void Initialize(EVRaceType InPrimaryRace, EVHalfRaceType InSecondaryRace);

    /**
     * Permanently activate the secondary (half-race) passive.
     * Called by AVProtagonist::ApplyLandmarkBonus(15) exactly once at Level 15.
     *
     * No-op if already active (safe to call multiple times).
     * Logs a warning if Initialize() was not called first.
     */
    UFUNCTION(BlueprintCallable, Category = "Racial Passives")
    void ActivateSecondaryPassive();

    /**
     * Returns true if Initialize() has been called (character creation is complete).
     * Callers that read racial modifiers should check this first — uninitialized
     * passives return zeroed modifiers.
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    bool IsInitialized() const;

    /**
     * Returns true if the secondary (half-race) passive is currently active.
     * Active at Level 15 and permanently thereafter.
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    bool IsSecondaryPassiveActive() const;


    // ─────────────────────────────────────────────────────────────────────
    // STAT MODIFIERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply all active racial stat modifiers to the provided stats struct.
     * Called by AVBaseCharacter::GetStatWithModifiers().
     *
     * Modifies in place: DEF, SPD, ATK, MAG, RES based on which passives are active.
     * Only applies modifiers for passives that are currently active —
     * secondary passives are skipped until ActivateSecondaryPassive() is called.
     *
     * @param InOutStats  The stats struct to modify. Modified in place.
     */
    UFUNCTION(BlueprintCallable, Category = "Racial Passives")
    void ApplyRacialModifiers(FVCharacterStats& InOutStats) const;


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE QUERIES (non-stat passives)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the protagonist's physical dodge chance bonus from racial passives.
     * Non-zero only for Tidesoul (secondary passive) = TidesoulPhaseDodgeChance (0.15).
     *
     * The action resolver reads this when a physical attack targets the protagonist:
     *   if (FMath::FRand() < HalfRaceComp->GetDodgeChanceBonus()) — miss the hit.
     *
     * Returns 0.0 if the passive is not active or race doesn't grant dodge.
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    float GetDodgeChanceBonus() const;

    /**
     * Returns true if the protagonist gets a bonus Quick Action at the start
     * of their turn when they are at full HP (Glimmerborn secondary passive).
     * Value = GlimbornFullHPBonusActions (1 extra Quick Action per turn).
     *
     * VCombatComponent reads this in BeginTurn() to grant the extra action slot.
     * Returns false if the passive is not active.
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    bool HasBonusActionAtFullHP() const;

    /**
     * Returns true if Primal Surge should be active this turn.
     * Wildheart (Half-Ferali) secondary passive: triggers when HP < 30%.
     *
     * When active, ApplyRacialModifiers() already includes the ATK and DEF buffs
     * (PrimalSurgeStatBonus = +25% ATK and DEF). This query is separate so
     * Blueprint can show a visual "Surge" indicator on the protagonist's portrait.
     *
     * Returns false if the passive is not active or HP condition is not met.
     *
     * @param CurrentHPPercent  Current HP as a fraction (0.0–1.0). Pass from GetHPPercent().
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    bool IsPrimalSurgeActive(float CurrentHPPercent) const;

    /**
     * Returns the protagonist's current primary race.
     * NAME_None equivalent is EVRaceType::Rimvael before initialization.
     * Only valid after Initialize() is called.
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    EVRaceType GetPrimaryRace() const;

    /**
     * Returns the protagonist's current secondary (half) race.
     * Only valid after Initialize() is called.
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    EVHalfRaceType GetSecondaryRace() const;

    /**
     * Returns true if the Tidesoul secondary racial passive is currently active.
     * True only when IsSecondaryPassiveActive() == true AND the secondary race
     * is EVHalfRaceType::Tidesoul.
     *
     * VUnderwaterMovementComponent reads this for eligibility checks.
     * Tidesoul protagonists also extend underwater protection to all active
     * companions via AVProtagonist::UpdateCompanionUnderwaterEligibility().
     *
     * Phase 79 — Underwater Movement & Tidestone System
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    bool IsTidesoulActive() const;

    /**
     * Returns true if the protagonist's PRIMARY race is full Maren.
     * Full Maren protagonists can enter underwater zones without a Tidestone Amulet
     * and receive a +10% movement speed bonus underwater
     * (UnderwaterMovementSpeedMaren = 1.10).
     *
     * This is a primary race check only — no level gate and no
     * ActivateSecondaryPassive() required.
     *
     * Phase 79 — Underwater Movement & Tidestone System
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    bool IsFullMarenRace() const;

    /**
     * Returns true if the Galeborn secondary racial passive is currently active.
     * Galeborn applies a +30% traversal speed bonus on WindCurrent and RopeBridge
     * path types (TraversalGalbornWindBonus = 1.3f).
     *
     * Mirrors IsTidesoulActive() exactly — secondary passive must be unlocked
     * (ActivateSecondaryPassive() called at Level 15) for this to return true.
     *
     * Phase 80 — Guided Traversal System
     */
    UFUNCTION(BlueprintPure, Category = "Racial Passives")
    bool IsGalebornActive() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called immediately after ActivateSecondaryPassive() succeeds.
     * Implement in Blueprint to:
     *   • Play the racial awakening visual effect on the protagonist.
     *   • Display a one-line passive description in the HUD notification area.
     *   • Play the half-race unlock audio sting.
     *
     * @param SecondaryRace  The half-race whose passive just activated.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Racial Passives")
    void OnSecondaryPassiveActivated(EVHalfRaceType InSecondaryRace);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The full race chosen at character creation.
     * Determines the primary passive (always active after Initialize()).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Racial Passives", meta = (AllowPrivateAccess = "true"))
    EVRaceType PrimaryRace = EVRaceType::Rimvael;

    /**
     * The half-race variant chosen at character creation.
     * Determines the secondary passive (active at Level 15).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Racial Passives", meta = (AllowPrivateAccess = "true"))
    EVHalfRaceType SecondaryRace = EVHalfRaceType::Frostkin;

    /**
     * True after Initialize() has been called (character creation complete).
     * Prevents passives from applying before the player has chosen their race.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Racial Passives", meta = (AllowPrivateAccess = "true"))
    bool bIsInitialized = false;

    /**
     * True after ActivateSecondaryPassive() is called at Level 15.
     * Once true, never set back to false.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Racial Passives", meta = (AllowPrivateAccess = "true"))
    bool bSecondaryPassiveActive = false;
};
