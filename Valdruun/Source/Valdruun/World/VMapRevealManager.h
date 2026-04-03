#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VMapRevealManager.generated.h"

// Forward declarations — full headers in VMapRevealManager.cpp.
class UVMapRegionData;
class UVWaystoneSubsystem;
class UVZoneManager;
class UVQuestManager;
class UVCurrencyManager;
class UVSaveManager;


// =============================================================================
// REGION REVEAL STATE ENUM
// =============================================================================

/**
 * EVMapRevealState
 *
 * The three-tier fog-of-war state for one map region.
 * States only increase — once a region reaches FullyRevealed it never goes back.
 *
 * Phase 38 — Map Reveal System
 */
UENUM(BlueprintType)
enum class EVMapRevealState : uint8
{
    /**
     * Fog-of-war is fully active. The world map shows the region's
     * illustrated "unknown territory" art and a dim region label.
     * No location pins, no roads, no dungeon markers are visible.
     */
    Unrevealed          UMETA(DisplayName = "Unrevealed"),

    /**
     * The region has been visited but not fully mapped.
     * City/settlement locations are visible as map pins.
     * Roads, dungeon entrances, hidden chests, and NPC pins remain hidden.
     * Triggered by visiting any zone in RevealedByZoneVisit on the region's data asset.
     */
    PartiallyRevealed   UMETA(DisplayName = "Partially Revealed"),

    /**
     * All map content for this region is visible: roads, all location pins,
     * dungeon entrances, hidden chests, NPC pins, enemy territory markers.
     * Triggered by activating the region's Ley Beacon, purchasing from a
     * Cartographer NPC, or finding an Explorer's Record.
     */
    FullyRevealed       UMETA(DisplayName = "Fully Revealed")
};


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when a region transitions to a new (better) reveal state.
 * VWorldMapWidget binds this to update the fog overlay and show/hide pins.
 *
 * @param RegionID    The region that changed.
 * @param NewState    The new reveal state (always higher than the old state).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnRegionRevealChanged,
    FName, RegionID,
    EVMapRevealState, NewState);

/**
 * Broadcast when the player successfully purchases a map section from a Cartographer.
 * VWorldMapWidget can play a "map fills in" animation in response.
 *
 * @param RegionID    The region that was purchased.
 * @param GoldSpent   How much gold was charged.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnMapSectionPurchased,
    FName, RegionID,
    int32, GoldSpent);


// =============================================================================
// MAP REVEAL MANAGER SUBSYSTEM
// =============================================================================

/**
 * UVMapRevealManager
 *
 * A GameInstanceSubsystem that manages the fog-of-war reveal state for every
 * region on the world map. It is the single authority for "what can the player see?"
 *
 * LEY BEACON COUNTS (GDD § 14)
 * ─────────────────────────────
 * 47 total Ley Beacons on the continent:
 *   • 31 standard — accessible any time once the player reaches them
 *   • 9 dungeon   — inside the 9 dungeons; revealed by VDungeonCheckpointActor
 *   • 7 Seraphveil — locked until story flag "SeraphveilAccess_<RegionID>" is set
 *
 * REVEAL TRIGGERS
 * ────────────────
 * 1. Zone visit     → PartiallyRevealed (via VZoneManager::OnZoneTransitioned)
 * 2. Beacon active  → FullyRevealed (via VWaystoneSubsystem::OnBeaconUnlocked)
 * 3. Cartographer   → FullyRevealed (via PurchaseMapSection(); charges gold)
 * 4. Explorer's Rec → FullyRevealed (via CheckExplorerRecords(); reads quest flags)
 *
 * SERAPHVEIL OVERRIDE
 * ────────────────────
 * Regions with bIsSeraphveilControlled=true on their UVMapRegionData ignore all
 * standard reveal triggers until VQuestManager holds a non-zero value for
 * "SeraphveilAccess_<RegionID>". VWorldMapWidget shows a locked-region icon.
 *
 * PERSISTENCE
 * ────────────
 * Region states are serialized as TMap<FName, uint8> (uint8 = EVMapRevealState cast).
 * VSaveManager calls SaveToSaveGame() and LoadFromSaveGame() each save/load cycle.
 *
 * GDD reference: § 3.5 — World Map, § 14 — Ley Beacon Network
 * Phase 38 — Map Reveal System
 */
