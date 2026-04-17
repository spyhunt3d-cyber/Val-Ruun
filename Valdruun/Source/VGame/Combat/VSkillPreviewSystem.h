#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VSkillPreviewSystem.generated.h"

// Forward declarations — full includes are in the .cpp only.
class UVSkillNode;
class AVBaseCharacter;
class UVBreakSystem;


// =============================================================================
// PREVIEW RESULT STRUCT
// =============================================================================

/**
 * FVSkillPreviewResult
 *
 * The complete output of a pre-confirm skill preview calculation.
 * VSkillPreviewWidget reads all fields here to populate the panel shown to the
 * player before they commit to using a skill in combat.
 *
 * Damage values are projections only — they use BaseStats and ignore active
 * buff/debuff modifiers so they can be computed quickly as a "read-only estimate."
 * The damage range (Min = normal hit, Max = crit hit) communicates variability
 * without requiring the player to understand the exact formula.
 *
 * GDD reference: § Combat — "Pre-confirm skill preview panel showing projected
 * damage, shield breaks, and status effects before committing"
 */
USTRUCT(BlueprintType)
struct VGAME_API FVSkillPreviewResult
{
    GENERATED_BODY()

    // ── Validity ──────────────────────────────────────────────────────────

    /**
     * False if the preview calculation could not run (null Skill, null Attacker,
     * or missing WorldContext). Check this before reading any other field.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsValid = false;

    // ── Damage preview ────────────────────────────────────────────────────

    /** True if this skill deals damage. Drives show/hide of damage rows in the widget. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsDamageSkill = false;

    /**
     * Projected damage for a normal (non-critical) hit.
     * Calculated via UVDamageCalculator::CalculateDamage() with bIsCritical = false.
     * Shown as the low end of the damage range display.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    float ProjectedDamageMin = 0.0f;

    /**
     * Projected damage for a critical hit (×1.5 crit multiplier applied).
     * Shown as the high end of the damage range: "XX – YY".
     * Equal to ProjectedDamageMin × 1.5 unless the formula yields a different result.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    float ProjectedDamageMax = 0.0f;

    /**
     * True if this skill bypasses defense entirely (Resonance / Null element magic).
     * Widget shows "RESONANCE" tag and skips the damage range display in favor
     * of showing true damage values.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsTrueDamage = false;

    // ── Element effectiveness ─────────────────────────────────────────────

    /**
     * Elemental multiplier applied to damage.
     *   2.0 = Weakness (target is weak to this element)
     *   1.0 = Neutral
     *   0.5 = Resist (target resists this element)
     * Read from VDamageCalculator's breakdown — uses the same VElementalTable.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    float ElementMultiplier = 1.0f;

    /** True if the skill hits a weakness on the primary target. Drives "WEAK!" indicator. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsWeakness = false;

    /** True if the target resists this skill's element. Drives "RESIST" indicator. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsResisted = false;

    // ── Break / Stagger preview ───────────────────────────────────────────

    /**
     * Number of Null Shield layers this skill would break on the primary target.
     *   0 = no break (wrong element, or target has no active shields).
     *   1 = breaks the outermost layer (result for a single-hit skill).
     *
     * Simulated by reading ShieldLayers read-only — VBreakSystem is never mutated.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    int32 ShieldLayersWouldBreak = 0;

    /**
     * True if ShieldLayersWouldBreak would empty the target's shield stack,
     * triggering Stagger on the next hit.
     * Widget shows a "STAGGER" indicator when this is true.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bWouldStagger = false;

    // ── Status effect preview ─────────────────────────────────────────────

    /**
     * Status effect this skill would apply to its targets.
     * EVStatusEffect::None means no status — hide the status row in the panel.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    EVStatusEffect AppliedStatusEffect = EVStatusEffect::None;

    /**
     * Duration in turns of the applied status effect.
     * 0 = permanent until cured or battle ends.
     * Only meaningful when AppliedStatusEffect != None.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    int32 StatusEffectDuration = 0;

    // ── Heal preview ──────────────────────────────────────────────────────

    /** True if this skill restores HP. Drives show/hide of the heal rows. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsHealingSkill = false;

    /** True if this heal can revive downed (0 HP) party members. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsReviveSkill = false;

    /**
     * Estimated HP restored: Attacker MAG × PowerMultiplier.
     * Approximate — does not account for target resistances or active buffs.
     * Only meaningful when bIsHealingSkill = true.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    float ProjectedHealAmount = 0.0f;

    // ── Buff preview ──────────────────────────────────────────────────────

    /** True if this skill applies a stat buff to the caster or party. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsBuffSkill = false;

    /**
     * Designer-authored description of the stat change for buff skills.
     * E.g., "ATK +30% for 3 turns". Shown verbatim in the preview panel.
     * No runtime computation — set by the designer on UVSkillNode::BuffStatChangeDescription.
     * Only meaningful when bIsBuffSkill = true.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    FText BuffStatChangeDescription;

    // ── Reposition preview ────────────────────────────────────────────────

    /** True if this skill moves the caster between battlefield rows. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsRepositionSkill = false;

    /**
     * The row the caster would move to when this skill is used.
     * Only meaningful when bIsRepositionSkill = true.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    EVBattleRow RepositionTargetRow = EVBattleRow::Vanguard;

    // ── Target scope ──────────────────────────────────────────────────────

    /**
     * Who this skill can target. Drives the "Target:" line in the preview panel
     * (e.g., "Single Enemy", "All Enemies", "All Allies").
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    EVTargetScope TargetScope = EVTargetScope::SingleEnemy;
};


// =============================================================================
// SKILL PREVIEW SYSTEM
// =============================================================================

/**
 * UVSkillPreviewSystem
 *
 * Stateless calculator that produces a pre-confirm skill outcome preview
 * without modifying any game state.
 *
 * Core Design Rule (CLAUDE.md § Combat):
 * "Pre-confirm skill preview panel showing projected damage, shield breaks,
 *  and status effects before committing."
 *
 * HOW IT WORKS
 * ─────────────
 * 1. Reads skill classification flags from UVSkillNode (bIsDamageSkill, etc.).
 * 2. For damage skills: calls UVDamageCalculator::CalculateDamage() twice —
 *    once with bIsCritical=false (min) and once with bIsCritical=true (max).
 *    This gives the damage range without any new formula code.
 * 3. For break preview: reads UVBreakSystem::ShieldLayers array directly (read-only).
 *    Simulates whether the skill's element would break the outermost layer,
 *    and whether that would empty the stack and trigger Stagger.
 * 4. For element effectiveness: reads FVDamageResult::ElementMultiplier /
 *    bWasWeakness / bWasResisted from the existing VDamageCalculator result.
 * 5. For heal preview: estimates Attacker MAG × PowerMultiplier (no exact formula
 *    needed — the panel shows an approximation).
 * 6. Passthrough fields (status effect, buff description, reposition row,
 *    target scope) are copied directly from the skill data asset.
 *
 * USAGE
 * ──────
 * All functions are static. No component or subsystem instance is needed.
 * Call from VSkillPreviewWidget::NativeConstruct() or OnSkillHovered().
 *
 *   FVSkillPreviewResult Preview = UVSkillPreviewSystem::CalculateSkillPreview(
 *       this, SelectedSkillNode, AttackerCharacter, TargetArray);
 *
 * GDD reference: § Combat — Pre-Confirm Skill Preview Panel
 */
UCLASS()
class VGAME_API UVSkillPreviewSystem : public UObject
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // PRIMARY ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Calculate the projected outcome of using Skill on the given targets.
     *
     * The first entry in Targets is the PRIMARY target used for all per-target
     * calculations (damage range, break prediction, element effectiveness).
     * AoE skills (AllEnemies, VanguardRow, etc.) show representative results
     * for one target and rely on TargetScope to signal the multi-hit nature.
     *
     * Targets may be empty for self-targeting and buff skills — the function
     * handles this gracefully (damage and break fields will show 0 or false).
     *
     * This function NEVER mutates any game state. It is safe to call on every
     * hover event and every frame if needed.
     *
     * @param WorldContext  Any UObject in the game world. Required for subsystem access.
     * @param Skill         The skill node being previewed. Must not be null.
     * @param Attacker      The character who would use the skill. Must not be null.
     * @param Targets       Target characters. First entry is the primary target.
     * @return              FVSkillPreviewResult with bIsValid = true on success.
     *                      bIsValid = false if Skill, Attacker, or WorldContext is null.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Preview",
              meta = (WorldContext = "WorldContext",
                      DisplayName  = "Calculate Skill Preview"))
    static FVSkillPreviewResult CalculateSkillPreview(
        const UObject*                  WorldContext,
        const UVSkillNode*              Skill,
        const AVBaseCharacter*          Attacker,
        const TArray<AVBaseCharacter*>& Targets);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Read-only simulation of how many shield layers SkillElement would break
     * on the given BreakComp WITHOUT calling TryBreakLayer() or mutating state.
     *
     * Rules (mirrors UVBreakSystem::TryBreakLayer logic):
     *   • BreakComp is null, has no layers, or is already Staggered → returns 0.
     *   • Null element: always succeeds against the outermost layer.
     *   • Other elements: succeeds only if the outermost layer matches exactly.
     *   • One skill cast = one break attempt = 0 or 1 layers broken.
     *
     * @param BreakComp     The target's BreakSystem component. May be null.
     * @param SkillElement  The element of the attacking skill.
     * @return              1 if a layer would break; 0 otherwise.
     */
    static int32 SimulateBreaks(const UVBreakSystem* BreakComp, EVElementType SkillElement);
};
