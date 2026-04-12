// VHotbarComponent.cpp
// Manages 4 quick-use hotbar slots for the protagonist.
// C++ handles slot assignment, item consumption, and persistence.
// Blueprint handles item effect application via OnHotbarItemUsed.

#include "VHotbarComponent.h"
#include "Items/VInventoryComponent.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"


// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────

UVHotbarComponent::UVHotbarComponent()
{
    // No per-frame update needed — this component is event-driven.
    PrimaryComponentTick.bCanEverTick = false;

    // Pre-allocate exactly HotbarSlotCount entries so array indexing is always safe.
    // NAME_None marks an empty (unassigned) slot.
    HotbarSlots.Init(NAME_None, ValdruunConstants::HotbarSlotCount);
}


// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache the owning actor's VInventoryComponent for fast lookups during gameplay.
    // TWeakObjectPtr because the pawn can be GC'd on level transition without
    // necessarily taking this component down at the same tick.
    if (AActor* Owner = GetOwner())
    {
        CachedInventory = Owner->FindComponentByClass<UVInventoryComponent>();

        if (!CachedInventory.IsValid())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VHotbarComponent: Owner '%s' has no VInventoryComponent. "
                     "UseItemInSlot and GetSlotItemCount will always fail."),
                *Owner->GetName());
        }
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// Slot API
// ─────────────────────────────────────────────────────────────────────────────

bool UVHotbarComponent::AssignItemToSlot(int32 SlotIndex, FName ItemID)
{
    // Validate the index before touching anything.
    if (!IsValidSlotIndex(SlotIndex))
    {
        return false;
    }

    // Passing NAME_None is equivalent to ClearSlot().
    if (ItemID == NAME_None)
    {
        ClearSlot(SlotIndex);
        return true;
    }

    // Verify the item is actually in inventory before assigning.
    // The slot stores a reference, not a copy — if the item isn't in inventory
    // the slot would display at count 0 immediately, which is confusing.
    if (!CachedInventory.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent::AssignItemToSlot: No cached inventory. "
                 "Cannot verify item '%s' exists."), *ItemID.ToString());
        return false;
    }

    if (CachedInventory->GetItemCount(ItemID) <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent::AssignItemToSlot: Item '%s' not in inventory. "
                 "Assignment rejected."), *ItemID.ToString());
        return false;
    }

    // Assign and broadcast.
    HotbarSlots[SlotIndex] = ItemID;
    OnHotbarSlotChanged.Broadcast(SlotIndex, ItemID);

    return true;
}

bool UVHotbarComponent::UseItemInSlot(int32 SlotIndex)
{
    if (!IsValidSlotIndex(SlotIndex))
    {
        return false;
    }

    const FName ItemID = HotbarSlots[SlotIndex];

    // Cannot use an empty slot.
    if (ItemID == NAME_None)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VHotbarComponent::UseItemInSlot: Slot %d is empty."), SlotIndex);
        return false;
    }

    if (!CachedInventory.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent::UseItemInSlot: No cached inventory. "
                 "Cannot consume item '%s'."), *ItemID.ToString());
        return false;
    }

    // Attempt to remove exactly one unit from inventory.
    // RemoveItem returns false if the item is not present (count was 0).
    if (!CachedInventory->RemoveItem(ItemID, 1))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VHotbarComponent::UseItemInSlot: RemoveItem failed for '%s'. "
                 "Item may be at count 0."), *ItemID.ToString());
        return false;
    }

    // Query how many the player still holds AFTER the deduction.
    // NOTE: The slot is NOT auto-cleared when count reaches 0 — this is intentional.
    // An empty-but-assigned slot is a "restock me" cue. VHotbarWidget greys it out.
    const int32 Remaining = CachedInventory->GetItemCount(ItemID);

    // Notify Blueprint to apply the item's gameplay effect.
    // C++ handled the inventory deduction; Blueprint calls VStatusEffectManager,
    // character stats, etc. to apply healing / status clears.
    OnHotbarItemUsed.Broadcast(SlotIndex, ItemID, Remaining);

    return true;
}

void UVHotbarComponent::ClearSlot(int32 SlotIndex)
{
    if (!IsValidSlotIndex(SlotIndex))
    {
        return;
    }

    // No-op (no broadcast) if the slot is already empty.
    // Prevents spurious UI refresh on the widget side.
    if (HotbarSlots[SlotIndex] == NAME_None)
    {
        return;
    }

    HotbarSlots[SlotIndex] = NAME_None;
    OnHotbarSlotChanged.Broadcast(SlotIndex, NAME_None);
}

FName UVHotbarComponent::GetSlotItem(int32 SlotIndex) const
{
    if (!IsValidSlotIndex(SlotIndex))
    {
        return NAME_None;
    }

    return HotbarSlots[SlotIndex];
}

bool UVHotbarComponent::IsSlotEmpty(int32 SlotIndex) const
{
    if (!IsValidSlotIndex(SlotIndex))
    {
        // Out-of-range slots are treated as empty for safety.
        return true;
    }

    return HotbarSlots[SlotIndex] == NAME_None;
}

int32 UVHotbarComponent::GetSlotItemCount(int32 SlotIndex) const
{
    if (!IsValidSlotIndex(SlotIndex))
    {
        return 0;
    }

    const FName ItemID = HotbarSlots[SlotIndex];

    if (ItemID == NAME_None)
    {
        return 0;
    }

    if (!CachedInventory.IsValid())
    {
        return 0;
    }

    return CachedInventory->GetItemCount(ItemID);
}


// ─────────────────────────────────────────────────────────────────────────────
// Persistence
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarComponent::SaveToSaveData(FVHotbarSaveData& OutData) const
{
    // Always produce exactly HotbarSlotCount entries so the save format is stable.
    OutData.SlotItemIDs.Empty(ValdruunConstants::HotbarSlotCount);
    OutData.SlotItemIDs.Append(HotbarSlots);
}

void UVHotbarComponent::LoadFromSaveData(const FVHotbarSaveData& InData)
{
    // Copy what the save provides, then pad or truncate to exactly HotbarSlotCount.
    // This handles:
    //   - Old saves with fewer slots (forwards compatibility — pad with NAME_None)
    //   - Corrupt saves with too many slots (truncate silently)
    HotbarSlots.Empty(ValdruunConstants::HotbarSlotCount);

    const int32 SavedCount = InData.SlotItemIDs.Num();

    for (int32 i = 0; i < ValdruunConstants::HotbarSlotCount; ++i)
    {
        if (i < SavedCount)
        {
            HotbarSlots.Add(InData.SlotItemIDs[i]);
        }
        else
        {
            // Pad missing entries with NAME_None (empty slot).
            HotbarSlots.Add(NAME_None);
        }
    }

    // Broadcast the refreshed state for each non-empty slot so any bound
    // VHotbarWidget can redraw immediately after load.
    for (int32 i = 0; i < ValdruunConstants::HotbarSlotCount; ++i)
    {
        OnHotbarSlotChanged.Broadcast(i, HotbarSlots[i]);
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// Private Helpers
// ─────────────────────────────────────────────────────────────────────────────

bool UVHotbarComponent::IsValidSlotIndex(int32 SlotIndex) const
{
    if (SlotIndex < 0 || SlotIndex >= ValdruunConstants::HotbarSlotCount)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: SlotIndex %d is out of range [0, %d)."),
            SlotIndex, ValdruunConstants::HotbarSlotCount);
        return false;
    }

    return true;
}
