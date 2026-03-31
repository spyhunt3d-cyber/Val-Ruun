#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VMapIconData.h"
#include "VMinimapWidget.generated.h"

// Forward declarations — full headers in .cpp only.
class UVWaystoneSubsystem;
class UVQuestManager;
class UVTimeSubsystem;
class UVLeyLineSubsystem;
class AVProtagonist;


/**
 * FVMinimapMarker
 *
 * A single point-of-interest registered with VMinimapWidget for display.
 *
 * Actors place themselves on the minimap by calling
 * UVMinimapWidget::RegisterMarker() from their BeginPlay and removing
 * themselves with UnregisterMarker() from their EndPlay.
 *
 * The minimap widget does NOT scan the world for actors every tick —
 * actors self-register. This keeps the per-frame cost flat regardless of
 * how many total actors are in the level.
 */
USTRUCT(BlueprintType)
struct FVMinimapMarker
{
    GENERATED_BODY()

    /**
     * A unique tag identifying who registered this marker.
     * Used to find and remove the marker in UnregisterMarker().
     * Typically the registering actor's actor name or a stable FName label.
     * e.g. "InnMarker_Firstaria", "LeyBeacon_MarenRuins", "NPC_Voss"
     */
    UPROPERTY(BlueprintReadWrite, Category = "Marker")
    FName MarkerID;

    /**
     * The type of this marker — determines which icon and color is used.
     * One of the EVMapIconType values from VMapIconData.h.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Marker")
    EVMapIconType IconType = EVMapIconType::NPC;

    /**
     * The marker's current world position.
     * For moving entities (NPCs, companions) this must be updated each tick
     * via UpdateMarkerPosition(). Static actors (inns, beacons) only set this once.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Marker")
    FVector WorldPosition = FVector::ZeroVector;

    /**
     * Optional display label shown on hover or for named POIs.
     * Empty = no label rendered. Use sparingly — labels clutter the minimap.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Marker")
    FText Label;

    /**
     * Whether this marker is visible right now.
     * Set to false to temporarily hide it (e.g. after a chest is opened)
     * without unregistering it (cheaper than re-registration on re-show).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Marker")
    bool bVisible = true;
};


/**
 * UVMinimapWidget
 *
 * The circular minimap shown as an always-on HUD overlay during exploration.
 *
 * VISIBILITY RULES (GDD § HUD spec)
 * ───────────────────────────────────
 * Shown:  Exploring flow state.
 * Hidden: Combat, Cutscene, MainMenu, ChapterTransition.
 * VGameFlowManager (or Blueprint bindings to its OnFlowStateChanged delegate)
 * calls SetMinimapVisible() to enforce this.
 *
 * WHAT IS SHOWN
 * ──────────────
 * • Protagonist — always at center; directional arrow rotates with facing
 * • Active companions — breadcrumb positions behind the protagonist
 * • Nearby NPCs — within MinimapNPCRevealRadius (300cm)
 * • Nearby interactables (inns, chests, beacons) — within reveal radius
 * • Active quest objective marker — always shown (distance doesn't clip it)
 * • Unlocked Ley Beacons — persistent landmarks, always shown
 * • City gates / inn locations — persistent, visible across full minimap range
 * • Nearby enemies — within MinimapEnemyRevealRadius (400cm)
 *
 * KINGDOM TINT
 * ─────────────
 * The minimap background receives a kingdom-specific color tint from
 * UVMapIconData::KingdomTints. Call SetCurrentKingdom() when the player
 * enters a new zone. The tint lerps to the new color over MinimapTintLerpSpeed.
 *
 * SCALE
 * ──────
 * MinimapScale controls how many centimeters of world space fit in the
 * minimap's radius. Increase to show more of the world; decrease to zoom in.
 * Adjustable from settings — reads from VValdruunGameInstance.
 *
 * MARKER REGISTRATION
 * ────────────────────
 * Actors call RegisterMarker() at BeginPlay and UnregisterMarker() at EndPlay.
 * Moving actors call UpdateMarkerPosition() each tick.
 * The widget never iterates world actors — flat O(1) per registered marker.
 *
 * GDD reference:   § HUD specs (minimap, exploration overlay)
 * Phase:           20 (Minimap and Compass)
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VALDRUUN_API UVMinimapWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Icon and tint data asset for this minimap.
     * Must be assigned in the Blueprint subclass class defaults.
     * All icon lookups and kingdom tints come from this asset.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TObjectPtr<UVMapIconData> MapIconData;


    // ─────────────────────────────────────────────────────────────────────
    // VISIBILITY CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show or hide the minimap based on the current game flow state.
     * Called by VGameFlowManager (via Blueprint delegate binding) whenever
     * the flow state changes.
     *
     * Exploration  → SetMinimapVisible(true)
     * Combat       → SetMinimapVisible(false)
     * Cutscene     → SetMinimapVisible(false)
     * Menu/Loading → SetMinimapVisible(false)
     *
     * @param bVisible  True to show, false to hide.
     */
    UFUNCTION(BlueprintCallable, Category = "Minimap")
    void SetMinimapVisible(bool bVisible);

