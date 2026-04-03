#pragma once

#include "CoreMinimal.h"
#include "Quests/VQuestData.h"  // EVQuestTier

/**
 * VAllQuestsData.h
 *
 * Static const definitions for all quests in Valdruun.
 *
 * QUEST CATEGORIES
 * ─────────────────
 * Story Quests:       Firstaria opening chain (Quests 1–5) + bonus Quest 0 "A Kit Named Keth"
 * Side Quests:        One per city across all 9 kingdoms (named for their city's character)
 * Black Board Quests: 10 guild post commissions (one per Unveiled guild location, Black Mark rank)
 *
 * XP REWARD RANGES (VGameConstants.h — GDD §5.1)
 * ─────────────────────────────────────────────────
 *   Iron       = 200 XP (fixed)
 *   Bronze     = 350–600 XP
 *   Silver     = 800–1,200 XP
 *   Gold       = 2,000–3,500 XP
 *   Black Mark = 4,000–6,000 XP
 *
 * USAGE
 * ──────
 * Content Browser assets: DA_Quest_<QuestID>
 * e.g. DA_Quest_SmokeOnTheRidge, DA_Quest_TheMissingMiller
 * VDataRegistry::GetQuest(VQuestIDs::Story::SmokeOnTheRidge) is the lookup pattern.
 *
 * GDD references:
 *   §16 — Firstaria Opening Sequence & Tutorial (story chain details)
 *   §17 — Main Story Chapter Breakdown (chapter gate requirements)
 *   §18 — Guild System (commission ranks, Black Board access)
 *   §19 — Side Quest Compendium (one per city)
 */


// =============================================================================
// QUEST DEFINITION POD STRUCT
// =============================================================================

/**
 * FVQuestDef
 *
 * Plain-old-data mirror of UVQuestData for compile-time constant definitions.
 * The FirstObjectiveDesc is the first objective's description (designer note).
 * Full objective lists are set in the Content Browser DataAsset.
 *
 * StandingCityID: FName of the primary city that receives standing on completion.
 * StandingDelta:  How many standing points are awarded (or deducted if negative).
 */
struct FVQuestDef
{
    FName           QuestID;
    EVQuestTier     Tier                = EVQuestTier::Iron;
    bool            bIsGuildCommission  = false;
    int32           XPReward            = 200;
    int32           GoldReward          = 0;
    int32           UnveiledMarksReward = 0;
    int32           MinUnveiledRank     = 0;    // 0=any rank, 5=Black Mark only
    bool            bRequiresBlackMarket = false;
    FName           StandingCityID;             // empty = no standing reward
    int32           StandingDelta       = 0;
    const TCHAR*    DesignerNote;               // one-line summary for designers
};


// =============================================================================
// QUEST ID CONSTANTS
// =============================================================================

namespace VQuestIDs
{
    // ─── STORY QUESTS — FIRSTARIA CHAIN ──────────────────────────────────────
    // GDD §16 Opening Quest Chain
    namespace Story
    {
        /**
         * "Smoke on the Ridge" — Iron tier.
         * Watchtower investigation; first Veilbound encounter; torn map fragment.
         * First playable quest after tutorial. GDD §16 Quest 1.
         */
        inline const FName SmokeOnTheRidge  = TEXT("SmokeOnTheRidge");

        /**
         * "The Missing Miller" — Iron tier.
         * Dovvan's disappearance; Hollowed Creed discovery; major choice.
         * GDD §16 Quest 2.
         */
        inline const FName TheMissingMiller = TEXT("TheMissingMiller");

        /**
         * "Elder Bram's Secret" — Iron tier → Bronze promotion.
         * The Unveiled revealed; Resonance Disc given; CHARACTER CREATION TRIGGERS.
         * FlagsSetOnComplete: { "ElderBram_TrustGranted" -> 1, "UnveiledRank_Iron_Given" -> 1 }
         * GDD §16 Quest 3 — this is the unlock moment.
         */
        inline const FName ElderBramsSecret = TEXT("ElderBramsSecret");

