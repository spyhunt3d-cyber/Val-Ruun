#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"             // EVElementType, EVClassType
#include "Classes/VSkillNode.h" // EVSkillNodeType, EVTargetScope, EVSkillActionSlot

/**
 * VAllSkillsData.h
 *
 * Static const definitions for all 153 skill nodes in Valdruun.
 *
 * BREAKDOWN
 * ──────────
 * Class skill trees:  11 classes × 8 nodes = 88 nodes
 * Weapon skill trees: 13 types  × 5 nodes = 65 nodes
 * Total:                                    153 nodes
 *
 * PER-CLASS NODE LAYOUT (8 nodes per class)
 * ─────────────────────────────────────────
 * Tier 1 (nodes 1–2): Basic combat skills, 1 SP each. MinLevel 1.
 * Tier 2 (nodes 3–4): Improved skills, 2 SP each. MinLevel 6.
 * Tier 3 (nodes 5–6): Advanced skills, 2 SP each. MinLevel 12.
 * Tier 4 (node  7):   Signature skill — 3 SP, MinLevel 16. GDD §5.3.
 * Tier 5 (node  8):   Forbidden Technique — 5 SP, MinLevel 25. GDD §5.3.
 *
 * PER-WEAPON NODE LAYOUT (5 nodes per weapon type)
 * ─────────────────────────────────────────────────
 * Tier 1 (node 1): Basic weapon skill, 1 SP.
 * Tier 2 (nodes 2–3): Advanced techniques, 2 SP each.
 * Tier 3 (node 4): Expert skill, 2 SP.
 * Mastery (node 5): Passive mastery bonus, 2 SP. NodeType=Mastery.
 *
 * SP COST CONSTANTS (VGameConstants.h)
 * ─────────────────────────────────────
 * Standard nodes:      1–2 SP
 * Signature skill:     3 SP (GDD §5.3: SignatureSkillSPCost)
 * Forbidden Technique: 5 SP (GDD §5.3: ForbiddenTechniqueSPCost)
 *
 * USAGE
 * ──────
 * Content Browser assets named: DA_Skill_<ClassPrefix>_<NodeID>
 * e.g. DA_Skill_RUI_Cleave, DA_Skill_MIR_EchoBlade, DA_Skill_WT_Longsword_SoldiersCut
 * VDataRegistry::GetSkill(VSkillIDs::Ruinedge::Cleave) is the lookup pattern.
 *
 * GDD references:
 *   §11 — All 11 Classes (skill tree overview)
 *   §5.3 — Skill points, tier costs, Signature/Forbidden gates
 */


// =============================================================================
// SKILL NODE DEFINITION POD STRUCT
// =============================================================================

/**
 * FVSkillNodeDef
 *
 * Plain-old-data mirror of UVSkillNode for use as compile-time constants.
 * Matches UVSkillNode fields — see Classes/VSkillNode.h for documentation.
 *
 * NOTE: SkillDescription is a designer note, not FText (no localization needed
 * at this layer — actual FText lives in the Content Browser DataAsset).
 */
struct FVSkillNodeDef
{
    FName               NodeID;
    int32               Tier            = 1;
    EVSkillNodeType     NodeType        = EVSkillNodeType::Standard;
    int32               SPCost          = 1;
    bool                bIsPassive      = false;
    EVElementType       SkillElement    = EVElementType::None;
    int32               MinLevel        = 1;
    const TCHAR*        SkillDescription;   // designer note; match DataAsset Description
};


// =============================================================================
// CLASS SKILL NODE IDs — ALL 11 CLASSES
// =============================================================================

/**
 * VSkillIDs
 *
 * One sub-namespace per class and per weapon type. All NodeIDs are FName
 * constants matching the NodeID field in each UVSkillNode DataAsset.
 * Convention: <ClassPrefix>_<SkillName> (e.g. "RUI_Cleave", "MIR_EchoBlade")
 */
namespace VSkillIDs
{
    // ─── RUINEDGE ─────────────────────────────────────────────────────────────
    // High ATK/physical class. S-grade ATK, A-grade HP. Swordsman archetype.
    // GDD §11, stat table: HP-A, MP-C, ATK-S, DEF-C, SPD-B, MAG-D, RES-C
    namespace Ruinedge
    {
        inline const FName Cleave       = TEXT("RUI_Cleave");       // T1: AoE slash — hits all enemies in Vanguard row
        inline const FName IronGuard    = TEXT("RUI_IronGuard");    // T1: Passive DEF+12 while HP above 50%
        inline const FName RuinSlash    = TEXT("RUI_RuinSlash");    // T2: 1.8x ATK single target
        inline const FName BladeSurge   = TEXT("RUI_BladeSurge");   // T2: ATK+20% self buff for 2 turns then attack
        inline const FName ShatterEdge  = TEXT("RUI_ShatterEdge");  // T3: Deals +1 Break damage to Null Shields
        inline const FName CrimsonDrive = TEXT("RUI_CrimsonDrive"); // T3: 2.0x ATK + applies Bleed 3 turns
        inline const FName WarsEdge     = TEXT("RUI_WarsEdge");     // T4: Signature — 3.5x ATK single target. 3SP, Lv16+
        inline const FName Ruinfall     = TEXT("RUI_Ruinfall");     // T5: Forbidden — 2.0x ATK all enemies. 5SP, Lv25+
    }

    // ─── MIRRORCLAD ───────────────────────────────────────────────────────────
    // Speed/counter class. S-grade SPD, A-grade SPD further after parry.
    // GDD §11 stat table: HP-C, MP-B, ATK-B, DEF-B, SPD-A, MAG-B, RES-B
    namespace Mirrorclad
    {
        inline const FName MirrorStrike  = TEXT("MIR_MirrorStrike");  // T1: Counter-attack on next physical hit to self
        inline const FName QuickStep     = TEXT("MIR_QuickStep");     // T1: Reposition without spending Quick Action
        inline const FName EchoBlade     = TEXT("MIR_EchoBlade");     // T2: Copies the last attack used against the user
        inline const FName SilverParry   = TEXT("MIR_SilverParry");   // T2: Perfect parry — negate + counter at 1.4x ATK
        inline const FName PhantomDrift  = TEXT("MIR_PhantomDrift");  // T3: Dodge + 1.5x ATK on the same action
        inline const FName MirrorImage   = TEXT("MIR_MirrorImage");   // T3: Take 40% reduced damage for 2 turns
        inline const FName GlassFangs    = TEXT("MIR_GlassFangs");    // T4: Signature — damage scales with SPD stat, 3SP, Lv16+
        inline const FName Mirrorform    = TEXT("MIR_Mirrorform");    // T5: Forbidden — copy one enemy skill for this battle. 5SP, Lv25+
    }

