#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VNullAnchorData.h"
#include "VNullAnchorWidget.generated.h"


// Forward declarations
class UVNullAnchorManager;


// =============================================================================
// ANCHOR DISPLAY ENTRY — one row in the codex/tracker list
// =============================================================================

/**
 * FVAnchorDisplayEntry
 *
 * A snapshot of one anchor's display state, built by VNullAnchorWidget and
 * passed to Blueprint via OnAnchorListReady. Blueprint creates one card per entry.
 *
 * Phase 39 — Null Anchor Tracker
 */
USTRUCT(BlueprintType)
struct FVAnchorDisplayEntry
{
    GENERATED_BODY()

    /** The anchor's unique ID. Passed back to API calls on interaction. */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    FName AnchorID;

    /**
     * Display name — respects the Unknown/Located "???" rule.
     * Unknown + Located → "???"; Discovered+ → AnchorData->AnchorName.
     * Use this directly; never read AnchorData->AnchorName in Blueprint UI.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    FText DisplayName;

    /**
     * Subtitle text — empty ("") for Unknown/Located anchors.
     * Discovered+ → AnchorData->AnchorSubtitle.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    FText SubtitleText;

    /**
     * Kingdom the anchor belongs to. Even Unknown anchors populate this field —
     * it is intentionally not hidden because the kingdom hint (e.g. a vague
     * "somewhere in Rimvael…" flavour) is revealed via the Located rumor path.
     * Blueprint should show it as a mystery flag icon until Discovered.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    EVKingdom Kingdom = EVKingdom::None;

    /** Current state, used to pick the correct card art and progress marker. */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    EVAnchorState State = EVAnchorState::Unknown;

    /**
     * True if the map pin for this anchor should be shown on the world map
     * (state is Located or better). Blueprint uses this to populate the map
     * overlay list without needing to re-query the manager per pin.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    bool bIsVisibleOnMap = false;

    /**
     * Anchor's normalized map position [0,1] for pin placement on the world map.
     * Zero-zero if the anchor is Unknown (hidden; position also kept secret).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    FVector2D MapPosition;

    /**
     * Illustration texture — null for Unknown/Located (keeps the site secret).
     * Discovered+ → AnchorData->AnchorIllustration.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    TObjectPtr<UTexture2D> Illustration;

    /**
     * Theme color for the card border and element icon tint.
     * Even Unknown anchors carry this so their card has a kingdom-appropriate color.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    FLinearColor ThemeColor = FLinearColor::White;

    /** Element icon texture — from AnchorData->ElementIcon. Null if not set. */
    UPROPERTY(BlueprintReadOnly, Category = "Anchor")
    TObjectPtr<UTexture2D> ElementIcon;
};


// =============================================================================
// NULL ANCHOR WIDGET — codex tracker for all 9 anchors
// =============================================================================

/**
 * UVNullAnchorWidget
 *
 * A read-only codex/map tracker widget displaying the status of all 9 Null Anchors.
 * Opened from the codex screen or the pause menu's world-state panel.
 *
 * LAYOUT INTENT (Blueprint implements)
 * ─────────────────────────────────────
 *   Left panel  — scrollable list of 9 anchor cards (one FVAnchorDisplayEntry each)
 *                 Unknown anchors show a greyed "???" card with no details
 *   Right panel — detail view for the selected anchor
 *                 Shows: illustration, lore text, state badge, kingdom flag
 *                 "Use Resonance Disc" button when state = Discovered
 *                 (calls AVNullAnchorActor::UseResonanceDisc — not handled here)
 *   Top bar     — "X / 9 Discovered" + "Y / 9 Destroyed" progress counters
 *
 * BLUEPRINT EVENTS
 * ─────────────────
 *   OnAnchorListReady(Entries)           — populate the 9 cards; call RefreshWidget()
 *   OnAnchorSelected(Entry)              — update the detail panel
 *   OnAnchorStateUpdated(Entry)          — one card state changed; refresh just that card
 *   OnProgressCountersUpdated(D, Dest)   — update the "X / 9" counters
 *
 * Phase 39 — Null Anchor Tracker
 */
