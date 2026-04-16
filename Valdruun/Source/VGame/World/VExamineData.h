#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VExamineData.generated.h"

/**
 * UVExamineData
 * Read-only data asset attached to every VExamineSystem actor in the world.
 * Stores the text content, chapter gate, and optional companion comment for one examine point.
 *
 * Usage:
 *   1. Create DA_Examine_<LocationID> in Content/Data/World/Examine/.
 *   2. Assign to BP_VExamineSystem::ExamineData.
 *   3. Set ExamineID matching the DA name for save/tracking lookup.
 *
 * Chapter numbering follows VChapterStateMachine (0=Prologue, 9=Finale).
 * RequiredChapter=0 means the examine is visible from the very start of the game.
 */
UCLASS(BlueprintType)
class VGAME_API UVExamineData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ------------------------------------------------------------------
    // Identity
    // ------------------------------------------------------------------

    /** Unique ID for this examine point — used for tracking/save and lookup. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine|Identity")
    FName ExamineID = NAME_None;

    // ------------------------------------------------------------------
    // Main content
    // ------------------------------------------------------------------

    /** The lore/flavour text displayed when the player examines this object. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine|Content")
    FText ExamineText;

    /**
     * Minimum chapter index required to interact with this examine point (0 = always visible).
     * Examine points hidden below this chapter show no interact prompt.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine|Content",
        meta = (ClampMin = "0", ClampMax = "9"))
    int32 RequiredChapter = 0;

    // ------------------------------------------------------------------
    // Alternate text (story-gated variant)
    // ------------------------------------------------------------------

    /**
     * Optional alternate text shown when AlternateRequiredFlag is set.
     * Example: post-boss ruins show different description after the boss is defeated.
     * Leave blank if no alternate variant needed.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine|Alternate",
        meta = (MultiLine = true))
    FText AlternateText;

    /**
     * Quest/decision flag that enables AlternateText.
     * NAME_None = no alternate variant (ExamineText always shown).
     * VQuestManager::GetFlag(AlternateRequiredFlag) != 0 activates the alternate.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine|Alternate")
    FName AlternateRequiredFlag = NAME_None;

    // ------------------------------------------------------------------
    // Companion comment
    // ------------------------------------------------------------------

    /**
     * Companion who may comment on this examine point.
     * NAME_None = no companion comment for this point.
     * Must be in the active party for the comment to appear.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine|Companion")
    FName CompanionCommentCompanionID = NAME_None;

    /**
     * The companion's comment line shown below the main examine text.
     * Only displayed when CompanionCommentCompanionID is in the active party.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine|Companion")
    FText CompanionCommentText;
};
