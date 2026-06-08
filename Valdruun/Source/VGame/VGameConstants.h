#pragma once

#include "CoreMinimal.h"

/**
 * VGameConstants.h
 *
 * Central location for ALL numeric constants used in Valdruun.
 * Never hardcode numbers anywhere else in the codebase.
 * If you need a new constant, add it here with a clear comment.
 *
 * Organized by system. See ARCHITECTURE.md for full context.
 */

namespace ValdruunConstants
{
    // =========================================================
    // COMBAT — ATB+ System
    // =========================================================

    /** How full the Burst Bar must be to trigger Burst Phase (0–100) */
    constexpr float BurstBarMax = 100.0f;

    /** Burst Phase window duration in seconds (base, before Level 10 bonus) */
    constexpr float BurstPhaseDurationBase = 4.0f;

    /** Bonus seconds added to Burst Phase at Level 10 */
    constexpr float BurstPhaseDurationLv10Bonus = 1.0f;

    /** How much the Burst Bar fills when you deal damage (base, before modifiers) */
    constexpr float BurstFillOnDamageDealt = 8.0f;

    /** How much the Burst Bar fills when you take damage */
    constexpr float BurstFillOnDamageTaken = 4.0f;

    /** How much the Burst Bar fills on a perfect parry */
    constexpr float BurstFillOnPerfectParry = 20.0f;


    // =========================================================
    // COMBAT — Break & Stagger System
    // =========================================================

    /** Damage multiplier applied while an enemy is Staggered */
    constexpr float StaggerDamageMultiplier = 1.5f;

    /** How many turns Stagger lasts on an enemy */
    constexpr int32 StaggerDurationTurns = 2;


    // =========================================================
    // COMBAT — Momentum Gauge
    // =========================================================

    /** Maximum value of the team-wide Momentum Gauge */
    constexpr float MomentumGaugeMax = 100.0f;

    /** Momentum added on enemy kill */
    constexpr float MomentumOnKill = 15.0f;

    /** Momentum added on completing a Break (all shields depleted) */
    constexpr float MomentumOnBreak = 20.0f;

    /** Momentum added on triggering a chain reaction */
    constexpr float MomentumOnChain = 10.0f;


    // =========================================================
    // POSITIONING — Row Damage Multipliers
    // =========================================================

    /** Melee damage from Vanguard row */
    constexpr float MeleeDamageVanguard = 1.0f;

    /** Melee damage from Mid row */
    constexpr float MeleeDamageMid = 0.6f;

    /** Melee damage from Rearguard row */
    constexpr float MeleeDamageRearguard = 0.3f;

    /** Magic damage from Vanguard row */
    constexpr float MagicDamageVanguard = 0.8f;

    /** Magic damage from Mid and Rearguard rows */
    constexpr float MagicDamageMidRear = 1.0f;

    /** Defense bonus for Mid row (additive %) */
    constexpr float DefenseBonusMid = 0.05f;

    /** Defense bonus for Rearguard row (additive %) */
    constexpr float DefenseBonusRearguard = 0.10f;


    // =========================================================
    // STATUS EFFECTS — Damage Values
    // =========================================================

    /** Bleed: percentage of max HP dealt per turn */
    constexpr float BleedDamagePerTurn = 0.05f;

    /** Bleed duration in turns */
    constexpr int32 BleedDuration = 3;

    /** Poison: percentage of max HP dealt per turn */
    constexpr float PoisonDamagePerTurn = 0.03f;

    /** Poison duration in turns */
    constexpr int32 PoisonDuration = 3;

    /** Burn: percentage of max HP dealt per turn */
    constexpr float BurnDamagePerTurn = 0.04f;

    /** Burn duration in turns */
    constexpr int32 BurnDuration = 3;

    /** Stun: number of turns all actions are lost */
    constexpr int32 StunDuration = 1;

    /** Dizzy: accuracy reduction (additive %) */
    constexpr float DizzyAccuracyPenalty = 0.30f;

    /** Dizzy duration in turns */
    constexpr int32 DizzyDuration = 2;

    /** Frozen: damage bonus on next physical hit while frozen */
    constexpr float FrozenPhysicalBonusDamage = 0.50f;

    /** Blind: accuracy reduction */
    constexpr float BlindAccuracyPenalty = 0.40f;

    /** Blind duration in turns */
    constexpr int32 BlindDuration = 2;

    /** Slow: SPD multiplier while slowed */
    constexpr float SlowSPDMultiplier = 0.5f;

    /** Slow duration in turns */
    constexpr int32 SlowDuration = 2;

    /** Brunt: DEF reduction (additive %) */
    constexpr float BruntDefPenalty = 0.15f;

    /** Brunt duration in turns */
    constexpr int32 BruntDuration = 3;

    /** Echo duration in turns */
    constexpr int32 EchoDuration = 2;

    /** NullriftStack: max stacks before full corruption */
    constexpr int32 NullriftMaxStacks = 5;

    /** NullriftStack: stat penalty per stack (all stats, additive %) */
    constexpr float NullriftStatPenaltyPerStack = 0.20f;

    /** Frenzy: ATK bonus */
    constexpr float FrenzyATKBonus = 0.50f;

    /** Frenzy: DEF penalty */
    constexpr float FrenzyDEFPenalty = 0.30f;

    /** VBuffStackManager: max buff stacks of the same type from different sources */
    constexpr int32 MaxBuffStacks = 5;

    /** VBuffStackManager: max debuff stacks from enemies on the same type */
    constexpr int32 MaxDebuffStacks = 3;


    // =========================================================
    // CHARACTER PROGRESSION
    // =========================================================

    /** Standard level cap */
    constexpr int32 LevelCapStandard = 30;

    /** New Game+ level cap */
    constexpr int32 LevelCapNewGamePlus = 50;

    /** Skill points awarded per level */
    constexpr int32 SkillPointsPerLevel = 2;

    /** Bonus skill point every N levels */
    constexpr int32 SkillPointBonusInterval = 5;

    /** Signature skill SP cost */
    constexpr int32 SignatureSkillSPCost = 3;

    /** Forbidden Technique SP cost */
    constexpr int32 ForbiddenTechniqueSPCost = 5;

    /** Minimum level to unlock Forbidden Technique */
    constexpr int32 ForbiddenTechniqueMinLevel = 25;

    /** Minimum level to unlock Signature skill nodes (Tier 4) */
    constexpr int32 SignatureSkillMinLevel = 16;

    // ── Stat growth per level by grade ────────────────────────────────────────
    // Applied by UVClassBase::ApplyStatGrowth() each time a character levels up.
    // Separate tables for HP, MP, and the five combat stats (ATK/DEF/SPD/MAG/RES).
    // Grounded in GDD § 5.4 comment in VBaseCharacter.cpp ("S=8, A=6, B=4, C=3, D=1").

    /** S-grade per-level growth for combat stats (ATK, DEF, SPD, MAG, RES) */
    constexpr float StatGrowth_Combat_S = 8.0f;
    /** A-grade per-level growth for combat stats */
    constexpr float StatGrowth_Combat_A = 6.0f;
    /** B-grade per-level growth for combat stats */
    constexpr float StatGrowth_Combat_B = 4.0f;
    /** C-grade per-level growth for combat stats */
    constexpr float StatGrowth_Combat_C = 3.0f;
    /** D-grade per-level growth for combat stats */
    constexpr float StatGrowth_Combat_D = 1.0f;

    /** S-grade per-level HP growth (HP base is ~100, so uses larger increments) */
    constexpr float StatGrowth_HP_S = 40.0f;
    /** A-grade per-level HP growth */
    constexpr float StatGrowth_HP_A = 30.0f;
    /** B-grade per-level HP growth */
    constexpr float StatGrowth_HP_B = 22.0f;
    /** C-grade per-level HP growth */
    constexpr float StatGrowth_HP_C = 15.0f;
    /** D-grade per-level HP growth */
    constexpr float StatGrowth_HP_D = 8.0f;

    /** S-grade per-level MP growth */
    constexpr float StatGrowth_MP_S = 20.0f;
    /** A-grade per-level MP growth */
    constexpr float StatGrowth_MP_A = 15.0f;
    /** B-grade per-level MP growth */
    constexpr float StatGrowth_MP_B = 10.0f;
    /** C-grade per-level MP growth */
    constexpr float StatGrowth_MP_C = 7.0f;
    /** D-grade per-level MP growth */
    constexpr float StatGrowth_MP_D = 3.0f;

    /** Class Mastery stat bonus at Level 20 (additive %) */
    constexpr float ClassMasteryStatBonus = 0.15f;

    /** XP multiplier for benched companions — 1.0 (100%) so any companion can be swapped in freely */
    constexpr float BenchXPMultiplier = 1.0f;

    /** Primal Surge (Wildheart): stat bonus when below this HP % */
    constexpr float PrimalSurgeTriggerHPPercent = 0.30f;

    /** Primal Surge: stat bonus amount (all stats) */
    constexpr float PrimalSurgeStatBonus = 0.25f;

    /** Primal Surge: duration in turns */
    constexpr int32 PrimalSurgeDuration = 2;

    /** Embral Ashblood: fire damage bonus */
    constexpr float AshbloodFireDamageBonus = 0.12f;

    /** Embral Ashblood: fire damage received reduction */
    constexpr float AshbloodFireResistance = 0.20f;

    /** Stonemarked (Dwarf): base defense bonus */
    constexpr float StonemarkedDefenseBonus = 18.0f;

    /** Glimmerborn: action slot bonus at full HP */
    constexpr int32 GlimbornFullHPBonusActions = 1;

    /** Tidesoul: physical attack phase-dodge chance (Phase 1) */
    constexpr float TidesoulPhaseDodgeChance = 0.15f;

    /** Tidesoul: phase-dodge chance after Phase 2 unlocks at Level 15 */
    constexpr float TidesoulPhaseDodgeChancePhase2 = 0.25f;

    /** Frostkin (Phase 2): spell MP cost multiplier in ice zones */
    constexpr float FrostkinIceZoneSpellCostMultiplier = 0.80f;

    /** Ashblood (Phase 2): MaxMP percentage restored on fire kill */
    constexpr float AshbloodFireKillMPRestorePercent = 0.10f;

    /** Stonemarked (Phase 2): HP percentage threshold to trigger DEF doubling */
    constexpr float StonemarkedLowHPThreshold = 0.25f;

    /** Stagger damage multiplier for NullHunter vs Archon cores */
    constexpr float NullhunterArchonCoreMultiplier = 3.0f;


    // =========================================================
    // COMPANION SYSTEM
    // =========================================================

    /** Maximum companions in active party (not counting protagonist). Party = protagonist + 3. */
    constexpr int32 MaxActiveCompanions = 3;

    /** Total recruitable companions */
    constexpr int32 TotalCompanions = 8;

    /** Approval threshold: Guarded -> Open */
    constexpr int32 ApprovalThresholdOpen = 31;

    /** Approval threshold: Open -> Trusted */
    constexpr int32 ApprovalThresholdTrusted = 61;

    /** Approval threshold: Trusted -> Bond */
    constexpr int32 ApprovalThresholdBond = 86;

    /** Maximum approval value */
    constexpr int32 ApprovalMax = 100;

    /** Total campfire scenes in the game */
    constexpr int32 TotalCampfireScenes = 28;

    /**
     * Opacity (0.0–1.0) of a companion card that is benched (recruited but not active).
     * Slightly dimmed to visually distinguish from active party cards.
     * Applied by VCompanionCardWidget Blueprint when CardState == Benched.
     */
    constexpr float CompanionCardBenchedOpacity = 0.75f;

    /**
     * Opacity (0.0–1.0) of a companion card that is unrecruited (locked state).
     * Heavily dimmed to signal the companion is not yet available.
     * Applied by VCompanionCardWidget Blueprint when CardState == Unrecruited.
     */
    constexpr float CompanionCardUnrecruitedOpacity = 0.4f;

    /**
     * Maximum number of personality trait tags shown on a VCompanionCardWidget.
     * Tags beyond this count are truncated. Keep tag lists to 4 or fewer.
     */
    constexpr int32 CompanionCardMaxTraitTags = 4;


    // =========================================================
    // SETTINGS — Day Length Options
    // =========================================================

    /**
     * Player-selectable day length options, in real minutes per in-game day.
     * The GDD (§ 6) lists 12/24/36 as the original options; playtesting updated
     * the default to 48 minutes (RealSecondsPerGameDay = 2880s below).
     * The three settings therefore use 24/48/72 so Normal always matches the
     * runtime constant and Short/Long are proportional halves.
     *
     * VTimeSubsystem reads VValdruunGameInstance::GetDayLengthSeconds() at runtime
     * rather than this constant directly, so settings changes take effect immediately.
     */
    constexpr int32 DayLengthShortMinutes  = 24;   // Fast cycle  (1440 s per game day)
    constexpr int32 DayLengthNormalMinutes = 48;   // Normal cycle (2880 s — matches below)
    constexpr int32 DayLengthLongMinutes   = 72;   // Slow cycle  (4320 s per game day)


    // =========================================================
    // WORLD — Time System
    // =========================================================

    /**
     * How many real-world seconds make one in-game day.
     * Set to 2880.0 (48 real minutes per game day).
     *
     * Reasoning: playtesting showed that 24 minutes (1440s) made the day cycle
     * feel too rushed — quest time gates and day/night NPC schedules didn't give
     * the player enough time to complete activities before the window closed.
     * 48 minutes gives each time zone (Dawn, Day, Dusk, Night) roughly 8–16
     * real minutes of breathing room, which matches the pacing of the content.
     */
    constexpr float RealSecondsPerGameDay = 2880.0f;

    /** Dawn starts at this normalized time (0.0–1.0, 0.25 = 6AM) */
    constexpr float DawnStartTime = 0.25f;

    /** Day starts at this normalized time */
    constexpr float DayStartTime = 0.333f;

    /** Dusk starts at this normalized time */
    constexpr float DuskStartTime = 0.75f;

    /** Night starts at this normalized time */
    constexpr float NightStartTime = 0.833f;


    // =========================================================
    // WORLD — Fast Travel (Waystones)
    // =========================================================

    /** Default Waystone charge cap */
    constexpr int32 WaystoneChargesDefault = 6;

    /** Upgraded Waystone charge cap (via Vethran artifact) */
    constexpr int32 WaystoneChargesUpgraded = 10;

    /** Charges consumed per fast travel */
    constexpr int32 WaystoneCostPerTravel = 1;


    // =========================================================
    // WORLD — Nullrift
    // =========================================================

    /**
     * Nullrift level (0.0–1.0) at which Stage 1 begins.
     * Also the threshold above which spells begin to misfire.
     * Stage 1: slight desaturation, silver motes appear.
     */
    constexpr float NullriftMisfireThreshold = 0.25f;
    constexpr float NullriftStage1Threshold  = 0.25f;   // Alias — same value, different intent

    /** Stage 2 threshold: 50% desaturation, vein patterns on terrain */
    constexpr float NullriftStage2Threshold  = 0.50f;

    /** Stage 3 threshold: heavy desaturation, cracking terrain */
    constexpr float NullriftStage3Threshold  = 0.75f;

    /** Stage 4 threshold: The Hush state — total desaturation (== 1.0) */
    constexpr float NullriftStage4Threshold  = 1.00f;

    /** Maximum spell misfire chance at full Nullrift (1.0) */
    constexpr float NullriftMaxMisfireChance = 0.40f;

    /** Nullrift accumulation rate on The Woven Path (Easy) */
    constexpr float NullriftEasyMultiplier   = 0.50f;

    /** Nullrift accumulation rate on The Unveiled (Normal) */
    constexpr float NullriftNormalMultiplier = 1.00f;

    /** Nullrift accumulation rate on The Nullborn (Hard) */
    constexpr float NullriftHardModeMultiplier  = 1.40f;
    constexpr float NullriftHardMultiplier      = 1.40f;   // Alias for VDifficultySubsystem

    /** Total Null Anchors on the continent */
    constexpr int32 TotalNullAnchors = 9;


    // =========================================================
    // WORLD — Weather System
    // =========================================================

    /**
     * Element bonus multiplier when a spell matches the active weather.
     * e.g. Rain -> Water spells +10%, Storm -> Air spells +10%.
     */
    constexpr float WeatherElementBonus = 0.10f;

    /**
     * Element penalty multiplier when a spell is countered by the weather.
     * e.g. Rain -> Fire spells -10%.
     */
    constexpr float WeatherElementPenalty = 0.10f;

    /** Accuracy penalty (additive) imposed by Fog and Sandstorm weather */
    constexpr float WeatherFogAccuracyPenalty = 0.15f;

    /** Additional accuracy penalty imposed by Blizzard (on top of Fog penalty) */
    constexpr float WeatherBlizzardAccuracyPenalty = 0.10f;


    // =========================================================
    // WORLD — Chapter Scaling (VDifficultySubsystem)
    // =========================================================

    /** Total story chapters. Index = Chapter - 1 in ChapterScalingValues. */
    constexpr int32 TotalGameChapters = 10;

    /**
     * Enemy stat scaling multiplier per chapter.
     * Multiplied on top of difficulty multipliers for late-game power ramp.
     * Index 0 = Chapter 1 (no bonus), Index 9 = Chapter 10 (full ramp).
     * Applied to enemy HP and ATK only — party stats are not chapter-scaled.
     */
    constexpr float ChapterScalingValues[TotalGameChapters] = {
        1.00f,   // Chapter 1  — baseline, no scaling
        1.10f,   // Chapter 2
        1.22f,   // Chapter 3
        1.36f,   // Chapter 4
        1.52f,   // Chapter 5
        1.70f,   // Chapter 6
        1.90f,   // Chapter 7
        2.12f,   // Chapter 8
        2.36f,   // Chapter 9
        2.60f    // Chapter 10 — endgame
    };

    /**
     * Number of non-Voryn Archons that must be defeated before Chapter 7
     * (The Archon Hunt) can advance to Chapter 8 (The Hollow Throne).
     * The 7th Archon, Voryn, activates after all 6 are defeated — this is
     * the story trigger, not a separate defeat condition here.
     * GDD § 17 — Chapter 7: "6 non-Voryn Archons defeated."
     */
    constexpr int32 ArchonsRequiredForChapter8 = 6;


    // =========================================================
    // ECONOMY
    // =========================================================

    /** Inn rest cost in hamlet-tier cities (e.g. Firstaria) */
    constexpr int32 InnCostHamlet = 50;

    /** Inn rest cost in capital-tier cities (e.g. Fraterna) */
    constexpr int32 InnCostCapital = 200;

    /** Camp rest HP/MP restore percentage (no inn available) */
    constexpr float CampRestRestorePercent = 0.60f;

    /** Camp rest: chance of dawn encounter */
    constexpr float CampDawnEncounterChance = 0.20f;

    /** Fettlewick price premium above standard shop prices */
    constexpr float FettlewickPricePremium = 1.20f;

    /** Suspicious city standing: shop price penalty */
    constexpr float SuspiciousShopPremium = 1.20f;


    // =========================================================
    // DIFFICULTY MULTIPLIERS — The Woven Path (Easy)
    // =========================================================

