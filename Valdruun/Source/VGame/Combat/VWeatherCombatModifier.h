// VWeatherCombatModifier.h
//
// Stateless utility object that translates a zone's current weather condition
// into a damage multiplier for a given attack element.
//
// HOW TO USE IN VSkillEffectDamage
// ──────────────────────────────────
//   // 1. Build FVDamageParams as usual.
//   Params.WeatherMultiplier =
//       UVWeatherCombatModifier::GetDamageMultiplier(this, CurrentZoneID, AttackElement);
//
//   // 2. Call VDamageCalculator — it reads WeatherMultiplier automatically.
//   FVDamageResult Result = UVDamageCalculator::CalculateDamage(Params);
//
// WEATHER → ELEMENT MODIFIER TABLE (GDD § 3.1 / VTypes.h EVWeatherType comments)
// ─────────────────────────────────────────────────────────────────────────────────
//   Rain      Water +10%,   Fire -10%
//   Storm     Air   +10%,   Fire -10%   (storm also brings heavy rain)
//   Snow      Ice   +10%
//   Blizzard  Ice   +10%                (same ice bonus as Snow, stronger Slow side-effect)
//   Sandstorm Earth +10%
//   Fog       (no elemental modifier — accuracy handled separately)
//   Clear     (no modifier)
//   Cloudy    (no modifier)
//
// This class has no state and no UPROPERTYs.  It is a pure static function
// container — Blueprint calls GetDamageMultiplier via the static BlueprintPure node.
//
// Phase 104 — Weather Combat Modifiers

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"    // EVElementType, EVWeatherType
#include "VWeatherCombatModifier.generated.h"


// Forward declaration — VWeatherSystem is a UGameInstanceSubsystem.
class UVWeatherSystem;


/**
 * UVWeatherCombatModifier
 *
 * A stateless helper that maps (weather, element) → damage multiplier.
 * Skill effects call GetDamageMultiplier() before building FVDamageParams
 * to populate FVDamageParams::WeatherMultiplier.
 *
 * Blueprint can also call GetDamageMultiplier() directly from the skill
 * preview widget to show the weather context tooltip.
 *
 * All methods are static BlueprintPure — no instance required.
 *
 * GDD reference: § 3.1 — Weather effects on combat
 * Phase 104 — Weather Combat Modifiers
 */
UCLASS()
class VGAME_API UVWeatherCombatModifier : public UObject
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // MAIN ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the damage multiplier for the given attack element under the
     * current weather in the given zone.
     *
     * Queries VWeatherSystem::GetZoneWeather(ZoneID), then returns the
     * per-element modifier from the GDD weather table.
     *
     * Returns 1.0 if:
     *   - VWeatherSystem is not available (PIE without subsystems ready)
     *   - ZoneID is empty or unregistered
     *   - The current weather has no modifier for AttackElement
     *   - Weather is Clear or Cloudy
     *
     * @param WorldContext   Any UObject from the current world (pass 'this').
     * @param ZoneID         The zone where combat is occurring.
     *                       Use VZoneManager::GetCurrentZoneID() at battle start.
     * @param AttackElement  The element of the incoming hit.
     * @return               Damage multiplier (1.1 = +10%, 0.9 = -10%, 1.0 = neutral).
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Weather",
              meta = (WorldContext = "WorldContext", DisplayName = "Get Weather Damage Multiplier"))
    static float GetDamageMultiplier(
        const UObject*  WorldContext,
        FName           ZoneID,
        EVElementType   AttackElement);


    // ─────────────────────────────────────────────────────────────────────
    // STATUS EFFECT SIDE-EFFECTS (called by VBattleManager at turn start)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Applies turn-start weather status effects to all combatants.
     * Call this at the start of each new turn in VBattleManager::BeginNextTurn().
     *
     * Effects applied:
     *   Rain    — Clears Burn from all combatants.
     *   Fog     — No status applied each turn (accuracy handled in hit calculation).
     *   Snow    — Applied Slow to non-flying enemies at BATTLE START only (checked
     *             via bCombatStartWeatherApplied guard inside implementation).
     *   Blizzard — Same as Snow but also applies Slow to companions.
     *
     * @param WorldContext   Any UObject from the current world.
     * @param ZoneID         The zone where combat is occurring.
     * @param AllCombatants  All characters in this encounter (party + enemies).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Weather",
              meta = (WorldContext = "WorldContext", DisplayName = "Apply Weather Turn Effects"))
    static void ApplyWeatherTurnEffects(
        const UObject*              WorldContext,
        FName                       ZoneID,
        const TArray<AVBaseCharacter*>& AllCombatants);


    // ─────────────────────────────────────────────────────────────────────
    // RAW LOOKUP (used by preview widgets and unit tests)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the damage multiplier for a specific weather+element combination
     * without querying VWeatherSystem.
     * Used by VSkillPreviewWidget to show the tooltip for an arbitrary weather
     * condition (e.g. "In rain: Water +10%, Fire -10%").
     *
     * @param Weather   The weather condition to evaluate.
     * @param Element   The attack element.
     * @return          Damage multiplier (1.0 = no effect).
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Weather",
              meta = (DisplayName = "Get Weather Multiplier For Condition"))
    static float GetMultiplierForWeather(EVWeatherType Weather, EVElementType Element);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE (static guard per battle, not per instance)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Guards Snow/Blizzard Slow application to ensure it fires only once per
     * battle start, not every turn.  Reset by ResetBattleStartGuard() when a
     * new battle begins.
     */
    static bool bBattleStartWeatherApplied;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPER (called from VBattleManager::InitiateCombat)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Resets the bBattleStartWeatherApplied guard.
     * Called from VBattleManager::InitiateCombat() so Snow/Blizzard Slow
     * can apply at the start of the very first turn of a new battle.
     */
    static void ResetBattleStartGuard();

    // Grant VBattleManager access to ResetBattleStartGuard().
    friend class UVBattleManager;
};
