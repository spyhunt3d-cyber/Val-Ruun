#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VGameOverWidget.generated.h"

// Forward declarations — full headers in .cpp only
class UVGameFlowManager;


/**
 * EVGameOverPhase
 *
 * The sequential animation phases of the Game Over screen.
 *
 *   Idle → FadeIn → Hold → OptionsVisible → FadingOut → Complete
 *
 * NativeTick drives the timer-based transitions (FadeIn, Hold, FadingOut).
 * OptionsVisible has no timer — it waits for explicit player input.
 *
 * Phase 67 — Game Over Screen & First Boot
 */
UENUM(BlueprintType)
enum class EVGameOverPhase : uint8
{
    /** Widget constructed but HandleGameOverTriggered() not yet called. */
    Idle           UMETA(DisplayName = "Idle"),

    /**
     * Screen fades in from transparent to full dark (#0A0C14).
     * Duration: GameOverFadeInSeconds (0.6s).
     * Blueprint starts the Nullrift ambient Niagara particle field during this phase.
     */
    FadeIn         UMETA(DisplayName = "Fade In"),

    /**
     * Screen is fully dark + particle field visible.
     * "The Unveiled Fall" title text fades in during this phase (Blueprint-driven).
     * Duration: GameOverOptionsDelaySeconds (2.0s).
     * Options are hidden and non-interactive during this phase.
     */
    Hold           UMETA(DisplayName = "Hold"),

    /**
     * Both option buttons ("Try Again" / "Return to Last Save") have faded in
     * and are interactive. No automatic timeout — player must press a button.
     */
    OptionsVisible UMETA(DisplayName = "Options Visible"),

    /**
     * Player has pressed a button. The screen fades out before the load call fires.
     * Duration: GameOverFadeInSeconds (0.6s, symmetric with FadeIn).
     * VGameFlowManager is called at the END of this phase, not at the start.
     */
    FadingOut      UMETA(DisplayName = "Fading Out"),

    /**
     * Sequence complete. Blueprint's OnPhaseChanged handler should call
     * RemoveFromParent() here (the VGameFlowManager call already fired).
     */
    Complete       UMETA(DisplayName = "Complete")
};


