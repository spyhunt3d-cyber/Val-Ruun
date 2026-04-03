#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"         // EVKingdom, EVZoneType, EVWeatherType
#include "World/VZoneData.h"// UVZoneData field reference

/**
 * VAllZonesData.h
 *
 * Static const definitions for all zones and kingdoms in Valdruun.
 *
 * ZONE COUNTS
 * ────────────
 * 9 kingdoms × 3 zones each  = 27 overworld zones
 * 9 dungeon zones            =  9 dungeon zones
 * Total                      = 36 zones
 *
 * Note: Solanthi (Aethori capital — sky island that moves seasonally) is included
 * but flagged with bRequiresFlight; no standard path connection.
 *
 * ZONE ID CONVENTION
 * ───────────────────
 * Zone IDs: PascalCase matching the city/area name (e.g. "Firstaria", "DurmghalDeep")
 * Dungeon Zone IDs: Prefixed "DNG_" (e.g. "DNG_VethkarrUnderice")
 *
 * CITY IDs (VCityIDs namespace)
 * ──────────────────────────────
 * VCityIDs re-exports the same FName constants as zone IDs for cities.
 * Used by VNPCData.HomeCity and VFastTravelWidget. VNPCData.h references this namespace.
 *
 * USAGE
 * ──────
 * Content Browser assets: DA_Zone_<ZoneID>
 * e.g. DA_Zone_Firstaria, DA_Zone_DNG_VethkarrUnderice
 * VDataRegistry::GetZone(VZoneIDs::Selmyra::Firstaria) is the lookup pattern.
 *
 * GDD references:
 *   §2  — The Nine Kingdoms (city/zone descriptions)
 *   §7.1 — Map & Fast Travel (47 Ley Beacons, zone connections)
 *   §14 — Dungeon Zones (9 dungeon entries)
 */


// =============================================================================
// ZONE DEFINITION POD STRUCT
// =============================================================================

/**
 * FVZoneDef
 *
 * Plain-old-data mirror of UVZoneData for compile-time constant definitions.
 * StartingNullriftLevel: 0.0 = clean, 1.0 = fully corrupted. GDD §2 zone descriptions.
 * RequiredChapter: 0 = accessible from Prologue.
 * bHasLeyBeacon: whether this zone contains at least one Ley Beacon fast-travel point.
 */
struct FVZoneDef
{
    FName           ZoneID;
    EVKingdom       Kingdom             = EVKingdom::Selmyra;
    EVZoneType      ZoneType            = EVZoneType::City;
    float           StartingNullriftLevel = 0.0f;   // 0.0–1.0
    EVWeatherType   DefaultWeather      = EVWeatherType::Clear;
    int32           RequiredChapter     = 0;
    bool            bIsDungeon          = false;
    bool            bHasLeyBeacon       = true;
    bool            bIsSeraphveilControlled = false; // fast travel blocked
    const TCHAR*    DesignerNote;
};


// =============================================================================
// ZONE ID CONSTANTS + VCityIDs NAMESPACE
// =============================================================================

namespace VZoneIDs
{
    // ─── SELMYRA (Human — Central Fertile Plains) ─────────────────────────────
    // GDD §2 Selmyra: capital Fraterna, trade hub Traderna, starting city Firstaria
    namespace Selmyra
    {
        /** Starting city. First human settlement. Humble, historic, warm. GDD §2. */
        inline const FName Firstaria        = TEXT("Firstaria");

        /** Largest market in Valdruun. Crossroads of all kingdoms. GDD §2. */
        inline const FName Traderna         = TEXT("Traderna");

        /** Heart of government and trade academies. The diplomatic fulcrum. GDD §2. */
        inline const FName Fraterna         = TEXT("Fraterna");

        /**
         * Undercroft of Fraterna — Dungeon Zone 9.
         * Zone Warden: Lord Veilbound Caerus. Zone Lord: Null-Crowned Aspirant (SS). GDD §14.
         */
        inline const FName DNG_UndercroftFraterna = TEXT("DNG_UndercroftFraterna");
    }

    // ─── RIMVAEL ASCENDANCY (Ice — Northern Glacial Tundra) ───────────────────
    // GDD §2 Rimvael: capital Vethkarr carved into living glacier
    namespace Rimvael
    {
        /** Border crossing into Selmyra. Easternmost Rimvael city. GDD §2. */
        inline const FName Frostmark        = TEXT("Frostmark");

