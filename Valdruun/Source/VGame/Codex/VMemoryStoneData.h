#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "Sound/SoundBase.h"

// VCinematicData is the playback asset — one TypeB cinematic per stone.
#include "Cinematics/VCinematicData.h"

// EVMotifScene needed to tag stones that trigger a Sevenfold Motif appearance.
#include "Audio/VSevenfoldTracker.h"

#include "VMemoryStoneData.generated.h"


/**
 * UVMemoryStoneData
 *
 * A DataAsset defining one of the 31 Memory Stones scattered across Valdruun.
 * Memory Stones are Vethran record-keeping artifacts — flat crystalline slabs
 * that play back illustrated scenes with voiceover when activated.
 *
 * WHAT MEMORY STONES ARE (GDD § 1 — The Vethran Civilization)
 * ─────────────────────────────────────────────────────────────
 * The 31 stones together tell the complete story of the final 40 years of
 * Vethran civilization. Stone 31, recorded by an engineer named Aveth, contains
 * her personal message and reveals the truth of the Cascade Mechanism.
 *
 * Collecting all 31 unlocks the Unveiled Archive reward in New Game+.
 * Stone 31 also plays Sevenfold Motif notes 1–4 on playback.
 *
 * ASSET NAMING
 * ─────────────
 * DA_MemoryStone_01  through  DA_MemoryStone_31
 * Use the SequenceNumber to enforce narrative ordering.
 *
 * HOW PLAYBACK WORKS
 * ───────────────────
 * 1. Player touches the stone in the world → it is added to inventory as a KeyItem.
 *    VMemoryStoneManager::CollectStone(StoneID) is called.
 * 2. Player opens the Gallery in the Collections menu, selects this stone.
 *    VMemoryStoneManager::PlayStone(StoneID) is called.
 * 3. VMemoryStoneManager calls VCinematicManager::PlayCinematic(PlaybackContent).
 *    PlaybackContent is a TypeB cinematic asset (illustrated panels + voiceover).
 * 4. After playback, the stone is marked as played in save data.
 *    If bTriggersSevenfoldMotif is true, VSevenfoldTracker is notified.
 *
 * GALLERY DISPLAY
 * ────────────────
 * The gallery shows all 31 slots. Uncollected stones show a locked silhouette.
 * Collected but unplayed stones show the ThumbnailTexture with an UnplayedIndicatorIcon glow.
 * Played stones show the ThumbnailTexture normally.
 * Stones are sorted by SequenceNumber (1–31) for the full Vethran narrative order.
 *
 * GDD reference: § 1 — The Vethran Civilization (Memory Stones)
 * Phase 23 — Memory Stone System
 * Patch G — Memory Stone Visual Data
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVMemoryStoneData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this stone.
     * Used as the key in VMemoryStoneManager and saved to FVWorldSaveData::MemoryStonesCollected.
     * Naming convention: "MemStone_01" through "MemStone_31"
     * Must not be None — VMemoryStoneManager will skip stones with empty IDs.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone")
    FName StoneID = NAME_None;

    /**
     * Display title shown in the gallery and during playback.
     * Example: "The First Survey", "Aveth's Letter" (stone 31)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone")
    FText StoneTitle;

    /**
     * Narrative ordering index (1–31).
     * The gallery sorts by this value to present the complete Vethran history
     * in chronological order regardless of collection order.
     * Stone 31 is Aveth's final message.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone",
              meta = (ClampMin = "1", ClampMax = "31"))
    int32 SequenceNumber = 1;

    /**
     * The kingdom or region where this stone was found.
     * Used to display a location hint in the gallery.
     * Use constants from the VKingdomIDs namespace (VTypes.h):
     * VKingdomIDs::Selmyra, VKingdomIDs::Rimvael, etc.
     * Pass NAME_None for stones in kingdom-neutral areas (ruins, dungeons).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone")
    FName KingdomID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYBACK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The TypeB cinematic DataAsset that plays when this stone is activated.
     * Set CinematicType = TypeB on this asset. Fill its Panels array with
     * full-screen Vethran illustrations and the voiceover lines.
     *
     * VMemoryStoneManager passes this to VCinematicManager::PlayCinematic().
     * bCanSkip should be true (the player may replay stones and skip replays).
     *
     * Asset naming: DA_Cinematic_MemStone_01 through DA_Cinematic_MemStone_31
     * Must not be null — PlayStone() logs an error and aborts if null.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Playback")
    TObjectPtr<UVCinematicData> PlaybackContent = nullptr;

    /**
     * Total playback duration in seconds (informational — the actual timing
     * lives in PlaybackContent->Panels).
     * Used by the gallery to show "X:XX" time labels without loading the cinematic asset.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Playback",
              meta = (ClampMin = "0.0"))
    float Duration = 30.0f;

    /**
     * Quest flag name to set (value = 1) the FIRST TIME this stone is played.
     * NAME_None = no flag set (most stones).
     * Some stones set lore flags that affect late-game dialogue or quest resolution:
     * e.g. "MemStone_AvetH_Heard" (stone 31) affects the Cascade Mechanism dialogue.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Playback")
    FName SetsFlag = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // SEVENFOLD MOTIF (Patch G)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if playing this stone triggers a Sevenfold Motif appearance.
     * Only Stone 31 (Aveth's message) triggers the motif — notes 1–4.
     *
     * When true, VMemoryStoneManager calls
     * VSevenfoldTracker::NotifyMotifAppearance(MotifScene) at the end of playback.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Sevenfold Motif")
    bool bTriggersSevenfoldMotif = false;

    /**
     * Which motif scene to trigger on playback completion.
     * Only used when bTriggersSevenfoldMotif is true.
     * Stone 31 uses EVMotifScene::FirstArchonDefeat (notes 1–4, same note set).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Sevenfold Motif",
              meta = (EditCondition = "bTriggersSevenfoldMotif"))
    EVMotifScene MotifScene = EVMotifScene::FirstArchonDefeat;

    /**
     * Which note indices of the Sevenfold Motif this stone's recording contains.
     * Informational — used by the gallery to display which motif notes the player has
     * heard via this stone (e.g. a small harp icon per note in the detail view).
     * Does NOT drive playback; MotifScene above is the runtime value.
     *
     * GDD note indices are 0-based here: note 1 of the GDD = index 0.
     * Stone 31: {0, 1, 2, 3} = notes 1–4.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Sevenfold Motif",
              meta = (EditCondition = "bTriggersSevenfoldMotif"))
    TArray<int32> SevenfoldNotesPlayed;


    // ─────────────────────────────────────────────────────────────────────
    // GALLERY DISPLAY (Patch G)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Thumbnail texture shown in the gallery grid.
     * Cropped/composed version of the stone's primary illustration.
     * Target size: 256×256 or 512×512.
     * Shown desaturated and dark when the stone is not yet collected (silhouette mode).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Display")
    TObjectPtr<UTexture2D> ThumbnailTexture = nullptr;

    /**
     * Glow color for the unplayed indicator effect.
     * Element-coded to hint at the stone's content:
     *   Ice stones     → pale blue  (#A8D8EA)
     *   Fire stones    → amber      (#E8A030)
     *   Water stones   → teal       (#3AADAC)
     *   Earth stones   → warm green (#6B8E23)
     *   Air stones     → pale grey  (#C8D8E0)
     *   Light stones   → ivory      (#F5F0DC)
     *   Shadow stones  → deep violet (#4B2D6F)
     *   Null stones    → off-white  (#E8E8E0) (Vethran-era stones use this)
     * Blueprint pulses this color on the UnplayedIndicatorIcon.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Display")
    FLinearColor GlowColor = FLinearColor(0.9f, 0.9f, 0.88f, 1.0f);  // Default: Null/Vethran off-white

    /**
     * Icon overlaid on the thumbnail to indicate this stone has been collected
     * but not yet played. Disappears once the stone has been played at least once.
     * bHasBeenPlayed is tracked in save data (FVWorldSaveData::MemoryStonesPlayed),
     * NOT stored on this data asset.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Display")
    TObjectPtr<UTexture2D> UnplayedIndicatorIcon = nullptr;

    /**
     * Small kingdom badge icon shown in the gallery detail view.
     * Matches the kingdom crest for KingdomID.
     * Used alongside KingdomID for display — both set independently since
     * the icon asset cannot be derived from the FName at runtime without a DataTable lookup.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Display")
    TObjectPtr<UTexture2D> KingdomIconTexture = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // PANEL DATA (Patch G)
    // These fields mirror the PlaybackContent cinematic panels for quick
    // access without loading the full VCinematicData asset.
    // VMemoryStoneManager reads PlaybackContent for actual playback;
    // these are used by the gallery preview only.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Illustrated panels for this stone's TypeB playback sequence.
     * Mirrors PlaybackContent->Panels[i].PanelTexture for each panel.
     * Used by the gallery to show a preview panel strip below the thumbnail.
     * Must match the order and count of PlaybackContent->Panels.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Panels")
    TArray<TObjectPtr<UTexture2D>> PanelTextures;

    /**
     * How long each panel displays in seconds, in matching order with PanelTextures.
     * Mirrors PlaybackContent->Panels[i].DisplayDuration.
     * Used to compute the total Duration display value and the gallery's time label.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Panels",
              meta = (ClampMin = "0.5"))
    TArray<float> PanelDurations;

    /**
     * The narrator voice asset that plays across all panels for this stone.
     * This is the shared voiceover for the stone (the Vethran's recorded speech).
     * Per-panel voiceovers are set in PlaybackContent->Panels[i].VoiceAsset.
     * This field is a convenience reference for audio review in the editor.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Panels")
    TObjectPtr<USoundBase> NarratorVoiceAsset = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // AUDIO (Patch G)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Ambient music that plays softly underneath the narration during playback.
     * Typically a quiet Vethran-era instrumental loop.
     * VAudioManager fades this in at the start of playback and fades it out at the end.
     * Null = use the current world ambient music (no stone-specific track).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Stone|Audio")
    TObjectPtr<USoundBase> AmbientMusicDuringPlayback = nullptr;
};
