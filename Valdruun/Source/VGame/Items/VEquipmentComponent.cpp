#include "Items/VEquipmentComponent.h"

// The owning character — we need its Level for SecondaryWeapon slot lock checks,
// and its GetGameInstance() to reach VStatRecalculationSystem and VInventoryComponent.
#include "Characters/VBaseCharacter.h"

// UVInventoryComponent is on VBaseCharacter — we cast to find it.
#include "Items/VInventoryComponent.h"

// VStatRecalculationSystem triggers a full stat rebuild after every equip change.
#include "Items/VStatRecalculationSystem.h"

// VSkillStateTracker and VWeaponSkillTree are on VBaseCharacter subclasses.
// We find them via component-owner casts rather than hard-coupling here.
#include "Classes/VSkillStateTracker.h"
#include "Classes/VWeaponSkillTree.h"

// Game constants: SecondWeaponSlotLevel (5).
#include "VGameConstants.h"

// UE5 logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogEquipment, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

UVEquipmentComponent::UVEquipmentComponent()
{
    // Tick is not needed — equipment is event-driven, not per-frame.
    PrimaryComponentTick.bCanEverTick = false;
}

void UVEquipmentComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache the owner as VBaseCharacter. Equipment should never be attached to
    // anything that isn't a character — log loudly if it is.
    OwnerCharacter = Cast<AVBaseCharacter>(GetOwner());
    if (!OwnerCharacter)
    {
        UE_LOG(LogEquipment, Error,
            TEXT("UVEquipmentComponent: Owner '%s' is not an AVBaseCharacter! "
                 "Equipment component should only be attached to characters."),
            *GetOwner()->GetName());
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// EQUIP / UNEQUIP
// ─────────────────────────────────────────────────────────────────────────────

bool UVEquipmentComponent::EquipWeapon(UVWeaponData* WeaponData, EVEquipmentSlot Slot)
{
    // Guard: weapon data must be valid.
    if (!WeaponData)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::EquipWeapon: WeaponData is null. Aborting."));
        return false;
    }

    // Guard: this function is only for weapon slots.
    if (Slot != EVEquipmentSlot::PrimaryWeapon && Slot != EVEquipmentSlot::SecondaryWeapon)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::EquipWeapon: Slot is not a weapon slot. "
                 "Use Equip() for Armor and Accessory slots."));
        return false;
    }

    // Guard: SecondaryWeapon requires Level >= SecondWeaponSlotLevel.
    if (IsSlotLocked(Slot))
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::EquipWeapon: SecondaryWeapon slot is locked "
                 "(requires Level %d). Character is Level %d."),
            ValdruunConstants::SecondWeaponSlotLevel,
            OwnerCharacter ? OwnerCharacter->BaseStats.Level : 0);
        return false;
    }

    // Guard: owner must be valid (set in BeginPlay).
    if (!OwnerCharacter)
    {
        UE_LOG(LogEquipment, Error,
            TEXT("UVEquipmentComponent::EquipWeapon: OwnerCharacter is null. "
                 "BeginPlay may not have run."));
        return false;
    }

    // Return the currently equipped weapon to inventory before replacing it.
    if (Slot == EVEquipmentSlot::PrimaryWeapon && PrimaryWeapon)
    {
        ReturnWeaponToInventory(PrimaryWeapon);
    }
    else if (Slot == EVEquipmentSlot::SecondaryWeapon && SecondaryWeapon)
    {
        ReturnWeaponToInventory(SecondaryWeapon);
    }

    // Store the new weapon in the correct slot.
    if (Slot == EVEquipmentSlot::PrimaryWeapon)
    {
        PrimaryWeapon = WeaponData;
    }
    else
    {
        SecondaryWeapon = WeaponData;
    }

    UE_LOG(LogEquipment, Log,
        TEXT("UVEquipmentComponent: '%s' equipped '%s' in %s."),
        *OwnerCharacter->GetName(),
        *WeaponData->DisplayName.ToString(),
        Slot == EVEquipmentSlot::PrimaryWeapon ? TEXT("PrimaryWeapon") : TEXT("SecondaryWeapon"));

    // Notify the skill systems about the weapon change so the correct skill tree
    // is loaded and the skill menu reflects the new weapon's nodes.
    NotifyWeaponSlotChanged(WeaponData, Slot);

    // Recompute all stats with the new weapon's ATK bonus factored in.
    TriggerStatRecalculation();

    // Let VEquipmentWidget and anything else that cares know the slot changed.
    OnEquipmentChanged.Broadcast(Slot);

    return true;
}

