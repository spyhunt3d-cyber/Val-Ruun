#include "VSoftLockManager.h"

#include "Items/VLootManager.h"
#include "Economy/VCurrencyManager.h"
#include "World/VZoneManager.h"
#include "World/VZoneData.h"
#include "VGameConstants.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVSoftLockManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // --- Cache subsystem references ---
    // All three are UGameInstanceSubsystems registered before this one.
    UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        UE_LOG(LogTemp, Error,
               TEXT("VSoftLockManager: No GameInstance available during Initialize. Gold floor will not be enforced."));
        return;
    }

    CachedLootManager     = GI->GetSubsystem<UVLootManager>();
    CachedCurrencyManager = GI->GetSubsystem<UVCurrencyManager>();
    CachedZoneManager     = GI->GetSubsystem<UVZoneManager>();

    // --- Bind to VLootManager::OnLootGranted ---
    // This fires once per enemy defeat, after loot has already been added to
    // the player's inventory and gold wallet. We check post-drop gold here.
    if (IsValid(CachedLootManager))
    {
        CachedLootManager->OnLootGranted.AddDynamic(this, &UVSoftLockManager::HandleLootGranted);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VSoftLockManager: VLootManager not found. Gold floor will not be enforced."));
    }

    // --- Bind to VZoneManager::OnZoneTransitioned ---
    // We need to know when the player enters or leaves a dungeon zone so the
    // exemption flag stays current without polling every frame.
    if (IsValid(CachedZoneManager))
    {
        CachedZoneManager->OnZoneTransitioned.AddDynamic(this, &UVSoftLockManager::HandleZoneTransitioned);

        // Build the initial dungeon state from whichever zone is active at startup.
        RefreshDungeonState();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VSoftLockManager: VZoneManager not found. Dungeon exemption will default to false."));
    }

    UE_LOG(LogTemp, Log,
           TEXT("VSoftLockManager: Initialized. Gold floor: %d. Zone exemption active: %s."),
           ValdruunConstants::SoftLockGoldFloor,
           bCurrentZoneIsDungeon ? TEXT("YES (dungeon)") : TEXT("NO"));
}

void UVSoftLockManager::Deinitialize()
{
    // Remove all delegate bindings before this subsystem is destroyed.
    // Leaving a bound delegate on a dead object causes a crash.
    if (IsValid(CachedLootManager))
    {
        CachedLootManager->OnLootGranted.RemoveDynamic(this, &UVSoftLockManager::HandleLootGranted);
    }

    if (IsValid(CachedZoneManager))
    {
        CachedZoneManager->OnZoneTransitioned.RemoveDynamic(this, &UVSoftLockManager::HandleZoneTransitioned);
    }

    Super::Deinitialize();
}


// =============================================================================
// QUERIES
// =============================================================================

int32 UVSoftLockManager::GetGoldFloor() const
{
    // Expose the constant through a BlueprintPure function so Blueprint debug
    // tools can display the current floor value without hardcoding it.
    return ValdruunConstants::SoftLockGoldFloor;
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVSoftLockManager::HandleLootGranted(const FVLootResult& Result)
{
    // Dungeon zones are exempt — no inns accessible inside dungeons.
    if (bCurrentZoneIsDungeon)
    {
        return;
    }

    if (!IsValid(CachedCurrencyManager))
    {
        // No currency manager — cannot enforce the floor. Log once to alert the developer.
        UE_LOG(LogTemp, Warning,
               TEXT("VSoftLockManager: VCurrencyManager is null. Cannot enforce gold floor."));
        return;
    }

    // Check current gold AFTER the loot drop was applied.
    // VLootManager already called AddGold(Result.GoldDropped) before broadcasting.
    const int32 CurrentGold = CachedCurrencyManager->GetGold();

    if (CurrentGold < ValdruunConstants::SoftLockGoldFloor)
    {
        // Gold is still below the floor even after the drop. Inject the deficit.
        EnforceGoldFloor(CurrentGold);
    }
}

void UVSoftLockManager::HandleZoneTransitioned(FName PreviousZoneID, FName NewZoneID, UVZoneData* /*NewZoneData*/)
{
    // Refresh the dungeon flag whenever the player moves between zones.
    // This covers both entering dungeons (enable exemption) and
    // returning to the overworld (disable exemption).
    RefreshDungeonState();

    UE_LOG(LogTemp, VeryVerbose,
           TEXT("VSoftLockManager: Zone changed from '%s' to '%s'. Dungeon exemption: %s."),
           *PreviousZoneID.ToString(), *NewZoneID.ToString(),
           bCurrentZoneIsDungeon ? TEXT("YES") : TEXT("NO"));
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVSoftLockManager::RefreshDungeonState()
{
    // Reads the current zone's bIsDungeon flag and caches it.
    // VZoneData::bIsDungeon is true for all dungeon and boss arena zones.
    if (!IsValid(CachedZoneManager))
    {
        bCurrentZoneIsDungeon = false;
        return;
    }

    const UVZoneData* CurrentZone = CachedZoneManager->GetCurrentZoneData();
    if (!IsValid(CurrentZone))
    {
        // No zone loaded yet (pre-game, main menu). Default to non-dungeon.
        bCurrentZoneIsDungeon = false;
        return;
    }

    bCurrentZoneIsDungeon = CurrentZone->bIsDungeon;
}

void UVSoftLockManager::EnforceGoldFloor(int32 CurrentGold)
{
    // Calculate exactly how much gold is needed to reach the floor.
    // Never inject more than necessary — this is not a bonus, it's a safety net.
    const int32 Deficit = ValdruunConstants::SoftLockGoldFloor - CurrentGold;

    if (Deficit <= 0)
    {
        // Sanity check: this should not happen since we checked before calling,
        // but guard against any race condition in the calling code.
        return;
    }

    CachedCurrencyManager->AddGold(Deficit);

    // Log at developer verbosity — this event should be rare in a normal playthrough.
    // If it fires frequently, the game's economy balance needs tuning.
    UE_LOG(LogTemp, Log,
           TEXT("VSoftLockManager: Gold floor enforced. Player had %d gold (floor: %d). Injected %d gold."),
           CurrentGold, ValdruunConstants::SoftLockGoldFloor, Deficit);
}
