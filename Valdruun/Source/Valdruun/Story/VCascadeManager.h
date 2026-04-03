#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VCascadeTeamData.h"
#include "VCascadeManager.generated.h"


// Forward declarations
class UVNullAnchorManager;
class UVCompanionManager;
class UVQuestManager;
class UVSaveManager;
class UVAudioManager;
class UVSevenfoldTracker;
class UVValdruunSaveGame;
class UVTrueEndingTracker;


// =============================================================================
// CASCADE PHASE ENUM
// =============================================================================

/**
 * EVCascadePhase
 *
 * Tracks which stage of the Cascade finale the game is currently in.
 * VCascadeWidget reads this to show the correct UI state.
 * Phases only advance forward.
 *
 * Phase 40 — Cascade Finale System
 */
UENUM(BlueprintType)
enum class EVCascadePhase : uint8
{
    /**
     * Player is assigning companions and NPC allies to the 8 non-player teams.
     * VCascadeWidget is open and interactive.
     */
    Planning    UMETA(DisplayName = "Planning"),

    /**
     * Player has confirmed assignments. The nine simultaneous assaults are
     * in progress. VCascadeWidget shows team status indicators.
     * Success/failure is resolved during this phase.
     */
    Executing   UMETA(DisplayName = "Executing"),

    /**
     * Standard ending — not all 8 NPC teams succeeded.
     * Sevenfold Motif notes 1–6 fire. The Nullrift is pushed back but not
     * fully purged — setting up a sequel hook.
     */
    Complete    UMETA(DisplayName = "Complete"),

    /**
     * True Ending — all 8 NPC teams succeeded, True Ending conditions met.
     * All 7 Sevenfold Motif notes fire (the complete phrase).
     * The Nullrift is permanently destroyed across all zones.
     */
    TrueEnding  UMETA(DisplayName = "True Ending")
};


// =============================================================================
// TEAM ASSIGNMENT RUNTIME STRUCT
// =============================================================================

/**
 * FVCascadeTeamAssignment
 *
 * Runtime state for one team during the Cascade — stores the player's
 * companion/NPC assignment choices and the resolved success result.
 * Owned by VCascadeManager::TeamAssignments TArray.
 *
 * Phase 40 — Cascade Finale System
 */
USTRUCT(BlueprintType)
struct FVCascadeTeamAssignment
{
    GENERATED_BODY()

    /** The team data asset (identity, target anchor, difficulty). */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    TObjectPtr<UVCascadeTeamData> TeamData;

    /**
     * The companion assigned to this team by the player, or NAME_None.
     * Only one companion slot per team — companions are a finite resource.
     * The player cannot assign a companion to both their own team and another team.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    FName AssignedCompanionID;

    /**
     * Additional NPC allies the player has assigned (from the available pool).
     * Separate from PreassignedNPCAllyIDs on the DataAsset — these are
     * optional extras the player can drag to teams from the bench panel.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    TArray<FName> AssignedNPCAllyIDs;

    /**
     * Calculated success probability [0,1] — refreshed every time the player
     * changes an assignment. Shown in the team card as a percentage.
     * Always 1.0 for bIsPlayerTeam teams.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    float CachedSuccessChance = 0.0f;

    /**
     * True after ExecuteCascade() resolves this team's outcome.
     * Teams fail by default (false) until the RNG roll is resolved.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    bool bSucceeded = false;

    /** Default constructor — leaves all fields at safe defaults. */
    FVCascadeTeamAssignment() = default;

    /** Convenience constructor used by VCascadeManager::BuildTeamAssignments(). */
    explicit FVCascadeTeamAssignment(UVCascadeTeamData* InTeamData)
        : TeamData(InTeamData)
    {}
};


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Fired when any team's assignment or cached success chance changes.
 * VCascadeWidget binds this to refresh team cards in real time.
 * @param TeamID   The team whose assignment changed (1–9).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FVOnCascadeTeamAssignmentChanged,
    int32, TeamID);

