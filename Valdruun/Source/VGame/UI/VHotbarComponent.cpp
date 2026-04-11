#include "UI/VHotbarComponent.h"

#include "Characters/VBaseCharacter.h"
#include "Combat/VItemCombatUse.h"
#include "Items/VEquipmentComponent.h"
#include "Items/VInventoryComponent.h"
#include "Save/VValdruunSaveGame.h"
#include "Save/VSaveManager.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"

// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────

UVHotbarComponent::UVHotbarComponent()
{
    // Tick is never needed — all updates are event-driven.
    PrimaryComponentTick.bCanEverTick = false;

    // Initialise 8 slots with default Empty entries.
    Slots.SetNum(ValdruunConstants::HotbarSlotCount);
    for (int32 i = 0; i < ValdruunConstants::HotbarSlotCount; ++i)
    {
        Slots[i].SlotIndex = i;
        Slots[i].SlotType  = EVHotbarSlotType::Empty;
        Slots[i].SlotID    = NAME_None;
    }

    // Weapon slots are always the Weapon type — the player cannot re-assign them.
    Slots[ValdruunConstants::HotbarWeaponSlot1Index].SlotType = EVHotbarSlotType::Weapon;
    Slots[ValdruunConstants::HotbarWeaponSlot1Index].SlotID   = FName("PrimaryWeapon");

    Slots[ValdruunConstants::HotbarWeaponSlot2Index].SlotType = EVHotbarSlotType::Weapon;
    Slots[ValdruunConstants::HotbarWeaponSlot2Index].SlotID   = FName("SecondaryWeapon");
}

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache the owner character.  VHotbarComponent only attaches to AVProtagonist,
    // but we cache as AVBaseCharacter so we can read Level and find sub-components
    // without pulling in AVProtagonist.h everywhere.
    OwnerCharacter = Cast<AVBaseCharacter>(GetOwner());
    if (!OwnerCharacter)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VHotbarComponent: owner is null or not an AVBaseCharacter in BeginPlay. "
                 "Attach this component to AVProtagonist only."));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Slot Assignment
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarComponent::AssignSkill(int32 SlotIndex, FName SkillID)
{
    // Only skill slots 0–3 accept skill assignments.
    if (SlotIndex < ValdruunConstants::HotbarSkillSlotStart ||
        SlotIndex >= ValdruunConstants::HotbarItemSlotStart)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: AssignSkill — SlotIndex %d is not a skill slot [%d, %d]."),
            SlotIndex, ValdruunConstants::HotbarSkillSlotStart,
            ValdruunConstants::HotbarItemSlotStart - 1);
        return;
    }

    Slots[SlotIndex].SlotType = EVHotbarSlotType::Skill;
    Slots[SlotIndex].SlotID   = SkillID;

    PersistHotbarNow();
    OnHotbarSlotChanged.Broadcast(SlotIndex);
}

void UVHotbarComponent::AssignItem(int32 SlotIndex, FName ItemID)
{
    // Only item slots 4–5 accept item assignments.
    if (SlotIndex < ValdruunConstants::HotbarItemSlotStart ||
        SlotIndex >= ValdruunConstants::HotbarWeaponSlot1Index)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: AssignItem — SlotIndex %d is not an item slot [%d, %d]."),
            SlotIndex, ValdruunConstants::HotbarItemSlotStart,
            ValdruunConstants::HotbarWeaponSlot1Index - 1);
        return;
    }

    Slots[SlotIndex].SlotType = EVHotbarSlotType::Item;
    Slots[SlotIndex].SlotID   = ItemID;

    PersistHotbarNow();
    OnHotbarSlotChanged.Broadcast(SlotIndex);
}

void UVHotbarComponent::ClearSlot(int32 SlotIndex)
{
    // Weapon slots 6–7 cannot be cleared — they always mirror the equipped weapon.
    if (SlotIndex < 0 ||
        SlotIndex >= ValdruunConstants::HotbarWeaponSlot1Index)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: ClearSlot — SlotIndex %d out of clearable range [0, %d]. "
                 "Weapon slots 6–7 cannot be cleared."),
            SlotIndex, ValdruunConstants::HotbarWeaponSlot1Index - 1);
        return;
    }

    Slots[SlotIndex].SlotType = EVHotbarSlotType::Empty;
    Slots[SlotIndex].SlotID   = NAME_None;

    PersistHotbarNow();
    OnHotbarSlotChanged.Broadcast(SlotIndex);
}

