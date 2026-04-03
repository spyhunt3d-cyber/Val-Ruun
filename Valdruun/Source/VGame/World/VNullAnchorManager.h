#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VNullAnchorData.h"
#include "VNullAnchorManager.generated.h"


// Forward declarations — prevents including heavy headers in this header.
class UVLeyLineSubsystem;
class UVQuestManager;
class UVInventoryComponent;
class VSaveManager;
class UVValdruunSaveGame;
class UVZoneManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Fired when a Null Anchor's state changes (in any direction through the chain).
 * @param AnchorID   The anchor whose state changed.
 * @param NewState   The new EVAnchorState value.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FVOnAnchorStateChanged,
    FName, AnchorID,
    EVAnchorState, NewState);

/**
 * Fired when all 9 anchors have been Destroyed, signaling that VCascadeManager
 * should check for the True Ending condition.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnAllAnchorsDestroyed);


// =============================================================================
// NULL ANCHOR MANAGER — GAME INSTANCE SUBSYSTEM
// =============================================================================

/**
 * UVNullAnchorManager
 *
 * Tracks the discovery and destruction states of all 9 Null Anchors across the
 * whole session. Works in tandem with VLeyLineSubsystem (Nullrift levels),
 * VQuestManager (quest flags), VInventoryComponent (Resonance Disc check), and
 * VMapRevealManager (anchor map pin visibility).
 *
 * STATE FLOW
 * ──────────
 *   Unknown → Located → Discovered → PartiallyWeakened → Destroyed
 *   States only advance; SetAnchorState() silently ignores downgrades.
 *
 * SIDE EFFECTS PER TRANSITION
 * ────────────────────────────
 *   → Discovered:       VQuestManager flag "AnchorDiscovered_<ID>"; Nullrift -5%
 *   → PartiallyWeakened: VLeyLineSubsystem output rate × 0.50; flag "AnchorWeakened_<ID>"
 *   → Destroyed:        VLeyLineSubsystem::CleanseZone(ZoneID); flag "AnchorDestroyed_<ID>";
 *                       checks AreAllAnchorsDestroyed() → broadcasts OnAllAnchorsDestroyed
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create BP_VNullAnchorManager (child of UVNullAnchorManager).
 * Assign all 9 DA_Anchor_* assets to AllAnchorDataAssets in class defaults.
 * No additional setup needed — subsystem auto-registers.
 *
 * GDD reference: § 7 — The Nine Null Anchors
 * Phase 39 — Null Anchor Tracker
 */
