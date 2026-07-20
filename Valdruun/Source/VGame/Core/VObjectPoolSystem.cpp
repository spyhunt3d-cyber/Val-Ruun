#include "VObjectPoolSystem.h"
#include "VGameConstants.h"
#include "Engine/World.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVObjectPoolSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Pools are populated in PreWarmNamedPools() once a UWorld is available.
    // Initialize() only resets maps so Deinitialize() does not touch stale data.
    AvailablePools.Reset();
    TotalAllocatedCounts.Reset();
}

void UVObjectPoolSystem::Deinitialize()
{
    // Destroy all pooled actors. In-use actors (retrieved via GetFromPool and
    // not yet returned) are world actors and will be garbage-collected normally.
    for (auto& Pair : AvailablePools)
    {
        for (AActor* Actor : Pair.Value)
        {
            if (IsValid(Actor))
            {
                Actor->Destroy();
            }
        }
    }

    AvailablePools.Reset();
    TotalAllocatedCounts.Reset();

    Super::Deinitialize();
}


// =============================================================================
// PRE-WARMING
// =============================================================================

void UVObjectPoolSystem::PreWarmNamedPools()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Warning, TEXT("VObjectPoolSystem::PreWarmNamedPools — "
            "called without a valid UWorld. Pool pre-warm skipped."));
        return;
    }

    // Pre-warm each named pool to its design-target depth.
    // If a class slot is null (not assigned in the Blueprint subclass),
    // the PreWarmPool() call logs a warning and skips that pool gracefully.
    PreWarmPool(DamageNumberActorClass,    ValdruunConstants::ObjectPoolDamageNumberCount);
    PreWarmPool(LootPickupActorClass,      ValdruunConstants::ObjectPoolLootPickupCount);
    PreWarmPool(ParticleEffectActorClass,  ValdruunConstants::ObjectPoolParticleEffectCount);
}

void UVObjectPoolSystem::PreWarmPool(TSubclassOf<AActor> ActorClass, int32 Count)
{
    if (!ActorClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("VObjectPoolSystem::PreWarmPool — "
            "ActorClass is null. Assign the class in the Blueprint subclass defaults."));
        return;
    }

    // Calculate how many more actors are needed to reach the target depth.
    // Existing actors (from a previous PreWarmPool call or GetFromPool overflow)
    // are counted so we never over-allocate.
    const int32 CurrentTotal = TotalAllocatedCounts.FindRef(ActorClass.Get());
    const int32 SpawnCount   = FMath::Max(0, Count - CurrentTotal);

    for (int32 i = 0; i < SpawnCount; ++i)
    {
        // SpawnPoolActor spawns, parks, and immediately adds to AvailablePools.
        AActor* NewActor = SpawnPoolActor(ActorClass);
        if (!NewActor)
        {
            UE_LOG(LogTemp, Warning, TEXT("VObjectPoolSystem::PreWarmPool — "
                "SpawnActor failed for class '%s' at index %d. Pool depth may be lower than requested."),
                *ActorClass->GetName(), i);
            break;
        }
    }
}


// =============================================================================
// POOL ACCESS
// =============================================================================

AActor* UVObjectPoolSystem::GetFromPool(TSubclassOf<AActor> ActorClass)
{
    if (!ActorClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("VObjectPoolSystem::GetFromPool — ActorClass is null."));
        return nullptr;
    }

    TArray<AActor*>* Pool = AvailablePools.Find(ActorClass.Get());

    // If a parked actor exists, pop it off the stack (last element — O(1)).
    if (Pool && Pool->Num() > 0)
    {
        AActor* Actor = Pool->Pop(EAllowShrinking::No);

        // Un-park: show the actor and re-enable collision so callers can configure it.
        Actor->SetActorHiddenInGame(false);
        Actor->SetActorEnableCollision(true);

        return Actor;
    }

    // Pool is empty — spawn a new actor as an overflow fallback.
    // This causes a frame hitch but prevents a crash. Log it so designers can
    // tune pool depths in VGameConstants if overflows happen frequently.
    UE_LOG(LogTemp, Log, TEXT("VObjectPoolSystem::GetFromPool — pool empty for '%s'. "
        "Spawning a new actor (runtime fallback). Consider increasing pool depth."),
        *ActorClass->GetName());

    return SpawnPoolActor(ActorClass);
    // Note: SpawnPoolActor adds the actor to AvailablePools then immediately
    // pops it back out — instead, just spawn and return without parking.
    // We do this inline for clarity.
    // (SpawnPoolActor always parks — after this call the actor is in the pool.
    //  Pop it out now.)
    if (Pool && Pool->Num() > 0)
    {
        AActor* Actor = Pool->Pop(EAllowShrinking::No);
        Actor->SetActorHiddenInGame(false);
        Actor->SetActorEnableCollision(true);
        return Actor;
    }

    return nullptr;
}

void UVObjectPoolSystem::ReturnToPool(AActor* Actor)
{
    if (!IsValid(Actor))
    {
        // Actor may have been destroyed elsewhere (e.g. level transition). Silently skip.
        return;
    }

    // Park the actor so it does not interfere with the game world.
    ParkActor(Actor);

    // Add it to the available pool for its class.
    UClass* ActorClass = Actor->GetClass();
    AvailablePools.FindOrAdd(ActorClass).Add(Actor);
}


// =============================================================================
// DEBUG QUERIES
// =============================================================================

int32 UVObjectPoolSystem::GetPoolAvailableCount(TSubclassOf<AActor> ActorClass) const
{
    if (!ActorClass)
    {
        return 0;
    }

    const TArray<AActor*>* Pool = AvailablePools.Find(ActorClass.Get());
    return Pool ? Pool->Num() : 0;
}

int32 UVObjectPoolSystem::GetPoolTotalCount(TSubclassOf<AActor> ActorClass) const
{
    if (!ActorClass)
    {
        return 0;
    }

    return TotalAllocatedCounts.FindRef(ActorClass.Get());
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

AActor* UVObjectPoolSystem::SpawnPoolActor(TSubclassOf<AActor> ActorClass)
{
    UWorld* World = GetWorld();
    if (!World || !ActorClass)
    {
        return nullptr;
    }

    // Spawn at the park location so the actor is never briefly visible at origin.
    FVector ParkLocation(0.0f, 0.0f, ValdruunConstants::ObjectPoolParkOffsetZ);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AActor* Actor = World->SpawnActor<AActor>(ActorClass, ParkLocation, FRotator::ZeroRotator, Params);
    if (!Actor)
    {
        return nullptr;
    }

    // Immediately park so it is ready for GetFromPool() to un-park.
    ParkActor(Actor);

    // Track total allocation count for debug queries.
    int32& TotalCount = TotalAllocatedCounts.FindOrAdd(ActorClass.Get());
    ++TotalCount;

    // Add to the available pool.
    AvailablePools.FindOrAdd(ActorClass.Get()).Add(Actor);

    return Actor;
}

void UVObjectPoolSystem::ParkActor(AActor* Actor)
{
    if (!IsValid(Actor))
    {
        return;
    }

    // Hide the actor so it does not render.
    Actor->SetActorHiddenInGame(true);

    // Disable all collision so parked actors do not interfere with traces or overlaps.
    Actor->SetActorEnableCollision(false);

    // Move to the park depth — keep XY at zero so all parked actors cluster
    // in a predictable location (useful for debugging).
    FVector ParkLocation(0.0f, 0.0f, ValdruunConstants::ObjectPoolParkOffsetZ);
    Actor->SetActorLocation(ParkLocation);
}
