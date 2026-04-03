#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VWaystoneSubsystem.generated.h"

// Broadcast when the player activates a new Waystone beacon.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBeaconUnlocked, FName, BeaconID);

// Broadcast when fast travel completes successfully.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFastTravelCompleted, FName, DestinationID);

// Broadcast when the Waystone charge count changes (travel or inn rest).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWaystoneChargesChanged,
    int32, NewCharges, int32, MaxCharges);

/**
 * UVWaystoneSubsystem
 *
 * A UGameInstanceSubsystem that manages the player's fast travel network —
 * the Waystone beacons they have discovered and the charges they have available.
 *
 * WAYSTONES (GDD § 3.5, ARCHITECTURE.md §5)
 * ───────────────────────────────────────────
 * Waystones are magical beacons scattered across the continent. The player
 * activates them by walking up and interacting (sets a quest flag and calls
 * UnlockBeacon()). Once unlocked, a beacon appears on VWorldMapWidget.
 *
 * CHARGES
 * ────────
 * Each fast travel costs 1 charge. The player starts with a cap of 6 charges
 * (WaystoneChargesDefault). A Vethran artifact upgrades the cap to 10
 * (WaystoneChargesUpgraded). Inn rest fully restores charges to MaxCharges.
 *
 * RESTRICTIONS
 * ─────────────
 * Fast travel can be locked by quests (SetFastTravelLocked(true)).
 * This is used during story sequences where the player must stay in an area.
 * The UI should grey out the world map button when bFastTravelLocked is true.
 *
 * HOW LEVEL LOADING WORKS
 * ────────────────────────
 * FastTravel() validates and deducts the charge, fires OnFastTravelCompleted,
 * then returns the destination ID to the caller. The caller (player controller
 * or world map widget) is responsible for triggering the actual level load via
 * UGameplayStatics::OpenLevel(). This keeps level-loading logic out of the subsystem.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager stores UnlockedBeacons, CurrentCharges, and MaxCharges in the save file.
 * Call RestoreFromSaveData() on load.
 *
 * GDD reference:       § 3.5 — Waystone Fast Travel
 * ARCHITECTURE.md ref: § 5 — VWaystoneSubsystem
 */
