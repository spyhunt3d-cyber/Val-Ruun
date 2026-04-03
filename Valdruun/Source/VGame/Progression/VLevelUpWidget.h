#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VLevelUpData.h"       // FVLevelUpResult
#include "VLevelUpWidget.generated.h"

/**
 * UVLevelUpWidget
 *
 * The screen shown after any character levels up. Displays:
 *   • Character portrait (shadow void if bIsProtagonist and still unresolved)
 *   • Old level → new level number
 *   • Stat delta rows: "+X HP", "+X ATK", "+X DEF", "+X SPD", "+X MAG", "+X RES"
 *     (skip any stat that did not increase, i.e. delta == 0)
 *   • Skill Points awarded: "+X Skill Points"
 *   • Landmark bonus panel (only shown when LandmarkBonusText is not empty)
 *   • "Continue" button to dismiss
 *
 * ──────────────────────────────────────────────────────────────────────────
 * ABSTRACT CLASS — BLUEPRINT MUST SUBCLASS
 * ──────────────────────────────────────────────────────────────────────────
 * Create BP_LevelUpWidget as a Blueprint subclass of this class and implement:
 *   • OnLevelUpDataReady(Result) — populate all UI elements from the result struct.
 *   • OnDismissRequested()       — play close animation (widget removed after this).
 *
 * Bind the "Continue" button's OnClicked event to OnContinuePressed().
 *
 * ──────────────────────────────────────────────────────────────────────────
 * DISPLAY FLOW (managed by VExperienceManager)
 * ──────────────────────────────────────────────────────────────────────────
 * 1. VExperienceManager::ProcessNextPendingLevelUp() creates this widget.
 * 2. Widget is added to the viewport at ZOrder=10 (above HUD).
 * 3. InitializeForResult(Result) is called → fires OnLevelUpDataReady().
 * 4. Player reads and presses "Continue" → OnContinuePressed() fires.
 * 5. VExperienceManager::NotifyLevelUpDismissed() removes the widget and
 *    shows the next queued level-up result (if any).
 *
 * IMPORTANT: Do NOT call RemoveFromParent() from Blueprint.
 * VExperienceManager manages widget lifetime — let it remove the widget.
 *
 * GDD reference:       § 5.1 — Level-up display description
 *                      § 5.2 — Landmark Level Bonuses (shown in landmark panel)
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VALDRUUN_API UVLevelUpWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION (called by VExperienceManager)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Push level-up data into this widget and trigger the Blueprint display.
     * Called by VExperienceManager immediately after the widget is added to
     * the viewport. Sets CurrentResult and fires OnLevelUpDataReady(Result).
     *
     * @param InResult  The level-up event to display.
     */
    UFUNCTION(BlueprintCallable, Category = "Level Up")
    void InitializeForResult(const FVLevelUpResult& InResult);

    /**
     * Returns the level-up result currently displayed by this widget.
     * Blueprint can call this at any time to read CharacterID, stat deltas, etc.
     */
    UFUNCTION(BlueprintPure, Category = "Level Up")
    FVLevelUpResult GetCurrentResult() const;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER INPUT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bind the "Continue" button's OnClicked event to this function in Blueprint.
     * It fires OnDismissRequested() (for Blueprint dismiss animation) then notifies
     * VExperienceManager to remove this widget and show the next queued level-up.
     *
     * IMPORTANT: Do NOT call RemoveFromParent() from Blueprint. VExperienceManager
     * calls it via NotifyLevelUpDismissed(). This ensures correct ordering.
     */
    UFUNCTION(BlueprintCallable, Category = "Level Up")
    void OnContinuePressed();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTATION HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called after CurrentResult is populated in InitializeForResult().
     * Implement in BP_LevelUpWidget to populate the widget's UI:
     *
     *   — Portrait:       Use Result.bIsProtagonist to decide portrait source.
     *                     If true AND the protagonist hasn't resolved from shadow yet,
     *                     show the shadow void portrait.
     *   — Level display:  "Level {OldLevel} → {NewLevel}"
     *   — Stat rows:      Show "+{delta}" for each stat where delta > 0.
     *                     Suggested order: HP, MP, ATK, DEF, SPD, MAG, RES.
     *                     Skip rows where the delta is 0 (stat not in growth profile).
     *   — SP award:       "+{SkillPointsAwarded} Skill Points"
     *   — Landmark panel: Show only if !Result.LandmarkBonusText.IsEmpty().
     *                     Display Result.LandmarkBonusText with an icon or glow effect.
     *
     * @param Result  The level-up data — same as GetCurrentResult().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Level Up")
    void OnLevelUpDataReady(const FVLevelUpResult& Result);

    /**
     * Called when OnContinuePressed() fires, just before VExperienceManager
     * removes this widget. Use this to play a short dismiss animation or sound.
     *
     * VExperienceManager immediately calls RemoveFromParent() after this function
     * is broadcast — so any animation should be triggered here, but the widget will
     * be gone on the next frame. For multi-frame animations, play them BEFORE the
     * player presses Continue (e.g. on a timer after OnLevelUpDataReady).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Level Up")
    void OnDismissRequested();


protected:

    /**
     * The level-up event this widget is currently displaying.
     * Set by InitializeForResult(). Read in Blueprint via GetCurrentResult() or
     * directly from the Result parameter passed to OnLevelUpDataReady().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Level Up")
    FVLevelUpResult CurrentResult;
};
