#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"   // EVThreatLevel, EVElementType, EVPartyMatchState (Phase 72)
#include "VFastTravelWidget.generated.h"

// Forward declarations — full headers in VFastTravelWidget.cpp.
class UVWaystoneSubsystem;
class UVZoneManager;
class UVQuestManager;
class UVMapRevealManager;
class UVZoneData;
class UVFastTravelDestinationWidget;
class UVTacticalAdvisorSystem;   // Phase 72 — threat level + element overlay per entry


// =============================================================================
// FAST TRAVEL ENTRY STRUCT
// =============================================================================

/**
 * FVFastTravelEntry
 *
 * The data payload for one row in the fast travel destination list.
 * Built by VFastTravelWidget::BuildDestinationList() from the Waystone
 * subsystem's unlocked beacons, then passed to each VFastTravelDestinationWidget
 * so Blueprint has everything it needs to render one list entry.
 *
 * GDD § 3.5 — Waystone Fast Travel
 * Phase 46 — Fast Travel Screen
 */
USTRUCT(BlueprintType)
struct FVFastTravelEntry
{
    GENERATED_BODY()

    /** The zone this entry corresponds to. Matches a beacon ID in VWaystoneSubsystem. */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    FName ZoneID = NAME_None;

    /** Human-readable zone name, from UVZoneData::ZoneName. Shown as the list row title. */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    FText ZoneName;

    /**
     * The kingdom this zone belongs to, from UVZoneData::Kingdom.
     * Blueprint uses this to look up the kingdom icon via UVKingdomDisplayData.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    FText KingdomName;

    /**
     * Icon texture for the zone type (City, Wilderness, Dungeon, etc.).
     * Sourced from UVZoneData::ZoneTypeIcon. May be null if not assigned in the
     * data asset — Blueprint should fall back to a default icon.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    TObjectPtr<UTexture2D> ZoneTypeIcon = nullptr;

    /**
     * True if this is the zone the player is currently standing in.
     * VFastTravelDestinationWidget uses this to show the "Current Location" badge
     * and disable the travel button for this row.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    bool bIsCurrentLocation = false;

    /**
     * True if this destination cannot be selected right now.
     * Blocked when: charges are zero, a quest lock is active, or the zone is
     * inside Seraphveil territory without story access.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    bool bIsUnavailable = false;

    /**
     * Reason text shown when the row is unavailable.
     * Examples:
     *   "No Waystone charges remaining"
     *   "Unavailable during current objective"
     *   "Blocked — Seraphveil territory"
     * Empty when bIsUnavailable is false.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    FText UnavailableReason;

    // ── Phase 72 — Zone Intelligence ──────────────────────────────────────

    /**
     * Overall danger rating for this zone from its VZoneThreatData asset.
     * Blueprint uses this to show a colored threat dot on the list row
     * (green = Low, yellow = Medium, red = High, purple = Boss).
     * Defaults to Low for safe zones with no ThreatData.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    EVThreatLevel ThreatLevel = EVThreatLevel::Low;

    /**
     * The dominant enemy element in this zone — used to tint the row accent
     * when the element overlay mode is active on the fast travel screen.
     * EVElementType::None for safe zones.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    EVElementType DominantElement = EVElementType::None;

    /**
     * How well the current party is suited for this zone.
     * Blueprint shows a badge (green/yellow/red) on each row.
     * Defaults to WellSuited for safe zones with no ThreatData.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    EVPartyMatchState PartyMatchState = EVPartyMatchState::WellSuited;
};


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when the player selects a destination and the confirmation dialog
 * should be shown. VFastTravelWidget fires this before the confirm panel opens.
 *
 * @param Entry  The destination entry the player tapped.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnFastTravelDestinationSelected,
    const FVFastTravelEntry&, Entry);

/**
 * Broadcast when fast travel is confirmed and the level should load.
 * The caller (PlayerController or WorldMap Blueprint) binds here to open the level.
 *
 * @param ZoneID  The destination zone to load.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnFastTravelConfirmed, FName, ZoneID);


// =============================================================================
// FAST TRAVEL WIDGET
// =============================================================================

/**
 * UVFastTravelWidget
 *
 * The fast travel destination list, accessible from both the world map screen
 * and the inn rest interaction.
 *
 * WHAT THIS WIDGET SHOWS (GDD § 3.5)
 * ─────────────────────────────────────
 * • All unlocked Waystone destinations as a scrollable list of
 *   VFastTravelDestinationWidget rows.
 * • Current Waystone charge count (filled / empty icons, max 6 or 10).
 * • "Restores at any inn" tooltip near the charge display.
 * • A confirmation panel before any travel occurs (name, kingdom, cost).
 * • Unavailable rows (greyed out) with a reason tooltip:
 *     ‒ No charges remaining
 *     ‒ Quest lock active
 *     ‒ Seraphveil territory blocked
 *
 * INN FREE TRAVEL
 * ────────────────
 * When opened from an inn (bInnFreeTravel = true), no Waystone charge is consumed.
 * The charge display is hidden and each row shows "Free" instead of a charge cost.
 * VInnInteractable calls OpenFromInn() instead of the standard Open().
 *
 * CONFIRMATION STEP
 * ──────────────────
 * Selecting a destination fires OnDestinationSelected. Blueprint calls
 * ShowConfirmationPanel(Entry) to present a confirm/cancel dialog.
 * On confirm, Blueprint calls ConfirmTravel(). On cancel, Blueprint calls
 * DismissConfirmationPanel().
 *
 * FLOW
 * ─────
 * 1. World map calls Open()  — or inn calls OpenFromInn() for free travel.
 * 2. C++ calls BuildDestinationList() → populates CachedDestinations.
 * 3. Blueprint PopulateDestinationList() creates a widget per entry.
 * 4. Player selects a row → OnDestinationSelected fires.
 * 5. Blueprint calls ShowConfirmationPanel() to show confirm UI.
 * 6. Player confirms → Blueprint calls ConfirmTravel().
 * 7. C++ deducts charge (if not inn-free) and broadcasts OnFastTravelConfirmed.
 * 8. Caller loads the destination level.
 *
 * GDD reference:       § 3.5 — Waystone Fast Travel
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 * Phase 46 — Fast Travel Screen
 */
UCLASS()
class VGAME_API UVFastTravelWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // OPEN / CLOSE API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the fast travel screen from the world map.
     * Travel will consume one Waystone charge as normal.
     * Calls BuildDestinationList() then fires PopulateDestinationList() and
     * UpdateChargeDisplay() Blueprint events.
     */
    UFUNCTION(BlueprintCallable, Category = "Fast Travel")
    void Open();

