#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"         // EVElementType
#include "AI/VEnemyData.h"  // EVEnemyTier

/**
 * VAllEnemiesData.h
 *
 * Static const definitions for all enemy types in Valdruun.
 *
 * ENEMY CATEGORIES
 * ─────────────────
 * Riftborn:    Corrupted creatures spreading Nullrift.
 * Veilbound:   Humanoid converts serving the Seraphveil.
 * Seraphveil:  Vael-Shar fallen-angel soldiers.
 * Zone Wardens: C-tier sub-bosses, one per dungeon zone (9 total).
 * Zone Lords:  A/S-tier dungeon bosses (9 total).
 * Archons:     S-tier boss encounters, 7 total — one per Archon. GDD §15.
 *
 * TIER DEFINITIONS (EVEnemyTier — VEnemyData.h)
 * ───────────────────────────────────────────────
 * F=Weakling  E=Common  D=Strong  C=Elite  B=Lieutenant
 * A=Champion  S=Archon  SS=NullArchon  EX=Seraphveil
 *
 * USAGE
 * ──────
 * Content Browser assets: DA_Enemy_<EnemyID>
 * e.g. DA_Enemy_HollowWolf, DA_Enemy_ArchonValdris
 * VDataRegistry::GetEnemy(VEnemyIDs::Riftborn::HollowWolf) is the lookup pattern.
 *
 * GDD references:
 *   §13 — Enemy Tiers
 *   §14 — Dungeon Zones & Bosses (Zone Wardens and Zone Lords)
 *   §15 — The Seven Veil Archons
 */


// =============================================================================
// ENEMY DEFINITION POD STRUCT
// =============================================================================

/**
 * FVEnemyDef
 *
 * Plain-old-data definition for a single enemy type.
 * NullShieldLayers: Number of Null Shield layers on Normal difficulty.
 *   The Woven Path (Easy) = NullShieldLayers - 1 (minimum 0).
 *   The Nullborn (Hard) = NullShieldLayers + 1.
 * ShieldElements: FName of a comma-separated element list (e.g. "Fire,Ice") — designer note.
 *   Actual element assignments are set per-layer in the UVEnemyData DataAsset.
 * WeaknessElement: The element that most effectively breaks this enemy's shields.
 * XPBase: XP awarded on kill (before difficulty and chapter scaling).
 * GoldBase: Gold dropped (before difficulty scaling). GDD §8.2.
 */
struct FVEnemyDef
{
    FName           EnemyID;
    EVEnemyTier     Tier                = EVEnemyTier::E;
    EVElementType   PrimaryElement      = EVElementType::None;      // enemy's own element affinity
    EVElementType   WeaknessElement     = EVElementType::None;      // element that breaks shields fastest
    int32           NullShieldLayers    = 0;                        // on Normal difficulty
    bool            bIsBoss             = false;                    // true for Wardens, Lords, Archons
    bool            bHasPhases          = false;                    // true for multi-phase bosses
    int32           PhaseCount          = 1;                        // number of combat phases
    int32           XPBase              = 50;
    int32           GoldBase            = 20;
    const TCHAR*    DesignerNote;
};


// =============================================================================
// ENEMY ID CONSTANTS
// =============================================================================

namespace VEnemyIDs
{
    // ─── RIFTBORN ─────────────────────────────────────────────────────────────
    // Corrupted creatures consumed by Nullrift. GDD §13 Enemy Classes.
    namespace Riftborn
    {
        /** Tutorial F-tier enemy. No shields. Firstaria forest. First combat encounter. GDD §16. */
        inline const FName HollowWolf       = TEXT("HollowWolf");

        /** E-tier stag. Firstaria and Traderna overworld. 1 Ice shield. */
        inline const FName HollowStag       = TEXT("HollowStag");

        /** E-tier crow. Shadow-element mob; inflicts Blind. Airspace enemies Ch.1–2. */
        inline const FName PlagueCrow       = TEXT("PlagueCrow");

