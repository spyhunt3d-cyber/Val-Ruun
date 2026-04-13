#include "Items/VEquipmentEnhancementSystem.h"

// WeaponData and ArmorData DataAssets supply the FName key and base stat values.
#include "Items/VWeaponData.h"
#include "Items/VArmorData.h"

// Inventory — to check and consume material items.
#include "Items/VInventoryComponent.h"

// Currency manager — to check and deduct gold.
#include "Economy/VCurrencyManager.h"

// Stat recalculation — triggered after a successful enhancement so the
// character's live stats reflect the new bonus immediately.
#include "Items/VStatRecalculationSystem.h"

// VBaseCharacter — used to find VInventoryComponent on the protagonist.
#include "Characters/VBaseCharacter.h"

// Constants — EnhancementMaxLevel, material costs, stat-per-level values.
#include "VGameConstants.h"

// Standard UE5 engine access.
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogEnhancement, Log, All);

// Material item IDs used for enhancement — must match VAllItemsData.h entries.
// WhetstoneFragment: consumable used to sharpen / strengthen weapons.
// ReinforcementKit:  consumable used to reinforce armor / accessories.
static const FName WhetstoneFragmentID = TEXT("WhetstoneFragment");
static const FName ReinforcementKitID  = TEXT("ReinforcementKit");


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES — ENHANCEMENT LEVEL
// ─────────────────────────────────────────────────────────────────────────────

int32 UVEquipmentEnhancementSystem::GetWeaponEnhancementLevel(UVWeaponData* WeaponData) const
{
    if (!WeaponData)
    {
        return 0;
    }
    return GetLevelForAsset(WeaponData->GetFName());
}