        /** Glacial coast trade port. Sea access to eastern kingdoms. GDD §2. */
        inline const FName Iceveil          = TEXT("Iceveil");

        /** Capital. Carved downward into a living glacier. Ancient. GDD §2. */
        inline const FName Vethkarr         = TEXT("Vethkarr");

        /**
         * Vethkarr Underice — Dungeon Zone 1.
         * Zone Warden: Ice Sentinel. Zone Lord: Frostmother Kaelveth (S). GDD §14.
         * Contains Memory Stone with Vethran-era Cascade mechanism coordinates.
         */
        inline const FName DNG_VethkarrUnderice = TEXT("DNG_VethkarrUnderice");
    }

    // ─── AETHORI CONCORDAT (Air — Sky Islands) ────────────────────────────────
    // GDD §2 Aethori: capital Solanthi drifts seasonally; Cloudfall descends for trade
    namespace Aethori
    {
        /** Permanent ground embassy. Most accessible Aethori city. GDD §2. */
        inline const FName Gusthaven        = TEXT("Gusthaven");

        /** Ground-level city, descends annually for trade. Seasonal schedule. GDD §2. */
        inline const FName Cloudfall        = TEXT("Cloudfall");

        /**
         * Capital sky island. Moves with seasonal wind currents.
         * bRequiresFlight=true — no standard path connection to ground zones.
         * GDD §2. RequiredChapter=4 (reached via Essa Windcall's personal quest).
         */
        inline const FName Solanthi         = TEXT("Solanthi");

        /**
         * Driftfall Sky Island — Dungeon Zone 2.
         * Secretly taken by the Seraphveil. Aethori don't know yet. GDD §2.
         * Zone Warden: Cloudbreak Sentry. Zone Lord: Veil Commander Solarath (S). GDD §14.
         * bIsSeraphveilControlled=true at discovery; cleared post-Syreth defeat.
         */
        inline const FName DNG_DriftfallSkyIsland = TEXT("DNG_DriftfallSkyIsland");
    }

    // ─── MAREN TIDAL COURT (Water — Eastern Coastline) ────────────────────────
    // GDD §2 Maren: capital Thymerel built into submerged canyon shelf
    namespace Maren
    {
        /** River-sea border city, shared with Selmyra. Trade hub. GDD §2. */
        inline const FName Shallowfen       = TEXT("Shallowfen");

        /** Reef platform trade city. Surface-level Maren commerce. GDD §2. */
        inline const FName Tidegate         = TEXT("Tidegate");

        /**
         * Capital. Built into a submerged canyon shelf.
         * Deep underwater — not directly accessible without Maren ally. GDD §2.
         * RequiredChapter=2.
         */
        inline const FName Thymerel         = TEXT("Thymerel");

        /**
         * The Sunken Wound — Dungeon Zone 3.
         * Massive Veil Gate in deep ocean trench. Tracked by Deep Regent. GDD §2.
         * Zone Warden: Abyssal Watcher. Zone Lord: The Deep Regent's Shadow (A). GDD §14.
         */
        inline const FName DNG_SunkenWound  = TEXT("DNG_SunkenWound");
    }

    // ─── EMBRAL DOMINION (Fire — Southern Volcanic Peninsula) ─────────────────
    // GDD §2 Embral: capital Korratheum suspended over a supervolcano
    namespace Embral
    {
        /** Mining outpost. Dangerous posting. Dangerous but rich. GDD §2. */
        inline const FName Cinderhollow     = TEXT("Cinderhollow");

        /** Southern fortress border city. Military presence. GDD §2. */
        inline const FName Scorchwall       = TEXT("Scorchwall");

        /**
         * Capital. Suspended over supervolcano on obsidian pillars.
         * RequiredChapter=5. Increasingly unstable as story progresses. GDD §2.
         */
        inline const FName Korratheum       = TEXT("Korratheum");

