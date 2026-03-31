#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VWeatherSystem.generated.h"

/**
 * Weather types that can be active in a zone.
 *
 * Weather affects elemental spell effectiveness and accuracy.
 * Driven by the zone's kingdom element and random daily variation.
 * See VGameConstants.h for numeric modifiers (WeatherElementBonus, etc.).
 */
UENUM(BlueprintType)
enum class EVWeatherType : uint8
{
    /** No weather effects — baseline combat state */
    Clear       UMETA(DisplayName = "Clear"),

    /** Overcast — no elemental modifiers, slight ambient dimming */
    Cloudy      UMETA(DisplayName = "Cloudy"),

    /**
     * Rain — Water spells +10% damage, Fire spells -10% damage.
     * Clears Burn status on all combatants at turn start.
     */
    Rain        UMETA(DisplayName = "Rain"),

    /**
     * Storm — Air spells +10% damage. Lightning-element skills (Stormcaller)
     * gain +10% as well. Heavy rain also applies Rain's Fire penalty.
     */
    Storm       UMETA(DisplayName = "Storm"),

    /**
     * Snow — Ice spells +10% damage. Ground-based movement slowed.
     * Applies Slow status to non-flying enemies at battle start.
     */
    Snow        UMETA(DisplayName = "Snow"),

    /**
     * Fog — All combatants suffer -15% accuracy.
     * Night encounters during Fog have +1 enemy spawn.
     */
    Fog         UMETA(DisplayName = "Fog"),

    /**
     * Sandstorm — Earth spells +10% damage. All combatants -15% accuracy.
     * Appears only in Keldrath (desert kingdom).
     */
    Sandstorm   UMETA(DisplayName = "Sandstorm"),

    /**
     * Blizzard — Ice spells +10% damage. All combatants -25% accuracy.
     * Appears only in Rimfrost (ice kingdom) in winter months.
     */
    Blizzard    UMETA(DisplayName = "Blizzard")
};

// Broadcast when the active weather in a zone changes.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeatherChanged,
    FName, ZoneID, EVWeatherType, NewWeather);

/**
 * UVWeatherSystem
 *
 * A UGameInstanceSubsystem that tracks the active weather for each zone and
 * provides combat modifier queries to VCombatComponent and damage resolution.
 *
 * WEATHER EFFECTS ON COMBAT
 * ──────────────────────────
 * Weather applies a bonus or penalty to spells of the matching element.
 * All modifier values are defined in VGameConstants.h — no magic numbers here.
 *
 *   Rain      → Water +10%, Fire -10%
 *   Storm     → Air +10%
 *   Snow      → Ice +10%, movement slowed
 *   Fog       → Accuracy -15% (all)
 *   Sandstorm → Earth +10%, Accuracy -15% (all)
 *   Blizzard  → Ice +10%, Accuracy -25% (all)
 *   Clear/Cloudy → No modifiers
 *
 * ZONE IDENTITY
 * ──────────────
 * Zones are identified by FName (same IDs used by VLeyLineSubsystem and
 * VWaystoneSubsystem). Weather is set per zone by world scripts and the
 * daily weather variation system (Phase 6 — not yet implemented).
 *
 * HOW TO ACCESS FROM COMBAT
 * ──────────────────────────
 * From any UObject with a GameInstance:
 *   UVWeatherSystem* Weather =
 *       GetGameInstance()->GetSubsystem<UVWeatherSystem>();
 *   float Bonus = Weather->GetElementDamageModifier(CurrentZone, EVElementType::Water);
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager stores the active weather per zone as part of FVWorldSaveData.
 *
 * GDD reference:       § 3.3 — Environmental Combat Modifiers
 * ARCHITECTURE.md ref: § 5 — VWeatherSystem (CLAUDE.md module list)
 */
