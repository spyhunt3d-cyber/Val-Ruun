#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Sound/SoundBase.h"
#include "Engine/Texture2D.h"

// EVMotifScene is needed here so designer can tag panels that trigger the Sevenfold Motif.
#include "Audio/VSevenfoldTracker.h"
#include "VTypes.h"  // EVGalleryCategory

#include "VCinematicData.generated.h"

// Forward-declare ULevelSequence so we don't require the LevelSequence module in headers.
// (LevelSequence is added to Build.cs PrivateDependencyModuleNames — see Valdruun.Build.cs)
class ULevelSequence;


/**
 * EVCinematicType
 *
 * The two cinematic formats used in Valdruun.
 * Art direction doc § 5 defines both types in detail.
 *
 *   TypeA — In-Engine Cinematic
 *     Uses the HD-2D game renderer + a ULevelSequence asset for camera work.
 *     Characters are rendered live at 24fps (higher than the normal 12fps gameplay
 *     rate). Used for companion recruitment scenes, campfire dialogues, story beats.
 *     Blueprint handles the actual LevelSequence playback. VCinematicManager handles
 *     input blocking, flag-setting, and skip-gating.
 *
 *   TypeB — Illustrated Still Panels
 *     Full-screen hand-painted ukiyo-e-style illustrations (1920×1080).
 *     Displayed with voiceover, subtitles, and cross-fades between panels.
 *     Used for: opening cinematic, chapter title cards, Archon introductions,
 *     True Ending. VCinematicManager drives these directly via VCutsceneWidget.
 *
 * GDD § 6 — Opening Sequence (TypeB)
 * Art direction doc § 5 — Cutscene Art Direction
 */
UENUM(BlueprintType)
enum class EVCinematicType : uint8
{
    /**
     * In-engine cinematic driven by a ULevelSequence asset.
     * Blueprint plays the sequence; C++ manages state, flags, and skip.
     */
    TypeA   UMETA(DisplayName = "Type A — In-Engine"),

    /**
     * Illustrated still-panel cinematic driven by VCutsceneWidget.
     * C++ manages panel progression, timing, and voiceover; Blueprint handles
     * cross-fades and image display.
     */
    TypeB   UMETA(DisplayName = "Type B — Illustrated Panels")
};


/**
 * FCinematicPanel
 *
 * One illustrated still-panel entry in a TypeB cinematic.
 * Each panel is a full-screen image paired with optional voiceover, subtitles,
 * and a timed display duration. Panels are shown in array order.
 *
 * BEAT TRACKING
 * ─────────────
 * Each panel can be treated as a "beat" in the story sequence.
 * Setting BeatFlagName stores a quest flag when the panel completes.
 * The opening cinematic has 6 beats — each panel entry is one beat.
 *
 * SEVENFOLD MOTIF
 * ───────────────
 * If bTriggerSevenfoldMotif is true, VSevenfoldTracker::NotifyMotifAppearance()
 * fires when this panel completes. Only needed on the opening title-card panel
 * (beat 6 — notes 1 and 2 of the Sevenfold Motif).
 *
 * GDD § 6 — Opening Sequence — "Six beats, third beat triggers notes 1–4."
 */
USTRUCT(BlueprintType)
struct FCinematicPanel
{
    GENERATED_BODY()

    // ─────────────────────────────────────────────────────────────────────
    // VISUAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The full-screen painted illustration for this panel.
     * 1920×1080, fully hand-painted, ukiyo-e inspired.
     * If null, the panel shows a black screen (valid for fade-in/out beats).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Panel|Visual")
    TObjectPtr<UTexture2D> PanelTexture = nullptr;

