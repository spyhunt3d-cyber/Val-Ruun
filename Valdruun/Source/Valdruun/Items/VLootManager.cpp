#include "VLootManager.h"

// Enemy data  -  source of GoldReward and the LootTable asset reference.
#include "AI/VEnemyData.h"

// Player inventory  -  where gold, items, and Unveiled Marks are stored.
#include "Items/VInventoryComponent.h"

// Difficulty  -  controls drop chance bonus and chapter access.
#include "World/VDifficultySubsystem.h"

// Game flow  -  provides current chapter for loot entry gating.
#include "VGameFlowManager.h"

// Pickup actor  -  spawned at the enemy's death position for visual feedback.
#include "Items/VLootPickupActor.h"

// UE5 helpers.
#include "Engine/GameInstance.h"
#include "Engine/World.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVLootManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache frequently-used subsystems so loot rolls don't call GetSubsystem
    // on every enemy defeat.
    UGameInstance* GI = GetGameInstance();
    CachedDifficulty = GI ? GI->GetSubsystem<UVDifficultySubsystem>() : nullptr;
    CachedFlowMgr    = GI ? GI->GetSubsystem<UVGameFlowManager>()    : nullptr;

    if (!CachedDifficulty)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLootManager::Initialize  -  VDifficultySubsystem not found. "
                 "Drop chance bonus for Woven Path difficulty will not apply."));
    }

    if (!CachedFlowMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLootManager::Initialize  -  VGameFlowManager not found. "
                 "Chapter gating on loot entries will not apply (all entries eligible)."));
    }
}

void UVLootManager::Deinitialize()
{
    // Clear battle state so nothing leaks across sessions.
    PendingBattleLoot.Empty();
    CachedDifficulty = nullptr;
    CachedFlowMgr    = nullptr;

    Super::Deinitialize();
}


// =============================================================================
// MAIN LOOT ENTRY POINT
// =============================================================================

void UVLootManager::NotifyEnemyDefeated(UVEnemyData* EnemyData, FVector DeathLocation,
                                         UVInventoryComponent* PlayerInv)
{
    // Validate inputs  -  both are required for any loot to be granted.
    if (!EnemyData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLootManager::NotifyEnemyDefeated  -  EnemyData is null. "
                 "No loot granted."));
        return;
    }

    if (!PlayerInv)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLootManager::NotifyEnemyDefeated  -  PlayerInv is null for enemy '%s'. "
                 "No loot granted."), *EnemyData->EnemyID.ToString());
        return;
    }

    // Build the result struct for this enemy.
    FVLootResult Result;
    Result.EnemyID = EnemyData->EnemyID;

    // Get the enemy's loot table (may be null for basic enemies with no item drops).
    const UVLootTable* LootTable = EnemyData->LootTable;

    // ── Item drops ─────────────────────────────────────────────────────────
    if (LootTable)
    {
        RollLootTable(LootTable, Result);

        // Grant each dropped item to the player's inventory.
        for (const TPair<FName, int32>& Drop : Result.DroppedItems)
        {
            PlayerInv->AddItem(Drop.Key, Drop.Value);
        }
    }

    // ── Gold ───────────────────────────────────────────────────────────────
    // Gold is always granted even without a loot table (base GoldReward).
    Result.GoldDropped = RollGold(EnemyData, LootTable);
    if (Result.GoldDropped > 0)
    {
        PlayerInv->AddGold(Result.GoldDropped);
    }

    // ── Unveiled Marks ─────────────────────────────────────────────────────
    Result.UnveiledMarksDropped = RollUnveiledMarks(LootTable);
    if (Result.UnveiledMarksDropped > 0)
    {
        PlayerInv->AddUnveiledMarks(Result.UnveiledMarksDropped);
    }

    // Log the summary for debugging.
    UE_LOG(LogTemp, Log,
        TEXT("UVLootManager::NotifyEnemyDefeated  -  '%s' dropped: %d item type(s), "
             "%d gold, %d Unveiled Marks."),
        *EnemyData->EnemyID.ToString(),
        Result.DroppedItems.Num(),
        Result.GoldDropped,
        Result.UnveiledMarksDropped);

    // Add to the battle accumulator so the reward screen can show all drops.
    PendingBattleLoot.Add(Result);

    // Spawn a pickup actor at the death position for visual feedback.
    SpawnPickupActor(DeathLocation, Result);

    // Notify listeners  -  VLootResultWidget uses this to append the drop line.
    OnLootGranted.Broadcast(Result);
}


// =============================================================================
// BATTLE LOOT SUMMARY
// =============================================================================

TArray<FVLootResult> UVLootManager::GetBattleLootSummary() const
{
    return PendingBattleLoot;
}

int32 UVLootManager::GetBattleTotalGold() const
{
    int32 Total = 0;
    for (const FVLootResult& Result : PendingBattleLoot)
    {
        Total += Result.GoldDropped;
    }
    return Total;
}

int32 UVLootManager::GetBattleTotalUnveiledMarks() const
{
    int32 Total = 0;
    for (const FVLootResult& Result : PendingBattleLoot)
    {
        Total += Result.UnveiledMarksDropped;
    }
    return Total;
}