        /**
         * "Into the Hush" — Bronze tier. First full dungeon.
         * 3-zone dungeon; Null Anchor exposed; Resonance puzzle; world map unlocks.
         * GDD §16 Quest 4.
         */
        inline const FName IntoTheHush      = TEXT("IntoTheHush");

        /**
         * "The Road Opens" — Bronze tier. World opens.
         * True scope revealed; 3 Anchor locations given; full world map access.
         * GDD §16 Quest 5.
         */
        inline const FName TheRoadOpens     = TEXT("TheRoadOpens");

        /**
         * "A Kit Named Keth" — Bronze tier. Companion recruitment bonus quest.
         * If Keth was helped in Tutorial 2, she approaches you the morning you leave.
         * Completing this quest permanently adds Keth to the companion roster.
         * GDD §16 Bonus quest.
         */
        inline const FName AKitNamedKeth    = TEXT("AKitNamedKeth");
    }

    // ─── SIDE QUESTS — ONE PER CITY ──────────────────────────────────────────
    // GDD §19 Side Quest Compendium
    // One representative side quest per city; tier escalates with chapter access.
    namespace Side
    {
        // Selmyra — Firstaria
        /** "The Hearthpost's Debt" — help a struggling innkeeper before the Hush swallows trade. */
        inline const FName HearthpostsDebt      = TEXT("HearthpostsDebt");

        // Selmyra — Traderna
        /** "The Coin & Veil Exchange" — trace stolen Unveiled Marks through the black market. */
        inline const FName CoinVeilExchange     = TEXT("CoinVeilExchange");

        // Selmyra — Fraterna
        /** "Shadows in the Amber Court" — expose a Veilbound agent inside the Amber Court guild. */
        inline const FName ShadowsInAmberCourt  = TEXT("ShadowsInAmberCourt");

        // Rimvael — Frostmark
        /** "The Border Cold" — escort a Memory Stone courier across the Frostmark border crossing. */
        inline const FName TheBorderCold        = TEXT("TheBorderCold");

        // Rimvael — Iceveil
        /** "Crystalline Trespass" — retrieve stolen Glacial Crystals from a Riftborn nest. */
        inline const FName CrystallineTrespass  = TEXT("CrystallineTrespass");

        // Rimvael — Vethkarr
        /** "The Glacier's Record" — recover a Memory Stone the Frozen Sovereign believes contains Cascade coordinates. */
        inline const FName GlaciersRecord       = TEXT("GlaciersRecord");

        // Aethori — Gusthaven
        /** "The Wind Ambassador's Ledger" — recover embassy records proving Driftfall takeover. */
        inline const FName WindAmbassadorsLedger = TEXT("WindAmbassadorsLedger");

        // Aethori — Cloudfall
        /** "What the Currents Carry" — follow an air current disturbance to a hidden Veil Gate. */
        inline const FName WhatCurrentsCarry    = TEXT("WhatCurrentsCarry");

        // Maren — Shallowfen
        /** "River Trade" — recover trade ledgers proving the Deep Regent's double-dealing. */
        inline const FName RiverTrade           = TEXT("RiverTrade");

        // Maren — Tidegate
        /** "The Tidal Exchange Fraud" — expose a false Unveiled commission draining guild funds. */
        inline const FName TidalExchangeFraud   = TEXT("TidalExchangeFraud");

        // Embral — Scorchwall
        /** "The Cinder Register's Silence" — find the guild contact who stopped reporting. */
        inline const FName CinderRegisterSilence = TEXT("CinderRegisterSilence");

        // Embral — Cinderhollow
        /** "What Burns Beneath" — investigate volcanic instability near a known Null Anchor site. */
        inline const FName WhatBurnsBeneath     = TEXT("WhatBurnsBeneath");

        // Durmghal — Irongate
        /** "Contaminated Stock" — trace Nullrite-contaminated weapons back to Ring Seven. */
        inline const FName ContaminatedStock    = TEXT("ContaminatedStock");

