#include "Items/VEquipmentComponent.h"

// The owning character — we need its Level for SecondaryWeapon slot lock checks,
// and its GetGameInstance() to reach VStatRecalculationSystem and VInventoryComponent.
#include "Characters/VBaseCharacter.h"

// UVInventoryComponent is on VBaseCharacter — we cast to find it.
#include "Items/VInventoryComponent.h"

// VStatRecalculationSystem triggers a full stat rebuild after every equip change.
#include "Items/VStatRecalculationSystem.h"

// VEquipmentEnhancementSystem contributes per-asset flat stat bonuses on top of
// the base weapon/armor numbers in GetAggregateStatBonuses().
#include "Items/VEquipmentEnhancementSystem.h"

// VEnchantmentSystem contributes enchantment slot bonuses on top of enhancement bonuses.
#include "Items/VEnchantmentSystem.h"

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

bool UVEquipmentComponent::EquipArmor(UVArmorData* ArmorData, EVEquipmentSlot Slot)
{
    // Guard 1: armor data must be valid.
    if (!ArmorData)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::EquipArmor: ArmorData is null. Aborting."));
        return false;
    }

    // Guard 2: EquipArmor() is only for Armor and Accessory slots.
    // Weapon slots must use EquipWeapon() instead.
    if (Slot != EVEquipmentSlot::Armor && Slot != EVEquipmentSlot::Accessory)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::EquipArmor: Slot must be Armor or Accessory. "
                 "Use EquipWeapon() for weapon slots."));
        return false;
    }

    // Guard: owner must be valid (set in BeginPlay).
    if (!OwnerCharacter)
    {
        UE_LOG(LogEquipment, Error,
            TEXT("UVEquipmentComponent::EquipArmor: OwnerCharacter is null."));
        return false;
    }

    const uint8 SlotKey = static_cast<uint8>(Slot);

    // Step 3: Return the old VArmorData asset to inventory (if any occupied via this path).
    // Also clear any legacy VItemData occupying the same slot — you cannot hold both.
    if (TObjectPtr<UVArmorData>* OldArmorPtr = EquippedArmorData.Find(SlotKey))
    {
        ReturnArmorToInventory(*OldArmorPtr);
    }
    else if (Slot == EVEquipmentSlot::Armor && Armor)
    {
        // Legacy VItemData path was occupied — return that first.
        ReturnItemToInventory(Armor);
        Armor = nullptr;
    }
    else if (Slot == EVEquipmentSlot::Accessory && Accessory)
    {
        ReturnItemToInventory(Accessory);
        Accessory = nullptr;
    }

    // Step 4: Store the new armor DataAsset in the slot map.
    EquippedArmorData.Add(SlotKey, ArmorData);

    UE_LOG(LogEquipment, Log,
        TEXT("UVEquipmentComponent: '%s' equipped armor '%s' in %s. "
             "DEF+%.1f RES+%.1f SPD+%.1f."),
        *OwnerCharacter->GetName(),
        *ArmorData->DisplayName.ToString(),
        Slot == EVEquipmentSlot::Armor ? TEXT("Armor") : TEXT("Accessory"),
        ArmorData->DEFBonus,
        ArmorData->RESBonus,
        ArmorData->SPDBonus);

    // Step 5: Rebuild stats — DEFBonus/RESBonus/SPDBonus are now live.
    TriggerStatRecalculation();

    // Step 6: Notify listeners (VEquipmentWidget, VStatRecalculationSystem, etc.).
    OnEquipmentChanged.Broadcast(Slot);

    return true;
}

UVArmorData* UVEquipmentComponent::GetEquippedArmor(EVEquipmentSlot Slot) const
{
    // Only valid for non-weapon slots. Weapon slot queries return null.
    if (Slot != EVEquipmentSlot::Armor && Slot != EVEquipmentSlot::Accessory)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::GetEquippedArmor: Called with weapon slot. "
                 "Only Armor and Accessory slots hold VArmorData assets."));
        return nullptr;
    }

    // FindRef returns the value or a default-constructed (null) TObjectPtr.
    const TObjectPtr<UVArmorData>* Found =
        EquippedArmorData.Find(static_cast<uint8>(Slot));

    return Found ? Found->Get() : nullptr;
}

