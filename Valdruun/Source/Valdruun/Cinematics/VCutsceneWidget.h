#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Cinematics/VCinematicData.h"
#include "VCutsceneWidget.generated.h"

// Forward declarations
class UAudioComponent;


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATES
//
// These delegates allow VCinematicManager to receive notifications from the
// widget without the widget knowing about the manager. Clean one-way coupling.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fired after a panel's display timer expires and before the next panel begins.
 * VCinematicManager::HandlePanelAdvanced calls NotifyBeatCompleted(PanelIndex).
 *
 * @param PanelIndex  0-based index of the panel that just finished displaying.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCutscenePanelAdvanced, int32, PanelIndex);

/**
 * Fired when the final panel has finished displaying.
 * VCinematicManager::HandleTypeBComplete calls EndCinematic(false).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCutscenePanelSequenceComplete);


/**
 * UVCutsceneWidget
 *
 * A UUserWidget that drives TypeB illustrated still-panel cinematics.
 * This widget is created by VCinematicManager when a TypeB cinematic starts
 * and is destroyed when the cinematic ends.
 *
 * RESPONSIBILITIES — C++ SIDE (this class)
 * ─────────────────────────────────────────
 * • Accept a PlayPanels(UVCinematicData*) call to begin the panel sequence.
 * • Count down each panel's DisplayDuration in NativeTick.
 * • Play per-panel voiceover through a UAudioComponent.
 * • Advance to the next panel after DisplayDuration expires
 *   (or after voiceover finishes, if it takes longer — whichever is later).
 * • Fire cross-fade timing between panels.
 * • Broadcast OnPanelAdvanced(index) when a panel completes.
 * • Broadcast OnPanelSequenceComplete when all panels are done.
 * • Handle SkipToEnd() — stops timers and audio immediately.
 *
 * RESPONSIBILITIES — BLUEPRINT SIDE (BP_CutsceneWidget)
 * ───────────────────────────────────────────────────────
 * • Bind a full-screen image widget to the PanelTexture in OnPanelDisplayed.
 * • Animate the cross-fade between panels when OnFadeToNextPanel fires.
 * • Show/hide the subtitle text block using the SubtitleText parameter.
 * • Display the skip prompt (VPlayerController already handles the hold logic).
 * • Call OnAllPanelsComplete is a BlueprintImplementableEvent that fires
 *   AFTER the final fade finishes so Blueprint can do a closing fade-out.
 *
 * PANEL FLOW
 * ──────────
 * PlayPanels(Data)
 *   → DisplayCurrentPanel()        — fires OnPanelDisplayed for panel[0]
 *   → NativeTick counts down DisplayDuration
 *   → AdvanceToNextPanel()
 *     → OnPanelAdvanced(index)     — VCinematicManager records the beat
 *     → OnFadeToNextPanel()        — Blueprint starts cross-fade
 *     → (CinematicPanelFadeSeconds later) DisplayCurrentPanel() for panel[1]
 *     → … repeats …
 *   → After last panel:
 *     → OnAllPanelsComplete()      — Blueprint does closing fade
 *     → OnPanelSequenceComplete    — VCinematicManager calls EndCinematic
 *
 * Art direction doc § 5 — Cutscene Art Direction
 * GDD § 6 — Opening Sequence
 */
