#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VLootTable.h"
#include "VLootManager.generated.h"


// Forward declarations — avoids heavy includes in the header.
class UVEnemyData;
class UVInventoryComponent;
class AVLootPickupActor;
class UVDifficultySubsystem;
class UVGameFlowManager;


// =============================================================================
// LOOT RESULT STRUCT
// =============================================================================

/**
 * FVLootResult
 *
 * Everything that dropped from a single enemy defeat.
 * VLootManager fills one of these per enemy, then broadcasts it so
 * VLootResultWidget can display the post-combat reward summary.
 *
 * Items are stored as (ItemID → Quantity) pairs so the widget can
 * show "Nullite Shard ×3" as a single line.
 */
USTRUCT(BlueprintType)
struct FVLootResult
{
    GENERATED_BODY()

    /** The enemy type that was defeated — used for display ("dropped by Nullspawn"). */
    UPROPERTY(BlueprintReadOnly, Category = "Loot")
    FName EnemyID;

    /**
     * All items that dropped, keyed by ItemID with quantity as value.
     * Duplicate ItemIDs from multiple rolls are merged into one entry.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Loot")
    TMap<FName, int32> DroppedItems;

    /** Total gold dropped (base + bonus), after difficulty modifier. */
    UPROPERTY(BlueprintReadOnly, Category = "Loot")
    int32 GoldDropped = 0;

    /** Unveiled Marks dropped (0 for most enemies). */
    UPROPERTY(BlueprintReadOnly, Category = "Loot")
    int32 UnveiledMarksDropped = 0;
};


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when loot has been rolled and physically granted to the player.
 * VLootResultWidget binds this to build the post-combat loot summary.
 * The full battle loot (all enemies) accumulates in PendingBattleLoot;
 * this delegate fires once per enemy defeat.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnLootGranted,
    const FVLootResult&, Result);


// =============================================================================
// LOOT MANAGER SUBSYSTEM
// =============================================================================

/**
 * UVLootManager
 *
 * GameInstance subsystem — the single point of contact for all loot logic.
 * Receives enemy defeat notifications, rolls the loot table, applies difficulty
 * modifiers, grants items/gold/Unveiled Marks to VInventoryComponent, and
 * tracks the current battle's accumulated loot for the reward screen.
 *
 * USAGE FLOW:
 * ───────────
 * 1. Battle manager (Blueprint) calls NotifyEnemyDefeated(EnemyData, EnemyLocation, PlayerInv).
 * 2. VLootManager rolls the loot table, grants items+gold+marks to PlayerInv.
 * 3. OnLootGranted fires so VLootResultWidget can append the drop to its list.
 * 4. At combat end, battle manager calls GetBattleLootSummary() to show the summary.
 * 5. Battle manager calls ClearBattleLoot() after the reward screen is dismissed.
 *
 * DIFFICULTY MODIFIERS:
 * ──────────────────────
 * Woven Path (Easy): +0.10 to every ChanceDrop probability (items drop more often)
 * Unveiled (Normal): no modifier
 * Nullborn (Hard): no modifier (challenge is already the reward)
 *
 * GDD reference: § 8.1 — Economy (enemy drops, Unveiled Marks)
 * Phase 48 TODO: Item IDs will be validated against DT_Items DataTable.
 */