void UVEquipmentComponent::SetEquippedArmorDirect(UVArmorData* ArmorData,
                                                    EVEquipmentSlot Slot)
{
    // Direct restore — bypasses inventory return, stat recalc, and broadcast.
    // Only VSaveManager should call this (during load to restore slot state).
    if (Slot != EVEquipmentSlot::Armor && Slot != EVEquipmentSlot::Accessory)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::SetEquippedArmorDirect: "
                 "Called with non-armor slot. Ignored."));
        return;
    }

    const uint8 SlotKey = static_cast<uint8>(Slot);

    if (ArmorData)
    {
        EquippedArmorData.Add(SlotKey, ArmorData);
    }
    else
    {
        // Null means "clear the slot" — remove the map entry.
        EquippedArmorData.Remove(SlotKey);
    }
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
        {
            // Try VArmorData path first, then fall back to legacy VItemData path.
            const uint8 SlotKey = static_cast<uint8>(EVEquipmentSlot::Armor);
            if (TObjectPtr<UVArmorData>* ArmorPtr = EquippedArmorData.Find(SlotKey))
            {
                ReturnArmorToInventory(*ArmorPtr);
                EquippedArmorData.Remove(SlotKey);
            }
            else
            {
                ReturnItemToInventory(Armor);
                Armor = nullptr;
            }
            break;
        }

        case EVEquipmentSlot::Accessory:
        {
            const uint8 SlotKey = static_cast<uint8>(EVEquipmentSlot::Accessory);
            if (TObjectPtr<UVArmorData>* ArmorPtr = EquippedArmorData.Find(SlotKey))
            {
                ReturnArmorToInventory(*ArmorPtr);
                EquippedArmorData.Remove(SlotKey);
            }
            else
            {
                ReturnItemToInventory(Accessory);
                Accessory = nullptr;
            }
            break;
        }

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
    switch (Slot)
    {
        case EVEquipmentSlot::PrimaryWeapon:
            return PrimaryWeapon != nullptr;

        case EVEquipmentSlot::SecondaryWeapon:
            return SecondaryWeapon != nullptr;

        case EVEquipmentSlot::Armor:
        case EVEquipmentSlot::Accessory:
        {
            // A slot is occupied if either the VArmorData path (EquipArmor) or
            // the legacy VItemData path (Equip) has been used to fill it.
            const uint8 SlotKey = static_cast<uint8>(Slot);
            const bool bHasArmorAsset = EquippedArmorData.Contains(SlotKey);
            const bool bHasItemAsset  = (Slot == EVEquipmentSlot::Armor)
                                            ? (Armor != nullptr)
                                            : (Accessory != nullptr);
            return bHasArmorAsset || bHasItemAsset;
        }

        default:
            return false;
    }
}

