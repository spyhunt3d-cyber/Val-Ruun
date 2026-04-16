#include "World/VColorAccessibilitySystem.h"
#include "UI/VValdruunGameInstance.h"
#include "Kismet/GameplayStatics.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVColorAccessibilitySystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Warm-up: read whatever colorblind mode is already stored in settings.
    // This way any subsystem that queries GetElementColor() before a settings
    // change event fires still receives the correct colour.
    if (UVValdruunGameInstance* GI = Cast<UVValdruunGameInstance>(GetGameInstance()))
    {
        ActiveMode = GI->GetCurrentSettings().ColorblindMode;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Color queries
// ─────────────────────────────────────────────────────────────────────────────

/* static */
FLinearColor UVColorAccessibilitySystem::GetElementColor(const UObject* WorldContextObject, EVElementType Element)
{
    // Resolve the active mode from the subsystem if available; fall back to None.
    EVColorblindMode Mode = EVColorblindMode::None;

    if (UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject))
    {
        if (UVColorAccessibilitySystem* Self = GI->GetSubsystem<UVColorAccessibilitySystem>())
        {
            Mode = Self->ActiveMode;
        }
    }

    switch (Mode)
    {
        case EVColorblindMode::Protanopia:   return GetElementColor_Protanopia(Element);
        case EVColorblindMode::Deuteranopia: return GetElementColor_Deuteranopia(Element);
        case EVColorblindMode::Tritanopia:   return GetElementColor_Tritanopia(Element);
        default:                             return GetElementColor_None(Element);
    }
}

/* static */
FLinearColor UVColorAccessibilitySystem::GetElementColorForMode(
    EVElementType Element, EVColorblindMode Mode)
{
    // Dispatches to the same private palette statics used by GetElementColor().
    // This lets VColorblindTestWidget preview any palette without touching
    // the player's active setting.
    switch (Mode)
    {
        case EVColorblindMode::Protanopia:   return GetElementColor_Protanopia(Element);
        case EVColorblindMode::Deuteranopia: return GetElementColor_Deuteranopia(Element);
        case EVColorblindMode::Tritanopia:   return GetElementColor_Tritanopia(Element);
        default:                             return GetElementColor_None(Element);
    }
}

/* static */
FText UVColorAccessibilitySystem::GetElementDisplayName(EVElementType Element)
{
    // Text labels for element names — used in tooltips, Bestiary, and damage UI.
    switch (Element)
    {
        case EVElementType::Ice:    return NSLOCTEXT("VElement", "Ice",    "Ice");
        case EVElementType::Fire:   return NSLOCTEXT("VElement", "Fire",   "Fire");
        case EVElementType::Water:  return NSLOCTEXT("VElement", "Water",  "Water");
        case EVElementType::Earth:  return NSLOCTEXT("VElement", "Earth",  "Earth");
        case EVElementType::Air:    return NSLOCTEXT("VElement", "Air",    "Air");
        case EVElementType::Light:  return NSLOCTEXT("VElement", "Light",  "Light");
        case EVElementType::Shadow: return NSLOCTEXT("VElement", "Shadow", "Shadow");
        case EVElementType::Null:   return NSLOCTEXT("VElement", "Null",   "Null");
        default:                    return NSLOCTEXT("VElement", "None",   "—");
    }
}

/* static */
EVColorblindMode UVColorAccessibilitySystem::GetActiveColorblindMode(const UObject* WorldContextObject)
{
    if (UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject))
    {
        if (UVColorAccessibilitySystem* Self = GI->GetSubsystem<UVColorAccessibilitySystem>())
        {
            return Self->ActiveMode;
        }
    }
    return EVColorblindMode::None;
}

// ─────────────────────────────────────────────────────────────────────────────
// Mode change
// ─────────────────────────────────────────────────────────────────────────────

void UVColorAccessibilitySystem::ApplyColorblindMode(EVColorblindMode NewMode)
{
    if (ActiveMode == NewMode)
    {
        // Same mode — no need to broadcast.
        return;
    }

    ActiveMode = NewMode;

    UE_LOG(LogTemp, Log, TEXT("VColorAccessibilitySystem: Colorblind mode changed to %d."),
        static_cast<uint8>(NewMode));

    // Broadcast so all live widgets with cached element colours refresh.
    OnColorblindModeChanged.Broadcast(NewMode);
}

// ─────────────────────────────────────────────────────────────────────────────
// PALETTE — None (default colours, art-direction palette)
// Sources: VNullShieldVisualComponent Phase 64 + art-direction doc
// ─────────────────────────────────────────────────────────────────────────────

