#include "VAudioManager.h"

// Audio components and utilities
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundClass.h"

// Subsystem we bind to at init
#include "World/VLeyLineSubsystem.h"

// Constants  -  all magic numbers come from here
#include "VGameConstants.h"

// Logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogAudioManager, Log, All);

// Number of music layer components to create  -  one per EVMusicLayerIndex value.
// Matches the count of entries in EVMusicLayerIndex (4 layers).
static constexpr int32 MusicLayerCount = 4;


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVAudioManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Register all pre-loaded regional music data assets from the editor-assigned array.
    for (UVRegionalMusicData* Data : AllRegionalMusicData)
    {
        RegisterRegionalMusicData(Data);
    }

    // Create the 4 persistent music layer audio components.
    // We create them as persistent (not attached to any actor) since music plays
    // globally and should not follow any character's position in 3D space.
    MusicLayerComponents.SetNum(MusicLayerCount);
    for (int32 i = 0; i < MusicLayerCount; ++i)
    {
        // CreateSound2D creates a non-spatial, non-positional audio component.
        // Passing nullptr for the sound asset now  -  ConfigureLayerComponent() sets it later.
        UAudioComponent* Comp = UGameplayStatics::CreateSound2D(this, nullptr,
            /* VolumeMultiplier */ 1.0f,
            /* PitchMultiplier */  1.0f,
            /* StartTime */        0.0f,
            /* ConcurrencySettings */ nullptr,
            /* bPersistAcrossLevelTransitions */ true,
            /* bAutoDestroy */ false);

        if (Comp)
        {
            Comp->bAutoActivate = false; // Start silent  -  we activate on demand.
            MusicLayerComponents[i] = Comp;
        }
        else
        {
            UE_LOG(LogAudioManager, Error,
                TEXT("VAudioManager: Failed to create music layer component [%d]."), i);
        }
    }

    // Create the Archon override component (separate from the 4 layers).
    ArchonOverrideComponent = UGameplayStatics::CreateSound2D(this, nullptr,
        1.0f, 1.0f, 0.0f, nullptr,
        /* bPersistAcrossLevelTransitions */ true,
        /* bAutoDestroy */ false);

    // Create the Resonance Disc hum component (plays at The Hush state).
    ResonanceDiscHumComponent = UGameplayStatics::CreateSound2D(this, nullptr,
        1.0f, 1.0f, 0.0f, nullptr,
        /* bPersistAcrossLevelTransitions */ true,
        /* bAutoDestroy */ false);
    if (ResonanceDiscHumComponent)
    {
        ResonanceDiscHumComponent->bAutoActivate = false;
    }

    // Bind to VLeyLineSubsystem to receive zone corruption updates.
    // This is the one delegate we can bind at Initialize() because VLeyLineSubsystem
    // is also a UGameInstanceSubsystem and is guaranteed to be live at this point.
    UVLeyLineSubsystem* LeyLine = GetGameInstance()->GetSubsystem<UVLeyLineSubsystem>();
    if (LeyLine)
    {
        LeyLine->OnNullriftLevelChanged.AddDynamic(this, &UVAudioManager::HandleNullriftLevelChanged);
    }
    else
    {
        UE_LOG(LogAudioManager, Error,
            TEXT("VAudioManager: VLeyLineSubsystem not found. Nullrift audio filter will not work."));
    }

    UE_LOG(LogAudioManager, Log,
        TEXT("VAudioManager initialized. %d regional music assets registered."),
        RegionalMusicRegistry.Num());
}

void UVAudioManager::Deinitialize()
{
    // Unbind from VLeyLineSubsystem to prevent callbacks after we're gone.
    if (UGameInstance* GI = GetGameInstance())
    {
        UVLeyLineSubsystem* LeyLine = GI->GetSubsystem<UVLeyLineSubsystem>();
        if (LeyLine)
        {
            LeyLine->OnNullriftLevelChanged.RemoveDynamic(this, &UVAudioManager::HandleNullriftLevelChanged);
        }
    }

    // Stop all music immediately  -  no fade needed on shutdown.
    StopAllMusicImmediate();

    Super::Deinitialize();
}