        /**
         * Cinderhollow Lower Vaults — Dungeon Zone 4.
         * Zone Warden: Null-Forged Golem. Zone Lord: Embral Ashen Emperor (A). GDD §14.
         * Archon Kael encounter location. True Ending dialogue fires here.
         */
        inline const FName DNG_CinderhollowVaults = TEXT("DNG_CinderhollowVaults");
    }

    // ─── DURMGHAL UNDERHOME (Earth/Dwarven — Central Mountain Range) ──────────
    // GDD §2 Durmghal: capital 7 concentric rings carved downward through mountain core
    namespace Durmghal
    {
        /** Furthest excavation. Near the world's mantle. Very deep. GDD §2. */
        inline const FName Deepvein         = TEXT("Deepvein");

        /** Only above-ground dwarven city. Primary trade hub. GDD §2. */
        inline const FName Irongate         = TEXT("Irongate");

        /**
         * Capital deep mine complex. 7 concentric rings.
         * RequiredChapter=2. Ring Seven Veil Gate "contained but not destroyed." GDD §2.
         */
        inline const FName DurmghalDeep     = TEXT("DurmghalDeep");

        /**
         * Ring Seven — Dungeon Zone 5.
         * The contained Veil Gate. Accidentally selling Nullrite-contaminated weapons. GDD §2.
         * Zone Warden: Deepvein Dreadnought. Zone Lord: The Veil Gate Itself (Unique). GDD §14.
         * Nullhunter deals triple damage to Veil Gate core. GDD §15 Morruth.
         */
        inline const FName DNG_RingSeven    = TEXT("DNG_RingSeven");
    }

    // ─── LÚMAVETH — THE ETERNAL BLOOM (Light/Fae — Western Highlands) ─────────
    // GDD §2 Lúmaveth: perpetual golden hour; flowers that never close
    namespace Lumaveth
    {
        /** Fae-human border city. Most accessible Lumaveth city. GDD §2. */
        inline const FName Dawnmere         = TEXT("Dawnmere");

        /**
         * Oldest sacred grove, older than memory.
         * Firstlight roots show Nullrift corruption — hidden by the Radiant Queen. GDD §2.
         * RequiredChapter=3. Access gate: Radiant Queen standing = Known+.
         */
        inline const FName TheFirstlight    = TEXT("TheFirstlight");

        /** Capital. Living palace of woven sunlight. RequiredChapter=3. GDD §2. */
        inline const FName LumavethPrime    = TEXT("LumavethPrime");

        /**
         * The Withering Grove — Dungeon Zone 6.
         * Zone Warden: Thorn Colossus. Zone Lord: Verdanis-Hollow (SS). GDD §14.
         * Spirit of Verdanis corrupted by Nullrift. Shadow weakness.
         */
        inline const FName DNG_WitheringGrove = TEXT("DNG_WitheringGrove");
    }

    // ─── NOXVAEL — THE HOLLOW THRONE (Shadow/Underground) ────────────────────
    // GDD §2 Noxvael: inverted city hanging from cavern ceiling
    namespace Noxvael
    {
        /**
         * Location known only to Umbrel. Hidden even from most Unveiled agents.
         * RequiredChapter=3, RequiredStanding=Known (Noxvael).
         */
        inline const FName Veilwatch        = TEXT("Veilwatch");

        /** Permanent twilight zone. Above-ground Noxvael presence. GDD §2. */
        inline const FName Duskfall         = TEXT("Duskfall");

        /**
         * Capital. Inverted city hanging from cavern ceiling.
         * RequiredChapter=3. The Unlit Monarch's domain.
         * Secretly fighting Seraphveil from here since first contact. GDD §2.
         */
        inline const FName NoxvaelDepths    = TEXT("NoxvaelDepths");

        /**
         * The Mirrored Deep — Dungeon Zone 7.
         * ALLIANCE zone — no Zone Warden. Zone Lord: The Unlit Monarch (alliance, not defeat). GDD §14.
         * Dialogue encounter replaces boss fight if player passed the 6-month assessment.
         */
        inline const FName DNG_MirroredDeep = TEXT("DNG_MirroredDeep");
    }

    // ─── FERAKHUL — THE LIVING NATION (Beastkin — Central-South Savanna/Jungle) ─
    // GDD §2 Ferakhul: Maulvast city grown into/around colossal ancient tree
    namespace Ferakhul
    {
        /** Sacred gathering plains. Multi-clan vote location. GDD §2. */
        inline const FName Pridefields      = TEXT("Pridefields");

