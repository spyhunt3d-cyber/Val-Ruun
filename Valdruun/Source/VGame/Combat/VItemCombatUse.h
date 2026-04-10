#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VItemCombatUse.generated.h"

// Forward declarations
class UVItemData;
class AVBaseCharacter;
class UVInventoryComponent;
class UVStatusEffectManager;
class UVBurstSystem;

/**
 * EVItemUseResult
 *
 * Outcome codes from UseItemInCombat().
 * Blueprint uses this to decide which visual/audio feedback to play.
 *
 * Phase 64 — Combat Utility Systems
 */
UENUM(BlueprintType)
enum class EVItemUseResult : uint8
{
    /** Item was applied successfully. */
    Success             UMETA(DisplayName = "Success"),

    /** Item is not recognised as a usable combat item. */
    UnknownItem         UMETA(DisplayName = "Unknown Item"),

    /** Target character is already dead (e.g. Revive Dust requires a dead target). */
    InvalidTarget       UMETA(DisplayName = "Invalid Target"),

    /** Player's inventory does not contain this item. */
    ItemNotInInventory  UMETA(DisplayName = "Item Not In Inventory"),

    /**
     * Item could not be consumed from inventory (should not normally happen
     * if ItemNotInInventory is checked first — guard for safety).
     */
    ConsumeFailed       UMETA(DisplayName = "Consume Failed"),
};


/**
 * UVItemCombatUse
 *
 * Resolves the effect of consuming a usable item during combat.
 *
 * Supported items (mapped via VItemIDs namespace in VAllItemsData.h):
 *   Hearthvial          — Heal target for 30% of MaxHP
 *   Greater Hearthvial  — Heal target for 70% of MaxHP
 *   Spiritdraft         — Restore 40 MP to target
 *   Revive Dust         — Revive a KO'd party member at 25% HP
 *   Antidote Salve      — Clear Poison, Bleed, and Burn from target
 *   Clearstone          — Clear Stun, Dizzy, and Blind from target
 *   Nullward Tonic      — Suppress NullriftStack for NullwardTonicSuppressTurns turns
 *   Null Antidote       — Remove ALL NullriftStacks from target
 *   Elixir of Haste     — Apply a SPD buff for ElixirOfHasteDurationTurns turns
 *   Burst Tonic         — Fill the target's Burst Bar completely (triggers Burst Phase)
 *
 * This is a stateless UObject; the battle manager creates one instance and
 * calls UseItemInCombat() as needed throughout a fight.
 *
 * DESIGN NOTE — no command queue:
 * Using an item is a Primary Action (one per turn). The VCombatComponent handles
 * the action economy. VItemCombatUse only resolves *what the item does*, not when.
 *
 * Phase 64 — Combat Utility Systems
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVItemCombatUse : public UObject
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // MAIN API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply a combat item to a target character.
     *
     * Steps:
     *   1. Validate: item exists in inventory (returns ItemNotInInventory on fail).
     *   2. Validate: target is appropriate for the item type.
     *   3. Apply the item's effect.
     *   4. Consume one unit of the item via InInventory->RemoveItem().
     *
     * @param InItemData   The item DataAsset being used (read for ItemID).
     * @param Target       The party member the item is applied to.
     * @param InInventory  The protagonist's inventory (checked + consumed).
     * @return             Outcome code — Success or a specific failure reason.
     */
    UFUNCTION(BlueprintCallable, Category = "Item|Combat")
    EVItemUseResult UseItemInCombat(
        UVItemData*           InItemData,
        AVBaseCharacter*      Target,
        UVInventoryComponent* InInventory);

    /**
     * Returns true if the given item is one of the 10 recognised combat-use items.
     * Blueprint uses this to enable/disable item slots in the in-combat item menu.
     *
     * @param InItemData  The item DataAsset to check.
     */
    UFUNCTION(BlueprintPure, Category = "Item|Combat")
    static bool IsItemUsableInCombat(const UVItemData* InItemData);


private:

    // ─────────────────────────────────────────────────────────────────────
    // ITEM EFFECT IMPLEMENTATIONS
    // Each function assumes inventory check has already passed and will
    // consume the item via InInventory->RemoveItem() before returning.
    // ─────────────────────────────────────────────────────────────────────

    /** Hearthvial — restore 30% of target MaxHP. */
    EVItemUseResult ApplyHearthvial(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Greater Hearthvial — restore 70% of target MaxHP. */
    EVItemUseResult ApplyGreaterHearthvial(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Spiritdraft — restore SpiritdraftMPRestore MP to target. */
    EVItemUseResult ApplySpiritdraft(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Revive Dust — revive a dead target at ReviveDustHPPercent% HP. */
    EVItemUseResult ApplyReviveDust(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Antidote Salve — clear Poison, Bleed, and Burn. */
    EVItemUseResult ApplyAntidoteSalve(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Clearstone — clear Stun, Dizzy, and Blind. */
    EVItemUseResult ApplyClearstone(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Nullward Tonic — suppress NullriftStack for NullwardTonicSuppressTurns. */
    EVItemUseResult ApplyNullwardTonic(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Null Antidote — remove ALL NullriftStacks from target. */
    EVItemUseResult ApplyNullAntidote(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Elixir of Haste — add an SPD buff for ElixirOfHasteDurationTurns. */
    EVItemUseResult ApplyElixirOfHaste(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /** Burst Tonic — fill burst bar to 100 (triggers Burst Phase). */
    EVItemUseResult ApplyBurstTonic(AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID);

    /**
     * Shared helper: check inventory contains at least 1 of ItemID, then consume it.
     * Returns true if consumed. False = not found (caller returns ItemNotInInventory/ConsumeFailed).
     */
    bool ConsumeItem(UVInventoryComponent* Inv, FName ItemID) const;
};