// ─────────────────────────────────────────────────────────────────────────────
// REGIONAL MUSIC DATA REGISTRY
// ─────────────────────────────────────────────────────────────────────────────

void UVAudioManager::RegisterRegionalMusicData(UVRegionalMusicData* MusicData)
{
    if (!MusicData || MusicData->KingdomID == NAME_None)
    {
        return;
    }

    if (RegionalMusicRegistry.Contains(MusicData->KingdomID))
    {
        UE_LOG(LogAudioManager, Warning,
            TEXT("VAudioManager: Duplicate KingdomID '%s' registered. Overwriting."),
            *MusicData->KingdomID.ToString());
    }

    RegionalMusicRegistry.Add(MusicData->KingdomID, MusicData);
}


// ─────────────────────────────────────────────────────────────────────────────
// KINGDOM / REGION CONTROL
// ─────────────────────────────────────────────────────────────────────────────

void UVAudioManager::SetCurrentKingdom(FName KingdomID)
{
    // No-op if we're already in this kingdom.
    if (CurrentRegionalMusic && CurrentRegionalMusic->KingdomID == KingdomID)
    {
        return;
    }

    // Look up the new kingdom's music data.
    TObjectPtr<UVRegionalMusicData>* Found = RegionalMusicRegistry.Find(KingdomID);
    if (!Found || !(*Found))
    {
        UE_LOG(LogAudioManager, Warning,
            TEXT("VAudioManager::SetCurrentKingdom: KingdomID '%s' not registered. Music will not change."),
            *KingdomID.ToString());
        return;
    }

    UVRegionalMusicData* NewMusic = *Found;

    // Validate that the data asset has exactly 4 layers (one per EVMusicLayerIndex).
#if !UE_BUILD_SHIPPING
    if (NewMusic->Layers.Num() != MusicLayerCount)
    {
        UE_LOG(LogAudioManager, Error,
            TEXT("VAudioManager: Regional music '%s' has %d layers (expected %d). Check the data asset."),
            *KingdomID.ToString(), NewMusic->Layers.Num(), MusicLayerCount);
    }
#endif

    UE_LOG(LogAudioManager, Log,
        TEXT("VAudioManager: Transitioning music to kingdom '%s'."),
        *KingdomID.ToString());

    // Fade out all currently-playing layers before switching sound assets.
    // Use default fade durations from the current data (or 1.0s fallback).
    for (int32 i = 0; i < MusicLayerCount; ++i)
    {
        if (MusicLayerComponents.IsValidIndex(i) && MusicLayerComponents[i])
        {
            MusicLayerComponents[i]->FadeOut(1.0f, 0.0f);
        }
    }

    // Update the current music pointer.
    CurrentRegionalMusic = NewMusic;

    // Reset combat layer state  -  new region means fresh combat slate.
    bFirstBreakFiredThisCombat = false;
    bLayer4Active = false;

    // Configure and start Layer 1 (ambient rhythm  -  always active).
    // Layers 2–4 will start when the next combat event fires.
    if (NewMusic->Layers.IsValidIndex(LayerEnumToIndex(EVMusicLayerIndex::Layer1_Ambient)))
    {
        const FVMusicLayerData& L1Data = NewMusic->Layers[LayerEnumToIndex(EVMusicLayerIndex::Layer1_Ambient)];
        UAudioComponent* L1Comp = MusicLayerComponents[LayerEnumToIndex(EVMusicLayerIndex::Layer1_Ambient)];

        if (L1Comp && ConfigureLayerComponent(L1Comp, L1Data))
        {
            // Small delay before fade-in gives the previous layers time to fade out.
            L1Comp->FadeIn(1.0f, 1.0f, 0.0f);
        }
    }

    // Update the Resonance Disc hum asset for the new kingdom (may be null).
    if (ResonanceDiscHumComponent)
    {
        ResonanceDiscHumComponent->Stop();
        if (NewMusic->ResonanceDiscHumAsset)
        {
            ResonanceDiscHumComponent->SetSound(NewMusic->ResonanceDiscHumAsset);
        }
    }
}

