#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"                                  // EVElementType, EVThreatLevel
#include "Companions/VTacticalAdvisorSystem.h"       // FVCompanionRecommendation, EVPartyMatchState
#include "VZoneBiomeInfoPanel.generated.h"

// Forward declarations
class UVZoneThreatData;
class UVTacticalAdvisorSystem;

/**
 * FVBiomePanelData
 *
 * All data VZoneBiomeInfoPanel needs to populate its 5 sections.
 * Built by VTacticalAdvisorSystem and passed via PopulateForZone().
 *
 * Phase 72 — Companion Tactical Advisory & Zone Intelligence
 */
USTRUCT(BlueprintType)
struct FVBiomePanelData
{
    GENERATED_BODY()

    // ── Section 1: Zone Identity ──────────────────────────────────────────

    /** Display name of the zone. Shown in the panel header. */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Identity")
    FText ZoneName;

    /** Overall danger rating. Drives the threat bar color and label. */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Identity")
    EVThreatLevel ThreatLevel = EVThreatLevel::Low;

    /**
     * True if this zone is inside Seraphveil territory.
     * When true, Cassin's Bond provides full zone intel regardless of
     * normal unlock conditions (no Bestiary or scanner required).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Identity")
    bool bIsSeraphveilZone = false;

    // ── Section 2: Elemental Profile ──────────────────────────────────────

    /**
     * Elements enemies primarily attack with in this zone.
     * Blueprint renders these as the "Enemy Elements" row (what to RESIST).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Elements")
    TArray<EVElementType> DominantEnemyElements;

    /**
     * Elements most effective AGAINST enemies in this zone.
     * Blueprint renders these as "Bring These" (green icons).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Elements")
    TArray<EVElementType> DominantEnemyWeaknesses;

    /**
     * Elements less effective due to enemy resistances.
     * Blueprint renders these as "Less Effective" (red-tinted icons).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Elements")
    TArray<EVElementType> AvoidElements;

    // ── Section 3: Party Suitability ──────────────────────────────────────

    /** Overall party match state for this zone. Drives the match badge color. */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Party")
    EVPartyMatchState MatchState = EVPartyMatchState::WellSuited;

    /** Localized description of the match state for display. */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Party")
    FText MatchStateText;

    /**
     * Top 3 recommended companions for this zone (by advisory score).
     * May be fewer than 3 if the party has less than 4 members.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Party")
    TArray<FVCompanionRecommendation> TopRecommendations;

    // ── Section 4: Bestiary Preview ───────────────────────────────────────

    /**
     * Up to ZoneBiomeBestiaryPreviewCount (4) enemy IDs known to appear
     * in this zone. Blueprint reads each against VBestiaryManager to decide
     * whether to show a silhouette (locked) or the full bestiary portrait.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Bestiary")
    TArray<FName> KnownEnemyIDs;

    // ── Section 5: Intel Text ─────────────────────────────────────────────

    /**
     * Briefing text from the guild contact. Shown only after the zone is
     * fully revealed (bHasFullIntel). Empty string when not yet unlocked.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Intel")
    FText BriefingText;

    /**
     * Optional one-line special hazard note.
     * e.g. "The Frozen Depths slow movement — equip Thermal Wraps."
     * Empty when no special hazard is defined.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Intel")
    FText SpecialHazard;

    /**
     * True when the player has unlocked full zone intel (Bestiary entry,
     * Hunter's Mark, or Resonance Scan). Controls BriefingText visibility.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel|Intel")
    bool bHasFullIntel = false;
};


/**
 * UVZoneBiomeInfoPanel
 *
 * A full zone intelligence panel (ZOrder 75) opened from the world map
 * when the player clicks a zone node. Displays 5 sections of tactical data.
 *
 * Blueprint positions and animates the panel. C++ populates data via
 * PopulateForZone() and routes the optional Quick Action to Blueprint.
 *
 * ZOrder: ZoneBiomePanelZOrder (75) — above tooltip (80 when tooltip is
 * closed), below companion recommendation (60) which overlays the panel.
 *
 * Blueprint setup:
 *   Implement OnPanelPopulated(Data) to fill all 5 sections from the struct.
 *   Implement OnPanelCleared() to hide/reset the panel.
 *   Implement OnQuickActionActivated(ZoneID) to respond to the "Set Waypoint"
 *   or "Open Fast Travel" shortcut button (whatever the designer configures).
 *   Wire the close button to call ClearPanel().
 *
 * Phase 72 — Companion Tactical Advisory & Zone Intelligence
 */
UCLASS(Abstract)
class VGAME_API UVZoneBiomeInfoPanel : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the panel for the given zone and make it visible.
     *
     * Internally calls VTacticalAdvisorSystem to build FVBiomePanelData
     * and fires OnPanelPopulated(Data) for Blueprint to render.
     *
     * If ThreatData is null (city / safe zone), the panel still opens
     * with safe defaults (ThreatLevel::Low, WellSuited, empty element rows).
     */
    UFUNCTION(BlueprintCallable, Category = "Biome Panel")
    void PopulateForZone(FName ZoneID);

    /**
     * Clear all panel data and hide the panel.
     * Fires OnPanelCleared() so Blueprint can play the close animation.
     */
    UFUNCTION(BlueprintCallable, Category = "Biome Panel")
    void ClearPanel();

    /**
     * Called by Blueprint when the player presses the panel's Quick Action
     * button (e.g. "Set as destination" or "Open fast travel").
     * Fires OnQuickActionActivated(ActiveZoneID) for Blueprint to handle.
     */
    UFUNCTION(BlueprintCallable, Category = "Biome Panel")
    void NotifyQuickActionPressed();

    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the ZoneID of the currently displayed zone. NAME_None when cleared. */
    UFUNCTION(BlueprintPure, Category = "Biome Panel")
    FName GetActiveZoneID() const { return ActiveZoneID; }

    /** Returns true when the panel is showing zone data. */
    UFUNCTION(BlueprintPure, Category = "Biome Panel")
    bool IsPanelOpen() const { return bIsPanelOpen; }

protected:

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired after PopulateForZone() builds the full FVBiomePanelData.
     * Blueprint fills all 5 sections from this struct.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Biome Panel")
    void OnPanelPopulated(const FVBiomePanelData& Data);

    /**
     * Fired by ClearPanel(). Blueprint plays the close animation and
     * hides the widget.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Biome Panel")
    void OnPanelCleared();

    /**
     * Fired by NotifyQuickActionPressed(). Blueprint interprets this
     * (set waypoint, open fast travel screen, etc.).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Biome Panel")
    void OnQuickActionActivated(FName ZoneID);

private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** ZoneID of the currently displayed zone. NAME_None when not open. */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel", meta = (AllowPrivateAccess = "true"))
    FName ActiveZoneID = NAME_None;

    /** True between PopulateForZone() and ClearPanel(). */
    UPROPERTY(BlueprintReadOnly, Category = "Biome Panel", meta = (AllowPrivateAccess = "true"))
    bool bIsPanelOpen = false;
};
