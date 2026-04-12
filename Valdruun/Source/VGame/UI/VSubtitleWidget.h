#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

// EVSubtitleSource enum (None/Dialogue/Cutscene) defined in Phase 69 block
#include "VTypes.h"

// Input context enum for context-change binding
#include "Input/VInputConfig.h"

#include "VSubtitleWidget.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVSubtitleWidget
//
// Driven subtitle display layer. Receives subtitle text from VDialogueManager
// (dialogue) and the cinematic system (cutscenes), reads the player's subtitle
// setting, and drives fade-in/out via Blueprint.
//
// Blueprint creates BP_VSubtitleWidget and VHUD adds it at
// SubtitleWidgetZOrder (95) — above the quest tracker (35) and HUD (45)
// but below tutorial hints (150) and the loading screen (200).
// ─────────────────────────────────────────────────────────────────────────────

UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVSubtitleWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Lifecycle ────────────────────────────────────────────────────────────

    // Binds to VPlayerController::OnInputContextChanged.
    // Hides subtitles when entering Combat context (battle has its own text layer).
    virtual void NativeConstruct() override;

    // Unbinds all delegates.
    virtual void NativeDestruct() override;


    // ── Public API ────────────────────────────────────────────────────────

    // Show a subtitle line. Duration = how long it stays visible before auto-hide
    // (0.0 = stays until HideSubtitle() is called — used for dialogue that waits
    // for player input). Respects the player's subtitle-enabled setting.
    UFUNCTION(BlueprintCallable, Category = "Subtitles")
    void ShowSubtitle(const FText& SubtitleText,
                      float         Duration,
                      EVSubtitleSource Source);

    // Immediately hides the subtitle and cancels any pending auto-hide timer.
    UFUNCTION(BlueprintCallable, Category = "Subtitles")
    void HideSubtitle();

    // Syncs with a dialogue line: shows the subtitle and uses the line's
    // display duration. Called by VDialogueManager when a new line begins.
    UFUNCTION(BlueprintCallable, Category = "Subtitles")
    void SyncWithDialogueLine(const FText& LineText, float LineDuration);

    // Returns true when a subtitle is currently displayed.
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    bool IsSubtitleVisible() const { return bSubtitleVisible; }

    // Returns the current subtitle source (None when hidden).
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    EVSubtitleSource GetCurrentSource() const { return CurrentSource; }

    // Reads the subtitle-enabled flag from the player's settings.
    // Blueprint can call this to conditionally show/hide the settings reminder.
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    bool AreSubtitlesEnabled() const;


    // ── Blueprint Implementable Events ────────────────────────────────────

    // Called when a new subtitle line should appear.
    // Blueprint animates the panel in and sets the text widget content.
    UFUNCTION(BlueprintImplementableEvent, Category = "Subtitles")
    void OnSubtitleShown(const FText& Text, EVSubtitleSource Source);

    // Called when the subtitle should disappear.
    // Blueprint animates the panel out.
    UFUNCTION(BlueprintImplementableEvent, Category = "Subtitles")
    void OnSubtitleHidden();


protected:

    // ── Delegate Handlers ─────────────────────────────────────────────────

    // Fired by VPlayerController::OnInputContextChanged.
    // Hides subtitles when entering non-Cutscene/non-Dialogue contexts.
    UFUNCTION()
    void HandleInputContextChanged(EVInputContext OldContext, EVInputContext NewContext);


private:

    // Whether a subtitle is currently on screen.
    bool bSubtitleVisible = false;

    // Which system drove the current subtitle (for context-hide decisions).
    EVSubtitleSource CurrentSource = EVSubtitleSource::None;

    // Timer handle for auto-hide. Cleared by HideSubtitle() or a new ShowSubtitle().
    FTimerHandle AutoHideTimerHandle;

    // Internal hide helper: cancels timer, sets flags, fires OnSubtitleHidden.
    void ExecuteHide();

    // Internal callback wired to the auto-hide timer.
    UFUNCTION()
    void HandleAutoHideTimer();
};