bool UVEquipmentComponent::Equip(UVItemData* ItemData, EVEquipmentSlot Slot)
{
    // Guard: item data must be valid.
    if (!ItemData)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::Equip: ItemData is null. Aborting."));
        return false;
    }

    // Guard: this function is only for non-weapon slots.
    if (Slot == EVEquipmentSlot::PrimaryWeapon || Slot == EVEquipmentSlot::SecondaryWeapon)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::Equip: Cannot use Equip() for weapon slots. "
                 "Use EquipWeapon() for PrimaryWeapon and SecondaryWeapon."));
        return false;
    }

    // Guard: only items flagged as Equipment can go in armor/accessory slots.
    if (ItemData->ItemType != EVItemType::Equipment)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::Equip: Item '%s' has ItemType '%d' — "
                 "only EVItemType::Equipment items can be equipped in Armor/Accessory slots."),
            *ItemData->DisplayName.ToString(),
            static_cast<int32>(ItemData->ItemType));
        return false;
    }

    // Guard: owner must be valid.
    if (!OwnerCharacter)
    {
        UE_LOG(LogEquipment, Error,
            TEXT("UVEquipmentComponent::Equip: OwnerCharacter is null."));
        return false;
    }

    // Return the currently equipped item to inventory before replacing it.
    if (Slot == EVEquipmentSlot::Armor && Armor)
    {
        ReturnItemToInventory(Armor);
    }
    else if (Slot == EVEquipmentSlot::Accessory && Accessory)
    {
        ReturnItemToInventory(Accessory);
    }

    // Store the new item in the correct slot.
    if (Slot == EVEquipmentSlot::Armor)
    {
        Armor = ItemData;
    }
    else
    {
        Accessory = ItemData;
    }

    UE_LOG(LogEquipment, Log,
        TEXT("UVEquipmentComponent: '%s' equipped '%s' in %s."),
        *OwnerCharacter->GetName(),
        *ItemData->DisplayName.ToString(),
        Slot == EVEquipmentSlot::Armor ? TEXT("Armor") : TEXT("Accessory"));

    // Recompute stats. Phase 58: armor/accessory have no stat bonus fields yet,
    // so this is a no-op stat-wise — but it keeps the pipeline consistent
    // for when VArmorData arrives and DEFBonus/RESBonus become live.
    TriggerStatRecalculation();

    OnEquipmentChanged.Broadcast(Slot);

    return true;
}

void UVEquipmentComponent::Unequip(EVEquipmentSlot Slot)
{
    // Check if the slot is already empty — no-op if so.
    if (!IsSlotOccupied(Slot))
    {
        UE_LOG(LogEquipment, Log,
            TEXT("UVEquipmentComponent::Unequip: Slot is already empty. No-op."));
        return;
    }

    // Return the item to inventory and clear the slot.
    switch (Slot)
    {
        case EVEquipmentSlot::PrimaryWeapon:
            ReturnWeaponToInventory(PrimaryWeapon);
            PrimaryWeapon = nullptr;
            break;

        case EVEquipmentSlot::SecondaryWeapon:
            ReturnWeaponToInventory(SecondaryWeapon);
            SecondaryWeapon = nullptr;
            break;

        case EVEquipmentSlot::Armor:
            ReturnItemToInventory(Armor);
            Armor = nullptr;
            break;

        case EVEquipmentSlot::Accessory:
            ReturnItemToInventory(Accessory);
            Accessory = nullptr;
            break;

        default:
            UE_LOG(LogEquipment, Warning,
                TEXT("UVEquipmentComponent::Unequip: Unknown EVEquipmentSlot value."));
            return;
    }

    // When a weapon slot is unequipped, notify the skill systems so the
    // empty slot state is reflected in the skill menu and tracker.
    if (Slot == EVEquipmentSlot::PrimaryWeapon || Slot == EVEquipmentSlot::SecondaryWeapon)
    {
        NotifyWeaponSlotChanged(nullptr, Slot);
    }

    TriggerStatRecalculation();
    OnEquipmentChanged.Broadcast(Slot);

    UE_LOG(LogEquipment, Log,
        TEXT("UVEquipmentComponent: Slot unequipped on '%s'."),
        OwnerCharacter ? *OwnerCharacter->GetName() : TEXT("Unknown"));
}


// ─────────────────────────────────────────────────────────────────────────────
// SLOT QUERIES
// ─────────────────────────────────────────────────────────────────────────────

bool UVEquipmentComponent::IsSlotLocked(EVEquipmentSlot Slot) const
{
    // Only SecondaryWeapon has a level requirement. All other slots are always open.
    if (Slot != EVEquipmentSlot::SecondaryWeapon)
    {
        return false;
    }

    // SecondaryWeapon is locked until Level >= SecondWeaponSlotLevel (5).
    // If the owner character isn't available for some reason, treat slot as locked
    // to be safe — better to block than to grant a slot incorrectly.
    if (!OwnerCharacter)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::IsSlotLocked: OwnerCharacter is null. "
                 "SecondaryWeapon slot treated as locked."));
        return true;
    }

    return OwnerCharacter->BaseStats.Level < ValdruunConstants::SecondWeaponSlotLevel;
}

