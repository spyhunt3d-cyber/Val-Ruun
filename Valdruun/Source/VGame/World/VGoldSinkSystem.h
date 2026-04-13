#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VGoldSinkSystem.generated.h"

// ─────────────────────────────────────────────────────────────────────────────
// Result enum — returned by all gold sink functions so Blueprint can react.
// Defined here (not VTypes.h) because it is local to this system only.
// ─────────────────────────────────────────────────────────────────────────────

UENUM(BlueprintType)
enum class EVGoldSinkResult : uint8
{
    Success             UMETA(DisplayName = "Success"),
    InsufficientGold    UMETA(DisplayName = "Insufficient Gold"),
    AlreadyCompleted    UMETA(DisplayName = "Already Completed"),
    InvalidAmount       UMETA(DisplayName = "Invalid Amount"),
    SystemNotFound      UMETA(DisplayName = "System Not Found"),
};

// ─────────────────────────────────────────────────────────────────────────────
// FVGoldSinkResult USTRUCT — rich feedback struct for Blueprint UI
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Returned by every gold sink function.
 * Blueprint reads FeedbackText to show a toast notification, and
 * reads GoldSpent / UMRewarded / StandingGained for stat displays.
 */
USTRUCT(BlueprintType)
struct FVGoldSinkResult
{
    GENERATED_BODY()

    /** Outcome of the sink attempt. Blueprint gates further logic on this. */
    UPROPERTY(BlueprintReadOnly, Category = "Gold Sink")
    EVGoldSinkResult Result = EVGoldSinkResult::SystemNotFound;

    /** Gold actually deducted (0 on failure). */
    UPROPERTY(BlueprintReadOnly, Category = "Gold Sink")
    int32 GoldSpent = 0;

    /** Unveiled Marks awarded (0 if none). */
    UPROPERTY(BlueprintReadOnly, Category = "Gold Sink")
    int32 UMRewarded = 0;

    /** City standing points gained (0 if none). */
    UPROPERTY(BlueprintReadOnly, Category = "Gold Sink")
    int32 StandingGained = 0;

    /** Localized feedback string — Blueprint displays this in a toast widget. */
    UPROPERTY(BlueprintReadOnly, Category = "Gold Sink")
    FText FeedbackText;
};

/**
 * UVGoldSinkSystem
 *
 * Structured gold-sink economy layer (Phase 81).
 *
 * WHY THIS EXISTS
 * ───────────────
 * As the game progresses, players accumulate more gold than shops and
 * crafting can absorb. Without intentional sinks the currency loses meaning.
 * This subsystem adds four meaningful, world-building-friendly ways to spend
 * large amounts of gold that reward the player with lore and mechanical benefits.
 *
 * FOUR SINKS
 * ──────────
 * 1. RestoreLeyBeacon — 500g per Seraphveil beacon → unlocks Waystone + 50 UM
 * 2. DonateToTemple   — 100 / 500 / 1000g tiers → city standing + UM + codex
 * 3. ContributeToGrove — 200g per section × 5 = 1000g total → Sylara approval
 * 4. PurchaseIntelReport — 200 / 500 / 800g → zone intel flags for quest/bestiary
 *
 * All functions follow the 5-step pipeline:
 *   null guard → AlreadyCompleted check → CanAfford check → SpendGold + reward → return result
 *
 * BLUEPRINT USAGE
 * ────────────────
 * Place NPC or interactable Blueprints near each sink location. In the NPC's
 * dialogue or interaction confirm handler, call the relevant function and check
 * the returned FVGoldSinkResult.Result to show the appropriate UI feedback.
 *
 * GDD reference: Phase 81
 */
UCLASS()
class VGAME_API UVGoldSinkSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SINK 1 — Seraphveil Ley Beacons
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore one dormant Seraphveil ley beacon for 500 gold.
     * Rewards: Waystone waypoint unlocked for fast travel + 50 Unveiled Marks.
     *
     * Call this when the player confirms restoration at a beacon NPC.
     * @param BeaconID  The FName ID matching the WaystoneSubsystem beacon entry.
     */
    UFUNCTION(BlueprintCallable, Category = "Gold Sinks",
        meta = (WorldContext = "WorldContextObject"))
    FVGoldSinkResult RestoreLeyBeacon(const UObject* WorldContextObject, FName BeaconID);

    /**
     * Returns true if a beacon can still be restored (i.e., not yet unlocked in Waystone).
     * Blueprint uses this to show the "Restore — 500g" option vs a greyed-out "Already Restored" state.
     */
    UFUNCTION(BlueprintPure, Category = "Gold Sinks",
        meta = (WorldContext = "WorldContextObject"))
    bool IsLeyBeaconRestorable(const UObject* WorldContextObject, FName BeaconID) const;

    // ─────────────────────────────────────────────────────────────────────
    // SINK 2 — Temple Donations
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Donate gold to a city's temple. Three accepted tiers:
     *   100g → +1 city standing
     *   500g → +2 city standing + 10 Unveiled Marks
     *  1000g → +3 city standing + sets "Codex_Temple_<CityID>" decision flag
     *
     * Any other amount returns EVGoldSinkResult::InvalidAmount.
     * @param CityID  The city FName used by VCityStanding.
     * @param Amount  Must be exactly 100, 500, or 1000.
     */
    UFUNCTION(BlueprintCallable, Category = "Gold Sinks",
        meta = (WorldContext = "WorldContextObject"))
    FVGoldSinkResult DonateToTemple(const UObject* WorldContextObject, FName CityID, int32 Amount);

    // ─────────────────────────────────────────────────────────────────────
    // SINK 3 — Fae Grove Restoration (Lumaveth only)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Contribute 200g toward restoring one section of the Lumaveth Fae Grove.
     * The grove has 5 sections (GoldSinkFaeGroveSectionCount); each costs 200g.
     * At exactly 1000g total (all 5 sections), Sylara's approval increases by 10.
     *
     * Progress is tracked via the "FaeGroveTotal" decision flag — Blueprint can
     * read GetGroveFundingTotal() to display a progress bar.
     */
    UFUNCTION(BlueprintCallable, Category = "Gold Sinks",
        meta = (WorldContext = "WorldContextObject"))
    FVGoldSinkResult ContributeToGrove(const UObject* WorldContextObject);

    /**
     * Returns the total gold contributed to the Fae Grove so far.
     * Blueprint uses this for the progress bar UI (0 to 1000g).
     */
    UFUNCTION(BlueprintPure, Category = "Gold Sinks",
        meta = (WorldContext = "WorldContextObject"))
    int32 GetGroveFundingTotal(const UObject* WorldContextObject) const;

    // ─────────────────────────────────────────────────────────────────────
    // SINK 4 — Maren Court Intelligence
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Purchase an intelligence report from the Maren Court. Three report types:
     *   Zone Enemy Report       — 200g: sets "Intel_ZoneReport_<ReportID>" flag
     *   Archon Intelligence     — 500g: sets "Intel_Archon_<ReportID>" flag
     *   Political Dossier       — 800g: sets "Intel_Dossier_<ReportID>" flag
     *
     * Blueprint reads these flags to unlock extra content in VZoneThreatData / Bestiary.
     * @param ReportID  Unique identifier for this report (e.g., "archon_glaciveth").
     * @param Amount    Must be exactly 200, 500, or 800.
     */
    UFUNCTION(BlueprintCallable, Category = "Gold Sinks",
        meta = (WorldContext = "WorldContextObject"))
    FVGoldSinkResult PurchaseIntelReport(const UObject* WorldContextObject, FName ReportID, int32 Amount);
};