    /** Returns true if the minimap is currently shown. */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    bool IsMinimapVisible() const { return bIsVisible; }


    // ─────────────────────────────────────────────────────────────────────
    // KINGDOM TINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the current kingdom so the minimap tints its background appropriately.
     * Called by level actors (zone volumes) when the player enters a new region.
     * The tint change lerps in NativeTick over MinimapTintLerpSpeed seconds.
     *
     * @param KingdomID  The FName from VKingdomIDs namespace ("Selmyra", "Rimvael", etc.).
     */
    UFUNCTION(BlueprintCallable, Category = "Minimap")
    void SetCurrentKingdom(FName KingdomID);

    /** Returns the FName of the kingdom the minimap is currently tinted for. */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    FName GetCurrentKingdomID() const { return CurrentKingdomID; }


    // ─────────────────────────────────────────────────────────────────────
    // SCALE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the minimap's world-to-widget scale.
     * Higher values zoom out (more of the world visible in the minimap circle).
     * Lower values zoom in (protagonist fills more of the circle).
     *
     * Called from the Settings widget when the player changes minimap scale.
     * Persisted via VValdruunGameInstance settings (MinimapScale float).
     * Default = MinimapScaleDefault (1.0) from VGameConstants.
     *
     * @param NewScale  Scale multiplier (MinimapScaleMin to MinimapScaleMax).
     */
    UFUNCTION(BlueprintCallable, Category = "Minimap")
    void SetMinimapScale(float NewScale);

    /** Returns the current minimap scale multiplier. */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    float GetMinimapScale() const { return CurrentScale; }


    // ─────────────────────────────────────────────────────────────────────
    // QUEST OBJECTIVE MARKER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the world position of the active quest's current objective.
     * Called by VQuestManager or level scripts when a new objective becomes active.
     * Pass FVector::ZeroVector to clear the objective marker.
     *
     * The marker is always visible on the minimap edge when the objective is
     * outside the minimap radius, rendered as a small arrow pointing outward.
     *
     * @param WorldPos  The world position of the current quest objective.
     *                  FVector::ZeroVector = no active objective (hides the marker).
     */
    UFUNCTION(BlueprintCallable, Category = "Minimap")
    void SetActiveQuestObjectivePosition(FVector WorldPos);

    /**
     * Returns true if there is an active quest objective position set.
     * False when WorldPos is ZeroVector (no active objective).
     */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    bool HasActiveQuestObjective() const;

    /** Returns the current active quest objective world position. */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    FVector GetActiveQuestObjectivePosition() const { return ActiveQuestObjectiveWorldPos; }


    // ─────────────────────────────────────────────────────────────────────
    // MARKER REGISTRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a new minimap marker. Called from actor BeginPlay.
     * If a marker with the same MarkerID already exists, it is replaced.
     *
     * @param Marker  The marker to register. MarkerID must be unique.
     */
    UFUNCTION(BlueprintCallable, Category = "Minimap")
    void RegisterMarker(const FVMinimapMarker& Marker);

    /**
     * Remove a previously registered marker. Called from actor EndPlay.
     * No-op if the MarkerID is not found.
     *
     * @param MarkerID  The ID used when the marker was registered.
     */
    UFUNCTION(BlueprintCallable, Category = "Minimap")
    void UnregisterMarker(FName MarkerID);

