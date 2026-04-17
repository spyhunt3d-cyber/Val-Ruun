#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VCinematicData.h"
#include "VCinematicManager.generated.h"

// Forward declarations — full headers in .cpp.
class UVCutsceneWidget;
class AVValdruunPlayerController;


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATES
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fired when a cinematic begins playing.
 * @param CinematicID  The ID from UVCinematicData::CinematicID.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCinematicStarted, FName, CinematicID);

/**
 * Fired when one beat/panel of a cinematic completes.
 * For TypeB: fired after each panel display duration expires.
 * For TypeA: Blueprint calls VCinematicManager::NotifyBeatCompleted at each
 * scripted moment in the LevelSequence.
 *
 * @param CinematicID  Which cinematic this beat belongs to.
 * @param BeatIndex    0-based beat index (0 = first beat, 5 = sixth beat for opening).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCinematicBeatCompleted, FName, CinematicID, int32, BeatIndex);

/**
 * Fired when a cinematic ends (either played fully or was skipped).
 * VGameFlowManager binds to this to transition back to Exploring state.
 *
 * @param CinematicID  Which cinematic just ended.
 * @param bWasSkipped  True if the player skipped the cinematic early.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCinematicEnded, FName, CinematicID, bool, bWasSkipped);

/**
 * Fired when a TypeA in-engine cinematic should start playing.
 * Blueprint level actors (VLevelSequenceDriver or similar) bind to this delegate
 * in BeginPlay and call GetSequencePlayer()->Play() when it fires.
 * When the sequence finishes, the Blueprint calls
 * VCinematicManager::NotifyTypeASequenceComplete().
 *
 * @param CinematicData  The full cinematic definition, including SequenceAsset.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTypeACinematicRequested, UVCinematicData*, CinematicData);


/**
 * UVCinematicManager
 *
 * A UGameInstanceSubsystem that is the single source of truth for cinematic
 * playback state in Valdruun. Lives for the entire game session.
 *
 * WHAT THIS MANAGER DOES
 * ───────────────────────
 * • Accepts a PlayCinematic(UVCinematicData*) call from anywhere in the game.
 * • Sets the Cutscene input context (blocks all gameplay input except Skip hold).
 * • For TypeB: directly drives VCutsceneWidget panel progression.
 * • For TypeA: broadcasts OnTypeACinematicRequested so a level Blueprint
 *              actor can play the LevelSequence.
 * • Tracks beat completion — fires FOnCinematicBeatCompleted and sets
 *   per-beat quest flags for each panel/beat that defines one.
 * • Handles skip: if bCanSkip = true, binds to
 *   AVValdruunPlayerController::OnSkipCutsceneConfirmed.
 * • On completion or skip: sets the completion quest flag, restores Exploration
 *   input context, broadcasts OnCinematicEnded.
 *
 * SPLIT OF RESPONSIBILITY
 * ────────────────────────
 * C++ (this system) handles:
 *   - Input context switching
 *   - Beat flag persistence (VQuestManager)
 *   - Sevenfold Motif triggering (VSevenfoldTracker)
 *   - Skip-gating
 *   - Completion flag persistence
 *   - Delegate broadcasting for external listeners (VGameFlowManager etc.)
 *
 * Blueprint handles:
 *   - TypeA: playing the actual LevelSequence asset, camera animation, timing
 *   - TypeB: image display, cross-fade animation between panels
 *             (C++ triggers the fade; Blueprint runs the animation)
 *
 * TYPICAL CALL FLOW — TypeB
 * ──────────────────────────
 *  1. PlayCinematic(DA_Cinematic_Opening) called (e.g. from VGameFlowManager).
 *  2. BeginCinematic() sets Cutscene context, binds skip delegate, shows widget.
 *  3. Widget displays panel[0], starts its timer.
 *  4. On timer expiry: HandlePanelAdvanced(0) → NotifyBeatCompleted(0) →
 *     sets BeatFlagName, triggers motif if flagged, broadcasts beat delegate.
 *  5. Widget cross-fades to panel[1]… repeats for all 6 panels.
 *  6. After panel[5]: HandleTypeBComplete() → EndCinematic(false).
 *  7. EndCinematic(): sets OnCompleteFlagName, restores Exploration context,
 *     hides widget, broadcasts OnCinematicEnded.
 *
 * TYPICAL CALL FLOW — TypeA
 * ──────────────────────────
 *  1. PlayCinematic(DA_Cinematic_BramRevelation) called.
 *  2. BeginCinematic() sets Cutscene context, broadcasts OnTypeACinematicRequested.
 *  3. Level Blueprint plays the LevelSequence.
 *  4. Blueprint calls NotifyBeatCompleted(i) at each scripted beat point.
 *  5. Blueprint calls NotifyTypeASequenceComplete() when sequence ends.
 *  6. EndCinematic(false).
 *
 * GDD § 6 — Opening Sequence
 * Art direction doc § 5 — Cutscene Art Direction
 */