FVEquipmentStatBonuses UVEquipmentComponent::GetAggregateStatBonuses() const
{
    FVEquipmentStatBonuses Bonuses;

    // ── Weapon ATK bonuses ───────────────────────────────────────────────────

    // PrimaryWeapon ATK bonus (always accessible, no level gate).
    if (PrimaryWeapon)
    {
        Bonuses.ATKBonus += PrimaryWeapon->ATKBonus;
    }

    // SecondaryWeapon ATK bonus (only equippable at Level 5+).
    if (SecondaryWeapon)
    {
        Bonuses.ATKBonus += SecondaryWeapon->ATKBonus;
    }

    // ── Armor DEF / RES / SPD / ATK / MAG / MaxHP / MaxMP bonuses ───────────
    //
    // Phase 77: Armor slot (body armor) was wired for DEF/RES/SPD.
    // Phase 102: All seven stat fields are now read for both armor and accessory slots.
    //   - Body armor uses DEF/RES/SPD; ATK/MAG/MaxHP/MaxMP stay 0.
    //   - Accessories use ATK/MAG/MaxHP/MaxMP; DEF/RES/SPD stay 0.
    //   Both paths read all seven fields so designers can make hybrid pieces if needed.

    // Armor slot — primary body protection.
    if (UVArmorData* ArmorAsset = GetEquippedArmor(EVEquipmentSlot::Armor))
    {
        // Body armor stats: defense-oriented.
        Bonuses.DEFBonus   += ArmorAsset->DEFBonus;
        Bonuses.RESBonus   += ArmorAsset->RESBonus;
        Bonuses.SPDBonus   += ArmorAsset->SPDBonus;

        // Accessory-style stats on armor (rare but supported for unique pieces).
        Bonuses.ATKBonus   += ArmorAsset->ATKBonus;
        Bonuses.MAGBonus   += ArmorAsset->MAGBonus;
        Bonuses.MaxHPBonus += ArmorAsset->MaxHPBonus;
        Bonuses.MaxMPBonus += ArmorAsset->MaxMPBonus;
    }

    // Accessory slot — rings, amulets, talismans.
    if (UVArmorData* AccessoryAsset = GetEquippedArmor(EVEquipmentSlot::Accessory))
    {
        // Accessory stats: offense/magic/survival-oriented.
        Bonuses.ATKBonus   += AccessoryAsset->ATKBonus;
        Bonuses.MAGBonus   += AccessoryAsset->MAGBonus;
        Bonuses.MaxHPBonus += AccessoryAsset->MaxHPBonus;
        Bonuses.MaxMPBonus += AccessoryAsset->MaxMPBonus;

        // Defense stats on accessories (rare but supported for tanky jewelry).
        Bonuses.DEFBonus   += AccessoryAsset->DEFBonus;
        Bonuses.RESBonus   += AccessoryAsset->RESBonus;
        Bonuses.SPDBonus   += AccessoryAsset->SPDBonus;
    }

    // ── Enhancement system flat bonuses (Phase 77 — VEquipmentEnhancementSystem) ─
    //
    // Each enhanced weapon/armor asset adds a flat bonus on top of the base stats
    // above. The enhancement system is a GameInstanceSubsystem keyed by DataAsset FName.
    // If the subsystem is unavailable (e.g. pre-BeginPlay), we skip gracefully.
    if (OwnerCharacter)
    {
        UGameInstance* GI = OwnerCharacter->GetGameInstance();
        UVEquipmentEnhancementSystem* ES = GI
            ? GI->GetSubsystem<UVEquipmentEnhancementSystem>()
            : nullptr;

        if (ES)
        {
            // Weapon ATK enhancement bonuses.
            Bonuses.ATKBonus += ES->GetWeaponEnhancementBonus(PrimaryWeapon);
            Bonuses.ATKBonus += ES->GetWeaponEnhancementBonus(SecondaryWeapon);

            // Armor DEF + RES enhancement bonuses (Accessory uses same armor system).
            UVArmorData* ArmorAsset     = GetEquippedArmor(EVEquipmentSlot::Armor);
            UVArmorData* AccessoryAsset = GetEquippedArmor(EVEquipmentSlot::Accessory);

            Bonuses.DEFBonus += ES->GetArmorDEFEnhancementBonus(ArmorAsset);
            Bonuses.RESBonus += ES->GetArmorRESEnhancementBonus(ArmorAsset);
            Bonuses.DEFBonus += ES->GetArmorDEFEnhancementBonus(AccessoryAsset);
            Bonuses.RESBonus += ES->GetArmorRESEnhancementBonus(AccessoryAsset);
        }
    }

    // ── Enchantment system flat bonuses (Phase 101) ──────────────────────────
    //
    // Each equipped item's applied enchantments add flat bonuses via
    // VEnchantmentSystem::GetEnchantmentStatBonuses(ItemKey).
    // ItemKey for weapons = DataAsset FName; for armor = VArmorData::ItemID.
    // Follows the same OwnerCharacter guard as the enhancement system above.
    if (OwnerCharacter)
    {
        UGameInstance* GI = OwnerCharacter->GetGameInstance();
        UVEnchantmentSystem* EncSys = GI
            ? GI->GetSubsystem<UVEnchantmentSystem>()
            : nullptr;

        if (EncSys)
        {
            // Weapon enchantment bonuses — keyed by DataAsset FName
            if (PrimaryWeapon)
            {
                FVEquipmentStatBonuses WB = EncSys->GetEnchantmentStatBonuses(PrimaryWeapon->GetFName());
                Bonuses.ATKBonus += WB.ATKBonus;
                Bonuses.MAGBonus += WB.MAGBonus;
            }
            if (SecondaryWeapon)
            {
                FVEquipmentStatBonuses WB = EncSys->GetEnchantmentStatBonuses(SecondaryWeapon->GetFName());
                Bonuses.ATKBonus += WB.ATKBonus;
                Bonuses.MAGBonus += WB.MAGBonus;
            }

            // Armor enchantment bonuses — keyed by VArmorData::ItemID
            if (UVArmorData* ArmorAsset = GetEquippedArmor(EVEquipmentSlot::Armor))
            {
                FVEquipmentStatBonuses AB = EncSys->GetEnchantmentStatBonuses(ArmorAsset->ItemID);
                Bonuses.ATKBonus    += AB.ATKBonus;
                Bonuses.DEFBonus    += AB.DEFBonus;
                Bonuses.MAGBonus    += AB.MAGBonus;
                Bonuses.RESBonus    += AB.RESBonus;
                Bonuses.SPDBonus    += AB.SPDBonus;
                Bonuses.MaxHPBonus  += AB.MaxHPBonus;
                Bonuses.MaxMPBonus  += AB.MaxMPBonus;
            }
            if (UVArmorData* AccessoryAsset = GetEquippedArmor(EVEquipmentSlot::Accessory))
            {
                FVEquipmentStatBonuses AB = EncSys->GetEnchantmentStatBonuses(AccessoryAsset->ItemID);
                Bonuses.ATKBonus    += AB.ATKBonus;
                Bonuses.DEFBonus    += AB.DEFBonus;
                Bonuses.MAGBonus    += AB.MAGBonus;
                Bonuses.RESBonus    += AB.RESBonus;
                Bonuses.SPDBonus    += AB.SPDBonus;
                Bonuses.MaxHPBonus  += AB.MaxHPBonus;
                Bonuses.MaxMPBonus  += AB.MaxMPBonus;
            }
        }
    }

    return Bonuses;
}