UCLASS(Abstract)
class VALDRUUN_API UVNullAnchorWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VNullAnchorManager and binds OnAnchorStateChanged so this widget
     * auto-refreshes when states change while the widget is open.
     * Calls RefreshWidget() immediately to populate the initial list.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds the state-change delegate to prevent callbacks after the widget
     * is removed from the viewport.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // PUBLIC API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Rebuilds the full FVAnchorDisplayEntry list from VNullAnchorManager and
     * fires OnAnchorListReady with all 9 entries.
     *
     * Also fires OnProgressCountersUpdated with the latest discovered/destroyed counts.
     *
     * Safe to call at any time — Blueprint should call this after any session
     * reload or when returning to the codex from another screen.
     */
    UFUNCTION(BlueprintCallable, Category = "Anchors")
    void RefreshWidget();

    /**
     * Selects an anchor entry for the detail panel.
     * Fires OnAnchorSelected(Entry) — Blueprint populates the right panel.
     *
     * @param AnchorID   Must be a valid anchor ID. Logs a warning and no-ops if not found.
     */
    UFUNCTION(BlueprintCallable, Category = "Anchors")
    void SelectAnchor(FName AnchorID);

    /**
     * Returns the currently selected anchor's ID, or NAME_None if none selected.
     * Used by Blueprint to re-select the same entry after a list refresh.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors")
    FName GetSelectedAnchorID() const { return SelectedAnchorID; }

    /**
     * Returns the FVAnchorDisplayEntry for the given ID, or an empty entry if
     * not found. Use GetSelectedAnchorID() to retrieve the currently shown entry.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors")
    FVAnchorDisplayEntry GetEntryForAnchor(FName AnchorID) const;

    /**
     * Formatted "X / 9 Discovered" display string.
     * Blueprint binds this to the progress counter text block.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors")
    FText GetDiscoveredCountText() const;

    /**
     * Formatted "X / 9 Destroyed" display string.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors")
    FText GetDestroyedCountText() const;

    /**
     * Returns true if all 9 anchors are destroyed.
     * Blueprint uses this to show the "Cascade Complete" celebration state.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors")
    bool AreAllAnchorsDestroyed() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by RefreshWidget() after the full entry list is rebuilt.
     * Blueprint should clear the card list, then create one card widget per entry
     * in Entries array order. Card widgets call SelectAnchor() on click.
     *
     * @param Entries   All 9 anchor entries in registration order.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchors")
    void OnAnchorListReady(const TArray<FVAnchorDisplayEntry>& Entries);

    /**
     * Fired by SelectAnchor() when a card is clicked.
     * Blueprint populates the right-panel detail view from Entry.
     *
     * @param Entry   The selected anchor's display data.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchors")
    void OnAnchorSelected(const FVAnchorDisplayEntry& Entry);

    /**
     * Fired when one anchor's state changes while the widget is open.
     * Blueprint finds the existing card for Entry.AnchorID and refreshes
     * just that card's state badge, glow color, and lore reveal.
     * Also re-populates the detail panel if this anchor is currently selected.
     *
     * @param Entry   The updated anchor's full display entry.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchors")
    void OnAnchorStateUpdated(const FVAnchorDisplayEntry& Entry);

    /**
     * Fired by RefreshWidget() and HandleAnchorStateChanged() to update the
     * "X / 9 Discovered" and "X / 9 Destroyed" counters at the top of the widget.
     *
     * @param DiscoveredCount   Number of anchors at Discovered state or better.
     * @param DestroyedCount    Number of anchors at Destroyed state.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Anchors")
    void OnProgressCountersUpdated(int32 DiscoveredCount, int32 DestroyedCount);


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds one FVAnchorDisplayEntry from a DataAsset + current state.
     * Respects the "???" rule for Unknown/Located anchors:
     *   - DisplayName = "???" if state < Discovered
     *   - SubtitleText = "" if state < Discovered
     *   - Illustration = null if state < Discovered (site art is a spoiler)
     *   - MapPosition = FVector2D::ZeroVector if state == Unknown
     */
    FVAnchorDisplayEntry BuildEntry(UVNullAnchorData* Data, EVAnchorState State) const;

    /**
     * Delegate handler bound to VNullAnchorManager::OnAnchorStateChanged in NativeConstruct.
     * Rebuilds the entry for the changed anchor and fires OnAnchorStateUpdated.
     * Also fires OnProgressCountersUpdated since counts may have changed.
     * Re-fires OnAnchorSelected if the changed anchor is currently selected.
     *
     * @param AnchorID   The anchor whose state changed.
     * @param NewState   The new state.
     */
    UFUNCTION()
    void HandleAnchorStateChanged(FName AnchorID, EVAnchorState NewState);


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached manager reference — set in NativeConstruct. */
    TWeakObjectPtr<UVNullAnchorManager> CachedAnchorManager;

    /**
     * The currently selected anchor ID.
     * NAME_None = nothing selected (no detail panel shown).
     */
    FName SelectedAnchorID;

    /**
     * Cached entry list in registration order.
     * Rebuilt by RefreshWidget(); used by GetEntryForAnchor() and HandleAnchorStateChanged().
     */
    TArray<FVAnchorDisplayEntry> CachedEntries;
};
