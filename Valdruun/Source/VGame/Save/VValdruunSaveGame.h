#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "VTypes.h"
#include "Items/VEnchantmentSystem.h"   // FVEnchantmentSlotIDs (Phase 101)
#include "VValdruunSaveGame.generated.h"


// =============================================================================
// NESTED SAVE DATA STRUCTS
//
// Each struct maps to one subsystem's serializable state.
// VSaveManager populates these from the live subsystems before writing,
// and each subsystem's RestoreFromSaveData() reads from them on load.
// =============================================================================

/**
 * FVActiveQuestSaveData
 *
 * Snapshot of one in-progress quest at save time.
 * Only the QuestID and which objectives have been completed are stored —
 * the full quest definition lives in the DataAsset and is never duplicated.
 */
USTRUCT(BlueprintType)
struct FVActiveQuestSaveData
{
    GENERATED_BODY()

    /** The quest's unique identifier. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FName QuestID;

    /** Which objectives the player has already completed in this quest. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> CompletedObjectiveIDs;
};


/**
 * FVHotbarSaveData
 *
 * Serializes the 4 quick-use hotbar slot assignments for the protagonist (Phase 71).
 * Stored inside FVProtagonistSaveData — hotbar is protagonist-specific, not global.
 * VHotbarComponent::SaveToSaveData() writes this; LoadFromSaveData() reads it.
 *
 * Why TArray (not TMap or TSet):
 *   Order is significant — Slot 0/1/2/3 correspond to visual positions in VHotbarWidget.
 *   TMap would lose ordered-index semantics; TArray preserves them trivially.
 */
USTRUCT(BlueprintType)
struct FVHotbarSaveData
{
    GENERATED_BODY()

    /**
     * Item IDs assigned to each hotbar slot.
     * Always exactly HotbarSlotCount (4) entries after initialization.
     * NAME_None = empty slot (player has not assigned anything there).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> SlotItemIDs;
};


/**
 * FVSoundTestSaveData
 *
 * Tracks which music tracks the player has unlocked for the Sound Test screen.
 * Persists across sessions and NG+ runs (players keep their track history).
 * VSoundTestWidget reads from this; Blueprint populates UnlockedTrackIDs when
 * a new track is first heard (VAudioManager zone music, boss encounter start).
 *
 * Phase 85 — Final Polish Systems
 */
USTRUCT(BlueprintType)
struct FVSoundTestSaveData
{
    GENERATED_BODY()

    /**
     * IDs of all music tracks the player has heard at least once.
     * TArray (not TSet) for USaveGame compatibility.
     * Blueprint deduplicates before adding a new ID.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> UnlockedTrackIDs;

    /**
     * Zone where the player first heard each track.
     * Key = TrackID, Value = ZoneID (FName).
     * Populated by Blueprint alongside UnlockedTrackIDs.
     * Displayed in VSoundTestWidget as "First heard in <Zone>".
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, FName> TrackFirstHeardZone;
};


/**
 * FVPostGameStatsData
 *
 * Running counters for the post-game stats screen (VPostGameStatsWidget).
 * Blueprint increments these during gameplay as events fire (combat end,
 * item purchase, guild quest complete, etc.).
 * VSaveManager serializes the entire struct on save.
 *
 * Stats derivable from other save fields at display time (zone count,
 * NullAnchor count, Memory Stones, etc.) are NOT stored here —
 * VPostGameStatsWidget reads them directly from the appropriate save data.
 *
 * Phase 85 — Final Polish Systems
 */
USTRUCT(BlueprintType)
struct FVPostGameStatsData
{
    GENERATED_BODY()

    // ── Combat ────────────────────────────────────────────────────────────

    /** Total enemies defeated across the run. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalEnemiesDefeated   = 0;
    /** Total Archon bosses defeated. (Out of 7.) */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalArchonsDefeated   = 0;
    /** Highest single chain combo the player achieved. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 HighestComboChain      = 0;
    /** Total null shield breaks landed. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalBreaksLanded      = 0;
    /** Total enemy staggers achieved. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalStaggers          = 0;
    /** Total Burst Phases activated. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalBurstPhases       = 0;
    /** Times the protagonist was downed (HP reached 0). */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TimesProtagonistDowned = 0;

    // ── Economy ───────────────────────────────────────────────────────────

    /** Total gold earned from all sources. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGoldEarned        = 0;
    /** Total gold spent at shops and on upgrades. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGoldSpent         = 0;
    /** Gold value of the most expensive item the player purchased. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 PriciesItemGoldValue   = 0;
    /** ItemID of the most expensive item the player purchased. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") FName PriciesItemID          = NAME_None;
    /** Total items crafted at crafting benches. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalItemsCrafted      = 0;

    // ── Guild ─────────────────────────────────────────────────────────────

    /** Guild quests completed at each tier. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGuildQuestsF      = 0;
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGuildQuestsE      = 0;
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGuildQuestsD      = 0;
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGuildQuestsC      = 0;
    /** Rumors collected from guild boards. */
    UPROPERTY(BlueprintReadWrite, Category = "Save") int32 RumorsCollected        = 0;
};


/**
 * FVProtagonistSaveData
 *
 * All protagonist-specific data that doesn't belong to a shared subsystem.
 * Skills and stats are serialized here. Inventory is in FVInventorySaveData.
 */
USTRUCT(BlueprintType)
struct FVProtagonistSaveData
{
    GENERATED_BODY()

