#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"           // EVEnhancementResult — Phase 77 addition
#include "VEquipmentEnhancementSystem.generated.h"

// Forward declarations — full headers in the .cpp.
class UVWeaponData;
class UVArmorData;


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATES
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Broadcast after a weapon or armor asset is successfully enhanced.
 *
 * @param AssetName   The DataAsset FName that was enhanced (e.g. DA_Weapon_SilverLongsword).
 * @param NewLevel    The enhancement level after the upgrade (1–EnhancementMaxLevel).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEquipmentEnhanced,
    FName,  AssetName,
    int32,  NewLevel);


// ─────────────────────────────────────────────────────────────────────────────
// SUBSYSTEM
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVEquipmentEnhancementSystem
 *
 * GameInstanceSubsystem that tracks enhancement levels for weapon and armor
 * DataAssets. Enhancement is keyed by the DataAsset's FName
 * (e.g. "DA_Weapon_SilverLongsword") so it persists across equip/unequip cycles
 * and is independent of the character who owns the item.
 *
 * ENHANCEMENT PIPELINE (GDD § 5.3)
 * ──────────────────────────────────
 * Levels 1–EnhancementMaxLevel (5). Level 0 = not enhanced.
 * Each level requires:
 *   - Materials: EnhancementMaterialCostBase + (Level * EnhancementMaterialCostPerLevel)
 *   - Gold:      EnhancementGoldFeeBase      + (Level * EnhancementGoldFeePerLevel)
 *
 * STAT BONUSES PER LEVEL
 * ───────────────────────
 * Weapons:  ATK += CurrentLevel * EnhancementWeaponATKPerLevel (flat bonus)
 * Armor:    DEF += CurrentLevel * EnhancementArmorDEFPerLevel
 *           RES += CurrentLevel * EnhancementArmorRESPerLevel
 *
 * These bonuses are read by UVEquipmentComponent::GetAggregateStatBonuses()
 * as the final layer after base weapon/armor stat bonuses.
 *
 * SAVE / LOAD
 * ────────────
 * SaveToSaveData() / RestoreFromSaveData() serialize EnhancementLevels
 * to/from TMap<FName, int32> on FVProtagonistSaveData::EquipmentEnhancementLevels.
 * VSaveManager calls both as part of the save/load pipeline.
 *
 * MATERIAL ITEMS
 * ───────────────
 * Weapon enhancement consumes VItemIDs::WhetstoneFragment (FName "WhetstoneFragment").
 * Armor enhancement consumes VItemIDs::ReinforcementKit   (FName "ReinforcementKit").
 * Both must exist in the player's VInventoryComponent for enhancement to succeed.
 *
 * GOTCHA — DataAsset Rename
 * ──────────────────────────
 * Enhancement levels are keyed by DataAsset FName. Renaming a DataAsset in the
 * Content Browser breaks the key — the old entry becomes orphaned and the
 * item appears unenhanced. Use FAssetRegistryModule redirectors when renaming.
 *
 * GDD reference: § 5.3 — Crafting & Equipment Enhancement
 * Phase 77 — Crafting UI & Equipment Enhancement
 */
