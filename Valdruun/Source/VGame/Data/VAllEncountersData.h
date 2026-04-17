#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"

/**
 * VAllEncountersData.h
 *
 * Static catalog of every named encounter in Valdruun.
 * Mirrors the VAllEnemiesData pattern: C++ provides typed FName constants
 * and a POD definition table; the actual UVEncounterData DataAssets are
 * created in the editor using DA_Encounter_<EncounterID> naming.
 *
 * USAGE IN CODE
 * ─────────────
 * VEncounterManager::InitiateEncounter(VEncounterIDs::Firstaria::TutorialWolves, BattleCenter);
 *
 * USAGE IN EDITOR
 * ───────────────
 * Create a UVEncounterData asset named DA_Encounter_<EncounterID> and fill in
 * the EnemyGroups array using the FVEncounterEntry.EnemyIDs and rows below.
 * VSpawnVolume's EncounterDataRef field should point to the matching asset.
 *
 * NAMING CONVENTION
 * ─────────────────
 * DA_Encounter_<ZoneID>_<DescriptiveName>
 * e.g. DA_Encounter_Firstaria_TutorialWolves
 *      DA_Encounter_DNG_VethkarrUnderice_ArchonValdris
 *
 * GDD references:
 *   §13 — Enemy Classes (field encounter types)
 *   §14 — Dungeon Zones & Bosses
 *   §15 — The Seven Veil Archons
 *   §16 — Tutorial Zone (Firstaria)
 */


// =============================================================================
// ENCOUNTER DEFINITION POD STRUCT
// =============================================================================

/**
 * FVEncounterEntry
 *
 * Designer-facing summary of one encounter definition.
 * This is a reference table for filling in UVEncounterData DataAssets —
 * it is NOT loaded at runtime. Code references EncounterID only.
 *
 * EnemyIDs: up to 4 entries; each maps to one FVEnemyGroup in the DataAsset.
 *   Format: "EnemyID × Count (Row)" — e.g. "HollowWolf × 2 (Vanguard)"
 * AmbushChance: base probability enemies act first (0.0 = never, 1.0 = always).
 *   Night bonus (+0.25) is added by VEncounterManager on top of this.
 * bBossEncounter: if true, boss camera + boss music flags are set.
 * bShowFormation: if true, VFormationWidget is shown before combat starts.
 * RequiredChapter: earliest chapter this encounter can trigger.
 */
struct FVEncounterEntry
{
    FName           EncounterID;
    FName           ZoneID;                     // zone where this encounter lives
    float           AmbushChance     = 0.0f;
    bool            bBossEncounter   = false;
    bool            bShowFormation   = false;   // show formation screen before fight
    int32           RequiredChapter  = 1;
    const TCHAR*    EnemyGroup0;                // "EnemyID × Count (Row)"
    const TCHAR*    EnemyGroup1      = nullptr; // nullptr = not used
    const TCHAR*    EnemyGroup2      = nullptr;
    const TCHAR*    EnemyGroup3      = nullptr;
    const TCHAR*    DesignerNote;
};


// =============================================================================
// ENCOUNTER ID CONSTANTS
// =============================================================================

namespace VEncounterIDs
{
    // ─── FIRSTARIA (Tutorial / Selmyra Kingdom) ───────────────────────────
    namespace Firstaria
    {
        /** First combat encounter. One wolf. No shields. GDD §16. */
        inline const FName TutorialWolves   = TEXT("Encounter_Firstaria_TutorialWolves");

        /** Second overworld encounter. 2 wolves + 1 stag. Chapter 1. */
        inline const FName ForestPatrol     = TEXT("Encounter_Firstaria_ForestPatrol");

        /** Veilbound scouting party. Triggers after Quest 1 (Smoke on the Ridge). */
        inline const FName VBScoutAmbush    = TEXT("Encounter_Firstaria_VBScoutAmbush");
    }

    // ─── TRADERNA ─────────────────────────────────────────────────────────
    namespace Traderna
    {
        /** Common roadside encounter. 3 hollow stags. Chapter 1–2. */
        inline const FName StagHerd         = TEXT("Encounter_Traderna_StagHerd");

        /** Veilbound patrol guarding the northern road. Chapter 2+. */
        inline const FName VBRoadPatrol     = TEXT("Encounter_Traderna_VBRoadPatrol");
    }

