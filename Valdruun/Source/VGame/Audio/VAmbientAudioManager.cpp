// VAmbientAudioManager.cpp
// Implementation of zone-based ambient audio crossfade, delegate bindings,
// and reference-counted pause/resume for combat.
//
// Phase 76 — Ambient Audio & World Audio Systems

#include "Audio/VAmbientAudioManager.h"
#include "Audio/VZoneAmbientData.h"
#include "Core/VGameEventDispatcher.h"
#include "World/VTimeSubsystem.h"
#include "World/VWeatherSystem.h"
#include "World/VZoneManager.h"
#include "World/VZoneData.h"
#include "VGameConstants.h"
#include "Components/AudioComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "TimerManager.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVAmbientAudioManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Ensure VGameEventDispatcher is ready before we query it.
    // It drives zone and combat events this subsystem depends on.
    Collection.InitializeDependency<UVGameEventDispatcher>();

    MasterVolume = ValdruunConstants::AmbientVolumeDefault;

    // ── VGameEventDispatcher — zone and combat events ────────────────
    if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
    {
        Dispatcher->OnZoneTransitioned.AddDynamic(this, &UVAmbientAudioManager::HandleZoneTransitioned);
        Dispatcher->OnCombatStarted.AddDynamic(this,   &UVAmbientAudioManager::HandleCombatStarted);
        Dispatcher->OnCombatEnded.AddDynamic(this,     &UVAmbientAudioManager::HandleCombatEnded);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAmbientAudioManager: VGameEventDispatcher not found. ")
            TEXT("Zone and combat transitions will not drive ambient changes."));
    }

    // ── VTimeSubsystem — day/night transitions ───────────────────────
    if (UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>())
    {
        TimeSys->OnTimezoneChanged.AddDynamic(this, &UVAmbientAudioManager::HandleTimezoneChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAmbientAudioManager: VTimeSubsystem not found. ")
            TEXT("Day/night ambient transitions will not fire."));
    }

    // ── VWeatherSystem — weather overlay changes ─────────────────────
    if (UVWeatherSystem* WeatherSys = GetGameInstance()->GetSubsystem<UVWeatherSystem>())
    {
        WeatherSys->OnWeatherChanged.AddDynamic(this, &UVAmbientAudioManager::HandleWeatherChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAmbientAudioManager: VWeatherSystem not found. ")
            TEXT("Weather ambient overlays will not fire."));
    }

    // Spawn the anchor actor and create the three audio components.
    CreateAudioChannels();

    UE_LOG(LogTemp, Log, TEXT("VAmbientAudioManager: Initialized. Master volume: %.2f."), MasterVolume);
}

void UVAmbientAudioManager::Deinitialize()
{
    // Remove all delegate bindings to prevent callbacks into a destroyed subsystem.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVGameEventDispatcher* D = GI->GetSubsystem<UVGameEventDispatcher>())
        {
            D->OnZoneTransitioned.RemoveDynamic(this, &UVAmbientAudioManager::HandleZoneTransitioned);
            D->OnCombatStarted.RemoveDynamic(this,   &UVAmbientAudioManager::HandleCombatStarted);
            D->OnCombatEnded.RemoveDynamic(this,     &UVAmbientAudioManager::HandleCombatEnded);
        }
        if (UVTimeSubsystem* T = GI->GetSubsystem<UVTimeSubsystem>())
        {
            T->OnTimezoneChanged.RemoveDynamic(this, &UVAmbientAudioManager::HandleTimezoneChanged);
        }
        if (UVWeatherSystem* W = GI->GetSubsystem<UVWeatherSystem>())
        {
            W->OnWeatherChanged.RemoveDynamic(this, &UVAmbientAudioManager::HandleWeatherChanged);
        }
    }

    // Clear the crossfade timer so it cannot fire after teardown.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(CrossfadeTimerHandle);
    }

    CrossfadeState = EVAmbientCrossfadeState::Idle;
    CurrentZoneID  = NAME_None;
    PendingZoneID  = NAME_None;

    Super::Deinitialize();
}


