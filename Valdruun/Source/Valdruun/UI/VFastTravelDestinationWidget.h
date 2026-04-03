#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/VFastTravelWidget.h"    // FVFastTravelEntry
#include "VFastTravelDestinationWidget.generated.h"

// Forward declaration — full header in VFastTravelDestinationWidget.cpp.
class UVFastTravelWidget;


/**
 * UVFastTravelDestinationWidget
 *
 * A single row in the fast travel destination list.
 * One instance is created per FVFastTravelEntry by VFastTravelWidget::PopulateDestinationList().
 *
 * WHAT THIS WIDGET DISPLAYS (GDD § 3.5)
 * ───────────────────────────────────────
 * • Location name (ZoneName)
 * • Kingdom name below the location name (KingdomName)
 * • Zone type icon (City, Dungeon, Wilderness, etc.) on the left edge
 * • "You are here" badge when bIsCurrentLocation is true
 * • Greyed-out / locked state with reason tooltip when bIsUnavailable is true
 *   (charge-depleted, quest-locked, or Seraphveil-blocked)
 *
 * INTERACTION
 * ────────────
 * When the player taps/clicks a row that is available (not current location, not
 * unavailable), Blueprint calls NotifySelected(). C++ forwards this to the parent
 * VFastTravelWidget so it fires OnDestinationSelected and shows the confirm panel.
 *
 * SETUP
 * ──────
 * 1. Create a Blueprint subclass: WBP_VFastTravelDestination.
 * 2. In PopulateDestinationList() on VFastTravelWidget, create one instance and
 *    call SetEntry(Entry, ParentWidget) before adding it to the scroll box.
 * 3. Implement OnEntryReady() in Blueprint to populate all visual fields.
 *
 * GDD reference:       § 3.5 — Waystone Fast Travel
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 * Phase 46 — Fast Travel Screen
 */
UCLASS()
class VALDRUUN_API UVFastTravelDestinationWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate this row with its destination data and link it to the parent widget.
     * Must be called before adding this widget to the scroll box in
     * VFastTravelWidget::PopulateDestinationList(). Fires OnEntryReady() after
     * caching the data so Blueprint can immediately populate all visual fields.
     *
     * @param InEntry         The destination data to display. See FVFastTravelEntry.
     * @param InParentWidget  The owning VFastTravelWidget that manages the full list.
     *                        Must not be null — this widget calls back to it on selection.
     */
    UFUNCTION(BlueprintCallable, Category = "Fast Travel")
    void SetEntry(const FVFastTravelEntry& InEntry,
                  UVFastTravelWidget* InParentWidget);


    // ─────────────────────────────────────────────────────────────────────
    // INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player taps or clicks this row.
     * Only valid when bCachedEntry.bIsUnavailable == false AND
     * bCachedEntry.bIsCurrentLocation == false — Blueprint's button should be
     * disabled in those states, but C++ guards here as a safety net.
     *
     * On success, broadcasts OnDestinationSelected on the parent VFastTravelWidget
     * so the confirmation panel can open.
     */
    UFUNCTION(BlueprintCallable, Category = "Fast Travel")
    void NotifySelected();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT DRAW HOOK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by SetEntry() after the entry is cached.
     * Blueprint reads CachedEntry to populate all visual elements:
     *   • ZoneName text block
     *   • KingdomName sub-label
     *   • ZoneTypeIcon image widget
     *   • "You are here" badge visibility (bIsCurrentLocation)
     *   • Greyed-out / locked overlay and reason tooltip (bIsUnavailable,
     *     UnavailableReason)
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fast Travel")
    void OnEntryReady();


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (read by Blueprint in OnEntryReady)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The destination data for this row.
     * Set by SetEntry() and read by Blueprint in OnEntryReady() to drive
     * all visual fields. Blueprint should not modify this.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    FVFastTravelEntry CachedEntry;


private:

    /**
     * The VFastTravelWidget that owns this row.
     * NotifySelected() calls OnDestinationSelected on this parent.
     * Weak pointer because the parent widget can be garbage collected
     * independently of this row.
     */
    TWeakObjectPtr<UVFastTravelWidget> ParentFastTravelWidget;
};
