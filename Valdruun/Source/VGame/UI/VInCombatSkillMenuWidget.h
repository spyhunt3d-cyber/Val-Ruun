#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"    // EVStatusEffect, EVBattleRow, EVElementType
#include "Characters/VBaseCharacter.h"  // Full include required: TObjectPtr<AVBaseCharacter> in FVAOETargetPreview USTRUCT (Phase 75)
#include "VInCombatSkillMenuWidget.generated.h"

// Forward declarations
class UVSkillNode;
class UVDifficultySubsystem;


// =============================================================================
// FVAOETargetPreview (Phase 75 — Target Lock, AOE Preview & Interrupts)
// =============================================================================

/**
 * FVAOETargetPreview
 *
 * Per-enemy damage estimate for an AoE skill hover.
 * Populated by FillDamagePreview() when TargetScope != SingleEnemy.
 * Stored in FVSkillPreviewData::AoETargets.
 *
 * VAOEPreviewWidget reads these to overlay estimated damage on each portrait
 * in the turn queue row.
 *
 * Phase 75 — Target Lock, AOE Preview & Interrupts.
 */
USTRUCT(BlueprintType)
struct FVAOETargetPreview
{
    GENERATED_BODY()

    /** The enemy this estimate is for. Blueprint resolves portrait from this. */
    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<AVBaseCharacter> TargetCharacter = nullptr;

    /** Estimated minimum damage (after ±10% variance floor). Blueprint prefixes with "~". */
    UPROPERTY(BlueprintReadOnly)
    int32 EstimatedDamageMin = 0;

    /** Estimated maximum damage (after ±10% variance ceiling). */
    UPROPERTY(BlueprintReadOnly)
    int32 EstimatedDamageMax = 0;

    /** True if this hit would break at least one of the target's Null Shield layers. */
    UPROPERTY(BlueprintReadOnly)
    bool bWouldBreakShield = false;

    /** Element color for the damage number row. From VHUD::GetElementColor(HitElement). */
    UPROPERTY(BlueprintReadOnly)
    FLinearColor ElementColor = FLinearColor::White;
};


// =============================================================================
// FVSkillPreviewData
// =============================================================================

/**
 * FVSkillPreviewData
 *
 * Computed outcome preview for a single skill hovered in the combat skill menu.
 * Populated by UVInCombatSkillMenuWidget::BuildPreviewForSkill() and passed to
 * Blueprint via OnSkillPreviewReady so it can render the compact preview panel.
 *
 * Panel is intentionally compact (4–5 lines maximum) and appears immediately
 * on hover with no animation delay. It disappears instantly on confirm or
 * when the player navigates to a different skill.
 *
 * All damage estimates use "~" prefix because they are base calculations only.
 * Actual damage varies with ±10% random variance, criticals, and enemy buffs.
 *
 * Phase 33 Patch — Pre-Confirm Skill Preview
 */
USTRUCT(BlueprintType)
struct FVSkillPreviewData
{
    GENERATED_BODY()

    // ── COMMON FIELDS ─────────────────────────────────────────────────────

    /** The skill node this preview describes. Blueprint reads this for the skill name. */
    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<UVSkillNode> SkillNode = nullptr;

    /** MP cost for display in the preview panel (mirrors the cost on the skill slot). */
    UPROPERTY(BlueprintReadOnly)
    int32 MPCost = 0;

    /** True if this skill consumes ALL remaining MP (Forbidden Technique). */
    UPROPERTY(BlueprintReadOnly)
    bool bCostsAllMP = false;

    /** Current MP value at preview time — shown in red when bCostsAllMP is true. */
    UPROPERTY(BlueprintReadOnly)
    int32 CurrentMP = 0;

    /** Localized description of who the skill targets (e.g. "Single", "All Enemies"). */
    UPROPERTY(BlueprintReadOnly)
    FText TargetScopeText;

    // ── DAMAGE SKILLS ─────────────────────────────────────────────────────

    /** True if this skill deals damage and the damage estimate fields are valid. */
    UPROPERTY(BlueprintReadOnly)
    bool bIsDamageSkill = false;

