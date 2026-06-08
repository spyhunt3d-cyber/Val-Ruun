#include "UI/VEquipmentWidget.h"

// The character this widget shows equipment for.
#include "Characters/VBaseCharacter.h"

// Equipment state lives on VEquipmentComponent.
#include "Items/VEquipmentComponent.h"

// Inventory lookup for building the filtered item list.
#include "Items/VInventoryComponent.h"

// Used for the stat comparison panel — we compare GetAggregateStatBonuses()
// before and after the simulated equip.
#include "Items/VStatRecalculationSystem.h"

// VGameConstants: SecondWeaponSlotLevel (5) for the lock tooltip.
#include "VGameConstants.h"

// Localization for stat label strings.
#include "Internationalization/Text.h"

// UE5 logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogEquipWidget, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVEquipmentWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // The widget starts with no active slot — wait for OpenForCharacter().
    bHasActiveSlot = false;
    ActiveSlot     = EVEquipmentSlot::PrimaryWeapon;
}


// ─────────────────────────────────────────────────────────────────────────────
// OPEN / CLOSE
// ─────────────────────────────────────────────────────────────────────────────

void UVEquipmentWidget::OpenForCharacter(AVBaseCharacter* Character)
{
    if (!Character)
    {
        UE_LOG(LogEquipWidget, Error,
            TEXT("UVEquipmentWidget::OpenForCharacter: Character is null. Aborting."));
        return;
    }

    // Cache the character and its equipment component for use by all queries.
    CachedCharacter = Character;
    CachedEquipComp = Character->FindComponentByClass<UVEquipmentComponent>();

    if (!CachedEquipComp.IsValid())
    {
        UE_LOG(LogEquipWidget, Warning,
            TEXT("UVEquipmentWidget::OpenForCharacter: Character '%s' has no "
                 "UVEquipmentComponent. Slot displays will be empty."),
            *Character->GetName());
    }

    // Reset slot selection state — start with no slot selected.
    bHasActiveSlot = false;

    // Populate the four slot icons with the current equipment.
    OnSlotsRefreshed();

    UE_LOG(LogEquipWidget, Log,
        TEXT("UVEquipmentWidget: Opened for character '%s'."),
        *Character->GetName());
}

void UVEquipmentWidget::Close()
{
    // Notify Blueprint to play the close animation.
    OnWidgetClosed();

    // Clear cached references so nothing holds a reference to the character
    // after the widget is destroyed.
    CachedCharacter.Reset();
    CachedEquipComp.Reset();
    bHasActiveSlot = false;

    // Remove the widget from the viewport.
    RemoveFromParent();
}


// ─────────────────────────────────────────────────────────────────────────────
// SLOT INTERACTION
// ─────────────────────────────────────────────────────────────────────────────

void UVEquipmentWidget::NotifySlotSelected(EVEquipmentSlot EquipSlot)
{
    if (!CachedEquipComp.IsValid())
    {
        UE_LOG(LogEquipWidget, Warning,
            TEXT("UVEquipmentWidget::NotifySlotSelected: No equipment component cached."));
        return;
    }

    // If the player clicks a locked slot, fire the lock event and do nothing else.
    if (CachedEquipComp->IsSlotLocked(EquipSlot))
    {
        OnLockedSlotClicked();
        return;
    }

    // Remember the selected slot so comparisons and equip confirmations know
    // which slot to target.
    ActiveSlot     = EquipSlot;
    bHasActiveSlot = true;

    // Build the filtered inventory list and pass it to Blueprint.
    TArray<UVWeaponData*> FilteredWeapons;
    TArray<UVItemData*>   FilteredItems;
    BuildFilteredInventory(EquipSlot, FilteredWeapons, FilteredItems);

    OnInventoryFiltered(EquipSlot, FilteredWeapons, FilteredItems);
}

void UVEquipmentWidget::NotifyItemHovered(UVWeaponData* WeaponData, UVItemData* ItemData)
{
    // Build the correct comparison based on which item type is hovered.
    TArray<FVStatComparisonRow> Rows;

    if (WeaponData)
    {
        Rows = BuildWeaponComparisonRows(WeaponData);
    }
    else if (ItemData)
    {
        Rows = BuildItemComparisonRows(ItemData);
    }

    // Fire even if Rows is empty — Blueprint will show a "No stat changes" fallback.
    OnStatComparisonReady(Rows);
}

void UVEquipmentWidget::NotifyItemUnhovered()
{
    // Simply tell Blueprint to hide the comparison panel.
    OnStatComparisonCleared();
}

