#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VLootManager.h"    // For FVLootResult
#include "VLootPickupActor.generated.h"


// =============================================================================
// LOOT PICKUP ACTOR
// =============================================================================

/**
 * AVLootPickupActor
 *
 * A short-lived actor spawned at an enemy's death position when loot drops.
 * Plays a glowing orb visual effect, then auto-collects after
 * LootPickupAutoCollectSeconds (constant in VGameConstants.h).
 *
 * DESIGN:
 * ───────
 * The loot has already been granted to the player's inventory by VLootManager
 * BEFORE this actor spawns. The pickup actor is PURELY visual feedback —
 * it does not grant anything itself. Destroying it early (e.g., player
 * walks away quickly) has no gameplay consequence.
 *
 * VISUAL:
 * ───────
 * The orb color indicates drop quality:
 *   - Base gold only         → dim gold (#B8860B)
 *   - Items dropped          → bright gold (#FFD700)
 *   - Unveiled Marks dropped → teal guild accent (#2FBFAF blended in)
 * Blueprint implementation (BP_LootPickupActor) controls the Niagara system
 * and material parameter updates.
 *
 * Blueprint event OnPickupVisualComplete() triggers when the auto-collect
 * timer fires — Blueprint plays a collect-into-screen animation then calls
 * Destroy() on the actor.
 *
 * GDD reference: § 8.1 — Economy (loot visual feedback)
 */
UCLASS()
class VALDRUUN_API AVLootPickupActor : public AActor
{
    GENERATED_BODY()

public:

    AVLootPickupActor();


    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by VLootManager immediately after spawning this actor.
     * Stores the loot result so Blueprint can inspect drop content
     * and set the correct orb color/intensity.
     * Starts the auto-collect countdown timer.
     *
     * @param InResult  The loot result from the enemy this pickup represents.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Pickup")
    void InitializeFromLootResult(const FVLootResult& InResult);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the loot result this pickup represents.
     * Blueprint uses this to decide orb color — bright if items dropped,
     * teal tint if Unveiled Marks were included.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Pickup")
    FVLootResult GetLootResult() const { return LootResult; }

    /**
     * Returns true if this pickup includes at least one item drop
     * (not just gold). Convenience for Blueprint orb color logic.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Pickup")
    bool HasItemDrops() const { return LootResult.DroppedItems.Num() > 0; }

    /**
     * Returns true if this pickup includes Unveiled Marks.
     * Blueprint adds a teal accent to the orb glow.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Pickup")
    bool HasUnveiledMarks() const { return LootResult.UnveiledMarksDropped > 0; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the auto-collect timer expires.
     * Blueprint plays a "fly to HUD" animation and then calls Destroy().
     * C++ fires this via the FTimerHandle set in InitializeFromLootResult().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loot Pickup")
    void OnPickupVisualComplete();

    /**
     * Fired immediately after InitializeFromLootResult() is called.
     * Blueprint reads LootResult here to configure the Niagara orb material:
     *   - Set glow color (gold / bright-gold / teal-tinted)
     *   - Set particle emission rate based on gold amount
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loot Pickup")
    void OnPickupInitialized(const FVLootResult& Result);


protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The loot result this actor visualizes. Set by InitializeFromLootResult(). */
    FVLootResult LootResult;

    /** Timer handle for the auto-collect delay. Cleared in EndPlay. */
    FTimerHandle AutoCollectTimerHandle;

    /**
     * Called when the auto-collect timer fires.
     * Fires OnPickupVisualComplete() and clears the timer handle.
     */
    void HandleAutoCollectTimer();
};