FName UVAudioManager::GetCurrentKingdomID() const
{
    return CurrentRegionalMusic ? CurrentRegionalMusic->KingdomID : NAME_None;
}

void UVAudioManager::StartArchonBattleMusic()
{
    if (bArchonMusicActive)
    {
        // Already playing  -  don't start a second time.
        return;
    }

    if (!CurrentRegionalMusic || !CurrentRegionalMusic->ArchonBattleOverride)
    {
        UE_LOG(LogAudioManager, Warning,
            TEXT("VAudioManager::StartArchonBattleMusic: No ArchonBattleOverride on current regional music '%s'."),
            CurrentRegionalMusic ? *CurrentRegionalMusic->KingdomID.ToString() : TEXT("<none>"));
        return;
    }

    // Fade the adaptive layers down to make room for the boss theme.
    for (int32 i = 0; i < MusicLayerCount; ++i)
    {
        if (MusicLayerComponents.IsValidIndex(i) && MusicLayerComponents[i])
        {
            MusicLayerComponents[i]->FadeOut(1.0f, 0.0f);
        }
    }

    // Start the Archon override track.
    if (ArchonOverrideComponent)
    {
        ArchonOverrideComponent->SetSound(CurrentRegionalMusic->ArchonBattleOverride);
        ArchonOverrideComponent->FadeIn(1.0f, 1.0f, 0.0f);
    }

    bArchonMusicActive = true;

    UE_LOG(LogAudioManager, Log,
        TEXT("VAudioManager: Archon battle music started for kingdom '%s'."),
        *CurrentRegionalMusic->KingdomID.ToString());
}

void UVAudioManager::ResumeAdaptiveMusic()
{
    if (!bArchonMusicActive)
    {
        // Not in a boss fight  -  nothing to resume.
        return;
    }

    // Fade the override track out.
    if (ArchonOverrideComponent)
    {
        ArchonOverrideComponent->FadeOut(1.0f, 0.0f);
    }

    bArchonMusicActive = false;

    // Restart Layer 1 (ambient). Other layers stay silent until next combat event.
    if (CurrentRegionalMusic &&
        CurrentRegionalMusic->Layers.IsValidIndex(LayerEnumToIndex(EVMusicLayerIndex::Layer1_Ambient)))
    {
        const FVMusicLayerData& L1Data =
            CurrentRegionalMusic->Layers[LayerEnumToIndex(EVMusicLayerIndex::Layer1_Ambient)];
        UAudioComponent* L1Comp = MusicLayerComponents[LayerEnumToIndex(EVMusicLayerIndex::Layer1_Ambient)];

        if (L1Comp && ConfigureLayerComponent(L1Comp, L1Data))
        {
            L1Comp->FadeIn(1.0f, 1.0f, 0.0f);
        }
    }

    UE_LOG(LogAudioManager, Log, TEXT("VAudioManager: Adaptive music resumed after Archon fight."));
}


// ─────────────────────────────────────────────────────────────────────────────
// COMBAT NOTIFICATION ENTRY POINTS
// ─────────────────────────────────────────────────────────────────────────────

void UVAudioManager::NotifyCombatStarted()
{
    // Reset the first-break tracker so Layer 3 will fire on the next Break.
    bFirstBreakFiredThisCombat = false;

    // Fade in Layer 2 (melody) over MusicLayer2FadeInSeconds (0.8s).
    FadeInLayer(EVMusicLayerIndex::Layer2_Melody, ValdruunConstants::MusicLayer2FadeInSeconds);

    UE_LOG(LogAudioManager, Log, TEXT("VAudioManager: Combat started  -  Layer 2 fading in."));
}

