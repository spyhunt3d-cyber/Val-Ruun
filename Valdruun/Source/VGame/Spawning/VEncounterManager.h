#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VEncounterData.h"
#include "VEncounterManager.generated.h"

// Forward declarations — full includes in .cpp.
class UVQuestManager;
class UVTimeSubsystem;
class UVGameFlowManager;
class UVCameraManager;
class UVAudioManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when a new encounter is about to begin.
 * VGameFlowManager or the battle manager binds to this to set up the
 * battle screen, position enemies, and start the ATB system.
 *
 * @param EncounterData   Full encounter configuration (enemy groups, arena, music).
 * @param BattleCenter    World position to use as the camera focus point.
 * @param AmbushChance    Effective ambush probability (already includes night bonus).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnEncounterInitiated, UVEncounterData*, EncounterData, FVector, BattleCenter, float, AmbushChance);

/**
 * Broadcast when a combat encounter concludes.
 *
 * @param EncounterID   The ID of the encounter that just ended.
 * @param bPlayerWon    True if the party survived; false if game-over conditions fired.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnEncounterComplete, FName, EncounterID, bool, bPlayerWon);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVEncounterManager
 *
 * A GameInstanceSubsystem that manages the full lifecycle of a combat encounter —
 * from the moment the protagonist touches an enemy to the resolution of the battle.
 *
 * WHAT THIS IS NOT
 * ─────────────────
 * VEncounterManager does NOT run the actual ATB combat loop — that belongs to
 * VCombatComponent and the battle manager actor. VEncounterManager is the bridge
 * between the overworld and the battle screen: it triggers the transition,
 * communicates encounter parameters (enemy composition, ambush, music) to the
 * battle manager via OnEncounterInitiated, and listens for NotifyEncounterComplete()
 * when the battle manager finishes.
 *
 * ENCOUNTER FLOW
 * ───────────────
 * 1. AVSpawnVolume::HandleEnemyContact() detects protagonist touching an enemy.
 * 2. It calls VEncounterManager::InitiateEncounter(EncounterData, BattleCenter).
 * 3. VEncounterManager checks bEncounterPending (prevent double-trigger).
 * 4. It calculates effective ambush chance (base + night bonus if Night time zone).
 * 5. It pauses the world clock (VTimeSubsystem::PauseTime()) during transition.
 * 6. It fires OnEncounterInitiated(EncounterData, BattleCenter, AmbushChance).
 * 7. UVBattleManager::HandleEncounterInitiated() receives this event, collects
 *    combatants, sets up the ATB turn queue, and starts the battle loop.
 * 8. When combat ends, UVBattleManager calls
 *    VEncounterManager::NotifyEncounterComplete(bPlayerWon).
 * 9. VEncounterManager resumes the world clock, sets completion flags, and
 *    fires OnEncounterComplete.
 *
 * NIGHT AMBUSH BONUS
 * ───────────────────
 * During the Night time zone, NightEncounterAmbushBonus (0.25) is added to
 * the encounter's BaseAmbushChance. This makes night-time overworld travel
 * more dangerous without requiring a separate encounter data asset per time zone.
 * The bonus caps at 1.0 (guaranteed ambush).
 *
 * BOSS ENCOUNTERS
 * ────────────────
 * When EncounterData->bIsBossEncounter is true, InitiateEncounter() additionally:
 *   • Calls VCameraManager::NotifyBossEncounterStarted()
 *   • Calls VAudioManager::StartArchonBattleMusic(MusicOverride)
 * Standard encounters leave camera and music handling to the OnEncounterInitiated
 * delegate receiver (battle manager Blueprint).
 *
 * COMPLETION FLAGS
 * ─────────────────
 * NotifyEncounterComplete() sets VQuestManager::SetFlag(CompletionFlagName, Value)
 * for any encounter that has a non-None CompletionFlagName. This covers patrol
 * defeats, dungeon sub-boss triggers, and story-critical fights.
 *
 * SETUP
 * ──────
 * No Blueprint subclass required. UVBattleManager (UGameInstanceSubsystem)
 * binds to OnEncounterInitiated in its Initialize() and calls
 * NotifyEncounterComplete() when the battle concludes.
 *
 * GDD reference: § 3 (Enemy Design), § 2 (Combat System ATB+)
 * Phase 25 — Spawn System
 */