/**
 * Fired when VCascadeManager advances to a new cascade phase.
 * @param NewPhase   The phase just entered.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FVOnCascadePhaseChanged,
    EVCascadePhase, NewPhase);

/**
 * Fired for each team when ExecuteCascade() resolves their outcome.
 * @param TeamID     Which team's result just resolved.
 * @param bSucceeded Whether this team destroyed their anchor.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnCascadeTeamResultResolved,
    int32, TeamID,
    bool, bSucceeded);

/**
 * Fired once after all 9 teams are resolved, passing the overall ending type.
 * VCascadeWidget uses this to drive the ending cinematic sequence.
 * @param bIsTrueEnding   True if all True Ending conditions were met.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FVOnCascadeComplete,
    bool, bIsTrueEnding);


// =============================================================================
// CASCADE MANAGER — GAME INSTANCE SUBSYSTEM
// =============================================================================

/**
 * UVCascadeManager
 *
 * Orchestrates the Cascade Finale — the game's climax where nine teams
 * simultaneously assault the nine Null Anchors across Valdruun.
 *
 * PLANNING PHASE
 * ──────────────
 * The player assigns companions and NPC allies to 8 NPC teams. Team 1 (player)
 * always targets The Hush and always succeeds. Assignments affect each NPC team's
 * success probability.
 *
 * SUCCESS FORMULA (per NPC team)
 * ──────────────────────────────
 *   BaseChance    = 1.0 - TeamData->BaseDifficulty
 *   CompanionBonus = CascadeCompanionBonus (0.25) if companion assigned
 *   ElementBonus   = CascadeAnchorElementMatchBonus (0.20) if companion's class
 *                    element matches TeamData->RecommendedElement
 *   FinalChance    = Clamp(BaseChance + CompanionBonus + ElementBonus,
 *                          CascadeMinSuccessChance (0.35), 1.0)
 *
 * TRUE ENDING CONDITIONS (all must be true)
 * ───────────────────────────────────────────
 *   1. IsTrueEndingEligible() — all 8 NPC teams succeeded their assaults
 *   2. Player has KaelsEmber item in inventory ("KaelsEmber" FName)
 *   3. BondCompanionCount >= 2 (companions with approval ≥ Bond threshold)
 *   4. Quest flag "DossierDeliveredToCoalition" is set (NOT to a single government)
 *
 * SEVENFOLD MOTIF
 * ────────────────
 *   Standard Ending: fires notes 1–6 (the incomplete phrase, a lingering question)
 *   True Ending:     fires notes 1–7 (the complete phrase, full resolution)
 *   VSevenfoldTracker::NotifyMotifComplete(bAllSeven) handles the audio cue.
 *
 * BLUEPRINT SETUP
 * ─────────────────
 * Create BP_VCascadeManager (child of UVCascadeManager).
 * Assign all 9 DA_CascadeTeam_* assets to AllTeamDataAssets in class defaults.
 * Bind VNullAnchorManager::OnAllAnchorsDestroyed to StartCascadePlanning() or
 * check IsCascadeUnlocked() from the pause menu "Prepare for the Cascade" option.
 *
 * GDD reference: § 10 — The Cascade Finale
 * Phase 40 — Cascade Finale System
 */
