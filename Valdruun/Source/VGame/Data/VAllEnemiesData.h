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
 *
 * Stat budget fields (Phase 92): Chapter 1, Normal difficulty baselines.
 * Use these as the starting point when filling in UVEnemyData DataAssets.
 * VDifficultySubsystem multiplies HP and ATK at runtime; DEF and RES are not scaled
 * (difficulty increases offense, not enemy tankiness — GDD §12.3).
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

    // ── Stat budget (Chapter 1, Normal) ───────────────────────────────────
    // These match the DA_Enemy_* DataAsset defaults. Vary within tier budget
    // to give each enemy a distinctive role (tank, speedster, mage, etc.).
    float           BaseHP              = 120.0f;
    float           BaseATK             = 24.0f;
    float           BaseDEF             = 12.0f;
    float           BaseSPD             = 12.0f;   // SPD determines turn order in ATB+
    float           BaseMAG             = 0.0f;    // 0 = physical-only enemy
    float           BaseRES             = 8.0f;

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

    // ─── PHASE 105 — MID-GAME FIELD EXPANSION ────────────────────────────────
    // 30 new field enemies filling kingdom coverage gaps left after Phase 92.
    // Organized by kingdom/biome. All are non-boss field encounters.

    // Traderna — merchant roads and lowland plains (E/D tier)
    namespace Traderna
    {
        /** E-tier highway bandit. Physical-only. Light Null affiliation; 1 Null shield. Traderna roads. */
        inline const FName RoadProwler      = TEXT("TRD_RoadProwler");

        /** D-tier armored mercenary. High DEF; low SPD. Earth element. Hired by Veilbound. */
        inline const FName IronhideContract = TEXT("TRD_IronhideContract");

        /** E-tier pack rat swarm. Low individual HP; attacks 3 times per turn. Fire weakness. */
        inline const FName MireRatSwarm     = TEXT("TRD_MireRatSwarm");
    }

    // Aethori — sky islands and high-altitude wind corridors (E/D/C tier)
    namespace Aethori
    {
        /** E-tier gliding mantis. Air element; inflicts Dizzy on crit. Fast. */
        inline const FName GaleMantis       = TEXT("AET_GaleMantis");

        /** D-tier stone-plated sky tortoise. Earth element; high DEF. Slow. 1 Earth shield. */
        inline const FName SkyshellTortoise = TEXT("AET_SkyshellTortoise");

        /** D-tier thunder sprite. Air/magic. Applies Stun on Critical. 2 Air shields. */
        inline const FName ThunderSprite    = TEXT("AET_ThunderSprite");

        /** C-tier corrupted wind colossal. Null-infused Air; 2 shields. Miniboss of Driftfall lower levels. */
        inline const FName NullwindColossus = TEXT("AET_NullwindColossus");
    }

    // Rimvael — frozen tundra and glacial caves (E/D tier)
    namespace Rimvael
    {
        /** E-tier glacier wyrm hatchling. Ice element; Frozen on hit (low chance). */
        inline const FName GlacierHatchling = TEXT("RIM_GlacierHatchling");

        /** D-tier frost golem. Ice; very high DEF; low ATK. 1 Ice shield. */
        inline const FName FrostGolem       = TEXT("RIM_FrostGolem");

        /** D-tier blizzard stalker. Fast ice predator; inflicts Slow. 2 Ice shields. */
        inline const FName BlizzardStalker  = TEXT("RIM_BlizzardStalker");
    }

    // Embral — volcanic fields, ash wastes, and ember caves (E/D/C tier)
    namespace Embral
    {
        /** E-tier volcanic salamander. Fire element; chance to inflict Burn. */
        inline const FName EmberSalamander  = TEXT("EMB_EmberSalamander");

        /** D-tier lava crab. High DEF; Burn aura damages melee attackers. 1 Fire shield. */
        inline const FName MagmaCrab        = TEXT("EMB_MagmaCrab");

        /** C-tier Cinderhollow sentry golem. Null-Forged Fire. 2 shields. Guard construct. */
        inline const FName AshforgedGuard   = TEXT("EMB_AshforgedGuard");
    }

    // Durmghal — underground caverns, deep stone tunnels (D/C/B tier)
    namespace Durmghal
    {
        /** D-tier cave troll. Earth element. High HP; low SPD; heavy Bleed on hit. */
        inline const FName DeepTroll        = TEXT("DRM_DeepTroll");

        /** D-tier fungal horror. Earth/Null; applies Poison; no shield. Dim cavern enemy. */
        inline const FName FungalHorror     = TEXT("DRM_FungalHorror");

        /** C-tier stone guardian. Earth/Null. 3 shields; very high DEF. Ring Seven approach. */
        inline const FName RiftbornColossus = TEXT("DRM_RiftbornColossus");

        /** B-tier null-driller. High ATK; Nullrift aura; attacks all rows. Named tunnel boss. */
        inline const FName VoidboreWyrm     = TEXT("DRM_VoidboreWyrm");
    }

    // Lumaveth — enchanted forests and crystal groves (D/C tier)
    namespace Lumaveth
    {
        /** D-tier hollow dryad. Light element; heals allies for small HP each turn. */
        inline const FName HollowDryad      = TEXT("LUM_HollowDryad");

        /** D-tier light wisp swarm. 3 fast wisp attacks per turn; individually fragile. Shadow weakness. */
        inline const FName LightWispSwarm   = TEXT("LUM_LightWispSwarm");

        /** C-tier corrupted treant. Null/Light. 2 shields; applies Paranoia on hit. */
        inline const FName NullbarkTreant   = TEXT("LUM_NullbarkTreant");

        /** C-tier radiant golem. Light construct; reflects some elemental damage. 1 Light shield. */
        inline const FName RadiantConstruct = TEXT("LUM_RadiantConstruct");
    }

    // Ferakhul — pridefields savanna and ancient stone ruins (D/C/B tier)
    namespace Ferakhul
    {
        /** D-tier pride hunter. Earth element. Pack tactics — gains ATK bonus per living ally. */
        inline const FName PridelandsHunter = TEXT("FRK_PridelandsHunter");

        /** D-tier ruin golem fragment. Earth; animated ruins fragment. 1 Earth shield. */
        inline const FName RuinFragment     = TEXT("FRK_RuinFragment");

        /** C-tier ancient stone sentinel. Earth/Null. 2 shields; reduces player SPD aura. */
        inline const FName AncientSentinel  = TEXT("FRK_AncientSentinel");

        /** B-tier apex predator. High ATK and SPD; Bleed + Paranoia on hit. Named hunt target. */
        inline const FName SavageRiftstrider= TEXT("FRK_SavageRiftstrider");
    }

    // Noxvael — underground shadow city and mirror labyrinths (D/C/B tier)
    namespace Noxvael
    {
        /** D-tier shadow operative. Shadow element. Inflicts Blind; high evasion. */
        inline const FName ShadowOperative  = TEXT("NOX_ShadowOperative");

        /** D-tier mirror phantom. Shadow/Null; copies exact HP of target at battle start. */
        inline const FName MirrorPhantom    = TEXT("NOX_MirrorPhantom");

        /** C-tier night warden. Shadow; 2 shields; applies Paranoia and Slow. Noxvael city patrol. */
        inline const FName NightWarden      = TEXT("NOX_NightWarden");
    }

    // Selmyra — undercroft ruins and collapsed Fraterna halls (D/C tier)
    namespace Selmyra
    {
        /** D-tier collapsed construct. Shadow/Null; reanimate mechanic — revives once after first defeat. */
        inline const FName UndercroftRevenant  = TEXT("SEL_UndercroftRevenant");

        /** D-tier hollow knight fragment. Shadow; fragile but inflicts Bleed + NullriftStack. */
        inline const FName FragmentedKnight    = TEXT("SEL_FragmentedKnight");

        /** C-tier Veilbound consecrate. Shadow/Null; applies NullriftStack aura + Burn. 2 shields. */
        inline const FName VeilboundConsecrate = TEXT("SEL_VeilboundConsecrate");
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
    // Stat budgets: HP, ATK, DEF, SPD, MAG, RES (Chapter 1, Normal)

    inline const FVEnemyDef HollowWolf    = { Riftborn::HollowWolf,    EVEnemyTier::F, EVElementType::None,   EVElementType::Fire,  0, false, false, 1, 10,  12,  80.f, 18.f,  8.f, 12.f,  0.f,  5.f, TEXT("Tutorial enemy. No shields. Firstaria forest. GDD §16.") };
    inline const FVEnemyDef HollowStag    = { Riftborn::HollowStag,    EVEnemyTier::E, EVElementType::None,   EVElementType::Fire,  1, false, false, 1, 40,  18, 130.f, 22.f, 14.f, 10.f,  0.f,  8.f, TEXT("Tanky ice stag; low SPD. 1 Ice shield. Firstaria/Traderna. GDD §13.") };
    inline const FVEnemyDef PlagueCrow    = { Riftborn::PlagueCrow,    EVEnemyTier::E, EVElementType::Shadow, EVElementType::Air,   1, false, false, 1, 35,  15, 110.f, 20.f, 10.f, 16.f, 18.f, 10.f, TEXT("Fast shadow crow; inflicts Blind. 1 Shadow shield. Air zones. GDD §13.") };
    inline const FVEnemyDef Ashwolf       = { Riftborn::Ashwolf,       EVEnemyTier::D, EVElementType::Fire,   EVElementType::Water, 2, false, false, 1, 100, 50, 210.f, 40.f, 16.f, 16.f,  0.f, 12.f, TEXT("Fast fire wolf; lower DEF tradeoff. 2 Fire shields. Embral. GDD §13.") };
    inline const FVEnemyDef GlassbackBear = { Riftborn::GlassbackBear, EVEnemyTier::C, EVElementType::Ice,    EVElementType::Fire,  2, false, false, 1, 250, 90, 450.f, 54.f, 30.f,  8.f,  0.f, 20.f, TEXT("High-HP tank; very slow. 2 Ice shields. Rimvael overworld. GDD §13.") };
    inline const FVEnemyDef TideWraith    = { Riftborn::TideWraith,    EVEnemyTier::C, EVElementType::Water,  EVElementType::Fire,  2, false, false, 1, 240, 85, 380.f, 50.f, 22.f, 14.f, 44.f, 22.f, TEXT("Balanced water type; applies Slow. 2 Water shields. Maren. GDD §13.") };

    // ─── VEILBOUND ────────────────────────────────────────────────────────────

    inline const FVEnemyDef VB_Scout      = { Veilbound::Scout,      EVEnemyTier::E, EVElementType::None,  EVElementType::Light, 1, false, false, 1, 45,  22,  125.f, 26.f, 13.f, 14.f,  0.f,  8.f, TEXT("Agile infiltrator; slightly more ATK than overworld E-types. 1 Null shield. GDD §13.") };
    inline const FVEnemyDef VB_Cultist    = { Veilbound::Cultist,    EVEnemyTier::D, EVElementType::Shadow,EVElementType::Light, 2, false, false, 1, 110, 55,  200.f, 35.f, 15.f, 12.f, 35.f, 14.f, TEXT("Magic-forward; applies NullriftStack. 2 Shadow/Null shields. GDD §13.") };
    inline const FVEnemyDef VB_Knight     = { Veilbound::Knight,     EVEnemyTier::C, EVElementType::Null,  EVElementType::Earth,2, false, false, 1, 260, 95,  420.f, 60.f, 28.f, 10.f,  0.f, 16.f, TEXT("Armored tank; high ATK and DEF, low SPD. 2 Null shields. Ch.2+. GDD §13.") };
    inline const FVEnemyDef VB_Inquisitor = { Veilbound::Inquisitor, EVEnemyTier::B, EVElementType::Null,  EVElementType::Fire,  3, false, false, 1, 600, 200, 700.f, 78.f, 32.f, 14.f, 62.f, 26.f, TEXT("Named lieutenant; balanced B-tier. Summons Riftborn. Ch.4+. GDD §13.") };

    // ─── SERAPHVEIL ───────────────────────────────────────────────────────────

    inline const FVEnemyDef SV_NullSeraph    = { Seraphveil::NullSeraph,    EVEnemyTier::A, EVElementType::Null, EVElementType::Shadow, 3, false, false, 1, 1200, 300, 1250.f, 115.f, 45.f, 15.f,  90.f, 35.f, TEXT("Balanced A-tier soldier. 3 Null shields. Ch.5+.") };
    inline const FVEnemyDef SV_VeilChoir     = { Seraphveil::VeilChoir,     EVEnemyTier::A, EVElementType::Null, EVElementType::Earth,  2, false, false, 1, 1100, 280, 1100.f,  85.f, 40.f, 12.f, 110.f, 40.f, TEXT("High-MAG support; Paranoia/Dizzy. Lower HP and ATK. 2 Null shields. Ch.5+.") };
    inline const FVEnemyDef SV_MirrorSeraph  = { Seraphveil::MirrorSeraph,  EVEnemyTier::A, EVElementType::Null, EVElementType::Shadow, 3, false, false, 1, 1300, 320, 1200.f, 108.f, 42.f, 16.f,  88.f, 32.f, TEXT("Fast mimic; copies last player skill. 3 Null shields. Ch.6+.") };
    inline const FVEnemyDef SV_JudgmentSeraph= { Seraphveil::JudgmentSeraph,EVEnemyTier::SS,EVElementType::Null, EVElementType::Light,  4, true,  true,  2,20000,1500, 4500.f, 200.f, 65.f, 14.f, 175.f, 58.f, TEXT("SS-tier elite. 4 Null shields. 2-phase. Ch.7+.") };

    // ─── ZONE WARDENS ─────────────────────────────────────────────────────────
    // All C-tier but slightly above standard C budget (sub-boss role).

    inline const FVEnemyDef WRD_IceSentinel         = { Wardens::IceSentinel,         EVEnemyTier::C, EVElementType::Ice,   EVElementType::Fire,   2, true, false, 1, 400, 180, 500.f, 60.f, 30.f, 10.f, 40.f, 22.f, TEXT("Zone 1 Warden. Ice-type tank. Rimvael. GDD §14.") };
    inline const FVEnemyDef WRD_CloudbreakSentry    = { Wardens::CloudbreakSentry,    EVEnemyTier::C, EVElementType::Air,   EVElementType::Earth,  2, true, false, 1, 420, 190, 480.f, 58.f, 26.f, 16.f, 45.f, 20.f, TEXT("Zone 2 Warden. Fast air attacker. Aethori. GDD §14.") };
    inline const FVEnemyDef WRD_AbyssalWatcher      = { Wardens::AbyssalWatcher,      EVEnemyTier::C, EVElementType::Water, EVElementType::Fire,   2, true, false, 1, 410, 185, 490.f, 55.f, 28.f, 12.f, 48.f, 24.f, TEXT("Zone 3 Warden. Water magic specialist. Maren. GDD §14.") };
    inline const FVEnemyDef WRD_NullForgedGolem     = { Wardens::NullForgedGolem,     EVEnemyTier::C, EVElementType::Null,  EVElementType::Earth,  3, true, false, 1, 450, 200, 550.f, 65.f, 35.f,  8.f, 30.f, 20.f, TEXT("Zone 4 Warden. Slow Null-armored construct. Embral. GDD §14.") };
    inline const FVEnemyDef WRD_DeepveinDreadnought = { Wardens::DeepveinDreadnought, EVEnemyTier::C, EVElementType::Earth, EVElementType::Air,    3, true, false, 1, 460, 205, 560.f, 68.f, 36.f,  9.f, 28.f, 18.f, TEXT("Zone 5 Warden. Heaviest Warden; lowest SPD. Durmghal. GDD §14.") };
    inline const FVEnemyDef WRD_ThornColossus       = { Wardens::ThornColossus,       EVEnemyTier::C, EVElementType::Light, EVElementType::Shadow, 2, true, false, 1, 430, 195, 510.f, 62.f, 32.f, 10.f, 42.f, 22.f, TEXT("Zone 6 Warden. Light/Null hybrid. Lumaveth. GDD §14.") };
    inline const FVEnemyDef WRD_ApexRiftborn        = { Wardens::ApexRiftborn,        EVEnemyTier::C, EVElementType::Null,  EVElementType::Fire,   3, true, false, 1, 470, 210, 530.f, 64.f, 33.f, 11.f, 38.f, 20.f, TEXT("Zone 8 Warden. Nullrift aura; applies NullriftStack aura. Ferakhul. GDD §14.") };
    inline const FVEnemyDef WRD_LordVeilboundCaerus = { Wardens::LordVeilboundCaerus, EVEnemyTier::C, EVElementType::Shadow,EVElementType::Light,  3, true, false, 1, 480, 220, 520.f, 66.f, 31.f, 13.f, 50.f, 22.f, TEXT("Zone 9 Warden. Fastest Warden; high MAG. Selmyra. GDD §14.") };

    // ─── ZONE LORDS ───────────────────────────────────────────────────────────

    inline const FVEnemyDef LRD_FrostmotherKaelveth   = { Lords::FrostmotherKaelveth,   EVEnemyTier::S,  EVElementType::Ice,   EVElementType::Fire,   3, true, true, 3,  8000, 1000, 3200.f, 155.f, 58.f, 14.f, 135.f, 48.f, TEXT("Zone 1 Lord. S-tier. 3 phases. Rimvael. GDD §14.") };
    inline const FVEnemyDef LRD_VeilCommanderSolarath = { Lords::VeilCommanderSolarath, EVEnemyTier::S,  EVElementType::Null,  EVElementType::Earth,  4, true, true, 3, 10000, 1200, 3500.f, 165.f, 60.f, 16.f, 140.f, 50.f, TEXT("Zone 2 Lord. S-tier Seraphveil Commander. 4 shields. GDD §14.") };
    inline const FVEnemyDef LRD_DeepRegentsShadow     = { Lords::DeepRegentsShadow,     EVEnemyTier::A,  EVElementType::Water, EVElementType::Fire,   3, true, true, 2,  2500,  500, 2600.f, 118.f, 44.f, 13.f, 100.f, 36.f, TEXT("Zone 3 Lord. A-tier. Mirror projection. Maren. GDD §14.") };
    inline const FVEnemyDef LRD_EmbralAshenEmperor    = { Lords::EmbralAshenEmperor,    EVEnemyTier::A,  EVElementType::Fire,  EVElementType::Water,  3, true, true, 3,  3000,  600, 2800.f, 125.f, 46.f, 12.f, 108.f, 38.f, TEXT("Zone 4 Lord. A-tier. Drops Kael's Ember (True Ending). GDD §14.") };
    inline const FVEnemyDef LRD_TheVeilGateItself     = { Lords::TheVeilGateItself,     EVEnemyTier::S,  EVElementType::Null,  EVElementType::None,   4, true, true, 3,  9000, 1100, 3800.f, 170.f, 70.f, 10.f, 150.f, 52.f, TEXT("Zone 5 Lord. Environmental boss; Nullhunter triple damage. GDD §14.") };
    inline const FVEnemyDef LRD_VerdanisHollow        = { Lords::VerdanisHollow,        EVEnemyTier::SS, EVElementType::Null,  EVElementType::Shadow, 5, true, true, 3, 22000, 2000, 4800.f, 205.f, 68.f, 14.f, 180.f, 58.f, TEXT("Zone 6 Lord. SS-tier. Corrupted spirit. GDD §14.") };
    inline const FVEnemyDef LRD_TheUnlitMonarch       = { Lords::TheUnlitMonarch,       EVEnemyTier::A,  EVElementType::Shadow,EVElementType::Light,  3, true, false,1,  3000,    0, 2500.f, 112.f, 44.f, 14.f,  95.f, 35.f, TEXT("Zone 7 Lord. Alliance encounter — not fought normally. GDD §14.") };
    inline const FVEnemyDef LRD_VoidHerald            = { Lords::VoidHerald,            EVEnemyTier::EX, EVElementType::Null,  EVElementType::None,   5, true, true, 3, 50000, 5000, 8500.f, 285.f, 78.f, 18.f, 240.f, 72.f, TEXT("Zone 8 Lord. EX-tier preview. NG+ Gauntlet foreshadow. GDD §14/22.") };
    inline const FVEnemyDef LRD_NullCrownedAspirant   = { Lords::NullCrownedAspirant,   EVEnemyTier::SS, EVElementType::Null,  EVElementType::Light,  5, true, true, 3, 25000, 2200, 5000.f, 210.f, 68.f, 15.f, 185.f, 60.f, TEXT("Zone 9 Lord. SS-tier. Undercroft of Fraterna. GDD §14.") };

    // ─── ARCHONS ──────────────────────────────────────────────────────────────

    /**
     * VALDRIS — Archon of Frozen Null.
     * Phase 1: Ice barrage + Frozen status spam.
     * Phase 2 (66% HP): Null Aegis — ice absorbs Null damage; requires Resonance Disc.
     * Phase 3 (33% HP): Desperate Null Surge — all Null Shields reset.
     * Weakness across all phases: Resonance Disc interaction + Fire.
     */
    inline const FVEnemyDef ARCH_Valdris = {
        Archons::Valdris, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Fire,
        5, true, true, 3,
        15000, 3000,
        3000.f, 165.f, 60.f, 14.f, 145.f, 50.f,   // HP ATK DEF SPD MAG RES
        TEXT("Archon 1. Ice/Null. 5 shields (3 Ice + 2 Null). Resonance Disc + Fire weakness. GDD §15.")
    };

    /**
     * SYRETH — Archon of Void Wind.
     * Phase 1: Air mobility — repositions every turn.
     * Phase 2 (66% HP): Void Cyclone — all party forced to Mid row.
     * Phase 3 (33% HP): Null Gale — Air becomes Null; bypasses row protection.
     * Weakness: Earth anchors form (prevents repositioning).
     */
    inline const FVEnemyDef ARCH_Syreth = {
        Archons::Syreth, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Earth,
        5, true, true, 3,
        15000, 3000,
        2800.f, 155.f, 52.f, 20.f, 140.f, 48.f,   // HP ATK DEF SPD MAG RES — fastest Archon
        TEXT("Archon 2. Air/Null. 5 shields. Earth anchors movement. GDD §15.")
    };

    /**
     * THESSAN — Archon of the Drowned Mirror.
     * Phase 1: Water mirror copies of party members (fake HP bars).
     * Phase 2 (66% HP): Mirror breaks — reveals true form; Null Tide inflicts Paranoia.
     * Phase 3 (33% HP): Drowned Convergence — all Null shields + Water shields reload.
     * Weakness: Fire + Wind combo disrupts mirror projection.
     */
    inline const FVEnemyDef ARCH_Thessan = {
        Archons::Thessan, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Fire,
        5, true, true, 3,
        15000, 3000,
        3100.f, 160.f, 58.f, 13.f, 150.f, 52.f,   // HP ATK DEF SPD MAG RES — high HP, magic-heavy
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
    inline const FVEnemyDef ARCH_Kael = {
        Archons::Kael, EVEnemyTier::S,
        EVElementType::Fire, EVElementType::Fire,    // Fire is weakness in Phase 3
        5, true, true, 3,
        15000, 3000,
        3200.f, 170.f, 55.f, 15.f, 160.f, 50.f,   // HP ATK DEF SPD MAG RES — ATK-forward fire type
        TEXT("Archon 4. Fire (P3 self-weakness). TRUE ENDING dialogue. Mercy Break achievement. GDD §15.")
    };

    /**
     * MORRUTH — Archon of Unmade Foundation.
     * Phase 1: Earth colossus — high DEF, break-through required.
     * Phase 2 (66% HP): Null Core exposed — Nullhunter triple damage window.
     * Phase 3 (33% HP): Foundation Collapse — arena-wide Nullrift damage each turn.
     * Weakness: Nullhunter class deals 3× damage to the exposed core (GDD §14 and §15).
     */
    inline const FVEnemyDef ARCH_Morruth = {
        Archons::Morruth, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Earth,
        5, true, true, 3,
        15000, 3000,
        3500.f, 155.f, 70.f, 10.f, 130.f, 55.f,   // HP ATK DEF SPD MAG RES — highest HP/DEF; slowest Archon
        TEXT("Archon 5. Earth/Null. Nullhunter 3x damage to core in Phase 2. GDD §15.")
    };

    /**
     * ELARETH — Archon of Hollow Radiance.
     * Phase 1: Light purge — party Blind on failed DEF checks.
     * Phase 2 (66% HP): Hollow Mirror — inverts Light to Null; heals on Light damage received.
     * Phase 3 (33% HP): Radiant Void — Nullrift stacks double rate for party.
     * Weakness: Shadow element (only element not inverted in Phase 2).
     */
    inline const FVEnemyDef ARCH_Elareth = {
        Archons::Elareth, EVEnemyTier::S,
        EVElementType::Null, EVElementType::Shadow,
        5, true, true, 3,
        15000, 3000,
        3000.f, 158.f, 58.f, 16.f, 155.f, 52.f,   // HP ATK DEF SPD MAG RES — high MAG; second-fastest Archon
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
    inline const FVEnemyDef ARCH_Voryn = {
        Archons::Voryn, EVEnemyTier::S,
        EVElementType::Null, EVElementType::None,   // no elemental weakness; defeated by half-race dual use
        5, true, true, 3,
        15000, 3000,
        3300.f, 168.f, 60.f, 17.f, 162.f, 55.f,   // HP ATK DEF SPD MAG RES — fast mirror; highest combined offense
        TEXT("Archon 7. Shadow/Null. Copies all party skills. Blind spot: half-race dual ability. GDD §15.")
    };

    // ─── PHASE 105 — MID-GAME FIELD EXPANSION ────────────────────────────────
    // 30 new field enemies organized by kingdom. Stat budgets follow Phase 92 tier reference:
    //   E: HP 110–130, ATK 20–26, DEF 10–14, SPD 10–16, MAG 0–18, RES 8–10
    //   D: HP 200–220, ATK 35–40, DEF 15–18, SPD 12–16, MAG 0–35, RES 12–14
    //   C: HP 380–560, ATK 50–68, DEF 22–36, SPD 8–16, MAG 0–50, RES 16–24
    //   B: HP 700, ATK 78, DEF 32, SPD 14, MAG 62, RES 26

    // ── Traderna ──────────────────────────────────────────────────────────────

    inline const FVEnemyDef TRD_RoadProwler      = { Traderna::RoadProwler,      EVEnemyTier::E, EVElementType::None,  EVElementType::Light,  1, false, false, 1,  40,  20, 115.f, 24.f, 12.f, 14.f,  0.f,  8.f, TEXT("Highway bandit. Physical/Null. 1 Null shield. Traderna roads. GDD §13.") };
    inline const FVEnemyDef TRD_IronhideContract = { Traderna::IronhideContract, EVEnemyTier::D, EVElementType::Earth, EVElementType::Air,    0, false, false, 1, 100,  48, 220.f, 38.f, 18.f, 10.f,  0.f, 13.f, TEXT("Armored mercenary. High DEF; low SPD. No shield. Traderna. GDD §13.") };
    inline const FVEnemyDef TRD_MireRatSwarm     = { Traderna::MireRatSwarm,     EVEnemyTier::E, EVElementType::None,  EVElementType::Fire,   0, false, false, 1,  38,  18, 110.f, 22.f, 10.f, 16.f,  0.f,  8.f, TEXT("Pack-attacks x3 per turn; individually fragile. No shield. Traderna. GDD §13.") };

    // ── Aethori ───────────────────────────────────────────────────────────────

    inline const FVEnemyDef AET_GaleMantis       = { Aethori::GaleMantis,       EVEnemyTier::E, EVElementType::Air,   EVElementType::Earth,  0, false, false, 1,  36,  16, 110.f, 20.f, 10.f, 16.f, 16.f,  8.f, TEXT("Fast gliding mantis. Dizzy on crit. No shield. Aethori sky fields. GDD §13.") };
    inline const FVEnemyDef AET_SkyshellTortoise = { Aethori::SkyshellTortoise, EVEnemyTier::D, EVElementType::Earth, EVElementType::Air,    1, false, false, 1,  90,  45, 215.f, 35.f, 18.f, 10.f,  0.f, 13.f, TEXT("Stone-plated; high DEF. 1 Earth shield. Aethori islands. GDD §13.") };
    inline const FVEnemyDef AET_ThunderSprite    = { Aethori::ThunderSprite,    EVEnemyTier::D, EVElementType::Air,   EVElementType::Earth,  2, false, false, 1, 110,  55, 200.f, 36.f, 14.f, 16.f, 34.f, 12.f, TEXT("Magic-forward. Stun on crit. 2 Air shields. Aethori storm corridors. GDD §13.") };
    inline const FVEnemyDef AET_NullwindColossus = { Aethori::NullwindColossus, EVEnemyTier::C, EVElementType::Null,  EVElementType::Earth,  2, false, false, 1, 260, 100, 420.f, 56.f, 24.f, 12.f, 45.f, 18.f, TEXT("Null/Air. 2 shields. Miniboss role in Driftfall lower levels. GDD §13.") };

    // ── Rimvael ───────────────────────────────────────────────────────────────

    inline const FVEnemyDef RIM_GlacierHatchling = { Rimvael::GlacierHatchling, EVEnemyTier::E, EVElementType::Ice,   EVElementType::Fire,   0, false, false, 1,  38,  18, 120.f, 22.f, 12.f, 14.f, 14.f,  9.f, TEXT("Ice wyrm hatchling. Low Frozen chance on hit. Rimvael tundra. GDD §13.") };
    inline const FVEnemyDef RIM_FrostGolem       = { Rimvael::FrostGolem,       EVEnemyTier::D, EVElementType::Ice,   EVElementType::Fire,   1, false, false, 1, 100,  50, 218.f, 36.f, 18.f,  9.f, 20.f, 14.f, TEXT("Ice; very high DEF; low SPD. 1 Ice shield. Glacial caves. GDD §13.") };
    inline const FVEnemyDef RIM_BlizzardStalker  = { Rimvael::BlizzardStalker,  EVEnemyTier::D, EVElementType::Ice,   EVElementType::Fire,   2, false, false, 1, 105,  52, 205.f, 38.f, 15.f, 16.f, 26.f, 12.f, TEXT("Fast ice predator. Inflicts Slow. 2 Ice shields. Rimvael overworld. GDD §13.") };

    // ── Embral ────────────────────────────────────────────────────────────────

    inline const FVEnemyDef EMB_EmberSalamander  = { Embral::EmberSalamander,  EVEnemyTier::E, EVElementType::Fire,  EVElementType::Water,  0, false, false, 1,  40,  20, 115.f, 24.f, 11.f, 14.f, 18.f,  8.f, TEXT("Volcanic salamander. Burn chance on hit. Embral caves. GDD §13.") };
    inline const FVEnemyDef EMB_MagmaCrab        = { Embral::MagmaCrab,        EVEnemyTier::D, EVElementType::Fire,  EVElementType::Water,  1, false, false, 1,  95,  48, 210.f, 37.f, 18.f, 10.f,  0.f, 13.f, TEXT("High DEF; Burn aura damages melee attackers. 1 Fire shield. Embral. GDD §13.") };
    inline const FVEnemyDef EMB_AshforgedGuard   = { Embral::AshforgedGuard,   EVEnemyTier::C, EVElementType::Null,  EVElementType::Water,  2, false, false, 1, 250,  95, 430.f, 58.f, 28.f, 10.f, 38.f, 20.f, TEXT("Null-Forged Fire construct. Guard of Cinderhollow. 2 shields. GDD §13.") };

    // ── Durmghal ──────────────────────────────────────────────────────────────

    inline const FVEnemyDef DRM_DeepTroll        = { Durmghal::DeepTroll,        EVEnemyTier::D, EVElementType::Earth, EVElementType::Air,   0, false, false, 1, 105,  50, 220.f, 40.f, 17.f,  9.f,  0.f, 12.f, TEXT("Earth; very high HP for tier; Bleed on hit. Deep caverns. GDD §13.") };
    inline const FVEnemyDef DRM_FungalHorror     = { Durmghal::FungalHorror,     EVEnemyTier::D, EVElementType::Earth, EVElementType::Fire,   0, false, false, 1, 100,  48, 205.f, 36.f, 14.f, 12.f, 30.f, 12.f, TEXT("Earth/Null. Inflicts Poison. No shield. Durmghal dim caverns. GDD §13.") };
    inline const FVEnemyDef DRM_RiftbornColossus = { Durmghal::RiftbornColossus, EVEnemyTier::C, EVElementType::Null,  EVElementType::Air,    3, false, false, 1, 260, 100, 540.f, 64.f, 36.f,  8.f, 30.f, 22.f, TEXT("Earth/Null stone giant. 3 shields; very high DEF. Ring Seven approach. GDD §13.") };
    inline const FVEnemyDef DRM_VoidboreWyrm     = { Durmghal::VoidboreWyrm,     EVEnemyTier::B, EVElementType::Null,  EVElementType::Air,    3, false, false, 1, 580, 190,  700.f, 78.f, 32.f, 14.f, 60.f, 26.f, TEXT("High ATK; Nullrift aura; multi-row attacks. Named tunnel boss. GDD §13.") };

    // ── Lumaveth ──────────────────────────────────────────────────────────────

    inline const FVEnemyDef LUM_HollowDryad      = { Lumaveth::HollowDryad,      EVEnemyTier::D, EVElementType::Light, EVElementType::Shadow, 0, false, false, 1,  95,  45, 210.f, 35.f, 14.f, 12.f, 30.f, 13.f, TEXT("Light; heals allies each turn. Priority target. Lumaveth groves. GDD §13.") };
    inline const FVEnemyDef LUM_LightWispSwarm   = { Lumaveth::LightWispSwarm,   EVEnemyTier::D, EVElementType::Light, EVElementType::Shadow, 0, false, false, 1, 100,  48, 210.f, 36.f, 12.f, 16.f, 32.f, 10.f, TEXT("3-hit combo per turn; fragile. Shadow insta-breaks. No shield. Lumaveth. GDD §13.") };
    inline const FVEnemyDef LUM_NullbarkTreant   = { Lumaveth::NullbarkTreant,   EVEnemyTier::C, EVElementType::Null,  EVElementType::Shadow, 2, false, false, 1, 250,  92, 440.f, 55.f, 28.f,  9.f, 42.f, 20.f, TEXT("Corrupted treant. Applies Paranoia on hit. 2 shields. Lumaveth deep grove. GDD §13.") };
    inline const FVEnemyDef LUM_RadiantConstruct = { Lumaveth::RadiantConstruct, EVEnemyTier::C, EVElementType::Light, EVElementType::Shadow, 1, false, false, 1, 240,  88, 410.f, 52.f, 26.f, 11.f, 46.f, 22.f, TEXT("Light golem; reflects partial elemental damage. 1 Light shield. Lumaveth. GDD §13.") };

    // ── Ferakhul ──────────────────────────────────────────────────────────────

    inline const FVEnemyDef FRK_PridelandsHunter = { Ferakhul::PridelandsHunter, EVEnemyTier::D, EVElementType::Earth, EVElementType::Air,    0, false, false, 1, 100,  46, 208.f, 38.f, 14.f, 15.f,  0.f, 12.f, TEXT("Pack tactics — +ATK per living ally. No shield. Ferakhul savanna. GDD §13.") };
    inline const FVEnemyDef FRK_RuinFragment     = { Ferakhul::RuinFragment,     EVEnemyTier::D, EVElementType::Earth, EVElementType::Air,    1, false, false, 1,  95,  44, 215.f, 36.f, 17.f, 11.f,  0.f, 13.f, TEXT("Animated ruins shard. 1 Earth shield. Ancient Grounds approach. GDD §13.") };
    inline const FVEnemyDef FRK_AncientSentinel  = { Ferakhul::AncientSentinel,  EVEnemyTier::C, EVElementType::Null,  EVElementType::Air,    2, false, false, 1, 255,  96, 460.f, 60.f, 32.f,  9.f, 36.f, 20.f, TEXT("Earth/Null. Reduces party SPD aura. 2 shields. Ferakhul ruins. GDD §13.") };
    inline const FVEnemyDef FRK_SavageRiftstrider= { Ferakhul::SavageRiftstrider,EVEnemyTier::B, EVElementType::Earth, EVElementType::Air,    2, false, false, 1, 560, 185,  700.f, 78.f, 30.f, 16.f, 58.f, 26.f, TEXT("Apex predator. Bleed + Paranoia on hit. Named hunt target. Ferakhul. GDD §13.") };

    // ── Noxvael ───────────────────────────────────────────────────────────────

    inline const FVEnemyDef NOX_ShadowOperative  = { Noxvael::ShadowOperative,  EVEnemyTier::D, EVElementType::Shadow,EVElementType::Light,   0, false, false, 1, 100,  46, 200.f, 36.f, 13.f, 15.f, 28.f, 12.f, TEXT("Inflicts Blind; high evasion trait. No shield. Noxvael city patrol. GDD §13.") };
    inline const FVEnemyDef NOX_MirrorPhantom    = { Noxvael::MirrorPhantom,    EVEnemyTier::D, EVElementType::Shadow,EVElementType::Light,   0, false, false, 1, 100,  48, 205.f, 38.f, 14.f, 14.f, 32.f, 12.f, TEXT("Copies target HP at battle start. Shadow/Null. No shield. Mirror labyrinths. GDD §13.") };
    inline const FVEnemyDef NOX_NightWarden      = { Noxvael::NightWarden,      EVEnemyTier::C, EVElementType::Shadow,EVElementType::Light,   2, false, false, 1, 245,  90, 400.f, 55.f, 25.f, 14.f, 45.f, 20.f, TEXT("Shadow; applies Paranoia + Slow. 2 shields. Noxvael inner city. GDD §13.") };

    // ── Selmyra ───────────────────────────────────────────────────────────────

    inline const FVEnemyDef SEL_UndercroftRevenant  = { Selmyra::UndercroftRevenant,  EVEnemyTier::D, EVElementType::Shadow,EVElementType::Light,  0, false, false, 1, 105,  50, 218.f, 38.f, 15.f, 12.f, 26.f, 13.f, TEXT("Revives once after first defeat at 30% HP. Shadow/Null. Selmyra undercroft. GDD §13.") };
    inline const FVEnemyDef SEL_FragmentedKnight    = { Selmyra::FragmentedKnight,    EVEnemyTier::D, EVElementType::Shadow,EVElementType::Light,  0, false, false, 1,  98,  48, 200.f, 36.f, 14.f, 14.f, 22.f, 12.f, TEXT("Inflicts Bleed + NullriftStack. Fragile but threatening. No shield. GDD §13.") };
    inline const FVEnemyDef SEL_VeilboundConsecrate = { Selmyra::VeilboundConsecrate, EVEnemyTier::C, EVElementType::Null,  EVElementType::Light,  2, false, false, 1, 250,  92, 420.f, 56.f, 25.f, 12.f, 48.f, 20.f, TEXT("NullriftStack aura + Burn. 2 shields. Undercroft of Fraterna halls. GDD §13.") };

} // namespace VEnemyDefs