    /**
     * Open the fast travel screen from an inn interaction.
     * Sets bInnFreeTravel = true so no charge is deducted on travel.
     * The charge display panel is hidden when free travel is active
     * (Blueprint checks bInnFreeTravel in PopulateDestinationList).
     */
    UFUNCTION(BlueprintCallable, Category = "Fast Travel")
    void OpenFromInn();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIRMATION API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Player has selected a destination row and acknowledged the confirmation panel.
     * Validates the destination is still available (charges or lock state may have
     * changed since Open() was called). On success:
     *   • Deducts one Waystone charge via VWaystoneSubsystem::FastTravel()
     *     unless bInnFreeTravel is true (inn rest, no charge consumed).
     *   • Broadcasts OnFastTravelConfirmed(ZoneID).
     * Returns false and logs a warning if validation fails.
     *
     * @param ZoneID  The destination zone to travel to.
     * @return        True if travel was authorized.
     */
    UFUNCTION(BlueprintCallable, Category = "Fast Travel")
    bool ConfirmTravel(FName ZoneID);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT DRAW HOOKS
    // Blueprint implements these to render the list and charge display.
    // C++ fires them from Open() / OpenFromInn() and on charge changes.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build and display the scrollable destination list.
     * Blueprint iterates CachedDestinations and creates one
     * VFastTravelDestinationWidget per entry. Called after Open() or OpenFromInn().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fast Travel")
    void PopulateDestinationList();

