#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"    // EVBattleRow, EVClassType
#include "VFormationSlotWidget.generated.h"

// Forward declarations
class UTexture2D;


// =============================================================================
// FVFormationEntry
// =============================================================================

/**
 * FVFormationEntry
 *
 * Represents one party member's current formation assignment.
 * VFormationWidget owns a TArray of these (max FormationPartySize = 4).
 * Passed to VFormationSlotWidget::SetOccupant() so each grid cell knows
 * what to display.
 *
 * Column is the party slot index (0 = protagonist, 1 = companion 1, 2 = companion 2, 3 = companion 3).
 * Row is the battlefield row this character is currently assigned to.
 *
 * Phase 32 — Battle Formation Screen
 */
USTRUCT(BlueprintType)
struct FVFormationEntry
{
    GENERATED_BODY()

    /**
     * Unique ID for this character. "Protagonist" for the protagonist;
     * one of the VCompanionIDs namespace constants for companions.
     * NAME_None = slot is empty (party has fewer than 3 members).
     */
    UPROPERTY(BlueprintReadOnly)
    FName CharacterID = NAME_None;

    /** Display name shown on the slot card (read from VBaseCharacter::DisplayName). */
    UPROPERTY(BlueprintReadOnly)
    FText DisplayName;

    /**
     * Portrait texture for this character — shown inside the slot card.
     * Null for the protagonist before character creation resolves (shadow state).
     * Blueprint shows a silhouette placeholder when null.
     */
    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<UTexture2D> PortraitTexture = nullptr;

    /** Which battlefield row this character is currently assigned to. */
    UPROPERTY(BlueprintReadOnly)
    EVBattleRow AssignedRow = EVBattleRow::Vanguard;

    /**
     * Class type — used by VFormationWidget::GetRecommendedRowForClass()
     * to determine whether to show the "Recommended" badge on this slot.
     */
    UPROPERTY(BlueprintReadOnly)
    EVClassType CharacterClass = EVClassType::Ruinedge;

    /**
     * True if this entry represents the protagonist.
     * The protagonist is always in party column 0; companions fill 1 and 2.
     */
    UPROPERTY(BlueprintReadOnly)
    bool bIsProtagonist = false;
};


// =============================================================================
// UVFormationSlotWidget
// =============================================================================

/**
 * UVFormationSlotWidget
 *
 * Represents one cell in the 3×3 battle formation grid.
 * Each cell maps to a specific (Row, Column) coordinate:
 *   Row    — EVBattleRow (Vanguard / Mid / Rearguard)
 *   Column — Party slot index (0=protagonist, 1=companion1, 2=companion2, 3=companion3)
 *
 * A slot is either "occupied" (a character is assigned to this row+column)
 * or "empty" (no one here — Blueprint shows an empty placeholder card).
 *
 * STATE MACHINE
 * ─────────────
 *   Default   — unoccupied or occupied, no interaction
 *   Selected  — this slot's character is the "pending move" source
 *   DragOver  — a drag operation is hovering over this slot as a drop target
 *   Recommended — character in this slot is in their recommended row for their class
 *
 * INTERACTION
 * ────────────
 * The slot widget fires OnSlotClicked when the player clicks or presses confirm
 * on it — VFormationWidget handles all swap logic. The slot itself is purely visual.
 *
 * TOOLTIP TEXT
 * ─────────────
 * Row stat tooltips are generated per-row so Blueprint can display them on hover:
 *   Vanguard  — "Melee 100% | Magic 80% | DEF standard"
 *   Mid       — "Melee 60% | Magic 100% | DEF +5%"
 *   Rearguard — "Melee 30% | Ranged 100% | DEF +10%"
 *
 * GDD reference: § 3.3 — Positioning System
 * Phase 32 — Battle Formation Screen
 */
