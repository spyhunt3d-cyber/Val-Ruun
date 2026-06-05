#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/DataAsset.h"

// Forward declarations — full includes in VDataRegistry.cpp
class UVItemData;
class UVWeaponData;
class UVArmorData;     // Phase 102 — body armor and accessory DataAssets
class UVSkillNode;
class UVQuestData;
class UVEnemyData;
class UVNPCData;
class UVZoneData;
class UVCompanionData;
class UVClassBase;

#include "VDataRegistry.generated.h"


/**
 * UVDataRegistry
 *
 * Central lookup for all UDataAsset instances in Valdruun.
 * Implemented as a GameInstanceSubsystem — one instance exists for the
 * lifetime of the game session.
 *
 * PURPOSE
 * ────────
 * Prevents scattered asset references throughout the codebase.
 * All systems that need to find a DataAsset by ID call through this registry
 * rather than holding direct TObjectPtr references or calling StaticLoadObject.
 *
 * HOW IT WORKS
 * ─────────────
 * 1. Designer populates the registry's TArray fields in a Blueprint subclass
 *    BP_DataRegistry (a Blueprint subclass of UVDataRegistry) by assigning
 *    all DataAsset references in the editor.
 * 2. On Initialize(), the registry indexes all assigned assets into TMap<FName, T*>
 *    lookup tables keyed by each asset's ID field (ItemID, WeaponTypeID, etc.).
 * 3. Any game system calls GetItem(), GetWeapon(), etc. to retrieve assets by ID.
 *    All getters return nullptr on miss and log a warning — callers must null-check.
 *
 * BLUEPRINT SUBCLASS SETUP
 * ─────────────────────────
 * Create BP_DataRegistry in Content/Blueprints/Core/ as a subclass of UVDataRegistry.
 * Assign every DA_Item_*, DA_Weapon_*, DA_Skill_*, DA_Quest_*, DA_Enemy_*,
 * DA_NPC_*, DA_Zone_* asset to the corresponding TArray in BP_DataRegistry's defaults.
 * The subclass is specified in the project's GameInstance settings.
 *
 * VALIDATION
 * ───────────
 * ValidateRegistry() compares loaded asset counts against expected counts from
 * VAllItemsData.h, VAllWeaponsData.h, etc. and logs warnings for any missing assets.
 * Called automatically on Initialize() and can be called manually from console.
 *
 * GDD reference:  Technical GDD §8 DataTable Integration (Phase 48)
 *                 "VDataTableRegistry (centralized UDataTable loading)"
 * Phase:          Phase 48 — Data Table Registry
 *
 * USAGE
 * ──────
 * // Anywhere you have a valid World context:
 * UVDataRegistry* Registry = UVDataRegistry::Get(WorldContextObject);
 * if (Registry)
 * {
 *     UVItemData* Item = Registry->GetItem(VItemIDs::Hearthvial);
 *     if (Item) { ... }
 * }
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVDataRegistry : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────────

    /** Called when the subsystem is initialized. Builds all lookup maps and validates. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Called on shutdown. Clears all maps to avoid stale pointer references. */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────────
    // STATIC ACCESSOR
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Get the registry from any object with a valid World context.
     * Returns nullptr if not yet initialized or if WorldContextObject is invalid.
     * Always null-check the result.
     *
     * Usage: UVDataRegistry::Get(this)
     */
    UFUNCTION(BlueprintPure, Category = "Data Registry",
              meta = (WorldContext = "WorldContextObject", DisplayName = "Get Data Registry"))
    static UVDataRegistry* Get(const UObject* WorldContextObject);


    // ─────────────────────────────────────────────────────────────────────────
    // ITEM LOOKUP
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up an item DataAsset by its ItemID.
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VItemIDs namespace constants (VAllItemsData.h) for the ItemID argument:
     *   GetItem(VItemIDs::Hearthvial)
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Items")
    UVItemData* GetItem(FName ItemID) const;

    /**
     * Returns the full map of all registered items.
     * Use for iteration (shop stock generation, codex population, etc.).
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Items")
    TArray<UVItemData*> GetAllItems() const;


    // ─────────────────────────────────────────────────────────────────────────
    // ARMOR LOOKUP (Phase 102)
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up a body armor DataAsset by its ItemID.
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VArmorIDs namespace constants (VAllArmorData.h):
     *   GetArmor(VArmorIDs::IronBrigandine)
     *   GetArmor(VArmorIDs::ResonantCitadelArmor)
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Armor")
    UVArmorData* GetArmor(FName ArmorID) const;

    /**
     * Get all registered body armor DataAssets.
     * Used by equipment screens and shop stock generation for armor.
     * Does NOT include accessories — use GetAllAccessories() for those.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Armor")
    TArray<UVArmorData*> GetAllArmor() const;

    /**
     * Get all armor pieces at or below a required level.
     * Used by shops to filter stock to level-appropriate gear.
     *
     * @param MaxLevel  Only return armor with RequiredLevel <= MaxLevel.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Armor")
    TArray<UVArmorData*> GetArmorByMaxLevel(int32 MaxLevel) const;


    // ─────────────────────────────────────────────────────────────────────────
    // ACCESSORY LOOKUP (Phase 102)
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up an accessory DataAsset by its ItemID.
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VAccessoryIDs namespace constants (VAllAccessoriesData.h):
     *   GetAccessory(VAccessoryIDs::LeylineAmber)
     *   GetAccessory(VAccessoryIDs::BerserkerBand)
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Accessories")
    UVArmorData* GetAccessory(FName AccessoryID) const;

    /**
     * Get all registered accessory DataAssets.
     * Used by equipment screens and accessory shop stock.
     * Does NOT include body armor — use GetAllArmor() for those.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Accessories")
    TArray<UVArmorData*> GetAllAccessories() const;

    /**
     * Get all accessories at or below a required level.
     * Used by shops to filter stock to level-appropriate gear.
     *
     * @param MaxLevel  Only return accessories with RequiredLevel <= MaxLevel.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Accessories")
    TArray<UVArmorData*> GetAccessoriesByMaxLevel(int32 MaxLevel) const;


    // ─────────────────────────────────────────────────────────────────────────
    // WEAPON LOOKUP
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up a weapon DataAsset by its weapon asset ID (e.g. "IronLongsword").
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VWeaponAssetIDs namespace constants (VAllWeaponsData.h).
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Weapons")
    UVWeaponData* GetWeapon(FName WeaponAssetID) const;

    /**
     * Get all weapons of a given type across all tiers.
     * Useful for shop stock: GetWeaponsByType(EVWeaponType::Longsword) returns
     * all 5 tier variants of the longsword.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Weapons")
    TArray<UVWeaponData*> GetWeaponsByType(EVWeaponType WeaponType) const;

    /**
     * Get all registered weapons. Used for weapon selection screens.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Weapons")
    TArray<UVWeaponData*> GetAllWeapons() const;


    // ─────────────────────────────────────────────────────────────────────────
    // SKILL NODE LOOKUP
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up a skill node DataAsset by its NodeID.
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VSkillIDs sub-namespaces (VAllSkillsData.h):
     *   GetSkill(VSkillIDs::Ruinedge::Cleave)
     *   GetSkill(VSkillIDs::WT_Longsword::SoldiersCut)
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Skills")
    UVSkillNode* GetSkill(FName NodeID) const;

    /**
     * Get all 8 class skill nodes for a given class type.
     * Returns in tier order (T1→T5, Signature, Forbidden).
     * Returns empty array if class has no registered nodes.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Skills")
    TArray<UVSkillNode*> GetClassSkillNodes(EVClassType ClassType) const;

    /**
     * Get all 5 weapon skill nodes for a given weapon type.
     * Returns in tier order (T1, T2a, T2b, T3, Mastery).
     * Returns empty array if weapon type has no registered nodes.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Skills")
    TArray<UVSkillNode*> GetWeaponSkillNodes(EVWeaponType WeaponType) const;


    // ─────────────────────────────────────────────────────────────────────────
    // QUEST LOOKUP
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up a quest DataAsset by its QuestID.
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VQuestIDs sub-namespaces (VAllQuestsData.h):
     *   GetQuest(VQuestIDs::Story::SmokeOnTheRidge)
     *   GetQuest(VQuestIDs::BlackBoard::DossierDelivery)
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Quests")
    UVQuestData* GetQuest(FName QuestID) const;

    /**
     * Get all registered guild commissions accessible at a given Unveiled Rank.
     * Used by VGuildPost to populate the commission board.
     * MinRank: only return quests with MinUnveiledRank <= this value.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Quests")
    TArray<UVQuestData*> GetGuildCommissions(int32 MinRank) const;

    /** Get all Black Board quests (MinUnveiledRank == 5 and bRequiresBlackMarketAccess). */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Quests")
    TArray<UVQuestData*> GetBlackBoardQuests() const;


    // ─────────────────────────────────────────────────────────────────────────
    // ENEMY LOOKUP
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up an enemy DataAsset by its EnemyID.
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VEnemyIDs sub-namespaces (VAllEnemiesData.h):
     *   GetEnemy(VEnemyIDs::Riftborn::HollowWolf)
     *   GetEnemy(VEnemyIDs::Archons::Valdris)
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Enemies")
    UVEnemyData* GetEnemy(FName EnemyID) const;

    /**
     * Get all enemies of a given tier.
     * Used by VSpawnManager to build encounter tables per zone/chapter.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Enemies")
    TArray<UVEnemyData*> GetEnemiesByTier(EVEnemyTier Tier) const;


    // ─────────────────────────────────────────────────────────────────────────
    // NPC LOOKUP
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up an NPC DataAsset by its NPCID.
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VNPCIDs sub-namespaces (VAllNPCsData.h):
     *   GetNPC(VNPCIDs::Story::ElderBram)
     *   GetNPC(VNPCIDs::Companions::Keth)
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|NPCs")
    UVNPCData* GetNPC(FName NPCID) const;

    /**
     * Get all NPCs registered as living in a given city.
     * Used by VNPCManager::GetNPCsInCity() for city population.
     * CityID must match VCityIDs namespace constants (VAllZonesData.h).
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|NPCs")
    TArray<UVNPCData*> GetNPCsByCity(FName CityID) const;


    // ─────────────────────────────────────────────────────────────────────────
    // ZONE LOOKUP
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Look up a zone DataAsset by its ZoneID.
     * Returns nullptr and logs a warning if the ID is not registered.
     *
     * Use VZoneIDs sub-namespaces (VAllZonesData.h):
     *   GetZone(VZoneIDs::Selmyra::Firstaria)
     *   GetZone(VZoneIDs::Rimvael::DNG_VethkarrUnderice)
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Zones")
    UVZoneData* GetZone(FName ZoneID) const;

    /** Get all non-dungeon zones. Used by VWorldMapWidget and VFastTravelWidget. */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Zones")
    TArray<UVZoneData*> GetAllOverworldZones() const;

    /** Get all dungeon zones. Used by VDungeonManager. */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Zones")
    TArray<UVZoneData*> GetAllDungeonZones() const;

    /**
     * Get all zones belonging to a given kingdom.
     * Used by VWorldMapWidget to group pins by kingdom.
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Zones")
    TArray<UVZoneData*> GetZonesByKingdom(EVKingdom Kingdom) const;


    // ─────────────────────────────────────────────────────────────────────────
    // VALIDATION
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Validate that all expected DataAssets are registered.
     * Logs a warning for each missing asset reference.
     * Expected counts come from VAllItemsData.h, VAllWeaponsData.h, etc. constants.
     * Called automatically during Initialize(). Call manually from console for QA.
     *
     * GDD Technical QA Checklist: "verify VDataTableRegistry successfully loads
     * all registered DataTable assets at startup."
     */
    UFUNCTION(BlueprintCallable, Category = "Data Registry|Validation", CallInEditor)
    void ValidateRegistry() const;

    /**
     * Returns true if all expected assets are present.
     * Quick check for runtime assertion — use ValidateRegistry() for the full log.
     */
    UFUNCTION(BlueprintPure, Category = "Data Registry|Validation")
    bool IsFullyLoaded() const;


    // ─────────────────────────────────────────────────────────────────────────
    // DESIGNER-ASSIGNED ARRAYS (populated in BP_DataRegistry Blueprint defaults)
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * All item DataAssets. Populated in BP_DataRegistry with all DA_Item_* assets.
     * Count should match: 14 consumables + 11 key items + 10 materials = 35 total.
     * GDD §19 Crafting, §20 Economy, §20 Black Market.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|Items")
    TArray<TObjectPtr<UVItemData>> AllItemAssets;

    /**
     * All body armor DataAssets. Populated in BP_DataRegistry with all DA_Armor_* assets.
     * Count: 33 armor pieces minimum (VAllArmorData.h defines 33 entries).
     * Only EVEquipmentSlot::Armor assets go here — accessories go in AllAccessoryAssets.
     * GDD §5.2 Equipment Slots (Armor slot).
     * Phase 102 — VAllArmorData.h.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|Armor")
    TArray<TObjectPtr<UVArmorData>> AllArmorAssets;

    /**
     * All accessory DataAssets. Populated in BP_DataRegistry with all DA_Accessory_* assets.
     * Count: 21 accessories minimum (VAllAccessoriesData.h defines 21 entries).
     * Only EVEquipmentSlot::Accessory assets go here — body armor goes in AllArmorAssets.
     * GDD §5.2 Equipment Slots (Accessory slot).
     * Phase 102 — VAllAccessoriesData.h.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|Accessories")
    TArray<TObjectPtr<UVArmorData>> AllAccessoryAssets;

    /**
     * All weapon DataAssets. Populated with all DA_Weapon_* assets.
     * Count: 13 weapons × 5 tiers = 65 standard + Runesword variants + 2 specials.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|Weapons")
    TArray<TObjectPtr<UVWeaponData>> AllWeaponAssets;

    /**
     * All skill node DataAssets. Populated with all DA_Skill_* assets.
     * Count should match 153: 88 class nodes + 65 weapon nodes.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|Skills")
    TArray<TObjectPtr<UVSkillNode>> AllSkillAssets;

    /**
     * All quest DataAssets. Populated with all DA_Quest_* assets.
     * Count: 6 story + 20 side + 10 Black Board = 36 minimum.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|Quests")
    TArray<TObjectPtr<UVQuestData>> AllQuestAssets;

    /**
     * All enemy DataAssets. Populated with all DA_Enemy_* assets.
     * Count: 6 Riftborn + 4 Veilbound + 4 Seraphveil + 8 Wardens + 9 Lords + 7 Archons = 38 minimum.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|Enemies")
    TArray<TObjectPtr<UVEnemyData>> AllEnemyAssets;

    /**
     * All NPC DataAssets. Populated with all DA_NPC_* assets.
     * Count: 3 story + 8 companions + 7 leaders + 10 guild contacts + 2 special = 30 minimum.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|NPCs")
    TArray<TObjectPtr<UVNPCData>> AllNPCAssets;

    /**
     * All zone DataAssets. Populated with all DA_Zone_* assets.
     * Count: 27 overworld + 9 dungeon = 36 total.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Registry|Zones")
    TArray<TObjectPtr<UVZoneData>> AllZoneAssets;


private:

    // ─────────────────────────────────────────────────────────────────────────
    // LOOKUP MAPS — built from AllXxxAssets arrays in Initialize()
    // ─────────────────────────────────────────────────────────────────────────

    /** Indexed on UVItemData::ItemID. Built in Initialize(). */
    TMap<FName, TObjectPtr<UVItemData>>     ItemMap;

    /**
     * Indexed on UVArmorData::ItemID for body armor assets.
     * Built from AllArmorAssets in Initialize() via BuildArmorMap().
     * Phase 102.
     */
    TMap<FName, TObjectPtr<UVArmorData>>    ArmorMap;

    /**
     * Indexed on UVArmorData::ItemID for accessory assets.
     * Built from AllAccessoryAssets in Initialize() via BuildAccessoryMap().
     * Phase 102.
     */
    TMap<FName, TObjectPtr<UVArmorData>>    AccessoryMap;

    /** Indexed on UVWeaponData asset ID (WeaponType + Tier as string). Built in Initialize(). */
    TMap<FName, TObjectPtr<UVWeaponData>>   WeaponMap;

    /** Indexed on UVSkillNode::NodeID. Built in Initialize(). */
    TMap<FName, TObjectPtr<UVSkillNode>>    SkillMap;

    /** Indexed on UVQuestData::QuestID. Built in Initialize(). */
    TMap<FName, TObjectPtr<UVQuestData>>    QuestMap;

    /** Indexed on UVEnemyData::EnemyID. Built in Initialize(). */
    TMap<FName, TObjectPtr<UVEnemyData>>    EnemyMap;

    /** Indexed on UVNPCData::NPCID. Built in Initialize(). */
    TMap<FName, TObjectPtr<UVNPCData>>      NPCMap;

    /** Indexed on UVZoneData::ZoneID. Built in Initialize(). */
    TMap<FName, TObjectPtr<UVZoneData>>     ZoneMap;

    /** Set when Initialize() completes all map builds without errors. */
    bool bIsFullyLoaded = false;

    // ─────────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────────

    /** Builds all 9 lookup maps from the designer-assigned asset arrays. */
    void BuildAllMaps();

    /** Builds ItemMap from AllItemAssets. Logs duplicates and nulls. */
    void BuildItemMap();

    /** Builds WeaponMap from AllWeaponAssets. Uses DisplayName + Tier as key. */
    void BuildWeaponMap();

    /** Builds SkillMap from AllSkillAssets. */
    void BuildSkillMap();

    /** Builds QuestMap from AllQuestAssets. */
    void BuildQuestMap();

    /** Builds EnemyMap from AllEnemyAssets. */
    void BuildEnemyMap();

    /** Builds NPCMap from AllNPCAssets. */
    void BuildNPCMap();

    /** Builds ZoneMap from AllZoneAssets. */
    void BuildZoneMap();

    /**
     * Builds ArmorMap from AllArmorAssets (body armor only, ValidSlot == Armor).
     * Phase 102.
     */
    void BuildArmorMap();

    /**
     * Builds AccessoryMap from AllAccessoryAssets (accessories, ValidSlot == Accessory).
     * Phase 102.
     */
    void BuildAccessoryMap();

    /**
     * Validates that the registry is populated with the correct number of assets.
     * Expected counts are compile-time constants below.
     */
    void ValidateAssetCounts() const;

    // ─────────────────────────────────────────────────────────────────────────
    // EXPECTED ASSET COUNTS (from data definition headers — used in validation)
    // ─────────────────────────────────────────────────────────────────────────

    /** Total items: 14 consumables + 11 key items + 10 crafting materials. VAllItemsData.h. */
    static constexpr int32 ExpectedItemCount        = 35;

    /** Total weapon assets: 13 weapon types × 5 tiers + Runesword element variants + 2 specials. VAllWeaponsData.h. */
    static constexpr int32 ExpectedWeaponMinCount   = 67;   // minimum (may be higher with elemental variants)

    /** Total skill nodes: 11 classes × 8 + 13 weapons × 5 = 153. VAllSkillsData.h. */
    static constexpr int32 ExpectedSkillCount       = 153;

    /** Total quests: 6 story + 20 side + 10 Black Board. VAllQuestsData.h. */
    static constexpr int32 ExpectedQuestMinCount    = 36;

    /** Total enemies: 6+4+4+8+9+7 = 38 minimum. VAllEnemiesData.h. */
    static constexpr int32 ExpectedEnemyMinCount    = 38;

    /** Total NPCs: ~30 named NPCs minimum. VAllNPCsData.h. */
    static constexpr int32 ExpectedNPCMinCount      = 30;

    /** Total zones: 27 overworld + 9 dungeons = 36. VAllZonesData.h. */
    static constexpr int32 ExpectedZoneCount        = 36;

    /**
     * Total armor pieces: 33 minimum (6 heavy + 6 medium + 6 light + 10 kingdom + 3 special).
     * VAllArmorData.h. Phase 102.
     */
    static constexpr int32 ExpectedArmorMinCount    = 33;

    /**
     * Total accessories: 21 minimum (6 survival + 4 ATK + 5 MAG + 4 SPD + 3 special).
     * VAllAccessoriesData.h. Phase 102.
     */
    static constexpr int32 ExpectedAccessoryMinCount = 21;
};
