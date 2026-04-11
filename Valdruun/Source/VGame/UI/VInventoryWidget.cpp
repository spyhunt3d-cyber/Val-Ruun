#include "VInventoryWidget.h"
#include "Items/VInventoryComponent.h"
#include "Characters/VBaseCharacter.h"
#include "VGameConstants.h"


// =============================================================================
// UUserWidget OVERRIDES
// =============================================================================

void UVInventoryWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Warn if the inventory component hasn't been wired up yet.
    // This helps catch Blueprint setup mistakes early in development.
    if (!CachedInventory)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryWidget::NativeConstruct  -  CachedInventory is null. "
                 "Call SetInventoryComponent() before opening the inventory screen."));
    }
}


// =============================================================================
// SETUP
// =============================================================================

void UVInventoryWidget::SetInventoryComponent(UVInventoryComponent* InInventory)
{
    if (!InInventory)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryWidget::SetInventoryComponent  -  InInventory is null. "
                 "Widget will not display inventory contents."));
        return;
    }

    CachedInventory = InInventory;

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryWidget: Inventory component set. "
             "Call RefreshDisplay() to populate the widget."));
}

void UVInventoryWidget::RefreshDisplay()
{
    if (!CachedInventory)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryWidget::RefreshDisplay  -  CachedInventory is null. "
                 "Call SetInventoryComponent() first."));
        return;
    }

    // Cache the character level from the inventory component's owner.
    // This drives the Slot 2 lock state in PopulateWeaponSlots().
    // The inventory's owning actor (VBaseCharacter) exposes BaseStats.Level.
    AActor* Owner = CachedInventory->GetOwner();
    if (Owner)
    {
        // Read level via the inventory's owner cast to VBaseCharacter.
        // The cast is done in the header forward  -  we use a local include here.
        // If the owner is not a VBaseCharacter, level defaults to 0 (Slot 2 locked).
        if (AVBaseCharacter* Character = Cast<AVBaseCharacter>(Owner))
        {
            CachedCharacterLevel = Character->BaseStats.Level;
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVInventoryWidget::RefreshDisplay  -  Inventory owner is not an "
                     "AVBaseCharacter. CachedCharacterLevel stays 0; Slot 2 will appear locked."));
        }
    }

    // Fire Blueprint hooks to redraw both sections.
    PopulateItemGrid();
    PopulateWeaponSlots();

    UE_LOG(LogTemp, Verbose,
        TEXT("UVInventoryWidget: Display refreshed. "
             "Character level: %d, Slot 2 %s."),
        CachedCharacterLevel,
        (CachedCharacterLevel >= ValdruunConstants::SecondWeaponSlotLevel)
            ? TEXT("unlocked") : TEXT("locked"));
}


// =============================================================================
// EQUIP / UNEQUIP
// =============================================================================

bool UVInventoryWidget::TryEquipWeapon(UVWeaponData* WeaponData,
                                        int32 SlotIndex,
                                        int32 CharLevel)
{
    if (!CachedInventory)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryWidget::TryEquipWeapon  -  CachedInventory is null."));
        return false;
    }

    if (!WeaponData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInventoryWidget::TryEquipWeapon  -  WeaponData is null."));
        return false;
    }

    // Delegate the actual equip logic (including level gate) to VInventoryComponent.
    const bool bSuccess = CachedInventory->EquipWeapon(WeaponData, SlotIndex, CharLevel);

    if (bSuccess)
    {
        // Refresh the widget so the new weapon appears in the slot immediately.
        RefreshDisplay();
    }

    return bSuccess;
}

void UVInventoryWidget::TryUnequipWeapon(int32 SlotIndex)
{
    if (!CachedInventory)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVInventoryWidget::TryUnequipWeapon  -  CachedInventory is null."));
        return;
    }

    CachedInventory->UnequipWeapon(SlotIndex);

    // Refresh so the cleared slot is reflected immediately.
    RefreshDisplay();
}


// =============================================================================
// SORT MODE
// =============================================================================

void UVInventoryWidget::NotifySortModeChanged(EVInventorySortMode NewMode)
{
    // Store the new sort mode so Blueprint can read it in PopulateItemGrid().
    // Always call RefreshDisplay() immediately so the grid re-renders in the
    // new order on the same frame as the button press.
    CurrentSortMode = NewMode;
    RefreshDisplay();

    UE_LOG(LogTemp, Log,
        TEXT("UVInventoryWidget::NotifySortModeChanged  -  Sort mode changed to %d."),
        static_cast<int32>(NewMode));
}
