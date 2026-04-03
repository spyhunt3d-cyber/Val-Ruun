#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VVeilboundData.h"                   // UVVeilboundData, EVVeilboundRank
#include "VVeilboundDetectionSystem.generated.h"

// Forward declarations — full includes in the .cpp.
class UVInventoryComponent;
class UVSkillTree;
class UVQuestManager;
class UVCityStanding;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Fired when the player exposes a Veilbound NPC through dialogue.
 * NPC Blueprint subclasses listen to this to switch behaviour
 * (confrontational, flee, or flip to informant).
 *
 * @param NPCID   The exposed NPC's identifier (matches UVNPCData::NPCID).
 * @param Rank    The agent's rank — drives which behaviour branch to pick.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnVeilboundExposed,
    FName, NPCID,
    EVVeilboundRank, Rank);

/**
 * Fired when Cassin's dossier is revealed (Chapter 3+), surfacing all
 * registered Veilbound identities at once.
 * VMapRevealManager and VMinimapWidget listen to refresh their state.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnDossierRevealed);


// =============================================================================
// VEILBOUND DETECTION SYSTEM
// =============================================================================

/**
 * UVVeilboundDetectionSystem
 *
 * A UGameInstanceSubsystem that tracks all registered Veilbound NPCs and
 * manages three detection methods, plus the exposure pipeline when the player
 * acts on that knowledge through dialogue.
 *
 * WHAT THIS MANAGES
 * ──────────────────
 * Registration:  All Veilbound data assets are registered at world-setup time
 *                (or on NPC spawn). The system indexes them by NPCID.
 *
 * Detection:     Three methods determine whether the player can currently
 *                "see" that an NPC is Veilbound:
 *
 *   Method 1 — Veilbound Identification Kit (item, 600 UM, Black Market):
 *     Call IsKitDetectionActive(Inventory) to check.
 *     When active, dialogue portrait system shows a subtle silver shimmer
 *     on Veilbound NPCs. No explicit label — player acts on visual intel.
 *     Checked via VInventoryComponent::HasItem("VeilboundIdentificationKit").
 *
 *   Method 2 — Null Scent passive (Voidtracker Tier 3, "Voidtracker_T3_NullScent"):
 *     Call IsNullScentActive(SkillTree) to check.
 *     When active, all Veilbound in the player's current city are returned by
 *     GetVeilboundNPCIDsInCity() for minimap marker logic.
 *     Triggers "You sense something wrong nearby" notification at zone entry
 *     if any Veilbound agents are present.
 *     Checked via VSkillTree::IsNodeUnlocked("Voidtracker_T3_NullScent").
 *
 *   Method 3 — Cassin's dossier (Chapter 3+ story event):
 *     Call SetDossierRevealed() from the chapter/story system once the dossier
 *     quest completes. IsDossierRevealed() returns true thereafter and all
 *     registered Veilbound are considered fully identified.
 *
 * Exposure:      When the player exposes an agent via dialogue choice:
 *     1. Call ExposeVeilbound(NPCID) — writes ExposureFlag to VQuestManager,
 *        applies ExposureStandingReward to VCityStanding, marks NPCID as exposed.
 *     2. OnVeilboundExposed fires — NPC Blueprint handles behaviour switch.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create BP_VVeilboundDetectionSystem (child of this class).
 * Populate AllVeilboundData in class defaults with every DA_Veilbound_* asset.
 * The subsystem self-registers on Initialize(); no other setup needed.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager serializes the ExposedVeilboundIDs set and bDossierRevealed.
 * AllVeilboundData is re-read from class defaults on each session start.
 *
 * GDD reference:       § 7 — Veilbound Agents, § 9 — Political Web
 * ARCHITECTURE.md ref: § 6 — VVeilboundDetectionSystem
 * Phase 44 — Veilbound Detection System
 */
