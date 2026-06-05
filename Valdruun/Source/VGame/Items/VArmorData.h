#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Items/VEquipmentSlot.h"   // EVEquipmentSlot — to indicate which slot this armor goes in
#include "VArmorData.generated.h"

/**
 * UVArmorData
 *
 * A DataAsset defining one piece of armor or accessory.
 * Create one DataAsset per armor item in the Content Browser
 * (e.g. DA_Armor_IronBrigandine, DA_Armor_GaleRealmCloak).
 *
 * RELATIONSHIP TO VItemData
 * ──────────────────────────
 * VArmorData is NOT a subclass of UVItemData. It is a separate DataAsset class,
 * mirroring how UVWeaponData is separate from UVItemData.
 * The `ItemID` field is a cross-reference to the matching UVItemData entry —
 * UVItemData owns display/economy/inventory data; UVArmorData owns the stat bonuses
 * and equip-slot targeting.
 *
 * Example: DA_Armor_IronBrigandine holds DEFBonus=8, RESBonus=3, SPDBonus=-1.
 * The corresponding UVItemData entry "IronBrigandine" holds DisplayName, GoldValue,
 * and EVItemType::Equipment so it appears in the inventory screen.
 *
 * STAT BONUS PIPELINE
 * ────────────────────
 * UVEquipmentComponent::EquipArmor() stores the asset.
 * UVEquipmentComponent::GetAggregateStatBonuses() reads DEFBonus, RESBonus, SPDBonus
 * and adds them (plus any VEquipmentEnhancementSystem bonuses) to FVEquipmentStatBonuses.
 * UVStatRecalculationSystem::Stage_ApplyEquipmentBonuses() consumes that struct.
 *
 * ACCESSORY SUPPORT
 * ──────────────────
 * Accessories use the same class. Set ValidSlot = EVEquipmentSlot::Accessory.
 * Phase 77: Accessories have no stat bonuses (VAccessoryData is a future system).
 * The DEF/RES/SPD fields remain 0 for Accessory assets until that system exists.
 *
 * NAMING CONVENTION
 * ──────────────────
 * DataAsset names: DA_Armor_<Name> for armor, DA_Accessory_<Name> for accessories.
 * ItemID must match the VItemData FName exactly (e.g. "IronBrigandine").
 *
 * GDD reference: § 5.2 — Equipment Slots (Armor, Accessory)
 * Phase 77 — Crafting UI & Equipment Enhancement
 */