    constexpr float EasyEnemyHPMultiplier    = 0.70f;
    constexpr float EasyEnemyATKMultiplier   = 0.60f;
    constexpr float EasyPartyHPMultiplier    = 1.30f;
    constexpr float EasyBurstFillMultiplier  = 1.40f;
    constexpr int32 EasyNullShieldModifier   = -1;    // One fewer shield layer
    constexpr float EasyNullriftMultiplier   = 0.50f;


    // =========================================================
    // DIFFICULTY MULTIPLIERS — The Unveiled (Normal)
    // =========================================================

    constexpr float NormalEnemyHPMultiplier    = 1.00f;
    constexpr float NormalEnemyATKMultiplier   = 1.00f;
    constexpr float NormalPartyHPMultiplier    = 1.00f;
    constexpr float NormalBurstFillMultiplier  = 1.00f;
    constexpr int32 NormalNullShieldModifier   = 0;
    constexpr float NormalNullriftMultiplier   = 1.00f;


    // =========================================================
    // DIFFICULTY MULTIPLIERS — The Nullborn (Hard)
    // =========================================================

    constexpr float HardEnemyHPMultiplier    = 1.40f;
    constexpr float HardEnemyATKMultiplier   = 1.50f;
    constexpr float HardPartyHPMultiplier    = 0.80f;
    constexpr float HardBurstFillMultiplier  = 0.75f;
    constexpr int32 HardNullShieldModifier   = +1;    // One extra shield layer
    constexpr float HardNullriftMultiplier   = 1.40f;
    constexpr float HardBurstPhasePenalty    = -1.0f; // Burst window -1 second
    constexpr float HardCampRestPercent      = 0.40f; // Camp only restores 40%


    // =========================================================
    // SHADOW PROTAGONIST
    // =========================================================

    /** How many frames the shadow-to-character transition takes */
    constexpr int32 ShadowResolutionFrames = 12;

    /** Duration of shadow resolution in seconds (at 30fps) */
    constexpr float ShadowResolutionDuration = 0.4f;

    /** Number of edge mote particles emitted per second from shadow */
    constexpr float ShadowMoteEmissionRate = 10.0f;

    /** Duration motes persist before fading (seconds) */
    constexpr float ShadowMoteFadeDuration = 0.3f;


    // =========================================================
    // SAVE SYSTEM
    // =========================================================

    /** Number of manual save slots */
    constexpr int32 ManualSaveSlots = 3;

    /** Auto-save interval in real-world seconds (15 minutes) */
    constexpr float AutoSaveIntervalSeconds = 900.0f;


    // =========================================================
    // MUSIC — Adaptive Layer System (Phase 14)
    // =========================================================

    /**
     * Seconds for Layer 2 (melody) to fade in when combat starts.
     * GDD § 21 — "activates on COMBAT_START, 0.8s fade in"
     */
    constexpr float MusicLayer2FadeInSeconds = 0.8f;

    /**
     * Seconds for Layer 3 (percussion) to fade in on the first shield Break.
     * GDD § 21 — "activates on FIRST_BREAK, 0.4s fade in"
     */
    constexpr float MusicLayer3FadeInSeconds = 0.4f;

    /**
     * Seconds for Layer 4 (full orchestral) to fade out when Burst Phase ends.
     * GDD § 21 — "fades out 1.2s on Burst end"
     * Layer 4 activates instantly (0.0s fade in) on Burst Phase start.
     */
    constexpr float MusicLayer4FadeOutSeconds = 1.2f;

    /**
     * Volume floor applied to the bass Sound Class at full Nullrift corruption.
     * At NullriftLevel = 1.0, bass is this fraction of its normal volume.
     * 0.05 = near silence — only the Resonance Disc hum remains audible.
     * GDD § 21 — "At 1.0: near silence, only Resonance Disc hum audible."
     */
    constexpr float NullriftAudioBassMinVolume = 0.05f;

    /**
     * The Nullrift level at which the bass filter begins to take effect.
     * Below this threshold the audio remains unaffected.
     * Matches NullriftMisfireThreshold — both effects activate at Stage 1.
     */
    constexpr float NullriftAudioFilterOnsetLevel = 0.25f;


    // =========================================================
    // MUSIC — Sevenfold Motif
    // =========================================================

    /** Total notes in the Sevenfold Motif */
    constexpr int32 SevenfoldTotalNotes = 7;


    // =========================================================
    // QUEST SYSTEM — XP Rewards by Tier (GDD § 5.1)
    // =========================================================

    /** Iron-tier commission: fixed XP reward */
    constexpr int32 QuestXP_Iron         = 200;

    /** Bronze-tier commission: minimum XP reward */
    constexpr int32 QuestXP_BronzeMin    = 350;

    /** Bronze-tier commission: maximum XP reward */
    constexpr int32 QuestXP_BronzeMax    = 600;

    /** Silver-tier commission: minimum XP reward */
    constexpr int32 QuestXP_SilverMin    = 800;

    /** Silver-tier commission: maximum XP reward */
    constexpr int32 QuestXP_SilverMax    = 1200;

    /** Gold-tier commission: minimum XP reward */
    constexpr int32 QuestXP_GoldMin      = 2000;

    /** Gold-tier commission: maximum XP reward */
    constexpr int32 QuestXP_GoldMax      = 3500;

    /** Black Mark commission: minimum XP reward (highest-risk guild jobs) */
    constexpr int32 QuestXP_BlackMarkMin = 4000;

    /** Black Mark commission: maximum XP reward */
    constexpr int32 QuestXP_BlackMarkMax = 6000;

    /** XP awarded for exploration discoveries (50–150 range; use 100 as baseline) */
    constexpr int32 ExplorationXP_Base   = 100;


    // =========================================================
    // INVENTORY & EQUIPMENT (GDD § 5.2)
    // =========================================================

    /** Number of weapon slots available before Level 5 */
    constexpr int32 DefaultWeaponSlots      = 1;

    /** Maximum weapon slots (second slot unlocks at SecondWeaponSlotLevel) */
    constexpr int32 MaxWeaponSlots          = 2;

    /** Character level at which the second weapon slot unlocks (GDD § 5.2) */
    constexpr int32 SecondWeaponSlotLevel   = 5;

    /** Default maximum item stack size for stackable consumables */
    constexpr int32 DefaultMaxStackSize     = 99;


    // =========================================================
    // CITY STANDING — Price Modifiers (GDD § 7.5)
    // =========================================================

    /**
     * Shop price discount (subtracted from 1.0) at Honored standing.
     * Final price = BasePrice × (1.0 - HonoredShopDiscount)
     */
    constexpr float HonoredShopDiscount     = 0.10f;   // -10% at Honored

    /**
     * Shop price discount at Revered standing — maximum discount tier.
     * Final price = BasePrice × (1.0 - ReveredShopDiscount)
     */
    constexpr float ReveredShopDiscount     = 0.20f;   // -20% at Revered

    /**
     * Minimum standing value the game assigns (Exiled = 0).
     * Used for clamping delta calculations in VCityStanding.
     */
    constexpr int32 CityStandingMin         = 0;   // Exiled

    /** Maximum standing value (Revered = 5) */
    constexpr int32 CityStandingMax         = 5;   // Revered

    /** Standing most races start at in most cities (Neutral = 2) */
    constexpr int32 CityStandingNeutralValue = 2;

    /** Origin choice reputation bonus at character creation (GDD § 2.3) */
    constexpr int32 OriginReputationBonus   = 5;


    // =========================================================
    // GUILD — Unveiled Marks & Rank (GDD § 8.1)
    // =========================================================

    /**
     * Maximum Unveiled Rank a player can reach (0 = Outsider, 5 = Black Mark).
     * Rank gates which commission tiers a player can accept from the Guild Post.
     */
    constexpr int32 UnveiledRankMax         = 5;

    /** Minimum Unveiled Rank (Outsider — can only access Iron commissions) */
    constexpr int32 UnveiledRankMin         = 0;


    // =========================================================
    // CRAFTING SYSTEM (GDD — three disciplines: Blacksmithing,
    //                  Alchemical Brewing, Enchanting)
    // =========================================================

    /**
     * Minimum crafting discipline level (1 = Apprentice).
     * Level 0 means the player has not started that discipline.
     */
    constexpr int32 CraftingDisciplineMinLevel  = 1;

    /**
     * Maximum crafting discipline level (5 = Grandmaster).
     * Higher levels unlock more complex recipes in that discipline.
     */
    constexpr int32 CraftingDisciplineMaxLevel  = 5;

    /**
     * Number of crafting disciplines (Blacksmithing, AlchemicalBrewing, Enchanting).
     * Used for iteration and validation in VCraftingSystem.
     */
    constexpr int32 TotalCraftingDisciplines    = 3;


    // =========================================================
    // INPUT SYSTEM
    // =========================================================

    /**
     * How long the player must hold the Skip button to skip a cutscene (seconds).
     * GDD § 13 — Accessibility: hold to skip prevents accidental dismissal.
     * VPlayerController uses this with a timer handle on the SkipCutscene action.
     */
    constexpr float CutsceneSkipHoldSeconds     = 3.0f;

    /**
     * Priority value for the Exploration input mapping context.
     * Lower number = lower priority. Exploration is the baseline context.
     * In UE5 Enhanced Input, higher int value wins when contexts conflict.
     */
    constexpr int32 InputPriorityExploration    = 0;

    /**
     * Priority value for the Combat input mapping context.
     * Replaces Exploration during battles — different actions, same priority tier.
     * Combat and Exploration never coexist; one is always removed before adding the other.
     */
    constexpr int32 InputPriorityCombat         = 0;

    /**
     * Priority value for the Menu input mapping context.
     * Stacked on top of Exploration or Combat so menus can intercept
     * Navigate/Confirm/Cancel without removing the base context.
     */
    constexpr int32 InputPriorityMenu           = 10;

    /**
     * Priority value for the Cutscene input mapping context.
     * Very high so it overrides everything and only SkipCutscene passes through.
     * Cutscene context replaces all other contexts — none are stacked beneath it.
     */
    constexpr int32 InputPriorityCutscene       = 100;


    // =========================================================
    // DIALOGUE SYSTEM (Phase 13)
    // =========================================================

    /**
     * How many seconds before a linear dialogue node auto-advances when the
     * player has enabled dialogue auto-advance in settings.
     * 3.0 seconds is long enough to read and hear a typical NPC line aloud.
     * Stored in FVSettingsSaveData::DialogueAutoAdvanceSeconds so players can
     * adjust it via settings — this constant is the default.
     */
    constexpr float DialogueAutoAdvanceSeconds = 3.0f;

    /**
     * Duration in seconds for the portrait crossfade when switching speakers.
     * 0.15 seconds is fast enough to not interrupt dialogue pacing
     * while still being visible as a smooth transition (GDD § 11.4).
     */
    constexpr float DialoguePortraitCrossfadeSeconds = 0.15f;


    // =========================================================
    // CINEMATICS (Phase 15 — Cinematic System)
    // =========================================================

    /**
     * Duration in seconds of the cross-fade transition between two TypeB
     * illustrated still panels. Long enough to register as a smooth cut,
     * short enough not to interrupt the voiceover timing.
     * Art direction doc § 5: "ukiyo-e panels — full-screen wipe."
     */
    constexpr float CinematicPanelFadeSeconds = 0.3f;

    /**
     * The number of story beats in the opening cinematic.
     * GDD § 6 Opening Sequence: 6 beats from continent overview to title card.
     * Used to validate beat indices and size beat-flag arrays.
     */
    constexpr int32 OpeningCinematicBeatCount = 6;


    // =========================================================
    // OVERWORLD PARTY TRAIL — Breadcrumb Follow System (Phase 15B)
    // =========================================================

    /**
     * How many seconds of protagonist position history the trail subsystem stores.
     * At 60fps × 5s = 300 cached positions. Followers sample positions deep in this
     * buffer so each party member appears to walk the exact path the player walked.
     * PartyTrailHistorySeconds × 60 = MaxHistorySize (300).
     */
    constexpr float PartyTrailHistorySeconds = 5.0f;

    /**
     * How many history positions separate each trail slot.
     * Slot 0 (CompanionSlot0) reads index 55 (≈0.9s behind at 60fps).
     * Slot 1 (CompanionSlot1) reads index 110, Slot 2 = 165, PetSlot0 = 220, PetSlot1 = 275.
     * Higher spacing = larger visual gap between characters in the line.
     */
    constexpr int32 TrailSlotIndexSpacing = 55;

    /**
     * Left/right offset from the trail path for each follower (UE units = cm).
     * Prevents followers from stacking on top of one another on a straight path.
     * Negative = left of direction, positive = right of direction.
     */
    constexpr float CompanionSlot0LateralOffset = -55.0f;  // Companion 1 — slightly left
    constexpr float CompanionSlot1LateralOffset =  55.0f;  // Companion 2 — slightly right
    constexpr float CompanionSlot2LateralOffset =   0.0f;  // Companion 3 — centered behind the first two
    constexpr float PetSlot0LateralOffset        =  35.0f;  // Kenai — right of Companion 1
    constexpr float PetSlot1LateralOffset        = -35.0f;  // Diesel — left of Companion 2

    /**
     * How fast a companion moves toward its breadcrumb trail target position (cm/s).
     * Slightly faster than old direct-follow speed to allow natural path-tracking
     * without the companion falling behind on curves.
     */
    constexpr float CompanionOverworldFollowSpeed = 310.0f;

    /**
     * Distance (cm) at which the companion stops closing the gap to its trail target.
     * Prevents micro-jitter when the companion is close enough.
     * Reduced from previous FollowAcceptanceRadius (50) to keep tight trail formation.
     */
    constexpr float CompanionFollowAcceptanceRadius = 60.0f;

    /**
     * Distance (cm) beyond which a companion teleports instantly to its trail position.
     * Prevents companions getting stuck behind level geometry during level loads.
     */
    constexpr float CompanionTeleportDistanceThreshold = 1800.0f;


    // =========================================================
    // PET FOLLOWER CONSTANTS (Phase 15)
    // =========================================================

    /**
     * Base follow distance behind the player (cm).
     * Individual pet offset is stored in UVPetData::FollowOffset — this is the
     * fallback if no data asset is assigned.
     */
    constexpr float PetFollowDistanceDefault = 180.0f;

    /**
     * How many history positions back the pet targets in the trail.
     * PetSlot0 = index 165 (three slots back at TrailSlotIndexSpacing=55).
     * PetBreadcrumbTargetIndex is kept for reference; the actual index comes from
     * EVTrailSlot via VOverworldFollowSubsystem::GetBreadcrumbIndexForSlot().
     */
    constexpr int32 PetBreadcrumbTargetIndex = 55;

    /**
     * How fast the pet sprite moves toward its trail target position (cm/s).
     * Pets are smaller and slower than companions — they appear to trot rather than walk.
     */
    constexpr float PetMoveSpeed = 220.0f;

    /**
     * Seconds the protagonist must be stationary before the pet transitions to Idle (sits).
     * 4 seconds gives the player time to read a sign or pause briefly without the pet sitting.
     */
    constexpr float PetIdleTimeoutSeconds = 4.0f;

    /**
     * Distance (cm) beyond which a pet teleports instantly to the protagonist.
     * Shorter than CompanionTeleportDistanceThreshold — pets are more fragile
     * about geometry and should snap back quickly.
     */
    constexpr float PetTeleportDistanceThreshold = 1200.0f;

    /**
     * Niagara particle emission rate for Kenai's three tail wisps (particles/second).
     * Art Direction § 3: bioluminescent blue-green wisp, 8 particles/s creates
     * a sparse, ghost-light effect without overwhelming the background.
     */
    constexpr float KenaiTailWispEmissionRate = 8.0f;

    /**
     * Emissive intensity multiplier for Diesel's white spectral markings.
     * 1.0 = no extra glow, 2.4 = strong bloom in Rimvael's 8000K ice lighting.
     * Art Direction § 3: markings match aurora palette (#A8D4F0).
     */
    constexpr float DieselSpectralGlowIntensity = 2.4f;

    /**
     * How strongly Kenai's sprite alpha pulses when near Nullrift Stage 3+.
     * 0.0 = no flicker, 1.0 = full flicker. Diesel is always 0.0 (immune).
     * Applied as a sine-wave modulation: Alpha = 1.0 - (sin(Time) * Amplitude).
     * At Stage 4 (full Nullrift), amplitude is doubled.
     */
    constexpr float PetNullriftFlickerAmplitude = 0.35f;

    // =========================================================
    // CAMERA CONSTANTS (Phase 17)
    // =========================================================

    /**
     * Pitch angle of the exploration camera from horizontal (isometric 3/4 view).
     * Negative because UE5 pitch is positive-up; we tilt the camera downward.
     * Art Direction § 3: "Camera angle: 55 degrees from horizontal."
     */
    constexpr float CameraExplorationPitchDegrees = -55.0f;

    /**
     * Field of view for both the exploration and base combat cameras (degrees).
     * Art Direction § 3: "Field of view: 60 degrees."
     */
    constexpr float CameraExplorationFOV = 60.0f;

    /**
     * Interpolation speed used to approximate the 0.15-second soft follow lag.
     * VInterpTo uses a velocity-based formula — this speed value causes the camera
     * to close ~63% of the remaining gap per second, giving a natural 0.15s feel.
     * Art Direction § 3: "Soft follow lag: 0.15 second catch-up."
     */
    constexpr float CameraFollowLagSpeed = 6.67f;   // ≈ 1.0 / 0.15

    /**
     * Depth of field aperture (f-stop) for the exploration camera.
     * Lower values = more blur. 5.6 gives moderate DOF with foreground elements
     * softly blurred while the protagonist plane stays sharp.
     * Art Direction § 3: "Depth of field: moderate, foreground elements slightly blurred."
     */
    constexpr float CameraExplorationDOFFstop = 5.6f;

    /**
     * Time (seconds) to blend from the exploration camera to the combat camera
     * when an ATB+ encounter begins.
     */
    constexpr float CameraExplorationToCombatBlendTime = 0.5f;

    /**
     * Time (seconds) to blend back from combat to the exploration camera
     * when combat ends. Slightly slower for a calmer return feel.
     */
    constexpr float CameraCombatToExplorationBlendTime = 0.6f;

    /**
     * Extra distance (cm) the combat camera pulls back along its arm vector
     * compared to the exploration position, to fit all three battle rows in frame.
     */
    constexpr float CameraCombatPullbackDistance = 350.0f;

    /**
     * Field of view used during boss fights. Wider than the standard FOV to
     * prevent large boss sprites from clipping at the frame edges.
     */
    constexpr float CameraBossFightFOV = 75.0f;

    /**
     * Time (seconds) for the combat camera to smoothly pan and focus on the
     * character whose ATB turn has just begun.
     */
    constexpr float CameraFocusBlendTime = 0.35f;

    /**
     * Distance (cm) the combat camera pushes in toward the active character
     * when their Burst Phase activates. Creates a dramatic close-up effect.
     */
    constexpr float CameraBurstPushInDistance = 200.0f;

    /**
     * Time (seconds) for the Burst Phase push-in move.
     * Fast and punchy — should feel like a cut-in, not a slow drift.
     */
    constexpr float CameraBurstPushInTime = 0.2f;

    /**
     * Time (seconds) for the camera to pull back to the overview position
     * when a Burst Phase ends. Slightly slower than the push-in.
     */
    constexpr float CameraBurstPullBackTime = 0.4f;

