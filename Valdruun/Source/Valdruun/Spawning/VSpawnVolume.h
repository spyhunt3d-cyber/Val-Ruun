#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VTypes.h"
#include "VSpawnData.h"
#include "VEncounterData.h"
#include "VSpawnVolume.generated.h"

// Forward declarations — full includes in .cpp.
class UBoxComponent;
class AVEnemyCharacter;
class UVEncounterManager;
class UVSpawnManager;
struct FHitResult;


// =============================================================================
// ACTOR
// =============================================================================

/**
 * AVSpawnVolume
 *
 * An AActor placed by the designer in a level to define a zone where enemies
 * can appear. The VSpawnManager registers all volumes at level load and calls
 * SpawnEnemies() on eligible ones. When the player makes contact with a spawned
 * enemy, the volume triggers a VEncounterData combat encounter.
 *
 * HOW IT WORKS — LIFECYCLE
 * ──────────────────────────
 * 1. Designer places AVSpawnVolume in a level, sizes the box, and fills in:
 *      SpawnDataList     — weighted list of enemy types that can spawn here
 *      EncounterData     — the combat encounter triggered on player contact
 *      MaxActiveEnemies  — upper cap on simultaneous enemies
 *      RespawnCondition  — when (if ever) enemies repopulate
 *      NullriftThreshold — minimum zone Nullrift level required to spawn
 *      TimeOfDayMask     — which time zones allow spawning
 *      ZoneID            — the VLeyLineSubsystem zone to query for Nullrift level
 *
 * 2. At BeginPlay() the volume registers itself with VSpawnManager.
 *    VSpawnManager calls SpawnAllEligibleVolumes() after the level loads
 *    to populate all volumes whose conditions are currently met.
 *
 * 3. SpawnEnemies():
 *      a. Checks CanSpawnNow() — chapter, Nullrift level, time of day.
 *      b. Calls SelectEnemyDataByWeight() to pick a random entry from
 *         SpawnDataList using probability weighting.
 *      c. Spawns MinGroupSize..MaxGroupSize enemies of that type via
 *         UWorld::SpawnActor<>() at random points inside the box.
 *      d. Sets the spawned actor's EnemyDataAsset property before BeginPlay
 *         so InitializeFromData() runs with the correct data.
 *      e. Binds to each enemy's capsule overlap for contact detection and to
 *         OnDestroyed for tracking when enemies are killed.
 *      f. Repeats until ActiveEnemies.Num() >= MaxActiveEnemies.
 *
 * 4. When player contact is detected (protagonist overlaps an enemy capsule):
 *      VEncounterManager::InitiateEncounter(EncounterData, ContactPoint) is called.
 *      The encounter transitions the game to combat.
 *
 * 5. When an enemy actor is destroyed (dies):
 *      HandleEnemyDestroyed() removes it from ActiveEnemies.
 *      If the volume is a boss zone (bIsBossZone = true), it marks itself as
 *      permanently defeated and never respawns.
 *
 * RESPAWN CONDITIONS (GDD rule: no continuous respawning)
 * ──────────────────────────────────────────────────────────
 * Never             → zone stays empty permanently after defeat (boss zones).
 * OnChapterTransition → VSpawnManager::TriggerChapterTransitionRespawn() repopulates.
 * OnPlayerDistance  → VSpawnManager::TriggerPlayerDistanceRespawn() repopulates when
 *                     the player moves far enough away (>= SpawnPlayerExitRadius).
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Subclass this actor in Blueprint only if custom spawn VFX or audio is needed
 * on OnSpawnEnemiesStarted / OnSpawnEnemiesComplete events. Most volumes use
 * the base AVSpawnVolume class directly.
 *
 * GDD reference: § 9 (Dungeon Design Standards), § 3 (Enemy Design)
 * Phase 25 — Spawn System
 */
UCLASS(Blueprintable)
class VALDRUUN_API AVSpawnVolume : public AActor
{
    GENERATED_BODY()

public:

    AVSpawnVolume();