    // ─── GRAVEWARDEN ──────────────────────────────────────────────────────────
    // Tank class. S-grade HP, S-grade DEF. Vanguard anchoring specialist.
    // GDD §11 stat table: HP-S, MP-D, ATK-A, DEF-S, SPD-D, MAG-D, RES-B
    namespace Gravewarden
    {
        inline const FName BulwarkStance  = TEXT("GRV_BulwarkStance");  // T1: Taunt — enemies must target self for 2 turns
        inline const FName StoneSkin      = TEXT("GRV_StoneSkin");      // T1: Passive DEF+20 when HP drops below 30%
        inline const FName GraveSlam      = TEXT("GRV_GraveSlam");      // T2: 1.6x ATK + Stun chance 40%
        inline const FName WardingShout   = TEXT("GRV_WardingShout");   // T2: Party DEF+15 for 3 turns
        inline const FName IronAegis      = TEXT("GRV_IronAegis");      // T3: Absorb next 2 hits directed at any ally
        inline const FName CrushingBlow   = TEXT("GRV_CrushingBlow");   // T3: 2.2x ATK + applies Brunt 3 turns
        inline const FName UnbreakingVow  = TEXT("GRV_UnbreakingVow");  // T4: Signature — immune to all damage for 1 turn, 3SP, Lv16+
        inline const FName GravesFall     = TEXT("GRV_GravesFall");     // T5: Forbidden — 1.0x ATK all enemies + Stagger all, 5SP, Lv25+
    }

    // ─── LOOMCASTER ───────────────────────────────────────────────────────────
    // Pure magic class. S-grade MAG, S-grade MP. Seven elements available.
    // GDD §11 stat table: HP-D, MP-S, ATK-C, DEF-D, SPD-B, MAG-S, RES-A
    namespace Loomcaster
    {
        inline const FName ElementalWeave   = TEXT("LOM_ElementalWeave");   // T1: 1.4x MAG single target — element matches equipped weapon
        inline const FName LoomThread       = TEXT("LOM_LoomThread");       // T1: Passive +10% MAG scaling on all spells
        inline const FName WovenBarrage     = TEXT("LOM_WovenBarrage");     // T2: 1.2x MAG × 3 random hits, element-split
        inline const FName ManaVeil         = TEXT("LOM_ManaVeil");         // T2: Restore 20% MP; remove one status effect from self
        inline const FName SevenfoldStrand  = TEXT("LOM_SevenfoldStrand");  // T3: 1.0x MAG hits 7 targets (enemies and allies randomly) — high chaos
        inline const FName ElementalMastery = TEXT("LOM_ElementalMastery"); // T3: Next spell ignores elemental resistance
        inline const FName ArchWeave        = TEXT("LOM_ArchWeave");        // T4: Signature — 3.5x MAG to single target + element weakness forced, 3SP, Lv16+
        inline const FName WorldUnraveling  = TEXT("LOM_WorldUnraveling");  // T5: Forbidden — 2.2x MAG all enemies, all elements simultaneously, 5SP, Lv25+
    }

    // ─── NULLHUNTER ───────────────────────────────────────────────────────────
    // Anti-Null specialist. High SPD and RES. Deals triple damage to Null Shield cores.
    // GDD §11 stat table: HP-C, MP-B, ATK-B, DEF-C, SPD-A, MAG-B, RES-A
    // GDD §14 Zone 5: "Nullhunter deals triple damage to core."
    namespace Nullhunter
    {
        inline const FName NullRead        = TEXT("NUH_NullRead");        // T1: Reveal enemy Null Shield element composition this battle
        inline const FName VoidStep        = TEXT("NUH_VoidStep");        // T1: Dodge Null-element attacks; +RES vs Nullrift stacks
        inline const FName ShieldBreaker   = TEXT("NUH_ShieldBreaker");   // T2: Deals 2x Break damage to Null Shields
        inline const FName PurgeShot       = TEXT("NUH_PurgeShot");       // T2: 1.6x ATK + removes 1 Nullrift Stack from any target
        inline const FName AnchorPierce    = TEXT("NUH_AnchorPierce");    // T3: 2.0x ATK + ignores DEF if target has Nullrift Stack
        inline const FName NullTrace       = TEXT("NUH_NullTrace");       // T3: Party immune to Nullrift Stack accumulation for 3 turns
        inline const FName VoidExecutioner = TEXT("NUH_VoidExecutioner"); // T4: Signature — 3× damage multiplier vs Null element targets, 3SP, Lv16+
        inline const FName NullAnnihilator = TEXT("NUH_NullAnnihilator"); // T5: Forbidden — 1 guaranteed Break on every Null Shield layer, 5SP, Lv25+
    }

    // ─── SPIRITCALLER ─────────────────────────────────────────────────────────
    // Summon and spirit magic class. High MAG and MP.
    // GDD §11 stat table: HP-B, MP-A, ATK-C, DEF-C, SPD-B, MAG-A, RES-B
    namespace Spiritcaller
    {
        inline const FName SpiritBolt     = TEXT("SPC_SpiritBolt");     // T1: 1.3x MAG, minor elemental bonus based on current zone
        inline const FName SpiritShield   = TEXT("SPC_SpiritShield");   // T1: Summon spirit barrier — absorbs one attack on any ally
        inline const FName CallOfNature   = TEXT("SPC_CallOfNature");   // T2: 1.5x MAG + applies Slow to target (spirit winds)
        inline const FName SpiritMending  = TEXT("SPC_SpiritMending");  // T2: Restore 35% HP to one ally; cleanse one status effect
        inline const FName AncestralWrath = TEXT("SPC_AncestralWrath"); // T3: 2.0x MAG + randomly applies one status effect per hit
        inline const FName SpiritVeil     = TEXT("SPC_SpiritVeil");     // T3: Party RES+25 for 3 turns; Nullrift accumulation -50%
        inline const FName GreatSummoning = TEXT("SPC_GreatSummoning"); // T4: Signature — summon ancestral spirit for 3 free attacks, 3SP, Lv16+
        inline const FName SpiritOverload = TEXT("SPC_SpiritOverload"); // T5: Forbidden — channel all Burst Bar into a MAG 4.0x hit, 5SP, Lv25+
    }

    // ─── VEILTHREAD ───────────────────────────────────────────────────────────
    // Evasion/SPD class. S-grade SPD. Assassination and repositioning.
    // GDD §11 stat table: HP-C, MP-B, ATK-B, DEF-C, SPD-S, MAG-B, RES-C
    namespace Veilthread
    {
        inline const FName ShadowStitch    = TEXT("VLT_ShadowStitch");    // T1: 1.2x ATK + move to any row without Quick Action
        inline const FName ThreadStep      = TEXT("VLT_ThreadStep");      // T1: Passive — 20% chance to avoid any attack
        inline const FName BlindingThread  = TEXT("VLT_BlindingThread");  // T2: 1.4x ATK + applies Blind 2 turns
        inline const FName SilkTrap        = TEXT("VLT_SilkTrap");        // T2: Set a trap — next enemy that attacks self triggers Stun
        inline const FName FlickerStab     = TEXT("VLT_FlickerStab");     // T3: SPD-scaled 2.0x ATK; higher SPD = higher damage
        inline const FName VeilForm        = TEXT("VLT_VeilForm");        // T3: Invisible for 2 turns — enemies cannot target self
        inline const FName ThreadMastery   = TEXT("VLT_ThreadMastery");   // T4: Signature — three SPD-scaled hits, 3SP, Lv16+
        inline const FName VeilShred       = TEXT("VLT_VeilShred");       // T5: Forbidden — teleport attack 3.0x ATK, bypasses Vanguard row bonus, 5SP, Lv25+
    }