    /** The name the player entered at character creation. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FString CharacterName;

    /** The race chosen on Screen 1 of character creation. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    EVRaceType ChosenRace = EVRaceType::Rimvael;

    /** The half-race variant chosen on Screen 2. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    EVHalfRaceType ChosenHalfRace = EVHalfRaceType::Frostkin;

    /** The class chosen during character creation. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    EVClassType ChosenClass = EVClassType::Ruinedge;

    /**
     * Origin story choice (0–3).
     * Drives starting reputation bonuses set during character creation.
     * 0 = Selmyra Standing +5
     * 1 = Unveiled Rank +1
     * 2 = Ferakhul Standing +5
     * 3 = Maren contact access
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 OriginChoice = 0;

    /**
     * Whether the protagonist is still the shadow figure.
     * True at game start; set to false when character creation completes
     * at the end of Quest 3.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    bool bIsShadow = true;

    /** Current level. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 Level = 1;

    /** Current XP accumulated toward the next level. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    float CurrentXP = 0.0f;

    /** Skill points the player has NOT yet spent. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 SkillPointsAvailable = 0;

    /** Current HP at save time. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    float CurrentHP = 100.0f;

    /** Current MP at save time. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    float CurrentMP = 50.0f;

    /**
     * NodeIDs of every unlocked class skill tree node.
     * Restored via VSkillTree::RestoreUnlockedNodes().
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> UnlockedClassSkillNodeIDs;

    /**
     * NodeIDs of every unlocked weapon skill tree node.
     * Restored via VWeaponSkillTree::RestoreUnlockedNodes().
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> UnlockedWeaponSkillNodeIDs;

    /**
     * ItemID of the weapon in slot 0 (primary — always available).
     * None = no weapon equipped (should not happen in normal gameplay).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FName EquippedWeaponSlot0;

    /**
     * ItemID of the weapon in slot 1 (secondary — unlocks at Level 5).
     * None = slot not yet unlocked or empty.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FName EquippedWeaponSlot1;

    /**
     * The four hotbar slot assignments for quick-use consumables.
     * Written by VHotbarComponent::SaveToSaveData(); restored by LoadFromSaveData().
     * Phase 71 — Hotbar & Control Layout System
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FVHotbarSaveData HotbarData;

    /**
     * Per-DataAsset enhancement levels for weapons and armor.
     * Key   = DataAsset FName (e.g. "DA_Weapon_SilverLongsword").
     * Value = enhancement level (1–5). Assets at level 0 have no entry.
     *
     * Written by UVEquipmentEnhancementSystem::SaveToSaveData();
     * restored by RestoreFromSaveData().
     * Phase 77 — Crafting UI & Equipment Enhancement
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, int32> EquipmentEnhancementLevels;

    /**
     * Directional relationship values between companion pairs.
     * Key   = "SubjectID|ObjectID" (FString, pipe-delimited composite key).
     *         FString used instead of FName because FName is case-insensitive,
     *         which would cause hash collisions for pipe-delimited keys.
     * Value = relationship value in range [RelationshipValueMin, RelationshipValueMax].
     *
     * Only pairs with a non-zero value are stored (zero = Distant, the default).
     * Written/restored by UVCompanionRelationshipManager::SaveToSaveData() /
     * RestoreFromSaveData().
     * Phase 78 - Companion Relationships & Party Reactions
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FString, int32> CompanionRelationshipValues;

    /**
     * Tracks which one-per-playthrough relationship events have already fired.
     * Key   = "SubjectID|ObjectID|EventID" composite string.
     * Value = 1 (fired). Only set entries are stored.
     *
     * Stored as TMap<FString, int32> because TSet is not serializable in USaveGame.
     * VCompanionRelationshipManager converts to TSet<FString> at runtime for O(1)
     * lookup, and back to TMap on save.
     * Phase 78 - Companion Relationships & Party Reactions
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FString, int32> CompanionRelationshipEventFlags;

    /**
     * Per-shop buyback lists persisted across sessions.
     * Key   = ShopID (FName). Value = up to BuybackListMaxSize (10) entries.
     * Populated by UVShopBuybackSystem::SaveToSaveData(); restored by LoadFromSaveData().
     * Cleared on chapter transition (UVShopBuybackSystem::HandleChapterAnnounced).
     * FVBuybackEntry is defined in Economy/VShopBuybackSystem.h.
     *
     * Why TArray<uint8>:
     *   UE5 cannot serialize TMap<FName, TArray<UStruct>> in USaveGame directly
     *   when the inner struct lives in a subsystem header not included here.
     *   VShopBuybackSystem marshals to/from JSON bytes on save/load instead,
     *   stored as a raw byte array. VShopBuybackSystem::SaveToSaveData() writes
     *   the serialized blob; LoadFromSaveData() deserializes it.
     *   This avoids a circular include between VValdruunSaveGame.h and
     *   Economy/VShopBuybackSystem.h.
     *
     * Phase 84 — Inventory & Shop Completion
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<uint8> BuybackDataBlob;

    /**
     * Zone IDs the party has visited for the first time this playthrough.
     * Used by VCompanionObservationSystem to gate ZoneFirstVisit observations.
     *
     * Stored as TArray because TSet is not serializable in USaveGame.
     * Converted to TSet<FName> at runtime inside RestoreFirstVisitedZones().
     * Phase 78 - Companion Relationships & Party Reactions
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> FirstTimeZonesVisited;

    /**
     * Music tracks the player has heard, keyed by TrackID.
     * Persists across NG+ runs — once heard, always shown in Sound Test.
     * Populated by Blueprint during gameplay; read by VSoundTestWidget.
     * Phase 85 — Final Polish Systems
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FVSoundTestSaveData SoundTestData;

    /**
     * Running counters for the post-game stats display screen.
     * Blueprint increments these during gameplay.
     * Reset by VNewGamePlusManager at NG+ start for a fresh counter history.
     * Phase 85 — Final Polish Systems
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FVPostGameStatsData PostGameStats;

    /**
     * The permanent stat bonus the player chose at Level 30 (Lv30 Full Mastery).
     * GDD § 5 — Progression: at Level 30 the protagonist permanently picks one stat
     * for an S-tier boost (+10% ATK/DEF/MAG/RES/SPD or +15% MaxHP/MaxMP).
     * Default = None (choice not yet made — player is below Level 30 or haven't
     * confirmed the screen).
     * The actual stat modifier is applied by VExperienceManager when the choice is confirmed.
     * Phase 95 — Lv30 Mastery Stat Choice
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    EVMasteryStatChoice SelectedMasteryBonus = EVMasteryStatChoice::None;
};


/**
 * FVCompanionSaveData
 *
 * Per-companion serialized state.
 * One entry per recruited companion, whether active or benched.
 */
USTRUCT(BlueprintType)
struct FVCompanionSaveData
{
    GENERATED_BODY()

