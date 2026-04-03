#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VMapIconData.h"
#include "VCompassWidget.generated.h"

// Forward declarations.
class UVMinimapWidget;
class UVQuestManager;
class UVTimeSubsystem;


/**
 * FVCompassPOI
 *
 * A point-of-interest shown on the compass bar as a small icon.
 * The compass shows nearby POIs within CompassPOIRevealAngle degrees of the
 * player's current facing direction.
 *
 * Populated by VCompassWidget each tick from VMinimapWidget's RegisteredMarkers.
 * The compass does NOT maintain its own marker registry — it reads from the
 * minimap's shared list so they always stay in sync.
 */
USTRUCT(BlueprintType)
struct FVCompassPOI
{
    GENERATED_BODY()

    /**
     * The identifier of the marker this POI originated from.
     * Matches FVMinimapMarker::MarkerID.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Compass")
    FName MarkerID;

    /**
     * The type of this POI — used to select the icon from VMapIconData.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Compass")
    EVMapIconType IconType = EVMapIconType::NPC;

    /**
     * The bearing angle to this POI from the protagonist's position.
     * 0 = North, 90 = East, 180 = South, 270 = West (clockwise, 0–360).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Compass")
    float BearingDegrees = 0.0f;

    /**
     * Distance from the protagonist to this POI in centimeters.
     * Used to sort POIs (closer = shown preferentially when the compass is full)
     * and optionally displayed as a distance label under the icon.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Compass")
    float DistanceCm = 0.0f;

    /**
     * Optional label for this POI. Shown as a small text below the icon.
     * Empty = no label. Use sparingly — only for named quest targets and inns.
     * Matches FVMinimapMarker::Label.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Compass")
    FText Label;
};


/**
 * UVCompassWidget
 *
 * The compass bar shown at the top center of the HUD during exploration.
 *
 * LAYOUT (Art direction doc § 4)
 * ───────────────────────────────
 * A thin horizontal strip at the top center of the screen.
 * The compass bar texture scrolls horizontally as the player rotates.
 * A stationary needle/indicator sits at the center of the bar.
 * Cardinal direction labels (N, NE, E, SE, S, SW, W, NW) are evenly spaced
 * along the bar and scroll with it.
 *
 * WHAT THE COMPASS SHOWS
 * ───────────────────────
 * • Cardinal direction letters (always — these are baked into the scrolling bar texture)
 * • Active quest objective — a gold arrow icon at all times, even off-screen
 *   (shows at the compass edge when the objective is far away or behind the player)
 * • Nearby POIs — within CompassPOIRevealAngle of the player's facing direction
 *   Maximum CompassMaxVisiblePOIs shown to avoid clutter
 *
 * QUEST OBJECTIVE ARROW
 * ──────────────────────
 * The quest objective icon (gold diamond/arrow) is ALWAYS visible on the compass.
 * When the objective is within the visible range, it appears at its bearing position.
 * When it's behind the player (outside the compass scroll range), it appears
 * pinned at the left or right edge of the compass bar with a small chevron indicating
 * it's off-screen.
 *
 * DISTANCE LABELS
 * ────────────────
 * Distance to the quest objective is shown as a text label below the objective icon.
 * Format: "142m" or "1.2km" — VCompassWidget converts centimeters to meters/kilometers.
 * The conversion is: meters = cm / 100; kilometers = meters / 1000.
 *
 * RELATIONSHIP TO VMINIMAPWIDGET
 * ───────────────────────────────
 * The compass reads marker data from a referenced VMinimapWidget instance.
 * Both widgets share the same marker registry (via the minimap reference).
 * Set MinimapReference in NativeConstruct or via Blueprint.
 *
 * VISIBILITY RULES
 * ─────────────────
 * Same rules as VMinimapWidget: shown only during Exploration.
 * Call SetCompassVisible(false) during Combat and Cutscenes.
 *
 * GDD reference:   § HUD specs (compass, top-center exploration overlay)
 * Phase:           20 (Minimap and Compass)
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VALDRUUN_API UVCompassWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Icon data asset — same one used by VMinimapWidget.
     * Must be assigned in the Blueprint subclass class defaults.
     * Provides the icon textures and the compass bar/needle textures.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TObjectPtr<UVMapIconData> MapIconData;

    /**
     * Reference to the active VMinimapWidget instance.
     * The compass reads POI data from the minimap's RegisteredMarkers list
     * so they always stay in sync without duplicating marker storage.
     *
     * Set this from Blueprint (e.g. in VHUD::BeginPlay after spawning both widgets).
     * If null, the compass shows only cardinal directions and the quest objective.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Setup")
    TObjectPtr<UVMinimapWidget> MinimapReference;


    // ─────────────────────────────────────────────────────────────────────
    // VISIBILITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show or hide the compass. Called by VGameFlowManager bindings.
     * Hidden during Combat, Cutscene, Menu, and loading screens.
     *
     * @param bVisible  True = show; false = hide.
     */
    UFUNCTION(BlueprintCallable, Category = "Compass")
    void SetCompassVisible(bool bVisible);

    /** Returns true if the compass is currently shown. */
    UFUNCTION(BlueprintPure, Category = "Compass")
    bool IsCompassVisible() const { return bIsVisible; }


    // ─────────────────────────────────────────────────────────────────────
    // HEADING DATA
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the protagonist's current yaw in degrees, normalized to 0–360.
     * Used by Blueprint to scroll the compass bar texture horizontally.
     * 0 = facing North, 90 = East, 180 = South, 270 = West (clockwise).
     *
     * The compass bar texture represents 360 degrees of direction.
     * To scroll it: offset = (FacingYaw / 360.0) * CompassBarTextureWidth.
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    float GetFacingYaw() const;

