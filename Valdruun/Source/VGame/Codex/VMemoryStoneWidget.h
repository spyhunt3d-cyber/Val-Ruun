#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VMemoryStoneData.h"
#include "VMemoryStoneWidget.generated.h"


// Forward declarations.
class UVMemoryStoneManager;


/**
 * UVMemoryStoneWidget
 *
 * The gallery screen that displays all 31 Memory Stones and lets the player
 * play back any stone they have collected.
 *
 * LAYOUT (described for Blueprint implementation)
 * ────────────────────────────────────────────────
 * • Header: "Memory Stones — X of 31 Collected" progress text.
 * • Grid: 31 thumbnail slots arranged by SequenceNumber (left-to-right, top-down).
 *     - Collected + played:   ThumbnailTexture at full opacity, no glow.
 *     - Collected + unplayed: ThumbnailTexture + GlowColor pulse on UnplayedIndicatorIcon.
 *     - Not collected:        Desaturated/dark ThumbnailTexture, "???" title.
 * • Detail panel (appears when a collected stone is selected):
 *     - Stone title, kingdom badge icon, duration.
 *     - Panel strip (preview of up to 3 PanelTextures).
 *     - Sevenfold note indicators (if SevenfoldNotesPlayed is non-empty).
 *     - [Play] button — calls PlaySelectedStone().
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create BP_VMemoryStoneWidget (child of Abstract UVMemoryStoneWidget).
 * Implement all BlueprintImplementableEvents listed below.
 * Open from the Collections menu (same menu as the Bestiary — Phase 22).
 * Add to viewport via VGameFlowManager or an in-game menu Blueprint.
 *
 * SPLIT OF RESPONSIBILITY
 * ────────────────────────
 * C++ (this class):
 *   - NativeConstruct / NativeDestruct delegate binding.
 *   - Gallery state management (selected stone, open/closed).
 *   - Progress text computation.
 *   - Routing PlaySelectedStone() → VMemoryStoneManager::PlayStone().
 *   - Responding to OnStoneCollected delegate while the gallery is open.
 *
 * Blueprint:
 *   - All visual layout, animation, and thumbnail rendering.
 *   - Glow pulse effects on unplayed stones.
 *   - Silhouette rendering for uncollected stones.
 *   - Panel strip rendering in the detail view.
 *   - Close button binding.
 *
 * GDD reference: § 1 — The Vethran Civilization (Memory Stones)
 * Phase 23 — Memory Stone System
 */