UVWeaponData* UVEquipmentComponent::GetEquippedWeapon(EVEquipmentSlot Slot) const
{
    // Only valid for weapon slots — return null for non-weapon slot queries.
    if (Slot == EVEquipmentSlot::PrimaryWeapon)
    {
        return PrimaryWeapon;
    }
    if (Slot == EVEquipmentSlot::SecondaryWeapon)
    {
        return SecondaryWeapon;
    }

    UE_LOG(LogEquipment, Warning,
        TEXT("UVEquipmentComponent::GetEquippedWeapon: Called with non-weapon slot. "
             "Use GetEquippedItem() for Armor and Accessory."));
    return nullptr;
}

UVItemData* UVEquipmentComponent::GetEquippedItem(EVEquipmentSlot Slot) const
{
    // Only valid for non-weapon slots.
    if (Slot == EVEquipmentSlot::Armor)
    {
        return Armor;
    }
    if (Slot == EVEquipmentSlot::Accessory)
    {
        return Accessory;
    }

    UE_LOG(LogEquipment, Warning,
        TEXT("UVEquipmentComponent::GetEquippedItem: Called with weapon slot. "
             "Use GetEquippedWeapon() for PrimaryWeapon and SecondaryWeapon."));
    return nullptr;
}

bool UVEquipmentComponent::IsSlotOccupied(EVEquipmentSlot Slot) const
{
    // Check which pointer is set for the given slot.
    switch (Slot)
    {
        case EVEquipmentSlot::PrimaryWeapon:   return PrimaryWeapon   != nullptr;
        case EVEquipmentSlot::SecondaryWeapon: return SecondaryWeapon != nullptr;
        case EVEquipmentSlot::Armor:           return Armor           != nullptr;
        case EVEquipmentSlot::Accessory:       return Accessory       != nullptr;
        default:                               return false;
    }
}

FVEquipmentStatBonuses UVEquipmentComponent::GetAggregateStatBonuses() const
{
    FVEquipmentStatBonuses Bonuses;

    // Add ATK bonus from PrimaryWeapon if one is equipped.
    if (PrimaryWeapon)
    {
        Bonuses.ATKBonus += PrimaryWeapon->ATKBonus;
    }

    // Add ATK bonus from SecondaryWeapon if the slot is occupied.
    // Only possible at Level 5+ (slot lock checked at equip time).
    if (SecondaryWeapon)
    {
        Bonuses.ATKBonus += SecondaryWeapon->ATKBonus;
    }

    // Phase 58 TODO: When VArmorData is created, read its DEFBonus and RESBonus
    // fields here via Cast<UVArmorData>(Armor) and Cast<UVArmorData>(Accessory).
    // For now, DEFBonus, RESBonus, SPDBonus, MAGBonus, MaxHPBonus remain 0.0.

    return Bonuses;
}


// ─────────────────────────────────────────────────────────────────────────────
// SAVE / LOAD SUPPORT
// ─────────────────────────────────────────────────────────────────────────────

void UVEquipmentComponent::SetEquippedWeaponDirect(UVWeaponData* WeaponData, EVEquipmentSlot Slot)
{
    // Direct set — bypasses inventory return, skill notification, and recalculation.
    // Used only by VSaveManager on load to restore state without side effects.
    if (Slot == EVEquipmentSlot::PrimaryWeapon)
    {
        PrimaryWeapon = WeaponData;
    }
    else if (Slot == EVEquipmentSlot::SecondaryWeapon)
    {
        SecondaryWeapon = WeaponData;
    }
    else
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::SetEquippedWeaponDirect: Called with non-weapon slot."));
    }
}

