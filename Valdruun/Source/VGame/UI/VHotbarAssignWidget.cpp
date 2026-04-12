// VHotbarAssignWidget.cpp
// Modal assign-menu widget for slotting a consumable into a hotbar slot.
// C++ validates the assignment via VHotbarComponent; Blueprint renders the list.

#include "VHotbarAssignWidget.h"
#include "Characters/VHotbarComponent.h"
#include "Kismet/GameplayStatics.h"


// ─────────────────────────────────────────────────────────────────────────────
// Setup
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarAssignWidget::OpenForSlot(int32 InSlotIndex, const TArray<FVItemEntry>& InItems, bool bSlotOccupied)
{
    // Reset the choice guard so the widget is ready for fresh input.
    bChoiceMade = false;

    ActiveSlotIndex = InSlotIndex;
    bWasSlotOccupied = bSlotOccupied;

    // Locate and cache the protagonist's hotbar component.
    // We resolve it here (not in NativeConstruct) because this widget may be
    // created before the pawn is fully possessed on level load.
    APlayerController* PC = GetOwningPlayer();
    if (PC)
    {
        APawn* Pawn = PC->GetPawn();
        if (Pawn)
        {
            CachedHotbar = Pawn->FindComponentByClass<UVHotbarComponent>();
        }
    }

    if (!CachedHotbar.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarAssignWidget::OpenForSlot: No VHotbarComponent found. "
                 "Assignments will silently fail."));
    }

    // Notify Blueprint to build the item list and open the panel.
    // Blueprint is responsible for filtering InItems to Consumable type only.
    OnPopulated(InSlotIndex, InItems, bSlotOccupied);
}


// ─────────────────────────────────────────────────────────────────────────────
// Player Input
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarAssignWidget::NotifyItemSelected(FName ItemID)
{
    // bChoiceMade guard prevents double-fire from input buffering.
    if (bChoiceMade)
    {
        return;
    }

    if (ItemID == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarAssignWidget::NotifyItemSelected: Called with NAME_None. "
                 "Use NotifyClearSlot() to clear a slot."));
        return;
    }

    bChoiceMade = true;

    // Route the assignment through the component.
    // The component validates inventory membership before setting the slot.
    if (CachedHotbar.IsValid())
    {
        const bool bSuccess = CachedHotbar->AssignItemToSlot(ActiveSlotIndex, ItemID);

        if (!bSuccess)
        {
            // Assignment failed (item no longer in inventory, index out of range, etc.)
            // Reset the guard so the player can try a different selection.
            bChoiceMade = false;
            UE_LOG(LogTemp, Warning,
                TEXT("VHotbarAssignWidget::NotifyItemSelected: AssignItemToSlot failed "
                     "for ItemID '%s' at slot %d."), *ItemID.ToString(), ActiveSlotIndex);
            return;
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarAssignWidget::NotifyItemSelected: No cached hotbar component."));
    }

    // Notify Blueprint to play the confirm animation and call RemoveFromParent().
    OnAssignConfirmed(ActiveSlotIndex, ItemID);
}

void UVHotbarAssignWidget::NotifyClearSlot()
{
    if (bChoiceMade)
    {
        return;
    }

    bChoiceMade = true;

    if (CachedHotbar.IsValid())
    {
        CachedHotbar->ClearSlot(ActiveSlotIndex);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarAssignWidget::NotifyClearSlot: No cached hotbar component."));
    }

    // NAME_None signals "slot cleared" to Blueprint.
    OnAssignConfirmed(ActiveSlotIndex, NAME_None);
}

void UVHotbarAssignWidget::NotifyCancel()
{
    if (bChoiceMade)
    {
        return;
    }

    bChoiceMade = true;

    OnAssignCancelled();
}
