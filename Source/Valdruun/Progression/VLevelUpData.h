#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"             // FVCharacterStats, EVClassType
#include "VLevelUpData.generated.h"


// =============================================================================
// EVXPSourceType
//
// Identifies why XP is being granted. Passed to VExperienceManager::GrantXP()
// for logging and future source-specific bonuses (e.g. "Explorer" guild perk).
// =============================================================================

UENUM(BlueprintType)
enum class EVXPSourceType : uint8
{
    /** An enemy was defeated in combat. VEnemyCharacter::Die() uses this. */
    Combat      UMETA(DisplayName = "Combat"),

    /** A quest objective or completion reward was issued by VQuestManager. */
    Quest       UMETA(DisplayName = "Quest"),

    /** A discovery was made in the overworld: Memory Stone, hidden chest, etc. */
    Exploration UMETA(DisplayName = "Exploration"),
};


// =============================================================================
// FVLevelUpResult
//
// A snapshot of everything that changed when a character leveled up.
// VExperienceManager builds one of these each time a character's AddXP() call
// triggers a LevelUp(), then queues it for display by VLevelUpWidget.
//
// Stat deltas are the NET increase from OldLevel → NewLevel across all
// levels gained in a single XP grant. If a large award spans two levels,
// this struct shows the combined delta (e.g. both Lv4→5 and Lv5→6 combined).
// =============================================================================

USTRUCT(BlueprintType)
struct FVLevelUpResult
{
    GENERATED_BODY()

    /** The FName key used in VExperienceManager's character registry. */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    FName CharacterID = NAME_None;

    /** Human-readable name shown in the widget header (e.g. "Keth", "Protagonist"). */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    FText CharacterDisplayName;

    /** The level the character was at BEFORE this XP grant. */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    int32 OldLevel = 0;

    /** The level the character reached AFTER this XP grant. */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    int32 NewLevel = 0;

    /**
     * How much each stat INCREASED during this level-up.
     * Only the following fields are meaningful in this delta struct:
     *   MaxHP, MaxMP, ATK, DEF, SPD, MAG, RES
     * Level, CurrentXP, XPToNextLevel, and SkillPointsAvailable are NOT valid.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    FVCharacterStats StatDelta;

    /** Total Skill Points awarded across all levels gained in this XP grant. */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    int32 SkillPointsAwarded = 0;

    /**
     * Human-readable description of the landmark bonus unlocked, if any.
     * Empty FText when no milestone level was crossed.
     * Examples:
     *   Lv5:  "Second weapon slot unlocked."
     *   Lv10: "Burst Phase extended by 1 second."
     */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    FText LandmarkBonusText;

    /**
     * True when this result belongs to the protagonist.
     * VLevelUpWidget uses this to select the shadow portrait for the protagonist
     * before character creation completes.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    bool bIsProtagonist = false;
};


// =============================================================================
// UVLevelUpData
//
// A per-class DataAsset that provides DISPLAY information for the level-up screen.
// VLevelUpWidget looks this up via VExperienceManager::GetLevelUpDataForClass()
// to apply class-appropriate visuals (theme color, banner art).
//
// Create one asset per class in the Content Browser:
//   DA_LevelUp_Ruinedge, DA_LevelUp_Gravewarden, DA_LevelUp_Loomcaster, etc.
//
// This asset holds NO gameplay data — all stat growth lives in UVClassBase.
// Its sole purpose is visual styling for the level-up screen.
//
// Static helper functions (GetSkillPointsForLevel, GetLandmarkBonusText) are
// also provided here as a convenient, Blueprint-accessible reference —
// VExperienceManager uses these when building FVLevelUpResult structs.
//
// GDD reference:       § 5.1 — Leveling & XP
//                      § 5.2 — Landmark Level Bonuses
//                      § 5.3 — Skill Points
// ARCHITECTURE.md ref: § 3 — VCharacterStats spec
// =============================================================================

UCLASS(BlueprintType)
class VALDRUUN_API UVLevelUpData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which of the 11 playable classes this display asset represents.
     * VExperienceManager uses this when mapping a character's class type
     * to its VLevelUpData for widget styling.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EVClassType ClassType = EVClassType::Ruinedge;

    /**
     * Class name shown in the level-up widget header.
     * Should match the name displayed on the class selection screen.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText ClassDisplayName;


    // ─────────────────────────────────────────────────────────────────────
    // VISUAL DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Accent color for the level-up widget's chrome (borders, stat bars, dividers).
     * Should reflect the class's elemental identity.
     * Example: Ruinedge → dark red, Loomcaster → deep blue, Spiritcaller → gold.
     * Defaults to white if left unset.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
    FLinearColor ClassThemeColor = FLinearColor::White;

    /**
     * Optional banner image shown behind the character portrait in the level-up screen.
     * Nullable — widget falls back to a default frame if not assigned.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
    TObjectPtr<UTexture2D> LevelUpBannerTexture;


    // ─────────────────────────────────────────────────────────────────────
    // STATIC HELPERS — also used by VExperienceManager
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns how many Skill Points a character earns upon reaching NewLevel.
     *
     * Formula (GDD § 5.3):
     *   2 base SP per level, +1 bonus SP every 5 levels (Lv5, 10, 15, 20, 25, 30).
     *
     * Examples: Lv4=2, Lv5=3, Lv9=2, Lv10=3, Lv15=3, Lv20=3, Lv30=3
     * Cumulative total by Lv30: 66 SP.
     *
     * @param NewLevel  The level just reached (1-based).
     * @return          SP awarded at this specific level.
     */
    UFUNCTION(BlueprintPure, Category = "Level Up")
    static int32 GetSkillPointsForLevel(int32 NewLevel);

    /**
     * Returns a player-facing description of the landmark bonus for a milestone level.
     * Returns FText::GetEmpty() for non-milestone levels — check with IsEmpty() before
     * showing the landmark bonus panel in the widget.
     *
     * Milestones and their descriptions (GDD § 5.2):
     *   Lv5:  Second weapon slot unlocked.
     *   Lv10: Burst Phase extended by 1 second.
     *   Lv15: Half-race second passive permanently activated.
     *   Lv20: Class Mastery — +15% to your class's primary stat.
     *   Lv25: Forbidden Technique is now unlockable in your skill tree.
     *   Lv30: Full Mastery reached — choose one stat for permanent S-grade treatment.
     *
     * @param NewLevel  The level just reached.
     * @return          Landmark bonus description, or FText::GetEmpty().
     */
    UFUNCTION(BlueprintPure, Category = "Level Up")
    static FText GetLandmarkBonusText(int32 NewLevel);
};
