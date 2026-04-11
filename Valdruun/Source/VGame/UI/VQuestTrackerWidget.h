#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Quests/VQuestManager.h"  // FVQuestInstance
#include "VQuestTrackerWidget.generated.h"

// Forward declarations — full headers included in .cpp only
class UVQuestManager;
class UVGameEventDispatcher;
class UVCinematicManager;


/**
 * UVQuestTrackerWidget
 *
 * Persistent exploration-only HUD overlay showing the currently tracked
 * quest's display name and its first incomplete objective text.
 *
 * AUTO-HIDE RULES (all three flags must be false for the tracker to show)
 * ─────────────────────────────────────────────────────────────────────────
 *   bCombatActive   — set by OnCombatStarted / OnCombatEnded (VGameEventDispatcher)
 *   bCutsceneActive — set by OnCinematicStarted / OnCinematicEnded (VCinematicManager)
 *   bMenuOpen       — set by VHUD Blueprint via NotifyMenuStateChanged()
 *
 * The tracker also hides if no quest is tracked (TrackedQuestID == NAME_None).
 *
 * QUEST CYCLE
 * ────────────
 * CycleTrackedQuest() advances to the next quest in GetAllActiveQuests(),
 * wrapping around. Blueprint calls this from the player's cycle-quest input.
 *
 * Blueprint implements all visual rendering (text blocks, slide animations).
 * C++ owns visibility gating, objective derivation, and quest cycling.
 *
 * GDD reference: Phase 69 — Quest HUD
 */
UCLASS(Abstract)
class VGAME_API UVQuestTrackerWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct()  override;


    // ──────────────────────────────────────────────────────────────────
    // PUBLIC API — called by VHUD Blueprint / input bindings
    // ──────────────────────────────────────────────────────────────────

    /**
     * Advance the tracked quest to the next one in the active quest list.
     * Wraps around when the end of the list is reached.
     * No-op if there are no active quests.
     * Called by Blueprint when the player presses the cycle-quest shortcut.
     */
    UFUNCTION(BlueprintCallable, Category = "QuestTracker")
    void CycleTrackedQuest();

    /**
     * Called by VHUD Blueprint when any menu screen opens or closes.
     * Sets bMenuOpen and calls RefreshVisibility().
     *
     * This explicit notify is used because VPlayerController fires no delegate
     * when the input context changes — the HUD Blueprint is the right
     * authority for "a menu is open."
     *
     * @param bOpen  True when a menu just opened, false when it closed.
     */
    UFUNCTION(BlueprintCallable, Category = "QuestTracker")
    void NotifyMenuStateChanged(bool bOpen);


    // ──────────────────────────────────────────────────────────────────
    // DISPLAY QUERIES — Blueprint reads these to populate text widgets
    // ──────────────────────────────────────────────────────────────────

    /**
     * Returns the DisplayName of the tracked quest as FText.
     * Returns FText::GetEmpty() if no quest is tracked.
     */
    UFUNCTION(BlueprintPure, Category = "QuestTracker")
    FText GetTrackedQuestTitle() const;

    /**
     * Returns the description of the first incomplete objective of the
     * tracked quest. Truncated to QuestTrackerMaxObjectiveChars (80) with
     * a horizontal ellipsis ("…") if longer.
     * Returns FText::GetEmpty() if no quest is tracked or all objectives
     * are already completed.
     */
    UFUNCTION(BlueprintPure, Category = "QuestTracker")
    FText GetCurrentObjectiveText() const;

    /**
     * Returns true when the tracker should be displayed.
     * False when: bCombatActive || bCutsceneActive || bMenuOpen || no tracked quest.
     * Blueprint binds this to the root widget's visibility (Visible vs Collapsed).
     */
    UFUNCTION(BlueprintPure, Category = "QuestTracker")
    bool ShouldBeVisible() const;

    /**
     * Returns the number of currently active quests.
     * Blueprint uses this to show or hide the cycle-arrow indicator
     * (hide the arrow when only one quest is active — cycling is pointless).
     */
    UFUNCTION(BlueprintPure, Category = "QuestTracker")
    int32 GetActiveQuestCount() const;


    // ──────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ──────────────────────────────────────────────────────────────────

    /**
     * Fired when the tracked quest or its active objective changes.
     * Blueprint refreshes the quest title and objective text widgets.
     * Fires on: SetTrackedQuest(), objective completed, quest completed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "QuestTracker")
    void OnTrackerContentChanged();

    /**
     * Fired when the tracker transitions between visible and hidden.
     * Blueprint plays a slide-in or slide-out animation.
     *
     * @param bNowVisible  True if the tracker just became visible.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "QuestTracker")
    void OnVisibilityChanged(bool bNowVisible);


private:

    // ── Cached subsystem references (set in NativeConstruct, valid until NativeDestruct)
    UPROPERTY()
    TWeakObjectPtr<UVQuestManager> CachedQuestManager;

    UPROPERTY()
    TWeakObjectPtr<UVGameEventDispatcher> CachedDispatcher;

    UPROPERTY()
    TWeakObjectPtr<UVCinematicManager> CachedCinematicManager;

    // ── Visibility gating flags — tracker hides if any of these is true
    bool bCombatActive   = false;
    bool bCutsceneActive = false;
    bool bMenuOpen       = false;

    // ── Tracks previous visibility state to fire OnVisibilityChanged only on change
    bool bWasVisible = false;

    /**
     * Compares ShouldBeVisible() against bWasVisible.
     * If the state changed, updates bWasVisible and fires OnVisibilityChanged.
     * Called after any flag or quest state change.
     */
    void RefreshVisibility();

    // ── Delegate handlers (UFUNCTION required for AddDynamic / RemoveDynamic)
    UFUNCTION() void HandleTrackedQuestChanged(FName NewQuestID);
    UFUNCTION() void HandleObjectiveCompleted(FName QuestID, FName ObjectiveID);
    UFUNCTION() void HandleQuestCompleted(FName QuestID);
    UFUNCTION() void HandleCombatStarted(FName FirstEnemy, bool bIsBoss);
    UFUNCTION() void HandleCombatEnded(bool bVictory, int32 Gold, int32 XP);
    UFUNCTION() void HandleCinematicStarted(FName CinematicID);
    UFUNCTION() void HandleCinematicEnded(FName CinematicID, bool bWasSkipped);
};
