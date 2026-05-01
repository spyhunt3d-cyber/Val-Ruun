#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "../Classes/VSkillNode.h"
#include "VWeaponData.generated.h"

/**
 * Weapon quality tier — determines base stat range and which shop tier stocks it.
 *
 * Tier availability by chapter (GDD § 8.2):
 *   Iron:     Prologue – Ch. 1
 *   Bronze:   Ch. 1 – Ch. 2
 *   Silver:   Ch. 3 – Ch. 4
 *   Gold:     Ch. 5 – Ch. 6
 *   Resonant: Ch. 7 – Ch. 8 (infused with ley line energy)
 */
UENUM(BlueprintType)
enum class EVWeaponTier : uint8
{
    Iron        UMETA(DisplayName = "Iron"),
    Bronze      UMETA(DisplayName = "Bronze"),
    Silver      UMETA(DisplayName = "Silver"),
    Gold        UMETA(DisplayName = "Gold"),
    Resonant    UMETA(DisplayName = "Resonant")  // Endgame tier, ley-infused
};

/**
 * UVWeaponData
 *
 * A DataAsset that defines one specific weapon (a named item, not a type).
 * Create one DataAsset per weapon instance in the Content Browser
 * (e.g. DA_Weapon_SilverLongsword, DA_Weapon_AshbloodBattleAxe).
 *
 * WEAPON vs WEAPON TYPE
 * ──────────────────────
 * EVWeaponType (in VTypes.h) is the category (Longsword, Greatsword, etc.).
 * UVWeaponData is the specific item with its stats, tier, and skill tree.
 * Multiple UVWeaponData assets can share the same EVWeaponType.
 *
 * SKILL TREE NODES
 * ─────────────────
 * SkillTreeNodes holds the 5 UVSkillNode DataAssets for this weapon's tree.
 * These are assigned from the weapon type's pool — all Longswords share the
 * same 5 nodes (set by the designers) regardless of tier.
 * When a weapon is equipped, VInventoryComponent calls
 * VWeaponSkillTree::Initialize(WeaponType, SkillTreeNodes, MasteryNodeID)
 * to wire up the character's weapon progression.
 *
 * ELEMENTAL AFFINITY
 * ───────────────────
 * Most weapons are EVElementType::None (non-elemental).
 * Runeswords, OracleStaves, and special weapons have elemental affinities.
 * The element modifies damage calculations and triggers weather bonuses.
 *
 * GDD reference:       §§ 5.2, 5.3 — Weapon slots, Weapon skill trees
 * ARCHITECTURE.md ref: § 6 — VWeaponData
 */