void UVEquipmentWidget::NotifyArmorHoveredWithData(UVArmorData* ArmorData)
{
    // Guard: no-op if null (Blueprint may call this before the data is resolved).
    if (!ArmorData)
    {
        return;
    }

    // Build DEF/RES/SPD comparison rows using VArmorData stat fields directly.
    // This is the live Phase 77 path — unlike BuildItemComparisonRows which always
    // returned empty, this produces real stat delta rows.
    const TArray<FVStatComparisonRow> Rows = BuildArmorComparisonRows(ArmorData);

    // Notify the stat comparison panel (same event as weapon hovers).
    OnStatComparisonReady(Rows);

    // Also fire the armor-specific event so Blueprint can show the armor name / icon
    // using the ItemID cross-reference (display data lives on VItemData, not VArmorData).
    OnArmorHovered(ArmorData->ItemID);
}

void UVEquipmentWidget::NotifyEquipConfirmed(UVWeaponData* WeaponData,
                                              UVItemData*   ItemData)
{
    if (!CachedEquipComp.IsValid())
    {
        UE_LOG(LogEquipWidget, Warning,
            TEXT("UVEquipmentWidget::NotifyEquipConfirmed: No equipment component."));
        OnEquipFailed(NSLOCTEXT("ValdruunUI", "EquipFailed_NoComp",
                                "Equipment system unavailable."));
        return;
    }

    if (!bHasActiveSlot)
    {
        UE_LOG(LogEquipWidget, Warning,
            TEXT("UVEquipmentWidget::NotifyEquipConfirmed: No active slot selected."));
        OnEquipFailed(NSLOCTEXT("ValdruunUI", "EquipFailed_NoSlot",
                                "No slot selected."));
        return;
    }

    bool bSuccess = false;

    // Equip the correct item type for the active slot.
    if (WeaponData &&
        (ActiveSlot == EVEquipmentSlot::PrimaryWeapon ||
         ActiveSlot == EVEquipmentSlot::SecondaryWeapon))
    {
        bSuccess = CachedEquipComp->EquipWeapon(WeaponData, ActiveSlot);
    }
    else if (ItemData &&
             (ActiveSlot == EVEquipmentSlot::Armor ||
              ActiveSlot == EVEquipmentSlot::Accessory))
    {
        bSuccess = CachedEquipComp->Equip(ItemData, ActiveSlot);
    }
    else
    {
        // Mismatch: weapon in an armor slot, or item in a weapon slot.
        UE_LOG(LogEquipWidget, Warning,
            TEXT("UVEquipmentWidget::NotifyEquipConfirmed: Item type does not match slot."));
        OnEquipFailed(NSLOCTEXT("ValdruunUI", "EquipFailed_TypeMismatch",
                                "This item cannot be equipped in the selected slot."));
        return;
    }

    if (bSuccess)
    {
        // Refresh the slot icons to show the newly equipped item.
        OnSlotsRefreshed();

        // Clear the stat comparison since the slot contents changed.
        OnStatComparisonCleared();
    }
    else
    {
        // EquipWeapon / Equip already logs the reason — fire the Blueprint event
        // with a generic message (detailed reason is in the output log).
        OnEquipFailed(NSLOCTEXT("ValdruunUI", "EquipFailed_Generic",
                                "Could not equip item."));
    }
}