UCLASS()
class VALDRUUN_API UVWaystoneSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the subsystem initializes.
     * Sets charges to the default maximum and clears the beacon registry.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // BEACON MANAGEMENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a Waystone beacon as discovered by the player.
     * Called when the player interacts with a Waystone for the first time.
     * If the beacon is already unlocked, this is a no-op.
     * Broadcasts OnBeaconUnlocked on first discovery.
     *
     * @param BeaconID  The unique FName ID for this Waystone location.
     *                  Matches the zone ID used in VLeyLineSubsystem.
     * @return          True if this was a new discovery, false if already known.
     */
    UFUNCTION(BlueprintCallable, Category = "Waystones")
    bool UnlockBeacon(FName BeaconID);

    /**
     * Returns true if the player has already discovered a beacon.
     * VWorldMapWidget calls this to show which beacons are selectable.
     *
     * @param BeaconID  The beacon to check.
     */
    UFUNCTION(BlueprintPure, Category = "Waystones")
    bool IsBeaconUnlocked(FName BeaconID) const;

    /**
     * Returns all beacon IDs the player has unlocked.
     * VWorldMapWidget iterates this to populate the fast travel list.
     */
    UFUNCTION(BlueprintPure, Category = "Waystones")
    TArray<FName> GetAllUnlockedBeacons() const;


    // ─────────────────────────────────────────────────────────────────────
    // FAST TRAVEL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to fast travel to the given beacon.
     *
     * Fails and returns false if any of these are true:
     *   1. CurrentCharges == 0 (no charges remaining)
     *   2. DestinationID is not in UnlockedBeacons
     *   3. bFastTravelLocked == true (quest restriction active)
     *
     * On success:
     *   • Deducts WaystoneCostPerTravel (1) from CurrentCharges
     *   • Broadcasts OnFastTravelCompleted(DestinationID)
     *   • Broadcasts OnWaystoneChargesChanged
     *   • Returns true — caller opens the target level
     *
     * Does NOT advance time (per GDD § 3.5 — Waystones are instantaneous).
     *
     * @param DestinationID  The beacon to travel to.
     * @return               True if travel was authorized and charges deducted.
     */
    UFUNCTION(BlueprintCallable, Category = "Waystones")
    bool FastTravel(FName DestinationID);

    /**
     * Lock or unlock fast travel for story-driven restrictions.
     * When locked, FastTravel() will always return false.
     * The world map widget should hide or grey out fast travel when locked.
     *
     * @param bLocked  True to lock, false to unlock.
     */
    UFUNCTION(BlueprintCallable, Category = "Waystones")
    void SetFastTravelLocked(bool bLocked);

    /**
     * Returns true if fast travel is currently locked by a quest or story event.
     */
    UFUNCTION(BlueprintPure, Category = "Waystones")
    bool IsFastTravelLocked() const;


    // ─────────────────────────────────────────────────────────────────────
    // CHARGES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore all Waystone charges to MaxCharges.
     * Called when the player rests at an inn.
     * Broadcasts OnWaystoneChargesChanged.
     */
    UFUNCTION(BlueprintCallable, Category = "Waystones")
    void RestoreCharges();

    /**
     * Upgrade the maximum charge cap from the default (6) to the upgraded
     * value (10). Called when the player obtains the Vethran artifact.
     * Also refills charges to the new maximum.
     * Safe to call multiple times — subsequent calls are no-ops.
     */
    UFUNCTION(BlueprintCallable, Category = "Waystones")
    void UpgradeMaxCharges();

    /**
     * Returns the number of Waystone charges currently available.
     */
    UFUNCTION(BlueprintPure, Category = "Waystones")
    int32 GetCurrentCharges() const;

    /**
     * Returns the current maximum charge capacity (6 or 10).
     */
    UFUNCTION(BlueprintPure, Category = "Waystones")
    int32 GetMaxCharges() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore the full Waystone state from a save file.
     * Called by VSaveManager when loading a game.
     *
     * @param SavedBeacons      The set of beacon IDs previously unlocked.
     * @param SavedCharges      The charge count at save time.
     * @param SavedMaxCharges   The charge cap at save time (6 or 10).
     */
    UFUNCTION(BlueprintCallable, Category = "Waystones")
    void RestoreFromSaveData(const TArray<FName>& SavedBeacons,
                             int32 SavedCharges,
                             int32 SavedMaxCharges);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcast when a new Waystone is discovered. VWorldMapWidget adds the pin. */
    UPROPERTY(BlueprintAssignable, Category = "Waystones")
    FOnBeaconUnlocked OnBeaconUnlocked;

    /** Broadcast when fast travel succeeds. Caller triggers the level load. */
    UPROPERTY(BlueprintAssignable, Category = "Waystones")
    FOnFastTravelCompleted OnFastTravelCompleted;

    /** Broadcast when charges change — updates the HUD charge display. */
    UPROPERTY(BlueprintAssignable, Category = "Waystones")
    FOnWaystoneChargesChanged OnWaystoneChargesChanged;


private:

    /**
     * Set of beacon IDs the player has discovered.
     * TSet for O(1) lookup in IsBeaconUnlocked() and FastTravel().
     */
    UPROPERTY()
    TSet<FName> UnlockedBeacons;

    /** Current number of charges available for fast travel. */
    UPROPERTY()
    int32 CurrentCharges = 0;   // Set to MaxCharges in Initialize()

    /**
     * Maximum charges the player can hold.
     * Starts at WaystoneChargesDefault (6); becomes WaystoneChargesUpgraded (10)
     * after obtaining the Vethran artifact.
     */
    UPROPERTY()
    int32 MaxCharges = 0;       // Set from VGameConstants in Initialize()

    /**
     * When true, all fast travel attempts are rejected regardless of charges.
     * Set by quest events that require the player to stay in an area.
     */
    UPROPERTY()
    bool bFastTravelLocked = false;

    /**
     * Whether the player has obtained the Vethran artifact that upgrades
     * the charge cap. Prevents UpgradeMaxCharges() from running twice.
     */
    UPROPERTY()
    bool bChargesUpgraded = false;
};
