#include "UI/VColorblindTestWidget.h"
#include "World/VColorAccessibilitySystem.h"
#include "Kismet/GameplayStatics.h"

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVColorblindTestWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Initialize the preview to whatever mode is currently active so the
    // widget opens with the player's current setting pre-selected.
    PreviewMode = GetActiveMode();

    RefreshSwatchGrid();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVColorblindTestWidget::RefreshSwatchGrid()
{
    // The 8 playable element types that appear in the UI and combat systems.
    // EVElementType::None is excluded — it has no meaningful color.
    static const TArray<EVElementType> AllElements = {
        EVElementType::Ice,
        EVElementType::Fire,
        EVElementType::Water,
        EVElementType::Earth,
        EVElementType::Air,
        EVElementType::Light,
        EVElementType::Shadow,
        EVElementType::Null
    };

    // The four modes shown in the preview grid.
    // Presented in a logical order: default first, then severity of simulation.
    static const TArray<EVColorblindMode> AllModes = {
        EVColorblindMode::None,
        EVColorblindMode::Protanopia,
        EVColorblindMode::Deuteranopia,
        EVColorblindMode::Tritanopia
    };

    // Build flat array: Mode 0 first, all elements; then Mode 1, etc.
    TArray<FVColorSwatchEntry> Swatches;
    Swatches.Reserve(AllModes.Num() * AllElements.Num());

    for (EVColorblindMode Mode : AllModes)
    {
        for (EVElementType Element : AllElements)
        {
            FVColorSwatchEntry Swatch;
            Swatch.Element     = Element;
            Swatch.Mode        = Mode;
            Swatch.SwatchColor = UVColorAccessibilitySystem::GetElementColorForMode(Element, Mode);
            Swatch.ElementName = UVColorAccessibilitySystem::GetElementDisplayName(Element);
            Swatches.Add(Swatch);
        }
    }

    OnSwatchGridReady(Swatches);
}

void UVColorblindTestWidget::SetPreviewMode(EVColorblindMode Mode)
{
    if (PreviewMode == Mode)
    {
        return;  // No-op — already previewing this mode.
    }

    PreviewMode = Mode;
    OnPreviewModeChanged(Mode);
}

void UVColorblindTestWidget::ApplyPreviewMode()
{
    if (!GetGameInstance())
    {
        return;
    }

    UVColorAccessibilitySystem* ColorSys =
        GetGameInstance()->GetSubsystem<UVColorAccessibilitySystem>();

    if (!ColorSys)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VColorblindTestWidget::ApplyPreviewMode — "
                 "UVColorAccessibilitySystem not found. Mode not applied."));
        return;
    }

    // This is the ONLY place where the player's setting actually changes.
    // All other functions in this widget are pure preview — they call
    // GetElementColorForMode() without touching the live ActiveMode.
    ColorSys->ApplyColorblindMode(PreviewMode);

    OnModeApplied(PreviewMode);
}

EVColorblindMode UVColorblindTestWidget::GetActiveMode() const
{
    if (!GetGameInstance())
    {
        return EVColorblindMode::None;
    }

    // Read directly from the subsystem's live state (not the save) so the
    // widget always reflects the current in-memory setting.
    const UVColorAccessibilitySystem* ColorSys =
        GetGameInstance()->GetSubsystem<UVColorAccessibilitySystem>();

    return ColorSys
        ? UVColorAccessibilitySystem::GetActiveColorblindMode(this)
        : EVColorblindMode::None;
}
