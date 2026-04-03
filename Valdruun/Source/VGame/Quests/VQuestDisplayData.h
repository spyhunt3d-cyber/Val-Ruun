#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

// UTexture2D — used for quest icon, quest-giver portrait, and category icon.
#include "Engine/Texture2D.h"

#include "VQuestDisplayData.generated.h"


/**
 * UVQuestDisplayData
 *
 * A DataAsset that holds the visual presentation properties for one quest
 * as shown in the Guild Post board, the Quest Log screen, and the world map
 * quest markers.
 *
 * CREATE ONE ASSET PER QUEST in the Content Browser:
 *   DA_QuestDisplay_TheMissingMiller, DA_QuestDisplay_AshbornContract, etc.
 * The QuestID must match the QuestID in the corresponding UVQuestData asset.
 *
 * HOW IT IS USED
 * ───────────────
 * VGuildPostWidget looks up a UVQuestDisplayData by QuestID to populate each
 * commission board row with the correct icon, star rating, and reward preview.
 * The Quest Log widget uses QuestGiverPortrait and DifficultyStars to decorate
 * the quest detail pane.
 *
 * SEPARATION OF CONCERNS
 * ───────────────────────
 * UVQuestData (existing) holds runtime quest logic — objectives, prerequisites,
 * flags, and rewards. UVQuestDisplayData holds VISUAL presentation only.
 * Keeping them separate means quest logic can be tweaked without touching art,
 * and vice versa. They share only the QuestID as a linking key.
 *
 * ALL FIELDS ARE FILLED IN THE UE5 EDITOR BY BRENDEN.
 *
 * GDD reference:       § 8 — Guild Post / Commission Board
 * ARCHITECTURE.md ref: § 6 — VGuildPost
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVQuestDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY (links to UVQuestData)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Must match the QuestID on the corresponding UVQuestData asset exactly.
     * This is the key VGuildPostWidget uses to pair display data with quest logic.
     * Convention: snake_case, no spaces. Example: "missing_miller", "ashborn_contract"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName QuestID;


    // ─────────────────────────────────────────────────────────────────────
    // ICONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The main icon displayed on the Guild Post board row for this quest.
     * Should be 64×64 px. Shown alongside the quest name and star rating.
     * Use a silhouette style that hints at the quest's theme without spoiling it.
     * Examples: dagger icon for assassination, scroll for investigation, chest for retrieval.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icons")
    TObjectPtr<UTexture2D> QuestIcon;

    /**
     * Small icon representing the quest's category on the board.
     * Displayed as a color-coded badge on the board row (bottom-right of QuestIcon).
     * Categories map to commission tiers: Iron / Bronze / Silver / Gold / Black Mark.
     * Size: 32×32 px. Use the matching tier-color badge from the UI kit.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icons")
    TObjectPtr<UTexture2D> CategoryIcon;

    /**
     * Portrait of the NPC or faction that gave this quest.
     * Displayed in the Quest Log detail pane beside the quest description.
     * 128×128 px, cropped to face. Null for anonymous commissions (use a hooded figure).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icons")
    TObjectPtr<UTexture2D> QuestGiverPortrait;


    // ─────────────────────────────────────────────────────────────────────
    // RATING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Difficulty rating from 1 to 3 stars, shown as filled stars on the board row.
     * 1 = straightforward (Iron/Bronze tier quests)
     * 2 = moderate challenge (Silver tier, multi-step quests)
     * 3 = high difficulty (Gold/Black Mark tier, boss or dungeon required)
     * This is a designer hint — it does not affect any gameplay mechanics.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rating",
        meta = (ClampMin = "1", ClampMax = "3"))
    int32 DifficultyStars = 1;


    // ─────────────────────────────────────────────────────────────────────
    // REWARD PREVIEW
    // ─────────────────────────────────────────────────────────────────────

    /**
     * A short summary of the quest's rewards shown on the commission board
     * before the player accepts it. Does not need to list every reward —
     * just the headline (gold amount, mark count, or notable item).
     * Keep under 50 characters to fit the board row layout.
     * Examples: "800G + 2 Unveiled Marks", "1,200G + Rare Recipe"
     *
     * Actual rewards are defined in UVQuestData::Rewards — this text is
     * purely a preview teaser for the board UI.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reward Preview",
        meta = (MultiLine = false))
    FText RewardPreviewText;
};
