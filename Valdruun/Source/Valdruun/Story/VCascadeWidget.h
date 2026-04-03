#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VCascadeManager.h"
#include "VCascadeWidget.generated.h"


// Forward declarations
class UVCascadeManager;
class UVCompanionManager;


// =============================================================================
// COMPANION BENCH ENTRY — available companions to assign
// =============================================================================

/**
 * FVCascadeCompanionBenchEntry
 *
 * Display data for one companion in the assignment bench panel.
 * Reflects current assignment state so Blueprint can grey out taken companions.
 *
 * Phase 40 — Cascade Finale System
 */
USTRUCT(BlueprintType)
struct FVCascadeCompanionBenchEntry
{
    GENERATED_BODY()

    /** Companion ID — passed back to AssignCompanionToTeam on drag-drop. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    FName CompanionID;

    /** Display name for the companion card. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    FText CompanionName;

    /** Portrait texture — Blueprint shows in the drag card. Null = silhouette. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    TObjectPtr<UTexture2D> PortraitTexture;

    /**
     * The companion's class element (mapped by VCascadeManager::GetCompanionClassElement).
     * Shown as a small element icon on the bench card.
     * Used for element-match hint coloring when dragging to a team slot.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    EVElementType ClassElement = EVElementType::None;

    /**
     * True if this companion is currently assigned to any NPC team.
     * Blueprint greys out the card and disables drag-drop when true.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    bool bIsAssigned = false;

    /**
     * The TeamID this companion is currently assigned to, or -1 if unassigned.
     * Blueprint shows a small team-color pip on the card when assigned.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    int32 AssignedToTeamID = -1;
};


// =============================================================================
// TEAM CARD DISPLAY DATA
// =============================================================================

/**
 * FVCascadeTeamCardData
 *
 * All display information needed to render one team's card in the planning UI.
 * Built by VCascadeWidget from the FVCascadeTeamAssignment + UVCascadeTeamData.
 *
 * Phase 40 — Cascade Finale System
 */
USTRUCT(BlueprintType)
struct FVCascadeTeamCardData
{
    GENERATED_BODY()

    /** 1-based team index. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    int32 TeamID = 0;

    /** Team display name for the card header. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    FText TeamName;

    /** Name of the target anchor (respects the "???" rule if anchor not yet named). */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    FText TargetAnchorName;

    /** Recommended element icon — Blueprint shows element tint on team slot. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    EVElementType RecommendedElement = EVElementType::None;

    /** Current success chance percentage (0–100). */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    float SuccessChancePercent = 0.0f;

    /** True for the player's team (Team 1). Blueprint locks the companion slot. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    bool bIsPlayerTeam = false;

    /** Currently assigned companion ID, or NAME_None. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    FName AssignedCompanionID;

    /** Currently assigned NPC ally IDs (from player's optional assignments). */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    TArray<FName> AssignedNPCAllyIDs;

    /** Team card color for the border and success bar tint. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    FLinearColor TeamColor = FLinearColor::White;

    /** Map marker position [0,1] for the planning map view. */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    FVector2D MapMarkerPosition;

    /**
     * Set only after ExecuteCascade() resolves.
     * True = team succeeded. Blueprint drives the victory/defeat card state.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Cascade")
    bool bSucceeded = false;
};


// =============================================================================
// CASCADE WIDGET
// =============================================================================

/**
 * UVCascadeWidget
 *
 * The Cascade Finale planning and resolution screen.
 * Z-order: CascadeWidgetZOrder (80) — covers all other UI.
 *
 * LAYOUT INTENT (Blueprint implements)
 * ─────────────────────────────────────
 *   Left panel    — world map showing all 9 anchor locations with team markers
 *   Center panel  — 9 team cards with companion slot and success bar
 *   Right panel   — companion bench for drag-assign
 *   Bottom bar    — "Confirm Cascade" button + True Ending eligibility indicator
 *
 * PLANNING FLOW
 * ──────────────
 *   1. Widget opens via ShowPlanningScreen()
 *   2. Player drags companions from bench → team slots (C++ handles drop via OnCompanionDropped)
 *   3. Success bars update live via HandleTeamAssignmentChanged
 *   4. Player confirms → OnCascadeConfirmed Blueprint event → ConfirmCascadeAssignments()
 *
 * RESOLUTION FLOW
 * ────────────────
 *   After confirmation, HandleTeamResultResolved fires per team (Blueprint animates).
 *   HandleCascadeComplete fires with bIsTrueEnding — Blueprint drives ending cinematic.
 *
 * Phase 40 — Cascade Finale System
 */
UCLASS(Abstract)
class VALDRUUN_API UVCascadeWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VCascadeManager and VCompanionManager.
     * Binds delegates for team assignment changes, phase changes, and results.
     * Does NOT call ShowPlanningScreen — caller does that explicitly.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds all delegates to prevent stale callbacks after widget removal.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // PUBLIC API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Opens the planning phase UI.
     * Builds the full team card list and companion bench, then fires
     * OnPlanningScreenReady(TeamCards, BenchEntries).
     *
     * Call this after StartCascadePlanning() or when transitioning from
     * a loading screen into the Cascade planning state.
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade")
    void ShowPlanningScreen();

    /**
     * Blueprint calls this when the player drops a companion onto a team slot.
     * Routes to VCascadeManager::AssignCompanionToTeam().
     * Refreshes bench entries after assignment.
     *
     * @param CompanionID   The companion being assigned.
     * @param TeamID        The target team slot (2–8; 1 and 9 are fixed).
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade")
    void OnCompanionDropped(FName CompanionID, int32 TeamID);

    /**
     * Blueprint calls this when the player removes a companion from a team slot
     * (drag back to bench or pressing the X button on the team card).
     *
     * @param TeamID   The team to clear the companion from.
     */
    UFUNCTION(BlueprintCallable, Category = "Cascade")
    void OnCompanionRemovedFromTeam(int32 TeamID);