    // ─── VOIDTRACKER ──────────────────────────────────────────────────────────
    // Tracker/void abilities. High ATK and SPD. Keth's class.
    // GDD §11 stat table: HP-C, MP-B, ATK-A, DEF-C, SPD-A, MAG-C, RES-B
    // GDD §3.5: Voidtracker's Resonance Scan reveals chain reaction conditions.
    namespace Voidtracker
    {
        inline const FName TrackingShot    = TEXT("VDT_TrackingShot");    // T1: 1.4x ATK ranged; marks target — next ally attack +10% damage
        inline const FName VoidSense       = TEXT("VDT_VoidSense");       // T1: Detect all chain reaction conditions for this battle (GDD §3.5)
        inline const FName VoidArrow       = TEXT("VDT_VoidArrow");       // T2: 1.6x ATK + ignores row damage reduction
        inline const FName HuntingMark     = TEXT("VDT_HuntingMark");     // T2: Mark target — they take +20% damage from all sources for 3 turns
        inline const FName PhaseShot       = TEXT("VDT_PhaseShot");       // T3: 1.8x ATK + applies Paranoia to target
        inline const FName ResonanceScan   = TEXT("VDT_ResonanceScan");   // T3: Reveal all enemy skills and phase-change thresholds
        inline const FName VoidBurst       = TEXT("VDT_VoidBurst");       // T4: Signature — 2.8x ATK to marked target; Burst Bar +30, 3SP, Lv16+
        inline const FName NullPursuit     = TEXT("VDT_NullPursuit");     // T5: Forbidden — unavoidable 3.0x ATK; ignores all shields, 5SP, Lv25+
    }

    // ─── STORMCALLER ──────────────────────────────────────────────────────────
    // Air/lightning magic class. S-grade SPD, B-grade MAG. Fast caster.
    // GDD §11 stat table: HP-C, MP-B, ATK-B, DEF-D, SPD-S, MAG-B, RES-C
    namespace Stormcaller
    {
        inline const FName LightningBolt   = TEXT("STM_LightningBolt");   // T1: 1.3x MAG, Air element, chance to apply Stun
        inline const FName GaleStep        = TEXT("STM_GaleStep");        // T1: +8 SPD permanently (passive, unlocked once)
        inline const FName ThunderStrike   = TEXT("STM_ThunderStrike");   // T2: 1.6x MAG Air + applies Dizzy 2 turns
        inline const FName WindWall        = TEXT("STM_WindWall");        // T2: Ranged/Air attacks against party miss 40% for 2 turns
        inline const FName StormSurge      = TEXT("STM_StormSurge");      // T3: 1.8x MAG Air all enemies; Burst Bar fills +15 per hit
        inline const FName EyeOfTheStorm   = TEXT("STM_EyeOfTheStorm");   // T3: Self SPD×2 for 1 turn; act twice next turn
        inline const FName TempestCall     = TEXT("STM_TempestCall");     // T4: Signature — 3.2x MAG Air; applies Slow + Dizzy to all enemies, 3SP, Lv16+
        inline const FName WorldStorm      = TEXT("STM_WorldStorm");      // T5: Forbidden — 2.5x MAG Air all enemies + all allies gain +Burst 20, 5SP, Lv25+
    }

    // ─── RESONANCE BLADE ──────────────────────────────────────────────────────
    // Balanced Vethran-resonance class. B-grade across all stats.
    // Unique: can disrupt Nullrift and activate Resonance interactions.
    // GDD §11 stat table: HP-B, MP-B, ATK-B, DEF-B, SPD-B, MAG-B, RES-B
    namespace ResonanceBlade
    {
        inline const FName ResonanceCut    = TEXT("RSN_ResonanceCut");    // T1: 1.2x ATK; ignores elemental resistance
        inline const FName HarmonyRead     = TEXT("RSN_HarmonyRead");     // T1: Passive — 10% chance each turn to restore 5% MP
        inline const FName FrequencyBlade  = TEXT("RSN_FrequencyBlade");  // T2: 1.5x ATK; damage type shifts to match target's weakness
        inline const FName ResonantShield  = TEXT("RSN_ResonantShield");  // T2: Party RES+20 for 2 turns; Null element damage -50%
        inline const FName NullDisrupt     = TEXT("RSN_NullDisrupt");     // T3: Remove 1 Null Shield layer guaranteed + 1.6x ATK (Resonance Disc synergy)
        inline const FName EchoChain       = TEXT("RSN_EchoChain");       // T3: 1.4x ATK × 3 hits; each hit chains 20% damage to adjacent enemy
        inline const FName FullResonance   = TEXT("RSN_FullResonance");   // T4: Signature — 3.0x ATK; removes ALL elemental weaknesses from party for 2 turns, 3SP, Lv16+
        inline const FName CascadeStrike   = TEXT("RSN_CascadeStrike");   // T5: Forbidden — 2.0x ATK all enemies; activates all chain reactions in one action, 5SP, Lv25+
    }

    // ─── BLOODRITE HEALER ─────────────────────────────────────────────────────
    // Support/healing class. S-grade MAG for heals, A-grade RES. Low ATK.
    // GDD §11 stat table: HP-B, MP-A, ATK-D, DEF-C, SPD-C, MAG-S, RES-A
    namespace BloodriteHealer
    {
        inline const FName BloodMend       = TEXT("BRH_BloodMend");       // T1: Restore 40% HP to one ally (MAG scaling)
        inline const FName LifeVeil        = TEXT("BRH_LifeVeil");        // T1: Passive — when any ally drops below 25% HP, auto-restore 15% HP once per battle
        inline const FName PartyMend       = TEXT("BRH_PartyMend");       // T2: Restore 25% HP to all allies
        inline const FName StatusPurge     = TEXT("BRH_StatusPurge");     // T2: Remove all status effects from one ally
        inline const FName BloodFortify    = TEXT("BRH_BloodFortify");    // T3: Party ATK+10 and DEF+10 for 3 turns (blood enhancement)
        inline const FName SoulRevive      = TEXT("BRH_SoulRevive");      // T3: Revive fallen ally at 60% HP (no item consumed)
        inline const FName FullBloodRite   = TEXT("BRH_FullBloodRite");   // T4: Signature — restore 100% HP+MP to one ally; cleanse all statuses, 3SP, Lv16+
        inline const FName BloodSacrifice  = TEXT("BRH_BloodSacrifice"); // T5: Forbidden — self takes 50% max HP as damage; all allies fully restored, 5SP, Lv25+
    }


// =============================================================================
// WEAPON SKILL NODE IDs — ALL 13 STANDARD WEAPON TYPES
// =============================================================================
// Special weapons (VoidBlade, BoneLance) share the Longsword and Spear trees
// respectively (same node pool; designers set shared references in the DataAsset).

