#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VFormationSlotWidget.h"    // FVFormationEntry, UVFormationSlotWidget
#include "VTypes.h"                  // EVBattleRow, EVClassType
#include "VFormationWidget.generated.h"

// Forward declarations — full includes in .cpp
class UVEncounterData;
class UVCompanionManager;
class AVProtagonist;
class UVCompanionDisplayData;


// =============================================================================
// UVFormationWidget
// =============================================================================

/**
 * UVFormationWidget
 *
 * The Battle Formation Screen — shown before an encounter when the encounter's
 * UVEncounterData::bShowFormationScreen is true. Also accessible from the
 * pause menu before boss fights.
 *
 * WHAT IT DOES
 * ─────────────
 * Displays a 3×3 grid of UVFormationSlotWidget cells. Each column belongs to
 * one party slot (Protagonist=0, Companion1=1, Companion2=2). Each row
 * represents a battlefield position (Vanguard / Mid / Rearguard). The player
 * repositions characters between rows; columns are fixed.
 *
 * GRID LAYOUT
 * ────────────
 *              Col 0          Col 1         Col 2
 *  Vanguard  [ Protagonist ] [ Companion1 ] [ Companion2 ]
 *  Mid       [     ---     ] [    ---     ] [    ---     ]
 *  Rearguard [     ---     ] [    ---     ] [    ---     ]
 *
 * A character occupies exactly one cell: the cell in their column whose row
 * matches their current BattleRow assignment. The other two cells in that
 * column show the empty-placeholder card.
 *
 * INTERACTION FLOW
 * ─────────────────
 * Click/select path:
 *   1. Player clicks an occupied slot → it becomes the "pending source".
 *   2. Player clicks a different row in the same column → characters swap rows.
 *   3. Clicking the already-selected slot deselects it.
 *
 * Drag-and-drop path:
 *   Blueprint detects the drag start and calls HandleDragDrop() when the
 *   character card is dropped onto another row in the same column.
 *
 * Directional input path:
 *   Player uses DPAD/analog to navigate between the 9 cells; confirm triggers
 *   the same click logic as the mouse path.
 *
 * CONFIRM / SKIP
 * ───────────────
 * ConfirmFormation() — writes the pending row assignments onto the actual
 *   characters (AVProtagonist::BattleRow and AVCompanion::BattleRow) and
 *   fires OnFormationConfirmed for the encounter manager to start combat.
 *
 * SkipFormation() — calls ApplyDefaultFormation() then fires OnFormationSkipped
 *   without showing the grid. VEncounterManager starts the encounter immediately.
 *
 * DEFAULT FORMATION
 * ──────────────────
 * If skipped (or if the encounter does not require formation):
 *   Protagonist → Vanguard
 *   Companion slot 0 (first companion) → Mid
 *   Companion slot 1 (second companion, if present) → Rearguard
 *
 * GDD reference: § 3.3 — Positioning System
 * Phase 32 — Battle Formation Screen
 */