    /** The companion's unique FName ID (from VCompanionIDs namespace). */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FName CompanionID;

    /** Current level. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 Level = 1;

    /** Current XP toward next level. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    float CurrentXP = 0.0f;

    /** Current HP at save time (important for saves mid-dungeon). */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    float CurrentHP = 100.0f;

    /** Current MP at save time. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    float CurrentMP = 50.0f;

    /** Skill points this companion has NOT yet spent. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 SkillPointsAvailable = 0;

    /**
     * Unlocked skill node IDs for this companion's class skill tree.
     * Companions have fixed classes — this maps to their single VSkillTree.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> UnlockedSkillNodeIDs;

    /** Weapon in slot 0. Companions always have at least one weapon equipped. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FName EquippedWeaponSlot0;

    /** Weapon in slot 1. None = not yet unlocked (requires Level 5). */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FName EquippedWeaponSlot1;
};


/**
 * FVInventorySaveData
 *
 * The protagonist's full inventory state.
 * Serialized from VInventoryComponent. Companions do not have separate
 * inventories — items are always in the protagonist's shared pool.
 */
USTRUCT(BlueprintType)
struct FVInventorySaveData
{
    GENERATED_BODY()

    /**
     * All item stacks. Key = ItemID, Value = count.
     * Includes consumables, materials, key items, and lore items.
     * Weapon definitions are referenced separately via EquippedWeapon fields.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, int32> ItemStacks;

    /** Gold at save time. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 Gold = 0;

    /** Unveiled Marks (guild currency) at save time. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 UnveiledMarks = 0;

    /**
     * Per-NPC favor values (0–100).
     * Key = NPCID (FName). Value = favor score.
     * Stored here because favor is managed by VInventoryComponent.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, int32> FavorValues;
};


/**
 * FVWorldSaveData
 *
 * World-level persistent state that does not belong to any single character.
 * Covers Nullrift levels, time of day, Waystone charges, and weather state.
 */
USTRUCT(BlueprintType)
struct FVWorldSaveData
{
    GENERATED_BODY()

    /**
     * Nullrift corruption level per zone (0.0–1.0).
     * Key = ZoneID (FName). Value = corruption level.
     * Serialized from VLeyLineSubsystem.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, float> ZoneNullriftLevels;

    /**
     * Normalized time of day at save time (0.0 = midnight, 0.5 = noon).
     * Restored by VTimeSubsystem::SetTimeOfDay() on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    float TimeOfDay = 0.333f;   // Default: start of Day (morning)

    /** How many in-game days have elapsed. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 DayNumber = 1;

    /**
     * Waystone beacons the player has activated.
     * Serialized from VWaystoneSubsystem::UnlockedBeacons.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> UnlockedBeaconIDs;

    /**
     * Current Waystone charge count at save time.
     * Charges restore on inn rest — save captures mid-travel state.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 CurrentWaystoneCharges = 6;

    /**
     * Maximum Waystone charge cap.
     * 6 by default, upgradeable to 10 via Vethran artifact.
     * Saved so VSaveManager knows if the upgrade was applied.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 MaxWaystoneCharges = 6;

    /**
     * Memory Stones collected by the player (31 total in the game).
     * Key = Stone ID (FName). Tracked for lore log and achievement.
     * UVMemoryStoneManager serializes CollectedStones TSet into this array.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> MemoryStonesCollected;

    /**
     * Memory Stones the player has played back at least once.
     * Used by the gallery to show or hide the UnplayedIndicatorIcon glow.
     * A stone can be collected without being played (player sees the icon).
     * Once played, the glow disappears permanently.
     * UVMemoryStoneManager serializes PlayedStones TSet into this array (Phase 23).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> MemoryStonesPlayed;

    /**
     * How many Resonance Discs the player has found.
     * Discs are consumables in a sense — they can be spent but finding them
     * is tracked separately for the Vethran lore achievement.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 ResonanceDiscsFound = 0;

    // ── Phase 91 additions ────────────────────────────────────────────────

    /**
     * Zone IDs the player has visited this playthrough.
     * Restored into VZoneManager::RestoreFromSaveData() on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> VisitedZoneIDs;

    /**
     * The zone the player was in at save time.
     * Passed as SavedCurrentZoneID to VZoneManager::RestoreFromSaveData().
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FName CurrentZoneID = NAME_None;

    /**
     * Boss IDs defeated this playthrough.
     * Restored into VPostBossWorldState on load so world-state changes persist.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> DefeatedBossIDs;

    /**
     * Maps ZoneID → BossID for post-boss world state changes.
     * Written by VPostBossWorldState::SaveToSaveData() before writing.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, FName> ZoneBossMap;

    /**
     * Veilbound NPCs the player has exposed this playthrough.
     * Restored into VVeilboundDetectionSystem::RestoreFromSaveData() on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> ExposedVeilboundIDs;

    /**
     * Per-zone weather state.
     * Value = uint8 cast of EVWeatherType (same uint8 pattern as RegionRevealStates).
     * TMap<FName, EVWeatherType> cannot be serialized directly by USaveGame.
     * VWeatherSystem::RestoreFromSaveData() expects the enum; VSaveManager casts on both sides.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, uint8> ZoneWeather;
};


/**
 * FVCraftingSaveData
 *
 * Crafting progression: learned recipes and discipline levels.
 * Serialized from VCraftingSystem.
 */
USTRUCT(BlueprintType)
struct FVCraftingSaveData
{
    GENERATED_BODY()

    /**
     * RecipeIDs the player has learned.
     * VSaveManager uses these to call LearnRecipe() on each DataAsset
     * after resolving the DataAsset by ID from the asset registry.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> KnownRecipeIDs;

    /** Blacksmithing discipline level (1–5). */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 BlacksmithingLevel = 1;

    /** Alchemical Brewing discipline level (1–5). */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 AlchemyLevel = 1;

