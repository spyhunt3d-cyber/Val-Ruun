#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IVInteractable.h"
#include "VChestInteractable.generated.h"

// Forward declarations — full headers in .cpp.
class AVValdruunPlayerController;


/**
 * FVChestLootEntry
 *
 * One entry in a chest's loot table.
 * The designer specifies the item ID and how many copies to grant.
 */
USTRUCT(BlueprintType)
struct FVChestLootEntry
{
    GENERATED_BODY()

    /**
     * The item to grant. Must match an ItemID in the VItemData DataTable.
     * Leave as NAME_None to skip this entry (useful for conditional slots).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loot")
    FName ItemID = NAME_None;

    /**
     * How many of the item to add to the inventory.
     * Must be >= 1. Values of 0 are silently ignored.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loot",
              meta = (ClampMin = "1"))
    int32 Count = 1;
};


/**
 * AVChestInteractable
 *
 * A loot chest placed in the world. Grants items when opened, then becomes
 * permanently empty (the opened state is stored in VQuestManager so it
 * persists across saves and scene transitions).
 *
 * OPEN SEQUENCE
 * ─────────────
 *   1. Interact() fires — checks whether the chest is already open.
 *   2. Adds all loot from LootTable to the protagonist's VInventoryComponent.
 *   3. Sets ChestFlagID = 1 in VQuestManager so the chest is never refilled.
 *   4. Fires OnChestOpened so Blueprint plays the open animation and item pickup VFX.
 *
 * SETUP
 * ──────
 *   Place an AVChestInteractable actor in the level.
 *   Set ChestFlagID to a unique FName (e.g. "Chest_Firstaria_CaveEntrance_1").
 *   Populate LootTable with the items to grant.
 *   Implement OnChestOpened in Blueprint to play the open animation.
 */
UCLASS()
class VALDRUUN_API AVChestInteractable : public AActor, public IVInteractable
{
    GENERATED_BODY()

public:

    AVChestInteractable();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier used to persist the chest's opened state.
     * Stored as a VQuestManager flag: 0 = not yet opened, 1 = opened.
     *
     * IMPORTANT: Every chest in the game must have a unique ChestFlagID.
     * Duplicate IDs will cause two chests to share their opened state.
     * Naming convention: "Chest_[Zone]_[Description]_[Number]"
     * e.g. "Chest_Firstaria_Cave_1", "Chest_Durmghal_Vault_Boss"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chest")
    FName ChestFlagID = NAME_None;

    /**
     * The items this chest contains. All entries are granted at once when opened.
     * If the protagonist's inventory is full, items are still added (inventory
     * has no hard cap in Valdruun — stacking is per-item-type, not slot-based).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chest")
    TArray<FVChestLootEntry> LootTable;


    // ─────────────────────────────────────────────────────────────────────
    // IVInteractable IMPLEMENTATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Grants all loot, sets the opened flag, fires OnChestOpened.
     * No-op if the chest is already opened (ChestFlagID already set to 1).
     */
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;

    /**
     * Returns "Open" when the chest has not been opened, "Empty" if it has.
     * This gives the player a clear visual indication before pressing interact.
     */
    virtual FText GetInteractPromptText_Implementation() const override;

    /**
     * Returns false if the chest has already been opened — hides the prompt
     * so the player doesn't keep pressing interact on an empty chest.
     */
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if this chest has already been opened in the current or
     * a previous session (reads the ChestFlagID flag from VQuestManager).
     */
    UFUNCTION(BlueprintPure, Category = "Chest")
    bool IsOpened() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired immediately after all loot is granted and the opened flag is set.
     * Blueprint plays the chest-open animation and item pickup particle effects.
     *
     * @param GrantedItems  The items that were added to the inventory.
     *                      Blueprint can use this to display a "You received X" popup.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Chest")
    void OnChestOpened(const TArray<FVChestLootEntry>& GrantedItems);
};
