#include "UI/VButtonPromptWidget.h"
#include "UI/VButtonPromptLibrary.h"
#include "Input/VPlayerController.h"


// =============================================================================
// UUserWidget LIFECYCLE
// =============================================================================

void UVButtonPromptWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Find the player controller. GetOwningPlayer() is safe to call here because
    // NativeConstruct fires after the widget has been added to a viewport with a
    // valid owning player.
    APlayerController* PC = GetOwningPlayer();
    AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
    if (!VPC)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVButtonPromptWidget::NativeConstruct — "
                 "could not find AVValdruunPlayerController. "
                 "Button prompt icons will not update on device change. "
                 "Ensure BP_VPlayerController is the active player controller class. "
                 "ActionName: %s"),
            *ActionName.ToString());
        // Still attempt to show an icon using the default CachedDevice
        // (KeyboardMouse) so the prompt is not invisible.
        RefreshIcon();
        return;
    }

    // Cache the current device so the initial icon matches whatever input
    // the player was last using before this screen opened.
    CachedDevice = VPC->GetCurrentInputDevice();

    // Bind to the device-change delegate. Any time the player switches between
    // keyboard/mouse and gamepad, HandleDeviceChanged fires and refreshes the icon.
    VPC->OnInputDeviceChanged.AddDynamic(this, &UVButtonPromptWidget::HandleDeviceChanged);

    // Fire the initial icon now that CachedDevice is correct.
    RefreshIcon();
}

void UVButtonPromptWidget::NativeDestruct()
{
    // Remove the OnInputDeviceChanged binding before this widget is destroyed.
    // Without this, AVValdruunPlayerController would hold a dangling function
    // pointer and crash the next time OnInputDeviceChanged fires.
    APlayerController* PC = GetOwningPlayer();
    AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
    if (VPC)
    {
        VPC->OnInputDeviceChanged.RemoveDynamic(this, &UVButtonPromptWidget::HandleDeviceChanged);
    }

    Super::NativeDestruct();
}


// =============================================================================
// DEVICE CHANGE HANDLER
// =============================================================================

void UVButtonPromptWidget::HandleDeviceChanged(EVInputDeviceType NewDevice)
{
    // Update the cached device and immediately refresh the icon so the swap
    // is visible on the very same frame as the input event. No animation —
    // per GDD § 564-566 the swap is instantaneous.
    CachedDevice = NewDevice;
    RefreshIcon();
}


// =============================================================================
// ICON REFRESH
// =============================================================================

void UVButtonPromptWidget::RefreshIcon()
{
    // Guard: library must be assigned or we cannot look up any icon.
    if (!PromptLibrary)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVButtonPromptWidget::RefreshIcon — PromptLibrary is null. "
                 "Assign DA_ButtonPromptLibrary to the widget's PromptLibrary property "
                 "(or set it in BP_VButtonPromptWidget's Class Defaults). "
                 "ActionName: %s"),
            *ActionName.ToString());
        // Fire OnIconUpdated with nullptr so Blueprint can show a text fallback
        // instead of silently displaying nothing.
        OnIconUpdated(nullptr, CachedDevice);
        return;
    }

    // Guard: ActionName must be set or the library cannot identify the correct icon.
    if (ActionName.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVButtonPromptWidget::RefreshIcon — ActionName is None. "
                 "Set ActionName in the widget's Details panel "
                 "(e.g. 'Confirm', 'Interact', 'PrimaryAction')."));
        OnIconUpdated(nullptr, CachedDevice);
        return;
    }

    // Query the library. GetIcon() logs its own Warning if the texture is
    // missing from the DataAsset — no additional logging needed here.
    UTexture2D* Icon = PromptLibrary->GetIcon(CachedDevice, ActionName);
    OnIconUpdated(Icon, CachedDevice);
}
