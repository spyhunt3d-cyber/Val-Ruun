#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"         // EVRaceType, EVNPCType, EVStandingLevel

/**
 * VAllNPCsData.h
 *
 * Static const definitions for all named NPCs in Valdruun.
 *
 * NPC CATEGORIES
 * ───────────────
 * Story NPCs:      Elder Bram, Dovvan — Firstaria quest chain
 * Companions:      8 recruitable party members (GDD §12, §6.4)
 * Kingdom Leaders: Rulers referenced in story (non-combat interactions)
 * Guild Contacts:  One per Guild Post city (10 total — GDD §18)
 * Special:         Fettlewick the Traveling Merchant
 *
 * NOTE ON COMPANIONS
 * ───────────────────
 * Companion NPCs are defined here for VDataRegistry lookup and VNPCManager registration.
 * Their full companion-system data (approval, campfire, personal quest) lives in
 * VCompanionData assets (DA_Companion_<Name>) loaded separately.
 * These FVNPCDef entries describe their NPC presence in the world (city home,
 * required chapter, standing gate) before and after recruitment.
 *
 * USAGE
 * ──────
 * Content Browser assets: DA_NPC_<NPCID>
 * e.g. DA_NPC_ElderBram, DA_NPC_Fettlewick, DA_NPC_Keth
 * VDataRegistry::GetNPC(VNPCIDs::Story::ElderBram) is the lookup pattern.
 *
 * GDD references:
 *   §12 — Companion Roster (8 companions)
 *   §16 — Firstaria Opening (Elder Bram, Dovvan)
 *   §18 — Guild System (Guild Contacts per post)
 *   §2.3 — Nine Kingdoms (kingdom leaders)
 */


// =============================================================================
// NPC DEFINITION POD STRUCT
// =============================================================================

/**
 * FVNPCDef
 *
 * Plain-old-data mirror of UVNPCData for compile-time constant definitions.
 * Matches UVNPCData fields — see NPC/VNPCData.h for full documentation.
 *
 * IsCompanionNPC: marks this NPC as also having a VCompanionData asset.
 * RequiredChapter: 0 = available from prologue start.
 */
struct FVNPCDef
{
    FName               NPCID;
    EVNPCType           NPCType             = EVNPCType::Generic;
    EVRaceType          Race                = EVRaceType::Rimvael;
    FName               HomeCity;
    int32               RequiredChapter     = 0;
    EVStandingLevel     RequiredStanding    = EVStandingLevel::Neutral;
    bool                bIsCompanionNPC     = false;    // also has DA_Companion_ asset
    const TCHAR*        DesignerNote;
};


// =============================================================================
// NPC ID CONSTANTS
// =============================================================================

namespace VNPCIDs
{
    // ─── STORY NPCS — FIRSTARIA ───────────────────────────────────────────────
    namespace Story
    {
        /**
         * Elder Bram — Firstaria. KeyNPC. The Unveiled's oldest surviving member.
         * He has been counting the years of Hush growth with rope notches.
         * Quest-critical for Quests 1–5. GDD §16.
         */
        inline const FName ElderBram    = TEXT("ElderBram");

        /**
         * Dovvan — Firstaria. The Missing Miller (Quest 2).
         * His disappearance leads to the Hollowed Creed discovery.
         * Quest state determines post-Quest 2 presence.
         */
        inline const FName Dovvan       = TEXT("Dovvan");

        /**
         * Pelrath — Firstaria. Hearthpost Guild Contact. Iron-rank commissions.
         * First guild contact the player meets. Older veteran of the Unveiled.
         */
        inline const FName Pelrath      = TEXT("Pelrath");
    }

    // ─── COMPANIONS ───────────────────────────────────────────────────────────
    // GDD §12, §6.4 Companion Roster Summary
    namespace Companions
    {
        /**
         * Keth — Ferali (Galeborn half-race). Class: Voidtracker.
         * Recruited: Firstaria, Tutorial. Recruited via AKitNamedKeth quest.
         * Personal Quest: Find surviving Foxfen clan. GDD §6.4.
         */
        inline const FName Keth         = TEXT("Keth");

        /**
         * Seriva Thal — Maren (Tidesoul half-race). Class: Mirrorclad.
         * Recruited: Tidegate, Ch. 2.
         * Personal Quest: Expose Deep Regent's betrayal. GDD §6.4.
         */
        inline const FName SerivaThal   = TEXT("SerivaThal");