UCLASS()
class VGAME_API UVEquipmentEnhancementSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — ENHANCEMENT LEVEL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current enhancement level for a weapon DataAsset.
     * Returns 0 if the weapon has never been enhanced.
     *
     * @param WeaponData  The weapon DataAsset to query. Returns 0 if null.
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement")
    int32 GetWeaponEnhancementLevel(UVWeaponData* WeaponData) const;

    /**
     * Returns the current enhancement level for an armor DataAsset.
     * Returns 0 if the armor has never been enhanced.
     *
     * @param ArmorData  The armor DataAsset to query. Returns 0 if null.
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement")
    int32 GetArmorEnhancementLevel(UVArmorData* ArmorData) const;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — COST
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the material quantity needed to enhance an asset from its
     * current level to the next level.
     * Formula: EnhancementMaterialCostBase + (CurrentLevel * EnhancementMaterialCostPerLevel)
     * Returns 0 if already at EnhancementMaxLevel.
     *
     * @param CurrentLevel  The asset's current enhancement level (0–4).
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement")
    int32 GetEnhancementMaterialCost(int32 CurrentLevel) const;

    /**
     * Returns the gold fee needed to enhance an asset from its current level
     * to the next level.
     * Formula: EnhancementGoldFeeBase + (CurrentLevel * EnhancementGoldFeePerLevel)
     * Returns 0 if already at EnhancementMaxLevel.
     *
     * @param CurrentLevel  The asset's current enhancement level (0–4).
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement")
    int32 GetEnhancementGoldCost(int32 CurrentLevel) const;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — STAT BONUSES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the flat ATK bonus granted by a weapon's current enhancement level.
     * Called by UVEquipmentComponent::GetAggregateStatBonuses().
     * Returns 0 if WeaponData is null or unenhanced.
     *
     * @param WeaponData  The weapon DataAsset. May be null (returns 0).
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement")
    float GetWeaponEnhancementBonus(UVWeaponData* WeaponData) const;

    /**
     * Returns the flat DEF bonus granted by an armor asset's current enhancement level.
     * Called by UVEquipmentComponent::GetAggregateStatBonuses().
     * Returns 0 if ArmorData is null or unenhanced.
     *
     * @param ArmorData  The armor DataAsset. May be null (returns 0).
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement")
    float GetArmorDEFEnhancementBonus(UVArmorData* ArmorData) const;

    /**
     * Returns the flat RES bonus granted by an armor asset's current enhancement level.
     * Returns 0 if ArmorData is null or unenhanced.
     *
     * @param ArmorData  The armor DataAsset. May be null (returns 0).
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement")
    float GetArmorRESEnhancementBonus(UVArmorData* ArmorData) const;


    // ─────────────────────────────────────────────────────────────────────
    // CANENHANCE CHECKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the weapon can be enhanced (not at max level, player has
     * sufficient WhetstoneFragment items and gold).
     *
     * @param WeaponData    The weapon DataAsset to check. Returns false if null.
     * @param WorldContext  Any UObject in the game world (used to reach VInventory + VCurrencyManager).
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement", meta = (WorldContext = "WorldContext"))
    bool CanEnhanceWeapon(UVWeaponData* WeaponData, UObject* WorldContext) const;

    /**
     * Returns true if the armor can be enhanced (not at max level, player has
     * sufficient ReinforcementKit items and gold).
     *
     * @param ArmorData     The armor DataAsset to check. Returns false if null.
     * @param WorldContext  Any UObject in the game world.
     */
    UFUNCTION(BlueprintPure, Category = "Enhancement", meta = (WorldContext = "WorldContext"))
    bool CanEnhanceArmor(UVArmorData* ArmorData, UObject* WorldContext) const;


    // ─────────────────────────────────────────────────────────────────────
    // ENHANCEMENT ACTIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to enhance a weapon asset.
     *
     * Pipeline:
     *   1. Guard: WeaponData not null.
     *   2. Guard: Current level < EnhancementMaxLevel.
     *   3. Guard: Inventory has >= MaterialCost WhetstoneFragment items.
     *   4. Guard: Player gold >= GoldCost.
     *   5. Consume materials and gold.
     *   6. Increment level in EnhancementLevels map.
     *   7. Broadcast OnEquipmentEnhanced.
     *   8. Trigger stat recalculation for all party members that hold the weapon.
     *
     * @param WeaponData    The weapon DataAsset to enhance.
     * @param WorldContext  Any UObject in the game world.
     * @return              Success or failure reason.
     */
    UFUNCTION(BlueprintCallable, Category = "Enhancement", meta = (WorldContext = "WorldContext"))
    EVEnhancementResult TryEnhanceWeapon(UVWeaponData* WeaponData, UObject* WorldContext);

    /**
     * Attempt to enhance an armor DataAsset.
     *
     * Same pipeline as TryEnhanceWeapon() but uses ReinforcementKit as the material.
     *
     * @param ArmorData     The armor DataAsset to enhance.
     * @param WorldContext  Any UObject in the game world.
     * @return              Success or failure reason.
     */
    UFUNCTION(BlueprintCallable, Category = "Enhancement", meta = (WorldContext = "WorldContext"))
    EVEnhancementResult TryEnhanceArmor(UVArmorData* ArmorData, UObject* WorldContext);


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Copy enhancement data into the save data map.
     * VSaveManager calls this before writing the save file.
     *
     * @param OutLevels  The TMap on FVProtagonistSaveData to write into.
     */
    UFUNCTION(BlueprintCallable, Category = "Enhancement|Save")
    void SaveToSaveData(UPARAM(ref) TMap<FName, int32>& OutLevels) const;

    /**
     * Restore enhancement data from a loaded save.
     * VSaveManager calls this after reading the save file.
     * Replaces the current EnhancementLevels map completely.
     *
     * @param InLevels  The TMap from FVProtagonistSaveData to read from.
     */
    UFUNCTION(BlueprintCallable, Category = "Enhancement|Save")
    void RestoreFromSaveData(const TMap<FName, int32>& InLevels);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast whenever any item is successfully enhanced.
     * VCraftingWidget listens to refresh its enhancement display.
     * VEquipmentWidget listens to update the "+N" badge on slot icons.
     */
    UPROPERTY(BlueprintAssignable, Category = "Enhancement")
    FOnEquipmentEnhanced OnEquipmentEnhanced;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Stores the enhancement level (1–5) for each enhanced DataAsset.
     * Key   = DataAsset FName (e.g. "DA_Weapon_SilverLongsword").
     * Value = enhancement level. Assets with level 0 are not stored.
     *
     * NOTE: Renaming a DataAsset in the Content Browser breaks its key.
     * Use content browser redirectors or fix via save migration.
     */
    UPROPERTY()
    TMap<FName, int32> EnhancementLevels;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the enhancement level stored for the given DataAsset FName.
     * Returns 0 if the asset has not been enhanced or the key is NAME_None.
     *
     * @param AssetName  The DataAsset's FName (from UObject::GetFName()).
     */
    int32 GetLevelForAsset(FName AssetName) const;

    /**
     * Checks whether the player's protagonist has enough of a specific material.
     * Reads VInventoryComponent on the protagonist via GetFirstLocalPlayerController.
     *
     * @param WorldContext  Any UObject in the world (to reach GetWorld).
     * @param MaterialID    The item FName to check (e.g. "WhetstoneFragment").
     * @param RequiredCount Quantity needed.
     * @return              True if inventory holds >= RequiredCount of the material.
     */
    bool HasSufficientMaterials(UObject* WorldContext, FName MaterialID,
                                int32 RequiredCount) const;

    /**
     * Checks whether the player has enough gold for an enhancement.
     * Reads UVCurrencyManager subsystem.
     *
     * @param WorldContext  Any UObject in the world.
     * @param GoldRequired  The gold fee.
     */
    bool HasSufficientGold(UObject* WorldContext, int32 GoldRequired) const;

    /**
     * Deduct materials and gold from the player's resources.
     * Called only after both HasSufficientMaterials() and HasSufficientGold()
     * return true (guards run before this).
     *
     * @param WorldContext  Any UObject in the world.
     * @param MaterialID    The material item FName to consume.
     * @param MaterialCount Quantity to consume.
     * @param GoldCost      Gold to deduct.
     */
    void ConsumeResources(UObject* WorldContext, FName MaterialID,
                          int32 MaterialCount, int32 GoldCost);
};
