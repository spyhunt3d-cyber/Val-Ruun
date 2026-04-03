#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"                    // EVHalfRaceType, EVStatusEffect, FVCharacterStats
#include "VHalfRacePassiveManager.generated.h"

// Forward declarations — full headers in the .cpp.
class AVProtagonist;
class UVStatusEffectManager;
class UVBuffStackManager;
class UVCombatComponent;
class UVVeilboundDetectionSystem;


/**
 * UVHalfRacePassiveManager
 *
 * Actor component that implements the full executable logic for all 8 half-race
 * passives on the protagonist. Attach to AVProtagonist ONLY.
 *
 * WHAT THIS DOES vs VHALFRACECOMPONENT
 * ──────────────────────────────────────
 * UVHalfRaceComponent (Phase 5): handles basic stat modifier application
 *   (ApplyRacialModifiers) and simple phase activation tracking.
 * UVHalfRacePassiveManager (Phase 52): handles COMPLEX CONDITIONAL LOGIC —
 *   immunity checks, chance-based dodges, triggered effects, once-per-battle
 *   abilities, HP-threshold responses, and the Voryn fight interaction.
 *
 * Both components co-exist on the protagonist. VHalfRaceComponent handles
 * the stat side; this component handles the behaviour side.
 *
 * THE TWO PHASES
 * ──────────────
 * Phase 1 passive: active from character creation (call InitializePassives()).
 * Phase 2 passive: activates at Level 15 (call ActivatePhase2()).
 * bHalfRaceDualActive becomes true when BOTH phases are simultaneously active —
 * this is the flag VorynAI checks when it tries to copy the dual passive.
 *
 * ALL 8 HALF-RACE PASSIVES
 * ─────────────────────────
 *
 *   Frostkin (half-Rimvael) — Cold Clarity:
 *     Phase 1: Immune to Confusion and Charm status effects (IsImmuneToEffect).
 *     Phase 2: In ice zones, all spell costs -20% MP (GetSpellMPCostMultiplier).
 *
 *   Galeborn (half-Aethori) — Drift Step:
 *     Phase 1: First action each turn costs 0 stamina/resources (ConsumeFirstActionFree).
 *     Phase 2: Can attack from any row without movement cost (IsRowMovementFree).
 *
 *   Tidesoul (half-Maren) — Fluid Body:
 *     Phase 1: Physical attacks have 15% chance to phase-dodge (RollPhaseDodge).
 *     Phase 2: Phase-dodge chance increases to 25% (same function, reads live phase).
 *
 *   Ashblood (half-Embral) — Ember Core:
 *     Phase 1: Fire skills +12% damage, fire damage received -20% (GetFireDamageBonus,
 *              GetFireDamageResistance).
 *     Phase 2: On kill with a fire skill, restore 10% of MaxMP (OnFireKill).
 *
 *   Stonemarked (half-Dwarf) — Ironhide:
 *     Phase 1: Base DEF +18 (applied via VBuffStackManager), immune to knockback
 *              (IsImmuneToKnockback).
 *     Phase 2: When below 25% HP, DEF doubles temporarily (TickStonemarkedLowHP).
 *
 *   Glimmerborn (half-Fae) — Faelight:
 *     Phase 1: Can see all hidden/invisible entities — notifies
 *              UVVeilboundDetectionSystem passive detection (already handled in
 *              InitializePassives / DeactivatePassives).
 *     Phase 2: +1 action slot when at full HP (GetBonusActionsAtFullHP).
 *
 *   Veilborn (half-Umbrel) — Shadow Step:
 *     Phase 1: Once per battle, swap positions with any entity (CanUseShadowStep,
 *              ConsumeShadowStep).
 *     Phase 2: Shadow Step no longer costs an action slot (IsShadowStepFree).
 *
 *   Wildheart (half-Ferali) — Primal Surge:
 *     Phase 1: When HP < 30%, all stats +25% for 2 turns (TickWildheartHPCheck).
 *     Phase 2: Primal Surge also grants immunity to all status effects for its duration
 *              (IsPrimalSurgeStatusImmune).
 *
 * VORYN FIGHT INTERACTION
 * ────────────────────────
 * When BOTH Phase 1 AND Phase 2 passives are simultaneously active, bHalfRaceDualActive
 * is set to true. VorynAI queries this flag before copying the protagonist's passives.
 * If true, Voryn's copy mechanic fails — this is the mechanical reason the protagonist
 * can defeat Voryn even when all other defences are stripped.
 *
 * GDD reference: § 5.2 — Race / Half-Race Passives, § Boss — Voryn Fight
 * Constants:     VGameConstants.h (all bonus values; no magic numbers in logic)
 * Phase 52 — Half-Race Passive Manager
 */
