#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "VTypes.h"
#include "Companions/VCompanionData.h"     // EVApprovalTier
#include "Quests/VUnveiledRankManager.h"   // EVUnveiledRank
#include "World/VTimeSubsystem.h"          // EVTimeZone
#include "World/VNullAnchorData.h"         // EVAnchorState
#include "VBlueprintQueryLibrary.generated.h"

// Forward declarations for types used in return values or parameters.
class UVSkillTree;


/**
 * UVBlueprintQueryLibrary
 *
 * Static BlueprintPure query functions for reading game state from Blueprint.
 *
 * WHAT IT DOES
 * ─────────────
 * These are read-only accessors — no side effects, no state changes.
 * They each find the relevant subsystem and return the requested value.
 * Blueprint can call them in pure function nodes (no execution pin required).
 *
 * WHY PURE
 * ─────────
 * BlueprintPure = no execution pin = Blueprint graph wires them directly into
 * condition checks and display bindings without cluttering the execution flow.
 * This is the UE5 pattern for "getter" functions.
 *
 * SAFE FALLBACKS
 * ──────────────
 * All functions return a safe default if the subsystem is not found:
 *   - bool  → false
 *   - int32 → 0
 *   - float → 0.0f
 *   - FName → NAME_None
 *   - enum  → first enum value (None / Unknown / etc.)
 *
 * GDD reference: Phase 59 — Blueprint Event Hook Library
 */