    // ─────────────────────────────────────────────────────────────────────
    // COMPONENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Defines the 3D bounds of this spawn zone. All enemy actors are placed at
     * random points inside this box. Size it to cover the visible encounter area.
     * Shown as a semi-transparent box in the editor (editor-only visibility).
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Spawn Volume")
    TObjectPtr<UBoxComponent> SpawnZone;


    // ─────────────────────────────────────────────────────────────────────
    // DESIGNER CONFIG — ENEMIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Weighted list of enemy types that can spawn in this zone.
     * At least one entry is required. Entries with null EnemyDataRef or null
     * SpawnClass are skipped with a warning at spawn time.
     *
     * Weighting example: IceShard (weight 3) + WolfPack (weight 1) =
     * IceShard spawns 75% of the time, WolfPack 25%.
     *
     * Add entries for chapter-gated variants: same enemy type, higher weight,
     * higher RequiredChapter — later chapters see harder compositions.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Enemies")
    TArray<TObjectPtr<UVSpawnData>> SpawnDataList;

    /**
     * Maximum number of enemy actors that may be active in this volume at once.
     * SpawnEnemies() stops spawning once this cap is reached.
     * For boss zones: typically 1. For roaming overworld zones: 3–6.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Enemies",
              meta = (ClampMin = "1"))
    int32 MaxActiveEnemies = 3;


    // ─────────────────────────────────────────────────────────────────────
    // DESIGNER CONFIG — ENCOUNTER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The combat encounter triggered when the player makes contact with any
     * enemy spawned by this volume. Defines the exact enemy composition,
     * arena type, ambush chance, and optional music for the battle.
     *
     * Required — VEncounterManager logs an error and ignores the contact event
     * if EncounterData is null.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Encounter")
    TObjectPtr<UVEncounterData> EncounterData = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // DESIGNER CONFIG — RESPAWN
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Controls when (and whether) this volume repopulates after enemies are killed.
     * Default OnChapterTransition prevents grinding while still refreshing zones
     * naturally as the player advances through the story.
     *
     * See EVRespawnCondition for full descriptions of each mode.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Respawn")
    EVRespawnCondition RespawnCondition = EVRespawnCondition::OnChapterTransition;

    /**
     * If true, this is a boss zone — enemies never respawn after all enemies
     * are killed, regardless of RespawnCondition. The BossDefeatFlagID flag is
     * set via VQuestManager when the zone is first cleared.
     *
     * Boss zones should have MaxActiveEnemies = 1 and exactly one boss in
     * SpawnDataList (or rely entirely on EncounterData for composition).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Respawn")
    bool bIsBossZone = false;

    /**
     * Optional quest flag set via VQuestManager::SetFlag(BossDefeatFlagID, 1)
     * the first time a boss zone is cleared. Used to trigger story events and
     * Codex/Achievement unlocks tied to the boss defeat.
     * Leave NAME_None if no flag is needed (most boss zones use EncounterData's
     * CompletionFlagName instead).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Respawn",
              meta = (EditCondition = "bIsBossZone"))
    FName BossDefeatFlagID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // DESIGNER CONFIG — CONDITIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The minimum Nullrift corruption level this zone must have before enemies
     * spawn. Query is made against VLeyLineSubsystem::GetZoneNullriftLevel(ZoneID).
     *
     * 0.0 = always spawn (Nullrift not required — default for most zones).
     * 0.4 = only spawn when zone is at or above Stage 2 corruption.
     *       Use for Riftborn enemies (GDD: Riftborn emerge as corruption spreads).
     * 1.0 = only spawn in a fully corrupted zone (deep endgame Nullrift zones).
     *
     * If ZoneID is NAME_None, the Nullrift check is skipped (treated as 0.0).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Conditions",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float NullriftThreshold = 0.0f;

    /**
     * Bitmask of time-of-day zones that allow spawning in this volume.
     * Set individual bits using EVTimeOfDayMask:
     *   Bit 0 (Dawn=0x01), Bit 1 (Day=0x02), Bit 2 (Dusk=0x04), Bit 3 (Night=0x08)
     * SpawnTimeMaskAll (0x0F) = spawn in any time zone (default).
     *
     * Example: Night-only enemies = set only bit 3 (Night=0x08).
     * Example: Day and Dusk only  = set bits 1+2 (Day=0x02 | Dusk=0x04 = 0x06).
     *
     * In UE5 editor this shows as checkboxes when the property uses BitmaskEnum.
     * If TimeSubsystem is unavailable, this check is skipped (safe fallback).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Conditions",
              meta = (Bitmask, BitmaskEnum = "/Script/Valdruun.EVTimeOfDayMask"))
    int32 TimeOfDayMask = 0x0F;  // SpawnTimeMaskAll — all time zones

    /**
     * The VLeyLineSubsystem zone ID to query for the Nullrift level check.
     * Should match the ZoneName used in VDungeonZone and VLeyLineSubsystem
     * for this area of the map.
     * Leave NAME_None to skip the Nullrift threshold check.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Volume|Conditions")
    FName ZoneID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // RUNTIME API
    // Called by VSpawnManager. Also available in Blueprint for scripted triggers.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate this volume with enemies up to MaxActiveEnemies.
     * Respects CanSpawnNow() — does nothing if conditions are not met.
     * Also does nothing if the volume is permanently defeated (boss zone cleared).
     * Called by VSpawnManager at level load and on respawn triggers.
     */
    UFUNCTION(BlueprintCallable, Category = "Spawn Volume")
    void SpawnEnemies();

