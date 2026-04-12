// VControlLayoutWidget.cpp
// Read-only button-reference screen.
// Builds a device-specific control table on open; rebuilds on device swap.

#include "VControlLayoutWidget.h"
#include "UI/VButtonPromptLibrary.h"
#include "Input/VPlayerController.h"
#include "Kismet/GameplayStatics.h"


// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVControlLayoutWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Bind to device change events so the table hot-swaps while open.
    APlayerController* PC = GetOwningPlayer();
    if (PC)
    {
        AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
        if (VPC)
        {
            VPC->OnInputDeviceChanged.AddDynamic(this, &UVControlLayoutWidget::HandleDeviceChanged);
        }
    }
}

void UVControlLayoutWidget::NativeDestruct()
{
    // Remove delegate binding before the widget is garbage collected.
    APlayerController* PC = GetOwningPlayer();
    if (PC)
    {
        AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
        if (VPC)
        {
            VPC->OnInputDeviceChanged.RemoveDynamic(this, &UVControlLayoutWidget::HandleDeviceChanged);
        }
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVControlLayoutWidget::OpenScreen()
{
    if (bIsOpen)
    {
        UE_LOG(LogTemp, Verbose, TEXT("VControlLayoutWidget::OpenScreen: Already open."));
        return;
    }

    bIsOpen = true;

    const EVInputDeviceType Device = GetCurrentDevice();
    const TArray<FVControlEntry> Entries = BuildControlEntries(Device);
    OnControlsReady(Entries, Device);
}

void UVControlLayoutWidget::CloseScreen()
{
    bIsOpen = false;
    OnControlsClosed();
}

EVInputDeviceType UVControlLayoutWidget::GetCurrentDevice() const
{
    APlayerController* PC = GetOwningPlayer();
    if (PC)
    {
        AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
        if (VPC)
        {
            return VPC->GetCurrentInputDevice();
        }
    }

    // Fallback: assume keyboard/mouse if the controller isn't available.
    return EVInputDeviceType::KeyboardMouse;
}


// ─────────────────────────────────────────────────────────────────────────────
// Delegate Handlers
// ─────────────────────────────────────────────────────────────────────────────

void UVControlLayoutWidget::HandleDeviceChanged(EVInputDeviceType NewDevice)
{
    // Only update if the screen is currently open — no work needed while hidden.
    if (!bIsOpen)
    {
        return;
    }

    const TArray<FVControlEntry> NewEntries = BuildControlEntries(NewDevice);
    OnDeviceChanged(NewEntries, NewDevice);
}


// ─────────────────────────────────────────────────────────────────────────────
// Helpers
// ─────────────────────────────────────────────────────────────────────────────

TArray<FVControlEntry> UVControlLayoutWidget::BuildControlEntries(EVInputDeviceType Device) const
{
    // Build the complete control reference in the order it should appear on screen.
    // Actions match the 11 supported action names in VButtonPromptLibrary (Phase 68).
    //
    // Category tags: "Exploration", "Combat", "Menu"
    // Blueprint groups rows under matching section headers.

    TArray<FVControlEntry> Entries;
    Entries.Reserve(14);

    // ── Exploration ──────────────────────────────────────────────────────────
    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "Interact",        "Interact"),
        "Interact",       "Exploration", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "OpenMenu",        "Open Menu"),
        "OpenMenu",       "Exploration", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "Skip",            "Skip / Advance"),
        "Skip",           "Exploration", Device));

    // ── Navigation ───────────────────────────────────────────────────────────
    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "SwitchRowFwd",    "Switch Row Forward"),
        "SwitchRowForward", "Exploration", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "SwitchRowBack",   "Switch Row Back"),
        "SwitchRowBack",  "Exploration", Device));

    // ── Combat ───────────────────────────────────────────────────────────────
    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "Confirm",         "Confirm / Select"),
        "Confirm",        "Combat", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "Cancel",          "Cancel / Back"),
        "Cancel",         "Combat", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "PrimaryAction",   "Primary Action"),
        "PrimaryAction",  "Combat", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "ReactionAction",  "Reaction Action"),
        "ReactionAction", "Combat", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "QuickAction",     "Quick Action"),
        "QuickAction",    "Combat", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "TriggerBurst",    "Trigger Burst Phase"),
        "TriggerBurst",   "Combat", Device));

    // ── Menu / UI ─────────────────────────────────────────────────────────────
    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "ConfirmMenu",     "Confirm"),
        "Confirm",        "Menu", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "CancelMenu",      "Cancel / Back"),
        "Cancel",         "Menu", Device));

    Entries.Add(MakeEntry(
        NSLOCTEXT("VControls", "OpenMenuFromMenu","Open Menu / Pause"),
        "OpenMenu",       "Menu", Device));

    return Entries;
}

FVControlEntry UVControlLayoutWidget::MakeEntry(
    FText ActionLabel, FName ActionName, FName Category, EVInputDeviceType Device) const
{
    FVControlEntry Entry;
    Entry.ActionLabel = ActionLabel;
    Entry.Category    = Category;

    // Delegate the platform-specific button string to VButtonPromptLibrary.
    // This keeps the control layout always in sync with the prompt system
    // without duplicating any mapping logic.
    //
    // GetShortButtonLabel returns a brief string ("A", "Cross", "Space")
    // suitable for a reference table row.
    Entry.ButtonLabel = FText::FromString(
        UVButtonPromptLibrary::GetShortButtonLabel(ActionName, Device));

    return Entry;
}
