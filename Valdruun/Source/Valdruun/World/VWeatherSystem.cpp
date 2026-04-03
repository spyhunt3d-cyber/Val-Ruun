#include "VWeatherSystem.h"
#include "VGameConstants.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVWeatherSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Start with no zone weather data. Zones without entries default to Clear.
    // World-level weather controllers (spawned in each level) will call
    // SetZoneWeather() once the level loads.
    ZoneWeatherMap.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVWeatherSystem: Initialized. All zones default to Clear until set by level scripts."));
}


// =============================================================================
// SETTING WEATHER
// =============================================================================

void UVWeatherSystem::SetZoneWeather(FName ZoneID, EVWeatherType NewWeather)
{
    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVWeatherSystem::SetZoneWeather  -  ZoneID is None. Ignoring."));
        return;
    }

    // Only broadcast if the weather actually changes  -  avoids spurious updates
    // during level reload or weather system re-initialization.
    const EVWeatherType* Current = ZoneWeatherMap.Find(ZoneID);
    if (Current && *Current == NewWeather)
    {
        return;   // No change.
    }

    ZoneWeatherMap.FindOrAdd(ZoneID) = NewWeather;

    UE_LOG(LogTemp, Log,
        TEXT("UVWeatherSystem: Zone '%s' weather changed to %d."),
        *ZoneID.ToString(),
        static_cast<int32>(NewWeather));

    OnWeatherChanged.Broadcast(ZoneID, NewWeather);
}


// =============================================================================
// QUERIES  -  CURRENT WEATHER
// =============================================================================

EVWeatherType UVWeatherSystem::GetZoneWeather(FName ZoneID) const
{
    // Zones not in the map are treated as Clear  -  no combat modifiers.
    const EVWeatherType* WeatherPtr = ZoneWeatherMap.Find(ZoneID);
    return WeatherPtr ? *WeatherPtr : EVWeatherType::Clear;
}


// =============================================================================
// QUERIES  -  COMBAT MODIFIERS
// =============================================================================

float UVWeatherSystem::GetElementDamageModifier(FName ZoneID, EVElementType Element) const
{
    const EVWeatherType Weather = GetZoneWeather(ZoneID);

    // Each weather type boosts or penalizes specific elements.
    // Bonuses and penalties come from VGameConstants.h  -  no magic numbers.
    // Returns positive value for bonus, negative for penalty, 0.0 for no effect.

    switch (Weather)
    {
    case EVWeatherType::Rain:
        // Rain: Water spells benefit, Fire spells are suppressed.
        if (Element == EVElementType::Water) return  ValdruunConstants::WeatherElementBonus;
        if (Element == EVElementType::Fire)  return -ValdruunConstants::WeatherElementPenalty;
        return 0.0f;

    case EVWeatherType::Storm:
        // Storm: Air spells benefit. Heavy rain also suppresses Fire.
        if (Element == EVElementType::Air)   return  ValdruunConstants::WeatherElementBonus;
        if (Element == EVElementType::Fire)  return -ValdruunConstants::WeatherElementPenalty;
        return 0.0f;

    case EVWeatherType::Snow:
        // Snow: Ice spells benefit.
        if (Element == EVElementType::Ice)   return  ValdruunConstants::WeatherElementBonus;
        return 0.0f;

    case EVWeatherType::Sandstorm:
        // Sandstorm: Earth spells benefit.
        if (Element == EVElementType::Earth) return  ValdruunConstants::WeatherElementBonus;
        return 0.0f;

    case EVWeatherType::Blizzard:
        // Blizzard: Ice spells benefit (same as Snow  -  stacking not intended).
        if (Element == EVElementType::Ice)   return  ValdruunConstants::WeatherElementBonus;
        return 0.0f;

    case EVWeatherType::Clear:
    case EVWeatherType::Cloudy:
    case EVWeatherType::Fog:
        // No elemental modifiers for Clear, Cloudy, or Fog.
        return 0.0f;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("UVWeatherSystem::GetElementDamageModifier  -  Unrecognized weather type %d. Returning 0."),
            static_cast<int32>(Weather));
        return 0.0f;
    }
}

float UVWeatherSystem::GetAccuracyPenalty(FName ZoneID) const
{
    const EVWeatherType Weather = GetZoneWeather(ZoneID);

    // Only certain weathers reduce accuracy. Returns the penalty as a
    // positive value  -  the caller subtracts it from base accuracy.
    // Values from VGameConstants.h.

    switch (Weather)
    {
    case EVWeatherType::Fog:
        // Fog: -15% accuracy (WeatherFogAccuracyPenalty)
        return ValdruunConstants::WeatherFogAccuracyPenalty;

    case EVWeatherType::Sandstorm:
        // Sandstorm: -15% accuracy (same penalty as Fog)
        return ValdruunConstants::WeatherFogAccuracyPenalty;

    case EVWeatherType::Blizzard:
        // Blizzard: -15% (Fog) + -10% (Blizzard) = -25% total
        return ValdruunConstants::WeatherFogAccuracyPenalty
             + ValdruunConstants::WeatherBlizzardAccuracyPenalty;

    case EVWeatherType::Clear:
    case EVWeatherType::Cloudy:
    case EVWeatherType::Rain:
    case EVWeatherType::Storm:
    case EVWeatherType::Snow:
        // No accuracy penalty for these weathers.
        return 0.0f;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("UVWeatherSystem::GetAccuracyPenalty  -  Unrecognized weather type %d. Returning 0."),
            static_cast<int32>(Weather));
        return 0.0f;
    }
}

bool UVWeatherSystem::DoesClearBurnOnTurnStart(FName ZoneID) const
{
    // Rain and Storm suppress fire  -  the water in the air extinguishes Burn.
    // VStatusEffectManager checks this at the start of each character's turn.
    const EVWeatherType Weather = GetZoneWeather(ZoneID);
    return (Weather == EVWeatherType::Rain || Weather == EVWeatherType::Storm);
}

bool UVWeatherSystem::DoesApplySlowAtBattleStart(FName ZoneID) const
{
    // Snow and Blizzard slow ground movement. VCombatComponent checks this when
    // setting up a battle  -  applies Slow to grounded (non-flying) enemies only.
    const EVWeatherType Weather = GetZoneWeather(ZoneID);
    return (Weather == EVWeatherType::Snow || Weather == EVWeatherType::Blizzard);
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

TMap<FName, EVWeatherType> UVWeatherSystem::GetAllZoneWeather() const
{
    // Return a copy of the weather map for VSaveManager serialization.
    return ZoneWeatherMap;
}

void UVWeatherSystem::RestoreFromSaveData(const TMap<FName, EVWeatherType>& SavedWeather)
{
    // Completely replace current weather state with the saved data.
    ZoneWeatherMap.Empty();

    for (const TPair<FName, EVWeatherType>& Entry : SavedWeather)
    {
        ZoneWeatherMap.Add(Entry.Key, Entry.Value);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVWeatherSystem: Restored weather for %d zone(s) from save."),
        ZoneWeatherMap.Num());
}
