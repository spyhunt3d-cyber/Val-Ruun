#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VQuestData.h"
#include "VGuildPost.generated.h"

// Broadcast when the player's Unveiled Rank increases.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnUnveiledRankChanged,
    int32, OldRank, int32, NewRank);

// Broadcast when a commission is accepted from the board.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCommissionAccepted, FName, QuestID);

/**
 * UVGuildPost
 *
 * A UGameInstanceSubsystem that manages the player's relationship with
 * The Unveiled — the underground network that commissions jobs, trades
 * Unveiled Marks, and grants access to the Black Market tier.
 *
 * WHAT THE GUILD POST MANAGES
 * ─────────────────────────────
 * • The player's Unveiled Rank (0 = Outsider → 5 = Black Mark)
 * • Which commissions are currently available on the board
 * • Accepting commissions (delegates to VQuestManager::StartQuest())
 * • Tracking actively accepted commissions
 * • Completing commissions and distributing Unveiled Marks as extra reward
 *
 * UNVEILED RANK vs CITY STANDING
 * ─────────────────────────────────
 * Unveiled Rank is separate from city standing. A player can have high
 * Fraterna standing and still be Outsider rank in the guild — or be
 * Black Mark rank while Suspicious with the city guard.
 *
 * COMMISSION TIERS (GDD § 8.1)
 * ──────────────────────────────
 * Iron       (Rank 0+): beginner jobs, available to all
 * Bronze     (Rank 1+): experienced operatives
 * Silver     (Rank 2+): high-stakes field work
 * Gold       (Rank 3+): significant operations
 * Black Mark (Rank 4+): deniable-asset jobs, Unveiled Mark premium
 *
 * BLACK MARKET ACCESS
 * ────────────────────
 * At Rank 5 (or specific commissions flagged bRequiresBlackMarketAccess),
 * IsBlackMarketAccessible() returns true — VShopWidget uses this to show
 * the hidden stock (rare crafting materials, Resonance Disc fragments, etc.).
 *
 * COMMISSION BOARD
 * ─────────────────
 * The board is repopulated (via SetAvailableCommissions()) when:
 *   • The player first arrives in a city with a Guild Post
 *   • After an inn rest in a city with a Guild Post
 *   • After a chapter transition
 * VGuildPost does not automatically repopulate — the game world calls
 * SetAvailableCommissions() with the correct set for that location and chapter.
 *
 * GDD reference:       § 8.1 — Currency (Unveiled Marks, Guild tiers)
 * ARCHITECTURE.md ref: § 6 — VGuildPost
 */
