#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VCurrencyManager.generated.h"


// Forward declarations — keeps compile times fast.
class UVInventoryComponent;
class UVSaveManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast whenever the Gold balance changes (add or spend).
 * VCurrencyWidget binds this to update the gold display and trigger a pulse.
 *
 * @param NewAmount  The new gold total after the change.
 * @param Delta      How much was added (positive) or spent (negative).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnGoldChanged,
    int32, NewAmount, int32, Delta);

/**
 * Broadcast whenever the Unveiled Marks balance changes.
 * Note: VInventoryComponent::OnGoldChanged does NOT cover Unveiled Marks.
 * This is the only delegate that fires for mark changes.
 *
 * @param NewAmount  The new Unveiled Marks total.
 * @param Delta      Amount added (positive) or spent (negative).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnUnveiledMarksChanged,
    int32, NewAmount, int32, Delta);


// =============================================================================
// CURRENCY MANAGER
// =============================================================================

/**
 * UVCurrencyManager
 *
 * GameInstance subsystem — the single hub for all Gold and Unveiled Marks
 * transactions in Valdruun.
 *
 * WHY THIS EXISTS:
 * ────────────────
 * VInventoryComponent (on the protagonist actor) already stores gold and
 * Unveiled Marks. VCurrencyManager is a subsystem-level façade over it that
 * provides three things VInventoryComponent cannot:
 *
 *   1. Accessibility anywhere — subsystems are always reachable, even before
 *      the protagonist actor exists (e.g. on load, from other subsystems).
 *   2. A centralized delegate for UI — VCurrencyWidget binds ONE place instead
 *      of hunting down the protagonist actor.
 *   3. VSaveManager notification — calls MarkDirty() automatically after every
 *      transaction so the 15-minute auto-save captures currency changes.
 *
 * DESIGN:
 * ───────
 * All reads and writes delegate to VInventoryComponent as the source of truth.
 * VCurrencyManager does NOT hold a separate copy of gold/marks values.
 * Call RegisterInventoryComponent() from VProtagonist::BeginPlay() so the
 * manager can find the inventory. On transition back to the main menu the
 * reference is cleared automatically.
 *
 * CURRENCIES:
 * ───────────
 * Gold (g)           — universal; shops, inns, crafting, quests.
 * Unveiled Marks (UM) — guild-exclusive; Unveiled quest rewards, Black Market.
 * Favor              — per-NPC reputation score managed by VInventoryComponent
 *                      directly (not exposed here — it is not a displayable
 *                      currency bar).
 *
 * GDD reference: § 8.1 — Currency
 */