/**
 * UVGameOverWidget
 *
 * Full-screen "The Unveiled Fall" screen shown when the entire party is wiped
 * on Normal or Hard difficulty.
 *
 * VISUAL SPEC (Art Direction § 4)
 * ─────────────────────────────────
 * Background:   Full screen, deep dark #0A0C14
 * Particle FX:  Silver-white (#E0DEDE) Nullrift ambient particle field
 *               rendered behind the title text. Blueprint assigns the
 *               Niagara system asset to the particle component.
 * Title text:   "The Unveiled Fall" — Druun Script font, Large text size.
 *               Centered both horizontally and vertically on screen.
 * Options:      Two buttons hidden for the first 2 seconds, then fade in.
 *               "Try Again"           → reloads most-recent auto-save
 *               "Return to Last Save" → reloads auto-save + inn warp (Hard)
 * Audio:        NO kingdom music. Only the Nullrift ambient audio modifier
 *               (bass-stripped silence). Blueprint fires the audio event
 *               via VAudioManager in response to OnPhaseChanged(Hold).
 *
 * WOVEN PATH BEHAVIOR (Easy difficulty)
 * ──────────────────────────────────────
 * VGameFlowManager::NotifyPartyDefeated() sets bAutoRevive=true on Easy.
 * This widget is NOT shown — HandleGameOverTriggered(true) returns early.
 * The VHUD shows the auto-revive notification independently.
 *
 * HOW TO USE
 * ───────────
 * Blueprint (typically VHUD) binds to VGameFlowManager::OnGameOverTriggered,
 * creates this widget, adds it to viewport at GameOverWidgetZOrder (200),
 * then calls HandleGameOverTriggered(bAutoRevive) from the delegate.
 *
 * GDD reference: § 14 — Game Over Screen
 * Phase 67 — Game Over Screen & First Boot
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVGameOverWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called every frame while the widget is in the viewport.
     * Advances timers for FadeIn, Hold, and FadingOut phases only.
     * OptionsVisible has no timer — the tick is effectively idle then.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the entire party is wiped out.
     * Bind this to VGameFlowManager::OnGameOverTriggered from Blueprint.
     *
     * On Easy difficulty (bAutoRevive=true): returns immediately — the
     * protagonist auto-revives in combat, so this screen never appears.
     *
     * On Normal/Hard (bAutoRevive=false): begins the FadeIn phase.
     *
     * @param bAutoRevive  True on Easy — widget does nothing and stays Idle.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Over")
    void HandleGameOverTriggered(bool bAutoRevive);


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER ACTIONS (bind to Blueprint button press events)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player presses "Try Again."
     * Only valid during the OptionsVisible phase — logs a warning otherwise.
     *
     * Records the choice and transitions to FadingOut.
     * When FadingOut completes, calls VGameFlowManager::NotifyGameOverRetry()
     * to reload the most recent auto-save.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Over")
    void NotifyTryAgainPressed();

    /**
     * Called when the player presses "Return to Last Save."
     * Only valid during the OptionsVisible phase.
     *
     * Records the choice and transitions to FadingOut.
     * When FadingOut completes, calls VGameFlowManager::NotifyGameOverReturnToInn()
     * to reload the auto-save and (on Hard) warp to the last inn.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Over")
    void NotifyReturnToLastSavePressed();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the current animation phase. Blueprint uses this to show/hide UI. */
    UFUNCTION(BlueprintPure, Category = "Game Over")
    EVGameOverPhase GetCurrentPhase() const { return CurrentPhase; }

    /**
     * Returns true when the option buttons should be visible and interactive.
     * Blueprint can bind button Visibility to this query.
     * Equivalent to: CurrentPhase == EVGameOverPhase::OptionsVisible
     */
    UFUNCTION(BlueprintPure, Category = "Game Over")
    bool AreOptionsVisible() const { return CurrentPhase == EVGameOverPhase::OptionsVisible; }

    /**
     * Returns a 0.0–1.0 alpha for the full-screen overlay panel.
     *
     * FadeIn:           ramps 0→1 over GameOverFadeInSeconds
     * Hold/Options:     always 1.0 (fully opaque)
     * FadingOut:        ramps 1→0 over GameOverFadeInSeconds
     * Idle/Complete:    0.0
     *
     * Blueprint binds the root widget's RenderOpacity to this each tick.
     * Do NOT cache this value — read it fresh every tick.
     */
    UFUNCTION(BlueprintPure, Category = "Game Over")
    float GetOverlayAlpha() const;

    /**
     * Returns the Hold phase progress as a 0.0–1.0 normalized value.
     * 0.0 = first frame of Hold, 1.0 = Hold complete (options about to appear).
     * Returns 1.0 in all phases after Hold.
     * Blueprint can use this to drive a subtle title text reveal effect.
     */
    UFUNCTION(BlueprintPure, Category = "Game Over")
    float GetHoldProgress() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires whenever the phase changes. Blueprint handles all visual responses here.
     *
     * Recommended Blueprint responses per phase:
     *   FadeIn         → Play fade-in animation on the root overlay panel
     *   Hold           → Start Nullrift audio (VAudioManager), fade-in title text
     *   OptionsVisible → Fade-in the two option buttons
     *   FadingOut      → Play fade-out animation
     *   Complete       → RemoveFromParent()
     *
     * @param NewPhase  The phase that just became active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Game Over")
    void OnPhaseChanged(EVGameOverPhase NewPhase);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Active animation phase. Only written via SetPhase() — never directly. */
    EVGameOverPhase CurrentPhase = EVGameOverPhase::Idle;

    /** Time elapsed in the current phase (seconds). Reset to 0 by SetPhase(). */
    float PhaseTimer = 0.0f;

    /**
     * Which VGameFlowManager function to call after FadingOut completes.
     * true  = NotifyGameOverRetry()     ("Try Again")
     * false = NotifyGameOverReturnToInn() ("Return to Last Save")
     * Set by the respective Notify* functions before transitioning to FadingOut.
     */
    bool bChoiceTryAgain = true;

    /**
     * True once NotifyTryAgainPressed or NotifyReturnToLastSavePressed has been called.
     * Guards against double-presses (input buffering can fire UMG events twice).
     * Reset only if the widget is reconstructed (Idle state).
     */
    bool bChoiceMade = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Transition to a new phase.
     * Resets PhaseTimer to 0.0f and fires OnPhaseChanged(NewPhase).
     * ALL phase changes must go through this function — never set CurrentPhase directly.
     *
     * @param NewPhase  The phase to enter.
     */
    void SetPhase(EVGameOverPhase NewPhase);

    /** Advances FadeIn timer. Transitions to Hold when GameOverFadeInSeconds elapses. */
    void TickFadeIn(float DeltaTime);

    /** Advances Hold timer. Transitions to OptionsVisible when GameOverOptionsDelaySeconds elapses. */
    void TickHold(float DeltaTime);

    /**
     * Advances FadingOut timer. When GameOverFadeInSeconds elapses:
     *   1. Calls ExecutePlayerChoice() to fire the VGameFlowManager load call.
     *   2. Transitions to Complete.
     */
    void TickFadingOut(float DeltaTime);

    /**
     * Fires the appropriate VGameFlowManager function based on bChoiceTryAgain.
     * Called once at the end of TickFadingOut before transitioning to Complete.
     * Logs a warning and no-ops if the GameInstance or VGameFlowManager is null.
     */
    void ExecutePlayerChoice();
};