void UVLootManager::ClearBattleLoot()
{
    PendingBattleLoot.Empty();

    UE_LOG(LogTemp, Verbose,
        TEXT("UVLootManager::ClearBattleLoot  -  battle loot summary cleared."));
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVLootManager::RollLootTable(const UVLootTable* LootTable, FVLootResult& OutResult) const
{
    // Get current chapter so we can skip loot entries that aren't available yet.
    const int32 CurrentChapter = GetCurrentChapter();

    // Difficulty drop bonus  -  Easy gets +0.10 to all chance drop probabilities.
    const float DropBonus = GetDifficultyDropBonus();

    // ── Guaranteed drops ───────────────────────────────────────────────────
    // These always drop unless chapter gating blocks them.
    for (const FVLootEntry& Entry : LootTable->GuaranteedDrops)
    {
        // Skip if the item requires a later chapter.
        if (Entry.RequiredChapter > CurrentChapter)
        {
            continue;
        }

        // Invalid item ID  -  skip and warn.
        if (Entry.ItemID.IsNone())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVLootManager::RollLootTable  -  guaranteed drop entry has empty ItemID. "
                     "Skipping."));
            continue;
        }

        // Roll a random quantity within the configured range.
        const int32 Quantity = FMath::RandRange(Entry.MinQuantity, Entry.MaxQuantity);

        // Merge into the result map  -  guaranteed drops can be multi-entry.
        int32& CurrentQty = OutResult.DroppedItems.FindOrAdd(Entry.ItemID, 0);
        CurrentQty += Quantity;
    }

    // ── Chance drops ───────────────────────────────────────────────────────
    // Each entry is rolled independently. Multiple entries can succeed.
    for (const FVLootEntry& Entry : LootTable->ChanceDrops)
    {
        // Skip if chapter requirement not met.
        if (Entry.RequiredChapter > CurrentChapter)
        {
            continue;
        }

        // Invalid item ID  -  skip and warn.
        if (Entry.ItemID.IsNone())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVLootManager::RollLootTable  -  chance drop entry has empty ItemID. "
                     "Skipping."));
            continue;
        }

        // Apply difficulty bonus to the raw drop chance, clamped to 1.0.
        const float EffectiveChance = FMath::Min(Entry.DropChance + DropBonus, 1.0f);

        // Roll [0.0, 1.0)  -  success if roll is below the effective chance.
        if (FMath::FRand() < EffectiveChance)
        {
            const int32 Quantity = FMath::RandRange(Entry.MinQuantity, Entry.MaxQuantity);
            int32& CurrentQty = OutResult.DroppedItems.FindOrAdd(Entry.ItemID, 0);
            CurrentQty += Quantity;
        }
    }
}

int32 UVLootManager::RollGold(const UVEnemyData* EnemyData, const UVLootTable* LootTable) const
{
    // Start with the base gold reward from the enemy data asset.
    // This is always granted  -  no table required.
    int32 TotalGold = EnemyData->GoldReward;

    // Add bonus gold from the loot table (elite/boss encounters only).
    if (LootTable && LootTable->BonusGoldMax > 0)
    {
        const int32 BonusMin = LootTable->BonusGoldMin;
        const int32 BonusMax = FMath::Max(LootTable->BonusGoldMax, BonusMin);
        TotalGold += FMath::RandRange(BonusMin, BonusMax);
    }

    // Clamp to ensure we never grant negative gold.
    return FMath::Max(TotalGold, 0);
}

int32 UVLootManager::RollUnveiledMarks(const UVLootTable* LootTable) const
{
    // No table = no marks (base enemy data doesn't carry a marks field).
    if (!LootTable)
    {
        return 0;
    }

    // Chance of 0 means this enemy never drops Marks.
    if (LootTable->UnveiledMarksChance <= 0.0f)
    {
        return 0;
    }

    // Roll the chance.
    if (FMath::FRand() < LootTable->UnveiledMarksChance)
    {
        const int32 Min = LootTable->UnveiledMarksMin;
        const int32 Max = FMath::Max(LootTable->UnveiledMarksMax, Min);
        return FMath::RandRange(Min, Max);
    }

    return 0;
}

float UVLootManager::GetDifficultyDropBonus() const
{
    if (!CachedDifficulty)
    {
        return 0.0f;
    }

    // Only Woven Path (Easy) gets a drop bonus  -  Normal and Hard are unchanged.
    // GDD § 8.1  -  Easy mode increases item drop frequency to reduce frustration.
    return (CachedDifficulty->GetCurrentDifficulty() == EVDifficulty::WovenPath)
        ? 0.10f
        : 0.0f;
}

int32 UVLootManager::GetCurrentChapter() const
{
    if (!CachedFlowMgr)
    {
        // Fail open  -  if we can't get the chapter, allow all entries.
        return 10;
    }

    return CachedFlowMgr->GetCurrentChapter();
}

void UVLootManager::SpawnPickupActor(const FVector& Location, const FVLootResult& Result) const
{
    // If no pickup class is assigned in BP_VLootManager, skip silently.
    if (!LootPickupActorClass)
    {
        return;
    }

    // We need a world context to spawn an actor.
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (!World)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLootManager::SpawnPickupActor  -  no valid World. Cannot spawn pickup."));
        return;
    }

    // Spawn the pickup actor at the death location.
    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    AVLootPickupActor* Pickup = World->SpawnActor<AVLootPickupActor>(
        LootPickupActorClass,
        Location,
        FRotator::ZeroRotator,
        SpawnParams);

    if (Pickup)
    {
        // Initialize the pickup with the loot result so it can set its glow color
        // (gold-heavy drops = brighter orb; Unveiled Marks = guild teal accent).
        Pickup->InitializeFromLootResult(Result);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLootManager::SpawnPickupActor  -  SpawnActor failed at location "
                 "(%.0f, %.0f, %.0f)."),
            Location.X, Location.Y, Location.Z);
    }
}
