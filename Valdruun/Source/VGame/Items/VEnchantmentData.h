#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"           // EVEnchantmentType (added Phase 101)
#include "VEnchantmentData.generated.h"

/**
 * UVEnchantmentData
 *
 * A DataAsset defining one enchantment that can be applied to a weapon or armor slot.
 * Create one DataAsset per enchantment in the Content Browser
 * (e.g. DA_Enchant_SteelImprint, DA_Enchant_SwiftWeave, DA_Enchant_IronBinding).
 *
 * ENCHANTMENT TYPES
 * ─────────────────
 * EVEnchantmentType::Imprint  — Weapon-only. Adds flat ATKBonus + MAGBonus.
 * EVEnchantmentType::Weave    — Armor/accessory. Adds a flat bonus to one stat
 *                               identified by StatTag (FName matching a stat name:
 *                               "ATK", "DEF", "MAG", "RES", "SPD", "MaxHP", "MaxMP").
 * EVEnchantmentType::Binding  — Armor/accessory. Adds flat RESBonus (magic resistance).
 *
 * HOW STAT BONUSES FLOW
 * ──────────────────────
 * VEnchantmentSystem::GetEnchantmentStatBonuses(ItemKey) accumulates all applied
 * enchantments for a given item into an FVEquipmentStatBonuses struct.
 * VEquipmentComponent::GetAggregateStatBonuses() calls that method for each
 * equipped weapon and armor slot and sums the results in (Phase 101).
 * VStatRecalculationSystem::Stage_ApplyEquipmentBonuses() already consumes
 * FVEquipmentStatBonuses — enchantments therefore flow through the existing
 * equipment stat pipeline with no changes to VStatRecalculationSystem.
 *
 * SLOT LIMIT ENFORCEMENT
 * ───────────────────────
 * VEnchantmentSystem::CanApplyEnchantment() checks current applied count
 * against the item's MaxEnchantmentSlots (from UVWeaponData or UVArmorData).
 * Hard-capped at EnchantmentMaxSlotsHardCap (3) defined in VGameConstants.h.
 *
 * GDD reference: § 5.3 — Enchantment System
 * Phase 101 — Enchantment Slot System
 */
UCLASS(BlueprintType)
class VGAME_API UVEnchantmentData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this enchantment. Must match the FName used in
     * VEnchantmentSystem's applied-enchantment map. E.g. "SteelImprint".
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName EnchantmentID;

    /** Display name shown in the enchantment panel and item tooltip. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /** Flavor description shown in the enchantment selection tooltip. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText Description;

    /**
     * Which enchantment category this is.
     * Imprint = weapon, Weave/Binding = armor/accessory.
     * VEnchantmentSystem::CanApplyEnchantment() validates that the item type
     * matches the enchantment type before allowing application.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVEnchantmentType EnchantmentType = EVEnchantmentType::None;


    // ─────────────────────────────────────────────────────────────────────
    // STAT BONUSES (Imprint — weapon only)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Flat ATK bonus applied when this Imprint enchantment is on a weapon.
     * Only used when EnchantmentType == Imprint. Ignored otherwise.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats — Imprint",
              meta = (ClampMin = "0.0", EditCondition = "EnchantmentType == EVEnchantmentType::Imprint"))
    float ImprintATKBonus = 0.0f;

    /**
     * Flat MAG bonus applied when this Imprint enchantment is on a weapon.
     * Only used when EnchantmentType == Imprint. Ignored otherwise.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats — Imprint",
              meta = (ClampMin = "0.0", EditCondition = "EnchantmentType == EVEnchantmentType::Imprint"))
    float ImprintMAGBonus = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // STAT BONUSES (Weave — armor/accessory)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which stat this Weave enchantment boosts.
     * Valid FName values: "ATK", "DEF", "MAG", "RES", "SPD", "MaxHP", "MaxMP".
     * VEnchantmentSystem maps this to the appropriate FVEquipmentStatBonuses field.
     * Only used when EnchantmentType == Weave. Ignored otherwise.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats — Weave",
              meta = (EditCondition = "EnchantmentType == EVEnchantmentType::Weave"))
    FName WeaveStatTag;

    /**
     * Flat bonus added to the stat identified by WeaveStatTag.
     * Only used when EnchantmentType == Weave. Ignored otherwise.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats — Weave",
              meta = (ClampMin = "0.0", EditCondition = "EnchantmentType == EVEnchantmentType::Weave"))
    float WeaveStatBonus = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // STAT BONUSES (Binding — armor/accessory)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Flat RES bonus added by this Binding enchantment.
     * RES reduces magical damage and status effect durations (GDD § 4.1).
     * Only used when EnchantmentType == Binding. Ignored otherwise.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats — Binding",
              meta = (ClampMin = "0.0", EditCondition = "EnchantmentType == EVEnchantmentType::Binding"))
    float BindingRESBonus = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // CRAFTING / ECONOMY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Minimum enchanting crafting discipline level required to apply this enchantment.
     * Range: 1–5, matching the VCraftingSystem::EVCraftingDiscipline::Enchanting level.
     * Level 1 = basic enchantments (Iron-tier gear).
     * Level 5 = Resonant-tier enchantments only.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting",
              meta = (ClampMin = "1", ClampMax = "5"))
    int32 RequiredEnchantingLevel = 1;

    /**
     * Gold cost for the player to apply this enchantment at an enchanting station.
     * Hired enchanter cost = GoldCost × EnchantmentHiredEnchanterCostMultiplier (2×).
     * Set to 0 for enchantments unlocked via quest rewards (no cost to apply).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting",
              meta = (ClampMin = "0"))
    int32 GoldCost = 0;


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Small icon shown in the enchantment slot on the equipment screen.
     * Recommended size: 32×32 px.
     * Null = Blueprint shows a generic rune glyph fallback.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    TObjectPtr<UTexture2D> EnchantmentIcon;

    /**
     * Color used to tint the enchantment name and slot border in the UI.
     * Imprint = warm orange, Weave = soft green, Binding = deep blue by convention.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    FLinearColor EnchantmentColor = FLinearColor::White;
};