UCLASS()
class VGAME_API UVVeilboundDetectionSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Registers all assets from AllVeilboundData into the runtime lookup map.
     * Called automatically by the engine when the game instance starts.
     * VSaveManager restores exposed state and dossier flag via RestoreFromSaveData().
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // SETUP (Designer-assigned data)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All Veilbound agent data assets for the entire game.
     * Assign every DA_Veilbound_* asset here in the Blueprint subclass defaults.
     * Initialize() indexes these into VeilboundRegistry for O(1) lookup.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setup")
    TArray<TObjectPtr<UVVeilboundData>> AllVeilboundData;


    // ─────────────────────────────────────────────────────────────────────
    // REGISTRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a single Veilbound NPC with the detection system.
     * Called by Initialize() for each entry in AllVeilboundData.
     * Can also be called at NPC spawn time if the NPC is dynamically loaded.
     *
     * Logs a warning and skips if Data is null or Data->bIsVeilbound is false —
     * prevents accidental registration of non-Veilbound NPCs.
     *
     * @param Data  The Veilbound data asset to register. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Veilbound Detection")
    void RegisterVeilboundNPC(UVVeilboundData* Data);

    /**
     * Returns true if a Veilbound NPC with this ID has been registered.
     * Useful as a guard in dialogue Blueprints before calling detection queries.
     *
     * @param NPCID  The NPC identifier to check (matches UVNPCData::NPCID).
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    bool IsVeilboundRegistered(FName NPCID) const;

    /**
     * Returns the data asset for a registered Veilbound NPC, or nullptr if
     * the NPC has not been registered.
     *
     * @param NPCID  The NPC identifier to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    UVVeilboundData* GetVeilboundData(FName NPCID) const;


    // ─────────────────────────────────────────────────────────────────────
    // DETECTION METHOD 1 — Veilbound Identification Kit
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player currently possesses the Veilbound Identification
     * Kit ("VeilboundIdentificationKit" ItemID, 600 UM from the Black Market).
     *
     * When true, dialogue portrait Blueprints should apply a subtle silver shimmer
     * to any NPC whose NPCID is registered in this system. Do NOT show a text label —
     * the player must read the visual and act through dialogue choices.
     *
     * @param Inventory  The protagonist's VInventoryComponent. Must not be null.
     * @return           True if "VeilboundIdentificationKit" is in the inventory.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    bool IsKitDetectionActive(const UVInventoryComponent* Inventory) const;


    // ─────────────────────────────────────────────────────────────────────
    // DETECTION METHOD 2 — Null Scent (Voidtracker Tier-3 Passive)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the protagonist has unlocked the Null Scent passive skill
     * (NodeID "Voidtracker_T3_NullScent", Voidtracker Tier 3).
     *
     * When true, GetVeilboundNPCIDsInCity() returns NPCs the minimap system
     * should mark, and the zone-entry notification "You sense something wrong
     * nearby" should fire if any Veilbound are present in the zone.
     *
     * @param SkillTree  The protagonist's VSkillTree component. Must not be null.
     * @return           True if "Voidtracker_T3_NullScent" is unlocked.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    bool IsNullScentActive(const UVSkillTree* SkillTree) const;

    /**
     * Returns the NPCID for every registered Veilbound NPC whose HomeCity
     * matches the given city ID.
     *
     * Used by the minimap system when Null Scent is active to place subtle
     * detection markers. Also used to decide whether to show the zone-entry
     * notification when entering a city.
     *
     * @param CityID  The city FName (from VCityIDs namespace in VTypes.h).
     * @return        Array of NPCID FNames present in that city.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    TArray<FName> GetVeilboundNPCIDsInCity(FName CityID) const;


    // ─────────────────────────────────────────────────────────────────────
    // DETECTION METHOD 3 — Cassin's Dossier (Story Revelation)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Mark Cassin's dossier as revealed, automatically identifying all registered
     * Veilbound agents. Call this from the story system when the dossier quest
     * completes (Chapter 3+).
     *
     * After this call, IsVeilboundDetectable() returns true for every registered
     * NPC regardless of kit or Null Scent status.
     * Broadcasts OnDossierRevealed so VMapRevealManager and VMinimapWidget can refresh.
     */
    UFUNCTION(BlueprintCallable, Category = "Veilbound Detection")
    void SetDossierRevealed();

    /**
     * Returns true if Cassin's dossier has been revealed this session.
     * Once true, all registered Veilbound identities are considered known.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    bool IsDossierRevealed() const;


    // ─────────────────────────────────────────────────────────────────────
    // COMBINED DETECTION QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player can currently detect that this NPC is Veilbound,
     * considering all three detection methods together.
     *
     * True when ANY of the following hold:
     *   1. IsDossierRevealed() — Cassin's dossier always supersedes
     *   2. IsKitDetectionActive(Inventory) AND IsVeilboundRegistered(NPCID)
     *   3. IsNullScentActive(SkillTree) AND NPC's HomeCity == CurrentCityID
     *
     * Pass nullptr for Inventory or SkillTree to skip those checks
     * (e.g. if querying before the protagonist exists).
     *
     * @param NPCID         The NPC to check.
     * @param Inventory     Protagonist's inventory component (may be null).
     * @param SkillTree     Protagonist's skill tree component (may be null).
     * @param CurrentCityID The city the player is currently in (for Null Scent).
     * @return              True if the NPC is detectable by any active method.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    bool IsVeilboundDetectable(FName NPCID,
                               const UVInventoryComponent* Inventory,
                               const UVSkillTree* SkillTree,
                               FName CurrentCityID) const;


    // ─────────────────────────────────────────────────────────────────────
    // EXPOSURE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player has already exposed this Veilbound NPC through
     * a dialogue choice. Use this to gate post-exposure dialogue branches.
     *
     * @param NPCID  The NPC to check.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    bool IsVeilboundExposed(FName NPCID) const;

    /**
     * Expose a Veilbound NPC — call this from a dialogue action node when the
     * player makes the choice to confront or report the agent.
     *
     * Side effects (all applied in order):
     *   1. NPCID is added to ExposedVeilboundIDs.
     *   2. ExposureFlag (from UVVeilboundData) is written to VQuestManager (value 1).
     *      Skipped if ExposureFlag == NAME_None (background Scouts with no story flag).
     *   3. ExposureStandingReward is applied to the NPC's HomeCity via VCityStanding.
     *      Skipped if the reward is 0 (informant-flip path).
     *   4. OnVeilboundExposed(NPCID, Rank) delegate fires so the NPC Blueprint
     *      can switch to confrontational, flee, or informant behaviour.
     *
     * No-op (with a logged warning) if NPCID is not registered or is already exposed.
     *
     * @param NPCID  The NPC being exposed. Must be registered.
     */
    UFUNCTION(BlueprintCallable, Category = "Veilbound Detection")
    void ExposeVeilbound(FName NPCID);


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the set of all currently exposed Veilbound NPC IDs for serialization.
     * VSaveManager calls this when writing the save file.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    TArray<FName> GetExposedNPCIDs() const;

    /**
     * Restore detection state from a save file.
     * Called by VSaveManager when loading a game.
     * Does NOT re-register data assets — Initialize() handles that on startup.
     *
     * @param SavedExposedIDs    The set of NPCIDs that were already exposed at save time.
     * @param bSavedDossier      Whether Cassin's dossier had been revealed at save time.
     */
    UFUNCTION(BlueprintCallable, Category = "Veilbound Detection")
    void RestoreFromSaveData(const TArray<FName>& SavedExposedIDs, bool bSavedDossier);


    // ─────────────────────────────────────────────────────────────────────
    // DETECTION METHOD 4 — Glimmerborn Racial Passive (Phase 52)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Enable passive detection for the Glimmerborn half-race passive.
     * Glimmerborn Phase 1: the protagonist can see all hidden and invisible entities.
     *
     * Called by UVHalfRacePassiveManager::InitializePassives() when the half-race
     * is Glimmerborn and Phase 1 activates (at character creation).
     *
     * When active, IsPassiveDetectionActive() returns true, and
     * IsVeilboundDetectable() factors this in as an additional detection method.
     * Passive detection persists for the entire game session — it is never removed.
     */
    UFUNCTION(BlueprintCallable, Category = "Veilbound Detection")
    void EnablePassiveDetection();

    /**
     * Returns true if Glimmerborn passive detection is currently active.
     * When true, the protagonist can see all hidden/invisible entities, including
     * Veilbound NPCs, regardless of other detection methods.
     *
     * Read by dialogue portrait Blueprints and the minimap to determine
     * whether to show Veilbound indicators without requiring a kit or dossier.
     */
    UFUNCTION(BlueprintPure, Category = "Veilbound Detection")
    bool IsPassiveDetectionActive() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when a Veilbound NPC is exposed via ExposeVeilbound().
     * NPC Blueprints bind to this to trigger confrontational / flee / informant
     * behaviour. VMinimapWidget listens to remove the detection marker.
     */
    UPROPERTY(BlueprintAssignable, Category = "Veilbound Detection")
    FVOnVeilboundExposed OnVeilboundExposed;

    /**
     * Fired when Cassin's dossier is revealed (SetDossierRevealed()).
     * VMapRevealManager and VMinimapWidget bind to this to refresh Veilbound markers.
     */
    UPROPERTY(BlueprintAssignable, Category = "Veilbound Detection")
    FVOnDossierRevealed OnDossierRevealed;


private:

    /**
     * Runtime lookup map: NPCID → Veilbound data asset.
     * Populated in Initialize() from AllVeilboundData.
     * Not serialized — rebuilt from AllVeilboundData on every session start.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVVeilboundData>> VeilboundRegistry;

    /**
     * Set of NPCIDs the player has exposed through dialogue choices.
     * Serialized by VSaveManager alongside decision flags.
     */
    UPROPERTY()
    TSet<FName> ExposedVeilboundIDs;

    /**
     * True once Cassin's dossier has been revealed (Chapter 3+ story event).
     * When true, every registered Veilbound is considered identified.
     * Serialized by VSaveManager.
     */
    UPROPERTY()
    bool bDossierRevealed = false;

    /**
     * True when the Glimmerborn half-race passive is active (Phase 52).
     * Set by EnablePassiveDetection() — never cleared once set.
     * When true, all registered Veilbound entities are detectable.
     * Not serialized — re-established when HalfRacePassiveManager initializes.
     */
    UPROPERTY()
    bool bPassiveDetectionActive = false;
};