        /** Coastal trade city. Most diverse in Valdruun. GDD §2. */
        inline const FName Thornreach       = TEXT("Thornreach");

        /** Capital. City grown into and around a colossal ancient tree. GDD §2. */
        inline const FName Maulvast         = TEXT("Maulvast");

        /**
         * Pridefields Ancient Grounds — Dungeon Zone 8.
         * Organized Riftborn pattern convergence. Something broadcasting Null frequency.
         * Zone Warden: Apex Riftborn. Zone Lord: The Void Herald (EX — NG+ preview). GDD §14.
         */
        inline const FName DNG_PridefieldsAncientGrounds = TEXT("DNG_PridefieldsAncientGrounds");
    }

} // namespace VZoneIDs


// =============================================================================
// CITY IDs — RE-EXPORT FOR VNPCData.HomeCity USAGE
// =============================================================================

/**
 * VCityIDs
 *
 * All playable cities as FName constants.
 * Referenced in VNPCData.h: "Use VCityIDs namespace constants (e.g. VCityIDs::Fraterna)."
 * This is a flat re-export of city-level zone IDs for easy use in NPC/shop/guild systems.
 */
namespace VCityIDs
{
    // Selmyra
    inline const FName Firstaria        = VZoneIDs::Selmyra::Firstaria;
    inline const FName Traderna         = VZoneIDs::Selmyra::Traderna;
    inline const FName Fraterna         = VZoneIDs::Selmyra::Fraterna;

    // Rimvael
    inline const FName Frostmark        = VZoneIDs::Rimvael::Frostmark;
    inline const FName Iceveil          = VZoneIDs::Rimvael::Iceveil;
    inline const FName Vethkarr         = VZoneIDs::Rimvael::Vethkarr;

    // Aethori
    inline const FName Gusthaven        = VZoneIDs::Aethori::Gusthaven;
    inline const FName Cloudfall        = VZoneIDs::Aethori::Cloudfall;
    inline const FName Solanthi         = VZoneIDs::Aethori::Solanthi;

    // Maren
    inline const FName Shallowfen       = VZoneIDs::Maren::Shallowfen;
    inline const FName Tidegate         = VZoneIDs::Maren::Tidegate;
    inline const FName Thymerel         = VZoneIDs::Maren::Thymerel;

    // Embral
    inline const FName Cinderhollow     = VZoneIDs::Embral::Cinderhollow;
    inline const FName Scorchwall       = VZoneIDs::Embral::Scorchwall;
    inline const FName Korratheum       = VZoneIDs::Embral::Korratheum;

    // Durmghal
    inline const FName Deepvein         = VZoneIDs::Durmghal::Deepvein;
    inline const FName Irongate         = VZoneIDs::Durmghal::Irongate;
    inline const FName DurmghalDeep     = VZoneIDs::Durmghal::DurmghalDeep;

    // Lumaveth
    inline const FName Dawnmere         = VZoneIDs::Lumaveth::Dawnmere;
    inline const FName TheFirstlight    = VZoneIDs::Lumaveth::TheFirstlight;
    inline const FName LumavethPrime    = VZoneIDs::Lumaveth::LumavethPrime;

    // Noxvael
    inline const FName Veilwatch        = VZoneIDs::Noxvael::Veilwatch;
    inline const FName Duskfall         = VZoneIDs::Noxvael::Duskfall;
    inline const FName NoxvaelDepths    = VZoneIDs::Noxvael::NoxvaelDepths;

    // Ferakhul
    inline const FName Pridefields      = VZoneIDs::Ferakhul::Pridefields;
    inline const FName Thornreach       = VZoneIDs::Ferakhul::Thornreach;
    inline const FName Maulvast         = VZoneIDs::Ferakhul::Maulvast;

} // namespace VCityIDs


// =============================================================================
// ZONE DEFAULT DEFINITIONS
// =============================================================================

