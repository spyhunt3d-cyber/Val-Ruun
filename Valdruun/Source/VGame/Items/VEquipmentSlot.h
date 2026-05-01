#pragma once

#include "CoreMinimal.h"
#include "VEquipmentSlot.generated.h"


// =============================================================================
// EQUIPMENT SLOT ENUM
// =============================================================================

/**
 * EVEquipmentSlot
 *
 * The four equipment slots available to every character.
 *
 * Slot rules (GDD § 5.2):
 *   PrimaryWeapon  — always available (Level 1+). Holds UVWeaponData*.
 *   SecondaryWeapon— locked until Level 5 (SecondWeaponSlotLevel). Holds UVWeaponData*.
 *   Armor          — always available. Holds UVItemData* (EVItemType::Equipment).
 *   Accessory      — always available. Holds UVItemData* (EVItemType::Equipment).
 *
 * Phase 58 — Equipment System
 */
UENUM(BlueprintType)
enum class EVEquipmentSlot : uint8
{
    /**
     * Primary weapon slot — always available.
     * Changing this slot notifies VSkillStateTracker and reloads the weapon skill tree.
     */
    PrimaryWeapon   UMETA(DisplayName = "Primary Weapon"),

    /**
     * Secondary weapon slot — locked until Level 5 (SecondWeaponSlotLevel).
     * Shown as locked in VEquipmentWidget before that level.
     */
    SecondaryWeapon UMETA(DisplayName = "Secondary Weapon"),

    /**
     * Armor slot — accepts VItemData with ItemType == Equipment.
     * Provides DEF and RES bonuses.
     * NOTE: Phase 58 stub — VItemData has no stat bonus fields yet.
     * Stat bonuses require VArmorData (future patch).
     */
    Armor           UMETA(DisplayName = "Armor"),

    /**
     * Accessory slot — accepts VItemData with ItemType == Equipment.
     * Provides miscellaneous bonuses (SPD, MAG, RES, etc.).
     * NOTE: Phase 58 stub — VItemData has no stat bonus fields yet.
     * Stat bonuses require VArmorData (future patch).
     */
    Accessory       UMETA(DisplayName = "Accessory")
};


// =============================================================================
// AGGREGATE EQUIPMENT STAT BONUSES
// =============================================================================

/**
 * FVEquipmentStatBonuses
 *
 * The combined stat bonuses from ALL equipped items on one character.
 * Computed by UVEquipmentComponent::GetAggregateStatBonuses() and fed into
 * UVStatRecalculationSystem::RecalculateAll() as the equipment layer.
 *
 * Phase 58 note:
 *   ATKBonus is the only live field — sourced from UVWeaponData::ATKBonus.
 *   DEFBonus and RESBonus are always 0.0 until VArmorData is created.
 *   When VArmorData arrives, add a VArmorData->DEFBonus field and populate
 *   FVEquipmentStatBonuses::DEFBonus here.
 *
 * Phase 58 — Equipment System
 */
USTRUCT(BlueprintType)
struct FVEquipmentStatBonuses
{
    GENERATED_BODY()

    /** Sum of ATKBonus from PrimaryWeapon + SecondaryWeapon. */
    UPROPERTY(BlueprintReadOnly, Category = "Equipment Bonuses")
    float ATKBonus = 0.0f;

    /**
     * Flat DEF bonus from Armor slot.
     * Always 0.0 in Phase 58 — requires VArmorData (future patch).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Equipment Bonuses")
    float DEFBonus = 0.0f;

    /**
     * Flat MAG bonus from equipped items (e.g. Resonant weapons with MagType).
     * Always 0.0 in Phase 58 — no current source.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Equipment Bonuses")
    float MAGBonus = 0.0f;

    /**
     * Flat RES bonus from Armor and Accessory slots.
     * Always 0.0 in Phase 58 — requires VArmorData (future patch).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Equipment Bonuses")
    float RESBonus = 0.0f;

    /**
     * Flat SPD bonus from accessories (e.g. Swiftcord Bracelet).
     * Always 0.0 in Phase 58 — requires VArmorData (future patch).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Equipment Bonuses")
    float SPDBonus = 0.0f;

    /**
     * Flat MaxHP bonus from accessories (e.g. Lifestone Ring).
     * Always 0.0 in Phase 58 — requires VArmorData (future patch).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Equipment Bonuses")
    float MaxHPBonus = 0.0f;

    /**
     * Flat MaxMP bonus from accessories (e.g. Aethori Tideband).
     * Phase 101: populated by Weave enchantments with StatTag = "MaxMP".
     */
    UPROPERTY(BlueprintReadOnly, Category = "Equipment Bonuses")
    float MaxMPBonus = 0.0f;
};