// =============================================================================
// AUDIO CHANNEL SETUP
// =============================================================================

void UVAmbientAudioManager::CreateAudioChannels()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAmbientAudioManager::CreateAudioChannels: No World available. ")
            TEXT("Audio channels will not be created until the world is ready."));
        return;
    }

    // Spawn a persistent invisible actor to host the three UAudioComponents.
    // Subsystems cannot own UAudioComponents directly — they need an actor parent.
    // This is the standard UE5 pattern for subsystem-owned ambient audio.
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.ObjectFlags = RF_Transient; // Do not save this actor to the map — it is runtime-only.
    AActor* AnchorActor = World->SpawnActor<AActor>(
        AActor::StaticClass(),
        FVector::ZeroVector,
        FRotator::ZeroRotator,
        Params);

    if (!AnchorActor)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VAmbientAudioManager: Failed to spawn audio anchor actor. ")
            TEXT("Ambient audio will not play."));
        return;
    }
    AnchorActor->SetActorLabel(TEXT("AmbientAudioAnchor"));

    // Create the three components. All use bIsUISound = true:
    //   – bIsUISound bypasses 3D attenuation and plays at a fixed global volume.
    //   – Correct for ambient audio: it represents the world's soundscape, not
    //     a point source. The player should hear it equally regardless of position.
    ChannelA = NewObject<UAudioComponent>(AnchorActor);
    ChannelA->RegisterComponent();
    ChannelA->bAutoActivate = false;
    ChannelA->bIsUISound    = true;

    ChannelB = NewObject<UAudioComponent>(AnchorActor);
    ChannelB->RegisterComponent();
    ChannelB->bAutoActivate = false;
    ChannelB->bIsUISound    = true;

    WeatherChannel = NewObject<UAudioComponent>(AnchorActor);
    WeatherChannel->RegisterComponent();
    WeatherChannel->bAutoActivate = false;
    WeatherChannel->bIsUISound    = true;

    UE_LOG(LogTemp, Log,
        TEXT("VAmbientAudioManager: Audio channels created on anchor actor."));
}


// =============================================================================
// PUBLIC API
// =============================================================================

void UVAmbientAudioManager::SetZoneAmbient(FName ZoneID)
{
    UVZoneAmbientData* NewData = GetAmbientDataForZone(ZoneID);
    if (!NewData)
    {
        // Zone has no ambient data — silence all channels gracefully.
        float FadeSecs = ValdruunConstants::AmbientCrossfadeSeconds;
        if (ChannelA)      { ChannelA->FadeOut(FadeSecs, 0.0f); }
        if (ChannelB)      { ChannelB->FadeOut(FadeSecs, 0.0f); }
        if (WeatherChannel){ WeatherChannel->FadeOut(ValdruunConstants::AmbientWeatherTransitionSeconds, 0.0f); }
        CurrentZoneID      = ZoneID;
        CurrentAmbientData = nullptr;
        return;
    }

    float CrossfadeSecs = NewData->GetEffectiveCrossfadeSeconds();
    StartCrossfade(NewData, ZoneID, CrossfadeSecs);
}

void UVAmbientAudioManager::PauseAmbient(float FadeOutSeconds)
{
    ++PauseCount;
    if (PauseCount == 1)
    {
        // First pause request — actually fade everything out.
        float SafeFade = FMath::Max(FadeOutSeconds, 0.05f);
        if (ChannelA)       { ChannelA->FadeOut(SafeFade, 0.0f); }
        if (ChannelB)       { ChannelB->FadeOut(SafeFade, 0.0f); }
        if (WeatherChannel) { WeatherChannel->FadeOut(SafeFade, 0.0f); }

        UE_LOG(LogTemp, Log,
            TEXT("VAmbientAudioManager: Ambient paused (PauseCount=1). Fade out: %.2fs."),
            SafeFade);
    }
    // Subsequent calls (PauseCount > 1) are no-ops — already silent.
}

