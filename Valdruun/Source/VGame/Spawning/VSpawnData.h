#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VSpawnData.generated.h"

// Forward declarations — full includes in .cpp consumers.
class UVEnemyData;
class AVEnemyCharacter;


/**
 * UVSpawnData
 *
 * A DataAsset that defines one enemy type entry in a VSpawnVolume's weighted
 * spawn list. A single VSpawnVolume holds TArray<UVSpawnData*>, and each frame
 * of spawn selection uses the SpawnWeight values to pick which enemy type
 * appears next.
 *
 * WHAT THIS IS FOR
 * ─────────────────
 * VSpawnData decouples "what kind of enemy" from "how it behaves". The data
 * asset says "place 2–4 IceShards with weight 3, starting chapter 1". The
 * EnemyDataRef says what stats and AI rules those IceShards have.
 *
 * WHY SEPARATE FROM VEnemyData
 * ──────────────────────────────
 * UVEnemyData defines the enemy's stats, elements, and AI. UVSpawnData defines
 * how that enemy is placed in the world: weight, group size, and chapter gate.
 * One UVEnemyData can be referenced by many UVSpawnData assets in different
 * volumes — each with different weights or group sizes.
 *
 * CHAPTER GATING
 * ───────────────
 * RequiredChapter prevents powerful enemy types from appearing in a zone before
 * the story unlocks them. If the current chapter is below RequiredChapter, this
 * entry is skipped during weighted selection.
 *
 * ASSET NAMING
 * ─────────────
 * DA_Spawn_<ZoneID>_<EnemyName>
 * Examples: DA_Spawn_Firstaria_IceShard, DA_Spawn_GlacierPass_WolfPack
 *
 * Phase 25 — Spawn System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSpawnData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this spawn entry.
     * Used in log messages to identify which entry has a misconfiguration.
     * Convention: "Spawn_<ZoneAbbrev>_<EnemyName>"
     * Example: "Spawn_Firstaria_IceShard"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Entry")
    FName SpawnDataID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // ENEMY REFERENCE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The enemy stats, element, shields, and AI configuration.
     * Required — VSpawnVolume logs an error and skips this entry if null.
     * Naming convention: DA_Enemy_<EnemyName>
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Entry")
    TObjectPtr<UVEnemyData> EnemyDataRef = nullptr;

    /**
     * The Blueprint actor class to spawn in the world.
     * Must be AVEnemyCharacter or a subclass (BP_EnemyCharacter, BP_BossCharacter,
     * BP_RiftbornCharacter, etc.). The spawned actor's EnemyDataAsset property
     * is set to EnemyDataRef immediately after SpawnActor so InitializeFromData()
     * uses the correct stats.
     *
     * REQUIRED — if null, VSpawnVolume logs an error and skips this entry.
     * Set this to the Blueprint subclass that has the correct sprite, skeletal
     * mesh, AI controller, and visual setup for this enemy.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Entry")
    TSubclassOf<AVEnemyCharacter> SpawnClass;


    // ─────────────────────────────────────────────────────────────────────
    // WEIGHTING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Probability weight for weighted random selection.
     * Higher values = more likely to be chosen relative to other entries in the
     * same VSpawnVolume's list. Selection logic: pick a random float in
     * [0, total weight sum], then iterate entries accumulating weights until
     * the accumulated value exceeds the roll.
     *
     * Example: if volume has IceShard (weight 3) and WolfPack (weight 1),
     * IceShard is chosen 75% of the time, WolfPack 25%.
     *
     * Must be > 0.0. VSpawnVolume logs a warning and treats 0 as 1.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Entry",
              meta = (ClampMin = "0.01"))
    float SpawnWeight = 1.0f;


    // ─────────────────────────────────────────────────────────────────────
    // GROUP SIZE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Minimum number of enemies of this type to spawn per group.
     * The actual count is a random integer in [MinGroupSize, MaxGroupSize].
     * All enemies in the group use the same EnemyDataRef and SpawnClass.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Entry|Group",
              meta = (ClampMin = "1"))
    int32 MinGroupSize = 1;

    /**
     * Maximum number of enemies of this type to spawn per group.
     * Must be >= MinGroupSize. VSpawnVolume swaps them if they are mismatched.
     * Total spawn count is still capped by VSpawnVolume::MaxActiveEnemies.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Entry|Group",
              meta = (ClampMin = "1"))
    int32 MaxGroupSize = 1;


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER GATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The earliest chapter in which this enemy type may appear.
     * VSpawnVolume skips this entry if the current chapter (from
     * VDifficultySubsystem::GetCurrentChapter()) is below this value.
     *
     * Use this to introduce more powerful enemy variants as the story progresses.
     * Chapter 1 = always available (default). Chapter 5 = unlocked mid-game.
     *
     * Must be in the range [1, 10]. VSpawnVolume clamps out-of-range values.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Entry|Chapter Gate",
              meta = (ClampMin = "1", ClampMax = "10"))
    int32 RequiredChapter = 1;
};
