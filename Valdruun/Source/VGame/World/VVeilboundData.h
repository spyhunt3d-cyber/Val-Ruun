#pragma once

#include "CoreMinimal.h"
#include "NPC/VNPCData.h"       // UVNPCData — Veilbound NPCs are regular NPCs with extra fields
#include "VVeilboundData.generated.h"


// =============================================================================
// VEILBOUND RANK ENUM
// =============================================================================

/**
 * How deeply embedded a Veilbound agent is within their kingdom's power structure.
 * Rank determines threat level, dialogue reaction on exposure, and the size of
 * the city standing reward when the player exposes them.
 *
 * GDD § 7 — Veilbound Agents: "Not all Veilbound are malicious; some are simply
 * people who were offered something in a moment of desperation."
 *
 * Phase 44 — Veilbound Detection System
 */
UENUM(BlueprintType)
enum class EVVeilboundRank : uint8
{
    /**
     * Scout — peripheral agent, recent recruit.
     * Typically a commoner or low-rank merchant. Easiest to flip as informant.
     * Exposure reward: small standing bonus. Reaction: frightened, may flee.
     */
    Scout       UMETA(DisplayName = "Scout"),

    /**
     * Cultist — true believer, embedded in a guild, temple, or minor office.
     * More dangerous than a Scout; philosophically committed to the Seraphveil.
     * Exposure reward: moderate standing bonus. Reaction: defiant or flees.
     */
    Cultist     UMETA(DisplayName = "Cultist"),

    /**
     * Knight — field operative with combat training. May guard higher-ranking agents.
     * Often embedded as a city guard captain, mercenary, or arena champion.
     * Exposure reward: significant standing bonus. Reaction: confrontational.
     */
    Knight      UMETA(DisplayName = "Knight"),

    /**
     * Inquisitor — senior Seraphveil operative; handles conversion, silencing threats.
     * Rare and deeply embedded (noble, court adviser, high clergy).
     * Exposure reward: large standing bonus. Reaction: hostile or attempts escape.
     * Example: Lord Veilbound Caerus of Fraterna (GDD § Zone 9).
     */
    Inquisitor  UMETA(DisplayName = "Inquisitor")
};


// =============================================================================
// VEILBOUND DATA ASSET
// =============================================================================

/**
 * UVVeilboundData
 *
 * A DataAsset that extends UVNPCData with Seraphveil infiltration details.
 * Assign one of these to any NPC who is a Veilbound agent.
 *
 * WHAT THIS ADDS ON TOP OF UVNPCData
 * ────────────────────────────────────
 * UVNPCData defines the NPC's identity, schedule, dialogue, and city standing
 * requirements. UVVeilboundData adds the fields the detection system needs:
 *   • Confirmation flag (bIsVeilbound — belt-and-suspenders safety check)
 *   • Agent rank (EVVeilboundRank)
 *   • How long they have been embedded (InfiltrationDepth)
 *   • Their public cover identity (KingdomRole, shown only after detection)
 *   • The quest flag name written to VQuestManager when they are exposed
 *   • The city standing bonus awarded for exposing them
 *
 * KNOWN VEILBOUND AGENTS (GDD § Zones / Political Web)
 * ──────────────────────────────────────────────────────
 *   Fraterna:  Lord Veilbound Caerus (Inquisitor — senior noble, Zone 9 warden)
 *   Fraterna:  Second unnamed noble (rank TBD by designer)
 *   Selmyra:   Two Veilbound agents embedded in the Royal Court
 *   All kingdoms: scattered Scouts and Cultists — Cassin's dossier reveals all
 *   Firstaria: Dovvan (can be flipped to informant via "The Missing Miller" — Quest 2)
 *
 * DETECTION METHODS (handled by UVVeilboundDetectionSystem)
 * ───────────────────────────────────────────────────────────
 *   1. Veilbound Identification Kit (600 UM, Black Market):
 *      Registered Veilbound show a subtle silver shimmer on dialogue portraits.
 *      No explicit label — the player must act through dialogue.
 *
 *   2. Null Scent (Voidtracker Tier-3 passive, NodeID "Voidtracker_T3_NullScent"):
 *      Passively flags Veilbound NPCs in the current zone on the minimap.
 *      Triggers "You sense something wrong nearby" notification.
 *
 *   3. Cassin's dossier (Chapter 3+, story-driven):
 *      Automatically reveals all registered Veilbound identities.
 *
 * EXPOSURE FLOW
 * ──────────────
 * When the player exposes a Veilbound via dialogue:
 *   1. UVVeilboundDetectionSystem::ExposeVeilbound(NPCID) is called.
 *   2. ExposureFlag is written to VQuestManager (value 1).
 *   3. UVCityStanding::ModifyStanding(HomeCity, ExposureStandingReward) is called.
 *   4. OnVeilboundExposed delegate fires — NPC Blueprint switches behavior
 *      (confrontational, flees, or becomes informant depending on rank and quest state).
 *
 * Asset naming: DA_Veilbound_<NPCName> (e.g. DA_Veilbound_LordCaerus)
 * GDD reference: § 7 — Veilbound Agents, § 9 — Political Web
 * Phase 44 — Veilbound Detection System
 */
