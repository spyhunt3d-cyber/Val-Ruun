#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VBossDisplayData.generated.h"


/**
 * UVBossDisplayData
 *
 * Display-only data asset for Archon and boss enemies.
 * Holds presentation fields that are too boss-specific to live on UVEnemyData:
 * boss title, per-phase names, defeat quote, phase transition art, and
 * Archon-specific metadata (element color, ArchonIndex).
 *
 * WHY A SEPARATE ASSET?
 * ─────────────────────
 * UVEnemyData is used by all enemies (F-tier fodder through EX-tier Seraphveil).
 * Boss display data would clutter that asset for 95% of enemies that don't need it.
 * Keeping it separate allows VBossiaryData to optionally reference it without
 * bloating every enemy's data asset.
 *
 * ASSET NAMING CONVENTION
 * ───────────────────────
 * DA_BossDisplay_<BossID>
 * Examples: DA_BossDisplay_VerdantArchon, DA_BossDisplay_Seraphveil, DA_BossDisplay_KaelArchon
 *
 * HOW TO CREATE IN THE EDITOR
 * ────────────────────────────
 * Content Browser → right-click → Miscellaneous → Data Asset → UVBossDisplayData
 *
 * GDD reference:       § 3 — Enemy Design, § 3.3 — Archons
 * Phase 22 — Bestiary (Patch F)
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVBossDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Machine-readable ID matching the UVEnemyData::EnemyID for this boss.
     * Used to look up this asset from VBestiaryManager by enemy ID.
     * Example: "VerdantArchon", "KaelArchon", "SeraphveilFinalForm"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName BossID;

    /**
     * The boss's full narrative title, shown in the bestiary entry header
     * and on the boss defeat screen beneath the boss's display name.
     * Examples:
     *   "Archon of the Verdant Canopy"
     *   "The Frozen Record — Archon Valdris"
     *   "The Waking Null — Seraphveil"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText BossTitle;

    /**
     * True if this boss is one of the seven Archons (regional guardians).
     * Archon entries get an extra "Archon" badge in the bestiary and are
     * sorted into a dedicated Archon tab.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    bool bIsArchon = false;

    /**
     * For Archon bosses: which of the seven Archons this is (1–7 in story order).
     * 0 = not an Archon (leave 0 for non-Archon bosses).
     * Used to sort Archon entries chronologically in the bestiary.
     *
     * Story order:
     *   1 = Selmyra Archon  2 = Durmghal Archon  3 = Ferakhul Archon
     *   4 = Embral Archon   5 = Maren Archon      6 = Vethkarr Archon (Valdris)
     *   7 = Kael / True Archon (Finale)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
        meta = (EditCondition = "bIsArchon", ClampMin = "0", ClampMax = "7"))
    int32 ArchonIndex = 0;

    /**
     * Tint color for this Archon's UI elements (phase transition flash,
     * phase name labels in the bestiary). Should match the Archon's kingdom
     * element color from the art direction doc § 3 environmental lighting table.
     * For non-Archon bosses: leave as white (FLinearColor::White).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FLinearColor ArchonElementColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);


    // ─────────────────────────────────────────────────────────────────────
    // PHASE INFORMATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Display names for each combat phase, indexed 0-based (Phase 1 = index 0).
     * Shown in the bestiary entry's phase breakdown panel.
     *
     * Length must match the number of phases (PhaseTransitions.Num() + 1 in UVEnemyData).
     * Example for a 3-phase Archon:
     *   [0] = "The Crystal Throne"
     *   [1] = "The Stolen Core"
     *   [2] = "The Final Dissolution"
     *
     * Single-phase bosses have 1 entry.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phases")
    TArray<FText> PhaseNames;

    /**
     * Artwork shown during each phase transition — displayed as a full-screen
     * illustrated panel while the boss model transitions between phases.
     * Indexed 0-based; index 0 = art shown at the FIRST phase transition.
     *
     * Length should equal PhaseTransitions.Num() (one art per transition, not per phase).
     * Leave null entries to skip art for that transition (instant transition only).
     *
     * Recommended size: match the cutscene panel aspect ratio (1920×1080 or 4:3 crop).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phases")
    TArray<TObjectPtr<UTexture2D>> PhaseTransitionTextures;


    // ─────────────────────────────────────────────────────────────────────
    // VISUALS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Portrait texture used in the boss entry's bestiary thumbnail grid slot
     * and in the boss HP bar overlay during combat.
     * Separate from UVEnemyData::PortraitTexture so the bestiary can show a
     * more dramatic close-up framing for boss portraits.
     * Recommended size: 128×128 px.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UTexture2D> BossPortraitTexture;

    /**
     * Full-size illustration displayed in the bestiary's boss detail view.
     * Should be wider than standard enemy illustrations to accommodate multi-form bosses.
     * Recommended size: 768×1024 or 1024×1024 px.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UTexture2D> BossFullIllustration;


    // ─────────────────────────────────────────────────────────────────────
    // DEFEAT SCREEN
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Short quote or observation shown on the defeat screen after the player
     * defeats this boss for the first time. Should feel like a narrator's
     * closing observation or the boss's final words — a single sentence.
     *
     * Examples:
     *   "The Verdant Canopy trembled as its guardian fell silent."
     *   "For the first time in a thousand years, the glacier moved."
     *   "The Null receded — but only slightly."
     *
     * Leave empty to show no defeat quote (not recommended for Archons).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defeat Screen")
    FText DefeatQuoteText;
};