UCLASS(ClassGroup = "Character", meta = (BlueprintSpawnableComponent))
class VGAME_API UVHalfRacePassiveManager : public UActorComponent
{
    GENERATED_BODY()

public:

    UVHalfRacePassiveManager();

protected:

    /** Caches the owner pointer and sibling component references. */
    virtual void BeginPlay() override;

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Activate Phase 1 of the chosen half-race passive.
     * Call this from AVProtagonist::CompleteCharacterCreation() after the
     * HalfRaceComponent has been initialized.
     *
     * Sets bPhase1Active = true and applies any permanent Phase 1 effects
     * (e.g., Stonemarked DEF bonus via BuffStackManager, Glimmerborn passive
     * detection via VVeilboundDetectionSystem).
     *
     * No-op if already initialized (safe to call multiple times).
     *
     * @param InHalfRace  The half-race variant chosen at character creation.
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    void InitializePassives(EVHalfRaceType InHalfRace);

    /**
     * Activate Phase 2 of the half-race passive (Level 15 landmark).
     * Call this from AVProtagonist::ApplyLandmarkBonus(15) after
     * HalfRaceComponent->ActivateSecondaryPassive() is called.
     *
     * Sets bPhase2Active = true. When both bPhase1Active and bPhase2Active
     * are true, sets bHalfRaceDualActive = true (the Voryn interaction flag).
     *
     * No-op if Phase 2 is already active (safe to call multiple times).
     * Logs a warning if InitializePassives() was not called first.
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    void ActivatePhase2();

    /**
     * Reset per-battle state (one-use abilities, surge flags, etc.).
     * Call this at the START of each new battle from the battle manager.
     *
     * Resets:
     *   • bShadowStepUsedThisBattle  (Veilborn — one use per battle)
     *   • bPrimalSurgeActiveThisBattle (Wildheart — re-evaluates each battle)
     *   • PrimalSurgeTurnsRemaining   (resets to 0)
     *   • bStonemarkedDoubleDefActive  (resets DEF doubling)
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    void ResetBattleState();


    // ─────────────────────────────────────────────────────────────────────
    // VORYN FIGHT INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True when BOTH Phase 1 AND Phase 2 passives are simultaneously active.
     * VorynAI reads this flag before attempting to copy the protagonist's passives.
     * If true, Voryn's copy mechanic fails entirely.
     *
     * This is the mechanical reason the protagonist can beat Voryn:
     * the dual-phase half-race combination is the one ability Voryn cannot replicate.
     *
     * Set to true automatically when ActivatePhase2() is called and Phase 1 is active.
     * Never set back to false once true.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Half-Race Passives")
    bool bHalfRaceDualActive = false;


    // ─────────────────────────────────────────────────────────────────────
    // PHASE STATUS QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns true if Phase 1 is active (character creation complete). */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    bool IsPhase1Active() const;

    /** Returns true if Phase 2 is active (Level 15 reached). */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    bool IsPhase2Active() const;

    /** Returns the half-race type this manager is running passives for. */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    EVHalfRaceType GetHalfRaceType() const;


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE LOGIC — FROSTKIN (half-Rimvael) — Cold Clarity
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the Frostkin passive makes this character immune to the given
     * status effect. Phase 1 grants immunity to Confusion and Charm.
     *
     * Called by VStatusEffectManager::ApplyEffect() before applying any effect —
     * if this returns true, the application is skipped entirely.
     *
     * Returns false for non-Frostkin characters or if Phase 1 is not active.
     *
     * @param Effect  The status effect being applied.
     * @return        True if the Frostkin passive blocks this effect.
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    bool IsImmuneToEffect(EVStatusEffect Effect) const;

