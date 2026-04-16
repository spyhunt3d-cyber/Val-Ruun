#include "VElementalTerrainSystem.h"

#include "VGameConstants.h"
#include "Core/VGameEventDispatcher.h"
#include "World/VZoneManager.h"
#include "World/VZoneData.h"
#include "Engine/GameInstance.h"

void UVElementalTerrainSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to zone transitions so we refresh terrain on every zone change.
    if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
    {
        Dispatcher->OnZoneTransitioned.AddDynamic(this, &UVElementalTerrainSystem::HandleZoneTransitioned);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VElementalTerrainSystem: Could not find VGameEventDispatcher — terrain won't auto-refresh."));
    }

    // Warm up from the starting zone.
    RefreshFromCurrentZone();
}

void UVElementalTerrainSystem::Deinitialize()
{
    if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
    {
        Dispatcher->OnZoneTransitioned.RemoveDynamic(this, &UVElementalTerrainSystem::HandleZoneTransitioned);
    }

    Super::Deinitialize();
}

// ------------------------------------------------------------------
// Query API
// ------------------------------------------------------------------

bool UVElementalTerrainSystem::HasTerrainModifier(EVTerrainModifierType ModifierType) const
{
    return CachedModifiers.Contains(ModifierType);
}

float UVElementalTerrainSystem::GetFireZoneBurnChance() const
{
    return HasTerrainModifier(EVTerrainModifierType::FireZone)
        ? ValdruunConstants::TerrainFireBurnChance
        : 0.0f;
}

int32 UVElementalTerrainSystem::GetIceZoneExtraMovementCost() const
{
    return HasTerrainModifier(EVTerrainModifierType::IceZone)
        ? ValdruunConstants::TerrainIceZoneExtraMovementCost
        : 0;
}

int32 UVElementalTerrainSystem::GetNullZoneStackInterval() const
{
    return HasTerrainModifier(EVTerrainModifierType::NullZone)
        ? ValdruunConstants::TerrainNullZoneStackIntervalTurns
        : 0;
}

FText UVElementalTerrainSystem::GetPrimaryTerrainDisplayName() const
{
    if (CachedModifiers.Num() == 0)
    {
        return NSLOCTEXT("VElementalTerrainSystem", "NoTerrain", "Standard");
    }

    switch (CachedModifiers[0])
    {
    case EVTerrainModifierType::FireZone:   return NSLOCTEXT("VElementalTerrainSystem", "FireZone",   "Fire Zone");
    case EVTerrainModifierType::IceZone:    return NSLOCTEXT("VElementalTerrainSystem", "IceZone",    "Ice Zone");
    case EVTerrainModifierType::NullZone:   return NSLOCTEXT("VElementalTerrainSystem", "NullZone",   "Null Zone");
    case EVTerrainModifierType::WaterZone:  return NSLOCTEXT("VElementalTerrainSystem", "WaterZone",  "Water Zone");
    case EVTerrainModifierType::EarthZone:  return NSLOCTEXT("VElementalTerrainSystem", "EarthZone",  "Earth Zone");
    case EVTerrainModifierType::LightZone:  return NSLOCTEXT("VElementalTerrainSystem", "LightZone",  "Light Zone");
    case EVTerrainModifierType::ShadowZone: return NSLOCTEXT("VElementalTerrainSystem", "ShadowZone", "Shadow Zone");
    default:
        return NSLOCTEXT("VElementalTerrainSystem", "UnknownZone", "Unknown Terrain");
    }
}

void UVElementalTerrainSystem::RefreshFromCurrentZone()
{
    CachedModifiers.Empty();

    if (UVZoneManager* ZM = GetGameInstance()->GetSubsystem<UVZoneManager>())
    {
        if (const UVZoneData* ZoneData = ZM->GetCurrentZoneData())
        {
            CachedModifiers = ZoneData->TerrainModifiers;
        }
    }

    // Safe zones and cities return an empty modifier list — all queries return neutral defaults.
}

// ------------------------------------------------------------------
// Private
// ------------------------------------------------------------------

void UVElementalTerrainSystem::HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID)
{
    RefreshFromCurrentZone();

    UE_LOG(LogTemp, VeryVerbose,
        TEXT("VElementalTerrainSystem: Zone '%s' → '%s'. Active terrain modifiers: %d."),
        *PreviousZoneID.ToString(), *NewZoneID.ToString(), CachedModifiers.Num());
}