UCLASS(Abstract)
class VGAME_API UVFormationSlotWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SLOT IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sets which grid cell this widget represents. Must be called once during
     * VFormationWidget's initial setup (OnFormationScreenOpened).
     *
     * @param InRow     The battlefield row (Vanguard / Mid / Rearguard).
     * @param InColumn  The party slot column index (0 = protagonist, 1–3 = companions).
     */
    UFUNCTION(BlueprintCallable, Category = "Formation Slot")
    void InitializeSlot(EVBattleRow InRow, int32 InColumn);

    /**
     * Returns which battle row this slot belongs to.
     * Immutable after InitializeSlot() — row label does not change.
     */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    EVBattleRow GetSlotRow() const { return SlotRow; }

    /**
     * Returns which party column this slot belongs to (0 = protagonist column).
     */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    int32 GetSlotColumn() const { return SlotColumn; }


    // ─────────────────────────────────────────────────────────────────────
    // OCCUPANT MANAGEMENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Assigns a character to this slot. Fires OnSlotDataReady so Blueprint
     * updates the portrait, name label, and recommended-row badge.
     *
     * @param Entry  The formation entry describing the character placed here.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation Slot")
    void SetOccupant(const FVFormationEntry& Entry);

    /**
     * Removes the current occupant, leaving the slot empty.
     * Fires OnSlotDataReady with bIsOccupied=false.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation Slot")
    void ClearOccupant();

    /**
     * Returns the CharacterID of the current occupant,
     * or NAME_None if the slot is empty.
     */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    FName GetOccupantID() const;

    /** Returns true if a character is currently assigned to this slot. */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    bool IsOccupied() const { return bIsOccupied; }


    // ─────────────────────────────────────────────────────────────────────
    // VISUAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Marks this slot as selected (the character here is the pending swap source).
     * Blueprint draws a selection ring or highlight border.
     *
     * @param bSelected  True to show selection highlight; false to clear it.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation Slot")
    void SetSelected(bool bSelected);

    /** Returns true if this slot is currently selected. */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    bool IsSelected() const { return bIsSelected; }

    /**
     * Marks this slot as a valid drag-drop target.
     * Blueprint draws a drop target indicator when a drag is hovering here.
     *
     * @param bTarget  True to show the drop target state; false to clear.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation Slot")
    void SetDragTarget(bool bTarget);

    /** Returns true if this slot is currently highlighted as a drag-drop target. */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    bool IsDragTarget() const { return bIsDragTarget; }


    // ─────────────────────────────────────────────────────────────────────
    // TOOLTIP HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns a human-readable stat summary for the given battle row.
     * Blueprint displays this in the row header label or as a hover tooltip.
     * Uses values from VGameConstants row multipliers — no magic numbers.
     *
     *   Vanguard  — "Melee 100% | Magic 80% | DEF standard"
     *   Mid       — "Melee 60% | Magic 100% | DEF +5%"
     *   Rearguard — "Melee 30% | Ranged 100% | DEF +10%"
     *
     * @param Row  The battle row to describe.
     * @return     FText suitable for a tooltip or row header label.
     */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    static FText GetRowTooltipText(EVBattleRow Row);

    /**
     * Returns the short display name for the given row (e.g. "Vanguard").
     * Used by Blueprint to populate row header labels above each grid row.
     *
     * @param Row  The battle row.
     * @return     Short localized row name.
     */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    static FText GetRowDisplayName(EVBattleRow Row);

    /**
     * Returns the GDD-recommended battle row for the given class.
     * Used by VFormationSlotWidget::SetOccupant() to show the recommended-row badge,
     * and by VFormationWidget::GetRecommendedRowForClass() for Blueprint highlighting.
     *
     * @param ClassType  The class to look up.
     * @return           The recommended EVBattleRow for that class.
     */
    UFUNCTION(BlueprintPure, Category = "Formation Slot")
    static EVBattleRow GetRecommendedRowForClass(EVClassType ClassType);


    // ─────────────────────────────────────────────────────────────────────
    // INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player clicks or presses confirm on this slot.
     * Broadcasts OnSlotClicked(CharacterID) — VFormationWidget handles the swap logic.
     * If empty, broadcasts NAME_None so VFormationWidget can treat it as a
     * "move to empty row" request.
     */
    UFUNCTION(BlueprintCallable, Category = "Formation Slot")
    void NativeOnSlotClicked();

    /**
     * Fired when this slot is clicked. VFormationWidget binds to this delegate.
     *
     * @param SlotRow      The row of the clicked slot.
     * @param SlotColumn   The column of the clicked slot.
     * @param CharacterID  The occupant's ID (NAME_None if empty).
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
        FVOnSlotClicked, EVBattleRow, SlotRow, int32, SlotColumn, FName, CharacterID);
    UPROPERTY(BlueprintAssignable, Category = "Formation Slot")
    FVOnSlotClicked OnSlotClicked;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when slot content changes (SetOccupant, ClearOccupant, InitializeSlot).
     * Blueprint updates the portrait, name label, empty-state card, and row badge.
     *
     * @param bIsOccupied          True if a character is now assigned here.
     * @param CharacterID          The occupant's ID (NAME_None if empty).
     * @param DisplayName          The occupant's display name.
     * @param Portrait             Portrait texture (may be null).
     * @param bShowRecommendedBadge True if the occupant's class recommends this row.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Formation Slot")
    void OnSlotDataReady(
        bool bInIsOccupied,
        FName CharacterID,
        const FText& DisplayName,
        UTexture2D* Portrait,
        bool bShowRecommendedBadge);

    /**
     * Fired when the selection state changes (SetSelected called with new value).
     * Blueprint plays a highlight-in / highlight-out animation.
     *
     * @param bNowSelected  True if newly selected; false if deselected.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Formation Slot")
    void OnSelectionChanged(bool bNowSelected);

    /**
     * Fired when the drag-target state changes (SetDragTarget called with new value).
     * Blueprint shows or hides the drop-target border.
     *
     * @param bNowTarget  True if this slot is now a valid drop target; false otherwise.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Formation Slot")
    void OnDragTargetStateChanged(bool bNowTarget);


private:

    /** Which row this cell occupies in the formation grid. Set by InitializeSlot(). */
    EVBattleRow SlotRow = EVBattleRow::Vanguard;

    /** Which party column (0–2) this cell belongs to. Set by InitializeSlot(). */
    int32 SlotColumn = 0;

    /** The current occupant's data. Only valid when bIsOccupied = true. */
    FVFormationEntry CurrentOccupant;

    /** True if a character is currently in this slot. */
    bool bIsOccupied = false;

    /** True while this slot is the selected swap source. */
    bool bIsSelected = false;

    /** True while a drag operation is hovering over this slot as a target. */
    bool bIsDragTarget = false;

    /** True once InitializeSlot() has been called. Guards against double-init. */
    bool bInitialized = false;
};
