#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"                  // EVActionIntentType, EVDifficulty
#include "VTurnPortraitWidget.h"
#include "VTurnOrderWidget.generated.h"

// Forward declarations
class AVBaseCharacter;
class UVCombatComponent;
class UVDifficultySubsystem;


// =============================================================================
// UVTurnOrderWidget
// =============================================================================

/**
 * UVTurnOrderWidget
 *
 * The scrolling turn order queue displayed on the right side of the combat HUD.
 * Shows a vertical list of portrait cards (UVTurnPortraitWidget) ordered by
 * upcoming turn sequence. Cards are created at battle start and updated in real
 * time as turn order changes.
 *
 * LAYOUT
 * ───────
 * Minimum TurnQueueMinVisible (6) cards visible at once.
 * If more combatants are in the queue, the list is scrollable.
 * The card at the top of the list is the CURRENT TURN character (highlighted).
 *
 * WHEN THE QUEUE UPDATES
 * ───────────────────────
 *   1. Turn begins     — top card highlighted; portrait slides to top position.
 *   2. Turn ends       — card animates off top; next card slides up.
 *   3. Character dies  — their card fades and is removed; queue compresses.
 *   4. Speed modified  — TurnQueue on VCombatComponent is re-sorted; call
 *                        RefreshQueueOrder() to rebuild the widget order.
 *   5. New enemy spawns — card inserted at the correct SPD position.
 *
 * INTENT ICONS (Phase 33 Patch — Enemy Telegraph)
 * ─────────────────────────────────────────────────
 * After every queue refresh, VTurnOrderWidget reads intent data from
 * VTacticalAdvisorSystem (Phase 35 — not yet implemented; stubbed here)
 * and calls SetIntentIcon() on each enemy portrait with the gated result.
 *
 * Difficulty gating is enforced here, not in VTurnPortraitWidget:
 *   Woven Path  — all intents shown for all enemies.
 *   The Unveiled — intent shown only if the player has earned it for that enemy.
 *   The Nullborn — all intents set to Unknown (hidden) except PhaseTransition.
 *
 * PhaseTransition is shown on all difficulties 2 turns before threshold.
 *
 * GDD reference: § 3.1 — ATB+ System, § 3.3 — Turn Queue HUD
 * Phase 33 — Combat Turn Order Widget
 */
