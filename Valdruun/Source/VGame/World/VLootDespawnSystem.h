#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"          // EVLootDespawnReason
#include "VGameConstants.h"  // LootDespawn* constants
#include "VLootDespawnSystem.generated.h"

// Forward declarations — full headers in .cpp
class AVLootPickupActor;
class UVGameEventDispatcher;

// ─────────────────────────────────────────────────────────────────────────────
// Delegates (BEFORE UCLASS — UHT ordering requirement)
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fires when a loot pickup actor is removed by the despawn system.
 * Blueprint plays the appropriate visual feedback (fade-out, poof, etc.)
 * before the actor is destroyed.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnLootDespawned,
    AVLootPickupActor*, DespawnedActor,
    EVLootDespawnReason, Reason);


/**
 * UVLootDespawnSystem
 *
 * UGameInstanceSubsystem that manages time-based cleanup of AVLootPickupActor
 * instances so loot does not accumulate indefinitely in the world.
 *
 * DESPAWN RULES
 * ─────────────
 * - Standard loot:  despawns after LootDespawnTimeDefault (300 s / 5 min)
 * - Gold-only loot: despawns after LootDespawnTimeGold    (60 s  / 1 min)
 * - Key item loot:  NEVER despawns (bIsKeyItem guard in RegisterPickup)
 *
 * ZONE EXIT
 * ──────────
 * When the player transitions to a new zone, ALL tracked pickups are cleared
 * immediately (ZoneExited reason). This prevents orphaned pickup actors from
 * accumulating across zone loads.
 *
 * TIMER SAFETY
 * ─────────────
 * Lambda captures use TWeakObjectPtr for the pickup actor reference — the actor
 * could be collected, destroyed, or GC'd before the timer fires.
 * All timers are cleared in Deinitialize().
 *
 * USAGE
 * ──────
 * Blueprint subclass of AVLootPickupActor calls RegisterPickup(this) from
 * BeginPlay(). NotifyPickupCollected(this) is called when the player collects it.
 *
 * Phase 85 — Loot Despawn System
 * GDD reference: § 8.1 — Economy (loot visual feedback)
 */
UCLASS()
class VGAME_API UVLootDespawnSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a loot pickup for time-based despawn tracking.
     * Called by AVLootPickupActor::BeginPlay() immediately after spawning.
     * Key item pickups are silently ignored (they never despawn).
     *
     * @param Pickup  The pickup actor to track. Logs Warning and returns if null.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Despawn")
    void RegisterPickup(AVLootPickupActor* Pickup);

    /**
     * Cancel the despawn timer for a pickup the player has already collected.
     * Must be called by AVLootPickupActor (or Blueprint) on collection so the
     * timer does not fire after the actor is destroyed.
     *
     * @param Pickup  The pickup that was collected.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Despawn")
    void NotifyPickupCollected(AVLootPickupActor* Pickup);

    /**
     * Returns true if the given pickup contains a key item (EVItemType::KeyItem).
     * Key item loot is never registered for despawn.
     * Reads item type from the loot result's item IDs via VDataRegistry.
     *
     * @param Pickup  The pickup to check.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Despawn")
    bool IsKeyItemPickup(AVLootPickupActor* Pickup) const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when any tracked pickup is despawned.
     * Blueprint can bind to play a brief fade-out + remove animation.
     */
    UPROPERTY(BlueprintAssignable, Category = "Loot Despawn")
    FVOnLootDespawned OnLootDespawned;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VGameEventDispatcher::OnZoneTransitioned.
     * Clears all tracked pickups with EVLootDespawnReason::ZoneExited when the
     * player moves to a different zone.
     */
    UFUNCTION()
    void HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID);

    /**
     * Starts the despawn countdown timer for one pickup actor.
     * Uses a lambda capturing TWeakObjectPtr to avoid raw pointer lifetime issues.
     */
    void BeginDespawnTimer(AVLootPickupActor* Pickup);

    /**
     * Called by the despawn timer lambda when time runs out.
     * Validates the weak pointer, broadcasts OnLootDespawned, and destroys the actor.
     */
    void ExecuteDespawn(TWeakObjectPtr<AVLootPickupActor> WeakPickup);

    /**
     * Returns the appropriate despawn duration for a pickup.
     * Gold-only pickups use LootDespawnTimeGold (60 s).
     * All other pickups use LootDespawnTimeDefault (300 s).
     */
    float ResolveDespawnTime(AVLootPickupActor* Pickup) const;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Active despawn timers keyed by pickup actor weak pointer.
     * TWeakObjectPtr as key is safe in UE5 — it has the required equality/hash.
     */
    TMap<TWeakObjectPtr<AVLootPickupActor>, FTimerHandle> DespawnTimers;

    /** Cached event dispatcher for zone-transition binding. */
    UPROPERTY()
    TObjectPtr<UVGameEventDispatcher> CachedEventDispatcher;
};
