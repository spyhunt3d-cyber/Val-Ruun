#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"              // EVNPCType, EVRaceType, EVStandingLevel
#include "VNPCSchedule.h"        // UVNPCSchedule
#include "VNPCData.generated.h"

// Forward declarations — full includes in files that use these.
class UVDialogueData;
class UVAmbientDialogueBank;


// =============================================================================
// NPC DATA ASSET
// =============================================================================

/**
 * UVNPCData
 *
 * A DataAsset that defines one named or generic NPC.
 * One asset per unique NPC — covers identity, role, home city, dialogue,
 * schedule, and availability conditions.
 *
 * NAMED NPCs vs GENERIC NPCs
 * ──────────────────────────
 * Named NPCs are story-significant characters with unique dialogue, portraits,
 * and schedules. They persist across sessions and never despawn.
 *
 * Generic NPCs share assets (generic portrait library) and provide ambient
 * world life — merchants shouting wares, farmers, guards. They use placeholder
 * dialogue (short, non-branching one-liners) and are hidden at Night.
 *
 * COMPONENT SETUP (determined by NPCType)
 * ───────────────────────────────────────
 * The Blueprint subclass of AVNPCCharacter creates the correct components:
 *   Shopkeeper / Blacksmith / Alchemist / Runesoul → VShopkeeperComponent
 *   GuildContact                                  → VGuildContactComponent
 *   TravelingMerchant (Fettlewick only)           → Use AVTravelingMerchant subclass
 *   All others                                    → No additional components
 *
 * AVAILABILITY GATING
 * ────────────────────
 * RequiredChapter: NPC does not appear before this chapter. Chapter 0 = always.
 * RequiredStanding: Interact() checks this. Below threshold → NPC gives a cold
 * one-liner and refuses service (does NOT return null — player still interacts).
 * KeyNPC types ignore RequiredStanding entirely.
 *
 * GDD reference: § 7 — City populations, named NPCs
 * Asset naming: DA_NPC_<NPCName> (e.g. DA_NPC_Pelrath, DA_NPC_Fettlewick)
 * Phase 26 — NPC System
 */
UCLASS(BlueprintType)
class VGAME_API UVNPCData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this NPC. Used as the key in VNPCManager's
     * registry and as the condition key for Codex unlock.
     * Convention: PascalCase short name (e.g. "Pelrath", "Fettlewick").
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName NPCID;

    /** Name shown in dialogue headers and interaction prompts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /** One-sentence description for the designer — not shown to the player. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DesignerNote;

    /** The functional role of this NPC. Determines component setup. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVNPCType NPCType = EVNPCType::Generic;

    /**
     * Which race this NPC belongs to.
     * Used by VGenericPortraitLibrary to select the correct portrait pool
     * for generic NPCs, and by Codex unlock conditions for race-based lore.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVRaceType Race = EVRaceType::Rimvael;


    // ─────────────────────────────────────────────────────────────────────
    // LOCATION & AVAILABILITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The city this NPC calls home. Used by VNPCManager::GetNPCsInCity()
     * and by VShopkeeperComponent to look up the local city standing.
     * Use VCityIDs namespace constants (e.g. VCityIDs::Fraterna).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
    FName HomeCity;

    /**
     * The chapter in which this NPC first becomes available.
     * Chapter 0 = available from the start (prologue and beyond).
     * An NPC with RequiredChapter=3 is hidden until Chapter 3 begins.
     * VNPCManager::IsNPCAvailableNow() reads this against the current chapter.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location",
        meta = (ClampMin = "0", ClampMax = "10"))
    int32 RequiredChapter = 0;

    /**
     * Minimum city standing for the player to receive full dialogue and service.
     * Neutral (2) is the default — available to all players by default.
     * If the player's standing is below this, the NPC gives a cold refusal line.
     *
     * KeyNPC types are exempt — they always interact fully regardless of standing.
     * GDD § 7 — "NPCs react to city reputation."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
    EVStandingLevel RequiredStanding = EVStandingLevel::Neutral;


    // ─────────────────────────────────────────────────────────────────────
    // DIALOGUE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The default dialogue asset used when the player interacts with this NPC.
     * NPCs can have different DialogueData per chapter (the Blueprint subclass
     * of AVNPCCharacter selects the correct asset based on quest flags).
     * A null DialogueData causes the NPC to log a warning and skip interaction.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    TObjectPtr<UVDialogueData> DialogueData;

    /**
     * Dialogue used when the player's city standing is below RequiredStanding.
     * If null, the NPC plays DialogueData but ignores shop/guild/quest access.
     * Design intent: a cold "I don't deal with outsiders" tone.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    TObjectPtr<UVDialogueData> LowStandingDialogue;

    /**
     * Optional ambient dialogue bank for generic NPCs (shopkeepers, guards, townsfolk).
     * If set, interaction plays a weighted-random one-liner via VBanterWidget
     * instead of opening the full VDialogueManager screen.
     * Named NPCs with real dialogue trees: leave null.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    TObjectPtr<UVAmbientDialogueBank> AmbientDialogueBank;


    // ─────────────────────────────────────────────────────────────────────
    // SCHEDULE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Daily schedule defining where this NPC moves at each time zone.
     * Null means the NPC has no schedule — it stays at its spawn point.
     * Generic NPCs may share a single schedule asset (e.g. DA_NPCSched_Generic_Market).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule")
    TObjectPtr<UVNPCSchedule> Schedule;
};