UCLASS(Abstract)
class VALDRUUN_API UVTurnOrderWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // BATTLE SETUP / TEARDOWN
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes the turn order widget for a new combat encounter.
     *
     * Creates one UVTurnPortraitWidget per combatant in the sorted queue,
     * binds OnTurnBegun and OnTurnEnded delegates for every character's
     * VCombatComponent, and fires OnQueueBuilt so Blueprint adds the cards
     * to the scroll panel.
     *
     * Call this after the battle manager has sorted the turn queue and called
     * VCombatComponent::SetTurnQueue() on all combatants.
     *
     * @param SortedCombatants  All combatants in turn order (highest SPD first).
     *                          Must include protagonist, active companions, and all enemies.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Order")
    void InitializeForBattle(const TArray<AVBaseCharacter*>& SortedCombatants);

    /**
     * Clears all portrait cards and unbinds all combat delegates.
     * Call this when the battle ends (victory, defeat, or escape).
     * Fires OnQueueCleared so Blueprint removes the scroll panel children.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Order")
    void ClearBattle();


    // ─────────────────────────────────────────────────────────────────────
    // REAL-TIME QUEUE UPDATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Removes the portrait for a character who has died.
     * The card is faded and collapsed by Blueprint via OnPortraitRemoved.
     * Safe to call if the character was already removed (no-op).
     *
     * @param DeadCharacter  The character that just died.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Order")
    void NotifyCharacterDied(AVBaseCharacter* DeadCharacter);

    /**
     * Inserts a new portrait for an enemy that spawned mid-battle.
     * The card slides in at its SPD-sorted position.
     * Fires OnPortraitInserted so Blueprint animates the insertion.
     *
     * @param NewEnemy      The newly spawned enemy.
     * @param InsertIndex   Position in the visible queue to insert at.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Order")
    void NotifyEnemySpawned(AVBaseCharacter* NewEnemy, int32 InsertIndex);

    /**
     * Rebuilds the visual order of all portrait cards to match the current
     * VCombatComponent::TurnQueue ordering after a Slow, delay, or speed change.
     *
     * Does NOT create or destroy cards — only reorders existing ones.
     * Fires OnQueueReordered so Blueprint re-parents cards in the scroll box.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Order")
    void RefreshQueueOrder();

    /**
     * Refreshes live data (HP, status, burst) on all visible portrait cards.
     * Called automatically when OnTurnBegun or OnTurnEnded fires.
     * Blueprint can also call this manually if a status effect resolves mid-turn.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Order")
    void RefreshAllPortraits();


    // ─────────────────────────────────────────────────────────────────────
    // INTENT ICON REFRESH (Phase 33 Patch)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Re-evaluates and applies intent icons to all enemy portraits in the queue.
     *
     * Called automatically at the start of each turn (OnTurnBegun fires).
     * Can also be called by Blueprint when Hunter's Mark or Foresight is applied.
     *
     * Internally checks difficulty, then for each enemy portrait:
     *   — Reads intent from VTacticalAdvisorSystem (Phase 35 stub: always Unknown).
     *   — Applies difficulty gate: Woven Path = show all, Unveiled = gated,
     *     Nullborn = hide all except PhaseTransition.
     *   — Calls portrait->SetIntentIcon(ResultType).
     *
     * Party member portraits are always skipped — players know their own plans.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Order")
    void RefreshIntentIcons();

    /**
     * Called by Blueprint or skill systems when the player earns combat
     * intelligence for a specific enemy (Hunter's Mark applied, Foresight used,
     * Resonance Scan resolved, Bestiary entry unlocked).
     *
     * Sets bIntelligenceEarned[CharacterID] = true so the next RefreshIntentIcons()
     * call will show the intent for that enemy on The Unveiled difficulty.
     *
     * @param EnemyCharacter  The enemy for whom intelligence was earned.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Order")
    void NotifyIntelligenceEarned(AVBaseCharacter* EnemyCharacter);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the portrait widget for a given character, or nullptr if not found.
     * Blueprint uses this to manually trigger a specific portrait's animations.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Order")
    UVTurnPortraitWidget* GetPortraitForCharacter(AVBaseCharacter* Character) const;

    /**
     * Returns the number of visible portrait cards in the current queue.
     * Blueprint uses this to decide whether to show a "scroll" indicator.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Order")
    int32 GetVisiblePortraitCount() const { return OrderedPortraits.Num(); }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT WIDGET CLASS REFERENCE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The widget class to create for each portrait card.
     * Must be a subclass of UVTurnPortraitWidget.
     * Assign BP_VTurnPortraitWidget in the BP_VTurnOrderWidget class defaults.
     */
    UPROPERTY(EditDefaultsOnly, Category = "Turn Order")
    TSubclassOf<UVTurnPortraitWidget> TurnPortraitWidgetClass;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by InitializeForBattle() after all portrait widgets are created.
     * Blueprint adds each portrait widget (in OrderedPortraits order) to a
     * vertical scroll box, then calls RefreshIntentIcons().
     *
     * @param Portraits  The ordered portrait widgets, index 0 = current turn.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Order")
    void OnQueueBuilt(const TArray<UVTurnPortraitWidget*>& Portraits);

    /**
     * Fired by ClearBattle(). Blueprint removes all children from the scroll box.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Order")
    void OnQueueCleared();

    /**
     * Fired when a turn begins — this is the main per-turn animation trigger.
     *
     * Blueprint:
     *   1. Plays the top card slide-off animation.
     *   2. Slides all remaining cards up one position.
     *   3. Slides the new bottom entry in.
     *   4. Highlights the new top card as current turn.
     *
     * @param ActivePortrait  The portrait for the character whose turn just began.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Order")
    void OnTurnAdvanced(UVTurnPortraitWidget* ActivePortrait);

    /**
     * Fired by NotifyCharacterDied(). Blueprint fades and collapses the card.
     *
     * @param RemovedPortrait  The portrait widget for the character that died.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Order")
    void OnPortraitRemoved(UVTurnPortraitWidget* RemovedPortrait);

    /**
     * Fired by NotifyEnemySpawned(). Blueprint slides the new card in at InsertIndex.
     *
     * @param NewPortrait    The newly created portrait widget.
     * @param InsertIndex    Where in the scroll box to insert it.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Order")
    void OnPortraitInserted(UVTurnPortraitWidget* NewPortrait, int32 InsertIndex);

    /**
     * Fired by RefreshQueueOrder(). Blueprint re-parents all portrait widgets
     * in the new order. Provides the full current ordering.
     *
     * @param ReorderedPortraits  All portraits in their new display order.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Order")
    void OnQueueReordered(const TArray<UVTurnPortraitWidget*>& ReorderedPortraits);


protected:

    /** NativeConstruct — caches the difficulty subsystem for intent gating. */
    virtual void NativeConstruct() override;

    /** NativeDestruct — unbinds all combat delegates to prevent stale callbacks. */
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to every combatant's VCombatComponent::OnTurnBegun at battle start.
     * Highlights the correct portrait, fires OnTurnAdvanced, and calls
     * RefreshAllPortraits() + RefreshIntentIcons().
     */
    UFUNCTION()
    void HandleTurnBegun(AVBaseCharacter* Character);

    /**
     * Bound to every combatant's VCombatComponent::OnTurnEnded at battle start.
     * Clears the current-turn highlight from the finished character's portrait.
     */
    UFUNCTION()
    void HandleTurnEnded(AVBaseCharacter* Character);


    // ─────────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Creates a UVTurnPortraitWidget for the given character via CreateWidget<>.
     * Calls InitializeForCharacter() on it and returns the pointer.
     * Returns nullptr if TurnPortraitWidgetClass is unset or CreateWidget fails.
     */
    UVTurnPortraitWidget* CreatePortraitFor(AVBaseCharacter* Character);

    /**
     * Reads the current difficulty from VDifficultySubsystem.
     * Used by RefreshIntentIcons() to determine gating rules.
     * Fails open to The Unveiled (Normal) if the subsystem is absent.
     */
    EVDifficulty GetCurrentDifficulty() const;

    /**
     * Returns true if an intent icon should be shown for a given enemy
     * on the current difficulty, given what intelligence the player has earned.
     *
     * PhaseTransition always returns true.
     * All others: Woven Path = true, Unveiled = bIntelligenceEarned lookup,
     * Nullborn = false.
     *
     * @param Enemy        The enemy whose intent is being evaluated.
     * @param IntentType   The intent being evaluated.
     */
    bool ShouldShowIntentForEnemy(
        AVBaseCharacter* Enemy, EVActionIntentType IntentType) const;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All portrait widgets in current display order.
     * Index 0 = the portrait at the top of the queue (current or next turn).
     * Entries are never nullptr while the battle is active.
     */
    UPROPERTY()
    TArray<TObjectPtr<UVTurnPortraitWidget>> OrderedPortraits;

    /**
     * Map from character pointer to their portrait widget for O(1) lookup.
     * TWeakObjectPtr key handles character death gracefully.
     */
    TMap<TWeakObjectPtr<AVBaseCharacter>, TObjectPtr<UVTurnPortraitWidget>> PortraitMap;

    /**
     * Tracks which enemies the player has earned combat intelligence for this battle.
     * Used by RefreshIntentIcons() when difficulty is The Unveiled.
     * Key = character raw pointer (not weak — alive during the lookup).
     * Cleared when ClearBattle() is called.
     */
    TSet<TWeakObjectPtr<AVBaseCharacter>> EnemiesWithEarnedIntelligence;

    /** Cached difficulty subsystem — set in NativeConstruct, may be null in edge cases. */
    TWeakObjectPtr<UVDifficultySubsystem> CachedDifficultySubsystem;

    /** True while a battle is active (between InitializeForBattle and ClearBattle). */
    bool bBattleActive = false;
};