    // ─── LONGSWORD (also used by VoidBlade) ──────────────────────────────────
    namespace WT_Longsword
    {
        inline const FName SoldiersCut    = TEXT("WT_LS_SoldiersCut");    // T1: 1.2x ATK basic sword skill
        inline const FName ShieldCleave   = TEXT("WT_LS_ShieldCleave");   // T2: +1 Break on all sword attacks (passive)
        inline const FName LungingStrike  = TEXT("WT_LS_LungingStrike");  // T2: 1.6x ATK; move to Vanguard after use
        inline const FName DuelistsEdge   = TEXT("WT_LS_DuelistsEdge");   // T3: 2.0x ATK; counters if target is Staggered
        inline const FName ValorsEdge     = TEXT("WT_LS_ValorsEdge");     // Mastery: passive +8% ATK with longsword equipped
    }

    // ─── GREATSWORD ───────────────────────────────────────────────────────────
    namespace WT_Greatsword
    {
        inline const FName EarthSplitter  = TEXT("WT_GS_EarthSplitter");  // T1: 1.5x ATK AoE front row
        inline const FName HeavyBlow      = TEXT("WT_GS_HeavyBlow");      // T2: 2.0x ATK + Stun chance 30%
        inline const FName SpinningReap   = TEXT("WT_GS_SpinningReap");   // T2: 1.2x ATK all enemies; repositions self to Mid
        inline const FName TitanBlade     = TEXT("WT_GS_TitanBlade");     // T3: 2.8x ATK single; ignores 50% DEF
        inline const FName TitanMastery   = TEXT("WT_GS_TitanMastery");   // Mastery: passive +15% damage on first attack each battle
    }

    // ─── DUAL BLADES ──────────────────────────────────────────────────────────
    namespace WT_DualBlades
    {
        inline const FName TwinSlash      = TEXT("WT_DB_TwinSlash");      // T1: 0.8x ATK × 2 hits
        inline const FName SpinningStrike = TEXT("WT_DB_SpinningStrike"); // T2: 0.7x ATK × 3 hits (Bleed stacks faster)
        inline const FName PoisonEdge     = TEXT("WT_DB_PoisonEdge");     // T2: 1.0x ATK × 2 + applies Poison
        inline const FName BladeDance     = TEXT("WT_DB_BladeDance");     // T3: 0.9x ATK × 4 hits; last hit guaranteed Bleed
        inline const FName BladeFlurry   = TEXT("WT_DB_BladeFlurry");    // Mastery: passive +5% per combo hit (stacks up to 4 hits)
    }

    // ─── RUNESWORD ────────────────────────────────────────────────────────────
    namespace WT_Runesword
    {
        inline const FName RuneSlash      = TEXT("WT_RS_RuneSlash");      // T1: 1.2x ATK + 0.5x MAG (hybrid scaling)
        inline const FName RuneBarrier    = TEXT("WT_RS_RuneBarrier");    // T2: MAG-based shield — absorb next magic attack
        inline const FName ElementalEdge  = TEXT("WT_RS_ElementalEdge"); // T2: 1.5x ATK; weapon gains the element of the zone's ley line
        inline const FName RuneExplosion  = TEXT("WT_RS_RuneExplosion"); // T3: 1.2x ATK × 2; second hit is pure elemental (MAG scaling)
        inline const FName RuneMastery    = TEXT("WT_RS_RuneMastery");   // Mastery: +12% MAG damage with runesword equipped
    }

    // ─── SHORTBOW ─────────────────────────────────────────────────────────────
    namespace WT_Shortbow
    {
        inline const FName QuickShot      = TEXT("WT_SB_QuickShot");      // T1: 1.1x ATK; can be used as Quick Action
        inline const FName PinningShot    = TEXT("WT_SB_PinningShot");    // T2: 1.3x ATK + applies Slow
        inline const FName MultiShot      = TEXT("WT_SB_MultiShot");      // T2: 0.7x ATK × 3 different targets
        inline const FName ArrowStorm     = TEXT("WT_SB_ArrowStorm");     // T3: 1.0x ATK × 5 random hits (all enemies)
        inline const FName SwiftBowMastery= TEXT("WT_SB_SwiftBowMastery");// Mastery: +6 SPD with shortbow equipped
    }

    // ─── SPIRIT RIFLE ─────────────────────────────────────────────────────────
    namespace WT_SpiritRifle
    {
        inline const FName SpiritShot     = TEXT("WT_SR_SpiritShot");     // T1: 1.3x ATK Air-element ranged
        inline const FName PiercingRound  = TEXT("WT_SR_PiercingRound");  // T2: 1.5x ATK; ignores row damage reduction
        inline const FName SpiritBurst    = TEXT("WT_SR_SpiritBurst");    // T2: 1.2x ATK + Dizzy 2 turns
        inline const FName ResonantRound  = TEXT("WT_SR_ResonantRound");  // T3: 2.0x ATK Air; removes 1 Null Shield layer
        inline const FName SpiritRifleMastery = TEXT("WT_SR_SpiritRifleMastery"); // Mastery: all ranged attacks +10% damage
    }

    // ─── THROWING KNIVES ──────────────────────────────────────────────────────
    namespace WT_ThrowingKnives
    {
        inline const FName QuickThrow     = TEXT("WT_TK_QuickThrow");     // T1: 0.7x ATK × 2 random targets (Quick Action)
        inline const FName PoisonKnife    = TEXT("WT_TK_PoisonKnife");    // T2: 0.9x ATK + Poison 3 turns
        inline const FName BlindingKnife  = TEXT("WT_TK_BlindingKnife");  // T2: 0.8x ATK + Blind 2 turns
        inline const FName KnifeStorm     = TEXT("WT_TK_KnifeStorm");     // T3: 0.6x ATK × 6 hits; 20% Bleed per hit
        inline const FName QuickfingerMastery = TEXT("WT_TK_QuickfingerMastery"); // Mastery: +8 SPD; throwing knives can be used as Quick Action once per turn
    }

    // ─── WAR HAMMER ───────────────────────────────────────────────────────────
    // Break specialist — GDD §3.2 Null Shield breaking
    namespace WT_WarHammer
    {
        inline const FName CrushingStrike = TEXT("WT_WH_CrushingStrike"); // T1: 1.2x ATK + +2 Break damage to Null Shields
        inline const FName ShieldSunder   = TEXT("WT_WH_ShieldSunder");   // T2: Destroys 1 Null Shield layer regardless of element
        inline const FName GroundBlow     = TEXT("WT_WH_GroundBlow");     // T2: 1.4x ATK AoE front row + Stun 30%
        inline const FName NullSmasher    = TEXT("WT_WH_NullSmasher");    // T3: 1.8x ATK; +3 Break damage; Stagger on shield break
        inline const FName HammerMastery  = TEXT("WT_WH_HammerMastery"); // Mastery: all hammer attacks permanently deal +2 Break damage
    }

    // ─── BATTLE AXE ───────────────────────────────────────────────────────────
    namespace WT_BattleAxe
    {
        inline const FName HewingBlow     = TEXT("WT_BA_HewingBlow");     // T1: 1.3x ATK with guaranteed Bleed
        inline const FName WildSwing      = TEXT("WT_BA_WildSwing");      // T2: 1.8x ATK; self DEF-10 for 1 turn (reckless)
        inline const FName CleaveThrough  = TEXT("WT_BA_CleaveThrough");  // T2: 1.1x ATK that hits front 2 enemies
        inline const FName BerserkerBlow  = TEXT("WT_BA_BerserkerBlow");  // T3: 2.2x ATK + applies Frenzy to self 2 turns
        inline const FName AxeMastery     = TEXT("WT_BA_AxeMastery");     // Mastery: every Bleed applied grants +5 ATK for the battle
    }

