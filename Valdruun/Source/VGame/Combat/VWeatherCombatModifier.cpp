// VWeatherCombatModifier.cpp
// Phase 104 — Weather Combat Modifiers
//
// Implements the stateless weather → element modifier lookup table.
// All logic in this file is pure: no state is written except for the static
// bBattleStartWeatherApplied guard, which is reset by VBattleManager at
// the beginning of each new encounter.

#include "Combat/VWeatherCombatModifier.h"

// VWeatherSystem is a UGameInstanceSubsystem that stores the active weather
// for each zone. We query it via WorldContext to keep this class stateless.
#include "World/VWeatherSystem.h"

// VStatusEffectManager applies status effects (Burn clear, Slow apply).
#include "Combat/VStatusEffectManager.h"

// AVBaseCharacter is the base for all combatants — we use it to access the
// status effect manager on each character in ApplyWeatherTurnEffects.
#include "Characters/VBaseCharacter.h"

// GameInstance access needed to reach the VWeatherSystem subsystem.
#include "Engine/GameInstance.h"
#include "Engine/World.h"

// Kismet is not used here, but including GameplayStatics would be — instead we
// access the subsystem directly via the world context object.


// =============================================================================
// STATIC MEMBER DEFINITION
// =============================================================================

// This flag is a per-battle guard, not per-instance state.
// It lives here (in the .cpp) as a static class member.
// VBattleManager resets it via ResetBattleStartGuard() when a new battle starts
// so that Snow/Blizzard Slow fires exactly once per encounter.
bool UVWeatherCombatModifier::bBattleStartWeatherApplied = false;


// =============================================================================
// MAIN ENTRY POINT — queries VWeatherSystem, then calls GetMultiplierForWeather
// =============================================================================

float UVWeatherCombatModifier::GetDamageMultiplier(
    const UObject*  WorldContext,
    FName           ZoneID,
    EVElementType   AttackElement)
{
    // Guard: null WorldContext means we can't reach the game instance or subsystem.
    // Return 1.0 (neutral multiplier) so the caller's damage calculation is unaffected.
    if (!WorldContext)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VWeatherCombatModifier::GetDamageMultiplier — null WorldContext. Returning 1.0."));
        return 1.0f;
    }

    // Guard: a NAME_None ZoneID means the battle wasn't registered with a zone.
    // Clear, Cloudy, and unregistered zones all return 1.0 (no weather modifier).
    if (ZoneID == NAME_None)
    {
        return 1.0f;
    }

    // Reach the VWeatherSystem subsystem via the world context's GameInstance.
    // This is the canonical access pattern for UGameInstanceSubsystems in Valdruun.
    UWorld* World = WorldContext->GetWorld();
    if (!World)
    {
        return 1.0f;
    }

    UGameInstance* GI = World->GetGameInstance();
    if (!GI)
    {
        return 1.0f;
    }

    UVWeatherSystem* WeatherSystem = GI->GetSubsystem<UVWeatherSystem>();
    if (!WeatherSystem)
    {
        // VWeatherSystem not initialized yet (e.g. very early PIE startup).
        // Return 1.0 to avoid dividing by zero or returning garbage.
        return 1.0f;
    }

    // Query the zone's current weather and look up the modifier for the element.
    // GetZoneWeather returns EVWeatherType::Clear for unregistered zones,
    // and GetMultiplierForWeather returns 1.0 for Clear/Cloudy, so we are safe.
    const EVWeatherType CurrentWeather = WeatherSystem->GetZoneWeather(ZoneID);
    return GetMultiplierForWeather(CurrentWeather, AttackElement);
}


// =============================================================================
// RAW LOOKUP — the canonical weather × element → multiplier table
//
// Source: GDD § 3.1 and the VWeatherCombatModifier.h header comment block.
//
//   Rain      Water +10%,   Fire -10%
//   Storm     Air   +10%,   Fire -10%   (storm also brings heavy rain)
//   Snow      Ice   +10%
//   Blizzard  Ice   +10%                (same ice bonus as Snow, stronger Slow)
//   Sandstorm Earth +10%
//   Fog       (no elemental modifier — accuracy handled separately)
//   Clear     (no modifier)
//   Cloudy    (no modifier)
//
// Returns 1.0 for any combination that has no GDD-defined modifier.
// =============================================================================

