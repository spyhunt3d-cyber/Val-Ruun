#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VInnRestSequenceWidget.generated.h"

// Forward declarations — full headers in .cpp to keep compile times fast.
class UVCurrencyManager;
class UVTimeSubsystem;
class UVCampfireSystem;
class UVWaystoneSubsystem;
class UVQuestManager;
class UVNotificationSystem;
class UVRumorBoard;
class UVCompanionManager;
class UVConfirmationDialogWidget;
class UVTacticalAdvisorSystem;   // Phase 72 — zone advisory at end of inn rest


/**
 * EInnRestStep
 *
 * Tracks which step of the inn rest sequence is currently executing.
 * AdvanceStep() increments this and routes to the appropriate handler.
 *
 * Steps with an asterisk (*) are asynchronous — they wait for Blueprint or
 * external events (player input, cutscene end) before calling AdvanceStep().
 */
UENUM(BlueprintType)
enum class EInnRestStep : uint8
{
    /** Not started yet — idle state before BeginInnRest() is called. */
    Idle                    UMETA(DisplayName = "Idle"),

    /** Step 1: Show cost confirmation dialog. *Async* — waits for player. */
    ShowCostConfirmation    UMETA(DisplayName = "Show Cost Confirmation"),

    /** Step 2: Deduct gold via VCurrencyManager. Synchronous. */
    DeductGold              UMETA(DisplayName = "Deduct Gold"),

    /** Step 3: Play rest fade/animation. *Async* — waits for Blueprint anim. */
    PlayRestAnimation       UMETA(DisplayName = "Play Rest Animation"),

    /** Step 4: Restore all party HP and MP to full. Synchronous. */
    RestorePartyHPMP        UMETA(DisplayName = "Restore Party HP/MP"),

    /** Step 5: Restore Waystone charges via VWaystoneSubsystem. Synchronous. */
    RestoreWaystoneCharges  UMETA(DisplayName = "Restore Waystone Charges"),

    /** Step 6: Advance time to morning (InnRestMorningTime) via VTimeSubsystem. Synchronous. */
    AdvanceTimeMorning      UMETA(DisplayName = "Advance Time to Morning"),

    /** Step 7: Check VCampfireSystem for an eligible scene. Synchronous gate. */
    CheckCampfireScene      UMETA(DisplayName = "Check Campfire Scene"),

    /**
     * Step 8: Play campfire scene if one was triggered.
     * *Async* — waits for the scene renderer (Blueprint/Sequencer) to finish.
     * Skipped if CheckCampfireScene found no eligible scene.
     */
    PlayCampfireScene       UMETA(DisplayName = "Play Campfire Scene"),

    /** Step 9: Notify VRumorBoard to mark chapter transition state. Synchronous. */
    UpdateQuestBoards       UMETA(DisplayName = "Update Quest Boards"),

    /**
     * Step 10: Show companion swap option.
     * *Async* — waits for player to confirm or skip.
     */
    ShowCompanionSwap       UMETA(DisplayName = "Show Companion Swap"),

    /**
     * Step 11: Show the tactical advisory panel for the next destination zone.
     * Reads VTacticalAdvisorSystem for the current zone's threat data and
     * fires OnShowTacticalAdvisory(ZoneID). *Async* — waits for the player
     * to dismiss the panel (NotifyTacticalAdvisoryDismissed).
     * Skipped automatically if the current zone has no ThreatData (city/safe zone).
     *
     * Phase 72 — Companion Tactical Advisory
     */
    ShowTacticalAdvisory    UMETA(DisplayName = "Show Tactical Advisory"),

    /**
     * Step 12: Show manual save offer.
     * *Async* — waits for player to accept or decline.
     */
    ShowSaveOffer           UMETA(DisplayName = "Show Save Offer"),

    /** All steps complete — sequence is finished. */
    Complete                UMETA(DisplayName = "Complete"),
};


