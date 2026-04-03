#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VSpawnManager.generated.h"

// Forward declarations — full includes in .cpp.
class AVSpawnVolume;
class UVValdruunSaveGame;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when all enemies in a VSpawnVolume have been defeated.
 * VDungeonZone can bind to this to track zone clear progress.
 * VQuestManager flag changes are set directly in AVSpawnVolume, not here.
 *
 * @param ClearedVolume  The volume that was just fully cleared.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnSpawnVolumeCleared,
    AVSpawnVolume*, ClearedVolume);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVSpawnManager
 *
 * A GameInstanceSubsystem that coordinates all AVSpawnVolume actors across the
 * current level. It is the single point of control for:
 *
 *   • Volume registration at level load
 *   • Initial enemy population (SpawnAllEligibleVolumes)
 *   • Chapter-transition respawning (GDD rule: only chapter changes allow respawn)
 *   • Player-distance respawning (OnPlayerDistance volumes only, used sparingly)
 *   • Global despawn sweep (called before combat and chapter transitions)
 *
 * RESPONSIBILITIES
 * ─────────────────
 * VSpawnManager does NOT decide which enemies to place — that logic lives in
 * AVSpawnVolume (weighted selection, group sizing, spawn conditions).
 * VSpawnManager is the coordinator: it tells the right volumes when to spawn
 * or despawn based on game-state events.
 *
 * DELEGATE BINDING
 * ─────────────────
 * At Initialize():
 *   • VGameFlowManager::OnChapterTransition → HandleChapterTransition()
 *     This fires when the story chapter advances, triggering respawn for all
 *     OnChapterTransition volumes.
 *   • VGameFlowManager::OnFlowStateChanged → HandleFlowStateChanged()
 *     Used to despawn all enemies when entering Combat or ChapterTransition state
 *     (world enemies should not be active during the battle screen).
 *
 * VOLUME REGISTRY
 * ────────────────
 * Volumes register themselves in BeginPlay() and unregister in EndPlay().
 * VSpawnManager keeps TWeakObjectPtr references so the registry survives
 * level streaming transitions without crashing.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * No Blueprint subclass required — this subsystem runs entirely in C++.
 * Place AVSpawnVolume actors in the level and they self-register.
 *
 * GDD reference: § 3 (Enemy Design), § 9 (Dungeon Design Standards)
 * Phase 25 — Spawn System
 */
