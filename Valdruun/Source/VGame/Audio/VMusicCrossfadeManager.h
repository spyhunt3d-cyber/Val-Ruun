#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VMusicCrossfadeManager.generated.h"

// Forward declarations — full headers in .cpp.
class UVAudioManager;
class UAudioComponent;


/**
 * EVCrossfadeState
 *
 * Tracks the current state of the crossfade pipeline.
 * Used internally by VMusicCrossfadeManager to decide which operation to run next.
 *
 * Phase 66 — Music Crossfade & Fettlewick Scheduler.
 */
UENUM(BlueprintType)
enum class EVCrossfadeState : uint8
{
    /** No crossfade is happening. Music plays normally. */
    Idle            UMETA(DisplayName = "Idle"),

    /** Fading current layers OUT. Waiting for timer before starting new layers. */
    FadingOut       UMETA(DisplayName = "Fading Out"),

    /** Starting and fading new layers IN. Crossfade is nearly complete. */
    FadingIn        UMETA(DisplayName = "Fading In"),
};


/**
 * UVMusicCrossfadeManager
 *
 * A UGameInstanceSubsystem that wraps UVAudioManager to provide properly
 * timed, click-free music transitions between kingdoms.
 *
 * WHY THIS EXISTS:
 * ─────────────────
 * VAudioManager::SetCurrentKingdom() transitions immediately — it calls
 * ConfigureLayerComponent() which stops the old sound before the new one
 * starts, producing an audible click at the boundary. This class replaces
 * direct SetCurrentKingdom() calls with a timer-sequenced pipeline:
 *
 *   1. Fade OUT all current layers over FadeOutSeconds.
 *   2. Timer fires when fade-out is complete.
 *   3. Switch kingdom + Fade IN Layer 1 (ambient) of the new region.
 *
 * The gap between fade-out completion and fade-in start is approximately zero
 * — the timer fires as soon as FadeOutSeconds elapses, so the player hears
 * a brief moment of near-silence (all layers at volume 0) before the new
 * kingdom's ambient begins. This is stylistically intentional: the "quiet
 * crossing" between kingdoms matches the HD-2D world boundary aesthetic.
 *
 * HOW TO USE (Blueprint):
 * ────────────────────────
 * Replace all calls to VAudioManager::SetCurrentKingdom() with:
 *   VMusicCrossfadeManager::BeginKingdomCrossfade(KingdomID)
 *
 * For cutscenes requiring instant silence:
 *   VMusicCrossfadeManager::BeginInstantTransition(KingdomID)
 *
 * For boss music (uses VAudioManager directly — no crossfade needed):
 *   VAudioManager::StartArchonBattleMusic()
 *   VAudioManager::ResumeAdaptiveMusic()
 *
 * QUEUEING BEHAVIOUR:
 * ────────────────────
 * If a new crossfade is requested while one is in progress, the new
 * request REPLACES the pending target. The current fade-out continues
 * to completion, then the most recently requested kingdom fades in.
 * Only one pending kingdom is stored at any time.
 *
 * GDD reference: § 21 — Sound & Music, kingdom transitions.
 * Phase 66 — Music Crossfade & Fettlewick Scheduler.
 */