    // ─── GAUNTLETS ────────────────────────────────────────────────────────────
    namespace WT_Gauntlets
    {
        inline const FName JabCombo       = TEXT("WT_GT_JabCombo");       // T1: 0.6x ATK × 2 hits (counter-attack focus)
        inline const FName GuardBreak     = TEXT("WT_GT_GuardBreak");     // T2: 1.2x ATK + applies Brunt (DEF-15%) 3 turns
        inline const FName RetaliationFist= TEXT("WT_GT_RetaliationFist");// T2: Passive — counter any physical attack on self at 0.8x ATK
        inline const FName IronFistRain   = TEXT("WT_GT_IronFistRain");   // T3: 0.8x ATK × 4 hits; applies Stagger on 4th hit
        inline const FName IronbodyMastery= TEXT("WT_GT_IronbodyMastery");// Mastery: +12 DEF; counter attacks deal +25% damage
    }

    // ─── SPEAR (also base tree for BoneLance) ────────────────────────────────
    namespace WT_Spear
    {
        inline const FName LanceThrust    = TEXT("WT_SP_LanceThrust");    // T1: 1.3x ATK; hits Vanguard and Mid simultaneously
        inline const FName SweepingLance  = TEXT("WT_SP_SweepingLance"); // T2: 1.0x ATK all front-row enemies
        inline const FName PiercingThrust = TEXT("WT_SP_PiercingThrust");// T2: 1.5x ATK; ignores 30% DEF
        inline const FName DragonSpear    = TEXT("WT_SP_DragonSpear");    // T3: 2.0x ATK; pushes target to Rearguard
        inline const FName SpearMastery   = TEXT("WT_SP_SpearMastery");   // Mastery: +8 ATK; spear range attacks hit both Vanguard and Mid rows
    }

    // ─── BATTLE STAFF ─────────────────────────────────────────────────────────
    namespace WT_BattleStaff
    {
        inline const FName StaffStrike    = TEXT("WT_BS_StaffStrike");    // T1: 0.8x ATK + 0.6x MAG (split scaling)
        inline const FName EarthWard      = TEXT("WT_BS_EarthWard");      // T2: MAG-based Earth shield on self; reduces incoming Earth damage
        inline const FName StaffSpin      = TEXT("WT_BS_StaffSpin");      // T2: 0.9x ATK × 2 + knockback to Mid
        inline const FName ResonantSmash  = TEXT("WT_BS_ResonantSmash"); // T3: 1.5x ATK + 1.0x MAG; removes one Null Shield layer
        inline const FName StaffMastery   = TEXT("WT_BS_StaffMastery");   // Mastery: +8 ATK and +8 MAG with staff equipped
    }

    // ─── ORACLE STAFF ─────────────────────────────────────────────────────────
    namespace WT_OracleStaff
    {
        inline const FName ArcaneBlast    = TEXT("WT_OS_ArcaneBlast");    // T1: 1.4x MAG single target, any element
        inline const FName OracleVision   = TEXT("WT_OS_OracleVision");   // T2: Passive — each cast has 15% chance to refund its own SPCost
        inline const FName FocusedArcane  = TEXT("WT_OS_FocusedArcane"); // T2: 2.0x MAG single target; next spell from same caster +20%
        inline const FName MagisterBlast  = TEXT("WT_OS_MagisterBlast"); // T3: 2.4x MAG single target; applies Echo 2 turns
        inline const FName OracleMastery  = TEXT("WT_OS_OracleMastery"); // Mastery: +15% to all MAG-scaling damage; staves count as MAG weapons for chain reaction checks
    }

} // namespace VSkillIDs


// =============================================================================
// SKILL NODE DEFAULT DEFINITIONS
// =============================================================================

/**
 * VSkillNodeDefs
 *
 * One FVSkillNodeDef per skill node — expected default values for each
 * Content Browser DataAsset. Provides the SP cost, element, level gate,
 * and designer description that should match the UVSkillNode asset.
 *
 * Listed in the same order as VSkillIDs above.
 */
namespace VSkillNodeDefs
{
    // ─── RUINEDGE ─────────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef RUI_Cleave       = { VSkillIDs::Ruinedge::Cleave,      1, EVSkillNodeType::Standard,  1, false, EVElementType::None, 1,  TEXT("Slash all front-row enemies for 1.0× ATK. Basic AoE.") };
    inline constexpr FVSkillNodeDef RUI_IronGuard    = { VSkillIDs::Ruinedge::IronGuard,   1, EVSkillNodeType::Standard,  1, true,  EVElementType::None, 1,  TEXT("Passive: +12 DEF while HP > 50%.") };
    inline constexpr FVSkillNodeDef RUI_RuinSlash    = { VSkillIDs::Ruinedge::RuinSlash,   2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("1.8× ATK single target. Reliable high damage.") };
    inline constexpr FVSkillNodeDef RUI_BladeSurge   = { VSkillIDs::Ruinedge::BladeSurge,  2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("ATK+20% self for 2 turns, then immediately attack for 1.0× ATK.") };
    inline constexpr FVSkillNodeDef RUI_ShatterEdge  = { VSkillIDs::Ruinedge::ShatterEdge, 3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("Deals +1 Break damage to Null Shields on every hit this battle (passive for battle duration after use).") };
    inline constexpr FVSkillNodeDef RUI_CrimsonDrive = { VSkillIDs::Ruinedge::CrimsonDrive,3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("2.0× ATK + Bleed (5% HP/turn, 3 turns).") };
    inline constexpr FVSkillNodeDef RUI_WarsEdge     = { VSkillIDs::Ruinedge::WarsEdge,    4, EVSkillNodeType::Signature, 3, false, EVElementType::None, 16, TEXT("Signature: 3.5× ATK. One massive hit.") };
    inline constexpr FVSkillNodeDef RUI_Ruinfall     = { VSkillIDs::Ruinedge::Ruinfall,    5, EVSkillNodeType::Forbidden, 5, false, EVElementType::None, 25, TEXT("Forbidden: 2.0× ATK all enemies. Battlefield devastation.") };