UCLASS()
class VALDRUUN_API UVLootManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /** Caches VDifficultySubsystem and VGameFlowManager references. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Clears PendingBattleLoot and resets state. */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // MAIN LOOT ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by the battle manager when an enemy is defeated.
     * Rolls the enemy's LootTable, grants all rewards to PlayerInv,
     * spawns a VLootPickupActor at DeathLocation for the visual effect,
     * and fires OnLootGranted.
     *
     * If EnemyData has no LootTable assigned, only the base GoldReward
     * from the data asset is granted (no item drops, no Marks).
     *
     * @param EnemyData       The data asset of the defeated enemy.
     * @param DeathLocation   World position where the enemy died (pickup spawns here).
     * @param PlayerInv       The player's inventory to grant items and gold into.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot")
    void NotifyEnemyDefeated(UVEnemyData* EnemyData, FVector DeathLocation,
                             UVInventoryComponent* PlayerInv);


    // ─────────────────────────────────────────────────────────────────────
    // BATTLE LOOT SUMMARY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns all loot accumulated during the current combat encounter.
     * VLootResultWidget calls this to build the post-combat reward screen.
     * Results are in the order enemies were defeated.
     */
    UFUNCTION(BlueprintPure, Category = "Loot")
    TArray<FVLootResult> GetBattleLootSummary() const;

    /**
     * Returns the total gold dropped across all enemies this battle.
     * Convenience function for the reward screen gold total line.
     */
    UFUNCTION(BlueprintPure, Category = "Loot")
    int32 GetBattleTotalGold() const;

    /**
     * Returns the total Unveiled Marks dropped this battle.
     * 0 for most encounters.
     */
    UFUNCTION(BlueprintPure, Category = "Loot")
    int32 GetBattleTotalUnveiledMarks() const;

    /**
     * Clears the accumulated battle loot.
     * Call this AFTER the reward screen has been dismissed.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot")
    void ClearBattleLoot();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after each enemy's loot is rolled and granted to the player.
     * Carry this result to VLootResultWidget for incremental list building.
     */
    UPROPERTY(BlueprintAssignable, Category = "Loot")
    FVOnLootGranted OnLootGranted;


    // ─────────────────────────────────────────────────────────────────────
    // PICKUP ACTOR CLASS (Blueprint subclass sets this)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Blueprint subclass of AVLootPickupActor to spawn at the enemy's death
     * location for the visual loot orb effect.
     * Assign BP_LootPickupActor in the Blueprint subclass of UVLootManager.
     *
     * If null, no pickup actor is spawned (loot is still granted to inventory).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loot")
    TSubclassOf<AVLootPickupActor> LootPickupActorClass;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Rolls all guaranteed and chance drops from a loot table.
     * Fills OutResult.DroppedItems with the ItemID→Quantity map.
     * Merges duplicate ItemIDs from multiple rolls into one entry.
     * Chapter gating is applied here — entries with RequiredChapter > current
     * chapter are skipped entirely.
     *
     * @param LootTable   The table to roll from.
     * @param OutResult   Result struct to fill with dropped items.
     */
    void RollLootTable(const UVLootTable* LootTable, FVLootResult& OutResult) const;

    /**
     * Rolls the gold portion of the drop (base + bonus range).
     * Applies difficulty gold modifier.
     *
     * @param EnemyData   Source of base GoldReward.
     * @param LootTable   Source of bonus gold range (may be null).
     * @return            Final gold amount to grant.
     */
    int32 RollGold(const UVEnemyData* EnemyData, const UVLootTable* LootTable) const;

    /**
     * Rolls the Unveiled Marks portion.
     * Returns 0 if the chance roll fails or if LootTable is null.
     *
     * @param LootTable   The loot table containing marks chance and range.
     * @return            Marks to grant (0 if nothing dropped).
     */
    int32 RollUnveiledMarks(const UVLootTable* LootTable) const;

    /**
     * Returns the drop chance bonus from the current difficulty setting.
     * Woven Path: +0.10. Unveiled/Nullborn: 0.0.
     */
    float GetDifficultyDropBonus() const;

    /**
     * Returns the current chapter from VGameFlowManager.
     * Used for RequiredChapter gating on loot entries.
     */
    int32 GetCurrentChapter() const;

    /**
     * Spawns a VLootPickupActor at the given world position.
     * The actor auto-collects after LootPickupAutoCollectSeconds.
     * No-op if LootPickupActorClass is null.
     *
     * @param Location   World position to spawn at.
     * @param Result     The loot result — pickup actor uses it for glow color.
     */
    void SpawnPickupActor(const FVector& Location, const FVLootResult& Result) const;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** All loot results accumulated during the current combat. Cleared by ClearBattleLoot(). */
    TArray<FVLootResult> PendingBattleLoot;

    /** Cached subsystem pointers — set in Initialize(), used in RollGold/GetDifficultyDropBonus. */
    TObjectPtr<UVDifficultySubsystem> CachedDifficulty;
    TObjectPtr<UVGameFlowManager> CachedFlowMgr;
};