    // ─── RIMVAEL ──────────────────────────────────────────────────────────
    namespace Rimvael
    {
        /** Overworld Glassback Bear encounter. Chapter 2+. */
        inline const FName GlassbackPack    = TEXT("Encounter_Rimvael_GlassbackPack");

        /** Dungeon encounter — pre-Warden gatekeepers. Chapter 3. */
        inline const FName IceCrystalGuards = TEXT("Encounter_DNG_VethkarrUnderice_IceCrystalGuards");

        /** Zone 1 Warden. IceSentinel. Boss encounter. GDD §14. */
        inline const FName IceSentinel      = TEXT("Encounter_DNG_VethkarrUnderice_IceSentinel");

        /** Zone 1 Lord. Frostmother Kaelveth. 3-phase boss. GDD §14. */
        inline const FName FrostmotherKaelveth = TEXT("Encounter_DNG_VethkarrUnderice_FrostmotherKaelveth");

        /** Archon 1. Valdris. S-tier. Formation screen shown. GDD §15. */
        inline const FName ArchonValdris    = TEXT("Encounter_DNG_VethkarrUnderice_ArchonValdris");
    }

    // ─── AETHORI ──────────────────────────────────────────────────────────
    namespace Aethori
    {
        /** Plague crows — airspace encounter. Chapter 2+. */
        inline const FName PlagueFlock      = TEXT("Encounter_Aethori_PlagueFlock");

        /** Veilbound cultist patrol in Gusthaven. Chapter 3+. */
        inline const FName CultistRitual    = TEXT("Encounter_Aethori_CultistRitual");

        /** Zone 2 Warden. CloudbreakSentry. Boss encounter. GDD §14. */
        inline const FName CloudbreakSentry = TEXT("Encounter_DNG_DriftfallSkyIsland_CloudbreakSentry");

        /** Zone 2 Lord. VeilCommanderSolarath. S-tier. 3-phase. GDD §14. */
        inline const FName VeilCommanderSolarath = TEXT("Encounter_DNG_DriftfallSkyIsland_VeilCommanderSolarath");

        /** Archon 2. Syreth. S-tier. Formation screen shown. GDD §15. */
        inline const FName ArchonSyreth     = TEXT("Encounter_DNG_DriftfallSkyIsland_ArchonSyreth");
    }

    // ─── MAREN ────────────────────────────────────────────────────────────
    namespace Maren
    {
        /** Tide Wraiths on coastal approach. Chapter 2+. High ambush chance at night. */
        inline const FName CoastalWraiths   = TEXT("Encounter_Maren_CoastalWraiths");

        /** Zone 3 Warden. AbyssalWatcher. Boss encounter. GDD §14. */
        inline const FName AbyssalWatcher   = TEXT("Encounter_DNG_SunkenWound_AbyssalWatcher");

        /** Zone 3 Lord. DeepRegentsShadow. A-tier. 2-phase. GDD §14. */
        inline const FName DeepRegentsShadow = TEXT("Encounter_DNG_SunkenWound_DeepRegentsShadow");

        /** Archon 3. Thessan. S-tier. Formation screen shown. GDD §15. */
        inline const FName ArchonThessan    = TEXT("Encounter_DNG_SunkenWound_ArchonThessan");
    }

    // ─── EMBRAL ───────────────────────────────────────────────────────────
    namespace Embral
    {
        /** Ashwolves patrolling Scorchwall approach. Chapter 2+. */
        inline const FName AshwolfPack      = TEXT("Encounter_Embral_AshwolfPack");

        /** Mixed Riftborn + Veilbound assault. Chapter 3+. */
        inline const FName CultistFireRitual = TEXT("Encounter_Embral_CultistFireRitual");

        /** Zone 4 Warden. NullForgedGolem. Boss encounter. GDD §14. */
        inline const FName NullForgedGolem  = TEXT("Encounter_DNG_CinderhollowVaults_NullForgedGolem");

        /** Zone 4 Lord. EmbralAshenEmperor. A-tier. 3-phase. Drops Kael's Ember. GDD §14. */
        inline const FName EmbralAshenEmperor = TEXT("Encounter_DNG_CinderhollowVaults_EmbralAshenEmperor");