    /** Enchanting discipline level (1–5). */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    int32 EnchantingLevel = 1;
};


/**
 * FVEnchantmentSaveData
 *
 * Applied enchantments for all player-owned equipment items.
 * Serialized from VEnchantmentSystem. Keyed by item key (weapon DataAsset FName
 * or armor ItemID), value is the ordered list of applied enchantment IDs.
 *
 * Phase 101 — Enchantment Slot System
 */
USTRUCT(BlueprintType)
struct FVEnchantmentSaveData
{
    GENERATED_BODY()

    /**
     * Maps ItemKey → FVEnchantmentSlotIDs (wrapper around TArray<FName>).
     * ItemKey = UVWeaponData::GetFName() for weapons, UVArmorData::ItemID for armor.
     * UHT does not allow TArray as a TMap value — FVEnchantmentSlotIDs wraps it.
     * Empty on new game.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, FVEnchantmentSlotIDs> EnchantedItems;
};


/**
 * FVSettingsSaveData
 *
 * All player-configurable settings. Serialized as part of each save slot so
 * difficulty and accessibility preferences travel with the save file.
 *
 * SETTINGS CATEGORIES
 * ────────────────────
 * Difficulty       — EVDifficulty; changeable at any inn, any time (GDD § 4.1)
 * Colorblind mode  — 3 types: Protanopia, Deuteranopia, Tritanopia (GDD § 13)
 * Text size        — 4 options mapping to 80/100/120/150% scale (GDD § 13)
 * Subtitles        — on by default for accessibility
 * Reduced FX       — removes Burst Phase screen flashes and crit-hit flashes (GDD § 13)
 * Day length       — real minutes per in-game day; Short=24min, Normal=48min, Long=72min
 *
 * VValdruunGameInstance caches these as CurrentSettings and applies them at
 * runtime. On load, VSaveManager extracts this struct and passes it to
 * VValdruunGameInstance::ApplySettings().
 */
USTRUCT(BlueprintType)
struct FVSettingsSaveData
{
    GENERATED_BODY()

    /**
     * Active difficulty setting.
     * Default: The Unveiled (Normal). Changeable at any inn without penalty.
     * Written here AND to VDifficultySubsystem — this struct is the save-time
     * snapshot; the subsystem holds the live value.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings")
    EVDifficulty Difficulty = EVDifficulty::Unveiled;

    /**
     * Colorblind display mode.
     * When not None, all color-coded elements (Null Shield gems, element icons,
     * status effect indicators) switch to colorblind-safe palettes.
     * Applied via Material Parameter Collection on settings load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings")
    EVColorblindMode ColorblindMode = EVColorblindMode::None;

    /**
     * Text size scaling tier.
     * Small=0.80× | Normal=1.00× | Large=1.20× | ExtraLarge=1.50×
     * Applied via VValdruunGameInstance::GetTextSizeMultiplier() by all UMG widgets.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings")
    EVTextSize TextSize = EVTextSize::Normal;

    /**
     * Whether subtitles are shown on all voiced lines.
     * Default true (on) for accessibility compliance.
     * All subtitles include speaker identification tags (GDD § 13).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings")
    bool bSubtitlesEnabled = true;

    /**
     * When true, removes screen flash from Burst Phase start/end and critical hits.
     * Helps players sensitive to rapid flashing light (GDD § 13).
     * Checked by VHUD before firing the burst overlay animation.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings")
    bool bReducedVisualEffects = false;

    /**
     * How many real-world minutes make one in-game day.
     * Valid values: DayLengthShortMinutes (24) | DayLengthNormalMinutes (48) | DayLengthLongMinutes (72).
     * VTimeSubsystem reads VValdruunGameInstance::GetDayLengthSeconds() at runtime.
     * Default 48 matches ValdruunConstants::RealSecondsPerGameDay (2880s).
     * (GDD § 6 originally specified 12/24/36; updated to 24/48/72 after playtesting.)
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings")
    int32 DayLengthMinutes = 48;

    /**
     * Whether dialogue lines advance automatically after a delay (no player input required).
     * Applies only to linear nodes (NPC-only lines). Choice nodes always wait for input.
     * Default false — players must press Confirm to advance dialogue by default.
     * VDialogueWidget reads this to enable/disable its auto-advance countdown timer.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings|Dialogue")
    bool bDialogueAutoAdvance = false;

    /**
     * How many seconds before a linear dialogue node auto-advances when bDialogueAutoAdvance is on.
     * Matches ValdruunConstants::DialogueAutoAdvanceSeconds.
     * Stored here so the player can adjust it via the settings screen in a later patch.
     * Default: 3.0 seconds — enough time to read a typical NPC line aloud.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings|Dialogue")
    float DialogueAutoAdvanceSeconds = 3.0f;

    // ── Phase 33 — Combat Turn Order + Skill Preview ──────────────────────

    /**
     * When true, hovering a skill in the combat skill menu shows the projected
     * outcome panel (estimated damage, shield interactions, status effects).
     * Default true. Veterans who find the numbers distracting can disable this.
     * Gated by VSettingsWidget → Gameplay → "Show skill outcome preview".
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings|Combat")
    bool bShowSkillOutcomePreview = true;

    // ── Phase 33 Patch B — Game Speed Multiplier ──────────────────────────

    /**
     * Speed multiplier for combat turn transitions and enemy action delays.
     * Valid values: 1.0 / 1.5 / 2.0 / 3.0 (ValdruunConstants::GameSpeed* consts).
     * Default 1.0 — normal speed.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings|Speed")
    float SavedCombatSpeed = 1.0f;

    /**
     * Speed multiplier for dialogue text scrolling and auto-advance timer.
     * Valid values: 1.0 / 1.5 / 2.0 / 0.0 (instant — no scroll, press to advance).
     * Default 1.0 — normal speed.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings|Speed")
    float SavedDialogueSpeed = 1.0f;

    /**
     * Speed multiplier for overworld character animations (Spine TimeScale).
     * Valid values: 1.0 / 1.5 / 2.0.
     * Default 1.0 — normal speed.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings|Speed")
    float SavedOverworldSpeed = 1.0f;

    /**
     * Speed multiplier for cinematic panel display duration (TypeB cinematics).
     * Does not affect voice line pitch or subtitle timing.
     * Valid values: 1.0 / 1.5 / 2.0.
     * Default 1.0 — normal speed.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings|Speed")
    float SavedCutsceneSpeed = 1.0f;
};


/**
 * FVDungeonProgressEntry
 *
 * Per-dungeon progress snapshot for one dungeon at save time (Phase 37).
 * Tracks which checkpoints the player has activated, which enemy groups
 * have been cleared, which chests have been opened, which puzzles have been
 * solved, and whether the boss has been defeated.
 *
 * State persists on re-entry — entering a dungeon again after leaving does NOT
 * reset cleared enemies or opened chests (VDungeonManager restores this on load).
 */
USTRUCT(BlueprintType)
struct FVDungeonProgressEntry
{
    GENERATED_BODY()