UCLASS(Abstract)
class VGAME_API UVFormationWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SCREEN LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Opens the formation screen for a specific encounter.
     * Reads the active party, builds FVFormationEntry data for each slot,
     * populates the 9 grid cells, and fires OnFormationScreenOpened.
     *
     * Call this before adding the widget to the viewport. If EncounterData
     * is null the screen opens with whatever formation the party already has
     * (useful when opened from the pause menu).
     *
     * @param EncounterData  The encounter being prepared for (may be null).
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void OpenFormationScreen(UVEncounterData* EncounterData);

    /**
     * Locks in the current row assignments, writes them to the character
     * BattleRow field on each party member, and fires OnFormationConfirmed.
     * VEncounterManager listens to OnFormationConfirmed to begin combat.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void ConfirmFormation();

    /**
     * Skips the formation screen entirely. Applies the default formation
     * (Protagonist=Vanguard, Companion0=Mid, Companion1=Rearguard) and fires
     * OnFormationSkipped. VEncounterManager starts combat immediately after.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void SkipFormation();

    /**
     * Cancels the formation screen without writing any changes. Returns the
     * player to wherever they were (pause menu) without starting combat.
     * Fires OnFormationCancelled.
     * Only valid when the screen was opened from the pause menu, not pre-encounter.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void CancelFormation();


    // ─────────────────────────────────────────────────────────────────────
    // GRID SLOT REGISTRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint's OnFormationScreenOpened implementation to hand
     * each of the 9 slot widgets to the C++ grid for interaction handling.
     * Blueprint creates the slot widgets; this function registers them so
     * C++ can update visual state on click/drag events.
     *
     * Must be called once per slot, for all 9 (Row × Column) combinations,
     * before any interaction can occur.
     *
     * @param Slot    The slot widget to register.
     * @param Row     Which row this slot occupies.
     * @param Column  Which party column (0–2) this slot occupies.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void RegisterSlotWidget(UVFormationSlotWidget* InSlot, EVBattleRow Row, int32 Column);


    // ─────────────────────────────────────────────────────────────────────
    // INTERACTION — CLICK PATH
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint (or VFormationSlotWidget::NativeOnSlotClicked via
     * OnSlotClicked delegate) when the player clicks or confirms a grid cell.
     *
     * State machine:
     *   — If no slot is pending selection: select the clicked slot (if occupied).
     *   — If a slot is selected and the same slot is clicked: deselect.
     *   — If a different row in the same column is clicked: move the character
     *     from the selected row to the clicked row (swapping if occupied).
     *   — If a different column is clicked: do nothing (columns are fixed).
     *
     * @param Row        The row of the clicked slot.
     * @param Column     The column of the clicked slot.
     * @param CharacterID The occupant's ID (NAME_None if empty).
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void HandleSlotClicked(EVBattleRow Row, int32 Column, FName CharacterID);

    /**
     * Called by Blueprint when a drag-and-drop operation completes. The
     * character card dragged from SourceRow is dropped onto TargetRow within
     * the same column. Columns never change via drag.
     *
     * @param Column     The party column (0–2) both slots belong to.
     * @param SourceRow  The row the drag started from.
     * @param TargetRow  The row the character was dropped onto.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void HandleDragDrop(int32 Column, EVBattleRow SourceRow, EVBattleRow TargetRow);


    // ─────────────────────────────────────────────────────────────────────
    // INTERACTION — DIRECTIONAL INPUT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Moves the keyboard/gamepad focus cursor in the formation grid.
     * Blueprint drives the visual focus indicator; this function tracks
     * which cell has focus so confirm-button logic works.
     *
     * Focus wraps at grid edges (e.g. moving Up from Vanguard → Rearguard).
     *
     * @param DeltaRow     +1 = move down (toward Rearguard), -1 = move up (toward Vanguard).
     * @param DeltaColumn  +1 = move right, -1 = move left.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void MoveFocusByDelta(int32 DeltaRow, int32 DeltaColumn);

    /**
     * Fires the click logic on the currently focused cell.
     * Called when the player presses the confirm button on a gamepad or keyboard.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void ConfirmFocusedSlot();

    /**
     * Returns the row of the currently focused grid cell.
     * Blueprint uses this to draw the focus ring on the correct slot.
     */
    UFUNCTION(BlueprintPure, Category = "Formation")
    EVBattleRow GetFocusedRow() const { return FocusedRow; }

    /**
     * Returns the column of the currently focused grid cell.
     */
    UFUNCTION(BlueprintPure, Category = "Formation")
    int32 GetFocusedColumn() const { return FocusedColumn; }


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns all formation entries in their current (pending) state.
     * Blueprint can read this to summarize who is in which row before confirm.
     */
    UFUNCTION(BlueprintPure, Category = "Formation")
    TArray<FVFormationEntry> GetCurrentFormation() const { return PendingFormation; }

    /**
     * Returns the recommended row for a given class type.
     * VFormationWidget uses this internally; Blueprint can also call it to
     * draw recommendation highlights on row header labels.
     *
     * Recommendation rules (GDD § 3.3):
     *   Vanguard:  Gravewarden, Ruinedge, Mirrorclad
     *   Mid:       Nullhunter, Voidtracker, ResonanceBlade, Stormcaller
     *   Rearguard: Loomcaster, Spiritcaller, Veilthread, BloodriteHealer
     *
     * @param ClassType  The class to look up.
     * @return           The recommended battlefield row for that class.
     */
    UFUNCTION(BlueprintPure, Category = "Formation")
    static EVBattleRow GetRecommendedRowForClass(EVClassType ClassType);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the player confirms the formation.
     * VEncounterManager binds to this to begin the encounter.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnFormationConfirmed);
    UPROPERTY(BlueprintAssignable, Category = "Formation")
    FVOnFormationConfirmed OnFormationConfirmed;

    /**
     * Fired when the player skips the formation screen.
     * Default formation has been applied before this fires.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnFormationSkipped);
    UPROPERTY(BlueprintAssignable, Category = "Formation")
    FVOnFormationSkipped OnFormationSkipped;

    /**
     * Fired when the player cancels from the pause-menu formation screen.
     * No changes were applied to character BattleRow fields.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnFormationCancelled);
    UPROPERTY(BlueprintAssignable, Category = "Formation")
    FVOnFormationCancelled OnFormationCancelled;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by OpenFormationScreen() after the PendingFormation array is built.
     * Blueprint creates and positions all 9 slot widgets, then calls
     * RegisterSlotWidget() for each one. After registration, Blueprint calls
     * RefreshAllSlots() (or individually calls SetOccupant/ClearOccupant on
     * each registered slot) to populate the grid with portrait cards.
     *
     * @param FormationEntries  The initial formation state (up to 3 entries,
     *                          one per party member currently in the roster).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Formation")
    void OnFormationScreenOpened(const TArray<FVFormationEntry>& FormationEntries);

    /**
     * Fired after a successful row move or swap.
     * Blueprint plays the character card slide animation between rows.
     *
     * @param MovedCharacterID   Who moved.
     * @param FromRow            Where they were.
     * @param ToRow              Where they went.
     * @param SwappedCharacterID The character that moved in the opposite direction
     *                           (NAME_None if the destination was empty).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Formation")
    void OnFormationRowChanged(
        FName MovedCharacterID,
        EVBattleRow FromRow,
        EVBattleRow ToRow,
        FName SwappedCharacterID);

    /**
     * Fired when the focused grid cell changes (directional input).
     * Blueprint moves the focus ring to the new cell.
     *
     * @param NewRow    The row now focused.
     * @param NewColumn The column now focused.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Formation")
    void OnFocusCellChanged(EVBattleRow NewRow, int32 NewColumn);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Reads the active party from VCompanionManager and AVProtagonist,
     * builds one FVFormationEntry per party member (max 3), and stores
     * them in PendingFormation. Called by OpenFormationScreen().
     */
    void BuildFormationFromActiveParty();

    /**
     * Applies Protagonist=Vanguard, Companion0=Mid, Companion1=Rearguard.
     * Called by both SkipFormation() and as a fallback if BuildFormationFromActiveParty()
     * finds fewer than one party member (should never happen in normal play).
     */
    void ApplyDefaultFormation();

    /**
     * Writes PendingFormation row assignments onto the actual character actors.
     * Called by ConfirmFormation() and SkipFormation() (after ApplyDefaultFormation).
     * Uses AVProtagonist::BattleRow for the protagonist and
     * AVBaseCharacter::BattleRow for companions looked up via VExperienceManager.
     */
    void CommitFormationToCharacters();

    /**
     * Moves the character in Column from FromRow to ToRow in PendingFormation.
     * If ToRow is already occupied, the two characters swap rows.
     * Updates all affected slot widgets via RefreshSlotsForColumn().
     * Fires OnFormationRowChanged BlueprintImplementableEvent.
     *
     * @param Column   The party column (0–2) — columns never change.
     * @param FromRow  Current row of the character being moved.
     * @param ToRow    Destination row (may be occupied).
     */
    void MoveCharacterToRow(int32 Column, EVBattleRow FromRow, EVBattleRow ToRow);

    /**
     * Refreshes the occupant display on all three row slots for a given column.
     * Called after any row change to ensure slot widgets reflect PendingFormation.
     *
     * @param Column  The party column whose slots need refreshing.
     */
    void RefreshSlotsForColumn(int32 Column);

    /**
     * Returns the slot widget at a specific (Row, Column) coordinate,
     * or nullptr if that slot hasn't been registered yet.
     *
     * @param Row    The battle row.
     * @param Column The party column (0–2).
     */
    UVFormationSlotWidget* GetSlotWidget(EVBattleRow Row, int32 Column) const;

    /**
     * Returns the index in PendingFormation for the given party column,
     * or INDEX_NONE if that column has no entry (party has fewer members).
     *
     * @param Column  The party column (0 = protagonist, 1–3 = companions).
     */
    int32 GetEntryIndexForColumn(int32 Column) const;

    /**
     * Clears the selection highlight from any currently selected slot.
     * Called before selecting a new slot and on confirm/cancel.
     */
    void ClearSelection();


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The formation as it currently stands during the screen session.
     * Entries are in party slot order: index 0 = protagonist, 1 = companion1, 2 = companion2, 3 = companion3.
     * Max FormationPartySize (4) entries.
     * Written to characters only when ConfirmFormation() or SkipFormation() is called.
     */
    TArray<FVFormationEntry> PendingFormation;

    /**
     * Flat array of all 9 registered slot widgets.
     * Key encoding: (static_cast<int32>(Row) * FormationPartySize) + Column
     * Unregistered slots are nullptr.
     * Max size: FormationRowCount × FormationPartySize = 9.
     */
    TArray<TObjectPtr<UVFormationSlotWidget>> SlotGrid;

    /**
     * The encounter this formation screen was opened for.
     * May be null if opened from the pause menu.
     */
    TObjectPtr<UVEncounterData> CachedEncounterData = nullptr;

    /**
     * The party column of the currently selected (pending swap source) slot.
     * INDEX_NONE = nothing is selected.
     */
    int32 SelectedColumn = INDEX_NONE;

    /**
     * The row of the currently selected (pending swap source) slot.
     * Only valid when SelectedColumn != INDEX_NONE.
     */
    EVBattleRow SelectedRow = EVBattleRow::Vanguard;

    /**
     * Which cell the directional focus cursor is on.
     * Starts at (Vanguard, column 0) when the screen opens.
     */
    EVBattleRow FocusedRow    = EVBattleRow::Vanguard;
    int32       FocusedColumn = 0;

    /**
     * True once OpenFormationScreen() has built PendingFormation.
     * Guards against interaction before the screen is ready.
     */
    bool bScreenReady = false;
};