// ─────────────────────────────────────────────────────────────────────────────
// Slot Use
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarComponent::UseSlot(int32 SlotIndex)
{
    // Range guard.
    if (SlotIndex < 0 || SlotIndex >= ValdruunConstants::HotbarSlotCount)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: UseSlot — SlotIndex %d out of range [0, %d]."),
            SlotIndex, ValdruunConstants::HotbarSlotCount - 1);
        return;
    }

    // Lock guard.
    if (IsSlotLocked(SlotIndex))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: UseSlot — Slot %d is locked (SecondWeaponSlotLevel not reached)."),
            SlotIndex);
        return;
    }

    const FVHotbarSlot& Slot = Slots[SlotIndex];

    switch (Slot.SlotType)
    {
    case EVHotbarSlotType::Empty:
        // Silent no-op — empty slots are legitimately triggered (e.g. by D-pad
        // when the player hasn't assigned anything yet).
        return;

    case EVHotbarSlotType::Skill:
        // Skill routing is handled by the battle manager Blueprint.
        // VHotbarComponent only signals that a slot was used; the Blueprint
        // reads the SlotID from GetSlot() and routes the skill selection.
        OnHotbarSlotUsed.Broadcast(SlotIndex);
        break;

    case EVHotbarSlotType::Item:
    {
        if (!OwnerCharacter)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VHotbarComponent: UseSlot(Item) — OwnerCharacter is null."));
            return;
        }

        if (bIsInCombatTurn)
        {
            // In combat: route through UVItemCombatUse.
            // VItemCombatUse is a UObject created and owned by the battle manager Blueprint.
            // Find it as a component on the owner (Blueprint may attach it there).
            UVItemCombatUse* CombatUse =
                OwnerCharacter->FindComponentByClass<UVItemCombatUse>();

            if (!CombatUse)
            {
                // Battle manager hasn't attached VItemCombatUse as a component.
                // Fall through: broadcast delegate so Blueprint can handle it.
                UE_LOG(LogTemp, VeryVerbose,
                    TEXT("VHotbarComponent: UseSlot(Item in combat) — UVItemCombatUse not found "
                         "as component; broadcasting OnHotbarSlotUsed for Blueprint routing."));
            }
            // Regardless, broadcast so Blueprint can respond.
            OnHotbarSlotUsed.Broadcast(SlotIndex);
        }
        else
        {
            // In exploration: consume the item directly from inventory.
            UVInventoryComponent* Inventory =
                OwnerCharacter->FindComponentByClass<UVInventoryComponent>();

            if (!Inventory)
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("VHotbarComponent: UseSlot(Item) — VInventoryComponent not found on owner."));
                return;
            }

            Inventory->ConsumeItem(Slot.SlotID, 1);
            OnHotbarSlotUsed.Broadcast(SlotIndex);
        }
        break;
    }

    case EVHotbarSlotType::Weapon:
    {
        // Block weapon swaps during the protagonist's active combat turn.
        if (bIsInCombatTurn)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VHotbarComponent: UseSlot — Cannot swap weapon mid-combat turn. "
                     "Weapon swaps are only allowed outside your turn."));
            return;
        }

        if (!OwnerCharacter)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VHotbarComponent: UseSlot(Weapon) — OwnerCharacter is null."));
            return;
        }

        UVEquipmentComponent* Equipment =
            OwnerCharacter->FindComponentByClass<UVEquipmentComponent>();

        if (!Equipment)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VHotbarComponent: UseSlot(Weapon) — VEquipmentComponent not found on owner."));
            return;
        }

        // Broadcast — Blueprint handles the actual equipment swap using
        // the SlotID ("PrimaryWeapon" / "SecondaryWeapon") to determine
        // which equipped item to swap to and triggers VWeaponSwapWidget.
        OnHotbarSlotUsed.Broadcast(SlotIndex);
        break;
    }

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: UseSlot — Unhandled SlotType for slot %d."), SlotIndex);
        break;
    }
}

void UVHotbarComponent::SetCombatTurnActive(bool bActive)
{
    bIsInCombatTurn = bActive;
}

// ─────────────────────────────────────────────────────────────────────────────
// Slot Queries
// ─────────────────────────────────────────────────────────────────────────────

const FVHotbarSlot& UVHotbarComponent::GetSlot(int32 SlotIndex) const
{
    // Return a dummy empty slot rather than crashing if out of range.
    if (!Slots.IsValidIndex(SlotIndex))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: GetSlot — SlotIndex %d out of range. Returning slot 0."),
            SlotIndex);
        return Slots[0];
    }
    return Slots[SlotIndex];
}

