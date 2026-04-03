#include "VChestInteractable.h"

// Player controller  -  passed as the Interactor argument; used to reach all subsystems.
#include "Input/VPlayerController.h"

// VInventoryComponent  -  AddItem for each loot entry.
#include "Items/VInventoryComponent.h"

// VItemData  -  needed so we can look up items by FName ID.
#include "Items/VItemData.h"

// VQuestManager  -  SetFlag / GetFlag for persisting the opened state.
#include "Quests/VQuestManager.h"

// VBaseCharacter  -  the protagonist, which owns VInventoryComponent.
#include "Characters/VBaseCharacter.h"

// GameInstance helpers for subsystem access.
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVChestInteractable::AVChestInteractable()
{
    // Chests don't need to tick  -  all logic is event-driven.
    PrimaryActorTick.bCanEverTick = false;
}


// =============================================================================
// IVInteractable IMPLEMENTATION
// =============================================================================

void AVChestInteractable::Interact_Implementation(AVValdruunPlayerController* Interactor)
{
    // Guard: chest has already been opened in a previous session.
    if (IsOpened())
    {
        return;
    }

    if (!Interactor)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVChestInteractable [%s]: Interact called with null Interactor."),
            *GetName());
        return;
    }

    // Guard: every chest must have a unique ChestFlagID set in the editor.
    if (ChestFlagID == NAME_None)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVChestInteractable [%s]: ChestFlagID is NAME_None. "
                 "Assign a unique ChestFlagID in the editor before placing this chest."),
            *GetName());
        return;
    }

    // Reach the protagonist's inventory to grant items.
    AVBaseCharacter* Protagonist = Cast<AVBaseCharacter>(Interactor->GetPawn());
    UVInventoryComponent* Inventory = Protagonist
        ? Protagonist->FindComponentByClass<UVInventoryComponent>()
        : nullptr;

    if (!Inventory)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVChestInteractable [%s]: Could not find VInventoryComponent on protagonist. "
                 "Cannot grant loot."),
            *GetName());
        return;
    }

    UGameInstance* GI = GetGameInstance();
    UVQuestManager* QuestMgr = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;

    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVChestInteractable [%s]: Could not find VQuestManager. "
                 "Chest opened flag will not be persisted  -  chest will re-grant on next visit."),
            *GetName());
        // Fall through  -  still grant the items so the player isn't blocked.
    }

    // ── Step 1: Grant all items in the loot table ─────────────────────────
    // We collect the entries we actually granted so Blueprint can display them
    // in the "You received X" popup via OnChestOpened.
    TArray<FVChestLootEntry> GrantedItems;

    for (const FVChestLootEntry& Entry : LootTable)
    {
        // Skip empty or invalid entries the designer may have left as placeholders.
        if (Entry.ItemID == NAME_None)
        {
            continue;
        }

        if (Entry.Count <= 0)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVChestInteractable [%s]: LootTable entry '%s' has Count <= 0. Skipping."),
                *GetName(), *Entry.ItemID.ToString());
            continue;
        }

        // AddItem by ItemID  -  VInventoryComponent handles the DataTable lookup internally.
        // Valdruun inventories have no hard cap, so this always succeeds.
        Inventory->AddItem(Entry.ItemID, Entry.Count);
        GrantedItems.Add(Entry);
    }

    // ── Step 2: Mark the chest as permanently opened ─────────────────────
    // Value 1 = opened. Any non-zero value is treated as "opened" by IsOpened().
    if (QuestMgr)
    {
        QuestMgr->SetFlag(ChestFlagID, 1);
    }

    UE_LOG(LogTemp, Log,
        TEXT("AVChestInteractable [%s]: Opened. Granted %d item types. ChestFlagID='%s'."),
        *GetName(), GrantedItems.Num(), *ChestFlagID.ToString());

    // ── Step 3: Notify Blueprint ──────────────────────────────────────────
    // Blueprint plays the chest-open animation and a "You received:" popup.
    // GrantedItems lets the popup list exactly what was awarded.
    OnChestOpened(GrantedItems);
}

FText AVChestInteractable::GetInteractPromptText_Implementation() const
{
    // Show "Empty" if already opened so the player knows at a glance.
    // CanInteract_Implementation returns false when opened, so this text
    // is normally never shown  -  but it's here for edge cases.
    return IsOpened()
        ? FText::FromString(TEXT("Empty"))
        : FText::FromString(TEXT("Open"));
}

bool AVChestInteractable::CanInteract_Implementation(AVValdruunPlayerController* Interactor) const
{
    // Hide the interact prompt entirely once the chest has been opened.
    // The player shouldn't see "Open" on an empty chest.
    return !IsOpened();
}


// =============================================================================
// QUERY
// =============================================================================

bool AVChestInteractable::IsOpened() const
{
    if (ChestFlagID == NAME_None)
    {
        // No flag ID means the chest has never been set up. Treat as unopened
        // so the designer can still interact with it and see the error log.
        return false;
    }

    if (UGameInstance* GI = GetGameInstance())
    {
        if (const UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>())
        {
            // GetFlag returns 0 if the flag has never been set.
            // Any non-zero value means the chest was opened in a previous session.
            return QuestMgr->GetFlag(ChestFlagID) != 0;
        }
    }

    // VQuestManager not found  -  assume not opened (fail open rather than locking the chest).
    return false;
}