    /** Unique identifier matching UVDungeonData::DungeonID. */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FName DungeonID;

    /**
     * Checkpoint beacon IDs that have been activated in this dungeon.
     * Ordered — the last entry is the most recently activated beacon.
     * VWaystoneSubsystem holds the persistent fast-travel unlock state;
     * this array mirrors that for restoration after load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> ActivatedCheckpoints;

    /**
     * EncounterIDs of enemy groups cleared this run.
     * Cleared groups do not respawn on re-entry (persisted here).
     * Matches EncounterID fields on FVEnemySpawnEntry in AVDungeonZone.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> ClearedEnemyGroups;

    /**
     * ChestIDs of hidden chests that have been opened.
     * Opened chests remain open on dungeon re-entry.
     * Chest IDs are assigned by the level designer on the chest actors.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> OpenedChests;

    /**
     * PuzzleIDs of puzzles that have been solved.
     * Solved puzzles remain solved on re-entry (doors stay open, seals stay broken).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> PuzzlesSolved;

    /**
     * True if the dungeon's boss has been defeated.
     * VDungeonManager sets this via NotifyBossDefeated() and also writes
     * the "DungeonBossDefeated_<DungeonID>" quest flag for broader query support.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    bool bBossDefeated = false;
};


/**
 * FVDungeonSaveData
 *
 * Container for all per-dungeon progress entries (Phase 37).
 * VDungeonManager::SaveToSaveGame() writes this, LoadFromSaveGame() reads it.
 */
USTRUCT(BlueprintType)
struct FVDungeonSaveData
{
    GENERATED_BODY()

    /**
     * Progress entries for each dungeon the player has interacted with.
     * Only dungeons that have been entered at least once appear here.
     * VDungeonManager indexes these by DungeonID at load time.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FVDungeonProgressEntry> DungeonProgress;
};


/**
 * FVMapRevealSaveData
 *
 * Serializes the world map fog-of-war reveal state (Phase 38).
 * VMapRevealManager writes and reads these fields via GetRevealDataForSave()
 * and RestoreFromSaveData() each save/load cycle.
 *
 * Why uint8 for reveal states:
 *   TMap<FName, EVMapRevealState> cannot be serialized by the UE5 save game
 *   system when the value is a UENUM. Casting to uint8 makes the map serializable
 *   while preserving the three-tier state. VMapRevealManager clamps the values
 *   on load to guard against future enum additions.
 */
USTRUCT(BlueprintType)
struct FVMapRevealSaveData
{
    GENERATED_BODY()

    /**
     * Per-region reveal states. Key = RegionID. Value = uint8 cast of EVMapRevealState.
     *   0 = Unrevealed
     *   1 = PartiallyRevealed
     *   2 = FullyRevealed
     * Regions not present here are implicitly Unrevealed on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, uint8> RegionRevealStates;

    /**
     * RegionIDs the player has purchased from a Cartographer NPC.
     * This is a subset of FullyRevealed regions; tracked separately so Cartographer
     * dialogue can distinguish purchased vs beacon-revealed sections.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> PurchasedRegions;
};


/**
 * FVNullAnchorSaveData
 *
 * Serializes the state of all 9 Null Anchors (Phase 39).
 * VNullAnchorManager writes and reads these fields each save/load cycle.
 * Anchor states drive VLeyLineSubsystem Nullrift levels and the story's
 * path toward The Cascade finale.
 */
USTRUCT(BlueprintType)
struct FVNullAnchorSaveData
{
    GENERATED_BODY()

    /**
     * Per-anchor states. Key = AnchorID (e.g. "Anchor_1"). Value = uint8 cast of EVAnchorState.
     *   0 = Unknown
     *   1 = Located
     *   2 = Discovered
     *   3 = PartiallyWeakened
     *   4 = Destroyed
     * Anchors not present here default to Unknown on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, uint8> AnchorStates;
};


/**
 * FVBestiarySaveData
 *
 * Serializes the player's bestiary progress (Phase 22).
 * Tracks which enemy types have been encountered and how many times
 * each has been defeated. Restored into VBestiaryManager on load.
 */
USTRUCT(BlueprintType)
struct FVBestiarySaveData
{
    GENERATED_BODY()

    /**
     * EnemyIDs of all enemy types the player has encountered at least once.
     * An entry here means the bestiary slot shows the full illustration and
     * lore text rather than a silhouette. Unlocked on first encounter
     * (first time an AVEnemyCharacter with this EnemyID calls BeginPlay).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> UnlockedEnemyIDs;

    /**
     * How many times each enemy type has been defeated this playthrough.
     * Key = EnemyID (FName). Value = total defeat count.
     * Incremented by AVEnemyCharacter::Die() via VBestiaryManager::NotifyEnemyDefeated().
     * Shown as "Defeated: N" in the bestiary detail view.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TMap<FName, int32> DefeatCounts;
};


/**
 * FVCodexSaveData
 *
 * Serializes the player's Codex / Lore Encyclopedia progress (Phase 24).
 * Tracks which lore entries have been unlocked. Restored into VCodexManager on load.
 */
USTRUCT(BlueprintType)
struct FVCodexSaveData
{
    GENERATED_BODY()

