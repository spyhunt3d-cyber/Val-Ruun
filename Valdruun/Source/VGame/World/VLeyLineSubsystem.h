#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VLeyLineSubsystem.generated.h"

/**
 * The four Nullrift corruption stages (GDD §5, ARCHITECTURE.md §5).
 *
 * Stage drives:
 *   • NullriftIntensity material parameter on all terrain in the zone
 *   • Ambient audio bass filter (0.0–1.0 maps to AudioFilterCutoff)
 *   • Spell misfire chance = NullriftLevel × 0.40
 *   • NullriftStack accumulation speed for characters in that zone
 */
UENUM(BlueprintType)
enum class EVNullriftStage : uint8
{
    /** 0.00–0.24: No visible corruption, all systems normal */
    Clean       UMETA(DisplayName = "Clean"),

    /** 0.25–0.49: Slight desaturation, silver motes appear */
    Stage1      UMETA(DisplayName = "Stage 1 — Silver Motes"),

    /** 0.50–0.74: 50% desaturation, vein patterns on terrain */
    Stage2      UMETA(DisplayName = "Stage 2 — Veined Terrain"),

    /** 0.75–0.99: Heavy desaturation, cracking terrain */
    Stage3      UMETA(DisplayName = "Stage 3 — Cracked Earth"),

    /** 1.00: The Hush state — total desaturation, no ambient sounds */
    Stage4      UMETA(DisplayName = "Stage 4 — The Hush")
};

// Broadcast when a zone's Nullrift level crosses a stage boundary (up or down).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnNullriftLevelChanged,
    FName, ZoneID, float, NewLevel, EVNullriftStage, NewStage);

// Broadcast when a zone is fully purified (Nullrift returns to exactly 0.0).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnZonePurified, FName, ZoneID);

/**
 * UVLeyLineSubsystem
 *
 * A UGameInstanceSubsystem that tracks the Nullrift corruption level for every
 * zone on the continent and provides queries that drive visual and combat effects.
 *
 * WHAT IS THE LEY LINE NETWORK?
 * ──────────────────────────────
 * The ley line network underlies the whole continent of Valdruun and powers all
 * magic. The Seraphveil (main antagonist faction) has planted 9 Null Anchors that
 * spread Nullrift corruption through the network. Corrupted zones become The Hush
 * — silent, drained of color, hostile to life.
 *
 * NULLRIFT LEVELS (ARCHITECTURE.md §5)
 * ──────────────────────────────────────
 * Each zone has a float 0.0–1.0 that represents how corrupted its ley line segment is.
 *   0.0        → Clean (no effect)
 *   0.25–0.49  → Stage 1: silver motes, slight desaturation
 *   0.50–0.74  → Stage 2: vein patterns, 50% desaturation
 *   0.75–0.99  → Stage 3: cracking terrain, heavy desaturation
 *   1.00       → Stage 4: The Hush — total corruption
 *
 * RUNTIME EFFECTS
 * ────────────────
 * • Spell misfire chance = NullriftLevel × 0.40 (max 40% at full corruption)
 * • NullriftStack status effect accumulates faster in corrupted zones
 * • Drives NullriftIntensity material parameter on terrain/water/sky
 * • Drives ambient audio bass filter cutoff
 *
 * PURIFICATION
 * ─────────────
 * Destroying a Null Anchor (quest objective) cleanses the surrounding zones.
 * CleanseZone() reduces the level; AdvanceNullrift() increases it.
 * Both clamp to [0.0, 1.0].
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager serializes all ZoneNullriftLevels as part of FVWorldSaveData.
 *
 * GDD reference:       §§ 2.1, 7 — Ley Line Network, Nullrift Spread
 * ARCHITECTURE.md ref: § 5 — VLeyLineSubsystem
 */
