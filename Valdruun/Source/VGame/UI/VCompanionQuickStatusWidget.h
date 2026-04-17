#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"             // EVStatusEffect
#include "VGameConstants.h"     // CompanionQuickStatusWidgetZOrder
#include "VCompanionQuickStatusWidget.generated.h"

// Forward declarations — full includes in .cpp
class UVCompanionManager;
class UVGameEventDispatcher;

// ─────────────────────────────────────────────────────────────────────────────
// DATA STRUCT
// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVCompanionStatusEntry
 *
 * Snapshot of one active companion's health, MP, and status for display in
 * the pause menu's quick status row. Built live by RefreshStatus().
 *
 * Blueprint renders HP and MP as fill bars, and displays up to 2 status
 * effect icons. A grey cross overlay indicates the downed state.
 */
USTRUCT(BlueprintType)
struct FVCompanionStatusEntry
{
    GENERATED_BODY()

    /** The companion's unique ID — used if the player taps the portrait. */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Status")
    FName CompanionID;

    /** Localized name displayed under the portrait. */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Status")
    FText DisplayName;

    /** Current level shown next to the portrait. */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Status")
    int32 Level = 0;

    /** Current HP as a fraction of MaxHP in [0, 1]. Blueprint drives the HP bar. */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Status")
    float HPPercent = 1.f;

    /** Current MP as a fraction of MaxMP in [0, 1]. Blueprint drives the MP bar. */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Status")
    float MPPercent = 1.f;

    /**
     * True if the companion has been downed (HP == 0 in the downed sense).
     * Blueprint shows a grey X overlay on the portrait when true.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Status")
    bool bIsDowned = false;

    /**
     * Up to 2 active status effects shown as small icon overlays.
     * More than 2 effects are silently truncated — Blueprint reads exactly what is here.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Companion Status")
    TArray<EVStatusEffect> ActiveStatusEffects;
};

// ─────────────────────────────────────────────────────────────────────────────
// WIDGET
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVCompanionQuickStatusWidget
 *
 * A compact, always-visible party status bar shown while the pause menu is open.
 * Displays up to 3 companion portraits with HP/MP bars and status effect icons.
 *
 * REFRESH TRIGGERS
 * ─────────────────
 * RefreshStatus() is called:
 *   1. When the pause menu opens (Blueprint calls RefreshStatus() from OnMenuOpened).
 *   2. After any combat ends (bound to VGameEventDispatcher::OnCombatEnded).
 *   3. After any level-up (bound to VGameEventDispatcher::OnLevelUp).
 *
 * INTERACTION
 * ────────────
 * Tapping a companion portrait fires OnPortraitTapped(CompanionID).
 * Blueprint routes that to VCharacterPageWidget for the full character view.
 *
 * Widget Z-order: CompanionQuickStatusWidgetZOrder (33).
 * Phase 84 — Inventory & Shop Completion
 * GDD reference: § 3 — Companion System
 */
UCLASS(Abstract)
class VGAME_API UVCompanionQuickStatusWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Rebuild all companion status entries from the live party data.
     * Queries VCompanionManager for the active party (up to 3 companions),
     * then reads HP/MP/status from each companion's base stats.
     * Fires OnStatusReady with an array of 0–3 entries.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion Status")
    void RefreshStatus();

    /**
     * Called by Blueprint when the player taps or clicks a companion portrait.
     * Fires OnPortraitTapped so the pause menu can open VCharacterPageWidget.
     *
     * @param CompanionID  The ID of the companion whose portrait was tapped.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion Status")
    void NotifyPortraitTapped(FName CompanionID);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by RefreshStatus() after all entries are built.
     * Blueprint updates portrait bars, status icons, and downed overlays.
     *
     * @param Entries  0–3 companion status snapshots (one per active party slot).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion Status")
    void OnStatusReady(const TArray<FVCompanionStatusEntry>& Entries);

    /**
     * Fired by NotifyPortraitTapped().
     * Blueprint opens VCharacterPageWidget for the given companion.
     *
     * @param CompanionID  The companion whose detail page should open.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion Status")
    void OnPortraitTapped(FName CompanionID);


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VGameEventDispatcher::OnCombatEnded in NativeConstruct.
     * Refreshes companion HP/MP after combat resolves.
     * Signature matches FVOnCombatEnded: (bool bVictory, int32 GoldEarned, int32 XPEarned).
     */
    UFUNCTION()
    void HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned);

    /**
     * Bound to VGameEventDispatcher::OnLevelUp in NativeConstruct.
     * Refreshes companion display after a level-up changes MaxHP/MaxMP.
     *
     * @param CharacterID  The character who levelled up (may be protagonist or companion).
     * @param NewLevel     The new level.
     */
    UFUNCTION()
    void HandleLevelUp(FName CharacterID, int32 NewLevel);

    // ─────────────────────────────────────────────────────────────────────
    // CACHED REFS
    // ─────────────────────────────────────────────────────────────────────

    /** Companion manager — source of the active party list. */
    UPROPERTY()
    TObjectPtr<UVCompanionManager> CachedCompanionMgr;

    /** Event dispatcher — source of OnCombatEnded and OnLevelUp signals. */
    UPROPERTY()
    TObjectPtr<UVGameEventDispatcher> CachedEventDispatcher;
};
