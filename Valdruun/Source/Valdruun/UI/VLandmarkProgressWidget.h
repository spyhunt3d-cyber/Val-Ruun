#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../VTypes.h"
#include "VLandmarkProgressWidget.generated.h"

class AVBaseCharacter;
class UVHalfRaceComponent;
class UVClassBase;
class UVSkillTree;

/**
 * The status of a single landmark node in the progression timeline.
 */
UENUM(BlueprintType)
enum class EVLandmarkStatus : uint8
{
    /** Character has already reached this level and the bonus is active. */
    Unlocked    UMETA(DisplayName = "Unlocked"),

    /**
     * This is the character's next landmark — they are working toward it.
     * Blueprint shows an amber pulsing indicator here.
     */
    Next        UMETA(DisplayName = "Next (current goal)"),

    /** Still locked — character is below the level requirement. */
    Locked      UMETA(DisplayName = "Locked")
};


/**
 * All display data for one landmark node in the progression timeline.
 * VLandmarkProgressWidget passes one of these per landmark to Blueprint.
 *
 * Phase 70.
 */
USTRUCT(BlueprintType)
struct FVLandmarkNodeData
{
    GENERATED_BODY()

    /** Which level triggers this landmark. Always one of: 5/10/15/20/25/30. */
    UPROPERTY(BlueprintReadOnly, Category = "Landmark")
    int32 LandmarkLevel = 5;

    /** Short title shown in the timeline (e.g. "Second Weapon Slot"). */
    UPROPERTY(BlueprintReadOnly, Category = "Landmark")
    FText BonusTitle;

    /**
     * Full description of what this landmark unlocks.
     * For Lv25 Forbidden Technique and Lv30 Full Mastery: content is
     * personalized to the character (reads their specific technique name,
     * their mastery stat choice, etc.).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Landmark")
    FText BonusDescription;

    /** Whether the landmark is Unlocked, the Next goal, or still Locked. */
    UPROPERTY(BlueprintReadOnly, Category = "Landmark")
    EVLandmarkStatus Status = EVLandmarkStatus::Locked;

    /**
     * How many levels until this landmark is reached.
     * 0 when Status == Unlocked. Positive integer when Locked or Next.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Landmark")
    int32 LevelsRemaining = 0;

    /**
     * Context-specific supplementary text for certain landmarks:
     *   Lv10 Burst Mastery: "Burst window: 4.0s → 5.0s"
     *   Lv15 Half-Race:     The specific secondary passive name
     *   Lv20 Class Mastery: "Your [STAT] permanently +15%"
     *   Lv25 Forbidden:     Forbidden Technique name + SP cost
     *   Lv30 Full Mastery:  Chosen stat name or "Choice pending"
     */
    UPROPERTY(BlueprintReadOnly, Category = "Landmark")
    FText SupplementaryText;
};


/**
 * UVLandmarkProgressWidget
 *
 * The content of Tab 3 in VCharacterPageWidget.
 * Displays a vertical timeline of all 6 landmark levels (5/10/15/20/25/30)
 * showing the player's progression toward each bonus.
 *
 * LANDMARK BONUSES (GDD § 5.2):
 *   Lv5  — Second Weapon Slot (carry two weapons, swap outside combat)
 *   Lv10 — Burst Mastery (+1 second Burst Phase window)
 *   Lv15 — Half-Race Awakening (secondary racial passive activates permanently)
 *   Lv20 — Class Mastery (+15% to class's primary stat, passive)
 *   Lv25 — Forbidden Technique (the Forbidden node in the class tree unlocks)
 *   Lv30 — Full Mastery (choose one stat for permanent S-tier retroactive growth)
 *
 * FULL MASTERY MODAL (Lv30):
 * When the character first reaches Level 30 and FullMasteryStat == None,
 * VLandmarkProgressWidget triggers the FullMastery stat selection modal.
 * The modal is fired via OnFullMasterySelectionRequired() — Blueprint opens the
 * VFullMasterySelectWidget at FullMasterySelectionModalZOrder (65).
 * After the player confirms, Blueprint calls CommitFullMasteryStat() to persist
 * the choice and notify VSaveManager.
 *
 * Phase 70.
 */