        /** D-tier wolf variant with ember coat. Embral overworld. Fire element. */
        inline const FName Ashwolf          = TEXT("Ashwolf");

        /** C-tier bear with crystalline shell. Rimvael overworld. Ice shields × 2. */
        inline const FName GlassbackBear    = TEXT("GlassbackBear");

        /** C-tier water wraith. Maren coastal zones. Water shield × 2; applies Slow. */
        inline const FName TideWraith       = TEXT("TideWraith");
    }

    // ─── VEILBOUND ────────────────────────────────────────────────────────────
    // Humanoid converts embedded in all kingdoms. GDD §13.
    namespace Veilbound
    {
        /** E-tier lightly-armed infiltrator. Common Prologue/Ch.1 antagonist. 1 Null shield. */
        inline const FName Scout            = TEXT("VB_Scout");

        /** D-tier robed Hollowed Creed member. Shadow/Null magic. Applies NullriftStack. */
        inline const FName Cultist          = TEXT("VB_Cultist");

        /** C-tier armored agent. Physical and Null attacks. 2 Null shields. */
        inline const FName Knight           = TEXT("VB_Knight");

        /** B-tier named lieutenant. Null-element specialist; summons Riftborn reinforcements. */
        inline const FName Inquisitor       = TEXT("VB_Inquisitor");
    }

    // ─── SERAPHVEIL ───────────────────────────────────────────────────────────
    // Vael-Shar soldiers and elite units. GDD §13, §3 Seraphveil lore.
    namespace Seraphveil
    {
        /** A-tier Null-corrupted Seraph soldier. 3 Null shields. Ch.5+ standard enemy. */
        inline const FName NullSeraph       = TEXT("SV_NullSeraph");

        /** A-tier choir unit — uses bell-voice to inflict Paranoia and Dizzy. 2 Null shields. */
        inline const FName VeilChoir        = TEXT("SV_VeilChoir");

        /** A-tier mirror-bodied Seraph. Copies last player skill used. 3 Null shields. */
        inline const FName MirrorSeraph     = TEXT("SV_MirrorSeraph");

        /** SS-tier elite Seraph judge. 4 Null shields; phase-based. Appears Ch.7+. */
        inline const FName JudgmentSeraph   = TEXT("SV_JudgmentSeraph");
    }

    // ─── ZONE WARDENS ─────────────────────────────────────────────────────────
    // One per dungeon zone (C-tier sub-bosses). GDD §14.
    namespace Wardens
    {
        /** Zone 1 Warden — Vethkarr Underice (Rimvael). Ice element. 2 shields. GDD §14. */
        inline const FName IceSentinel          = TEXT("WRD_IceSentinel");

        /** Zone 2 Warden — Driftfall Sky Island (Aethori). Air element. 2 shields. GDD §14. */
        inline const FName CloudbreakSentry     = TEXT("WRD_CloudbreakSentry");

        /** Zone 3 Warden — The Sunken Wound (Maren). Water element. 2 shields. GDD §14. */
        inline const FName AbyssalWatcher       = TEXT("WRD_AbyssalWatcher");

        /** Zone 4 Warden — Cinderhollow Lower Vaults (Embral). Null-Forged. 3 shields. GDD §14. */
        inline const FName NullForgedGolem      = TEXT("WRD_NullForgedGolem");

        /** Zone 5 Warden — Ring Seven (Durmghal). Earth/Null. 3 shields. GDD §14. */
        inline const FName DeepveinDreadnought  = TEXT("WRD_DeepveinDreadnought");

        /** Zone 6 Warden — The Withering Grove (Lúmaveth). Light/Null. 2 shields. GDD §14. */
        inline const FName ThornColossus        = TEXT("WRD_ThornColossus");

        // Zone 7 (Noxvael Mirrored Deep) has no Warden — alliance with The Unlit Monarch.

