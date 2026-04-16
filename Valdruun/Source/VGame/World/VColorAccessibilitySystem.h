#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VColorAccessibilitySystem.generated.h"

// ─────────────────────────────────────────────────────────────────────────────
// Broadcast delegate — fires when the colorblind mode changes so all live
// widgets can refresh their element-color references without needing to tick.
// Declared BEFORE the class to satisfy UHT ordering requirements.
// ─────────────────────────────────────────────────────────────────────────────

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnColorblindModeChanged,
    EVColorblindMode, NewMode);

/**
 * UVColorAccessibilitySystem
 *
 * Centralised colorblind-safe element color system (Phase 81).
 *
 * WHY THIS EXISTS
 * ────────────────
 * Multiple systems (VNullShieldVisualComponent, VDamageCalculator tooltips,
 * VAOEPreviewWidget, VCombatAdvisoryWidget) hardcode element colours. When
 * the player enables a colorblind filter from the accessibility screen,
 * all those colours need to change simultaneously. This subsystem is the
 * single authority for element-to-colour mapping, respecting the active
 * colorblind mode automatically.
 *
 * DESIGN
 * ───────
 * Three separate static palettes — None, Protanopia, Deuteranopia, Tritanopia —
 * are stored at compile time (no heap allocation per query). Each call to
 * GetElementColor() does a single switch + table lookup — allocation-free,
 * safe to call from Blueprint Tick.
 *
 * BLUEPRINT USAGE
 * ────────────────
 * Replace every hardcoded element FLinearColor with:
 *   GetGameInstance()->GetSubsystem<UVColorAccessibilitySystem>()
 *                   ->GetElementColor(EVElementType::Fire)
 *
 * Bind OnColorblindModeChanged to refresh cached colours in widgets that
 * store them (e.g. VNullShieldVisualComponent::ElementBaseColor).
 *
 * SETTINGS HOOKUP
 * ────────────────
 * VSettingsWidget::ApplySettings() must call
 *   UVColorAccessibilitySystem::ApplyColorblindMode(NewMode)
 * after saving the setting so that live widgets update immediately.
 *
 * GDD reference: Phase 81
 */
UCLASS()
class VGAME_API UVColorAccessibilitySystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    // ─────────────────────────────────────────────────────────────────────
    // COLOR QUERIES — allocation-free, call from Blueprint Tick
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the colorblind-adjusted colour for the given element type.
     * Automatically uses the active colorblind mode from settings.
     * Falls back to the default (None) palette when mode is unrecognised.
     *
     * @param Element  The element whose colour is needed.
     * @return         FLinearColor appropriate for the current accessibility mode.
     */
    UFUNCTION(BlueprintPure, Category = "Color Accessibility",
        meta = (WorldContext = "WorldContextObject"))
    static FLinearColor GetElementColor(const UObject* WorldContextObject, EVElementType Element);

    /**
     * Returns the colorblind-adjusted colour for the given element using a
     * SPECIFIC mode rather than the currently active one.
     * Used by VColorblindTestWidget to preview all palettes side-by-side
     * without changing the player's active setting.
     *
     * @param Element  The element whose colour is needed.
     * @param Mode     The specific colorblind mode to apply.
     * @return         FLinearColor for the requested mode.
     */
    UFUNCTION(BlueprintPure, Category = "Color Accessibility")
    static FLinearColor GetElementColorForMode(EVElementType Element, EVColorblindMode Mode);

    /**
     * Returns a human-readable element name for display in tooltips and UI.
     * Not colorblind-dependent — text labels are always safe.
     */
    UFUNCTION(BlueprintPure, Category = "Color Accessibility")
    static FText GetElementDisplayName(EVElementType Element);

    /**
     * Returns the currently active colorblind mode according to settings.
     * Convenience wrapper — equivalent to reading VValdruunGameInstance settings.
     */
    UFUNCTION(BlueprintPure, Category = "Color Accessibility",
        meta = (WorldContext = "WorldContextObject"))
    static EVColorblindMode GetActiveColorblindMode(const UObject* WorldContextObject);

    // ─────────────────────────────────────────────────────────────────────
    // MODE CHANGE — call from VSettingsWidget when the player saves settings
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply a new colorblind mode immediately.
     * Broadcasts OnColorblindModeChanged so live widgets can refresh.
     * VSettingsWidget must call this after saving the colorblind setting.
     */
    UFUNCTION(BlueprintCallable, Category = "Color Accessibility")
    void ApplyColorblindMode(EVColorblindMode NewMode);

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE — bind from widgets that cache element colours
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when ApplyColorblindMode() is called.
     * Widget systems that cache element colours (e.g. VNullShieldVisualComponent)
     * must bind to this and rebuild their colour tables on receipt.
     */
    UPROPERTY(BlueprintAssignable, Category = "Color Accessibility")
    FVOnColorblindModeChanged OnColorblindModeChanged;

private:

    /** Cached active mode — updated by ApplyColorblindMode(). */
    EVColorblindMode ActiveMode = EVColorblindMode::None;

    // ─────────────────────────────────────────────────────────────────────
    // STATIC PALETTE TABLES — one per colorblind mode
    // Three separate inline helpers keep the table logic readable and prevent
    // nested switch-within-switch in GetElementColor().
    // ─────────────────────────────────────────────────────────────────────

    static FLinearColor GetElementColor_None(EVElementType Element);
    static FLinearColor GetElementColor_Protanopia(EVElementType Element);
    static FLinearColor GetElementColor_Deuteranopia(EVElementType Element);
    static FLinearColor GetElementColor_Tritanopia(EVElementType Element);
};
