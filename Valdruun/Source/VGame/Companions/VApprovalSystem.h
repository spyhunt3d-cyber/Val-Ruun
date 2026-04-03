#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VCompanionData.h"
#include "VApprovalSystem.generated.h"

// Broadcast when a companion's approval crosses a tier boundary.
// Used by dialogue systems and campfire triggers — NOT by the UI.
// The player never sees tier names or approval numbers.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnApprovalTierChanged,
    FName, CompanionID,
    EVApprovalTier, OldTier,
    EVApprovalTier, NewTier);

/**
 * UVApprovalSystem
 *
 * A UGameInstanceSubsystem that tracks each companion's invisible approval score.
 *
 * WHAT "INVISIBLE" MEANS
 * ───────────────────────
 * The player NEVER sees approval values or tier names in any game UI.
 * The only signals are behavioral:
 *   — Companions initiate different dialogue at different tiers
 *   — Personal quests become available at Trusted (61+)
 *   — Campfire scenes are gated by tier in VCampfireSystem
 *   — Bond items become craftable at Bond (86+)
 *   — Companions vote differently in story choices at different tiers
 *
 * FOUR TIERS (GDD § 12)
 * ──────────────────────
 * Guarded  (0–30):  Companion is cautious; holds back personal information.
 * Open    (31–60):  Companion is willing to talk; minor story reveals.
 * Trusted (61–85):  Companion shares secrets; personal quest activates.
 * Bond    (86–100): Full loyalty; Bond item unlocked; "Family" achievement eligible.
 *
 * Thresholds are from VGameConstants.h — never hardcoded here.
 *
 * DELTA vs ABSOLUTE
 * ──────────────────
 * Use ModifyApproval() for gameplay events (dialogue choices, quest outcomes).
 * Use SetApproval() only for save/load restoration — never during gameplay.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager serializes the TMap<FName, int32> ApprovalValues.
 *
 * GDD reference:       § 12 — "Approval system: invisible, behavioral indicators"
 * ARCHITECTURE.md ref: § 7 — VApprovalSystem
 */
UCLASS()
class VALDRUUN_API UVApprovalSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All companions start at Guarded (0). VSaveManager restores saved values on load.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // MODIFY APPROVAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Change a companion's approval by a signed delta.
     * Positive = gained approval. Negative = lost approval.
     * Clamped to [0, ApprovalMax (100)].
     * Only broadcasts OnApprovalTierChanged when the TIER changes —
     * not on every point increment, to avoid spamming behavioral checks.
     *
     * Dialogue scripts call this with deltas like +5, +10, -8.
     * The exact amounts are authored in the dialogue system, not here.
     *
     * @param CompanionID  Which companion's approval to change.
     * @param Delta        Signed change amount (positive or negative).
     */
    UFUNCTION(BlueprintCallable, Category = "Approval")
    void ModifyApproval(FName CompanionID, int32 Delta);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY APPROVAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the raw approval value (0–100) for a companion.
     * NOT for display — only for internal logic (e.g. sorting, thresholds).
     *
     * @param CompanionID  The companion to query.
     */
    UFUNCTION(BlueprintPure, Category = "Approval")
    int32 GetApproval(FName CompanionID) const;

    /**
     * Returns the current approval tier for a companion.
     * Use this to gate dialogue, campfire scenes, and personal quests.
     *
     * @param CompanionID  The companion to check.
     */
    UFUNCTION(BlueprintPure, Category = "Approval")
    EVApprovalTier GetApprovalTier(FName CompanionID) const;

    /**
     * Returns true if the companion's approval meets or exceeds the given tier.
     * This is the preferred way to check approval gates in quest and dialogue scripts.
     *
     * Examples:
     *   IsAtLeastTier("Keth", EVApprovalTier::Trusted)  → personal quest available?
     *   IsAtLeastTier("Seriva", EVApprovalTier::Bond)   → Bond item craftable?
     *
     * @param CompanionID  The companion to check.
     * @param Tier         The minimum required tier.
     */
    UFUNCTION(BlueprintPure, Category = "Approval")
    bool IsAtLeastTier(FName CompanionID, EVApprovalTier Tier) const;

    /**
     * Returns all companion approval values.
     * Used by VSaveManager to serialize state.
     */
    UFUNCTION(BlueprintPure, Category = "Approval")
    TMap<FName, int32> GetAllApprovalValues() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore all approval values from a save file.
     * Called by VSaveManager on load. All values are clamped on restore.
     *
     * NOTE: This calls SetApproval() internally which does NOT broadcast
     * OnApprovalTierChanged. This is intentional — on load, the game should
     * not trigger behavioral events as if relationships just changed.
     *
     * @param SavedApproval  TMap of CompanionID -> approval value (0–100).
     */
    UFUNCTION(BlueprintCallable, Category = "Approval")
    void RestoreFromSaveData(const TMap<FName, int32>& SavedApproval);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a companion's approval crosses a tier boundary.
     *
     * Listeners:
     *   — VCampfireSystem: checks if new scenes are now unlocked
     *   — Dialogue system: companion may speak differently now
     *   — VQuestManager:  checks if personal quest should activate
     *
     * This is NOT connected to any UI — it is a pure gameplay event.
     */
    UPROPERTY(BlueprintAssignable, Category = "Approval")
    FOnApprovalTierChanged OnApprovalTierChanged;


private:

    /**
     * Raw approval scores per companion (0–100).
     * Key = CompanionID (FName from VCompanionIDs namespace).
     * Value = approval score. All start at 0 (Guarded).
     */
    UPROPERTY()
    TMap<FName, int32> ApprovalValues;

    /**
     * Converts a raw approval value (0–100) to its EVApprovalTier.
     * Uses constants from VGameConstants.h — no magic numbers.
     *
     * @param Value  Raw approval value.
     */
    EVApprovalTier ValueToTier(int32 Value) const;

    /**
     * Directly set a companion's approval value without broadcasting the
     * tier-change delegate. Used only by RestoreFromSaveData().
     * All gameplay changes must go through ModifyApproval().
     *
     * @param CompanionID  The companion to set.
     * @param Value        The approval value (clamped to [0, ApprovalMax]).
     */
    void SetApproval(FName CompanionID, int32 Value);
};
