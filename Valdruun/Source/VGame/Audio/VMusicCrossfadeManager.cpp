#include "VMusicCrossfadeManager.h"

#include "VAudioManager.h"
#include "VMusicLayer.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVMusicCrossfadeManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache VAudioManager once — it is a sibling GameInstanceSubsystem that
    // was registered before us (Audio module initialises before this one).
    if (UGameInstance* GI = GetGameInstance())
    {
        CachedAudioManager = GI->GetSubsystem<UVAudioManager>();
    }

    if (!IsValid(CachedAudioManager))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VMusicCrossfadeManager: VAudioManager subsystem not found. ")
               TEXT("Crossfade transitions will silently no-op until it is available."));
    }
    else
    {
        UE_LOG(LogTemp, Log,
               TEXT("VMusicCrossfadeManager: Initialized. VAudioManager cached successfully."));
    }
}

void UVMusicCrossfadeManager::Deinitialize()
{
    // Clear any pending timer so it does not fire after the game instance tears down.
    // VAudioManager::Deinitialize() handles actual audio component cleanup.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(FadeOutTimerHandle);
    }

    CurrentState    = EVCrossfadeState::Idle;
    PendingKingdomID = NAME_None;

    Super::Deinitialize();
}


// =============================================================================
// CROSSFADE API
// =============================================================================

void UVMusicCrossfadeManager::BeginKingdomCrossfade(FName KingdomID,
                                                     float FadeOutSecs,
                                                     float FadeInSecs)
{
    if (!IsValid(CachedAudioManager))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VMusicCrossfadeManager::BeginKingdomCrossfade: VAudioManager not available. No-op."));
        return;
    }

    // No-op if we're already playing the requested kingdom and no crossfade is
    // in flight. Avoids an unnecessary fade-out / fade-in cycle for the same track.
    if (KingdomID == CachedAudioManager->GetCurrentKingdomID() &&
        CurrentState == EVCrossfadeState::Idle)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VMusicCrossfadeManager: KingdomID '%s' is already playing. Crossfade skipped."),
               *KingdomID.ToString());
        return;
    }

    // If a crossfade is already in progress (fade-out phase), just update the
    // pending target. The current fade-out continues to completion and then the
    // timer fires — at which point it will switch to this new kingdom instead.
    // This is the "queue replacement" behaviour described in the header.
    if (CurrentState == EVCrossfadeState::FadingOut)
    {
        const FName OldPending = PendingKingdomID;
        PendingKingdomID   = KingdomID;
        StoredFadeInSeconds = FadeInSecs;

        UE_LOG(LogTemp, Log,
               TEXT("VMusicCrossfadeManager: Crossfade already in progress. ")
               TEXT("Pending target replaced: '%s' → '%s'."),
               *OldPending.ToString(), *KingdomID.ToString());
        return;
    }

    // No crossfade in progress — start a fresh one.
    const FName FromKingdom = CachedAudioManager->GetCurrentKingdomID();

    PendingKingdomID = KingdomID;
    OnCrossfadeStarted(FromKingdom, KingdomID);

    StartFadeOut(FadeOutSecs, FadeInSecs);
}

void UVMusicCrossfadeManager::BeginInstantTransition(FName KingdomID)
{
    // "Instant" still uses a very short fade (0.15s) to avoid a hard audio click.
    // The constant MusicCrossfadeInstantFadeSeconds is defined in VGameConstants.h.
    const float InstantDuration = ValdruunConstants::MusicCrossfadeInstantFadeSeconds;
    BeginKingdomCrossfade(KingdomID, InstantDuration, InstantDuration);
}

void UVMusicCrossfadeManager::FadeToSilence(float FadeOutSecs)
{
    if (!IsValid(CachedAudioManager))
    {
        return;
    }

    // FadeToSilence is a crossfade with no destination kingdom. We set
    // PendingKingdomID to NAME_None so OnFadeOutTimerFired() knows not to
    // start any new music after the fade completes.
    PendingKingdomID    = NAME_None;
    StoredFadeInSeconds = 0.0f;

    // Fade all 4 layers out. If FadeOutSecs is 0.0, FadeOutLayer clamps to
    // a near-zero duration; there is no "instant stop" path in UAudioComponent.
    const float SafeFadeOut = FMath::Max(FadeOutSecs, 0.05f);

    CachedAudioManager->FadeOutLayer(EVMusicLayerIndex::Layer1_Ambient,    SafeFadeOut);
    CachedAudioManager->FadeOutLayer(EVMusicLayerIndex::Layer2_Melody,     SafeFadeOut);
    CachedAudioManager->FadeOutLayer(EVMusicLayerIndex::Layer3_Percussion, SafeFadeOut);
    CachedAudioManager->FadeOutLayer(EVMusicLayerIndex::Layer4_Orchestral, SafeFadeOut);

    CurrentState = EVCrossfadeState::FadingOut;

    // Timer fires after SafeFadeOut — at that point OnFadeOutTimerFired sets
    // state back to Idle. No new music plays because PendingKingdomID is NAME_None.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(FadeOutTimerHandle);
        World->GetTimerManager().SetTimer(
            FadeOutTimerHandle,
            this,
            &UVMusicCrossfadeManager::OnFadeOutTimerFired,
            SafeFadeOut,
            /* bLoop = */ false);
    }

    UE_LOG(LogTemp, Log,
           TEXT("VMusicCrossfadeManager: FadeToSilence started over %.2fs."), SafeFadeOut);
}

