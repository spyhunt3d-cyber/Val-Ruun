#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VEncounterData.generated.h"

// Forward declarations — full includes in .cpp consumers.
class UVSpawnData;
class USoundBase;


// =============================================================================
// SUPPORT STRUCTS
// =============================================================================

/**
 * FVEnemyGroup
 *
 * One "stack" of enemies in a VEncounterData. A single combat encounter can
 * have multiple enemy groups — for example, a formation of two IceShards in
 * Vanguard and one Warden in Rearguard would be two FVEnemyGroups.
 *
 * This is distinct from UVSpawnData (which controls world spawning weights).
 * FVEnemyGroup defines the exact composition of one specific combat encounter.
 *
 * Phase 25 — Spawn System
 */
USTRUCT(BlueprintType)
struct FVEnemyGroup
{
    GENERATED_BODY()

    /**
     * The spawn data asset that defines which enemy type appears in this group.
     * VEncounterManager reads SpawnDataRef->EnemyDataRef for stats and
     * SpawnDataRef->SpawnClass for the actor to spawn in the battle arena.
     * Required — VEncounterManager logs an error and skips the group if null.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy Group")
    TObjectPtr<UVSpawnData> SpawnDataRef = nullptr;

    /**
     * How many enemies of this type appear in this encounter.
     * Unlike VSpawnData group sizing (which is randomized), this is an exact
     * number — VEncounterData defines precise encounter compositions.
     * Clamped to [1, 5] at load time (more than 5 enemies in one group is
     * outside GDD design intent for single-encounter balance).
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy Group",
              meta = (ClampMin = "1", ClampMax = "5"))
    int32 GroupSize = 1;

    /**
     * Which battle row this group starts in.
     * Vanguard  — front row; takes full melee damage, deals full melee.
     * Mid       — middle row; takes 60% melee damage, full magic.
     * Rearguard — back row; takes 30% melee damage, full ranged/magic.
     *
     * Boss enemies are typically placed in Vanguard or Mid.
     * Ranged support enemies (healers, spellcasters) go in Rearguard.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy Group")
    EVBattleRow StartingRow = EVBattleRow::Vanguard;
};


// =============================================================================
// DATA ASSET
// =============================================================================

/**
 * UVEncounterData
 *
 * A DataAsset that defines the configuration of one specific combat encounter
 * in Valdruun. An encounter is a discrete transition into the turn-based battle
 * screen — it has a fixed enemy composition, arena type, ambush chance, and
 * optional music.
 *
 * WHAT THIS IS FOR
 * ─────────────────
 * UVSpawnData defines which enemies roam a zone. UVEncounterData defines what
 * happens when the player actually makes contact with those enemies — exactly
 * which enemies appear in the battle, where they stand, and how the fight
 * starts. A VSpawnVolume references both: SpawnData for world population,
 * EncounterData for the actual combat event.
 *
 * ENCOUNTER VS SCRIPTED FIGHT
 * ─────────────────────────────
 * VEncounterData is for organic overworld encounters triggered by player
 * contact. For scripted story fights (quest events, boss introductions),
 * Blueprint calls VEncounterManager::InitiateEncounter() directly with the
 * appropriate VEncounterData.
 *
 * AMBUSH CHANCE
 * ──────────────
 * BaseAmbushChance is the base probability (0.0–1.0) that enemies get the
 * first turn. VEncounterManager adds NightEncounterAmbushBonus (0.25) during
 * the Night time zone. So a 0.10 encounter becomes 0.35 at night.
 * On ambush: enemies act before the player's party in turn 1.
 *
 * COMPLETION FLAGS
 * ─────────────────
 * When the encounter is won, VEncounterManager calls VQuestManager::SetFlag()
 * with CompletionFlagName = CompletionFlagValue. This drives quest state
 * (e.g. "killed the patrol → quest flag triggers next scene").
 * Leave CompletionFlagName = NAME_None if no flag should be set.
 *
 * BOSS ENCOUNTERS
 * ────────────────
 * bIsBossEncounter = true tells VEncounterManager to:
 *   1. Notify VCameraManager::NotifyBossEncounterStarted()
 *   2. Play MusicOverride via VAudioManager::StartArchonBattleMusic()
 *   3. Mark the associated VSpawnVolume as permanently cleared on victory
 *      (boss zones with RespawnCondition::Never)
 *
 * ASSET NAMING
 * ─────────────
 * DA_Encounter_<ZoneID>_<DescriptiveName>
 * Examples: DA_Encounter_Firstaria_IcePatrol, DA_Encounter_GlacierPass_ArchonValdris
 *
 * GDD reference: § 3 (Enemy Design), § 9 (Dungeon Design Standards)
 * Phase 25 — Spawn System
 */
UCLASS(BlueprintType)
class VGAME_API UVEncounterData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this encounter.
     * Used in log messages and as the EncounterID broadcast on
     * VEncounterManager::OnEncounterComplete.
     * Convention: "Encounter_<ZoneID>_<DescriptiveName>"
     * Example: "Encounter_Firstaria_IcePatrol"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
    FName EncounterID = NAME_None;