/**
 * VZoneDefs
 *
 * One FVZoneDef per zone. Default values for each UVZoneData DataAsset.
 *
 * StartingNullriftLevel scale:
 *   0.0 = pristine / no corruption
 *   0.1–0.3 = early signs (ambient Riftborn)
 *   0.4–0.6 = visible corruption (NPCs react, weather distorted)
 *   0.7–0.9 = severe (Nullrift weather active, ley line instability)
 *   1.0 = fully corrupted (Seraphveil-controlled / The Hush)
 */
namespace VZoneDefs
{
    using namespace VZoneIDs;

    // ─── SELMYRA ──────────────────────────────────────────────────────────────

    /** Starting city. Small, historic. The Hush borders it. Nullrift: 0.15 (The Hush nearby). */
    inline constexpr FVZoneDef Firstaria     = { Selmyra::Firstaria,  EVKingdom::Selmyra, EVZoneType::City,    0.15f, EVWeatherType::Clear,  0, false, true, false, TEXT("Prologue start. The Hush dead forest borders it. GDD §2.") };

    /** Trade hub. Largest market. Moderate Nullrift from suppressed reports. */
    inline constexpr FVZoneDef Traderna      = { Selmyra::Traderna,   EVKingdom::Selmyra, EVZoneType::City,    0.10f, EVWeatherType::Clear,  1, false, true, false, TEXT("Crossroads market. Ch.1. GDD §2.") };

    /** Political center. Ceasefire secret. Two Veilbound in Royal Court. */
    inline constexpr FVZoneDef Fraterna      = { Selmyra::Fraterna,   EVKingdom::Selmyra, EVZoneType::City,    0.05f, EVWeatherType::Cloudy, 1, false, true, false, TEXT("Capital. Veiled Throne. Veilbound in court. GDD §2.") };

    /** Dungeon zone under Fraterna. Null corruption high. Seraphveil basement. */
    inline constexpr FVZoneDef DNG_UndercroftFraterna = { Selmyra::DNG_UndercroftFraterna, EVKingdom::Selmyra, EVZoneType::Dungeon, 0.80f, EVWeatherType::Clear, 5, true, true, false, TEXT("Zone 9 dungeon. Null-Crowned Aspirant. GDD §14.") };


    // ─── RIMVAEL ──────────────────────────────────────────────────────────────

    inline constexpr FVZoneDef Frostmark     = { Rimvael::Frostmark,  EVKingdom::Rimvael, EVZoneType::City,    0.10f, EVWeatherType::Snow,   1, false, true, false, TEXT("Border crossing. Prologue–Ch.1. GDD §2.") };
    inline constexpr FVZoneDef Iceveil       = { Rimvael::Iceveil,    EVKingdom::Rimvael, EVZoneType::City,    0.10f, EVWeatherType::Snow,   1, false, true, false, TEXT("Glacial coast trade. Extreme cold may repel Nullrift. GDD §2.") };
    inline constexpr FVZoneDef Vethkarr      = { Rimvael::Vethkarr,   EVKingdom::Rimvael, EVZoneType::City,    0.05f, EVWeatherType::Blizzard,6, false, true, false, TEXT("Capital glacier city. Frozen Sovereign. Ch.6. GDD §2.") };
    inline constexpr FVZoneDef DNG_VethkarrUnderice = { Rimvael::DNG_VethkarrUnderice, EVKingdom::Rimvael, EVZoneType::Dungeon, 0.50f, EVWeatherType::Blizzard, 6, true, true, false, TEXT("Zone 1 dungeon. Ice + Null. Memory Stone inside. GDD §14.") };


    // ─── AETHORI ──────────────────────────────────────────────────────────────

    inline constexpr FVZoneDef Gusthaven     = { Aethori::Gusthaven,  EVKingdom::Aethori, EVZoneType::City,    0.10f, EVWeatherType::Cloudy, 2, false, true, false, TEXT("Ground embassy. Permanent Aethori presence. GDD §2.") };
    inline constexpr FVZoneDef Cloudfall     = { Aethori::Cloudfall,  EVKingdom::Aethori, EVZoneType::City,    0.10f, EVWeatherType::Storm,  3, false, true, false, TEXT("Descends annually. Wind Post guild. GDD §2.") };
    inline constexpr FVZoneDef Solanthi      = { Aethori::Solanthi,   EVKingdom::Aethori, EVZoneType::City,    0.05f, EVWeatherType::Cloudy, 4, false, true, false, TEXT("Drifting capital. Seasonal movement. Requires flight. GDD §2.") };
    inline constexpr FVZoneDef DNG_DriftfallSkyIsland = { Aethori::DNG_DriftfallSkyIsland, EVKingdom::Aethori, EVZoneType::Dungeon, 0.90f, EVWeatherType::Storm, 3, true, true, true,  TEXT("Zone 2 dungeon. Seraphveil-controlled. Syreth boss. GDD §14.") };