void UVAudioManager::NotifyFirstBreakOccurred()
{
    // Only trigger once per combat encounter.
    if (bFirstBreakFiredThisCombat)
    {
        return;
    }

    bFirstBreakFiredThisCombat = true;

    // Fade in Layer 3 (percussion) over MusicLayer3FadeInSeconds (0.4s).
    FadeInLayer(EVMusicLayerIndex::Layer3_Percussion, ValdruunConstants::MusicLayer3FadeInSeconds);

    UE_LOG(LogAudioManager, Log, TEXT("VAudioManager: First Break  -  Layer 3 fading in."));
}

void UVAudioManager::NotifyBurstPhaseStarted()
{
    if (bLayer4Active)
    {
        // Already active  -  guard against double triggers.
        return;
    }

    bLayer4Active = true;

    // Layer 4 activates instantly (0.0s fade in) per GDD § 21.
    FadeInLayer(EVMusicLayerIndex::Layer4_Orchestral, 0.0f);

    UE_LOG(LogAudioManager, Log, TEXT("VAudioManager: Burst Phase started  -  Layer 4 instant activate."));
}

void UVAudioManager::NotifyBurstPhaseEnded()
{
    if (!bLayer4Active)
    {
        return;
    }

    bLayer4Active = false;

    // Layer 4 fades out over MusicLayer4FadeOutSeconds (1.2s) per GDD § 21.
    FadeOutLayer(EVMusicLayerIndex::Layer4_Orchestral, ValdruunConstants::MusicLayer4FadeOutSeconds);

    UE_LOG(LogAudioManager, Log, TEXT("VAudioManager: Burst Phase ended  -  Layer 4 fading out (1.2s)."));
}

void UVAudioManager::NotifyCombatEnded()
{
    // Fade out Layers 2, 3, and 4. Layer 1 (ambient) keeps playing uninterrupted.
    FadeOutLayer(EVMusicLayerIndex::Layer2_Melody,     1.0f);
    FadeOutLayer(EVMusicLayerIndex::Layer3_Percussion, 1.0f);
    FadeOutLayer(EVMusicLayerIndex::Layer4_Orchestral, ValdruunConstants::MusicLayer4FadeOutSeconds);

    bFirstBreakFiredThisCombat = false;
    bLayer4Active = false;

    UE_LOG(LogAudioManager, Log, TEXT("VAudioManager: Combat ended  -  Layers 2/3/4 fading out."));
}

void UVAudioManager::NotifyEnemyKilled()
{
    // Reserved for future enemy-kill audio sting.
    // No-op until sting assets are authored (Phase 59).
}

void UVAudioManager::NotifyEnemyStaggered()
{
    // Reserved for future Stagger audio sting.
    // No-op until sting assets are authored (Phase 59).
}


// ─────────────────────────────────────────────────────────────────────────────
// NULLRIFT AUDIO FILTER
// ─────────────────────────────────────────────────────────────────────────────

float UVAudioManager::GetCurrentNullriftFilterLevel() const
{
    return CurrentNullriftFilterLevel;
}


// ─────────────────────────────────────────────────────────────────────────────
// LAYER CONTROL (public)
// ─────────────────────────────────────────────────────────────────────────────