UCLASS()
class VALDRUUN_API UVCascadeManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /** Caches subsystem refs; builds team assignment list from AllTeamDataAssets. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Clears team assignments and cached refs. */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // DATA ASSET ARRAY — ASSIGN IN BP CLASS DEFAULTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All 9 DA_CascadeTeam_* DataAssets, in TeamID order (1–9).
     * Initialize() builds TeamAssignments from this array.
     * Logs an error if the count is not exactly 9 or if TeamIDs are not contiguous.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cascade")
    TArray<TObjectPtr<UVCascadeTeamData>> AllTeamDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // PLANNING API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Opens the Cascade planning phase. Resets all assignments to unassigned,
     * recalculates success chances, advances CurrentPhase to Planning,
     * and fires OnCascadePhaseChanged(Planning).
     *
     * Call this when the player chooses "Plan the Cascade" from the pause menu
     * or when VNullAnchorManager::OnAllAnchorsDestroyed fires (auto-trigger).
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade|Planning")
    void StartCascadePlanning();

    /**
     * Assigns a companion from the player's roster to the specified NPC team.
     * The same companion cannot be on two teams simultaneously — attempting to
     * assign an already-assigned companion to a different team first removes
     * them from their current team (swap behavior).
     *
     * @param TeamID       The target NPC team (2–8). Team 1 and 9 have fixed assignments.
     * @param CompanionID  FName companion ID. NAME_None = unassign current companion.
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade|Planning")
    void AssignCompanionToTeam(int32 TeamID, FName CompanionID);

    /**
     * Assigns an optional NPC ally to the specified team.
     * NPC allies supplement (but don't replace) companion assignments.
     * The same NPC can only be assigned to one team at a time.
     *
     * @param TeamID    The target team (1–9).
     * @param NPCID     FName NPC ID. NAME_None is invalid — use RemoveNPCAllyFromTeam.
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade|Planning")
    void AssignNPCAllyToTeam(int32 TeamID, FName NPCID);

    /**
     * Removes an NPC ally assignment from the specified team.
     * No-op if the NPC is not assigned to that team.
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade|Planning")
    void RemoveNPCAllyFromTeam(int32 TeamID, FName NPCID);

    /**
     * Confirms the current team assignments and begins the Cascade execution.
     * Advances CurrentPhase to Executing, fires OnCascadePhaseChanged(Executing).
     * Calls ExecuteCascade() internally to resolve all team outcomes.
     *
     * No validation is required — the player may confirm with any assignment state,
     * even if some teams have no companion assigned (lower success chance is valid).
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade|Planning")
    void ConfirmCascadeAssignments();

    /**
     * Recalculates and caches the success chance for the given team.
     * Called internally on every AssignCompanionToTeam / AssignNPCAllyToTeam call.
     * Blueprint can also call this explicitly if companion stats change.
     *
     * @param TeamID   1–9. No-op for Team 1 (player, always 1.0).
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade|Planning")
    void RecalculateTeamSuccessChance(int32 TeamID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns all 9 team assignments in TeamID order.
     * VCascadeWidget iterates this to build the team card list.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    const TArray<FVCascadeTeamAssignment>& GetAllTeamAssignments() const
    {
        return TeamAssignments;
    }

    /**
     * Returns the assignment for the given TeamID, or a default empty struct
     * if the TeamID is out of range.
     *
     * @param TeamID   1–9.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    FVCascadeTeamAssignment GetTeamAssignment(int32 TeamID) const;

    /**
     * Returns the current cascade phase (Planning/Executing/Complete/TrueEnding).
     * VCascadeWidget reads this to show the correct UI state.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    EVCascadePhase GetCurrentPhase() const { return CurrentPhase; }

    /**
     * Returns true if the player has met all prerequisites to trigger the Cascade:
     *   - All 9 anchors are at Destroyed state
     *   (Anchors are fully destroyed during the planning phase — the Cascade assault
     *    is the final story beat, not a prerequisite for destroying anchors.)
     *
     * This check gates the "Plan the Cascade" menu option.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    bool IsCascadeUnlocked() const;

    /**
     * Returns true when all 8 NPC teams succeeded in ExecuteCascade().
     * Used by IsTrueEndingEligible() as one of its four conditions.
     * False until Executing phase is resolved.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    bool AreAllNPCTeamsSuccessful() const;

    /**
     * Returns true when ALL four True Ending conditions are met:
     *   1. AreAllNPCTeamsSuccessful()
     *   2. Player inventory has "KaelsEmber" item
     *   3. VCompanionManager: number of companions at Bond approval >= 2
     *   4. VQuestManager: flag "DossierDeliveredToCoalition" != 0
     *
     * Called after ExecuteCascade() resolves, before firing OnCascadeComplete.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    bool IsTrueEndingEligible() const;

    /**
     * Returns the number of NPC teams that succeeded in the execution phase.
     * Range 0–8 (Team 1 / player is excluded from this count).
     * Used by VCascadeWidget for the "X / 8 anchors cleansed" summary.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    int32 GetSuccessfulNPCTeamCount() const;

    /**
     * Returns the number of companions the player has at Bond approval level or above.
     * Reads from VCompanionManager. Used in IsTrueEndingEligible() check 3.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    int32 GetBondCompanionCount() const;

    /**
     * Returns all companion IDs currently assigned to any NPC team.
     * VCascadeWidget uses this to grey out already-assigned companions
     * in the available companion bench panel.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    TArray<FName> GetAllAssignedCompanionIDs() const;

    /**
     * Returns true if the given companion is currently assigned to any NPC team.
     * Used to prevent double-assignment.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    bool IsCompanionAssigned(FName CompanionID) const;

    /**
     * Returns the TeamID that the companion is currently assigned to, or -1 if unassigned.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade|Query")
    int32 GetTeamForCompanion(FName CompanionID) const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Fires when any team's assignment changes. VCascadeWidget binds this. */
    UPROPERTY(BlueprintAssignable, Category = "Cascade|Delegates")
    FVOnCascadeTeamAssignmentChanged OnCascadeTeamAssignmentChanged;

    /** Fires when the cascade phase advances. */
    UPROPERTY(BlueprintAssignable, Category = "Cascade|Delegates")
    FVOnCascadePhaseChanged OnCascadePhaseChanged;

    /** Fires for each team as results are resolved. Drives the reveal animation. */
    UPROPERTY(BlueprintAssignable, Category = "Cascade|Delegates")
    FVOnCascadeTeamResultResolved OnCascadeTeamResultResolved;

    /** Fires once when all teams are resolved; passes the ending type. */
    UPROPERTY(BlueprintAssignable, Category = "Cascade|Delegates")
    FVOnCascadeComplete OnCascadeComplete;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds the initial TeamAssignments TArray from AllTeamDataAssets.
     * Called by Initialize() and again by StartCascadePlanning() to reset.
     * Sorts by TeamID so index 0 = Team 1, index 8 = Team 9.
     */
    void BuildTeamAssignments();

    /**
     * Resolves all 9 team outcomes via RNG (weighted by CachedSuccessChance).
     * Team 1 always succeeds. After resolution, advances to Complete or TrueEnding.
     * Fires OnCascadeTeamResultResolved per team and OnCascadeComplete at the end.
     * Called by ConfirmCascadeAssignments().
     */
    void ExecuteCascade();

    /**
     * Calculates the success chance for the given assignment entry.
     * Formula: clamp(1 - Difficulty + CompanionBonus + ElementBonus, MinChance, 1.0)
     * Returns 1.0 unconditionally for bIsPlayerTeam entries.
     *
     * @param Assignment   The team assignment to calculate for.
     * @return             Clamped success probability [MinChance, 1.0].
     */
    float CalculateSuccessChance(const FVCascadeTeamAssignment& Assignment) const;

    /**
     * Returns the element associated with the assigned companion's class.
     * Uses a static mapping of EVClassType → EVElementType (GDD § 4 class elements).
     * Returns EVElementType::None if no companion is assigned or class is unknown.
     */
    EVElementType GetCompanionClassElement(FName CompanionID) const;

    /**
     * Fires the Sevenfold Motif notes via VSevenfoldTracker.
     * Standard Ending: fires notes 1–6 (incomplete phrase).
     * True Ending: fires notes 1–7 (complete phrase).
     *
     * @param bTrueEnding   True = fire all 7 notes; False = fire notes 1–6.
     */
    void FireSevenfoldMotif(bool bTrueEnding) const;

    /**
     * Finds the FVCascadeTeamAssignment for the given TeamID by linear scan.
     * Returns nullptr if TeamID is not found (logs an error).
     */
    FVCascadeTeamAssignment* FindAssignment(int32 TeamID);
    const FVCascadeTeamAssignment* FindAssignment(int32 TeamID) const;

    /**
     * Returns true if the given companion is unlocked and in the player's roster
     * (present in VCompanionManager). Used to validate AssignCompanionToTeam.
     */
    bool IsCompanionAvailable(FName CompanionID) const;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Runtime assignments — one entry per team, in TeamID order. */
    TArray<FVCascadeTeamAssignment> TeamAssignments;

    /** Current Cascade phase. Defaults to Planning (not triggered until started). */
    EVCascadePhase CurrentPhase = EVCascadePhase::Planning;

    /** True once StartCascadePlanning() has been called. */
    bool bCascadeStarted = false;

    // Cached subsystem references — TWeakObjectPtr to prevent GC pin.
    TWeakObjectPtr<UVNullAnchorManager>  CachedAnchorManager;
    TWeakObjectPtr<UVCompanionManager>   CachedCompanionManager;
    TWeakObjectPtr<UVQuestManager>       CachedQuestManager;
    TWeakObjectPtr<UVSaveManager>        CachedSaveManager;
    TWeakObjectPtr<UVAudioManager>       CachedAudioManager;

    /**
     * Cached reference to VTrueEndingTracker — the single source of truth for
     * pre-Cascade True Ending conditions. IsTrueEndingEligible() delegates
     * conditions 1-4 to this tracker rather than re-implementing them.
     */
    TWeakObjectPtr<UVTrueEndingTracker>  CachedTrueEndingTracker;
};
