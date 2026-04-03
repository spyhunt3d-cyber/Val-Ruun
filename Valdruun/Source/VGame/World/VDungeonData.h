#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Items/VItemData.h"           // UVItemData — guaranteed boss reward item
#include "Spawning/VEncounterData.h"   // UVEncounterData — boss fight definition
#include "VDungeonData.generated.h"


/**
 * UVDungeonData
 *
 * A DataAsset that defines one dungeon in Valdruun — its structure, expected
 * collectibles, boss encounter reference, and puzzle requirements.
 *
 * DUNGEON STRUCTURE (GDD § 9.1)
 * ───────────────────────────────
 * Every dungeon follows a 3-zone template (Entry → Mid → Boss). ZoneCount
 * defaults to 3 and should not be changed unless the design explicitly adds
 * a 4th zone. The VDungeonZone actors placed in the level are what define the
 * actual walkable areas; this DataAsset is the descriptor VDungeonManager reads
 * to know what a dungeon is supposed to contain.
 *
 * COLLECTIBLES (GDD § 9.1)
 * ─────────────────────────
 * Every dungeon must contain:
 *   • 1+ Memory Stone  (MemoryStoneIDs)
 *   • 1 hidden chest   (HiddenChestCount)
 *   • 1 optional elite encounter (EliteEncounterCount)
 *   • 1 internal Ley Beacon checkpoint
 *
 * THE NINE DUNGEONS (GDD § 14)
 * ──────────────────────────────
 * Create one DA_Dungeon_* asset per dungeon in the UE5 editor:
 *
 *   DA_Dungeon_VethkarrUnderice    — Rimvael (Ice)     Ch.6 — Archon Valdris
 *   DA_Dungeon_DriftfallSpire      — Aethori (Air)     Ch.3 — Archon Syreth
 *   DA_Dungeon_SunkenWound         — MarenCourt (Water) Ch.2 — The Deep Regent's Shadow
 *   DA_Dungeon_CinderhollowVaults  — Embral (Fire)     Ch.5 — Archon Kael
 *   DA_Dungeon_RingSeven           — Durmghal (Earth)  Ch.2 — Archon Morruth
 *   DA_Dungeon_WitheringGrove      — Lumaveth (Light)  Ch.4 — Verdanis-Hollow
 *   DA_Dungeon_MirroredDeep        — Noxvael (Shadow)  Ch.8 — The Unlit Monarch
 *   DA_Dungeon_PridefieldGrounds   — Ferakhul          Ch.4 — The Void Herald (EX preview)
 *   DA_Dungeon_UndercryptFraterna  — Selmyra           Ch.8 — Null-Crowned Aspirant
 *
 * NULLRIFT PUZZLE FLAG (GDD § 9.3)
 * ──────────────────────────────────
 * Set bNullriftPuzzleRequired = true on dungeons that contain a Null Labyrinth,
 * Resonance Chamber, or Seal Lock requiring a Resonance Disc:
 *   • VethkarrUnderice  (Resonance Disc + Seal Lock)
 *   • CinderhollowVaults (Resonance puzzle, Quest 4 "Into the Hush")
 *   • RingSeven          (Null Labyrinth — all elemental magic misfires)
 *   • MirroredDeep       (Mirror Test — copy uses your own abilities)
 *
 * GDD reference: § 9 — Dungeon Design Standards, § 14 — Dungeon Zones & Bosses
 * Phase 37 — Dungeon Manager
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVDungeonData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique FName key for this dungeon.
     * VDungeonManager uses this to look up and store per-dungeon progress.
     * Must match the DungeonID set on the AVDungeonZone actors placed in the level.
     *
     * Convention: use the dungeon's proper name, no spaces.
     * Examples: "VethkarrUnderice", "RingSeven", "UndercryptFraterna"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Identity")
    FName DungeonID = NAME_None;

    /**
     * Human-readable name displayed in the HUD zone header and fast-travel screen.
     * Example: "Vethkarr Underice", "Ring Seven", "The Undercroft of Fraterna"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Identity")
    FText DungeonName;

    /**
     * Short subtitle shown under the dungeon name on the zone transition card.
     * Should evoke the dungeon's atmosphere or faction connection.
     * Example: "Sealed Beneath the Glacier", "Where the Null Gate Waits"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Identity")
    FText DungeonSubtitle;


    // ─────────────────────────────────────────────────────────────────────
    // STRUCTURE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Number of zones in this dungeon. Per GDD § 9.1, every dungeon has exactly
     * 3 zones: Entry, Mid, and Boss. This field exists for query convenience
     * and future-proofing; do not change it from 3 without explicit design approval.
     * (VGameConstants::DungeonZoneCount == 3 is the authoritative constant.)
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Structure",
        meta = (ClampMin = "1", ClampMax = "10"))
    int32 ZoneCount = 3;

    /**
     * The encounter data for the dungeon's boss fight (final zone boss).
     * Set this to the DA_Encounter_* asset for the boss (e.g. DA_Encounter_ArchonValdris).
     * VDungeonManager checks this reference when NotifyBossDefeated() is called
     * so it can set the correct quest flag.
     *
     * Null = no structured boss fight (e.g. MirroredDeep where Voryn is an alliance,
     * not a defeat). VDungeonManager handles null gracefully.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Structure")
    TObjectPtr<UVEncounterData> BossEncounter;

    /**
     * The minimum story chapter required to enter this dungeon.
     * VZoneManager enforces this via VZoneData::RequiredChapter — this field
     * mirrors that value for convenience so VDungeonManager can validate without
     * going back to VZoneManager for every query.
     *
     * 0 = accessible from the start (no chapter gate).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Structure",
        meta = (ClampMin = "0", ClampMax = "10"))
    int32 RequiredChapter = 0;


    // ─────────────────────────────────────────────────────────────────────
    // COLLECTIBLES (GDD § 9.1 — mandatory contents per dungeon)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * IDs of all Memory Stones found in this dungeon.
     * Every dungeon contains at least one Memory Stone (GDD § 9.1).
     * MemoryStoneIDs match rows in the DT_MemoryStones DataTable (Phase 48).
     * VDungeonManager uses this list to track which stones have been collected
     * and to verify that all have been found during post-dungeon achievement checks.
     *
     * Example: { "MemStone_VethkarrEngineer", "MemStone_VethkarrWarrant" }
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Collectibles")
    TArray<FName> MemoryStoneIDs;

    /**
     * How many hidden chests exist in this dungeon (minimum 1 per GDD § 9.1).
     * Hidden chests are off the critical path — they require exploration to find.
     * VDungeonManager tracks which chests have been opened via NotifyChestOpened()
     * so the "chest opened" state persists on re-entry.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Collectibles",
        meta = (ClampMin = "0"))
    int32 HiddenChestCount = 1;

    /**
     * How many optional elite encounters exist in this dungeon (minimum 1 per GDD § 9.1).
     * Elite encounters are not required for dungeon progression — they reward
     * bonus loot and guild Unveiled Marks. VDungeonManager tracks cleared elites
     * so they stay defeated on re-entry.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Collectibles",
        meta = (ClampMin = "0"))
    int32 EliteEncounterCount = 1;


    // ─────────────────────────────────────────────────────────────────────
    // PUZZLE (GDD § 9.3)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if this dungeon contains a Null Labyrinth, Resonance Chamber, or
     * Seal Lock puzzle that requires a Resonance Disc or special navigation
     * (GDD § 9.3). VDungeonManager uses this to set "NullPuzzleRequired_<DungeonID>"
     * as a quest flag so future systems can gate Null Anchor progress on puzzle completion.
     *
     * Dungeons requiring this flag:
     *   • VethkarrUnderice  (Resonance Disc Seal Lock)
     *   • CinderhollowVaults (Resonance Disc puzzle for Null Anchor)
     *   • RingSeven          (Null Labyrinth — elemental magic misfires)
     *   • MirroredDeep       (Mirror Test — copy uses your own abilities)
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Puzzle")
    bool bNullriftPuzzleRequired = false;


    // ─────────────────────────────────────────────────────────────────────
    // REWARDS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The guaranteed unique item dropped by the dungeon boss (GDD § 9.2).
     * Every boss fight guarantees a drop — this is the narrative or mechanical
     * reward for completing the dungeon. Examples:
     *   • VethkarrUnderice → Frozen Sovereign's Writ (key item)
     *   • CinderhollowVaults → Kael's Ember (True Ending critical item)
     *   • RingSeven → Null Core Shard (Morruth unique)
     *
     * Null means the reward is gold+XP only (valid for dungeons like MirroredDeep
     * where the boss is not defeated — Voryn is an alliance target).
     * Phase 48: This will be cross-referenced with DT_Items for value validation.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dungeon|Rewards")
    TObjectPtr<UVItemData> RewardKeyItem;
};