/**
 * UVInnRestSequenceWidget
 *
 * Orchestrates the full 11-step inn rest flow as an ordered state machine.
 *
 * STEP OVERVIEW
 * ─────────────
 * 1. Cost confirmation dialog (VConfirmationDialogWidget)
 * 2. Deduct gold (VCurrencyManager::SpendGold)
 * 3. Rest fade animation (BlueprintImplementableEvent)
 * 4. Restore HP/MP all party (AVBaseCharacter full restore)
 * 5. Restore Waystone charges (VWaystoneSubsystem::RestoreCharges)
 * 6. Advance time to 8 AM (VTimeSubsystem::SetTimeOfDay)
 * 7. Check campfire scene (VCampfireSystem::TriggerInnRest)
 * 8. Play campfire scene if triggered (async — waits for scene complete)
 * 9. Notify rumor board of inn visit (VRumorBoard)
 * 10. Show companion swap option (async — waits for player)
 * 11. Show manual save offer (async — waits for player)
 *
 * ASYNC STEPS
 * ───────────
 * Steps 1, 3, 8, 10, 11 are asynchronous. Blueprint fires the corresponding
 * Notify* function when the async work is done so AdvanceStep() can continue.
 * Do NOT call AdvanceStep() directly from Blueprint — use the Notify* functions.
 *
 * INN COST
 * ────────
 * Pass the correct inn cost (InnRestCostHamlet or InnRestCostCapital from
 * VGameConstants) to BeginInnRest(). The widget enforces affordability; if
 * the player cannot afford it, the sequence aborts at Step 1.
 *
 * GDD reference: § 7.4 — Inn System
 * Phase 55
 */
