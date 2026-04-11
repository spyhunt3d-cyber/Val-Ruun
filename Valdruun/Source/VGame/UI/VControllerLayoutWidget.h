#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "VControllerLayoutWidget.generated.h"

/**
 * FVControllerButtonMapping
 *
 * One entry in the controller layout reference diagram.
 * Stores both Xbox and PlayStation button label variants so the widget
 * can swap between them based on the bIsXboxLayout toggle.
 *
 * Phase 71 — Hotbar & Control Layout
 */
USTRUCT(BlueprintType)
struct FVControllerButtonMapping
{
    GENERATED_BODY()

    /** Xbox button label (e.g. "A", "LB", "RT"). */
    UPROPERTY(BlueprintReadOnly, Category = "Controller Layout")
    FText XboxLabel;

    /** PlayStation button label (e.g. "Cross", "L1", "R2"). */
    UPROPERTY(BlueprintReadOnly, Category = "Controller Layout")
    FText PSLabel;

    /** Description of what this button does (e.g. "Confirm / Primary Action"). */
    UPROPERTY(BlueprintReadOnly, Category = "Controller Layout")
    FText ActionDescription;

    /** Gameplay context this binding belongs to. */
    UPROPERTY(BlueprintReadOnly, Category = "Controller Layout")
    EVKeybindCategory Category = EVKeybindCategory::Exploration;
};

/**
 * UVControllerLayoutWidget
 *
 * Read-only controller diagram and sensitivity screen.
 * Shown under Settings → Controls → Controller tab.
 *
 * Blueprint responsibilities:
 *   • Call PopulateMappings() on NativeConstruct or when the tab opens.
 *   • Render the returned FVControllerButtonMapping array as an annotated
 *     controller diagram using Image + TextBlock widgets.
 *   • Toggle bIsXboxLayout when the "Xbox / PlayStation" toggle changes,
 *     then call PopulateMappings() again so GetButtonLabel() returns the
 *     correct variant for the selected platform.
 *   • Wire the sensitivity sliders to the Notify* functions.
 *
 * Phase 71 — Hotbar & Control Layout
 */
UCLASS(Abstract)
class VGAME_API UVControllerLayoutWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Mapping Query ─────────────────────────────────────────────────────────

    /**
     * Returns all 12 hardcoded controller mappings (from GDD § controller layout).
     * The button labels returned reflect the current bIsXboxLayout value.
     */
    UFUNCTION(BlueprintPure, Category = "Controller Layout")
    TArray<FVControllerButtonMapping> GetControllerMappings() const;

    /**
     * Fire OnMappingsReady with the full mapping array.
     * Blueprint calls this on NativeConstruct and whenever the Xbox/PS toggle changes.
     */
    UFUNCTION(BlueprintCallable, Category = "Controller Layout")
    void PopulateMappings();

    /**
     * Returns the correct button label for the current platform layout.
     * Blueprint binds each diagram annotation text to a call to this function.
     */
    UFUNCTION(BlueprintPure, Category = "Controller Layout")
    FText GetButtonLabel(FText XboxLabel, FText PSLabel) const;

    // ── Sensitivity Controls ──────────────────────────────────────────────────

    /** Called when the player moves the analog sensitivity slider. */
    UFUNCTION(BlueprintCallable, Category = "Controller Layout")
    void NotifySensitivityChanged(float Value);

    /** Called when the player moves the dead-zone slider. */
    UFUNCTION(BlueprintCallable, Category = "Controller Layout")
    void NotifyDeadZoneChanged(float Value);

    /** Called when the player moves the trigger threshold slider. */
    UFUNCTION(BlueprintCallable, Category = "Controller Layout")
    void NotifyTriggerThresholdChanged(float Value);

    // ── Blueprint Events ──────────────────────────────────────────────────────

    /**
     * Called by PopulateMappings() with the full 12-entry mapping array.
     * Blueprint renders the annotated controller diagram from this data.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Controller Layout")
    void OnMappingsReady(const TArray<FVControllerButtonMapping>& Mappings);

    /**
     * Called when any sensitivity value changes.
     * Blueprint updates the three slider positions and applies settings.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Controller Layout")
    void OnSensitivityChanged(float Sensitivity, float DeadZone, float TriggerThreshold);

    // ── Settings ──────────────────────────────────────────────────────────────

    /**
     * When true, button labels show Xbox nomenclature ("A", "LB", "RT").
     * When false, labels show PlayStation nomenclature ("Cross", "L1", "R2").
     * Blueprint toggles this via a platform switcher control and calls PopulateMappings().
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controller Layout")
    bool bIsXboxLayout = true;

    /** Analog stick sensitivity multiplier. Applied by Blueprint to Enhanced Input settings. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controller Layout")
    float AnalogSensitivity = 1.0f;

    /** Minimum stick deflection before input registers (dead zone). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controller Layout")
    float AnalogDeadZone = 0.2f;

    /** Minimum trigger depression to register as a full press. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controller Layout")
    float TriggerThreshold = 0.5f;
};
