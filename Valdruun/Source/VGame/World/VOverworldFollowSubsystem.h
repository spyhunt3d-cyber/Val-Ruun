#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"    // for EVTrailSlot
#include "VOverworldFollowSubsystem.generated.h"

// Forward declarations — full headers in .cpp.
class AVProtagonist;
class AVCompanion;
class AVPetCompanionActor;


/**
 * UVOverworldFollowSubsystem
 *
 * Manages the shared breadcrumb trail that allows all party followers (companions
 * and pets) to walk the exact path the protagonist walked, with staggered timing.
 *
 * DESIGN RATIONALE
 * ─────────────────
 * Instead of each follower tracking the protagonist directly (old simple approach),
 * all followers share one circular buffer of protagonist world positions. Each follower
 * reads a different index into this buffer:
 *
 *   CompanionSlot0 → index 55  (≈0.9s behind at 60fps)
 *   CompanionSlot1 → index 110 (≈1.8s behind)
 *   CompanionSlot2 → index 165 (≈2.8s behind)
 *   PetSlot0       → index 220 (≈3.7s behind) — Kenai
 *   PetSlot1       → index 275 (≈4.6s behind) — Diesel
 *
 * This means on a curve, the protagonist leads, then Companion 1 follows the curve,
 * then Companion 2, then Kenai, then Diesel — a natural single-file party trail.
 * No NavMesh needed. Works through level geometry transitions.
 *
 * UPDATE ORDER (per frame)
 * ─────────────────────────
 * 1. AVProtagonist::Tick calls UpdateTrail() first (player pawn ticks first by default).
 * 2. AVCompanion::Tick (both companions) read GetTrailPosition() after.
 * 3. AVPetCompanionActor::Tick (both pets) read GetTrailPosition() after.
 * Result: all followers are always reading from this frame's updated history.
 *
 * LIFECYCLE
 * ──────────
 * • Created with the GameInstance — persists across all level loads.
 * • ClearHistory() is called pre-combat and pre-level-transition by VGameFlowManager.
 * • RefreshCompanionSlots() is called by VCompanionManager when ActiveParty changes.
 * • RefreshPetSlots() is called by VPetFollowerSubsystem when active pets change.
 * • SpawnActivePets / SpawnCompanionActors (post-level-load) call both Refresh methods.
 *
 * GDD reference:       valdruun_party_trail_phase15b.md
 * ARCHITECTURE.md ref: § World / VOverworldFollowSubsystem
 */
