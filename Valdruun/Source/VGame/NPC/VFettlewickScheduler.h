#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VFettlewickScheduler.generated.h"

// Forward declarations — full headers in .cpp.
class AVTravelingMerchant;
class UVChapterStateMachine;
class UVChapterData;


/**
 * UVFettlewickScheduler
 *
 * A UGameInstanceSubsystem that provides a global query API for Fettlewick
 * the Traveling Merchant's current location and per-chapter inventory state.
 *
 * WHY THIS EXISTS:
 * ─────────────────
 * AVTravelingMerchant handles per-actor logic (shop stock, dialogue, arrival/
 * departure events, chapter-based city movement). That is all it should do.
 *
 * The rest of the game — quest trackers, rumor boards, achievement checks,
 * and tutorial hints — needs to answer "where is Fettlewick?" without holding
 * a live actor reference that could be GC'd or invalid across level boundaries.
 *
 * VFettlewickScheduler bridges this gap by:
 *   1. Listening for AVTravelingMerchant's OnFettlewickArrived / OnFettlewickDeparted events.
 *   2. Maintaining a lightweight, always-valid record of the merchant's current city.
 *   3. Tracking the per-chapter inventory seed so VInventorySubsetID is consistent
 *      for the Fettlewick Inventory subset (Phase 48 TODO now resolved).
 *   4. Exposing BlueprintPure queries usable from any Blueprint without an actor ref.
 *
 * HOW TO USE (Blueprint):
 * ────────────────────────
 * Do NOT query AVTravelingMerchant directly for location. Use:
 *   VFettlewickScheduler::GetCurrentCityID()        → FName city tag
 *   VFettlewickScheduler::IsInCity(FName)           → bool
 *   VFettlewickScheduler::IsFettlewickActive()      → bool (active this chapter)
 *   VFettlewickScheduler::GetInventorySubsetSeed()  → int32 (deterministic shuffle)
 *
 * ACTOR REGISTRATION:
 * ────────────────────
 * AVTravelingMerchant::BeginPlay() calls
 *   VFettlewickScheduler::RegisterMerchant(this)
 * and AVTravelingMerchant::EndPlay() calls
 *   VFettlewickScheduler::UnregisterMerchant()
 * so the scheduler always knows which actor is the authoritative source.
 *
 * If two Fettlewick actors exist in a level simultaneously (editor mistake),
 * the last one to call RegisterMerchant() wins — a Warning is logged.
 *
 * GDD reference: § 7 — The Merchant Road, Fettlewick chapter schedule.
 * Phase 66 — Music Crossfade & Fettlewick Scheduler.
 */