UCLASS(BlueprintType)
class VGAME_API UVWeaponData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which weapon category this item belongs to.
     * Used to look up the correct VWeaponSkillTree on VInventoryComponent.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVWeaponType WeaponType = EVWeaponType::Longsword;

    /** Quality tier — determines base stat range and chapter availability. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVWeaponTier WeaponTier = EVWeaponTier::Iron;

    /** Display name shown in inventory, shop, and equipment screens. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /** Flavor description shown on weapon tooltip. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText Description;


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT STATS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Base physical damage dealt by this weapon per hit (before ATK modifiers).
     * Higher tiers have higher base damage.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats",
              meta = (ClampMin = "0.0"))
    float BaseDamage = 10.0f;

    /**
     * Flat ATK bonus added to the character's ATK stat while equipped.
     * Stacks with class growth; GetStatWithModifiers() reads this via
     * the equipped weapon slot.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats",
              meta = (ClampMin = "0.0"))
    float ATKBonus = 0.0f;

    /**
     * Elemental affinity of this weapon.
     * EVElementType::None = non-elemental physical (most weapons).
     * Affects damage calculation and weather bonus eligibility.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
    EVElementType ElementType = EVElementType::None;

    /**
     * Minimum character level required to equip this weapon.
     * 1 = no requirement (Iron tier). Resonant weapons may require Lv18–22.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats",
              meta = (ClampMin = "1", ClampMax = "50"))
    int32 RequiredLevel = 1;


    // ─────────────────────────────────────────────────────────────────────
    // SKILL TREE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The 5 UVSkillNode DataAssets for this weapon type's skill tree.
     * Must be in tier order: Tier 1, 2, 3, 4, then the Tier 5 Mastery capstone.
     *
     * These are shared across all weapons of the same type regardless of tier
     * (a Bronze Longsword and Gold Longsword have the same skill nodes).
     * When equipped, VInventoryComponent calls:
     *   WeaponTree->Initialize(WeaponType, SkillTreeNodes, MasteryNodeID);
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Tree")
    TArray<TObjectPtr<UVSkillNode>> SkillTreeNodes;

    /**
     * NodeID of the Tier 5 Mastery capstone in SkillTreeNodes.
     * Passed to VWeaponSkillTree::Initialize() so IsMasteryUnlocked()
     * works correctly for this weapon type.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Tree")
    FName MasteryNodeID;


    // ─────────────────────────────────────────────────────────────────────
    // PATCH J — WEAPON COMBAT DISPLAY DATA
    // Visual fields used by VSkillTreePreviewWidget (Phase 70), VStatSheetWidget,
    // and the equipment HUD slot. All assets assigned in the editor.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Small icon used in the character's equipment slot on the HUD and in the
     * VStatSheetWidget equipment panel. Recommended size: 48×48 px.
     * Null = Blueprint shows a plain weapon-type silhouette fallback.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
    TObjectPtr<UTexture2D> HUDIcon;

    /**
     * Color used to tint weapon name text and borders in the equipment UI.
     * Typically follows weapon tier: Iron = grey, Bronze = tan, Silver = silver,
     * Gold = gold, Resonant = blue-white (#A0D4FF).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
    FLinearColor RarityColor = FLinearColor::White;

    /**
     * Glow color for the weapon sprite and HUD icon when equipped.
     * Element-coded: None = off-white, Fire = orange, Ice = cyan, etc.
     * Blueprint lerps this over the icon tint for a subtle shimmer.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
    FLinearColor WeaponGlowColor = FLinearColor(0.9f, 0.9f, 0.9f, 1.0f);

    /**
     * Particle system played at the character's hand when the weapon is equipped
     * (e.g. a brief sparking effect for Resonant weapons, fire flash for Embral gear).
     * Null = no equip particle effect.
     * Blueprint spawns this via UGameplayStatics::SpawnEmitterAttached.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
    TObjectPtr<UParticleSystem> EquipParticleSystem;

    /**
     * Per-stat bar colors used in the weapon comparison display in VStatBreakdownWidget.
     * Key = stat name as FName ("ATK", "SPD", etc.); Value = bar fill color.
     * Missing keys fall back to a neutral white bar in Blueprint.
     *
     * Example entries:
     *   "ATK" → FLinearColor(1.0, 0.35, 0.1, 1.0)  // orange-red for physical damage
     *   "SPD" → FLinearColor(0.2, 0.8, 0.4, 1.0)   // green for speed
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
    TMap<FName, FLinearColor> StatBarColors;


    // ─────────────────────────────────────────────────────────────────────
    // ENCHANTMENT (Phase 101)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * How many enchantment slots this weapon has (0–3).
     *
     * 0 = cannot be enchanted (common starter weapons, enemy-drop junk).
     * 1 = standard enchantable weapon (most buyable weapons).
     * 2 = crafted or Silver/Gold-tier weapons.
     * 3 = Resonant-tier or unique named weapons only.
     *
     * VEnchantmentSystem::CanApplyEnchantment() enforces this against the current
     * number of applied enchantments. Hard-capped at EnchantmentMaxSlotsHardCap (3).
     *
     * Assign in the weapon's DataAsset in the UE5 editor.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enchantment",
              meta = (ClampMin = "0", ClampMax = "3"))
    int32 MaxEnchantmentSlots = 1;


    // ─────────────────────────────────────────────────────────────────────
    // ECONOMY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Gold value when the player sells this weapon to a shop.
     * Buy price (player pays) = GoldValue × 2, applied by shop logic.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy",
              meta = (ClampMin = "0"))
    int32 GoldValue = 0;
};