bool UVHotbarComponent::IsSlotLocked(int32 SlotIndex) const
{
    // Only the secondary weapon slot has a level gate.
    if (SlotIndex != ValdruunConstants::HotbarWeaponSlot2Index)
    {
        return false;
    }

    if (!OwnerCharacter)
    {
        // Cannot determine level — treat as locked to be safe.
        return true;
    }

    return OwnerCharacter->BaseStats.Level < ValdruunConstants::SecondWeaponSlotLevel;
}

// ─────────────────────────────────────────────────────────────────────────────
// Save / Load
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarComponent::SaveToSaveGame(UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: SaveToSaveGame — SaveGame is null. Skipping."));
        return;
    }

    // Build the persistent array from the runtime Slots.
    SaveGame->HotbarData.HotbarSlots.Empty();
    SaveGame->HotbarData.HotbarSlots.Reserve(ValdruunConstants::HotbarSlotCount);

    for (const FVHotbarSlot& RuntimeSlot : Slots)
    {
        FVHotbarSlotData SaveSlot;
        SaveSlot.SlotType = RuntimeSlot.SlotType;
        SaveSlot.SlotID   = RuntimeSlot.SlotID;
        SaveGame->HotbarData.HotbarSlots.Add(SaveSlot);
    }
}

void UVHotbarComponent::LoadFromSaveGame(UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: LoadFromSaveGame — SaveGame is null. Skipping."));
        return;
    }

    const TArray<FVHotbarSlotData>& Saved = SaveGame->HotbarData.HotbarSlots;

    for (int32 i = 0; i < ValdruunConstants::HotbarSlotCount; ++i)
    {
        // IsValidIndex guard — handles truncated saves (e.g. 0 or 3 entries).
        if (Saved.IsValidIndex(i))
        {
            Slots[i].SlotType = Saved[i].SlotType;
            Slots[i].SlotID   = Saved[i].SlotID;
        }
        else
        {
            // Slot was not in the saved data — leave as Empty.
            Slots[i].SlotType = EVHotbarSlotType::Empty;
            Slots[i].SlotID   = NAME_None;
        }

        // Notify listeners so the HUD refreshes even for unchanged slots.
        OnHotbarSlotChanged.Broadcast(i);
    }

    // Re-assert weapon slot types — they must never drift to Empty.
    Slots[ValdruunConstants::HotbarWeaponSlot1Index].SlotType = EVHotbarSlotType::Weapon;
    Slots[ValdruunConstants::HotbarWeaponSlot1Index].SlotID   = FName("PrimaryWeapon");
    Slots[ValdruunConstants::HotbarWeaponSlot2Index].SlotType = EVHotbarSlotType::Weapon;
    Slots[ValdruunConstants::HotbarWeaponSlot2Index].SlotID   = FName("SecondaryWeapon");
}

// ─────────────────────────────────────────────────────────────────────────────
// Private — Persist
// ─────────────────────────────────────────────────────────────────────────────

void UVHotbarComponent::PersistHotbarNow()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("VHotbarComponent: PersistHotbarNow — no World context (editor?). Skipping."));
        return;
    }

    // Load the Settings slot, update HotbarData, write it back.
    // This preserves all other fields (accessibility settings, first-boot flags, etc.)
    // since we load the full save object before modifying only HotbarData.
    UVValdruunSaveGame* SaveObj = Cast<UVValdruunSaveGame>(
        UGameplayStatics::LoadGameFromSlot(
            VSaveSlots::Settings, 0));

    if (!SaveObj)
    {
        // Settings slot doesn't exist yet — create a fresh one.
        SaveObj = Cast<UVValdruunSaveGame>(
            UGameplayStatics::CreateSaveGameObject(UVValdruunSaveGame::StaticClass()));
    }

    if (!SaveObj)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: PersistHotbarNow — failed to create/load Settings save. "
                 "Hotbar changes will not persist to disk."));
        return;
    }

    // Write current slot state into the save object.
    SaveToSaveGame(SaveObj);

    // Write to disk.
    const bool bSuccess = UGameplayStatics::SaveGameToSlot(SaveObj, VSaveSlots::Settings, 0);
    if (!bSuccess)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHotbarComponent: PersistHotbarNow — UGameplayStatics::SaveGameToSlot failed "
                 "for slot '%s'."), *FString(VSaveSlots::Settings));
    }
}
