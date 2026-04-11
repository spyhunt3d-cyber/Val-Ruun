#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VHotbarComponent.generated.h"

// ─── Forward Declarations ────────────────────────────────────────────────────

class AVBaseCharacter;
class UVValdruunSaveGame;
class UVItemCombatUse;
class UVEquipmentComponent;

// ─── Delegate Declarations ───────────────────────────────────────────────────

/**
 * Broadcast when a hotbar slot's type or ID changes (assignment, clear, load).
 * @param SlotIndex — 0-based index of the changed slot [0, HotbarSlotCount-1].
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarSlotChanged, int32, SlotIndex);

/**
 * Broadcast when the player activates a hotbar slot (UseSlot called).
 * @param SlotIndex — 0-based index of the used slot.
 *
 * Skill slots: battle manager Blueprint listens for this delegate and routes
 * the skill selection using the SlotID from GetSlot(SlotIndex).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarSlotUsed, int32, SlotIndex);

// ─── Runtime Slot State ──────────────────────────────────────────────────────

/**
 * FVHotbarSlot
 *
 * Runtime representation of a single hotbar slot.
 * Not persisted directly — VHotbarComponent converts between this and
 * FVHotbarSlotData (from VHotbarSaveData.h) when saving and loading.
 *
 * SlotIndex is redundant (the TArray index), but included so that
 * Blueprint delegates can carry a full slot context in one struct.
 */
USTRUCT(BlueprintType)
struct FVHotbarSlot
{
    GENERATED_BODY()

    /** Type of content in this slot. */
    UPROPERTY(BlueprintReadOnly, Category = "Hotbar")
    EVHotbarSlotType SlotType = EVHotbarSlotType::Empty;

    /**
     * ID of the assigned skill node, item, or weapon.
     * Weapon slots 6–7 use "PrimaryWeapon" / "SecondaryWeapon".
     * NAME_None if Empty.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Hotbar")
    FName SlotID = NAME_None;

    /** Slot position in the 8-slot row. */
    UPROPERTY(BlueprintReadOnly, Category = "Hotbar")
    int32 SlotIndex = 0;
};

// ─── Component ───────────────────────────────────────────────────────────────

/**
 * UVHotbarComponent
 *
 * Actor component attached to AVProtagonist only.
 * Manages the 8-slot hotbar: slot assignment, slot use routing, and
 * persistence to/from the settings save slot.
 *
 * Slot layout:
 *   [0–3] Skill shortcuts (player-assignable)
 *   [4–5] Item shortcuts  (player-assignable)
 *   [6]   Primary weapon  (always EVHotbarSlotType::Weapon, not clearable)
 *   [7]   Secondary weapon (Weapon type, locked until Level 5)
 *
 * Phase 71 — Hotbar & Control Layout
 */
UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
class VGAME_API UVHotbarComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVHotbarComponent();

    // ── Lifecycle ─────────────────────────────────────────────────────────────

    virtual void BeginPlay() override;

    // ── Slot Assignment API ───────────────────────────────────────────────────

    /**
     * Assign a skill to a skill slot.
     * SlotIndex must be in [HotbarSkillSlotStart, HotbarItemSlotStart-1] (0–3).
     * Persists immediately and broadcasts OnHotbarSlotChanged.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    void AssignSkill(int32 SlotIndex, FName SkillID);

    /**
     * Assign an item to an item slot.
     * SlotIndex must be in [HotbarItemSlotStart, HotbarWeaponSlot1Index-1] (4–5).
     * Persists immediately and broadcasts OnHotbarSlotChanged.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    void AssignItem(int32 SlotIndex, FName ItemID);

    /**
     * Clear a skill or item slot (slots 0–5 only).
     * Weapon slots 6–7 are always Weapon type and cannot be cleared.
     * Persists immediately and broadcasts OnHotbarSlotChanged.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    void ClearSlot(int32 SlotIndex);

    // ── Slot Use ──────────────────────────────────────────────────────────────

    /**
     * Activate the hotbar slot at SlotIndex.
     *
     * Routing:
     *   Empty  — no-op (silent; empty slots can be legitimately triggered)
     *   Skill  — broadcasts OnHotbarSlotUsed; battle manager Blueprint routes skill selection
     *   Item   — in combat: routes to UVItemCombatUse; in exploration: VInventoryComponent::ConsumeItem
     *   Weapon — equips via VEquipmentComponent; blocked during an active combat turn
     *
     * Broadcasts OnHotbarSlotUsed on success.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    void UseSlot(int32 SlotIndex);

    /**
     * Notify this component whether it is currently the protagonist's turn in combat.
     * Blueprint calls this at turn start (true) and turn end (false).
     * Weapon slot use is blocked while bIsInCombatTurn is true.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    void SetCombatTurnActive(bool bActive);

    // ── Slot Queries ──────────────────────────────────────────────────────────

    /**
     * Returns read-only reference to the slot at SlotIndex.
     * Asserts that SlotIndex is in [0, HotbarSlotCount-1].
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar")
    const FVHotbarSlot& GetSlot(int32 SlotIndex) const;

    /**
     * Returns true for slot 7 (secondary weapon) when the owner's Level
     * is below SecondWeaponSlotLevel (5). Returns false for all other slots.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar")
    bool IsSlotLocked(int32 SlotIndex) const;

    // ── Save / Load ───────────────────────────────────────────────────────────

    /**
     * Serialise current Slots into SaveGame->HotbarData.
     * Called by VSaveManager before writing to disk.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar|Save")
    void SaveToSaveGame(UVValdruunSaveGame* SaveGame);

    /**
     * Populate Slots from SaveGame->HotbarData.HotbarSlots.
     * Uses IsValidIndex guards for truncated saves.
     * Broadcasts OnHotbarSlotChanged for each loaded slot.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar|Save")
    void LoadFromSaveGame(UVValdruunSaveGame* SaveGame);

    // ── Delegates ─────────────────────────────────────────────────────────────

    /** Fires whenever a slot's type or ID changes. VHotbarWidget binds this. */
    UPROPERTY(BlueprintAssignable, Category = "Hotbar")
    FOnHotbarSlotChanged OnHotbarSlotChanged;

    /** Fires when UseSlot is called on a non-empty, non-locked slot. */
    UPROPERTY(BlueprintAssignable, Category = "Hotbar")
    FOnHotbarSlotUsed OnHotbarSlotUsed;

private:

    /** 8 runtime slot entries. Initialised in constructor. */
    TArray<FVHotbarSlot> Slots;

    /** Cached protagonist owner. Set in BeginPlay. */
    UPROPERTY()
    TObjectPtr<AVBaseCharacter> OwnerCharacter;

    /**
     * Set to true by Blueprint at the start of the protagonist's combat turn.
     * UseSlot blocks weapon swaps while this flag is true.
     */
    UPROPERTY()
    bool bIsInCombatTurn = false;

    /**
     * Load the Settings save slot, update HotbarData, write back.
     * Called on every slot assignment/clear so hotbar changes persist immediately.
     */
    void PersistHotbarNow();
};
