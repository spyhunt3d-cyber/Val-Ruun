#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Sound/SoundBase.h"
#include "VTypes.h"
#include "VMusicLayer.generated.h"


/**
 * EVMusicLayerIndex
 *
 * The four adaptive music layers that play simultaneously in every location.
 * VAudioManager manages one UAudioComponent per layer.
 *
 * Layers are always stacked — Layer 1 is never removed during a region's music.
 * Layers 2–4 are activated by combat events and muted again when combat ends.
 *
 * GDD § 21 — Adaptive Music System:
 *   Layer1: Base ambient rhythm — always active. Sets the regional mood.
 *   Layer2: Melody — activates on COMBAT_START (0.8s fade in).
 *   Layer3: Percussion — activates on FIRST_BREAK (0.4s fade in).
 *   Layer4: Full orchestral — activates on BURST_ACTIVE (instant);
 *           fades out over 1.2s when Burst Phase ends.
 */
UENUM(BlueprintType)
enum class EVMusicLayerIndex : uint8
{
    Layer1_Ambient      UMETA(DisplayName = "Layer 1 — Ambient (Always On)"),
    Layer2_Melody       UMETA(DisplayName = "Layer 2 — Melody (Combat Start)"),
    Layer3_Percussion   UMETA(DisplayName = "Layer 3 — Percussion (First Break)"),
    Layer4_Orchestral   UMETA(DisplayName = "Layer 4 — Full Orchestral (Burst)")
};


/**
 * FVMusicLayerData
 *
 * Definition of a single adaptive music layer for one region.
 * Stored in UVRegionalMusicData::Layers — one entry per EVMusicLayerIndex.
 *
 * The SoundAsset should be a looping music cue authored to sync with the other
 * layers at the same BPM. All 4 layers for a region must be in perfect rhythmic
 * sync so activating/deactivating layers mid-playback sounds seamless.
 *
 * FadeInSeconds and FadeOutSeconds are the defaults. VAudioManager may
 * override these with constants from VGameConstants.h when activating via
 * specific combat events (e.g. Layer 4 always fades out over exactly 1.2s).
 */
USTRUCT(BlueprintType)
struct FVMusicLayerData
{
    GENERATED_BODY()

    /**
     * Which layer slot this entry fills.
     * Must match its index in UVRegionalMusicData::Layers to be meaningful.
     * VAudioManager uses this as a sanity check at runtime.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music Layer")
    EVMusicLayerIndex LayerIndex = EVMusicLayerIndex::Layer1_Ambient;

    /**
     * The looping music asset for this layer.
     * Should be a 24-bit stereo .wav or .ogg authored to loop seamlessly.
     * Must be null-checked before playback — missing layers degrade gracefully.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music Layer")
    TObjectPtr<USoundBase> SoundAsset = nullptr;

    /**
     * Default fade-in duration in seconds when this layer is activated.
     * VAudioManager overrides this with layer-specific constants from
     * VGameConstants.h (e.g. MusicLayer2FadeInSeconds = 0.8f).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music Layer")
    float DefaultFadeInSeconds = 1.0f;

    /**
     * Default fade-out duration in seconds when this layer is deactivated.
     * Layer 4 ignores this — always uses MusicLayer4FadeOutSeconds (1.2f).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music Layer")
    float DefaultFadeOutSeconds = 1.0f;
};


/**
 * UVRegionalMusicData
 *
 * A DataAsset that defines the complete adaptive music stack for one kingdom
 * or major location. VAudioManager holds a reference to the currently active
 * one and swaps it when the player enters a new region.
 *
 * Create one asset per distinct musical region:
 *   Content/Audio/Music/<KingdomName>_MusicData
 *   e.g. Content/Audio/Music/Rimvael_MusicData
 *
 * BOSS OVERRIDE
 * ─────────────
 * If ArchonBattleOverride is set, VAudioManager replaces ALL 4 adaptive layers
 * with this single track when an Archon boss fight begins. The 4-layer system
 * resumes when combat ends (Layer 2/3/4 faded back to their pre-fight state).
 * GDD: "Archon fights: fully unique orchestral pieces."
 *
 * RESONANCE DISC HUM
 * ───────────────────
 * ResonanceDiscHumAsset is a quiet, droning 2D loop that plays at NullriftLevel 1.0.
 * It replaces all other audio in The Hush state. The Disc hum is a lore-significant
 * sound — the only evidence of Vethran technology still functioning beneath
 * a fully-corrupted zone. GDD § 21.
 *
 * GDD reference: § 21 — Sound & Music
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVRegionalMusicData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The kingdom or major region this music belongs to.
     * Must match a VKingdomIDs constant (VTypes.h) or a custom zone FName.
     * VAudioManager uses this as the lookup key when SetCurrentKingdom() is called.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regional Music")
    FName KingdomID = NAME_None;

    /**
     * Localized display name for this region's music identity.
     * Shown in debug overlays only — not visible to players.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regional Music")
    FText DisplayName;


    // ─────────────────────────────────────────────────────────────────────
    // MUSIC LAYERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The 4 adaptive music layers for this region.
     * Must have exactly 4 entries — one per EVMusicLayerIndex value.
     * VAudioManager validates this count at swap time in Debug builds.
     *
     * Layer order:
     *   [0] = Layer1_Ambient    (always playing)
     *   [1] = Layer2_Melody     (combat start)
     *   [2] = Layer3_Percussion (first break)
     *   [3] = Layer4_Orchestral (burst phase)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regional Music")
    TArray<FVMusicLayerData> Layers;


    // ─────────────────────────────────────────────────────────────────────
    // SPECIAL AUDIO
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Looping audio that plays when this zone is at NullriftLevel = 1.0 (The Hush).
     * Plays at very low volume alongside near-silenced world audio.
     * The sound represents dormant Vethran Resonance Disc technology still faintly
     * active beneath the corruption. Should be a subtle, haunting drone.
     * Null = no hum in this region (not all regions have Resonance Disc deposits).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regional Music|Nullrift")
    TObjectPtr<USoundBase> ResonanceDiscHumAsset = nullptr;

    /**
     * A unique orchestral piece that replaces all 4 adaptive layers during
     * an Archon boss fight in this region. Plays at full volume from the start.
     * When the fight ends, VAudioManager crossfades back to the adaptive system.
     * Null = no override (standard adaptive music plays during the boss fight).
     *
     * GDD: "Archon fights: fully unique orchestral pieces. Voryn's music is a
     * variation of the protagonist's own theme — slightly off-key, slightly delayed."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regional Music|Boss")
    TObjectPtr<USoundBase> ArchonBattleOverride = nullptr;
};