    /**
     * Returns the MP cost multiplier for spells cast in an ice zone.
     * Frostkin Phase 2: spell costs -20% in ice zones.
     *
     * Returns 0.80 if Phase 2 is active and bIsInIceZone is true.
     * Returns 1.0 otherwise (no discount — full MP cost).
     *
     * @param bIsInIceZone  True if the current zone has the ice element tag.
     * @return              MP cost multiplier (0.80 in ice zone with Phase 2, else 1.0).
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    float GetSpellMPCostMultiplier(bool bIsInIceZone) const;


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE LOGIC — GALEBORN (half-Aethori) — Drift Step
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true and consumes the first-action-free flag for this turn
     * if the Galeborn Phase 1 passive is active.
     *
     * How to use:
     *   Call ConsumeFirstActionFree() before deducting action costs.
     *   If it returns true: skip the resource cost for this action.
     *   If it returns false: apply costs normally.
     *
     * The flag resets each turn via ResetPerTurnState() (called by VCombatComponent::BeginTurn).
     * Only the FIRST action per turn is free — subsequent calls return false.
     *
     * Returns false for non-Galeborn or if Phase 1 is not active.
     *
     * @return  True if the first-action cost was successfully consumed (waived).
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    bool ConsumeFirstActionFree();

    /**
     * Returns true if the Galeborn Phase 2 passive is active.
     * When true, the character can attack from any row without paying a movement cost.
     * VCombatComponent and the action resolver check this before applying row-change costs.
     *
     * Returns false for non-Galeborn or if Phase 2 is not active.
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    bool IsRowMovementFree() const;

    /**
     * Reset the Galeborn first-action-free flag for a new turn.
     * Called automatically by VCombatComponent::BeginTurn() via ResetPerTurnState().
     * Do not call this directly.
     */
    void ResetPerTurnState();


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE LOGIC — TIDESOUL (half-Maren) — Fluid Body
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Roll whether a physical attack against this character is phase-dodged.
     * Call this in the action resolver when a physical hit is about to land.
     *
     * Phase 1: 15% dodge chance (TidesoulPhaseDodgeChance from VGameConstants).
     * Phase 2: 25% dodge chance (TidesoulPhaseDodgeChancePhase2 from VGameConstants).
     *
     * Uses FMath::FRand() for the roll — a value in [0.0, 1.0).
     * Returns true if the attack is dodged (hit is negated).
     * Returns false for non-Tidesoul or if Phase 1 is not active.
     *
     * @return  True if the physical attack is dodged.
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    bool RollPhaseDodge() const;


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE LOGIC — ASHBLOOD (half-Embral) — Ember Core
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the outgoing fire damage bonus multiplier for this character.
     * Ashblood Phase 1: fire skills deal +12% damage.
     *
     * Call in the damage resolution pipeline when the attack element is Fire.
     * Apply as: FireDamage *= (1.0f + GetFireDamageBonus()).
     *
     * Returns AshbloodFireDamageBonus (0.12) if Phase 1 is active and the
     * character is Ashblood. Returns 0.0 otherwise (no bonus).
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    float GetFireDamageBonus() const;

