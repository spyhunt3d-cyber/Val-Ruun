#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VNullAnchorData.generated.h"


// =============================================================================
// ANCHOR STATE ENUM
// =============================================================================

/**
 * EVAnchorState
 *
 * The five discovery/destruction stages for a single Null Anchor.
 * States only advance forward — once Destroyed, an anchor cannot revert.
 * VNullAnchorManager stores one of these per anchor in its AnchorStates TMap,
 * serialized to uint8 in FVNullAnchorSaveData.
 *
 * GDD reference: § 7 — The Nine Null Anchors, Nullrift mechanics
 * Phase 39 — Null Anchor Tracker
 */
UENUM(BlueprintType)
enum class EVAnchorState : uint8
{
    /**
     * The anchor's existence is unknown to the player.
     * Map pins are hidden. Codex entries show "???".
     * Initial state for all 9 anchors at game start.
     */
    Unknown             UMETA(DisplayName = "Unknown"),

    /**
     * The player has received a rumor or document that hints at this anchor's
     * existence but has not reached the site. Codex shows a vague entry.
     * Map pin is shown with a question-mark overlay.
     */
    Located             UMETA(DisplayName = "Located"),

    /**
     * The player has physically reached and interacted with the anchor site.
     * Codex entry unlocks fully. Nullrift level in the anchor's zone is reduced
     * by AnchorDiscoveryNullriftReduction (5%) as a discovery reward.
     */
    Discovered          UMETA(DisplayName = "Discovered"),

    /**
     * The player has used a Resonance Disc at this anchor.
     * The anchor's NullriftOutputRate is cut by AnchorWeakenedOutputMultiplier (50%).
     * Partial weakening allows future zones to benefit from reduced Nullrift spread
     * even before the final Cascade assault.
     */
    PartiallyWeakened   UMETA(DisplayName = "Partially Weakened"),

    /**
     * The anchor has been destroyed during the Cascade assault or via a story beat.
     * VLeyLineSubsystem::CleanseZone() is called for the anchor's ZoneID.
     * When all 9 reach this state, VCascadeManager is notified.
     */
    Destroyed           UMETA(DisplayName = "Destroyed")
};


// =============================================================================
// NULL ANCHOR DATA ASSET
// =============================================================================

