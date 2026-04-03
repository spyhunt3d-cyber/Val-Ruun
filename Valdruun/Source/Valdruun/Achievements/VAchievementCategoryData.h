#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "VTypes.h"
#include "VAchievementCategoryData.generated.h"


/**
 * UVAchievementCategoryData
 *
 * A DataAsset that defines a single achievement category.
 * Create one instance per category (9 total):
 *   DA_AchCat_Story, DA_AchCat_Choice, DA_AchCat_Relationship,
 *   DA_AchCat_Combat, DA_AchCat_Exploration, DA_AchCat_Guild,
 *   DA_AchCat_Challenge, DA_AchCat_Secret, DA_AchCat_Endgame
 *
 * PURPOSE
 * ────────
 * The achievement menu groups achievements under tab filters.
 * Each tab corresponds to one instance of this asset.
 *
 * VAchievementManager holds a TArray<UVAchievementCategoryData*>
 * (editor-assigned on the Blueprint subclass) sorted by display order.
 *
 * CATEGORY ICON FALLBACK
 * ───────────────────────
 * UVAchievementData::CategoryIcon overrides the icon on the notification
 * popup for individual achievements. When CategoryIcon is null on the
 * achievement, the popup falls back to this asset's CategoryIcon.
 *
 * GDD reference:   § 23 — Achievement System
 * Phase:           21 (Achievement System) / Patch E (Visual Fields)
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVAchievementCategoryData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which category this asset represents.
     * Must be unique across all category DataAsset instances.
     * Used by VAchievementManager to match achievements to their tab.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EVAchievementCategory Category = EVAchievementCategory::Story;

    /**
     * Player-facing tab name shown in the achievement menu filter row.
     * Keep short — fits a single tab button (e.g. "Story", "Combat").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText CategoryName;

    /**
     * Short description of what this category covers.
     * Shown as a tooltip or header subtitle in the achievement menu.
     * e.g. "Completing the main narrative milestones."
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText CategoryDescription;


    // ─────────────────────────────────────────────────────────────────────
    // VISUALS (Patch E)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Default category badge icon for achievements in this category.
     * Overlaid on notification popups when the individual achievement's
     * CategoryIcon is null. Square texture, recommended 32×32 or 64×64.
     * Art direction: simple glyph, stone-and-light palette (§ 4).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UTexture2D> CategoryIcon;

    /**
     * Accent color used for the tab button in the achievement menu.
     * Also used as a tint on achievement cards in this category.
     * Defaults to warm parchment (#D4B483) — override per category.
     * e.g. Combat = deep red, Endgame = resonance silver-white.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    FLinearColor CategoryColor = FLinearColor(0.831f, 0.706f, 0.514f, 1.0f); // #D4B483
};