    /**
     * Returns the incoming fire damage resistance for this character.
     * Ashblood Phase 1: fire damage received is reduced by 20%.
     *
     * Apply as: FireDamage *= (1.0f - GetFireDamageResistance()).
     *
     * Returns AshbloodFireResistance (0.20) if Phase 1 is active and the
     * character is Ashblood. Returns 0.0 otherwise.
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    float GetFireDamageResistance() const;

    /**
     * Called when the protagonist kills an enemy with a fire-element skill.
     * Ashblood Phase 2: restore 10% of MaxMP on fire kill.
     *
     * Reads MaxMP from the owning protagonist and calls Heal-equivalent on MP
     * via AVProtagonist::Heal() on the MP pool (no direct field write).
     * No-op if Phase 2 is not active or the character is not Ashblood.
     *
     * @param KillerCharacter  The protagonist who made the kill (for MP access).
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    void OnFireKill(AVProtagonist* KillerCharacter);


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE LOGIC — STONEMARKED (half-Dwarf) — Ironhide
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the Stonemarked passive makes this character immune to knockback.
     * Stonemarked Phase 1: immune to all knockback effects.
     *
     * Call in the action resolver when a knockback effect would be applied.
     * If this returns true: skip the knockback entirely.
     *
     * Returns false for non-Stonemarked or if Phase 1 is not active.
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    bool IsImmuneToKnockback() const;

    /**
     * Called each turn to check and apply the Stonemarked Phase 2 DEF-double condition.
     * Stonemarked Phase 2: when HP is below 25%, DEF doubles temporarily.
     *
     * How it works:
     *   • If HP < 25% AND the DEF double is not already active:
     *       Apply a "Stonemarked_DEFDouble" buff via BuffStackManager (permanent, flat DEF = BaseStats.DEF).
     *       Set bStonemarkedDoubleDefActive = true.
     *   • If HP >= 25% AND the DEF double IS active:
     *       Remove the "Stonemarked_DEFDouble" buff entry.
     *       Set bStonemarkedDoubleDefActive = false.
     *
     * Called by VCombatComponent::BeginTurn() via a hook on the protagonist.
     * No-op if Phase 2 is not active or the character is not Stonemarked.
     *
     * @param CurrentHPPercent  Current HP as a fraction of MaxHP (0.0–1.0).
     * @param BaseDefense       The protagonist's base DEF (from BaseStats, before modifiers).
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    void TickStonemarkedLowHP(float CurrentHPPercent, float BaseDefense);


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE LOGIC — GLIMMERBORN (half-Fae) — Faelight
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the number of bonus Quick Action slots granted at full HP.
     * Glimmerborn Phase 2: +1 action slot when HP is at maximum.
     *
     * VCombatComponent reads this at BeginTurn() to decide how many Quick Actions
     * the protagonist gets this turn.
     *
     * Returns GlimbornFullHPBonusActions (1) if Phase 2 is active, the character
     * is Glimmerborn, and the protagonist's CurrentHP == MaxHP.
     * Returns 0 otherwise.
     *
     * @param CurrentHP  The protagonist's current HP.
     * @param MaxHP      The protagonist's maximum HP (from GetStatWithModifiers).
     * @return           Number of bonus Quick Actions to grant this turn.
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    int32 GetBonusActionsAtFullHP(float CurrentHP, float MaxHP) const;


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE LOGIC — VEILBORN (half-Umbrel) — Shadow Step
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the Veilborn Shadow Step ability is available this battle.
     * Veilborn Phase 1: once per battle, swap positions with any entity.
     *
     * Shadow Step is consumed by ConsumeShadowStep().
     * It resets each battle via ResetBattleState().
     *
     * Returns false for non-Veilborn, if Phase 1 is not active, or if
     * Shadow Step has already been used this battle.
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    bool CanUseShadowStep() const;

    /**
     * Mark Shadow Step as used for this battle.
     * Called by the action resolver when the player executes a Shadow Step.
     *
     * Sets bShadowStepUsedThisBattle = true. Shadow Step becomes unavailable
     * until the next battle (ResetBattleState() resets it).
     *
     * Logs a warning if Shadow Step was already used this battle (double-consume
     * indicates a logic error in the action resolver).
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    void ConsumeShadowStep();

    /**
     * Returns true if Veilborn Phase 2 is active.
     * When true, Shadow Step no longer costs an action slot.
     * VCombatComponent checks this before deducting the action when Shadow Step is used.
     *
     * Returns false for non-Veilborn or if Phase 2 is not active.
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    bool IsShadowStepFree() const;


    // ─────────────────────────────────────────────────────────────────────
    // PASSIVE LOGIC — WILDHEART (half-Ferali) — Primal Surge
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called each turn to check whether Primal Surge should trigger or expire.
     * Wildheart Phase 1: when HP < PrimalSurgeTriggerHPPercent (30%), all stats
     * +PrimalSurgeStatBonus (25%) for PrimalSurgeDuration (2) turns.
     *
     * HOW IT WORKS
     * ─────────────
     * On each call:
     *   If HP < 30% AND Primal Surge is NOT active:
     *     Apply "PrimalSurge_All" buff (EVStatType::All, +0.25, multiplicative, 2 turns)
     *     via BuffStackManager->ApplyBuff().
     *     Set bPrimalSurgeActiveThisBattle = true.
     *     Set PrimalSurgeTurnsRemaining = PrimalSurgeDuration.
     *   If Surge is active: decrement PrimalSurgeTurnsRemaining.
     *     When it reaches 0: the buff will have expired naturally in BuffStackManager.
     *     Set bPrimalSurgeActiveThisBattle = false.
     *
     * Wildheart Phase 2: also applies status effect immunity for the surge duration
     * (blocks all VStatusEffectManager ApplyEffect calls while surge is running).
     * Handled by IsPrimalSurgeStatusImmune().
     *
     * No-op if Phase 1 is not active or the character is not Wildheart.
     *
     * @param CurrentHPPercent  Current HP as a fraction of MaxHP (0.0–1.0).
     */
    UFUNCTION(BlueprintCallable, Category = "Half-Race Passives")
    void TickWildheartHPCheck(float CurrentHPPercent);

