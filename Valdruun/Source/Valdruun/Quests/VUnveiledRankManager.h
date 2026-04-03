#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VUnveiledRankDisplayData.h"   // EVUnveiledRank
#include "VQuestData.h"                  // EVQuestTier
#include "VUnveiledRankManager.generated.h"

// Forward declarations
class UVGuildPost;
class UVSaveManager;

// Broadcast when the player's rank advances (including story-forced advances).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnUnveiledRankAdvanced,
    EVUnveiledRank, OldRank, EVUnveiledRank, NewRank);

// Broadcast when marks or quest counts change but no rank-up occurred.
// VUnveiledRankWidget binds to this to keep the progress bar live.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRankProgressUpdated,
    EVUnveiledRank, CurrentRank);


// =============================================================================
// VUnveiledRankConstants
// Advancement thresholds (GDD § 8.1). Adjust here if the designer revises gates.
// =============================================================================
namespace VUnveiledRankConstants
{
    // Cumulative Unveiled Marks (all-time earned, not spendable balance) required
    // for each rank step. Outsider → Iron is story-forced and has no marks gate.
    constexpr int32 MarksThreshold_IronToBronze    = 150;
    constexpr int32 MarksThreshold_BronzeToSilver  = 400;
    constexpr int32 MarksThreshold_SilverToGold    = 900;
    constexpr int32 MarksThreshold_GoldToBlackMark = 1800;

    // Number of quests at the CURRENT rank tier that must be completed before
    // advancement is eligible. Outsider → Iron is story-forced (no quest gate).
    constexpr int32 QuestsRequired_IronToBronze    = 3;
    constexpr int32 QuestsRequired_BronzeToSilver  = 3;
    constexpr int32 QuestsRequired_SilverToGold    = 3;
    constexpr int32 QuestsRequired_GoldToBlackMark = 3;
}


// =============================================================================
// FVRankProgressData
// =============================================================================

/**
 * FVRankProgressData
 *
 * Snapshot of the player's rank advancement state used by VUnveiledRankWidget
 * and the pause-menu guild tab to render the badge, progress bar, and counters.
 */
USTRUCT(BlueprintType)
struct FVRankProgressData
{
    GENERATED_BODY()

    /** The player's current Unveiled Rank. */
    UPROPERTY(BlueprintReadOnly, Category = "Rank Progress")
    EVUnveiledRank CurrentRank = EVUnveiledRank::Outsider;

    /**
     * All-time cumulative Unveiled Marks earned (never decremented when marks are spent).
     * This is the advancement progress metric — not the current spendable balance.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Rank Progress")
    int32 CumulativeMarksEarned = 0;

    /**
     * Cumulative marks threshold to reach the next rank.
     * 0 if the player is already at BlackMark (no next rank).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Rank Progress")
    int32 MarksThresholdForNextRank = 0;

    /**
     * Number of quests completed at the current rank's commission tier.
     * Counts quests matching the current rank tier (Iron rank → Iron quests, etc.).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Rank Progress")
    int32 QuestsCompletedAtCurrentTier = 0;

    /**
     * Number of tier-appropriate quests required before rank advancement is eligible.
     * 0 if the player is already at BlackMark.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Rank Progress")
    int32 QuestsRequiredForNextRank = 0;

    /**
     * Composite progress [0.0, 1.0] toward the next rank.
     * Combines marks progress and quest progress with equal weight (50/50).
     * Returns 1.0 once both thresholds are met, or if already at BlackMark.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Rank Progress")
    float ProgressPercent = 0.0f;
};


// =============================================================================
// UVUnveiledRankManager
// =============================================================================

/**
 * UVUnveiledRankManager
 *
 * A UGameInstanceSubsystem that manages the player's progression through
 * The Unveiled's six rank states (Outsider → Iron → Bronze → Silver → Gold → BlackMark)
 * and decides when advancement thresholds are met.
 *
 * RELATIONSHIP TO UVGuildPost
 * ─────────────────────────────
 * UVGuildPost stores the rank as int32 for commission-gating and save purposes.
 * UVUnveiledRankManager is the authority on ADVANCEMENT LOGIC:
 *   • Tracks cumulative Unveiled Marks earned (separate from the spendable balance)
 *   • Tracks how many quests the player has completed per commission tier
 *   • Decides when threshold conditions are met and advances rank automatically
 *   • Handles story-forced advances (ForceAdvanceToRank) that bypass thresholds
 *   • Syncs VGuildPost::SetRank() whenever the rank changes
 *
 * RANK TIERS (GDD § 8.1)
 * ────────────────────────
 *   Outsider  (0) — default before Quest 3; no commission access
 *   Iron      (1) — Quest 3 forces this; local Iron commissions available
 *   Bronze    (2) — Firstaria chain; regional access; Unveiled Marks currency active
 *   Silver    (3) — mid-game; kingdom-wide quests; Silver equipment rewards
 *   Gold      (4) — late-game; cross-kingdom ops; legendary rewards
 *   BlackMark (5) — endgame; full network; Black Market unlocked
 *
 * AUTOMATIC ADVANCEMENT
 * ──────────────────────
 * NotifyQuestCompleted() and NotifyMarksAwarded() both call TryAdvanceRank()
 * internally. No external polling needed — rank advances as soon as both
 * the marks threshold AND quest count threshold are met for the current rank.
 *
 * STORY-FORCED ADVANCEMENT
 * ─────────────────────────
 * Quest 3 ("Elder Bram's Secret") calls ForceAdvanceToRank(Iron) directly.
 * This bypasses threshold checks — the story event is the gate, not marks/quests.
 *
 * BLACK BOARD ACCESS
 * ───────────────────
 * CheckBlackBoardAccess() returns true for Bronze rank or higher (GDD § 8.1).
 * VGuildPost::IsBlackMarketAccessible() (rank = 5) is the separate Black Market gate.
 *
 * SAVE / LOAD
 * ────────────
 * VSaveManager calls RestoreFromSaveData() on load. All rank changes call
 * VSaveManager::MarkDirty() so the next auto-save captures them.
 *
 * GDD reference:       § 8.1 — Guild tiers and Black Board
 * ARCHITECTURE.md ref: § 6 — VUnveiledRankManager
 */
UCLASS()
class VALDRUUN_API UVUnveiledRankManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes at Outsider rank with zero marks and no quest completions.
     * VSaveManager calls RestoreFromSaveData() after a load to overwrite this.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // RANK QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the player's current Unveiled Rank as a typed enum.
     * Cast to int32 via GetCurrentRankAsInt() to sync with VGuildPost.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    EVUnveiledRank GetCurrentRank() const;