UCLASS()
class VGAME_API UVSpawnManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a volume transitions to permanently defeated state.
     * Fired from AVSpawnVolume::MarkPermanentlyDefeated() via VSpawnManager.
     * VDungeonZone and achievement systems may bind here.
     */
    UPROPERTY(BlueprintAssignable, Category = "Spawn")
    FVOnSpawnVolumeCleared OnSpawnVolumeCleared;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Binds to VGameFlowManager::OnChapterTransition and OnFlowStateChanged
     * so the manager can auto-respawn on chapter advance and auto-despawn
     * before combat transitions.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds all delegate subscriptions and clears the volume registry.
     * Safe to call even if the registry is empty.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // VOLUME REGISTRATION
    // Called by AVSpawnVolume::BeginPlay() and EndPlay().
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Adds a volume to the registry so VSpawnManager can manage it.
     * Called automatically from AVSpawnVolume::BeginPlay().
     * Duplicate registration is silently ignored.
     *
     * @param Volume  The volume that just entered the world.
     */
    void RegisterVolume(AVSpawnVolume* Volume);

    /**
     * Removes a volume from the registry.
     * Called automatically from AVSpawnVolume::EndPlay().
     * Safe to call if the volume was never registered.
     *
     * @param Volume  The volume that is leaving the world.
     */
    void UnregisterVolume(AVSpawnVolume* Volume);


    // ─────────────────────────────────────────────────────────────────────
    // SPAWN CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populates all registered volumes whose conditions are currently met.
     * Called once after all level actors have registered (from a Blueprint
     * level sequence or VGameFlowManager's "level ready" hook).
     *
     * Skips volumes that:
     *   - Are permanently defeated (boss zones already cleared)
     *   - Fail CanSpawnNow() (chapter gate, Nullrift, or time of day)
     *   - Already have active enemies (already populated this session)
     */
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    void SpawnAllEligibleVolumes();

    /**
     * Destroys all active enemies in all registered volumes.
     * Called before entering combat (world enemies should not be active
     * during the battle screen) and before chapter transitions.
     * Does NOT set volumes as permanently defeated — enemies will respawn
     * according to their RespawnCondition.
     */
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    void DespawnAllVolumes();

    /**
     * Repopulates all volumes with EVRespawnCondition::OnChapterTransition.
     * Called from HandleChapterTransition() when VGameFlowManager advances the
     * chapter. Also callable from Blueprint for scripted "chapter reset" events.
     *
     * Skips boss zones (bIsBossZone = true) even if their RespawnCondition is
     * OnChapterTransition — GDD rule: bosses never respawn.
     * Skips permanently defeated volumes.
     */
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    void TriggerChapterTransitionRespawn();

    /**
     * Checks all volumes with EVRespawnCondition::OnPlayerDistance.
     * If the player is farther than SpawnPlayerExitRadius from a volume's
     * origin and that volume has no active enemies, repopulates it.
     *
     * Called by VProtagonist::Tick() (throttled — not every frame) or by
     * a timer in Blueprint. Use sparingly — most zones use OnChapterTransition.
     *
     * @param PlayerLocation  The current world position of the protagonist.
     */
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    void TriggerPlayerDistanceRespawn(FVector PlayerLocation);

    /**
     * Notifies VSpawnManager that a volume has been permanently cleared.
     * Called from AVSpawnVolume::MarkPermanentlyDefeated().
     * Broadcasts OnSpawnVolumeCleared so listeners can react.
     *
     * @param ClearedVolume  The volume that was just permanently defeated.
     */
    void NotifyVolumeCleared(AVSpawnVolume* ClearedVolume);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the total number of active enemies across all registered volumes.
     * Useful for debug displays and "are all zones clear?" checks.
     */
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetTotalActiveEnemyCount() const;

    /**
     * Returns the number of volumes currently registered with this manager.
     * Includes permanently defeated volumes. Used for debug displays.
     */
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetRegisteredVolumeCount() const { return RegisteredVolumes.Num(); }


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All AVSpawnVolume actors currently registered with this manager.
     * TWeakObjectPtr is used because volumes are world actors that can be
     * destroyed during level streaming or PIE stop. Stale entries are pruned
     * when iterating (PruneStaleVolumes() is called before each operation).
     */
    TArray<TWeakObjectPtr<AVSpawnVolume>> RegisteredVolumes;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Removes null/stale TWeakObjectPtr entries from RegisteredVolumes.
     * Called at the start of every public method that iterates the array so
     * invalid entries don't silently prevent operations from completing.
     */
    void PruneStaleVolumes();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VGameFlowManager::OnChapterTransition in Initialize().
     * Calls TriggerChapterTransitionRespawn() when the chapter advances.
     * Also calls DespawnAllVolumes() before the transition clears the old level.
     *
     * @param OldChapter  The chapter the game is transitioning FROM.
     * @param NewChapter  The chapter the game is transitioning TO.
     */
    UFUNCTION()
    void HandleChapterTransition(int32 OldChapter, int32 NewChapter);

    /**
     * Bound to VGameFlowManager::OnFlowStateChanged in Initialize().
     * Calls DespawnAllVolumes() when entering Combat or ChapterTransition state
     * so world enemies are cleared before the battle screen / loading screen.
     *
     * @param OldState  The flow state before this transition.
     * @param NewState  The flow state being entered.
     */
    UFUNCTION()
    void HandleFlowStateChanged(EVGameFlowState OldState, EVGameFlowState NewState);
};