        /** Zone 8 Warden — Pridefields Ancient Grounds (Ferakhul). Null aura. 3 shields. GDD §14. */
        inline const FName ApexRiftborn         = TEXT("WRD_ApexRiftborn");

        /** Zone 9 Warden — Undercroft of Fraterna (Selmyra). Shadow/Null. 3 shields. GDD §14. */
        inline const FName LordVeilboundCaerus  = TEXT("WRD_LordVeilboundCaerus");
    }

    // ─── ZONE LORDS ───────────────────────────────────────────────────────────
    // One per dungeon zone (A/S/SS-tier bosses). GDD §14.
    namespace Lords
    {
        /** Zone 1 Lord — Frostmother Kaelveth (Rimvael). S-tier. Ice. 3 phases. GDD §14. */
        inline const FName FrostmotherKaelveth      = TEXT("LRD_FrostmotherKaelveth");

        /**
         * Zone 2 Lord — Veil Commander Solarath (Aethori). S-tier Seraphveil Commander.
         * Null/Air element. 4 shields. 3 phases. GDD §14.
         */
        inline const FName VeilCommanderSolarath    = TEXT("LRD_VeilCommanderSolarath");

        /**
         * Zone 3 Lord — The Deep Regent's Shadow (Maren). A-tier.
         * Mirror projection of the Deep Regent; Water/Shadow. 3 shields. GDD §14.
         */
        inline const FName DeepRegentsShadow        = TEXT("LRD_DeepRegentsShadow");

        /**
         * Zone 4 Lord — Embral Ashen Emperor (Embral). A-tier.
         * Fire/Null hybrid. 3 phases. Drops Kael's Ember (True Ending path). GDD §14.
         * NOTE: The Ashen Emperor is also a political story encounter — boss fight and dialogue
         * path depend on prior quest choices.
         */
        inline const FName EmbralAshenEmperor       = TEXT("LRD_EmbralAshenEmperor");

        /**
         * Zone 5 Lord — The Veil Gate Itself (Durmghal). Unique type (not a creature).
         * Null/Earth environmental hazard boss. Nullhunter deals triple damage to core (GDD §14).
         * 4 Null shields. 3 phases. Unique mechanic: Resonance Disc activates phase shortcut.
         */
        inline const FName TheVeilGateItself        = TEXT("LRD_TheVeilGateItself");

        /**
         * Zone 6 Lord — Verdanis-Hollow (Lúmaveth). SS-tier.
         * Spirit of Verdanis corrupted by Nullrift. Light-inverted Null attacks.
         * Weakness: Shadow element. 5 Null shields. 3 phases. GDD §14.
         */
        inline const FName VerdanisHollow           = TEXT("LRD_VerdanisHollow");

        /**
         * Zone 7 Lord — The Unlit Monarch (Noxvael). A-tier.
         * ALLIANCE ENCOUNTER — not defeated in combat. Dialogue-only resolution after
         * the Unlit Monarch's 6-task assessment (side quest UnlitMonarchsTest).
         * If attacked, A-tier Shadow combat begins but the alliance path closes permanently.
         */
        inline const FName TheUnlitMonarch          = TEXT("LRD_TheUnlitMonarch");

        /**
         * Zone 8 Lord — The Void Herald (Ferakhul). EX-tier PREVIEW.
         * First EX-tier encounter — serves as a preview of the Vothris Herald Gauntlet (NG+).
         * Null element. 5 shields. 3 phases. GDD §14, §22 NG+ content.
         */
        inline const FName VoidHerald               = TEXT("LRD_VoidHerald");

        /**
         * Zone 9 Lord — Null-Crowned Aspirant (Selmyra). SS-tier.
         * A Veilbound noble raised to near-Archon power by the Seraphveil.
         * Shadow/Null. 5 shields. 3 phases. Undercroft of Fraterna final boss. GDD §14.
         */
        inline const FName NullCrownedAspirant      = TEXT("LRD_NullCrownedAspirant");
    }