        // Durmghal — Deepvein
        /** "The Seventh Ring Survey" — survey Ring Seven for additional Veil Gate growth. */
        inline const FName SeventhRingSurvey    = TEXT("SeventhRingSurvey");

        // Lumaveth — Dawnmere
        /** "Bloomwatch's Burden" — investigate corrupted grove roots spreading toward Dawnmere. */
        inline const FName BloomwatchsBurden    = TEXT("BloomwatchsBurden");

        // Lumaveth — The Firstlight
        /** "The Silence of the Grove" — confirm whether the Radiant Queen's censorship is protecting or hiding the Firstlight corruption. */
        inline const FName SilenceOfTheGrove    = TEXT("SilenceOfTheGrove");

        // Noxvael — Duskfall
        /** "The Gray Lamp's Message" — deliver a coded dossier without triggering Seraphveil surveillance. */
        inline const FName GrayLampsMessage     = TEXT("GrayLampsMessage");

        // Noxvael — Noxvael Depths
        /** "The Unlit Monarch's Test" — complete a six-task assessment for Noxvael intelligence access. */
        inline const FName UnlitMonarchsTest    = TEXT("UnlitMonarchsTest");

        // Ferakhul — Thornreach
        /** "The Pridepost's Warning" — investigate organized Riftborn patterns in the deep jungle. */
        inline const FName PridepostsWarning    = TEXT("PridepostsWarning");

        // Ferakhul — Maulvast
        /** "Voice of the Ancient Tree" — consult Maulvast's spiritborn shamans about the Null frequency convergence. */
        inline const FName VoiceOfAncientTree   = TEXT("VoiceOfAncientTree");
    }

    // ─── BLACK BOARD QUESTS — 10 GUILD POSTS ─────────────────────────────────
    // GDD §18 — Black Board quests; require Black Mark rank (MinUnveiledRank=5).
    // One per guild post. These are the highest-stakes Unveiled commissions.
    namespace BlackBoard
    {
        /**
         * "The Amber Court's Deep Secret" — Fraterna (Amber Court guild post).
         * Expose the two Royal Court Veilbound agents without triggering the Seraphveil ceasefire.
         * Gold+ tier. Requires: full Selmyra trust.
         */
        inline const FName AmberCourtDeepSecret    = TEXT("BB_AmberCourtDeepSecret");

        /**
         * "The Coin of Two Masters" — Traderna (Coin & Veil guild post).
         * Follow Unveiled Marks to their source — someone is redirecting funds to the Seraphveil.
         */
        inline const FName CoinOfTwoMasters        = TEXT("BB_CoinOfTwoMasters");

        /**
         * "The Hearthpost Reckoning" — Firstaria (Hearthpost guild post).
         * Return to Firstaria with proof that the Hush can be pushed back. Symbolic finale for home city.
         */
        inline const FName HearthpostReckoning     = TEXT("BB_HearthpostReckoning");

        /**
         * "Ring Seven's Final Seal" — Irongate (Stone Ledger guild post).
         * Assist Brother Voss's personal quest from the guild side — coordinate with Durmghal Deep.
         */
        inline const FName RingSevenFinalSeal      = TEXT("BB_RingSevenFinalSeal");

        /**
         * "The Sunken Intelligence" — Tidegate (Tidal Exchange guild post).
         * Recover Seriva Thal's intelligence on the Sunken Wound from the Deep Regent's vault.
         */
        inline const FName SunkenIntelligence      = TEXT("BB_SunkenIntelligence");

        /**
         * "The Radiant Queen's File" — Dawnmere (Bloomwatch guild post).
         * Obtain the censored Firstlight corruption report directly from the Queen's archive.
         * Requires Sylara at Bond-tier approval.
         */
        inline const FName RadiantQueensFile       = TEXT("BB_RadiantQueensFile");

        /**
         * "Dossier Delivery" — Duskfall (Gray Lamp guild post).
         * Route the Noxvael Intelligence Dossier to all coalition members simultaneously.
         * True Ending progression quest — FlagsSetOnComplete includes "NoxvaelDossier_Delivered".
         */
        inline const FName DossierDelivery         = TEXT("BB_DossierDelivery");