    /**
     * Destroy all currently active enemy actors owned by this volume.
     * Does NOT trigger encounter logic — enemies are removed silently.
     * Called by VSpawnManager before chapter transitions and combat entry.
     */
    UFUNCTION(BlueprintCallable, Category = "Spawn Volume")
    void DespawnAll();

    /**
     * Returns true if all spawn conditions are currently met:
     *   - bPermanentlyDefeated is false (not a cleared boss zone)
     *   - Current chapter >= lowest RequiredChapter among eligible entries
     *   - ZoneID Nullrift level >= NullriftThreshold (if ZoneID is set)
     *   - Current time zone's bit is set in TimeOfDayMask (if TimeSubsystem available)
     *   - At least one SpawnDataList entry has a valid SpawnClass and EnemyDataRef
     */
    UFUNCTION(BlueprintPure, Category = "Spawn Volume")
    bool CanSpawnNow() const;

    /**
     * Returns the number of enemy actors currently alive in this volume.
     * Stale (null/pending-kill) entries are not counted.
     */
    UFUNCTION(BlueprintPure, Category = "Spawn Volume")
    int32 GetActiveEnemyCount() const;

    /**
     * Returns true if this is a boss zone that has been permanently cleared.
     * VSpawnManager::TriggerChapterTransitionRespawn() skips permanently
     * defeated volumes regardless of RespawnCondition.
     */
    UFUNCTION(BlueprintPure, Category = "Spawn Volume")
    bool IsPermanentlyDefeated() const { return bPermanentlyDefeated; }

    /**
     * Marks this volume as permanently defeated. Called internally when a boss
     * zone loses all its enemies. Also callable from Blueprint for scripted
     * "permanent victory" scenarios (e.g., completing a story quest clears a zone).
     */
    UFUNCTION(BlueprintCallable, Category = "Spawn Volume")
    void MarkPermanentlyDefeated();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires at the start of SpawnEnemies(), before any actors are placed.
     * Implement in Blueprint to play a spawn warning VFX (e.g., ground runes
     * lighting up, Nullrift particles surging before enemies emerge).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Spawn Volume")
    void OnSpawnEnemiesStarted();

    /**
     * Fires at the end of SpawnEnemies() after all enemies are placed.
     * SpawnedEnemies contains all AVEnemyCharacter* actors just spawned.
     * Use to play individual entrance animations or group formation VFX.
     *
     * @param SpawnedEnemies  All enemy actors placed during this spawn call.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Spawn Volume")
    void OnSpawnEnemiesComplete(const TArray<AVEnemyCharacter*>& SpawnedEnemies);

    /**
     * Fires when this volume is permanently defeated (all enemies killed in
     * a boss zone, or MarkPermanentlyDefeated() is called).
     * Use to disable dungeon barriers, open doors, or play victory fanfare.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Spawn Volume")
    void OnVolumeCleared();


protected:

    // ─────────────────────────────────────────────────────────────────────
    // AActor overrides
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Registers this volume with VSpawnManager so it is included in
     * respawn triggers and despawn sweeps.
     */
    virtual void BeginPlay() override;

