#include "VInventoryComponent.h"
#include "VItemData.h"
#include "VWeaponData.h"
#include "VGameConstants.h"
#include "Items/VInventoryProtectionSystem.h"  // Phase 84: stack limits + key item protection
#include "Data/VDataRegistry.h"                // Phase 84: item DataAsset lookup for stack limit checks


// =============================================================================
// LIFECYCLE
// =============================================================================

UVInventoryComponent::UVInventoryComponent()
{
    // Pre-size the weapon slot array so index access is always valid.
    // Slot 0 = primary (always available). Slot 1 = secondary (unlocks at Lv5).
    // Null entries mean the slot is empty.
    EquippedWeapons.SetNum(ValdruunConstants::MaxWeaponSlots);
}


// =============================================================================
// ITEM STACKS
// =============================================================================

void UVInventoryComponent::AddItem(FName ItemID, int32 Count)
{
    if (ItemID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryComponent::AddItem  -  ItemID is None. Ignoring."));
        return;
    }

    if (Count < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryComponent::AddItem  -  Count must be >= 1. Got %d. Ignoring."),
            Count);
        return;
    }

    // Phase 84: Clamp Count through VInventoryProtectionSystem stack limits.
    // GetAddableCount() reads the per-type cap from designer-assigned DataAssets
    // and reduces Count so we never exceed the slot's maximum.
    // Falls back to DefaultMaxStackSize if the protection system is unavailable.
    int32 EffectiveCount = Count;
    if (UGameInstance* GI = GetOwner() ? GetOwner()->GetGameInstance() : nullptr)
    {
        if (UVInventoryProtectionSystem* Protection =
                GI->GetSubsystem<UVInventoryProtectionSystem>())
        {
            const int32 CurrentForLimit = GetItemCount(ItemID);

            // Look up the item's DataAsset for type-specific cap (may be null — graceful).
            UVDataRegistry* Registry  = GI->GetSubsystem<UVDataRegistry>();
            const UVItemData* ItemData = Registry ? Registry->GetItem(ItemID) : nullptr;

            EffectiveCount = Protection->GetAddableCount(ItemData, CurrentForLimit, Count);

            if (EffectiveCount <= 0)
            {
                UE_LOG(LogTemp, Log,
                    TEXT("UVInventoryComponent::AddItem  -  Stack full for '%s' (limit reached). Ignoring."),
                    *ItemID.ToString());
                return;
            }
        }
    }

    const int32 CurrentCount = GetItemCount(ItemID);
    const int32 NewCount     = CurrentCount + EffectiveCount;
    const int32 ClampedCount = FMath::Min(NewCount, ValdruunConstants::DefaultMaxStackSize);

    ItemStacks.FindOrAdd(ItemID) = ClampedCount;

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Added %d x '%s' (was %d, now %d)."),
        Count, *ItemID.ToString(), CurrentCount, ClampedCount);

    OnItemStackChanged.Broadcast(ItemID, ClampedCount);
}

bool UVInventoryComponent::RemoveItem(FName ItemID, int32 Count)
{
    if (ItemID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryComponent::RemoveItem  -  ItemID is None. Ignoring."));
        return false;
    }

    if (Count < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryComponent::RemoveItem  -  Count must be >= 1. Got %d. Ignoring."),
            Count);
        return false;
    }

    // Phase 84: Block removal of protected key items.
    if (UGameInstance* GI = GetOwner() ? GetOwner()->GetGameInstance() : nullptr)
    {
        if (UVInventoryProtectionSystem* Protection =
                GI->GetSubsystem<UVInventoryProtectionSystem>())
        {
            if (!Protection->CanRemoveItem(ItemID))
            {
                // CanRemoveItem already logs the warning.
                return false;
            }
        }
    }

    const int32 CurrentCount = GetItemCount(ItemID);

    // Cannot remove more than we have  -  fail loudly so callers notice logic errors.
    if (CurrentCount < Count)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryComponent::RemoveItem  -  Not enough '%s'. Has %d, needs %d."),
            *ItemID.ToString(), CurrentCount, Count);
        return false;
    }

    const int32 NewCount = CurrentCount - Count;

    if (NewCount == 0)
    {
        // Remove the entry entirely so the map stays clean.
        ItemStacks.Remove(ItemID);
    }
    else
    {
        ItemStacks[ItemID] = NewCount;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Removed %d x '%s' (was %d, now %d)."),
        Count, *ItemID.ToString(), CurrentCount, NewCount);

    OnItemStackChanged.Broadcast(ItemID, NewCount);
    return true;
}

bool UVInventoryComponent::HasItem(FName ItemID, int32 Count) const
{
    return GetItemCount(ItemID) >= Count;
}

