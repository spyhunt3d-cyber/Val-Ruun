#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

// EVInputDeviceType (KeyboardMouse / XboxGamepad / PlayStationGamepad)
// and EVInputContext — both declared in VTypes.h.
#include "VTypes.h"

#include "VControlLayoutWidget.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// Supporting structs
// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVControlEntry
 *
 * One row in the button-reference screen.
 * Holds the action label and the platform-specific button string for the
 * current input device.
 *
 * WHY A SEPARATE STRUCT (not re-using VButtonPromptLibrary)
 * ──────────────────────────────────────────────────────────
 * VButtonPromptLibrary (Phase 68) is an inline widget that resolves a single
 * button dynamically. VControlLayoutWidget is a full-screen static reference
 * screen that shows all bindings at once — it builds its table once on open
 * and doesn't need to react to device changes per-frame.
 */
USTRUCT(BlueprintType)
struct FVControlEntry
{
    GENERATED_BODY()

    /** Localised label shown to the player (e.g. "Primary Attack", "Open Menu"). */
    UPROPERTY(BlueprintReadOnly, Category = "Controls")
    FText ActionLabel;

    /**
     * Platform-correct button string for the current device.
     * Built by C++ via VButtonPromptLibrary::GetButtonLabel() so the table
     * is always in sync with whatever VButtonPromptLibrary defines.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Controls")
    FText ButtonLabel;

    /**
     * Category tag used to group rows into sections (e.g. "Combat", "Navigation").
     * Blueprint reads this to place rows under the correct section header.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Controls")
    FName Category;
};


// ─────────────────────────────────────────────────────────────────────────────
// UVControlLayoutWidget
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVControlLayoutWidget
 *
 * Read-only button-reference screen accessible from the pause menu.
 * Shows all control bindings grouped by category, formatted for the
 * player's current input device (keyboard/mouse, Xbox, PlayStation).
 *
 * ARCHITECTURE
 * ─────────────
 * C++ handles:
 *   - Building FVControlEntry rows via VButtonPromptLibrary::GetButtonLabel()
 *   - Detecting the current device via AVValdruunPlayerController
 *   - Reacting to device changes while the screen is open (hot-swap)
 *   - Open / close lifecycle
 *
 * Blueprint handles:
 *   - Rendering the grouped table
 *   - Tab navigation between categories (if desired)
 *   - Open/close animations
 *
 * GDD reference: § 5.3 — Settings & Accessibility (control reference screen)
 */
UCLASS(Abstract)
class VGAME_API UVControlLayoutWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Lifecycle ─────────────────────────────────────────────────────────────

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ── API ───────────────────────────────────────────────────────────────────

    /**
     * Open the control layout screen.
     * Builds the control table for the current device and fires OnControlsReady().
     * Blueprint should call this (or VHUD calls it) to show the panel.
     */
    UFUNCTION(BlueprintCallable, Category = "Controls")
    void OpenScreen();

    /**
     * Close the control layout screen.
     * Fires OnControlsClosed() and calls RemoveFromParent().
     */
    UFUNCTION(BlueprintCallable, Category = "Controls")
    void CloseScreen();

    /**
     * Returns the current device type so Blueprint can show the correct
     * header icon (keyboard/mouse icon vs. gamepad icon).
     */
    UFUNCTION(BlueprintPure, Category = "Controls")
    EVInputDeviceType GetCurrentDevice() const;


    // ── BlueprintImplementableEvents ─────────────────────────────────────────

    /**
     * Fired when the control table is ready to display.
     * Blueprint populates the grouped list from Entries.
     *
     * @param Entries   All control rows for the current device, in display order.
     * @param DeviceType  The device the table was built for.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Controls")
    void OnControlsReady(const TArray<FVControlEntry>& Entries, EVInputDeviceType DeviceType);

    /**
     * Fired when the player switches input device while the screen is open.
     * Blueprint re-renders the table from the new entries.
     *
     * @param NewEntries    Rebuilt control rows for the new device.
     * @param NewDeviceType The newly active device.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Controls")
    void OnDeviceChanged(const TArray<FVControlEntry>& NewEntries, EVInputDeviceType NewDeviceType);

    /**
     * Fired when CloseScreen() is called.
     * Blueprint plays the close animation then calls RemoveFromParent().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Controls")
    void OnControlsClosed();


private:

    // ── Delegate Handlers ─────────────────────────────────────────────────────

    /**
     * Bound to AVValdruunPlayerController::OnInputDeviceChanged.
     * Rebuilds and broadcasts the control table when the player swaps devices.
     * Requires UFUNCTION() — UE5 dynamic delegates use reflection to locate callbacks.
     */
    UFUNCTION()
    void HandleDeviceChanged(EVInputDeviceType NewDevice);

    // ── Helpers ───────────────────────────────────────────────────────────────

    /**
     * Builds the full ordered FVControlEntry array for the given device.
     * Uses VButtonPromptLibrary::GetButtonLabel() for each action so the
     * table is always consistent with the button prompt system.
     */
    TArray<FVControlEntry> BuildControlEntries(EVInputDeviceType Device) const;

    /**
     * Helper that creates one FVControlEntry with the given parameters.
     * Looks up the button label via VButtonPromptLibrary for the given device.
     */
    FVControlEntry MakeEntry(FText ActionLabel, FName ActionName,
                             FName Category, EVInputDeviceType Device) const;

    // ── State ─────────────────────────────────────────────────────────────────

    /** True while the screen is displayed. Guard against double-open. */
    bool bIsOpen = false;
};
