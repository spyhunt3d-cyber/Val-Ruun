#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"
#include "VHotbarSaveData.generated.h"

/**
 * FVHotbarSlotData
 *
 * Serialisable data for a single hotbar slot.
 * Stored as an 8-entry TArray inside FVHotbarSaveData.
 *
 * SlotType — what category is in this slot (Empty / Skill / Item / Weapon).
 * SlotID   — FName key of the assigned skill node, item asset, or weapon.
 *            NAME_None when slot is empty.
 *
 * Phase 71 — Hotbar & Control Layout
 */
USTRUCT(BlueprintType)
struct FVHotbarSlotData
{
    GENERATED_BODY()

    /** Type of content assigned to this slot. */
    UPROPERTY(BlueprintReadWrite, Category = "Hotbar")
    EVHotbarSlotType SlotType = EVHotbarSlotType::Empty;

    /** ID of the assigned skill, item, or weapon asset. NAME_None if empty. */
    UPROPERTY(BlueprintReadWrite, Category = "Hotbar")
    FName SlotID = NAME_None;
};

/**
 * FVHotbarSaveData
 *
 * Full 8-slot hotbar persistence payload.
 * Stored as a UPROPERTY field on UVValdruunSaveGame and saved to
 * VSaveSlots::Settings ("SaveSlot_Settings") alongside first-boot flags.
 *
 * Slot layout:
 *   [0–3] Skill shortcuts — assigned by player
 *   [4–5] Item shortcuts  — assigned by player
 *   [6]   Primary weapon  — always EVHotbarSlotType::Weapon
 *   [7]   Secondary weapon — always EVHotbarSlotType::Weapon; locked until Level 5
 *
 * Phase 71 — Hotbar & Control Layout
 */
USTRUCT(BlueprintType)
struct FVHotbarSaveData
{
    GENERATED_BODY()

    /**
     * Ordered array of 8 slot entries.
     * VHotbarComponent::SaveToSaveGame fills this; LoadFromSaveGame reads it.
     * IsValidIndex guards are applied on load to handle truncated saves.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Hotbar")
    TArray<FVHotbarSlotData> HotbarSlots;
};
