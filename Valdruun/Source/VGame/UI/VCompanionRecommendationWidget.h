#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Companions/VTacticalAdvisorSystem.h"   // FVCompanionRecommendation, EVPartyMatchState
#include "VCompanionRecommendationWidget.generated.h"

/**
 * UVCompanionRecommendationWidget
 *
 * Overlay panel (ZOrder CompanionRecommendationWidgetZOrder = 60) shown on
 * the world map when the player opens the biome panel for a combat zone.
 *
 * Displays the top 3 recommended companions (by advisory score), their
 * element affinity, and why they are recommended for the selected zone.
 * Also shows the current party match state badge.
 *
 * C++ handles data fetching from VTacticalAdvisorSystem. Blueprint handles
 * layout, animation, and per-slot rendering.
 *
 * Lifecycle:
 *   ShowRecommendationsForZone() → data fetched → OnRecommendationsReady() fired
 *   NotifyDismissed() → OnDismissed() fired → Blueprint removes or hides panel
 *
 * Blueprint setup:
 *   Implement OnRecommendationsReady(Recommendations, MatchState, MatchStateText)
 *   to populate up to 3 companion slots. Each slot shows companion portrait,
 *   name, element icon, and score badge. Implement OnDismissed() to play a
 *   close animation and hide. Wire the dismiss/close button to NotifyDismissed().
 *
 * Phase 72 — Companion Tactical Advisory & Zone Intelligence
 */
UCLASS(Abstract)
class VGAME_API UVCompanionRecommendationWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fetch recommendations for the given zone and show the panel.
     * Calls VTacticalAdvisorSystem::GetRecommendedCompanions() and
     * GetPartyMatchState()/GetPartyMatchText(), then fires
     * OnRecommendationsReady().
     *
     * If the zone has no ThreatData (city/safe zone) the recommendations
     * array will be empty — Blueprint shows a "Party looks good!" fallback.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion Recommendation")
    void ShowRecommendationsForZone(FName ZoneID);

    /**
     * Called by Blueprint when the player dismisses the panel.
     * Sets bIsPanelShowing = false and fires OnDismissed().
     */
    UFUNCTION(BlueprintCallable, Category = "Companion Recommendation")
    void NotifyDismissed();

    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /** True between ShowRecommendationsForZone() and NotifyDismissed(). */
    UFUNCTION(BlueprintPure, Category = "Companion Recommendation")
    bool IsPanelShowing() const { return bIsPanelShowing; }

    /** Zone this panel was last shown for. NAME_None when hidden. */
    UFUNCTION(BlueprintPure, Category = "Companion Recommendation")
    FName GetActiveZoneID() const { return ActiveZoneID; }

protected:

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired after recommendations are built.
     * @param Recommendations   Up to 3 companion entries sorted by score descending.
     * @param MatchState        Overall party suitability for the zone.
     * @param MatchStateText    Localized description for the match badge.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion Recommendation")
    void OnRecommendationsReady(
        const TArray<FVCompanionRecommendation>& Recommendations,
        EVPartyMatchState                        MatchState,
        const FText&                             MatchStateText);

    /**
     * Fired when NotifyDismissed() is called.
     * Blueprint plays the close animation and hides the widget.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion Recommendation")
    void OnDismissed();

private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** ZoneID currently displayed. NAME_None when hidden. */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Recommendation", meta = (AllowPrivateAccess = "true"))
    FName ActiveZoneID = NAME_None;

    /** True while the panel is showing. */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Recommendation", meta = (AllowPrivateAccess = "true"))
    bool bIsPanelShowing = false;
};
