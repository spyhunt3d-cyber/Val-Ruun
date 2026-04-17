#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Items/VLootManager.h"      // FVLootResult
#include "VSoftLockManager.generated.h"

// Forward declarations — keeps compile times short.
class UVLootManager;
class UVCurrencyManager;
class UVZoneManager;
class UVZoneData;


/**
 * UVSoftLockManager
 *
 * Prevents the player from becoming permanently stuck by ensuring they always
 * have enough gold to rest at an inn after any non-dungeon combat encounter.
 *
 * HOW IT WORKS:
 * ──────────────
 * After every enemy defeat (OnLootGranted fires), this system checks whether
 * the player's total gold is below SoftLockGoldFloor (50 — cheapest inn rest).
 * If it is, the deficit is injected silently — no UI indicator, no fanfare.
 * The player sees slightly more gold in their wallet without ever knowing why.
 *
 * DUNGEON EXEMPTION:
 * ───────────────────
 * Dungeons are exempt. The inn is not accessible from inside a dungeon anyway,
 * so maintaining a gold floor there is meaningless. The check re-activates when
 * the player exits to an overworld or city zone.
 *
 * DESIGN INTENT:
 * ───────────────
 * This is purely a background safety net. It does not modify enemy loot tables,
 * does not affect the economy balance, and fires extremely rarely in practice
 * (only when a player has been consistently spending all their gold on items
 * and getting into fights). The effect is invisible — no announcements.
 *
 * GDD reference: Soft Lock Prevention, § Economy — gold floor guarantee.
 * Phase 65 — Settings & DataTable Integration.
 */
UCLASS()
class VGAME_API UVSoftLockManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches subsystem pointers and binds to VLootManager::OnLootGranted
     * and VZoneManager::OnZoneTransitioned so the gold floor check runs
     * automatically every time an enemy drops loot.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Removes delegate bindings so dead delegates cannot fire after shutdown.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the current zone is a dungeon and therefore exempt
     * from the gold floor guarantee. Blueprint can read this for debug displays.
     */
    UFUNCTION(BlueprintPure, Category = "Soft Lock")
    bool IsCurrentZoneExempt() const { return bCurrentZoneIsDungeon; }

    /**
     * Returns the gold floor value currently enforced.
     * Matches ValdruunConstants::SoftLockGoldFloor.
     */
    UFUNCTION(BlueprintPure, Category = "Soft Lock")
    int32 GetGoldFloor() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VLootManager::OnLootGranted.
     * Fires after every enemy defeat and loot distribution.
     * Checks the player's current gold against the floor and injects the
     * deficit if needed — only when not in a dungeon zone.
     *
     * @param Result  The loot result from the defeated enemy (gold + items).
     */
    UFUNCTION()
    void HandleLootGranted(const FVLootResult& Result);

    /**
     * Bound to VZoneManager::OnZoneTransitioned.
     * Updates bCurrentZoneIsDungeon when the player moves between zones
     * so the exemption check stays current without polling every frame.
     *
     * @param NewZoneID   The zone the player just entered.
     * @param PrevZoneID  The zone the player just left (not used here).
     */
    UFUNCTION()
    void HandleZoneTransitioned(FName PreviousZoneID, FName NewZoneID, UVZoneData* NewZoneData);


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Reads VZoneManager::GetCurrentZoneData()->bIsDungeon and caches the result.
     * Called once in Initialize() and once per zone transition to keep
     * bCurrentZoneIsDungeon accurate without per-frame polling.
     */
    void RefreshDungeonState();

    /**
     * Injects gold into the player's wallet to bring the total up to the floor.
     * Reads the current gold from VCurrencyManager and adds only the deficit —
     * never reduces gold, never overshoots the floor by more than 1 gold.
     *
     * @param CurrentGold  The player's gold AFTER the loot drop was applied.
     */
    void EnforceGoldFloor(int32 CurrentGold);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM POINTERS
    // ─────────────────────────────────────────────────────────────────────

    /** VLootManager — source of OnLootGranted delegate. */
    UPROPERTY()
    TObjectPtr<UVLootManager> CachedLootManager;

    /** VCurrencyManager — used to read and add gold. */
    UPROPERTY()
    TObjectPtr<UVCurrencyManager> CachedCurrencyManager;

    /** VZoneManager — used to query the current zone's dungeon state. */
    UPROPERTY()
    TObjectPtr<UVZoneManager> CachedZoneManager;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True when the player is currently in a dungeon zone.
     * Dungeon zones are exempt from the gold floor guarantee because
     * there are no inns inside dungeons.
     * Updated by HandleZoneTransitioned() and RefreshDungeonState().
     */
    bool bCurrentZoneIsDungeon = false;
};