    /**
     * Unregisters from VSpawnManager and cleans up the active enemy list.
     * Called when the actor is removed from the world (level unload, editor).
     */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All enemy actors currently active in this volume.
     * TWeakObjectPtr is used because the actors are world objects that can be
     * destroyed at any time (enemy dies). Null or stale entries are cleaned
     * up in HandleEnemyDestroyed() and in GetActiveEnemyCount().
     */
    TArray<TWeakObjectPtr<AVEnemyCharacter>> ActiveEnemies;

    /**
     * True if this volume has been permanently cleared (boss zone defeated or
     * MarkPermanentlyDefeated() was called). Once true, SpawnEnemies() is a no-op.
     */
    bool bPermanentlyDefeated = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Picks one UVSpawnData entry from SpawnDataList using weighted random selection.
     * Filters out entries whose RequiredChapter > current chapter.
     * Returns nullptr if no valid entries exist after filtering.
     *
     * Algorithm:
     *   1. Build list of eligible entries (chapter pass, non-null refs).
     *   2. Sum their SpawnWeight values.
     *   3. Roll a random float in [0, totalWeight).
     *   4. Iterate entries, accumulating weight — return the entry whose
     *      accumulated weight first exceeds the roll.
     */
    UVSpawnData* SelectEnemyDataByWeight() const;

    /**
     * Returns a random world position inside the SpawnZone box.
     * Used to place each enemy actor at spawn time.
     * Makes up to SpawnMaxPlacementAttempts attempts; returns the actor's own
     * location as a last-resort fallback (won't be inside the box, but avoids null).
     */
    FVector GetRandomSpawnPoint() const;

    /**
     * Checks whether the current time zone's bit is set in TimeOfDayMask.
     * Returns true if VTimeSubsystem is unavailable (fail-open: don't block
     * spawning if the time system hasn't started yet).
     *
     * Conversion: bit index = static_cast<int32>(EVTimeZone::CurrentZone).
     * EVTimeZone ordinals match EVTimeOfDayMask bit indices:
     *   Dawn=0 → bit 0 (0x01), Day=1 → bit 1 (0x02), etc.
     */
    bool IsTimeOfDayAllowed() const;

    /**
     * Checks whether the zone's current Nullrift level meets NullriftThreshold.
     * Returns true if ZoneID is NAME_None (no threshold check) or if
     * VLeyLineSubsystem is unavailable (fail-open).
     */
    bool IsNullriftConditionMet() const;

    /**
     * Bound to each spawned AVEnemyCharacter's OnDestroyed delegate.
     * Removes the dead enemy from ActiveEnemies. If the volume is a boss zone
     * and all enemies are now gone, calls MarkPermanentlyDefeated().
     *
     * @param DestroyedActor  The enemy actor that was destroyed.
     */
    UFUNCTION()
    void HandleEnemyDestroyed(AActor* DestroyedActor);

    /**
     * Bound to each spawned AVEnemyCharacter's capsule component
     * OnComponentBeginOverlap. Filters for the protagonist pawn and calls
     * VEncounterManager::InitiateEncounter() when contact is detected.
     *
     * All capsule overlap binding is done in SpawnEnemies() after each
     * successful SpawnActor call.
     *
     * @param OverlappedComp   The enemy's capsule component.
     * @param OtherActor       The actor that entered the capsule — may be the protagonist.
     * @param OtherComp        The overlapping component on OtherActor.
     * @param OtherBodyIndex   Body index (unused).
     * @param bFromSweep       True if triggered by a sweep move.
     * @param SweepResult      Hit info for sweep-triggered overlaps.
     */
    UFUNCTION()
    void HandleEnemyContact(UPrimitiveComponent* OverlappedComp,
                            AActor* OtherActor,
                            UPrimitiveComponent* OtherComp,
                            int32 OtherBodyIndex,
                            bool bFromSweep,
                            const FHitResult& SweepResult);
};