    // ─── MAREN ────────────────────────────────────────────────────────────────

    inline constexpr FVZoneDef Shallowfen    = { Maren::Shallowfen,   EVKingdom::Maren,   EVZoneType::City,    0.15f, EVWeatherType::Rain,   1, false, true, false, TEXT("River-sea border. Selmyra shared. GDD §2.") };
    inline constexpr FVZoneDef Tidegate      = { Maren::Tidegate,     EVKingdom::Maren,   EVZoneType::City,    0.10f, EVWeatherType::Rain,   2, false, true, false, TEXT("Reef platform. Tidal Exchange guild. GDD §2.") };
    inline constexpr FVZoneDef Thymerel      = { Maren::Thymerel,     EVKingdom::Maren,   EVZoneType::City,    0.20f, EVWeatherType::Rain,   2, false, true, false, TEXT("Submerged canyon capital. Deep Regent's betrayal. GDD §2.") };
    inline constexpr FVZoneDef DNG_SunkenWound = { Maren::DNG_SunkenWound, EVKingdom::Maren, EVZoneType::Dungeon, 0.85f, EVWeatherType::Rain, 2, true, true, false, TEXT("Zone 3 dungeon. Deep ocean Veil Gate. GDD §14.") };


    // ─── EMBRAL ───────────────────────────────────────────────────────────────

    inline constexpr FVZoneDef Cinderhollow  = { Embral::Cinderhollow, EVKingdom::Embral, EVZoneType::City,    0.25f, EVWeatherType::Sandstorm, 3, false, true, false, TEXT("Dangerous mining outpost. Seraphveil deal nearby. GDD §2.") };
    inline constexpr FVZoneDef Scorchwall    = { Embral::Scorchwall,   EVKingdom::Embral, EVZoneType::City,    0.15f, EVWeatherType::Sandstorm, 4, false, true, false, TEXT("Southern fortress. Cinder Register guild. GDD §2.") };
    inline constexpr FVZoneDef Korratheum    = { Embral::Korratheum,   EVKingdom::Embral, EVZoneType::City,    0.30f, EVWeatherType::Sandstorm, 5, false, true, false, TEXT("Capital over supervolcano. Ashen Emperor. Instability growing. GDD §2.") };
    inline constexpr FVZoneDef DNG_CinderhollowVaults = { Embral::DNG_CinderhollowVaults, EVKingdom::Embral, EVZoneType::Dungeon, 0.80f, EVWeatherType::Sandstorm, 5, true, true, false, TEXT("Zone 4 dungeon. Archon Kael. True Ending dialogue. GDD §14.") };


    // ─── DURMGHAL ─────────────────────────────────────────────────────────────

    inline constexpr FVZoneDef Deepvein      = { Durmghal::Deepvein,  EVKingdom::Durmghal, EVZoneType::City,   0.30f, EVWeatherType::Fog,    2, false, false,false, TEXT("Deepest excavation. Near mantle. No surface sky. GDD §2.") };
    inline constexpr FVZoneDef Irongate      = { Durmghal::Irongate,  EVKingdom::Durmghal, EVZoneType::City,   0.20f, EVWeatherType::Cloudy, 2, false, true, false, TEXT("Only above-ground dwarven city. Stone Ledger guild. GDD §2.") };
    inline constexpr FVZoneDef DurmghalDeep  = { Durmghal::DurmghalDeep, EVKingdom::Durmghal, EVZoneType::City,0.35f, EVWeatherType::Fog,    2, false, false,false, TEXT("7-ring capital. Ring Seven contained Veil Gate. GDD §2.") };
    inline constexpr FVZoneDef DNG_RingSeven = { Durmghal::DNG_RingSeven, EVKingdom::Durmghal, EVZoneType::Dungeon, 0.75f, EVWeatherType::Fog, 2, true, true, false, TEXT("Zone 5 dungeon. The Veil Gate Itself boss. GDD §14.") };


