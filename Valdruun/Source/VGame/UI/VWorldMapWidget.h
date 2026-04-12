#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VWorldMapWidget.generated.h"

// Forward declarations — full headers in the .cpp.
class UVWaystoneSubsystem;
class UVTacticalAdvisorSystem;   // Phase 72 — zone intelligence queries


/**
 * UVWorldMapWidget
 *
 * The world map screen with fast travel support. Inherits UUserWidget.
 * Blueprint handles the visual map, beacon pins, and travel animation.
 *
 * WHAT THIS WIDGET DISPLAYS (GDD § 3.5)
 * ───────────────────────────────────────
 * • The continent map of Valdruun with all 9 kingdoms visible
 * • Waystone beacon pins — only unlocked beacons are selectable
 * • Waystone charge counter — "3 / 6 charges"
 * • Fast travel lock indicator — grey overlay when bFastTravelLocked is true
 *   (triggered by quests that require the player to stay in an area)
 *
 * FAST TRAVEL RULES (GDD § 3.5)
 * ───────────────────────────────
 * • Each travel costs 1 charge (WaystoneCostPerTravel = 1)
 * • Default cap: 6 charges (WaystoneChargesDefault)
 * • Upgraded cap: 10 charges after Vethran artifact (WaystoneChargesUpgraded)
 * • Inn rest fully restores charges
 * • Travel is instantaneous — does not advance game time
 * • When locked, FastTravel() returns false and Blueprint greys out all beacons
 *
 * DESIGN PATTERN
 * ──────────────
 * C++ owns:
 *   • NativeConstruct() — gets VWaystoneSubsystem and binds delegates.
 *   • NativeDestruct()  — unbinds delegates on close to prevent dangling callbacks.
 *   • RequestFastTravel() — validates and delegates to VWaystoneSubsystem::FastTravel().
 *
 * Blueprint owns:
 *   • PopulateBeaconPins() — places a pin widget on the map per unlocked beacon.
 *   • OnNewBeaconAdded()   — adds a single new pin when a beacon is discovered.
 *   • UpdateChargeDisplay() — updates the charge counter text.
 *   • OnFastTravelLockChanged() — shows/hides the locked overlay.
 *   • OnFastTravelConfirmed() — triggers the level load after travel is authorized.
 *
 * GDD reference:       § 3.5 — Waystone Fast Travel
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VGAME_API UVWorldMapWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // FAST TRAVEL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to fast travel to the given beacon.
     * Called by Blueprint when the player confirms a destination.
     *
     * Delegates to VWaystoneSubsystem::FastTravel() which will fail if:
     *   • The beacon is not unlocked
     *   • No charges remain
     *   • Fast travel is locked by a quest
     *
     * On success, the subsystem broadcasts OnFastTravelCompleted, which this
     * widget handles by calling OnFastTravelConfirmed(). Blueprint's implementation
     * of that event triggers UGameplayStatics::OpenLevel() with the destination.
     *
     * @param BeaconID  The beacon to travel to (from VWaystoneSubsystem).
     * @return          True if the travel was authorized and charge was deducted.
     */
    UFUNCTION(BlueprintCallable, Category = "World Map")
    bool RequestFastTravel(FName BeaconID);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT DRAW HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build the full beacon pin display.
     * Blueprint calls WaystoneSubsystem->GetAllUnlockedBeacons() and creates
     * one pin widget per beacon, positioned at that beacon's map coordinates.
     * Called by NativeConstruct() when the map is first opened.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map")
    void PopulateBeaconPins();

    /**
     * Add a single new pin to the map without rebuilding all pins.
     * Bound to VWaystoneSubsystem::OnBeaconUnlocked. Fires when the player
     * activates a new Waystone in the world.
     *
     * @param BeaconID  The ID of the newly discovered beacon.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map")
    void OnNewBeaconAdded(FName BeaconID);

    /**
     * Update the charge counter display.
     * Blueprint reads CachedCurrentCharges and CachedMaxCharges to format
     * the "X / Y" charge string. Bound to OnWaystoneChargesChanged delegate.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map")
    void UpdateChargeDisplay();

    /**
     * Show or hide the fast travel locked overlay.
     * Blueprint greys out all beacon pins and shows a lock icon when locked.
     * Called by NativeConstruct() and whenever IsFastTravelLocked changes.
     *
     * @param bIsLocked  True if fast travel is currently disabled.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map")
    void OnFastTravelLockChanged(bool bIsLocked);

    /**
     * Called when VWaystoneSubsystem confirms a fast travel succeeds.
     * Blueprint implements this to close the map and call
     * UGameplayStatics::OpenLevel() with the destination.
     * C++ fires this via HandleFastTravelCompleted delegate handler.
     *
     * @param DestinationID  The beacon the player is traveling to.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map")
    void OnFastTravelConfirmed(FName DestinationID);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (read by Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Weak pointer to the Waystone subsystem.
     * Populated in NativeConstruct() from the GameInstance.
     * Blueprint can call additional queries on this (e.g. IsBeaconUnlocked).
     */
    UPROPERTY(BlueprintReadOnly, Category = "World Map")
    TWeakObjectPtr<UVWaystoneSubsystem> WaystoneSubsystem;


    // ─────────────────────────────────────────────────────────────────────
    // ZONE INTELLIGENCE — Phase 72
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player's cursor enters a zone node area.
     * Starts the tooltip hover timer; after ZoneTooltipHoverDelaySeconds (0.4s)
     * Blueprint should call ShowTooltip on the VZoneTooltipWidget.
     *
     * C++ fires OnZoneHovered(ZoneID) so Blueprint can start the delay animation.
     *
     * @param ZoneID  The zone the cursor entered.
     */
    UFUNCTION(BlueprintCallable, Category = "World Map|Intelligence")
    void NotifyZoneHovered(FName ZoneID);

    /**
     * Called by Blueprint when the player clicks a zone node.
     * Fires OnZoneSelected(ZoneID) — Blueprint opens the VZoneBiomeInfoPanel.
     *
     * @param ZoneID  The zone that was clicked.
     */
    UFUNCTION(BlueprintCallable, Category = "World Map|Intelligence")
    void NotifyZoneSelected(FName ZoneID);

    /**
     * Called by Blueprint when the cursor leaves a zone node or the player
     * clicks away. Fires OnZoneDeselected() — Blueprint clears tooltip and
     * closes the biome panel.
     */
    UFUNCTION(BlueprintCallable, Category = "World Map|Intelligence")
    void NotifyZoneDeselected();

    /**
     * Toggle the element color overlay on zone nodes. When enabled, each zone
     * node is tinted by its dominant enemy element color (from VTacticalAdvisorSystem).
     * Fires OnElementOverlayToggled(bEnable) — Blueprint updates all zone pin colors.
     *
     * @param bEnable  True to show element tints, false to show default zone colors.
     */
    UFUNCTION(BlueprintCallable, Category = "World Map|Intelligence")
    void ToggleElementOverlay(bool bEnable);

    /**
     * Returns the element overlay color for a zone.
     * Used by Blueprint in the zone pin widget when element overlay is active.
     * Returns white (FLinearColor::White) if the zone has no ThreatData.
     *
     * @param ZoneID  The zone to query.
     * @return        The FLinearColor representing the dominant enemy element.
     */
    UFUNCTION(BlueprintPure, Category = "World Map|Intelligence")
    FLinearColor GetZoneElementColor(FName ZoneID) const;

    /** True while the element color overlay is active. */
    UFUNCTION(BlueprintPure, Category = "World Map|Intelligence")
    bool IsElementOverlayActive() const { return bElementOverlayActive; }

    // ── Phase 72 BIEs ─────────────────────────────────────────────────────

    /** Blueprint starts the tooltip hover delay animation. */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map|Intelligence")
    void OnZoneHovered(FName ZoneID);

    /** Blueprint opens the VZoneBiomeInfoPanel for this zone. */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map|Intelligence")
    void OnZoneSelected(FName ZoneID);

    /** Blueprint clears tooltip and closes the biome panel. */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map|Intelligence")
    void OnZoneDeselected();

    /** Blueprint refreshes all zone pin colors based on the new overlay state. */
    UFUNCTION(BlueprintImplementableEvent, Category = "World Map|Intelligence")
    void OnElementOverlayToggled(bool bEnabled);

    /**
     * Current Waystone charges remaining.
     * Updated by HandleChargesChanged() when the subsystem fires OnWaystoneChargesChanged.
     * Blueprint reads this for the "X / Y charges" text.
     */
    UPROPERTY(BlueprintReadOnly, Category = "World Map")
    int32 CachedCurrentCharges = 0;

    /**
     * Maximum Waystone charge capacity (6 or 10).
     * Updated by HandleChargesChanged(). Blueprint reads this as the denominator
     * in the charge display.
     */
    UPROPERTY(BlueprintReadOnly, Category = "World Map")
    int32 CachedMaxCharges = 0;


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget overrides
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the widget is first created.
     * Gets VWaystoneSubsystem from the GameInstance, binds all subsystem delegates,
     * caches current charge values, and fires PopulateBeaconPins() and
     * OnFastTravelLockChanged() for the initial map state.
     */
    virtual void NativeConstruct() override;

    /**
     * Called when the widget is destroyed or hidden.
     * Unbinds all subsystem delegates so the closed map doesn't handle events.
     */
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PHASE 72 — PRIVATE STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached tactical advisor subsystem. Populated in NativeConstruct(). */
    TWeakObjectPtr<UVTacticalAdvisorSystem> TacticalAdvisor;

    /** True while the element color overlay is shown on zone nodes. */
    bool bElementOverlayActive = false;

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS (bound in NativeConstruct)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when a new Waystone beacon is activated in the world.
     * Updates CachedCurrentCharges and delegates to OnNewBeaconAdded() Blueprint event.
     *
     * @param BeaconID  The newly unlocked beacon.
     */
    UFUNCTION()
    void HandleBeaconUnlocked(FName BeaconID);

    /**
     * Fires when fast travel completes successfully in the subsystem.
     * Calls OnFastTravelConfirmed() so Blueprint can trigger the level load.
     *
     * @param DestinationID  The destination beacon that was traveled to.
     */
    UFUNCTION()
    void HandleFastTravelCompleted(FName DestinationID);

    /**
     * Fires when the Waystone charge count changes.
     * Updates CachedCurrentCharges / CachedMaxCharges and calls UpdateChargeDisplay().
     *
     * @param NewCharges  The charge count after the change.
     * @param MaxCharges  The maximum charge cap.
     */
    UFUNCTION()
    void HandleChargesChanged(int32 NewCharges, int32 MaxCharges);
};