    // ─── ARCHONS ──────────────────────────────────────────────────────────────
    // The Seven Veil Archons. S-tier bosses. GDD §15.
    namespace Archons
    {
        /**
         * Archon 1: VALDRIS — Archon of Frozen Null (Rimvael, Vethkarr Underice).
         * Ice/Null element. 5 shields (3 Ice + 2 Null). 3 phases.
         * Weakness: Resonance Disc + Fire combination. GDD §15.
         */
        inline const FName Valdris  = TEXT("ARCH_Valdris");

        /**
         * Archon 2: SYRETH — Archon of Void Wind (Aethori, Driftfall).
         * Air/Null element. 5 shields. 3 phases.
         * Weakness: Earth element anchors form (prevents flight phase). GDD §15.
         */
        inline const FName Syreth   = TEXT("ARCH_Syreth");

        /**
         * Archon 3: THESSAN — Archon of the Drowned Mirror (Maren, Sunken Wound).
         * Water/Null element. 5 shields. 3 phases.
         * Weakness: Fire + Wind combo (steam disrupts mirror projection). GDD §15.
         */
        inline const FName Thessan  = TEXT("ARCH_Thessan");

        /**
         * Archon 4: KAEL — Archon of the Ash Prophet (Embral, Cinderhollow).
         * Fire element (phases 1–2), Fire becomes weakness in Phase 3 (self-immolation).
         * 5 shields. 3 phases.
         * TRUE ENDING: specific dialogue path in phase 3 drops Kael's Ember.
         * "Mercy Break" achievement: defeat using only Fire attacks in Phase 3. GDD §15.
         */
        inline const FName Kael     = TEXT("ARCH_Kael");

        /**
         * Archon 5: MORRUTH — Archon of Unmade Foundation (Durmghal, Ring Seven).
         * Earth/Null element. 5 shields. 3 phases.
         * Weakness: Nullhunter class — all Nullhunter attacks deal triple damage vs. Morruth. GDD §15.
         */
        inline const FName Morruth  = TEXT("ARCH_Morruth");

        /**
         * Archon 6: ELARETH — Archon of Hollow Radiance (Lúmaveth, The Firstlight).
         * Light/Null element (corrupted Light). 5 shields. 3 phases.
         * Weakness: Shadow element. GDD §15.
         */
        inline const FName Elareth  = TEXT("ARCH_Elareth");

        /**
         * Archon 7: VORYN — Archon of the Perfect Dark (Noxvael, The Mirrored Deep).
         * Shadow/Null element. 5 shields. 3 phases.
         * Copies ALL party skills at battle start. Blind spot: half-race dual-ability use simultaneously.
         * Voryn's music is a variation of the protagonist's own theme, slightly off-key. GDD §15.
         */
        inline const FName Voryn    = TEXT("ARCH_Voryn");
    }

} // namespace VEnemyIDs


// =============================================================================
// ENEMY DEFAULT DEFINITIONS
// =============================================================================

/**
 * VEnemyDefs
 *
 * One FVEnemyDef per enemy. XP and Gold scale from these base values via
 * VGameConstants chapter multipliers (applied by VSpawnManager at runtime).
 *
 * XP scale reference (approximate base values):
 *   F=10, E=30–60, D=80–150, C=200–400, B=500–800,
 *   A=1,000–2,500, S=8,000–15,000, SS=20,000–30,000, EX=50,000+
 */
namespace VEnemyDefs
{
    using namespace VEnemyIDs;

    // ─── RIFTBORN ─────────────────────────────────────────────────────────────