void UVAmbientAudioManager::ResumeAmbient(float FadeInSeconds)
{
    // Guard against PauseCount going negative (e.g. extra Resume calls).
    PauseCount = FMath::Max(0, PauseCount - 1);

    if (PauseCount == 0 && CurrentAmbientData)
    {
        // All pause requests cleared — restart playback.
        float SafeFade    = FMath::Max(FadeInSeconds, 0.05f);
        float EffVol      = ComputeEffectiveVolume(CurrentAmbientData);
        UAudioComponent* Active = GetActiveChannel();

        if (Active)
        {
            UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>();
            EVTimeZone CurrentZone   = TimeSys ? TimeSys->GetCurrentTimeZone() : EVTimeZone::Day;
            USoundBase* Track        = CurrentAmbientData->GetLoopForTimeZone(CurrentZone);

            if (Track && !Active->IsPlaying())
            {
                Active->SetSound(Track);
                Active->FadeIn(SafeFade, EffVol);
            }
        }

        // Also restore weather layer for the current zone.
        if (UVWeatherSystem* W = GetGameInstance()->GetSubsystem<UVWeatherSystem>())
        {
            SwitchWeatherLayer(W->GetZoneWeather(CurrentZoneID));
        }

        UE_LOG(LogTemp, Log,
            TEXT("VAmbientAudioManager: Ambient resumed (PauseCount=0). Fade in: %.2fs."),
            SafeFade);
    }
}

void UVAmbientAudioManager::SetAmbientVolume(float Volume)
{
    MasterVolume = FMath::Clamp(Volume, 0.0f, 1.0f);

    if (CurrentAmbientData)
    {
        float EffVol = ComputeEffectiveVolume(CurrentAmbientData);

        // Update the active base channel volume in real-time.
        UAudioComponent* Active = GetActiveChannel();
        if (Active && Active->IsPlaying())
        {
            Active->SetVolumeMultiplier(EffVol);
        }

        // Update the weather overlay volume proportionally.
        if (WeatherChannel && WeatherChannel->IsPlaying())
        {
            WeatherChannel->SetVolumeMultiplier(EffVol * CurrentAmbientData->WeatherLayerVolume);
        }
    }
}

bool UVAmbientAudioManager::IsAmbientPlaying() const
{
    UAudioComponent* Active = GetActiveChannel();
    return Active && Active->IsPlaying() && PauseCount == 0;
}


// =============================================================================
// CROSSFADE PIPELINE
// =============================================================================

void UVAmbientAudioManager::StartCrossfade(UVZoneAmbientData* NewData, FName NewZoneID, float CrossfadeSecs)
{
    // Store the pending data. If a crossfade is already running, this replaces
    // the previous pending entry — the running timer will pick it up on fire.
    PendingAmbientData = NewData;
    PendingZoneID      = NewZoneID;

    if (CrossfadeState == EVAmbientCrossfadeState::FadingOut)
    {
        // Already fading out — don't restart the timer, just update the target.
        UE_LOG(LogTemp, Verbose,
            TEXT("VAmbientAudioManager: Crossfade already in progress; target updated to '%s'."),
            *NewZoneID.ToString());
        return;
    }

    CrossfadeState = EVAmbientCrossfadeState::FadingOut;

    // Split the total crossfade duration: half for fade-out, half for fade-in.
    float FadeOutSecs  = FMath::Max(CrossfadeSecs * 0.5f, 0.05f);
    StoredFadeInSeconds = FMath::Max(CrossfadeSecs * 0.5f, 0.05f);

    // Fade the active base channel out.
    UAudioComponent* Active = GetActiveChannel();
    if (Active && Active->IsPlaying())
    {
        Active->FadeOut(FadeOutSecs, 0.0f);
    }

    // Fade the weather channel out simultaneously.
    // It will be re-established by OnCrossfadeTimerFired() for the new zone.
    if (WeatherChannel && WeatherChannel->IsPlaying())
    {
        WeatherChannel->FadeOut(FadeOutSecs, 0.0f);
    }

    // Schedule the switch. Timer fires after the active channel is silent.
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().SetTimer(
            CrossfadeTimerHandle,
            this, &UVAmbientAudioManager::OnCrossfadeTimerFired,
            FadeOutSecs,
            false);
    }
    else
    {
        // No World (rare edge case during startup). Fire immediately — no stuck state.
        UE_LOG(LogTemp, Warning,
            TEXT("VAmbientAudioManager::StartCrossfade: No World found. Firing timer immediately."));
        OnCrossfadeTimerFired();
    }

    UE_LOG(LogTemp, Log,
        TEXT("VAmbientAudioManager: Crossfade started → '%s'. FadeOut=%.2fs FadeIn=%.2fs."),
        *NewZoneID.ToString(), FadeOutSecs, StoredFadeInSeconds);
}