UCLASS()
class VGAME_API UVMusicCrossfadeManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VAudioManager reference. No audio components created here —
     * VMusicCrossfadeManager only orchestrates timing; VAudioManager owns
     * all audio components.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Clears all pending timers and resets crossfade state to Idle.
     * Does NOT stop music — VAudioManager::Deinitialize() handles that.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // CROSSFADE API — PRIMARY ENTRY POINTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin a timed crossfade to a new kingdom's music.
     *
     * Sequence:
     *   1. Fade all current layers OUT over FadeOutSeconds.
     *   2. Wait for FadeOutSeconds to elapse (timer).
     *   3. Call VAudioManager::SetCurrentKingdom(KingdomID).
     *   4. Layer 1 fades in over FadeInSeconds.
     *
     * If a crossfade is already in progress when this is called:
     *   • The pending KingdomID is REPLACED by the new request.
     *   • The current fade-out completes normally before the new kingdom starts.
     *   • No timer is restarted (avoids layering double-fades).
     *
     * No-op if KingdomID is the same as the current kingdom (already playing).
     *
     * @param KingdomID     The kingdom whose music should begin playing.
     *                      Must be registered in VAudioManager::AllRegionalMusicData.
     * @param FadeOutSecs   Duration of the fade-out phase. Defaults to
     *                      MusicCrossfadeDefaultFadeOutSeconds (1.0s).
     * @param FadeInSecs    Duration of the fade-in phase. Defaults to
     *                      MusicCrossfadeDefaultFadeInSeconds (1.2s).
     */
    UFUNCTION(BlueprintCallable, Category = "Music|Crossfade")
    void BeginKingdomCrossfade(FName KingdomID,
                                float FadeOutSecs = 1.0f,
                                float FadeInSecs  = 1.2f);

    /**
     * Perform a near-instant transition to a new kingdom's music.
     * Uses MusicCrossfadeInstantFadeSeconds (0.15s) for both fade-out and
     * fade-in to avoid a hard audio click while still feeling immediate.
     *
     * Use this for:
     *   • Cutscene starts that require a fast music cut
     *   • Debug/testing where crossfade duration is unwanted
     *
     * @param KingdomID  The kingdom whose music should begin playing.
     */
    UFUNCTION(BlueprintCallable, Category = "Music|Crossfade")
    void BeginInstantTransition(FName KingdomID);

    /**
     * Fade out all current layers and leave them silent (no new kingdom starts).
     * Use before cutscenes that need silence without switching kingdoms.
     * Call BeginKingdomCrossfade() or BeginInstantTransition() to resume music.
     *
     * @param FadeOutSecs  Duration of the fade-out. 0.0 = immediate silence.
     */
    UFUNCTION(BlueprintCallable, Category = "Music|Crossfade")
    void FadeToSilence(float FadeOutSecs = 1.0f);

    /**
     * Abort any in-progress crossfade and stay on the current kingdom.
     * If already in the FadingOut phase, the layers stop at whatever volume
     * they've reached and snap back to full volume.
     * Use this only for edge-case recovery (e.g. loading screen interrupted).
     */
    UFUNCTION(BlueprintCallable, Category = "Music|Crossfade")
    void AbortCrossfade();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current crossfade pipeline state.
     * Blueprint can read this to decide whether to wait before triggering
     * the next zone transition.
     */
    UFUNCTION(BlueprintPure, Category = "Music|Crossfade")
    EVCrossfadeState GetCrossfadeState() const { return CurrentState; }

    /**
     * Returns true while a crossfade transition is in progress (either phase).
     * Equivalent to: GetCrossfadeState() != EVCrossfadeState::Idle.
     */
    UFUNCTION(BlueprintPure, Category = "Music|Crossfade")
    bool IsCrossfadeInProgress() const { return CurrentState != EVCrossfadeState::Idle; }

    /**
     * Returns the KingdomID that will start playing after the current fade-out
     * completes. NAME_None if no crossfade is queued.
     */
    UFUNCTION(BlueprintPure, Category = "Music|Crossfade")
    FName GetPendingKingdomID() const { return PendingKingdomID; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when a crossfade begins (fade-out phase starts).
     * Blueprint can use this to trigger visual effects (e.g. subtle darkening at zone borders).
     *
     * @param FromKingdom  Kingdom leaving (NAME_None if no music was playing).
     * @param ToKingdom    Kingdom arriving.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Music|Crossfade")
    void OnCrossfadeStarted(FName FromKingdom, FName ToKingdom);

    /**
     * Fired when the fade-in phase begins and the new kingdom's music starts.
     * Blueprint can use this to update UI kingdom indicators.
     *
     * @param NewKingdom   The kingdom whose music just began.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Music|Crossfade")
    void OnCrossfadeComplete(FName NewKingdom);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL PIPELINE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Timer callback: fires when the fade-out phase finishes.
     * Calls VAudioManager::SetCurrentKingdom(PendingKingdomID) which
     * switches the sound assets and starts Layer 1 fading in.
     * Sets CurrentState = Idle after the switch.
     */
    void OnFadeOutTimerFired();

    /**
     * Starts the fade-out phase of a crossfade.
     * Fades all 4 layers out over FadeOutSecs, then starts the timer that
     * calls OnFadeOutTimerFired().
     *
     * @param FadeOutSecs  Duration of the fade-out.
     * @param FadeInSecs   Stored for use in OnFadeOutTimerFired().
     */
    void StartFadeOut(float FadeOutSecs, float FadeInSecs);


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached reference to VAudioManager — set once in Initialize(). */
    UPROPERTY()
    TObjectPtr<UVAudioManager> CachedAudioManager;

    /** Current crossfade pipeline state. */
    EVCrossfadeState CurrentState = EVCrossfadeState::Idle;

    /**
     * The KingdomID that will begin playing when the current fade-out completes.
     * If a new crossfade is requested mid-fade, this is updated to the newer target.
     */
    FName PendingKingdomID = NAME_None;

    /**
     * Fade-in duration stored at crossfade start and used in OnFadeOutTimerFired().
     * Needed because VAudioManager::SetCurrentKingdom uses a default 1.0s fade-in —
     * we call FadeInLayer separately with the requested FadeInSecs.
     */
    float StoredFadeInSeconds = 1.2f;

    /** Timer that fires after the fade-out phase completes. */
    FTimerHandle FadeOutTimerHandle;
};