    inline constexpr FVEnemyDef HollowWolf    = { Riftborn::HollowWolf,    EVEnemyTier::F, EVElementType::None,   EVElementType::Fire,  0, false, false, 1, 10,  12, TEXT("Tutorial enemy. No shields. Firstaria forest. GDD §16.") };
    inline constexpr FVEnemyDef HollowStag    = { Riftborn::HollowStag,    EVEnemyTier::E, EVElementType::None,   EVElementType::Fire,  1, false, false, 1, 40,  18, TEXT("1 Ice shield. Firstaria/Traderna overworld. GDD §13.") };
    inline constexpr FVEnemyDef PlagueCrow    = { Riftborn::PlagueCrow,    EVEnemyTier::E, EVElementType::Shadow, EVElementType::Air,   1, false, false, 1, 35,  15, TEXT("Shadow element. Inflicts Blind. Air zones. GDD §13.") };
    inline constexpr FVEnemyDef Ashwolf       = { Riftborn::Ashwolf,       EVEnemyTier::D, EVElementType::Fire,   EVElementType::Water, 2, false, false, 1, 100, 50, TEXT("Fire element wolf variant. Embral overworld. GDD §13.") };
    inline constexpr FVEnemyDef GlassbackBear = { Riftborn::GlassbackBear, EVEnemyTier::C, EVElementType::Ice,    EVElementType::Fire,  2, false, false, 1, 250, 90, TEXT("2 Ice shields. Rimvael overworld. C-tier. GDD §13.") };
    inline constexpr FVEnemyDef TideWraith    = { Riftborn::TideWraith,    EVEnemyTier::C, EVElementType::Water,  EVElementType::Fire,  2, false, false, 1, 240, 85, TEXT("2 Water shields. Applies Slow. Maren coastal. GDD §13.") };

    // ─── VEILBOUND ────────────────────────────────────────────────────────────

    inline constexpr FVEnemyDef VB_Scout      = { Veilbound::Scout,     EVEnemyTier::E, EVElementType::None,  EVElementType::Light,  1, false, false, 1, 45,  22, TEXT("Lightly armed. Prologue-Ch.1. 1 Null shield. GDD §13.") };
    inline constexpr FVEnemyDef VB_Cultist    = { Veilbound::Cultist,   EVEnemyTier::D, EVElementType::Shadow,EVElementType::Light,  2, false, false, 1, 110, 55, TEXT("Applies NullriftStack. Shadow/Null. GDD §13.") };
    inline constexpr FVEnemyDef VB_Knight     = { Veilbound::Knight,    EVEnemyTier::C, EVElementType::Null,  EVElementType::Earth,  2, false, false, 1, 260, 95, TEXT("Armored agent. 2 Null shields. Ch.2+. GDD §13.") };
    inline constexpr FVEnemyDef VB_Inquisitor = { Veilbound::Inquisitor,EVEnemyTier::B, EVElementType::Null,  EVElementType::Fire,   3, false, false, 1, 600, 200,TEXT("Named lieutenant. Summons Riftborn. Ch.4+. GDD §13.") };

    // ─── SERAPHVEIL ───────────────────────────────────────────────────────────

    inline constexpr FVEnemyDef SV_NullSeraph    = { Seraphveil::NullSeraph,    EVEnemyTier::A, EVElementType::Null, EVElementType::Shadow, 3, false, false, 1, 1200, 300, TEXT("3 Null shields. Standard Seraphveil soldier. Ch.5+.") };
    inline constexpr FVEnemyDef SV_VeilChoir     = { Seraphveil::VeilChoir,     EVEnemyTier::A, EVElementType::Null, EVElementType::Earth,  2, false, false, 1, 1100, 280, TEXT("Bell-voice; Paranoia/Dizzy. Support type. Ch.5+.") };
    inline constexpr FVEnemyDef SV_MirrorSeraph  = { Seraphveil::MirrorSeraph,  EVEnemyTier::A, EVElementType::Null, EVElementType::Shadow, 3, false, false, 1, 1300, 320, TEXT("Copies last player skill. 3 Null shields. Ch.6+.") };
    inline constexpr FVEnemyDef SV_JudgmentSeraph= { Seraphveil::JudgmentSeraph,EVEnemyTier::SS,EVElementType::Null, EVElementType::Light,  4, true,  true,  2, 20000,1500,TEXT("SS-tier elite. 4 Null shields. 2-phase. Ch.7+.") };

