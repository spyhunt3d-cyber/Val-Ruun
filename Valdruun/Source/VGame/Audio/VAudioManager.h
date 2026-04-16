#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VMusicLayer.h"
#include "World/VLeyLineSubsystem.h"
#include "VAudioManager.generated.h"

// Forward declarations — full headers in the .cpp.
class UAudioComponent;
class USoundMix;
class USoundClass;


/**
 * UVAudioManager
 *
 * A UGameInstanceSubsystem that owns and drives all adaptive music playback
 * and the Nullrift audio filter in Valdruun. Lives for the entire game session.
 *
 * ADAPTIVE MUSIC SYSTEM (GDD § 21)
 * ──────────────────────────────────
 * Each location plays 4 simultaneous music layers stacked on top of each other:
 *
 *   Layer 1 — Ambient rhythm:  always active, establishes the regional mood.
 *   Layer 2 — Melody:          fades IN  0.8s when combat starts.
 *   Layer 3 — Percussion:      fades IN  0.4s on the first shield Break.
 *   Layer 4 — Full orchestral: activates instantly on Burst Phase start,
 *                              fades OUT 1.2s when Burst Phase ends.
 *
 * When the player enters a new kingdom, SetCurrentKingdom() crossfades all
 * active layers to the new region's music data. Combat layers (2–4) are
 * always faded out before the region swap to avoid mid-battle interruption.
 *
 * NULLRIFT AUDIO FILTER
 * ──────────────────────
 * Corrupted zones progressively lose bass frequencies (GDD § 21):
 *   NullriftLevel 0.0 → full audio, no filter.
 *   NullriftLevel 0.25+ → bass Sound Class volume starts to fall.
 *   NullriftLevel 1.0 → near silence; only Resonance Disc hum plays.
 *
 * In UE5, this is implemented via Sound Mix overrides on the NullriftBassSoundClass.
 * The VAudioManager holds references to the USoundMix and USoundClass assets
 * (assigned in the editor). It calls UGameplayStatics::SetSoundMixClassOverride
 * whenever the Nullrift level changes in the player's current zone.
 *
 * COMBAT EVENT HOOKUP
 * ────────────────────
 * Because VBurstSystem lives on individual characters (not a singleton), the
 * battle manager calls these notification functions at the correct moments:
 *   NotifyCombatStarted()        → activates Layer 2
 *   NotifyFirstBreakOccurred()   → activates Layer 3 (only fires once per fight)
 *   NotifyBurstPhaseStarted()    → activates Layer 4 (instant)
 *   NotifyBurstPhaseEnded()      → fades Layer 4 out over 1.2s
 *   NotifyCombatEnded()          → fades Layers 2, 3, 4 back out
 *   NotifyEnemyKilled()          → reserved for future one-shot stings
 *   NotifyEnemyStaggered()       → reserved for future one-shot stings
 *
 * VLeyLineSubsystem::OnNullriftLevelChanged is bound at Initialize() — that
 * delegate is accessible immediately since it is also a subsystem.
 *
 * GDD reference: § 21 — Sound & Music
 */