    /**
     * Returns the current rank as an int32 (0–5) for systems that store it as int.
     * Equivalent to static_cast<int32>(GetCurrentRank()).
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    int32 GetCurrentRankAsInt() const;

    /**
     * Returns true if the player is at or above the given rank.
     * Prefer this over comparing raw enum values in Blueprint logic.
     *
     * @param RequiredRank  The minimum rank to check against.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    bool HasRankAtLeast(EVUnveiledRank RequiredRank) const;

    /**
     * Returns true if the player has Bronze rank or higher.
     * Required to see and accept Black Board commissions at any Guild Post city.
     * VGuildPostWidget calls this to show or hide the Black Board panel.
     *
     * @param CityID  The city whose Guild Post is being accessed.
     *                All named cities in Valdruun have a Guild Post, so this
     *                parameter is reserved for future non-guild settlements.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    bool CheckBlackBoardAccess(FName CityID) const;

    /**
     * Returns a snapshot of the player's rank advancement state for widget display.
     * Includes current rank, cumulative marks, quest counts, and composite progress.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    FVRankProgressData GetProgressData() const;


    // ─────────────────────────────────────────────────────────────────────
    // RANK ADVANCEMENT — AUTOMATIC
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record that a guild commission of the given tier was completed.
     * Increments the quest counter for that tier and calls TryAdvanceRank().
     * Call this from VQuestManager's OnQuestCompleted delegate for guild commissions.
     *
     * @param QuestID  The completed quest's ID (logged only; not stored).
     * @param Tier     The commission tier (Iron/Bronze/Silver/Gold/BlackMark).
     */
    UFUNCTION(BlueprintCallable, Category = "Unveiled Rank")
    void NotifyQuestCompleted(FName QuestID, EVQuestTier Tier);

    /**
     * Record that Unveiled Marks were awarded to the player.
     * Adds to the cumulative marks tally (separate from the spendable balance)
     * and calls TryAdvanceRank().
     * Call this from VCurrencyManager whenever AddUnveiledMarks() is called.
     *
     * @param Amount  Marks just awarded (ignored if <= 0).
     */
    UFUNCTION(BlueprintCallable, Category = "Unveiled Rank")
    void NotifyMarksAwarded(int32 Amount);

