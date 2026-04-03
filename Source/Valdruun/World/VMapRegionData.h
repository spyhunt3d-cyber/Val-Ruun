#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VMapRegionData.generated.h"


/**
 * UVMapRegionData
 *
 * A UDataAsset that defines one named region of the Valdruun world map.
 * Regions are the fog-of-war units — the map reveals or hides at the region level,
 * not at the individual icon level.
 *
 * WHAT IS A REGION?
 * ──────────────────
 * A region is a contiguous area of the world map with a named label — typically
 * matching or containing one or more zones. Examples: "Firstaria", "The Frostspine Reach",
 * "Seraphveil Approach". Regions do NOT map 1:1 with zones; some large regions
 * span multiple zones, and some small zones share one region.
 *
 * REVEAL MECHANICS (VMapRevealManager)
 * ──────────────────────────────────────
 * A region can be revealed in three ways (in order of quality):
 *
 *   1. Visit a zone that belongs to this region → PartiallyRevealed
 *      (city/settlement icons appear; roads and dungeons remain hidden)
 *
 *   2. Activate the Ley Beacon listed in RevealedByBeaconID → FullyRevealed
 *      (all icons, roads, and dungeon locations visible)
 *
 *   3. Purchase the map section from the city's Cartographer NPC → FullyRevealed
 *      (costs CartographerCost gold; same result as beacon reveal)
 *
 *   4. (Optional) Find an Explorer's Record whose flag matches RevealedByQuestFlag
 *      → FullyRevealed (records are collectibles found in dungeons and ruins)
 *
 * SERAPHVEIL REGIONS
 * ───────────────────
 * Seraphveil territory starts fogged regardless of normal reveal rules.
 * bIsSeraphveilControlled = true means VMapRevealManager ignores standard
 * reveal triggers until the story flag "SeraphveilAccess_<RegionID>" is set.
 * Players can still partially see the name and location, but all icons remain hidden.
 *
 * ASSET NAMING
 * ─────────────
 * Asset name: DA_MapRegion_<RegionID> (e.g. DA_MapRegion_Firstaria, DA_MapRegion_GlacierPass)
 *
 * GDD reference: § 3.5 — World Map, § 14 — Ley Beacon Network
 * Phase 38 — Map Reveal System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVMapRegionData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this map region.
     * Used by VMapRevealManager as the key in its region state TMap.
     * Must be unique across all DA_MapRegion_* assets — duplicates will
     * cause VMapRevealManager to log an error on initialization.
     *
     * Convention: PascalCase, no spaces (e.g. "Firstaria", "GlacierPass", "SunkenCoast").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Identity")
    FName RegionID;

    /**
     * Display name shown on the world map and in the region-reveal banner.
     * Shown as large text when the player fully reveals a new region.
     * Should be short enough to fit on a map label (< 24 characters recommended).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Identity")
    FText RegionName;

    /**
     * Short subtitle shown under the region name on the world map.
     * Typically the kingdom name, e.g. "Kingdom of Selmyra", "Seraphveil Territory".
     * Can be empty for unnamed wilderness regions.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Identity")
    FText RegionSubtitle;


    // ─────────────────────────────────────────────────────────────────────
    // REVEAL TRIGGERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The Ley Beacon ID that fully reveals this region when activated.
     * Matches the BeaconID on the AVDungeonCheckpointActor or world Ley Beacon actor
     * placed in this region's corresponding zone.
     *
     * When VWaystoneSubsystem::OnBeaconUnlocked fires with this ID,
     * VMapRevealManager upgrades this region to FullyRevealed.
     *
     * NAME_None = this region has no associated beacon (partial reveal only,
     * or revealed exclusively via Cartographer purchase or Explorer's Record).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Reveal")
    FName RevealedByBeaconID;

    /**
     * Quest flag that fully reveals this region when set.
     * Used by Explorer's Records — collectible lore items found in ruins and dungeons
     * that contain old cartography notes revealing a nearby region.
     *
     * When VQuestManager::GetFlag(RevealedByQuestFlag) returns non-zero,
     * VMapRevealManager upgrades this region to FullyRevealed.
     *
     * NAME_None = this region has no associated Explorer's Record.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Reveal")
    FName RevealedByQuestFlag;

    /**
     * The ZoneIDs that partially reveal this region when visited.
     * Visiting any zone in this list sets the region to PartiallyRevealed
     * (if not already better). Multiple zones can map to one region.
     *
     * VZoneManager::OnZoneTransitioned fires the zone visit; VMapRevealManager
     * checks this list to determine which region to partially reveal.
     *
     * Tip: use FName entries matching UVZoneData::ZoneID on the DA_Zone_* assets.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Reveal")
    TArray<FName> RevealedByZoneVisit;


    // ─────────────────────────────────────────────────────────────────────
    // CARTOGRAPHER PURCHASE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The CityID of the city whose Cartographer NPC sells this region's map section.
     * Must match a city FName from the VCityIDs namespace.
     *
     * When a Cartographer NPC sells this section (Blueprint calls
     * VMapRevealManager::PurchaseMapSection(RegionID)), VCurrencyManager
     * is charged CartographerCost gold and the region becomes FullyRevealed.
     *
     * NAME_None = no Cartographer sells this region (beacon/record reveal only).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Cartographer")
    FName CartographerCityID;

    /**
     * Gold cost for a Cartographer NPC to fully reveal this region.
     * Only relevant when CartographerCityID is set.
     * Must be > 0 if a Cartographer sells this section.
     *
     * Typical range: 150–800 gold depending on region size and remoteness.
     * Set to 0 only if this region is given free (story-granted map sections).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Cartographer",
              meta = (ClampMin = "0"))
    int32 CartographerCost = 0;


    // ─────────────────────────────────────────────────────────────────────
    // CONNECTIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * RegionIDs of map regions directly adjacent to this one.
     * VWorldMapWidget uses these to draw connecting road/path lines between
     * revealed regions. Roads between two regions are only drawn when BOTH
     * are at least PartiallyRevealed.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Connections")
    TArray<FName> ConnectedRegions;


    // ─────────────────────────────────────────────────────────────────────
    // SERAPHVEIL LOCK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * When true, this region is under Seraphveil control and its map content
     * stays hidden until the story flag "SeraphveilAccess_<RegionID>" is set
     * (via VQuestManager::SetFlag).
     *
     * Even with bIsSeraphveilControlled=true, the region label and a locked
     * icon (SeraphveilBlockedIcon from VMapDisplayData) can still be shown
     * to indicate the territory exists but is inaccessible. All location
     * pins and road connections remain hidden.
     *
     * The 7 Seraphveil Ley Beacons (inside Seraphveil territory) use this flag.
     * They cannot be activated until the story unlocks access.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Seraphveil")
    bool bIsSeraphveilControlled = false;


    // ─────────────────────────────────────────────────────────────────────
    // MAP DISPLAY POSITION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Normalized 2D position of this region's label on the world map canvas.
     * X = 0.0 (left edge) to 1.0 (right edge).
     * Y = 0.0 (top edge) to 1.0 (bottom edge).
     *
     * VWorldMapWidget uses this to place the region name text and the
     * fog/reveal overlay at the correct position on the map texture.
     * Set this by visually matching the position on the world map art.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Display",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    FVector2D MapLabelPosition = FVector2D(0.5f, 0.5f);

    /**
     * Normalized 2D bounds of the fog-of-war overlay for this region.
     * Min = top-left corner (X=left, Y=top) in normalized canvas space [0,1].
     * Max = bottom-right corner.
     *
     * VWorldMapWidget places a fog sprite within these bounds that fades when
     * the region is revealed. Most regions have non-overlapping bounds; adjacent
     * regions whose bounds overlap will blend naturally.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Display")
    FVector2D FogOverlayMin = FVector2D(0.4f, 0.4f);

    /** See FogOverlayMin. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Region|Display")
    FVector2D FogOverlayMax = FVector2D(0.6f, 0.6f);
};