UCLASS(Abstract)
class VALDRUUN_API UVLandmarkProgressWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the landmark timeline for a character.
     * Call once when the character page tab opens, and again after a level-up.
     *
     * @param Character   The character to show progression for.
     * @param ClassBase   The character's class (for Forbidden Technique node name).
     * @param SkillTree   The character's runtime skill tree (for unlock status).
     */
    UFUNCTION(BlueprintCallable, Category = "Landmark Progress")
    void PopulateForCharacter(AVBaseCharacter* Character,
                              UVClassBase* ClassBase,
                              UVSkillTree* SkillTree);

    /**
     * Called by Blueprint after the player confirms their Full Mastery stat choice
     * in the selection modal. Persists the choice and notifies VSaveManager.
     *
     * @param ChosenStat  The stat the player selected. Must not be EVCharacterStatID::None.
     */
    UFUNCTION(BlueprintCallable, Category = "Landmark Progress")
    void CommitFullMasteryStat(EVCharacterStatID ChosenStat);

    /**
     * Check whether the Full Mastery selection modal should open.
     * Returns true when the character is Lv30+ AND FullMasteryStat == None.
     * VCharacterPageWidget (or Tab 3 open logic) calls this to decide whether
     * to trigger the modal immediately on tab switch.
     */
    UFUNCTION(BlueprintPure, Category = "Landmark Progress")
    bool ShouldTriggerFullMasterySelection() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after PopulateForCharacter() has built all 6 landmark nodes.
     * Blueprint creates one node widget per entry, ordered Lv5 → Lv30.
     *
     * @param Nodes  Array of 6 FVLandmarkNodeData in ascending level order.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Landmark Progress")
    void OnLandmarkDataReady(const TArray<FVLandmarkNodeData>& Nodes);

    /**
     * Fires when the character is Lv30+ and has not yet chosen their Full Mastery stat.
     * Blueprint should open BP_VFullMasterySelectWidget at FullMasterySelectionModalZOrder (65).
     * After the player confirms, Blueprint calls CommitFullMasteryStat().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Landmark Progress")
    void OnFullMasterySelectionRequired();

    /**
     * Fires after CommitFullMasteryStat() saves the choice.
     * Blueprint closes the selection modal and refreshes the Lv30 node display.
     *
     * @param ChosenStat  The stat that was saved.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Landmark Progress")
    void OnFullMasteryStatCommitted(EVCharacterStatID ChosenStat);


private:

    /** Cached character for stat access. */
    UPROPERTY()
    TWeakObjectPtr<AVBaseCharacter> CachedCharacter;

    /** Cached class DataAsset. May be null — handled gracefully. */
    UPROPERTY()
    TObjectPtr<UVClassBase> CachedClassBase;

    /** Cached skill tree for Forbidden Technique unlock status. */
    UPROPERTY()
    TWeakObjectPtr<UVSkillTree> CachedSkillTree;

    // ─────────────────────────────────────────────────────────────────────
    // NODE BUILDERS
    // Each function builds the FVLandmarkNodeData for one specific landmark.
    // ─────────────────────────────────────────────────────────────────────

    /** Build the Lv5 Second Weapon Slot node. */
    FVLandmarkNodeData BuildLv5Node(int32 CharLevel) const;

    /** Build the Lv10 Burst Mastery node. */
    FVLandmarkNodeData BuildLv10Node(int32 CharLevel) const;

    /** Build the Lv15 Half-Race Awakening node. */
    FVLandmarkNodeData BuildLv15Node(int32 CharLevel,
                                     UVHalfRaceComponent* RaceComp) const;

    /** Build the Lv20 Class Mastery node. */
    FVLandmarkNodeData BuildLv20Node(int32 CharLevel) const;

    /** Build the Lv25 Forbidden Technique node. */
    FVLandmarkNodeData BuildLv25Node(int32 CharLevel, UVSkillTree* SkillTree) const;

    /** Build the Lv30 Full Mastery node. */
    FVLandmarkNodeData BuildLv30Node(int32 CharLevel,
                                     EVCharacterStatID ChosenStat) const;

    /**
     * Determine landmark status given the character's level and the landmark level.
     * Returns Unlocked, Next (closest locked landmark), or Locked.
     * "Next" is assigned to the lowest locked landmark — only one node is "Next" at a time.
     *
     * @param CharLevel       The character's current level.
     * @param LandmarkLevel   The level this node requires.
     * @param bIsFirstLocked  Set to true by the caller when this is the lowest locked landmark.
     */
    static EVLandmarkStatus ComputeStatus(int32 CharLevel,
                                           int32 LandmarkLevel,
                                           bool bIsFirstLocked);
};
