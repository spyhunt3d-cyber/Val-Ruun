#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/VSkillPreviewSystem.h"   // FVSkillPreviewResult
#include "VGameConstants.h"
#include "VSkillPreviewWidget.generated.h"

// Forward declarations — full includes in .cpp.
class UVSkillNode;
class AVBaseCharacter;
class UVBattleManager;


/**
 * UVSkillPreviewWidget
 *
 * The pre-confirm skill preview panel shown in combat before the player
 * commits to using a skill.
 *
 * CORE DESIGN RULE (CLAUDE.md § Combat)
 * ──────────────────────────────────────
 * "Pre-confirm skill preview panel showing projected damage, shield breaks,
 *  and status effects before committing."
 *
 * WHAT THE PANEL SHOWS
 * ─────────────────────
 * • Projected damage range  — "XX – YY" (normal → crit)
 * • Element effectiveness   — WEAK! / RESIST / (neutral, no label)
 * • Shield break count      — "Breaks 1 Shield" with element icon
 * • STAGGER indicator       — shown when break would empty the shield stack
 * • Status effect           — icon + name + "N turns" duration
 * • Heal amount             — "~XX HP" estimated restore
 * • Buff description        — "ATK +30% for 3 turns" (designer-authored text)
 * • Reposition target row   — "→ Vanguard" / "→ Rearguard" etc.
 * • Target scope line       — "Target: Single Enemy" / "All Enemies" etc.
 * • RESONANCE tag           — shown for True Damage (Null magic) skills
 *
 * LIFECYCLE
 * ──────────
 * 1. VHUD creates this widget and adds it at SkillPreviewPanelZOrder (31) at
 *    combat start. The widget starts hidden (SetVisibility Collapsed).
 * 2. The in-combat skill menu (Blueprint) calls ShowPreviewForSkill() when
 *    the player hovers or selects a skill.
 * 3. ShowPreviewForSkill() calls UVSkillPreviewSystem::CalculateSkillPreview()
 *    and caches the result, then fires OnPreviewRefreshed.
 * 4. Blueprint populates all label bindings from LastResult and animates in.
 * 5. When the player moves off the skill or closes the menu, Blueprint
 *    calls HidePreview().
 *
 * DESIGN PATTERN
 * ───────────────
 * Same C++/Blueprint split as every other widget in this project:
 *   C++  → data layer: calculation, state, cached result, query functions
 *   BP   → visual layer: label bindings, animations, icons, layout
 *
 * ZOrder: ValdruunConstants::SkillPreviewPanelZOrder (31) — one level above
 * the skill menu (30) so the panel renders in front of skill slot icons.
 *
 * GDD reference: § Combat — Pre-Confirm Skill Preview
 * Phase 94 — Pre-Confirm Preview + NG+ Phase Gates + Difficulty AI Audit
 */
