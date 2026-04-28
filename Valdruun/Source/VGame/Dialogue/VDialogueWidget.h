#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VDialogueNode.h"
#include "VDialogueChoice.h"
#include "VDialogueWidget.generated.h"

// Forward declarations — we only need pointers in the header.
class UVDialogueManager;
class UVSpeakerDisplayData;

/**
 * UVDialogueWidget
 *
 * The UMG widget that displays active dialogue conversations.
 * It is a passive display layer — VDialogueManager drives all logic.
 *
 * The widget binds to VDialogueManager delegates in NativeConstruct and
 * unbinds in NativeDestruct. All visual work is done via BlueprintImplementableEvents
 * so the designer can control layout in the UMG editor without touching C++.
 *
 * LAYOUT (to implement in UMG Blueprint):
 * ─────────────────────────────────────
 * • Portrait panel:  speaker portrait image + frame overlay
 * • Speaker label:   speaker name text (suppressed for shadow protagonist)
 * • Dialogue box:    scrolling text box with speaker's line
 * • Choice panel:    vertically-stacked choice buttons (hidden when no choices)
 * • Skip button:     skips voice-over audio but keeps the text on screen
 * • Auto-advance:    optional countdown bar (visible only when auto-advance is on)
 *
 * SHADOW PROTAGONIST RULES (GDD § 2.2)
 * ──────────────────────────────────────
 * Before VProtagonist::bIsShadow becomes false:
 *   - Speaker name field shows nothing for protagonist lines.
 *   - Portrait shows shadow silhouette (a dedicated shadow-portrait texture).
 *   - All choice button text shows "[Action]" instead of the actual ChoiceText.
 * After character creation resolves:
 *   - Normal display rules apply.
 *
 * AUTO-ADVANCE
 * ─────────────
 * When bAutoAdvanceEnabled is true, linear nodes advance automatically after
 * AutoAdvanceSeconds of display time. Auto-advance is paused while voice audio plays
 * (unless the player skips it). Choice nodes never auto-advance — the player must pick.
 *
 * Auto-advance is a persistent setting stored in VValdruunGameInstance (FVSettingsSaveData).
 * VDialogueWidget reads the setting on NativeConstruct and applies it. The player can
 * toggle it on the settings screen mid-game; the widget listens for OnSettingsChanged.
 *
 * GDD reference: § 11.4 — Dialogue Widget
 */
