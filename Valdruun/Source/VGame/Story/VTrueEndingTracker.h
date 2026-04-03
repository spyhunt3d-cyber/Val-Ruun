#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Companions/VCompanionData.h"    // EVApprovalTier
#include "VTrueEndingTracker.generated.h"

// Forward declarations — full headers in .cpp
class UVQuestManager;
class UVApprovalSystem;


/**
 * FOnTrueEndingConditionsChanged
 *
 * Broadcast whenever any of the four True Ending prerequisite conditions
 * changes state. VTrueEndingWidget binds this to refresh its checklist.
 * Fires on tier changes and relevant flag writes — NOT on every approval
 * point increment, so it is safe to bind without throttling.
 *
 * Phase 43 — True Ending Tracker
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTrueEndingConditionsChanged);


/**
 * UVTrueEndingTracker
 *
 * Phase 43 — True Ending Tracker
 *
 * A UGameInstanceSubsystem that monitors the four True Ending prerequisite
 * conditions in real time. This is the single source of truth for whether
 * the player has earned the right to see the True Ending before the
 * Cascade execution begins.
 *
 * THE FOUR CONDITIONS — all must be true for IsTrueEndingUnlocked()
 * ──────────────────────────────────────────────────────────────────────
 *
 * Condition 1 — Kael's Ember obtained
 *   VDecisionFlags::KaelsEmber_Obtained == 1
 *   The Ember is granted when Kael's boss fight ends on:
 *     Path A — protagonist sits silently beside Kael (KaelBossFight_Path 0)
 *     Path C — protagonist says "You said your name was Kaeleth" (KaelBossFight_Path 2)
 *   Both paths grant the Ember. Only Path C additionally sets Condition 4.
 *
 * Condition 2 — Bond companions
 *   At least TrueEndingBondCompanionCount (2) companions at Bond approval tier (86+).
 *   Monitored live via UVApprovalSystem::OnApprovalTierChanged.
 *
 * Condition 3 — Noxvael dossier delivered to coalition
 *   VDecisionFlags::NoxvaelDossier_Delivery == 1 (full 9-kingdom coalition).
 *   Delivery to a single kingdom (values 2 or 3) does NOT satisfy this.
 *
 * Condition 4 — True Ending master switch
 *   VDecisionFlags::TrueEnding_Eligible == 1 AND KaelBossFight_Path == 2 (Path C).
 *   All other conditions can be met but without this Path C flag the
 *   game routes to the standard ending.
 *
 * WHAT THIS DOES NOT TRACK
 * ─────────────────────────
 * "All 8 NPC Cascade teams succeeded" is a Cascade execution runtime result,
 * not a player-driven prerequisite. It is checked by VCascadeManager alongside
 * this tracker's IsTrueEndingUnlocked() call. VCascadeManager::IsTrueEndingEligible()
 * calls: AreAllNPCTeamsSuccessful() AND IsTrueEndingUnlocked().
 *
 * GDD reference: § 22 — True Ending Requirements
 * ARCHITECTURE.md ref: § 8 — VTrueEndingTracker
 * Phase 43 — True Ending Tracker
 */