    // ─── MIRRORCLAD ───────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef MIR_MirrorStrike = { VSkillIDs::Mirrorclad::MirrorStrike, 1, EVSkillNodeType::Standard,  1, false, EVElementType::None, 1,  TEXT("Next physical hit against self triggers 1.2× ATK counter.") };
    inline constexpr FVSkillNodeDef MIR_QuickStep    = { VSkillIDs::Mirrorclad::QuickStep,    1, EVSkillNodeType::Standard,  1, false, EVElementType::None, 1,  TEXT("Reposition to any row without spending the Quick Action.") };
    inline constexpr FVSkillNodeDef MIR_EchoBlade    = { VSkillIDs::Mirrorclad::EchoBlade,    2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("Copies and uses the last attack that hit this character.") };
    inline constexpr FVSkillNodeDef MIR_SilverParry  = { VSkillIDs::Mirrorclad::SilverParry,  2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("Negate incoming attack, counter at 1.4× ATK.") };
    inline constexpr FVSkillNodeDef MIR_PhantomDrift = { VSkillIDs::Mirrorclad::PhantomDrift, 3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("Dodge and immediately attack: 1.5× ATK combined action.") };
    inline constexpr FVSkillNodeDef MIR_MirrorImage  = { VSkillIDs::Mirrorclad::MirrorImage,  3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("Damage taken -40% for 2 turns.") };
    inline constexpr FVSkillNodeDef MIR_GlassFangs   = { VSkillIDs::Mirrorclad::GlassFangs,   4, EVSkillNodeType::Signature, 3, false, EVElementType::None, 16, TEXT("Signature: damage = SPD × 2.5 flat. Pure SPD scaling.") };
    inline constexpr FVSkillNodeDef MIR_Mirrorform   = { VSkillIDs::Mirrorclad::Mirrorform,   5, EVSkillNodeType::Forbidden, 5, false, EVElementType::None, 25, TEXT("Forbidden: copy one enemy skill permanently for this battle.") };

    // ─── GRAVEWARDEN ──────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef GRV_BulwarkStance = { VSkillIDs::Gravewarden::BulwarkStance, 1, EVSkillNodeType::Standard,  1, false, EVElementType::None, 1,  TEXT("Force all enemies to target self for 2 turns.") };
    inline constexpr FVSkillNodeDef GRV_StoneSkin     = { VSkillIDs::Gravewarden::StoneSkin,     1, EVSkillNodeType::Standard,  1, true,  EVElementType::None, 1,  TEXT("Passive: +20 DEF when HP < 30%.") };
    inline constexpr FVSkillNodeDef GRV_GraveSlam     = { VSkillIDs::Gravewarden::GraveSlam,     2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("1.6× ATK + 40% Stun chance.") };
    inline constexpr FVSkillNodeDef GRV_WardingShout  = { VSkillIDs::Gravewarden::WardingShout,  2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("Party DEF+15 for 3 turns.") };
    inline constexpr FVSkillNodeDef GRV_IronAegis     = { VSkillIDs::Gravewarden::IronAegis,     3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("Absorb next 2 incoming hits on any ally.") };
    inline constexpr FVSkillNodeDef GRV_CrushingBlow  = { VSkillIDs::Gravewarden::CrushingBlow,  3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("2.2× ATK + Brunt (DEF-15%, 3 turns).") };
    inline constexpr FVSkillNodeDef GRV_UnbreakingVow = { VSkillIDs::Gravewarden::UnbreakingVow, 4, EVSkillNodeType::Signature, 3, false, EVElementType::None, 16, TEXT("Signature: immune to all damage for 1 turn.") };
    inline constexpr FVSkillNodeDef GRV_GravesFall    = { VSkillIDs::Gravewarden::GravesFall,    5, EVSkillNodeType::Forbidden, 5, false, EVElementType::None, 25, TEXT("Forbidden: 1.0× ATK all enemies + Stagger all surviving enemies.") };

    // ─── LOOMCASTER ───────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef LOM_ElementalWeave  = { VSkillIDs::Loomcaster::ElementalWeave,   1, EVSkillNodeType::Standard,  1, false, EVElementType::None, 1,  TEXT("1.4× MAG single target. Element matches equipped weapon.") };
    inline constexpr FVSkillNodeDef LOM_LoomThread      = { VSkillIDs::Loomcaster::LoomThread,       1, EVSkillNodeType::Standard,  1, true,  EVElementType::None, 1,  TEXT("Passive: all spells +10% MAG scaling.") };
    inline constexpr FVSkillNodeDef LOM_WovenBarrage    = { VSkillIDs::Loomcaster::WovenBarrage,     2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("1.2× MAG × 3 random hits split across elements.") };
    inline constexpr FVSkillNodeDef LOM_ManaVeil        = { VSkillIDs::Loomcaster::ManaVeil,         2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("Restore 20% max MP + cleanse one status effect from self.") };
    inline constexpr FVSkillNodeDef LOM_SevenfoldStrand = { VSkillIDs::Loomcaster::SevenfoldStrand,  3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("1.0× MAG × 7 hits distributed randomly across all entities.") };
    inline constexpr FVSkillNodeDef LOM_ElementalMastery= { VSkillIDs::Loomcaster::ElementalMastery, 3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("Next spell ignores elemental resistance entirely.") };
    inline constexpr FVSkillNodeDef LOM_ArchWeave       = { VSkillIDs::Loomcaster::ArchWeave,        4, EVSkillNodeType::Signature, 3, false, EVElementType::None, 16, TEXT("Signature: 3.5× MAG single target; forces target's weakness element.") };
    inline constexpr FVSkillNodeDef LOM_WorldUnraveling = { VSkillIDs::Loomcaster::WorldUnraveling,  5, EVSkillNodeType::Forbidden, 5, false, EVElementType::None, 25, TEXT("Forbidden: 2.2× MAG all enemies; all 7 elements simultaneously.") };

    // ─── NULLHUNTER ───────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef NUH_NullRead        = { VSkillIDs::Nullhunter::NullRead,        1, EVSkillNodeType::Standard,  1, false, EVElementType::Null, 1,  TEXT("Reveal Null Shield element composition for all enemies this battle.") };
    inline constexpr FVSkillNodeDef NUH_VoidStep        = { VSkillIDs::Nullhunter::VoidStep,        1, EVSkillNodeType::Standard,  1, true,  EVElementType::Null, 1,  TEXT("Passive: dodge Null-element attacks; +RES vs Nullrift stacks.") };
    inline constexpr FVSkillNodeDef NUH_ShieldBreaker   = { VSkillIDs::Nullhunter::ShieldBreaker,   2, EVSkillNodeType::Standard,  2, false, EVElementType::Null, 6,  TEXT("Deals 2× Break damage to all Null Shields hit.") };
    inline constexpr FVSkillNodeDef NUH_PurgeShot       = { VSkillIDs::Nullhunter::PurgeShot,       2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("1.6× ATK + remove 1 Nullrift Stack from target.") };
    inline constexpr FVSkillNodeDef NUH_AnchorPierce    = { VSkillIDs::Nullhunter::AnchorPierce,    3, EVSkillNodeType::Standard,  2, false, EVElementType::Null, 12, TEXT("2.0× ATK; ignores all DEF if target has any Nullrift Stacks.") };
    inline constexpr FVSkillNodeDef NUH_NullTrace       = { VSkillIDs::Nullhunter::NullTrace,       3, EVSkillNodeType::Standard,  2, false, EVElementType::Null, 12, TEXT("Party immune to Nullrift Stack gain for 3 turns.") };
    inline constexpr FVSkillNodeDef NUH_VoidExecutioner = { VSkillIDs::Nullhunter::VoidExecutioner, 4, EVSkillNodeType::Signature, 3, false, EVElementType::Null, 16, TEXT("Signature: 3× damage multiplier vs Null element targets.") };
    inline constexpr FVSkillNodeDef NUH_NullAnnihilator = { VSkillIDs::Nullhunter::NullAnnihilator, 5, EVSkillNodeType::Forbidden, 5, false, EVElementType::Null, 25, TEXT("Forbidden: one guaranteed Break on every Null Shield layer on all enemies.") };