UCLASS(Abstract)
class VGAME_API UVDialogueWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // WIDGET LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Binds to VDialogueManager delegates and reads the auto-advance setting.
     * Called automatically by UMG when the widget is added to the viewport.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds all delegates to prevent dangling callbacks after the widget is removed.
     * Called automatically by UMG when the widget is removed from the viewport.
     */
    virtual void NativeDestruct() override;

    /**
     * Ticks the auto-advance countdown timer when active.
     * Only runs when bAutoAdvanceEnabled is true AND the current node has no choices.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER-CALLABLE ACTIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Stop playback of the current voice-over audio without advancing the node.
     * Resets the auto-advance timer to begin counting from this moment.
     * Call this when the player presses the skip-voice-line button.
     * If no voice audio is playing, this is a no-op.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void TrySkipVoiceLine();

    /**
     * Called by Blueprint when the player presses Confirm on a linear node.
     * Delegates to VDialogueManager::AdvanceLinear().
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void HandleConfirmPressed();

    /**
     * Called by Blueprint when the player clicks a choice button.
     * FilteredChoiceIndex must match the index from VDialogueManager::GetFilteredChoices().
     *
     * @param FilteredChoiceIndex  Index of the selected choice in the filtered list.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void HandleChoiceSelected(int32 FilteredChoiceIndex);


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY QUERIES (used by Blueprint to populate fields)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the display text for a choice at the given filtered index.
     * Applies shadow protagonist rules: returns "[Action]" instead of the
     * real ChoiceText when IsProtagonistShadow() is true.
     *
     * @param FilteredChoiceIndex  Index into the filtered choices list.
     * @return                     The text to show on the choice button.
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    FText GetDisplayChoiceText(int32 FilteredChoiceIndex) const;

    /**
     * Returns the number of choices currently available to the player.
     * Blueprint uses this to decide how many choice buttons to show.
     * Returns 0 for linear nodes.
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    int32 GetFilteredChoiceCount() const;

    /**
     * Returns the tone of the choice at the given index, for optional tone icon display.
     * Blueprint may use this to tint choice buttons by tone (e.g. Compassionate = blue).
     *
     * @param FilteredChoiceIndex  Index into the filtered choices list.
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    EVDialogueTone GetChoiceTone(int32 FilteredChoiceIndex) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT-IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called once when a dialogue session begins — before the first node is shown.
     * Blueprint should:
     *   1. Animate the dialogue panel in (slide up, fade in, etc.).
     *   2. Disable player movement input / set input mode to Game and UI.
     *   3. Show any letterbox or cinematic border if desired.
     *
     * @param DialogueID  The ID of the dialogue asset that just started.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
    void OnDialogueOpened(FName DialogueID);

    /**
     * Called when a new dialogue node begins displaying.
     * Blueprint should:
     *   1. Set the speaker name label text (empty for shadow protagonist).
     *   2. Set the dialogue text box content.
     *   3. Begin any text-reveal animation (typewriter effect, etc.).
     *   4. Call RefreshPortrait() to update the portrait display.
     *
     * @param DialogueText   The line of dialogue to display.
     * @param SpeakerName    The localized speaker name (empty for shadow protagonist).
     * @param bHasChoices    True if choice buttons should appear after display.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
    void OnNodeDisplayed(const FText& DialogueText, const FText& SpeakerName, bool bHasChoices);

    /**
     * Called when the portrait and frame should be updated.
     * Blueprint should:
     *   1. Use SpeakerData to set the portrait image (expression key = ExpressionKey).
     *   2. Switch the frame widget to match SpeakerData->PortraitFrameStyle.
     *   3. Apply the element tint from SpeakerData->RaceElement to the frame.
     *   4. If bShowShadow is true, display the shadow silhouette instead of the portrait.
     *   5. Animate a crossfade from the previous portrait over PortraitCrossfadeSeconds.
     *
     * @param SpeakerData          The data asset for the current speaker. May be null (Narrator).
     * @param ExpressionKey        Which expression texture to show from SpeakerData->PortraitTextures.
     * @param bShowShadow          True when the protagonist is still in shadow state.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
    void RefreshPortrait(UVSpeakerDisplayData* SpeakerData, FName ExpressionKey, bool bShowShadow);

    /**
     * Called when the choice buttons should be rebuilt.
     * Blueprint should clear existing buttons, then call GetFilteredChoiceCount()
     * and loop, using GetDisplayChoiceText() and GetChoiceTone() to populate each button.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
    void RebuildChoiceButtons();

    /**
     * Called when the dialogue ends.
     * Blueprint should hide the widget (animate out) and re-enable player input.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
    void OnDialogueEnded();

    /**
     * Called to show or hide the auto-advance countdown bar.
     * Blueprint should animate the progress bar from full to empty over AutoAdvanceSeconds.
     *
     * @param bVisible       True to show the countdown bar, false to hide it.
     * @param TotalSeconds   How long the full bar represents (from VGameConstants or setting).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
    void SetAutoAdvanceBarVisible(bool bVisible, float TotalSeconds);


    // ─────────────────────────────────────────────────────────────────────
    // SETTINGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Whether dialogue lines auto-advance after a delay when there are no choices.
     * Read from VValdruunGameInstance settings on NativeConstruct.
     * The player can toggle this in the settings menu — the widget responds to
     * VValdruunGameInstance::OnSettingsChanged to pick up the new value.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dialogue|Settings")
    bool bAutoAdvanceEnabled = false;

    /**
     * How many seconds before a linear node auto-advances.
     * Only applies when bAutoAdvanceEnabled is true.
     * Read from settings — do NOT change this constant here; read from VGameConstants.h.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dialogue|Settings")
    float AutoAdvanceSeconds = 0.0f;

    /**
     * How many seconds the portrait crossfade lasts when switching between speakers.
     * From VGameConstants.h: DialoguePortraitCrossfadeSeconds (0.15s).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dialogue|Display")
    float PortraitCrossfadeSeconds = 0.0f;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached pointer to VDialogueManager retrieved in NativeConstruct.
     * Weak pointer to avoid holding a hard reference to the subsystem.
     */
    UPROPERTY()
    TWeakObjectPtr<UVDialogueManager> DialogueManagerRef;

    /**
     * The current filtered choices, cached when OnNodeDisplayed fires.
     * Updated by HandleOnNodeDisplayed() by calling VDialogueManager::GetFilteredChoices().
     */
    TArray<FVDialogueChoice> CachedFilteredChoices;

    /**
     * Remaining seconds before a linear node auto-advances.
     * Counts down each tick when bAutoAdvanceEnabled is true and the node has no choices.
     * Resets to AutoAdvanceSeconds each time a new node is displayed.
     */
    float AutoAdvanceTimer = 0.0f;

    /**
     * True while the auto-advance countdown is actively ticking.
     * Set to false when the player selects a choice, skips voice, or auto-advance is off.
     */
    bool bAutoAdvanceCountingDown = false;

    /**
     * True while voice audio is playing for the current node.
     * Auto-advance does not tick while this is true (pause until voice finishes or is skipped).
     * Set by HandleOnNodeDisplayed() and cleared by TrySkipVoiceLine() or audio completion.
     */
    bool bVoiceAudioPlaying = false;

    /** The audio component used to play voice-over audio. Created in NativeConstruct. */
    UPROPERTY()
    TObjectPtr<UAudioComponent> VoiceAudioComponent = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS (bound in NativeConstruct)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VDialogueManager::OnDialogueStarted.
     * Fires the OnDialogueOpened BlueprintImplementableEvent so Blueprint can
     * animate the panel in and set up input mode before the first node shows.
     *
     * @param DialogueID  The ID of the dialogue asset that just started.
     */
    UFUNCTION()
    void HandleOnDialogueStarted(FName DialogueID);

    /**
     * Bound to VDialogueManager::OnNodeDisplayed.
     * Updates the cached choices, calls the BlueprintImplementableEvent to refresh
     * the speaker portrait and dialogue text, plays voice audio if present,
     * and resets the auto-advance countdown timer.
     *
     * @param NodeID  The ID of the node that is now being displayed.
     */
    UFUNCTION()
    void HandleOnNodeDisplayed(FName NodeID);

    /**
     * Bound to VDialogueManager::OnDialogueEnded.
     * Stops any active voice audio, resets the auto-advance timer,
     * and fires the OnDialogueEnded BlueprintImplementableEvent.
     *
     * @param DialogueID  The ID of the dialogue that just ended.
     */
    UFUNCTION()
    void HandleOnDialogueEnded(FName DialogueID);

    /**
     * Internal: play the voice asset from the given node, if one is set.
     * Sets bVoiceAudioPlaying = true and binds to the audio component's end delegate.
     *
     * @param Node  The node whose VoiceAsset should be played.
     */
    void PlayVoiceAudio(const FVDialogueNode& Node);

    /**
     * Returns the current dialogue speed multiplier from VGameSpeedManager.
     *
     * 0.0 = Instant (suppress all delays), 1.0 = Normal, 1.5 / 2.0 = faster.
     * Returns 1.0 if VGameSpeedManager is unavailable (fail-open).
     *
     * Called by NativeTick to scale the auto-advance countdown rate.
     * Phase 33 Patch B — Game Speed Multiplier System.
     */
    float GetDialogueSpeedMultiplier() const;

    /**
     * Called when voice audio finishes playing naturally (not skipped).
     * Clears bVoiceAudioPlaying and allows auto-advance to resume ticking.
     */
    void HandleVoiceAudioFinished(UAudioComponent* AudioComp);
};