void UVAmbientAudioManager::OnCrossfadeTimerFired()
{
    if (CrossfadeState != EVAmbientCrossfadeState::FadingOut)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAmbientAudioManager::OnCrossfadeTimerFired: State is not FadingOut. Ignored."));
        return;
    }

    if (!PendingAmbientData)
    {
        // No pending data (e.g. target zone had null AmbientData). Reset silently.
        CrossfadeState = EVAmbientCrossfadeState::Idle;
        return;
    }

    // Commit the pending data as current.
    CurrentAmbientData = PendingAmbientData;
    CurrentZoneID      = PendingZoneID;
    PendingAmbientData = nullptr;
    PendingZoneID      = NAME_None;

    // Determine the track for the current time of day.
    UVTimeSubsystem* TimeSys      = GetGameInstance()->GetSubsystem<UVTimeSubsystem>();
    EVTimeZone CurrentTimeZone    = TimeSys ? TimeSys->GetCurrentTimeZone() : EVTimeZone::Day;
    USoundBase* NewTrack          = CurrentAmbientData->GetLoopForTimeZone(CurrentTimeZone);

    if (NewTrack)
    {
        // Toggle A/B roles: the previously-pending channel becomes active.
        bChannelAIsActive = !bChannelAIsActive;
        UAudioComponent* NewActive = GetActiveChannel(); // Now the freshly-swapped channel
        float EffVol               = ComputeEffectiveVolume(CurrentAmbientData);

        NewActive->SetSound(NewTrack);
        NewActive->FadeIn(StoredFadeInSeconds, EffVol);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAmbientAudioManager: Zone '%s' AmbientData has no valid loop for time zone %d."),
            *CurrentZoneID.ToString(), static_cast<int32>(CurrentTimeZone));
    }

    // Establish the weather overlay for the new zone's current weather.
    UVWeatherSystem* WeatherSys = GetGameInstance()->GetSubsystem<UVWeatherSystem>();
    EVWeatherType CurrentWeather = WeatherSys
        ? WeatherSys->GetZoneWeather(CurrentZoneID)
        : EVWeatherType::Clear;
    SwitchWeatherLayer(CurrentWeather);

    CrossfadeState = EVAmbientCrossfadeState::Idle;

    // Notify Blueprint listeners that the track has changed.
    OnAmbientTrackChanged(CurrentZoneID, CurrentTimeZone, CurrentWeather);

    UE_LOG(LogTemp, Log,
        TEXT("VAmbientAudioManager: Crossfade complete. Zone='%s' TimeZone=%d Weather=%d."),
        *CurrentZoneID.ToString(),
        static_cast<int32>(CurrentTimeZone),
        static_cast<int32>(CurrentWeather));
}


// =============================================================================
// WEATHER LAYER
// =============================================================================

void UVAmbientAudioManager::SwitchWeatherLayer(EVWeatherType Weather)
{
    if (!WeatherChannel || !CurrentAmbientData) { return; }

    USoundBase* WeatherSFX = CurrentAmbientData->GetWeatherOverride(Weather);

    if (!WeatherSFX)
    {
        // No override for this weather type — silence the weather channel.
        WeatherChannel->FadeOut(ValdruunConstants::AmbientWeatherTransitionSeconds, 0.0f);
        return;
    }

    // If the weather channel is already playing this exact sound, skip (no audible change needed).
    if (WeatherChannel->Sound == WeatherSFX && WeatherChannel->IsPlaying()) { return; }

    float WeatherVol  = ComputeEffectiveVolume(CurrentAmbientData) * CurrentAmbientData->WeatherLayerVolume;
    float FadeSecs    = FMath::Max(ValdruunConstants::AmbientWeatherTransitionSeconds, 0.05f);
    float HalfFade    = FadeSecs * 0.5f;

    // Fade the current weather track out, then immediately start the new one fading in.
    // The brief half-second overlap is intentional — rain/wind blending is natural.
    WeatherChannel->FadeOut(HalfFade, 0.0f);
    WeatherChannel->SetSound(WeatherSFX);
    WeatherChannel->FadeIn(FadeSecs, WeatherVol);
}