/* static */
FLinearColor UVColorAccessibilitySystem::GetElementColor_None(EVElementType Element)
{
    switch (Element)
    {
        case EVElementType::Ice:    return FLinearColor(0.659f, 0.831f, 0.941f); // #A8D4F0 cool light blue
        case EVElementType::Fire:   return FLinearColor(0.910f, 0.439f, 0.188f); // #E87030 orange-red
        case EVElementType::Water:  return FLinearColor(0.188f, 0.565f, 0.659f); // #3090A8 teal-blue
        case EVElementType::Earth:  return FLinearColor(0.565f, 0.376f, 0.188f); // #906030 warm brown
        case EVElementType::Air:    return FLinearColor(0.847f, 0.910f, 0.941f); // #D8E8F0 pale sky
        case EVElementType::Light:  return FLinearColor(0.941f, 0.847f, 0.282f); // #F0D848 golden yellow
        case EVElementType::Shadow: return FLinearColor(0.290f, 0.157f, 0.439f); // #4A2870 deep purple
        case EVElementType::Null:   return FLinearColor(0.894f, 0.878f, 0.878f); // #E4E0E0 near-white grey
        default:                    return FLinearColor::White;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// PALETTE — Protanopia (red-weak)
// Reds appear dark/brown. Adjusted: Fire→amber, Shadow→blue-violet.
// Null stays near-white (safe for both modes). Ice/Water/Air visually distinct.
// ─────────────────────────────────────────────────────────────────────────────

/* static */
FLinearColor UVColorAccessibilitySystem::GetElementColor_Protanopia(EVElementType Element)
{
    switch (Element)
    {
        case EVElementType::Ice:    return FLinearColor(0.659f, 0.831f, 0.941f); // Unchanged — safe blue
        case EVElementType::Fire:   return FLinearColor(0.800f, 0.600f, 0.000f); // #CC9900 amber (red→orange-yellow shift)
        case EVElementType::Water:  return FLinearColor(0.188f, 0.565f, 0.659f); // Unchanged — safe teal
        case EVElementType::Earth:  return FLinearColor(0.471f, 0.314f, 0.000f); // #784F00 dark gold (red-brown→gold-brown)
        case EVElementType::Air:    return FLinearColor(0.847f, 0.910f, 0.941f); // Unchanged — safe pale sky
        case EVElementType::Light:  return FLinearColor(0.941f, 0.847f, 0.282f); // Unchanged — safe golden yellow
        case EVElementType::Shadow: return FLinearColor(0.200f, 0.100f, 0.600f); // #331899 shifted blue-violet (away from red-purple)
        case EVElementType::Null:   return FLinearColor(0.894f, 0.878f, 0.878f); // Unchanged — safe near-white
        default:                    return FLinearColor::White;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// PALETTE — Deuteranopia (green-weak)
// Greens/reds are confused. Adjusted: Earth→gold, Water→cyan-blue.
// Fire kept orange (not pure red) so it reads distinctly from Earth.
// ─────────────────────────────────────────────────────────────────────────────

/* static */
FLinearColor UVColorAccessibilitySystem::GetElementColor_Deuteranopia(EVElementType Element)
{
    switch (Element)
    {
        case EVElementType::Ice:    return FLinearColor(0.659f, 0.831f, 0.941f); // Unchanged — safe blue
        case EVElementType::Fire:   return FLinearColor(0.910f, 0.550f, 0.100f); // #E88C1A brighter orange (pushed away from red)
        case EVElementType::Water:  return FLinearColor(0.050f, 0.500f, 0.800f); // #0D80CC saturated cyan-blue (pushed away from green-teal)
        case EVElementType::Earth:  return FLinearColor(0.600f, 0.500f, 0.100f); // #997F1A gold-brown (distinguishable without green channel)
        case EVElementType::Air:    return FLinearColor(0.847f, 0.910f, 0.941f); // Unchanged — safe pale sky
        case EVElementType::Light:  return FLinearColor(1.000f, 0.900f, 0.200f); // #FFE433 brighter yellow (more distinct from earth gold)
        case EVElementType::Shadow: return FLinearColor(0.290f, 0.157f, 0.620f); // #4A27A0 shifted purple (more blue, less red)
        case EVElementType::Null:   return FLinearColor(0.894f, 0.878f, 0.878f); // Unchanged — safe near-white
        default:                    return FLinearColor::White;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// PALETTE — Tritanopia (blue-yellow weak)
// Blues appear green, yellows appear pink/red. Adjusted: Ice→cyan-green,
// Light→pink-red, Air→pure white, Water→blue-grey.
// ─────────────────────────────────────────────────────────────────────────────

/* static */
FLinearColor UVColorAccessibilitySystem::GetElementColor_Tritanopia(EVElementType Element)
{
    switch (Element)
    {
        case EVElementType::Ice:    return FLinearColor(0.400f, 0.800f, 0.800f); // #66CCCC cyan-green (blue→cyan shift)
        case EVElementType::Fire:   return FLinearColor(0.910f, 0.439f, 0.188f); // Unchanged — orange is safe
        case EVElementType::Water:  return FLinearColor(0.300f, 0.500f, 0.600f); // #4D7F99 muted blue-grey (blue pushed towards grey)
        case EVElementType::Earth:  return FLinearColor(0.565f, 0.376f, 0.188f); // Unchanged — warm brown is safe
        case EVElementType::Air:    return FLinearColor(0.900f, 0.900f, 0.900f); // Near-white (pale-sky blue→desaturated)
        case EVElementType::Light:  return FLinearColor(0.941f, 0.471f, 0.471f); // #F07878 pink-red (yellow→pink for tritanopia)
        case EVElementType::Shadow: return FLinearColor(0.290f, 0.157f, 0.439f); // Unchanged — purple is relatively safe
        case EVElementType::Null:   return FLinearColor(0.750f, 0.750f, 0.750f); // Slightly darker grey (more distinct from Air white)
        default:                    return FLinearColor::White;
    }
}