int32 UVEquipmentEnhancementSystem::GetArmorEnhancementLevel(UVArmorData* ArmorData) const
{
    if (!ArmorData)
    {
        return 0;
    }
    return GetLevelForAsset(ArmorData->GetFName());
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES — COST
// ─────────────────────────────────────────────────────────────────────────────

int32 UVEquipmentEnhancementSystem::GetEnhancementMaterialCost(int32 CurrentLevel) const
{
    // Already maxed — no cost because no upgrade is possible.
    if (CurrentLevel >= ValdruunConstants::EnhancementMaxLevel)
    {
        return 0;
    }
    return ValdruunConstants::EnhancementMaterialCostBase
         + (CurrentLevel * ValdruunConstants::EnhancementMaterialCostPerLevel);
}

int32 UVEquipmentEnhancementSystem::GetEnhancementGoldCost(int32 CurrentLevel) const
{
    if (CurrentLevel >= ValdruunConstants::EnhancementMaxLevel)
    {
        return 0;
    }
    return ValdruunConstants::EnhancementGoldFeeBase
         + (CurrentLevel * ValdruunConstants::EnhancementGoldFeePerLevel);
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES — STAT BONUSES
// ─────────────────────────────────────────────────────────────────────────────

float UVEquipmentEnhancementSystem::GetWeaponEnhancementBonus(UVWeaponData* WeaponData) const
{
    const int32 Level = GetWeaponEnhancementLevel(WeaponData);
    if (Level <= 0)
    {
        return 0.0f;
    }
    return static_cast<float>(Level) * ValdruunConstants::EnhancementWeaponATKPerLevel;
}

float UVEquipmentEnhancementSystem::GetArmorDEFEnhancementBonus(UVArmorData* ArmorData) const
{
    const int32 Level = GetArmorEnhancementLevel(ArmorData);
    if (Level <= 0)
    {
        return 0.0f;
    }
    return static_cast<float>(Level) * ValdruunConstants::EnhancementArmorDEFPerLevel;
}

float UVEquipmentEnhancementSystem::GetArmorRESEnhancementBonus(UVArmorData* ArmorData) const
{
    const int32 Level = GetArmorEnhancementLevel(ArmorData);
    if (Level <= 0)
    {
        return 0.0f;
    }
    return static_cast<float>(Level) * ValdruunConstants::EnhancementArmorRESPerLevel;
}


// ─────────────────────────────────────────────────────────────────────────────
// CANENHANCE CHECKS
// ─────────────────────────────────────────────────────────────────────────────

bool UVEquipmentEnhancementSystem::CanEnhanceWeapon(UVWeaponData* WeaponData,
                                                     UObject* WorldContext) const
{
    if (!WeaponData)
    {
        return false;
    }

    const int32 CurrentLevel = GetWeaponEnhancementLevel(WeaponData);

    if (CurrentLevel >= ValdruunConstants::EnhancementMaxLevel)
    {
        return false;
    }

    const int32 MatCost  = GetEnhancementMaterialCost(CurrentLevel);
    const int32 GoldCost = GetEnhancementGoldCost(CurrentLevel);

    return HasSufficientMaterials(WorldContext, WhetstoneFragmentID, MatCost)
        && HasSufficientGold(WorldContext, GoldCost);
}

bool UVEquipmentEnhancementSystem::CanEnhanceArmor(UVArmorData* ArmorData,
                                                    UObject* WorldContext) const
{
    if (!ArmorData)
    {
        return false;
    }

    const int32 CurrentLevel = GetArmorEnhancementLevel(ArmorData);

    if (CurrentLevel >= ValdruunConstants::EnhancementMaxLevel)
    {
        return false;
    }

    const int32 MatCost  = GetEnhancementMaterialCost(CurrentLevel);
    const int32 GoldCost = GetEnhancementGoldCost(CurrentLevel);

    return HasSufficientMaterials(WorldContext, ReinforcementKitID, MatCost)
        && HasSufficientGold(WorldContext, GoldCost);
}


// ─────────────────────────────────────────────────────────────────────────────
// ENHANCEMENT ACTIONS
// ─────────────────────────────────────────────────────────────────────────────

EVEnhancementResult UVEquipmentEnhancementSystem::TryEnhanceWeapon(UVWeaponData* WeaponData,
                                                                     UObject* WorldContext)
{
    // Guard 1: must have a valid weapon asset.
    if (!WeaponData)
    {
        UE_LOG(LogEnhancement, Warning,
            TEXT("UVEquipmentEnhancementSystem::TryEnhanceWeapon: WeaponData is null."));
        return EVEnhancementResult::InsufficientMaterials;
    }

    const FName AssetName    = WeaponData->GetFName();
    const int32 CurrentLevel = GetLevelForAsset(AssetName);

    // Guard 2: cannot enhance beyond max level.
    if (CurrentLevel >= ValdruunConstants::EnhancementMaxLevel)
    {
        return EVEnhancementResult::AlreadyMaxLevel;
    }

    const int32 MatCost  = GetEnhancementMaterialCost(CurrentLevel);
    const int32 GoldCost = GetEnhancementGoldCost(CurrentLevel);

    // Guard 3: sufficient whetstone fragments.
    if (!HasSufficientMaterials(WorldContext, WhetstoneFragmentID, MatCost))
    {
        return EVEnhancementResult::InsufficientMaterials;
    }

    // Guard 4: sufficient gold.
    if (!HasSufficientGold(WorldContext, GoldCost))
    {
        return EVEnhancementResult::InsufficientGold;
    }

    // Step 5: consume the required resources.
    ConsumeResources(WorldContext, WhetstoneFragmentID, MatCost, GoldCost);

    // Step 6: increment the enhancement level.
    const int32 NewLevel = CurrentLevel + 1;
    EnhancementLevels.Add(AssetName, NewLevel);

    UE_LOG(LogEnhancement, Log,
        TEXT("UVEquipmentEnhancementSystem: Weapon '%s' enhanced to +%d "
             "(ATK bonus now +%.1f)."),
        *AssetName.ToString(),
        NewLevel,
        GetWeaponEnhancementBonus(WeaponData));

    // Step 7: notify listeners — VCraftingWidget and VEquipmentWidget update their displays.
    OnEquipmentEnhanced.Broadcast(AssetName, NewLevel);

    // Step 8: trigger stat recalculation via the subsystem so the bonus is immediately live.
    // The subsystem recalculates the protagonist; companions are handled by Blueprint
    // if they also equip this weapon.
    if (UWorld* World = GEngine->GetWorldFromContextObject(WorldContext,
                                                           EGetWorldErrorMode::LogAndReturnNull))
    {
        UGameInstance* GI = World->GetGameInstance();
        if (UVStatRecalculationSystem* RecalcSys = GI
                ? GI->GetSubsystem<UVStatRecalculationSystem>()
                : nullptr)
        {
            // Recalculate the protagonist (the primary enhancement beneficiary).
            APlayerController* PC = World->GetFirstPlayerController();
            if (AVBaseCharacter* Character = PC
                    ? Cast<AVBaseCharacter>(PC->GetPawn())
                    : nullptr)
            {
                RecalcSys->RecalculateAll(Character);
            }
        }
    }

    return EVEnhancementResult::Success;
}

EVEnhancementResult UVEquipmentEnhancementSystem::TryEnhanceArmor(UVArmorData* ArmorData,
                                                                    UObject* WorldContext)
{
    // Guard 1: must have a valid armor asset.
    if (!ArmorData)
    {
        UE_LOG(LogEnhancement, Warning,
            TEXT("UVEquipmentEnhancementSystem::TryEnhanceArmor: ArmorData is null."));
        return EVEnhancementResult::InsufficientMaterials;
    }

    const FName AssetName    = ArmorData->GetFName();
    const int32 CurrentLevel = GetLevelForAsset(AssetName);

    // Guard 2: cannot exceed max level.
    if (CurrentLevel >= ValdruunConstants::EnhancementMaxLevel)
    {
        return EVEnhancementResult::AlreadyMaxLevel;
    }

    const int32 MatCost  = GetEnhancementMaterialCost(CurrentLevel);
    const int32 GoldCost = GetEnhancementGoldCost(CurrentLevel);

    // Guard 3: sufficient reinforcement kits.
    if (!HasSufficientMaterials(WorldContext, ReinforcementKitID, MatCost))
    {
        return EVEnhancementResult::InsufficientMaterials;
    }

    // Guard 4: sufficient gold.
    if (!HasSufficientGold(WorldContext, GoldCost))
    {
        return EVEnhancementResult::InsufficientGold;
    }

    // Step 5: consume resources.
    ConsumeResources(WorldContext, ReinforcementKitID, MatCost, GoldCost);

    // Step 6: increment enhancement level.
    const int32 NewLevel = CurrentLevel + 1;
    EnhancementLevels.Add(AssetName, NewLevel);

    UE_LOG(LogEnhancement, Log,
        TEXT("UVEquipmentEnhancementSystem: Armor '%s' enhanced to +%d "
             "(DEF bonus now +%.1f, RES bonus now +%.1f)."),
        *AssetName.ToString(),
        NewLevel,
        GetArmorDEFEnhancementBonus(ArmorData),
        GetArmorRESEnhancementBonus(ArmorData));

    // Step 7: notify listeners.
    OnEquipmentEnhanced.Broadcast(AssetName, NewLevel);

    // Step 8: trigger stat recalculation for the protagonist.
    if (UWorld* World = GEngine->GetWorldFromContextObject(WorldContext,
                                                           EGetWorldErrorMode::LogAndReturnNull))
    {
        UGameInstance* GI = World->GetGameInstance();
        if (UVStatRecalculationSystem* RecalcSys = GI
                ? GI->GetSubsystem<UVStatRecalculationSystem>()
                : nullptr)
        {
            APlayerController* PC = World->GetFirstPlayerController();
            if (AVBaseCharacter* Character = PC
                    ? Cast<AVBaseCharacter>(PC->GetPawn())
                    : nullptr)
            {
                RecalcSys->RecalculateAll(Character);
            }
        }
    }

    return EVEnhancementResult::Success;
}


// ─────────────────────────────────────────────────────────────────────────────
// SAVE / LOAD
// ─────────────────────────────────────────────────────────────────────────────

void UVEquipmentEnhancementSystem::SaveToSaveData(TMap<FName, int32>& OutLevels) const
{
    // Copy the live enhancement map directly into the save data struct.
    // Only enhanced items (level > 0) are stored — unenhanced items have no entry.
    OutLevels = EnhancementLevels;

    UE_LOG(LogEnhancement, Log,
        TEXT("UVEquipmentEnhancementSystem::SaveToSaveData: "
             "Saved %d enhanced items."),
        OutLevels.Num());
}

void UVEquipmentEnhancementSystem::RestoreFromSaveData(const TMap<FName, int32>& InLevels)
{
    // Replace the live map completely. Stale entries from items the player no longer
    // owns are kept — they become active again if the item re-enters the inventory.
    EnhancementLevels = InLevels;

    UE_LOG(LogEnhancement, Log,
        TEXT("UVEquipmentEnhancementSystem::RestoreFromSaveData: "
             "Restored %d enhanced items."),
        EnhancementLevels.Num());
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

int32 UVEquipmentEnhancementSystem::GetLevelForAsset(FName AssetName) const
{
    if (AssetName == NAME_None)
    {
        return 0;
    }

    const int32* FoundLevel = EnhancementLevels.Find(AssetName);
    return FoundLevel ? *FoundLevel : 0;
}

bool UVEquipmentEnhancementSystem::HasSufficientMaterials(UObject* WorldContext,
                                                           FName MaterialID,
                                                           int32 RequiredCount) const
{
    if (!WorldContext || RequiredCount <= 0)
    {
        return true; // Zero cost always passes.
    }

    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext,
                                                       EGetWorldErrorMode::LogAndReturnNull);
    if (!World)
    {
        return false;
    }

    APlayerController* PC = World->GetFirstPlayerController();
    AVBaseCharacter* Character = PC ? Cast<AVBaseCharacter>(PC->GetPawn()) : nullptr;
    if (!Character)
    {
        return false;
    }

    UVInventoryComponent* Inventory = Character->FindComponentByClass<UVInventoryComponent>();
    if (!Inventory)
    {
        return false;
    }

    // GetItemCount returns 0 for items not in the inventory.
    return Inventory->GetItemCount(MaterialID) >= RequiredCount;
}

bool UVEquipmentEnhancementSystem::HasSufficientGold(UObject* WorldContext,
                                                      int32 GoldRequired) const
{
    if (!WorldContext || GoldRequired <= 0)
    {
        return true;
    }

    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext,
                                                       EGetWorldErrorMode::LogAndReturnNull);
    if (!World)
    {
        return false;
    }

    UGameInstance* GI = World->GetGameInstance();
    UVCurrencyManager* CurrencyMgr = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr;
    if (!CurrencyMgr)
    {
        UE_LOG(LogEnhancement, Warning,
            TEXT("UVEquipmentEnhancementSystem::HasSufficientGold: "
                 "UVCurrencyManager not found."));
        return false;
    }

    return CurrencyMgr->GetGold() >= GoldRequired;
}

void UVEquipmentEnhancementSystem::ConsumeResources(UObject* WorldContext,
                                                     FName MaterialID,
                                                     int32 MaterialCount,
                                                     int32 GoldCost)
{
    if (!WorldContext)
    {
        return;
    }

    UWorld* World = GEngine->GetWorldFromContextObject(WorldContext,
                                                       EGetWorldErrorMode::LogAndReturnNull);
    if (!World)
    {
        return;
    }

    // Consume material items from the protagonist's inventory.
    APlayerController* PC = World->GetFirstPlayerController();
    AVBaseCharacter* Character = PC ? Cast<AVBaseCharacter>(PC->GetPawn()) : nullptr;
    if (Character)
    {
        UVInventoryComponent* Inventory =
            Character->FindComponentByClass<UVInventoryComponent>();
        if (Inventory && MaterialCount > 0)
        {
            Inventory->RemoveItem(MaterialID, MaterialCount);
        }
    }

    // Deduct gold via the currency subsystem.
    UGameInstance* GI = World->GetGameInstance();
    UVCurrencyManager* CurrencyMgr = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr;
    if (CurrencyMgr && GoldCost > 0)
    {
        CurrencyMgr->SpendGold(GoldCost);
    }
}
