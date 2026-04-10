#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VObjectPoolSystem.generated.h"

// Forward declarations — avoids heavy includes in the header.
class AVLootPickupActor;
class UVSpawnManager;


/**
 * UVObjectPoolSystem
 *
 * A UGameInstanceSubsystem that maintains pre-warmed pools of AActor subclasses,
 * removing per-use SpawnActor overhead for frequently created/destroyed objects.
 *
 * WHY OBJECT POOLING?
 * ────────────────────
 * UWorld::SpawnActor() triggers a full component registration, BeginPlay chain,
 * and physics body creation on every call. For objects like damage numbers and
 * loot pickups that live for < 2 seconds and spawn tens of times per battle,
 * this overhead accumulates into visible frame spikes.
 *
 * Pooled actors are never destroyed — they are hidden, disabled, and parked far
 * below the play area. GetFromPool() recycles one, ReturnToPool() parks it again.
 *
 * NAMED POOLS
 * ────────────
 * Four named pools are pre-warmed at level load:
 *   DamageNumberPool  — 20 actors  (VDamageNumberWidget BPs, used by VHUD)
 *   LootPickupPool    — 30 actors  (AVLootPickupActor BPs, used by VLootManager)
 *   ParticleEffectPool — 15 actors (Niagara FX actor BPs, used by skill VFX)
 *   EnemyPool per zone — sized by AVSpawnVolume::MaxActiveEnemies
 *     (populated lazily when AVSpawnVolume registers its enemy class)
 *
 * HOW TO USE
 * ───────────
 * 1. Assign the BP subclass in the Blueprint subclass of VObjectPoolSystem
 *    (or have callers pass the class directly to PreWarmPool at level start).
 * 2. Call GetFromPool(MyActorClass) to retrieve an actor.
 * 3. Reconfigure the actor (SetActorLocation, InitializeFromLootResult, etc.).
 * 4. Call ReturnToPool(MyActor) when done — do NOT call Destroy() on pooled actors.
 *
 * If GetFromPool() finds the pool empty, it spawns a new actor as a fallback.
 * That actor also returns to the pool when ReturnToPool() is called — the pool
 * grows dynamically to absorb burst demand.
 *
 * BLUEPRINT SUBCLASS
 * ───────────────────
 * Create BP_VObjectPoolSystem inheriting this class.
 * Assign DamageNumberActorClass, LootPickupActorClass, ParticleEffectActorClass
 * in its defaults. Call PreWarmNamedPools() from the GameInstance or level Blueprint.
 *
 * GDD reference: § 9 (Performance — Spawn Budget)
 * Phase 56 — Technical Systems
 */
