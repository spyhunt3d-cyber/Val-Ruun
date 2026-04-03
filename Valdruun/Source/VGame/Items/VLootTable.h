#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VLootTable.generated.h"


// =============================================================================
// LOOT ENTRY STRUCT
// =============================================================================

/**
 * FVLootEntry
 *
 * Defines a single item that can drop from a loot table.
 * Each entry has a weighted drop chance and a quantity range.
 *
 * Drop chance is evaluated by VLootManager::RollLootTable() independently
 * for each entry — items are NOT mutually exclusive unless you put them
 * in a group (use GuaranteedDrops vs ChanceDrops arrays on UVLootTable).
 *
 * RequiredChapter gates the entry so it only appears in drops on or after
 * that chapter. Use this for late-game upgrade materials that shouldn't
 * show up in Chapter 1 loot.
 *
 * GDD reference: § 8.1 — Economy (item drops)
 */
USTRUCT(BlueprintType)
struct FVLootEntry
{
    GENERATED_BODY()

    /**
     * The item ID to grant on a successful drop.
     * Must match an item registered in DT_Items (Phase 48).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
    FName ItemID;

    /**
     * Drop chance in [0.0, 1.0]. Evaluated independently per entry.
     * 1.0 = always drops. 0.0 = never drops (use to disable without deleting).
     * Difficulty modifiers are applied by VLootManager, not stored here.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float DropChance = 0.15f;

    /**
     * Minimum quantity of this item granted when it drops.
     * Must be >= 1.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot",
              meta = (ClampMin = "1"))
    int32 MinQuantity = 1;

    /**
     * Maximum quantity of this item granted when it drops.
     * Must be >= MinQuantity.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot",
              meta = (ClampMin = "1"))
    int32 MaxQuantity = 1;

    /**
     * Minimum chapter required for this entry to be eligible.
     * 0 = available from the start. 5 = only drops in Chapter 5 or later.
     * VLootManager skips entries whose RequiredChapter > current chapter.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot",
              meta = (ClampMin = "0", ClampMax = "10"))
    int32 RequiredChapter = 0;
};


// =============================================================================
// LOOT TABLE ASSET
// =============================================================================

/**
 * UVLootTable
 *
 * A DataAsset that defines what an enemy drops on defeat.
 * Assign one UVLootTable to each UVEnemyData asset in the editor.
 *
 * TWO LISTS — GUARANTEED vs CHANCE:
 * ───────────────────────────────────
 * GuaranteedDrops:  Always granted (unless RequiredChapter not met).
 *                   Use for narrative items and boss-unique drops.
 * ChanceDrops:      Each entry is rolled independently at DropChance probability.
 *                   Standard consumables, materials, and occasional equipment.
 *
 * GOLD:
 * ─────
 * Gold is pulled directly from UVEnemyData::GoldReward and modified by
 * difficulty inside VLootManager. It is NOT listed as a loot entry here.
 * GoldMin/GoldMax on this asset add a BONUS gold range ON TOP of GoldReward.
 * Set both to 0 to use GoldReward alone (normal enemies).
 * Set a range for elite encounters with bonus loot value (boss, treasure room).
 *
 * UNVEILED MARKS:
 * ───────────────
 * Chance for Unveiled Marks (guild currency) to appear in drops.
 * 0.0 = never (normal enemies). Only guild-relevant encounters award Marks.
 * VLootManager calls VInventoryComponent::AddUnveiledMarks on a successful roll.
 *
 * Asset naming convention: DA_Loot_<EnemyID> (e.g. DA_Loot_Nullspawn, DA_Loot_Archon_Valdris)
 *
 * GDD reference: § 8.1 — Economy (enemy drops)
 * Phase 48 TODO: Item ID lookup will be validated against DT_Items DataTable.
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVLootTable : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // GUARANTEED DROPS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Items that always drop when this enemy is defeated,
     * as long as RequiredChapter is met.
     *
     * Use for boss-unique drops (Archon materials, key items for quests)
     * and narrative items (Kael's Ember, Resonance Discs).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops")
    TArray<FVLootEntry> GuaranteedDrops;


    // ─────────────────────────────────────────────────────────────────────
    // CHANCE DROPS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Items that may drop at their individual DropChance probability.
     * Each entry is rolled independently — multiple items can drop at once.
     *
     * VLootManager applies difficulty modifiers:
     *   Woven Path (Easy): +0.10 bonus to each drop chance
     *   Unveiled (Normal): no modifier
     *   Nullborn (Hard): no modifier (Hard is already rewarded by challenge)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops")
    TArray<FVLootEntry> ChanceDrops;


    // ─────────────────────────────────────────────────────────────────────
    // GOLD BONUS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Minimum bonus gold awarded on top of UVEnemyData::GoldReward.
     * 0 for normal enemies. Use a range for elite encounters.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gold",
              meta = (ClampMin = "0"))
    int32 BonusGoldMin = 0;

    /**
     * Maximum bonus gold awarded on top of UVEnemyData::GoldReward.
     * Must be >= BonusGoldMin. 0 = no bonus.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gold",
              meta = (ClampMin = "0"))
    int32 BonusGoldMax = 0;


    // ─────────────────────────────────────────────────────────────────────
    // UNVEILED MARKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Probability [0.0, 1.0] that this enemy drops Unveiled Marks.
     * 0.0 for all normal field enemies.
     * Guild-relevant encounters (guild-contracted targets, faction bosses)
     * use 0.5–1.0.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unveiled Marks",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float UnveiledMarksChance = 0.0f;

    /**
     * Minimum Unveiled Marks awarded if the UnveiledMarksChance roll succeeds.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unveiled Marks",
              meta = (ClampMin = "0", EditCondition = "UnveiledMarksChance > 0.0"))
    int32 UnveiledMarksMin = 1;

    /**
     * Maximum Unveiled Marks awarded if the UnveiledMarksChance roll succeeds.
     * Must be >= UnveiledMarksMin.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unveiled Marks",
              meta = (ClampMin = "0", EditCondition = "UnveiledMarksChance > 0.0"))
    int32 UnveiledMarksMax = 3;
};
