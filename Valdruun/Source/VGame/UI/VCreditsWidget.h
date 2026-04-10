#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VCreditsData.h"
#include "VCreditsWidget.generated.h"

// Forward declarations
class UVGameFlowManager;
class UVSevenfoldTracker;


/**
 * EVCreditsPhase
 *
 * The animation phases of the credits sequence.
 *
 * Standard Ending:    FadeIn → Scrolling → FadeOut → Complete
 * True Ending:        FadeIn → Scrolling → PostCreditScene → FadeOut → Complete
 *
 * Phase 63 — Loading Screen & Credits
 */
UENUM(BlueprintType)
enum class EVCreditsPhase : uint8
{
    /** Widget constructed but BeginCredits() not yet called. */
    Idle             UMETA(DisplayName = "Idle"),

    /**
     * Initial fade-in from black (CreditsWidgetZOrder covers the screen fully at start).
     * Background color is pure black in both ending variants during this phase.
     */
    FadeIn           UMETA(DisplayName = "Fade In"),

    /**
     * Credits text is scrolling upward.
     * Standard ending: background cycles slowly through 9 kingdom accent colors.
     * True ending: background brightens gradually from black toward warm gold.
     * Duration: CreditsScrollDurationSeconds (~3 minutes).
     */
    Scrolling        UMETA(DisplayName = "Scrolling"),

    /**
     * True Ending only — post-credits scene plays BEFORE return to main menu.
     *
     * Scene beats (Blueprint implements visuals, C++ manages timing):
     *   - Elder Bram at his desk
     *   - The Resonance Disc glowing clean
     *   - His laugh (voice line: "VL_Bram_PostCredits_Laugh")
     *   - The green root appears (Sevenfold note 7 plays here)
     *   - Final title card: "VALDRUUN"
     *   - NG+ prompt: "Begin New Journey?"
     *
     * This phase exists ONLY when bTrueEndingVariant == true.
     * Standard ending skips directly from Scrolling to FadeOut.
     */
    PostCreditScene  UMETA(DisplayName = "Post-Credit Scene"),

    /** Screen fades back to black before returning to main menu. */
    FadeOut          UMETA(DisplayName = "Fade Out"),

    /**
     * Credits sequence complete.
     * Blueprint receives OnCreditsComplete — calls VGameFlowManager::OnCreditsComplete()
     * to transition to the main menu.
     */
    Complete         UMETA(DisplayName = "Complete")
};