    /**
     * EntryIDs of all Codex entries the player has unlocked.
     * An entry here means the full title, content, and illustration are visible
     * in the Codex. Unlocked automatically when associated quest flags fire or
     * when a companion is recruited, or manually via VCodexManager::UnlockEntry().
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> UnlockedEntryIDs;
};


/**
 * FVTutorialSaveData
 *
 * Persists the player's tutorial progress across sessions (Phase 62).
 * Stored as TArray<FName> because USaveGame cannot serialize TSet<FName>.
 * VTutorialManager rebuilds its internal TSets from these arrays on load.
 */
USTRUCT(BlueprintType)
struct FVTutorialSaveData
{
    GENERATED_BODY()

    /**
     * IDs of all Tier 1 and Tier 2 tutorials that have been shown this playthrough.
     * Prevents hints from re-triggering on every session.
     * VTutorialManager converts this to a TSet<FName> for O(1) lookup at runtime.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Tutorial")
    TArray<FName> ShownHintIDs;

    /**
     * IDs of all Tier 3 Tutorial Log entries that have been unlocked.
     * Unlocked entries become readable in the Tutorial Log (pause menu).
     * VTutorialManager converts this to a TSet<FName> for O(1) lookup at runtime.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Tutorial")
    TArray<FName> UnlockedLogEntryIDs;
};


/**
 * FVNewGamePlusSaveData
 *
 * Tracks whether the current save is a New Game+ run and which NG+-exclusive
 * content has been unlocked (Phase 41).
 *
 * WHY uint8 FOR EXCLUSIVE CONTENT
 * ─────────────────────────────────
 * Storing EVNGPlusExclusiveUnlock values directly in a TArray would require
 * VValdruunSaveGame.h to include VNewGamePlusManager.h, which itself includes
 * VValdruunSaveGame.h — a circular dependency. Using TArray<uint8> breaks the
 * cycle. VNewGamePlusManager casts uint8 back to EVNGPlusExclusiveUnlock on load.
 *
 * PERSISTENCE NOTE
 * ─────────────────
 * VNewGamePlusManager::SaveToSaveGame() writes this struct.
 * VNewGamePlusManager::LoadFromSaveGame() reads it.
 * VSaveManager must call both as part of its save/load flow.
 */
USTRUCT(BlueprintType)
struct FVNewGamePlusSaveData
{
    GENERATED_BODY()

    /**
     * True if this is a New Game+ save.
     * Set to true by VNewGamePlusManager::StartNewGamePlus().
     * Never cleared once set — NG+ saves stay NG+ forever.
     */
    UPROPERTY(BlueprintReadWrite, Category = "NewGamePlus")
    bool bIsNewGamePlus = false;

    /**
     * Which NG+ run this is.
     * 0 = standard playthrough (should never appear here with bIsNewGamePlus=true).
     * 1 = first NG+, 2 = second NG+, etc.
     * Incremented each time StartNewGamePlus() is called.
     */
    UPROPERTY(BlueprintReadWrite, Category = "NewGamePlus")
    int32 NGPlusRunNumber = 0;

    /**
     * Which NG+-exclusive content is unlocked for this run.
     * Each entry is the uint8 value of an EVNGPlusExclusiveUnlock enum:
     *   0 = ArchonRematches
     *   1 = HeraldGauntlet
     *   2 = UnveiledArchive
     *   3 = TrueEndingRoute
     * VNewGamePlusManager casts these back to EVNGPlusExclusiveUnlock on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "NewGamePlus")
    TArray<uint8> UnlockedExclusiveContentIDs;
};


// =============================================================================
// MAIN SAVE GAME OBJECT
// =============================================================================

/**
 * UVValdruunSaveGame
 *
 * The serialized game state for one save slot.
 * Inherits from USaveGame — UE5 automatically serializes all UPROPERTY()
 * fields when this object is passed to UGameplayStatics::SaveGameToSlot().
 *
 * SLOT LAYOUT (GDD § 8 / ARCHITECTURE.md § 8)
 * ─────────────────────────────────────────────
 * Slot 0:  SaveSlot_0  (Manual)
 * Slot 1:  SaveSlot_1  (Manual)
 * Slot 2:  SaveSlot_2  (Manual)
 * Auto:    SaveSlot_Auto (Auto-save — overwrites on every auto-save trigger)
 *
 * All slots use UserIndex 0 (single-player game — no multi-account support).
 *
 * AUTO-SAVE TRIGGERS (ARCHITECTURE.md § 8)
 * ──────────────────────────────────────────
 * 1. Chapter transitions
 * 2. Post-boss fight (after reward screen dismissal)
 * 3. First visit to any city (fires once per city, per playthrough)
 * 4. Every 15 real-world minutes (AutoSaveIntervalSeconds = 900)
 *
 * SAVE METADATA
 * ──────────────
 * The slot-select UI displays chapter name, playtime, difficulty, and
 * True Ending eligibility without loading the full save. These fields
 * (CurrentChapter, ChapterDisplayName, PlaytimeSeconds, Difficulty,
 * bTrueEndingEligible) are written alongside the full save state and
 * read first by the slot-select screen.
 *
 * GDD reference:       § 8 — Save/Load System
 * ARCHITECTURE.md ref: § 8 — Save System
 */
UCLASS()
class VGAME_API UVValdruunSaveGame : public USaveGame
{
    GENERATED_BODY()

public:

    UVValdruunSaveGame();


    // ─────────────────────────────────────────────────────────────────────
    // SAVE SLOT METADATA
    // These fields are read by the slot-select screen without needing to
    // load the full save. Keep them cheap to serialize and easy to display.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which story chapter the player was in when this save was written.
     * 0 = Prologue, 1–8 = Chapters 1–8, 9 = Finale.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Meta")
    int32 CurrentChapter = 0;