        /** Archon 4. Kael. S-tier. Formation screen shown. GDD §15. */
        inline const FName ArchonKael       = TEXT("Encounter_DNG_CinderhollowVaults_ArchonKael");
    }

    // ─── DURMGHAL ─────────────────────────────────────────────────────────
    namespace Durmghal
    {
        /** VB Knights guarding deepvein passage. Chapter 4+. */
        inline const FName KnightGatekeepers = TEXT("Encounter_Durmghal_KnightGatekeepers");

        /** Zone 5 Warden. DeepveinDreadnought. Boss encounter. GDD §14. */
        inline const FName DeepveinDreadnought = TEXT("Encounter_DNG_RingSeven_DeepveinDreadnought");

        /** Zone 5 Lord. TheVeilGateItself. S-tier. Nullhunter mechanic. GDD §14. */
        inline const FName TheVeilGateItself = TEXT("Encounter_DNG_RingSeven_TheVeilGateItself");

        /** Archon 5. Morruth. S-tier. Formation screen shown. GDD §15. */
        inline const FName ArchonMorruth    = TEXT("Encounter_DNG_RingSeven_ArchonMorruth");
    }

    // ─── LUMAVETH ─────────────────────────────────────────────────────────
    namespace Lumaveth
    {
        /** Veilbound Cultist ambush in the Withering Grove approach. Chapter 4+. */
        inline const FName GroveAmbush      = TEXT("Encounter_Lumaveth_GroveAmbush");

        /** Zone 6 Warden. ThornColossus. Boss encounter. GDD §14. */
        inline const FName ThornColossus    = TEXT("Encounter_DNG_WitheringGrove_ThornColossus");

        /** Zone 6 Lord. VerdanisHollow. SS-tier. 3-phase. GDD §14. */
        inline const FName VerdanisHollow   = TEXT("Encounter_DNG_WitheringGrove_VerdanisHollow");

        /** Archon 6. Elareth. S-tier. Formation screen shown. GDD §15. */
        inline const FName ArchonElareth    = TEXT("Encounter_DNG_WitheringGrove_ArchonElareth");
    }

    // ─── NOXVAEL ──────────────────────────────────────────────────────────
    namespace Noxvael
    {
        /** NullSeraph patrol in Veilwatch approach. Chapter 5+. */
        inline const FName NullSeraphPatrol  = TEXT("Encounter_Noxvael_NullSeraphPatrol");

        /**
         * Zone 7 Lord. TheUnlitMonarch. A-tier.
         * ALLIANCE ENCOUNTER — bBossEncounter = false; resolved via dialogue.
         * Combat only triggers if the player attacks first. GDD §14.
         */
        inline const FName UnlitMonarchAlliance = TEXT("Encounter_DNG_MirroredDeep_UnlitMonarchAlliance");

        /** Archon 7. Voryn. S-tier. Formation screen shown. Final Archon. GDD §15. */
        inline const FName ArchonVoryn      = TEXT("Encounter_DNG_MirroredDeep_ArchonVoryn");
    }

    // ─── FERAKHUL ─────────────────────────────────────────────────────────
    namespace Ferakhul
    {
        /** MirrorSeraph + VeilChoir formation. Chapter 6+. */
        inline const FName SeraphFormation  = TEXT("Encounter_Ferakhul_SeraphFormation");

        /** Zone 8 Warden. ApexRiftborn. Boss encounter. GDD §14. */
        inline const FName ApexRiftborn     = TEXT("Encounter_DNG_PridefieldsAncientGrounds_ApexRiftborn");

        /** Zone 8 Lord. VoidHerald. EX-tier. 3-phase NG+ preview. GDD §14/22. */
        inline const FName VoidHerald       = TEXT("Encounter_DNG_PridefieldsAncientGrounds_VoidHerald");
    }

    // ─── SELMYRA (Fraterna / Undercroft) ──────────────────────────────────
    namespace Selmyra
    {
        /** JudgmentSeraph + NullSeraph escort. Chapter 7+. */
        inline const FName JudgmentEscort   = TEXT("Encounter_Fraterna_JudgmentEscort");

        /** Zone 9 Warden. LordVeilboundCaerus. Boss encounter. GDD §14. */
        inline const FName LordVeilboundCaerus = TEXT("Encounter_DNG_UndercroftFraterna_LordVeilboundCaerus");

