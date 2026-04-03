#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VUnveiledRankDisplayData.h"   // EVUnveiledRank, UVUnveiledRankDisplayData
#include "VUnveiledRankManager.h"        // FVRankProgressData
#include "VUnveiledRankWidget.generated.h"

// Forward declarations
class UVUnveiledRankManager;


/**
 * UVUnveiledRankWidget
 *
 * Displays the player's current Unveiled Rank badge, progress bar toward
 * the next rank, and cumulative Unveiled Marks earned (all-time).
 *
 * SHOWS IN:
 *   • Guild Post screen — header area, whenever the player visits a post
 *   • Pause menu — character/guild tab
 *
 * BLUEPRINT SETUP CONTRACT
 * ─────────────────────────
 * Create a Blueprint subclass of this widget (WBP_UnveiledRankWidget) and:
 *   1. Populate DisplayDataAssets with all 6 rank DataAssets in enum order:
 *        [0] = DA_Rank_Outsider
 *        [1] = DA_Rank_Iron
 *        [2] = DA_Rank_Bronze
 *        [3] = DA_Rank_Silver
 *        [4] = DA_Rank_Gold
 *        [5] = DA_Rank_BlackMark
 *   2. Implement OnRankDataReady — bind badge texture, rank name, rank color,
 *      progress bar fill, and cumulative marks label from the provided data.
 *   3. Implement OnProgressUpdated — animate the progress bar fill and update
 *      the marks label when marks are awarded or quests completed mid-session.
 *   4. Implement OnRankUp — play the rank-up animation, swap the badge texture
 *      and color, then call Refresh() when the animation settles.
 *
 * DELEGATE FLOW
 * ──────────────
 * NativeConstruct:
 *   Binds to VUnveiledRankManager::OnRankAdvanced and OnProgressUpdated.
 *   Fires OnRankDataReady immediately with the current state.
 *
 * Mid-session (no rank-up):
 *   VUnveiledRankManager::OnProgressUpdated → HandleProgressUpdated()
 *   → fires OnProgressUpdated(ProgressData) for Blueprint to animate the bar.
 *
 * On rank-up:
 *   VUnveiledRankManager::OnRankAdvanced → HandleRankAdvanced()
 *   → fires OnRankUp(NewProgressData, NewDisplayData) for Blueprint animation.
 *
 * GDD reference:       § 8.1 — Guild tiers
 * ARCHITECTURE.md ref: § 6 — VUnveiledRankManager
 */
UCLASS(Abstract)
class VALDRUUN_API UVUnveiledRankWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY DATA ASSETS — assigned in Blueprint editor
    // ─────────────────────────────────────────────────────────────────────

    /**
     * One DataAsset per EVUnveiledRank value, in enum order (indices 0–5).
     * Assign all 6 slots in the Blueprint subclass:
     *   [0] = DA_Rank_Outsider   [3] = DA_Rank_Silver
     *   [1] = DA_Rank_Iron       [4] = DA_Rank_Gold
     *   [2] = DA_Rank_Bronze     [5] = DA_Rank_BlackMark
     * GetDisplayDataForRank() logs a warning and returns nullptr if a slot is missing.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rank Display")
    TArray<TObjectPtr<UVUnveiledRankDisplayData>> DisplayDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — callable from Blueprint
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current rank progress snapshot for Blueprint bindings.
     * Safe to call at any time after NativeConstruct.
     * Returns a default Outsider snapshot if VUnveiledRankManager is unavailable.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    FVRankProgressData GetCurrentProgressData() const;

    /**
     * Returns the display data asset for the given rank.
     * Returns nullptr and logs a warning if DisplayDataAssets is not fully populated.
     *
     * @param Rank  The rank to look up display data for.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    UVUnveiledRankDisplayData* GetDisplayDataForRank(EVUnveiledRank Rank) const;

    /**
     * Forces an immediate refresh of all rank display elements.
     * Call this when the Guild Post screen opens to ensure the widget reflects
     * any rank changes that happened since it was last visible.
     * Fires OnRankDataReady with the current state.
     */
    UFUNCTION(BlueprintCallable, Category = "Unveiled Rank")
    void Refresh();


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VUnveiledRankManager, binds to its advancement and progress delegates,
     * then fires OnRankDataReady so Blueprint populates all display elements on open.
     */
    virtual void NativeConstruct() override;

    /**
     * Removes delegate bindings to prevent stale callbacks after the widget
     * is removed from the viewport.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS — implement in WBP_UnveiledRankWidget
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired once on NativeConstruct (and again via Refresh()) with the current state.
     * Blueprint: set badge texture (DisplayData.RankBadgeTexture), rank name label
     * (DisplayData.RankName), color tint (DisplayData.RankColor), progress bar fill
     * (ProgressData.ProgressPercent), and the cumulative marks label
     * (ProgressData.CumulativeMarksEarned).
     *
     * @param ProgressData  Current rank advancement snapshot.
     * @param DisplayData   Art/copy data for the current rank. May be nullptr if
     *                      DisplayDataAssets is not fully populated — guard against this.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Unveiled Rank")
    void OnRankDataReady(const FVRankProgressData& ProgressData,
        UVUnveiledRankDisplayData* DisplayData);

    /**
     * Fired when marks are awarded or quests completed without a rank-up occurring.
     * Blueprint: animate the progress bar fill toward ProgressData.ProgressPercent
     * and update the cumulative marks label to ProgressData.CumulativeMarksEarned.
     *
     * @param ProgressData  Updated advancement snapshot.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Unveiled Rank")
    void OnProgressUpdated(const FVRankProgressData& ProgressData);

    /**
     * Fired when the player advances to a new rank tier.
     * Blueprint: play the rank-up pop-up animation, swap badge texture and color to
     * NewDisplayData values, update the rank name label, then call Refresh() once
     * the animation settles so the widget reflects the final state.
     *
     * @param NewProgressData  Advancement snapshot after the rank change.
     * @param NewDisplayData   Art/copy data for the newly earned rank. May be nullptr
     *                         if DisplayDataAssets is not fully populated.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Unveiled Rank")
    void OnRankUp(const FVRankProgressData& NewProgressData,
        UVUnveiledRankDisplayData* NewDisplayData);


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VUnveiledRankManager::OnRankAdvanced.
     * Fires OnRankUp with fresh progress data and the new rank's display asset.
     *
     * @param OldRank  The rank that was just left.
     * @param NewRank  The rank that was just entered.
     */
    UFUNCTION()
    void HandleRankAdvanced(EVUnveiledRank OldRank, EVUnveiledRank NewRank);

    /**
     * Bound to VUnveiledRankManager::OnProgressUpdated.
     * Fires OnProgressUpdated so Blueprint can animate the bar without a rank-up.
     *
     * @param Rank  The current rank (unchanged; included for Blueprint convenience).
     */
    UFUNCTION()
    void HandleProgressUpdated(EVUnveiledRank Rank);


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached pointer to VUnveiledRankManager — set on NativeConstruct,
     * cleared on NativeDestruct. Always guarded by IsValid() before use.
     */
    UPROPERTY()
    TObjectPtr<UVUnveiledRankManager> RankManager;
};