    /**
     * Human-readable chapter name for the slot-select screen.
     * e.g. "Prologue — The Hearthpost" or "Chapter 3 — Sky and Shadow".
     * Set by VSaveManager from a chapter name table before saving.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Meta")
    FString ChapterDisplayName;

    /** Total in-game playtime in seconds at the moment of this save. */
    UPROPERTY(BlueprintReadWrite, Category = "Meta")
    float PlaytimeSeconds = 0.0f;

    /** Difficulty setting at save time — shown on slot card as icon. */
    UPROPERTY(BlueprintReadWrite, Category = "Meta")
    EVDifficulty Difficulty = EVDifficulty::Unveiled;

    /**
     * Quick-flag: is the player currently on track for the True Ending?
     * Mirrored from VQuestManager::IsTrueEndingEligible() for cheap UI read.
     * The slot-select screen shows a subtle indicator when this is true.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Meta")
    bool bTrueEndingEligible = false;

    /**
     * Quick-flag: does the player have Kael's Ember key item?
     * One of the True Ending requirements. Stored separately for slot display.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Meta")
    bool bKaelsEmberObtained = false;


    // ─────────────────────────────────────────────────────────────────────
    // PROTAGONIST
    // ─────────────────────────────────────────────────────────────────────

    /** All protagonist-specific data (stats, class, skills, equipped weapons). */
    UPROPERTY(BlueprintReadWrite, Category = "Protagonist")
    FVProtagonistSaveData ProtagonistData;


    // ─────────────────────────────────────────────────────────────────────
    // INVENTORY (protagonist's shared pool)
    // ─────────────────────────────────────────────────────────────────────

    /** Item stacks, gold, Unveiled Marks, and per-NPC favor. */
    UPROPERTY(BlueprintReadWrite, Category = "Inventory")
    FVInventorySaveData InventoryData;


    // ─────────────────────────────────────────────────────────────────────
    // COMPANIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Per-companion stats and skill progress for all recruited companions.
     * One entry per recruited companion (active + benched).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Companions")
    TArray<FVCompanionSaveData> CompanionData;

    /**
     * IDs of all companions who have been recruited to the roster.
     * Restored into VCompanionManager::RecruitedCompanions.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Companions")
    TArray<FName> RecruitedCompanionIDs;

    /**
     * IDs of companions in the active party at save time (max 2).
     * Restored into VCompanionManager::ActiveParty.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Companions")
    TArray<FName> ActivePartyIDs;

    /**
     * Per-companion approval values (0–100).
     * Invisible to the player — serialized from VApprovalSystem.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Companions")
    TMap<FName, int32> ApprovalValues;

    /**
     * Campfire/inn-rest scenes that have already been played.
     * Prevents scenes from repeating across sessions.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Companions")
    TArray<FName> PlayedCampfireSceneIDs;

    /**
     * Pet IDs that the player has unlocked (Kenai, Diesel).
     * Restored into VPetFollowerSubsystem::UnlockedPetIDs via ApplySaveData().
     * Empty at game start — pets are unlocked through specific quest triggers.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Companions")
    TArray<FName> UnlockedPetIDs;

    /**
     * Pet IDs currently set to follow the protagonist (at most 2).
     * Restored into VPetFollowerSubsystem::ActivePetIDs via ApplySaveData().
     * Ordered: index 0 → PetSlot0, index 1 → PetSlot1.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Companions")
    TArray<FName> ActivePetIDs;


    // ─────────────────────────────────────────────────────────────────────
    // QUESTS & FLAGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * IDs of all fully completed quests.
     * Restored into VQuestManager::CompletedQuests.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Quests")
    TArray<FName> CompletedQuestIDs;

    /**
     * In-progress quests at save time (ID + completed objectives).
     * Restored by VSaveManager calling VQuestManager::StartQuest() for each,
     * then VQuestManager::CompleteObjective() for each completed objective.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Quests")
    TArray<FVActiveQuestSaveData> ActiveQuestData;

    /**
     * All major story decision flags. The full source of truth for branching.
     * Key = flag FName (use VDecisionFlags namespace constants).
     * Value = int32 — 0 means unset, non-zero means a specific choice was made.
     *
     * THIS IS THE MOST CRITICAL SAVE FIELD. If this is wrong, the story branches wrong.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Quests")
    TMap<FName, int32> DecisionFlags;

    /**
     * Cities the player has visited for the first time.
     * First city visits trigger auto-saves and story acknowledgments.
     * Restored into VQuestManager::FirstCityVisits.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Quests")
    TArray<FName> FirstCityVisitIDs;

    /**
     * Companion personal quest active stages at save time.
     * Key = CompanionID. Value = StageID of the active (uncompleted) stage.
     * Written by iterating VPersonalQuestTracker active companion IDs.
     * Restored into VPersonalQuestTracker::RestoreFromSaveData() on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Quests")
    TMap<FName, FName> PersonalQuestActiveStages;

    /**
     * CompanionIDs whose personal quests are fully complete.
     * Restored into VPersonalQuestTracker::RestoreFromSaveData() on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Quests")
    TArray<FName> PersonalQuestCompleted;

    /**
     * RumorIDs the player has read on the Rumor Board this playthrough.
     * Restored into VRumorBoard::RestoreFromSaveData() on load.
     * Board CONTENTS are not saved — they reset per city visit.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Quests")
    TArray<FName> ReadRumorIDs;


    // ─────────────────────────────────────────────────────────────────────
    // CITY STANDING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Per-city standing values (0–5 mapping to EVStandingLevel).
     * Key = CityID (from VCityIDs namespace). Value = standing int.
     * Restored into VCityStanding.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Standing")
    TMap<FName, int32> CityStandingValues;


    // ─────────────────────────────────────────────────────────────────────
    // GUILD (The Unveiled Network)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Player's Unveiled Rank with the Guild (0–5).
     * Restored into VGuildPost::UnveiledRank.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Guild")
    int32 UnveiledRank = 0;

    /**
     * IDs of guild commissions currently in progress.
     * Restored into VGuildPost::ActiveCommissionIDs.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Guild")
    TArray<FName> ActiveCommissionIDs;

    /**
     * All-time Unveiled Marks accumulated since the start of this playthrough.
     * Managed by VUnveiledRankManager for rank-advancement threshold math.
     * Written by VUnveiledRankManager::GetCumulativeMarksForSave().
     */
    UPROPERTY(BlueprintReadWrite, Category = "Guild")
    int32 CumulativeUnveiledMarks = 0;

