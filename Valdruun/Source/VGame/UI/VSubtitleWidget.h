#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VSubtitleWidget.generated.h"

// Forward declarations — full headers included in .cpp to minimise compile time
class UVDialogueManager;
class UVCinematicManager;


/**
 * UVSubtitleWidget
 *
 * Persistent lower-third subtitle bar providing an accessibility caption
 * layer throughout Valdruun.
 *
 * WHEN SUBTITLES SHOW
 * ─────────────────────
 *   • Cinematics — Blueprint calls ShowSubtitle() per beat from
 *     VCinematicManager::OnCinematicBeatCompleted, using the caption text
 *     stored on the UVCinematicData panel. C++ auto-clears on cinematic end.
 *   • Dialogue — auto-populated by binding to
 *     VDialogueManager::OnNodeDisplayed (indefinite duration, cleared on end).
 *   • In-world voice lines — any system calls ShowSubtitle() directly with
 *     the voice line text and a specific Duration.
 *
 * ACCESSIBILITY
 * ──────────────
 *   GetTextSizeMultiplier() returns the value from VValdruunGameInstance
 *   settings so Blueprint can scale its subtitle font size accordingly.
 *   bReducedVFX mode disables fade-in / fade-out and uses hard cuts instead,
 *   which is friendlier for motion-sensitive players.
 *
 * COEXISTENCE WITH VDialogueWidget
 * ─────────────────────────────────
 *   Both widgets may be visible simultaneously. VSubtitleWidget is an
 *   accessibility overlay with large, scalable text. VDialogueWidget is the
 *   styled dialogue box with portraits and choice buttons. This is intentional.
 *
 * GDD reference: Phase 69 — Subtitle Sync
 */
UCLASS(Abstract)
class VGAME_API UVSubtitleWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct()  override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ──────────────────────────────────────────────────────────────────
    // PUBLIC API — callable from Blueprint and C++
    // ──────────────────────────────────────────────────────────────────

    /**
     * Display a subtitle line with an optional speaker tag.
     * If a subtitle is already showing, it is replaced immediately.
     *
     * @param SubtitleText  The caption text to display.
     * @param SpeakerTag    The speaker's display name. Pass FText::GetEmpty()
     *                      to show no speaker label.
     * @param Duration      How long to show the subtitle before auto-dismissing.
     *                      0.0  → use SubtitleAutoDismissSeconds from constants.
     *                      < 0  → show indefinitely (caller must call ClearSubtitle).
     */
    UFUNCTION(BlueprintCallable, Category = "Subtitles")
    void ShowSubtitle(const FText& SubtitleText, const FText& SpeakerTag, float Duration = 0.0f);

    /**
     * Immediately dismiss the current subtitle.
     * No-op if nothing is currently showing.
     * Fires OnSubtitleCleared so Blueprint can animate the panel out.
     */
    UFUNCTION(BlueprintCallable, Category = "Subtitles")
    void ClearSubtitle();

    /**
     * Returns true if a subtitle is currently shown (including fade-out phase).
     * Blueprint uses this to show or hide the subtitle panel background.
     */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    bool IsSubtitleActive() const;

    /**
     * Returns the subtitle text currently being displayed.
     * Returns FText::GetEmpty() when nothing is active.
     * Blueprint binds this to its text block widget.
     */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    FText GetCurrentSubtitleText() const;

    /**
     * Returns the speaker tag currently being displayed.
     * Returns FText::GetEmpty() when there is no speaker tag.
     * Blueprint binds this to its speaker name label.
     */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    FText GetCurrentSpeakerTag() const;

    /**
     * Returns the panel opacity [0.0–1.0] accounting for fade-in and fade-out.
     *
     *   Fade-in:  FadeElapsed / SubtitleFadeInSeconds  (0 → 1)
     *   Hold:     1.0
     *   Fade-out: decreases from 1.0 → 0.0 over SubtitleFadeOutSeconds
     *
     * When bReducedVFX is true, returns 1.0 while showing and 0.0 while hidden
     * (hard cut — no interpolation).
     *
     * Blueprint binds this to the widget's render opacity each tick.
     */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    float GetSubtitleOpacity() const;

    /**
     * Returns the text size multiplier from VValdruunGameInstance settings.
     * Blueprint multiplies its subtitle font size by this value to honour
     * the player's accessibility preference.
     * Returns 1.0f if game instance or settings are unavailable.
     */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    float GetTextSizeMultiplier() const;


    // ──────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ──────────────────────────────────────────────────────────────────

    /**
     * Fired whenever a new subtitle begins showing.
     * Blueprint animates the panel in, sets the text block, and sets
     * the speaker label.
     *
     * @param SubtitleText  The line to display.
     * @param SpeakerTag    The speaker name (empty = anonymous / no label).
     * @param bReducedVFX   True = skip fade animation, hard-cut the panel in.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Subtitles")
    void OnSubtitleShown(const FText& SubtitleText, const FText& SpeakerTag, bool bReducedVFX);

    /**
     * Fired when the subtitle is cleared (timed out or manually dismissed).
     * Blueprint animates the panel out.
     *
     * @param bReducedVFX  True = skip fade animation, hard-cut the panel out.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Subtitles")
    void OnSubtitleCleared(bool bReducedVFX);


private:

    // ── Subtitle state ─────────────────────────────────────────────────
    FText  CurrentSubtitleText;
    FText  CurrentSpeakerTag;

    // RemainingDuration: >0 = seconds left; <0 = indefinite; 0 = not active
    float  RemainingDuration  = 0.0f;

    bool   bIsShowing  = false;
    bool   bFadingOut  = false;

    // FadeElapsed drives GetSubtitleOpacity(). Resets to 0 on each ShowSubtitle call.
    float  FadeElapsed = 0.0f;

    // Read from VValdruunGameInstance settings in NativeConstruct.
    // Skips fade animations when true (accessibility: reduced visual effects).
    bool   bReducedVFX = false;

    // ── Subsystem refs ──────────────────────────────────────────────────
    UPROPERTY()
    TWeakObjectPtr<UVDialogueManager> CachedDialogueManager;

    UPROPERTY()
    TWeakObjectPtr<UVCinematicManager> CachedCinematicManager;

    // ── Delegate handlers (UFUNCTION required for AddDynamic / RemoveDynamic)
    UFUNCTION() void HandleDialogueNodeDisplayed(FName NodeID);
    UFUNCTION() void HandleDialogueEnded(FName DialogueID);
    UFUNCTION() void HandleCinematicEnded(FName CinematicID, bool bWasSkipped);
};