    /**
     * Time (seconds) for the camera to pull back during a boss phase transition.
     * The pull-back reveals the full field before the new phase begins.
     */
    constexpr float CameraBossPhaseTransitionPullBackTime = 0.6f;

    /**
     * Time (seconds) for the camera to push back in after the boss phase pull-back.
     */
    constexpr float CameraBossPhaseTransitionPushInTime = 0.4f;

    /**
     * Time (seconds) for the smooth camera transition when entering or
     * exiting a building interior. Short enough to feel instant, long enough
     * to avoid a jarring cut.
     */
    constexpr float CameraBuildingTransitionTime = 0.3f;

    /**
     * Scale multiplier applied when playing the light camera shake (heavy attacks).
     * 0.3 = subtle rumble — reinforces impact without distracting from the action.
     */
    constexpr float CameraShakeLightScale = 0.3f;

    /**
     * Scale multiplier applied when playing the medium camera shake (Stagger).
     * 0.65 = noticeable hit — communicates the weight of breaking all shields.
     */
    constexpr float CameraShakeMediumScale = 0.65f;

    /**
     * Scale multiplier applied when playing the heavy camera shake (Burst Phase activation).
     * 1.0 = full intensity — the most dramatic moment in a standard combat encounter.
     */
    constexpr float CameraShakeHeavyScale = 1.0f;

    // =========================================================
    // INTERACTION CONSTANTS (Phase 18)
    // =========================================================

    /**
     * Sphere radius (cm) used by VInteractionComponent to search for nearby
     * interactables each tick. At 150 cm the player must be within arm's reach
     * of an object — prevents interacting through walls or across the room.
     */
    constexpr float InteractionSearchRadius = 150.0f;

    /**
     * Gold cost for one night at a hamlet inn.
     * GDD § 7.4: "50g (hamlet) to 200g (capital) per night."
     * Hamlets are small settlements outside major cities.
     */
    constexpr int32 InnRestCostHamlet = 50;

    /**
     * Gold cost for one night at a capital inn.
     * GDD § 7.4: capital inns are in the main city districts of each kingdom.
     */
    constexpr int32 InnRestCostCapital = 200;

    /**
     * Normalized time of day to set after an inn rest (0.0 = midnight, 1.0 = next midnight).
     * 0.333 ≈ 8:00 AM — the start of the Day period per VTimeSubsystem::GetTimeOfDayName().
     * Inn rest always wakes the party at the same early-morning hour.
     */
    constexpr float InnRestMorningTime = 0.333f;


    // =========================================================
    // MINIMAP & COMPASS (Phase 20)
    // =========================================================

    /**
     * Default minimap scale multiplier at first run.
     * 1.0 = the minimap circle shows MinimapWorldRadius centimeters of world space.
     * Stored in VValdruunGameInstance settings so players can adjust it.
     */
    constexpr float MinimapScaleDefault = 1.0f;

    /**
     * Minimum allowed minimap scale (most zoomed-in).
     * 0.5 = half the default world radius shown — very tight view around the protagonist.
     */
    constexpr float MinimapScaleMin = 0.5f;

    /**
     * Maximum allowed minimap scale (most zoomed-out).
     * 2.0 = twice the default world radius — wide overview of the surrounding area.
     */
    constexpr float MinimapScaleMax = 2.0f;

    /**
     * World-space radius (cm) shown inside the minimap circle at scale 1.0.
     * At 2000 cm (20 meters) the player can see nearby interactables and NPCs
     * without the map feeling too zoomed out for a small circular overlay.
     * Scaled by CurrentScale in WorldToMinimapPosition().
     */
    constexpr float MinimapWorldRadius = 2000.0f;

    /**
     * Speed at which the minimap background tint lerps toward the new kingdom color
     * when SetCurrentKingdom() is called. Units: fraction closed per second.
     * At 2.0, the tint closes ~86% of the gap in the first 0.5 seconds.
     * This matches the intended smooth-but-quick kingdom transition feel.
     */
    constexpr float MinimapTintLerpSpeed = 2.0f;

    /**
     * Default RGB components for the minimap background tint before a kingdom has
     * been set. Neutral white (1, 1, 1) leaves the background texture unmodified.
     * VMinimapWidget uses these in NativeConstruct to initialise CurrentKingdomTint.
     */
    constexpr float MinimapDefaultTintR = 1.0f;
    constexpr float MinimapDefaultTintG = 1.0f;
    constexpr float MinimapDefaultTintB = 1.0f;

    /**
     * Full angular width (degrees) of the compass bar — how many degrees of compass
     * direction are visible at once. The bar is centered on the protagonist's facing
     * direction, so ±(CompassDisplayFOV / 2) degrees are shown on each side.
     * 90° means the player can see 45° to the left and 45° to the right.
     */
    constexpr float CompassDisplayFOV = 90.0f;

    /**
     * Full angular spread (degrees) within which nearby POIs are shown on the compass.
     * Matched to CompassDisplayFOV so that POIs only appear when they would be within
     * the visible compass bar — prevents icon pop-in at the bar edges.
     */
    constexpr float CompassPOIRevealAngle = 90.0f;

    /**
     * Maximum world distance (cm) at which a nearby POI can appear on the compass bar.
     * 10000 cm = 100 metres — distant landmarks outside this range are hidden from the
     * compass but still registered on the minimap.
     */
    constexpr float CompassPOIMaxDistance = 10000.0f;

    /**
     * Maximum number of POI icons shown on the compass bar simultaneously.
     * Closest POIs are shown preferentially when the list is truncated.
     * Keeping this at 8 prevents a cluttered compass bar on icon-dense areas
     * (e.g. entering a city with inns, guild post, beacons, and NPCs in range).
     */
    constexpr int32 CompassMaxVisiblePOIs = 8;


    // =========================================================
    // ACHIEVEMENT SYSTEM (Phase 21)
    // =========================================================

    /**
     * Total number of achievements in the game.
     * Used to validate that all DataAssets are loaded and to size progress displays.
     */
    constexpr int32 AchievementTotalCount = 22;

    /**
     * How many seconds the achievement unlock notification popup stays on screen
     * before auto-dismissing. 4 seconds gives the player time to read the name
     * and description without blocking gameplay for too long.
     * VAchievementWidget counts this down in NativeTick.
     */
    constexpr float AchievementNotificationDisplaySeconds = 4.0f;

    /**
     * Z-order at which the achievement popup widget is added to the viewport.
     * Higher than HUD (10) and level-up widgets (10) so it appears on top,
     * but lower than cutscene/pause (100) so it is hidden during cutscenes.
     * Popup is queued — not shown during cutscenes, shown after.
     */
    constexpr int32 AchievementWidgetZOrder = 20;


    // =========================================================
    // BESTIARY SYSTEM (Phase 22)
    // =========================================================

    /**
     * Z-order at which the bestiary widget is added to the viewport.
     * Higher than the main HUD (10) so it appears on top of combat info.
     * Lower than achievement popups (20) and pause menu (100) so those
     * can still render over an open bestiary.
     */
    constexpr int32 BestiaryWidgetZOrder = 15;

    /**
     * Number of columns in the bestiary grid layout.
     * At 4 columns a standard 16:9 screen fits cards at a comfortable
     * read size. Blueprint can override this for different aspect ratios.
     */
    constexpr int32 BestiaryGridColumnCount = 4;

    /**
     * Total number of unique enemy types that have bestiary entries.
     * Used to validate that BP_VBestiaryManager has all entries assigned
     * and to size progress displays ("12 / BestiaryTotalEntryCount").
     *
     * Update this value whenever a new DA_Bestiary_ asset is created.
     * Phase 22 placeholder — fill in after all DA_Bestiary_ assets are created in the editor.
     */
    // 68 enemies across 9 kingdoms after Phase 105 enemy content expansion.
    // Increment this whenever a new DA_Bestiary_ asset is added in the editor.
    constexpr int32 BestiaryTotalEntryCount = 68;

    /**
     * Minimum Nullrift corruption level (0.0–1.0) in a zone at which
     * Riftborn enemy variants can appear in place of their base creature.
     * At or above this level, the spawner can choose the Riftborn version.
     * Below this level, only the base creature spawns.
     * (Used by level Blueprint spawn logic — stored here as a named constant.)
     */
    constexpr float BestiaryRiftbornSpawnNullriftThreshold = 0.40f;


    // =========================================================
    // MEMORY STONES (Phase 23)
    // =========================================================

    /**
     * Total number of Memory Stones in Valdruun.
     * The complete 31-stone set tells the full history of the final
     * 40 years of Vethran civilization. Stone 31 is Aveth's message.
     * GDD § 1 — The Vethran Civilization.
     */
    constexpr int32 MemoryStoneTotal = 31;

    /**
     * Z-order for the Memory Stone gallery widget.
     * Renders above the Collections menu (8) and minimap (5),
     * below bestiary detail (15) and achievement popups (20).
     */
    constexpr int32 MemoryStoneWidgetZOrder = 12;

    /**
     * Z-order for the Codex / Lore Encyclopedia widget.
     * Renders above the Collections menu (8) and minimap (5),
     * below bestiary (15) and achievement popups (20).
     * Phase 24.
     */
    constexpr int32 CodexWidgetZOrder = 11;


    // ─────────────────────────────────────────────────────────────────────
    // SPAWN SYSTEM CONSTANTS (Phase 25)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Radius (cm) of the USphereComponent used on each spawned enemy to detect
     * protagonist contact and trigger an encounter. Sized so that touching the
     * visible enemy sprite is enough — not too large, not hair-trigger.
     */
    constexpr float SpawnContactRadius = 80.0f;

    /**
     * Distance (cm) the player must travel from a VSpawnVolume's origin before
     * enemies with EVRespawnCondition::OnPlayerDistance are eligible to respawn.
     * ~50 metres — far enough that enemies aren't still visible when they repop.
     */
    constexpr float SpawnPlayerExitRadius = 5000.0f;

    /**
     * Maximum number of random spawn point attempts before SpawnEnemies() gives
     * up trying to place an enemy inside the volume. Prevents infinite loops when
     * the volume overlaps heavy geometry.
     */
    constexpr int32 SpawnMaxPlacementAttempts = 10;

    /**
     * Added to VEncounterData::BaseAmbushChance during the Night time zone.
     * GDD: Night encounters are more dangerous and enemies often get first turn.
     * 0.25 = 25 percentage points — so a 0.10 base becomes 0.35 at night.
     */
    constexpr float NightEncounterAmbushBonus = 0.25f;

    /**
     * Seconds to wait after encounter contact before combat actually begins.
     * Gives the transition animation (flash, camera pan) time to play.
     * The world time is paused during this delay by VEncounterManager.
     */
    constexpr float EncounterTransitionDelay = 0.5f;

    /**
     * All time-of-day mask bits set — used as the default TimeOfDayMask on
     * VSpawnVolume (spawn in any time zone). Stored here so it doesn't appear
     * as a magic number (0x0F) inline in the header.
     *   Bit 0 = Dawn, Bit 1 = Day, Bit 2 = Dusk, Bit 3 = Night.
     */
    constexpr int32 SpawnTimeMaskAll = 0x0F;

    // ─────────────────────────────────────────────────────────────────────
    // NPC SYSTEM CONSTANTS (Phase 26)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fraction of an item's BaseGoldValue the player receives when selling
     * it back to any shopkeeper. 50% is the universal buyback rate in Valdruun.
     * City standing does NOT affect buyback — only the buy price varies.
     * GDD § 8.2 — "Buy-back: 50% of item value."
     */
    constexpr float ShopBuyBackRate = 0.50f;

    /**
     * Maximum number of generic portrait pool entries per race in
     * UVGenericPortraitLibrary. Pools larger than this are ignored beyond the cap.
     * 8 faces per race × 8 races = 64 textures total — manageable asset count.
     */
    constexpr int32 GenericPortraitPoolMaxPerRace = 8;

    /**
     * Number of named cities that have a guild contact NPC and commission board.
     * Used for achievement progress tracking (CitizenOfTheWorld).
     * GDD § 7 — 9 main cities, all have a Guild Post.
     */
    constexpr int32 GuildContactCityCount = 9;

    /**
     * Number of unique cities in Valdruun with a full NPC population.
     * Matches VCityIDs namespace entries. Used for city visit tracking
     * and achievement checks (CitizenOfTheWorld requires visiting all 9).
     * GDD § 6 — 9 kingdoms, each with one major city.
     */
    constexpr int32 TotalCityCount = 9;

    // ─────────────────────────────────────────────────────────────────────
    // LOOT SYSTEM CONSTANTS (Phase 27)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Seconds after an enemy's death before the loot orb pickup actor
     * auto-collects into the HUD. Short enough to feel snappy, long enough
     * for the player to see what dropped.
     */
    constexpr float LootPickupAutoCollectSeconds = 1.5f;

    /**
     * Z-order (layer depth) for VLootResultWidget in the viewport.
     * Sits above HUD (10) and Minimap (Phase 20) but below achievements (20).
     * Shown during the post-combat reward screen transition.
     */
    constexpr int32 LootResultWidgetZOrder = 18;

    /**
     * Drop chance bonus applied to all ChanceDrop entries when difficulty
     * is set to Woven Path (Easy). Increases item frequency without changing
     * the base table.
     * 0.10 = 10 percentage points (e.g. 15% base → 25% effective on Easy).
     */
    constexpr float LootEasyDropBonus = 0.10f;

    // ─────────────────────────────────────────────────────────────────────
    // CURRENCY SYSTEM CONSTANTS (Phase 28)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Z-order for the persistent VCurrencyWidget HUD overlay.
     * Sits below the inventory screen (Z 30) and above the base HUD (10).
     * The widget is always present during exploration — it slides in/out
     * via animation rather than being added/removed from the viewport.
     */
    constexpr int32 CurrencyWidgetZOrder = 12;

    /**
     * Maximum gold the player can hold at once.
     * Prevents integer overflow on extremely long play sessions.
     * GDD § 8.2 — Chapter 8 max income is ~4,000g/chapter, so 999,999g
     * is a safe ceiling that no legitimate player will hit mid-game.
     */
    constexpr int32 GoldMaxBalance = 999999;

    /**
     * Maximum Unveiled Marks the player can hold at once.
     * Black Market items top out at 600 UM. 9,999 is a safe ceiling.
     * GDD § 8.1 — "Unveiled Marks (UM): guild-exclusive."
     */
    constexpr int32 UnveiledMarksMaxBalance = 9999;

    // ─────────────────────────────────────────────────────────────────────
    // COMBAT REWARDS SCREEN (Phase 30)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Z-order for the VCombatRewardsWidget when added to the viewport.
     * Sits above HUD (10), achievements (20), shop (25), and loot result (18)
     * so it covers all non-essential overlays at combat end.
     * VLevelUpWidget spawned during rewards plays at ZOrder 40 (above this).
     */
    constexpr int32 CombatRewardsWidgetZOrder = 35;

    /**
     * Seconds the gold counter takes to animate from zero to the final amount.
     * 1.5 seconds is long enough to feel rewarding without making the player wait.
     * Blueprint drives the lerp; this constant controls total duration.
     */
    constexpr float CombatRewardsGoldCountUpSeconds = 1.5f;

    /**
     * Seconds each VXPBarWidget fill animation takes to play.
     * Active party members use this directly. Benched companions use the same
     * duration (they just fill to a lower total).
     */
    constexpr float CombatRewardsXPBarFillSeconds = 1.2f;

    /**
     * Seconds between sequential section reveals (items → gold → marks → XP bars, etc.).
     * Gives the player time to read each reward category before the next appears.
     * Blueprint inserts this delay between calls to AdvanceSection().
     */
    constexpr float CombatRewardsSectionStaggerSeconds = 0.3f;

    /**
     * How long the player must hold the skip input to jump to the final state.
     * 1.0 second — shorter than cutscene skip (3s) because rewards are skippable
     * feedback, not critical narrative content.
     */
    constexpr float CombatRewardsSkipHoldSeconds = 1.0f;

    // ─────────────────────────────────────────────────────────────────────
    // SHOP TRANSACTION SYSTEM (Phase 29)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Z-order for VShopWidget when added to the viewport.
     * Above HUD (10), currency display (12), loot result (18), and achievement
     * popups (20). Below pause menu (100) so pausing still renders on top.
     */
    constexpr int32 ShopWidgetZOrder = 25;

    /**
     * Fraction of an item's BaseGoldValue that Fettlewick pays the player when
     * buying an item back. 0.75 = 75% — better than the standard 50% ShopBuyBackRate.
     * GDD § 8.2: "Fettlewick offers superior trade-in rates as a perk of his
     * traveling lifestyle — he can always move rare goods to the next city."
     */
    constexpr float FettlewickBuyBackRate = 0.75f;

    // ─────────────────────────────────────────────────────────────────────
    // CHARACTER CREATION SCREEN (Phase 31)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Z-order for VCharacterCreationWidget when added to the viewport.
     * Highest z-order in the game — character creation blocks all other UI.
     * Above combat rewards (35), shop (25), achievements (20), HUD (10).
     */
    constexpr int32 CharacterCreationWidgetZOrder = 50;

    /**
     * Maximum character count for the protagonist's name (Screen 3).
     * 24 characters accommodates names up to two words.
     * Blueprint enforces this limit on the UEditableText widget.
     */
    constexpr int32 CharacterCreationNameMaxLength = 24;

    /**
     * Number of origin choices on Screen 6.
     * Each origin sets a distinct starting reputation bonus (see VOriginSelectWidget).
     */
    constexpr int32 CharacterCreationOriginCount = 4;


    // ─────────────────────────────────────────────────────────────────────
    // BATTLE FORMATION SCREEN (Phase 32)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Z-order for VFormationWidget when added to the viewport.
     * Appears above HUD (10), currency HUD (12), and achievement popups (20).
     * Below character creation (50) and pause menu (100) — it never competes
     * with those screens since formation only appears pre-encounter.
     */
    constexpr int32 FormationWidgetZOrder = 45;

    /**
     * Maximum number of party members in a formation (protagonist + 3 companions).
     * Determines how many formation slots the grid holds.
     * Matches MaxActiveCompanions (3) + 1 for the protagonist.
     */
    constexpr int32 FormationPartySize = 4;

    /**
     * Number of battlefield rows shown in the formation grid (Vanguard / Mid / Rearguard).
     * Defined here so the widget can loop over rows without a magic number.
     */
    constexpr int32 FormationRowCount = 3;


    // =========================================================
    // COMBAT TURN ORDER WIDGET (Phase 33)
    // =========================================================

    /** Minimum upcoming turns shown in the turn order queue even when the party is small. */
    constexpr int32 TurnQueueMinVisible = 6;

    /** Maximum status-effect icons shown on a portrait before a "+ N more" indicator appears. */
    constexpr int32 TurnPortraitMaxStatusIcons = 3;

    /** Z-order for VTurnOrderWidget on the combat HUD. */
    constexpr int32 TurnOrderWidgetZOrder = 8;

    /** Width of each portrait card in the turn order queue (pixels). */
    constexpr float TurnPortraitWidth = 56.0f;

    /** Height of each portrait card in the turn order queue (pixels). */
    constexpr float TurnPortraitHeight = 64.0f;

    /** Width / height of the intent icon overlay on enemy portraits (pixels). */
    constexpr float IntentIconSize = 16.0f;