    /**
     * How many seconds this panel is displayed before auto-advancing.
     * The panel will be displayed for at least this duration even if voiceover
     * finishes early. VCutsceneWidget uses NativeTick to count down.
     * Typical range: 4.0–12.0 seconds. Default 8.0 matches GDD pacing.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Panel|Visual",
              meta = (ClampMin = "0.5", ClampMax = "60.0"))
    float DisplayDuration = 8.0f;


    // ─────────────────────────────────────────────────────────────────────
    // AUDIO + TEXT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The voiceover line that plays when this panel is displayed.
     * Null = silent panel. The panel will still advance after DisplayDuration.
     * VCutsceneWidget will play this through a UAudioComponent and track
     * when it finishes so the subtitle matches.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Panel|Audio")
    TObjectPtr<USoundBase> VoiceAsset = nullptr;

    /**
     * Subtitle text displayed while this panel is shown.
     * Should match the VoiceAsset script exactly.
     * Leave empty if there is no spoken line (silent panel or music-only).
     * Accessibility: always shown when player has subtitles enabled.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Panel|Audio")
    FText SubtitleText;


    // ─────────────────────────────────────────────────────────────────────
    // BEAT / FLAG TRACKING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Quest flag name to set (to value 1) when this panel finishes displaying.
     * NAME_None = no flag set for this panel.
     *
     * For the opening cinematic, each beat sets a flag so the save system can
     * record that beat as seen (even if the player skips later on new playthroughs).
     * Example: "OpeningBeat1_Seen", "OpeningBeat2_Seen", … "OpeningBeat6_Seen"
     *
     * VCinematicManager calls VQuestManager::SetFlag(BeatFlagName, 1) after
     * the panel completes and before advancing to the next.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Panel|Flags")
    FName BeatFlagName = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // SEVENFOLD MOTIF INTEGRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set true on the panel that should trigger a Sevenfold Motif appearance.
     * For the opening cinematic, this is beat 6 (the title card panel).
     * When this panel completes, VCinematicManager calls
     * VSevenfoldTracker::NotifyMotifAppearance(MotifScene).
     *
     * GDD § 6 — "Beat 6 — TITLE CARD (3:00–3:20): Sevenfold motif. Notes 1 and 2."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Panel|Sevenfold Motif")
    bool bTriggerSevenfoldMotif = false;

    /**
     * Which motif scene to trigger when this panel completes.
     * Only used when bTriggerSevenfoldMotif is true.
     * For the opening cinematic beat 6: EVMotifScene::OpeningCinematic.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Panel|Sevenfold Motif",
              meta = (EditCondition = "bTriggerSevenfoldMotif"))
    EVMotifScene MotifScene = EVMotifScene::OpeningCinematic;
};


/**
 * UVCinematicData
 *
 * A DataAsset that defines one complete cinematic — either a TypeA in-engine
 * sequence or a TypeB illustrated still-panel sequence.
 *
 * Create one asset per cinematic (DA_Cinematic_Opening, DA_Cinematic_TrueEnding, etc.).
 * VCinematicManager reads this asset when PlayCinematic() is called.
 *
 * OPENING CINEMATIC SETUP
 * ────────────────────────
 * The opening cinematic is TypeB with 6 panels (one per GDD beat).
 * Set bCanSkip = false for the first playthrough. After the player has seen it,
 * they may have a New Game+ version with bCanSkip = true.
 * Panels should be set up in order: Beat1…Beat6.
 * Beat 6 (index 5) should have bTriggerSevenfoldMotif = true, MotifScene = OpeningCinematic.
 *
 * TYPE A SETUP
 * ─────────────
 * Assign the SequenceAsset (ULevelSequence) from the Content Browser.
 * Blueprint level actors listen to VCinematicManager::OnTypeACinematicRequested
 * and play the sequence. They call NotifyBeatCompleted() at each scripted beat point
 * and NotifyTypeASequenceComplete() when the sequence ends.
 *
 * NOTE — Build.cs: "LevelSequence" and "MovieScene" are listed in
 * PrivateDependencyModuleNames in Valdruun.Build.cs (added Phase 15).
 *
 * GDD § 6 — Opening Sequence
 * Art direction doc § 5 — Cutscene Art Direction
 */
UCLASS(BlueprintType)
class VGAME_API UVCinematicData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this cinematic.
     * Used as the CinematicID in VCinematicManager delegates and quest flags.
     * Example values: "Opening", "TrueEnding", "BramRevelation", "Ch6_ArchonValdris"
     * Must be unique across all cinematic assets.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic")
    FName CinematicID = NAME_None;