void UVAudioManager::FadeInLayer(EVMusicLayerIndex LayerIndex, float FadeSeconds)
{
    // No-op if no regional music is loaded (level may not have set a kingdom yet).
    if (!CurrentRegionalMusic)
    {
        return;
    }

    const int32 Index = LayerEnumToIndex(LayerIndex);
    if (!MusicLayerComponents.IsValidIndex(Index) || !MusicLayerComponents[Index])
    {
        UE_LOG(LogAudioManager, Error,
            TEXT("VAudioManager::FadeInLayer: Layer component [%d] is null."), Index);
        return;
    }

    UAudioComponent* Comp = MusicLayerComponents[Index];

    // Set the sound asset from the current regional music data if not already loaded.
    if (CurrentRegionalMusic->Layers.IsValidIndex(Index))
    {
        const FVMusicLayerData& LayerData = CurrentRegionalMusic->Layers[Index];
        ConfigureLayerComponent(Comp, LayerData);
    }

    // FadeIn args: FadeInDuration, FadeVolumeLevel, StartTime.
    // FadeSeconds = 0.0 → instant activate.
    Comp->FadeIn(FadeSeconds, 1.0f, 0.0f);
}

void UVAudioManager::FadeOutLayer(EVMusicLayerIndex LayerIndex, float FadeSeconds)
{
    const int32 Index = LayerEnumToIndex(LayerIndex);
    if (!MusicLayerComponents.IsValidIndex(Index) || !MusicLayerComponents[Index])
    {
        return;
    }

    UAudioComponent* Comp = MusicLayerComponents[Index];
    if (!Comp->IsPlaying())
    {
        return; // Already silent  -  nothing to fade.
    }

    // FadeOut args: FadeOutDuration, FadeVolumeLevel (0.0 = silence).
    Comp->FadeOut(FadeSeconds, 0.0f);
}