    /** How many turns before a boss phase transition the warning diamond appears. */
    constexpr int32 PhaseTransitionWarningTurns = 2;

    /**
     * How many enemy turns before a phase threshold triggers the Phase Transition intent.
     * Counts ahead in the queue from the boss's current position.
     */
    constexpr int32 PhaseTransitionLookAheadTurns = 2;

    /** Z-order for the in-combat skill menu widget. */
    constexpr int32 InCombatSkillMenuZOrder = 30;

    /** Z-order for the skill preview panel inside the skill menu. */
    constexpr int32 SkillPreviewPanelZOrder = 31;


    // =========================================================
    // GAME SPEED MULTIPLIER (Phase 33 Patch B)
    // =========================================================

    /** Normal (1×) game speed — the default baseline. */
    constexpr float GameSpeedNormal = 1.0f;

    /** Slightly faster (1.5×) game speed preset. */
    constexpr float GameSpeedFast = 1.5f;

    /** Fast (2×) game speed preset — most players settle here. */
    constexpr float GameSpeedFaster = 2.0f;

    /** Very fast (3×) game speed preset — for experienced players. */
    constexpr float GameSpeedMax = 3.0f;

    /**
     * The special "Instant" dialogue speed value.
     * When DialogueSpeed == DialogueSpeedInstant, text appears immediately
     * with no scroll animation; the player presses Confirm to advance.
     */
    constexpr float DialogueSpeedInstant = 0.0f;

    /**
     * Narrative moments that are ALWAYS played at 1× regardless of speed setting:
     * boss phase transitions, True Ending beats, the Sevenfold Motif, death sequences.
     * Systems check this constant rather than hardcoding 1.0f.
     */
    constexpr float GameSpeedLocked = 1.0f;

    /**
     * How long to wait between turn transitions in combat at 1× speed (seconds).
     * Divided by the combat speed multiplier at runtime. Minimum clamped to 0.05s.
     */
    constexpr float CombatTurnTransitionDelay = 0.6f;

    /**
     * How long the enemy "pauses" before executing its action at 1× speed (seconds).
     * Divided by the combat speed multiplier at runtime.
     */
    constexpr float CombatEnemyActionDelay = 0.4f;

    /**
     * Minimum allowable delay after speed division — prevents animations breaking
     * at 3× by clamping to a floor before the next turn fires.
     */
    constexpr float CombatSpeedMinDelay = 0.05f;


    // =========================================================
    // CHAIN REACTION TRACKER (Phase 34)
    // =========================================================

    /**
     * How long the chain reaction notification widget stays on screen before
     * auto-dismissing. Z-order is ChainReactionWidgetZOrder (30).
     */
    constexpr float ChainReactionNotificationSeconds = 2.0f;

    /**
     * Total number of Loomcaster Weave Reactions in the game.
     * VChainReactionTracker compares FiredWeaveReactionIDs.Num() against this
     * to know when to notify VAchievementManager for "The True Weave".
     *
     * Weave Reactions:
     *   1. Glacial Burst  — Fire + Ice  (massive AoE freeze burst)
     *   2. Stormtide      — Water + Air (chain lightning across all enemies)
     *   3. Null Pulse     — Light + Shadow (True Damage, bypasses all resistance)
     *   4. Erosion Gale   — Earth + Air (shatters enemy formation)
     *
     * NOTE: "Water + Lightning" in design docs maps to Water + Air in code.
     *       Valdruun has no Lightning element; Air is the Stormcaller element.
     */
    constexpr int32 WeaveReactionCount = 4;

    /**
     * Z-order for the chain reaction flash notification widget.
     * Sits above the combat HUD (VHUD at 0) but below the skill menu overlays.
     */
    constexpr int32 ChainReactionWidgetZOrder = 30;


    // =========================================================
    // SKILL STATE TRACKER (Phase 35)
    // =========================================================

    /**
     * The EVSkillActionSlot value for skills that use the Primary Action this turn.
     * Most offensive skills (damage, debuff, reposition) are Primary Actions.
     * Defined here as a reminder constant — the actual field is on UVSkillNode.
     */
    // (No additional numeric constants needed — action slots read directly from
    //  UVSkillNode::ActionSlotType via EVSkillActionSlot enum in VSkillNode.h.)

    /**
     * Maximum cooldown turns a non-Forbidden skill can have.
     * Designer safety clamp — prevents data entry errors that would lock a skill
     * for an entire battle.
     */
    constexpr int32 SkillMaxCooldownTurns = 5;


    // =========================================================
    // CHARACTER PAGE + PROGRESSION DISPLAY (Phase 70)
    // =========================================================

    /** Z-order for the full character page overlay. Above everything during exploration. */
    constexpr int32 CharacterPageWidgetZOrder = 60;

    /**
     * Z-order for the Full Mastery stat-selection modal that appears when the
     * protagonist reaches Level 30. Must sit above the character page.
     */
    constexpr int32 FullMasterySelectionModalZOrder = 65;

    /**
     * The exact character level at which Burst Mastery activates (Lv10 landmark).
     * VLandmarkProgressWidget shows this as the "Burst Mastery" node in the timeline.
     * Matches ValdruunConstants::BurstPhaseDurationLv10Bonus which fires at this level.
     */
    constexpr int32 LandmarkLevel_BurstMastery = 10;

    /**
     * The exact level at which the protagonist's secondary (half-race) passive activates.
     * VLandmarkProgressWidget shows this as the "Half-Race Awakening" node.
     * Matches the gate in UVHalfRaceComponent::ActivateSecondaryPassive().
     */
    constexpr int32 LandmarkLevel_HalfRaceAwakening = 15;

    /**
     * The exact level at which Class Mastery activates (+15% to primary stat).
     * VLandmarkProgressWidget shows this as the "Class Mastery" node.
     * Matches the gate in AVBaseCharacter::GetStatWithModifiers() for ClassMasteryStatBonus.
     */
    constexpr int32 LandmarkLevel_ClassMastery = 20;

    /**
     * The exact level at which Full Mastery becomes choosable (Lv30 = standard cap).
     * VLandmarkProgressWidget shows this as the "Full Mastery" node.
     * Matches LevelCapStandard.
     */
    constexpr int32 LandmarkLevel_FullMastery = 30;

    /**
     * Number of landmarks displayed in VLandmarkProgressWidget (Lv5/10/15/20/25/30).
     * Used to size the timeline TArray without magic numbers.
     */
    constexpr int32 LandmarkCount = 6;

    // =========================================================
    // ZONE & LEVEL MANAGER (Phase 36)
    // =========================================================

    /**
     * Widget Z-order for the zone transition overlay.
     * Must sit above everything (HUD, shop, character page) so the fade
     * covers the full screen during every zone transition.
     * ZOrder 100 places it above CharacterPageWidgetZOrder (60) and
     * CombatRewardsWidgetZOrder (35) — the highest ZOrder in the project.
     */
    constexpr int32 ZoneTransitionWidgetZOrder = 100;

    /**
     * Duration in seconds to fade the screen to black when leaving a zone.
     * Fade-out + TextHold + Fade-in = 0.5 + 0.5 + 0.5 = 1.5s total (GDD spec).
     */
    constexpr float ZoneTransitionFadeOutSeconds = 0.5f;

    /**
     * Duration in seconds the black screen is held while the kingdom and zone
     * name text is displayed. Players have time to read the zone name before
     * the scene fades back in.
     */
    constexpr float ZoneTransitionTextHoldSeconds = 0.5f;

    /**
     * Duration in seconds to fade back in from black when entering a zone.
     */
    constexpr float ZoneTransitionFadeInSeconds = 0.5f;

    // ZoneTransitionFadeOutSeconds + ZoneTransitionTextHoldSeconds + ZoneTransitionFadeInSeconds
    // = 0.5 + 0.5 + 0.5 = 1.5 seconds total (GDD spec: 1.5s total zone transition).


    // =========================================================
    // DUNGEON MANAGER (Phase 37)
    // =========================================================

    /**
     * Every dungeon in Valdruun has exactly 3 zones: Entry, Mid, and Boss.
     * GDD § 9.1: "Every dungeon follows a 3-zone structure."
     * This constant is used by VDungeonData (default ZoneCount) and by future
     * systems that need to verify or iterate the zone structure of a dungeon.
     * Do not change this value — the 3-zone structure is a core design constraint.
     */
    constexpr int32 DungeonZoneCount = 3;

    /**
     * Number of distinct dungeons in Valdruun (one per kingdom except Selmyra
     * which has the Undercroft of Fraterna instead of a traditional dungeon).
     * GDD § 14: 9 dungeon zones listed.
     * Used for achievement tracking ("Clear all dungeons") and the dungeon log.
     */
    constexpr int32 DungeonTotalCount = 9;

    /**
     * Quest flag prefix written by VDungeonManager when a dungeon boss is defeated.
     * Full flag key: "DungeonBossDefeated_" + DungeonID (e.g. "DungeonBossDefeated_RingSeven").
     * VQuestManager::GetFlag() uses this prefix; future story checks read it to confirm
     * the corresponding Null Anchor has been exposed.
     */
    // NOTE: This is a string prefix constant, not a constexpr, so it lives in the source
    // files that use it as an FName. Documented here for discoverability.


    // =========================================================
    // MAP REVEAL SYSTEM (Phase 38)
    // =========================================================

    /**
     * Total Ley Beacons on the continent of Valdruun (GDD § 14).
     * The beacon network is the primary map-reveal mechanic:
     *   activating a beacon fully reveals the surrounding map region.
     * Total: 31 standard + 9 dungeon + 7 Seraphveil = 47.
     */
    constexpr int32 TotalLeyBeacons = 47;

    /**
     * Standard Ley Beacons — accessible in the overworld once found.
     * These appear in open regions, on mountaintops, in ruins, and at city
     * outskirts. No story gate required beyond reaching the location.
     */
    constexpr int32 StandardLeyBeacons = 31;

    /**
     * Dungeon Ley Beacons — one inside each of the 9 main dungeons.
     * Only reachable after entering the dungeon; activated via
     * AVDungeonCheckpointActor which calls VWaystoneSubsystem::UnlockBeacon().
     * DungeonLeyBeacons + StandardLeyBeacons + SeraphveilLeyBeacons == TotalLeyBeacons.
     */
    constexpr int32 DungeonLeyBeacons = 9;

    /**
     * Seraphveil territory Ley Beacons — locked until the story flag
     * "SeraphveilAccess_<RegionID>" is set for the corresponding region.
     * These are located inside areas the Seraphveil control. The player cannot
     * activate them until the story progresses to the Seraphveil campaign arc.
     */
    constexpr int32 SeraphveilLeyBeacons = 7;

    // Compile-time assertion that the three beacon groups sum correctly.
    // If this fails, update the constants to match the actual beacon layout.
    static_assert(StandardLeyBeacons + DungeonLeyBeacons + SeraphveilLeyBeacons == TotalLeyBeacons,
                  "Beacon counts must sum to TotalLeyBeacons (47).");


    // =========================================================
    // NULL ANCHOR TRACKER (Phase 39)
    // =========================================================

    /**
     * Number of Null Anchors planted by the Seraphveil across Valdruun.
     * Already defined above for the Ley Line system — documented again here
     * for discoverability when working on Phase 39 systems.
     * Value: TotalNullAnchors = 9 (see Ley Lines section above).
     * The Cascade finale requires all 9 to be destroyed simultaneously.
     */
    // TotalNullAnchors = 9 — already defined above; not re-declared here.

    /**
     * How much a Null Anchor's output rate is reduced when weakened with
     * a Resonance Disc. Weakened anchors spread corruption at half speed,
     * giving the player a longer window to prepare the Cascade.
     * Value: 0.50 = 50% reduction.
     */
    constexpr float AnchorWeakenedOutputMultiplier = 0.50f;

    /**
     * How much the Nullrift level in an anchor's zone is immediately reduced
     * when the player discovers (physically reaches) that anchor.
     * Discovery triggers a small ley line pulse that slightly pushes back corruption.
     * This gives the player positive feedback for finding an anchor even before
     * using a Resonance Disc on it.
     * Value: 0.05 = 5% Nullrift reduction (normalized 0–1 scale).
     */
    constexpr float AnchorDiscoveryNullriftReduction = 0.05f;

    /**
     * Item ID for the Resonance Disc — the key item used to partially weaken
     * a Null Anchor. One disc is consumed per anchor weakening. The ID matches
     * the DT_Items DataTable row and UVItemData asset naming convention.
     * Used by AVNullAnchorActor::UseResonanceDisc() to check and remove the item.
     */
    const FName ResonanceDiscItemID = FName(TEXT("ResonanceDisc"));


    // =========================================================
    // RESONANCE MAGIC SYSTEM (Phase 53)
    // =========================================================

    /**
     * Passive: fraction by which a Resonance Disc in the player's inventory
     * reduces the NullriftStack accumulation rate.
     * Formula: AccumulationMultiplier = 1.0 - ResonanceDiscNullriftStackReduction
     * = 0.80 (20% fewer stacks per aura pulse).
     * In Riftborn-heavy zones (Stage 2+) this is a meaningful defensive passive.
     */
    constexpr float ResonanceDiscNullriftStackReduction = 0.20f;

    /**
     * Radius in centimetres at which a Resonance Disc begins to pulse when
     * near a Null Anchor. Beyond this radius, CurrentPulseIntensity = 0.0.
     * Inside this radius, intensity scales linearly to 1.0 at distance 0.
     */
    constexpr float ResonanceDiscAnchorPulseRadius = 1500.0f;

    /**
     * Inner radius at which the disc's proximity pulse triggers a minimap
     * reveal for the nearest Null Anchor (adds/refreshes the anchor's map pin).
     * Must be less than ResonanceDiscAnchorPulseRadius.
     */
    constexpr float ResonanceDiscMinimapRevealRadius = 600.0f;

    /**
     * How much each Resonance Disc beyond the first immediately cleanses the
     * anchor's zone via VLeyLineSubsystem::CleanseZone.
     * Additive per extra disc. 0.10 = one full stage of extra cleansing per disc.
     * Base weakening (50% output rate reduction) is handled by AnchorWeakenedOutputMultiplier.
     */
    constexpr float ResonanceDiscExtraCleansePerDisc = 0.10f;

    /**
     * Minimum number of Resonance Discs in inventory required to use
     * VethranCascade (Nullhunter Tier-4 skill). All discs are consumed on use.
     * The tradeoff: combat burst power vs. anchor-weakening resources.
     */
    constexpr int32 VethranCascadeMinDiscCount = 2;

    /**
     * Damage skill multiplier contributed by each Resonance Disc in VethranCascade.
     * Total SkillMultiplier = DiscCount × VethranCascadeMultiplierPerDisc.
     * With 2 discs = 4.0x, 3 discs = 6.0x — a powerful burst that spends all
     * disc inventory. Combined with True Damage, this bypasses all defense.
     */
    constexpr float VethranCascadeMultiplierPerDisc = 2.0f;

    /**
     * How many combat turns ResonanceLock's elemental silence lasts.
     * During silence, the affected character cannot use elemental skills
     * (skills with AttackElement != EVElementType::None).
     */
    constexpr int32 ResonanceLockSilenceDuration = 2;

    /**
     * How often (in seconds of real time) VResonanceDiscComponent checks
     * the distance to nearby Null Anchors. Lower = more responsive but more
     * UGameplayStatics::GetAllActorsOfClass calls per second.
     * 0.25s gives 4 checks per second — responsive without being expensive.
     */
    constexpr float ResonanceDiscProximityCheckInterval = 0.25f;

    /**
     * Pulse beat interval (seconds) when the disc is at the outer edge of
     * ResonanceDiscAnchorPulseRadius (intensity ≈ 0.0, barely pulsing).
     * The pulse is slow and subtle — a quiet background cue.
     */
    constexpr float ResonanceDiscPulseIntervalFar = 2.5f;

    /**
     * Pulse beat interval (seconds) when the disc is very close to a Null Anchor
     * (intensity ≈ 1.0, fully resonating). The pulse is rapid and urgent —
     * a clear "you are right on top of something important" signal.
     */
    constexpr float ResonanceDiscPulseIntervalClose = 0.25f;

    /**
     * Nullrift level (0.0–1.0) above which the disc's ley-line glow activates
     * in the current zone. Matched to NullriftMisfireThreshold (Stage 1 onset)
     * so the two systems become active at the same corruption level.
     */
    constexpr float ResonanceDiscLeyLineGlowThreshold = 0.25f;


    // =========================================================
    // CASCADE FINALE SYSTEM (Phase 40)
    // =========================================================

    /**
     * Number of teams deployed in the Cascade finale.
     * One team per Null Anchor. Team 1 is always the player's team targeting
     * Anchor_1 (The Hush, Firstaria). Teams 2–9 are assigned by the player
     * to the remaining 8 anchors.
     */
    constexpr int32 CascadeTeamCount = 9;

    /**
     * The team index of the player's own Cascade team.
     * The player's team always targets Anchor_1 (The Hush) and always succeeds —
     * it is the narrative-critical anchor tied to the main quest resolution.
     */
    constexpr int32 CascadePlayerTeamID = 1;

    /**
     * Widget Z-order for the Cascade team assignment screen.
     * Sits above all other in-game UI. The assignment screen is a major
     * story moment and should cover the entire display.
     */
    constexpr int32 CascadeWidgetZOrder = 80;

    /**
     * Minimum success chance for any NPC-only team (no companion assigned).
     * Teams assigned only allied NPCs with no companion have at least this
     * base chance so the Cascade can always technically succeed.
     * Value: 0.35 = 35% minimum success floor.
     */
    constexpr float CascadeMinSuccessChance = 0.35f;

    /**
     * Base success chance bonus for assigning a companion to a team.
     * Each companion adds this flat bonus on top of the base difficulty roll.
     * Companions whose class element matches the anchor's kingdom element
     * receive an additional AnchorElementMatchBonus.
     * Value: 0.25 = +25% from assigning any companion.
     */
    constexpr float CascadeCompanionBonus = 0.25f;

    /**
     * Additional bonus when the companion's class element matches the
     * anchor's kingdom element (e.g. a Stormcaller on an Air-affinity anchor).
     * Stacks with CascadeCompanionBonus.
     * Value: 0.20 = +20% elemental match bonus.
     */
    constexpr float CascadeAnchorElementMatchBonus = 0.20f;

    /**
     * Minimum number of companions that must be at Bond approval level
     * for the True Ending to be achievable.
     * Bond approval is the highest companion approval tier.
     * Value: 2 — the player must have genuinely connected with at least two allies.
     */
    constexpr int32 TrueEndingBondCompanionCount = 2;



    // =========================================================
    // NEW GAME PLUS (Phase 41)
    // =========================================================

    /**
     * Additional enemy HP and ATK scaling multiplier applied on The Unveiled
     * (Normal) difficulty during a NG+ run. Stacks multiplicatively on top of
     * VDifficultySubsystem::GetEnemyHPMultiplier() and chapter scaling.
     *
     * Apply as:
     *   FinalHP = BaseHP * DiffHP * ChapterScale * GetEnemyHPScaling()
     * where GetEnemyHPScaling() returns this value in NG+ + Normal difficulty.
     * Value: 1.5 = 50% harder enemies than a standard Normal run.
     */
    constexpr float NGPlusEnemyScalingUnveiled = 1.5f;