        /**
         * Brother Voss — Dwarf (Stonemarked half-race). Class: Gravewarden.
         * Recruited: Irongate, Ch. 2.
         * Personal Quest: Seal Ring Seven Veil Gate. GDD §6.4.
         */
        inline const FName BrotherVoss  = TEXT("BrotherVoss");

        /**
         * Sylara — Luminae Fae (Glimmerborn half-race). Class: Loomcaster.
         * Recruited: Dawnmere, Ch. 3. Reported Firstlight corruption; silenced by Queen.
         * Personal Quest: Save or make peace with Verdanis. GDD §6.4.
         */
        inline const FName Sylara       = TEXT("Sylara");

        /**
         * Cassin — Umbrel (Veilborn half-race). Class: Veilthread.
         * Recruited: Duskfall, Ch. 3. Carries the Noxvael Intelligence Dossier.
         * Personal Quest: Deliver dossier without political capture. GDD §6.4.
         * True Ending: dossier must go to coalition, not one government.
         */
        inline const FName Cassin       = TEXT("Cassin");

        /**
         * Talvara Ash — Embral (Ashblood half-race). Class: Bloodrite Healer.
         * Recruited: Scorchwall, Ch. 4.
         * Personal Quest: Destroy the Null Sanctum beneath Korratheum. GDD §6.4.
         */
        inline const FName TalvaraAsh   = TEXT("TalvaraAsh");

        /**
         * Essa Windcall — Aethori (Galeborn half-race). Class: Stormcaller.
         * Recruited: Cloudfall, Ch. 4.
         * Personal Quest: Board Driftfall sky island, defeat Archon Syreth. GDD §6.4.
         */
        inline const FName EssaWindcall = TEXT("EssaWindcall");

        /**
         * Davan — Human (Selmyran). Class: Ruinedge.
         * Recruited: Fraterna, Ch. 5. Encountered earlier in Ch.1 (not yet recruitablee).
         * Personal Quest: Clear his name, expose Veilbound nobles. GDD §6.4.
         */
        inline const FName Davan        = TEXT("Davan");
    }

    // ─── KINGDOM LEADERS ──────────────────────────────────────────────────────
    // Rulers referenced in story interactions; not combat NPCs.
    namespace Leaders
    {
        /**
         * The Frozen Sovereign — Rimvael. Vethkarr. RequiredChapter=6.
         * Ancient ruler who recognized the Silver Convergence immediately.
         * Reveals full Vethran history in Chapter 6. GDD §2 Rimvael.
         */
        inline const FName FrozenSovereign     = TEXT("FrozenSovereign");

        /**
         * The Deep Regent — Maren. Thymerel. RequiredChapter=2.
         * Selling intelligence to multiple parties simultaneously, including the Seraphveil.
         * Boss encounter proxy in Zone 3 dungeon. GDD §2 Maren.
         */
        inline const FName DeepRegent          = TEXT("DeepRegent");

        /**
         * The Ashen Emperor — Embral. Korratheum. RequiredChapter=5.
         * Made a deal with the Seraphveil. Politically compromised.
         * Boss encounter in Zone 4 dungeon. GDD §2 Embral.
         */
        inline const FName AshenEmperor        = TEXT("AshenEmperor");

        /**
         * The High Stonelord — Durmghal. DurmghalDeep. RequiredChapter=2.
         * Aware of Ring Seven Veil Gate containment. Has covered it up.
         * GDD §2 Durmghal.
         */
        inline const FName HighStonelord       = TEXT("HighStonelord");

        /**
         * The Radiant Queen — Lumaveth. LumavethPrime. RequiredChapter=3.
         * Hiding Firstlight corruption from her own court. Placed Sylara under house arrest.
         * GDD §2 Lumaveth.
         */
        inline const FName RadiantQueen        = TEXT("RadiantQueen");

        /**
         * The Unlit Monarch — Noxvael. NoxvaelDepths. RequiredChapter=3.
         * Secretly fighting the Seraphveil while maintaining false collaboration.
         * Alliance NPC — passes six-month trust assessment of the protagonist.
         * GDD §2 Noxvael, §14 Zone 7.
         */
        inline const FName UnlitMonarch        = TEXT("UnlitMonarch");

        /**
         * The Great Alpha — Ferakhul. Maulvast. RequiredChapter=4.
         * Elected by multi-clan vote. Preparing for war without knowing who to fight.
         * GDD §2 Ferakhul.
         */
        inline const FName GreatAlpha          = TEXT("GreatAlpha");
    }

    // ─── GUILD CONTACTS — ONE PER GUILD POST ──────────────────────────────────
    // GDD §18: 10 Guild Posts with local identities.
    namespace GuildContacts
    {
        /** Fraterna — Amber Court guild post. High-rank political handler. */
        inline const FName AmberCourtContact   = TEXT("GC_AmberCourt");