    // ─── SPIRITCALLER ─────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef SPC_SpiritBolt     = { VSkillIDs::Spiritcaller::SpiritBolt,     1, EVSkillNodeType::Standard,  1, false, EVElementType::None,  1,  TEXT("1.3× MAG; element matches zone's ambient ley line type.") };
    inline constexpr FVSkillNodeDef SPC_SpiritShield   = { VSkillIDs::Spiritcaller::SpiritShield,   1, EVSkillNodeType::Standard,  1, false, EVElementType::None,  1,  TEXT("Spirit barrier absorbs next attack on any chosen ally.") };
    inline constexpr FVSkillNodeDef SPC_CallOfNature   = { VSkillIDs::Spiritcaller::CallOfNature,   2, EVSkillNodeType::Standard,  2, false, EVElementType::Air,   6,  TEXT("1.5× MAG Air + Slow (SPD/2, acts last) for 2 turns.") };
    inline constexpr FVSkillNodeDef SPC_SpiritMending  = { VSkillIDs::Spiritcaller::SpiritMending,  2, EVSkillNodeType::Standard,  2, false, EVElementType::Light, 6,  TEXT("Restore 35% HP to one ally + cleanse one status effect.") };
    inline constexpr FVSkillNodeDef SPC_AncestralWrath = { VSkillIDs::Spiritcaller::AncestralWrath, 3, EVSkillNodeType::Standard,  2, false, EVElementType::None,  12, TEXT("2.0× MAG; randomly applies one status effect to target.") };
    inline constexpr FVSkillNodeDef SPC_SpiritVeil     = { VSkillIDs::Spiritcaller::SpiritVeil,     3, EVSkillNodeType::Standard,  2, false, EVElementType::None,  12, TEXT("Party RES+25 for 3 turns; Nullrift accumulation rate -50%.") };
    inline constexpr FVSkillNodeDef SPC_GreatSummoning = { VSkillIDs::Spiritcaller::GreatSummoning, 4, EVSkillNodeType::Signature, 3, false, EVElementType::None,  16, TEXT("Signature: ancestral spirit attacks 3 times for free (1.0× MAG each).") };
    inline constexpr FVSkillNodeDef SPC_SpiritOverload = { VSkillIDs::Spiritcaller::SpiritOverload, 5, EVSkillNodeType::Forbidden, 5, false, EVElementType::None,  25, TEXT("Forbidden: convert entire Burst Bar to 4.0× MAG single-target hit.") };

    // ─── VEILTHREAD ───────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef VLT_ShadowStitch   = { VSkillIDs::Veilthread::ShadowStitch,   1, EVSkillNodeType::Standard,  1, false, EVElementType::Shadow, 1,  TEXT("1.2× ATK + free row swap (no Quick Action cost).") };
    inline constexpr FVSkillNodeDef VLT_ThreadStep     = { VSkillIDs::Veilthread::ThreadStep,     1, EVSkillNodeType::Standard,  1, true,  EVElementType::None,   1,  TEXT("Passive: 20% dodge chance on all incoming attacks.") };
    inline constexpr FVSkillNodeDef VLT_BlindingThread = { VSkillIDs::Veilthread::BlindingThread, 2, EVSkillNodeType::Standard,  2, false, EVElementType::Shadow, 6,  TEXT("1.4× ATK + Blind (-40% accuracy, 2 turns).") };
    inline constexpr FVSkillNodeDef VLT_SilkTrap       = { VSkillIDs::Veilthread::SilkTrap,       2, EVSkillNodeType::Standard,  2, false, EVElementType::None,   6,  TEXT("Place trap: next enemy attack on self triggers Stun on attacker.") };
    inline constexpr FVSkillNodeDef VLT_FlickerStab    = { VSkillIDs::Veilthread::FlickerStab,    3, EVSkillNodeType::Standard,  2, false, EVElementType::Shadow, 12, TEXT("SPD-scaled attack: damage = ATK × 2.0 × (SPD/base_SPD).") };
    inline constexpr FVSkillNodeDef VLT_VeilForm       = { VSkillIDs::Veilthread::VeilForm,       3, EVSkillNodeType::Standard,  2, false, EVElementType::Shadow, 12, TEXT("Invisible 2 turns; cannot be targeted by enemy skills.") };
    inline constexpr FVSkillNodeDef VLT_ThreadMastery  = { VSkillIDs::Veilthread::ThreadMastery,  4, EVSkillNodeType::Signature, 3, false, EVElementType::Shadow, 16, TEXT("Signature: three SPD-scaled hits at 1.0× each.") };
    inline constexpr FVSkillNodeDef VLT_VeilShred      = { VSkillIDs::Veilthread::VeilShred,      5, EVSkillNodeType::Forbidden, 5, false, EVElementType::Shadow, 25, TEXT("Forbidden: 3.0× ATK teleport attack; bypasses Vanguard row protection.") };

    // ─── VOIDTRACKER ──────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef VDT_TrackingShot   = { VSkillIDs::Voidtracker::TrackingShot,   1, EVSkillNodeType::Standard,  1, false, EVElementType::None,  1,  TEXT("1.4× ATK; marks target, allies deal +10% to marked target.") };
    inline constexpr FVSkillNodeDef VDT_VoidSense      = { VSkillIDs::Voidtracker::VoidSense,      1, EVSkillNodeType::Standard,  1, false, EVElementType::None,  1,  TEXT("Detect all active chain reaction conditions for this battle.") };
    inline constexpr FVSkillNodeDef VDT_VoidArrow      = { VSkillIDs::Voidtracker::VoidArrow,      2, EVSkillNodeType::Standard,  2, false, EVElementType::None,  6,  TEXT("1.6× ATK ranged; ignores row damage reduction penalties.") };
    inline constexpr FVSkillNodeDef VDT_HuntingMark    = { VSkillIDs::Voidtracker::HuntingMark,    2, EVSkillNodeType::Standard,  2, false, EVElementType::None,  6,  TEXT("Mark target: +20% damage from all sources for 3 turns.") };
    inline constexpr FVSkillNodeDef VDT_PhaseShot      = { VSkillIDs::Voidtracker::PhaseShot,      3, EVSkillNodeType::Standard,  2, false, EVElementType::None,  12, TEXT("1.8× ATK + Paranoia (target attacks random entity, 1 turn).") };
    inline constexpr FVSkillNodeDef VDT_ResonanceScan  = { VSkillIDs::Voidtracker::ResonanceScan,  3, EVSkillNodeType::Standard,  2, false, EVElementType::None,  12, TEXT("Reveal all enemy skills and boss phase-change HP thresholds.") };
    inline constexpr FVSkillNodeDef VDT_VoidBurst      = { VSkillIDs::Voidtracker::VoidBurst,      4, EVSkillNodeType::Signature, 3, false, EVElementType::None,  16, TEXT("Signature: 2.8× ATK to marked target; +30 Burst Bar.") };
    inline constexpr FVSkillNodeDef VDT_NullPursuit    = { VSkillIDs::Voidtracker::NullPursuit,    5, EVSkillNodeType::Forbidden, 5, false, EVElementType::None,  25, TEXT("Forbidden: unavoidable 3.0× ATK; ignores all shields and row reduction.") };