UCLASS()
class VALDRUUN_API UVWeatherSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the subsystem initializes.
     * Clears the weather map — all zones default to Clear.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // SETTING WEATHER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the active weather for a zone.
     * Called by world-level weather controllers and time-of-day scripts.
     * Broadcasts OnWeatherChanged if the weather is different from the current value.
     *
     * @param ZoneID      The zone to update.
     * @param NewWeather  The weather type to activate.
     */
    UFUNCTION(BlueprintCallable, Category = "Weather")
    void SetZoneWeather(FName ZoneID, EVWeatherType NewWeather);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — CURRENT WEATHER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the active weather for the given zone.
     * Returns EVWeatherType::Clear for unregistered zones.
     *
     * @param ZoneID  The zone to query.
     */
    UFUNCTION(BlueprintPure, Category = "Weather")
    EVWeatherType GetZoneWeather(FName ZoneID) const;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — COMBAT MODIFIERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the damage multiplier modifier for a given element in the zone's
     * current weather. A bonus returns a positive value (e.g. +0.10 = +10% damage).
     * A penalty returns a negative value (e.g. -0.10 = -10% damage).
     * Returns 0.0 if the weather has no effect on the given element.
     *
     * Apply additively to base damage before other multipliers:
     *   float WeatherMod = Weather->GetElementDamageModifier(ZoneID, SkillElement);
     *   FinalDamage = BaseDamage * (1.0f + WeatherMod);
     *
     * @param ZoneID   The zone where combat is occurring.
     * @param Element  The element of the attack or skill being resolved.
     * @return         Additive damage modifier (-1.0 to +1.0).
     */
    UFUNCTION(BlueprintPure, Category = "Weather")
    float GetElementDamageModifier(FName ZoneID, EVElementType Element) const;

    /**
     * Returns the accuracy penalty imposed by the zone's current weather.
     * Returned as a positive value representing the penalty (e.g. 0.15 = -15% accuracy).
     * Returns 0.0 for weathers with no accuracy effect (Clear, Cloudy, Rain, Snow, Storm).
     *
     * Apply subtractively from base accuracy:
     *   float AccuracyPenalty = Weather->GetAccuracyPenalty(ZoneID);
     *   FinalAccuracy = BaseAccuracy * (1.0f - AccuracyPenalty);
     *
     * @param ZoneID  The zone where combat is occurring.
     * @return        Accuracy penalty (0.0–1.0).
     */
    UFUNCTION(BlueprintPure, Category = "Weather")
    float GetAccuracyPenalty(FName ZoneID) const;

    /**
     * Returns true if the current weather causes Slow to be applied to
     * grounded combatants at battle start (Snow and Blizzard).
     * VCombatComponent checks this when initializing a battle.
     *
     * @param ZoneID  The zone where combat is occurring.
     */
    UFUNCTION(BlueprintPure, Category = "Weather")
    bool DoesClearBurnOnTurnStart(FName ZoneID) const;

    /**
     * Returns true if the current weather clears Burn status at each turn start.
     * Active during Rain and Storm weather (water suppresses fire).
     * VStatusEffectManager checks this at the beginning of each character's turn.
     *
     * @param ZoneID  The zone where combat is occurring.
     */
    UFUNCTION(BlueprintPure, Category = "Weather")
    bool DoesApplySlowAtBattleStart(FName ZoneID) const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns all tracked zone weather values for serialization.
     * VSaveManager calls this when writing FVWorldSaveData.
     */
    UFUNCTION(BlueprintPure, Category = "Weather")
    TMap<FName, EVWeatherType> GetAllZoneWeather() const;

    /**
     * Bulk-restore all zone weather from a saved state.
     * Called by VSaveManager during game load.
     *
     * @param SavedWeather  Map of ZoneID -> EVWeatherType from the save file.
     */
    UFUNCTION(BlueprintCallable, Category = "Weather")
    void RestoreFromSaveData(const TMap<FName, EVWeatherType>& SavedWeather);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast whenever a zone's weather changes.
     * World actors (sky, particle systems) listen to update visuals.
     */
    UPROPERTY(BlueprintAssignable, Category = "Weather")
    FOnWeatherChanged OnWeatherChanged;


private:

    /**
     * Active weather per zone (ZoneID -> EVWeatherType).
     * Zones not in this map are treated as Clear.
     */
    UPROPERTY()
    TMap<FName, EVWeatherType> ZoneWeatherMap;
};
