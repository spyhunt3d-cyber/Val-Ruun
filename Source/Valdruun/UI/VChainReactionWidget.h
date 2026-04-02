#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/VChainReactionData.h"
#include "VChainReactionWidget.generated.h"


/**
 * UVChainReactionWidget
 *
 * Flash notification widget shown when a chain reaction fires during combat.
 * Displays the chain's name and element icons, then auto-dismisses after
 * ValdruunConstants::ChainReactionNotificationSeconds (2.0s).
 *
 * LAYOUT (implement in Blueprint):
 * ─────────────────────────────────
 *   Left element icon  — SetupElementIcon from UVChainReactionData
 *   "+" symbol         — static decoration
 *   Right element icon — TriggerElementIcon from UVChainReactionData
 *   Chain name banner  — ChainDisplayName (e.g. "GLACIAL BURST")
 *   Dismiss bar        — thin progress bar driven by GetDismissProgress() [0→1]
 *                        fades out as the timer counts down
 *   Background panel   — tinted by BannerColor from UVChainReactionData
 *
 * QUEUE BEHAVIOUR
 * ────────────────
 * This widget supports a built-in queue so rapid back-to-back chains
 * display correctly without overlapping. When ShowChain() is called while
 * a chain is already showing, the new chain is added to PendingChains.
 * OnAutoDismiss (Blueprint) should call DismissAndShowNext() to advance the queue.
 *
 * Z-ORDER
 * ────────
 * Add to viewport at ChainReactionWidgetZOrder (30) from VGameConstants.h.
 * Sits above the combat HUD but below the skill menu overlays.
 *
 * BATTLE MANAGER BLUEPRINT SETUP
 * ────────────────────────────────
 * Bind to UVChainReactionTracker::OnChainReactionFired.
 * On fire: call CreateWidget<UVChainReactionWidget> if none exists, or reuse the existing one.
 * Call ShowChain(ChainData) — the widget handles queuing internally.
 * Add to viewport at ZOrder 30 if not already in the viewport.
 *
 * GDD reference: § 3.5 — Chain Reactions
 * Phase:         34 — Chain Reaction Tracker
 */
UCLASS(Abstract)
class VALDRUUN_API UVChainReactionWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // WIDGET LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes internal state. Does NOT show a chain — call ShowChain() explicitly.
     * Called automatically by UMG when the widget is first created.
     */
    virtual void NativeConstruct() override;

    /**
     * Ticks the auto-dismiss countdown for the currently displayed chain.
     * Only active while bChainActive is true.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // PUBLIC API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show the given chain reaction notification immediately.
     *
     * If another chain is currently displaying, the new chain is queued and
     * will be shown automatically when the current one dismisses.
     *
     * @param ChainData  The DataAsset for the chain that just fired. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Chain Reaction")
    void ShowChain(UVChainReactionData* ChainData);

    /**
     * Dismiss the currently displaying chain and show the next one in the queue.
     * Blueprint calls this from its OnAutoDismiss event after the exit animation completes.
     * If the queue is empty, the widget hides itself (or removes from viewport).
     */
    UFUNCTION(BlueprintCallable, Category = "Chain Reaction")
    void DismissAndShowNext();

    /**
     * Returns the current dismiss progress as a normalized 0.0–1.0 value.
     * 0.0 = just started, 1.0 = about to dismiss.
     * Blueprint binds this to a UProgressBar Percent each tick for the countdown bar.
     */
    UFUNCTION(BlueprintPure, Category = "Chain Reaction")
    float GetDismissProgress() const;

    /**
     * Returns the number of chains currently waiting in the display queue.
     * Battle Manager Blueprint can read this to show a "combo counter" badge.
     */
    UFUNCTION(BlueprintPure, Category = "Chain Reaction")
    int32 GetPendingChainCount() const;

    /**
     * Returns the DataAsset for the chain currently being displayed.
     * Blueprint uses this in OnChainDataReady to populate all visual fields.
     * Returns null if no chain is currently active.
     */
    UFUNCTION(BlueprintPure, Category = "Chain Reaction")
    UVChainReactionData* GetCurrentChainData() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT-IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called immediately when a new chain begins displaying.
     * Blueprint should:
     *   1. Set the left element icon image to ChainData->SetupElementIcon.
     *   2. Set the right element icon image to ChainData->TriggerElementIcon.
     *   3. Set the chain name text to ChainData->ChainDisplayName.
     *   4. Set the background panel color to ChainData->BannerColor.
     *   5. Play the entrance animation (slide in, flash, etc.).
     *
     * @param ChainData  The DataAsset for the chain now being displayed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Chain Reaction")
    void OnChainDataReady(UVChainReactionData* ChainData);

    /**
     * Called when the auto-dismiss timer expires.
     * Blueprint should play the exit animation (fade out, slide out).
     * After the animation ends, Blueprint MUST call DismissAndShowNext().
     * Failure to call DismissAndShowNext() will leave the queue stalled.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Chain Reaction")
    void OnAutoDismiss();

    /**
     * Called when the queue is completely empty after DismissAndShowNext().
     * Blueprint can use this to RemoveFromParent() or hide the widget.
     * If you keep one persistent instance in the HUD, hide it here — don't destroy it.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Chain Reaction")
    void OnAllChainsDismissed();


    // ─────────────────────────────────────────────────────────────────────
    // SETTINGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * How many seconds each chain notification displays before auto-dismissing.
     * Defaults to ValdruunConstants::ChainReactionNotificationSeconds (2.0s).
     * Blueprint can read this value to set its countdown bar's total duration.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Chain Reaction")
    float NotificationDuration = 0.0f;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The DataAsset for the chain currently displayed on screen.
     * Null when no chain is active.
     */
    UPROPERTY()
    TObjectPtr<UVChainReactionData> CurrentChainData;

    /**
     * Chains waiting to be displayed after the current one dismisses.
     * ShowChain() appends here when bChainActive is true.
     * DismissAndShowNext() pops the front.
     */
    UPROPERTY()
    TArray<TObjectPtr<UVChainReactionData>> PendingChains;

    /**
     * True while a chain notification is currently showing on screen.
     * False between chains (during the exit animation or when the queue is empty).
     */
    bool bChainActive = false;

    /**
     * Remaining display time for the current chain (seconds).
     * Counts down each NativeTick. Fires OnAutoDismiss when it reaches 0.
     */
    float DismissCountdown = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin displaying the given chain: set CurrentChainData, reset countdown,
     * set bChainActive = true, fire OnChainDataReady.
     * Called by ShowChain() and DismissAndShowNext().
     *
     * @param ChainData  The chain DataAsset to display. Must not be null.
     */
    void DisplayChain(UVChainReactionData* ChainData);
};