UCLASS()
class VGAME_API UVObjectPoolSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Resets all pool maps. Actual pre-warming happens in PreWarmNamedPools()
     * which must be called after a level has loaded (so UWorld is valid for SpawnActor).
     * Initialize() itself cannot spawn actors — no UWorld exists yet.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Destroys all pooled actors and clears the pool maps.
     * Called when the game instance shuts down or the module is unloaded.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // ACTOR CLASS CONFIGURATION
    // These must be set in the Blueprint subclass defaults before PreWarmNamedPools().
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Blueprint subclass of the damage number actor (wraps VDamageNumberWidget).
     * Assign BP_DamageNumberActor in the Blueprint subclass of this system.
     * Pre-warmed to ValdruunConstants::ObjectPoolDamageNumberCount instances.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pool Config")
    TSubclassOf<AActor> DamageNumberActorClass;

    /**
     * Blueprint subclass of AVLootPickupActor to pool.
     * Pre-warmed to ValdruunConstants::ObjectPoolLootPickupCount instances.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pool Config")
    TSubclassOf<AActor> LootPickupActorClass;

    /**
     * Blueprint subclass of a generic Niagara FX actor to pool.
     * Pre-warmed to ValdruunConstants::ObjectPoolParticleEffectCount instances.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pool Config")
    TSubclassOf<AActor> ParticleEffectActorClass;


    // ─────────────────────────────────────────────────────────────────────
    // PRE-WARMING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Pre-warms the three named pools (DamageNumber, LootPickup, ParticleEffect)
     * using the actor classes set on this object.
     *
     * Must be called AFTER a UWorld is available (e.g. from a level Blueprint
     * BeginPlay or GameMode::BeginPlay). Calling before a world exists is a no-op
     * with a logged warning.
     *
     * Each pre-warmed actor is spawned, hidden, disabled, and parked below the world.
     */
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void PreWarmNamedPools();

    /**
     * Pre-warm any actor class pool to a specific count.
     * Used by AVSpawnVolume to create per-zone enemy pools when the volume registers.
     *
     * If the pool for ActorClass already has >= Count actors, this is a no-op.
     * Excess demand is always satisfied by spawning at runtime — this just reduces
     * the number of runtime spawns.
     *
     * @param ActorClass  The class to pre-warm.
     * @param Count       Minimum pool depth to ensure.
     */
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void PreWarmPool(TSubclassOf<AActor> ActorClass, int32 Count);


    // ─────────────────────────────────────────────────────────────────────
    // POOL ACCESS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Retrieve an actor from the pool. If the pool is empty, a new actor is
     * spawned immediately (fallback — no crash, just a frame hitch).
     *
     * The returned actor is:
     *   - Shown (SetActorHiddenInGame(false))
     *   - Collision enabled
     *   - Still at the park location — caller MUST call SetActorLocation() before use
     *
     * Returns nullptr if ActorClass is null or UWorld is unavailable.
     *
     * @param ActorClass  The class of actor to retrieve.
     * @return            A ready-to-configure actor instance, or nullptr on failure.
     */
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    AActor* GetFromPool(TSubclassOf<AActor> ActorClass);

    /**
     * Return an actor to the pool so it can be reused.
     *
     * The actor is:
     *   - Hidden (SetActorHiddenInGame(true))
     *   - Collision disabled
     *   - Moved to ValdruunConstants::ObjectPoolParkOffsetZ below its current XY
     *
     * Do NOT call Destroy() on a pooled actor — always return it here.
     * Calling ReturnToPool() on an actor that was never from the pool adds it
     * to that class's pool (the pool can absorb burst-spawned actors too).
     *
     * @param Actor  The actor to return. Must not be nullptr.
     */
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void ReturnToPool(AActor* Actor);


    // ─────────────────────────────────────────────────────────────────────
    // DEBUG QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the number of available (parked) actors in the pool for a given class.
     * 0 means the next GetFromPool() will trigger a runtime spawn fallback.
     *
     * @param ActorClass  The class to query.
     * @return            Number of available pool entries.
     */
    UFUNCTION(BlueprintPure, Category = "Object Pool")
    int32 GetPoolAvailableCount(TSubclassOf<AActor> ActorClass) const;

    /**
     * Returns the total number of actors ever created for a given class
     * (both in-pool and currently in use).
     * Useful for tracking whether pools need to be larger.
     *
     * @param ActorClass  The class to query.
     * @return            Total allocated actor count.
     */
    UFUNCTION(BlueprintPure, Category = "Object Pool")
    int32 GetPoolTotalCount(TSubclassOf<AActor> ActorClass) const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Available (parked) actors for each class.
     * Key: UClass* of the actor class. Value: stack of idle actors.
     * Actors in this map are hidden and parked — ready to be recycled.
     */
    TMap<UClass*, TArray<AActor*>> AvailablePools;

    /**
     * Total actors ever allocated per class (in-pool + in-use).
     * Incremented by SpawnPoolActor(); never decremented.
     * Used by GetPoolTotalCount() and for overflow-spawn logging.
     */
    TMap<UClass*, int32> TotalAllocatedCounts;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Spawns one actor of the given class, parks it, and adds it to AvailablePools.
     * Called by both PreWarmPool() and GetFromPool() (fallback path).
     *
     * Returns the spawned actor (already in the pool and parked).
     * Returns nullptr if the world is unavailable or SpawnActor fails.
     *
     * @param ActorClass  The class to spawn.
     * @return            Newly spawned, parked actor. nullptr on failure.
     */
    AActor* SpawnPoolActor(TSubclassOf<AActor> ActorClass);

    /**
     * Hides an actor and moves it to the park position below the world.
     * Called by ReturnToPool() and SpawnPoolActor() on newly created actors.
     *
     * @param Actor  The actor to park.
     */
    void ParkActor(AActor* Actor);
};
