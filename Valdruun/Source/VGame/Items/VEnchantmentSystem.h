#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Items/VEquipmentSlot.h"     // FVEquipmentStatBonuses
#include "Items/VEnchantmentData.h"   // UVEnchantmentData
#include "VEnchantmentSystem.generated.h"

// ─── Delegates ───────────────────────────────────────────────────────────────

/**
 * Fired when an enchantment is successfully applied to an item.
 * ItemKey = weapon's FName (asset path name) or armor's ItemID.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnEnchantmentApplied,
    FName, ItemKey,
    FName, EnchantmentID);

/**
 * Fired when an enchantment is removed from an item.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnEnchantmentRemoved,
    FName, ItemKey,
    FName, EnchantmentID);

// ─── Save data wrapper ───────────────────────────────────────────────────────

/**
 * UHT does not allow TArray<FName> as a TMap value in UPROPERTY.
 * This wrapper struct holds the enchantment ID list for one item slot.
 * Used by VEnchantmentSystem save/load and FVEnchantmentSaveData in the save game.
 */
USTRUCT(BlueprintType)
struct FVEnchantmentSlotIDs
{
    GENERATED_BODY()

    /** Ordered list of EnchantmentID FNames applied to this item. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> EnchantmentIDs;
};

// ─── Failure reason ──────────────────────────────────────────────────────────

/**
 * Why CanApplyEnchantment returned false.
 * Passed to the UI so it can display the correct rejection message.
 */
UENUM(BlueprintType)
enum class EVEnchantFailReason : uint8
{
    None              UMETA(DisplayName = "None"),
    SlotsAtMax        UMETA(DisplayName = "Slots At Maximum"),
    AlreadyApplied    UMETA(DisplayName = "Already Applied"),
    WrongItemType     UMETA(DisplayName = "Wrong Item Type"),
    LevelTooLow       UMETA(DisplayName = "Enchanting Level Too Low"),
    NullData          UMETA(DisplayName = "Null Data"),
    InsufficientGold  UMETA(DisplayName = "Insufficient Gold"),
};

/**
 * UVEnchantmentSystem
 *
 * A GameInstanceSubsystem that manages all applied enchantments across all
 * player-owned equipment. It is the single source of truth for which
 * enchantments are on which items.
 *
 * KEY TERMS
 * ──────────
 * ItemKey — the unique FName identifying an item instance:
 *   • Weapons:  the UVWeaponData asset's FName (GetFName(), unique per DataAsset).
 *   • Armor:    the UVArmorData::ItemID FName (must be unique across all armor assets).
 * These match the keys used in VEquipmentComponent.
 *
 * STAT BONUS FLOW
 * ────────────────
 * VEquipmentComponent::GetAggregateStatBonuses() calls
 * GetEnchantmentStatBonuses(ItemKey) for each equipped weapon and armor slot.
 * The returned FVEquipmentStatBonuses is summed into the equipment aggregate.
 * VStatRecalculationSystem::Stage_ApplyEquipmentBonuses() consumes that result.
 * No changes to VStatRecalculationSystem are needed.
 *
 * SLOT CAP ENFORCEMENT
 * ─────────────────────
 * Weapons carry MaxEnchantmentSlots (UVWeaponData.MaxEnchantmentSlots, Phase 101).
 * Armor carries MaxEnchantmentSlots (UVArmorData.MaxEnchantmentSlots, Phase 101).
 * Hard-capped at EnchantmentMaxSlotsHardCap = 3 (VGameConstants.h).
 * CanApplyEnchantment() enforces both limits.
 *
 * SAVE / LOAD
 * ────────────
 * State is stored as TMap<FName, TArray<FName>> — ItemKey → [EnchantmentID, ...].
 * VSaveManager collects/distributes via SaveToSaveData / LoadFromSaveData.
 *
 * GDD reference: § 5.3 — Enchantment System
 * Phase 101 — Enchantment Slot System
 */
UCLASS()
class VGAME_API UVEnchantmentSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // ENCHANTMENT REGISTRY
    // Blueprints/designers register DataAsset pointers at startup so the
    // system can look up stat values from FName IDs stored in save data.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a UVEnchantmentData DataAsset so the system knows its stats.
     * Call from a Blueprint startup manager (e.g. BP_DataRegistry::BeginPlay)
     * before any enchantment lookups occur.
     * Safe to call multiple times with the same asset — duplicates are ignored.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment|Registry")
    void RegisterEnchantmentData(UVEnchantmentData* EnchantmentAsset);