    /**
     * Additional enemy HP and ATK scaling multiplier applied on The Nullborn
     * (Hard) difficulty during a NG+ run.
     * Value: 2.0 = enemies are effectively double the Hard baseline.
     */
    constexpr float NGPlusEnemyScalingNullborn = 2.0f;

    /**
     * Number of Null Anchors that must have been destroyed in the completed
     * playthrough to unlock the Unveiled Archive in NG+.
     * There are 9 anchors total (TotalNullAnchors = 9), so this requires
     * all of them to have been destroyed.
     */
    constexpr int32 NGPlusRequiredDestroyedAnchors = 9;


    // =========================================================
    // COMBAT — Critical Hit System (Phase 49)
    // =========================================================

    /**
     * Base critical hit chance for all characters (5%).
     * Skills that modify crit add to this value additively at the call site.
     * Source: GDD § 3.1 — "5% base crit for all characters"
     */
    constexpr float BaseCritChance = 0.05f;

    /**
     * Damage multiplier applied when a critical hit lands (×1.5).
     * Applied to FinalDamage after all other multipliers.
     * Source: GDD § 3.1 — "Crit damage ×1.5"
     */
    constexpr float CritDamageMultiplier = 1.5f;


    // =========================================================
    // COMBAT — Guard / Parry / Dodge (Phase 49)
    // =========================================================

    /**
     * Fraction of incoming damage blocked by a Guard action (30%).
     * Guard costs a Reaction Action.  Remainder still hits the character.
     * Source: GDD § 3.1 — "Guard: -30% incoming damage"
     */
    constexpr float GuardDamageReduction = 0.30f;

    /**
     * Perfect-parry timing window in seconds (0.3s).
     * Input earlier than this after the attack animation starts = Guard.
     * Input within this window at impact = Parry.
     * Source: GDD § 3.1 — "Parry: perfect timing window (0.3s)"
     */
    constexpr float ParryTimingWindowSeconds = 0.3f;

    /**
     * Fraction of the attacker's raw damage returned to them on a perfect parry (50%).
     * The return hit bypasses the attacker's DEF and does not trigger their guard.
     * Source: GDD § 3.1 — "Perfect parry: return 50% damage"
     */
    constexpr float ParryReturnDamagePercent = 0.50f;

    /**
     * Flat Burst Bar fill on a perfect parry.
     * Intentionally high to reward skilled play.
     * Source: GDD § 3.1 — matches BurstFillOnPerfectParry (also 20.0)
     * NOTE: BurstFillOnPerfectParry (= 20.0) already exists above for VBurstSystem.
     * This alias is for VGuardParrySystem to self-document its burst grant.
     */
    constexpr float ParryBurstGrantAmount = 20.0f;


    // =========================================================
    // COMBAT — QTE Parry Sequence (Phase 49 extension)
    // =========================================================

    /**
     * Number of button prompts in a single QTE parry sequence.
     * The player must press all QTEParrySequenceLength buttons in order,
     * each within QTEParryStepWindowSeconds, to land a perfect parry.
     * Value: 3 — chosen to be fast enough to stay exciting during combat
     * but complex enough that it can't be mashed blindly.
     */
    constexpr int32 QTEParrySequenceLength = 3;

    /**
     * Time allowed (in seconds) for the player to press each individual
     * button in the QTE parry sequence.
     * If the player does not press the correct button within this window,
     * the sequence fails immediately (falls through to guard or full damage).
     * Value: 0.5s — tight enough to require focus, forgiving enough for 30 fps.
     */
    constexpr float QTEParryStepWindowSeconds = 0.5f;


    // =========================================================
    // RUMOR BOARD (Phase 54 — GDD § 18)
    // =========================================================

    /**
     * Maximum number of rumor entries displayed on each city's board at one time.
     * GDD § 18: "3 rotating rumors per city."
     * Boards are refilled by designers after each chapter transition.
     */
    constexpr int32 RumorBoardSlotCount = 3;

    /**
     * How many rumors on the same Topic the player must read to unlock a
     * Hidden Quest Chain for that topic.
     * GDD § 18: "collect 3 rumors on same topic → unlock Hidden Quest Chain."
     */
    constexpr int32 RumorTopicUnlockThreshold = 3;


    // =========================================================
    // PERSONAL QUEST TRACKER (Phase 54 — GDD § 12)
    // =========================================================

    /**
     * Approval threshold at which a companion's personal quest may unlock.
     * Mirrors ApprovalThresholdOpen (31) — set as the data-asset field default.
     * Most companion quests use ApprovalThresholdTrusted (61) in their DataAsset;
     * this constant is the editor default for UVPersonalQuestData::MinApprovalToUnlock.
     *
     * GDD § 12: "personal quests become available at Trusted (61+)."
     * The data-asset field is designer-overridable per companion.
     */
    constexpr int32 PersonalQuestDefaultMinApproval = 31;

    /**
     * Approval points granted when a companion's personal quest stage is completed.
     * Added to ModifyApproval() alongside any per-stage override in the DataAsset.
     * A non-zero base reward ensures even low-approval companions gain a small bump
     * for story engagement, which matches the GDD "approval: behavioral indicators" doc.
     */
    constexpr int32 PersonalQuestStageBaseApprovalReward = 5;


    // =========================================================
    // UI — DAMAGE NUMBERS (Phase 55)
    // =========================================================

    /**
     * How long (in seconds) a floating damage number takes to complete its
     * upward float and full fade animation before the widget is returned to pool.
     * GDD design: number is fully visible for ~0.3s then fades over the rest.
     * 1.5s total keeps the number readable without cluttering the screen.
     */
    constexpr float DamageNumberFloatDuration = 1.5f;

    /**
     * Vertical distance (in screen pixels) the damage number travels upward
     * over its full DamageNumberFloatDuration lifecycle.
     * 80px provides enough separation that stacked numbers don't overlap.
     */
    constexpr float DamageNumberFloatPixels = 80.0f;

    /**
     * Scale multiplier applied to CRIT damage numbers to make them visually
     * distinct from normal hit numbers.
     * 1.4 = 40% larger — noticeable but not jarring at small sizes.
     */
    constexpr float DamageNumberCritScaleMultiplier = 1.4f;


    // =========================================================
    // UI — STATUS TOOLTIP (Phase 55)
    // =========================================================

    /**
     * Delay (in seconds) after the cursor enters a status effect icon before
     * the tooltip widget becomes visible. Prevents flicker when the cursor
     * passes quickly over multiple icons.
     * 0.5s is the UE/game UI convention for intentional-hover gating.
     */
    constexpr float StatusTooltipHoverDelaySeconds = 0.5f;


    // =========================================================
    // UI — NOTIFICATION SYSTEM (Phase 55)
    // =========================================================

    /**
     * How long (in seconds) each notification toast stays visible before
     * automatically dismissing and showing the next queued entry.
     * 4.0s gives the player time to read a short one-line message without
     * pausing gameplay. Matches AchievementNotificationDisplaySeconds (also 4s).
     */
    constexpr float NotificationAutoDismissSeconds = 4.0f;

    /**
     * Maximum number of notifications that can be queued at one time.
     * If the queue is full, the oldest pending notification is discarded
     * to prevent unbounded memory growth during long cutscenes.
     */
    constexpr int32 NotificationQueueMaxSize = 12;


    // =========================================================
    // OBJECT POOL SYSTEM (Phase 56)
    // =========================================================

    /**
     * Number of VDamageNumberWidget actors pre-warmed in the object pool at level load.
     * 20 covers the worst-case frame where a full 4v4 battle all crit simultaneously.
     * If the pool is exhausted a new actor is spawned at runtime (no crash, just slower).
     */
    constexpr int32 ObjectPoolDamageNumberCount = 20;

    /**
     * Number of AVLootPickupActor instances pre-warmed in the pool.
     * 30 covers a full dungeon floor clear (typically 10-15 enemies × 2 pickups max).
     */
    constexpr int32 ObjectPoolLootPickupCount = 30;

    /**
     * Number of generic particle-effect actors (Niagara FX actors) pre-warmed.
     * 15 handles simultaneous skill VFX for a full 4v4 encounter.
     */
    constexpr int32 ObjectPoolParticleEffectCount = 15;

    /**
     * World position (Z offset) used to park pooled actors while they are inactive.
     * Placing actors 50,000 units below the play area prevents accidental
     * overlap with any geometry while keeping them in-world for fast reactivation.
     */
    constexpr float ObjectPoolParkOffsetZ = -50000.0f;


    // =========================================================
    // PERFORMANCE PROFILER (Phase 56)
    // =========================================================

    /**
     * Budget (in milliseconds) for all combat system processing per frame.
     * VPerformanceProfiler logs a warning if CombatSystemTickMs exceeds this.
     * 2 ms leaves headroom for a 30fps (33ms) frame budget.
     */
    constexpr float PerfBudgetCombatMs = 2.0f;

    /**
     * Budget (in milliseconds) for NPC schedule updates per frame.
     * NPC schedule uses throttled per-NPC polling, so 1 ms should be comfortable.
     */
    constexpr float PerfBudgetNpcScheduleMs = 1.0f;

    /**
     * Budget (in milliseconds) for VSpawnManager tick processing per frame.
     * Spawn processing is low-frequency; 0.5 ms is conservative.
     */
    constexpr float PerfBudgetSpawnManagerMs = 0.5f;

    /**
     * How many game frames elapse between performance budget checks.
     * Checking every 60 frames (≈ 2s at 30fps) avoids profiler overhead
     * while still catching sustained budget violations quickly.
     */
    constexpr int32 PerfBudgetCheckIntervalFrames = 60;


    // =========================================================
    // CHAPTER ANNOUNCEMENT WIDGET (Phase 57)
    // =========================================================

    /**
     * Z-order for VChapterAnnouncementWidget.
     * Must sit above every other overlay: ZoneTransitionWidgetZOrder (100),
     * CharacterPageWidgetZOrder (60), CombatRewardsWidgetZOrder (35).
     */
    constexpr int32 ChapterAnnouncementWidgetZOrder = 110;

    /**
     * Z-order for VPrologueCardWidget.
     * Same layer as the chapter announcement — both are exclusive full-screen overlays
     * and never shown simultaneously.
     */
    constexpr int32 PrologueCardWidgetZOrder = 110;

    /**
     * Phase 1 duration: full-screen black overlay fades IN from transparent (seconds).
     * Gameplay freezes visually during this phase while the world is concealed.
     */
    constexpr float ChapterAnnouncementFadeToBlackSeconds = 0.5f;

    /**
     * Phase 2 duration: kingdom element icon or chapter symbol fades IN (seconds).
     * For Finale: all 9 kingdom symbols begin converging during this phase.
     */
    constexpr float ChapterAnnouncementIconFadeInSeconds = 0.5f;

    /**
     * Phase 3 duration: chapter number text fades in (seconds).
     * Text reads "Prologue", "Chapter One", "Chapter Two", ... "Finale".
     */
    constexpr float ChapterAnnouncementNumberFadeInSeconds = 0.3f;

    /**
     * Phase 4 duration: chapter title fades in beneath the number (seconds).
     * e.g. "The Road Between", "The Depths Beneath".
     */
    constexpr float ChapterAnnouncementTitleFadeInSeconds = 0.4f;

    /**
     * Phase 5 duration: chapter subtitle (flavour line) fades in beneath the title (seconds).
     * e.g. "The road east is longer than it looks."
     */
    constexpr float ChapterAnnouncementSubtitleFadeInSeconds = 0.3f;

    /**
     * Phase 6 duration: all elements held fully visible (seconds).
     * Sevenfold Motif fires on the first tick of this phase for the Finale chapter.
     */
    constexpr float ChapterAnnouncementHoldSeconds = 2.0f;

    /**
     * Phase 7 duration: full-screen overlay fades OUT back to gameplay (seconds).
     * Text and icon remain visible during this phase so they linger as the world reveals.
     */
    constexpr float ChapterAnnouncementFadeFromBlackSeconds = 0.5f;

    /**
     * How long the player must continuously hold any input to skip the card (seconds).
     * Only honoured on repeat visits (bIsFirstVisit == false).
     * GDD: "Hold any button 2 seconds to skip on repeat visits."
     */
    constexpr float ChapterAnnouncementSkipHoldSeconds = 2.0f;

    /**
     * Music duck fade duration when the chapter announcement begins (seconds).
     * VAudioManager::FadeOutLayer is called for all 4 music layers with this duration
     * so the score falls near-silence while the card is displayed.
     */
    constexpr float ChapterAnnouncementMusicDuckFadeSeconds = 0.3f;


    // =========================================================
    // SHADOW MATERIAL CONTROLLER (Phase 56)
    // =========================================================

    /**
     * Duration (in seconds) over which EyeLightIntensity fades back to zero
     * after a PulseEyeLights() call completes.
     * Matches ShadowMoteFadeDuration so eye fades feel consistent with mote fades.
     */
    constexpr float ShadowEyePulseFadeDuration = 0.3f;

    /**
     * Tick interval (in seconds) for the VShadowMaterialController tick during
     * shadow resolve. Every tick advances DissolveProgress by DeltaTime / ResolveDuration.
     * Matches the ShadowResolutionDuration (0.4s) — component self-disables after resolve.
     */
    constexpr float ShadowControllerTickInterval = 0.016f; // ~60fps

    // =========================================================
    // EQUIPMENT SYSTEM (Phase 58)
    // =========================================================

    /**
     * Z-order for the equipment screen widget.
     * Below the chapter announcement (110) and zone transition (100),
     * above the standard HUD (10–20 range).
     */
    constexpr int32 EquipmentWidgetZOrder = 50;

    /**
     * The stat comparison delta threshold below which a stat is considered
     * "no change" and colored white in VEquipmentWidget.
     * Prevents noise from floating-point rounding (e.g. 0.0001 showing as green).
     */
    constexpr float EquipmentStatDeltaThreshold = 0.01f;

    // =========================================================
    // ANIMATION STATE DRIVER (Phase 60)
    // =========================================================

    /**
     * Minimum movement speed (cm/s) to enter the Walk animation state.
     * Below this threshold the character is considered stationary (Idle).
     * A small non-zero value filters out physics jitter on standing characters.
     */
    constexpr float WalkSpeedThreshold = 10.0f;

    /**
     * Minimum movement speed (cm/s) to enter the Run animation state.
     * Between WalkSpeedThreshold and RunSpeedThreshold = Walk.
     * Above RunSpeedThreshold = Run.
     */
    constexpr float RunSpeedThreshold = 350.0f;

    // =========================================================
    // TUTORIAL SYSTEM (Phase 62)
    // =========================================================

    /**
     * Z-order for the tutorial toast pop-up widget (VTutorialWidget).
     * Above everything except the chapter announcement (110) and highlight overlay (195).
     * Ensures the toast is always visible over combat HUD and menus.
     */
    constexpr int32 TutorialWidgetZOrder = 150;

    /**
     * Z-order for the tutorial highlight overlay widget (VTutorialHighlightWidget).
     * Below the toast pop-up (150) but above all other UI so the ring
     * draws over the element being highlighted without obscuring the hint text.
     */
    constexpr int32 TutorialHighlightWidgetZOrder = 145;

    /**
     * Z-order for the Tutorial Log full-screen widget (VTutorialLogWidget).
     * Below the character page (60) so the log opens underneath modal screens.
     * Sits at the standard full-screen menu tier.
     */
    constexpr int32 TutorialLogWidgetZOrder = 55;

    /**
     * How many seconds a Tier 2 contextual hint stays on screen before auto-dismissing.
     * Used as the default value for UVTutorialData::AutoDismissSeconds.
     * Individual entries can override this per-asset.
     */
    constexpr float TutorialHintAutoDismissSeconds = 5.0f;

    /**
     * Maximum number of tutorials allowed in the pending queue at one time.
     * If more tutorials arrive while the queue is full, they are dropped with a log.
     * 4 is generous — normal gameplay rarely queues more than 2 simultaneously.
     */
    constexpr int32 TutorialQueueMaxSize = 4;

    /**
     * Total number of Tier 1 forced tutorial entries.
     * Used for validation and editor tooling.
     */
    constexpr int32 TutorialTier1Count = 5;

    /**
     * Total number of Tier 2 contextual hint entries.
     * Used for validation and editor tooling.
     */
    constexpr int32 TutorialTier2Count = 15;

    /**
     * Total number of Tier 3 Tutorial Log entries (voiced by Elder Bram).
     * Used for validation and editor tooling.
     */
    constexpr int32 TutorialTier3Count = 17;

    // =========================================================
    // LOADING SCREEN & CREDITS (Phase 63)
    // =========================================================

    /**
     * Z-order for the loading screen widget (VLoadingScreenWidget).
     * Highest Z-order in the game — must cover everything including the tutorial toast
     * (150) and chapter announcement (110).
     */
    constexpr int32 LoadingScreenWidgetZOrder = 200;

    /**
     * Z-order for the credits widget (VCreditsWidget).
     * Same tier as the loading screen — both are full-game covers that supersede all other UI.
     */
    constexpr int32 CreditsWidgetZOrder = 200;

    /**
     * Minimum number of seconds the loading screen must be shown, even if the async
     * level stream completes almost instantly. Prevents a screen flash on fast SSDs.
     * 1.5 seconds is enough to read the destination zone name and see the tip.
     */
    constexpr float LoadingScreenMinDisplaySeconds = 1.5f;

    /**
     * How often the gameplay tip on the loading screen rotates to the next entry (seconds).
     * 6 seconds gives the player time to read a full tip before it changes.
     */
    constexpr float LoadingScreenTipIntervalSeconds = 6.0f;

    /**
     * Total number of gameplay tips in the loading screen pool.
     * Must match the array size in VLoadingScreenWidget::GetTipPool().
     */
    constexpr int32 LoadingScreenTipCount = 15;

    /**
     * Total scroll duration of the credits in seconds (~3 minutes at comfortable reading pace).
     * Blueprint drives the scroll offset using GetScrollProgress() which normalizes
     * elapsed time against this constant.
     */
    constexpr float CreditsScrollDurationSeconds = 180.0f;

    /**
     * How long the player must hold any button to skip the credits scroll (seconds).
     * 3 seconds prevents accidental skips while still being accessible.
     * Skip is only possible during the Scrolling phase.
     */
    constexpr float CreditsSkipHoldSeconds = 3.0f;

    /**
     * Duration of the initial fade-in from black at the start of the credits (seconds).
     * The screen reveals from black to the first credits line over this duration.
     */
    constexpr float CreditsFadeInSeconds = 1.5f;

    /**
     * Duration of the fade-to-black at the end of the credits before returning
     * to the main menu (seconds).
     */
    constexpr float CreditsFadeOutSeconds = 1.5f;


    // =========================================================
    // COMBAT UTILITY SYSTEMS (Phase 64)
    // =========================================================

    // ── VEscapeSystem ──────────────────────────────────────────

    /**
     * Base escape probability before SPD modifier is applied.
     * 0.30 = 30% chance when the party and enemies have equal SPD.
     */
    constexpr float EscapeBaseChance = 0.30f;

    /**
     * Minimum escape chance regardless of the SPD penalty.
     * Always gives the player at least a 5% chance — never a hard lock.
     */
    constexpr float EscapeChanceMin = 0.05f;

