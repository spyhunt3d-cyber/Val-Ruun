#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Items/VItemData.h"   // EVItemType
#include "VStackLimitData.generated.h"

/**
 * UVStackLimitData
 *
 * Per-item-type stack limit DataAsset. Assign one asset per item type
 * (Consumable, CraftingMaterial, KeyItem, etc.) in the editor.
 *
 * VInventoryProtectionSystem reads these limits before AddItem() commits a change,
 * ensuring no inventory slot ever exceeds the designer-configured cap.
 *
 * Phase 84: stack limits live in DataAssets rather than code constants so
 * Brenden can tune them in the editor without recompiling. The VGameConstants
 * values are fallback defaults used only when no DataAsset is assigned.
 *
 * Create one asset per category: DA_StackLimit_Consumable, DA_StackLimit_KeyItem, etc.
 * Assign all assets to VInventoryProtectionSystem's StackLimits map in BP defaults.
 */
UCLASS(BlueprintType)
class VGAME_API UVStackLimitData : public UDataAsset
{
    GENERATED_BODY()

public:

    /**
     * The EVItemType this limit applies to. Must match the ItemType set on
     * VItemData DataAssets in the same category.
     * IMPORTANT: Every value of EVItemType must have a corresponding UVStackLimitData
     * entry registered in VInventoryProtectionSystem::StackLimitsByType.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stack Limit")
    EVItemType ItemType = EVItemType::Consumable;

    /**
     * Maximum number of this item type that may occupy a single inventory slot.
     * Minimum 1 — key items and equipment typically cap at 1.
     * Consumables and materials typically cap at 99.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stack Limit",
              meta = (ClampMin = "1", ClampMax = "999"))
    int32 MaxStackSize = 99;

    /**
     * If true, the player cannot hold more than MaxStackSize across ALL stacks
     * of this item type combined (not just per slot).
     *
     * Use for KeyItems: the player can never hold 2 Kael's Ember items regardless
     * of stack distribution. Leave false for consumables where multiple stacks are fine.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stack Limit")
    bool bIsAbsoluteCap = false;
};