    // ─── LUMAVETH ─────────────────────────────────────────────────────────────

    inline constexpr FVZoneDef Dawnmere      = { Lumaveth::Dawnmere,  EVKingdom::Lumaveth, EVZoneType::City,   0.10f, EVWeatherType::Clear,  3, false, true, false, TEXT("Fae-human border. Bloomwatch guild. Sylara home. GDD §2.") };
    inline constexpr FVZoneDef TheFirstlight = { Lumaveth::TheFirstlight,EVKingdom::Lumaveth,EVZoneType::SafeZone,0.40f,EVWeatherType::Clear, 3, false, true, false, TEXT("Oldest grove. Root Nullrift hidden by Queen. GDD §2.") };
    inline constexpr FVZoneDef LumavethPrime = { Lumaveth::LumavethPrime,EVKingdom::Lumaveth,EVZoneType::City,  0.10f, EVWeatherType::Clear,  3, false, true, false, TEXT("Woven sunlight palace capital. GDD §2.") };
    inline constexpr FVZoneDef DNG_WitheringGrove = { Lumaveth::DNG_WitheringGrove, EVKingdom::Lumaveth, EVZoneType::Dungeon, 0.85f, EVWeatherType::Fog, 4, true, true, false, TEXT("Zone 6 dungeon. Verdanis-Hollow (SS). Shadow weakness. GDD §14.") };


    // ─── NOXVAEL ──────────────────────────────────────────────────────────────

    inline constexpr FVZoneDef Veilwatch     = { Noxvael::Veilwatch,  EVKingdom::Noxvael, EVZoneType::SafeZone, 0.10f, EVWeatherType::Fog,   3, false, false,false, TEXT("Hidden location. Umbrel only. RequiredStanding=Known. GDD §2.") };
    inline constexpr FVZoneDef Duskfall      = { Noxvael::Duskfall,   EVKingdom::Noxvael, EVZoneType::City,   0.20f, EVWeatherType::Fog,    3, false, true, false, TEXT("Permanent twilight. Gray Lamp guild. GDD §2.") };
    inline constexpr FVZoneDef NoxvaelDepths = { Noxvael::NoxvaelDepths,EVKingdom::Noxvael,EVZoneType::City,  0.15f, EVWeatherType::Fog,    3, false, false,false, TEXT("Inverted capital cavern. Unlit Monarch. GDD §2.") };
    inline constexpr FVZoneDef DNG_MirroredDeep = { Noxvael::DNG_MirroredDeep, EVKingdom::Noxvael, EVZoneType::Dungeon, 0.50f, EVWeatherType::Fog, 3, true, true, false, TEXT("Zone 7 dungeon. Alliance encounter — no warden. GDD §14.") };


    // ─── FERAKHUL ─────────────────────────────────────────────────────────────

    inline constexpr FVZoneDef Pridefields   = { Ferakhul::Pridefields,EVKingdom::Ferakhul,EVZoneType::City,   0.20f, EVWeatherType::Clear,  4, false, true, false, TEXT("Sacred gathering plains. Multi-clan votes. GDD §2.") };
    inline constexpr FVZoneDef Thornreach    = { Ferakhul::Thornreach, EVKingdom::Ferakhul,EVZoneType::City,   0.15f, EVWeatherType::Clear,  4, false, true, false, TEXT("Coastal trade. Most diverse city. Pridepost guild. GDD §2.") };
    inline constexpr FVZoneDef Maulvast      = { Ferakhul::Maulvast,   EVKingdom::Ferakhul,EVZoneType::City,   0.25f, EVWeatherType::Clear,  4, false, true, false, TEXT("Capital. Ancient tree city. Great Alpha. GDD §2.") };
    inline constexpr FVZoneDef DNG_PridefieldsAncientGrounds = { Ferakhul::DNG_PridefieldsAncientGrounds, EVKingdom::Ferakhul, EVZoneType::Dungeon, 0.90f, EVWeatherType::Clear, 5, true, true, false, TEXT("Zone 8 dungeon. Void Herald (EX). Null frequency convergence. GDD §14.") };

} // namespace VZoneDefs