        /** Traderna — Coin & Veil guild post. Merchant-side economics specialist. */
        inline const FName CoinVeilContact     = TEXT("GC_CoinAndVeil");

        /** Firstaria — Hearthpost (Pelrath). See VNPCIDs::Story::Pelrath. */
        inline const FName HearthpostContact   = TEXT("GC_Hearthpost");    // = Pelrath

        /** Irongate — Stone Ledger guild post. Durmghal liaison, Brother Voss pre-recruitment. */
        inline const FName StoneLedgerContact  = TEXT("GC_StoneLedger");

        /** Tidegate — Tidal Exchange guild post. Maren coastal intelligence broker. */
        inline const FName TidalExchangeContact= TEXT("GC_TidalExchange");

        /** Dawnmere — Bloomwatch guild post. Lumaveth nature-route courier contact. */
        inline const FName BloomwatchContact   = TEXT("GC_Bloomwatch");

        /** Duskfall — Gray Lamp guild post. Noxvael shadow-route specialist. */
        inline const FName GrayLampContact     = TEXT("GC_GrayLamp");

        /** Cloudfall — Wind Post guild post. Aethori air-route intelligence. */
        inline const FName WindPostContact     = TEXT("GC_WindPost");

        /** Maulvast — Pridepost guild post. Ferakhul clan liaison. */
        inline const FName PridepostContact    = TEXT("GC_Pridepost");

        /** Scorchwall — Cinder Register guild post. Embral contact who fell silent (side quest). */
        inline const FName CinderRegisterContact = TEXT("GC_CinderRegister");
    }

    // ─── SPECIAL NPCS ─────────────────────────────────────────────────────────
    namespace Special
    {
        /**
         * Fettlewick the Traveling Merchant.
         * Appears between chapters at specific overworld encounter points.
         * Unique stock, rotating per chapter. 20% price premium, better trade-in.
         * Player receives FettlewicksCard after first meeting. GDD §20.
         * RequiredChapter=1 (first appearance after Prologue completes).
         */
        inline const FName Fettlewick   = TEXT("Fettlewick");

        /**
         * Aveth — Vethran engineer (historical Memory Stone presence only).
         * The last Vethran engineer who completed the Cascade mechanism and left the decision
         * to the next people. No physical NPC — present only in Memory Stone lore.
         * GDD §1 Vethran civilization. Registered here for Codex unlock purposes.
         */
        inline const FName Aveth        = TEXT("Aveth");
    }

} // namespace VNPCIDs


// =============================================================================
// NPC DEFAULT DEFINITIONS
// =============================================================================

/**
 * VNPCDefs
 *
 * One FVNPCDef per named NPC. These match the expected UVNPCData DataAsset field values.
 *
 * City IDs match VCityIDs namespace (used throughout VNPCData.h comments).
 * The VCityIDs namespace is defined in VAllZonesData.h.
 */
namespace VNPCDefs
{
    using namespace VNPCIDs;

    // ─── STORY NPCs ───────────────────────────────────────────────────────────

    inline const FVNPCDef ElderBram = {
        Story::ElderBram, EVNPCType::KeyNPC, EVRaceType::Dwarf,
        TEXT("Firstaria"), 0, EVStandingLevel::Neutral, false,
        TEXT("Quest 1-5 anchor. Rope notch rope, window watcher. GDD §16.")
    };
    inline const FVNPCDef Dovvan    = {
        Story::Dovvan, EVNPCType::KeyNPC, EVRaceType::LuminaeFae,
        TEXT("Firstaria"), 0, EVStandingLevel::Neutral, false,
        TEXT("Missing Miller. Quest 2 subject. State post-Quest2 depends on player choice. GDD §16.")
    };
    inline const FVNPCDef Pelrath   = {
        Story::Pelrath, EVNPCType::GuildContact, EVRaceType::Rimvael,
        TEXT("Firstaria"), 0, EVStandingLevel::Neutral, false,
        TEXT("Hearthpost guild contact. Iron/Bronze commissions. Unveiled veteran. GDD §18.")
    };

    // ─── COMPANIONS ───────────────────────────────────────────────────────────