        /** Zone 9 Lord. NullCrownedAspirant. SS-tier. 3-phase. GDD §14. */
        inline const FName NullCrownedAspirant = TEXT("Encounter_DNG_UndercroftFraterna_NullCrownedAspirant");
    }

} // namespace VEncounterIDs


// =============================================================================
// ENCOUNTER DEFINITIONS
// =============================================================================

/**
 * VEncounterDefs
 *
 * One FVEncounterEntry per encounter.
 * Columns: EncounterID, ZoneID, AmbushChance, bBoss, bFormation, RequiredChapter,
 *          EnemyGroup0 … EnemyGroup3, DesignerNote.
 */
namespace VEncounterDefs
{
    using namespace VEncounterIDs;

    // ─── FIRSTARIA ────────────────────────────────────────────────────────

    inline const FVEncounterEntry TutorialWolves = {
        Firstaria::TutorialWolves, TEXT("Firstaria"),
        0.0f, false, false, 1,
        TEXT("HollowWolf × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Tutorial fight. Safe zone — no ambush, no shields. GDD §16.")
    };

    inline const FVEncounterEntry ForestPatrol = {
        Firstaria::ForestPatrol, TEXT("Firstaria"),
        0.10f, false, false, 1,
        TEXT("HollowWolf × 2 (Vanguard)"),
        TEXT("HollowStag × 1 (Rearguard)"),
        nullptr, nullptr,
        TEXT("Second encounter. Introduces multi-enemy row positioning. Ch.1.")
    };

    inline const FVEncounterEntry VBScoutAmbush = {
        Firstaria::VBScoutAmbush, TEXT("Firstaria"),
        0.30f, false, false, 1,
        TEXT("VB_Scout × 2 (Vanguard)"),
        TEXT("VB_Scout × 1 (Mid)"),
        nullptr, nullptr,
        TEXT("Post-Quest1 ambush. Introduces Null shields. Ch.1.")
    };

    // ─── TRADERNA ─────────────────────────────────────────────────────────

    inline const FVEncounterEntry StagHerd = {
        Traderna::StagHerd, TEXT("Traderna"),
        0.10f, false, false, 1,
        TEXT("HollowStag × 3 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Bread-and-butter early overworld fight. Ch.1–2.")
    };

    inline const FVEncounterEntry VBRoadPatrol = {
        Traderna::VBRoadPatrol, TEXT("Traderna"),
        0.20f, false, false, 2,
        TEXT("VB_Scout × 2 (Vanguard)"),
        TEXT("VB_Cultist × 1 (Rearguard)"),
        nullptr, nullptr,
        TEXT("Introduces Cultist NullriftStack threat. Ch.2+.")
    };

    // ─── RIMVAEL ──────────────────────────────────────────────────────────

    inline const FVEncounterEntry GlassbackPack = {
        Rimvael::GlassbackPack, TEXT("Rimvael_Frostmark"),
        0.10f, false, false, 2,
        TEXT("GlassbackBear × 1 (Vanguard)"),
        TEXT("HollowStag × 2 (Mid)"),
        nullptr, nullptr,
        TEXT("Tanks + adds formation. Tests break system on 2-shield bear. Ch.2+.")
    };

    inline const FVEncounterEntry IceCrystalGuards = {
        Rimvael::IceCrystalGuards, TEXT("DNG_VethkarrUnderice"),
        0.15f, false, false, 3,
        TEXT("GlassbackBear × 1 (Vanguard)"),
        TEXT("VB_Scout × 2 (Rearguard)"),
        nullptr, nullptr,
        TEXT("Dungeon gatekeepers before Warden. Ch.3.")
    };

    inline const FVEncounterEntry IceSentinel = {
        Rimvael::IceSentinel, TEXT("DNG_VethkarrUnderice"),
        0.0f, true, false, 3,
        TEXT("WRD_IceSentinel × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 1 Warden. C-tier sub-boss. No formation screen. GDD §14.")
    };

    inline const FVEncounterEntry FrostmotherKaelveth = {
        Rimvael::FrostmotherKaelveth, TEXT("DNG_VethkarrUnderice"),
        0.0f, true, true, 3,
        TEXT("LRD_FrostmotherKaelveth × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 1 Lord. S-tier. 3 phases. Formation screen before fight. GDD §14.")
    };