UCLASS()
class VALDRUUN_API UVCurrencyManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /** Caches VSaveManager reference. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Clears the cached inventory reference so nothing holds a stale pointer
     * after the game ends.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // REGISTRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register the protagonist's inventory component with this manager.
     * Call this from VProtagonist::BeginPlay() once the inventory is ready.
     * All subsequent currency calls route through this component.
     *
     * @param InInventory  The protagonist's UVInventoryComponent.
     */
    UFUNCTION(BlueprintCallable, Category = "Currency")
    void RegisterInventoryComponent(UVInventoryComponent* InInventory);

    /**
     * Clear the inventory reference.
     * Call this from VProtagonist::EndPlay() so the manager doesn't hold a
     * stale pointer to a destroyed actor's component.
     */
    UFUNCTION(BlueprintCallable, Category = "Currency")
    void UnregisterInventoryComponent();


    // ─────────────────────────────────────────────────────────────────────
    // GOLD — ADD / SPEND / QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add gold to the player's wallet.
     * Sources: loot drops, quest rewards, item sales.
     *
     * Broadcasts OnGoldChanged(NewTotal, +Amount).
     * Calls VSaveManager::MarkDirty() so the next auto-save captures the change.
     *
     * @param Amount  Gold to add. Clamped to ≥ 1 (adding zero is a no-op).
     */
    UFUNCTION(BlueprintCallable, Category = "Currency")
    void AddGold(int32 Amount);

    /**
     * Spend gold from the player's wallet.
     * Returns false and logs a warning if the player cannot afford it.
     * Never allows the balance to go negative.
     *
     * Sources that call this: shops, inns, crafting, ransom events.
     *
     * On success:
     *   Broadcasts OnGoldChanged(NewTotal, -Amount).
     *   Calls VSaveManager::MarkDirty().
     *
     * @param Amount  Gold cost. Must be > 0.
     * @return        True if the player could afford it and gold was deducted.
     */
    UFUNCTION(BlueprintCallable, Category = "Currency")
    bool SpendGold(int32 Amount);

    /**
     * Returns true if the player has at least Amount gold.
     * Use this to gate UI affordability checks before calling SpendGold.
     *
     * @param Amount  The gold cost to check against.
     * @return        True if Gold >= Amount.
     */
    UFUNCTION(BlueprintPure, Category = "Currency")
    bool CanAfford(int32 Amount) const;

    /**
     * Returns the player's current gold total.
     * Returns 0 if the inventory component is not yet registered.
     */
    UFUNCTION(BlueprintPure, Category = "Currency")
    int32 GetGold() const;


    // ─────────────────────────────────────────────────────────────────────
    // UNVEILED MARKS — ADD / SPEND / QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add Unveiled Marks to the player's guild wallet.
     * Sources: completed guild commissions (via VGuildPost), loot table drops.
     *
     * Broadcasts OnUnveiledMarksChanged(NewTotal, +Amount).
     * Calls VSaveManager::MarkDirty().
     *
     * @param Amount  Marks to add. Clamped to ≥ 1 (adding zero is a no-op).
     */
    UFUNCTION(BlueprintCallable, Category = "Currency")
    void AddUnveiledMarks(int32 Amount);

    /**
     * Spend Unveiled Marks from the player's guild wallet.
     * Returns false if the player cannot afford the cost.
     * Never allows the balance to go negative.
     *
     * Sources: Black Market purchases via VGuildPost.
     *
     * On success:
     *   Broadcasts OnUnveiledMarksChanged(NewTotal, -Amount).
     *   Calls VSaveManager::MarkDirty().
     *
     * @param Amount  Marks cost. Must be > 0.
     * @return        True if the player could afford it and marks were deducted.
     */
    UFUNCTION(BlueprintCallable, Category = "Currency")
    bool SpendUnveiledMarks(int32 Amount);

    /**
     * Returns the player's current Unveiled Marks total.
     * Returns 0 if the inventory component is not yet registered.
     */
    UFUNCTION(BlueprintPure, Category = "Currency")
    int32 GetUnveiledMarks() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires whenever the Gold balance changes.
     * VCurrencyWidget binds this to refresh the gold display and pulse.
     */
    UPROPERTY(BlueprintAssignable, Category = "Currency")
    FVOnGoldChanged OnGoldChanged;

    /**
     * Fires whenever the Unveiled Marks balance changes.
     * VCurrencyWidget binds this to refresh the marks display and pulse.
     */
    UPROPERTY(BlueprintAssignable, Category = "Currency")
    FVOnUnveiledMarksChanged OnUnveiledMarksChanged;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if CachedInventory is valid and ready to receive transactions.
     * Logs an error with the calling function name if not.
     *
     * @param CallerName  __FUNCTION__ string for the log message.
     */
    bool HasInventory(const TCHAR* CallerName) const;

    /**
     * Notifies VSaveManager that currency state has changed.
     * The 15-minute auto-save timer will include this change in its next write.
     * Called after every successful Add/Spend operation.
     */
    void NotifySaveManager() const;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The protagonist's inventory — authoritative source for gold and marks. */
    TWeakObjectPtr<UVInventoryComponent> CachedInventory;

    /** Cached save manager — set in Initialize, used in NotifySaveManager. */
    TObjectPtr<UVSaveManager> CachedSaveManager;
};