UCLASS()
class VGAME_API UVBlueprintQueryLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:

    // =========================================================================
    // COMBAT STATE
    // =========================================================================

    /**
     * Returns true if a combat encounter is currently active.
     * Reads from VGameFlowManager to check the current game flow state.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsInCombat(const UObject* WorldContextObject);

    /**
     * Returns the display name of the character whose turn it currently is.
     * Returns NAME_None between turns or outside of combat.
     * Reads from VCombatComponent on the current turn-owner.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static FName GetCurrentTurnCharacterName(const UObject* WorldContextObject);

    /**
     * Returns true if it is currently a player-controlled character's turn.
     * Returns false during enemy turns or outside of combat.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsPlayerTurn(const UObject* WorldContextObject);


    // =========================================================================
    // WORLD STATE
    // =========================================================================

    /**
     * Returns the FName ID of the zone the party is currently in.
     * Returns NAME_None before the first zone transition.
     * Safe to call at any time.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static FName GetCurrentZoneID(const UObject* WorldContextObject);

    /**
     * Returns true if the current zone has no enemy encounters and no Nullrift damage.
     * Cities and inn interiors always return true.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsCurrentZoneSafe(const UObject* WorldContextObject);

    /**
     * Returns the EVKingdom enum value for the current zone's kingdom.
     * Returns EVKingdom::None for unclaimed zones.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static EVKingdom GetCurrentKingdom(const UObject* WorldContextObject);

    /**
     * Returns the current time of day as a float in [0.0, 1.0].
     * 0.0 = midnight, 0.25 = 6 AM, 0.5 = noon, 0.75 = 6 PM.
     * Returns 0.0 if VTimeSubsystem is not found.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static float GetTimeOfDay(const UObject* WorldContextObject);

    /**
     * Returns the current time zone enum (Dawn / Day / Dusk / Night).
     * Returns EVTimeZone::Dawn as fallback.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static EVTimeZone GetCurrentTimeZone(const UObject* WorldContextObject);

    /**
     * Returns the current in-game day number (1-based, increments every real 24 minutes).
     * Returns 1 as fallback.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetCurrentDayNumber(const UObject* WorldContextObject);

    /**
     * Returns true while the party is on an active traversal path.
     * Reads bIsTraversing from UVGameEventDispatcher.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsTraversing(const UObject* WorldContextObject);

    /**
     * Returns true while the party is submerged underwater.
     * Reads bIsUnderwater from UVGameEventDispatcher.
     * Always false when IsTraversing() is false.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsUnderwater(const UObject* WorldContextObject);

    /**
     * Returns the Nullrift corruption level for the given zone [0.0, 1.0].
     * 0.0 = clean, 1.0 = fully corrupted. Returns 0.0 if zone not found.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static float GetNullriftLevel(const UObject* WorldContextObject, FName ZoneID);

    /**
     * Returns the state of a named Null Anchor.
     * Returns EVAnchorState::Unknown if the anchor is not registered.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static EVAnchorState GetAnchorState(const UObject* WorldContextObject, FName AnchorID);


    // =========================================================================
    // PROTAGONIST
    // =========================================================================

    /**
     * Returns the protagonist's current level (1–30 standard, 1–50 NG+).
     * Returns 1 as fallback.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Protagonist",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetProtagonistLevel(const UObject* WorldContextObject);

    /**
     * Returns the name the player entered at character creation.
     * Returns an empty FName before creation completes.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Protagonist",
        meta = (WorldContext = "WorldContextObject"))
    static FName GetProtagonistName(const UObject* WorldContextObject);

    /**
     * Returns the protagonist's chosen class type.
     * Returns EVClassType::Ruinedge as fallback before creation completes.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Protagonist",
        meta = (WorldContext = "WorldContextObject"))
    static EVClassType GetProtagonistClass(const UObject* WorldContextObject);

    /**
     * Returns the protagonist's primary race type.
     * Returns EVRaceType::Rimvael as fallback before creation completes.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Protagonist",
        meta = (WorldContext = "WorldContextObject"))
    static EVRaceType GetProtagonistRace(const UObject* WorldContextObject);

    /**
     * Returns the protagonist's available unspent skill points.
     * Returns 0 as fallback.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Protagonist",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetAvailableSkillPoints(const UObject* WorldContextObject);

    /**
     * Returns true if the given skill node is permanently unlocked in the provided tree.
     *
     * IMPORTANT — pass UVSkillTree* directly from context (e.g. the Character Page widget
     * already holds it). This function cannot retrieve the tree on its own because
     * UVSkillTree is a UObject held per-character, not a subsystem.
     *
     * @param SkillTree  The character's class skill tree. Pass null to get false.
     * @param NodeID     FName ID of the skill node (e.g. "Ruinedge_T1_Cleave").
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Protagonist",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsSkillUnlocked(const UObject* WorldContextObject,
                                 UVSkillTree* SkillTree, FName NodeID);

    /**
     * Returns true if the protagonist's shadow has been resolved.
     * False = still a nameless silhouette; true = named character.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Protagonist",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsProtagonistRevealed(const UObject* WorldContextObject);


    // =========================================================================
    // CURRENCY
    // =========================================================================

    /**
     * Returns the player's current gold balance.
     * Returns 0 if VCurrencyManager is not found.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Economy",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetPlayerGold(const UObject* WorldContextObject);

    /**
     * Returns true if the player can afford the given gold cost.
     * Reads from VCurrencyManager::CanAfford.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Economy",
        meta = (WorldContext = "WorldContextObject"))
    static bool CanAfford(const UObject* WorldContextObject, int32 GoldCost);

    /**
     * Returns the player's current Unveiled Marks balance.
     * Returns 0 if VCurrencyManager is not found.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Economy",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetUnveiledMarks(const UObject* WorldContextObject);

    /**
     * Returns the player's current Unveiled Rank (Iron / Bronze / Silver / etc.).
     * Returns EVUnveiledRank::Unranked as fallback.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Economy",
        meta = (WorldContext = "WorldContextObject"))
    static EVUnveiledRank GetUnveiledRank(const UObject* WorldContextObject);


    // =========================================================================
    // COMPANIONS
    // =========================================================================

    /**
     * Returns true if the companion has been recruited to the roster.
     * @param CompanionID  FName from VCompanionIDs (e.g. VCompanionIDs::Keth).
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Companions",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsCompanionRecruited(const UObject* WorldContextObject, FName CompanionID);

    /**
     * Returns true if the companion is in the active party (not just on the bench).
     * @param CompanionID  FName from VCompanionIDs.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Companions",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsCompanionInParty(const UObject* WorldContextObject, FName CompanionID);

    /**
     * Returns the companion's raw approval value (0–100).
     * Returns 0 if the companion is not recruited.
     * @param CompanionID  FName from VCompanionIDs.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Companions",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetCompanionApproval(const UObject* WorldContextObject, FName CompanionID);

    /**
     * Returns the companion's approval tier (Stranger / Friendly / Trusted / Bond / Devoted).
     * Returns the first tier as fallback.
     * @param CompanionID  FName from VCompanionIDs.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Companions",
        meta = (WorldContext = "WorldContextObject"))
    static EVApprovalTier GetCompanionApprovalTier(const UObject* WorldContextObject,
                                                    FName CompanionID);


    // =========================================================================
    // QUESTS & STORY
    // =========================================================================

    /**
     * Returns true if the quest is in the Completed state.
     * @param QuestID  FName from VQuestIDs namespace.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Quests",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsQuestComplete(const UObject* WorldContextObject, FName QuestID);

    /**
     * Returns the integer value of a named quest/story flag.
     * Returns 0 for flags that have never been set.
     * @param FlagName  The flag key (e.g. "CascadeComplete", "KaelEmberObtained").
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Quests",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetQuestFlag(const UObject* WorldContextObject, FName FlagName);

    /**
     * Returns the current chapter index (0 = Prologue, 9 = Finale).
     * Reads the chapter from VQuestManager's DecisionFlags.
     * Returns 0 as fallback.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Quests",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetCurrentChapterIndex(const UObject* WorldContextObject);

    /**
     * Returns the standing level with the named city.
     * Returns EVStandingLevel::Neutral as fallback.
     * @param CityID  FName from VCityIDs namespace (e.g. VCityIDs::Firstaria).
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|Quests",
        meta = (WorldContext = "WorldContextObject"))
    static EVStandingLevel GetCityStanding(const UObject* WorldContextObject, FName CityID);


    // =========================================================================
    // WORLD RESOURCES
    // =========================================================================

    /**
     * Returns the current number of Waystone charges (0 to max).
     * Returns 0 if VWaystoneSubsystem is not found.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetWaystoneCharges(const UObject* WorldContextObject);

    /**
     * Returns the number of Memory Stones the player has collected.
     * Returns 0 if VMemoryStoneManager is not found.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static int32 GetMemoryStoneCount(const UObject* WorldContextObject);

    /**
     * Returns true if the player is on a New Game Plus run.
     * Reads from VNewGamePlusManager::IsNewGamePlus().
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsNewGamePlus(const UObject* WorldContextObject);

    /**
     * Returns true if all 4 True Ending conditions are satisfied.
     * Reads from VTrueEndingTracker::IsTrueEndingUnlocked().
     * This is the same check the Cascade Finale screen uses for the secret route.
     */
    UFUNCTION(BlueprintPure, Category = "Valdruun|Query|World",
        meta = (WorldContext = "WorldContextObject"))
    static bool IsTrueEndingUnlocked(const UObject* WorldContextObject);
};