        /**
         * "The Wind Post's Coordinates" — Cloudfall (Wind Post guild post).
         * Use Windcaller air current data to pinpoint all 7 Veil Gate approximate locations.
         */
        inline const FName WindPostCoordinates     = TEXT("BB_WindPostCoordinates");

        /**
         * "Pridepost Convergence" — Maulvast (Pridepost guild post).
         * Confirm the deep jungle Null frequency source location before the Great Alpha commits to war.
         */
        inline const FName PridepostConvergence    = TEXT("BB_PridepostConvergence");

        /**
         * "The Ashen Deal Exposed" — Scorchwall (Cinder Register guild post).
         * Prove the Ashen Emperor's Seraphveil bargain to the Embral people before the volcano erupts.
         */
        inline const FName AshenDealExposed        = TEXT("BB_AshenDealExposed");
    }

} // namespace VQuestIDs


// =============================================================================
// QUEST DEFAULT DEFINITIONS
// =============================================================================

/**
 * VQuestDefs
 *
 * One FVQuestDef per quest. Expected default values matching Content Browser DataAssets.
 *
 * REWARD SCALE REFERENCE (GDD §5.1):
 *   Iron:       200 XP,  150g  (Prologue economy)
 *   Bronze:     400 XP,  350g
 *   Silver:   1,000 XP,  800g
 *   Gold:     2,800 XP, 2,000g
 *   BlackMark:5,000 XP, 4,000g + Unveiled Marks
 */
namespace VQuestDefs
{
    using namespace VQuestIDs;

    // ─── STORY QUESTS ─────────────────────────────────────────────────────────

    /**
     * Quest 1: "Smoke on the Ridge"
     * Objectives: InvestigateWatchtower → SearchForVeilbound → ReturnToPost
     * FlagsSetOnComplete: { "Quest1_Complete" -> 1 }
     * StandingCityID: Firstaria (+3 — first act of service to the community)
     */
    inline constexpr FVQuestDef SmokeOnTheRidge  = {
        Story::SmokeOnTheRidge, EVQuestTier::Iron, false,
        200, 150, 0, 0, false,
        TEXT("Firstaria"), 3,
        TEXT("Tutorial quest; watchtower, Veilbound encounter, torn map fragment. GDD §16 Quest 1.")
    };

    /**
     * Quest 2: "The Missing Miller"
     * Objectives: FindDovvan → InvestigateMill → InvestigateHollowedShrineBasement → MakeChoice
     * FlagsSetOnComplete depends on player choice (reported/silenced).
     * { "Quest2_Complete" -> 1, "Dovvan_Fate" -> 1 or 2 }
     */
    inline constexpr FVQuestDef TheMissingMiller = {
        Story::TheMissingMiller, EVQuestTier::Iron, false,
        200, 200, 0, 0, false,
        TEXT("Firstaria"), 3,
        TEXT("Dovvan missing; Hollowed Creed discovered; moral choice. GDD §16 Quest 2.")
    };

    /**
     * Quest 3: "Elder Bram's Secret"
     * The CHARACTER CREATION TRIGGER quest. Iron→Bronze Unveiled Rank promotion fires here.
     * Objectives: TalkToElderBram → ExamineResonanceDisc → CharacterCreation → ReceiveUnveiledSigil
     * FlagsSetOnComplete: { "Quest3_Complete" -> 1, "ElderBram_TrustGranted" -> 1,
     *                        "UnveiledRank_Iron_Granted" -> 1, "ResonanceDisc_Obtained" -> 1 }
     */
    inline constexpr FVQuestDef ElderBramsSecret = {
        Story::ElderBramsSecret, EVQuestTier::Iron, false,
        200, 100, 50, 0, false,    // 50 Unveiled Marks — first marks awarded
        TEXT("Firstaria"), 5,
        TEXT("CHARACTER CREATION TRIGGER. Unveiled revealed. Disc obtained. GDD §16 Quest 3.")
    };