    // ─── ZONE WARDENS ─────────────────────────────────────────────────────────

    inline constexpr FVEnemyDef WRD_IceSentinel         = { Wardens::IceSentinel,         EVEnemyTier::C, EVElementType::Ice,   EVElementType::Fire,   2, true, false, 1, 400, 180, TEXT("Zone 1 Warden. Rimvael. 2 Ice shields. GDD §14.") };
    inline constexpr FVEnemyDef WRD_CloudbreakSentry    = { Wardens::CloudbreakSentry,    EVEnemyTier::C, EVElementType::Air,   EVElementType::Earth,  2, true, false, 1, 420, 190, TEXT("Zone 2 Warden. Aethori. 2 Air shields. GDD §14.") };
    inline constexpr FVEnemyDef WRD_AbyssalWatcher      = { Wardens::AbyssalWatcher,      EVEnemyTier::C, EVElementType::Water, EVElementType::Fire,   2, true, false, 1, 410, 185, TEXT("Zone 3 Warden. Maren. 2 Water shields. GDD §14.") };
    inline constexpr FVEnemyDef WRD_NullForgedGolem     = { Wardens::NullForgedGolem,     EVEnemyTier::C, EVElementType::Null,  EVElementType::Earth,  3, true, false, 1, 450, 200, TEXT("Zone 4 Warden. Embral. 3 Null shields. GDD §14.") };
    inline constexpr FVEnemyDef WRD_DeepveinDreadnought = { Wardens::DeepveinDreadnought, EVEnemyTier::C, EVElementType::Earth, EVElementType::Air,    3, true, false, 1, 460, 205, TEXT("Zone 5 Warden. Durmghal. 3 Earth/Null shields. GDD §14.") };
    inline constexpr FVEnemyDef WRD_ThornColossus       = { Wardens::ThornColossus,       EVEnemyTier::C, EVElementType::Light, EVElementType::Shadow, 2, true, false, 1, 430, 195, TEXT("Zone 6 Warden. Lumaveth. 2 Light/Null shields. GDD §14.") };
    inline constexpr FVEnemyDef WRD_ApexRiftborn        = { Wardens::ApexRiftborn,        EVEnemyTier::C, EVElementType::Null,  EVElementType::Fire,   3, true, false, 1, 470, 210, TEXT("Zone 8 Warden. Ferakhul. 3 Null shields. GDD §14.") };
    inline constexpr FVEnemyDef WRD_LordVeilboundCaerus = { Wardens::LordVeilboundCaerus, EVEnemyTier::C, EVElementType::Shadow,EVElementType::Light,  3, true, false, 1, 480, 220, TEXT("Zone 9 Warden. Selmyra. 3 Shadow/Null shields. GDD §14.") };

    // ─── ZONE LORDS ───────────────────────────────────────────────────────────