    /**
     * The zone (or zone group) this encounter belongs to.
     * Used by UVCampRestSystem to select a zone-appropriate dawn encounter via
     * UVEncounterManager::GetRandomEncounterForZone(ZoneID).
     * Matches VZoneIDs namespace values — e.g. VZoneIDs::Firstaria.
     * NAME_None = encounter is not bound to a zone (scripted-only; never
     * returned by GetRandomEncounterForZone).
     *
     * Phase 108 — Camp Rest System
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
    FName ZoneGroupID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // ENEMY COMPOSITION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All enemy groups that appear in this encounter, in the order they are
     * placed in the battle arena. Each group has a type, count, and starting row.
     * At least one group is required — VEncounterManager logs an error and
     * aborts if this array is empty.
     *
     * Battle manager reads this to position enemies before the first turn.
     * Maximum 5 groups (cap from GDD encounter balance guidelines).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Enemies")
    TArray<FVEnemyGroup> EnemyGroups;

    /**
     * Default starting rows per enemy type (EnemyID → EVBattleRow).
     * This is a fallback for enemy types in EnemyGroups whose SpawnDataRef
     * does not specify a row override. The battle manager checks this map
     * first; if EnemyID is absent, it falls back to FVEnemyGroup::StartingRow.
     *
     * Use case: a scripted encounter where specific named enemies (by EnemyID)
     * should always start in a particular position regardless of their group entry.
     * Leave empty to rely entirely on FVEnemyGroup::StartingRow (most encounters).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Enemies")
    TMap<FName, EVBattleRow> StartingRows;


    // ─────────────────────────────────────────────────────────────────────
    // ARENA & MUSIC
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The physical environment type for this encounter.
     * Tells the battle system which background, lighting profile, and camera
     * mode to activate. BossChamber triggers boss camera + boss music.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Arena")
    EVArenaType ArenaType = EVArenaType::Outdoor;

    /**
     * Optional music override for this encounter.
     * If set, VAudioManager plays this track instead of the adaptive kingdom
     * music. Always set for boss encounters. Leave null for standard encounters
     * (adaptive music handles them automatically via VAudioManager layer system).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Arena")
    TObjectPtr<USoundBase> MusicOverride = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // AMBUSH
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Base probability (0.0–1.0) that enemies get the first turn (ambush).
     * VEncounterManager adds NightEncounterAmbushBonus (0.25) to this value
     * when the current time zone is Night.
     *
     * 0.0 = enemies never ambush (safe encounters, tutorial zones).
     * 0.5 = 50/50 — half the time enemies act first.
     * 1.0 = always ambush (traps, scripted ambushes).
     *
     * The final roll is:  FMath::FRand() < (BaseAmbushChance + NightBonus)
     * If true → enemies take all their turn-1 actions before party acts.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Ambush",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float BaseAmbushChance = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // BOSS FLAGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if this is a boss encounter (Archon, Zone Lord, etc.).
     * When true, VEncounterManager:
     *   1. Calls VCameraManager::NotifyBossEncounterStarted()
     *   2. Calls VAudioManager::StartArchonBattleMusic() with MusicOverride
     *   3. Marks the associated VSpawnVolume as permanently defeated on victory
     * Always pair with ArenaType = BossChamber and a non-null MusicOverride.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Boss")
    bool bIsBossEncounter = false;

    /**
     * If true, the Battle Formation Screen (VFormationWidget) is shown before
     * this encounter begins, letting the player arrange row positions.
     *
     * When false, combat starts immediately using each character's current BattleRow
     * (set from the last formation screen or from the default formation applied
     * by VFormationWidget::ApplyDefaultFormation when skipped).
     *
     * Enable for boss fights and important story encounters where the player
     * should have time to consider positioning. Leave false for ambient
     * overworld encounters where immediate engagement is preferred.
     *
     * Phase 32 — Battle Formation Screen
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Formation")
    bool bShowFormationScreen = false;


    // ─────────────────────────────────────────────────────────────────────
    // COMPLETION FLAGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Quest flag name set via VQuestManager::SetFlag() when this encounter is
     * won. Used to trigger quest state changes, story events, or unlock Codex
     * entries without needing Blueprint wiring per encounter.
     *
     * Leave NAME_None if no flag should be set on completion (most encounters).
     * Example: "Encounter_FirstGuardPatrol_Defeated" → triggers a cutscene.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Completion")
    FName CompletionFlagName = NAME_None;

    /**
     * The value written to CompletionFlagName on encounter victory.
     * Typically 1 (flag = "done"). Only used if CompletionFlagName != NAME_None.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter|Completion",
              meta = (EditCondition = "!CompletionFlagName.IsNone()"))
    int32 CompletionFlagValue = 1;
};