    /**
     * Quest 4: "Into the Hush"
     * First full dungeon quest. 3-zone structure. Null Anchor exposed.
     * Objectives: EnterTheHush → ClearZone1 → SolvePuzzleZone2 → DefeatNullAnchorGuardian → EscapeHush
     * FlagsSetOnComplete: { "Quest4_Complete" -> 1, "NullAnchor_Firstaria_Exposed" -> 1,
     *                        "WorldMap_Unlocked" -> 1 }
     */
    inline constexpr FVQuestDef IntoTheHush      = {
        Story::IntoTheHush, EVQuestTier::Bronze, false,
        450, 400, 80, 0, false,
        TEXT("Firstaria"), 8,
        TEXT("First dungeon. 3 zones. Null Anchor exposed. World map unlocked. GDD §16 Quest 4.")
    };

    /**
     * Quest 5: "The Road Opens"
     * World scope revealed. 3 Anchor locations given. Full world map access.
     * Objectives: TalkToElderBramReturn → ReceiveAnchorLocations → UnlockWorldMap
     * FlagsSetOnComplete: { "Quest5_Complete" -> 1, "FullWorldMap_Unlocked" -> 1,
     *                        "Chapter1_Begin" -> 1 }
     */
    inline constexpr FVQuestDef TheRoadOpens     = {
        Story::TheRoadOpens, EVQuestTier::Bronze, false,
        500, 350, 60, 0, false,
        TEXT("Firstaria"), 5,
        TEXT("World opens. 3 Anchor locations revealed. Chapter 1 begins. GDD §16 Quest 5.")
    };

    /**
     * "A Kit Named Keth"
     * Triggered if Keth was helped in Tutorial 2. She approaches morning of departure.
     * Completing recruits Keth permanently. Short — 2 objectives.
     * Objectives: TalkToKeth → AgreeToTravel
     * FlagsSetOnComplete: { "Keth_Recruited" -> 1 }
     */
    inline constexpr FVQuestDef AKitNamedKeth    = {
        Story::AKitNamedKeth, EVQuestTier::Bronze, false,
        350, 0, 0, 0, false,
        TEXT(""), 0,
        TEXT("Keth recruitment quest. Requires Tutorial 2 Keth-help flag. GDD §16 Bonus.")
    };


    // ─── SIDE QUEST DEFAULTS ──────────────────────────────────────────────────
    // Tiers scale with the chapter in which the city is first accessible.
    // GDD §17: Prologue=Iron, Ch1=Bronze, Ch2=Bronze, Ch3=Silver, Ch4=Silver/Gold, Ch5+=Gold