void UVEquipmentWidget::NotifyUnequipConfirmed()
{
    if (!CachedEquipComp.IsValid() || !bHasActiveSlot)
    {
        UE_LOG(LogEquipWidget, Warning,
            TEXT("UVEquipmentWidget::NotifyUnequipConfirmed: No component or active slot."));
        return;
    }

    // Unequip the active slot and return its contents to inventory.
    CachedEquipComp->Unequip(ActiveSlot);

    // Refresh slot icons and clear any open comparison panel.
    OnSlotsRefreshed();
    OnStatComparisonCleared();
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

UVWeaponData* UVEquipmentWidget::GetEquippedWeapon(EVEquipmentSlot EquipSlot) const
{
    if (!CachedEquipComp.IsValid())
    {
        return nullptr;
    }
    return CachedEquipComp->GetEquippedWeapon(EquipSlot);
}

UVItemData* UVEquipmentWidget::GetEquippedItem(EVEquipmentSlot EquipSlot) const
{
    if (!CachedEquipComp.IsValid())
    {
        return nullptr;
    }
    return CachedEquipComp->GetEquippedItem(EquipSlot);
}

bool UVEquipmentWidget::IsSlotLocked(EVEquipmentSlot EquipSlot) const
{
    if (!CachedEquipComp.IsValid())
    {
        // No component — treat SecondaryWeapon as locked to be safe, others as open.
        return EquipSlot == EVEquipmentSlot::SecondaryWeapon;
    }
    return CachedEquipComp->IsSlotLocked(EquipSlot);
}

UVArmorData* UVEquipmentWidget::GetEquippedArmor(EVEquipmentSlot EquipSlot) const
{
    // Delegates directly to VEquipmentComponent's VArmorData storage path.
    // Returns null if the slot holds a legacy VItemData asset or is empty.
    if (!CachedEquipComp.IsValid())
    {
        return nullptr;
    }
    return CachedEquipComp->GetEquippedArmor(EquipSlot);
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVEquipmentWidget::BuildFilteredInventory(EVEquipmentSlot EquipSlot,
                                               TArray<UVWeaponData*>& OutWeapons,
                                               TArray<UVItemData*>&   OutItems) const
{
    OutWeapons.Empty();
    OutItems.Empty();

    if (!CachedCharacter.IsValid())
    {
        return;
    }

    UVInventoryComponent* Inventory =
        CachedCharacter->FindComponentByClass<UVInventoryComponent>();
    if (!Inventory)
    {
        UE_LOG(LogEquipWidget, Warning,
            TEXT("UVEquipmentWidget::BuildFilteredInventory: "
                 "Character has no VInventoryComponent. Inventory list empty."));
        return;
    }

    if (EquipSlot == EVEquipmentSlot::PrimaryWeapon ||
        EquipSlot == EVEquipmentSlot::SecondaryWeapon)
    {
        // For weapon slots: scan all items in the inventory that correspond to
        // weapon DataAssets. Phase 58 note: weapons are stored in ItemStacks by
        // their DataAsset FName. Blueprint needs to resolve the FName → VWeaponData.
        // The widget fires OnInventoryFiltered with the weapon list for Blueprint
        // to resolve via UVDataRegistry or a designer-populated lookup.
        // C++ side passes the FNames and relies on Blueprint to load the DataAssets.
        //
        // Simplified: iterate inventory keys and look for names that match known weapon
        // naming convention ("DA_Weapon_*"). Full implementation requires VDataRegistry.
        // For Phase 58, the TArray<UVWeaponData*> is populated by Blueprint from
        // the raw ItemStacks — leave OutWeapons empty and let Blueprint handle it.
        UE_LOG(LogEquipWidget, Log,
            TEXT("UVEquipmentWidget::BuildFilteredInventory: "
                 "Weapon slot selected. Blueprint should populate weapon list from "
                 "GetAllItems() via VDataRegistry weapon lookup."));
    }
    else
    {
        // For armor/accessory slots: all items with ItemType == Equipment.
        // Same pattern — Blueprint resolves via VDataRegistry.
        UE_LOG(LogEquipWidget, Log,
            TEXT("UVEquipmentWidget::BuildFilteredInventory: "
                 "Armor/Accessory slot selected. Blueprint should filter "
                 "GetAllItems() for EVItemType::Equipment items."));
    }
}

TArray<FVStatComparisonRow> UVEquipmentWidget::BuildWeaponComparisonRows(
    UVWeaponData* WeaponData) const
{
    TArray<FVStatComparisonRow> Rows;

    if (!WeaponData || !CachedEquipComp.IsValid())
    {
        return Rows;
    }

    // Get the current aggregate equipment bonuses (with currently equipped items).
    const FVEquipmentStatBonuses CurrentBonuses =
        CachedEquipComp->GetAggregateStatBonuses();

    // Simulate swapping the hovered weapon into the active slot and recomputing.
    // We do this by taking the current ATK from the active slot's weapon and
    // substituting the hovered weapon's ATKBonus for it.
    float CurrentSlotATK = 0.0f;
    if (UVWeaponData* CurrentWeapon = CachedEquipComp->GetEquippedWeapon(ActiveSlot))
    {
        CurrentSlotATK = CurrentWeapon->ATKBonus;
    }

    // The new total ATK bonus if the hovered weapon replaces the active slot.
    const float NewATKBonus = CurrentBonuses.ATKBonus - CurrentSlotATK + WeaponData->ATKBonus;

    // Base ATK from the character (before equipment — read BaseStats).
    float BaseATK = 0.0f;
    if (CachedCharacter.IsValid())
    {
        BaseATK = CachedCharacter->BaseStats.ATK;
    }

    // Build the ATK comparison row.
    const float CurrentATK = BaseATK + CurrentBonuses.ATKBonus;
    const float NewATK     = BaseATK + NewATKBonus;

    if (!FMath::IsNearlyEqual(CurrentATK, NewATK, 0.01f))
    {
        // Only add rows where there is an actual change — reduces noise.
        Rows.Add(MakeComparisonRow(
            NSLOCTEXT("ValdruunUI", "StatLabel_ATK", "ATK"),
            CurrentATK,
            NewATK));
    }

    // Add a BaseDamage row to show the weapon's raw hit damage independent of character ATK.
    // BaseDamage is the per-hit floor damage on each weapon (VWeaponData::BaseDamage).
    // It is always compared directly — no equipment aggregate needed — because it is
    // an intrinsic weapon property, not a stat bonus.
    {
        const float CurrentBase = CachedEquipComp.IsValid() && CachedEquipComp->GetEquippedWeapon(ActiveSlot)
            ? CachedEquipComp->GetEquippedWeapon(ActiveSlot)->BaseDamage
            : 0.0f;
        const float NewBase = WeaponData->BaseDamage;
        if (!FMath::IsNearlyEqual(CurrentBase, NewBase, 0.01f))
        {
            Rows.Add(MakeComparisonRow(
                NSLOCTEXT("ValdruunUI", "StatLabel_BaseDmg", "Base Dmg"),
                CurrentBase,
                NewBase));
        }
    }

    return Rows;
}

TArray<FVStatComparisonRow> UVEquipmentWidget::BuildItemComparisonRows(
    UVItemData* /*ItemData*/) const
{
    // Phase 58: VItemData has no stat bonus fields. Armor and accessory items
    // cannot produce stat comparison rows until VArmorData is created.
    // Return empty — Blueprint will show "No stat changes" for armor/accessory.
    return TArray<FVStatComparisonRow>{};
}

TArray<FVStatComparisonRow> UVEquipmentWidget::BuildArmorComparisonRows(
    UVArmorData* ArmorData) const
{
    TArray<FVStatComparisonRow> Rows;

    if (!ArmorData || !CachedEquipComp.IsValid())
    {
        return Rows;
    }

    // Read the currently-equipped VArmorData in the active slot (null = empty slot).
    // DEF/RES/SPD are all 0 when the slot is empty.
    float CurrentDEF = 0.0f;
    float CurrentRES = 0.0f;
    float CurrentSPD = 0.0f;

    if (UVArmorData* CurrentArmor = CachedEquipComp->GetEquippedArmor(ActiveSlot))
    {
        CurrentDEF = CurrentArmor->DEFBonus;
        CurrentRES = CurrentArmor->RESBonus;
        CurrentSPD = CurrentArmor->SPDBonus;
    }

    // Build comparison rows. DEF and RES are always shown (they are the primary
    // armor stats). SPD is only shown when either the current or hovered armor
    // has a non-zero value — avoids a meaningless 0 → 0 row on most armor.
    const float NewDEF = ArmorData->DEFBonus;
    const float NewRES = ArmorData->RESBonus;
    const float NewSPD = ArmorData->SPDBonus;

    // DEF — always shown.
    Rows.Add(MakeComparisonRow(
        NSLOCTEXT("ValdruunUI", "StatLabel_DEF", "DEF"),
        CurrentDEF,
        NewDEF));

    // RES — always shown.
    Rows.Add(MakeComparisonRow(
        NSLOCTEXT("ValdruunUI", "StatLabel_RES", "RES"),
        CurrentRES,
        NewRES));

    // SPD — only shown when it would be a meaningful comparison.
    if (!FMath::IsNearlyZero(CurrentSPD, 0.01f) || !FMath::IsNearlyZero(NewSPD, 0.01f))
    {
        Rows.Add(MakeComparisonRow(
            NSLOCTEXT("ValdruunUI", "StatLabel_SPD", "SPD"),
            CurrentSPD,
            NewSPD));
    }

    return Rows;
}

FVStatComparisonRow UVEquipmentWidget::MakeComparisonRow(const FText& Label,
                                                          float CurrentValue,
                                                          float NewValue) const
{
    FVStatComparisonRow Row;
    Row.StatLabel    = Label;
    Row.CurrentValue = CurrentValue;
    Row.NewValue     = NewValue;
    Row.Delta        = NewValue - CurrentValue;

    // Color coding:
    //   Green  — improvement (Delta > 0): this item is better in this stat.
    //   Red    — worse (Delta < 0): this item is worse in this stat.
    //   White  — no change (Delta == 0): stat is unaffected.
    if (Row.Delta > 0.01f)
    {
        Row.DeltaColor = FLinearColor(0.2f, 0.9f, 0.2f, 1.0f); // green
    }
    else if (Row.Delta < -0.01f)
    {
        Row.DeltaColor = FLinearColor(0.9f, 0.2f, 0.2f, 1.0f); // red
    }
    else
    {
        Row.DeltaColor = FLinearColor::White;
    }

    return Row;
}