    /**
     * Quest completion counts per tier, used by VUnveiledRankManager for rank gating.
     * Key = EVQuestTier cast to int32. Value = completed quest count for that tier.
     * Written by VUnveiledRankManager::GetQuestCountsForSave().
     */
    UPROPERTY(BlueprintReadWrite, Category = "Guild")
    TMap<int32, int32> QuestCountsPerTier;


    // ─────────────────────────────────────────────────────────────────────
    // CRAFTING
    // ─────────────────────────────────────────────────────────────────────

    /** Crafting progression: known recipes and discipline levels. */
    UPROPERTY(BlueprintReadWrite, Category = "Crafting")
    FVCraftingSaveData CraftingData;

    /** Applied enchantments per equipment item. Phase 101. */
    UPROPERTY(BlueprintReadWrite, Category = "Enchantment")
    FVEnchantmentSaveData EnchantmentData;


    // ─────────────────────────────────────────────────────────────────────
    // WORLD STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Nullrift levels per zone, Waystone state, Memory Stones,
     * time of day, and day number.
     */
    UPROPERTY(BlueprintReadWrite, Category = "World")
    FVWorldSaveData WorldData;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER SETTINGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All player-configurable settings: difficulty, colorblind mode, text size,
     * subtitles, reduced visual effects, and day length preference.
     *
     * These travel with the save file so each save slot retains the difficulty
     * and accessibility settings the player used for that playthrough.
     * VValdruunGameInstance::ApplySettings() reads this on load.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Settings")
    FVSettingsSaveData SettingsData;


    // ─────────────────────────────────────────────────────────────────────
    // ACHIEVEMENTS (Phase 21)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * AchievementIDs of every achievement the player has unlocked.
     * Restored into VAchievementManager::UnlockedAchievements on load.
     *
     * Achievements are account-wide on Steam/Xbox/PlayStation — they cannot
     * be revoked once granted even if the save is deleted. This array is
     * the in-save mirror that the achievement menu reads; the platform layer
     * holds the authoritative unlock state.
     *
     * Max entries: ValdruunConstants::AchievementTotalCount (22).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Achievements")
    TArray<FName> UnlockedAchievementIDs;


    // ─────────────────────────────────────────────────────────────────────
    // DUNGEON STATE (Phase 37)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Per-dungeon progress: cleared enemies, opened chests, solved puzzles,
     * activated checkpoints, and boss defeat state for all 9 dungeons.
     *
     * Restored into VDungeonManager via LoadFromSaveGame() on load.
     * Populated by VDungeonManager::SaveToSaveGame() before writing.
     * State persists on dungeon re-entry (enemies don't respawn, chests stay open).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Dungeon")
    FVDungeonSaveData DungeonData;


    // ─────────────────────────────────────────────────────────────────────
    // MAP REVEAL (Phase 38)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * World map fog-of-war state: per-region reveal level and Cartographer purchases.
     * Restored into VMapRevealManager via RestoreFromSaveData() on load.
     * Populated by VMapRevealManager::GetRevealDataForSave() before writing.
     *
     * Region states are stored as uint8 casts of EVMapRevealState to keep the
     * TMap serializable. VMapRevealManager clamps values on load to protect
     * against future enum additions.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Map")
    FVMapRevealSaveData MapRevealData;


    // ─────────────────────────────────────────────────────────────────────
    // NULL ANCHORS (Phase 39)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * State of all 9 Null Anchors: Unknown / Located / Discovered /
     * PartiallyWeakened / Destroyed.
     * Restored into VNullAnchorManager on load.
     *
     * The Cascade finale only triggers when all 9 are Destroyed.
     * This is the most story-critical progression data after DecisionFlags.
     */
    UPROPERTY(BlueprintReadWrite, Category = "NullAnchors")
    FVNullAnchorSaveData NullAnchorData;


    // ─────────────────────────────────────────────────────────────────────
    // BESTIARY (Phase 22)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bestiary progress: which enemy types have been encountered and how
     * many times each has been defeated.
     *
     * Restored into VBestiaryManager via LoadFromSaveGame() on load.
     * Populated by VBestiaryManager::SaveToSaveGame() before writing.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Bestiary")
    FVBestiarySaveData BestiaryData;


    // ─────────────────────────────────────────────────────────────────────
    // CODEX (Phase 24)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Codex / Lore Encyclopedia progress: which lore entries the player
     * has unlocked across all 9 categories.
     *
     * Restored into VCodexManager via LoadFromSaveGame() on load.
     * Populated by VCodexManager::SaveToSaveGame() before writing.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Codex")
    FVCodexSaveData CodexData;


    // ─────────────────────────────────────────────────────────────────────
    // NEW GAME PLUS (Phase 41)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Whether this is a New Game+ save, which run number it is, and which
     * NG+-exclusive content has been unlocked.
     *
     * Populated by VNewGamePlusManager::SaveToSaveGame() before writing.
     * Restored into VNewGamePlusManager via LoadFromSaveGame() on load.
     * VSaveManager must call both as part of its save/load flow.
     */
    UPROPERTY(BlueprintReadWrite, Category = "NewGamePlus")
    FVNewGamePlusSaveData NGPlusData;


    // ─────────────────────────────────────────────────────────────────────
    // TUTORIAL PROGRESS (Phase 62)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Tier 1/2 hints that have been shown and Tier 3 log entries that have
     * been unlocked this playthrough.
     *
     * Populated by VTutorialManager::SaveToSaveGame() before writing.
     * Restored into VTutorialManager via LoadFromSaveGame() on load.
     * VSaveManager must call both as part of its save/load flow.
     *
     * VTutorialManager::ResetAllProgress() clears these on NG+ start.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Tutorial")
    FVTutorialSaveData TutorialData;

}; // UVValdruunSaveGame
