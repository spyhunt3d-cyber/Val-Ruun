#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTidestoneData.generated.h"

/**
 * UVTidestoneData
 *
 * Data asset for the Tidestone Amulet — the item that grants underwater
 * movement ability to non-aquatic protagonist builds.
 *
 * Create one asset: DA_Item_TidestoneAmulet
 * ItemID must match the VAllItemsData.h entry: "item_tidestone_amulet"
 *
 * All values here can be tuned by Brenden in the editor.
 * C++ reads these at runtime via VUnderwaterMovementComponent.
 *
 * Note: This uses UDataAsset (NOT UPrimaryDataAsset) — Tidestone is always
 * loaded as part of VEquipmentComponent and does not need Asset Manager
 * FPrimaryAssetId streaming support.
 *
 * GDD reference: Phase 79 — Underwater Movement & Tidestone System
 */
UCLASS(BlueprintType)
class VGAME_API UVTidestoneData : public UDataAsset
{
    GENERATED_BODY()

public:

    /**
     * The item ID matching the VAllItemsData.h registry entry.
     * Must match exactly — VEquipmentComponent::HasTidestoneEquipped() compares
     * the equipped accessory's ItemID against this value.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tidestone")
    FName ItemID = FName("item_tidestone_amulet");

    /**
     * Movement speed multiplier while underwater with this item equipped.
     * Default 0.80 = 80% of standard walk speed (UnderwaterMovementSpeedMultiplier).
     * Tidesoul and Maren racial overrides are checked first and ignore this value.
     * The enhanced Blessed Tidestone (post-game) may ship a higher value here.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tidestone",
        meta = (ClampMin = "0.1", ClampMax = "1.5"))
    float UnderwaterSpeedMultiplier = 0.80f;

    /**
     * If true, this Tidestone extends underwater protection to all active party
     * companions (as if the protagonist were Tidesoul).
     * Standard Tidestone Amulet: false — only the protagonist can enter.
     * Blessed Tidestone (post-game): true — the whole party may follow.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tidestone")
    bool bExtendsToCompanions = false;
};