UCLASS(BlueprintType)
class VGAME_API UVVeilboundData : public UVNPCData
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // VEILBOUND IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Explicit confirmation that this NPC is a Veilbound agent.
     * Always set to true on Veilbound assets — it is a designer-visible
     * safety flag so that accidental asset reuse never silently registers
     * a non-Veilbound NPC with the detection system.
     *
     * UVVeilboundDetectionSystem::RegisterVeilboundNPC() logs a warning
     * and skips registration if this is false.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veilbound")
    bool bIsVeilbound = true;

    /**
     * How deeply committed and dangerous this agent is.
     * Scouts are easy to flip; Inquisitors are confrontational or attempt escape.
     * Affects post-exposure NPC behavior and the size of ExposureStandingReward.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veilbound")
    EVVeilboundRank VeilboundRank = EVVeilboundRank::Scout;

    /**
     * How many in-game years this agent has been embedded in their current role.
     * Used by dialogue writers for flavour ("I have served Fraterna for twelve years")
     * and by Codex entries when the dossier entry is unlocked.
     * Purely informational — no gameplay effect.
     *
     * Valid range: 0–99 (clamp prevents nonsense values in editor).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veilbound",
        meta = (ClampMin = "0", ClampMax = "99"))
    int32 InfiltrationDepth = 1;

    /**
     * The public cover identity this agent presents to the world.
     * Shown only after the player detects them (via kit, Null Scent, or dossier).
     * Example: "Senior Noble of House Caerus" or "Royal Court Adviser".
     *
     * This text is used by VDialogueData at detection-gated dialogue nodes.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Veilbound")
    FText KingdomRole;


    // ─────────────────────────────────────────────────────────────────────
    // EXPOSURE FLAGS & REWARDS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The FName written to VQuestManager::SetFlag() when this NPC is exposed.
     * Convention: "Veilbound_<NPCName>_Exposed" (e.g. "Veilbound_LordCaerus_Exposed").
     * Set this flag name in VQuestManager's documentation as well.
     *
     * A value of NAME_None means this NPC has no story flag on exposure (rare — only
     * for background Scouts with no narrative significance).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure")
    FName ExposureFlag = NAME_None;

    /**
     * How many city standing points the player receives in this NPC's HomeCity
     * when they expose the agent. Applied via UVCityStanding::ModifyStanding().
     *
     * Typical values by rank (designers may adjust per NPC):
     *   Scout:      +3   (minor tip-off)
     *   Cultist:    +6   (meaningful intel)
     *   Knight:     +10  (tactical threat removed)
     *   Inquisitor: +18  (major political victory)
     *
     * Set to 0 for informants who are being protected rather than exposed.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure",
        meta = (ClampMin = "0", ClampMax = "30"))
    int32 ExposureStandingReward = 3;
};