    /**
     * Refresh the Waystone charge counter (filled vs. empty icons and fraction text).
     * Blueprint reads CachedCurrentCharges and CachedMaxCharges.
     * Called by Open() and whenever charges change while the widget is open.
     * Hidden entirely when bInnFreeTravel is true — Blueprint checks that flag.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fast Travel")
    void UpdateChargeDisplay();

    /**
     * Show the confirmation panel for the selected destination.
     * Blueprint displays the destination name, kingdom, and charge cost
     * (or "Free" when bInnFreeTravel is true). Provides Confirm / Cancel buttons.
     *
     * @param Entry  The destination the player is about to travel to.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fast Travel")
    void ShowConfirmationPanel(const FVFastTravelEntry& Entry);

    /**
     * Dismiss the confirmation panel without travelling.
     * Called by Blueprint when the player presses Cancel.
     * Returns focus to the destination list.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fast Travel")
    void DismissConfirmationPanel();


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (read by Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Destination entries built by BuildDestinationList() during Open() / OpenFromInn().
     * Blueprint iterates this array in PopulateDestinationList() to create row widgets.
     * Updated on each Open() call so stale beacon data is never displayed.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    TArray<FVFastTravelEntry> CachedDestinations;

    /**
     * Current Waystone charges available. Updated by Open() and by
     * HandleChargesChanged() when VWaystoneSubsystem fires OnWaystoneChargesChanged.
     * Blueprint reads this in UpdateChargeDisplay().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    int32 CachedCurrentCharges = 0;

    /**
     * Maximum Waystone charge capacity (6 or 10).
     * Updated alongside CachedCurrentCharges. Blueprint reads this as the denominator
     * in the charge display ("X / Y charges").
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    int32 CachedMaxCharges = 0;

    /**
     * True when the widget was opened from an inn interaction.
     * When true, ConfirmTravel() skips the Waystone charge deduction and Blueprint
     * hides the charge panel in PopulateDestinationList().
     * Reset to false by Open() (standard world map open).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    bool bInnFreeTravel = false;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES (Blueprint-assignable)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the player selects a destination row.
     * Blueprint binds here to call ShowConfirmationPanel() with the entry.
     */
    UPROPERTY(BlueprintAssignable, Category = "Fast Travel")
    FVOnFastTravelDestinationSelected OnDestinationSelected;

    /**
     * Fires when fast travel is fully confirmed (charge deducted or inn-free).
     * The caller (WorldMap or PlayerController Blueprint) binds here to load the level.
     */
    UPROPERTY(BlueprintAssignable, Category = "Fast Travel")
    FVOnFastTravelConfirmed OnFastTravelConfirmed;


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget overrides
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches subsystem references and binds to VWaystoneSubsystem::OnWaystoneChargesChanged
     * so charge display stays current while the widget is open.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds the charge delegate to prevent callbacks after the widget is closed.
     */
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds CachedDestinations from VWaystoneSubsystem's unlocked beacon list.
     * Reads ZoneData for each beacon to populate name, kingdom, and icon.
     * Calls IsZoneSeraphveilBlocked() and IsQuestLockActive() per entry.
     * Called by both Open() and OpenFromInn() before PopulateDestinationList().
     */
    void BuildDestinationList();

    /**
     * Returns true if the given zone is inside Seraphveil-controlled territory
     * and the player does not yet have the story access flag for that region.
     * Seraphveil destinations show as unavailable until story access is granted.
     *
     * @param ZoneData  The zone to check. Must not be null.
     * @return          True if the zone should be blocked.
     */
    bool IsZoneSeraphveilBlocked(const UVZoneData* ZoneData) const;

    /**
     * Returns true if an active quest is currently locking fast travel.
     * Delegates to VWaystoneSubsystem::IsFastTravelLocked().
     * When true, all destinations are marked unavailable with a quest lock reason.
     *
     * @return  True if travel is currently quest-locked.
     */
    bool IsQuestLockActive() const;

    /**
     * Delegate handler for VWaystoneSubsystem::OnWaystoneChargesChanged.
     * Updates CachedCurrentCharges / CachedMaxCharges and fires UpdateChargeDisplay().
     * Also calls BuildDestinationList() so rows reflect any new availability change
     * caused by the charge count dropping to zero.
     *
     * @param NewCharges  The charge count after the change.
     * @param MaxCharges  The current charge cap.
     */
    UFUNCTION()
    void HandleChargesChanged(int32 NewCharges, int32 MaxCharges);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /** Waystone subsystem — beacons, charges, lock state, travel execution. */
    TWeakObjectPtr<UVWaystoneSubsystem> CachedWaystoneSubsystem;

    /** Zone manager — current zone ID and zone data lookup. */
    TWeakObjectPtr<UVZoneManager> CachedZoneManager;

    /** Quest manager — decision flags for Seraphveil access checks. */
    TWeakObjectPtr<UVQuestManager> CachedQuestManager;

    /** Map reveal manager — Seraphveil lock state per region. */
    TWeakObjectPtr<UVMapRevealManager> CachedMapRevealManager;

    /** Tactical advisor — threat level and party match state per entry. Phase 72. */
    TWeakObjectPtr<UVTacticalAdvisorSystem> CachedAdvisor;
};