    inline constexpr FVEnemyDef LRD_FrostmotherKaelveth   = { Lords::FrostmotherKaelveth,   EVEnemyTier::S,  EVElementType::Ice,   EVElementType::Fire,   3, true, true, 3, 8000,  1000, TEXT("Zone 1 Lord. S-tier. 3 phases. Rimvael. GDD §14.") };
    inline constexpr FVEnemyDef LRD_VeilCommanderSolarath = { Lords::VeilCommanderSolarath, EVEnemyTier::S,  EVElementType::Null,  EVElementType::Earth,  4, true, true, 3, 10000, 1200, TEXT("Zone 2 Lord. S-tier Seraphveil Commander. 4 shields. GDD §14.") };
    inline constexpr FVEnemyDef LRD_DeepRegentsShadow     = { Lords::DeepRegentsShadow,     EVEnemyTier::A,  EVElementType::Water, EVElementType::Fire,   3, true, true, 2, 2500,  500,  TEXT("Zone 3 Lord. A-tier. Mirror projection. Maren. GDD §14.") };
    inline constexpr FVEnemyDef LRD_EmbralAshenEmperor    = { Lords::EmbralAshenEmperor,    EVEnemyTier::A,  EVElementType::Fire,  EVElementType::Water,  3, true, true, 3, 3000,  600,  TEXT("Zone 4 Lord. A-tier. Drops Kael's Ember (True Ending). GDD §14.") };
    inline constexpr FVEnemyDef LRD_TheVeilGateItself     = { Lords::TheVeilGateItself,     EVEnemyTier::S,  EVElementType::Null,  EVElementType::None,   4, true, true, 3, 9000,  1100, TEXT("Zone 5 Lord. Unique. Nullhunter triple damage. GDD §14.") };
    inline constexpr FVEnemyDef LRD_VerdanisHollow        = { Lords::VerdanisHollow,        EVEnemyTier::SS, EVElementType::Null,  EVElementType::Shadow, 5, true, true, 3, 22000, 2000, TEXT("Zone 6 Lord. SS-tier. Corrupted spirit. GDD §14.") };
    inline constexpr FVEnemyDef LRD_TheUnlitMonarch       = { Lords::TheUnlitMonarch,       EVEnemyTier::A,  EVElementType::Shadow,EVElementType::Light,  3, true, false,1, 3000,  0,    TEXT("Zone 7 Lord. Alliance encounter — not fought normally. GDD §14.") };
    inline constexpr FVEnemyDef LRD_VoidHerald            = { Lords::VoidHerald,            EVEnemyTier::EX, EVElementType::Null,  EVElementType::None,   5, true, true, 3, 50000, 5000, TEXT("Zone 8 Lord. EX-tier preview. NG+ Gauntlet foreshadow. GDD §14/22.") };
    inline constexpr FVEnemyDef LRD_NullCrownedAspirant   = { Lords::NullCrownedAspirant,   EVEnemyTier::SS, EVElementType::Null,  EVElementType::Light,  5, true, true, 3, 25000, 2200, TEXT("Zone 9 Lord. SS-tier. Undercroft of Fraterna. GDD §14.") };

    // ─── ARCHONS ──────────────────────────────────────────────────────────────

    /**
     * VALDRIS — Archon of Frozen Null.
     * Phase 1: Ice barrage + Frozen status spam.
     * Phase 2 (66% HP): Null Aegis — ice absorbs Null damage; requires Resonance Disc.
     * Phase 3 (33% HP): Desperate Null Surge — all Null Shields reset.
     * Weakness across all phases: Resonance Disc interaction + Fire.
     */
    inline constexpr FVEnemyDef ARCH_Valdris = {
        Archons::Valdris, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Fire,
        5, true, true, 3,
        15000, 3000,
        TEXT("Archon 1. Ice/Null. 5 shields (3 Ice + 2 Null). Resonance Disc + Fire weakness. GDD §15.")
    };

    /**
     * SYRETH — Archon of Void Wind.
     * Phase 1: Air mobility — repositions every turn.
     * Phase 2 (66% HP): Void Cyclone — all party forced to Mid row.
     * Phase 3 (33% HP): Null Gale — Air becomes Null; bypasses row protection.
     * Weakness: Earth anchors form (prevents repositioning).
     */
    inline constexpr FVEnemyDef ARCH_Syreth = {
        Archons::Syreth, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Earth,
        5, true, true, 3,
        15000, 3000,
        TEXT("Archon 2. Air/Null. 5 shields. Earth anchors movement. GDD §15.")
    };

