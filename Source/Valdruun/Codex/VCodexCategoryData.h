#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "VTypes.h"
#include "VCodexCategoryData.generated.h"


/**
 * UVCodexCategoryData
 *
 * A DataAsset that defines the visual identity of one Codex category.
 * Nine instances are created — one per EVCodexCategory value.
 *
 * WHAT THIS IS USED FOR
 * ──────────────────────
 * • Category tab icons and colors in VCodexWidget
 * • Category header artwork displayed at the top of the entry list
 * • Progress display: "X / TotalEntriesInCategory unlocked"
 * • CategoryDescription shown at the top of an empty category before
 *   any entries are unlocked (gives context without spoiling content)
 *
 * ASSET NAMING
 * ─────────────
 * DA_CodexCat_Kingdoms, DA_CodexCat_Races, DA_CodexCat_TheSeraphveil,
 * DA_CodexCat_MagicAndLeyLines, DA_CodexCat_TheThreeReligions,
 * DA_CodexCat_TheVethranAge, DA_CodexCat_Companions,
 * DA_CodexCat_NullriftAndAnchors, DA_CodexCat_TheArchons
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Assign all 9 assets in BP_VCodexManager::CategoryDataAssets array.
 * VCodexManager builds an EVCodexCategory → UVCodexCategoryData map at Initialize().
 *
 * Patch H — Codex Category Display Data
 * Phase 24 — Codex / Lore System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVCodexCategoryData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which Codex category this asset represents.
     * Must be unique across all 9 CategoryDataAssets assigned to the manager.
     * VCodexManager validates for duplicates at Initialize() and logs warnings.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Category")
    EVCodexCategory Category = EVCodexCategory::Kingdoms;

    /**
     * Display name for this category, shown on the tab and in the category header.
     * Example: "The Nine Kingdoms", "The Vethran Age"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Category")
    FText CategoryName;

    /**
     * A 1–3 sentence description of this category.
     * Shown at the top of the entry list before any entries are unlocked,
     * and as a subtitle under the category header once entries appear.
     * Should describe what the player will learn, without spoiling content.
     * Example for TheSeraphveil: "What little is known of the Seraphveil. Most
     * knowledge was hidden intentionally. The truth grows stranger the deeper you go."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Category",
              meta = (MultiLine = true))
    FText CategoryDescription;

    /**
     * Total number of lore entries in this category (unlocked + locked).
     * Used for the progress counter: "X / TotalEntriesInCategory Discovered".
     * Update this value when adding new DA_Codex_* assets for this category.
     * Do NOT compute this at runtime by counting registered entries — the designer
     * must declare the intended total so locked entries show as a concrete goal.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Category",
              meta = (ClampMin = "0"))
    int32 TotalEntriesInCategory = 0;


    // ─────────────────────────────────────────────────────────────────────
    // VISUAL IDENTITY (Patch H)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Small icon displayed on the category tab in VCodexWidget.
     * Used in both selected and unselected tab states (Blueprint adjusts opacity).
     * Target size: 64×64 or 128×128.
     * Examples: a crown (Kingdoms), a skull-flame (Archons), a rune stone (Vethran Age).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Category|Visual")
    TObjectPtr<UTexture2D> CategoryIcon = nullptr;

    /**
     * Wide header artwork displayed at the top of the entry list when this category is active.
     * Should evoke the category's visual theme (e.g. glacier and crown for Kingdoms tab).
     * Target size: 1920×300 or similar panoramic crop.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Category|Visual")
    TObjectPtr<UTexture2D> CategoryHeaderArt = nullptr;

    /**
     * Accent color for this category.
     * Used on the tab highlight, entry unlock flash, and category header border.
     * Suggested color palette (match art direction doc § 3 kingdom colors):
     *   Kingdoms         → warm parchment  (#C4A46A)
     *   Races            → soft teal       (#4A8FA8)
     *   TheSeraphveil    → silver-white    (#C8D0D8)
     *   MagicAndLeyLines → ley-blue        (#5080C8)
     *   TheThreeReligions → amber-gold     (#C89040)
     *   TheVethranAge    → Resonance pearl (#C8C0B8)
     *   Companions       → warm rose       (#B87878)
     *   NullriftAndAnchors → Null silver   (#808898)
     *   TheArchons       → archon crimson  (#8C2020)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Codex Category|Visual")
    FLinearColor CategoryColor = FLinearColor(0.77f, 0.64f, 0.42f, 1.0f);  // Default: parchment
};