    // ─── STORMCALLER ──────────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef STM_LightningBolt  = { VSkillIDs::Stormcaller::LightningBolt,  1, EVSkillNodeType::Standard,  1, false, EVElementType::Air,  1,  TEXT("1.3× MAG Air; 25% Stun chance.") };
    inline constexpr FVSkillNodeDef STM_GaleStep       = { VSkillIDs::Stormcaller::GaleStep,       1, EVSkillNodeType::Standard,  1, true,  EVElementType::Air,  1,  TEXT("Passive: permanently +8 SPD.") };
    inline constexpr FVSkillNodeDef STM_ThunderStrike  = { VSkillIDs::Stormcaller::ThunderStrike,  2, EVSkillNodeType::Standard,  2, false, EVElementType::Air,  6,  TEXT("1.6× MAG Air + Dizzy (-30% accuracy, 2 turns).") };
    inline constexpr FVSkillNodeDef STM_WindWall       = { VSkillIDs::Stormcaller::WindWall,       2, EVSkillNodeType::Standard,  2, false, EVElementType::Air,  6,  TEXT("40% dodge chance vs ranged/Air attacks for party, 2 turns.") };
    inline constexpr FVSkillNodeDef STM_StormSurge     = { VSkillIDs::Stormcaller::StormSurge,     3, EVSkillNodeType::Standard,  2, false, EVElementType::Air,  12, TEXT("1.8× MAG Air all enemies; +15 Burst Bar per enemy hit.") };
    inline constexpr FVSkillNodeDef STM_EyeOfTheStorm  = { VSkillIDs::Stormcaller::EyeOfTheStorm,  3, EVSkillNodeType::Standard,  2, false, EVElementType::Air,  12, TEXT("SPD×2 for 1 turn; user acts twice next turn.") };
    inline constexpr FVSkillNodeDef STM_TempestCall    = { VSkillIDs::Stormcaller::TempestCall,    4, EVSkillNodeType::Signature, 3, false, EVElementType::Air,  16, TEXT("Signature: 3.2× MAG Air all enemies; Slow + Dizzy to all survivors.") };
    inline constexpr FVSkillNodeDef STM_WorldStorm     = { VSkillIDs::Stormcaller::WorldStorm,     5, EVSkillNodeType::Forbidden, 5, false, EVElementType::Air,  25, TEXT("Forbidden: 2.5× MAG Air all enemies; all allies gain +20 Burst Bar.") };

    // ─── RESONANCE BLADE ──────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef RSN_ResonanceCut   = { VSkillIDs::ResonanceBlade::ResonanceCut,   1, EVSkillNodeType::Standard,  1, false, EVElementType::None, 1,  TEXT("1.2× ATK; ignores all elemental resistance.") };
    inline constexpr FVSkillNodeDef RSN_HarmonyRead    = { VSkillIDs::ResonanceBlade::HarmonyRead,    1, EVSkillNodeType::Standard,  1, true,  EVElementType::None, 1,  TEXT("Passive: 10% chance each turn to restore 5% max MP.") };
    inline constexpr FVSkillNodeDef RSN_FrequencyBlade = { VSkillIDs::ResonanceBlade::FrequencyBlade, 2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("1.5× ATK; damage type auto-shifts to match target's weakness.") };
    inline constexpr FVSkillNodeDef RSN_ResonantShield = { VSkillIDs::ResonanceBlade::ResonantShield, 2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("Party RES+20 for 2 turns; Null damage to party -50%.") };
    inline constexpr FVSkillNodeDef RSN_NullDisrupt    = { VSkillIDs::ResonanceBlade::NullDisrupt,    3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("Guaranteed remove 1 Null Shield layer + 1.6× ATK (Resonance Disc synergy).") };
    inline constexpr FVSkillNodeDef RSN_EchoChain      = { VSkillIDs::ResonanceBlade::EchoChain,      3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("1.4× ATK × 3 hits; each hit chains 20% damage to nearest adjacent enemy.") };
    inline constexpr FVSkillNodeDef RSN_FullResonance  = { VSkillIDs::ResonanceBlade::FullResonance,  4, EVSkillNodeType::Signature, 3, false, EVElementType::None, 16, TEXT("Signature: 3.0× ATK; party immune to elemental weakness for 2 turns.") };
    inline constexpr FVSkillNodeDef RSN_CascadeStrike  = { VSkillIDs::ResonanceBlade::CascadeStrike,  5, EVSkillNodeType::Forbidden, 5, false, EVElementType::None, 25, TEXT("Forbidden: 2.0× ATK all enemies; fires all pending chain reactions simultaneously.") };

    // ─── BLOODRITE HEALER ─────────────────────────────────────────────────────
    inline constexpr FVSkillNodeDef BRH_BloodMend      = { VSkillIDs::BloodriteHealer::BloodMend,      1, EVSkillNodeType::Standard,  1, false, EVElementType::None, 1,  TEXT("Restore 40% max HP to one ally (MAG scaling).") };
    inline constexpr FVSkillNodeDef BRH_LifeVeil       = { VSkillIDs::BloodriteHealer::LifeVeil,       1, EVSkillNodeType::Standard,  1, true,  EVElementType::None, 1,  TEXT("Passive: any ally drops below 25% HP → auto-restore 15% HP (once per battle).") };
    inline constexpr FVSkillNodeDef BRH_PartyMend      = { VSkillIDs::BloodriteHealer::PartyMend,      2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("Restore 25% max HP to all active party members.") };
    inline constexpr FVSkillNodeDef BRH_StatusPurge    = { VSkillIDs::BloodriteHealer::StatusPurge,    2, EVSkillNodeType::Standard,  2, false, EVElementType::None, 6,  TEXT("Remove all status effects from one ally.") };
    inline constexpr FVSkillNodeDef BRH_BloodFortify   = { VSkillIDs::BloodriteHealer::BloodFortify,   3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("Party ATK+10 and DEF+10 for 3 turns.") };
    inline constexpr FVSkillNodeDef BRH_SoulRevive     = { VSkillIDs::BloodriteHealer::SoulRevive,     3, EVSkillNodeType::Standard,  2, false, EVElementType::None, 12, TEXT("Revive fallen ally at 60% HP without consuming Revive Dust.") };
    inline constexpr FVSkillNodeDef BRH_FullBloodRite  = { VSkillIDs::BloodriteHealer::FullBloodRite,  4, EVSkillNodeType::Signature, 3, false, EVElementType::None, 16, TEXT("Signature: restore 100% HP+MP to one ally and cleanse all status effects.") };
    inline constexpr FVSkillNodeDef BRH_BloodSacrifice = { VSkillIDs::BloodriteHealer::BloodSacrifice, 5, EVSkillNodeType::Forbidden, 5, false, EVElementType::None, 25, TEXT("Forbidden: self takes 50% max HP damage; all allies fully restored.") };

} // namespace VSkillNodeDefs
