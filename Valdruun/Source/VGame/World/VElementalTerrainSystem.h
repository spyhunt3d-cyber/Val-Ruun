#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VElementalTerrainSystem.generated.h"

/**
 * UVElementalTerrainSystem
 * GameInstanceSubsystem providing a query API for the current zone's
 * elemental terrain modifiers. Reads from VZoneData::TerrainModifiers
 * and caches them on zone transition.
 *
 * All query methods are BlueprintPure — zero allocation per call.
 * Battle manager reads these at turn start to apply environmental effects.
 *
 * Design notes:
 * - Binds to VGameEventDispatcher::OnZoneTransitioned in Initialize().
 * - Refreshes the cached modifier list from VZoneManager on each transition.
 * - CachedModifiers is empty in safe zones/cities — all queries return neutral defaults.
 */
UCLASS()
class VGAME_API UVElementalTerrainSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // ------------------------------------------------------------------
    // Query API (all read-only, no side effects, safe to call every frame)
    // ------------------------------------------------------------------

    /** Returns all terrain modifiers active in the current zone. Empty in safe zones. */
    UFUNCTION(BlueprintPure, Category = "Terrain")
    const TArray<EVTerrainModifierType>& GetCurrentTerrainModifiers() const { return CachedModifiers; }

    /** Returns true if the specified terrain modifier is active in the current zone. */
    UFUNCTION(BlueprintPure, Category = "Terrain")
    bool HasTerrainModifier(EVTerrainModifierType ModifierType) const;

    /**
     * Chance (0–1) for FireZone terrain to apply Burn at turn start.
     * Returns 0.0 if FireZone is not active.
     */
    UFUNCTION(BlueprintPure, Category = "Terrain")
    float GetFireZoneBurnChance() const;

    /**
     * Extra movement cost for movement through IceZone terrain.
     * Returns 0 if IceZone is not active.
     */
    UFUNCTION(BlueprintPure, Category = "Terrain")
    int32 GetIceZoneExtraMovementCost() const;

    /**
     * Turn interval for NullZone terrain NullriftStack application (every N turns).
     * Returns 0 if NullZone is not active.
     */
    UFUNCTION(BlueprintPure, Category = "Terrain")
    int32 GetNullZoneStackInterval() const;

    /** Returns true if any terrain modifier is currently active. */
    UFUNCTION(BlueprintPure, Category = "Terrain")
    bool HasAnyTerrainModifier() const { return CachedModifiers.Num() > 0; }

    /** Returns a display-friendly name for the primary terrain type (first in list). */
    UFUNCTION(BlueprintPure, Category = "Terrain")
    FText GetPrimaryTerrainDisplayName() const;

    /** Manually refresh the cached modifiers from the current zone (call after zone load if needed). */
    UFUNCTION(BlueprintCallable, Category = "Terrain")
    void RefreshFromCurrentZone();

private:

    /** Cached modifiers for the current zone — rebuilt on each zone transition. */
    TArray<EVTerrainModifierType> CachedModifiers;

    UFUNCTION()
    void HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID);
};