    inline constexpr FVQuestDef HearthpostsDebt      = { Side::HearthpostsDebt,      EVQuestTier::Iron,   false, 200,  150,  0, 0, false, TEXT("Firstaria"),  3, TEXT("Inn economy, early Firstaria. GDD §19.")    };
    inline constexpr FVQuestDef CoinVeilExchange     = { Side::CoinVeilExchange,     EVQuestTier::Bronze, false, 400,  350,  30,0, false, TEXT("Traderna"),   4, TEXT("Stolen UM trace, Traderna. GDD §19.")        };
    inline constexpr FVQuestDef ShadowsInAmberCourt  = { Side::ShadowsInAmberCourt,  EVQuestTier::Silver, false,1000, 800,  80,0, false, TEXT("Fraterna"),   6, TEXT("Veilbound agent in Amber Court. GDD §19.")   };
    inline constexpr FVQuestDef TheBorderCold        = { Side::TheBorderCold,        EVQuestTier::Bronze, false, 450,  400,  0, 0, false, TEXT("Frostmark"),  3, TEXT("Courier escort, Rimvael. GDD §19.")          };
    inline constexpr FVQuestDef CrystallineTrespass  = { Side::CrystallineTrespass,  EVQuestTier::Bronze, false, 400,  300,  0, 0, false, TEXT("Iceveil"),    3, TEXT("Crystal theft, Riftborn nest. GDD §19.")     };
    inline constexpr FVQuestDef GlaciersRecord       = { Side::GlaciersRecord,       EVQuestTier::Silver, false,1000, 700,  60,0, false, TEXT("Vethkarr"),   5, TEXT("Memory Stone recovery, Rimvael. GDD §19.")   };
    inline constexpr FVQuestDef WindAmbassadorsLedger= { Side::WindAmbassadorsLedger,EVQuestTier::Silver, false, 900,  650,  50,0, false, TEXT("Gusthaven"),  4, TEXT("Embassy records, Aethori. GDD §19.")         };
    inline constexpr FVQuestDef WhatCurrentsCarry    = { Side::WhatCurrentsCarry,    EVQuestTier::Silver, false,1100,  800,  80,0, false, TEXT("Cloudfall"),  5, TEXT("Air current Veil Gate trace. GDD §19.")      };
    inline constexpr FVQuestDef RiverTrade           = { Side::RiverTrade,           EVQuestTier::Bronze, false, 500,  400,  0, 0, false, TEXT("Shallowfen"), 3, TEXT("Double-dealing ledger recovery. GDD §19.")   };
    inline constexpr FVQuestDef TidalExchangeFraud   = { Side::TidalExchangeFraud,   EVQuestTier::Silver, false,1000,  750,  75,0, false, TEXT("Tidegate"),   5, TEXT("False commission fraud, Maren. GDD §19.")    };
    inline constexpr FVQuestDef CinderRegisterSilence= { Side::CinderRegisterSilence,EVQuestTier::Gold,   false,2500, 1800, 100,0, false, TEXT("Scorchwall"), 6, TEXT("Missing guild contact, Embral. GDD §19.")    };
    inline constexpr FVQuestDef WhatBurnsBeneath     = { Side::WhatBurnsBeneath,     EVQuestTier::Gold,   false,2800, 2000, 120,0, false, TEXT("Cinderhollow"),6,TEXT("Volcanic instability/Null Anchor. GDD §19.") };
    inline constexpr FVQuestDef ContaminatedStock    = { Side::ContaminatedStock,    EVQuestTier::Silver, false,1200,  900,  80,0, false, TEXT("Irongate"),   5, TEXT("Nullrite weapon trace, Durmghal. GDD §19.")  };
    inline constexpr FVQuestDef SeventhRingSurvey    = { Side::SeventhRingSurvey,    EVQuestTier::Gold,   false,3000, 2200, 150,0, false, TEXT("Deepvein"),   7, TEXT("Ring Seven Veil Gate survey. GDD §19.")      };
    inline constexpr FVQuestDef BloomwatchsBurden    = { Side::BloomwatchsBurden,    EVQuestTier::Silver, false,1000,  750,  60,0, false, TEXT("Dawnmere"),   4, TEXT("Corrupted grove investigation. GDD §19.")    };
    inline constexpr FVQuestDef SilenceOfTheGrove    = { Side::SilenceOfTheGrove,    EVQuestTier::Gold,   false,2500, 1800, 120,0, false, TEXT("TheFirstlight"),6,TEXT("Queen's censorship truth. GDD §19.")        };
    inline constexpr FVQuestDef GrayLampsMessage     = { Side::GrayLampsMessage,     EVQuestTier::Silver, false,1000,  700,  80,0, false, TEXT("Duskfall"),   5, TEXT("Dossier delivery without detection. GDD §19.")};
    inline constexpr FVQuestDef UnlitMonarchsTest    = { Side::UnlitMonarchsTest,    EVQuestTier::Gold,   false,3500, 2500, 200,0, false, TEXT("NoxvaelDepths"),8,TEXT("6-task Noxvael assessment. GDD §8.")         };
    inline constexpr FVQuestDef PridepostsWarning    = { Side::PridepostsWarning,    EVQuestTier::Silver, false,1100,  800,  70,0, false, TEXT("Thornreach"), 5, TEXT("Organized Riftborn pattern, Ferakhul. §19.") };
    inline constexpr FVQuestDef VoiceOfAncientTree   = { Side::VoiceOfAncientTree,   EVQuestTier::Gold,   false,3000, 2200, 180,0, false, TEXT("Maulvast"),   7, TEXT("Null frequency convergence, shaman consult.")};