    inline const FVNPCDef Keth = {
        Companions::Keth, EVNPCType::Companion, EVRaceType::Ferali,
        TEXT("Firstaria"), 0, EVStandingLevel::Neutral, true,
        TEXT("Voidtracker. Tutorial recruitment. Foxfen clan survivor. GDD §6.4.")
    };
    inline const FVNPCDef SerivaThal = {
        Companions::SerivaThal, EVNPCType::Companion, EVRaceType::Maren,
        TEXT("Tidegate"), 2, EVStandingLevel::Neutral, true,
        TEXT("Mirrorclad. Ch.2. Expose Deep Regent. Tidesoul half-race. GDD §6.4.")
    };
    inline const FVNPCDef BrotherVoss = {
        Companions::BrotherVoss, EVNPCType::Companion, EVRaceType::Dwarf,
        TEXT("Irongate"), 2, EVStandingLevel::Neutral, true,
        TEXT("Gravewarden. Ch.2. Seal Ring Seven. Stonemarked half-race. GDD §6.4.")
    };
    inline const FVNPCDef Sylara = {
        Companions::Sylara, EVNPCType::Companion, EVRaceType::LuminaeFae,
        TEXT("Dawnmere"), 3, EVStandingLevel::Neutral, true,
        TEXT("Loomcaster. Ch.3. Verdanis peace. Glimmerborn half-race. Silenced by Queen. GDD §6.4.")
    };
    inline const FVNPCDef Cassin = {
        Companions::Cassin, EVNPCType::Companion, EVRaceType::Umbrel,
        TEXT("Duskfall"), 3, EVStandingLevel::Neutral, true,
        TEXT("Veilthread. Ch.3. Dossier carrier. True Ending NPC. Veilborn half-race. GDD §6.4.")
    };
    inline const FVNPCDef TalvaraAsh = {
        Companions::TalvaraAsh, EVNPCType::Companion, EVRaceType::Embral,
        TEXT("Scorchwall"), 4, EVStandingLevel::Neutral, true,
        TEXT("Bloodrite Healer. Ch.4. Destroy Null Sanctum. Ashblood half-race. GDD §6.4.")
    };
    inline const FVNPCDef EssaWindcall = {
        Companions::EssaWindcall, EVNPCType::Companion, EVRaceType::Aethori,
        TEXT("Cloudfall"), 4, EVStandingLevel::Neutral, true,
        TEXT("Stormcaller. Ch.4. Driftfall/Syreth. Galeborn half-race. GDD §6.4.")
    };
    inline const FVNPCDef Davan = {
        Companions::Davan, EVNPCType::Companion, EVRaceType::Rimvael,
        TEXT("Fraterna"), 5, EVStandingLevel::Neutral, true,
        TEXT("Ruinedge. Ch.5. Clear name, expose nobles. Selmyran Human. GDD §6.4.")
    };

    // ─── KINGDOM LEADERS ──────────────────────────────────────────────────────

    inline const FVNPCDef FrozenSovereign = {
        Leaders::FrozenSovereign, EVNPCType::KeyNPC, EVRaceType::Rimvael,
        TEXT("Vethkarr"), 6, EVStandingLevel::Known, false,
        TEXT("Ancient Rimvael ruler. Reveals Vethran history in Ch.6. GDD §2.")
    };
    inline const FVNPCDef DeepRegent = {
        Leaders::DeepRegent, EVNPCType::KeyNPC, EVRaceType::Maren,
        TEXT("Thymerel"), 2, EVStandingLevel::Neutral, false,
        TEXT("Sells intel to all sides incl. Seraphveil. Double-dealing. GDD §2.")
    };
    inline const FVNPCDef AshenEmperor = {
        Leaders::AshenEmperor, EVNPCType::KeyNPC, EVRaceType::Embral,
        TEXT("Korratheum"), 5, EVStandingLevel::Neutral, false,
        TEXT("Seraphveil deal; volcanic instability unrecognized. GDD §2.")
    };
    inline const FVNPCDef HighStonelord = {
        Leaders::HighStonelord, EVNPCType::KeyNPC, EVRaceType::Dwarf,
        TEXT("DurmghalDeep"), 2, EVStandingLevel::Known, false,
        TEXT("Ring Seven cover-up. Nullrite weapon contamination. GDD §2.")
    };
    inline const FVNPCDef RadiantQueen = {
        Leaders::RadiantQueen, EVNPCType::KeyNPC, EVRaceType::LuminaeFae,
        TEXT("LumavethPrime"), 3, EVStandingLevel::Honored, false,
        TEXT("Hiding Firstlight corruption. Silenced Sylara. GDD §2.")
    };
    inline const FVNPCDef UnlitMonarch = {
        Leaders::UnlitMonarch, EVNPCType::KeyNPC, EVRaceType::Umbrel,
        TEXT("NoxvaelDepths"), 3, EVStandingLevel::Neutral, false,
        TEXT("Secretly anti-Seraphveil. 6-month protagonist assessment. Alliance NPC. GDD §2.")
    };
    inline const FVNPCDef GreatAlpha = {
        Leaders::GreatAlpha, EVNPCType::KeyNPC, EVRaceType::Ferali,
        TEXT("Maulvast"), 4, EVStandingLevel::Neutral, false,
        TEXT("Elected multi-clan. Preparing for war; no target yet. GDD §2.")
    };