UCLASS()
class VGAME_API UVFettlewickScheduler : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Binds to VChapterStateMachine::OnChapterTransitionBegin so the
     * inventory seed is refreshed at every chapter boundary.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Clears the merchant reference and chapter bindings.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // ACTOR REGISTRATION — called by AVTravelingMerchant
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register the Fettlewick actor for this session.
     * Called from AVTravelingMerchant::BeginPlay().
     * Binds the scheduler to the actor's arrival/departure delegates.
     *
     * @param Merchant  The in-world Fettlewick actor.
     */
    UFUNCTION(BlueprintCallable, Category = "Fettlewick")
    void RegisterMerchant(AVTravelingMerchant* Merchant);

    /**
     * Unregister the Fettlewick actor (level unload or actor destroy).
     * Called from AVTravelingMerchant::EndPlay().
     */
    UFUNCTION(BlueprintCallable, Category = "Fettlewick")
    void UnregisterMerchant();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — read-only state, safe to call from any Blueprint
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the FName of the city Fettlewick is currently visiting.
     * NAME_None if the merchant is between cities or not yet registered.
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    FName GetCurrentCityID() const { return CurrentCityID; }

    /**
     * Returns true if Fettlewick is currently in the given city.
     * Convenience wrapper for GetCurrentCityID() == CityID.
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    bool IsInCity(FName CityID) const { return CurrentCityID == CityID; }

    /**
     * Returns true if the Fettlewick actor is registered and active this chapter.
     * Uses AVTravelingMerchant::IsActiveThisChapter() via the cached actor ref.
     * Returns false if no merchant is registered.
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    bool IsFettlewickActive() const;

    /**
     * Returns the chapter index during which Fettlewick was last seen active.
     * Useful for quest trackers that need to know "which chapter did they
     * first encounter Fettlewick?" (quest flag seeding).
     * Returns -1 if Fettlewick has never been seen this session.
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    int32 GetLastActiveChapter() const { return LastActiveChapterIndex; }

    /**
     * Returns a deterministic integer seed for the per-chapter inventory subset.
     * The seed is derived from ChapterIndex so the same chapter always produces
     * the same 6-item subset — this prevents players from save-scumming for
     * different items by reloading within the same chapter.
     *
     * Blueprint passes this to the inventory shuffle in BP_VFettlewickShop.
     *
     * Subset size is FettlewickInventorySubsetSize (6) from VGameConstants.h.
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    int32 GetInventorySubsetSeed() const { return InventorySubsetSeed; }

    /**
     * Returns true if the player has visited Fettlewick in the current chapter.
     * Set to true the first time the player opens the Fettlewick shop widget
     * this chapter. Blueprint must call NotifyPlayerVisited() to set this flag.
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    bool HasPlayerVisitedThisChapter() const { return bPlayerVisitedThisChapter; }


    // ─────────────────────────────────────────────────────────────────────
    // STATE MUTATIONS — called by Blueprint or by the merchant actor
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by VShopWidget / BP_VFettlewickShop when the player opens the
     * Fettlewick shop for the first time in a chapter.
     * Sets HasPlayerVisitedThisChapter() to true for this chapter.
     */
    UFUNCTION(BlueprintCallable, Category = "Fettlewick")
    void NotifyPlayerVisited();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when Fettlewick arrives in a new city.
     * Blueprint can use this to show a "Fettlewick spotted in <City>" rumor hint.
     *
     * @param CityID  The city Fettlewick just arrived in.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fettlewick")
    void OnFettlewickArrived(FName CityID);

    /**
     * Fired when Fettlewick departs a city.
     * Blueprint can use this to remove the "Fettlewick here" icon from the minimap.
     *
     * @param CityID  The city Fettlewick just left.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fettlewick")
    void OnFettlewickDeparted(FName CityID);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VChapterStateMachine::OnChapterTransitionBegin.
     * Signature matches FOnChapterTransitionBegin (OldChapterIndex, NewChapterData).
     * Reads NewChapterIndex from VChapterStateMachine::GetCurrentChapterIndex(),
     * updates CurrentCityID via merchant->GetCityForChapter(), and fires
     * arrival/departure events.
     */
    UFUNCTION()
    void HandleChapterTransition(int32 OldChapterIndex, UVChapterData* NewChapterData);

    /**
     * Rebuilds InventorySubsetSeed from ChapterIndex.
     * Uses a simple deterministic formula so the same chapter always gives
     * the same seed — no random variation across save/load cycles.
     *
     * @param ChapterIndex  Current chapter (0 = Prologue, 9 = Finale).
     */
    void RefreshInventorySeed(int32 ChapterIndex);


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Weak reference to the in-world Fettlewick actor — can be GC'd between levels. */
    UPROPERTY()
    TWeakObjectPtr<AVTravelingMerchant> CachedMerchant;

    /**
     * City the merchant is currently in.
     * NAME_None when not in any city (between chapters or not yet arrived).
     */
    FName CurrentCityID = NAME_None;

    /**
     * Cached chapter index from the last HandleChapterTransition() call.
     * Used by RegisterMerchant() to sync city state when the actor spawns
     * mid-chapter (after the chapter transition event already fired).
     * Starts at 0 (Prologue) and updates on every chapter boundary.
     */
    int32 CurrentChapterIndex = 0;

    /**
     * Chapter index from which this session's last active record was set.
     * -1 = Fettlewick has never been active this session.
     */
    int32 LastActiveChapterIndex = -1;

    /**
     * Deterministic seed for the per-chapter inventory subset shuffle.
     * Refreshed at every chapter boundary via HandleChapterTransition().
     */
    int32 InventorySubsetSeed = 0;

    /**
     * True if the player has opened the Fettlewick shop at least once this chapter.
     * Cleared on every chapter transition.
     */
    bool bPlayerVisitedThisChapter = false;
};
