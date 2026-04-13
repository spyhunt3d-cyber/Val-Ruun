// VAmbientAudioManager.h
// UGameInstanceSubsystem that drives zone-based environmental ambient audio.
// Manages two crossfade channels (A/B) for base time-of-day loops and one
// weather overlay channel. Binds to VTimeSubsystem, VWeatherSystem,
// and VGameEventDispatcher to transition automatically.
//
// Phase 76 — Ambient Audio & World Audio Systems

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"                         // EVWeatherType
#include "World/VTimeSubsystem.h"           // EVTimeZone
#include "VAmbientAudioManager.generated.h"

// Forward declarations — full includes in VAmbientAudioManager.cpp.
class UVZoneAmbientData;
class UAudioComponent;

/**
 * Internal crossfade state — mirrors EVCrossfadeState in VMusicCrossfadeManager.
 *
 * Idle:      No transition in progress.
 * FadingOut: Active channel fading down; pending channel and data waiting.
 * FadingIn:  (Reserved for future two-stage timer; currently unused —
 *             the fade-in begins immediately in OnCrossfadeTimerFired().)
 */
UENUM()
enum class EVAmbientCrossfadeState : uint8
{
    Idle,
    FadingOut,
    FadingIn
};

/**
 * UVAmbientAudioManager
 *
 * Drives all zone-based environmental ambient audio in Valdruun.
 *
 * ARCHITECTURE
 * ─────────────
 * Three UAudioComponent slots owned by a spawned persistent anchor actor:
 *   ChannelA / ChannelB — A/B crossfade pair for the time-of-day base loop.
 *     The "active" channel plays at full volume; the "pending" channel fades in
 *     during a transition. After the crossfade completes, their roles swap.
 *   WeatherChannel — Additive weather SFX layer. Plays simultaneously with
 *     the active base channel. Faded in/out on weather change.
 *
 * All three components use bIsUISound = true — they are 2D/global and do not
 * attenuate by position. Ambient audio is a world-level property, not a
 * per-position audio source.
 *
 * AUTOMATIC TRANSITIONS
 * ──────────────────────
 * Five delegate bindings handle transitions automatically:
 *   VTimeSubsystem::OnTimezoneChanged    → crossfade to correct day/night/dawn/dusk loop
 *   VWeatherSystem::OnWeatherChanged     → switch weather overlay for current zone
 *   VGameEventDispatcher::OnZoneTransitioned → full ambient switch to new zone's data
 *   VGameEventDispatcher::OnCombatStarted    → PauseAmbient() (fast fade-out)
 *   VGameEventDispatcher::OnCombatEnded      → ResumeAmbient() (gentle fade-in)
 *
 * BLUEPRINT HOOKUP
 * ─────────────────
 * No Blueprint setup required for core behaviour — subsystem auto-registers.
 * Create BP_VAmbientAudioManager (child of this class) only to implement
 * OnAmbientTrackChanged if Blueprint-side indicators are needed.
 * SetAmbientVolume() is the Phase 81 settings hook.
 *
 * Phase 76 — Ambient Audio & World Audio Systems.
 */
