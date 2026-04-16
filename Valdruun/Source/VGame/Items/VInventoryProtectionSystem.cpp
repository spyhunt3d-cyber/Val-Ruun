#include "Items/VInventoryProtectionSystem.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// UGameInstanceSubsystem lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVInventoryProtectionSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Log registered stack limit entries so designers can verify their BP assignments.
    UE_LOG(LogTemp, Verbose, TEXT("[VInventoryProtectionSystem] Initialized. "
        "StackLimitsByType entries: %d"), StackLimitsByType.Num());

    for (const auto& Pair : StackLimitsByType)
    {
        if (Pair.Value)
        {
            UE_LOG(LogTemp, Verbose, TEXT("[VInventoryProtectionSystem]  ItemType=%d -> MaxStack=%d"),
                static_cast<int32>(Pair.Key), Pair.Value->MaxStackSize);
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("[VInventoryProtectionSystem] Null StackLimitData for ItemType=%d. "
                "Falling back to VGameConstants default."), static_cast<int32>(Pair.Key));
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// KEY ITEM PROTECTION
// ─────────────────────────────────────────────────────────────────────────────

bool UVInventoryProtectionSystem::IsKeyItemProtected(FName ItemID) const
{
    // Forward to the static set so callers don't need an instance reference.
    return GetProtectedItemIDs().Contains(ItemID);
}

bool UVInventoryProtectionSystem::CanRemoveItem(FName ItemID) const
{
    if (IsKeyItemProtected(ItemID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VInventoryProtectionSystem] Blocked removal of protected key item: %s"),
            *ItemID.ToString());
        return false;
    }
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// STACK LIMITS
// ─────────────────────────────────────────────────────────────────────────────

int32 UVInventoryProtectionSystem::GetMaxStackSize(EVItemType ItemType) const
{
    // Prefer designer-assigned DataAsset entry.
    if (const TObjectPtr<UVStackLimitData>* Found = StackLimitsByType.Find(ItemType))
    {
        if (*Found)
        {
            return (*Found)->MaxStackSize;
        }
    }

    // Fall back to hardcoded constants.
    return GetConstantsFallback(ItemType);
}

int32 UVInventoryProtectionSystem::GetAddableCount(const UVItemData* ItemData,
                                                    int32 CurrentCount,
                                                    int32 RequestedCount) const
{
    // Unknown item — allow the add without interference (modded / placeholder items).
    if (!ItemData)
    {
        return RequestedCount;
    }

    const int32 MaxStack   = GetMaxStackSize(ItemData->ItemType);
    const int32 Remaining  = FMath::Max(0, MaxStack - CurrentCount);
    return FMath::Min(RequestedCount, Remaining);
}

// ─────────────────────────────────────────────────────────────────────────────
// Private helpers
// ─────────────────────────────────────────────────────────────────────────────

/*static*/ const TSet<FName>& UVInventoryProtectionSystem::GetProtectedItemIDs()
{
    // Static local — initialized once, never reallocated.
    static const TSet<FName> ProtectedIDs =
    {
        FName("item_kaels_ember"),          // Required for True Ending path
        FName("item_resonance_key"),        // Ley Line Network access key
        FName("item_elder_seal"),           // Elder Bram's seal — unlocks finale
        FName("item_noxvael_dossier"),      // Noxvael spy dossier — True Ending evidence
        FName("item_null_sigil_fragment"),  // Null Anchor ritual item — cannot be discarded
        FName("item_tidestone_blessed")     // Blessed Tidestone — post-game companion dive item
    };
    return ProtectedIDs;
}

/*static*/ int32 UVInventoryProtectionSystem::GetConstantsFallback(EVItemType ItemType)
{
    using namespace ValdruunConstants;

    switch (ItemType)
    {
    case EVItemType::Consumable:
        return StackLimitConsumable;

    case EVItemType::CraftingMaterial:
        return StackLimitCraftingMaterial;

    case EVItemType::KeyItem:
        return StackLimitKeyItem;

    case EVItemType::Weapon:
    case EVItemType::Armor:
    case EVItemType::Accessory:
        return StackLimitEquipment;

    case EVItemType::Lore:
        // Lore items are unique collectibles — treat like key items.
        return StackLimitKeyItem;

    default:
        // Unrecognized type: allow default inventory stack behavior.
        UE_LOG(LogTemp, Warning,
            TEXT("[VInventoryProtectionSystem] Unknown EVItemType %d; returning default stack of 99."),
            static_cast<int32>(ItemType));
        return 99;
    }
}