UCLASS()
class VGAME_API UVGuildPost : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes the guild post with default state (Rank 0, no commissions).
     * VSaveManager populates saved rank and commission data on load.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // UNVEILED RANK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the player's current Unveiled Rank (0–5).
     * Gates which commission tiers are accessible and whether the
     * Black Market stock is visible.
     */
    UFUNCTION(BlueprintPure, Category = "Guild")
    int32 GetUnveiledRank() const;

    /**
     * Increase the player's Unveiled Rank by the given amount.
     * Clamped to UnveiledRankMax (5). Broadcasts OnUnveiledRankChanged.
     * Called by quest completion events when the GDD specifies a rank gain.
     *
     * @param Amount  How many rank levels to gain (usually 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    void IncreaseRank(int32 Amount);

    /**
     * Directly set the Unveiled Rank. Used by VSaveManager on load and
     * by the Origin choice system at character creation (GDD § 2.3).
     * Clamped to [UnveiledRankMin, UnveiledRankMax].
     *
     * @param NewRank  The rank value to set.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    void SetRank(int32 NewRank);

    /**
     * Returns true if the player has Black Market access.
     * Requires Unveiled Rank >= UnveiledRankMax (5).
     * VShopWidget calls this to conditionally show the hidden stock tier.
     */
    UFUNCTION(BlueprintPure, Category = "Guild")
    bool IsBlackMarketAccessible() const;

    /**
     * Returns true if the player's rank is sufficient for the given commission tier.
     * Iron = always accessible | Bronze = Rank 1 | Silver = 2 | Gold = 3 | Black Mark = 4+.
     *
     * @param Tier  The commission tier to check.
     */
    UFUNCTION(BlueprintPure, Category = "Guild")
    bool CanAccessTier(EVQuestTier Tier) const;


    // ─────────────────────────────────────────────────────────────────────
    // COMMISSION BOARD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Replace the current commission board contents.
     * Called by the game world when entering a city or after an inn rest.
     * Any commissions the player already accepted remain active (tracked
     * separately in ActiveCommissionIDs).
     *
     * @param NewCommissions  The DataAssets to display on the board.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    void SetAvailableCommissions(const TArray<UVQuestData*>& NewCommissions);

    /**
     * Returns all commissions currently available on the board that the
     * player's rank permits them to accept. Filters out already-active
     * and already-completed commissions.
     * VGuildPostWidget calls this to render the board list.
     */
    UFUNCTION(BlueprintPure, Category = "Guild")
    TArray<UVQuestData*> GetAccessibleCommissions() const;

    /**
     * Attempt to accept a commission from the board.
     * Fails if:
     *   • The commission is not on the current board
     *   • The player's rank is below MinUnveiledRank
     *   • The quest is already active or completed
     *   • VQuestManager::StartQuest() rejects it (prerequisite flags not met)
     *
     * On success, removes the commission from the board, starts the quest
     * via VQuestManager, and adds its ID to ActiveCommissionIDs.
     * Broadcasts OnCommissionAccepted.
     *
     * @param QuestID  The ID of the commission to accept.
     * @return         True if the commission was accepted successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    bool AcceptCommission(FName QuestID);

    /**
     * Called by VQuestManager's OnQuestCompleted delegate when a quest finishes.
     * If the quest is in ActiveCommissionIDs, it's removed from there and the
     * Unveiled Marks reward is distributed to VInventoryComponent.
     *
     * @param QuestID  The quest that was just completed.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    void NotifyCommissionCompleted(FName QuestID);

    /**
     * Returns true if the given commission is in the player's active list
     * (accepted but not yet completed).
     *
     * @param QuestID  The commission to check.
     */
    UFUNCTION(BlueprintPure, Category = "Guild")
    bool IsCommissionActive(FName QuestID) const;

    /**
     * Returns the IDs of all commissions currently in progress.
     * VSaveManager calls this to serialize ActiveCommissionIDs into the save file.
     */
    UFUNCTION(BlueprintPure, Category = "Guild")
    TArray<FName> GetActiveCommissionIDs() const;


    // ─────────────────────────────────────────────────────────────────────
    // ZONE INTELLIGENCE BRIEFING — Phase 72
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns a formatted tactical briefing FText combining the quest's own
     * description with a zone threat summary from VTacticalAdvisorSystem.
     *
     * Used by the Guild Post commission board detail panel to show the player
     * what hazards await in the target zone before accepting the job.
     *
     * Format (localized newlines, not HTML):
     *   [Quest description line]
     *   ─────────────────────
     *   Zone threat: [Low/Medium/High/Boss]
     *   Dominant element: [element name or "None"]
     *   Party match: [Well Suited / Manageable / Rough Match]
     *
     * If VTacticalAdvisorSystem is unavailable or ZoneID is None, only the
     * quest description is returned (no threat section). Never returns empty text.
     *
     * @param QuestID  The commission to generate a briefing for.
     * @param ZoneID   The target zone for the commission. Passed explicitly
     *                 because UVQuestData has no TargetZoneID field.
     * @return         A formatted briefing FText for display in the commission UI.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    FText GetBriefingForQuest(FName QuestID, FName ZoneID) const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore guild state from a save file.
     * Called by VSaveManager when loading a game.
     *
     * @param SavedRank              The Unveiled Rank at save time.
     * @param SavedActiveCommissions  Commission IDs the player had accepted.
     */
    UFUNCTION(BlueprintCallable, Category = "Guild")
    void RestoreFromSaveData(int32 SavedRank, const TArray<FName>& SavedActiveCommissions);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcast when the player's Unveiled Rank increases. */
    UPROPERTY(BlueprintAssignable, Category = "Guild")
    FOnUnveiledRankChanged OnUnveiledRankChanged;

    /** Broadcast when a commission is accepted from the board. */
    UPROPERTY(BlueprintAssignable, Category = "Guild")
    FOnCommissionAccepted OnCommissionAccepted;


private:

    /**
     * The player's current Unveiled Rank (0 = Outsider, 5 = Black Mark).
     * Determines commission tier access and Black Market visibility.
     */
    UPROPERTY()
    int32 UnveiledRank = 0;

    /**
     * DataAssets currently displayed on the commission board.
     * Replaced entirely by SetAvailableCommissions() on each board refresh.
     */
    UPROPERTY()
    TArray<TObjectPtr<UVQuestData>> AvailableCommissions;

    /**
     * IDs of commissions the player has accepted but not yet completed.
     * TSet for O(1) lookup in IsCommissionActive() and AcceptCommission() guard.
     */
    UPROPERTY()
    TSet<FName> ActiveCommissionIDs;

    /**
     * Find a commission DataAsset on the current board by its QuestID.
     * Returns nullptr if not found.
     *
     * @param QuestID  The commission to find.
     */
    UVQuestData* FindCommissionOnBoard(FName QuestID) const;
};
