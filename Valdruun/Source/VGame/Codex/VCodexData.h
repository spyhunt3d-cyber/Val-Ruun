#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "VTypes.h"
#include "VCodexData.generated.h"

// Niagara for the entry-unlock particle effect (consistent with Phase 22 VEnemyData pattern).
class UNiagaraSystem;


/**
 * UVCodexData
 *
 * A DataAsset defining one lore entry in the Codex.
 *
 * WHAT THE CODEX IS
 * ──────────────────
 * The Codex is an in-game encyclopedia that builds as the player explores Valdruun.
 * It is organized into 9 categories covering the kingdoms, races, religions, magic
 * system, Vethran history, Seraphveil truth, companions, Nullrift, and the Archons.
 * Locked entries are visible but show as silhouettes with "???" titles, giving the
 * player a sense of what knowledge they haven't uncovered yet.
 *
 * ASSET NAMING
 * ─────────────
 * DA_Codex_<CategoryAbbrev>_<EntryName>
 * Examples: DA_Codex_KD_Selmyra, DA_Codex_RC_Rimvael, DA_Codex_SV_TheVael-Shar
 *
 * UNLOCK CONDITIONS
 * ─────────────────
 * UnlockCondition is the FName of a quest flag (or CompanionID for companion entries).
 * VCodexManager binds to VQuestManager::OnDecisionFlagChanged and
 * VCompanionManager::OnCompanionRecruited to auto-unlock entries as the player progresses.
 *
 * Suggested UnlockCondition naming conventions:
 *   Kingdom entries:    "Kingdom_Selmyra_Visited"  (set by level trigger on first zone entry)
 *   Race entries:       "Race_Rimvael_Learned"     (set when companion recruited or kingdom visited)
 *   Seraphveil entries: "SeraphveilTruth_Level1"   (set progressively by story flags)
 *   Vethran entries:    "MemStone_01_Played"       (matches VMemoryStoneData::SetsFlag)
 *   Companion entries:  CompanionID directly (e.g. "Keth") — handled by OnCompanionRecruited
 *   Archon entries:     "Ch1_ArchonSelmyra_Defeated", "Ch2_ArchonDurmghal_Defeated", etc.
 *   Nullrift entries:   "NullriftEvent_FirstExposure", "NullAnchor_1_Revealed", etc.
 *
 * SERAPHVEIL PROGRESSIVE UNLOCK
 * ──────────────────────────────
 * The Seraphveil category reveals the truth in layers:
 *   Level 1 (early): They are outsiders who arrived 28 years ago. They offer gifts.
 *   Level 2 (mid):   They are creating Null Anchors. Nullrift is their weapon.
 *   Level 3 (late):  They are the Vael-Shar — the original inhabitants.
 *   Level 4 (true ending): Vothris is not a god. Kael's sacrifice. The third option.
 * Each level is a separate CodexData entry with a progressively higher UnlockCondition flag.
 *
 * GDD reference: § 1 (Vethran), § 3 (Seraphveil), § 4 (Religions), § 5 (Magic)
 * ARCHITECTURE.md ref: § 7 — Codex System
 * Phase 24 — Codex / Lore System
 * Patch H — Codex Category Display Data (display fields below)
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVCodexData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this lore entry.
     * VCodexManager indexes by this FName; it is also what is serialized into the save.
     * Naming convention: "Codex_<CategoryAbbrev>_<EntryName>"
     * Examples: "Codex_KD_Selmyra", "Codex_SV_TheVaelShar", "Codex_TC_Kael"
     * Must be unique across all entries — VCodexManager warns on duplicate IDs.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry")
    FName EntryID = NAME_None;

    /**
     * Which Codex category this entry belongs to.
     * Determines which tab displays this entry in VCodexWidget.
     * One of the 9 EVCodexCategory values.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry")
    EVCodexCategory Category = EVCodexCategory::Kingdoms;

    /**
     * Entry title shown in the entry list and at the top of the detail view.
     * Locked entries display "???" instead of this title until unlocked.
     * Example: "Selmyra — The Veiled Kingdom", "The Three Religions"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry")
    FText Title;

    /**
     * Full lore text displayed in the detail view when the entry is unlocked.
     * Target length: 100–300 words. Should read like an in-world document —
     * written from the perspective of a Selmyran scholar or Unveiled agent.
     * Locked entries show nothing in the content area (only the locked thumbnail).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry",
              meta = (MultiLine = true))
    FText Content;


    // ─────────────────────────────────────────────────────────────────────
    // UNLOCK GATING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The FName key that triggers this entry's unlock.
     *
     * For most entries: this is a VQuestManager decision flag name.
     *   VCodexManager binds to OnDecisionFlagChanged and unlocks this entry
     *   when the named flag changes to a non-zero value.
     *
     * For companion entries: this is the CompanionID (e.g. "Keth", "Seriva").
     *   VCodexManager binds to OnCompanionRecruited and unlocks this entry
     *   when the companion with a matching ID is recruited.
     *
     * NAME_None means the entry is locked permanently (designer oversight error —
     *   VCodexManager logs a warning for entries with NAME_None UnlockCondition).
     *
     * All category unlock types and their recommended flag patterns:
     *   Kingdom entries:    "Kingdom_Selmyra_Visited" — set by level zone entry trigger
     *   Race entries:       "Race_Rimvael_Learned"    — set by kingdom visit or recruitment
     *   Seraphveil:         "SeraphveilTruth_Level1" through Level4
     *   Magic & Ley Lines:  "Codex_MagicBasics_Given" — from Loomkeeper dialogue
     *   Three Religions:    "Religion_WovenFaith_Learned" — from temple visit
     *   Vethran Age:        matches VMemoryStoneData::SetsFlag (e.g. "MemStone_01_Played")
     *   Companions:         CompanionID directly (e.g. "Keth") — OnCompanionRecruited
     *   Nullrift:           "NullriftEvent_FirstExposure", "NullAnchor_N_Revealed"
     *   Archons:            "Ch1_ArchonSelmyra_Defeated" through "Ch7_KaelDefeated"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry|Unlock")
    FName UnlockCondition = NAME_None;

    /**
     * If true, this entry exists in the Codex list even before unlock,
     * showing as a "???" silhouette that hints at unknown knowledge.
     *
     * If false, the entry does not appear in the list until it is unlocked —
     * it is completely hidden. Use false only for entries whose existence would
     * itself be a spoiler (e.g. the True Ending Seraphveil reveal at Level 4).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry|Unlock")
    bool bIsSecret = false;


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY — Patch H
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Illustration shown in the detail view when the entry is unlocked.
     * Full-color, in the same ukiyo-e-adjacent art style as the rest of the game.
     * Target size: 512×512 or 1024×512 depending on subject.
     * Shown at full opacity when unlocked; the LockedThumbnail is used instead when locked.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry|Display")
    TObjectPtr<UTexture2D> EntryThumbnail = nullptr;

    /**
     * Optional per-entry override for the category header artwork.
     * Shown at the top of the detail view in place of the category's default header.
     * Null = use UVCodexCategoryData::CategoryHeaderArt (common case).
     * Use for entries that deserve unique header art (e.g. the Archon boss profiles).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry|Display")
    TObjectPtr<UTexture2D> CategoryHeaderArt = nullptr;

    /**
     * Blurred or silhouette version of EntryThumbnail shown when the entry is locked.
     * Used in place of EntryThumbnail in the entry list and detail view for locked state.
     * If null and entry is locked, the widget falls back to a generic "locked" placeholder.
     * Target size: matches EntryThumbnail.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry|Display")
    TObjectPtr<UTexture2D> LockedThumbnail = nullptr;

    /**
     * Niagara particle effect played on the entry thumbnail when this entry is unlocked.
     * A brief unlock flash / revelation effect — matches the unlock animation type.
     * Null = no particle effect on unlock (default for most common entries).
     * Use for important entries like Seraphveil revelations and Archon defeats.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Entry|Display")
    TObjectPtr<UNiagaraSystem> UnlockParticleSystem = nullptr;
};