UCLASS()
class VGAME_API UVTrueEndingTracker : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches subsystem references and binds to real-time condition delegates.
     * Binds:
     *   — UVQuestManager::OnDecisionFlagChanged    (Conditions 1, 3, 4)
     *   — UVApprovalSystem::OnApprovalTierChanged  (Condition 2)
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds delegates to prevent callbacks into a destroyed subsystem
     * during teardown. Always call Super::Deinitialize().
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // MASTER QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true only when ALL four True Ending conditions are currently met.
     *
     * This is the canonical pre-Cascade eligibility check.
     * VCascadeManager::IsTrueEndingEligible() calls this method plus
     * AreAllNPCTeamsSuccessful() to determine the full ending path.
     *
     * Does NOT include the "all NPC Cascade teams succeeded" check — that
     * is a Cascade runtime result owned by VCascadeManager.
     *
     * @return True if all four conditions are met simultaneously.
     */
    UFUNCTION(BlueprintPure, Category = "True Ending")
    bool IsTrueEndingUnlocked() const;


    // ─────────────────────────────────────────────────────────────────────
    // INDIVIDUAL CONDITION QUERIES (consumed by VTrueEndingWidget)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Condition 1: Kael's Ember was obtained.
     * True when VDecisionFlags::KaelsEmber_Obtained == 1.
     *
     * Set by the quest system when DA_Item_KaelsEmber is added to inventory
     * at the end of the Kael boss fight on Path A or Path C.
     *
     * @return True if the Ember has been obtained.
     */
    UFUNCTION(BlueprintPure, Category = "True Ending")
    bool IsKaelsEmberObtained() const;

    /**
     * Condition 2: Number of companions currently at Bond approval tier (86+).
     * The True Ending requires at least TrueEndingBondCompanionCount (2).
     *
     * Iterates all 8 playable companions in VCompanionIDs (VTypes.h).
     * Updates live as approval tier changes fire through OnApprovalTierChanged.
     *
     * @return Count of companions at Bond tier. Range 0–8.
     */
    UFUNCTION(BlueprintPure, Category = "True Ending")
    int32 GetBondCompanionCount() const;

    /**
     * Condition 3: Noxvael dossier delivered to the full 9-kingdom coalition.
     * True when VDecisionFlags::NoxvaelDossier_Delivery == 1.
     *
     * Delivery to Selmyra only (value 2) or another single kingdom (value 3)
     * does NOT satisfy this condition.
     *
     * @return True if the dossier was shared with the coalition.
     */
    UFUNCTION(BlueprintPure, Category = "True Ending")
    bool IsDossierDeliveredToCoalition() const;

    /**
     * Condition 4: True Ending master switch — Path C must have been chosen.
     * True when BOTH:
     *   — VDecisionFlags::KaelBossFight_Path == 2  (Path C: "You said your name was Kaeleth")
     *   — VDecisionFlags::TrueEnding_Eligible == 1  (set by narrative trigger at Path C end)
     *
     * Even if conditions 1–3 are all met, the game routes to the standard
     * ending if this flag is not set. It is the "master switch."
     *
     * @return True if Path C was chosen and the narrative trigger has fired.
     */
    UFUNCTION(BlueprintPure, Category = "True Ending")
    bool IsTrueEndingEligibleFlag() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast whenever any of the four conditions changes state.
     * VTrueEndingWidget binds this to refresh its checklist in real time.
     *
     * Fires only when relevant flags change or the Bond companion count changes
     * (i.e., a companion reaches or falls from Bond tier). It does NOT fire
     * on every approval point increment or unrelated quest flag write.
     */
    UPROPERTY(BlueprintAssignable, Category = "True Ending")
    FOnTrueEndingConditionsChanged OnConditionsChanged;


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when any VQuestManager decision flag is written via SetFlag().
     * Re-broadcasts OnConditionsChanged only if the flag is relevant to one
     * of the four True Ending conditions, to avoid noise from minor quest flags.
     *
     * Relevant flags: KaelsEmber_Obtained, NoxvaelDossier_Delivery,
     *                 TrueEnding_Eligible, KaelBossFight_Path.
     *
     * @param FlagName  The name of the flag that changed.
     * @param NewValue  The new integer value written to the flag.
     */
    UFUNCTION()
    void HandleDecisionFlagChanged(FName FlagName, int32 NewValue);

    /**
     * Called when any companion crosses an approval tier boundary.
     * Re-broadcasts OnConditionsChanged only when the Bond tier is involved
     * (OldTier or NewTier == Bond), because that is the only tier change that
     * affects the Bond companion count (Condition 2).
     *
     * @param CompanionID  The companion whose tier changed.
     * @param OldTier      The tier before the change.
     * @param NewTier      The tier after the change.
     */
    UFUNCTION()
    void HandleApprovalTierChanged(FName CompanionID, EVApprovalTier OldTier, EVApprovalTier NewTier);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached reference to VQuestManager for reading decision flags.
     * Used by IsKaelsEmberObtained(), IsDossierDeliveredToCoalition(),
     * and IsTrueEndingEligibleFlag().
     * TWeakObjectPtr to avoid GC pinning — validity checked before use.
     */
    TWeakObjectPtr<UVQuestManager> CachedQuestManager;

    /**
     * Cached reference to VApprovalSystem for Bond companion count.
     * Used by GetBondCompanionCount().
     * TWeakObjectPtr to avoid GC pinning — validity checked before use.
     */
    TWeakObjectPtr<UVApprovalSystem> CachedApprovalSystem;
};
