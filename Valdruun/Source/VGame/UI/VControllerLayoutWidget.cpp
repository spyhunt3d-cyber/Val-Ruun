#include "UI/VControllerLayoutWidget.h"

// ─────────────────────────────────────────────────────────────────────────────
// Helper macro for localised text
// ─────────────────────────────────────────────────────────────────────────────

#define CONTROLLER_TEXT(Key, Value) \
    NSLOCTEXT("VControllerLayout", Key, Value)

// ─────────────────────────────────────────────────────────────────────────────
// Mapping Data
// ─────────────────────────────────────────────────────────────────────────────

TArray<FVControllerButtonMapping> UVControllerLayoutWidget::GetControllerMappings() const
{
    // 12 hardcoded entries from the Valdruun GDD controller layout specification.
    // XboxLabel / PSLabel carry the platform-specific button name.
    // ActionDescription describes what the button does in the given context.
    // Category is used by Blueprint to colour-code entries by gameplay context.

    TArray<FVControllerButtonMapping> Mappings;
    Mappings.Reserve(12);

    auto AddMapping = [&](FText Xbox, FText PS, FText Action, EVKeybindCategory Cat)
    {
        FVControllerButtonMapping M;
        M.XboxLabel         = Xbox;
        M.PSLabel           = PS;
        M.ActionDescription = Action;
        M.Category          = Cat;
        Mappings.Add(M);
    };

    // Face buttons
    AddMapping(
        CONTROLLER_TEXT("XboxA",     "A"),
        CONTROLLER_TEXT("PSCross",   "Cross"),
        CONTROLLER_TEXT("ActionConfirmPrimary", "Confirm / Primary Action"),
        EVKeybindCategory::Combat);

    AddMapping(
        CONTROLLER_TEXT("XboxB",     "B"),
        CONTROLLER_TEXT("PSCircle",  "Circle"),
        CONTROLLER_TEXT("ActionCancelBack", "Cancel / Back"),
        EVKeybindCategory::Menu);

    AddMapping(
        CONTROLLER_TEXT("XboxX",     "X"),
        CONTROLLER_TEXT("PSSquare",  "Square"),
        CONTROLLER_TEXT("ActionQuickAction", "Quick Action"),
        EVKeybindCategory::Combat);

    AddMapping(
        CONTROLLER_TEXT("XboxY",     "Y"),
        CONTROLLER_TEXT("PSTriangle","Triangle"),
        CONTROLLER_TEXT("ActionOpenMenu", "Open Menu"),
        EVKeybindCategory::Exploration);

    // Bumpers
    AddMapping(
        CONTROLLER_TEXT("XboxLB",    "LB"),
        CONTROLLER_TEXT("PSL1",      "L1"),
        CONTROLLER_TEXT("ActionSwitchRowBack", "Switch Row Back"),
        EVKeybindCategory::Combat);

    AddMapping(
        CONTROLLER_TEXT("XboxRB",    "RB"),
        CONTROLLER_TEXT("PSR1",      "R1"),
        CONTROLLER_TEXT("ActionSwitchRowForward", "Switch Row Forward"),
        EVKeybindCategory::Combat);

    // Triggers
    AddMapping(
        CONTROLLER_TEXT("XboxLT",    "LT"),
        CONTROLLER_TEXT("PSL2",      "L2"),
        CONTROLLER_TEXT("ActionReactionAction", "Reaction Action"),
        EVKeybindCategory::Combat);

    AddMapping(
        CONTROLLER_TEXT("XboxRT",    "RT"),
        CONTROLLER_TEXT("PSR2",      "R2"),
        CONTROLLER_TEXT("ActionTriggerBurst", "Trigger Burst Phase"),
        EVKeybindCategory::Combat);

    // Stick clicks
    AddMapping(
        CONTROLLER_TEXT("XboxL3",    "L3"),
        CONTROLLER_TEXT("PSL3",      "L3"),
        CONTROLLER_TEXT("ActionSwapWeapon", "Swap Weapon"),
        EVKeybindCategory::Exploration);

    AddMapping(
        CONTROLLER_TEXT("XboxR3",    "R3"),
        CONTROLLER_TEXT("PSR3",      "R3"),
        CONTROLLER_TEXT("ActionTargetLock", "Target Lock"),
        EVKeybindCategory::Combat);

    // Menu buttons
    AddMapping(
        CONTROLLER_TEXT("XboxStart",   "Start"),
        CONTROLLER_TEXT("PSOptions",   "Options"),
        CONTROLLER_TEXT("ActionPauseMenu", "Pause Menu"),
        EVKeybindCategory::Exploration);

    AddMapping(
        CONTROLLER_TEXT("XboxSelect",    "Select"),
        CONTROLLER_TEXT("PSTouchpad",    "Touchpad"),
        CONTROLLER_TEXT("ActionOpenMap", "Open Map"),
        EVKeybindCategory::Exploration);

    return Mappings;
}

void UVControllerLayoutWidget::PopulateMappings()
{
    OnMappingsReady(GetControllerMappings());
}

FText UVControllerLayoutWidget::GetButtonLabel(FText XboxLabel, FText PSLabel) const
{
    return bIsXboxLayout ? XboxLabel : PSLabel;
}

// ─────────────────────────────────────────────────────────────────────────────
// Sensitivity Controls
// ─────────────────────────────────────────────────────────────────────────────

void UVControllerLayoutWidget::NotifySensitivityChanged(float Value)
{
    AnalogSensitivity = Value;
    OnSensitivityChanged(AnalogSensitivity, AnalogDeadZone, TriggerThreshold);
}

void UVControllerLayoutWidget::NotifyDeadZoneChanged(float Value)
{
    AnalogDeadZone = Value;
    OnSensitivityChanged(AnalogSensitivity, AnalogDeadZone, TriggerThreshold);
}

void UVControllerLayoutWidget::NotifyTriggerThresholdChanged(float Value)
{
    TriggerThreshold = Value;
    OnSensitivityChanged(AnalogSensitivity, AnalogDeadZone, TriggerThreshold);
}

#undef CONTROLLER_TEXT