UCLASS()
class VGAME_API UVEncounterManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when an encounter is successfully initiated.
     * The battle manager (Blueprint) binds to this to set up the battle screen.
     * Provides the full encounter configuration and effective ambush probability.
     */
    UPROPERTY(BlueprintAssignable, Category = "Encounter")
    FVOnEncounterInitiated OnEncounterInitiated;

    /**
     * Fires when an encounter concludes (win or loss).
     * VDungeonZone, achievement system, and story flags all listen here.
     * Fired after completion flags are set, so listeners receive a clean state.
     */
    UPROPERTY(BlueprintAssignable, Category = "Encounter")
    FVOnEncounterComplete OnEncounterComplete;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches subsystem references (VTimeSubsystem, VQuestManager, etc.) so
     * InitiateEncounter() doesn't need to look them up mid-contact event.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Releases cached subsystem references and resets encounter state.
     * Ensures time is not left paused if the subsystem is torn down mid-encounter.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // ENCOUNTER CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Triggers a combat encounter transition.
     *
     * Called by AVSpawnVolume::HandleEnemyContact() on protagonist-enemy contact,
     * or directly from Blueprint for scripted story fights.
     *
     * What this does:
     *   1. Guards against double-trigger via bEncounterPending.
     *   2. Validates EncounterData is non-null and has at least one EnemyGroup.
     *   3. Calculates effective ambush chance (BaseAmbushChance + night bonus).
     *   4. Pauses world time (VTimeSubsystem::PauseTime) during the transition.
     *   5. For boss encounters: notifies VCameraManager and VAudioManager.
     *   6. Sets CachedEncounterData and bEncounterPending = true.
     *   7. Broadcasts OnEncounterInitiated — battle manager handles everything else.
     *
     * Safe to call from Blueprint for scripted encounters. Duplicate calls while
     * an encounter is already pending are silently ignored.
     *
     * @param InEncounterData  The encounter configuration. Must not be null.
     * @param BattleCenter     World position for the combat camera anchor.
     */
    UFUNCTION(BlueprintCallable, Category = "Encounter")
    void InitiateEncounter(UVEncounterData* InEncounterData, FVector BattleCenter);

    /**
     * Called by the battle manager when combat ends.
     *
     * What this does:
     *   1. Resumes world time (VTimeSubsystem::ResumeTime — paired with PauseTime).
     *   2. Sets the completion quest flag if EncounterData->CompletionFlagName != None.
     *   3. Clears CachedEncounterData and bEncounterPending.
     *   4. Broadcasts OnEncounterComplete(EncounterID, bPlayerWon).
     *
     * @param bPlayerWon  True if the party survived the encounter.
     */
    UFUNCTION(BlueprintCallable, Category = "Encounter")
    void NotifyEncounterComplete(bool bPlayerWon);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if an encounter is currently in progress (initiated but
     * not yet completed). Use to gate actions that should not occur mid-combat.
     */
    UFUNCTION(BlueprintPure, Category = "Encounter")
    bool IsEncounterPending() const { return bEncounterPending; }

    /**
     * Returns the data asset for the encounter currently in progress.
     * Returns nullptr if no encounter is active (bEncounterPending = false).
     * Battle manager uses this to access enemy groups and arena type.
     */
    UFUNCTION(BlueprintPure, Category = "Encounter")
    UVEncounterData* GetCurrentEncounterData() const { return CachedEncounterData; }

    /**
     * Computes the effective ambush chance for a given encounter, incorporating
     * the time-of-day bonus. Safe to call with a null encounter (returns 0.0).
     *
     * Formula:
     *   EffectiveChance = Clamp(BaseAmbushChance + NightBonus, 0.0, 1.0)
     *   NightBonus = NightEncounterAmbushBonus (0.25) if current zone = Night, else 0
     *
     * @param Data  The encounter data to evaluate. May be null (returns 0.0).
     */
    UFUNCTION(BlueprintPure, Category = "Encounter")
    float GetEffectiveAmbushChance(const UVEncounterData* Data) const;

    /**
     * Registers an encounter DataAsset with this manager so it can be selected
     * by GetRandomEncounterForZone(). Call from BP_DataRegistry::BeginPlay for
     * every DA_Encounter_* asset you create, similar to how armor/accessory
     * DataAssets are registered in VDataRegistry.
     *
     * Duplicate registrations are silently ignored (idempotent).
     *
     * @param EncounterAsset  The encounter DataAsset to register. Must not be null.
     *
     * Phase 108 — Camp Rest System
     */
    UFUNCTION(BlueprintCallable, Category = "Encounter")
    void RegisterEncounterAsset(UVEncounterData* EncounterAsset);

    /**
     * Returns a randomly selected encounter DataAsset whose ZoneGroupID matches
     * the given ZoneID. Only non-boss encounters are eligible (bIsBossEncounter=false).
     *
     * Used by UVCampRestSystem::RollAndTriggerDawnEncounter() to find an
     * appropriate encounter for the current zone without hardcoding names.
     *
     * Returns nullptr if:
     *   • No encounter assets have been registered for that zone
     *   • ZoneID is NAME_None
     *   • All matching encounters are boss encounters
     *
     * @param ZoneID  The zone to find encounters for (matches VZoneIDs namespace).
     *
     * Phase 108 — Camp Rest System
     */
    UFUNCTION(BlueprintPure, Category = "Encounter")
    UVEncounterData* GetRandomEncounterForZone(FName ZoneID) const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True while an encounter has been initiated but not yet completed.
     * Prevents double-triggering when multiple enemy capsules simultaneously
     * report protagonist overlap (possible at zone boundaries).
     */
    bool bEncounterPending = false;

    /**
     * The encounter data asset for the encounter currently in progress.
     * Cleared to nullptr in NotifyEncounterComplete().
     * Not a UPROPERTY because it is set and cleared within the same session;
     * encounters are never saved mid-progress.
     */
    UPROPERTY()
    TObjectPtr<UVEncounterData> CachedEncounterData = nullptr;

    /**
     * True if VTimeSubsystem::PauseTime() was called during InitiateEncounter().
     * Used to ensure ResumeTime() is only called once — even if
     * NotifyEncounterComplete() is called without a matching encounter start.
     */
    bool bTimePaused = false;


    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFERENCES
    // Cached in Initialize() — subsystem lifetimes are guaranteed to exceed ours.
    // ─────────────────────────────────────────────────────────────────────

    /** For pausing / resuming the in-game day cycle during encounters. */
    UPROPERTY()
    TObjectPtr<UVTimeSubsystem> CachedTimeSub = nullptr;

    /** For setting completion flags when an encounter ends. */
    UPROPERTY()
    TObjectPtr<UVQuestManager> CachedQuestMgr = nullptr;

    /** For notifying boss encounter started (camera mode). */
    UPROPERTY()
    TObjectPtr<UVGameFlowManager> CachedFlowMgr = nullptr;

    /**
     * All registered encounter DataAssets — populated via RegisterEncounterAsset().
     * Searched by GetRandomEncounterForZone() to find zone-appropriate encounters.
     * UPROPERTY keeps UObjects alive and prevents GC between registration and use.
     *
     * Phase 108 — Camp Rest System
     */
    UPROPERTY()
    TArray<TObjectPtr<UVEncounterData>> RegisteredEncounterAssets;
};
