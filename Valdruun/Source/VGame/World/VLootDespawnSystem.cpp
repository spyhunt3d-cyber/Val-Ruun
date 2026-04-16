#include "World/VLootDespawnSystem.h"
#include "Items/VLootPickupActor.h"
#include "Items/VItemData.h"       // EVItemType::KeyItem
#include "Data/VDataRegistry.h"    // GetItem() for type lookup
#include "Core/VGameEventDispatcher.h"
#include "VGameConstants.h"

using namespace ValdruunConstants;

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVLootDespawnSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    CachedEventDispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (CachedEventDispatcher)
    {
        // When the player transitions zones, all outstanding loot is cleared.
        CachedEventDispatcher->OnZoneTransitioned.AddDynamic(
            this, &UVLootDespawnSystem::HandleZoneTransitioned);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VLootDespawnSystem::Initialize — VGameEventDispatcher not found. "
                 "Zone-exit loot clearing will not fire."));
    }
}

void UVLootDespawnSystem::Deinitialize()
{
    if (CachedEventDispatcher)
    {
        CachedEventDispatcher->OnZoneTransitioned.RemoveDynamic(
            this, &UVLootDespawnSystem::HandleZoneTransitioned);
    }

    // TIMER_SAFETY_PATTERN: clear every active despawn timer before the subsystem
    // is destroyed. Without this, pending lambda callbacks could fire after the
    // GameInstance has begun shutting down.
    if (UWorld* World = GetGameInstance()->GetWorld())
    {
        for (auto& Pair : DespawnTimers)
        {
            World->GetTimerManager().ClearTimer(Pair.Value);
        }
    }
    DespawnTimers.Empty();
    CachedEventDispatcher = nullptr;
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVLootDespawnSystem::RegisterPickup(AVLootPickupActor* Pickup)
{
    if (!Pickup)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VLootDespawnSystem::RegisterPickup — null pickup actor passed. Skipping."));
        return;
    }

    // Key items must never disappear from the world — skip them entirely.
    if (IsKeyItemPickup(Pickup))
    {
        return;
    }

    BeginDespawnTimer(Pickup);
}

void UVLootDespawnSystem::NotifyPickupCollected(AVLootPickupActor* Pickup)
{
    if (!Pickup)
    {
        return;
    }

    // Find and clear the timer for this pickup.
    TWeakObjectPtr<AVLootPickupActor> WeakPickup = Pickup;
    if (FTimerHandle* Handle = DespawnTimers.Find(WeakPickup))
    {
        if (UWorld* World = GetGameInstance()->GetWorld())
        {
            World->GetTimerManager().ClearTimer(*Handle);
        }
        DespawnTimers.Remove(WeakPickup);
    }

    // Broadcast so any effect system knows this pickup is gone (collected, not despawned).
    OnLootDespawned.Broadcast(Pickup, EVLootDespawnReason::Collected);
}

bool UVLootDespawnSystem::IsKeyItemPickup(AVLootPickupActor* Pickup) const
{
    if (!Pickup)
    {
        return false;
    }

    // Look up each item in the loot result — if any item is a key item, protect the pickup.
    UVDataRegistry* Registry = GetGameInstance()->GetSubsystem<UVDataRegistry>();
    if (!Registry)
    {
        // Cannot determine type without the registry — assume safe to despawn.
        return false;
    }

    const FVLootResult& Result = Pickup->GetLootResult();
    for (const auto& Pair : Result.DroppedItems)
    {
        const UVItemData* ItemData = Registry->GetItem(Pair.Key);
        if (ItemData && ItemData->ItemType == EVItemType::KeyItem)
        {
            return true;
        }
    }

    return false;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL
// ─────────────────────────────────────────────────────────────────────────────

void UVLootDespawnSystem::HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID)
{
    // When the player zones out, all tracked pickups from the previous area are stale.
    // Clear them in order (broadcast first, then clear timers).
    TArray<TWeakObjectPtr<AVLootPickupActor>> ToRemove;
    ToRemove.Reserve(DespawnTimers.Num());

    if (UWorld* World = GetGameInstance()->GetWorld())
    {
        for (auto& Pair : DespawnTimers)
        {
            World->GetTimerManager().ClearTimer(Pair.Value);

            if (Pair.Key.IsValid())
            {
                OnLootDespawned.Broadcast(Pair.Key.Get(), EVLootDespawnReason::ZoneExited);
                // Destroy the actor — zone is changing so it will never be seen again.
                Pair.Key.Get()->Destroy();
            }

            ToRemove.Add(Pair.Key);
        }
    }

    for (const TWeakObjectPtr<AVLootPickupActor>& Key : ToRemove)
    {
        DespawnTimers.Remove(Key);
    }
}

void UVLootDespawnSystem::BeginDespawnTimer(AVLootPickupActor* Pickup)
{
    const float DespawnTime = ResolveDespawnTime(Pickup);
    TWeakObjectPtr<AVLootPickupActor> WeakPickup = Pickup;

    FTimerHandle Handle;
    if (UWorld* World = GetGameInstance()->GetWorld())
    {
        // Lambda captures TWeakObjectPtr — if the actor is GC'd before the timer fires,
        // ExecuteDespawn checks IsValid() and bails safely. NEVER use raw pointer here.
        World->GetTimerManager().SetTimer(
            Handle,
            [this, WeakPickup]()
            {
                ExecuteDespawn(WeakPickup);
            },
            DespawnTime,
            /*bLoop=*/false);
    }

    DespawnTimers.Add(WeakPickup, Handle);
}

void UVLootDespawnSystem::ExecuteDespawn(TWeakObjectPtr<AVLootPickupActor> WeakPickup)
{
    if (!WeakPickup.IsValid())
    {
        // Actor was already destroyed (collected or level unloaded) — just remove the map entry.
        DespawnTimers.Remove(WeakPickup);
        return;
    }

    AVLootPickupActor* Pickup = WeakPickup.Get();

    // Remove from tracking map first so no re-entrant despawn can fire.
    DespawnTimers.Remove(WeakPickup);

    // Broadcast so Blueprint plays the 0.5 s fade-out animation.
    OnLootDespawned.Broadcast(Pickup, EVLootDespawnReason::TimerExpired);

    // Blueprint handles the visual fade before calling Destroy() after LootDespawnFadeSeconds.
    // If Blueprint does not call Destroy(), the actor will remain in the world visually
    // but the timer is already cancelled — no double-despawn can occur.
}

float UVLootDespawnSystem::ResolveDespawnTime(AVLootPickupActor* Pickup) const
{
    if (!Pickup)
    {
        return LootDespawnTimeDefault;
    }

    const FVLootResult& Result = Pickup->GetLootResult();

    // Gold-only drops (no item drops) get a shorter window — gold piles are less
    // interesting to re-visit than item drops.
    if (Result.DroppedItems.IsEmpty() && Result.GoldDropped > 0)
    {
        return LootDespawnTimeGold;
    }

    return LootDespawnTimeDefault;
}