UCLASS(BlueprintType)
class VGAME_API UVArmorData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cross-reference to the matching UVItemData entry.
     * Must be an FName matching a UVItemData::ItemID with EVItemType::Equipment.
     * Used by VInventoryComponent::AddItem() when unequipping (returning to inventory)
     * and by the equipment screen to display item details.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName ItemID;

    /**
     * Display name shown in inventory, shop, and equipment screens.
     * Typically matches the corresponding UVItemData::DisplayName.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /**
     * Flavor description shown on the armor tooltip.
     * Describes what the armor looks like and where it came from.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText Description;

    /**
     * Which equipment slot this armor or accessory targets.
     * Must be EVEquipmentSlot::Armor or EVEquipmentSlot::Accessory — weapon
     * slots are invalid here (EquipArmor() will reject them with a log error).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVEquipmentSlot ValidSlot = EVEquipmentSlot::Armor;


    // ─────────────────────────────────────────────────────────────────────
    // STAT BONUSES
    // ─────────────────────────────────────────────────────────────────────

    // ─────────────────────────────────────────────────────────────────────
    // STAT BONUSES — Armor (DEF / RES / SPD)
    // ─────────────────────────────────────────────────────────────────────
    //
    // These three stats are primarily used by body armor.
    // Accessories typically leave these at 0 and use the ATK/MAG/MaxHP/MaxMP
    // fields below instead.

    /**
     * Flat DEF bonus added to the character's DEF stat while this armor is equipped.
     * Consumed by UVEquipmentComponent::GetAggregateStatBonuses() → Stage 2 of
     * UVStatRecalculationSystem, which applies the equipment layer.
     * Accessories should leave this at 0.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Armor",
              meta = (ClampMin = "0.0"))
    float DEFBonus = 0.0f;

    /**
     * Flat RES bonus added to the character's RES stat while this armor is equipped.
     * RES reduces magical damage and status effect durations (GDD § 4.1).
     * Light robes may have high RES; heavy plate has low RES.
     * Accessories should leave this at 0.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Armor",
              meta = (ClampMin = "0.0"))
    float RESBonus = 0.0f;

    /**
     * Flat SPD bonus added to the character's SPD stat while this armor is equipped.
     * Heavy armor may leave this at 0 while light armor may add +4–14 SPD.
     * Can also appear on SPD-focused accessories.
     *
     * Note: ClampMin = 0 applies in the editor data asset only. C++ may still read
     * negative values if set programmatically — clamp at stat recalculation stage.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Armor",
              meta = (ClampMin = "0.0"))
    float SPDBonus = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // STAT BONUSES — Accessory (ATK / MAG / MaxHP / MaxMP)
    // ─────────────────────────────────────────────────────────────────────
    //
    // These four stats are primarily used by accessories (rings, amulets, talismans).
    // Body armor should leave these at 0.
    // Phase 102 — VAllAccessoriesData.h populates these for each accessory.

    /**
     * Flat ATK bonus added while this accessory is equipped.
     * Used by combat accessories (e.g. BerserkerBand, StrengthBracelet).
     * Consumed by UVEquipmentComponent::GetAggregateStatBonuses().
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Accessory",
              meta = (ClampMin = "0.0"))
    float ATKBonus = 0.0f;

    /**
     * Flat MAG bonus added while this accessory is equipped.
     * Used by spellcaster accessories (e.g. ArcaneRing, LeylineAmber).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Accessory",
              meta = (ClampMin = "0.0"))
    float MAGBonus = 0.0f;

    /**
     * Flat MaxHP bonus added while this accessory is equipped.
     * Increases maximum HP (does NOT restore current HP on equip).
     * Used by survivability accessories (e.g. GuardianTalisman, MarenCoralRing).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Accessory",
              meta = (ClampMin = "0.0"))
    float MaxHPBonus = 0.0f;

    /**
     * Flat MaxMP bonus added while this accessory is equipped.
     * Increases maximum MP (does NOT restore current MP on equip).
     * Used by caster accessories (e.g. EtherBand, LeylineAmber).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Accessory",
              meta = (ClampMin = "0.0"))
    float MaxMPBonus = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // LEVEL REQUIREMENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Minimum character level required to equip this armor or accessory.
     * Enforced by EquipArmor() — attempts below this level are rejected.
     * 1 = no level requirement (starting/common gear).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats",
              meta = (ClampMin = "1", ClampMax = "50"))
    int32 RequiredLevel = 1;


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Small icon used in the character's equipment slot on the HUD and in the
     * equipment screen. Recommended size: 48×48 px.
     * Null = Blueprint shows a generic armor silhouette fallback.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    TObjectPtr<UTexture2D> HUDIcon;

    /**
     * Color used to tint the armor name text and borders in the equipment UI.
     * Follows the weapon tier convention for visual consistency —
     * e.g. Iron-tier armor = grey, Gold-tier = golden, Resonant = blue-white.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    FLinearColor RarityColor = FLinearColor::White;

    /**
     * Particle system played at the character when this armor is equipped
     * (e.g. a brief dust cloud for heavy armor, shimmer for enchanted armor).
     * Null = no equip particle effect.
     * Blueprint spawns this via UGameplayStatics::SpawnEmitterAttached.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    TObjectPtr<UParticleSystem> EquipParticleSystem;


    // ─────────────────────────────────────────────────────────────────────
    // ENCHANTMENT (Phase 101)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * How many enchantment slots this armor or accessory has (0–3).
     *
     * 0 = cannot be enchanted (quest-reward armor, starting gear).
     * 1 = standard enchantable armor (most buyable pieces).
     * 2 = crafted or high-tier armor.
     * 3 = Resonant-tier or unique named armor only.
     *
     * VEnchantmentSystem::CanApplyEnchantment() enforces this cap.
     * Hard-capped at EnchantmentMaxSlotsHardCap (3) in VGameConstants.h.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment",
              meta = (ClampMin = "0", ClampMax = "3"))
    int32 MaxEnchantmentSlots = 1;


    // ─────────────────────────────────────────────────────────────────────
    // ECONOMY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Gold value when the player sells this armor to a shop.
     * Buy price (player pays) = GoldValue × 2, applied by VShopWidget.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy",
              meta = (ClampMin = "0"))
    int32 GoldValue = 0;
};