    /**
     * Update the world position of an already-registered marker.
     * Call this every tick for moving actors (NPCs on patrol, companions).
     * No-op if MarkerID is not found — safe to call unconditionally from Tick.
     *
     * @param MarkerID    The marker to update.
     * @param NewPosition The marker's new world position.
     */
    UFUNCTION(BlueprintCallable, Category = "Minimap")
    void UpdateMarkerPosition(FName MarkerID, FVector NewPosition);

    /**
     * Set a registered marker's visibility without unregistering it.
     * Use this for chests (hide after opening), enemies (hide in safe zones), etc.
     *
     * @param MarkerID   The marker to show or hide.
     * @param bNewVisible  True = show the marker; false = hide it.
     */
    UFUNCTION(BlueprintCallable, Category = "Minimap")
    void SetMarkerVisible(FName MarkerID, bool bNewVisible);

    /**
     * Returns a snapshot of all currently registered markers.
     * Called by the Blueprint each tick to update drawn icon positions.
     * Blueprint iterates this array and places icon images on the canvas.
     */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    TArray<FVMinimapMarker> GetAllMarkers() const;


    // ─────────────────────────────────────────────────────────────────────
    // TICK — position calculations
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Converts a world position to a normalized position within the minimap circle.
     * Returns a 2D vector in the range [-1.0, 1.0] on both axes.
     * A return value of (0,0) means the point is at the protagonist's position.
     * A return value exceeding the unit circle radius (length > 1.0) means the
     * point is outside the minimap's current visible range.
     *
     * Blueprint uses this to place icon widgets on the minimap canvas panel.
     * Multiply by (MinimapRadius / 2) to get pixel offsets from center.
     *
     * @param WorldPosition  The world-space position to project.
     * @return               Normalized 2D offset from the protagonist's position.
     */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    FVector2D WorldToMinimapPosition(FVector WorldPosition) const;

    /**
     * Returns true if the given world position is within the minimap's visible radius.
     * Use this to cull icon widgets that are off the edge of the map circle.
     *
     * @param WorldPosition  The world position to test.
     */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    bool IsPositionInMinimapRange(FVector WorldPosition) const;

    /**
     * Returns the direction to a world position from the protagonist's position,
     * as an angle in degrees (0 = North, 90 = East, clockwise).
     * Used to place the "out of range" arrow indicator on the minimap edge
     * for markers like QuestObjective that are always shown.
     *
     * @param WorldPosition  The target world position.
     * @return               Bearing angle in degrees (0–360, clockwise from north).
     */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    float GetBearingToPosition(FVector WorldPosition) const;


    // ─────────────────────────────────────────────────────────────────────
    // TIME OF DAY INDICATOR
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current time of day as a normalized float (0.0–1.0)
     * for the minimap's time indicator arc.
     * 0.0 = midnight, 0.5 = noon.
     * Blueprint uses this to position a small sun/moon indicator along the
     * minimap's outer ring.
     */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    float GetNormalizedTimeOfDay() const;

    /**
     * Returns the current time zone (Dawn/Day/Dusk/Night) for icon selection.
     * The minimap uses a different sun/moon icon per zone.
     */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    EVTimeZone GetCurrentTimeZone() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS — fired by C++, implemented in Blueprint
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the minimap visibility changes.
     * Blueprint plays the show/hide animation and sets the widget's collapsed state.
     *
     * @param bNowVisible  True = minimap became visible; false = became hidden.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Minimap")
    void OnMinimapVisibilityChanged(bool bNowVisible);