    /**
     * Returns true if Primal Surge Phase 2 is granting status effect immunity.
     * Wildheart Phase 2: during Primal Surge, all status effect applications are blocked.
     *
     * Called by VStatusEffectManager::ApplyEffect() as an immunity check.
     * Returns true only when Phase 2 is active AND Primal Surge is currently running.
     *
     * Returns false for non-Wildheart, if Phase 2 is not active, or if Primal Surge
     * is not currently active.
     */
    UFUNCTION(BlueprintPure, Category = "Half-Race Passives")
    bool IsPrimalSurgeStatusImmune() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PHASE STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The half-race type this manager is running passives for.
     * Set by InitializePassives(). Used by every passive logic function to
     * decide whether to apply its effect.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Half-Race Passives", meta = (AllowPrivateAccess = "true"))
    EVHalfRaceType HalfRaceType = EVHalfRaceType::Frostkin;

    /** True after InitializePassives() is called (character creation complete). */
    UPROPERTY(BlueprintReadOnly, Category = "Half-Race Passives", meta = (AllowPrivateAccess = "true"))
    bool bPhase1Active = false;

    /** True after ActivatePhase2() is called (Level 15 reached). */
    UPROPERTY(BlueprintReadOnly, Category = "Half-Race Passives", meta = (AllowPrivateAccess = "true"))
    bool bPhase2Active = false;


    // ─────────────────────────────────────────────────────────────────────
    // PER-BATTLE STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Galeborn — tracks whether the first-action-free was used this turn.
     * Reset each turn by ResetPerTurnState() (called from VCombatComponent::BeginTurn).
     */
    bool bFirstActionFreeUsedThisTurn = false;

    /**
     * Veilborn — true after Shadow Step has been used once this battle.
     * Reset each battle by ResetBattleState().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Half-Race Passives", meta = (AllowPrivateAccess = "true"))
    bool bShadowStepUsedThisBattle = false;

    /**
     * Wildheart — true while Primal Surge is currently active this battle.
     * Used to prevent re-triggering Primal Surge before it expires.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Half-Race Passives", meta = (AllowPrivateAccess = "true"))
    bool bPrimalSurgeActiveThisBattle = false;

    /**
     * Wildheart — turns remaining on the current Primal Surge.
     * Decremented by TickWildheartHPCheck() each turn while surge is active.
     * Starts at PrimalSurgeDuration (2) when Surge triggers.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Half-Race Passives", meta = (AllowPrivateAccess = "true"))
    int32 PrimalSurgeTurnsRemaining = 0;

    /**
     * Stonemarked — true while the Phase 2 DEF-double buff is active.
     * Toggled by TickStonemarkedLowHP() based on the HP threshold check.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Half-Race Passives", meta = (AllowPrivateAccess = "true"))
    bool bStonemarkedDoubleDefActive = false;


    // ─────────────────────────────────────────────────────────────────────
    // CACHED COMPONENT REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached pointer to the owning protagonist.
     * Set in BeginPlay(). Used for HP access, MP restore, and log output.
     */
    UPROPERTY()
    TWeakObjectPtr<AVProtagonist> OwnerProtagonist;

    /**
     * Cached pointer to the protagonist's BuffStackManager.
     * Used by Stonemarked and Wildheart to apply/remove stat buffs.
     */
    UPROPERTY()
    TWeakObjectPtr<UVBuffStackManager> BuffStackManager;

    /**
     * Cached pointer to the protagonist's StatusEffectManager.
     * Used by Wildheart Phase 2 immunity integration.
     */
    UPROPERTY()
    TWeakObjectPtr<UVStatusEffectManager> StatusEffectManager;
};