UCLASS(Abstract)
class VALDRUUN_API UVCutsceneWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES — listened to by VCinematicManager
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when a panel finishes displaying (just before cross-fade begins).
     * VCinematicManager binds HandlePanelAdvanced to this after creating the widget.
     */
    UPROPERTY(BlueprintAssignable, Category = "Cutscene Widget")
    FOnCutscenePanelAdvanced OnPanelAdvanced;

    /**
     * Fires when all panels have finished and the closing fade is complete.
     * VCinematicManager binds HandleTypeBComplete to this after creating the widget.
     */
    UPROPERTY(BlueprintAssignable, Category = "Cutscene Widget")
    FOnCutscenePanelSequenceComplete OnPanelSequenceComplete;


    // ─────────────────────────────────────────────────────────────────────
    // PUBLIC API — called by VCinematicManager
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin playing the panel sequence from the given cinematic DataAsset.
     * Resets all internal state and displays panel[0] immediately.
     * No-op (logs warning) if CinematicData is null or has no panels.
     *
     * @param CinematicData  The TypeB cinematic definition. Panels array drives display.
     */
    UFUNCTION(BlueprintCallable, Category = "Cutscene Widget")
    void PlayPanels(UVCinematicData* CinematicData);

    /**
     * Immediately stop panel playback and halt all audio.
     * Called by VCinematicManager::SkipCurrentCinematic() when the player skips.
     * Does NOT fire OnPanelAdvanced or OnPanelSequenceComplete — the manager
     * handles end-of-cinematic cleanup directly after calling this.
     */
    UFUNCTION(BlueprintCallable, Category = "Cutscene Widget")
    void SkipToEnd();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // These are visual operations — Blueprint (BP_CutsceneWidget) implements them.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when a new panel should be displayed.
     * Blueprint should:
     *   1. Set the full-screen image widget's brush to PanelImage.
     *   2. Set the subtitle text block to SubtitleText (hide if empty).
     *   3. Ensure the shadow void is visible if bShowShadowVoid is true.
     *
     * @param PanelImage      The panel's texture. May be null (black screen beat).
     * @param SubtitleText    The subtitle line for this panel. May be empty.
     * @param bShowShadowVoid True if this panel depicts the Shadow Protagonist
     *                        (paint has a void-shape absence — art direction § 5).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cutscene Widget")
    void OnPanelDisplayed(UTexture2D* PanelImage,
                          const FText& SubtitleText,
                          bool bShowShadowVoid);

    /**
     * Called just before cross-fading to the next panel.
     * Blueprint should begin a fade-out animation here. The fade duration is
     * ValdruunConstants::CinematicPanelFadeSeconds (0.3s).
     * OnPanelDisplayed for the next panel fires after the fade completes.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cutscene Widget")
    void OnFadeToNextPanel();

    /**
     * Called after the last panel's display duration expires (and after the
     * final fade-out animation). Blueprint should do any closing visual work
     * (e.g. fade to black before the title card appears).
     * After Blueprint calls NotifyAllPanelsDisplayed(), OnPanelSequenceComplete fires.
     *
     * Implementation note: Blueprint MUST call NotifyAllPanelsDisplayed() after
     * finishing its closing animation so VCinematicManager is notified.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Cutscene Widget")
    void OnAllPanelsComplete();


    // ─────────────────────────────────────────────────────────────────────
    // CALLED FROM BLUEPRINT — after OnAllPanelsComplete visual work is done
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call this from Blueprint after the closing animation for OnAllPanelsComplete
     * has finished. This fires OnPanelSequenceComplete, notifying VCinematicManager
     * that the TypeB cinematic is fully done.
     *
     * If Blueprint doesn't have a closing animation, call this immediately inside
     * the OnAllPanelsComplete implementation.
     */
    UFUNCTION(BlueprintCallable, Category = "Cutscene Widget")
    void NotifyAllPanelsDisplayed();


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Enables NativeTick so we can count down panel display durations.
     * Also initializes all panel state to defaults.
     */
    virtual void NativeConstruct() override;

    /**
     * Stops all audio and clears state when the widget is removed.
     * Prevents audio components from playing after the widget is destroyed.
     */
    virtual void NativeDestruct() override;

    /**
     * Drives the panel display timer each frame.
     * Counts down PanelDisplayElapsedSeconds. When it reaches the current panel's
     * DisplayDuration (and voiceover is complete), calls AdvanceToNextPanel().
     * Also drives the panel-fade timer after a panel completes.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PANEL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The cinematic being played. Set by PlayPanels(), cleared by SkipToEnd().
     */
    UPROPERTY()
    TObjectPtr<UVCinematicData> ActiveCinematicData = nullptr;

    /**
     * Index of the panel currently being displayed. 0-based.
     * -1 when no panel is active (before PlayPanels or after sequence ends).
     */
    int32 CurrentPanelIndex = -1;

    /**
     * How many seconds the current panel has been displayed.
     * Counts up every tick. When >= CurrentPanel.DisplayDuration,
     * the panel advance logic triggers (if voiceover is also done).
     */
    float PanelDisplayElapsedSeconds = 0.0f;

    /**
     * Whether the panel timer is currently counting.
     * Set true by DisplayCurrentPanel(), set false by AdvanceToNextPanel()
     * and SkipToEnd().
     */
    bool bPanelTimerActive = false;

    /**
     * Whether we are currently waiting for the cross-fade animation to finish
     * before displaying the next panel.
     * Set true when the display timer fires (we fire OnFadeToNextPanel and wait).
     * Set false when FadeElapsedSeconds reaches CinematicPanelFadeSeconds.
     */
    bool bFadingToNextPanel = false;

    /**
     * Time elapsed since the panel fade-out began.
     * Only valid when bFadingToNextPanel is true.
     */
    float FadeElapsedSeconds = 0.0f;

    /**
     * Whether voice audio is still playing for the current panel.
     * The panel display timer will not advance until this is false OR
     * until DisplayDuration has expired (whichever is longer).
     */
    bool bVoiceAudioPlaying = false;


    // ─────────────────────────────────────────────────────────────────────
    // AUDIO
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The audio component used to play per-panel voiceover assets.
     * Created once in NativeConstruct, reused across all panels.
     * Stopped and re-started by DisplayCurrentPanel() for each panel.
     */
    UPROPERTY()
    TObjectPtr<UAudioComponent> VoiceAudioComponent = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Display the panel at CurrentPanelIndex.
     * Fires OnPanelDisplayed (Blueprint image + subtitle display).
     * Starts the panel display timer and plays voiceover if present.
     * Determines whether this panel depicts the Shadow Protagonist
     * (bShowShadowVoid — derived from whether the opening cinematic is playing
     * and the current beat is beats 5 or 6, per GDD § 6 / art direction § 5).
     */
    void DisplayCurrentPanel();

    /**
     * Called when the current panel's display duration expires.
     * Fires OnPanelAdvanced (VCinematicManager records the beat).
     * Fires OnFadeToNextPanel (Blueprint starts the cross-fade).
     * Starts the fade timer. After the fade completes, advances to the next panel.
     */
    void AdvanceToNextPanel();

    /**
     * Called by NativeTick after the cross-fade duration (CinematicPanelFadeSeconds)
     * has elapsed. Increments CurrentPanelIndex and either:
     *   - calls DisplayCurrentPanel() for the next panel, OR
     *   - calls OnAllPanelsComplete() if all panels have been shown.
     */
    void OnFadeComplete();

    /**
     * Fired by UAudioComponent when a voiceover clip finishes playing naturally.
     * Clears bVoiceAudioPlaying so the panel advance check can proceed
     * if the display timer has already expired.
     */
    UFUNCTION()
    void OnVoiceAudioFinished(UAudioComponent* AudioComp);

    /**
     * Returns true if both the display timer AND voiceover (if any) are done.
     * When both conditions are met, AdvanceToNextPanel() is called.
     * Prevents panels from advancing while the narrator is still speaking.
     */
    bool IsPanelReadyToAdvance() const;
};