/**
 * UVCreditsWidget
 *
 * Full-screen credits screen shown after the final boss is defeated.
 * Handles both Standard Ending and True Ending variants.
 *
 * STANDARD ENDING BEHAVIOR
 * ─────────────────────────
 * - Background: slow fade through all 9 kingdom accent colors (linear HSV cycle)
 * - Music: incomplete Sevenfold (notes 1–6, Motif pauses before note 7)
 *   → Call VSevenfoldTracker::NotifyMotifAppearance(FinaleAnnouncement) on start.
 * - Duration: CreditsScrollDurationSeconds (~180s at reading pace)
 * - Skip: hold any button for CreditsSkipHoldSeconds (3.0s) → jumps to FadeOut
 * - After: return to main menu via VGameFlowManager::OnCreditsComplete()
 *
 * TRUE ENDING BEHAVIOR
 * ─────────────────────
 * - Background: brightens from black → warm gold (#C8A84B) over scroll duration
 * - Music: complete Sevenfold notes 1–7
 *   → Call VSevenfoldTracker::NotifyMotifAppearance(TrueEnding) on start.
 *   → Note 7 is withheld until the green root moment in PostCreditScene.
 *     Blueprint calls TriggerTrueEndingNote7() at that exact beat.
 * - Post-credits scene fires after the scroll
 * - NG+ prompt displayed in PostCreditScene phase
 *
 * SKIP SYSTEM
 * ────────────
 * Blueprint calls NotifySkipInputHeld(DeltaTime) each frame while the skip
 * button is held, and NotifySkipInputReleased() when released.
 * Skip is only enabled during the Scrolling phase (not FadeIn, PostCreditScene, FadeOut).
 * Holding for CreditsSkipHoldSeconds skips directly to FadeOut.
 *
 * GDD reference: § 22 — Endings
 * Phase 63 — Loading Screen & Credits
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVCreditsWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DESIGNER PROPERTIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The DataAsset containing all credits text sections.
     * Assign DA_CreditsData in the Blueprint defaults.
     * If null, Blueprint should show a placeholder ("Credits not configured").
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Credits")
    TObjectPtr<UVCreditsData> CreditsDataAsset = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called every frame. Advances phase timers, updates background color,
     * and fires events at the correct moments.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the credits sequence.
     * Starts the FadeIn phase and triggers the appropriate Sevenfold Motif scene
     * via VSevenfoldTracker (FinaleAnnouncement for standard, TrueEnding for true).
     *
     * Call this after AddToViewport, immediately when the credits screen should start.
     * Blueprint can wait for VGameFlowManager::StartCredits() or bind to OnFlowStateChanged.
     *
     * @param bInTrueEnding  True = play True Ending variant with post-credits scene.
     *                       False = play Standard Ending variant (scroll only).
     */
    UFUNCTION(BlueprintCallable, Category = "Credits")
    void BeginCredits(bool bInTrueEnding);

    /**
     * Called by Blueprint each frame while the skip button is held.
     * Accumulates held time. If it exceeds CreditsSkipHoldSeconds and the
     * current phase is Scrolling, the credits skip directly to FadeOut.
     *
     * @param DeltaTime  Time elapsed this frame — passed in from Blueprint's NativeTick
     *                   or a custom input binding tick.
     */
    UFUNCTION(BlueprintCallable, Category = "Credits")
    void NotifySkipInputHeld(float DeltaTime);

    /**
     * Called by Blueprint when the skip button is released.
     * Resets the skip hold accumulator — the player must hold continuously to skip.
     */
    UFUNCTION(BlueprintCallable, Category = "Credits")
    void NotifySkipInputReleased();

    /**
     * Called by Blueprint at the exact moment the green root appears in the
     * True Ending post-credits scene. Triggers Sevenfold note 7 (the final,
     * withheld note) via VSevenfoldTracker.
     *
     * This is the only time note 7 plays in the entire game — it is not
     * called automatically; Blueprint controls the scene timing precisely.
     *
     * No-op if called outside the PostCreditScene phase or in Standard Ending.
     */
    UFUNCTION(BlueprintCallable, Category = "Credits")
    void TriggerTrueEndingNote7();

    /**
     * Called by Blueprint when the player selects "Begin New Journey?" in the
     * post-credits NG+ prompt. Delegates to VGameFlowManager to start NG+.
     * No-op if called outside the PostCreditScene phase.
     */
    UFUNCTION(BlueprintCallable, Category = "Credits")
    void NotifyNewGamePlusConfirmed();

    /**
     * Called by Blueprint when the player declines the NG+ prompt, or when
     * the post-credits scene concludes naturally. Advances to FadeOut.
     * No-op if called outside the PostCreditScene phase.
     */
    UFUNCTION(BlueprintCallable, Category = "Credits")
    void NotifyPostCreditSceneComplete();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current credits phase.
     * Blueprint uses this to show/hide skip UI, the NG+ prompt, etc.
     */
    UFUNCTION(BlueprintPure, Category = "Credits")
    EVCreditsPhase GetCurrentPhase() const { return CurrentPhase; }

    /**
     * Returns true if this is the True Ending variant.
     * Blueprint reads this to choose which background animation and voice lines to play.
     */
    UFUNCTION(BlueprintPure, Category = "Credits")
    bool IsTrueEndingVariant() const { return bTrueEndingVariant; }

    /**
     * Returns the current background color for the credits screen.
     * Blueprint binds this to the background panel's color every tick.
     *
     * Standard ending: slowly cycles through all 9 kingdom accent colors
     *   using a linear HSV lerp — one color per ~20s of scroll time.
     * True ending: linearly brightens from pure black (0,0,0) to warm gold
     *   (#C8A84B = 0.784, 0.659, 0.294) over the full scroll duration.
     *
     * Do NOT cache this return value — read it fresh every tick.
     */
    UFUNCTION(BlueprintPure, Category = "Credits")
    FLinearColor GetCurrentBackgroundColor() const;

    /**
     * Returns a 0.0–1.0 value representing scroll progress through the credits.
     * 0.0 = first line, 1.0 = last line fully scrolled off screen.
     * Blueprint drives the scroll panel's vertical offset from this value.
     */
    UFUNCTION(BlueprintPure, Category = "Credits")
    float GetScrollProgress() const;

    /**
     * Returns the normalized skip hold progress (0.0–1.0).
     * 0.0 = button not held / just released, 1.0 = threshold reached (skip fires).
     * Blueprint can display a hold-to-skip fill indicator from this.
     * Only meaningful during the Scrolling phase.
     */
    UFUNCTION(BlueprintPure, Category = "Credits")
    float GetSkipHoldProgress() const;

    /**
     * Returns true during the Scrolling phase when the skip button CAN be held.
     * Blueprint uses this to show/hide the skip hint text.
     */
    UFUNCTION(BlueprintPure, Category = "Credits")
    bool IsSkipAvailable() const { return CurrentPhase == EVCreditsPhase::Scrolling; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when BeginCredits() is called and the sequence begins.
     * Blueprint starts the initial fade from black and begins the scroll animation.
     *
     * @param bTrueEnding  True if this is the True Ending variant. Blueprint
     *                     chooses background animation and music track accordingly.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Credits")
    void OnCreditsStarted(bool bTrueEnding);

    /**
     * Fires at the start of the PostCreditScene phase (True Ending only).
     * Blueprint plays the scene sequence: Elder Bram, Disc, Laugh, Root, Title.
     * Blueprint calls TriggerTrueEndingNote7() at the green root beat.
     * Blueprint calls NotifyPostCreditSceneComplete() when the scene ends.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Credits")
    void OnPostCreditSceneBegin();

    /**
     * Fires when the phase changes.
     * Blueprint can update skip UI visibility, sound, and overlay elements.
     *
     * @param NewPhase  The phase that just became active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Credits")
    void OnPhaseChanged(EVCreditsPhase NewPhase);

    /**
     * Fires when the entire sequence completes (FadeOut finishes).
     * Blueprint MUST call VGameFlowManager::OnCreditsComplete() from here
     * to trigger the transition back to the main menu.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Credits")
    void OnCreditsComplete();


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Active animation phase. Only written via SetPhase(). */
    EVCreditsPhase CurrentPhase = EVCreditsPhase::Idle;

    /** True if this is the True Ending variant (post-credits scene + full motif). */
    bool bTrueEndingVariant = false;

    /**
     * Time elapsed in the current phase (seconds).
     * Reset by SetPhase() on each transition.
     */
    float PhaseTimer = 0.0f;

    /**
     * Accumulated time the skip button has been held this session (seconds).
     * Reset by NotifySkipInputReleased() and when skip fires.
     */
    float SkipHoldAccumulator = 0.0f;

    /**
     * True once TriggerTrueEndingNote7() has fired.
     * Guards against double-fire (Blueprint calling it more than once).
     */
    bool bNote7Triggered = false;


    // ─────────────────────────────────────────────────────────────────────
    // BACKGROUND COLOR — STANDARD ENDING (9-kingdom cycle)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the 9 kingdom accent colors used for the standard ending cycle.
     * Defined in .cpp as a static TArray. Colors are approximate — Brenden
     * can update them to match finalized kingdom brand colors.
     */
    static const TArray<FLinearColor>& GetKingdomColors();

    /**
     * Compute the background color for the Standard Ending scrolling phase.
     * Cycles through kingdom colors using a linear lerp — one per
     * (CreditsScrollDurationSeconds / 9) seconds.
     *
     * @param ScrollProgress  0.0–1.0 progress through the scroll.
     * @return  Interpolated kingdom accent color.
     */
    FLinearColor ComputeStandardBackground(float ScrollProgress) const;

    /**
     * Compute the background color for the True Ending scrolling phase.
     * Linearly brightens from black (0,0,0,1) to warm gold (#C8A84B) over
     * the full scroll duration.
     *
     * @param ScrollProgress  0.0–1.0 progress through the scroll.
     * @return  Color between black and gold based on scroll progress.
     */
    FLinearColor ComputeTrueEndingBackground(float ScrollProgress) const;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Transition to a new phase. Resets PhaseTimer and fires OnPhaseChanged.
     * All phase changes must go through this — never write CurrentPhase directly.
     *
     * @param NewPhase  The phase to enter.
     */
    void SetPhase(EVCreditsPhase NewPhase);

    /** Tick the FadeIn phase. Advances to Scrolling when FadeIn duration elapses. */
    void TickFadeIn(float DeltaTime);

    /** Tick the Scrolling phase. Handles skip accumulation and advances to next phase. */
    void TickScrolling(float DeltaTime);

    /** Tick the FadeOut phase. Advances to Complete when duration elapses. */
    void TickFadeOut(float DeltaTime);

    /**
     * Play the correct Sevenfold Motif scene via VSevenfoldTracker.
     * Standard: EVMotifScene::FinaleAnnouncement (notes 1–6).
     * True Ending: EVMotifScene::TrueEnding (notes 1–6 immediately; 7 withheld for Blueprint).
     */
    void TriggerSevenfoldMotif();
};