    /**
     * Maximum escape chance regardless of SPD advantage.
     * Capped at 90% so there is always some tension (not a guaranteed escape).
     */
    constexpr float EscapeChanceMax = 0.90f;

    /**
     * Divisor applied to the SPD delta (partyAvgSPD - enemyAvgSPD) to produce
     * the escape chance bonus/penalty. A delta of +100 SPD → +1.0 bonus, which
     * pushes the chance toward EscapeChanceMax. A delta of -100 SPD → -1.0 penalty.
     * Keeps the SPD modifier meaningful but not game-breaking at extreme SPD gaps.
     */
    constexpr int32 EscapeSPDNormalizationDivisor = 100;


    // ── VItemCombatUse ─────────────────────────────────────────

    /**
     * Fraction of MaxHP restored by a Hearthvial (30%).
     * Matches the in-game item description "Restores 30% HP".
     */
    constexpr float HearthvialHPPercent = 0.30f;

    /**
     * Fraction of MaxHP restored by a Greater Hearthvial (70%).
     */
    constexpr float GreaterHearthvialHPPercent = 0.70f;

    /**
     * Flat MP restored by a Spiritdraft.
     * 40 MP at average Lv10–20 recovers roughly 2 standard spells.
     */
    constexpr int32 SpiritdraftMPRestore = 40;

    /**
     * Fraction of MaxHP at which Revive Dust restores the target (25%).
     * Low enough to feel like a recovery from a near-death moment,
     * high enough to survive the next hit.
     */
    constexpr float ReviveDustHPPercent = 0.25f;

    /**
     * Number of turns Nullward Tonic suppresses new NullriftStack applications.
     * 3 turns = roughly one full rotation of the enemy turn queue.
     */
    constexpr int32 NullwardTonicSuppressTurns = 3;

    /**
     * SPD bonus added by the Elixir of Haste buff (flat additive).
     * +20 SPD is noticeable without being overwhelming.
     */
    constexpr int32 ElixirOfHasteSPDBonus = 20;

    /**
     * Duration of the Elixir of Haste buff in turns.
     */
    constexpr int32 ElixirOfHasteDurationTurns = 3;


    // =========================================================
    // MUSIC CROSSFADE (Phase 66)
    // =========================================================

    /**
     * Default fade-out duration when leaving a kingdom's music.
     * Layers fade out over this period before the new kingdom's music begins.
     * 1.0s feels natural for zone transitions during exploration.
     */
    constexpr float MusicCrossfadeDefaultFadeOutSeconds = 1.0f;

    /**
     * Default fade-in duration when entering a new kingdom's music.
     * Begins after the fade-out completes (sequential, not simultaneous).
     * Slightly longer than fade-out for a softer arrival feel.
     */
    constexpr float MusicCrossfadeDefaultFadeInSeconds = 1.2f;

    /**
     * Fade duration used for "instant" transitions (cutscene starts, boss music).
     * Not truly 0.0s — a brief ramp avoids the click artifact from a hard stop.
     * Called InstantTransition because it feels immediate to the player.
     */
    constexpr float MusicCrossfadeInstantFadeSeconds = 0.15f;

    /**
     * How many items Fettlewick shows from his full inventory per chapter.
     * A subset of FettlewickInventoryIDs is rotated each chapter so repeat
     * visits feel different. The full pool is assigned on BP_Fettlewick.
     */
    constexpr int32 FettlewickInventorySubsetSize = 6;

    // =========================================================
    // SOFT LOCK PREVENTION (Phase 65)
    // =========================================================

    /**
     * Minimum gold the player must have after every combat in a non-dungeon zone.
     * Matches InnCostHamlet (50) — the cheapest inn rest in the game.
     * If the player's gold falls below this after a kill, VSoftLockManager
     * injects the deficit automatically so the player can always rest.
     *
     * This is the universal floor regardless of zone type (hamlet vs capital)
     * because fast travel between zones is always available.
     * Dungeon zones are exempt — see VSoftLockManager::HandleLootGranted().
     */
    constexpr int32 SoftLockGoldFloor = 50;


    // =========================================================
    // GAME OVER & FIRST BOOT (Phase 67)
    // =========================================================

    /**
     * Seconds after the Game Over screen appears before the "Try Again" and
     * "Return to Last Save" buttons become visible and interactive.
     * The 2-second delay lets the Nullrift particle field settle and prevents
     * accidental immediate button presses from the party-wipe moment.
     * GDD reference: § 14 — Game Over Screen
     */
    constexpr float GameOverOptionsDelaySeconds = 2.0f;

    /**
     * Duration of the fade-in when VGameOverWidget first appears.
     * Short: the screen fades from gameplay to full dark quickly to avoid
     * the player seeing an awkward mid-wipe freeze frame.
     * Reused for the fade-out for visual symmetry.
     */
    constexpr float GameOverFadeInSeconds = 0.6f;

    /**
     * Z-order for VGameOverWidget.
     * Must cover all gameplay HUD elements. Matches the loading screen (200)
     * so it sits at the top of the visible widget stack on death.
     */
    constexpr int32 GameOverWidgetZOrder = 200;

    /**
     * Z-order for VAccessibilityPreScreenWidget.
     * Shown before the main menu on first launch — must be the highest Z-order
     * in the entire game to cover even the engine's default startup screen.
     */
    constexpr int32 AccessibilityPreScreenWidgetZOrder = 300;


    // =========================================================
    // PHASE 72 — ZONE INTELLIGENCE & TACTICAL ADVISORY
    // =========================================================

    /**
     * Hover delay before VZoneTooltipWidget appears on world map hover (seconds).
     * Short enough to feel responsive; long enough to avoid popups on incidental cursor movement.
     */
    constexpr float ZoneTooltipHoverDelaySeconds = 0.4f;

    /**
     * Seconds before VCombatAdvisoryWidget auto-dismisses if the player has not pinned it.
     * Five seconds gives time to read one short advisory line without blocking the view.
     */
    constexpr float CombatAdvisoryAutoDismissSeconds = 5.0f;

    /**
     * Z-order for VZoneTooltipWidget (compact hover popup on world map).
     * Above the map panel (75) but below major overlays.
     */
    constexpr int32 ZoneTooltipWidgetZOrder = 80;

    /**
     * Z-order for VZoneBiomeInfoPanel (right-panel zone detail on world map).
     * Below the tooltip so the tooltip draws on top when both are visible.
     */
    constexpr int32 ZoneBiomePanelZOrder = 75;

    /**
     * Z-order for VCompanionRecommendationWidget (inn rest advisory card).
     * Same tier as VEquipmentWidget (50) — this is a secondary full-screen panel.
     * Phase 72 sets it at 60 to sit above the character page.
     */
    constexpr int32 CompanionRecommendationWidgetZOrder = 60;

    /**
     * Z-order for VCombatAdvisoryWidget (bottom-left during combat).
     * Must be above the battlefield (0–10) but below the full HUD (50+).
     * Kept low so it does not obscure skill menus.
     */
    constexpr int32 CombatAdvisoryWidgetZOrder = 20;

    /**
     * Z-order for the dungeon-entry advisory overlay.
     * Matches ChapterAnnouncementWidgetZOrder (110) — this is a momentary full-screen card.
     */
    constexpr int32 DungeonEntryAdvisoryWidgetZOrder = 110;

    /**
     * Display duration of the first-room dungeon-entry advisory overlay (seconds).
     * Two seconds: brief but sufficient for the player to read one line of intel.
     */
    constexpr float DungeonEntryAdvisoryDurationSeconds = 2.0f;

    /**
     * Maximum number of companions returned by GetRecommendedCompanions().
     * The top 3 by score are returned, sorted descending.
     */
    constexpr int32 TacticalAdvisoryTopN = 3;

    /**
     * Maximum enemies shown in VZoneBiomeInfoPanel Section 4 (Bestiary Preview).
     * Keeps the panel compact — designers populate KnownEnemyIDs up to this limit.
     */
    constexpr int32 ZoneBiomeBestiaryPreviewCount = 4;

    /**
     * Companion scoring: class elemental affinity match bonus.
     * Awarded when the companion's class primary element is in ThreatData->RecommendedElements.
     */
    constexpr int32 AdvisoryScoreClassAffinity = 3;

    /**
     * Companion scoring: weapon elemental match bonus.
     * Awarded when the companion's equipped weapon type has an elemental match to RecommendedElements.
     * (Phase 72 stub — weapon element lookup requires VEquipmentComponent; deferred to BP.)
     */
    constexpr int32 AdvisoryScoreWeaponMatch = 2;

    /**
     * Companion scoring: racial passive relevance bonus.
     * Awarded when the companion's racial passive provides a resistance relevant to this zone.
     * (Phase 72 stub — racial passive lookup requires VHalfRaceComponent; deferred to BP.)
     */
    constexpr int32 AdvisoryScoreRacialPassive = 1;

    /**
     * Companion scoring: penalty for elemental weakness to zone enemies.
     * Deducted when the companion's class primary element is in ThreatData->AvoidElements.
     */
    constexpr int32 AdvisoryScoreWeaknessPenalty = -1;

    /**
     * Companion scoring: penalty for being benched (not in active party).
     * Benched companions are still recommended but ranked lower than active party members
     * with the same raw element score.
     */
    constexpr int32 AdvisoryScoreBenchPenalty = -2;

    /**
     * Phase 95D — WovenPath (Easy) extra offensive scoring bonus.
     * Added on top of AdvisoryScoreClassAffinity when difficulty is WovenPath
     * and the companion's element matches the zone's RecommendedElements.
     * GDD: "Easy: aggressive companion AI."
     */
    constexpr int32 AdvisoryScoreEasyOffensiveBonus = 1;

    /**
     * Cassin approval threshold for Full briefing quality (value 31).
     * Matches ApprovalThresholdOpen in VGameConstants.h — same design value by intent.
     * Cassin approval >= BriefingQualityFullThreshold → EVBriefingQuality::Full.
     */
    constexpr int32 BriefingQualityFullThreshold = 31;

    // =========================================================
    // PHASE 73 — ENEMY SKILL SYSTEM & ARCHON AI
    // =========================================================

    /**
     * Maximum number of skills in a single VEnemySkillSet.
     * Caps memory and prevents designer bloat — enemies with more needs
     * should use multiple SkillSets gated by phase overrides.
     */
    constexpr int32 EnemySkillSetMaxSkills = 12;

    /**
     * Maximum number of active buff stacks an enemy can accumulate.
     * Prevents runaway self-buff loops on high-difficulty Archon fights.
     */
    constexpr int32 EnemyMaxBuffStacks = 5;

    /**
     * HP percentage threshold below which EVAIBehaviorMode::Desperate activates.
     * At this point the AI heavily weights Signature and NullAbility skills.
     */
    constexpr float AIDesperateModeHPThreshold = 0.20f;

    /**
     * HP percentage threshold below which EVAIBehaviorMode::Defensive activates
     * (if not yet desperate). AI prefers Shield/SelfBuff/Heal over damage.
     */
    constexpr float AIDefensiveModeHPThreshold = 0.45f;

    /**
     * Minimum cooldown turns allowed on any enemy skill.
     * Prevents designers from setting a cooldown of 0 (which would bypass
     * the decision tree's cooldown filter entirely).
     */
    constexpr int32 EnemySkillMinCooldownTurns = 1;

    /**
     * Maximum cooldown turns allowed on any enemy skill.
     * Skills with a higher designer value are clamped to this ceiling.
     */
    constexpr int32 EnemySkillMaxCooldownTurns = 10;

    /**
     * Weight multiplier applied to Signature and NullAbility skills
     * when EVAIBehaviorMode::Desperate is active.
     */
    constexpr float AIDesperateSignatureWeightMultiplier = 3.0f;

    /**
     * Weight multiplier applied to Shield/SelfBuff/Defensive skills
     * when EVAIBehaviorMode::Defensive is active.
     */
    constexpr float AIDefensiveSkillWeightMultiplier = 2.5f;

    /**
     * Weight multiplier applied to damage skills when
     * EVAIBehaviorMode::Aggressive is active.
     */
    constexpr float AIAggressiveDamageWeightMultiplier = 2.0f;

    /**
     * Minimum HP percentage at which a GravityAbility (HP-percent damage)
     * can reduce a target. Gravity skills cannot KO — they leave the target
     * at this floor. Mirrors the GDD "cannot KO" guarantee.
     */
    constexpr float GravityAbilityMinHPPercent = 0.01f;

    /**
     * Maximum number of ally units a Summon skill can spawn per use.
     * Blueprint validates against this; designer sets the per-skill count.
     */
    constexpr int32 EnemySummonMaxUnitsPerSkill = 3;

    /**
     * Number of turns the MirrorAbility state persists on the Archon
     * before expiring if the player doesn't use a skill.
     */
    constexpr int32 MirrorAbilityActiveTurns = 2;

    // ─── Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks ───────────────

    /**
     * Z-order for VQuestTrackerWidget — persistent exploration overlay.
     * Sits below the minimap (typically 40+) so the minimap renders on top.
     * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
     */
    constexpr int32 QuestTrackerWidgetZOrder = 35;

    /**
     * Z-order for VSubtitleWidget — above the exploration HUD but below
     * chapter announcements (110) and the loading screen (200).
     * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
     */
    constexpr int32 SubtitleWidgetZOrder = 95;

    /**
     * Duration in seconds for the brief flash animation that plays on the
     * VQuestTrackerWidget when the player cycles to the next quest.
     * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
     */
    constexpr float QuestTrackerCycleFlashSeconds = 0.15f;

    /**
     * Duration in seconds for the VSubtitleWidget fade-in / fade-out
     * show and hide transitions. Shared by both directions for symmetry.
     * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
     */
    constexpr float SubtitleFadeSeconds = 0.25f;

    // ─── Phase 71 — Hotbar & Control Layout ──────────────────────────────────

    /**
     * Number of quick-use item slots in the exploration hotbar.
     * Always use this constant — never hardcode 4 anywhere in the codebase.
     * Phase 71 — Hotbar & Control Layout System
     */
    constexpr int32 HotbarSlotCount = 4;

    /**
     * Z-order for VHotbarWidget — exploration HUD strip below the quest tracker
     * (QuestTrackerWidgetZOrder = 35) so the tracker renders on top.
     * Phase 71 — Hotbar & Control Layout System
     */
    constexpr int32 HotbarWidgetZOrder = 30;

    /**
     * Z-order for VControlLayoutWidget — pause menu full-screen reference card.
     * Above the equipment screen (50) and character page (60) but below chapter
     * announcements (110) and the loading screen (200).
     * Phase 71 — Hotbar & Control Layout System
     */
    constexpr int32 ControlLayoutWidgetZOrder = 65;

    // ─── Phase 74 — Combat Banter & World Reactivity ─────────────────────────

    /**
     * Minimum seconds between any two banter lines during exploration.
     * Prevents chatter fatigue in low-intensity overworld traversal.
     * Phase 74 — Combat Banter & World Reactivity
     */
    constexpr float BanterGlobalCooldownSeconds = 12.0f;

    /**
     * Minimum seconds between any two banter lines during combat.
     * Shorter than exploration to keep combat commentary feeling reactive.
     * Phase 74 — Combat Banter & World Reactivity
     */
    constexpr float BanterCombatCooldownSeconds = 8.0f;

    /**
     * Minimum seconds before the same companion can speak again (any line).
     * Prevents one companion from dominating all banter.
     * Phase 74 — Combat Banter & World Reactivity
     */
    constexpr float BanterPerCompanionCooldownSeconds = 30.0f;

    /**
     * Minimum seconds before the exact same banter line can play again.
     * Prevents the player hearing identical text back-to-back.
     * Phase 74 — Combat Banter & World Reactivity
     */
    constexpr float BanterLineCooldownSeconds = 120.0f;

    /**
     * How many seconds a banter speech bubble stays visible before auto-dismiss.
     * VBanterWidget counts this in NativeTick.
     * Phase 74 — Combat Banter & World Reactivity
     */
    constexpr float BanterDisplaySeconds = 3.5f;

    /**
     * Maximum number of pending banter lines buffered in VBanterManager's queue.
     * Lines beyond this depth are silently discarded to prevent stale commentary.
     * Phase 74 — Combat Banter & World Reactivity
     */
    constexpr int32 BanterQueueMaxDepth = 2;

    /**
     * Z-order for VBanterWidget — the transient speech bubble overlay.
     * Sits above the quest tracker (35) but below subtitles (95) so banter
     * never covers cinematic text.
     * Phase 74 — Combat Banter & World Reactivity
     */
    constexpr int32 BanterWidgetZOrder = 38;

    // =========================================================
    // COMBAT — Target Lock & AOE Preview (Phase 75)
    // =========================================================

    /** Maximum positions a Delay interrupt can push a turn back */
    constexpr int32 TurnDelayMaxPositions = 3;

    /** Maximum positions an Advance interrupt can pull a turn forward */
    constexpr int32 TurnAdvanceMaxPositions = 3;

    /**
     * Z-order for the AoE target highlight overlay widget.
     * Above banter (38), below subtitles (95).
     */
    constexpr int32 AOEPreviewWidgetZOrder = 40;

    /**
     * Z-order for the target-lock reticle overlay widget.
     * Sits just above the AoE preview so the reticle is always visible.
     */
    constexpr int32 TargetLockReticleZOrder = 42;

    /**
     * Opacity of enemy portrait highlight in VAOEPreviewWidget.
     * Blueprint reads this when setting the tint on affected turn-queue portraits.
     */
    constexpr float AOEPreviewHighlightOpacity = 0.75f;

    // =========================================================
    // AUDIO — Ambient & World Audio (Phase 76)
    // =========================================================

    /**
     * Duration of the ambient track crossfade when zone, time-of-day, or
     * weather triggers an ambient layer switch. Longer than music crossfade
     * (1.5s vs 1.2s) because ambient sounds are lower-frequency and benefit
     * from a slower blend.
     */
    constexpr float AmbientCrossfadeSeconds = 1.5f;

    /**
     * How quickly ambient audio fades out when combat begins.
     * Shorter than normal crossfade — combat music starts simultaneously
     * and ambient should yield quickly to avoid muddiness.
     */
    constexpr float AmbientCombatFadeOutSeconds = 0.5f;

    /**
     * How quickly ambient audio fades back in after combat ends.
     * Slightly longer than fade-out — the return to calm should feel gradual.
     */
    constexpr float AmbientCombatFadeInSeconds = 1.2f;

    /**
     * Blend time when switching between weather ambient layers.
     * Weather changes feel more natural with a slower transition than
     * zone-to-zone crossfades.
     */
    constexpr float AmbientWeatherTransitionSeconds = 2.0f;

    /**
     * Default master volume for all ambient audio.
     * Slightly below 1.0 so ambient never competes with dialogue or music.
     * Adjustable at runtime via VAmbientAudioManager::SetAmbientVolume().
     */
    constexpr float AmbientVolumeDefault = 0.7f;

    // =========================================================
    // UI & EQUIPMENT — Crafting & Enhancement (Phase 77)
    // =========================================================

    /**
     * Z-order for VCraftingWidget — the full crafting + enhancement screen.
     * Sits above the shop widget (50) and equipment widget (50, same tier — crafting
     * replaces shop visually) but below the character page (60) so character
     * info can overlay if needed.
     */
    constexpr int32 CraftingWidgetZOrder = 55;

