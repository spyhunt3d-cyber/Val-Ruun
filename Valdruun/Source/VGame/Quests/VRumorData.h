#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VRumorData.generated.h"

/**
 * UVRumorData
 *
 * A DataAsset that defines one rumor fragment posted to a city's Rumor Board.
 *
 * RUMOR BOARD OVERVIEW (GDD § 18)
 * ─────────────────────────────────
 * Each city with a Guild Post has a Rumor Board — a notice board separate from
 * the commission board. Rumors are vague lore fragments (not quests). The player
 * reads them by interacting with the board. Collecting three rumors on the same
 * Topic unlocks a Hidden Quest Chain for that topic.
 *
 * TOPICS AND HIDDEN QUEST CHAINS
 * ────────────────────────────────
 * Topic is a grouping FName (e.g. "VeilboundInfiltration", "FoxfenClan").
 * VRumorBoard counts read rumors per topic. When RumorTopicUnlockThreshold (3)
 * is reached, it sets the UnlocksQuestFlag of the triggering rumor — which the
 * quest system picks up to start the Hidden Quest Chain. Hidden quests never
 * appear on the main quest board; they are available only through rumor collection.
 *
 * CHAPTER GATING
 * ───────────────
 * RequiredChapter prevents spoiler rumors from appearing before the story reaches
 * that chapter. VRumorBoard filters board contents by current chapter index.
 *
 * CREATION
 * ─────────
 * Create one DataAsset per rumor (e.g. DA_Rumor_FoxfenJungle_01).
 * Assign to city boards in Blueprint via VRumorBoard::SetCityBoard().
 *
 * GDD reference: § 18 — Guild System (Rumor Board subsection)
 * Phase 54
 */
UCLASS(BlueprintType)
class VGAME_API UVRumorData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this rumor.
     * Convention: "Topic_CityID_Index" (e.g. "FoxfenClan_Maulvast_01").
     * Must be unique across all rumor DataAssets — VRumorBoard uses this
     * as the key in ReadRumorIDs to track which rumors the player has read.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName RumorID;

    /**
     * Which city's Rumor Board this rumor belongs to.
     * Must match a key from VCityIDs namespace (e.g. "Maulvast", "Fraterna").
     * VRumorBoard groups boards by CityID — this field is for designer reference
     * and validation; placement on the board is controlled via SetCityBoard().
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName CityID;

    /**
     * The rumor text shown to the player.
     * Must be deliberately vague — a lore fragment, an overheard snippet, a note.
     * Never describes the hidden quest directly; hints at it obliquely.
     * Localized via FText.
     *
     * Example: "Foxfen scouts were seen near the deep jungle ridge — they don't
     *           venture that far unless something has changed."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText RumorText;


    // ─────────────────────────────────────────────────────────────────────
    // TOPIC AND UNLOCK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Groups this rumor with others of the same subject.
     * When the player reads RumorTopicUnlockThreshold (3) rumors with the
     * same Topic, VRumorBoard triggers the Hidden Quest Chain unlock.
     *
     * Examples: "FoxfenClan", "VeilboundNobility", "NullSanctum", "Driftfall"
     * One topic can span multiple cities — rumors accumulate globally, not per city.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Topic")
    FName Topic;

    /**
     * The decision flag set in VQuestManager when this rumor's Topic threshold
     * is crossed. Gates the Hidden Quest Chain start condition.
     *
     * Example: "HiddenQuest_FoxfenClan_Available" → 1
     *
     * Set to NAME_None for rumors that are not the designated unlock trigger in
     * their topic group (only ONE rumor per topic group needs this set — the last
     * one the player reads that crosses the threshold will fire it).
     * VRumorBoard iterates all read rumors in the topic to find any non-None flag.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Topic")
    FName UnlocksQuestFlag;


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER GATING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The minimum story chapter index (0-based) at which this rumor may appear.
     * VRumorBoard filters out rumors with RequiredChapter > current chapter
     * when calling GetAvailableRumors(). This prevents spoiler content appearing
     * before the player reaches the relevant story moment.
     *
     * 0 = available from the Prologue onward (default).
     * 5 = only available from Chapter 5 (The Ashen Court) onward.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gating",
              meta = (ClampMin = "0", ClampMax = "9"))
    int32 RequiredChapter = 0;
};
