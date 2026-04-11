#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"                       // EVInputDeviceType (Phase 68)
#include "VButtonPromptWidget.generated.h"

// Forward declarations — full headers in the .cpp.
class UVButtonPromptLibrary;
class AVValdruunPlayerController;


/**
 * UVButtonPromptWidget
 *
 * An inline UUserWidget that displays the correct button icon for the
 * player's current input device. Place one inside any HUD, menu, or
 * dialogue screen wherever a button prompt is needed (e.g. "Press [A] to Confirm").
 *
 * HOW IT WORKS
 * ─────────────
 * On NativeConstruct this widget:
 *   1. Finds AVValdruunPlayerController via GetOwningPlayer().
 *   2. Reads GetCurrentInputDevice() for the initial icon.
 *   3. Binds AddDynamic to OnInputDeviceChanged.
 * Any subsequent device switch fires HandleDeviceChanged() → RefreshIcon()
 * → OnIconUpdated(). The swap is instantaneous (no animation, per GDD).
 * On NativeDestruct the binding is removed to prevent dangling pointers.
 *
 * USAGE
 * ──────
 * 1. Create a Blueprint child: BP_VButtonPromptWidget (child of this class).
 * 2. Add it as a sub-widget to any UMG layout.
 * 3. Set ActionName (e.g. "Confirm") and PromptLibrary (DA_ButtonPromptLibrary)
 *    in the widget's Details panel (or in BP_VButtonPromptWidget's Class Defaults
 *    so all instances share the same library by default).
 * 4. Implement OnIconUpdated in Blueprint to set your Image widget's Brush texture.
 *    NewIcon may be nullptr if the library has no entry — show a text fallback.
 *
 * GDD reference: § 15 — Button Prompt System
 * Phase 68 — Button Prompt System
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVButtonPromptWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION — set per instance in UMG editor or in Class Defaults
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The input action this prompt represents.
     * Must match a key in DA_ButtonPromptLibrary's ActionIcons maps.
     * Convention: "Confirm", "Cancel", "Interact", "PrimaryAction",
     *             "ReactionAction", "QuickAction", "TriggerBurst",
     *             "SwitchRowForward", "SwitchRowBack", "OpenMenu",
     *             "OpenInventory", "OpenMap".
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button Prompt")
    FName ActionName;

    /**
     * The icon library DataAsset containing button icon textures for all
     * three supported device families. Assign DA_ButtonPromptLibrary here.
     * Can be set in BP_VButtonPromptWidget's Class Defaults (applies to all
     * instances) or overridden per-instance in UMG for special screens.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button Prompt")
    TObjectPtr<UVButtonPromptLibrary> PromptLibrary;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the input device type currently driving this widget's icon.
     * Blueprint reads this to apply platform-specific label text
     * (e.g. "Press A" vs "Press Cross").
     */
    UFUNCTION(BlueprintPure, Category = "Button Prompt")
    EVInputDeviceType GetCurrentDevice() const { return CachedDevice; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires on NativeConstruct (initial icon) and whenever the input device
     * changes. Blueprint sets the Image widget's Brush texture to NewIcon.
     *
     * NewIcon may be nullptr if:
     *   • PromptLibrary is not assigned
     *   • ActionName is None
     *   • The library has no entry for this ActionName on the current device
     * Show a fallback label ("Press A") when NewIcon is nullptr.
     *
     * @param NewIcon        The new icon texture (may be nullptr — show fallback).
     * @param NewDeviceType  The device family that produced this icon.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Button Prompt")
    void OnIconUpdated(UTexture2D* NewIcon, EVInputDeviceType NewDeviceType);


protected:

    /** Called when the widget is constructed. Finds the PlayerController,
     *  caches the current device, binds OnInputDeviceChanged, and fires
     *  the initial OnIconUpdated. */
    virtual void NativeConstruct() override;

    /** Called when the widget is destroyed. Removes the OnInputDeviceChanged
     *  binding to prevent dangling delegate pointers. */
    virtual void NativeDestruct() override;


private:

    /**
     * The last known input device type. Defaults to KeyboardMouse so the
     * widget has a valid state before NativeConstruct fires.
     * Updated by HandleDeviceChanged and on NativeConstruct.
     */
    EVInputDeviceType CachedDevice = EVInputDeviceType::KeyboardMouse;

    /**
     * Bound to AVValdruunPlayerController::OnInputDeviceChanged.
     * Must have UFUNCTION() — required for DYNAMIC delegate binding.
     * Without it the AddDynamic call compiles but silently never fires.
     */
    UFUNCTION()
    void HandleDeviceChanged(EVInputDeviceType NewDevice);

    /**
     * Queries PromptLibrary for the current CachedDevice + ActionName and
     * fires OnIconUpdated(). Called at NativeConstruct and by HandleDeviceChanged.
     * Guards against null PromptLibrary and None ActionName, logging Warnings.
     */
    void RefreshIcon();
};