UCLASS()
class VALDRUUN_API UVMapRevealManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA — set in BP_VMapRevealManager class defaults
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All map region data assets in the project. Assign every DA_MapRegion_* here.
     * Initialize() builds the internal RegionRegistry TMap from this array so
     * every region can be found in O(1) by RegionID at runtime.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|Registry")
    TArray<TObjectPtr<UVMapRegionData>> AllMapRegionDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds the internal RegionRegistry map from AllMapRegionDataAssets.
     * Binds to VWaystoneSubsystem::OnBeaconUnlocked (beacon → full reveal).
     * Binds to VZoneManager::OnZoneTransitioned (zone visit → partial reveal).
     * Logs a warning for any region asset with RegionID = NAME_None.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds all delegates to prevent stale callbacks after session ends.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // REVEAL STATE — PRIMARY API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current reveal state for the given region.
     * Returns Unrevealed for regions not yet registered or not in the registry.
     *
     * @param RegionID  The region to query.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Reveal")
    EVMapRevealState GetRegionRevealState(FName RegionID) const;

    /**
     * Attempt to upgrade the reveal state for a region.
     * Only upgrades — if NewState <= current state, this is a no-op.
     * If the region is Seraphveil-locked and the story flag is not set, blocks upgrade.
     *
     * Called internally by HandleBeaconUnlocked, HandleZoneTransitioned, and
     * PurchaseMapSection. Can also be called directly by story scripts that need
     * to grant a reveal as a quest reward.
     *
     * Broadcasts OnRegionRevealChanged if the state actually improved.
     * Calls VSaveManager::MarkDirty() on any successful upgrade.
     *
     * @param RegionID   The region to reveal.
     * @param NewState   The desired reveal level.
     * @return           True if the state was upgraded.
     */
    UFUNCTION(BlueprintCallable, Category = "Map|Reveal")
    bool RevealRegion(FName RegionID, EVMapRevealState NewState);

    /**
     * Check if a Seraphveil-locked region has had its story access flag set
     * and upgrade it to PartiallyRevealed if so.
     * Called by story scripts or VQuestManager::OnDecisionFlagChanged handler
     * when a Seraphveil-related flag is written.
     *
     * @param RegionID  The Seraphveil-controlled region to re-check.
     */
    UFUNCTION(BlueprintCallable, Category = "Map|Reveal")
    void CheckSeraphveilAccess(FName RegionID);


    // ─────────────────────────────────────────────────────────────────────
    // CARTOGRAPHER PURCHASE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Purchase full reveal of a map section from a Cartographer NPC.
     * Called by the Cartographer NPC's Blueprint interaction handler.
     *
     * This call fails (returns false, logs warning) if:
     *   • RegionID is not in the registry
     *   • The region is already FullyRevealed (no point purchasing again)
     *   • The region is Seraphveil-locked and the story access flag is not set
     *   • The player cannot afford CartographerCost (VCurrencyManager::CanAfford)
     *
     * On success:
     *   • Spends CartographerCost gold via VCurrencyManager::SpendGold()
     *   • Upgrades region to FullyRevealed
     *   • Adds RegionID to PurchasedRegions set
     *   • Broadcasts OnMapSectionPurchased(RegionID, GoldSpent)
     *
     * @param RegionID  The region to purchase.
     * @return          True if the purchase succeeded.
     */
    UFUNCTION(BlueprintCallable, Category = "Map|Cartographer")
    bool PurchaseMapSection(FName RegionID);

    /**
     * Returns true if the player has already purchased this region's map section.
     * Cartographer NPCs use this to grey out the "Purchase" option for owned sections.
     *
     * @param RegionID  The region to check.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Cartographer")
    bool HasPurchasedMapSection(FName RegionID) const;

    /**
     * Returns the gold cost to purchase the given region's map section.
     * Returns 0 if the region is not in the registry or has no Cartographer.
     * Cartographer NPC Blueprint calls this to display the price before purchase.
     *
     * @param RegionID  The region to price-check.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Cartographer")
    int32 GetCartographerCost(FName RegionID) const;


    // ─────────────────────────────────────────────────────────────────────
    // EXPLORER'S RECORDS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Scan all registered regions for Explorer's Record quest flags that have
     * been set and apply FullyRevealed to any matching regions not already revealed.
     *
     * Called by VQuestManager::OnDecisionFlagChanged whenever a flag is written
     * (Explorer's Records set a quest flag when collected; this handler catches it).
     * Also called on game load to apply any flags set before this session.
     *
     * Iterates all regions; regions without RevealedByQuestFlag (NAME_None) are
     * skipped efficiently. Calls RevealRegion(ID, FullyRevealed) for matches.
     */
    UFUNCTION(BlueprintCallable, Category = "Map|ExplorerRecords")
    void CheckAllExplorerRecords();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the region is at FullyRevealed state.
     *
     * @param RegionID  The region to check.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Reveal")
    bool IsRegionFullyRevealed(FName RegionID) const;

    /**
     * Returns true if the region is at PartiallyRevealed OR FullyRevealed.
     * Use this to check whether any map content is visible for a region.
     *
     * @param RegionID  The region to check.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Reveal")
    bool IsRegionAnyRevealed(FName RegionID) const;

    /**
     * Returns true if the region is under Seraphveil lock AND the story access
     * flag has not yet been set.
     * VWorldMapWidget calls this to decide whether to show the Seraphveil locked icon.
     *
     * @param RegionID  The region to check.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Reveal")
    bool IsRegionSeraphveilLocked(FName RegionID) const;

    /**
     * Returns all RegionIDs that are at least PartiallyRevealed.
     * VWorldMapWidget calls this on open to populate the visible region list.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Reveal")
    TArray<FName> GetAllRevealedRegionIDs() const;

    /**
     * Returns the UVMapRegionData asset for the given region ID.
     * Returns nullptr if the region is not registered.
     *
     * @param RegionID  The region to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Registry")
    UVMapRegionData* GetRegionData(FName RegionID) const;

    /**
     * Returns the total number of fully revealed regions.
     * Used for the exploration achievement check ("Chart Valdruun").
     */
    UFUNCTION(BlueprintPure, Category = "Map|Reveal")
    int32 GetFullyRevealedCount() const;

    /**
     * Returns the total number of registered map regions.
     * Used for achievement progress display ("N / Total regions revealed").
     */
    UFUNCTION(BlueprintPure, Category = "Map|Registry")
    int32 GetTotalRegionCount() const { return RegionRegistry.Num(); }


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Pack current reveal state into the save game struct fields.
     * VSaveManager calls this before writing the save game object.
     *
     * @param OutStates     Receives TMap<FName, uint8> of region reveal states.
     * @param OutPurchased  Receives TArray<FName> of purchased region IDs.
     */
    UFUNCTION(BlueprintCallable, Category = "Map|Save")
    void GetRevealDataForSave(TMap<FName, uint8>& OutStates,
                              TArray<FName>& OutPurchased) const;

    /**
     * Restore region reveal states from a loaded save.
     * Called by VSaveManager on game load.
     * Clears current state before restoring to prevent stale data.
     * Calls CheckAllExplorerRecords() after restore in case new flags exist.
     *
     * @param SavedStates     TMap of RegionID → uint8 (EVMapRevealState cast).
     * @param SavedPurchased  Array of RegionIDs previously purchased.
     */
    UFUNCTION(BlueprintCallable, Category = "Map|Save")
    void RestoreFromSaveData(const TMap<FName, uint8>& SavedStates,
                             const TArray<FName>& SavedPurchased);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires whenever a region moves to a better reveal state.
     * VWorldMapWidget binds here to animate the fog-reveal effect and add new pins.
     */
    UPROPERTY(BlueprintAssignable, Category = "Map|Reveal")
    FVOnRegionRevealChanged OnRegionRevealChanged;

    /**
     * Fires when a Cartographer purchase completes successfully.
     * VWorldMapWidget can play a "parchment fills in" animation on this event.
     */
    UPROPERTY(BlueprintAssignable, Category = "Map|Reveal")
    FVOnMapSectionPurchased OnMapSectionPurchased;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * O(1) lookup map from RegionID → UVMapRegionData asset.
     * Built from AllMapRegionDataAssets at Initialize().
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVMapRegionData>> RegionRegistry;

    /**
     * Current reveal state per region.
     * Key = RegionID. Value = EVMapRevealState (three-tier fog state).
     * Regions not present here are implicitly Unrevealed.
     */
    UPROPERTY()
    TMap<FName, EVMapRevealState> RegionRevealStates;

    /**
     * Set of RegionIDs the player has purchased from a Cartographer.
     * Subset of FullyRevealed regions. Tracked separately so Cartographer NPCs
     * can show "Already purchased" vs "Beacon-revealed" in their dialogue.
     */
    UPROPERTY()
    TSet<FName> PurchasedRegions;

    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /** VWaystoneSubsystem — beacon unlock events drive full reveal. */
    TWeakObjectPtr<UVWaystoneSubsystem> CachedWaystoneSubsystem;

    /** VZoneManager — zone visit events drive partial reveal. */
    TWeakObjectPtr<UVZoneManager> CachedZoneManager;

    /** VQuestManager — Explorer's Record flags drive full reveal. */
    TWeakObjectPtr<UVQuestManager> CachedQuestManager;

    /** VCurrencyManager — Cartographer purchases charge gold. */
    TWeakObjectPtr<UVCurrencyManager> CachedCurrencyManager;

    /** VSaveManager — MarkDirty() called on every state change. */
    TWeakObjectPtr<UVSaveManager> CachedSaveManager;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VWaystoneSubsystem::OnBeaconUnlocked.
     * Scans all regions for one whose RevealedByBeaconID matches the unlocked beacon.
     * Calls RevealRegion(MatchingRegionID, FullyRevealed) on the first match found.
     *
     * @param BeaconID  The beacon that was just activated.
     */
    UFUNCTION()
    void HandleBeaconUnlocked(FName BeaconID);

    /**
     * Bound to VZoneManager::OnZoneTransitioned.
     * Scans all regions for any whose RevealedByZoneVisit array contains the new ZoneID.
     * Calls RevealRegion(MatchingRegionID, PartiallyRevealed) on each match.
     *
     * A zone visit can partially reveal multiple regions simultaneously
     * (e.g. a border zone between two regions reveals both partially).
     *
     * @param PreviousZoneID  The zone the player just left (unused).
     * @param NewZoneID       The zone the player just entered.
     * @param NewZoneData     The full zone data asset (unused here).
     */
    UFUNCTION()
    void HandleZoneTransitioned(FName PreviousZoneID, FName NewZoneID, UVZoneData* NewZoneData);

    /**
     * Returns true if the given region passes the Seraphveil lock check.
     * Seraphveil regions require the story flag "SeraphveilAccess_<RegionID>"
     * to be non-zero in VQuestManager before any reveal is allowed.
     *
     * Non-Seraphveil regions always pass (returns true immediately).
     *
     * @param RegionData  The region to check. Must not be null.
     * @return            True if reveal is permitted.
     */
    bool IsSeraphveilAccessGranted(const UVMapRegionData* RegionData) const;
};
