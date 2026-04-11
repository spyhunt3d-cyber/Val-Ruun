#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "InputCoreTypes.h"
#include "VKeybindMenuWidget.generated.h"

/**
 * FVKeybindRow
 *
 * One row in the keybind listing: an action name, its display label,
 * which gameplay context it belongs to, and its current primary/secondary keys.
 *
 * bIsPrimaryDefault / bIsSecondaryDefault are used by Blueprint to show a
 * "Reset" indicator next to any key that differs from DefaultBindings.
 *
 * Phase 71 — Hotbar & Control Layout
 */
USTRUCT(BlueprintType)
struct FVKeybindRow
{
    GENERATED_BODY()

    /** IA_ action name from VInputConfig (e.g. "IA_PrimaryAction"). */
    UPROPERTY(BlueprintReadWrite, Category = "Keybind")
    FName ActionName;

    /** Human-readable label shown in the keybind list (e.g. "Primary Action"). */
    UPROPERTY(BlueprintReadWrite, Category = "Keybind")
    FText DisplayName;

    /** Gameplay context group for sub-tab filtering. */
    UPROPERTY(BlueprintReadWrite, Category = "Keybind")
    EVKeybindCategory Category = EVKeybindCategory::Exploration;

    /** Currently bound primary key. EKeys::Invalid if unbound. */
    UPROPERTY(BlueprintReadWrite, Category = "Keybind")
    FKey PrimaryKey;

    /** Currently bound secondary key. EKeys::Invalid if unbound. */
    UPROPERTY(BlueprintReadWrite, Category = "Keybind")
    FKey SecondaryKey;

    /**
     * True when PrimaryKey matches the original default.
     * Blueprint uses this to show/hide the "Reset" indicator.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Keybind")
    bool bIsPrimaryDefault = true;

    /**
     * True when SecondaryKey matches the original default.
     * Blueprint uses this to show/hide the "Reset" indicator.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Keybind")
    bool bIsSecondaryDefault = true;
};

/**
 * UVKeybindMenuWidget
 *
 * Keyboard remapping screen accessible from Settings → Controls → Keyboard tab.
 *
 * C++ responsibilities:
 *   • Maintain CurrentBindings (deep copy of DefaultBindings on NativeConstruct)
 *   • Conflict detection when the player presses a new key
 *   • Data management for reset-to-default
 *   • Fire BlueprintImplementableEvents for all visual responses
 *
 * Blueprint responsibilities:
 *   • Display the keybind list rows from GetBindingsForCategory()
 *   • After OnBindingApplied fires, call UEnhancedInputUserSettings APIs to
 *     actually apply the new mapping in the Enhanced Input system
 *   • Show/dismiss the conflict confirmation dialog on OnConflictDetected
 *
 * Phase 71 — Hotbar & Control Layout
 */
UCLASS(Abstract)
class VGAME_API UVKeybindMenuWidget : public UUserWidget
{
    GENERATED_BODY()

protected:

    virtual void NativeConstruct() override;

public:

    // ── Queries ───────────────────────────────────────────────────────────────

    /**
     * Returns all bindings matching the given category.
     * Blueprint calls this to populate the current sub-tab's list.
     */
    UFUNCTION(BlueprintPure, Category = "Keybind Menu")
    TArray<FVKeybindRow> GetBindingsForCategory(EVKeybindCategory Category) const;

    // ── Rebind Flow ───────────────────────────────────────────────────────────

    /**
     * Player clicked "Bind" on a row. Begin waiting for a key press.
     * Fires OnWaitingForKey so Blueprint can show the "Press any key" overlay.
     */
    UFUNCTION(BlueprintCallable, Category = "Keybind Menu")
    void NotifyRebindRequested(FName ActionName, bool bIsPrimary);

    /**
     * Player pressed a key while the widget is in "waiting for key" mode.
     * Checks for conflicts across all CurrentBindings.
     *   • No conflict → fires OnBindingApplied immediately.
     *   • Conflict found → fires OnConflictDetected for "Replace X?" dialog.
     */
    UFUNCTION(BlueprintCallable, Category = "Keybind Menu")
    void NotifyNewKeyPressed(FKey NewKey);

    /**
     * Player responded to the conflict dialog.
     * @param bReplace — true: clear conflicting row's binding and apply new key.
     *                   false: cancel without change.
     */
    UFUNCTION(BlueprintCallable, Category = "Keybind Menu")
    void NotifyConflictResolved(bool bReplace);

    /**
     * Reset ALL bindings to DefaultBindings.
     * Cancels any pending rebind before resetting.
     * Fires OnAllBindingsReset with the full default row array.
     */
    UFUNCTION(BlueprintCallable, Category = "Keybind Menu")
    void NotifyResetAllToDefault();

    /**
     * Cancel a pending rebind without applying any change.
     * No-op if no rebind was in progress.
     */
    UFUNCTION(BlueprintCallable, Category = "Keybind Menu")
    void CancelPendingRebind();

    // ── Blueprint Events ──────────────────────────────────────────────────────

    /**
     * The widget is now waiting for a key press.
     * Blueprint shows a modal "Press any key to bind [ActionName]" overlay.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Keybind Menu")
    void OnWaitingForKey(FName ActionName, bool bIsPrimary);

    /**
     * The pressed key is already used by another action.
     * Blueprint shows a "Replace [ConflictingRow.DisplayName]?" dialog.
     * Player responds via NotifyConflictResolved().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Keybind Menu")
    void OnConflictDetected(FVKeybindRow ConflictingRow, FKey NewKey);

    /**
     * A binding was successfully applied.
     * Blueprint refreshes the row tile for UpdatedRow.ActionName.
     * Blueprint also calls UEnhancedInputUserSettings to apply the mapping.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Keybind Menu")
    void OnBindingApplied(FVKeybindRow UpdatedRow);

    /**
     * A pending rebind was cancelled (player pressed Esc, denied conflict, etc.).
     * Blueprint dismisses the "Press any key" overlay.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Keybind Menu")
    void OnRebindCancelled();

    /**
     * All bindings were reset to defaults.
     * Blueprint rebuilds the entire list from the DefaultRows array.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Keybind Menu")
    void OnAllBindingsReset(TArray<FVKeybindRow> DefaultRows);

    // ── Designer Config ───────────────────────────────────────────────────────

    /**
     * Default bindings for all actions.
     * Filled in Blueprint class defaults with all IA_ actions from VInputConfig.
     * CurrentBindings is deep-copied from this array on NativeConstruct.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Keybind Menu")
    TArray<FVKeybindRow> DefaultBindings;

private:

    /** Live working copy of all bindings. Modified by NotifyNewKeyPressed / ConflictResolved. */
    TArray<FVKeybindRow> CurrentBindings;

    /** ActionName of the row currently being rebound. NAME_None if no rebind pending. */
    FName PendingActionName;

    /** Whether the pending rebind is for the primary (true) or secondary (false) key. */
    bool bPendingIsPrimary = false;

    /** True while waiting for the player to press a key for a pending rebind. */
    bool bWaitingForKey = false;

    /**
     * Cached key from NotifyNewKeyPressed, held while a conflict dialog is active.
     * Applied or discarded by NotifyConflictResolved().
     */
    FKey PendingConflictKey;

    /**
     * ActionName of the row that conflicts with PendingConflictKey.
     * Set during conflict detection; cleared by NotifyConflictResolved().
     */
    FName ConflictingActionName;

    /** Whether the conflicting key was the primary (true) or secondary (false) binding. */
    bool bConflictingIsPrimary = false;
};