int32 UVInventoryComponent::GetItemCount(FName ItemID) const
{
    const int32* ValuePtr = ItemStacks.Find(ItemID);
    return ValuePtr ? *ValuePtr : 0;
}

TMap<FName, int32> UVInventoryComponent::GetAllItems() const
{
    return ItemStacks;
}

TArray<FVItemEntry> UVInventoryComponent::GetAllItemsAsArray() const
{
    // Flatten the TMap into a Blueprint-iterable array of FVItemEntry structs.
    // TMap iteration order is hash-based and not deterministic — if the caller
    // needs a predictable order, use GetItemsSortedByQuantity() or apply a
    // Blueprint sort using UVDataRegistry for type/name/value comparisons.
    TArray<FVItemEntry> Result;
    Result.Reserve(ItemStacks.Num());

    for (const TPair<FName, int32>& Pair : ItemStacks)
    {
        FVItemEntry Entry;
        Entry.ItemID = Pair.Key;
        Entry.Count  = Pair.Value;
        Result.Add(Entry);
    }

    return Result;
}

TArray<FVItemEntry> UVInventoryComponent::GetItemsSortedByQuantity(bool bDescending) const
{
    // Start from the flat array and sort in-place by Count.
    // Captures bDescending by value — the lambda must not capture by reference
    // because TArray::Sort's internal implementation may execute the comparator
    // after this stack frame has been reused.
    TArray<FVItemEntry> Result = GetAllItemsAsArray();
    Result.Sort([bDescending](const FVItemEntry& A, const FVItemEntry& B)
    {
        return bDescending ? (A.Count > B.Count) : (A.Count < B.Count);
    });
    return Result;
}


// =============================================================================
// EQUIPPED WEAPONS
// =============================================================================

bool UVInventoryComponent::EquipWeapon(UVWeaponData* WeaponData, int32 Slot, int32 CharacterLevel)
{
    if (!WeaponData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryComponent::EquipWeapon  -  WeaponData is null. Cannot equip."));
        return false;
    }

    // Only slots 0 and 1 exist.
    if (Slot < 0 || Slot >= ValdruunConstants::MaxWeaponSlots)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryComponent::EquipWeapon  -  Slot %d is out of range [0, %d). Ignoring."),
            Slot, ValdruunConstants::MaxWeaponSlots);
        return false;
    }

    // Slot 1 (secondary) only unlocks at Level 5 (GDD § 5.2).
    // Slot 0 is always available from the start.
    if (Slot == 1 && CharacterLevel < ValdruunConstants::SecondWeaponSlotLevel)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVInventoryComponent::EquipWeapon  -  Slot 1 requires Level %d. "
                 "Character is Level %d. Cannot equip secondary weapon."),
            ValdruunConstants::SecondWeaponSlotLevel, CharacterLevel);
        return false;
    }

    // Replace whatever is in the slot (may be null  -  that's fine).
    EquippedWeapons[Slot] = WeaponData;

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Equipped '%s' into slot %d."),
        *WeaponData->DisplayName.ToString(), Slot);

    OnWeaponEquipped.Broadcast(Slot, WeaponData);
    return true;
}

void UVInventoryComponent::UnequipWeapon(int32 Slot)
{
    if (Slot < 0 || Slot >= ValdruunConstants::MaxWeaponSlots)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryComponent::UnequipWeapon  -  Slot %d out of range. Ignoring."),
            Slot);
        return;
    }

    if (!EquippedWeapons[Slot])
    {
        // Already empty  -  nothing to do.
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Unequipped slot %d."), Slot);

    EquippedWeapons[Slot] = nullptr;

    // Broadcast with null WeaponData to signal "slot is now empty."
    // Listeners (VBaseCharacter, stat recalculation) should handle null gracefully.
    OnWeaponEquipped.Broadcast(Slot, nullptr);
}

UVWeaponData* UVInventoryComponent::GetEquippedWeapon(int32 Slot) const
{
    if (Slot < 0 || Slot >= ValdruunConstants::MaxWeaponSlots)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryComponent::GetEquippedWeapon  -  Slot %d out of range. Returning null."),
            Slot);
        return nullptr;
    }
    return EquippedWeapons[Slot].Get();
}

bool UVInventoryComponent::HasWeaponEquipped(int32 Slot) const
{
    if (Slot < 0 || Slot >= ValdruunConstants::MaxWeaponSlots)
    {
        return false;
    }
    return EquippedWeapons[Slot] != nullptr;
}


// =============================================================================
// GOLD
// =============================================================================

void UVInventoryComponent::AddGold(int32 Amount)
{
    if (Amount < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryComponent::AddGold  -  Amount must be >= 1. Got %d. Ignoring."),
            Amount);
        return;
    }

    Gold += Amount;

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Added %dg (total: %dg)."), Amount, Gold);

    OnGoldChanged.Broadcast(Gold);
}