// Phase 79 — Underwater Movement & Tidestone System

bool UVEquipmentComponent::HasTidestoneEquipped() const
{
    // The Tidestone Amulet ItemID as defined in VAllItemsData.h.
    static const FName TidestoneItemID = FName("item_tidestone_amulet");

    // ── Check legacy VItemData path (Phase 58 Equip() path) ─────────────────
    // The Accessory field holds items equipped via the old Equip() pipeline.
    if (IsValid(Accessory))
    {
        if (Accessory->ItemID == TidestoneItemID) return true;
    }

    // ── Check VArmorData path (Phase 77 EquipArmor() path) ──────────────────
    // The Accessory slot in EquippedArmorData is keyed by its uint8 cast.
    const TObjectPtr<UVArmorData>* ArmorDataPtr = EquippedArmorData.Find(
        static_cast<uint8>(EVEquipmentSlot::Accessory));
    if (ArmorDataPtr && IsValid(*ArmorDataPtr))
    {
        if ((*ArmorDataPtr)->ItemID == TidestoneItemID) return true;
    }

    return false;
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

void UVEquipmentComponent::ReturnArmorToInventory(UVArmorData* ArmorData)
{
    if (!ArmorData)
    {
        return;
    }

    if (!OwnerCharacter)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::ReturnArmorToInventory: OwnerCharacter is null. "
                 "Armor '%s' discarded."),
            *ArmorData->DisplayName.ToString());
        return;
    }

    UVInventoryComponent* Inventory = OwnerCharacter->FindComponentByClass<UVInventoryComponent>();
    if (!Inventory)
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::ReturnArmorToInventory: No VInventoryComponent "
                 "on '%s'. Armor '%s' discarded."),
            *OwnerCharacter->GetName(),
            *ArmorData->DisplayName.ToString());
        return;
    }

    // VArmorData::ItemID is the cross-reference to the matching UVItemData entry.
    // Return one unit of that item to the inventory so the player gets it back.
    if (ArmorData->ItemID != NAME_None)
    {
        Inventory->AddItem(ArmorData->ItemID, 1);
    }
    else
    {
        UE_LOG(LogEquipment, Warning,
            TEXT("UVEquipmentComponent::ReturnArmorToInventory: "
                 "Armor '%s' has no ItemID set — cannot return to inventory."),
            *ArmorData->DisplayName.ToString());
    }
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