    /**
     * Returns the current True Ending eligibility state.
     * Blueprint binds to a "True Ending ✓/✗" indicator in the bottom bar.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade")
    bool GetIsTrueEndingEligible() const;

    /**
     * Returns the current "X / 8 teams assigned" companion coverage count.
     * Blueprint binds this to a coverage counter for planning guidance.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade")
    int32 GetCompanionAssignedTeamCount() const;

    /**
     * Returns the current bond companion count.
     * Blueprint shows this in the True Ending checklist.
     */
    UFUNCTION(BlueprintPure, Category = "Cascade")
    int32 GetBondCompanionCount() const;

    /**
     * Returns formatted success chance text for the given team, e.g. "72%".
     * Blueprint binds this to team card success bar labels.
     *
     * @param TeamID   1–9. Returns "—" for Team 1 (always succeeds).
     */
    UFUNCTION(BlueprintPure, Category = "Cascade")
    FText GetTeamSuccessChanceText(int32 TeamID) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by ShowPlanningScreen() with all data to build the UI.
     * Blueprint creates 9 team cards from TeamCards and a bench from BenchEntries.
     * Team cards call OnCompanionDropped on drag-drop accept.
     *
     * @param TeamCards      All 9 team display entries in TeamID order.
     * @param BenchEntries   All available companions for assignment.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cascade")
    void OnPlanningScreenReady(const TArray<FVCascadeTeamCardData>& TeamCards,
                               const TArray<FVCascadeCompanionBenchEntry>& BenchEntries);

    /**
     * Fired when any team's assignment or success chance changes.
     * Blueprint updates just that team's card — avoids full rebuild.
     *
     * @param UpdatedCard    The refreshed team card data.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cascade")
    void OnTeamCardUpdated(const FVCascadeTeamCardData& UpdatedCard);

    /**
     * Fired when the companion bench entries change (assignment / unassignment).
     * Blueprint refreshes the bench panel's available/greyed-out state.
     *
     * @param BenchEntries   Updated bench entries.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cascade")
    void OnBenchUpdated(const TArray<FVCascadeCompanionBenchEntry>& BenchEntries);

    /**
     * Fired when the cascade phase changes. Blueprint drives major UI state transitions:
     *   Planning  → show team cards and bench
     *   Executing → hide bench, show "IN PROGRESS" state on all cards
     *   Complete / TrueEnding → handled by OnCascadeResolved
     *
     * @param NewPhase   The phase just entered.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cascade")
    void OnCascadePhaseChanged(EVCascadePhase NewPhase);

    /**
     * Fired once per team as results are resolved. Blueprint animates the
     * victory or defeat state for the team card (glow + sound).
     *
     * @param TeamID     Which team's result is resolving.
     * @param bSucceeded The outcome.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cascade")
    void OnTeamResultRevealed(int32 TeamID, bool bSucceeded);

    /**
     * Fired after all 9 teams are resolved. Blueprint begins the ending cinematic.
     * @param bIsTrueEnding   True = True Ending sequence; False = Standard Ending.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cascade")
    void OnCascadeResolved(bool bIsTrueEnding);

    /**
     * Fired when the True Ending eligibility state changes during planning
     * (e.g. player assigns a Bond companion and all 4 conditions are now met).
     * Blueprint updates the True Ending checklist indicator.
     *
     * @param bIsNowEligible   Current eligibility state.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cascade")
    void OnTrueEndingEligibilityChanged(bool bIsNowEligible);


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds a FVCascadeTeamCardData from a FVCascadeTeamAssignment.
     * Resolves anchor display names via VNullAnchorManager (respects "???" rule).
     */
    FVCascadeTeamCardData BuildTeamCardData(
        const FVCascadeTeamAssignment& Assignment) const;

    /**
     * Builds the companion bench entry list from VCompanionManager's full roster.
     * Sets bIsAssigned and AssignedToTeamID from current VCascadeManager state.
     */
    TArray<FVCascadeCompanionBenchEntry> BuildBenchEntries() const;

    /**
     * Delegate handler bound to VCascadeManager::OnCascadeTeamAssignmentChanged.
     * Rebuilds the changed team's card and fires OnTeamCardUpdated.
     * Also rebuilds bench entries (assignment state may have changed).
     * Checks True Ending eligibility change.
     */
    UFUNCTION()
    void HandleTeamAssignmentChanged(int32 TeamID);

    /**
     * Delegate handler for VCascadeManager::OnCascadePhaseChanged.
     * Fires OnCascadePhaseChanged Blueprint event.
     */
    UFUNCTION()
    void HandleCascadePhaseChanged(EVCascadePhase NewPhase);

    /**
     * Delegate handler for VCascadeManager::OnCascadeTeamResultResolved.
     * Fires OnTeamResultRevealed Blueprint event.
     */
    UFUNCTION()
    void HandleTeamResultResolved(int32 TeamID, bool bSucceeded);

    /**
     * Delegate handler for VCascadeManager::OnCascadeComplete.
     * Fires OnCascadeResolved Blueprint event.
     */
    UFUNCTION()
    void HandleCascadeComplete(bool bIsTrueEnding);


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    TWeakObjectPtr<UVCascadeManager>   CachedCascadeManager;
    TWeakObjectPtr<UVCompanionManager> CachedCompanionManager;

    /** Cached True Ending eligibility — used to detect changes for the delegate. */
    bool bCachedTrueEndingEligible = false;
};