bool UVInventoryComponent::SpendGold(int32 Amount)
{
    if (Amount < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryComponent::SpendGold  -  Amount must be >= 1. Got %d. Ignoring."),
            Amount);
        return false;
    }

    if (Gold < Amount)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVInventoryComponent::SpendGold  -  Cannot afford %dg (has %dg)."),
            Amount, Gold);
        return false;
    }

    Gold -= Amount;

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Spent %dg (remaining: %dg)."), Amount, Gold);

    OnGoldChanged.Broadcast(Gold);
    return true;
}

bool UVInventoryComponent::HasGold(int32 Amount) const
{
    return Gold >= Amount;
}

int32 UVInventoryComponent::GetGold() const
{
    return Gold;
}


// =============================================================================
// UNVEILED MARKS
// =============================================================================

void UVInventoryComponent::AddUnveiledMarks(int32 Amount)
{
    if (Amount < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryComponent::AddUnveiledMarks  -  Amount must be >= 1. Got %d. Ignoring."),
            Amount);
        return;
    }

    UnveiledMarks += Amount;

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Added %d Unveiled Marks (total: %d)."),
        Amount, UnveiledMarks);
}

bool UVInventoryComponent::SpendUnveiledMarks(int32 Amount)
{
    if (Amount < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryComponent::SpendUnveiledMarks  -  Amount must be >= 1. "
                 "Got %d. Ignoring."),
            Amount);
        return false;
    }

    if (UnveiledMarks < Amount)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVInventoryComponent::SpendUnveiledMarks  -  Cannot afford %d Marks (has %d)."),
            Amount, UnveiledMarks);
        return false;
    }

    UnveiledMarks -= Amount;

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Spent %d Unveiled Marks (remaining: %d)."),
        Amount, UnveiledMarks);

    return true;
}

int32 UVInventoryComponent::GetUnveiledMarks() const
{
    return UnveiledMarks;
}


// =============================================================================
// FAVOR (per-NPC reputation)
// =============================================================================

void UVInventoryComponent::ModifyFavor(FName NPCID, int32 Delta)
{
    if (NPCID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryComponent::ModifyFavor  -  NPCID is None. Ignoring."));
        return;
    }

    const int32 CurrentFavor = GetFavor(NPCID);
    // Favor is clamped to [0, 100]. It represents a soft relationship score  - 
    // it is never surfaced as a number to the player, only as behavior thresholds.
    const int32 NewFavor = FMath::Clamp(CurrentFavor + Delta, 0, 100);

    FavorValues.FindOrAdd(NPCID) = NewFavor;

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Favor with '%s' %+d (was %d, now %d)."),
        *NPCID.ToString(), Delta, CurrentFavor, NewFavor);
}

int32 UVInventoryComponent::GetFavor(FName NPCID) const
{
    const int32* ValuePtr = FavorValues.Find(NPCID);
    // 0 = no recorded relationship  -  treated as neutral by all NPC behavior checks.
    return ValuePtr ? *ValuePtr : 0;
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVInventoryComponent::RestoreFromSaveData(const TMap<FName, int32>& SavedItems,
                                               int32 SavedGold,
                                               int32 SavedUnveiledMarks,
                                               const TMap<FName, int32>& SavedFavor)
{
    // Clear all current state before restoring. Equipped weapons are NOT restored
    // here because they reference DataAssets  -  VSaveManager restores those separately
    // by calling EquipWeapon() with the resolved DataAsset after loading.
    ItemStacks.Empty();
    Gold            = 0;
    UnveiledMarks   = 0;
    FavorValues.Empty();

    // Restore item stacks. Clamp all counts to a sane maximum in case of save corruption.
    for (const TPair<FName, int32>& Entry : SavedItems)
    {
        if (!Entry.Key.IsNone() && Entry.Value > 0)
        {
            ItemStacks.Add(Entry.Key,
                FMath::Clamp(Entry.Value, 0, ValdruunConstants::DefaultMaxStackSize));
        }
    }

    // Restore currencies. Negative values from corruption become 0.
    Gold          = FMath::Max(SavedGold, 0);
    UnveiledMarks = FMath::Max(SavedUnveiledMarks, 0);

    // Restore favor values. Clamp to [0, 100].
    for (const TPair<FName, int32>& Entry : SavedFavor)
    {
        if (!Entry.Key.IsNone())
        {
            FavorValues.Add(Entry.Key, FMath::Clamp(Entry.Value, 0, 100));
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryComponent: Restored %d item(s), %dg gold, "
             "%d Unveiled Marks, %d NPC favor record(s)."),
        ItemStacks.Num(), Gold, UnveiledMarks, FavorValues.Num());
}