    // ─── BLACK BOARD QUEST DEFAULTS ───────────────────────────────────────────
    // All Black Board quests: MinUnveiledRank=5, bIsGuildCommission=true, bRequiresBlackMarket=true
    // Black Mark XP: 4,000–6,000 range. GDD §18.

    inline constexpr FVQuestDef AmberCourtDeepSecret = {
        BlackBoard::AmberCourtDeepSecret, EVQuestTier::BlackMark, true,
        5000, 4000, 500, 5, true,
        TEXT("Fraterna"), 10,
        TEXT("Expose 2 Veilbound Royal Court agents. Requires Fraterna Honored+. GDD §18.")
    };
    inline constexpr FVQuestDef CoinOfTwoMasters     = {
        BlackBoard::CoinOfTwoMasters, EVQuestTier::BlackMark, true,
        4500, 3500, 450, 5, true,
        TEXT("Traderna"), 8,
        TEXT("Trace redirected Unveiled Marks to Seraphveil cut. GDD §18.")
    };
    inline constexpr FVQuestDef HearthpostReckoning  = {
        BlackBoard::HearthpostReckoning, EVQuestTier::BlackMark, true,
        6000, 5000, 600, 5, true,
        TEXT("Firstaria"), 12,
        TEXT("Deliver Hush reversal proof to Firstaria. GDD §18.")
    };
    inline constexpr FVQuestDef RingSevenFinalSeal   = {
        BlackBoard::RingSevenFinalSeal, EVQuestTier::BlackMark, true,
        5500, 4500, 550, 5, true,
        TEXT("Irongate"), 10,
        TEXT("Coordinate Ring Seven Veil Gate sealing with Brother Voss. GDD §18.")
    };
    inline constexpr FVQuestDef SunkenIntelligence   = {
        BlackBoard::SunkenIntelligence, EVQuestTier::BlackMark, true,
        5000, 4000, 500, 5, true,
        TEXT("Tidegate"), 8,
        TEXT("Recover Seriva's Sunken Wound intelligence. GDD §18.")
    };
    inline constexpr FVQuestDef RadiantQueensFile    = {
        BlackBoard::RadiantQueensFile, EVQuestTier::BlackMark, true,
        5500, 4500, 550, 5, true,
        TEXT("Dawnmere"), 10,
        TEXT("Obtain censored Firstlight report. Requires Sylara Bond approval. GDD §18.")
    };
    inline constexpr FVQuestDef DossierDelivery      = {
        BlackBoard::DossierDelivery, EVQuestTier::BlackMark, true,
        6000, 5000, 600, 5, true,
        TEXT("Duskfall"), 12,
        // FlagsSetOnComplete must include { "NoxvaelDossier_Delivered" -> 1 } — True Ending flag.
        TEXT("Route dossier to coalition. TRUE ENDING FLAG: NoxvaelDossier_Delivered. GDD §18/22.")
    };
    inline constexpr FVQuestDef WindPostCoordinates  = {
        BlackBoard::WindPostCoordinates, EVQuestTier::BlackMark, true,
        5000, 4000, 500, 5, true,
        TEXT("Cloudfall"), 8,
        TEXT("Pinpoint all 7 Veil Gate locations via Windcaller data. GDD §18.")
    };
    inline constexpr FVQuestDef PridepostConvergence = {
        BlackBoard::PridepostConvergence, EVQuestTier::BlackMark, true,
        5000, 4000, 500, 5, true,
        TEXT("Maulvast"), 8,
        TEXT("Confirm Null frequency source before Great Alpha commits to war. GDD §18.")
    };
    inline constexpr FVQuestDef AshenDealExposed     = {
        BlackBoard::AshenDealExposed, EVQuestTier::BlackMark, true,
        5500, 4500, 550, 5, true,
        TEXT("Scorchwall"), 10,
        TEXT("Expose Ashen Emperor's Seraphveil deal. Time-critical: volcanic instability. GDD §18.")
    };

} // namespace VQuestDefs