    /**
     * Look up a registered enchantment DataAsset by its EnchantmentID FName.
     * Returns null if not registered.
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment|Registry")
    UVEnchantmentData* GetEnchantmentData(FName EnchantmentID) const;

    /**
     * Returns all registered enchantment DataAssets.
     * Used by VEnchantmentWidget::GetAvailableEnchantments() to populate the
     * available enchantment list filtered by item type and already-applied set.
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment|Registry")
    TArray<UVEnchantmentData*> GetAllRegisteredEnchantments() const;


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Check whether a specific enchantment can be applied to the given item.
     * Validates: slot cap, not already applied, item-type match, enchanting level.
     *
     * @param ItemKey              Weapon FName or Armor ItemID.
     * @param MaxSlotsOnItem       Pulled from UVWeaponData::MaxEnchantmentSlots or
     *                             UVArmorData::MaxEnchantmentSlots by the caller.
     * @param bItemIsWeapon        True for weapons, false for armor/accessories.
     * @param PlayerEnchantLevel   Current Enchanting discipline level (1–5).
     * @param EnchantmentAsset     The enchantment to test.
     * @param OutFailReason        Populated when returning false.
     * @return True if the enchantment can be applied.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment")
    bool CanApplyEnchantment(FName ItemKey,
                             int32 MaxSlotsOnItem,
                             bool bItemIsWeapon,
                             int32 PlayerEnchantLevel,
                             UVEnchantmentData* EnchantmentAsset,
                             EVEnchantFailReason& OutFailReason) const;

    /**
     * Returns all enchantments currently applied to the given item.
     * Returns an empty array if the item has no enchantments.
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment")
    TArray<UVEnchantmentData*> GetAppliedEnchantments(FName ItemKey) const;

    /**
     * Returns how many enchantment slots are currently used on the item.
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment")
    int32 GetUsedSlotCount(FName ItemKey) const;

    /**
     * Accumulate all enchantment stat bonuses for ItemKey into a stat bonus struct.
     * Called by VEquipmentComponent::GetAggregateStatBonuses() for each equipped slot.
     * Returns a zeroed struct if no enchantments are applied.
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment")
    FVEquipmentStatBonuses GetEnchantmentStatBonuses(FName ItemKey) const;


    // ─────────────────────────────────────────────────────────────────────
    // MUTATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply an enchantment to an item. Caller is responsible for calling
     * CanApplyEnchantment() first and deducting gold via VCurrencyManager.
     * Fires OnEnchantmentApplied on success.
     * Logs a warning and returns false if application fails.
     *
     * @param ItemKey              Weapon FName or Armor ItemID.
     * @param MaxSlotsOnItem       From UVWeaponData or UVArmorData.
     * @param bItemIsWeapon        Determines type-mismatch validation.
     * @param PlayerEnchantLevel   Current discipline level.
     * @param EnchantmentAsset     The enchantment to apply.
     * @return True if applied successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment")
    bool ApplyEnchantment(FName ItemKey,
                          int32 MaxSlotsOnItem,
                          bool bItemIsWeapon,
                          int32 PlayerEnchantLevel,
                          UVEnchantmentData* EnchantmentAsset);

    /**
     * Remove a specific enchantment from an item.
     * Fires OnEnchantmentRemoved on success.
     * Returns false if the enchantment is not found on the item.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment")
    bool RemoveEnchantment(FName ItemKey, FName EnchantmentID);

    /**
     * Remove ALL enchantments from an item (e.g. item is unequipped and discarded).
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment")
    void ClearEnchantments(FName ItemKey);


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Serialize applied enchantments into a FName map for VSaveManager.
     * @param OutData  TMap<ItemKey, FVEnchantmentSlotIDs> to populate.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment|Save")
    void SaveToSaveData(TMap<FName, FVEnchantmentSlotIDs>& OutData) const;

    /**
     * Restore applied enchantments from VSaveManager's loaded data.
     * The DataAsset registry (RegisterEnchantmentData) must have been populated
     * before calling this, otherwise restored enchantments will have null DataAsset
     * pointers and contribute zero stat bonuses.
     * @param InData  TMap<ItemKey, FVEnchantmentSlotIDs> loaded from save.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment|Save")
    void LoadFromSaveData(const TMap<FName, FVEnchantmentSlotIDs>& InData);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Fired when an enchantment is successfully applied. */
    UPROPERTY(BlueprintAssignable, Category = "Enchantment|Events")
    FVOnEnchantmentApplied OnEnchantmentApplied;

    /** Fired when an enchantment is successfully removed. */
    UPROPERTY(BlueprintAssignable, Category = "Enchantment|Events")
    FVOnEnchantmentRemoved OnEnchantmentRemoved;


    // ─────────────────────────────────────────────────────────────────────
    // GC — manual reference reporting for nested container
    // ─────────────────────────────────────────────────────────────────────

    /**
     * UHT cannot generate GC tracking for TMap<FName, TArray<TObjectPtr<T>>>.
     * We override AddReferencedObjects to manually report every inner TObjectPtr
     * to the GC, preventing premature collection of applied enchantment assets.
     */
    static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);

private:

    /**
     * Runtime state — maps ItemKey to the ordered list of applied enchantment
     * DataAsset pointers. TObjectPtr used for GC safety.
     * This is the authoritative in-memory enchantment state.
     * IMPORTANT: Not a UPROPERTY — nested TArray<TObjectPtr<>> unsupported by UHT.
     * GC tracking is performed manually via AddReferencedObjects() above.
     */
    TMap<FName, TArray<TObjectPtr<UVEnchantmentData>>> AppliedEnchantments;

    /**
     * Registry of all known enchantment DataAssets, keyed by EnchantmentID.
     * Populated by RegisterEnchantmentData() at startup.
     * Single-level TMap<FName, TObjectPtr<T>> is supported by UHT as UPROPERTY.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVEnchantmentData>> EnchantmentRegistry;
};