UCLASS()
class VGAME_API UVCinematicManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes the manager with clean state.
     * No external dependencies needed at init time — subsystem binding
     * happens when PlayCinematic() is called (ensures the world + PC are ready).
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * If a cinematic is still playing when the game instance shuts down
     * (level unload during exploration), force-ends it cleanly.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // WIDGET CLASS — set in Blueprint subclass of this subsystem
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The widget class used to display TypeB illustrated panels.
     * Must be set in the Blueprint subclass of this subsystem (or via
     * a BP_CinematicManager CDO) before any TypeB cinematic is played.
     *
     * To assign: create BP_CinematicManager (child of UVCinematicManager)
     * in the editor, set this property to BP_CutsceneWidget, and ensure
     * the Game Instance uses BP_CinematicManager as the subsystem override.
     *
     * VCinematicManager::BeginCinematic() calls CreateWidget<>(World, CutsceneWidgetClass)
     * when a TypeB cinematic is started. Logs an error and aborts if null.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cinematic|Widget")
    TSubclassOf<UVCutsceneWidget> CutsceneWidgetClass;


    // ─────────────────────────────────────────────────────────────────────
    // PUBLIC API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start playing a cinematic from a DataAsset.
     * No-op if a cinematic is already playing (logs a warning — callers should
     * check IsPlayingCinematic() before calling if nesting is possible).
     *
     * Steps taken:
     *   1. Validates the data asset (logs error and returns if null or ID is None).
     *   2. Calls BeginCinematic() to set input context and bind skip.
     *   3. TypeB: creates and shows VCutsceneWidget, calls PlayPanels().
     *      TypeA: broadcasts OnTypeACinematicRequested.
     *
     * @param CinematicData  The DataAsset defining the cinematic to play.
     */
    UFUNCTION(BlueprintCallable, Category = "Cinematics")
    void PlayCinematic(UVCinematicData* CinematicData);

    /**
     * Manually trigger a skip of the currently-playing cinematic.
     * Respects bCanSkip — if false, the skip is silently ignored.
     * Normally called indirectly via HandleSkipConfirmed() when the player
     * holds the Skip button for the full duration.
     * Can also be called directly from debug tools or automated tests.
     */
    UFUNCTION(BlueprintCallable, Category = "Cinematics")
    void SkipCurrentCinematic();

    /**
     * Returns true if a cinematic is currently playing.
     * Callers should check this before calling PlayCinematic() if they want
     * to avoid queuing or interrupting an active cinematic.
     */
    UFUNCTION(BlueprintPure, Category = "Cinematics")
    bool IsPlayingCinematic() const;

    /**
     * Returns the CinematicID of the cinematic currently playing.
     * Returns NAME_None if no cinematic is active.
     */
    UFUNCTION(BlueprintPure, Category = "Cinematics")
    FName GetCurrentCinematicID() const;

    /**
     * Called by Blueprint level actors (TypeA) when the LevelSequence finishes.
     * Triggers EndCinematic(false) — marks the cinematic as completed normally.
     * No-op if no cinematic is active or the active cinematic is TypeB.
     */
    UFUNCTION(BlueprintCallable, Category = "Cinematics")
    void NotifyTypeASequenceComplete();

    /**
     * Returns all cinematic data assets registered for the gallery.
     * VCutsceneGalleryWidget iterates these to build gallery entries.
     * Designers populate RegisteredGalleryScenes in the BP subclass CDO.
     */
    // C++ only — VCutsceneGalleryWidget calls this directly.
    // TObjectPtr cannot appear in UFUNCTION return types (UHT restriction).
    const TArray<TObjectPtr<UVCinematicData>>& GetRegisteredGalleryScenes() const { return RegisteredGalleryScenes; }

    /**
     * Find a cinematic by its CinematicID and play it.
     * No-op (with warning) if no matching scene is found or a cinematic is already active.
     *
     * @param SceneID  The CinematicID of the scene to play.
     */
    UFUNCTION(BlueprintCallable, Category = "Cinematics")
    void PlaySceneByID(FName SceneID);

    /**
     * Called to record that one story beat has completed.
     *
     * For TypeB cinematics: called automatically by HandlePanelAdvanced() as each
     * panel finishes. You should NOT call this manually for TypeB.
     *
     * For TypeA cinematics: call this from the level Blueprint at each scripted
     * moment in the LevelSequence (e.g. after the narrator's line for beat 3,
     * call NotifyBeatCompleted(2) — 0-based index).
     *
     * What this does:
     *   1. Validates BeatIndex range (logs error and returns if out of range).
     *   2. Reads the panel's BeatFlagName (TypeB) or uses the DataAsset's
     *      beat index to look up the flag (TypeA — must be set on panels array
     *      even for TypeA if beat flags are desired).
     *   3. Calls VQuestManager::SetFlag(BeatFlagName, 1) if flag name is set.
     *   4. Triggers VSevenfoldTracker if bTriggerSevenfoldMotif is set.
     *   5. Broadcasts OnCinematicBeatCompleted.
     *
     * @param BeatIndex  0-based beat index. 0 = first beat, 5 = sixth (opening).
     */
    UFUNCTION(BlueprintCallable, Category = "Cinematics")
    void NotifyBeatCompleted(int32 BeatIndex);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when a cinematic starts playing.
     * VGameFlowManager may bind to this to transition flow state → Cutscene.
     */
    UPROPERTY(BlueprintAssignable, Category = "Cinematics")
    FOnCinematicStarted OnCinematicStarted;

    /**
     * Fired each time a beat/panel completes within a cinematic.
     * UI can bind to this to show chapter subtitles, timers, etc.
     */
    UPROPERTY(BlueprintAssignable, Category = "Cinematics")
    FOnCinematicBeatCompleted OnCinematicBeatCompleted;

    /**
     * Fired when a cinematic ends (fully played or skipped).
     * VGameFlowManager binds to this to transition back to Exploring state
     * and restore normal input.
     */
    UPROPERTY(BlueprintAssignable, Category = "Cinematics")
    FOnCinematicEnded OnCinematicEnded;

    /**
     * Fired when a TypeA cinematic should begin.
     * Blueprint level actors bind to this and play the SequenceAsset.
     * When the sequence ends, they call NotifyTypeASequenceComplete().
     */
    UPROPERTY(BlueprintAssignable, Category = "Cinematics")
    FOnTypeACinematicRequested OnTypeACinematicRequested;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All cinematics registered for the Cutscene Gallery.
     * Designers populate this in the Blueprint subclass CDO (BP_CinematicManager)
     * by assigning the DA_Cinematic_* assets to this array.
     * VCutsceneGalleryWidget iterates these to build gallery entries.
     */
    UPROPERTY(EditDefaultsOnly, Category = "Cinematics|Gallery")
    TArray<TObjectPtr<UVCinematicData>> RegisteredGalleryScenes;

    /**
     * The cinematic currently being played.
     * Null when no cinematic is active.
     */
    UPROPERTY()
    TObjectPtr<UVCinematicData> CurrentCinematicData = nullptr;

    /**
     * The TypeB widget instance currently on screen.
     * Null when no TypeB cinematic is active or cinematic is TypeA.
     * Created via CreateWidget<> when a TypeB cinematic begins.
     * Hidden and nulled out when EndCinematic() is called.
     */
    UPROPERTY()
    TObjectPtr<UVCutsceneWidget> CurrentTypeBWidget = nullptr;

    /**
     * True while any cinematic is actively playing.
     * Guards against re-entrant PlayCinematic() calls.
     */
    bool bIsPlayingCinematic = false;

    /**
     * True if the currently-playing cinematic was skipped (vs. completed normally).
     * Passed to OnCinematicEnded so listeners can react differently to skips.
     */
    bool bCurrentWasSkipped = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Shared setup called at the start of every cinematic.
     * Sets input context to Cutscene, binds skip delegate if bCanSkip is true,
     * sets state flags, and broadcasts OnCinematicStarted.
     *
     * @param CinematicData  The validated cinematic data asset.
     */
    void BeginCinematic(UVCinematicData* CinematicData);

    /**
     * Shared teardown called when any cinematic ends (normally or by skip).
     * Unbinds skip delegate, sets completion flag, restores Exploration input
     * context, hides and nulls the TypeB widget, broadcasts OnCinematicEnded,
     * then clears all state.
     *
     * @param bWasSkipped  Pass true if the player skipped; false for natural end.
     */
    void EndCinematic(bool bWasSkipped);

    /**
     * Returns a cast pointer to the player controller, or nullptr if unavailable.
     * Used by BeginCinematic and EndCinematic for input context switching and
     * skip delegate binding.
     */
    AVValdruunPlayerController* GetVPlayerController() const;

    /**
     * Bound to AVValdruunPlayerController::OnSkipCutsceneConfirmed.
     * Fires when the player has held the Skip button for the full hold duration.
     * Calls SkipCurrentCinematic() which respects bCanSkip.
     * Automatically bound in BeginCinematic() and unbound in EndCinematic().
     */
    UFUNCTION()
    void HandleSkipConfirmed();

    /**
     * Bound to UVCutsceneWidget::OnPanelAdvanced.
     * Fires after each TypeB panel finishes displaying (before the next panel shows).
     * Calls NotifyBeatCompleted(PanelIndex) to persist beat flags and trigger motif.
     *
     * @param PanelIndex  0-based index of the panel that just finished.
     */
    UFUNCTION()
    void HandlePanelAdvanced(int32 PanelIndex);

    /**
     * Bound to UVCutsceneWidget::OnPanelSequenceComplete.
     * Fires after the last TypeB panel has finished displaying.
     * Calls EndCinematic(false) — the cinematic completed naturally.
     */
    UFUNCTION()
    void HandleTypeBComplete();
};