void UVMusicCrossfadeManager::AbortCrossfade()
{
    if (CurrentState == EVCrossfadeState::Idle)
    {
        // Nothing in progress; no-op.
        return;
    }

    // Stop the pending timer immediately.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(FadeOutTimerHandle);
    }

    // Snap all layers back to full volume. This avoids a permanently-silent
    // layer when AbortCrossfade is called mid-fade (e.g. loading screen cancelled).
    if (IsValid(CachedAudioManager))
    {
        // Fade in quickly (0.15s) rather than instant to avoid a volume pop.
        const float SnapSecs = ValdruunConstants::MusicCrossfadeInstantFadeSeconds;
        CachedAudioManager->FadeInLayer(EVMusicLayerIndex::Layer1_Ambient, SnapSecs);
        // Layers 2–4 are combat-gated — do not automatically restore them here.
        // VAudioManager's combat notify functions will re-activate them when needed.
    }

    CurrentState     = EVCrossfadeState::Idle;
    PendingKingdomID = NAME_None;

    UE_LOG(LogTemp, Log,
           TEXT("VMusicCrossfadeManager: AbortCrossfade called. Layers snapped to idle."));
}


// =============================================================================
// INTERNAL PIPELINE
// =============================================================================

void UVMusicCrossfadeManager::StartFadeOut(float FadeOutSecs, float FadeInSecs)
{
    // Store the fade-in duration now so OnFadeOutTimerFired() can use it
    // later — by the time the timer fires the call stack is gone.
    StoredFadeInSeconds = FadeInSecs;
    CurrentState        = EVCrossfadeState::FadingOut;

    // Fade all 4 active layers out simultaneously. Layers that are already
    // at volume 0 (e.g. Layer2–4 outside combat) will no-op gracefully
    // inside UAudioComponent::FadeOut.
    const float SafeFadeOut = FMath::Max(FadeOutSecs, 0.05f);

    CachedAudioManager->FadeOutLayer(EVMusicLayerIndex::Layer1_Ambient,    SafeFadeOut);
    CachedAudioManager->FadeOutLayer(EVMusicLayerIndex::Layer2_Melody,     SafeFadeOut);
    CachedAudioManager->FadeOutLayer(EVMusicLayerIndex::Layer3_Percussion, SafeFadeOut);
    CachedAudioManager->FadeOutLayer(EVMusicLayerIndex::Layer4_Orchestral, SafeFadeOut);

    // Set the timer. When it fires we know the fade-out is complete and we
    // can safely switch kingdom assets without producing a click.
    if (UWorld* World = GetWorld())
    {
        // Clear any previous timer first (AbortCrossfade may not have been called
        // if a prior crossfade was still in FadingOut state — though that branch
        // is handled by the "already in FadingOut" guard in BeginKingdomCrossfade).
        World->GetTimerManager().ClearTimer(FadeOutTimerHandle);

        World->GetTimerManager().SetTimer(
            FadeOutTimerHandle,
            this,
            &UVMusicCrossfadeManager::OnFadeOutTimerFired,
            SafeFadeOut,
            /* bLoop = */ false);
    }
    else
    {
        // Fallback: no world available (rare edge case in testing or very early init).
        // Call the handler directly so the state machine doesn't get stuck.
        UE_LOG(LogTemp, Warning,
               TEXT("VMusicCrossfadeManager::StartFadeOut: No World found. ")
               TEXT("Calling OnFadeOutTimerFired immediately without waiting."));
        OnFadeOutTimerFired();
    }

    UE_LOG(LogTemp, Log,
           TEXT("VMusicCrossfadeManager: Fade-out started. Pending kingdom '%s'. FadeOut=%.2fs FadeIn=%.2fs."),
           *PendingKingdomID.ToString(), SafeFadeOut, FadeInSecs);
}

void UVMusicCrossfadeManager::OnFadeOutTimerFired()
{
    // Guard: if AbortCrossfade() already set us back to Idle, bail out.
    // This can happen if the timer fires and abort was called on the same frame.
    if (CurrentState != EVCrossfadeState::FadingOut)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VMusicCrossfadeManager::OnFadeOutTimerFired: State is not FadingOut. Ignored."));
        return;
    }

    // If PendingKingdomID is NAME_None (FadeToSilence path), just reset to Idle.
    // No new music is started — the player wanted silence.
    if (PendingKingdomID == NAME_None)
    {
        CurrentState = EVCrossfadeState::Idle;
        UE_LOG(LogTemp, Log,
               TEXT("VMusicCrossfadeManager: FadeToSilence complete. Music is now silent."));
        return;
    }

    CurrentState = EVCrossfadeState::FadingIn;

    // Switch the sound assets on the audio components. VAudioManager::SetCurrentKingdom
    // reconfigures all layers to the new kingdom's SoundBase assets. Because all layers
    // are already at volume 0 from the fade-out, ConfigureLayerComponent's Stop() call
    // is inaudible — this is the whole point of the timer sequencing.
    if (IsValid(CachedAudioManager))
    {
        CachedAudioManager->SetCurrentKingdom(PendingKingdomID);

        // Fade in only Layer 1 (ambient). Layers 2–4 are combat-gated and will
        // be brought in by VAudioManager's combat notify functions when needed.
        CachedAudioManager->FadeInLayer(EVMusicLayerIndex::Layer1_Ambient, StoredFadeInSeconds);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VMusicCrossfadeManager::OnFadeOutTimerFired: VAudioManager became invalid. ")
               TEXT("Kingdom switch skipped."));
    }

    // Crossfade complete. State returns to Idle.
    const FName CompletedKingdom = PendingKingdomID;
    CurrentState     = EVCrossfadeState::Idle;
    PendingKingdomID = NAME_None;

    // Notify Blueprint (e.g. to update kingdom UI indicators).
    OnCrossfadeComplete(CompletedKingdom);

    UE_LOG(LogTemp, Log,
           TEXT("VMusicCrossfadeManager: Crossfade complete. Now playing kingdom '%s'."),
           *CompletedKingdom.ToString());
}