    /**
     * Maximum number of times any single piece of equipment can be enhanced.
     * After reaching level 5 the TryEnhance path returns AlreadyMaxLevel.
     * GDD § 5.3 — Enhancement cap is 5 for all equipment tiers.
     */
    constexpr int32 EnhancementMaxLevel = 5;

    /**
     * Base material cost for a Level 0 → Level 1 enhancement.
     * Total cost = EnhancementMaterialCostBase + (CurrentLevel * EnhancementMaterialCostPerLevel).
     */
    constexpr int32 EnhancementMaterialCostBase = 3;

    /**
     * Extra materials required per existing enhancement level.
     * Lv0→1 costs 3, Lv1→2 costs 5, Lv2→3 costs 7, etc.
     */
    constexpr int32 EnhancementMaterialCostPerLevel = 2;

    /**
     * Base gold fee for a Level 0 → Level 1 enhancement.
     * Total fee = EnhancementGoldFeeBase + (CurrentLevel * EnhancementGoldFeePerLevel).
     */
    constexpr int32 EnhancementGoldFeeBase = 50;

    /**
     * Extra gold required per existing enhancement level.
     * Lv0→1 costs 50g, Lv1→2 costs 125g, Lv2→3 costs 200g, etc.
     */
    constexpr int32 EnhancementGoldFeePerLevel = 75;

    /**
     * Flat ATK added per weapon enhancement level.
     * At max level (5) a weapon gains +15 ATK above its base DataAsset value.
     */
    constexpr float EnhancementWeaponATKPerLevel = 3.0f;

    /**
     * Flat DEF added per armor enhancement level.
     * At max level (5) armor gains +10 DEF above its base DataAsset value.
     */
    constexpr float EnhancementArmorDEFPerLevel = 2.0f;

    /**
     * Flat RES added per armor enhancement level.
     * At max level (5) armor gains +7.5 RES above its base DataAsset value.
     */
    constexpr float EnhancementArmorRESPerLevel = 1.5f;

    // =========================================================
    // PHASE 78 — COMPANION RELATIONSHIPS & PARTY REACTIONS
    // =========================================================

    /**
     * Minimum relationship value for a companion pair to be considered Cordial.
     * Starts at 0 (Distant). Range: [RelationshipValueMin, RelationshipValueMax].
     */
    constexpr int32 RelationshipValueCordialThreshold = 20;

    /**
     * Minimum relationship value for a companion pair to be considered Close.
     * Cordial -> Close requires meaningful shared experience across multiple events.
     */
    constexpr int32 RelationshipValueCloseThreshold = 50;

    /**
     * Minimum relationship value for a companion pair to be considered Bonded.
     * The highest tier - requires long-term positive history and no major conflicts.
     */
    constexpr int32 RelationshipValueBondedThreshold = 80;

    /**
     * Hard ceiling on any single directional relationship value (A->B or B->A).
     * Values above this are clamped by VCompanionRelationshipManager::ClampValue().
     */
    constexpr int32 RelationshipValueMax = 100;

    /**
     * Hard floor on any directional relationship value.
     * Negative values represent tension or animosity between two companions.
     */
    constexpr int32 RelationshipValueMin = -50;

    /**
     * Minimum seconds between any two party reaction lines, regardless of trigger source.
     * Prevents rapid-fire reactions during burst phases or multi-kill turns.
     */
    constexpr float PartyReactionGlobalCooldownSeconds = 20.0f;

    /**
     * Minimum seconds before the same companion can fire another reaction line.
     * Stacks on top of the global cooldown to prevent one companion dominating reactions.
     */
    constexpr float PartyReactionPerCompanionCooldownSeconds = 45.0f;

    /**
     * Minimum seconds between any two world observation lines.
     * Longer than reaction cooldown because observations comment on ambient state, not events.
     */
    constexpr float ObservationGlobalCooldownSeconds = 60.0f;

    /**
     * Maximum number of observation lines that can be queued while one is playing.
     * Matches BanterQueueMaxDepth to keep audio pipelines consistent.
     */
    constexpr int32 ObservationQueueMaxDepth = 2;

    // ─────────────────────────────────────────────────────────────────────
    // UNDERWATER MOVEMENT & TIDESTONE SYSTEM (Phase 79)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Movement speed multiplier applied to MaxWalkSpeed when the character enters
     * an underwater zone with a Tidestone Amulet (or forced-eligible companion).
     * 0.80 = 80% of standard walk speed.
     */
    constexpr float UnderwaterMovementSpeedMultiplier = 0.80f;

    /**
     * Movement speed multiplier for characters with the Tidesoul secondary racial passive.
     * 1.00 = no movement penalty; Tidesoul protagonists swim at full walk speed.
     */
    constexpr float UnderwaterMovementSpeedTidesoul = 1.00f;

    /**
     * Movement speed multiplier for characters with full Maren primary race.
     * 1.10 = 110% movement speed — Maren are at home in the water.
     */
    constexpr float UnderwaterMovementSpeedMaren = 1.10f;

    /**
     * Additive combat damage modifier for Fire-element attacks in underwater zones.
     * Applied to BaseDamage × ElementMultiplier before final calculation.
     * -0.40 = Fire deals 40% less damage underwater.
     */
    constexpr float UnderwaterFireDamageModifier = -0.40f;

    /**
     * Additive combat damage modifier for Water-element attacks in underwater zones.
     * +0.30 = Water deals 30% more damage underwater.
     */
    constexpr float UnderwaterWaterDamageModifier = 0.30f;

    /**
     * Additive combat damage modifier for Ice-element attacks in underwater zones.
     * -0.20 = Ice deals 20% less damage underwater (cold already exists; less contrast).
     */
    constexpr float UnderwaterIceDamageModifier = -0.20f;

    /**
     * Additive combat damage modifier for Air-element attacks in underwater zones.
     * +0.20 = Air deals 20% more damage underwater (pressure differentials).
     */
    constexpr float UnderwaterAirDamageModifier = 0.20f;

    /**
     * Seriva Thal's Fluid Body stat bonus when underwater (all stats +15%).
     * C++ uses this only for the movement-speed no-penalty check identification.
     * The actual stat bonus is applied via Blueprint + VBuffStackManager.
     */
    constexpr float UnderwaterSerivaBonusStatMultiplier = 0.15f;

    // ─────────────────────────────────────────────────────────────────────
    // GUIDED TRAVERSAL SYSTEM (Phase 80)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Base movement speed multiplier while traversing a guided path (1.0 = normal).
     * VTraversalManager applies this when StartTraversal() begins. The spline drives
     * position directly; this constant controls animation blend speed, not physics.
     */
    constexpr float TraversalSpeedMultiplierBase = 1.0f;

    /**
     * Galeborn secondary passive wind-traversal bonus applied on WindCurrent and
     * RopeBridge path types. Effective traversal speed = Base * GalbornWindBonus.
     * Mirrors the Tidesoul pattern in VUnderwaterMovementComponent.
     */
    constexpr float TraversalGalbornWindBonus = 1.3f;

    /**
     * Duration multiplier for mine-lift ASCENT. Value < 1.0 means ascending takes
     * longer: actual_duration = TraversalDuration / TraversalLiftAscendMultiplier.
     * At 0.5f the lift takes 2x the base duration going up, reflecting physical load.
     */
    constexpr float TraversalLiftAscendMultiplier = 0.5f;

    /**
     * Duration multiplier for mine-lift DESCENT. Value 1.0 = base duration unchanged.
     * Kept as a named constant so designers can tune descent speed independently.
     */
    constexpr float TraversalLiftDescendMultiplier = 1.0f;

    /**
     * Sphere radius (cm) around a VTraversalTriggerActor within which the interaction
     * prompt becomes visible. Matched to standard VInteractionComponent radius.
     */
    constexpr float TraversalTriggerPromptRadius = 200.0f;


    // ─────────────────────────────────────────────────────────────────────────────
    // DAY/NIGHT VISUAL DRIVER (Phase 81)
    // ─────────────────────────────────────────────────────────────────────────────

    /**
     * Normalized time-of-day value representing midnight (0.0 per VTimeSubsystem convention).
     * Sun angle passes through midnight at this value; directional light faces downward.
     */
    constexpr float DayNightSunAngleMidnight = 0.0f;

    /**
     * Normalized time-of-day value representing solar noon. Sun at maximum elevation.
     * VTimeSubsystem: 0.5 = 12:00 in-game.
     */
    constexpr float DayNightSunAngleNoon = 0.5f;

    /**
     * Minimum ambient scene light intensity at Night timezone.
     * Prevents total blackout — ensures the player can still see.
     */
    constexpr float DayNightAmbientIntensityNight = 0.1f;

    /**
     * Maximum ambient scene light intensity at solar noon (Day timezone).
     * Blueprint multiplies directional light intensity by this value.
     */
    constexpr float DayNightAmbientIntensityNoon = 1.0f;

    /**
     * Maximum Nullrift desaturation applied to sky colors.
     * At zone NullriftLevel == 1.0, sky desaturates fully to grey.
     * Blueprint uses GetDesaturateMultiplier() on a post-process volume.
     */
    constexpr float DayNightNullriftDesaturateMax = 1.0f;


    // ─────────────────────────────────────────────────────────────────────────────
    // GOLD SINK SYSTEM (Phase 81)
    // ─────────────────────────────────────────────────────────────────────────────

    /** Gold cost to restore one Seraphveil ley beacon via VGoldSinkSystem. */
    constexpr int32 GoldSinkLeyBeaconCost = 500;

    /** Unveiled Marks awarded per ley beacon restoration. */
    constexpr int32 GoldSinkLeyBeaconUMReward = 50;

    /** Number of Seraphveil ley beacons available for gold-sink restoration. */
    constexpr int32 GoldSinkLeyBeaconCount = 7;

    /** Small temple donation tier (gold). Grants +1 city standing. */
    constexpr int32 GoldSinkTempleSmall = 100;

    /** Medium temple donation tier (gold). Grants +2 city standing + 10 Unveiled Marks. */
    constexpr int32 GoldSinkTempleMedium = 500;

    /** Large temple donation tier (gold). Grants +3 city standing + codex flag. */
    constexpr int32 GoldSinkTempleLarge = 1000;

    /** Unveiled Marks reward for medium temple donation. */
    constexpr int32 GoldSinkTempleMediumUM = 10;

    /** City standing change for small temple donation (+1). */
    constexpr int32 GoldSinkTempleSmallStanding = 1;

    /** City standing change for medium temple donation (+2). */
    constexpr int32 GoldSinkTempleMediumStanding = 2;

    /** City standing change for large temple donation (+3). */
    constexpr int32 GoldSinkTempleLargeStanding = 3;

    /** Cost per Fae Grove section restoration (Lumaveth zone only). 5 sections total. */
    constexpr int32 GoldSinkFaeGroveSectionCost = 200;

    /** Number of Fae Grove sections needed to fully restore the grove. */
    constexpr int32 GoldSinkFaeGroveSectionCount = 5;

    /** Approval bonus added to Sylara when all 5 Fae Grove sections are restored. */
    constexpr int32 GoldSinkFaeGroveFullRestoreApproval = 10;

    /** Gold cost of a Zone Enemy Report intelligence purchase (Maren Court). */
    constexpr int32 GoldSinkIntelZoneReport = 200;

    /** Gold cost of an Archon Intelligence report (Maren Court). */
    constexpr int32 GoldSinkIntelArchon = 500;

    /** Gold cost of a Political Dossier revealing Veilbound agents (Maren Court). */
    constexpr int32 GoldSinkIntelDossier = 800;


    // ─────────────────────────────────────────────────────────────────────────────
    // LORE ITEM READER WIDGET (Phase 81)
    // ─────────────────────────────────────────────────────────────────────────────

    /**
     * Z-order for the lore reader widget.
     * Above inventory (50) and crafting (55), below character page (60).
     */
    constexpr int32 LoreItemReaderWidgetZOrder = 58;

    /**
     * Auto-dismiss time in seconds when the reader is open and the player does
     * not interact (navigate pages or press dismiss). 0.0 = no auto-dismiss.
     * Blueprint resets this timer whenever the player navigates a page.
     */
    constexpr float LoreItemReaderAutoDismissSeconds = 5.0f;

    /**
     * Minimum allowed auto-advance delay in seconds (clamps SetAutoAdvance input).
     * Below this threshold a page advance would feel like a flash cut.
     */
    constexpr float LoreReaderAutoAdvanceMinSeconds = 1.0f;

    /**
     * Maximum allowed auto-advance delay in seconds (clamps SetAutoAdvance input).
     * Above this threshold the reader feels unresponsive.
     */
    constexpr float LoreReaderAutoAdvanceMaxSeconds = 30.0f;


    // ─────────────────────────────────────────────────────────────────────────────
    // DYNAMIC DIFFICULTY ADJUSTER (Phase 81)
    // ─────────────────────────────────────────────────────────────────────────────

    /**
     * Number of consecutive deaths in the same encounter that triggers
     * the first DDA tier reduction (5% HP/ATK reduction). WovenPath only.
     */
    constexpr int32 DDADeathThreshold1 = 3;

    /**
     * Number of deaths that triggers the second DDA tier reduction (10% total).
     * WovenPath only.
     */
    constexpr int32 DDADeathThreshold2 = 5;

    /**
     * Number of deaths that triggers the third (maximum) DDA tier reduction.
     * At this threshold and beyond: 15% HP/ATK reduction (floor). WovenPath only.
     */
    constexpr int32 DDADeathThreshold3 = 8;

    /**
     * Enemy HP/ATK multiplier at DDA tier 1 (0.95 = −5% from base).
     * Applied to spawned enemies when death count reaches DDADeathThreshold1.
     */
    constexpr float DDAModifierTier1 = 0.95f;

    /**
     * Enemy HP/ATK multiplier at DDA tier 2 (0.90 = −10% from base).
     * Applied when death count reaches DDADeathThreshold2.
     */
    constexpr float DDAModifierTier2 = 0.90f;

    /**
     * Enemy HP/ATK multiplier at DDA tier 3 (floor, 0.85 = −15% from base).
     * Applied at DDADeathThreshold3 and all subsequent deaths. Never goes lower.
     */
    constexpr float DDAModifierTier3 = 0.85f;

    // ─── Phase 82 — Combat Systems Completion ────────────────────────────────

    /** HP% at which an F-tier enemy considers fleeing (lowest-tier, most skittish). */
    constexpr float FleeThresholdF            = 0.25f;
    /** HP% at which an E-tier enemy considers fleeing. */
    constexpr float FleeThresholdE            = 0.15f;
    /** HP% at which a D-tier enemy considers fleeing. */
    constexpr float FleeThresholdD            = 0.10f;
    /** Base flee success chance before SPD differential is applied. */
    constexpr float FleeBaseChance            = 0.60f;
    /** Gold loot multiplier when an enemy successfully flees (partial reward). */
    constexpr float FleeSuccessLootMultiplier = 0.50f;
    /** XP multiplier when an enemy successfully flees (partial reward). */
    constexpr float FleeSuccessXPMultiplier   = 0.25f;
    /** Divisor used to normalize SPD differential into a flee chance modifier. */
    constexpr float FleeSPDNormalizationDiv   = 100.0f;

    /** HP percent restored when a downed companion is revived by the protagonist. */
    constexpr float DownedReviveHPPercent     = 0.20f;
    /** HP percent restored when a downed companion is revived by another companion. */
    constexpr float DownedCompanionReviveHP   = 0.25f;

    /** Maximum entries visible at once in the scrollable combat log widget. */
    constexpr int32 CombatLogMaxVisibleEntries = 8;
    /** Total entries kept in the combat log ring buffer before oldest are dropped. */
    constexpr int32 CombatLogMaxStoredEntries  = 200;
    /** Z-order for the combat log widget (above hotbar=30, below quest tracker=35). */
    constexpr int32 CombatLogWidgetZOrder      = 32;

    /** Chance to Stun when a character steps on a LeyWeb hazard tile. */
    constexpr float HazardLeyWebStunChance     = 0.30f;
    /** Chance to add a NullriftStack when stepping on a NullriftPatch tile. */
    constexpr float HazardNullPatchStackChance = 0.50f;
    /** Additive damage bonus (as a multiplier delta) inside a ResonanceChamber. */
    constexpr float HazardResonanceDamageBonus = 0.25f;
    /** Turn duration for the Burn applied by FireTerrain hazards. */
    constexpr int32 HazardBurnDurationTurns    = 3;
    /** Turn duration for the Slow applied by IceTerrain hazards. */
    constexpr int32 HazardSlowDurationTurns    = 2;
    /** Turn duration for the Stun applied by LeyWeb hazards on a successful proc. */
    constexpr int32 HazardStunDurationTurns    = 1;

    // ─────────────────────────────────────────────────────────────────────────

    // =========================================================
    // Phase 83 — Companion Exploration Abilities & World State
    // =========================================================

    // -- Companion ability detection ranges (in cm; 1 unit = 1 cm) --

    /** Detection range for Cassin's Veilbound presence sense (normal). */
    constexpr float CassinVeilboundDetectionRange     = 2000.0f;
    /** Detection range for Cassin's Veilbound sense at Bond approval tier. */
    constexpr float CassinVeilboundDetectionRangeBond = 3500.0f;

    /** Detection range for Keth's hidden encounter reveal (normal). */
    constexpr float KethHiddenEncounterRange          = 3000.0f;
    /** Detection range for Keth's hidden encounter reveal at Bond tier. */
    constexpr float KethHiddenEncounterRangeBond      = 5000.0f;

    /** Detection range for Talvara's sanctum detection ability. */
    constexpr float TalvaraSanctumDetectionRange      = 4000.0f;

    // -- Elemental terrain modifiers --

    /** Chance (0–1) for FireZone terrain to apply Burn at turn start. */
    constexpr float TerrainFireBurnChance             = 0.15f;
    /** Turns between NullZone terrain NullriftStack applications (every N turns). */
    constexpr int32 TerrainNullZoneStackIntervalTurns = 3;
    /** Extra AP/movement cost when moving through IceZone terrain. */
    constexpr int32 TerrainIceZoneExtraMovementCost   = 1;

    // -- Examine system --

    /** Seconds before an examine popup auto-dismisses (single-page entries). */
    constexpr float ExamineAutoDismissSeconds         = 5.0f;

    // -- Companion ability cooldowns --

    /** Default cooldown in seconds for exploration abilities with no per-asset override. */
    constexpr float CompanionAbilityDefaultCooldownSeconds = 30.0f;
    /** Global cooldown shared across all companion abilities after any fires. */
    constexpr float CompanionAbilityGlobalCooldownSeconds  = 10.0f;

    // ── Phase 84 ──────────────────────────────────────────────────────────────

    // -- Stack limits --

    /** Maximum stack size for consumable items (potions, tonics, etc.). */
    constexpr int32 StackLimitConsumable            = 99;
    /** Maximum stack size for crafting materials. */
    constexpr int32 StackLimitCraftingMaterial       = 99;
    /** Key items never stack; exactly one may be held. */
    constexpr int32 StackLimitKeyItem                = 1;
    /** Equipment pieces are unique; only one per slot type may be stacked. */
    constexpr int32 StackLimitEquipment              = 1;
    /** Null Anchor Fragments drop in limited quantities and cap at 9. */
    constexpr int32 StackLimitNullAnchorFragment     = 9;
    /** Resonance Discs — one per kingdom + 3 bonus = 12 max. */
    constexpr int32 StackLimitResonanceDisc          = 12;
    /** Memory Stones — one per zone (31 collectible zones). */
    constexpr int32 StackLimitMemoryStone            = 31;

