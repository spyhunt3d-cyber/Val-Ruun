#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "AI/VEnemyData.h"
#include "AI/VBossDisplayData.h"
#include "VBestiaryData.generated.h"


/**
 * UVBestiaryData
 *
 * UDataAsset that defines one entry in the enemy bestiary.
 * One asset per enemy type — paired with a UVEnemyData asset.
 *
 * WHY NOT JUST USE VEnemyData?
 * ─────────────────────────────
 * UVEnemyData holds combat data (stats, shields, AI flags). Bestiary data
 * adds bestiary-specific information that combat systems never need:
 *   • Explicit element weakness and resistance lists (not derivable from shields alone)
 *   • Kingdom / zone location IDs for the bestiary filter
 *   • True Ending lore extension (conditional text gated behind a quest flag)
 *   • Link to VBossDisplayData for Archon entries
 *
 * HOW IT ALL CONNECTS
 * ────────────────────
 * VBestiaryManager holds an array of VBestiaryData assets (assigned in the Blueprint
 * subclass). Each entry's EnemyDataRef points to the paired UVEnemyData for stats,
 * lore text, and illustrations (added via Patch F).
 *
 * ASSET NAMING CONVENTION
 * ───────────────────────
 * DA_Bestiary_<EnemyID>
 * Examples: DA_Bestiary_IceShard, DA_Bestiary_VerdantArchon, DA_Bestiary_Seraphveil
 *
 * HOW TO CREATE IN THE EDITOR
 * ────────────────────────────
 * Content Browser → right-click → Miscellaneous → Data Asset → UVBestiaryData
 *
 * GDD reference:       § 3 — Enemy Design, § 3.1 — Enemy Tiers
 * Phase 22 — Bestiary
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVBestiaryData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // CORE REFERENCE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The combat data asset this bestiary entry describes.
     * Used to read: EnemyID, DisplayName, Tier, PrimaryElement,
     * BaseShieldElements, BestiaryLoreText, BestiaryIllustration, etc.
     *
     * REQUIRED — VBestiaryManager will skip this entry if null, and log an error.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reference")
    TObjectPtr<UVEnemyData> EnemyDataRef;

    /**
     * Optional link to boss display data (phase names, defeat quote,
     * phase transition art). Only set this for Archon and named boss enemies
     * (Tier S, SS, EX). Leave null for all other enemy tiers.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reference")
    TObjectPtr<UVBossDisplayData> BossDisplayData;


    // ─────────────────────────────────────────────────────────────────────
    // ELEMENT RELATIONSHIPS
    //
    // These are EXPLICIT declarations for display — they don't affect combat
    // math, which handles elemental interactions through VBreakSystem and
    // VStatusEffectManager. The bestiary widget reads these to show the
    // weakness/resistance icons the player needs to plan their approach.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Elements that deal increased damage to this enemy (weakness = 1.25× or more).
     * Used to show "WEAK TO" icons in the bestiary entry and in the combat HUD
     * tooltip when the player selects an elemental skill.
     *
     * List only SIGNIFICANT weaknesses (25%+ damage increase), not minor
     * interactions from shield composition.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> ElementWeaknesses;

    /**
     * Elements that deal reduced damage to this enemy (resistance = 0.5× or less).
     * Used to show "RESISTS" icons in the bestiary entry.
     *
     * Null element should be listed as a resistance for Seraphveil and SS-tier
     * Null Archons — they absorb Null damage rather than taking it.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> ElementResistances;

    /**
     * Elements that deal NO damage (full immunity) to this enemy.
     * Shown as "IMMUNE" in the bestiary. Reserved for special cases
     * (e.g., Fire enemies immune to Fire, Seraphveil immune to Null).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> ElementImmunities;


    // ─────────────────────────────────────────────────────────────────────
    // LOCATION
    //
    // Where this enemy is found — used for the "Filter by Kingdom" feature
    // in the bestiary widget. A single enemy can appear across multiple kingdoms.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Kingdom(s) where this enemy type can be encountered.
     * Use FName constants from the VKingdomIDs namespace (VTypes.h):
     *   VKingdomIDs::Selmyra, VKingdomIDs::Rimvael, VKingdomIDs::Aethori,
     *   VKingdomIDs::MarenCourt, VKingdomIDs::Embral, VKingdomIDs::Durmghal,
     *   VKingdomIDs::Lumaveth, VKingdomIDs::Noxvael, VKingdomIDs::Ferakhul
     *
     * Empty = appears in multiple kingdoms or is not location-specific
     * (e.g., Riftborn that can spawn anywhere the Nullrift spreads).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Location")
    TArray<FName> KingdomIDs;


    // ─────────────────────────────────────────────────────────────────────
    // TRUE ENDING LORE (Kael's Archon Entry Only)
    //
    // Conditional lore text shown only when the player is on the True Ending
    // path. Used exclusively for Kael's bestiary entry. Left empty for all
    // other entries (VBestiaryWidget checks before displaying).
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Additional lore paragraph shown in the bestiary entry ONLY when the
     * specified quest flag is set at or above TrueEndingFlagMinValue.
     *
     * For Kael's entry: reveals the full context of why he became the
     * True Archon of Null — information only available to players who
     * completed all True Ending prerequisites.
     *
     * Leave empty (default) for all entries except Kael's Archon entry.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "True Ending Lore")
    FText TrueEndingLoreExtension;

    /**
     * Quest flag name (from VDecisionFlags namespace) that gates whether
     * TrueEndingLoreExtension is visible. Empty = extension always hidden.
     *
     * For Kael: use VDecisionFlags::TrueEnding_Eligible.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "True Ending Lore")
    FName TrueEndingFlagName;

    /**
     * Minimum value of TrueEndingFlagName required to show the True Ending
     * lore extension. Default 1 (flag must be set). Only editable when
     * TrueEndingFlagName is not None.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "True Ending Lore",
        meta = (ClampMin = "1"))
    int32 TrueEndingFlagMinValue = 1;
};