    /**
     * Called each tick while the minimap is visible.
     * Blueprint uses WorldToMinimapPosition() on each registered marker to
     * position icon images within the circular canvas panel.
     * Also repositions the protagonist arrow using GetProtagonistFacingAngle().
     *
     * Blueprint is responsible for:
     *   • Iterating GetAllMarkers() and placing/hiding icons
     *   • Updating the protagonist arrow rotation
     *   • Showing/hiding the quest-objective edge arrow (GetBearingToPosition)
     *   • Updating the time-of-day indicator position
     *   • Applying the CurrentKingdomTint lerp to the background material
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Minimap")
    void OnMinimapTick();

    /**
     * Called when the kingdom changes and the tint should update.
     * Blueprint can start a background tint animation here.
     *
     * @param NewKingdomID  The kingdom the player just entered.
     * @param TargetTint    The target background tint color from the DataAsset.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Minimap")
    void OnKingdomChanged(FName NewKingdomID, FLinearColor TargetTint);


    // ─────────────────────────────────────────────────────────────────────
    // PROTAGONIST HEADING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the protagonist's current yaw angle in degrees (0–360).
     * Used to rotate the protagonist arrow icon on the minimap center.
     * 0 = facing north (positive Y in UE's coordinate system).
     */
    UFUNCTION(BlueprintPure, Category = "Minimap")
    float GetProtagonistFacingAngle() const;


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bind to subsystem delegates:
     *   VWaystoneSubsystem::OnBeaconUnlocked → HandleBeaconUnlocked()
     *   VQuestManager::OnQuestStarted        → HandleQuestStarted()
     *   VQuestManager::OnQuestCompleted      → HandleQuestCompleted()
     *
     * Also reads initial settings (minimap scale) from VValdruunGameInstance.
     * Seeds CachedProtagonist via GetOwningPlayerController.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbind all subsystem delegates. Prevents callbacks on a destroyed widget.
     */
    virtual void NativeDestruct() override;

    /**
     * Tick: fire OnMinimapTick() each frame when visible.
     * Also lerps CurrentKingdomTint toward TargetKingdomTint.
     * Skip all processing when bIsVisible == false to avoid wasted CPU.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // RUNTIME STATE
    // ─────────────────────────────────────────────────────────────────────

    /** All markers currently registered with this minimap. Keyed by MarkerID. */
    UPROPERTY()
    TMap<FName, FVMinimapMarker> RegisteredMarkers;

    /** World position of the active quest objective. ZeroVector = none. */
    UPROPERTY()
    FVector ActiveQuestObjectiveWorldPos = FVector::ZeroVector;

    /** The kingdom the player is currently in. */
    UPROPERTY()
    FName CurrentKingdomID;

    /** The background tint currently displayed (lerped toward TargetKingdomTint). */
    UPROPERTY()
    FLinearColor CurrentKingdomTint = FLinearColor(0.055f, 0.102f, 0.180f, 1.0f);

    /** The target kingdom tint we are lerping toward (set by SetCurrentKingdom). */
    UPROPERTY()
    FLinearColor TargetKingdomTint  = FLinearColor(0.055f, 0.102f, 0.180f, 1.0f);

    /** Whether the minimap is currently visible (exploration only). */
    UPROPERTY()
    bool bIsVisible = false;

    /** Current world-to-minimap scale multiplier. Default = MinimapScaleDefault. */
    UPROPERTY()
    float CurrentScale = 1.0f;

    /** Cached protagonist actor — refreshed in NativeConstruct and NativeTick if null. */
    UPROPERTY()
    TWeakObjectPtr<APawn> CachedProtagonist;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when VWaystoneSubsystem broadcasts OnBeaconUnlocked.
     * Searches RegisteredMarkers for a LeyBeacon marker with this ID and
     * marks it visible (beacons start hidden until unlocked).
     *
     * @param BeaconID  The beacon that was just activated.
     */
    UFUNCTION()
    void HandleBeaconUnlocked(FName BeaconID);

    /**
     * Called when VQuestManager broadcasts OnQuestStarted.
     * The minimap can react to new quest context (e.g., reveal nearby NPCs).
     * Currently logs only — quest objective position is set by level scripts
     * via SetActiveQuestObjectivePosition().
     *
     * @param QuestID  The quest that just started.
     */
    UFUNCTION()
    void HandleQuestStarted(FName QuestID);

    /**
     * Called when VQuestManager broadcasts OnQuestCompleted.
     * Clears the active quest objective marker if the completed quest owned it.
     *
     * @param QuestID  The quest that just completed.
     */
    UFUNCTION()
    void HandleQuestCompleted(FName QuestID);
};
