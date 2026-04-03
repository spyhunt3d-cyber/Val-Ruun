#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"    // EVStatusEffect, EVBattleRow, EVActionIntentType
#include "AI/VEnemyData.h"    // EVEnemyTier
#include "VTurnPortraitWidget.generated.h"

// Forward declarations
class AVBaseCharacter;
class UVStatusEffectManager;
class UVBurstSystem;
class UTexture2D;


// =============================================================================
// UVTurnPortraitWidget
// =============================================================================

/**
 * UVTurnPortraitWidget
 *
 * One card in the scrolling turn order queue on the right side of the combat HUD.
 * Every combatant (party member or enemy) has one instance created by
 * UVTurnOrderWidget at battle start.
 *
 * DISPLAY PER CARD
 * ─────────────────
 * Party members:
 *   Portrait texture from VCompanionDisplayData ("neutral" key)
 *   Character name label
 *   HP bar (fills left-to-right, pulses danger-red below 20%)
 *   Status effect icons (up to TurnPortraitMaxStatusIcons = 3; shows "+N" if more)
 *   "BURST" badge if BurstBar >= 100
 *   Current-turn accent border when IsCurrentTurn = true
 *
 * Enemies:
 *   Portrait texture from VBossDisplayData::BossPortraitTexture (boss)
 *   or VEnemyData::PortraitTexture (standard enemy)
 *   Enemy name + tier indicator (F through EX)
 *   HP bar
 *   Status effect icons
 *   Gold Archon border when Tier >= S
 *   Intent icon (16×16 overlay, bottom-right) — difficulty-gated (see SetIntentIcon)
 *
 * INTENT ICON GATING (Phase 33 Patch)
 * ──────────────────────────────────────
 * Intent icons are shown only when VTurnOrderWidget has called SetIntentIcon()
 * with a non-Unknown intent AND the current difficulty allows it:
 *   Woven Path — always shown for all enemies
 *   The Unveiled — only when: Hunter's Mark active on this enemy, Foresight/Oracle Staff
 *                  used this combat, Resonance Scan used this combat, or prior Bestiary entry
 *   The Nullborn — never shown (except PhaseTransition, a fairness carve-out)
 *
 * PhaseTransition always shows on all difficulties 2 turns before threshold —
 * players need this information to prepare for the boss mechanic.
 *
 * GDD reference: § 3.1 — ATB+ System, § 3.3 — Turn Queue HUD
 * Art direction: § 4 — HUD UI Colors
 * Phase 33 — Combat Turn Order Widget
 */