/**
 * UVNullAnchorData
 *
 * One DataAsset per Null Anchor — defines its world identity, location,
 * elemental affiliation, Nullrift parameters, and display art.
 *
 * ASSET NAMING
 * ─────────────
 * DA_Anchor_<AnchorID>  (e.g. DA_Anchor_TheHush, DA_Anchor_CinderhollowDepth)
 *
 * NINE ANCHORS (GDD § 7)
 * ───────────────────────
 * Anchor_TheHush         — Firstaria (Selmyra)   — tutorial anchor, Ch. 1
 * Anchor_GlacierCore     — Rimvael Peaks          — Ice element
 * Anchor_StormNavel      — Aethori Heights        — Air element
 * Anchor_TideMaw         — Maren Court Depths     — Water element
 * Anchor_CinderhollowDepth — Embral Wastes        — Fire element
 * Anchor_IronwombNode    — Durmghal Mines         — Earth element
 * Anchor_GroveRoot       — Lumaveth Wilds         — Light element
 * Anchor_VoidHeart       — Noxvael Undercroft     — Shadow element
 * Anchor_FraternalCore   — Fraterna Crossing      — Null element (final)
 *
 * Phase 39 — Null Anchor Tracker
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVNullAnchorData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique key for this anchor. Used as the TMap key in VNullAnchorManager's
     * AnchorStates map and in save data. Must be globally unique.
     * Convention: "Anchor_<DescriptiveName>" (e.g. "Anchor_TheHush").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Identity")
    FName AnchorID;

    /**
     * Display name shown in the codex and on the map pin when the anchor is Discovered
     * or better. Unknown/Located anchors display "???" instead.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Identity")
    FText AnchorName;

    /**
     * One-line subtitle shown under the anchor name in the codex entry and anchor widget.
     * Should hint at the anchor's origin without spoiling late-game lore.
     * Example: "A crystallized wound in the Ley Line network."
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Identity")
    FText AnchorSubtitle;

    /**
     * Multi-paragraph codex text describing the anchor's history and Nullrift effects.
     * Only shown when the anchor is Discovered or better. Full narrative lore.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Identity")
    FText AnchorLoreText;

    /**
     * True for Anchor_TheHush only — marks this as the tutorial/first encounter anchor.
     * VNullAnchorManager uses this to set up the tutorial anchor quest flag chain.
     * Only one anchor should ever have this set to true.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Identity")
    bool bIsHushAnchor = false;


    // ─────────────────────────────────────────────────────────────────────
    // WORLD LOCATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The ZoneID (from UVZoneData::ZoneID) of the zone where this anchor is located.
     * VNullAnchorManager passes this to VLeyLineSubsystem when the anchor is destroyed.
     * Must match a real zone asset's ID exactly — validated at Initialize() with a warning.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Location")
    FName ZoneID;

    /**
     * The kingdom this anchor belongs to. Used by the Cascade widget to group
     * anchors by kingdom on the planning map. Must match the zone's kingdom.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Location")
    EVKingdom Kingdom = EVKingdom::None;

    /**
     * Normalized position [0,1] of this anchor on the world map texture.
     * X = horizontal (0=left, 1=right), Y = vertical (0=top, 1=bottom).
     * Used by VNullAnchorWidget and VWorldMapWidget to position the anchor's map pin.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Location")
    FVector2D MapPosition;


    // ─────────────────────────────────────────────────────────────────────
    // ELEMENTAL IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The primary element channeled by this Null Anchor.
     * Used by the Cascade system to calculate element-match bonuses when
     * assigning teams. Also used for the anchor's visual color and VFX theme.
     * All anchors output Null as a secondary element; this is their primary "flavor."
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Element")
    EVElementType KingdomElement = EVElementType::Null;

    /**
     * Element icon texture shown on the anchor entry in the codex and Cascade widget.
     * Recommended: 32×32, uses the same icon set as VSkillNode element icons.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Element")
    TObjectPtr<UTexture2D> ElementIcon;


    // ─────────────────────────────────────────────────────────────────────
    // NULLRIFT PARAMETERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The starting Nullrift radius in game units. Defines how large the anchor's
     * area of influence is when first encountered. VLeyLineSubsystem uses this
     * to determine which surrounding zones are affected by this anchor's output.
     * Larger values = more zones contaminated.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Nullrift",
              meta = (ClampMin = "100.0", ClampMax = "10000.0"))
    float NullriftRadius = 2000.0f;

    /**
     * How fast this anchor spreads Nullrift corruption per in-game day (0.0–1.0 rate).
     * Reduced by 50% when PartiallyWeakened (AnchorWeakenedOutputMultiplier).
     * Set to 0 when Destroyed (VLeyLineSubsystem::CleanseZone handles the full purge).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Nullrift",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float NullriftOutputRate = 0.05f;

    /**
     * Story chapter at which this anchor becomes interactable in the world.
     * 0 = always interactable (tutorial anchors). Higher values keep late-game
     * anchors dormant (no AVNullAnchorActor interaction) until the right chapter.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Nullrift",
              meta = (ClampMin = "0", ClampMax = "10"))
    int32 RequiredChapter = 0;


    // ─────────────────────────────────────────────────────────────────────
    // VISUAL DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Illustration texture shown in the codex entry when the anchor is Discovered.
     * Recommended: 512×256, impressionistic HD-2D art of the anchor site.
     * Null = no illustration shown (text-only codex entry).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Visual")
    TObjectPtr<UTexture2D> AnchorIllustration;

    /**
     * Small map pin icon used by VNullAnchorWidget and VWorldMapWidget.
     * Recommended: 32×32 with transparent background.
     * If null, widgets fall back to the EVMapIconType::NullAnchor icon from VMapDisplayData.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Visual")
    TObjectPtr<UTexture2D> AnchorMapIcon;

    /**
     * Theme color used for this anchor's VFX, codex highlight, and widget accents.
     * Should reflect KingdomElement (e.g., Ice=cyan, Fire=orange, Shadow=deep purple).
     * The Null anchor (FraternalCore) uses the Seraphveil void color: #1A1A2E.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchor|Visual")
    FLinearColor AnchorThemeColor = FLinearColor(0.4f, 0.0f, 0.8f, 1.0f);
};