    /**
     * Estimated minimum damage output at current attacker stats vs target defense.
     * Includes the −10% variance floor. Blueprint prefixes with "~".
     * Only valid when bIsDamageSkill = true.
     */
    UPROPERTY(BlueprintReadOnly)
    int32 EstimatedDamageMin = 0;

    /**
     * Estimated maximum damage output at current attacker stats vs target defense.
     * Includes the +10% variance ceiling. Blueprint prefixes with "~".
     * Only valid when bIsDamageSkill = true.
     */
    UPROPERTY(BlueprintReadOnly)
    int32 EstimatedDamageMax = 0;

    /**
     * Color hint for the damage estimate text.
     * Green if the skill element is a weakness of the current target.
     * Red if the skill element is resisted by the target.
     * Gold if a critical hit is possible (class passive or skill flag).
     * White otherwise.
     */
    UPROPERTY(BlueprintReadOnly)
    FLinearColor DamageEstimateColor = FLinearColor::White;

    /** True if the element is a weakness of the current target. */
    UPROPERTY(BlueprintReadOnly)
    bool bIsElementWeakness = false;

    /** True if the element is resisted by the current target. */
    UPROPERTY(BlueprintReadOnly)
    bool bIsElementResisted = false;

    /**
     * Null Shield interaction text. Examples:
     *   "Breaks 1 [Ice] shield"  — when the skill element matches a shield layer.
     *   "No shield interaction"  — skill element does not match any remaining shield.
     *   "Bypasses all shields"   — Null or True Damage skills.
     * Only meaningful when bIsDamageSkill = true.
     */
    UPROPERTY(BlueprintReadOnly)
    FText ShieldInteractionText;

    /**
     * The element icon color for the shield interaction text.
     * Set via VHUD::GetElementColor() for the matching element.
     */
    UPROPERTY(BlueprintReadOnly)
    FLinearColor ShieldElementColor = FLinearColor::White;

    /**
     * Status effect this skill applies (EVStatusEffect::None if none).
     * Blueprint renders a small status icon + name + duration when not None.
     */
    UPROPERTY(BlueprintReadOnly)
    EVStatusEffect AppliedStatusEffect = EVStatusEffect::None;

    /** Display duration of the applied status effect in turns. 0 = permanent / N/A. */
    UPROPERTY(BlueprintReadOnly)
    int32 StatusEffectDurationTurns = 0;

    // ── HEALING SKILLS ────────────────────────────────────────────────────

    /** True if this skill restores HP or revives. */
    UPROPERTY(BlueprintReadOnly)
    bool bIsHealingSkill = false;

    /** Estimated minimum HP restored. Blueprint prefixes with "~". */
    UPROPERTY(BlueprintReadOnly)
    int32 EstimatedHealMin = 0;

    /** Estimated maximum HP restored. Blueprint prefixes with "~". */
    UPROPERTY(BlueprintReadOnly)
    int32 EstimatedHealMax = 0;

    /** True if this skill revives a downed party member. Blueprint shows "Revives at 25% HP". */
    UPROPERTY(BlueprintReadOnly)
    bool bIsReviveSkill = false;

    // ── BUFF SKILLS ───────────────────────────────────────────────────────

    /** True if this skill applies a stat buff. */
    UPROPERTY(BlueprintReadOnly)
    bool bIsBuffSkill = false;

    /**
     * Human-readable stat change for the preview.
     * E.g. "ATK +30% for 3 turns" or "SPD +15% for 2 turns".
     * Blueprint renders this as a single line when bIsBuffSkill = true.
     */
    UPROPERTY(BlueprintReadOnly)
    FText BuffStatChangeText;

    /**
     * Who the buff affects.
     * E.g. "Affects: Self" / "Affects: All Allies".
     * Blueprint renders this beneath BuffStatChangeText.
     */
    UPROPERTY(BlueprintReadOnly)
    FText BuffTargetText;

    // ── REPOSITIONING SKILLS ──────────────────────────────────────────────

    /** True if this skill moves the user between battlefield rows. */
    UPROPERTY(BlueprintReadOnly)
    bool bIsRepositionSkill = false;

    /** The row the user is currently in (before reposition). */
    UPROPERTY(BlueprintReadOnly)
    EVBattleRow RepositionFromRow = EVBattleRow::Vanguard;