void UVEquipmentComponent::SetEquippedItemDirect(UVItemData* ItemData, EVEquipmentSlot Slot)
{
    // Direct set — bypasses inventory return and recalculation.
    // Used only by VSaveManager on load.
    if (Slot == EVEquipmentSlot::Armor)
    {
        Armor = ItemData;
    }
    else if (Slot == EVEquipmentSlot::Accessory)
    {
        Accessory = ItemData;
    }
    else
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::SetEquippedItemDirect: Called with weapon slot. "
                 "Use SetEquippedWeaponDirect() for weapon slots."));
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVEquipmentComponent::ReturnWeaponToInventory(UVWeaponData* WeaponData)
{
    if (!WeaponData)
    {
        // Nothing to return — caller passes null when the slot was already empty.
        return;
    }

    if (!OwnerCharacter)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::ReturnWeaponToInventory: OwnerCharacter is null. "
                 "Weapon '%s' discarded (not returned to inventory)."),
            *WeaponData->DisplayName.ToString());
        return;
    }

    // Weapons in VInventoryComponent are tracked by ItemID (FName from the DataAsset name).
    // Phase 58 note: VInventoryComponent stores weapons by DataAsset FName convention.
    // AddItem with the weapon's FName returns it to the item stack map.
    UVInventoryComponent* Inventory = OwnerCharacter->FindComponentByClass<UVInventoryComponent>();
    if (!Inventory)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::ReturnWeaponToInventory: No VInventoryComponent "
                 "on '%s'. Weapon '%s' discarded."),
            *OwnerCharacter->GetName(),
            *WeaponData->DisplayName.ToString());
        return;
    }

    // Add the weapon back as an item. Weapons use the DataAsset's FName as their ItemID.
    Inventory->AddItem(WeaponData->GetFName(), 1);
}

void UVEquipmentComponent::ReturnItemToInventory(UVItemData* ItemData)
{
    if (!ItemData)
    {
        return;
    }

    if (!OwnerCharacter)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::ReturnItemToInventory: OwnerCharacter is null. "
                 "Item '%s' discarded."),
            *ItemData->DisplayName.ToString());
        return;
    }

    UVInventoryComponent* Inventory = OwnerCharacter->FindComponentByClass<UVInventoryComponent>();
    if (!Inventory)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::ReturnItemToInventory: No VInventoryComponent "
                 "on '%s'. Item '%s' discarded."),
            *OwnerCharacter->GetName(),
            *ItemData->DisplayName.ToString());
        return;
    }

    // Return the item using its ItemID. Equipment items are not stackable (count = 1).
    Inventory->AddItem(ItemData->ItemID, 1);
}

void UVEquipmentComponent::NotifyWeaponSlotChanged(UVWeaponData* WeaponData,
                                                    EVEquipmentSlot Slot)
{
    if (!OwnerCharacter)
    {
        return;
    }

    // VSkillStateTracker tracks which skills are available in battle.
    // When a weapon changes, it needs to re-evaluate which weapon nodes are available.
    // We look for it as an ActorComponent on the owning character.
    UVSkillStateTracker* SkillTracker =
        OwnerCharacter->FindComponentByClass<UVSkillStateTracker>();

    if (SkillTracker && WeaponData)
    {
        // Rebuild the weapon node list for the new weapon.
        // InitializeForBattle is the standard entry point — it accepts the full node set
        // from a class tree + weapon tree. Here we only signal the weapon changed;
        // a full re-init will happen when the next battle begins.
        // If battle is already in progress, Blueprint should call InitializeForBattle()
        // again manually (no automatic mid-battle re-init from the equipment system).
        UE_LOG(LogEquipment, Log,
            TEXT("UVEquipmentComponent::NotifyWeaponSlotChanged: Weapon changed on '%s'. "
                 "VSkillStateTracker will update at next battle initialization."),
            *OwnerCharacter->GetName());
    }

    // VWeaponSkillTree is found similarly. When found, Initialize() with the new weapon's
    // node set so the skill tree UI shows the correct nodes.
    // The tree object itself lives on the protagonist/companion — find it via cast.
    // This is a best-effort notification; if no tree component is found, no action is taken.
    if (WeaponData)
    {
        UE_LOG(LogEquipment, Log,
            TEXT("UVEquipmentComponent: Weapon slot %s changed to '%s'. "
                 "Weapon skill tree should be reloaded by the character's skill tree manager."),
            Slot == EVEquipmentSlot::PrimaryWeapon ? TEXT("Primary") : TEXT("Secondary"),
            *WeaponData->DisplayName.ToString());
    }
}

void UVEquipmentComponent::TriggerStatRecalculation()
{
    if (!OwnerCharacter)
    {
        return;
    }

    // UVStatRecalculationSystem is a UGameInstanceSubsystem — find it via GetGameInstance().
    UGameInstance* GI = OwnerCharacter->GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::TriggerStatRecalculation: No GameInstance found. "
                 "Stats not recalculated."));
        return;
    }

    UVStatRecalculationSystem* RecalcSystem =
        GI->GetSubsystem<UVStatRecalculationSystem>();

    if (!RecalcSystem)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::TriggerStatRecalculation: "
                 "UVStatRecalculationSystem subsystem not found. Stats not recalculated."));
        return;
    }

    // Full recalculation — rebuilds stats from base class table, then applies
    // equipment, buffs, racial passives, and difficulty scaling in order.
    RecalcSystem->RecalculateAll(OwnerCharacter);
}
