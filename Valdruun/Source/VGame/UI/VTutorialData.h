#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTutorialData.generated.h"


// =============================================================================
// ENUMS
// =============================================================================

/**
 * EVTutorialTier
 *
 * Determines how a tutorial entry is delivered and stored.
 *
 * Tier1_Forced   — 5 first-contact moments (first movement, first combat, etc.).
 *                  Shown once, must be dismissed by the player. Never skipped.
 *
 * Tier2_Contextual — 15 contextual hints that fire once during relevant gameplay.
 *                  Auto-dismiss after TutorialHintAutoDismissSeconds.
 *                  Which hints have shown are saved (FVTutorialSaveData::ShownHintIDs).
 *                  On The Woven Path (Easy), ALL Tier2 hints show automatically.
 *
 * Tier3_Log      — 17 Tutorial Log entries voiced by Elder Bram.
 *                  Always accessible from the pause menu once unlocked.
 *                  Unlocked automatically as the player progresses.
 */
UENUM(BlueprintType)
enum class EVTutorialTier : uint8
{
    Tier1_Forced       UMETA(DisplayName = "Tier 1 — Forced"),
    Tier2_Contextual   UMETA(DisplayName = "Tier 2 — Contextual Hint"),
    Tier3_Log          UMETA(DisplayName = "Tier 3 — Tutorial Log")
};


/**
 * EVTutorialCategory
 *
 * Organises Tutorial Log entries by topic.
 * VTutorialLogWidget uses this for its category filter buttons.
 */
UENUM(BlueprintType)
enum class EVTutorialCategory : uint8
{
    All            UMETA(DisplayName = "All"),
    Combat         UMETA(DisplayName = "Combat"),
    World          UMETA(DisplayName = "World"),
    Economy        UMETA(DisplayName = "Economy"),
    Characters     UMETA(DisplayName = "Characters"),
    Story          UMETA(DisplayName = "Story"),
    Accessibility  UMETA(DisplayName = "Accessibility")
};


// =============================================================================
// DATA ASSET
// =============================================================================

/**
 * UVTutorialData
 *
 * One tutorial entry — either a forced first-contact moment (Tier 1), a
 * contextual one-shot hint (Tier 2), or a Tutorial Log entry (Tier 3).
 *
 * Create one DataAsset per tutorial entry in the editor under:
 *   Content/Data/Tutorials/
 *
 * Naming convention: DA_Tutorial_<TutorialID>
 *   e.g.  DA_Tutorial_Movement
 *         DA_Tutorial_Hint_BreakSystem
 *         DA_Tutorial_Log_ATBSystem
 *
 * GDD reference: § 16 — Firstaria Opening & Tutorial
 * Phase 62 — Tutorial System
 */
UCLASS(BlueprintType)
class VGAME_API UVTutorialData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier used to look up this entry, check if it has been shown,
     * and persist it in FVTutorialSaveData.
     *
     * Convention (match the asset name):
     *   Tier 1: "Tutorial_Movement", "Tutorial_Interact", etc.
     *   Tier 2: "Hint_BreakSystem", "Hint_SecondWeaponSlot", etc.
     *   Tier 3: "Log_ATBSystem", "Log_Companions", etc.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName TutorialID;

    /**
     * Which tier this entry belongs to.
     * Controls display duration, save behaviour, and unlock path.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVTutorialTier Tier = EVTutorialTier::Tier2_Contextual;

    /**
     * Category for Tutorial Log filtering (Tier 3 only).
     * Tier 1 and Tier 2 entries still carry a category for
     * future filtering support, but VTutorialLogWidget only shows Tier 3.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVTutorialCategory Category = EVTutorialCategory::Combat;


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY TEXT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Short title shown in the toast header and the Tutorial Log list.
     * Keep under ~30 characters to fit the toast widget.
     * Example: "Combat: Breaking Shields"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    FText Title;

    /**
     * Full explanation shown in the toast body and the Tutorial Log detail view.
     * Tier 1/2: 1–3 sentences, plain language.
     * Tier 3:   3–6 sentences with Elder Bram's storytelling voice.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
    FText BodyText;

    /**
     * Optional short note shown below the body in the Tutorial Log.
     * Used for Tier 3 entries to carry Elder Bram's closing line or
     * a lore citation (e.g. "— Elder Bram, Hearthpost Chronicles").
     * Leave empty for Tier 1/2 toasts.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
    FText ElderBramCitation;


    // ─────────────────────────────────────────────────────────────────────
    // AUDIO
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Voice line asset ID for Tier 3 Tutorial Log entries.
     * VTutorialLogWidget passes this to VAudioManager when the player
     * opens the log entry detail view.
     *
     * Leave NAME_None for Tier 1/2 (toast pop-ups are unvoiced).
     * Convention: "VA_TutLog_<TutorialID>"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
    FName VoiceLineID;


    // ─────────────────────────────────────────────────────────────────────
    // TIMING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * How many seconds before a Tier 2 hint auto-dismisses.
     * Default: TutorialHintAutoDismissSeconds (5.0f).
     * Set to 0.0 to require an explicit player button press.
     *
     * Tier 1 entries ALWAYS require explicit dismissal regardless of this value.
     * Tier 3 log entries ignore this value (they are never toasted).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing",
        meta = (ClampMin = "0.0", ClampMax = "30.0"))
    float AutoDismissSeconds = 5.0f;
};
