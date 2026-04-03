#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

// UTexture2D — used for the rank badge texture.
#include "Engine/Texture2D.h"

#include "VUnveiledRankDisplayData.generated.h"


/**
 * EVUnveiledRank
 *
 * The six ranks of The Unveiled, from newest initiate to fully trusted operative.
 * Mirrors the int32 rank stored in UVGuildPost (0–5) as a named enum for
 * Blueprint-friendly display data lookups.
 *
 * IMPORTANT: The underlying rank in UVGuildPost is still stored as int32.
 * This enum exists solely so UVUnveiledRankDisplayData can key off a named
 * value in the editor instead of a raw integer — cleaner and less error-prone.
 * Cast int32 → EVUnveiledRank when creating display data widgets.
 *
 * Commission tier access per rank (GDD § 8.1):
 *   Outsider  (0) — no commission access
 *   Iron      (1) — Iron tier commissions available
 *   Bronze    (2) — Bronze tier unlocked
 *   Silver    (3) — Silver tier unlocked
 *   Gold      (4) — Gold tier unlocked; Black Mark commissions visible
 *   BlackMark (5) — Full Black Market access; Unveiled premium rewards
 */
UENUM(BlueprintType)
enum class EVUnveiledRank : uint8
{
    Outsider  UMETA(DisplayName = "Outsider"),   // 0: no rank; cannot access commissions
    Iron      UMETA(DisplayName = "Iron"),        // 1: basic operative; Iron commissions
    Bronze    UMETA(DisplayName = "Bronze"),      // 2: experienced; Bronze commissions
    Silver    UMETA(DisplayName = "Silver"),      // 3: trusted; Silver commissions
    Gold      UMETA(DisplayName = "Gold"),        // 4: inner circle; Gold + Black Mark commissions
    BlackMark UMETA(DisplayName = "Black Mark")  // 5: full clearance; Black Market unlocked
};


/**
 * UVUnveiledRankDisplayData
 *
 * A DataAsset that maps one EVUnveiledRank to its badge texture, color,
 * and UI copy strings shown in the Guild Post screen and rank-up notification.
 *
 * CREATE ONE ASSET PER RANK in the Content Browser:
 *   DA_Rank_Outsider, DA_Rank_Iron, DA_Rank_Bronze,
 *   DA_Rank_Silver, DA_Rank_Gold, DA_Rank_BlackMark
 *
 * HOW IT IS USED
 * ───────────────
 * VGuildPostWidget fetches the display data for the player's current rank
 * (cast from UVGuildPost::GetUnveiledRank()) to show:
 *   - The rank badge on the header bar (RankBadgeTexture + RankColor)
 *   - The rank name beside the badge (RankName)
 *   - What this rank unlocks in the "Your Standing" tooltip (UnlockSummary)
 *
 * The rank-up notification widget also uses RankDescription as the body text
 * for the "You have been promoted" pop-up.
 *
 * ALL FIELDS ARE FILLED IN THE UE5 EDITOR BY BRENDEN.
 *
 * GDD reference:       § 8.1 — Currency (Unveiled Marks, Guild tiers)
 * ARCHITECTURE.md ref: § 6 — VGuildPost
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVUnveiledRankDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which rank this data asset represents.
     * Must be unique per asset — one asset per EVUnveiledRank value.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVUnveiledRank Rank = EVUnveiledRank::Outsider;

    /**
     * The rank title displayed in the Guild Post header and the rank-up pop-up.
     * Should be short (1–2 words). Keep the tone secretive — The Unveiled
     * doesn't use flashy public titles.
     * Examples: "Outsider", "Iron Brand", "Bronze Cipher", "The Marked"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText RankName;


    // ─────────────────────────────────────────────────────────────────────
    // BADGE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The badge icon shown beside the player's rank in the Guild Post UI.
     * 64×64 px. Each rank should have a visually distinct badge design —
     * a small branded mark, cipher, or wax seal motif.
     * The Outsider badge can be a blank/locked seal.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Badge")
    TObjectPtr<UTexture2D> RankBadgeTexture;

    /**
     * Tint color applied to the rank badge and all rank-colored UI elements
     * (e.g., commission row highlight, rank-up notification border).
     * Should match the commission tier color coding:
     *   Outsider = Gray, Iron = White-Silver, Bronze = Bronze/Copper,
     *   Silver = Silver/Blue, Gold = Gold/Amber, BlackMark = Red-Black
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Badge")
    FLinearColor RankColor = FLinearColor::White;


    // ─────────────────────────────────────────────────────────────────────
    // COPY TEXT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * One or two sentence description of what this rank means within The Unveiled.
     * Shown in the rank-up notification pop-up as the body text.
     * Keep the tone in-world — The Unveiled are a secretive guild, not a cheery club.
     * Example for Iron: "You've proven useful. Don't make us regret it."
     * Example for BlackMark: "There is no higher trust than knowing everything we know."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Copy",
        meta = (MultiLine = true))
    FText RankDescription;

    /**
     * A brief bullet-point summary of what this rank unlocks, shown in the
     * "Your Standing" tooltip on the Guild Post header badge.
     * List only what is NEW at this rank (not accumulated from prior ranks).
     * Keep under 80 characters per line.
     * Example for Bronze: "Bronze-tier commissions\n+5% Unveiled Mark bonus on payouts"
     * Example for BlackMark: "Black Market inventory\nAll commission tiers\nDeniable-asset jobs"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Copy",
        meta = (MultiLine = true))
    FText UnlockSummary;
};