UCLASS(Abstract)
class VGAME_API UVSkillPreviewWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY CONTROL (called by Blueprint skill menu)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Calculate and display the pre-confirm preview for the given skill.
     *
     * Retrieves the active combatant from UVBattleManager, runs
     * UVSkillPreviewSystem::CalculateSkillPreview(), caches the result
     * in LastResult, and fires OnPreviewRefreshed for Blueprint.
     *
     * Safe to call every time the player hovers a new skill — all work is
     * read-only and the result is cached until the next call.
     *
     * @param Skill    The skill node the player is hovering or has selected.
     *                 Pass nullptr to hide the panel (calls HidePreview).
     * @param Targets  The intended targets this turn. May be empty for
     *                 self/buff skills. Blueprint should populate this from
     *                 the current target-lock selection.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Preview")
    void ShowPreviewForSkill(UVSkillNode* Skill,
                             const TArray<AVBaseCharacter*>& Targets);

    /**
     * Hide the preview panel and clear cached data.
     * Fires OnPreviewHidden.
     *
     * Call when:
     *   • The player navigates away from a skill slot
     *   • The skill menu closes
     *   • Combat ends
     *   • The player's turn ends
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Preview")
    void HidePreview();

    /**
     * Recalculate the preview for the currently displayed skill with
     * updated target information. Use when the target selection changes
     * while the same skill is hovered.
     *
     * No-op if no skill is currently being previewed (bPreviewVisible = false).
     *
     * @param NewTargets  Updated target array to recalculate against.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Preview")
    void RefreshTargets(const TArray<AVBaseCharacter*>& NewTargets);


    // ─────────────────────────────────────────────────────────────────────
    // STATE QUERIES (Blueprint reads these to populate label widgets)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the full result from the most recent calculation.
     * Blueprint skill label widgets bind to individual fields on this struct
     * (e.g. ProjectedDamageMin, bIsWeakness, ShieldLayersWouldBreak, etc.).
     */
    UFUNCTION(BlueprintPure, Category = "Skill Preview")
    const FVSkillPreviewResult& GetLastResult() const { return LastResult; }

    /**
     * Returns true while a preview is actively displayed.
     * Blueprint gates animation transitions on this flag.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Preview")
    bool IsPreviewVisible() const { return bPreviewVisible; }

    /**
     * Returns the skill node currently being previewed, or nullptr if
     * no preview is active. Blueprint can use this to read the skill icon.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Preview")
    UVSkillNode* GetCurrentSkill() const { return CurrentSkill; }

    /**
     * Returns a localized string describing the projected damage range.
     * Format: "XX – YY" where XX = floor(ProjectedDamageMin) and
     * YY = floor(ProjectedDamageMax).
     *
     * Returns an empty FText if the skill is not a damage skill.
     * Blueprint can call this directly for the damage label binding.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Preview")
    FText GetDamageRangeText() const;

    /**
     * Returns a localized element effectiveness label.
     * Returns "WEAK!" when bIsWeakness, "RESIST" when bIsResisted,
     * and an empty FText for neutral (Blueprint hides the row when empty).
     */
    UFUNCTION(BlueprintPure, Category = "Skill Preview")
    FText GetElementEffectivenessText() const;

    /**
     * Returns a localized shield break summary string.
     * Format: "Breaks 1 Shield" when ShieldLayersWouldBreak == 1.
     * Appends " — STAGGER" when bWouldStagger is also true.
     * Returns empty FText if ShieldLayersWouldBreak == 0 (no shields to break).
     */
    UFUNCTION(BlueprintPure, Category = "Skill Preview")
    FText GetBreakSummaryText() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called after ShowPreviewForSkill() successfully calculates a result.
     * Blueprint should read LastResult via GetLastResult() and populate all
     * label widgets, then animate the panel into view.
     *
     * @param Result  The freshly calculated preview result. Same as GetLastResult().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Preview")
    void OnPreviewRefreshed(const FVSkillPreviewResult& Result);

    /**
     * Called when HidePreview() is invoked.
     * Blueprint should animate the panel out and clear all label text.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Preview")
    void OnPreviewHidden();


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cache the VBattleManager subsystem reference on widget initialization.
     * Called once by UE when the widget is constructed.
     */
    virtual void NativeConstruct() override;

    /**
     * Release the VBattleManager reference and hide the panel on destruction.
     */
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached reference to VBattleManager for GetActiveCombatant() and
     * GetBattleState() queries. Populated in NativeConstruct.
     * TObjectPtr is correct here: UVBattleManager is a UGameInstanceSubsystem
     * which outlives all widgets — it is never torn down before the widget.
     * Using TWeakObjectPtr with UPROPERTY() is redundant for subsystem lifetimes.
     */
    UPROPERTY()
    TObjectPtr<UVBattleManager> CachedBattleManager;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The skill currently being previewed. Null when no preview is active. */
    UPROPERTY()
    TObjectPtr<UVSkillNode> CurrentSkill;

    /**
     * Most recent preview calculation result.
     * All Blueprint label bindings read from this struct.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview", meta = (AllowPrivateAccess = true))
    FVSkillPreviewResult LastResult;

    /** True while a preview panel is visible. */
    bool bPreviewVisible = false;

    /** Targets from the most recent ShowPreviewForSkill call. Stored for RefreshTargets(). */
    TArray<TWeakObjectPtr<AVBaseCharacter>> CachedTargets;
};
