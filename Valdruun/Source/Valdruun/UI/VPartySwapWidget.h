#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "UI/VCompanionCardWidget.h"    // EVCompanionCardState
#include "VPartySwapWidget.generated.h"

// Forward declarations — full headers in .cpp only.
class UVCompanionCardWidget;
class UVCompanionManager;
class UVCompanionDisplayData;


/**
 * UVPartySwapWidget
 *
 * The party management screen opened at inns after resting.
 * Lets the player rearrange which 2 companions are in the active party
 * versus the bench.
 *
 * LAYOUT (GDD § 12)
 * ──────────────────
 * Left panel  — 2 active party slots (one UVCompanionCardWidget each).
 * Right panel — Full companion roster bench (up to 8 UVCompanionCardWidget entries).
 *
 * SWAP RULES (GDD § 12)
 * ──────────────────────
 * • Only accessible at inns (triggered from AVInnInteractable::OnRestComplete).
 * • Swapping does NOT change approval scores.
 * • A companion not yet recruited shows a locked card — cannot be moved.
 * • Changes are not applied until the player presses Confirm.
 * • Pressing Cancel reverts to the original party with no changes.
 *
 * SWAP METHODS — BOTH ARE SUPPORTED
 * ────────────────────────────────────
 * Button path: Player clicks a card to select it, then clicks the destination
 *              slot/card. HandleCardClicked() manages the two-click flow.
 *
 * Drag path:   Blueprint implements On(DragDetected) on each card and calls
 *              HandleDragDrop(DraggedID, TargetID) when the drop lands.
 *              C++ validates and executes the same swap logic as the button path.
 *
 * PENDING STATE
 * ─────────────
 * All rearrangements are held in PendingActiveParty (a 2-slot FName array)
 * until ConfirmSwap() is called. On confirm, VCompanionManager is updated.
 * On cancel, PendingActiveParty is discarded and the widget closes.
 *
 * GDD reference:   § 12 — Companion Roster
 * Phase:           19 (Party Swap Screen)
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VALDRUUN_API UVPartySwapWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // OPEN / CLOSE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the party swap screen after an inn rest.
     * Builds all companion cards (active, benched, unrecruited),
     * snapshots the current party into PendingActiveParty,
     * and fires the OnSwapScreenOpened Blueprint event.
     *
     * This must be called before AddToViewport. Blueprint's "Add to Viewport"
     * button in the inn's OnRestComplete event should call this first.
     */
    UFUNCTION(BlueprintCallable, Category = "Party Swap")
    void OpenSwapScreen();

    /**
     * Called when the player presses the Confirm button.
     * Applies all pending swaps to VCompanionManager by diffing
     * PendingActiveParty against the original active party, removing
     * companions no longer active, and adding newly active ones.
     * Fires OnSwapConfirmed and then CloseSwapScreen().
     *
     * No-op if no changes were made (Confirm immediately closes the screen).
     */
    UFUNCTION(BlueprintCallable, Category = "Party Swap")
    void ConfirmSwap();

    /**
     * Called when the player presses the Cancel button.
     * Discards PendingActiveParty without calling VCompanionManager.
     * Fires OnSwapCancelled and then CloseSwapScreen().
     */
    UFUNCTION(BlueprintCallable, Category = "Party Swap")
    void CancelSwap();


    // ─────────────────────────────────────────────────────────────────────
    // SWAP INTERACTION — BUTTON PATH
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player clicks any companion card (Active or Bench).
     * Bound automatically to OnCardClicked on every UVCompanionCardWidget created.
     *
     * TWO-CLICK SWAP FLOW:
     *   First click  → select the card (set bHasPendingSelection, cache SelectedCompanionID)
     *   Second click → attempt the swap via TrySwapCompanions(Selected, Target)
     *
     * If the player clicks the already-selected card: deselect it.
     * If the player clicks an unrecruited card: ignore (CanBeSwapped() returns false).
     *
     * @param ClickedCompanionID  The CompanionID of the card that was clicked.
     */
    UFUNCTION(BlueprintCallable, Category = "Party Swap")
    void HandleCardClicked(FName ClickedCompanionID);


    // ─────────────────────────────────────────────────────────────────────
    // SWAP INTERACTION — DRAG AND DROP PATH
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when a drag-drop operation completes.
     * Blueprint detects drag (UMG DragDropOperation) on a card and calls this
     * when the drop lands on another card or an empty active slot.
     *
     * Validates and executes the swap using the same TrySwapCompanions() logic
     * as the button path. Blueprint is only responsible for:
     *   1. Detecting the drag gesture.
     *   2. Creating the DragDropOperation with the companion ID.
     *   3. Detecting the drop target and calling this function.
     *
     * @param DraggedCompanionID  The companion whose card was dragged.
     * @param TargetCompanionID   The companion/slot that received the drop.
     *                            Pass NAME_None if dropped onto an empty active slot.
     * @param bDroppedOnEmptySlot True if the target was an empty active party slot.
     */
    UFUNCTION(BlueprintCallable, Category = "Party Swap")
    void HandleDragDrop(FName DraggedCompanionID,
                        FName TargetCompanionID,
                        bool bDroppedOnEmptySlot);


    // ─────────────────────────────────────────────────────────────────────
    // STATE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if any swap has been made since the screen opened.
     * Confirm button should only be visually highlighted when this is true.
     */
    UFUNCTION(BlueprintPure, Category = "Party Swap")
    bool HasPendingChanges() const;

    /**
     * Returns a copy of the pending active party (1 or 2 FNames).
     * Blueprint uses this to display the current state of the left panel.
     */
    UFUNCTION(BlueprintPure, Category = "Party Swap")
    TArray<FName> GetPendingActiveParty() const { return PendingActiveParty; }


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY DATA REGISTRY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Display data assets for all 8 companions.
     * Must be assigned in the Blueprint subclass's class defaults.
     * Key = CompanionID (FName from VCompanionIDs namespace).
     * Value = UVCompanionDisplayData asset for that companion.
     *
     * Missing entries result in a card with no visual assets and a logged error.
     * All 8 must be assigned before shipping.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TMap<FName, TObjectPtr<UVCompanionDisplayData>> DisplayDataAssets;

    /**
     * The UVCompanionCardWidget Blueprint class to spawn for each companion.
     * Must be assigned in the Blueprint subclass's class defaults.
     * If null, no cards will be created and the screen will be empty.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TSubclassOf<UVCompanionCardWidget> CompanionCardWidgetClass;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS — fired by C++, implemented in Blueprint
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the screen is fully built and ready to display.
     * Blueprint should run any "open" animation and ensure the widget is visible.
     *
     * @param ActiveCards   Companion cards for the active party slots (max 2).
     * @param BenchCards    Companion cards for all remaining companions (benched + unrecruited).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Party Swap")
    void OnSwapScreenOpened(const TArray<UVCompanionCardWidget*>& ActiveCards,
                             const TArray<UVCompanionCardWidget*>& BenchCards);

    /**
     * Called when a swap occurs in the pending state (before Confirm).
     * Blueprint should visually move the two cards to their new positions.
     *
     * @param CompanionA  One of the two companions that were swapped.
     * @param CompanionB  The other companion (or NAME_None if A moved to an empty slot).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Party Swap")
    void OnPendingSwapOccurred(FName CompanionA, FName CompanionB);

    /**
     * Called when a card becomes selected (first click in the button-swap path).
     * Blueprint should draw the selection ring on the given card.
     *
     * @param SelectedCompanionID  The companion that is now selected.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Party Swap")
    void OnCardSelected(FName InSelectedCompanionID);

    /**
     * Called when the selection is cleared (card deselected or swap completed).
     * Blueprint removes all selection rings.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Party Swap")
    void OnSelectionCleared();

    /**
     * Called after ConfirmSwap() applies all changes to VCompanionManager.
     * Blueprint closes the widget and resumes normal inn flow.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Party Swap")
    void OnSwapConfirmed();

    /**
     * Called after CancelSwap() when the player backs out.
     * Blueprint closes the widget without making any changes.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Party Swap")
    void OnSwapCancelled();


private:

    // ─────────────────────────────────────────────────────────────────────
    // PENDING STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The original active party when the screen opened.
     * Used to diff against PendingActiveParty on Confirm, and to revert on Cancel.
     */
    UPROPERTY()
    TArray<FName> OriginalActiveParty;

    /**
     * The proposed active party the player is building (max MaxActiveCompanions = 2).
     * Not applied until ConfirmSwap() is called.
     */
    UPROPERTY()
    TArray<FName> PendingActiveParty;

    /**
     * Whether the player has a companion card selected (first click of button-swap).
     * False after a swap completes or the selected card is clicked again.
     */
    UPROPERTY()
    bool bHasPendingSelection = false;

    /**
     * The companion that was selected on the first click (button-swap path).
     * Only valid when bHasPendingSelection == true.
     */
    UPROPERTY()
    FName SelectedCompanionID;

    // ─────────────────────────────────────────────────────────────────────
    // CARD REGISTRY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All created companion cards, keyed by CompanionID.
     * Built during OpenSwapScreen(). Used to update card states after a swap
     * without rebuilding the whole screen.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVCompanionCardWidget>> AllCards;

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Creates and initializes a UVCompanionCardWidget for one companion.
     * Logs an error and returns nullptr if CompanionCardWidgetClass is not set
     * or if the display data is missing for this companion.
     *
     * @param InCompanionID  The companion to create a card for.
     * @param InCardState    Active, Benched, or Unrecruited.
     * @return               The created widget, or nullptr on failure.
     */
    UVCompanionCardWidget* CreateCompanionCard(FName InCompanionID,
                                               EVCompanionCardState InCardState);

    /**
     * Attempts to swap two companions in PendingActiveParty.
     *
     * POSSIBLE SCENARIOS:
     *   A = active,  B = benched → B takes A's slot; A goes to bench.
     *   A = benched, B = active  → A takes B's slot; B goes to bench.
     *   A = active,  B = active  → They swap slots (both stay active).
     *   A = benched, B = benched → If party isn't full: A goes active. If full: no-op.
     *   B = NAME_None (empty active slot) → A moves directly to that slot if possible.
     *
     * Updates card states on both cards after the swap.
     * Fires OnPendingSwapOccurred() so Blueprint can animate the card movement.
     *
     * @param CompanionA  First companion ID.
     * @param CompanionB  Second companion ID (or NAME_None for empty active slot).
     */
    void TrySwapCompanions(FName CompanionA, FName CompanionB);

    /**
     * Clear any active selection state (bHasPendingSelection = false, clear card highlight).
     * Called after a swap completes or when the player clicks the already-selected card.
     */
    void ClearSelection();

    /**
     * Closes the widget by removing it from the viewport.
     * Called by both ConfirmSwap() and CancelSwap() after firing their respective events.
     */
    void CloseSwapScreen();
};