    /** The row the user will move to after using this skill. */
    UPROPERTY(BlueprintReadOnly)
    EVBattleRow RepositionToRow = EVBattleRow::Vanguard;

    /**
     * Melee damage multiplier change text.
     * E.g. "Melee damage: 100% → 30%" for Vanguard → Rearguard.
     * Blueprint renders the "from → to" arrow notation.
     */
    UPROPERTY(BlueprintReadOnly)
    FText MeleeDeltaText;

    /**
     * Defense bonus change text.
     * E.g. "Defense: Standard → +10%".
     */
    UPROPERTY(BlueprintReadOnly)
    FText DefenseDeltaText;

    // ── FORBIDDEN TECHNIQUE FIELDS ────────────────────────────────────────

    /**
     * True if this is a Forbidden Technique (consumes all MP, one-use per battle).
     * Blueprint draws a red border on the preview panel and shows the warning text.
     */
    UPROPERTY(BlueprintReadOnly)
    bool bIsForbiddenTechnique = false;

    // ── AOE PREVIEW FIELDS (Phase 75) ─────────────────────────────────────────

    /**
     * True when TargetScope != SingleEnemy AND bIsDamageSkill.
     * When true, AoETargets contains one entry per affected enemy.
     * When false, AoETargets is empty and VAOEPreviewWidget shows nothing.
     */
    UPROPERTY(BlueprintReadOnly)
    bool bIsAoESkill = false;

    /**
     * One FVAOETargetPreview per enemy that would be hit by this skill.
     * Populated by FillDamagePreview() when bIsAoESkill is true.
     * Empty for single-target skills.
     */
    UPROPERTY(BlueprintReadOnly)
    TArray<FVAOETargetPreview> AoETargets;

    /**
     * Localized interrupt description for skills that modify turn order.
     * Populated by BuildInterruptPreviewText() when the skill has an interrupt effect.
     * Empty FText = this skill does not interrupt turns.
     * Examples: "Delays Ravenblight by 2 turns" / "Acts next: Sable"
     */
    UPROPERTY(BlueprintReadOnly)
    FText InterruptPreviewText;
};


// =============================================================================
// UVInCombatSkillMenuWidget
// =============================================================================

/**
 * UVInCombatSkillMenuWidget
 *
 * The in-combat skill selection menu shown during the player's turn.
 * Displays a grid of available skill slots for the active party member and,
 * when a skill is hovered, shows a compact projected outcome preview panel
 * (Phase 33 Patch — Pre-Confirm Skill Preview).
 *
 * PREVIEW PANEL BEHAVIOR
 * ───────────────────────
 * The preview panel appears IMMEDIATELY on hover — no delay or animation.
 * It disappears INSTANTLY when the player confirms a skill or navigates away.
 * No extra button press is added. The skill menu operates identically to before
 * the preview was added; the panel is purely informational.
 *
 * SETTINGS GATE
 * ──────────────
 * The player can disable the preview via Settings → Gameplay →
 * "Show skill outcome preview: Off" (saved as FVSettingsSaveData::bShowSkillOutcomePreview).
 * When Off, skills show only name, MP cost, and description — no damage numbers.
 *
 * DAMAGE ESTIMATE ACCURACY
 * ─────────────────────────
 * Estimates use base stat calculation only. The "~" prefix in all number fields
 * signals that actual results will vary (±10% variance, criticals, enemy buffs).
 * Do NOT display these as guarantees.
 *
 * VDamageCalculator (Phase 49) will provide the actual estimate function.
 * Until then, estimates use simplified attacker ATK/MAG vs target DEF/RES.
 *
 * GDD reference: § 3.1 — Action economy, Pre-confirm skill preview
 * Phase 33 Patch — Pre-Confirm Skill Preview
 */
