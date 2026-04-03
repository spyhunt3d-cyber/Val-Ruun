#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VOverworldPathData.generated.h"

// Forward declarations — full includes in .cpp consumers.
class UVEncounterData;


// =============================================================================
// ENUMS
// =============================================================================

/**
 * Categories of optional events that can fire between encounters on a path.
 *
 * These are the "no other trigger" moments described in the GDD — flavor events
 * that only make sense while the player is physically walking between zones.
 *
 * RareMaterial      — player finds a harvestable node (herbs, ore, etc.)
 * CompanionDialogue — an active companion comments on something they notice
 * AmbientLore       — a brief environmental observation or memory surfaces
 * StreetMerchant    — a travelling trader offers limited goods (no inn required)
 * HiddenChest       — a chest concealed off the main path
 * NullriftWarning   — the path is near a corrupted zone; companion senses wrongness
 */
UENUM(BlueprintType)
enum class EVPathEventType : uint8
{
    RareMaterial        UMETA(DisplayName = "Rare Material"),
    CompanionDialogue   UMETA(DisplayName = "Companion Dialogue"),
    AmbientLore         UMETA(DisplayName = "Ambient Lore"),
    StreetMerchant      UMETA(DisplayName = "Street Merchant"),
    HiddenChest         UMETA(DisplayName = "Hidden Chest"),
    NullriftWarning     UMETA(DisplayName = "Nullrift Warning")
};


// =============================================================================
// STRUCTS
// =============================================================================

/**
 * FVPathEvent
 *
 * Defines one optional event that may fire between encounters on a path.
 *
 * Each event has a type (what kind of event it is), an independent trigger
 * chance, and an optional companion requirement. The encounter zone rolls against
 * TriggerChance when the player completes an encounter — if it succeeds, the
 * event fires before the next encounter begins.
 *
 * RequiredCompanionID == NAME_None means any party can trigger this event.
 * If a companion ID is set, the event only fires if that companion is active.
 * This drives the Keth/Voss/Cassin path dialogue moments from the GDD.
 *
 * Phase 47 — Overworld Encounter Zone
 */
USTRUCT(BlueprintType)
struct FVPathEvent
{
    GENERATED_BODY()

    /**
     * Unique identifier for this event entry.
     * Used by VOverworldEncounterZone to track which events have fired
     * on this crossing so the same event does not repeat in one walk.
     * Convention: "PathEvent_<PathID>_<DescriptiveName>"
     * Example: "PathEvent_FirstariaToGlacierPass_KethWolves"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path Event")
    FName EventID = NAME_None;

    /**
     * The category of this event. Blueprint reads this to choose
     * how to present the event (item pickup, dialogue overlay, etc.).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path Event")
    EVPathEventType EventType = EVPathEventType::AmbientLore;

    /**
     * Probability (0.0–1.0) that this event fires after an encounter.
     * Rolled independently from other events in the table.
     * Multiple events can fire on one crossing if multiple rolls succeed.
     * 0.0 disables the event (useful for placeholder entries).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path Event",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float TriggerChance = 0.15f;

    /**
     * If set, this event only fires when the named companion is in the active party.
     * NAME_None means any party composition can trigger the event.
     * Use VCompanionIDs namespace constants (e.g. "Keth", "Voss", "Cassin").
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path Event")
    FName RequiredCompanionID = NAME_None;
};


// =============================================================================
// DATA ASSET
// =============================================================================

/**
 * UVOverworldPathData
 *
 * A DataAsset that defines one walkable path between two zones.
 *
 * Every connected zone pair that the player can traverse on foot has a
 * UVOverworldPathData entry. The data specifies how many encounters occur,
 * what enemies can appear (the encounter table), what optional events can
 * fire between encounters, and how long the walk takes.
 *
 * ENCOUNTER TABLE
 * ────────────────
 * EncounterTable is a flat array of UVEncounterData assets. At walk start,
 * VOverworldEncounterZone picks EncounterCount entries from this table using a
 * weighted random draw. Weights are uniform unless the caller uses a filtered
 * draw (e.g. suppressing boss encounters on overworld paths). Each entry is
 * drawn without replacement so the same encounter does not appear twice
 * in one crossing.
 *
 * OPTIONAL EVENTS
 * ────────────────
 * Between each encounter, VOverworldEncounterZone rolls all entries in
 * OptionalEventTable. Those that succeed (TriggerChance roll passes and
 * companion requirement is met) fire their event type. At most one event
 * of each type fires per crossing (deduplication by EVPathEventType).
 *
 * NIGHT MODIFIER
 * ───────────────
 * VOverworldEncounterZone adds a night ambush bonus to each encounter pulled
 * from this path when VTimeSubsystem reports Night. Night also increases
 * the chance of NullriftWarning events on corrupted paths.
 *
 * ASSET NAMING
 * ─────────────
 * DA_Path_<FromZone>_To_<ToZone>
 * Example: DA_Path_Firstaria_To_GlacierPass
 *
 * GDD reference: §3.5 — Walking vs Fast Travel, §12 — Companion Reactions
 * Phase 47 — Overworld Encounter Zone
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVOverworldPathData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this path.
     * Used as a key in VOverworldEncounterZone to look up the right asset.
     * Convention: "Path_<FromZone>_To_<ToZone>"
     * Example: "Path_Firstaria_To_GlacierPass"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path")
    FName PathID = NAME_None;

    /**
     * Zone the player departs from.
     * Must match a ZoneID registered in VZoneManager::AllZoneDataAssets.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path")
    FName FromZone = NAME_None;

    /**
     * Zone the player arrives at after completing all encounters.
     * Must match a ZoneID registered in VZoneManager::AllZoneDataAssets.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path")
    FName ToZone = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // ENCOUNTERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Number of combat encounters the player faces when walking this path.
     * GDD rule: paths have 3–5 encounters; values outside this range are clamped
     * at runtime by VOverworldEncounterZone.
     * Higher values represent more dangerous routes (mountain passes, frontier roads).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path|Encounters",
              meta = (ClampMin = "1", ClampMax = "8"))
    int32 EncounterCount = 3;

    /**
     * Pool of encounter data assets to draw from when the player begins walking.
     * VOverworldEncounterZone draws EncounterCount entries without replacement.
     * Larger pools create path variety across multiple crossings.
     * All entries must be non-null; null entries log a warning and are skipped.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path|Encounters")
    TArray<TObjectPtr<UVEncounterData>> EncounterTable;


    // ─────────────────────────────────────────────────────────────────────
    // OPTIONAL EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Optional events that may fire between encounters.
     * Each entry is rolled independently after every encounter completes.
     * Leave empty for paths with no optional content (short, purely combat routes).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path|Events")
    TArray<FVPathEvent> OptionalEventTable;


    // ─────────────────────────────────────────────────────────────────────
    // TRAVERSAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Estimated real-world minutes to walk this path (encounters included).
     * Displayed in VOverworldPathWidget as the "time estimate" before the player
     * commits to walking. Does not affect gameplay — it is display-only.
     * Range: 5–60 minutes depending on path length and encounter density.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path|Traversal",
              meta = (ClampMin = "1.0", ClampMax = "120.0"))
    float WalkTimeMinutes = 15.0f;

    /**
     * Minimum story chapter required before this path is available.
     * VOverworldEncounterZone blocks BeginPathWalk() if the current chapter
     * is below this value. Use 0 for paths available from the start.
     * Example: the road into Fraterna may require Chapter 2.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path|Traversal",
              meta = (ClampMin = "0"))
    int32 RequiredChapter = 0;
};