    inline const FVEncounterEntry ArchonValdris = {
        Rimvael::ArchonValdris, TEXT("DNG_VethkarrUnderice"),
        0.0f, true, true, 4,
        TEXT("ARCH_Valdris × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Archon 1. 5 shields. Resonance Disc mechanic required. GDD §15.")
    };

    // ─── AETHORI ──────────────────────────────────────────────────────────

    inline const FVEncounterEntry PlagueFlock = {
        Aethori::PlagueFlock, TEXT("Aethori_Gusthaven"),
        0.25f, false, false, 2,
        TEXT("PlagueCrow × 3 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("High ambush chance at night. Blind spam formation. Ch.2+.")
    };

    inline const FVEncounterEntry CultistRitual = {
        Aethori::CultistRitual, TEXT("Aethori_Gusthaven"),
        0.15f, false, false, 3,
        TEXT("VB_Cultist × 2 (Mid)"),
        TEXT("VB_Scout × 1 (Vanguard)"),
        nullptr, nullptr,
        TEXT("Cultists chanting — interruptible if party acts first. Ch.3+.")
    };

    inline const FVEncounterEntry CloudbreakSentry = {
        Aethori::CloudbreakSentry, TEXT("DNG_DriftfallSkyIsland"),
        0.0f, true, false, 3,
        TEXT("WRD_CloudbreakSentry × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 2 Warden. Fast air attacker — focus breaks quickly. GDD §14.")
    };

    inline const FVEncounterEntry VeilCommanderSolarath = {
        Aethori::VeilCommanderSolarath, TEXT("DNG_DriftfallSkyIsland"),
        0.0f, true, true, 4,
        TEXT("LRD_VeilCommanderSolarath × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 2 Lord. 4 Null shields. S-tier. 3 phases. GDD §14.")
    };

    inline const FVEncounterEntry ArchonSyreth = {
        Aethori::ArchonSyreth, TEXT("DNG_DriftfallSkyIsland"),
        0.0f, true, true, 4,
        TEXT("ARCH_Syreth × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Archon 2. Fastest Archon (SPD 20). Earth anchors movement. GDD §15.")
    };

    // ─── MAREN ────────────────────────────────────────────────────────────

    inline const FVEncounterEntry CoastalWraiths = {
        Maren::CoastalWraiths, TEXT("Maren_Shallowfen"),
        0.20f, false, false, 2,
        TEXT("TideWraith × 2 (Vanguard)"),
        TEXT("TideWraith × 1 (Rearguard)"),
        nullptr, nullptr,
        TEXT("Night ambush threat. Slow application pressure. Ch.2+.")
    };

    inline const FVEncounterEntry AbyssalWatcher = {
        Maren::AbyssalWatcher, TEXT("DNG_SunkenWound"),
        0.0f, true, false, 3,
        TEXT("WRD_AbyssalWatcher × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 3 Warden. Water MAG specialist. GDD §14.")
    };

    inline const FVEncounterEntry DeepRegentsShadow = {
        Maren::DeepRegentsShadow, TEXT("DNG_SunkenWound"),
        0.0f, true, true, 4,
        TEXT("LRD_DeepRegentsShadow × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 3 Lord. A-tier. Mirror projection. 2 phases. GDD §14.")
    };

    inline const FVEncounterEntry ArchonThessan = {
        Maren::ArchonThessan, TEXT("DNG_SunkenWound"),
        0.0f, true, true, 5,
        TEXT("ARCH_Thessan × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Archon 3. Mirror copies of party. Fire+Wind combo breaks form. GDD §15.")
    };

    // ─── EMBRAL ───────────────────────────────────────────────────────────

    inline const FVEncounterEntry AshwolfPack = {
        Embral::AshwolfPack, TEXT("Embral_Scorchwall"),
        0.15f, false, false, 2,
        TEXT("Ashwolf × 2 (Vanguard)"),
        TEXT("Ashwolf × 1 (Mid)"),
        nullptr, nullptr,
        TEXT("Fast fire-type wolves. Water skills encouraged. Ch.2+.")
    };

    inline const FVEncounterEntry CultistFireRitual = {
        Embral::CultistFireRitual, TEXT("Embral_Korratheum"),
        0.20f, false, false, 3,
        TEXT("VB_Cultist × 2 (Mid)"),
        TEXT("Ashwolf × 1 (Vanguard)"),
        nullptr, nullptr,
        TEXT("Mixed Riftborn + Veilbound. Cultist NullriftStack while wolf attacks. Ch.3+.")
    };

    inline const FVEncounterEntry NullForgedGolem = {
        Embral::NullForgedGolem, TEXT("DNG_CinderhollowVaults"),
        0.0f, true, false, 3,
        TEXT("WRD_NullForgedGolem × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 4 Warden. Slowest Warden; 3 Null shields. Earth breaks. GDD §14.")
    };

    inline const FVEncounterEntry EmbralAshenEmperor = {
        Embral::EmbralAshenEmperor, TEXT("DNG_CinderhollowVaults"),
        0.0f, true, true, 4,
        TEXT("LRD_EmbralAshenEmperor × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 4 Lord. Drops Kael's Ember (True Ending path). 3 phases. GDD §14.")
    };

    inline const FVEncounterEntry ArchonKael = {
        Embral::ArchonKael, TEXT("DNG_CinderhollowVaults"),
        0.0f, true, true, 5,
        TEXT("ARCH_Kael × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Archon 4. Fire becomes self-weakness in Phase 3. True Ending dialogue path. GDD §15.")
    };

    // ─── DURMGHAL ─────────────────────────────────────────────────────────

    inline const FVEncounterEntry KnightGatekeepers = {
        Durmghal::KnightGatekeepers, TEXT("Durmghal_Deepvein"),
        0.15f, false, false, 4,
        TEXT("VB_Knight × 2 (Vanguard)"),
        TEXT("VB_Cultist × 1 (Rearguard)"),
        nullptr, nullptr,
        TEXT("Heavy vanguard + support caster. Teaches column priority. Ch.4+.")
    };

    inline const FVEncounterEntry DeepveinDreadnought = {
        Durmghal::DeepveinDreadnought, TEXT("DNG_RingSeven"),
        0.0f, true, false, 4,
        TEXT("WRD_DeepveinDreadnought × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 5 Warden. Heaviest Warden; Air breaks. GDD §14.")
    };

    inline const FVEncounterEntry TheVeilGateItself = {
        Durmghal::TheVeilGateItself, TEXT("DNG_RingSeven"),
        0.0f, true, true, 5,
        TEXT("LRD_TheVeilGateItself × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 5 Lord. Environmental boss; Nullhunter triple damage to core. 3 phases. GDD §14.")
    };

    inline const FVEncounterEntry ArchonMorruth = {
        Durmghal::ArchonMorruth, TEXT("DNG_RingSeven"),
        0.0f, true, true, 5,
        TEXT("ARCH_Morruth × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Archon 5. Highest HP/DEF Archon. Phase 2 Null Core = Nullhunter 3x window. GDD §15.")
    };

    // ─── LUMAVETH ─────────────────────────────────────────────────────────

    inline const FVEncounterEntry GroveAmbush = {
        Lumaveth::GroveAmbush, TEXT("Lumaveth_Dawnmere"),
        0.25f, false, false, 4,
        TEXT("VB_Cultist × 2 (Vanguard)"),
        TEXT("VB_Knight × 1 (Vanguard)"),
        nullptr, nullptr,
        TEXT("High ambush chance — chapter 4 difficulty spike. Ch.4+.")
    };

    inline const FVEncounterEntry ThornColossus = {
        Lumaveth::ThornColossus, TEXT("DNG_WitheringGrove"),
        0.0f, true, false, 4,
        TEXT("WRD_ThornColossus × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 6 Warden. Light/Null hybrid. Shadow breaks. GDD §14.")
    };

    inline const FVEncounterEntry VerdanisHollow = {
        Lumaveth::VerdanisHollow, TEXT("DNG_WitheringGrove"),
        0.0f, true, true, 5,
        TEXT("LRD_VerdanisHollow × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 6 Lord. SS-tier. Light-inversion mechanic. 5 Null shields. 3 phases. GDD §14.")
    };

    inline const FVEncounterEntry ArchonElareth = {
        Lumaveth::ArchonElareth, TEXT("DNG_WitheringGrove"),
        0.0f, true, true, 6,
        TEXT("ARCH_Elareth × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Archon 6. Phase 2 heals on Light damage. Shadow is the only safe element. GDD §15.")
    };

    // ─── NOXVAEL ──────────────────────────────────────────────────────────

    inline const FVEncounterEntry NullSeraphPatrol = {
        Noxvael::NullSeraphPatrol, TEXT("Noxvael_Veilwatch"),
        0.20f, false, false, 5,
        TEXT("SV_NullSeraph × 2 (Vanguard)"),
        TEXT("SV_VeilChoir × 1 (Rearguard)"),
        nullptr, nullptr,
        TEXT("Soldier + choir formation. Choir must die first or Paranoia/Dizzy chain. Ch.5+.")
    };

    inline const FVEncounterEntry UnlitMonarchAlliance = {
        Noxvael::UnlitMonarchAlliance, TEXT("DNG_MirroredDeep"),
        0.0f, false, true, 6,
        TEXT("LRD_TheUnlitMonarch × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("ALLIANCE encounter — dialogue resolution. Combat only if player attacks. bBoss = false by design. GDD §14.")
    };

    inline const FVEncounterEntry ArchonVoryn = {
        Noxvael::ArchonVoryn, TEXT("DNG_MirroredDeep"),
        0.0f, true, true, 7,
        TEXT("ARCH_Voryn × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Archon 7. Copies all party skills. Half-race dual-ability is the blind spot. Final Archon. GDD §15.")
    };

    // ─── FERAKHUL ─────────────────────────────────────────────────────────

    inline const FVEncounterEntry SeraphFormation = {
        Ferakhul::SeraphFormation, TEXT("Ferakhul_Pridefields"),
        0.20f, false, false, 6,
        TEXT("SV_MirrorSeraph × 1 (Vanguard)"),
        TEXT("SV_VeilChoir × 1 (Rearguard)"),
        TEXT("SV_NullSeraph × 1 (Mid)"),
        nullptr,
        TEXT("3-enemy Seraphveil formation. Mirror + choir + soldier coordination. Ch.6+.")
    };

    inline const FVEncounterEntry ApexRiftborn = {
        Ferakhul::ApexRiftborn, TEXT("DNG_PridefieldsAncientGrounds"),
        0.0f, true, false, 6,
        TEXT("WRD_ApexRiftborn × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 8 Warden. Nullrift aura applies NullriftStack each turn. GDD §14.")
    };

    inline const FVEncounterEntry VoidHerald = {
        Ferakhul::VoidHerald, TEXT("DNG_PridefieldsAncientGrounds"),
        0.0f, true, true, 7,
        TEXT("LRD_VoidHerald × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 8 Lord. EX-tier. First EX preview for NG+ Gauntlet. 5 shields. 3 phases. GDD §14/22.")
    };

    // ─── SELMYRA ──────────────────────────────────────────────────────────

    inline const FVEncounterEntry JudgmentEscort = {
        Selmyra::JudgmentEscort, TEXT("Fraterna"),
        0.15f, false, false, 7,
        TEXT("SV_JudgmentSeraph × 1 (Vanguard)"),
        TEXT("SV_NullSeraph × 1 (Mid)"),
        nullptr, nullptr,
        TEXT("SS-tier elite + escort. JudgmentSeraph 2-phase sub-boss. Ch.7+.")
    };

    inline const FVEncounterEntry LordVeilboundCaerus = {
        Selmyra::LordVeilboundCaerus, TEXT("DNG_UndercroftFraterna"),
        0.0f, true, false, 7,
        TEXT("WRD_LordVeilboundCaerus × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 9 Warden. Fastest Warden + high MAG. Shadow/Null. GDD §14.")
    };

    inline const FVEncounterEntry NullCrownedAspirant = {
        Selmyra::NullCrownedAspirant, TEXT("DNG_UndercroftFraterna"),
        0.0f, true, true, 8,
        TEXT("LRD_NullCrownedAspirant × 1 (Vanguard)"),
        nullptr, nullptr, nullptr,
        TEXT("Zone 9 Lord. SS-tier. Near-Archon power. Undercroft finale. 5 shields. 3 phases. GDD §14.")
    };

} // namespace VEncounterDefs