UCLASS()
class VGAME_API UVAudioManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Creates the 4 music-layer AudioComponents, binds to VLeyLineSubsystem's
     * OnNullriftLevelChanged delegate, and registers all provided regional music
     * data assets into the lookup registry.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Fades out all active audio components and unbinds from all delegates.
     * Called automatically when the game exits or the game instance is destroyed.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // REGIONAL MUSIC DATA REGISTRY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All regional music data assets for the game.
     * Set this array in the editor (on a Blueprint subclass of this subsystem
     * or on a dedicated Audio Manager actor).
     * Each entry must have a unique KingdomID. Registered at Initialize().
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Music")
    TArray<TObjectPtr<UVRegionalMusicData>> AllRegionalMusicData;

    // ─────────────────────────────────────────────────────────────────────
    // VOICE LINE REGISTRY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Maps FName VoiceLineIDs → audio assets for ambient, boss, and banter lines.
     *
     * ALL FName-based VO systems (VBossDialogueComponent::OnBossDialogueLine,
     * VBanterManager::OnBanterLineReady, VAmbientDialogueBankComponent) broadcast
     * a VoiceLineID. Blueprint receives that ID and calls GetVoiceLineAsset() to
     * resolve it to a USoundBase before playing.
     *
     * HOW TO POPULATE (in UE5 editor):
     *   1. Open the Blueprint subclass of VAudioManager (e.g. BP_VAudioManager).
     *   2. Find "Voice Line Registry" under "Audio|Voice".
     *   3. Add a row for each VoiceLineID defined in valdruun_dialogue_scripts.md.
     *      Key = the FName used in the DataAsset (e.g. VA_Voryn_Opening_01).
     *      Value = the imported WAV/Ogg SoundWave asset from Content/Audio/VO/.
     *
     * NOTE: Full dialogue tree lines (FVDialogueNode::VoiceAsset) use a direct
     * TObjectPtr<USoundBase> reference set on the node itself — they do NOT need
     * to be in this registry. This registry is ONLY for the ambient/boss/banter
     * systems that identify lines by FName rather than asset reference.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Voice")
    TMap<FName, TObjectPtr<USoundBase>> VoiceLineRegistry;

    /**
     * Resolve a VoiceLineID to its audio asset.
     *
     * Blueprint VO routing pattern:
     *   1. Bind to OnBossDialogueLine / OnBanterLineReady.
     *   2. In the handler, call GetVoiceLineAsset(VoiceLineID).
     *   3. If non-null, play it via PlaySound2D or PlaySoundAtLocation.
     *   4. Hold the subtitle for BossDialogueSubtitleHoldSeconds (see VGameConstants).
     *
     * Returns null if the ID is not in the registry — treat as "VO not yet recorded"
     * and show subtitles only. Logs a warning to remind designers to register assets.
     *
     * @param VoiceLineID  The FName broadcast by VBossDialogueComponent,
     *                      VBanterManager, or VAmbientDialogueBankComponent.
     */
    UFUNCTION(BlueprintPure, Category = "Audio|Voice")
    USoundBase* GetVoiceLineAsset(FName VoiceLineID) const;

    /**
     * Register a regional music data asset at runtime.
     * Called automatically for all entries in AllRegionalMusicData at Initialize().
     * No-op if the asset is null or has KingdomID = NAME_None.
     *
     * @param MusicData  The regional music asset to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void RegisterRegionalMusicData(UVRegionalMusicData* MusicData);


    // ─────────────────────────────────────────────────────────────────────
    // KINGDOM / REGION CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Transition to a new region's music.
     * Fades out all currently-playing layers, then starts Layer 1 of the new
     * region. Layers 2–4 remain silent until the next combat event.
     * No-op if KingdomID is already the current kingdom.
     * Logs a warning if the KingdomID is not registered.
     *
     * Call this when the player enters a new kingdom zone (level streaming,
     * waystone arrival, or overworld kingdom boundary crossing).
     *
     * @param KingdomID  Must match a KingdomID in a registered UVRegionalMusicData.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void SetCurrentKingdom(FName KingdomID);

    /**
     * Returns the KingdomID of the region whose music is currently playing.
     * NAME_None if no music is active (e.g. opening cinematic not yet complete).
     */
    UFUNCTION(BlueprintPure, Category = "Audio|Music")
    FName GetCurrentKingdomID() const;

    /**
     * Activate the Archon boss music override, replacing all 4 adaptive layers
     * with the UVRegionalMusicData::ArchonBattleOverride track for the current kingdom.
     * No-op if ArchonBattleOverride is null on the current region's data asset.
     * Call ResumeAdaptiveMusic() when the boss fight ends to restore the layers.
     *
     * GDD: "Archon fights: fully unique orchestral pieces."
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void StartArchonBattleMusic();

    /**
     * Restore the 4-layer adaptive system after a boss fight ends.
     * Fades out the Archon override track and crossfades Layer 1 back in.
     * Layers 2–4 remain silent until the next combat event.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void ResumeAdaptiveMusic();


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT NOTIFICATION ENTRY POINTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call when a new combat encounter begins.
     * Fades Layer 2 (melody) in over MusicLayer2FadeInSeconds (0.8s).
     * Records that Layer 3 has not yet been triggered (resets the first-break flag).
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void NotifyCombatStarted();

    /**
     * Call when the player has broken the first Null Shield layer in this battle.
     * Fades Layer 3 (percussion) in over MusicLayer3FadeInSeconds (0.4s).
     * Only the FIRST break per combat triggers this — subsequent breaks are silent.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void NotifyFirstBreakOccurred();

    /**
     * Call when any party member's Burst Phase begins.
     * Activates Layer 4 (full orchestral) instantly (0.0s fade in).
     * Safe to call multiple times — additional calls are no-ops while Layer 4 is active.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void NotifyBurstPhaseStarted();

    /**
     * Call when any party member's Burst Phase ends.
     * Fades Layer 4 out over MusicLayer4FadeOutSeconds (1.2s).
     * GDD § 21: "Music Layer 4 activates on entry, fades 1.2s on exit."
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void NotifyBurstPhaseEnded();

    /**
     * Call when combat ends (all enemies defeated or fled).
     * Fades Layers 2, 3, and 4 out over their default fade-out durations.
     * Layer 1 continues uninterrupted.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void NotifyCombatEnded();

    /**
     * Call when an enemy is killed.
     * Reserved for future enemy-kill audio stings (one-shot sounds layered on top).
     * Currently a no-op — leave calls in place so they are wired when stings are authored.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void NotifyEnemyKilled();

    /**
     * Call when an enemy is Staggered.
     * Reserved for a Stagger audio sting. Currently a no-op.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music")
    void NotifyEnemyStaggered();


    // ─────────────────────────────────────────────────────────────────────
    // NULLRIFT AUDIO FILTER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The Sound Mix asset used to override the bass Sound Class volume.
     * Must be set in the editor. Create a Sound Mix in Content/Audio/Mixes/
     * that references NullriftBassSoundClass with a volume override of 1.0 initially.
     * VAudioManager calls UGameplayStatics::SetSoundMixClassOverride() at runtime
     * to drive the volume down as NullriftLevel increases.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Nullrift")
    TObjectPtr<USoundMix> NullriftSoundMix = nullptr;

    /**
     * The Sound Class that groups all low-frequency bass audio channels.
     * Music Layer 1's bass frequency content, ambient rumbles, and footstep sub-bass
     * should all route through this Sound Class so the filter affects them uniformly.
     * VAudioManager reduces this class's volume multiplier as Nullrift rises.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio|Nullrift")
    TObjectPtr<USoundClass> NullriftBassSoundClass = nullptr;

    /**
     * Returns the current Nullrift audio filter level (0.0–1.0) for the player's zone.
     * Blueprint audio rigs may read this to drive additional filter parameters.
     * 0.0 = no filter applied. 1.0 = near silence (NullriftAudioBassMinVolume floor).
     */
    UFUNCTION(BlueprintPure, Category = "Audio|Nullrift")
    float GetCurrentNullriftFilterLevel() const;


    // ─────────────────────────────────────────────────────────────────────
    // LAYER CONTROL (for Blueprint overrides and debug)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Manually fade in a specific music layer.
     * Prefer the Notify* functions for gameplay use — this is for debug and cutscenes.
     *
     * @param LayerIndex      Which layer to fade in.
     * @param FadeSeconds     Duration of the fade (0.0 = instant).
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music|Debug")
    void FadeInLayer(EVMusicLayerIndex LayerIndex, float FadeSeconds);

    /**
     * Manually fade out a specific music layer.
     * Prefer the Notify* functions for gameplay use — this is for debug and cutscenes.
     *
     * @param LayerIndex      Which layer to fade out.
     * @param FadeSeconds     Duration of the fade (0.0 = instant stop).
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music|Debug")
    void FadeOutLayer(EVMusicLayerIndex LayerIndex, float FadeSeconds);

    /**
     * Stop all music immediately with no fade.
     * Use for cutscenes that require sudden silence.
     * Call SetCurrentKingdom() or ResumeAdaptiveMusic() to restart music afterward.
     */
    UFUNCTION(BlueprintCallable, Category = "Audio|Music|Debug")
    void StopAllMusicImmediate();


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The regional music data for the currently active kingdom.
     * Null when no kingdom music has been set yet.
     */
    UPROPERTY()
    TObjectPtr<UVRegionalMusicData> CurrentRegionalMusic = nullptr;

    /**
     * Music layer audio components — one per EVMusicLayerIndex.
     * All 4 are created at Initialize() and live until Deinitialize().
     * Indices match EVMusicLayerIndex values (cast to int32 for indexing).
     *
     * [0] = Layer1_Ambient
     * [1] = Layer2_Melody
     * [2] = Layer3_Percussion
     * [3] = Layer4_Orchestral
     */
    UPROPERTY()
    TArray<TObjectPtr<UAudioComponent>> MusicLayerComponents;

    /**
     * Audio component for the Archon boss override track.
     * Separate from MusicLayerComponents so it can crossfade independently.
     * Null when not in a boss fight.
     */
    UPROPERTY()
    TObjectPtr<UAudioComponent> ArchonOverrideComponent = nullptr;

    /**
     * Audio component for the Resonance Disc hum at Stage 4 corruption.
     * Created at Initialize() and kept resident. Play/Stop controlled by
     * HandleNullriftLevelChanged() when the player's zone hits/leaves Stage 4.
     */
    UPROPERTY()
    TObjectPtr<UAudioComponent> ResonanceDiscHumComponent = nullptr;

    /**
     * Registry of all regional music data assets, keyed by KingdomID.
     * Populated from AllRegionalMusicData at Initialize() and via RegisterRegionalMusicData().
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVRegionalMusicData>> RegionalMusicRegistry;

    /**
     * The ZoneID the player is currently in — used to track the correct
     * Nullrift level for the audio filter when OnNullriftLevelChanged fires.
     */
    FName CurrentPlayerZoneID = NAME_None;

    /**
     * The Nullrift filter level currently applied to the bass Sound Class (0.0–1.0).
     * Cached to avoid redundant Sound Mix calls when the level hasn't changed.
     */
    float CurrentNullriftFilterLevel = 0.0f;

    /**
     * Whether Layer 3 (percussion) has already fired in the current combat.
     * Reset to false by NotifyCombatStarted(). Only the FIRST break triggers Layer 3.
     */
    bool bFirstBreakFiredThisCombat = false;

    /**
     * Whether Layer 4 (orchestral) is currently active.
     * Guards against double-triggering when burst fires rapidly.
     */
    bool bLayer4Active = false;

    /**
     * Whether the Archon battle override is currently playing.
     * Guards against starting the override twice.
     */
    bool bArchonMusicActive = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VLeyLineSubsystem::OnNullriftLevelChanged.
     * Updates the bass Sound Class volume override when the player's current
     * zone changes Nullrift stage. Starts/stops the Resonance Disc hum at Stage 4.
     *
     * @param ZoneID    The zone whose corruption level changed.
     * @param NewLevel  New Nullrift level (0.0–1.0).
     * @param NewStage  New corruption stage enum.
     */
    UFUNCTION()
    void HandleNullriftLevelChanged(FName ZoneID, float NewLevel, EVNullriftStage NewStage);

    /**
     * Apply the Nullrift bass filter at the given level.
     * Calls UGameplayStatics::SetSoundMixClassOverride to set the bass Sound Class volume.
     * Volume formula: lerp from 1.0 (clean) to NullriftAudioBassMinVolume (max corruption),
     *                 but only for levels above NullriftAudioFilterOnsetLevel (0.25).
     * Caches the result in CurrentNullriftFilterLevel.
     *
     * @param NullriftLevel  Normalized corruption level (0.0–1.0).
     */
    void ApplyNullriftBassFilter(float NullriftLevel);

    /**
     * Set up the sound assets on a layer component from the given layer data.
     * Stops any currently-playing sound first. Does NOT start playback.
     * Returns false and logs a warning if the sound asset is null.
     *
     * @param LayerComponent  The audio component to configure.
     * @param LayerData       The data describing this layer's sound and fades.
     */
    bool ConfigureLayerComponent(UAudioComponent* LayerComponent,
                                 const FVMusicLayerData& LayerData);

    /**
     * Internal layer index conversion — maps EVMusicLayerIndex to an array index.
     * Layer1_Ambient=0, Layer2_Melody=1, Layer3_Percussion=2, Layer4_Orchestral=3.
     *
     * @param LayerIndex  The enum value to convert.
     * @return            Array index into MusicLayerComponents.
     */
    static int32 LayerEnumToIndex(EVMusicLayerIndex LayerIndex);
};