float UVWeatherCombatModifier::GetMultiplierForWeather(
    EVWeatherType Weather,
    EVElementType Element)
{
    switch (Weather)
    {
        // ── Rain: Water +10%, Fire -10% ───────────────────────────────────────
        // Rain extinguishes fire and amplifies water-based attacks.
        case EVWeatherType::Rain:
        {
            if (Element == EVElementType::Water) return 1.10f;
            if (Element == EVElementType::Fire)  return 0.90f;
            return 1.0f;
        }

        // ── Storm: Air +10%, Fire -10% ────────────────────────────────────────
        // Storms amplify wind/lightning and suppress fire (heavy rain component).
        // Note: Air +10% but NOT Water +10% — storms are electrostatic, not watery.
        case EVWeatherType::Storm:
        {
            if (Element == EVElementType::Air)  return 1.10f;
            if (Element == EVElementType::Fire) return 0.90f;
            return 1.0f;
        }

        // ── Snow: Ice +10% ────────────────────────────────────────────────────
        // Cold air amplifies frost magic.
        case EVWeatherType::Snow:
        {
            if (Element == EVElementType::Ice) return 1.10f;
            return 1.0f;
        }

        // ── Blizzard: Ice +10% ────────────────────────────────────────────────
        // Same elemental modifier as Snow.  The status-effect side-effect
        // (Slow to all combatants) is handled in ApplyWeatherTurnEffects, not here.
        case EVWeatherType::Blizzard:
        {
            if (Element == EVElementType::Ice) return 1.10f;
            return 1.0f;
        }

        // ── Sandstorm: Earth +10% ─────────────────────────────────────────────
        // Airborne grit amplifies earth/sand magic.
        case EVWeatherType::Sandstorm:
        {
            if (Element == EVElementType::Earth) return 1.10f;
            return 1.0f;
        }

        // ── Fog, Clear, Cloudy, and anything else: no elemental modifier ──────
        // Fog's accuracy penalty is handled separately (in hit calculation, not here).
        // Clear and Cloudy have no modifiers at all.
        case EVWeatherType::Fog:
        case EVWeatherType::Clear:
        case EVWeatherType::Cloudy:
        default:
            return 1.0f;
    }
}


// =============================================================================
// STATUS EFFECT SIDE-EFFECTS
// Called at the start of each turn from VBattleManager::BeginNextTurn().
// =============================================================================

