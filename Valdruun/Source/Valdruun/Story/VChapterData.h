#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VChapterData.generated.h"


/**
 * UVChapterData
 *
 * A DataAsset that defines everything about one story chapter.
 * One asset per chapter (10 total: Prologue through Finale).
 *
 * HOW TO CREATE ASSETS
 * ─────────────────────
 * Right-click in the Content Browser → Miscellaneous → Data Asset → UVChapterData.
 * Suggested names: DA_Chapter_00_Prologue, DA_Chapter_01_RoadBetween, etc.
 * Assign all 10 assets to UVChapterStateMachine::ChapterDataAssets[0..9].
 *
 * CHAPTER INDEX SCHEME
 * ─────────────────────
 * ChapterIndex is 0-based:
 *   0 = Prologue — Firstaria and tutorial
 *   1 = The Road Between
 *   2 = The Depths Beneath
 *   3 = Sky and Shadow
 *   4 = The Ancient Faiths
 *   5 = The Ashen Court
 *   6 = The Frozen Record
 *   7 = The Archon Hunt  (special: requires 6 Archon defeats before advancing)
 *   8 = The Hollow Throne
 *   9 = Finale — The Woven Answer
 *
 * ENEMY SCALING
 * ──────────────
 * EnemyScalingMultiplier should match VGameConstants::ChapterScalingValues[ChapterIndex].
 * The runtime system reads VDifficultySubsystem::GetChapterScalingMultiplier() —
 * this field is a design-time cross-check and display reference, not the live value.
 *
 * ZONE AND NPC UNLOCK BEHAVIOUR
 * ──────────────────────────────
 * UnlockedZones and UnlockedNPCs are informational lists of what becomes available
 * when this chapter starts. Actual zone gating uses VZoneData::RequiredChapter and
 * NPC gating uses UVNPCData::RequiredChapter — both compared against the current
 * chapter in their respective managers. This asset records the designer's intent.
 *
 * GDD reference: § 17 — Main Story Chapters
 * Phase 42 — Chapter State Machine
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVChapterData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * 0-based chapter number (0=Prologue, 9=Finale).
     * Must match the index of this asset in VChapterStateMachine::ChapterDataAssets.
     * Used by VChapterStateMachine to validate the asset array is in order.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|Identity")
    int32 ChapterIndex = 0;

    /**
     * The main title of this chapter, shown on the kingdom name card during the
     * chapter transition cinematic and in save slot metadata.
     * Example: "The Road Between"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|Identity")
    FText ChapterTitle;

    /**
     * The subtitle shown below the chapter title on the kingdom name card.
     * Typically the starting kingdom or story arc description.
     * Example: "Traderna and Fraterna await."
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|Identity")
    FText ChapterSubtitle;


    // ─────────────────────────────────────────────────────────────────────
    // WORLD CONTENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Zone IDs (FNames matching UVZoneData::ZoneID) that become accessible
     * when this chapter begins.
     *
     * These zones have RequiredChapter == ChapterIndex on their VZoneData asset.
     * VZoneManager automatically allows entry when the chapter index is met —
     * this array is the designer's record of which zones that applies to.
     * It is also used in the chapter transition log for debugging.
     *
     * Example: { "Zone_Traderna", "Zone_TradernaOutskirts" }
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|World")
    TArray<FName> UnlockedZones;

    /**
     * NPC IDs (FNames matching UVNPCData::NPCID) that become available
     * when this chapter begins.
     *
     * NPCs have RequiredChapter == ChapterIndex on their UVNPCData asset.
     * VNPCManager's HandleChapterTransition automatically shows/hides them —
     * this array records which NPCs those are for debugging and UI display.
     *
     * Example: { "NPC_Voss", "NPC_Seriva" }
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|World")
    TArray<FName> UnlockedNPCs;

    /**
     * Enemy stat scaling multiplier for this chapter.
     * Should match VGameConstants::ChapterScalingValues[ChapterIndex].
     *
     * This is a design-time reference value — the live runtime multiplier is
     * returned by VDifficultySubsystem::GetChapterScalingMultiplier().
     * Used by the in-game codex or bestiary to show expected enemy strength.
     *
     * Default values by chapter (from VGameConstants.h):
     *   Ch 0 (Prologue)       = 1.00  |  Ch 5 (Ashen Court)   = 1.52
     *   Ch 1 (Road Between)   = 1.10  |  Ch 6 (Frozen Record) = 1.70
     *   Ch 2 (Depths Beneath) = 1.22  |  Ch 7 (Archon Hunt)   = 1.90
     *   Ch 3 (Sky and Shadow) = 1.36  |  Ch 8 (Hollow Throne) = 2.12
     *   Ch 4 (Ancient Faiths) = 1.22  |  Ch 9 (Finale)        = 2.36
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|World",
              meta = (ClampMin = "1.0", ClampMax = "3.0"))
    float EnemyScalingMultiplier = 1.0f;


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER COMPLETION RULES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Quest flags that must ALL be set (non-zero) in VQuestManager before this
     * chapter can be completed and the next chapter can begin.
     *
     * VChapterStateMachine::CheckCompletionFlags() iterates this array and calls
     * VQuestManager::GetFlag(FlagName) for each entry. If any flag returns 0,
     * RequestChapterAdvance() returns false and the transition is blocked.
     *
     * Flag naming convention: "<QuestID>_<Condition>"
     * Examples: { "FinalBossQ_Defeated", "CityAlly_Secured", "KeyItem_Obtained" }
     *
     * Leave empty for chapters with no story gate (e.g. Prologue).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|Completion")
    TArray<FName> RequiredQuestFlags;

    /**
     * The flag written to VQuestManager when this chapter is completed.
     * VChapterStateMachine sets this flag to 1 in step 9 of the transition sequence.
     *
     * Convention: "Chapter<N>_Complete" (e.g. "Chapter3_Complete").
     * Other systems can read this flag via VQuestManager::GetFlag() to check
     * whether a chapter has been cleared (e.g. for NG+ gating or dialogue lines).
     *
     * Must not be NAME_None — VChapterStateMachine logs an error if it is.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|Completion")
    FName CompletionFlag;

    /**
     * If true, an auto-save fires immediately when this chapter is entered.
     * Should always be true for all chapters (GDD § 8 — auto-save on chapter transition).
     * Exposed as an explicit field so the designer can verify the intent in the editor.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Chapter|Completion")
    bool bAutoSaveOnEntry = true;
};
