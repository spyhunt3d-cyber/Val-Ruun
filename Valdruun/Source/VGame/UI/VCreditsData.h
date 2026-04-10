#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VCreditsData.generated.h"


// =============================================================================
// CREDITS SECTION STRUCT
// =============================================================================

/**
 * FVCreditsSection
 *
 * One labeled block in the scrolling credits list.
 * The credits widget creates a section header from SectionTitle and then
 * renders one line per entry in the Names array below it.
 *
 * Example:
 *   SectionTitle = "Story"
 *   Names = { "Brenden", "Kael (character)", "Elder Bram (character)" }
 *
 * Phase 63 — Loading Screen & Credits
 */
USTRUCT(BlueprintType)
struct FVCreditsSection
{
    GENERATED_BODY()

    /**
     * The section header displayed above the names.
     * e.g. "Story", "Characters", "Music", "Special Thanks"
     * Rendered larger and bolder than the name lines.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Credits")
    FText SectionTitle;

    /**
     * The list of names or attribution lines shown under the section header.
     * Each entry is one line in the credits scroll.
     * Keep each entry under ~60 characters so it wraps cleanly at 1080p.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Credits")
    TArray<FText> Names;
};


// =============================================================================
// CREDITS DATA ASSET
// =============================================================================

/**
 * UVCreditsData
 *
 * Editable DataAsset that holds the full credits text for VCreditsWidget.
 * Create one asset: DA_CreditsData.
 *
 * HOW TO USE IN UE5 EDITOR
 * ─────────────────────────
 * Content Browser → Add → Miscellaneous → Data Asset → UVCreditsData.
 * Name it DA_CreditsData. Add sections in order:
 *   Story, Characters, World Design, Systems, Music, Special Thanks.
 * Assign DA_CreditsData to BP_VCreditsWidget::CreditsDataAsset.
 *
 * HOW THE WIDGET USES THIS
 * ─────────────────────────
 * VCreditsWidget::BeginCredits() reads CreditsSections in order and builds
 * the full scrolling text list. Sections are separated by extra vertical space.
 * The widget does not distinguish True Ending from Standard Ending for text content
 * — both use the same text. Only the background and music differ.
 *
 * GDD reference: § 22 — Endings
 * Phase 63 — Loading Screen & Credits
 */
UCLASS(BlueprintType)
class VGAME_API UVCreditsData : public UDataAsset
{
    GENERATED_BODY()

public:

    /**
     * All credit sections in display order.
     * Blueprint iterates this array to build the scrolling credits list.
     *
     * Suggested section order per GDD:
     *   0 — Story
     *   1 — Characters
     *   2 — World Design
     *   3 — Systems
     *   4 — Music
     *   5 — Special Thanks
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Credits")
    TArray<FVCreditsSection> CreditsSections;
};