UCLASS()
class VGAME_API UVAmbientAudioManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────
    // ENTRY POINTS — called by world/zone systems
    // ─────────────────────────────────────────────────────────────────

    /**
     * Switches the ambient soundscape to the given zone.
     * Reads UVZoneData::AmbientData for the zone, determines the correct
     * time-of-day loop from VTimeSubsystem, and begins a crossfade.
     * No-op if the zone has no AmbientData assigned (silences all channels).
     *
     * @param ZoneID  The zone being entered. Must match a VAllZonesData entry.
     */
    UFUNCTION(BlueprintCallable, Category = "Ambient Audio")
    void SetZoneAmbient(FName ZoneID);

    /**
     * Fades ambient audio out (reference-counted).
     * Safe to call multiple times — only the first call initiates the fade.
     * Each call must be paired with a matching ResumeAmbient() call.
     *
     * @param FadeOutSeconds  Duration of the fade-out. Defaults to AmbientCombatFadeOutSeconds (0.5s).
     */
    UFUNCTION(BlueprintCallable, Category = "Ambient Audio")
    void PauseAmbient(float FadeOutSeconds = 0.5f);

    /**
     * Fades ambient audio back in (reference-counted).
     * Ambient does not resume until the pause count reaches 0.
     * Each call decrements the counter set by PauseAmbient().
     *
     * @param FadeInSeconds  Duration of the fade-in. Defaults to AmbientCombatFadeInSeconds (1.2s).
     */
    UFUNCTION(BlueprintCallable, Category = "Ambient Audio")
    void ResumeAmbient(float FadeInSeconds = 1.2f);

    /**
     * Sets the master volume for all ambient audio.
     * Applied as a multiplier on top of each zone's ZoneVolumeMultiplier.
     * Phase 81 settings screen calls this when the player adjusts ambient volume.
     *
     * @param Volume  New master volume in range [0.0, 1.0].
     */
    UFUNCTION(BlueprintCallable, Category = "Ambient Audio")
    void SetAmbientVolume(float Volume);


    // ─────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────

    /** Returns true if ambient audio is currently playing (not paused and channel active). */
    UFUNCTION(BlueprintPure, Category = "Ambient Audio")
    bool IsAmbientPlaying() const;

    /** Returns the ZoneID whose ambient data is currently loaded and playing. */
    UFUNCTION(BlueprintPure, Category = "Ambient Audio")
    FName GetCurrentZoneID() const { return CurrentZoneID; }

    /** Returns the current crossfade state (for debug and diagnostic Blueprint use). */
    UFUNCTION(BlueprintPure, Category = "Ambient Audio")
    EVAmbientCrossfadeState GetCrossfadeState() const { return CrossfadeState; }

    /** Returns the current master volume [0.0, 1.0]. */
    UFUNCTION(BlueprintPure, Category = "Ambient Audio")
    float GetAmbientVolume() const { return MasterVolume; }


    // ─────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────

    /**
     * Fires when the active ambient track changes — on zone switch, day/night
     * transition, or weather change. Blueprint uses this for UI indicators
     * (minimap weather icon, atmosphere hints, etc.).
     *
     * @param ZoneID   The zone whose ambient data is now playing.
     * @param TimeZone The current time-of-day zone that drove the track selection.
     * @param Weather  The active weather type that drove the weather overlay.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Ambient Audio")
    void OnAmbientTrackChanged(FName ZoneID, EVTimeZone TimeZone, EVWeatherType Weather);


private:

    // ─────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────

    /** ZoneID of the zone whose AmbientData is currently loaded. */
    UPROPERTY()
    FName CurrentZoneID = NAME_None;

    /** The data asset currently active (cached to avoid repeated VZoneManager lookups). */
    UPROPERTY()
    TObjectPtr<UVZoneAmbientData> CurrentAmbientData;

    /** A/B channel: the one currently audible at full volume. */
    UPROPERTY()
    TObjectPtr<UAudioComponent> ChannelA;

    /** A/B channel: the one fading in (or idle between transitions). */
    UPROPERTY()
    TObjectPtr<UAudioComponent> ChannelB;

    /**
     * True when ChannelA is the active (playing) channel.
     * False when ChannelB is active. Toggled by OnCrossfadeTimerFired().
     */
    bool bChannelAIsActive = true;

    /** Additive weather SFX layer — plays simultaneously with the active base channel. */
    UPROPERTY()
    TObjectPtr<UAudioComponent> WeatherChannel;

    /**
     * Master ambient volume [0.0, 1.0]. Persists across zone transitions.
     * Initialised to ValdruunConstants::AmbientVolumeDefault (0.7).
     */
    float MasterVolume = 0.7f;

    /**
     * Reference count for pause requests.
     * Ambient plays only when PauseCount == 0.
     * Incremented by PauseAmbient(); decremented by ResumeAmbient().
     * Never allowed to go below 0 (guarded via FMath::Max).
     */
    int32 PauseCount = 0;

    /** The data asset waiting to play after the current fade-out completes. */
    UPROPERTY()
    TObjectPtr<UVZoneAmbientData> PendingAmbientData;

    /** Zone ID paired with PendingAmbientData — set together, consumed together. */
    FName PendingZoneID = NAME_None;

    /** Current crossfade state. Idle when no transition is in progress. */
    EVAmbientCrossfadeState CrossfadeState = EVAmbientCrossfadeState::Idle;

    /** Timer handle for the fade-out → switch → fade-in pipeline. */
    FTimerHandle CrossfadeTimerHandle;

    /**
     * Fade-in duration stored when StartCrossfade() is called.
     * Consumed by OnCrossfadeTimerFired() after the fade-out completes.
     */
    float StoredFadeInSeconds = 0.0f;


    // ─────────────────────────────────────────────────────────────────
    // INTERNAL PIPELINE
    // ─────────────────────────────────────────────────────────────────

    /**
     * Creates the three UAudioComponents on a spawned persistent anchor actor.
     * Called once in Initialize(). Components persist for the game's lifetime.
     * All three use bIsUISound = true (2D, non-spatialized).
     */
    void CreateAudioChannels();

    /**
     * Fades the active channel out and schedules OnCrossfadeTimerFired() to
     * switch tracks and fade the pending channel in.
     *
     * If a crossfade is already in progress (FadingOut state), only the
     * PendingAmbientData is updated — the timer is not restarted.
     *
     * @param NewData       The zone ambient data to switch to.
     * @param NewZoneID     The zone being entered.
     * @param CrossfadeSecs Total duration; split 50% fade-out, 50% fade-in.
     */
    void StartCrossfade(UVZoneAmbientData* NewData, FName NewZoneID, float CrossfadeSecs);

    /**
     * Timer callback — fires after the active channel has fully faded out.
     * Toggles A/B roles, sets the new sound on the (now-active) pending channel,
     * fades it in, and re-establishes the weather layer.
     * Must have UFUNCTION() — required for FTimerDelegate by object/function pointer.
     */
    UFUNCTION()
    void OnCrossfadeTimerFired();

    /** Returns a raw pointer to the active channel (ChannelA or ChannelB). */
    UAudioComponent* GetActiveChannel() const;

    /** Returns a raw pointer to the pending (inactive) channel. */
    UAudioComponent* GetPendingChannel() const;

    /**
     * Switches the weather overlay channel to the override for the given weather type.
     * Fades the current weather channel out, then fades the new one in.
     * No-op if CurrentAmbientData has no override for this weather.
     *
     * @param Weather  The new active weather type for CurrentZoneID.
     */
    void SwitchWeatherLayer(EVWeatherType Weather);


    // ─────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS — all require UFUNCTION() for AddDynamic
    // ─────────────────────────────────────────────────────────────────

    /**
     * Bound to VGameEventDispatcher::OnZoneTransitioned.
     * Calls SetZoneAmbient(NewZone) on every zone transition.
     */
    UFUNCTION()
    void HandleZoneTransitioned(FName NewZone, FName PrevZone);

    /**
     * Bound to VTimeSubsystem::OnTimezoneChanged.
     * Crossfades to the time-of-day loop for the new zone (if track changes).
     */
    UFUNCTION()
    void HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone);

    /**
     * Bound to VWeatherSystem::OnWeatherChanged.
     * Switches the weather overlay if the changed zone is the current zone.
     */
    UFUNCTION()
    void HandleWeatherChanged(FName ZoneID, EVWeatherType NewWeather);

    /**
     * Bound to VGameEventDispatcher::OnCombatStarted.
     * Calls PauseAmbient() with AmbientCombatFadeOutSeconds.
     */
    UFUNCTION()
    void HandleCombatStarted(FName FirstEnemy, bool bIsBoss);

    /**
     * Bound to VGameEventDispatcher::OnCombatEnded.
     * Calls ResumeAmbient() with AmbientCombatFadeInSeconds.
     */
    UFUNCTION()
    void HandleCombatEnded(bool bVictory, int32 Gold, int32 XP);


    // ─────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────

    /**
     * Looks up UVZoneData for ZoneID via VZoneManager and returns its AmbientData.
     * Returns null if the zone is unknown or has no AmbientData assigned.
     */
    UVZoneAmbientData* GetAmbientDataForZone(FName ZoneID) const;

    /**
     * Computes the effective volume for a channel:
     *   MasterVolume * Data->ZoneVolumeMultiplier
     * Returns MasterVolume if Data is null.
     */
    float ComputeEffectiveVolume(const UVZoneAmbientData* Data) const;
};