UCLASS(Abstract)
class VALDRUUN_API UVMemoryStoneWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VMemoryStoneManager and binds OnStoneCollected so that if the
     * player receives a stone while the gallery is already open (rare but possible
     * via gift dialogue), the grid refreshes automatically.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds all delegates before the widget is destroyed.
     * Prevents callbacks firing on a dead widget instance.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // PUBLIC API
    // Called by the menu system to open/close this screen.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Opens the gallery and populates the grid from VMemoryStoneManager.
     * Calls GetAllStonesOrdered() to build the full 31-entry grid in sequence order.
     * Fires OnGalleryOpened(AllStones) so Blueprint can lay out the grid.
     *
     * Should be called before AddToViewport() if using that flow, OR the caller
     * can call AddToViewport first and then OpenGallery() — either works since
     * NativeConstruct fires before the first tick.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stone Gallery")
    void OpenGallery();

    /**
     * Closes the gallery.
     * Clears SelectedStoneID and fires OnGalleryClosed.
     * The caller is responsible for removing the widget from the viewport.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stone Gallery")
    void CloseGallery();

    /**
     * Called by Blueprint when the player clicks a stone entry in the grid.
     * If the stone is collected, caches SelectedStoneID and fires
     * OnStoneEntrySelected(StoneData, bIsCollected, bHasBeenPlayed) so Blueprint
     * can show the detail panel.
     * If the stone is not collected, fires OnLockedStoneClicked(StoneID)
     * — Blueprint may show a brief "Not yet found" hint.
     *
     * @param StoneID  The stone the player clicked.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stone Gallery")
    void HandleStoneClicked(FName StoneID);

    /**
     * Plays the currently selected stone by calling VMemoryStoneManager::PlayStone().
     * No-op if no stone is selected or the selected stone is not collected.
     * After calling, the stone's played state changes — call RefreshSelectedEntry()
     * from Blueprint after the cinematic ends (bind OnCinematicEnded delegate) to
     * remove the unplayed indicator icon.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stone Gallery")
    void PlaySelectedStone();

    /**
     * Forces a refresh of the currently selected stone's detail view.
     * Call this from Blueprint after a Memory Stone cinematic ends to update
     * the played/unplayed indicator without reopening the gallery.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stone Gallery")
    void RefreshSelectedEntry();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns "X of 31 Collected" formatted progress text for the header.
     * Uses MemoryStoneTotal constant so the widget doesn't need to know the number.
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stone Gallery")
    FText GetProgressText() const;

    /**
     * Returns the StoneID of the currently selected stone, or NAME_None if nothing selected.
     * Blueprint uses this to highlight the selected entry in the grid.
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stone Gallery")
    FName GetSelectedStoneID() const;

    /**
     * Returns true if the gallery is currently open (between OpenGallery and CloseGallery calls).
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stone Gallery")
    bool IsGalleryOpen() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // Blueprint subclass implements all visual responses here.
    // C++ only fires these — it never polls for their completion.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the gallery opens.
     * Build the full 31-entry grid here. For each entry:
     *   - IsStoneCollected() → full image vs silhouette
     *   - IsstonePlayed()    → show or hide UnplayedIndicatorIcon glow
     *   - SequenceNumber     → ordering (already sorted in AllStones array)
     *
     * @param AllStones  All 31 data assets sorted by SequenceNumber.
     *                   Each entry is non-null (manager validated at Initialize).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Memory Stone Gallery")
    void OnGalleryOpened(const TArray<UVMemoryStoneData*>& AllStones);

    /**
     * Called when the gallery closes.
     * Play a close animation and then call RemoveFromParent().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Memory Stone Gallery")
    void OnGalleryClosed();

    /**
     * Called when the player clicks a COLLECTED stone entry.
     * Show the detail panel with the stone's data.
     *
     * @param StoneData      The data asset for the selected stone. Never null here.
     * @param bIsCollected   Always true at this call site — uncollected entries fire
     *                       OnLockedStoneClicked instead.
     * @param bHasBeenPlayed True if the player has played this stone at least once.
     *                       Use this to show/hide the unplayed indicator in the detail panel.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Memory Stone Gallery")
    void OnStoneEntrySelected(UVMemoryStoneData* StoneData, bool bIsCollected, bool bHasBeenPlayed);

    /**
     * Called when the player clicks a NOT-YET-COLLECTED stone slot.
     * Show a brief "Memory Stone not yet found" hint (location breadcrumb, if desired).
     * The locked silhouette remains — no detail panel is shown.
     *
     * @param StoneID  The uncollected stone's ID (for region/kingdom lookup if needed).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Memory Stone Gallery")
    void OnLockedStoneClicked(FName StoneID);

    /**
     * Called when a new stone is collected while the gallery is open.
     * Refresh that specific slot from silhouette to collected state.
     * Also update the progress text.
     *
     * @param NewStoneID  The StoneID of the newly collected stone.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Memory Stone Gallery")
    void OnNewStoneCollectedWhileOpen(FName NewStoneID);

    /**
     * Called when the progress count changes (stone collected while gallery is open).
     * Update the header progress text.
     *
     * @param CollectedCount  New collected count.
     * @param TotalCount      Always MemoryStoneTotal (31) — passed as a convenience param.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Memory Stone Gallery")
    void OnProgressUpdated(int32 CollectedCount, int32 TotalCount);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached pointer to VMemoryStoneManager set in NativeConstruct.
     * Null-checked before every use — the subsystem is always present during play
     * but defensive checks keep the widget safe if ever constructed outside normal flow.
     */
    UPROPERTY()
    TObjectPtr<UVMemoryStoneManager> CachedStoneMgr;

    /**
     * The StoneID of the entry currently selected in the gallery.
     * NAME_None when no stone is selected (gallery just opened, or selection cleared).
     */
    FName SelectedStoneID = NAME_None;

    /** True between OpenGallery() and CloseGallery() calls. */
    bool bGalleryOpen = false;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VMemoryStoneManager::OnStoneCollected in NativeConstruct.
     * Fires OnNewStoneCollectedWhileOpen and OnProgressUpdated so Blueprint
     * can refresh the affected grid slot and header count.
     *
     * @param CollectedStoneID  The StoneID of the newly collected stone.
     */
    UFUNCTION()
    void HandleStoneCollected(FName CollectedStoneID);
};
