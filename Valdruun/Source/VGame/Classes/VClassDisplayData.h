#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"          // EVClassType, EVWeaponType, FVStatGrowthProfile
#include "VClassDisplayData.generated.h"

// Forward declarations
class UTexture2D;


// =============================================================================
// UVClassDisplayData
// =============================================================================

/**
 * UVClassDisplayData
 *
 * Display-only data asset for the character creation class selection screen (Screen 4)
 * and the Progression Preview panel shown on hover/select.
 *
 * One DataAsset per class — 11 total:
 *   DA_ClassDisplay_Ruinedge, DA_ClassDisplay_Mirrorclad, DA_ClassDisplay_Gravewarden,
 *   DA_ClassDisplay_Loomcaster, DA_ClassDisplay_Nullhunter, DA_ClassDisplay_Spiritcaller,
 *   DA_ClassDisplay_Veilthread, DA_ClassDisplay_Voidtracker, DA_ClassDisplay_Stormcaller,
 *   DA_ClassDisplay_ResonanceBlade, DA_ClassDisplay_BloodriteHealer
 *
 * PROGRESSION PREVIEW DATA
 * ────────────────────────
 * The three progression preview fields give players meaningful long-term goals
 * without revealing full skill trees at character creation:
 *
 *   MasteryStatDisplayName  — "DEF Mastery at Level 20" (Gravewarden example)
 *     The class's Level 20 mastery bonus stat gets +15% of its base value.
 *     Set this to a human-readable description of what that bonus IS.
 *
 *   SignatureSkillName      — skill name only + "Signature" badge, unlocked at Lv16
 *   ForbiddenTechniqueName  — skill name only + "Forbidden" badge, unlocked at Lv25
 *   ForbiddenTechniqueHint  — vague one-liner teaser (e.g. "Allows an act that
 *     should never be done") — never reveals full effect
 *
 * These values are informational display text set by the designer in the editor.
 * Actual skill tree data lives in UVClassBase / UVSkillNode.
 *
 * STAT GROWTH
 * ───────────
 * StatGrowthProfile mirrors the values on UVClassBase::StatGrowthProfile.
 * Duplicated here so the class card can show growth grades (S/A/B/C/D) without
 * needing a live VClassBase object reference during creation.
 *
 * GDD reference: § 11 — All 11 classes; § 7 — Character creation Screen 4
 * Phase 31 — Character Creation Screen
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVClassDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /** Enum value this asset represents. Used as the key in VClassSelectWidget's lookup map. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EVClassType ClassType = EVClassType::Ruinedge;

    /** Short display name for the class card header (e.g. "Ruinedge"). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText ClassDisplayName;

    /**
     * 2–3 sentence description for the class card body.
     * Should convey playstyle, role, and flavor — not full skill details.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText ClassShortDescription;


    // ─────────────────────────────────────────────────────────────────────
    // VISUALS
    // ─────────────────────────────────────────────────────────────────────

    /** Portrait or silhouette icon shown on the class card (256×256 recommended). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UTexture2D> ClassPortraitTexture;

    /**
     * Accent color applied to the class card background gradient and badge borders.
     * Use the class's thematic element color (see art direction § 3 for element palette).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    FLinearColor ClassThemeColor = FLinearColor(0.5f, 0.5f, 0.5f, 1.0f);


    // ─────────────────────────────────────────────────────────────────────
    // STAT GROWTH PREVIEW
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Growth grade for each stat — mirrors UVClassBase::StatGrowthProfile.
     * Duplicated here for display-only use during class selection; the authoritative
     * values live on the runtime UVClassBase object.
     *
     * S = fastest growth, D = slowest. Shown as letter grades on the class card.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stat Growth")
    FVStatGrowthProfile StatGrowthProfile;

    /**
     * Weapon types this class particularly benefits from.
     * Shown on the class card as recommended icons and used by VWeaponSelectWidget
     * to highlight recommended options on Screen 5.
     *
     * Mirrors UVClassBase::RecommendedWeapons.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stat Growth")
    TArray<EVWeaponType> RecommendedWeapons;


    // ─────────────────────────────────────────────────────────────────────
    // PROGRESSION PREVIEW — LEVEL 20 MASTERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Human-readable description of this class's Level 20 Mastery bonus.
     * The mastery bonus gives +15% to one specific stat permanently at Level 20.
     *
     * Format: "<StatName> Mastery at Level 20"
     * Examples:
     *   Gravewarden → "DEF Mastery at Level 20"
     *   Ruinedge    → "ATK Mastery at Level 20"
     *   Loomcaster  → "MAG Mastery at Level 20"
     *
     * GDD § 11 — Level 20 mastery is a class-defining landmark milestone.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Progression Preview",
              meta = (DisplayName = "Level 20 Mastery Description"))
    FText MasteryStatDisplayName;


    // ─────────────────────────────────────────────────────────────────────
    // PROGRESSION PREVIEW — SIGNATURE SKILL (LV16)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Name of the class's Signature Skill, unlocked at SignatureSkillMinLevel (Level 16).
     * Shown with a "Signature" badge on the Progression Preview panel.
     * Does NOT show the skill's effect — name only, to build anticipation.
     *
     * Example: Ruinedge → "Worldsplitter", Gravewarden → "Tombwall"
     *
     * GDD § 11 — Each class has one Signature Skill at Tier 4 (Level 16).
     * VGameConstants::SignatureSkillMinLevel = 16.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Progression Preview")
    FText SignatureSkillName;


    // ─────────────────────────────────────────────────────────────────────
    // PROGRESSION PREVIEW — FORBIDDEN TECHNIQUE (LV25)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Name of the class's Forbidden Technique, unlocked at ForbiddenTechniqueMinLevel (Level 25).
     * Shown with a "Forbidden" badge on the Progression Preview panel.
     * Name only — no full effect description.
     *
     * Example: Ruinedge → "Null Severance", Nullhunter → "Voidclaim"
     *
     * GDD § 11 — Tier 5 node, requires prior Signature Skill unlock.
     * VGameConstants::ForbiddenTechniqueMinLevel = 25.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Progression Preview")
    FText ForbiddenTechniqueName;

    /**
     * Vague one-line hint about the Forbidden Technique — never reveals the full effect.
     * Designed to evoke the power and risk of the technique without spoiling it.
     *
     * Examples:
     *   "Allows an act that should never be done."
     *   "The price is a piece of the world."
     *   "Some doors, once opened, do not close."
     *
     * Blueprint displays this in smaller italicized text beneath the technique name.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Progression Preview",
              meta = (MultiLine = true))
    FText ForbiddenTechniqueHint;


    // ─────────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the given weapon type is in this class's RecommendedWeapons list.
     * VWeaponSelectWidget uses this to highlight recommended options on Screen 5.
     *
     * @param Weapon  Weapon type to check.
     */
    UFUNCTION(BlueprintPure, Category = "Class Display")
    bool IsWeaponRecommended(EVWeaponType Weapon) const;
};