UCLASS(Abstract)
class VGAME_API UVInCombatSkillMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // MENU SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Opens the skill menu for the active combatant.
     * Reads the character's class skill tree, populates slot data, and fires
     * OnSkillMenuOpened so Blueprint builds the skill grid.
     *
     * @param ActiveCharacter  The character whose turn it is (whose skills to show).
     * @param CurrentTarget    The character currently selected as combat target.
     *                         Used for damage estimates and shield interaction text.
     *                         May be null if no target is selected yet.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Menu")
    void OpenSkillMenu(AVBaseCharacter* ActiveCharacter,
                       AVBaseCharacter* CurrentTarget);

    /**
     * Closes the skill menu and hides the preview panel.
     * Fires OnSkillMenuClosed. Call after skill confirm or cancel.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Menu")
    void CloseSkillMenu();

    /**
     * Updates the current combat target. If a skill is being hovered, the
     * preview panel recalculates damage estimates for the new target immediately.
     *
     * @param NewTarget  The newly selected target (may be null to clear).
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Menu")
    void SetCurrentTarget(AVBaseCharacter* NewTarget);

    /**
     * Registers all living enemies in the current encounter.
     * Required for AoE skill preview — FillDamagePreview iterates this list
     * to compute per-target estimates when a skill's TargetScope is AoE.
     *
     * Call this after combat starts (same time as OpenSkillMenu).
     * Call again if an enemy dies mid-combat to keep the list accurate.
     *
     * @param Enemies  All living enemy combatants in the encounter.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Menu")
    void SetCombatEnemies(const TArray<AVBaseCharacter*>& Enemies);


    // ─────────────────────────────────────────────────────────────────────
    // HOVER / SELECTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player highlights (hovers or navigates to)
     * a skill slot. If skill outcome preview is enabled, immediately builds
     * and fires the preview data via OnSkillPreviewReady.
     *
     * @param HoveredSkillNode  The skill node now highlighted. Null = preview hidden.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Menu")
    void NotifySkillHovered(UVSkillNode* HoveredSkillNode);

    /**
     * Called by Blueprint when the player confirms a skill selection.
     * Hides the preview panel instantly (no animation) and fires OnSkillConfirmed.
     * Does NOT execute the skill — that is the battle manager's responsibility.
     *
     * @param ConfirmedSkillNode  The skill node the player confirmed.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Menu")
    void NotifySkillConfirmed(UVSkillNode* ConfirmedSkillNode);

    /**
     * Called by Blueprint when focus leaves the skill grid (player cancels).
     * Hides the preview panel.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Menu")
    void NotifySkillHoverCleared();


    // ─────────────────────────────────────────────────────────────────────
    // PREVIEW PANEL QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns whether the skill outcome preview is enabled in settings.
     * Blueprint uses this to decide whether to give the preview panel
     * a non-zero size in its layout.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Menu")
    bool IsPreviewEnabled() const;

    /**
     * Returns the most recently computed preview data.
     * Blueprint reads this to populate the preview panel after OnSkillPreviewReady fires.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Menu")
    const FVSkillPreviewData& GetLastPreviewData() const { return LastPreviewData; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by OpenSkillMenu(). Blueprint builds the skill grid from the
     * active character's skill nodes and adds slot widgets.
     *
     * @param ActiveCharacter  Who the skills belong to.
     * @param bPreviewEnabled  Whether the preview panel column should be visible.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Menu")
    void OnSkillMenuOpened(AVBaseCharacter* ActiveCharacter, bool bPreviewEnabled);

    /**
     * Fired by CloseSkillMenu(). Blueprint plays no close animation —
     * the menu must disappear instantly to not delay combat pace.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Menu")
    void OnSkillMenuClosed();

    /**
     * Fired by NotifySkillHovered() when preview is enabled and a skill is valid.
     * Blueprint populates all preview panel text blocks and icons from PreviewData.
     * Fired with bVisible=false by NotifySkillHoverCleared() to hide the panel.
     *
     * @param bVisible     True to show the panel; false to hide it instantly.
     * @param PreviewData  The computed preview (only valid when bVisible=true).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Menu")
    void OnSkillPreviewReady(bool bVisible, const FVSkillPreviewData& PreviewData);

    /**
     * Fired when the player confirms a skill. Blueprint uses this to know when
     * to hide the menu (after the skill resolves, the menu is already gone).
     *
     * @param ConfirmedSkillNode  The skill that was confirmed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Menu")
    void OnSkillConfirmed(UVSkillNode* ConfirmedSkillNode);


protected:

    /** NativeConstruct — caches the game instance for settings reads. */
    virtual void NativeConstruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PREVIEW BUILDING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds a complete FVSkillPreviewData for the given skill node.
     * Uses CachedActiveCharacter and CachedTarget for stat lookups.
     * Populates LastPreviewData in place.
     *
     * This is the main computation function. It determines the skill type
     * (damage / heal / buff / reposition / forbidden) and fills all relevant
     * fields on the struct accordingly.
     *
     * @param SkillNode  The skill to build the preview for.
     */
    void BuildPreviewForSkill(UVSkillNode* SkillNode);

    /**
     * Fills damage-specific fields on OutPreview.
     * Uses simplified ATK/MAG vs DEF/RES calculation until VDamageCalculator
     * (Phase 49) is implemented.
     *
     * @param SkillNode   The damage skill.
     * @param OutPreview  The preview struct to fill.
     */
    void FillDamagePreview(UVSkillNode* SkillNode, FVSkillPreviewData& OutPreview) const;

    /**
     * Fills heal-specific fields on OutPreview.
     *
     * @param SkillNode   The healing skill.
     * @param OutPreview  The preview struct to fill.
     */
    void FillHealPreview(UVSkillNode* SkillNode, FVSkillPreviewData& OutPreview) const;

    /**
     * Fills buff-specific fields on OutPreview.
     *
     * @param SkillNode   The buff skill.
     * @param OutPreview  The preview struct to fill.
     */
    void FillBuffPreview(UVSkillNode* SkillNode, FVSkillPreviewData& OutPreview) const;

    /**
     * Fills repositioning-specific fields on OutPreview using the attacker's
     * current BattleRow and the destination row on the skill node.
     *
     * @param SkillNode   The reposition skill.
     * @param OutPreview  The preview struct to fill.
     */
    void FillRepositionPreview(UVSkillNode* SkillNode, FVSkillPreviewData& OutPreview) const;

    /**
     * Returns the localized target scope description for a given skill.
     * E.g. "Target: Single" / "Target: All Enemies" / "Target: Vanguard Row".
     *
     * @param SkillNode  The skill to describe.
     */
    FText BuildTargetScopeText(UVSkillNode* SkillNode) const;

    /**
     * Returns the shield interaction text for a given skill element vs the
     * current target's active shields (via VBreakSystem).
     *
     * @param SkillElement  The skill's element type.
     * @param OutColor      Set to the element's color via VHUD::GetElementColor().
     */
    FText BuildShieldInteractionText(
        EVElementType SkillElement, FLinearColor& OutColor) const;

    /**
     * Returns the melee damage output multiplier for a given battlefield row.
     * Reads from VGameConstants — no magic numbers.
     *
     * @param Row  The row to look up.
     */
    static float GetMeleeMultiplierForRow(EVBattleRow Row);

    /**
     * Returns the additive defense bonus fraction for a given battlefield row.
     * Vanguard = 0.0, Mid = DefenseBonusMid, Rearguard = DefenseBonusRearguard.
     *
     * @param Row  The row to look up.
     */
    static float GetDefenseBonusForRow(EVBattleRow Row);


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The character whose turn it currently is. Set by OpenSkillMenu(). */
    TWeakObjectPtr<AVBaseCharacter> CachedActiveCharacter;

    /** The current combat target for damage estimate calculations. May be null.
     *  Marked mutable because FillDamagePreview() (a const function) temporarily
     *  swaps this pointer to compute per-target AoE previews. */
    mutable TWeakObjectPtr<AVBaseCharacter> CachedTarget;

    /**
     * All living enemies in the current encounter.
     * Set by SetCombatEnemies(). Used by FillDamagePreview() to build
     * per-target AoE preview entries when a skill's TargetScope is AoE.
     */
    TArray<TWeakObjectPtr<AVBaseCharacter>> CachedEnemies;

    /** The most recently computed preview data. Returned by GetLastPreviewData(). */
    FVSkillPreviewData LastPreviewData;

    /** The skill node currently being hovered (null = no hover). */
    TWeakObjectPtr<UVSkillNode> CurrentHoveredSkill;

    /** True while the skill menu is open. Guards against stale hover events. */
    bool bMenuOpen = false;
};