    /**
     * Returns the normalized compass bar scroll fraction (0.0–1.0).
     * Multiply by the compass bar texture's U-tiling to get the UV offset.
     * Convenience wrapper around GetFacingYaw() / 360.0f.
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    float GetCompassScrollFraction() const;


    // ─────────────────────────────────────────────────────────────────────
    // QUEST OBJECTIVE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if there is an active quest objective to point toward.
     * When false, the objective icon on the compass is hidden.
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    bool HasActiveQuestObjective() const;

    /**
     * Returns the bearing angle (0–360, clockwise from North) to the active
     * quest objective from the protagonist's position.
     * Returns 0.0 if there is no active objective.
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    float GetQuestObjectiveBearing() const;

    /**
     * Returns the distance to the active quest objective in centimeters.
     * Returns 0.0 if there is no active objective.
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    float GetQuestObjectiveDistanceCm() const;

    /**
     * Returns the distance to the active quest objective as a formatted display string.
     * Format: "52m" for under 1000m, "1.4km" for over 1000m.
     * Returns an empty string if there is no active objective.
     * Blueprint shows this below the quest objective icon.
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    FText GetQuestObjectiveDistanceText() const;

    /**
     * Returns the X position of the quest objective icon on the compass bar
     * as a fraction of the compass bar width (0.0 = left edge, 1.0 = right edge,
     * 0.5 = center directly ahead).
     *
     * Used by Blueprint to place the objective icon widget on the compass.
     * When the objective is behind the player (outside the displayed range),
     * this is clamped to 0.0 or 1.0 and bQuestObjectiveIsOffScreen is true.
     *
     * @param bOutIsOffScreen  Set to true if the objective is behind the player.
     * @return                 Normalized X position on the compass bar (0.0–1.0).
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    float GetQuestObjectiveCompassPosition(bool& bOutIsOffScreen) const;


    // ─────────────────────────────────────────────────────────────────────
    // NEARBY POI LIST
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the list of nearby POIs that should appear on the compass bar.
     *
     * Filters the minimap's RegisteredMarkers to those within
     * CompassPOIRevealAngle degrees of the protagonist's facing direction
     * AND within CompassPOIMaxDistance centimeters.
     *
     * Sorted by distance (closest first). Truncated to CompassMaxVisiblePOIs.
     * The quest objective is NOT included — it has its own dedicated display logic.
     *
     * Blueprint iterates this array each tick to place POI icon widgets.
     *
     * @return  Array of FVCompassPOI sorted by distance, max CompassMaxVisiblePOIs.
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    TArray<FVCompassPOI> GetVisiblePOIs() const;

    /**
     * Converts a bearing angle (0–360, clockwise from North) to a normalized
     * X position on the compass bar (0.0 = left edge, 1.0 = right edge, 0.5 = center).
     *
     * The compass bar displays CompassDisplayFOV degrees of direction at a time
     * centered on the protagonist's facing direction. Bearings outside the FOV
     * result in values < 0.0 or > 1.0 (off-screen).
     *
     * @param BearingDegrees  The target bearing (0–360).
     * @return                Normalized position on the compass bar (may be outside 0–1).
     */
    UFUNCTION(BlueprintPure, Category = "Compass")
    float BearingToCompassPosition(float BearingDegrees) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the compass visibility changes.
     * Blueprint plays the show/hide slide animation.
     *
     * @param bNowVisible  True = compass is now shown; false = hidden.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Compass")
    void OnCompassVisibilityChanged(bool bNowVisible);

    /**
     * Called each tick while the compass is visible.
     * Blueprint uses GetCompassScrollFraction(), GetVisiblePOIs(),
     * GetQuestObjectiveCompassPosition(), and GetQuestObjectiveDistanceText()
     * to update all dynamic elements of the compass bar.
     *
     * Blueprint is responsible for:
     *   • Scrolling the compass bar material (UV offset = GetCompassScrollFraction())
     *   • Placing POI icon widgets using BearingToCompassPosition()
     *   • Placing or hiding the quest objective icon + distance label
     *   • Showing the off-screen chevron when bOutIsOffScreen is true
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Compass")
    void OnCompassTick();


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cache the owning pawn and initialize visibility state.
     * Does NOT bind to subsystem delegates — the compass reads from the
     * minimap widget reference rather than subscribing independently.
     */
    virtual void NativeConstruct() override;

    /**
     * Clear the cached protagonist reference.
     */
    virtual void NativeDestruct() override;

    /**
     * Tick: fire OnCompassTick() each frame when visible.
     * Skip all processing when bIsVisible == false.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


private:

    /** Whether the compass is currently shown (exploration only). */
    UPROPERTY()
    bool bIsVisible = false;

    /** Cached protagonist pawn. Refreshed in NativeTick if null. */
    UPROPERTY()
    TWeakObjectPtr<APawn> CachedProtagonist;

    /**
     * Returns the protagonist's world position. Returns ZeroVector if not cached.
     * Used internally by GetQuestObjectiveBearing() and GetVisiblePOIs().
     */
    FVector GetProtagonistWorldPosition() const;

    /**
     * Returns the shortest angular difference between two bearings.
     * Result is in the range [-180, 180] degrees.
     * Positive = clockwise from A to B; negative = counterclockwise.
     *
     * @param BearingA  First bearing (0–360).
     * @param BearingB  Second bearing (0–360).
     */
    static float ShortestAngleDelta(float BearingA, float BearingB);
};