UCLASS()
class VGAME_API UVOverworldFollowSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // TRAIL MANAGEMENT — called by AVProtagonist::Tick every frame
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Push the protagonist's current world position to the front of PositionHistory.
     * Pop the oldest entry if the history exceeds MaxHistorySize (300).
     * No-op if the protagonist actor is not valid (e.g. during level transitions).
     *
     * MUST be called from AVProtagonist::Tick before any follower reads the trail.
     * This is guaranteed by UE5's tick order: player pawn ticks before other actors.
     */
    void UpdateTrail();

    /**
     * Returns the world position a follower in the given slot should target this frame.
     *
     * The position is sampled at GetBreadcrumbIndexForSlot(Slot) positions back in the
     * history buffer, then offset laterally so followers don't stack on each other.
     *
     * @param Slot                Which slot index to sample (drives history depth and lateral offset).
     * @param LateralOffsetOverride  If != 0.0f, overrides the default lateral offset for this slot.
     *                               Used when VPetFollowerSubsystem places pets at non-default offsets.
     * @returns  World position for the follower to move toward. Returns ZeroVector if not ready.
     */
    FVector GetTrailPosition(EVTrailSlot Slot,
                             float LateralOffsetOverride = 0.0f) const;

    /**
     * Returns the number of positions currently in PositionHistory.
     * Followers should check IsSlotReady(Slot) before reading — this is only
     * useful for debug display.
     */
    int32 GetHistoryLength() const;

    /**
     * Returns true if the history buffer contains enough positions for the given slot.
     * Prevents followers from reading garbage indices during the first few frames
     * after level load (when history is still filling up).
     *
     * @param Slot  The slot to check. Ready when history length >= slot's breadcrumb index.
     */
    bool IsSlotReady(EVTrailSlot Slot) const;

    /**
     * Empties the position history buffer.
     * Called by VGameFlowManager before combat and before level transitions.
     * This prevents followers from teleporting to stale positions from the previous zone.
     */
    void ClearHistory();


    // ─────────────────────────────────────────────────────────────────────
    // SLOT ASSIGNMENT — called by VCompanionManager and VPetFollowerSubsystem
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Scans the world for active AVCompanion actors (those in VCompanionManager's
     * ActiveParty) and assigns them to CompanionSlots[0], [1], and [2] in party order.
     * Called by VCompanionManager whenever the active party changes.
     */
    void RefreshCompanionSlots();

    /**
     * Scans the world for active AVPetCompanionActor instances (those in
     * VPetFollowerSubsystem's SpawnedPetActors map) and assigns them to PetSlots[0] and [1].
     * Called by VPetFollowerSubsystem whenever active pets spawn or despawn.
     */
    void RefreshPetSlots();

    /**
     * Returns the AVCompanion currently assigned to the given companion slot.
     * Returns nullptr if the slot is empty or the actor has been destroyed.
     * Only valid for EVTrailSlot::CompanionSlot0, CompanionSlot1, and CompanionSlot2.
     */
    AVCompanion* GetCompanionInSlot(EVTrailSlot Slot) const;

    /**
     * Returns the AVPetCompanionActor currently assigned to the given pet slot.
     * Returns nullptr if the slot is empty or the actor has been destroyed.
     * Only valid for EVTrailSlot::PetSlot0 and PetSlot1.
     */
    AVPetCompanionActor* GetPetInSlot(EVTrailSlot Slot) const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // POSITION HISTORY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Circular buffer of protagonist world positions.
     * Index 0 = most recent (this frame). Index N = N frames ago.
     * Capped at MaxHistorySize entries. TArray insert/remove at 0 is O(N) but
     * at 300 entries and 4 bytes per float component, the buffer is tiny (<5KB).
     * Acceptable overhead for the simplicity gain.
     */
    TArray<FVector> PositionHistory;

    /**
     * Maximum entries in PositionHistory.
     * PartyTrailHistorySeconds (5.0s) × 60fps = 300 frames of history.
     * The deepest slot (PetSlot1 = index 275) needs at least 276 entries.
     */
    int32 MaxHistorySize = 300;

    /**
     * Cached protagonist actor for UpdateTrail().
     * Found via GetWorld()->GetFirstPlayerController()->GetPawn() and re-cached
     * if invalid. Weak pointer to avoid preventing GC.
     */
    UPROPERTY()
    TWeakObjectPtr<AVProtagonist> CachedProtagonist;

    /**
     * Currently assigned companion actors (max 3).
     * Index 0 = CompanionSlot0, Index 1 = CompanionSlot1, Index 2 = CompanionSlot2.
     * Set by RefreshCompanionSlots(). Weak pointers — companions may be destroyed.
     */
    TWeakObjectPtr<AVCompanion> CompanionSlots[3];

    /**
     * Currently assigned pet actors (max 2).
     * Index 0 = PetSlot0 (Kenai), Index 1 = PetSlot1 (Diesel).
     * Set by RefreshPetSlots(). Weak pointers — pets may be despawned mid-level.
     */
    TWeakObjectPtr<AVPetCompanionActor> PetSlots[2];


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the history buffer index for the given trail slot.
     * Index = (EVTrailSlot ordinal + 1) × ValdruunConstants::TrailSlotIndexSpacing.
     *
     * CompanionSlot0 → 55, CompanionSlot1 → 110,
     * PetSlot0       → 165, PetSlot1      → 220.
     */
    int32 GetBreadcrumbIndexForSlot(EVTrailSlot Slot) const;

    /**
     * Returns the default lateral offset (in cm, perpendicular to movement direction)
     * for the given trail slot. These are the constants from VGameConstants.h:
     *   CompanionSlot0 = -55 (left)   CompanionSlot1 = +55 (right)   CompanionSlot2 = 0 (center)
     *   PetSlot0 = +35 (right)        PetSlot1 = -35 (left)
     */
    float GetDefaultLateralOffsetForSlot(EVTrailSlot Slot) const;

    /**
     * Computes a lateral offset vector perpendicular to the direction of movement
     * at the given history index.
     *
     * Uses the cross product of the movement direction at HistoryIndex with the
     * world Up vector (0,0,1) to find the perpendicular direction, then scales
     * by LateralAmount.
     *
     * @param HistoryIndex  Which history entry to use as the movement reference.
     * @param LateralAmount  How far to offset, in cm. Negative = left, positive = right.
     * @returns  A world-space offset vector perpendicular to the local movement direction.
     *           Returns ZeroVector if history is too shallow to determine direction.
     */
    FVector ComputeLateralOffset(int32 HistoryIndex, float LateralAmount) const;
};