    /**
     * Whether this cinematic is TypeA (in-engine LevelSequence) or
     * TypeB (illustrated still panels). Determines which fields are used.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic")
    EVCinematicType CinematicType = EVCinematicType::TypeB;


    // ─────────────────────────────────────────────────────────────────────
    // SKIP SETTINGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Whether the player is allowed to skip this cinematic.
     * Set false for the opening cinematic on first playthrough.
     * New Game+ and revisitable cinematics should use true.
     *
     * When false, VCinematicManager ignores the OnSkipCutsceneConfirmed event
     * entirely — the player cannot skip no matter how long they hold.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Skip")
    bool bCanSkip = true;

    /**
     * How long the player must hold the Skip button to trigger a skip (seconds).
     * Matches ValdruunConstants::CutsceneSkipHoldSeconds (3.0f) by default.
     *
     * NOTE: VPlayerController's hold timer currently uses the global constant.
     * If per-cinematic override is needed, a SetSkipHoldDuration() call on the
     * player controller should be added. For now this field is informational
     * and reserved for that future integration.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Skip",
              meta = (ClampMin = "1.0", ClampMax = "10.0"))
    float SkipHoldDuration = 3.0f;


    // ─────────────────────────────────────────────────────────────────────
    // TYPE B — ILLUSTRATED PANELS
    // Only used when CinematicType == TypeB.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Ordered list of illustrated panels for TypeB cinematics.
     * Displayed in array order. Each panel is one "beat" of the sequence.
     * Leave empty when CinematicType == TypeA.
     *
     * Opening cinematic: 6 panels (one per GDD beat).
     * True Ending: as many as the art direction calls for.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Type B Panels")
    TArray<FCinematicPanel> Panels;


    // ─────────────────────────────────────────────────────────────────────
    // TYPE A — IN-ENGINE SEQUENCE
    // Only used when CinematicType == TypeA.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The LevelSequence asset to play for TypeA cinematics.
     * Assign in the editor from Content/Cinematics/.
     * VCinematicManager broadcasts OnTypeACinematicRequested with this asset.
     * Blueprint level actors bind to that delegate and call
     * ALevelSequenceActor::GetSequencePlayer()->Play().
     * Leave null when CinematicType == TypeB.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Type A Sequence")
    TObjectPtr<ULevelSequence> SequenceAsset = nullptr;


    // ─────────────────────────────────────────────────────────────────────
    // COMPLETION FLAGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Quest flag name to set when this cinematic completes (or is skipped).
     * VCinematicManager calls VQuestManager::SetFlag(OnCompleteFlagName, OnCompleteFlagValue).
     * NAME_None = no flag set on completion.
     *
     * Example: Opening cinematic sets "OpeningCinematic_Seen" = 1 so the game
     * knows not to auto-play it again on subsequent sessions.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Completion")
    FName OnCompleteFlagName = NAME_None;

    /**
     * The value to write to OnCompleteFlagName when the cinematic completes.
     * Typically 1 (seen/done). Use higher values for multi-state flags.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Completion",
              meta = (ClampMin = "0"))
    int32 OnCompleteFlagValue = 1;


    // ─────────────────────────────────────────────────────────────────────
    // GALLERY — Phase 85 Cutscene Gallery
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Localized display title shown in the Cutscene Gallery slot widget.
     * Leave empty to hide this cinematic from the gallery entirely.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Gallery")
    FText DisplayTitle;

    /**
     * Which gallery category tab this cinematic belongs to.
     * Only relevant when DisplayTitle is non-empty (i.e. the entry is gallery-visible).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Gallery")
    EVGalleryCategory GalleryCategory = EVGalleryCategory::StoryMoments;

    /**
     * Thumbnail shown in the gallery slot. Soft reference — loaded async by Blueprint.
     * Null thumbnails show a kingdom crest placeholder by default.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cinematic|Gallery")
    TSoftObjectPtr<UTexture2D> GalleryThumbnail;
};
