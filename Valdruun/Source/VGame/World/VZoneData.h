#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"                         // EVKingdom, EVZoneType, EVWeatherType
#include "Sound/SoundBase.h"                // USoundBase
#include "World/VKingdomDisplayData.h"      // UVKingdomDisplayData (Patch K)
#include "VZoneData.generated.h"

// Forward declarations — avoids including full headers here; compile time stays short.
// Full headers are included by their respective manager .cpp files.
class UVDungeonData;
class UVZoneThreatData;   // Phase 72 — full header in VTacticalAdvisorSystem.cpp
class UVZoneAmbientData;  // Phase 76 — full header in VAmbientAudioManager.cpp

/**
 * UVZoneData
 *
 * A UDataAsset that defines a single zone on the continent of Valdruun.
 * One asset per zone — cities, overworld regions, dungeons, and boss arenas
 * all use this same class with different ZoneType values.
 *
 * VZoneManager keeps a registry of all zone assets and calls TransitionToZone()
 * by looking up the target zone's UVZoneData here.
 *
 * WHAT IS A ZONE?
 * ────────────────
 * A zone is one explorable area that the player is "in" at any given time.
 * Zone boundaries are crossed by walking through a door, entering a waystone,
 * or triggering a level-streaming boundary. Each zone:
 *   • Has a ZoneID (FName) that all subsystems use to identify it
 *   • Belongs to one Kingdom (or None for border territory)
 *   • Has a ZoneType that controls safe zone and time-pause rules
 *   • Starts with a given NullriftLevel when the player first visits
 *   • Has a default weather type that VWeatherSystem uses on entry
 *
 * Asset naming convention: DA_Zone_<ZoneID>
 *   Examples: DA_Zone_Firstaria, DA_Zone_GlacierPass, DA_Zone_DurmghalVault
 *
 * PATCH K FIELDS
 * ───────────────
 * KingdomDisplayData, ZonePortraitTexture, and ZoneTypeIcon are Phase 36
 * Patch K additions for display use in VZoneTransitionWidget and VWorldMapWidget.
 *
 * GDD reference: § 7 — Cities, § 9 — Dungeon Design Standards
 * Phase 36 — Zone & Level Manager (Patch K included)
 */