    /**
     * Returns the all-time cumulative Unveiled Marks earned.
     * This NEVER decreases when marks are spent — it is the rank progress metric.
     * The spendable balance is held separately by VCurrencyManager.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    int32 GetCumulativeMarksEarned() const;

    /**
     * Returns how many quests of the given tier the player has completed.
     * Counts accumulate permanently — they are NOT reset on rank advancement.
     * Only the threshold check (GetQuestsRequiredForNextRank) changes per rank.
     *
     * @param Tier  The commission tier to query.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    int32 GetQuestsCompletedAtTier(EVQuestTier Tier) const;


    // ─────────────────────────────────────────────────────────────────────
    // RANK ADVANCEMENT — STORY FORCED
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Force the player's rank to the specified level, bypassing all thresholds.
     * Used by story events — Quest 3 ("Elder Bram's Secret") calls this with Iron.
     * If TargetRank <= CurrentRank this is a no-op (rank never regresses).
     * Syncs VGuildPost, marks save dirty, and broadcasts OnRankAdvanced.
     *
     * @param TargetRank  The rank to set; must be higher than current rank to have effect.
     */
    UFUNCTION(BlueprintCallable, Category = "Unveiled Rank")
    void ForceAdvanceToRank(EVUnveiledRank TargetRank);


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore all rank manager state from a save file.
     * Called by VSaveManager when loading a game.
     * Syncs VGuildPost rank immediately after restoring.
     *
     * @param SavedRank            The rank stored at save time.
     * @param SavedCumulativeMarks All-time marks at save time (clamped to >= 0).
     * @param SavedQuestCounts     Quest counts per tier keyed by EVQuestTier cast to int32.
     */
    UFUNCTION(BlueprintCallable, Category = "Unveiled Rank")
    void RestoreFromSaveData(EVUnveiledRank SavedRank,
        int32 SavedCumulativeMarks,
        const TMap<int32, int32>& SavedQuestCounts);

    /**
     * Returns cumulative marks for serialization by VSaveManager.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    int32 GetCumulativeMarksForSave() const;

    /**
     * Returns quest counts per tier as TMap<int32, int32> for serialization.
     * Keys are EVQuestTier values cast to int32.
     */
    UFUNCTION(BlueprintPure, Category = "Unveiled Rank")
    TMap<int32, int32> GetQuestCountsForSave() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when the player's rank advances (including story-forced advances).
     * VUnveiledRankWidget and VGuildPostWidget listen here for rank-up UI.
     */
    UPROPERTY(BlueprintAssignable, Category = "Unveiled Rank")
    FOnUnveiledRankAdvanced OnRankAdvanced;

    /**
     * Broadcast when marks or quest counts change without a rank-up occurring.
     * VUnveiledRankWidget binds here to keep the progress bar up-to-date mid-session.
     */
    UPROPERTY(BlueprintAssignable, Category = "Unveiled Rank")
    FOnRankProgressUpdated OnProgressUpdated;


private:

    /**
     * Current rank. Initialized to Outsider; VSaveManager restores on load.
     */
    UPROPERTY()
    EVUnveiledRank CurrentRank = EVUnveiledRank::Outsider;

    /**
     * All-time cumulative Unveiled Marks earned (never decremented on spend).
     * Monotonically increasing. Used as the marks progress metric for advancement.
     */
    UPROPERTY()
    int32 CumulativeMarksEarned = 0;

    /**
     * Quest completion counts keyed by EVQuestTier cast to int32.
     * Incremented by NotifyQuestCompleted(). Values persist across rank advances.
     */
    UPROPERTY()
    TMap<int32, int32> QuestCountsByTier;

    /**
     * Check whether both the marks threshold and quest count threshold for the
     * next rank are satisfied. If so, advance one rank step.
     * Returns true if a rank advance occurred, false otherwise.
     * Does nothing if already at BlackMark or at Outsider (story-gated step).
     * Called internally after every marks/quest update.
     */
    bool TryAdvanceRank();

    /**
     * Apply a rank change: update CurrentRank, sync VGuildPost, mark save dirty,
     * and broadcast OnRankAdvanced. Called by both TryAdvanceRank and ForceAdvanceToRank.
     *
     * @param OldRank  The rank being left.
     * @param NewRank  The rank being entered.
     */
    void ApplyRankChange(EVUnveiledRank OldRank, EVUnveiledRank NewRank);

    /**
     * Returns the cumulative marks threshold required for the next rank step.
     * Returns 0 for Outsider (story-forced) and BlackMark (no next rank).
     *
     * @param FromRank  The rank being advanced FROM.
     */
    int32 GetMarksThresholdForNextRank(EVUnveiledRank FromRank) const;

    /**
     * Returns the number of tier-appropriate quests required before the next
     * rank advancement is eligible.
     * Returns 0 for Outsider (story-forced) and BlackMark (no next rank).
     *
     * @param FromRank  The rank being advanced FROM.
     */
    int32 GetQuestsRequiredForNextRank(EVUnveiledRank FromRank) const;

    /**
     * Maps each rank to the commission tier whose completion count gates advancement.
     * Iron rank → Iron tier quests count toward Bronze advancement, etc.
     * Outsider maps to Iron (unused; advancement is story-gated at that step).
     *
     * @param Rank  The rank to map to a quest tier.
     */
    EVQuestTier RankToQuestTier(EVUnveiledRank Rank) const;

    /**
     * Returns the TMap key for a given quest tier.
     * Centralizes the enum-to-int cast to avoid repeated magic casts throughout.
     *
     * @param Tier  The quest tier.
     */
    int32 TierToKey(EVQuestTier Tier) const;
};