UCLASS()
class VALDRUUN_API UVNullAnchorManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /** Builds registry from AllAnchorDataAssets; caches subsystem references. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Clears registry and cached refs to prevent stale pointers. */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // DATA ASSET ARRAY — ASSIGN IN BP CLASS DEFAULTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All 9 DA_Anchor_* DataAssets. Assigned in BP_VNullAnchorManager class defaults.
     * Initialize() builds AnchorRegistry and validates ZoneIDs against VZoneManager.
     * Missing or duplicate AnchorIDs are logged as errors.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Anchors")
    TArray<TObjectPtr<UVNullAnchorData>> AllAnchorDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // STATE MODIFICATION API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Advances the anchor to NewState. Silently ignores any state that is not
     * strictly higher than the current state (states never revert).
     *
     * This is the single entry point — all AVNullAnchorActor interactions call
     * this. Side effects (Nullrift change, quest flag, delegate broadcast) fire
     * here so the actor doesn't need to know about other subsystems.
     *
     * @param AnchorID   Must match a registered anchor's AnchorID.
     * @param NewState   The desired new state — must be higher than current.
     */
    UFUNCTION(BlueprintCallable, Category = "Anchors|State")
    void SetAnchorState(FName AnchorID, EVAnchorState NewState);

    /**
     * Convenience: advances The Hush anchor (tutorial) to Located.
     * Called by the tutorial sequence in Quest 1 when Brielle first mentions
     * the Nullrift. Safe to call even if the anchor is already Located or beyond.
     */
    UFUNCTION(BlueprintCallable, Category = "Anchors|State")
    void LocateTutorialAnchor();


    // ─────────────────────────────────────────────────────────────────────
    // QUERY API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current state of the given anchor.
     * Returns EVAnchorState::Unknown if AnchorID is not registered.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors|State")
    EVAnchorState GetAnchorState(FName AnchorID) const;

    /**
     * Returns true only when all 9 anchors are in the Destroyed state.
     * VCascadeManager polls or binds to OnAllAnchorsDestroyed — this is also
     * available as a direct query for Blueprint UI checks.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors|State")
    bool AreAllAnchorsDestroyed() const;

    /**
     * Returns how many anchors are at Destroyed state (0–9).
     * Used by the Cascade widget's progress counter.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors|State")
    int32 GetDestroyedAnchorCount() const;

    /**
     * Returns how many anchors are Discovered or better (not Unknown or Located).
     * Used by the codex widget to show "X / 9 found" progress.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors|State")
    int32 GetDiscoveredAnchorCount() const;

    /**
     * Returns true if the given anchor is at a state where its map pin should
     * be shown on the world map.
     * Visible states: Located, Discovered, PartiallyWeakened, Destroyed.
     * Unknown = pin hidden.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors|State")
    bool IsAnchorVisibleOnMap(FName AnchorID) const;

    /**
     * Returns the DataAsset for the given anchor ID, or nullptr if not found.
     * Used by VNullAnchorWidget to populate display entries.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors|Data")
    UVNullAnchorData* GetAnchorData(FName AnchorID) const;

    /**
     * Fills OutAnchors with all registered DataAssets in registration order.
     * VNullAnchorWidget iterates this to build the full codex list.
     */
    UFUNCTION(BlueprintCallable, Category = "Anchors|Data")
    void GetAllAnchorData(TArray<UVNullAnchorData*>& OutAnchors) const;

    /**
     * Returns the display name for an anchor, respecting the Unknown "???" rule.
     * - Unknown/Located: returns "???" (location not confirmed, identity hidden)
     * - Discovered+: returns AnchorData->AnchorName
     * Used by VNullAnchorWidget for safe name display.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors|Display")
    FText GetAnchorDisplayName(FName AnchorID) const;

    /**
     * Returns the count of registered anchors (should always be 9 at runtime).
     * Used to validate that all assets were assigned in BP class defaults.
     */
    UFUNCTION(BlueprintPure, Category = "Anchors|Data")
    int32 GetRegisteredAnchorCount() const { return AnchorRegistry.Num(); }


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Writes current AnchorStates to the save game's NullAnchorData.AnchorStates map.
     * VSaveManager calls this before writing to disk.
     *
     * @param SaveGame   The save game object to write into. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Anchors|Save")
    void SaveToSaveGame(UVValdruunSaveGame* SaveGame) const;

    /**
     * Reads AnchorStates from the save game and restores internal state.
     * Called by VSaveManager immediately after loading a slot.
     * States are clamped to the valid EVAnchorState range — corrupted values
     * default to Unknown rather than crashing.
     *
     * @param SaveGame   The loaded save game. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Anchors|Save")
    void LoadFromSaveGame(const UVValdruunSaveGame* SaveGame);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired whenever any anchor's state changes. Blueprint UI (VNullAnchorWidget,
     * VWorldMapWidget) binds this to refresh pin states and codex entries.
     */
    UPROPERTY(BlueprintAssignable, Category = "Anchors|Delegates")
    FVOnAnchorStateChanged OnAnchorStateChanged;

    /**
     * Fired once when the last of the 9 anchors reaches Destroyed.
     * VCascadeManager binds this to check TrueEndingEligibility.
     */
    UPROPERTY(BlueprintAssignable, Category = "Anchors|Delegates")
    FVOnAllAnchorsDestroyed OnAllAnchorsDestroyed;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Applies side effects when an anchor transitions to Discovered:
     * - Sets VQuestManager flag "AnchorDiscovered_<AnchorID>"
     * - Reduces zone Nullrift level by AnchorDiscoveryNullriftReduction (5%)
     */
    void HandleDiscoveredTransition(UVNullAnchorData* Data);

    /**
     * Applies side effects when an anchor transitions to PartiallyWeakened:
     * - Sets VQuestManager flag "AnchorWeakened_<AnchorID>"
     * - Sets anchor's Nullrift output rate × AnchorWeakenedOutputMultiplier via VLeyLineSubsystem
     */
    void HandleWeakenedTransition(UVNullAnchorData* Data);

    /**
     * Applies side effects when an anchor transitions to Destroyed:
     * - Sets VQuestManager flag "AnchorDestroyed_<AnchorID>"
     * - Calls VLeyLineSubsystem::CleanseZone(Data->ZoneID) to set Nullrift to 0
     * - Checks AreAllAnchorsDestroyed() → broadcasts OnAllAnchorsDestroyed if true
     */
    void HandleDestroyedTransition(UVNullAnchorData* Data);

    /**
     * Returns the UVLeyLineSubsystem from the GameInstance, or nullptr with a warning.
     * Called lazily (not cached) since VLeyLineSubsystem is a world subsystem —
     * caching it as a pointer risks using a stale world-level object.
     */
    UVLeyLineSubsystem* GetLeyLineSubsystem() const;

    /**
     * Validates that each DA_Anchor_* ZoneID matches a registered zone in VZoneManager.
     * Called once during Initialize(); logs warnings for unregistered ZoneIDs.
     * Zone mismatches don't block runtime — they're designer configuration errors.
     */
    void ValidateAnchorZoneIDs() const;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * O(1) lookup from AnchorID → DataAsset.
     * Built by Initialize() from AllAnchorDataAssets. Never modified at runtime.
     */
    TMap<FName, TObjectPtr<UVNullAnchorData>> AnchorRegistry;

    /**
     * Live state for every registered anchor. Persisted via SaveToSaveGame/LoadFromSaveGame.
     * Initialized to Unknown for all 9 anchors at Initialize().
     */
    TMap<FName, EVAnchorState> AnchorStates;

    /**
     * Cached reference to the quest manager. TWeakObjectPtr prevents GC issues.
     * Used for setting anchor-related quest flags.
     */
    TWeakObjectPtr<UVQuestManager> CachedQuestManager;

    /**
     * Cached reference to the save manager. TWeakObjectPtr prevents GC issues.
     * Used to call MarkDirty() after every state change.
     */
    TWeakObjectPtr<class UVSaveManager> CachedSaveManager;
};
