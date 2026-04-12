// VHotbarWidget.cpp
// Exploration hotbar widget — 4 quick-use slots.
// C++ manages delegate binding, visibility gating, and slot event forwarding.
// Blueprint handles all visual rendering.

#include "VHotbarWidget.h"
#include "Characters/VHotbarComponent.h"
#include "Items/VInventoryComponent.h"
#include "Input/VPlayerController.h"
#include "Kismet/GameplayStatics.h"


// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // ── Cache the protagonist's components ───────────────────────────────────
    // The hotbar is attached to AVProtagonist, so we locate it through
    // the player controller's pawn rather than searching all actors.

    APlayerController* PC = GetOwningPlayer();
    if (!PC)
    {
        UE_LOG(LogTemp, Warning, TEXT("VHotbarWidget: No owning player controller found."));
        return;
    }

    APawn* Pawn = PC->GetPawn();
    if (!Pawn)
    {
        UE_LOG(LogTemp, Warning, TEXT("VHotbarWidget: Player controller has no pawn."));
        return;
    }

    CachedHotbar = Pawn->FindComponentByClass<UVHotbarComponent>();
    CachedInventory = Pawn->FindComponentByClass<UVInventoryComponent>();

    if (!CachedHotbar.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarWidget: Pawn has no VHotbarComponent. "
                 "Hotbar will not function."));
        return;
    }

    // ── Bind hotbar delegates ─────────────────────────────────────────────────
    CachedHotbar->OnHotbarSlotChanged.AddDynamic(this, &UVHotbarWidget::HandleSlotChanged);
    CachedHotbar->OnHotbarItemUsed.AddDynamic(this, &UVHotbarWidget::HandleItemUsed);

    // ── Bind input context delegate ───────────────────────────────────────────
    // The hotbar is only visible during Exploration — it hides in combat,
    // menus, and cutscenes. We watch the player controller's context changes
    // using the same pattern as VQuestTrackerWidget (Phase 69).
    AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
    if (VPC)
    {
        VPC->OnInputContextChanged.AddDynamic(this, &UVHotbarWidget::HandleInputContextChanged);

        // Sync initial visibility with the current context at construction time.
        // If the widget is created mid-session (e.g. after a save load), we need
        // to start in the correct show/hide state rather than always showing.
        const bool bExploring = (VPC->GetCurrentInputContext() == EVInputContext::Exploration);
        SetHotbarVisible(bExploring);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarWidget: Could not cast to AVValdruunPlayerController. "
                 "Visibility gating will not work."));
    }
}

void UVHotbarWidget::NativeDestruct()
{
    // Always unbind delegates before the widget is destroyed.
    // Dangling delegate references cause crashes when the broadcast fires
    // after the widget UObject has been garbage collected.

    if (CachedHotbar.IsValid())
    {
        CachedHotbar->OnHotbarSlotChanged.RemoveDynamic(this, &UVHotbarWidget::HandleSlotChanged);
        CachedHotbar->OnHotbarItemUsed.RemoveDynamic(this, &UVHotbarWidget::HandleItemUsed);
    }

    APlayerController* PC = GetOwningPlayer();
    if (PC)
    {
        AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
        if (VPC)
        {
            VPC->OnInputContextChanged.RemoveDynamic(this, &UVHotbarWidget::HandleInputContextChanged);
        }
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// Slot Interaction
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarWidget::NotifySlotActivated(int32 SlotIndex)
{
    // Route the use request through the component.
    // The component validates the slot, deducts from inventory, and fires
    // OnHotbarItemUsed — which we are already bound to via HandleItemUsed.
    if (CachedHotbar.IsValid())
    {
        CachedHotbar->UseItemInSlot(SlotIndex);
    }
}

void UVHotbarWidget::NotifyOpenAssignMenu(int32 SlotIndex)
{
    // Build the inventory item list and fire the BIE so Blueprint can
    // create and show BP_VHotbarAssignWidget.
    //
    // C++ passes ALL items — Blueprint filters by EVItemType::Consumable
    // via VDataRegistry. This is the same Blueprint-delegation boundary
    // used by VEquipmentWidget (Phase 58) to avoid DataAsset lookups in C++.

    TArray<FVItemEntry> AllItems;

    if (CachedInventory.IsValid())
    {
        AllItems = CachedInventory->GetAllItemsAsArray();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarWidget::NotifyOpenAssignMenu: No cached inventory. "
                 "Passing empty item list to assign menu."));
    }

    OnOpenAssignMenu(SlotIndex, AllItems);
}


// ─────────────────────────────────────────────────────────────────────────────
// Delegate Handlers
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarWidget::HandleSlotChanged(int32 SlotIndex, FName ItemID)
{
    // Query the live count so Blueprint can drive the count badge
    // and the grey-out state in a single OnSlotUpdated call.
    int32 ItemCount = 0;

    if (ItemID != NAME_None && CachedInventory.IsValid())
    {
        ItemCount = CachedInventory->GetItemCount(ItemID);
    }

    OnSlotUpdated(SlotIndex, ItemID, ItemCount);
}

void UVHotbarWidget::HandleItemUsed(int32 SlotIndex, FName ItemID, int32 RemainingCount)
{
    // Forward directly to Blueprint for the use animation and badge update.
    OnSlotItemUsed(SlotIndex, ItemID, RemainingCount);
}

void UVHotbarWidget::HandleInputContextChanged(EVInputContext OldContext, EVInputContext NewContext)
{
    // The hotbar is only visible during Exploration.
    // All other contexts (Combat, Menu, Cutscene) hide it.
    const bool bShouldShow = (NewContext == EVInputContext::Exploration);
    SetHotbarVisible(bShouldShow);
}

void UVHotbarWidget::SetHotbarVisible(bool bVisible)
{
    // Redundancy guard: prevents Blueprint from receiving duplicate
    // OnHotbarShown/OnHotbarHidden events when two identical contexts
    // arrive in sequence (e.g. two Exploration broadcasts in a row).
    if (bVisible == bIsVisible)
    {
        return;
    }

    bIsVisible = bVisible;

    if (bIsVisible)
    {
        OnHotbarShown();
    }
    else
    {
        OnHotbarHidden();
    }
}