UCLASS()
class VALDRUUN_API UVLeyLineSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the subsystem initializes.
     * Clears any stale zone data from a previous session.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // CORRUPTION — ADVANCING AND CLEANSING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Increase the Nullrift level for a zone by the given amount.
     * Called by world events (anchors pulsing, quests failing, etc.).
     * Clamps the result to [0.0, 1.0] and broadcasts OnNullriftLevelChanged
     * if the level crosses a stage threshold.
     *
     * Multiplied by the difficulty's NullriftAccumulationMultiplier before
     * applying (query VDifficultySubsystem — never hardcode the multiplier here).
     *
     * @param ZoneID  The zone to corrupt.
     * @param Amount  Normalized amount to add (e.g. 0.05 = 5% of full corruption).
     */
    UFUNCTION(BlueprintCallable, Category = "Ley Lines")
    void AdvanceNullrift(FName ZoneID, float Amount);

    /**
     * Decrease the Nullrift level for a zone by the given amount.
     * Called when the player destroys a Null Anchor or completes a
     * purification ritual (quest objective).
     * Broadcasts OnZonePurified if the level reaches exactly 0.0.
     *
     * @param ZoneID  The zone to cleanse.
     * @param Amount  Normalized amount to remove (e.g. 0.25 = one full stage).
     */
    UFUNCTION(BlueprintCallable, Category = "Ley Lines")
    void CleanseZone(FName ZoneID, float Amount);

    /**
     * Directly set the Nullrift level for a zone.
     * Use this for save/load restoration and cutscene scripting.
     * Always prefer AdvanceNullrift() and CleanseZone() during gameplay.
     *
     * @param ZoneID  The zone to set.
     * @param Level   Normalized level, clamped to [0.0, 1.0].
     */
    UFUNCTION(BlueprintCallable, Category = "Ley Lines")
    void SetZoneNullriftLevel(FName ZoneID, float Level);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the raw Nullrift level for the given zone (0.0–1.0).
     * Returns 0.0 for zones not yet registered (implicitly clean).
     *
     * @param ZoneID  The zone to query.
     */
    UFUNCTION(BlueprintPure, Category = "Ley Lines")
    float GetZoneNullriftLevel(FName ZoneID) const;

    /**
     * Returns the corruption stage for the given zone.
     * Drives material parameter selection and audio filter routing.
     *
     * @param ZoneID  The zone to query.
     */
    UFUNCTION(BlueprintPure, Category = "Ley Lines")
    EVNullriftStage GetZoneNullriftStage(FName ZoneID) const;

    /**
     * Returns the current spell misfire chance for a zone.
     * Formula: NullriftLevel × NullriftMaxMisfireChance (max 40%).
     * Below NullriftMisfireThreshold (Stage 1), returns 0.0.
     *
     * @param ZoneID  The zone to query.
     * @return        Probability (0.0–0.40) that a spell will misfire.
     */
    UFUNCTION(BlueprintPure, Category = "Ley Lines")
    float GetSpellMisfireChance(FName ZoneID) const;

    /**
     * Returns true if the zone is at Stage 4 (The Hush state, level == 1.0).
     * The Hush zones have no ambient audio, full visual corruption, and
     * accelerated NullriftStack accumulation.
     *
     * @param ZoneID  The zone to query.
     */
    UFUNCTION(BlueprintPure, Category = "Ley Lines")
    bool IsZoneInHushState(FName ZoneID) const;

    /**
     * Returns true if the zone is fully clean (level == 0.0).
     * Used to check if a Null Anchor has been fully defeated.
     *
     * @param ZoneID  The zone to query.
     */
    UFUNCTION(BlueprintPure, Category = "Ley Lines")
    bool IsZonePurified(FName ZoneID) const;

    /**
     * Returns all zone IDs currently tracked by the subsystem.
     * VSaveManager uses this to iterate and serialize zone corruption data.
     */
    UFUNCTION(BlueprintPure, Category = "Ley Lines")
    TArray<FName> GetAllTrackedZoneIDs() const;

    /**
     * Returns the corruption level for all tracked zones as a flat array
     * of (ZoneID, Level) pairs — for serialization into FVWorldSaveData.
     * Paired with RestoreFromSaveData() for round-trip save/load.
     */
    UFUNCTION(BlueprintPure, Category = "Ley Lines")
    TMap<FName, float> GetAllZoneLevels() const;

    /**
     * Bulk-restore all zone corruption levels from a saved state.
     * Called by VSaveManager during game load.
     * Replaces any current state entirely.
     *
     * @param SavedLevels  Map of ZoneID -> NullriftLevel from the save file.
     */
    UFUNCTION(BlueprintCallable, Category = "Ley Lines")
    void RestoreFromSaveData(const TMap<FName, float>& SavedLevels);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a zone's Nullrift level changes stage (up or down).
     * VLeyLineActor (world actor) listens to drive material/audio updates.
     */
    UPROPERTY(BlueprintAssignable, Category = "Ley Lines")
    FOnNullriftLevelChanged OnNullriftLevelChanged;

    /**
     * Broadcast when a zone returns to exactly 0.0 corruption.
     * VQuestManager may listen to this to complete purification objectives.
     */
    UPROPERTY(BlueprintAssignable, Category = "Ley Lines")
    FOnZonePurified OnZonePurified;


private:

    /**
     * Per-zone Nullrift corruption levels (ZoneID FName -> 0.0–1.0 float).
     * Zones not present in the map are implicitly clean (0.0).
     */
    UPROPERTY()
    TMap<FName, float> ZoneNullriftLevels;

    /**
     * Previous stage per zone — used to detect stage boundary crossings
     * so we only broadcast OnNullriftLevelChanged when the stage changes.
     */
    UPROPERTY()
    TMap<FName, EVNullriftStage> ZonePreviousStages;

    /**
     * Convert a raw Nullrift level float into its EVNullriftStage enum value.
     * Used internally to detect stage transitions.
     *
     * @param Level  Normalized corruption value (0.0–1.0).
     * @return       The corresponding stage enum.
     */
    EVNullriftStage LevelToStage(float Level) const;

    /**
     * Apply a level change to a zone, clamp to [0.0, 1.0], check for stage
     * boundary crossings, and broadcast delegates as appropriate.
     * Called by both AdvanceNullrift() and CleanseZone().
     *
     * @param ZoneID    The zone being modified.
     * @param NewLevel  The new clamped level after applying the change.
     */
    void ApplyLevelChange(FName ZoneID, float NewLevel);
};