void UVAudioManager::StopAllMusicImmediate()
{
    for (TObjectPtr<UAudioComponent>& Comp : MusicLayerComponents)
    {
        if (Comp)
        {
            Comp->Stop();
        }
    }

    if (ArchonOverrideComponent)
    {
        ArchonOverrideComponent->Stop();
    }

    if (ResonanceDiscHumComponent)
    {
        ResonanceDiscHumComponent->Stop();
    }

    bLayer4Active = false;
    bArchonMusicActive = false;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVAudioManager::HandleNullriftLevelChanged(FName ZoneID, float NewLevel, EVNullriftStage NewStage)
{
    // Only update the filter if this is the player's current zone.
    // We track CurrentPlayerZoneID via SetCurrentPlayerZone() called by level actors.
    // If CurrentPlayerZoneID is not set yet, we update regardless.
    if (CurrentPlayerZoneID != NAME_None && ZoneID != CurrentPlayerZoneID)
    {
        return;
    }

    // Update the bass frequency filter to reflect the new corruption level.
    ApplyNullriftBassFilter(NewLevel);

    // Start or stop the Resonance Disc hum at The Hush threshold (Stage 4 = 1.0).
    const bool bIsHushState = (NewStage == EVNullriftStage::Stage4);

    if (bIsHushState && ResonanceDiscHumComponent && !ResonanceDiscHumComponent->IsPlaying())
    {
        // Only start the hum if we have an asset for this kingdom.
        if (CurrentRegionalMusic && CurrentRegionalMusic->ResonanceDiscHumAsset)
        {
            ResonanceDiscHumComponent->SetSound(CurrentRegionalMusic->ResonanceDiscHumAsset);
            ResonanceDiscHumComponent->FadeIn(1.0f, 1.0f, 0.0f);

            UE_LOG(LogAudioManager, Log,
                TEXT("VAudioManager: Zone '%s' entered The Hush  -  Resonance Disc hum started."),
                *ZoneID.ToString());
        }
    }
    else if (!bIsHushState && ResonanceDiscHumComponent && ResonanceDiscHumComponent->IsPlaying())
    {
        ResonanceDiscHumComponent->FadeOut(2.0f, 0.0f);

        UE_LOG(LogAudioManager, Log,
            TEXT("VAudioManager: Zone '%s' left The Hush  -  Resonance Disc hum fading out."),
            *ZoneID.ToString());
    }
}

void UVAudioManager::ApplyNullriftBassFilter(float NullriftLevel)
{
    // Cache the new level to expose via GetCurrentNullriftFilterLevel().
    CurrentNullriftFilterLevel = NullriftLevel;

    // No Sound Mix or Sound Class assigned in the editor  -  cannot apply filter.
    if (!NullriftSoundMix || !NullriftBassSoundClass)
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // Calculate the volume multiplier for the bass Sound Class.
    // Below the onset threshold (0.25), volume is full (1.0).
    // Above it, we linearly interpolate down to NullriftAudioBassMinVolume (0.05).
    float VolumeMultiplier = 1.0f;

    if (NullriftLevel >= ValdruunConstants::NullriftAudioFilterOnsetLevel)
    {
        // Remap NullriftLevel from [OnsetLevel, 1.0] → [1.0, BassMinVolume].
        const float T = (NullriftLevel - ValdruunConstants::NullriftAudioFilterOnsetLevel)
                      / (1.0f - ValdruunConstants::NullriftAudioFilterOnsetLevel);

        VolumeMultiplier = FMath::Lerp(1.0f,
            ValdruunConstants::NullriftAudioBassMinVolume,
            FMath::Clamp(T, 0.0f, 1.0f));
    }

    // Apply the override via UGameplayStatics.
    // Parameters: World, SoundMix, SoundClass, VolumeMultiplier, PitchMultiplier, FadeInTime, bApplyToChildren
    UGameplayStatics::SetSoundMixClassOverride(World, NullriftSoundMix, NullriftBassSoundClass,
        VolumeMultiplier,
        /* PitchMultiplier */ 1.0f,
        /* FadeInTime */ 0.5f,
        /* bApplyToChildren */ true);
}

bool UVAudioManager::ConfigureLayerComponent(UAudioComponent* LayerComponent,
                                              const FVMusicLayerData& LayerData)
{
    if (!LayerComponent)
    {
        UE_LOG(LogAudioManager, Error,
            TEXT("VAudioManager::ConfigureLayerComponent: LayerComponent is null."));
        return false;
    }

    if (!LayerData.SoundAsset)
    {
        UE_LOG(LogAudioManager, Warning,
            TEXT("VAudioManager::ConfigureLayerComponent: SoundAsset is null for layer [%d]. Layer will be silent."),
            static_cast<int32>(LayerData.LayerIndex));
        return false;
    }

    // Stop current playback cleanly before swapping the sound.
    if (LayerComponent->IsPlaying())
    {
        LayerComponent->Stop();
    }

    LayerComponent->SetSound(LayerData.SoundAsset);
    return true;
}

int32 UVAudioManager::LayerEnumToIndex(EVMusicLayerIndex LayerIndex)
{
    // EVMusicLayerIndex is a uint8 enum starting at 0  -  cast is safe.
    return static_cast<int32>(LayerIndex);
}


// ─────────────────────────────────────────────────────────────────────────────
// VOICE LINE REGISTRY
// ─────────────────────────────────────────────────────────────────────────────

USoundBase* UVAudioManager::GetVoiceLineAsset(FName VoiceLineID) const
{
    if (VoiceLineID == NAME_None)
    {
        return nullptr;
    }

    // TMap::Find returns a pointer into the map — safe to dereference if non-null.
    // We return the raw USoundBase* rather than TObjectPtr<> so Blueprint can consume it directly.
    const TObjectPtr<USoundBase>* Found = VoiceLineRegistry.Find(VoiceLineID);
    if (!Found || !(*Found))
    {
        // Log at Warning so designers know to register the asset.
        // In production builds this will fire for any unrecorded VO line  -  treat as
        // "audio not yet delivered" and fall back to subtitles-only display.
        UE_LOG(LogAudioManager, Warning,
            TEXT("UVAudioManager::GetVoiceLineAsset  -  VoiceLineID '%s' is not in VoiceLineRegistry. "
                 "Open BP_VAudioManager → Audio|Voice → VoiceLineRegistry and add the asset."),
            *VoiceLineID.ToString());
        return nullptr;
    }

    return Found->Get();
}