// =============================================================================
// CHANNEL HELPERS
// =============================================================================

UAudioComponent* UVAmbientAudioManager::GetActiveChannel() const
{
    return bChannelAIsActive ? ChannelA.Get() : ChannelB.Get();
}

UAudioComponent* UVAmbientAudioManager::GetPendingChannel() const
{
    return bChannelAIsActive ? ChannelB.Get() : ChannelA.Get();
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVAmbientAudioManager::HandleZoneTransitioned(FName NewZone, FName PrevZone)
{
    // A zone transition drives a full ambient switch.
    SetZoneAmbient(NewZone);
}

void UVAmbientAudioManager::HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone)
{
    // Ignore if no zone is loaded or ambient is paused (e.g. mid-combat).
    if (!CurrentAmbientData || PauseCount > 0) { return; }

    USoundBase* NewTrack = CurrentAmbientData->GetLoopForTimeZone(NewZone);
    if (!NewTrack) { return; }

    // Only crossfade if the track actually changes.
    // Example: if DawnLoop is null, Dawn and Day both resolve to DayLoop — no crossfade.
    USoundBase* OldTrack = CurrentAmbientData->GetLoopForTimeZone(OldZone);
    if (NewTrack == OldTrack)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VAmbientAudioManager: Timezone changed but track is the same. No crossfade."));
        return;
    }

    StartCrossfade(CurrentAmbientData, CurrentZoneID, ValdruunConstants::AmbientCrossfadeSeconds);
}

void UVAmbientAudioManager::HandleWeatherChanged(FName ZoneID, EVWeatherType NewWeather)
{
    // Only react to weather changes in the zone we are currently playing audio for.
    if (ZoneID != CurrentZoneID || !CurrentAmbientData) { return; }
    SwitchWeatherLayer(NewWeather);
}

void UVAmbientAudioManager::HandleCombatStarted(FName FirstEnemy, bool bIsBoss)
{
    // Silence ambient quickly when combat begins.
    // Combat music will overlap and ambient would muddy the mix.
    PauseAmbient(ValdruunConstants::AmbientCombatFadeOutSeconds);
}

void UVAmbientAudioManager::HandleCombatEnded(bool bVictory, int32 Gold, int32 XP)
{
    // Return ambient to normal after combat resolves.
    ResumeAmbient(ValdruunConstants::AmbientCombatFadeInSeconds);
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVZoneAmbientData* UVAmbientAudioManager::GetAmbientDataForZone(FName ZoneID) const
{
    if (ZoneID.IsNone()) { return nullptr; }

    UVZoneManager* ZoneMgr = GetGameInstance()->GetSubsystem<UVZoneManager>();
    if (!ZoneMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VAmbientAudioManager::GetAmbientDataForZone: VZoneManager not found."));
        return nullptr;
    }

    // VZoneManager::GetZoneDataByID returns null if the zone is unknown.
    UVZoneData* ZoneData = ZoneMgr->GetZoneDataByID(ZoneID);
    if (!ZoneData)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VAmbientAudioManager: Zone '%s' not found in VZoneManager registry. No ambient data."),
            *ZoneID.ToString());
        return nullptr;
    }

    return ZoneData->AmbientData.Get();
}

float UVAmbientAudioManager::ComputeEffectiveVolume(const UVZoneAmbientData* Data) const
{
    // MasterVolume is the global setting; ZoneVolumeMultiplier is the per-zone adjustment.
    if (!Data) { return MasterVolume; }
    return MasterVolume * Data->ZoneVolumeMultiplier;
}