UCLASS(BlueprintType)
class VGAME_API UVZoneData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // CORE IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this zone. Used by all subsystems as the zone key:
     *   • VLeyLineSubsystem::GetZoneNullriftLevel(ZoneID)
     *   • VWeatherSystem::GetZoneWeather(ZoneID)
     *   • VWaystoneSubsystem::UnlockBeacon(ZoneID)
     *   • VQuestManager::SetFlag("FirstVisit_" + ZoneID)
     *
     * Use simple PascalCase without spaces: "Firstaria", "GlacierPass", "DurmghalVault".
     * Must be globally unique across all zone assets.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Identity")
    FName ZoneID = NAME_None;

    /**
     * Human-readable display name for the zone, shown on the zone transition card
     * and in the fast travel list. Keep short enough to fit on one line.
     * e.g. "Firstaria", "The Glacier Pass", "Durmghal Vault — Third Ring".
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Identity")
    FText ZoneName;

    /**
     * The kingdom this zone belongs to.
     * Determines music (VAudioManager::SetCurrentKingdom), default weather class,
     * and which UVKingdomDisplayData asset is shown on the transition card.
     * Use EVKingdom::None for neutral border zones between kingdoms.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Identity")
    EVKingdom Kingdom = EVKingdom::None;

    /**
     * The functional type of this zone.
     * Controls:
     *   • Whether enemies can spawn (City and SafeZone = no spawns)
     *   • Whether time pauses (Dungeon and BossArena = timeless)
     *   • Whether Nullrift passive damage is active (City and SafeZone = no damage)
     * See EVZoneType in VTypes.h for full rules per type.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Identity")
    EVZoneType ZoneType = EVZoneType::Overworld;


    // ─────────────────────────────────────────────────────────────────────
    // ENVIRONMENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The Nullrift corruption level when the player first enters this zone.
     * Normalized float: 0.0 = clean, 1.0 = fully corrupted (The Hush state).
     * After first visit, VLeyLineSubsystem manages the level independently —
     * it can increase (Null Anchors pulsing) or decrease (purification rituals).
     * Most overworld zones start at 0.0. Zones near Null Anchors start higher.
     *
     * See VLeyLineSubsystem.h for stage thresholds (0.25/0.50/0.75/1.00).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Environment",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float StartingNullriftLevel = 0.0f;

    /**
     * The default weather type when the player first enters this zone.
     * VZoneManager calls VWeatherSystem::SetZoneWeather(ZoneID, DefaultWeather)
     * on every zone entry. Weather can change later via world scripts and
     * the daily weather variation system.
     *
     * Phase 45 TODO: Replace with a full VWeatherData asset that defines a
     * weighted weather pool for this zone (e.g. 60% Clear, 30% Snow, 10% Blizzard
     * for a Rimvael mountain pass). Until then, this single value is used directly.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Environment")
    EVWeatherType DefaultWeather = EVWeatherType::Clear;

    /**
     * Zone-specific ambient music override.
     * When non-null, Blueprint should play this instead of (or layered over) the
     * kingdom's standard ambient track. Use for special zones that need unique
     * music regardless of which kingdom they're in (e.g. the Null Anchor ruins,
     * the Ley Line Nexus, the opening dungeon).
     *
     * If null: VAudioManager::SetCurrentKingdom() handles all music automatically.
     * If non-null: Blueprint reads this after OnZoneTransitioned fires and plays it.
     *
     * NOTE: Do NOT set this for normal city or overworld zones — let the kingdom
     * music system handle those. Only use for zones that explicitly need unique audio.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Environment")
    TObjectPtr<USoundBase> AmbientMusicOverride;

    /**
     * True if this zone is timeless — VTimeSubsystem pauses while the party
     * is inside. Should match ZoneType: all Dungeon and BossArena zones are
     * timeless. City and Overworld zones are NOT timeless.
     *
     * VZoneManager reads this flag (not ZoneType) for the time pause logic
     * to allow edge cases (e.g. a story dungeon that is technically a SafeZone
     * but still pauses time for narrative reasons).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Environment")
    bool bIsDungeon = false;


    // ─────────────────────────────────────────────────────────────────────
    // CONNECTIONS & ACCESS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * ZoneIDs of zones the player can travel to directly from this zone.
     * Used by VWorldMapWidget to draw connection lines between zones.
     * Does NOT gate actual travel — that is handled by level transitions.
     * e.g. Firstaria → { "GlacierPass", "NorthRoad", "RimvaelOutskirts" }
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Connections")
    TArray<FName> ConnectedZones;

    /**
     * This zone is locked until the story reaches at least this chapter number.
     * If RequiredChapter > VGameFlowManager::GetCurrentChapter(), VZoneManager
     * will refuse the transition and log a warning.
     * 0 = always available (starting zones, tutorial).
     * 1–10 = locked until that chapter is active.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Connections",
        meta = (ClampMin = "0", ClampMax = "10"))
    int32 RequiredChapter = 0;


    // ─────────────────────────────────────────────────────────────────────
    // PATCH K — DISPLAY DATA (Phase 36 Patch K)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The kingdom display data asset for this zone's kingdom.
     * VZoneTransitionWidget reads this to show the loading screen art, kingdom
     * name, subtitle, and accent colors during the zone transition fade.
     * Should match UVKingdomDisplayData::Kingdom == this zone's Kingdom field.
     * Leave null for EVKingdom::None zones (transition card shows generic art).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Display (Patch K)")
    TObjectPtr<UVKingdomDisplayData> KingdomDisplayData;

    /**
     * A portrait-style thumbnail for this zone, shown in the fast travel list
     * (VWorldMapWidget) and zone selection screens.
     * Typically a representative screenshot or concept art crop of the zone.
     * Recommended size: 256×144 px (16:9 crop).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Display (Patch K)")
    TObjectPtr<UTexture2D> ZonePortraitTexture;

    /**
     * A small icon representing the zone's type for use in UI lists.
     * City icon, dungeon icon, overworld icon — one per EVZoneType value.
     * Recommended size: 32×32 px, transparent background.
     * Blueprint selects the correct icon from this asset in the travel list slot.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Display (Patch K)")
    TObjectPtr<UTexture2D> ZoneTypeIcon;

    /**
     * The dungeon definition asset for this zone — only set when bIsDungeon = true.
     * VDungeonManager reads this to determine boss encounter data, Memory Stone IDs,
     * HiddenChestCount, and whether a Nullrift puzzle is required.
     *
     * Leave null for all non-dungeon zones (cities, overworld).
     * For dungeon zones, assign the matching DA_Dungeon_* asset
     * (e.g. DA_Dungeon_VethkarrUnderice for the Vethkarr Underice dungeon zone).
     * Added in Phase 37 — Dungeon Manager.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Dungeon (Phase 37)",
        meta = (EditCondition = "bIsDungeon"))
    TObjectPtr<UVDungeonData> DungeonData;

    /**
     * Optional tactical threat profile for this zone.
     * Assign the matching DA_Threat_<ZoneID> asset for all overworld and dungeon zones
     * that have combat encounters.
     *
     * Leave null for city and safe zones — VTacticalAdvisorSystem returns safe defaults
     * (ThreatLevel::Low, EVPartyMatchState::WellSuited) when this field is null.
     *
     * VTacticalAdvisorSystem reads this via its ZoneThreatDataRegistry, not directly —
     * callers should use VTacticalAdvisorSystem::GetZoneThreatData(ZoneID).
     *
     * Phase 72 — Companion Tactical Advisory
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Intelligence (Phase 72)")
    TObjectPtr<UVZoneThreatData> ThreatProfile;

    // ─────────────────────────────────────────────────────────────────────
    // AUDIO (Phase 76)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Ambient soundscape definition for this zone.
     * VAmbientAudioManager reads this asset when the player enters the zone
     * and begins playing the appropriate time-of-day loop and weather overlay.
     *
     * Assign the matching DA_ZoneAmbient_<ZoneID> asset to this field.
     * Leave null for zones with no ambient audio (boss arenas, loading screens).
     *
     * NOTE: This is separate from AmbientMusicOverride — AmbientMusicOverride
     * is a music track for special zones; AmbientData is the environmental
     * soundscape (wind, water, wildlife, crowds) that plays under the music.
     *
     * Phase 76 — Ambient Audio & World Audio Systems.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Audio (Phase 76)")
    TObjectPtr<UVZoneAmbientData> AmbientData;


    // ─────────────────────────────────────────────────────────────────────
    // UNDERWATER PROPERTIES (Phase 79)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if this zone is a fully underwater environment.
     * VUnderwaterZoneComponent reads this to confirm that entering the water arch
     * trigger puts the protagonist into swim state.
     *
     * Underwater zone IDs (GDD Phase 79):
     *   thymerel_approach, thymerel_city, sunken_wound_approach, sunken_wound_arena
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Underwater (Phase 79)")
    bool bIsUnderwater = false;

    /**
     * Visibility range in centimeters for the underwater fog post-process effect.
     * Blueprint post-process volume reads this on zone entry to set exponential fog density.
     * 0.0 = no visibility limit (thymerel_city air dome interior).
     * Typical murky approach water: 500–1500 cm.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Underwater (Phase 79)",
        meta = (EditCondition = "bIsUnderwater"))
    float UnderwaterVisibilityRange = 1000.0f;

    /**
     * Direction and magnitude of the underwater current for this zone.
     * Blueprint applies this as a persistent push force on the protagonist
     * during swim movement. FVector::ZeroVector = still water (no current).
     * sunken_wound_approach has a strong current pushing toward the gate.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Underwater (Phase 79)",
        meta = (EditCondition = "bIsUnderwater"))
    FVector UnderwaterCurrentDirection = FVector::ZeroVector;

    /**
     * Bioluminescence intensity for this underwater zone (0.0–1.0).
     * Blueprint reads this to modulate emissive particle intensity on sea-life actors.
     * 0.0 = none (sunken_wound_arena — Nullrift killed the light).
     * 1.0 = full glow (thymerel_city, tamed luminescent fauna).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Underwater (Phase 79)",
        meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bIsUnderwater"))
    float BioluminescenceLevel = 0.5f;


    // ─────────────────────────────────────────────────────────────────────
    // GUIDED TRAVERSAL (Phase 80)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if this zone contains one or more guided traversal paths
     * (VTraversalPath actors — lifts, rope bridges, wind currents, root climbs,
     * ice ledges, or shadow descents).
     *
     * VWorldMapWidget reads this to display a traversal-path icon on the zone
     * node. No gameplay gate — purely a UI affordance for the player.
     *
     * Zones that should have this set:
     *   • Any Durmghal zone with mine lifts (PathType = MineLift)
     *   • Aethori sky zones with wind currents (PathType = WindCurrent)
     *   • Lumaveth forest zones with root climbs (PathType = RootClimb)
     *   • Noxvael shadow zones (PathType = ShadowDescend)
     *   • Rimvael ice ledge zones (PathType = IceLedge)
     *
     * Phase 80 — Guided Traversal System
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Traversal (Phase 80)")
    bool bHasGuidedTraversal = false;


    // ─────────────────────────────────────────────────────────────────────
    // ELEMENTAL TERRAIN MODIFIERS (Phase 83)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Elemental modifiers active throughout this zone during combat.
     * VElementalTerrainSystem caches these on every zone transition.
     *
     * Effects per modifier type (constants in VGameConstants.h):
     *   FireZone  — 15% chance to apply Burn at the start of each enemy turn
     *   IceZone   — +1 movement cost when the player changes row (tactical penalty)
     *   NullZone  — NullriftStack applied every 3 turns to all party members
     *   WaterZone — +30% Water damage dealt; -20% Ice/Fire damage (condensation)
     *   EarthZone — +20% DEF for all combatants (fortified ground)
     *   LightZone — +15% healing effectiveness; Shadow enemies take -10% ATK
     *   ShadowZone— +20% critical hit chance for enemies; stealth-type enemies appear
     *
     * Leave empty for safe zones, cities, and standard overworld areas.
     * Multiple modifiers can be stacked (e.g. NullZone + ShadowZone for the Nullveil Rift).
     *
     * Phase 83 — Companion Exploration Abilities & World State Systems
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Elemental Terrain (Phase 83)")
    TArray<EVTerrainModifierType> TerrainModifiers;


    // ─────────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if this zone is safe — no enemy spawns and no Nullrift damage.
     * Both City and SafeZone types are safe. All other types (Overworld, Dungeon,
     * BossArena) are not safe by default.
     *
     * VZoneManager calls this after a transition to decide whether to suppress
     * VSpawnManager::SpawnAllEligibleVolumes() and Nullrift passive ticks.
     *
     * Note: A Dungeon *can* be safe if it is a story-safe zone (e.g. a Ley Line
     * sanctuary). In that case, set ZoneType = SafeZone and bIsDungeon = true.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    bool IsSafeZone() const
    {
        // City zones are always safe — no enemies, no Nullrift damage.
        // SafeZone type covers inns, camps, and rest points that are also safe.
        return ZoneType == EVZoneType::City || ZoneType == EVZoneType::SafeZone;
    }
};
