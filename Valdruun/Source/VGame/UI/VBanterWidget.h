// VBanterWidget.h
// Abstract UUserWidget for the companion banter speech bubble.
//
// VBanterWidget is a transient, auto-dismissing overlay. It:
//   - Receives FVBanterLine from VBanterManager::OnBanterLineReady
//   - Displays speaker portrait + subtitle text
//   - Auto-dismisses after BanterDisplaySeconds via NativeTick
//   - Fires OnVoiceLineRequested so Blueprint can route audio through VAudioManager
//
// Blueprint creates and manages this widget. C++ handles the display timer and
// the connection to VBanterManager.
//
// Phase 74 — Combat Banter & World Reactivity

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Companions/VBanterManager.h"   // FVBanterLine, UVBanterManager
#include "VBanterWidget.generated.h"

/**
 * UVBanterWidget — speech bubble widget for companion banter lines.
 *
 * Placed in the HUD at ZOrder BanterWidgetZOrder (38), above the quest tracker
 * (35) but below subtitles (95) so banter captions never cover cinematic text.
 *
 * Usage in Blueprint:
 *   1. In VHUD::NativeConstruct, bind VBanterManager::OnBanterLineReady
 *      to a custom event that calls ShowBanter(Line).
 *   2. Create BP_VBanterWidget, add to viewport at ZOrder 38.
 *   3. Implement OnBanterShown to animate the portrait + text in.
 *   4. Implement OnBanterDismissed to animate the widget out, then
 *      call RemoveFromParent() after the animation finishes.
 *   5. Implement OnVoiceLineRequested to route VoiceLineID to VAudioManager.
 */
UCLASS(Abstract)
class VGAME_API UVBanterWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Public entry point ────────────────────────────────────────────────────

    /**
     * Show a banter line on screen.
     *
     * Called by VHUD (or any Blueprint) when VBanterManager::OnBanterLineReady fires.
     * Stores the line data, resets the display timer, fires OnBanterShown, and
     * starts NativeTick to count down the auto-dismiss timer.
     *
     * If bIsShowing is already true when this is called, the previous line is
     * replaced immediately (VBanterManager's queue ensures lines are not lost).
     *
     * @param Line  The resolved banter line to display.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter")
    void ShowBanter(const FVBanterLine& Line);

    /**
     * Manually dismiss the current banter line before BanterDisplaySeconds elapses.
     * Calls VBanterManager::DismissBanter() to clear the active state and
     * process the next queued line.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter")
    void ManualDismiss();

    // ── Queries ───────────────────────────────────────────────────────────────

    /** Returns the data for the currently displayed line. */
    UFUNCTION(BlueprintPure, Category = "Banter")
    FVBanterLine GetCurrentLine() const { return CurrentLine; }

    /** True while a banter line is on screen. */
    UFUNCTION(BlueprintPure, Category = "Banter")
    bool IsShowingBanter() const { return bIsShowing; }

    /**
     * Returns the auto-dismiss progress as a [0, 1] value.
     * 0 = just appeared; 1 = about to dismiss.
     * Blueprint can drive a countdown indicator with this.
     */
    UFUNCTION(BlueprintPure, Category = "Banter")
    float GetDismissProgress() const;

    // ── BlueprintImplementableEvents ──────────────────────────────────────────

    /**
     * Called when a new banter line is ready to display.
     * Blueprint should animate the portrait + text in here.
     *
     * @param Line          The line to display.
     * @param bHasVoiceLine True if VoiceLineID is non-None (Blueprint can show
     *                      an audio cue indicator or fire immediate playback).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Banter")
    void OnBanterShown(const FVBanterLine& Line, bool bHasVoiceLine);

    /**
     * Called when the banter line is dismissed (timed out or manually).
     * Blueprint should animate the widget out here, then call RemoveFromParent().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Banter")
    void OnBanterDismissed();

    /**
     * Called immediately after ShowBanter if the line has a VoiceLineID.
     * Blueprint routes this to VAudioManager for audio playback.
     * Not called for text-only lines (VoiceLineID == NAME_None).
     *
     * @param VoiceLineID  The audio asset identifier from the banter DataAsset.
     * @param SpeakerID    The companion who is speaking (for spatial audio anchor).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Banter")
    void OnVoiceLineRequested(FName VoiceLineID, FName SpeakerID);

protected:

    // ── UUserWidget interface ─────────────────────────────────────────────────

    /**
     * NativeTick runs the auto-dismiss countdown.
     *
     * Guard: `if (!bIsShowing) return;` at the top provides zero overhead
     * when the widget is idle. Simpler and safer than SetCanTick(bool).
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

    // ── Internal dismiss ──────────────────────────────────────────────────────

    /**
     * Perform the actual dismiss: clear bIsShowing, fire OnBanterDismissed,
     * and call VBanterManager::DismissBanter().
     */
    void ExecuteDismiss();

    // ── State ─────────────────────────────────────────────────────────────────

    /** The banter line currently on screen. Valid while bIsShowing == true. */
    UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
    FVBanterLine CurrentLine;

    /** True while a line is visible. NativeTick is effectively disabled when false. */
    bool bIsShowing = false;

    /** Seconds elapsed since the current line appeared. Compared to BanterDisplaySeconds. */
    float ElapsedDisplayTime = 0.0f;
};