    // -- Buyback --

    /** Maximum number of entries retained in the per-shop buyback list (FIFO). */
    constexpr int32 BuybackListMaxSize               = 10;

    // -- Quest journal widget Z-order --

    /** Z-order for VQuestJournalWidget — same tier as character page (60). */
    constexpr int32 QuestJournalWidgetZOrder          = 60;

    // -- Narrative choices log --

    /** Maximum number of narrative decision entries shown in the choices log. */
    constexpr int32 NarrativeLogMaxEntries            = 6;
    /** Z-order for VNarrativeChoicesLogWidget — same tier as pause-menu overlays. */
    constexpr int32 NarrativeLogWidgetZOrder          = 60;

    // -- Companion quick status --

    /** Z-order for VCompanionQuickStatusWidget — just above the hotbar (30). */
    constexpr int32 CompanionQuickStatusWidgetZOrder  = 33;

    // -- Loot comparison --

    /** Seconds of hover delay before the loot comparison panel appears. */
    constexpr float LootComparisonHoverDelaySeconds   = 0.3f;
    /** Z-order for VLootComparisonWidget — above inventory/equipment (50). */
    constexpr int32 LootComparisonWidgetZOrder         = 52;

    // -- Guild quest timer --

    /** Z-order for VGuildQuestTimerWidget — inside the quest journal layer. */
    constexpr int32 GuildQuestTimerWidgetZOrder        = 60;
    /** Seconds remaining at which the timer bar turns yellow (caution state). */
    constexpr float GuildQuestTimerWarnSeconds         = 300.0f;   // 5 minutes
    /** Seconds remaining at which the timer bar turns red (critical state). */
    constexpr float GuildQuestTimerCriticalSeconds     = 60.0f;    // 1 minute
    /** How often (in real seconds) the timer widget checks for quest expiry. */
    constexpr float QuestExpiryCheckIntervalSeconds    = 360.0f;   // 6 minutes

    // ── Phase 85 — Follow Formation, Loot Despawn, Puzzle Hints, UI ──────────

    // Formation offsets (all in cm — 1 unit = 100 cm per UE5 convention)

    /** Slot 0 (first companion) offset behind protagonist in Loose formation. */
    static constexpr float FollowFormationLooseSlot0Behind  = 150.0f; // 1.5 units
    /** Slot 0 lateral offset right in Loose formation. */
    static constexpr float FollowFormationLooseSlot0Right   = 100.0f; // 1 unit right
    /** Slot 1 (second companion) offset behind protagonist in Loose formation. */
    static constexpr float FollowFormationLooseSlot1Behind  = 150.0f; // 1.5 units
    /** Slot 1 lateral offset left in Loose formation. */
    static constexpr float FollowFormationLooseSlot1Left    = 100.0f; // 1 unit left
    /** Slot 0 directly behind offset in Single File formation. */
    static constexpr float FollowFormationSingleSlot0Behind = 150.0f; // 1.5 units
    /** Slot 1 directly behind offset in Single File formation. */
    static constexpr float FollowFormationSingleSlot1Behind = 300.0f; // 3.0 units
    /** Seconds the protagonist must be moving before companions start following. */
    static constexpr float FollowFormationFollowLagSeconds  = 0.3f;
    /** Seconds of NavMesh failure before emergency teleport to formation target. */
    static constexpr float FollowFormationTeleportSeconds   = 3.0f;
    /** Corridor width (cm) below which SingleFile formation is auto-selected. */
    static constexpr float FollowFormationNavNarrowThreshold = 250.0f;
    /** Arrival tolerance (cm) — matches VNPCNavigationComponent ArrivalTolerance. */
    static constexpr float FollowFormationArrivalTolerance  = 60.0f;

    // -- Loot despawn ─────────────────────────────────────────────────────────

    /** Seconds before a standard loot orb despawns (5 minutes). */
    static constexpr float LootDespawnTimeDefault   = 300.0f;
    /** Seconds before a gold-only orb despawns (1 minute). */
    static constexpr float LootDespawnTimeGold      = 60.0f;
    /** Brief fade-out window (seconds) before pool return on despawn. */
    static constexpr float LootDespawnFadeSeconds   = 0.5f;

    // -- Puzzle hints (all in seconds) ────────────────────────────────────────

    /** How often the puzzle hint tick fires to check elapsed time. */
    static constexpr float PuzzleHintTickInterval   = 30.0f;
    /** Woven Path (Easy) — hint level 1 fires after 3 minutes. */
    static constexpr float PuzzleHintWoven_L1       = 180.0f;
    /** Woven Path (Easy) — hint level 2 fires after 7 minutes. */
    static constexpr float PuzzleHintWoven_L2       = 420.0f;
    /** Woven Path (Easy) — hint level 3 fires after 12 minutes. */
    static constexpr float PuzzleHintWoven_L3       = 720.0f;
    /** Unveiled (Normal) — hint level 1 fires after 5 minutes. */
    static constexpr float PuzzleHintUnveiled_L1    = 300.0f;
    /** Unveiled (Normal) — hint level 2 fires after 10 minutes. */
    static constexpr float PuzzleHintUnveiled_L2    = 600.0f;
    /** Unveiled (Normal) — hint level 3 fires after 15 minutes. */
    static constexpr float PuzzleHintUnveiled_L3    = 900.0f;

    // -- Widget Z-orders ──────────────────────────────────────────────────────

    /** Z-order for VCutsceneGalleryWidget — pause menu Extras tier. */
    static constexpr int32 CutsceneGalleryWidgetZOrder = 60;
    /** Z-order for VSoundTestWidget — pause menu Extras tier. */
    static constexpr int32 SoundTestWidgetZOrder       = 60;
    /** Z-order for VPostGameStatsWidget — pause menu Extras tier. */
    static constexpr int32 PostGameStatsWidgetZOrder   = 60;
    /** Z-order for VColorblindTestWidget — above settings background. */
    static constexpr int32 ColorblindTestWidgetZOrder  = 70;

    // ─────────────────────────────────────────────────────────────────────────

    // ── Phase 89A — Ambient Dialogue Bank ────────────────────────────────────

    /**
     * Fallback cooldown (seconds) before a given ambient line can repeat on the
     * same NPC instance. Overridden per-bank by UVAmbientDialogueBank::CooldownSeconds
     * if that value is greater than zero. Using game time (World::GetTimeSeconds)
     * so the cooldown pauses when the game is paused.
     */
    static constexpr float AmbientLineDefaultCooldownSeconds = 60.0f;

    // ─────────────────────────────────────────────────────────────────────────

    // ── Phase 89B — Boss Dialogue ─────────────────────────────────────────────

    /**
     * How long (seconds) a boss subtitle caption stays on screen after the
     * OnBossDialogueLine delegate fires. Blueprint uses this value when setting
     * the VSubtitleWidget dismiss timer. Not a hard-coded pause — just a
     * recommended hold so voice and text timing align.
     */
    static constexpr float BossDialogueSubtitleHoldSeconds = 3.5f;

    // ─────────────────────────────────────────────────────────────────────────

    // ── Phase 86 — VBattleManager (ATB Combat Orchestrator) ──────────────────

    /**
     * Maximum number of combatants in a single encounter (3 party + 13 enemies).
     * TurnQueue is pre-reserved to this size at battle start so no reallocation
     * occurs mid-combat.
     */
    static constexpr int32 BattleManagerMaxCombatants = 16;

    /**
     * Seconds the battle manager waits after a skill resolves before checking
     * for chain reactions. Gives VFX and damage numbers time to appear on screen
     * before the chain banner fires.
     */
    static constexpr float BattleManagerChainCheckDelay = 0.15f;

    /**
     * Seconds between end-of-turn (OnTurnEnded fires) and the status-effect tick.
     * Keeps the DoT/buff countdown visually distinct from the action resolution.
     */
    static constexpr float BattleManagerStatusTickDelay = 0.10f;

    /**
     * Actor tag string used to identify enemy combatants in the world.
     * All spawned enemy actors must have this tag set at spawn time.
     * Centralised here to avoid 9+ scattered FName("CombatEnemy") literals.
     */
    inline const FName CombatEnemyTag = TEXT("CombatEnemy");

    // ── Phase 95 — VBattleManager Downed Window + Inn Rest Scaling ───────────

    /**
     * Maximum turns a companion can remain in the Downed state before they
     * transition to permanently Dead. GDD § 3.4 — Downed State Window.
     */
    static constexpr int32 MaxDownedTurns = 3;

    // ─────────────────────────────────────────────────────────────────────────

    // ── Phase 101 — Enchantment Slot System & Bond Recipe Auto-Learn ──────────

    /**
     * Maximum enchantment slots a weapon or armor DataAsset may declare.
     * Clamped in VEnchantmentSystem::CanApplyEnchantment() so no single item can
     * have more than this many enchantments regardless of the DataAsset value.
     */
    static constexpr int32 EnchantmentMaxSlotsHardCap = 3;

    /**
     * Viewport Z-order for WBP_EnchantmentPanel when added to the player viewport
     * at an Enchanting station. Below pause menu (40+) and above main HUD (15).
     */
    static constexpr int32 EnchantmentWidgetZOrder = 35;

    /**
     * Gold cost multiplier applied to UVEnchantmentData::GoldCost when the
     * Enchanting discipline is below RequiredEnchantingLevel (emergency crafting
     * fee at a hired enchanter NPC — costs 2× the normal fee).
     * Not used if the player's discipline level meets the requirement.
     */
    static constexpr float EnchantmentHiredEnchaterCostMultiplier = 2.0f;

    // ─────────────────────────────────────────────────────────────────────────

    // ── Phase 100 — Enemy + Boss HP Bar Widgets ───────────────────────────────

    /**
     * Height above the enemy actor's root component (world units) where the
     * UWidgetComponent is positioned. Positive Z = above root.
     * Adjust per-enemy in the HPBarWidgetComponent's RelativeLocation if needed.
     */
    static constexpr float EnemyHPBarWorldOffsetZ = 120.0f;

    /**
     * Pixel width of the UWidgetComponent draw area for WBP_EnemyHPBar.
     * Matches the Canvas Panel root width set in the Widget Blueprint.
     * At 1x DPI; UMG scales automatically on higher-DPI displays.
     */
    static constexpr float EnemyHPBarDrawWidth = 180.0f;

    /**
     * Pixel height of the UWidgetComponent draw area for WBP_EnemyHPBar.
     * Kept small — the bar is a quick combat read, not a full info panel.
     */
    static constexpr float EnemyHPBarDrawHeight = 36.0f;

    /**
     * Viewport Z-order for WBP_BossHPBar when added to the player viewport.
     * Above base combat HUD elements (15), below skill preview (31) and menus (40+).
     */
    static constexpr int32 BossHPBarWidgetZOrder = 16;

    // ─────────────────────────────────────────────────────────────────────────

    // ── Phase 103 — Hit Feedback & Damage Numbers ─────────────────────────────

    /**
     * How often the hit flash timer ticks (seconds).
     * 0.033 s ≈ 30 Hz — sufficient for a smooth linear intensity lerp.
     * All flash durations below should be multiples of this value for clean endings.
     */
    static constexpr float HitFlashTickInterval = 0.033f;

    /**
     * Hit flash durations (seconds) per hit type.
     * Longer = more dramatic.  Matches VHitFeedbackComponent::GetFlashDurationForType().
     */
    static constexpr float HitFlashDurationNormal      = 0.10f;  // quick, clean
    static constexpr float HitFlashDurationResisted    = 0.08f;  // very brief — de-emphasise
    static constexpr float HitFlashDurationWeakness    = 0.18f;  // clearly visible
    static constexpr float HitFlashDurationCritical    = 0.18f;  // clearly visible
    static constexpr float HitFlashDurationWeaknessCrit = 0.26f; // impactful
    static constexpr float HitFlashDurationStagger     = 0.35f;  // long — dramatic moment

    /**
     * Viewport Z-order for the WBP_DamageNumber widget instances.
     * Above combat HUD elements (15) and boss HP bar (16), below skill preview (31).
     */
    static constexpr int32 DamageNumberWidgetZOrder = 20;

    // ─────────────────────────────────────────────────────────────────────────

    // ── Phase 104 — Weather Combat Modifiers ──────────────────────────────────

    /**
     * Damage multiplier applied to Water attacks during Rain weather.
     * +10% matches GDD § 3.1 weather table.
     */
    static constexpr float WeatherRainWaterBonus = 1.10f;

    /**
     * Damage multiplier applied to Fire attacks during Rain or Storm weather.
     * -10% — rain suppresses fire-based attacks.
     */
    static constexpr float WeatherRainFirePenalty = 0.90f;

    /**
     * Damage multiplier applied to Air attacks during Storm weather.
     * +10% — electric storms amplify wind/lightning magic.
     */
    static constexpr float WeatherStormAirBonus = 1.10f;

    /**
     * Damage multiplier applied to Ice attacks during Snow or Blizzard weather.
     * +10% — cold air amplifies frost-based attacks.
     */
    static constexpr float WeatherSnowIceBonus = 1.10f;

    /**
     * Damage multiplier applied to Earth attacks during Sandstorm weather.
     * +10% — airborne grit amplifies earth/sand magic.
     */
    static constexpr float WeatherSandstormEarthBonus = 1.10f;

    // ── Phase 106 — Combat Speed Toggle ──────────────────────────────────────

    /**
     * The three valid combat speed multiplier values the player can cycle through.
     * VGameSpeedManager::SetSpeedMultiplier(Combat, ...) accepts these values.
     * Values are: Normal (1×), Fast (2×), Turbo (3×).
     * VCombatSpeedWidget::CycleSpeed() advances through this array and wraps.
     */
    static constexpr float CombatSpeedSteps[3] = { 1.0f, 2.0f, 3.0f };

    /**
     * Number of entries in CombatSpeedSteps — avoids hard-coding 3 at call sites.
     */
    static constexpr int32 CombatSpeedStepCount = 3;

    /**
     * Z-order for the combat speed toggle widget on the battle HUD.
     * Sits above the main combat HUD (15) and enemy HP bars (16),
     * but below the skill preview panel (31).
     */
    static constexpr int32 CombatSpeedWidgetZOrder = 18;

    // ── Phase 107 — Quest Waypoint System ────────────────────────────────────

    /**
     * Default proximity radius (in cm) for AVQuestWaypointActor.
     * When the protagonist enters this radius, the "you're here" pulse fires.
     * 800 cm = 8 meters — close enough to feel intentional without being
     * so small the player walks past it. Designers can override per-actor.
     */
    static constexpr float WaypointProximityRadius = 800.0f;

    /**
     * How often (in seconds) the compass arrow angle recalculates.
     * 0.1 s = 10 Hz — responsive without running every frame.
     * The widget uses a repeating FTimerHandle at this interval.
     */
    static constexpr float WaypointArrowUpdateInterval = 0.1f;

    /**
     * Z-order for WBP_QuestWaypointCompass on the game HUD.
     * Sits above the main HUD (15) and enemy bars (16),
     * below the skill preview panel (31) and enchantment widget (35).
     */
    static constexpr int32 WaypointCompassWidgetZOrder = 19;

    // ── Phase 108 — Camp Rest System ─────────────────────────────────────────

    /**
     * Probability (0–1) of a dawn encounter after camp rest on Normal/Easy.
     * After resting, a random roll determines whether enemies ambush at dawn.
     * 0.20 = 20% chance — present but not punishing on Normal difficulty.
     */
    static constexpr float CampRestDawnEncounterChanceNormal = 0.20f;

    /**
     * Probability (0–1) of a dawn encounter after camp rest on Nullborn (Hard).
     * Rises to 35% — the wilderness is more hostile on Nullborn.
     * Read at dawn-roll time, not at rest start, so difficulty changes mid-rest
     * will apply correctly (consistent with the "live-read difficulty" rule).
     */
    static constexpr float CampRestDawnEncounterChanceNullborn = 0.35f;

    /**
     * Minimum gold reward found at the camp site when a dawn encounter fires.
     * Represents looted supplies from the ambushers. Range applied uniformly.
     */
    static constexpr int32 CampRestDawnGoldMin = 12;

    /**
     * Maximum gold reward found at the camp site when a dawn encounter fires.
     * Capped modestly — the ambush is a threat, not a farming opportunity.
     */
    static constexpr int32 CampRestDawnGoldMax = 40;

    /**
     * Z-order for the camp rest confirmation widget on the pause/world HUD.
     * Sits above zone tooltip (14) and main HUD (15), below boss bars (16).
     * Shown as a modal overlay — nothing beneath should be interactive.
     */
    static constexpr int32 CampRestWidgetZOrder = 45;


    // =========================================================
    // COMBAT — Stagger Celebration (Phase 109)
    // =========================================================

    /**
     * How long the stagger celebration window stays open in seconds.
     *
     * During this window VGameSpeedManager is locked to 1× so the VFX plays
     * at real-time even when the player has set 2× or 3× combat speed.
     * Blueprint VFX timelines (radial blur fade, particle burst) must finish
     * within this duration.
     *
     * 0.6s: just long enough for the flash-and-settle to read clearly.
     */
    static constexpr float StaggerCelebrationDurationSeconds = 0.6f;

    /**
     * Peak radial-blur intensity to hand to the Material Parameter Collection
     * when a stagger fires. Blueprint applies this to MPC_CombatPostProcess's
     * "RadialBlurIntensity" parameter at the moment of celebration.
     *
     * 0 = no blur. 1 = maximum distortion. 0.35 is perceptible but not nauseating.
     */
    static constexpr float StaggerRadialBlurPeak = 0.35f;

    /**
     * Camera shake scale multiplier for a standard stagger (1–2 shields).
     * Applied to whatever camera shake Blueprint triggers via PlayWorldCameraShake.
     */
    static constexpr float StaggerCameraShakeScaleSmall = 0.6f;

    /**
     * Camera shake scale multiplier for a big stagger (3–5 shields or a boss).
     * The extra scale makes high-shield-count breaks feel more impactful.
     */
    static constexpr float StaggerCameraShakeScaleLarge = 1.2f;

    /**
     * Shield count threshold above which we use the "large" camera shake scale.
     * ≥ 3 shields = large shake. 1–2 shields = small shake.
     */
    static constexpr int32 StaggerLargeShakeThreshold = 3;

    // =========================================================
    // SHOP — Rotating Stock (Phase 110)
    // =========================================================

    /**
     * How many items from the RotatingStockIDs pool are shown to the player
     * at one time. RefreshStock() shuffles the pool and takes the first
     * ShopRotatingStockDisplayCount entries into ActiveRotatingStock.
     *
     * 6 gives a good variety without overwhelming the shop UI.
     * Fettlewick's traveling shop uses the same constant for parity.
     */
    static constexpr int32 ShopRotatingStockDisplayCount = 6;

    // ─────────────────────────────────────────────────────────────────────────

} // namespace ValdruunConstants