void UVWeatherCombatModifier::ApplyWeatherTurnEffects(
    const UObject*                  WorldContext,
    FName                           ZoneID,
    const TArray<AVBaseCharacter*>& AllCombatants)
{
    // Guard: can't do anything without a valid world context.
    if (!WorldContext)
    {
        return;
    }

    // Reach the weather system the same way GetDamageMultiplier does.
    UWorld* World = WorldContext->GetWorld();
    if (!World) return;

    UGameInstance* GI = World->GetGameInstance();
    if (!GI) return;

    UVWeatherSystem* WeatherSystem = GI->GetSubsystem<UVWeatherSystem>();
    if (!WeatherSystem) return;

    const EVWeatherType CurrentWeather = WeatherSystem->GetZoneWeather(ZoneID);

    // Process each weather condition's turn-start side-effect.
    switch (CurrentWeather)
    {
        // ── Rain: clear Burn from all combatants ──────────────────────────────
        // GDD § 3.1: "Rain extinguishes Burn on all combatants at turn start."
        // This fires EVERY turn in rain, not just battle start.
        case EVWeatherType::Rain:
        case EVWeatherType::Storm:  // Storm also brings heavy rain — same Burn clear
        {
            for (AVBaseCharacter* Combatant : AllCombatants)
            {
                if (!IsValid(Combatant)) continue;

                // Access the VStatusEffectManager component on the combatant.
                // All characters have this component — it was added in Phase 9.
                UVStatusEffectManager* StatusMgr =
                    Combatant->FindComponentByClass<UVStatusEffectManager>();
                if (StatusMgr && StatusMgr->HasStatusEffect(EVStatusEffect::Burn))
                {
                    StatusMgr->RemoveStatusEffect(EVStatusEffect::Burn);

                    UE_LOG(LogTemp, Verbose,
                        TEXT("VWeatherCombatModifier: %s had Burn cleared by rain."),
                        *Combatant->GetName());
                }
            }
            break;
        }

        // ── Snow: apply Slow to non-flying combatants ONCE at battle start ────
        // GDD § 3.1: "Snow: applies Slow to all grounded combatants at battle start."
        // The bBattleStartWeatherApplied guard ensures this fires only once per
        // encounter, not every turn.  VBattleManager resets the guard via
        // ResetBattleStartGuard() before calling InitiateCombat.
        case EVWeatherType::Snow:
        {
            if (bBattleStartWeatherApplied) break;  // Already applied this battle

            for (AVBaseCharacter* Combatant : AllCombatants)
            {
                if (!IsValid(Combatant)) continue;

                // GDD note: "non-flying enemies" — currently Valdruun characters
                // don't have a flight flag, so we apply Slow to ALL combatants
                // and let Blueprint tag specific enemies as flyers to exempt them.
                // TODO Phase 6 (creature traits): add bIsFlying to VBaseCharacter
                // and skip flying combatants here.
                UVStatusEffectManager* StatusMgr =
                    Combatant->FindComponentByClass<UVStatusEffectManager>();
                if (StatusMgr)
                {
                    // Apply Slow for 2 turns at the standard 1-stack amount.
                    // EVStatusEffect::Slow is a standard duration-based effect.
                    StatusMgr->ApplyStatusEffect(EVStatusEffect::Slow, /*Stacks=*/1, /*Duration=*/2);

                    UE_LOG(LogTemp, Verbose,
                        TEXT("VWeatherCombatModifier: %s received Slow from Snow at battle start."),
                        *Combatant->GetName());
                }
            }

            bBattleStartWeatherApplied = true;  // Mark as applied for this battle
            break;
        }

        // ── Blizzard: same as Snow but applies Slow to companions TOO ─────────
        // GDD note: "Blizzard — stronger than Snow, Slow applies to companions."
        // Snow in the GDD is implied to only apply Slow to enemies; Blizzard
        // extends it to the whole party.  Since the Snow case above already
        // applies to ALL combatants (we don't have a flying flag yet), both
        // Snow and Blizzard are equivalent here until Phase 6 creature traits.
        // This case is separated to make the GDD distinction explicit and to
        // allow future differentiation.
        case EVWeatherType::Blizzard:
        {
            if (bBattleStartWeatherApplied) break;

            for (AVBaseCharacter* Combatant : AllCombatants)
            {
                if (!IsValid(Combatant)) continue;

                UVStatusEffectManager* StatusMgr =
                    Combatant->FindComponentByClass<UVStatusEffectManager>();
                if (StatusMgr)
                {
                    // Blizzard applies Slow to ALL combatants (enemies and companions).
                    StatusMgr->ApplyStatusEffect(EVStatusEffect::Slow, /*Stacks=*/1, /*Duration=*/2);

                    UE_LOG(LogTemp, Verbose,
                        TEXT("VWeatherCombatModifier: %s received Slow from Blizzard at battle start."),
                        *Combatant->GetName());
                }
            }

            bBattleStartWeatherApplied = true;
            break;
        }

        // ── Fog: handled by accuracy system — no turn-start status effect ─────
        // ── Sandstorm: no turn-start status effect (just the damage bonus) ─────
        // ── Clear / Cloudy: no effects ───────────────────────────────────────
        case EVWeatherType::Fog:
        case EVWeatherType::Sandstorm:
        case EVWeatherType::Clear:
        case EVWeatherType::Cloudy:
        default:
            break;
    }
}


// =============================================================================
// INTERNAL — reset the battle-start guard at the start of a new encounter
// Called from VBattleManager::InitiateCombat() via friend-class access.
// =============================================================================

void UVWeatherCombatModifier::ResetBattleStartGuard()
{
    // Reset the static flag so the next encounter's Snow/Blizzard
    // first-turn Slow application works correctly.
    bBattleStartWeatherApplied = false;
}
