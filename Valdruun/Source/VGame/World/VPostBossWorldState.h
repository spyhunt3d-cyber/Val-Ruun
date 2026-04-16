#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VPostBossWorldState.generated.h"

// ------------------------------------------------------------------
// Delegates — declared before UCLASS (UHT ordering requirement)
// ------------------------------------------------------------------

/**
 * Fired after a boss is defeated and its world-state zones are flagged.
 * AffectedZoneIDs contains the zone IDs now in post-boss state.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnBossWorldStateApplied,
    FName,              BossID,
    TArray<FName>,      AffectedZoneIDs);

/**
 * Fired once when all 7 Archons have been defeated.
 * VCascadeManager and achievement systems bind to this.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnAllArchonsDefeated);

// ------------------------------------------------------------------

/**
 * UVPostBossWorldState
 * GameInstanceSubsystem that tracks which bosses have been defeated
 * and which zones have entered a post-boss world state.
 *
 * Binds to VGameEventDispatcher::OnCombatEnded and reads
 * VBossArenaSystem::GetSealedBossID() at the moment of victory.
 *
 * Boss → zone mapping (hardcoded from GDD):
 *   syreth_archon       → driftfall, cloudfall
 *   valdris_archon      → frozen_archive, vethkarr
 *   kael_archon         → cinderhollow, embral_wastes
 *   elareth_archon      → firstlight, lumaveth_canopy
 *   morruth_archon      → ring_seven, irongate
 *   thessan_archon      → sunken_wound, maren_coast
 *   final_boss          → valdruun_capital (whole continent meta-flag)
 *
 * IMPORTANT: VBossArenaSystem::UnsealArena() also binds to OnCombatEnded.
 * Binding order is non-deterministic in UE5. To avoid a race condition where
 * SealedBossID is cleared before this handler reads it, Blueprint should also
 * call NotifyBossDefeated(BossID) directly after the boss death animation resolves.
 */
UCLASS()
class VGAME_API UVPostBossWorldState : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ------------------------------------------------------------------
    // Subsystem lifecycle
    // ------------------------------------------------------------------

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // ------------------------------------------------------------------
    // Public API
    // ------------------------------------------------------------------

    /**
     * Marks a boss as defeated and flags all its associated zones.
     * Called automatically by HandleCombatEnded when victory == true and
     * VBossArenaSystem has a sealed BossID. Can also be called directly by Blueprint.
     */
    UFUNCTION(BlueprintCallable, Category = "World State")
    void NotifyBossDefeated(FName BossID);

    /** Returns true if the specified boss has been defeated this playthrough. */
    UFUNCTION(BlueprintPure, Category = "World State")
    bool IsBossDefeated(FName BossID) const;

    /** Returns all zone IDs that are in post-boss state (any boss). */
    UFUNCTION(BlueprintPure, Category = "World State")
    TArray<FName> GetPostBossZones() const;

    /** Returns true if the specified zone is in post-boss state. */
    UFUNCTION(BlueprintPure, Category = "World State")
    bool IsZonePostBoss(FName ZoneID) const;

    /** Returns the BossID that put this zone into post-boss state, or NAME_None. */
    UFUNCTION(BlueprintPure, Category = "World State")
    FName GetZoneBossSource(FName ZoneID) const;

    /** Returns the number of Archons defeated. */
    UFUNCTION(BlueprintPure, Category = "World State")
    int32 GetDefeatedArchonCount() const;

    /** Returns true when all 7 Archons are defeated. */
    UFUNCTION(BlueprintPure, Category = "World State")
    bool AreAllArchonsDefeated() const;

    // ------------------------------------------------------------------
    // Save / load
    // ------------------------------------------------------------------

    /** Called by VSaveManager during save. Writes into FVProtagonistSaveData via out params. */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void SaveToSaveData(TArray<FName>& OutDefeatedBosses, TMap<FName, FName>& OutZoneBossMap) const;

    /** Called by VSaveManager during load. Restores state without re-firing delegates. */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void RestoreFromSaveData(const TArray<FName>& DefeatedBosses, const TMap<FName, FName>& ZoneBossMap);

    // ------------------------------------------------------------------
    // Events
    // ------------------------------------------------------------------

    UPROPERTY(BlueprintAssignable, Category = "World State|Events")
    FVOnBossWorldStateApplied OnBossWorldStateApplied;

    UPROPERTY(BlueprintAssignable, Category = "World State|Events")
    FVOnAllArchonsDefeated OnAllArchonsDefeated;

private:

    /** Total number of named Archons in the game. */
    static constexpr int32 ArchonCount = 7;

    /** Set of defeated boss EnemyIDs. */
    TSet<FName> DefeatedBossIDs;

    /** Maps ZoneID → BossID that put it in post-boss state. */
    TMap<FName, FName> PostBossZoneMap;

    /** Bound to VGameEventDispatcher::OnCombatEnded. */
    UFUNCTION()
    void HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned);

    /** Returns the list of zone IDs affected by defeating the given boss. */
    TArray<FName> GetZonesForBoss(FName BossID) const;

    /** Returns true if the given BossID is one of the 7 named Archons. */
    bool IsArchonBoss(FName BossID) const;
};