    /**
     * THESSAN — Archon of the Drowned Mirror.
     * Phase 1: Water mirror copies of party members (fake HP bars).
     * Phase 2 (66% HP): Mirror breaks — reveals true form; Null Tide inflicts Paranoia.
     * Phase 3 (33% HP): Drowned Convergence — all Null shields + Water shields reload.
     * Weakness: Fire + Wind combo disrupts mirror projection.
     */
    inline constexpr FVEnemyDef ARCH_Thessan = {
        Archons::Thessan, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Fire,
        5, true, true, 3,
        15000, 3000,
        TEXT("Archon 3. Water/Null. Mirror copies. Fire+Wind combo weakness. GDD §15.")
    };

    /**
     * KAEL — Archon of the Ash Prophet.
     * Phase 1: Fire command — standard high-damage fire attacks.
     * Phase 2 (66% HP): Ash Shroud — Fire immunity; Null ignition applied to party.
     * Phase 3 (33% HP): Self-immolation — Fire becomes Kael's OWN weakness.
     * TRUE ENDING dialogue path fires in Phase 3 (specific response to Kael's monologue).
     * Achievement: "Mercy Break" — defeat using only Fire attacks in Phase 3.
     */
    inline constexpr FVEnemyDef ARCH_Kael = {
        Archons::Kael, EVEnemyTier::S,
        EVElementType::Fire, EVElementType::Fire,    // Fire is weakness in Phase 3
        5, true, true, 3,
        15000, 3000,
        TEXT("Archon 4. Fire (P3 self-weakness). TRUE ENDING dialogue. Mercy Break achievement. GDD §15.")
    };

    /**
     * MORRUTH — Archon of Unmade Foundation.
     * Phase 1: Earth colossus — high DEF, break-through required.
     * Phase 2 (66% HP): Null Core exposed — Nullhunter triple damage window.
     * Phase 3 (33% HP): Foundation Collapse — arena-wide Nullrift damage each turn.
     * Weakness: Nullhunter class deals 3× damage to the exposed core (GDD §14 and §15).
     */
    inline constexpr FVEnemyDef ARCH_Morruth = {
        Archons::Morruth, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Earth,
        5, true, true, 3,
        15000, 3000,
        TEXT("Archon 5. Earth/Null. Nullhunter 3x damage to core in Phase 2. GDD §15.")
    };

    /**
     * ELARETH — Archon of Hollow Radiance.
     * Phase 1: Light purge — party Blind on failed DEF checks.
     * Phase 2 (66% HP): Hollow Mirror — inverts Light to Null; heals on Light damage received.
     * Phase 3 (33% HP): Radiant Void — Nullrift stacks double rate for party.
     * Weakness: Shadow element (only element not inverted in Phase 2).
     */
    inline constexpr FVEnemyDef ARCH_Elareth = {
        Archons::Elareth, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Shadow,
        5, true, true, 3,
        15000, 3000,
        TEXT("Archon 6. Light/Null. Inverts Light in Phase 2. Shadow weakness. GDD §15.")
    };

    /**
     * VORYN — Archon of the Perfect Dark.
     * Phase 1: Copies all party skills at battle start; uses them against the party.
     * Phase 2 (66% HP): Perfect Form — skill copies gain +50% effectiveness.
     * Phase 3 (33% HP): Null Identity — attempts to replace protagonist's identity; half-race dual-ability is the blind spot.
     * Weakness: half-race dual-ability used simultaneously (Voryn cannot copy a hybrid identity).
     * Voryn's music is the protagonist's theme — slightly off-key, slightly delayed (GDD §21).
     */
    inline constexpr FVEnemyDef ARCH_Voryn = {
        Archons::Voryn, EVEnemyTier::S,
        EVElementType::Null, EVElementType::None,   // no elemental weakness; defeated by half-race dual use
        5, true, true, 3,
        15000, 3000,
        TEXT("Archon 7. Shadow/Null. Copies all party skills. Blind spot: half-race dual ability. GDD §15.")
    };

} // namespace VEnemyDefs
