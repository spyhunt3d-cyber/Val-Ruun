#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTrueEndingWidget.generated.h"

// Forward declarations
class UVTrueEndingTracker;


/**
 * UVTrueEndingWidget
 *
 * Phase 43 — True Ending Tracker
 *
 * An optional checklist widget accessible from the pause menu. Shows the
 * player's progress toward the four True Ending conditions using deliberately
 * vague language — designed to invite curiosity without spoiling specifics.
 *
 * DISPLAY FORMAT (four rows, each complete/incomplete)
 * ──────────────────────────────────────────────────────
 *   "A soldier's name remembered"   — Condition 1: Kael's Ember obtained
 *   "Bonds forged across the journey" — Condition 2: 2+ Bond companions
 *   "Truth shared without walls"    — Condition 3: Dossier to coalition
 *   "The path made clear"           — Condition 4: Path C / True Ending Eligible
 *
 * Each row shows complete (checkmark) or incomplete (empty) with no numbers,
 * no names, and no explicit hints about what action is needed.
 * The game NEVER tells the player these conditions exist. The widget is a
 * reward for the player who notices it exists, not a progression tracker.
 *
 * REAL-TIME UPDATES
 * ──────────────────
 * Binds to UVTrueEndingTracker::OnConditionsChanged on NativeConstruct.
 * RefreshChecklist() rebuilds the display whenever a condition changes.
 * Unbinds on NativeDestruct to prevent stale callbacks.
 *
 * BLUEPRINT REQUIREMENTS
 * ───────────────────────
 * Create WBP_TrueEndingWidget as a child of this class.
 * Implement the four UpdateRow* functions via Blueprint (or C++) to
 * toggle the visual state of each row's icon/text. These functions are
 * BlueprintImplementableEvent so the art team controls the visual design.
 *
 * GDD reference: § 22 — True Ending Requirements
 * Phase 43 — True Ending Tracker
 */
UCLASS(Abstract)
class VALDRUUN_API UVTrueEndingWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UUSERWIDGET LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches the VTrueEndingTracker subsystem reference and binds
     * OnConditionsChanged so the checklist updates live while the widget is open.
     * Calls RefreshChecklist() immediately to display current state.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds from OnConditionsChanged to prevent callbacks into a
     * destroyed widget after it leaves the viewport.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // CHECKLIST REFRESH (C++ → Blueprint boundary)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Reads current condition state from VTrueEndingTracker and calls
     * the four UpdateRow functions to sync the visual display.
     * Called on construct and whenever OnConditionsChanged fires.
     */
    void RefreshChecklist();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT-IMPLEMENTABLE ROW UPDATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Update the visual state of row 1: "A soldier's name remembered."
     * Maps to Condition 1 — Kael's Ember obtained.
     *
     * @param bComplete  True = show complete state (checkmark / lit icon).
     *                   False = show incomplete state (empty / dim icon).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "True Ending Widget")
    void UpdateRowEmber(bool bComplete);

    /**
     * Update the visual state of row 2: "Bonds forged across the journey."
     * Maps to Condition 2 — minimum 2 Bond companions.
     *
     * bComplete becomes true when GetBondCompanionCount() >= 2.
     * The widget does not display the exact count — intentionally vague.
     *
     * @param bComplete  True = requirement met. False = not yet met.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "True Ending Widget")
    void UpdateRowBonds(bool bComplete);

    /**
     * Update the visual state of row 3: "Truth shared without walls."
     * Maps to Condition 3 — Noxvael dossier delivered to the coalition.
     *
     * @param bComplete  True = dossier delivered coalition-wide. False = not delivered
     *                   (or delivered to a single government only).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "True Ending Widget")
    void UpdateRowDossier(bool bComplete);

    /**
     * Update the visual state of row 4: "The path made clear."
     * Maps to Condition 4 — True Ending Eligible master switch.
     *
     * This row will remain incomplete for players who did not choose
     * Path C in the Kael boss fight. It is the last condition to unlock
     * and the hardest to guess without replaying.
     *
     * @param bComplete  True = Path C chosen and narrative trigger fired. False = not set.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "True Ending Widget")
    void UpdateRowPathClear(bool bComplete);


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to UVTrueEndingTracker::OnConditionsChanged.
     * Called whenever any condition changes state (flag write or tier change).
     * Re-calls RefreshChecklist() to sync the display.
     */
    UFUNCTION()
    void HandleConditionsChanged();


    // ─────────────────────────────────────────────────────────────────────
    // CACHED REFERENCE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached reference to VTrueEndingTracker for condition queries.
     * Set in NativeConstruct. TWeakObjectPtr to avoid GC pinning.
     * Validity checked before use.
     */
    TWeakObjectPtr<UVTrueEndingTracker> CachedTracker;
};