UCLASS(Abstract)
class VALDRUUN_API UVTurnPortraitWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes this portrait card for a specific combatant.
     * Called once by VTurnOrderWidget when the widget is created at battle start.
     *
     * Reads name, portrait, HP, status effects, burst bar, tier, and Archon status
     * from the character and caches pointers for per-tick refresh calls.
     *
     * @param Character  The combatant this card represents. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Portrait")
    void InitializeForCharacter(AVBaseCharacter* Character);

    /**
     * Returns the character this portrait currently represents.
     * VTurnOrderWidget uses this to match queue entries to widget instances.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    AVBaseCharacter* GetOwningCharacter() const { return CachedCharacter.Get(); }


    // ─────────────────────────────────────────────────────────────────────
    // LIVE DATA REFRESH
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Refreshes all data that changes during combat:
     *   HP bar fill, status effect icons, and the Burst badge.
     *
     * Called by VTurnOrderWidget every time OnTurnBegun or OnTurnEnded fires —
     * not every frame — to keep the queue accurate without ticking every card.
     *
     * Fires OnPortraitDataReady so Blueprint updates text blocks, bar fills, and icons.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Portrait")
    void RefreshLiveData();

    /**
     * Marks this portrait as the "current turn" slot (highlighted border).
     * Called by VTurnOrderWidget when OnTurnBegun fires for this character.
     * Fires OnCurrentTurnChanged so Blueprint plays the selection animation.
     *
     * @param bCurrent  True when this character's turn begins; false on turn end.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Portrait")
    void SetCurrentTurn(bool bCurrent);

    /**
     * Returns true if this portrait is currently the active turn slot.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    bool IsCurrentTurn() const { return bIsCurrentTurn; }


    // ─────────────────────────────────────────────────────────────────────
    // INTENT ICON (Phase 33 Patch — Enemy Telegraph)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sets or clears the enemy intent icon overlay for this portrait.
     *
     * Intent icons appear as a 16×16 overlay on the bottom-right of the portrait.
     * Passing EVActionIntentType::Unknown clears the icon (bShowIntent = false).
     *
     * Availability is enforced by VTurnOrderWidget before calling this function:
     *   — Party member portraits: this function is never called (they never show intent).
     *   — PhaseTransition intent: always shown on all difficulties.
     *   — Other intents on Woven Path: always shown.
     *   — Other intents on The Unveiled: only if the player has earned the information.
     *   — Any intent on The Nullborn: blocked (VTurnOrderWidget passes Unknown).
     *
     * Fires OnIntentIconChanged so Blueprint updates the overlay texture and pulse animation.
     *
     * @param IntentType  What the enemy intends to do next turn.
     */
    UFUNCTION(BlueprintCallable, Category = "Turn Portrait")
    void SetIntentIcon(EVActionIntentType IntentType);

    /**
     * Returns the current intent type for this portrait.
     * EVActionIntentType::Unknown means no icon is displayed.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    EVActionIntentType GetIntentType() const { return CurrentIntentType; }

    /**
     * Returns true if the intent icon should be displayed.
     * Blueprint binds this to the overlay widget's visibility.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    bool ShouldShowIntent() const { return bShowIntent; }

    /**
     * Returns a short plain-text tooltip for the current intent type.
     * Blueprint binds this to the tooltip on the intent icon overlay.
     * Returns empty text when bShowIntent is false.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    FText GetIntentTooltipText() const;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — READ BY BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the display name for this character's portrait label. */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    FText GetDisplayName() const { return CachedDisplayName; }

    /** Returns the portrait texture (may be null for shadow protagonist). */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    UTexture2D* GetPortraitTexture() const { return CachedPortrait; }

    /**
     * Returns HP as a normalized 0–1 fraction.
     * Blueprint binds this to a UProgressBar's Percent each refresh.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    float GetHPPercent() const;

    /**
     * Returns true if HP is below the danger threshold (20% of MaxHP).
     * Blueprint pulses the HP bar red when this is true.
     * Danger threshold: art direction § 4, color #C83A1A.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    bool IsHPDanger() const;

    /**
     * Returns the list of active status effects to display as icons.
     * Capped at TurnPortraitMaxStatusIcons (3) entries.
     * Blueprint creates one icon widget per entry.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    TArray<EVStatusEffect> GetVisibleStatusEffects() const;

    /**
     * Returns how many status effects are active beyond the visible maximum.
     * Blueprint shows a "+N" indicator when this is greater than zero.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    int32 GetOverflowStatusCount() const;

    /**
     * Returns true if the Burst Bar is at 100 and Burst Phase is available.
     * Blueprint shows the "BURST" badge text when true.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    bool IsBurstReady() const;

    /**
     * Returns true if this portrait belongs to an enemy (not a party member).
     * Blueprint uses this to show tier indicators and the Archon border.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    bool IsEnemyPortrait() const { return bIsEnemy; }

    /**
     * Returns the tier label string for enemy portraits (e.g. "S", "EX").
     * Returns an empty string for party members.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    FText GetTierLabel() const { return CachedTierLabel; }

    /**
     * Returns true if this enemy is Tier S or higher (Archon, Null Archon, Seraphveil).
     * Blueprint draws a gold border instead of the standard border for these tiers.
     */
    UFUNCTION(BlueprintPure, Category = "Turn Portrait")
    bool IsArchonTier() const { return bIsArchonTier; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by InitializeForCharacter() and RefreshLiveData().
     * Blueprint updates: portrait image, name label, HP bar fill, status icons,
     * burst badge, tier label, and Archon border visibility.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Portrait")
    void OnPortraitDataReady();

    /**
     * Fired by SetCurrentTurn().
     * Blueprint plays the highlight-in or highlight-out animation on the accent border.
     *
     * @param bNowCurrent  True if this slot just became the active turn; false if leaving.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Portrait")
    void OnCurrentTurnChanged(bool bNowCurrent);

    /**
     * Fired by SetIntentIcon() when the intent type changes.
     * Blueprint updates the overlay texture and starts/stops the pulse animation.
     *
     * @param bVisible     True if the icon should now be shown.
     * @param IntentType   The new intent type (ignored when bVisible is false).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Turn Portrait")
    void OnIntentIconChanged(bool bVisible, EVActionIntentType IntentType);


private:

    /** The character this card represents. Weak pointer — character can die mid-combat. */
    TWeakObjectPtr<AVBaseCharacter> CachedCharacter;

    /** Cached display name — set in InitializeForCharacter, unchanged until battle ends. */
    FText CachedDisplayName;

    /** Cached portrait texture — set in InitializeForCharacter. Null for shadow protagonist. */
    TObjectPtr<UTexture2D> CachedPortrait = nullptr;

    /** Cached tier label string for enemy portraits (e.g. FText "S"). Empty for party members. */
    FText CachedTierLabel;

    /** True when this portrait belongs to an enemy rather than a party member. */
    bool bIsEnemy = false;

    /** True when the enemy is Archon tier or higher (gold border treatment). */
    bool bIsArchonTier = false;

    /** True while this slot is the active turn in the queue. */
    bool bIsCurrentTurn = false;

    /** The intent type currently displayed (Unknown = not shown). */
    EVActionIntentType CurrentIntentType = EVActionIntentType::Unknown;

    /** True when bShowIntent should make the overlay visible. */
    bool bShowIntent = false;

    /**
     * Returns the plain-text description for a given intent type.
     * Used by GetIntentTooltipText() to populate the hover tooltip.
     */
    static FText GetIntentDescription(EVActionIntentType IntentType);

    /**
     * Converts EVEnemyTier to the short letter badge text (e.g. "S", "EX").
     * Used by InitializeForCharacter() to cache CachedTierLabel.
     */
    static FText GetTierDisplayLabel(EVEnemyTier Tier);
};