UCLASS(Abstract)
class VGAME_API UVInnRestSequenceWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start the inn rest sequence from Step 1.
     * Safe to call only when CurrentStep == Idle — logs a warning otherwise.
     *
     * @param InCostGold        Gold cost for this rest (from VGameConstants).
     * @param InInnDisplayName  The inn's display name for the confirmation dialog.
     *                          Example: "Dustmere Waystation" or "The Amber Hall".
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void BeginInnRest(int32 InCostGold, const FText& InInnDisplayName);

    /**
     * Abort the sequence at any step and return to Idle.
     * Call this if the player enters combat during the sequence, or if
     * VCurrencyManager::SpendGold fails unexpectedly.
     * Fires OnSequenceAborted.
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void AbortSequence();

    /**
     * Returns the current step of the sequence.
     * Blueprint uses this to check state before calling Notify* functions.
     */
    UFUNCTION(BlueprintPure, Category = "Inn Rest")
    EInnRestStep GetCurrentStep() const { return CurrentStep; }


    // ─────────────────────────────────────────────────────────────────────
    // ASYNC STEP COMPLETION NOTIFICATIONS
    // Blueprint calls these when async work finishes.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Step 1 completion — player confirmed the cost dialog.
     * Advances to Step 2 (DeductGold).
     * Called by Blueprint's OnConfirmed binding on VConfirmationDialogWidget.
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void NotifyCostConfirmed();

    /**
     * Step 1 cancel — player dismissed the dialog.
     * Aborts the sequence cleanly — no gold is deducted.
     * Called by Blueprint's OnCancelled binding on VConfirmationDialogWidget.
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void NotifyCostCancelled();

    /**
     * Step 3 completion — rest fade animation finished.
     * Advances to Step 4 (RestorePartyHPMP).
     * Blueprint calls this at the end of the blackout/fade animation.
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void NotifyRestAnimationComplete();

    /**
     * Step 8 completion — campfire scene finished playing.
     * Advances to Step 9 (UpdateQuestBoards).
     * Blueprint calls this when the scene renderer signals completion.
     * If no scene played (step 8 was skipped), this should NOT be called.
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void NotifyCampfireSceneComplete();

    /**
     * Step 10 completion — player finished the companion swap screen.
     * Advances to Step 11 (ShowSaveOffer).
     * Blueprint calls this when the companion swap dialog is closed.
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void NotifyCompanionSwapComplete();

    /**
     * Step 11 completion — tactical advisory panel was dismissed by the player.
     * Advances to Step 12 (ShowSaveOffer).
     * Blueprint calls this when the advisory widget fires its dismiss event.
     * Phase 72.
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void NotifyTacticalAdvisoryDismissed();

    /**
     * Step 12 completion — player accepted or declined the save offer.
     * Advances to Complete.
     * Blueprint calls this when the save dialog closes (accept or skip).
     */
    UFUNCTION(BlueprintCallable, Category = "Inn Rest")
    void NotifySaveOfferComplete();


    // ─────────────────────────────────────────────────────────────────────
    // STATE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the gold cost passed to BeginInnRest().
     * Blueprint uses this to populate the confirmation dialog cost row.
     */
    UFUNCTION(BlueprintPure, Category = "Inn Rest")
    int32 GetInnCostGold() const { return CostGold; }

    /**
     * Returns true if a campfire scene was triggered in Step 7.
     * Blueprint uses this to know whether to show the campfire scene overlay (Step 8).
     */
    UFUNCTION(BlueprintPure, Category = "Inn Rest")
    bool WasCampfireSceneTriggered() const { return bCampfireSceneTriggered; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Step 3: Play the rest fade/blackout animation.
     * Must call NotifyRestAnimationComplete() when the animation ends.
     * Minimum duration should be ~1 second for visual readability.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn Rest")
    void OnPlayRestAnimation();

    /**
     * Step 8: A campfire scene was selected and is ready to play.
     * Blueprint shows the campfire scene overlay and plays the scene identified by SceneID.
     * Must call NotifyCampfireSceneComplete() when the scene ends.
     *
     * @param SceneID  The ID of the campfire scene to play (from VCampfireSystem).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn Rest")
    void OnPlayCampfireScene(FName SceneID);

    /**
     * Step 10: Show the companion swap panel.
     * Blueprint opens VPartySwapWidget or equivalent.
     * Must call NotifyCompanionSwapComplete() when the panel is closed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn Rest")
    void OnShowCompanionSwap();

    /**
     * Step 11: Show the tactical advisory for the current zone.
     * Blueprint opens VZoneBiomeInfoPanel or a lightweight advisory widget for
     * the given ZoneID. Must call NotifyTacticalAdvisoryDismissed() when dismissed.
     * Only fired when the zone has combat ThreatData.
     *
     * @param ZoneID  Current zone the player is resting in.
     * Phase 72.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn Rest")
    void OnShowTacticalAdvisory(FName ZoneID);

    /**
     * Step 11: Show the save offer dialog (one-button prompt: "Save game? Yes / Not now").
     * Blueprint shows a small confirmation or custom dialog.
     * Must call NotifySaveOfferComplete() when the player responds.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn Rest")
    void OnShowSaveOffer();

    /**
     * Fired when all 11 steps complete successfully.
     * Blueprint hides the widget and returns control to the exploration HUD.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn Rest")
    void OnSequenceComplete();

    /**
     * Fired by AbortSequence(). Blueprint hides the widget and restores the
     * previous UI state (inn menu, exploration HUD, etc.).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn Rest")
    void OnSequenceAborted();


protected:

    /** NativeConstruct — validate subsystem availability at widget creation. */
    virtual void NativeConstruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE MACHINE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Advance to the next step and execute it.
     * Called internally after each synchronous step completes,
     * or from Notify* functions after each async step completes.
     */
    void AdvanceStep();

    /**
     * Execute the action for CurrentStep.
     * Synchronous steps complete and call AdvanceStep() immediately.
     * Asynchronous steps return without advancing — Notify* functions do so later.
     */
    void ExecuteCurrentStep();

    // ─────────────────────────────────────────────────────────────────────
    // STEP IMPLEMENTATIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Step 1: Show the cost confirmation dialog.
     * Async — waits for NotifyCostConfirmed() or NotifyCostCancelled().
     */
    void StepShowCostConfirmation();

    /**
     * Step 2: Deduct CostGold from VCurrencyManager.
     * Aborts if SpendGold fails (should not happen after Step 1 confirmed affordability).
     */
    void StepDeductGold();

    /**
     * Step 3: Fire OnPlayRestAnimation.
     * Async — waits for NotifyRestAnimationComplete().
     */
    void StepPlayRestAnimation();

    /**
     * Step 4: Restore HP and MP to full for all party members.
     * Uses VCompanionManager to get party actor list.
     */
    void StepRestorePartyHPMP();

    /**
     * Step 5: Restore all Waystone charges to MaxCharges.
     */
    void StepRestoreWaystoneCharges();

    /**
     * Step 6: Set time to InnRestMorningTime (8 AM) via VTimeSubsystem.
     */
    void StepAdvanceTimeMorning();

    /**
     * Step 7: Call VCampfireSystem::TriggerInnRest().
     * Sets bCampfireSceneTriggered based on the result.
     * If no scene, skips Step 8 automatically.
     */
    void StepCheckCampfireScene();

    /**
     * Step 8: Fire OnPlayCampfireScene with the triggered scene ID.
     * Async — waits for NotifyCampfireSceneComplete().
     * Only reached when bCampfireSceneTriggered == true.
     */
    void StepPlayCampfireScene();

    /**
     * Step 9: Notify VRumorBoard that an inn rest occurred.
     * Triggers any board state that is gated on rest events.
     */
    void StepUpdateQuestBoards();

    /**
     * Step 10: Fire OnShowCompanionSwap.
     * Async — waits for NotifyCompanionSwapComplete().
     */
    void StepShowCompanionSwap();

    /**
     * Step 11: Query VTacticalAdvisorSystem for the current zone.
     * If the zone has ThreatData, fires OnShowTacticalAdvisory(ZoneID).
     * Async — waits for NotifyTacticalAdvisoryDismissed().
     * If the zone has no ThreatData (city/safe zone), calls AdvanceStep() immediately.
     * Phase 72.
     */
    void StepShowTacticalAdvisory();

    /**
     * Step 12: Fire OnShowSaveOffer.
     * Async — waits for NotifySaveOfferComplete().
     */
    void StepShowSaveOffer();

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM ACCESSORS
    // ─────────────────────────────────────────────────────────────────────

    /** Returns VCurrencyManager or logs a warning and returns null. */
    UVCurrencyManager*      GetCurrencyManager() const;

    /** Returns VTimeSubsystem or logs a warning and returns null. */
    UVTimeSubsystem*        GetTimeSubsystem() const;

    /** Returns VCampfireSystem or logs a warning and returns null. */
    UVCampfireSystem*       GetCampfireSystem() const;

    /** Returns UVWaystoneSubsystem or logs a warning and returns null. */
    UVWaystoneSubsystem*    GetWaystoneSubsystem() const;

    /** Returns VNotificationSystem or logs a warning and returns null. */
    UVNotificationSystem*   GetNotificationSystem() const;

    /** Returns VCompanionManager or logs a warning and returns null. */
    UVCompanionManager*     GetCompanionManager() const;

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Which step is currently executing. */
    EInnRestStep CurrentStep = EInnRestStep::Idle;

    /** Gold cost passed to BeginInnRest(). Used in Step 2. */
    int32 CostGold = 0;

    /** Inn display name for the confirmation dialog title. */
    FText InnDisplayName;

    /**
     * Set by StepCheckCampfireScene(). True if VCampfireSystem selected a scene.
     * Controls whether Step 8 runs or is skipped.
     */
    bool bCampfireSceneTriggered = false;

    /**
     * The scene ID returned by VCampfireSystem::TriggerInnRest().
     * Passed to Blueprint in OnPlayCampfireScene() when Step 8 runs.
     * Captured from VCampfireSystem::OnCampfireSceneTriggered delegate.
     */
    FName TriggeredSceneID;

    /**
     * True while OnCampfireSceneTriggered is bound via AddDynamic.
     * Set in StepCheckCampfireScene(), cleared after RemoveDynamic.
     * Cannot use FDelegateHandle — OnCampfireSceneTriggered is a
     * DECLARE_DYNAMIC_MULTICAST_DELEGATE that only supports AddDynamic/RemoveDynamic.
     */
    bool bCampfireDelegateBound = false;

    /**
     * Receives the scene ID broadcast by VCampfireSystem::OnCampfireSceneTriggered.
     * Must be a UFUNCTION — dynamic multicast delegates require named UE reflection
     * functions for binding, not lambdas.
     * Bound temporarily in StepCheckCampfireScene() and unbound immediately after.
     */
    UFUNCTION()
    void HandleCampfireSceneTriggered(FName SceneID);
};