    // ─── GUILD CONTACTS ───────────────────────────────────────────────────────

    inline const FVNPCDef AmberCourtContact    = { GuildContacts::AmberCourtContact,    EVNPCType::GuildContact, EVRaceType::Rimvael,  TEXT("Fraterna"),   1, EVStandingLevel::Neutral, false, TEXT("Amber Court handler. GDD §18.") };
    inline const FVNPCDef CoinVeilContact      = { GuildContacts::CoinVeilContact,      EVNPCType::GuildContact, EVRaceType::Rimvael,  TEXT("Traderna"),   1, EVStandingLevel::Neutral, false, TEXT("Coin & Veil merchant contact. GDD §18.") };
    inline const FVNPCDef HearthpostContact    = { GuildContacts::HearthpostContact,    EVNPCType::GuildContact, EVRaceType::Rimvael,  TEXT("Firstaria"),  0, EVStandingLevel::Neutral, false, TEXT("Hearthpost Firstaria guild contact alias for Pelrath. GDD §18.") };
    inline const FVNPCDef StoneLedgerContact   = { GuildContacts::StoneLedgerContact,   EVNPCType::GuildContact, EVRaceType::Dwarf,    TEXT("Irongate"),   2, EVStandingLevel::Neutral, false, TEXT("Stone Ledger Durmghal contact. GDD §18.") };
    inline const FVNPCDef TidalExchangeContact = { GuildContacts::TidalExchangeContact, EVNPCType::GuildContact, EVRaceType::Maren,    TEXT("Tidegate"),   2, EVStandingLevel::Neutral, false, TEXT("Tidal Exchange Maren contact. GDD §18.") };
    inline const FVNPCDef BloomwatchContact    = { GuildContacts::BloomwatchContact,    EVNPCType::GuildContact, EVRaceType::LuminaeFae,TEXT("Dawnmere"),  3, EVStandingLevel::Neutral, false, TEXT("Bloomwatch Lumaveth contact. GDD §18.") };
    inline const FVNPCDef GrayLampContact      = { GuildContacts::GrayLampContact,      EVNPCType::GuildContact, EVRaceType::Umbrel,   TEXT("Duskfall"),   3, EVStandingLevel::Neutral, false, TEXT("Gray Lamp Noxvael shadow contact. GDD §18.") };
    inline const FVNPCDef WindPostContact      = { GuildContacts::WindPostContact,      EVNPCType::GuildContact, EVRaceType::Aethori,  TEXT("Cloudfall"),  3, EVStandingLevel::Neutral, false, TEXT("Wind Post Aethori air contact. GDD §18.") };
    inline const FVNPCDef PridepostContact     = { GuildContacts::PridepostContact,     EVNPCType::GuildContact, EVRaceType::Ferali,   TEXT("Maulvast"),   4, EVStandingLevel::Neutral, false, TEXT("Pridepost Ferakhul clan contact. GDD §18.") };
    inline const FVNPCDef CinderRegisterContact= { GuildContacts::CinderRegisterContact,EVNPCType::GuildContact, EVRaceType::Embral,   TEXT("Scorchwall"), 4, EVStandingLevel::Neutral, false, TEXT("Cinder Register Embral contact. Silent (side quest). GDD §18.") };

    // ─── SPECIAL NPCs ─────────────────────────────────────────────────────────

    inline const FVNPCDef Fettlewick = {
        Special::Fettlewick, EVNPCType::TravelingMerchant, EVRaceType::Rimvael,
        TEXT(""), 1, EVStandingLevel::Neutral, false,
        TEXT("Traveling merchant. Between-chapter appearances. 20% premium, better trade-in. GDD §20.")
    };
    inline const FVNPCDef Aveth = {
        Special::Aveth, EVNPCType::Generic, EVRaceType::Rimvael,
        TEXT(""), 0, EVStandingLevel::Neutral, false,
        TEXT("Historical Vethran engineer. Memory Stone presence only. Cascade mechanism. GDD §1.")
    };

} // namespace VNPCDefs
