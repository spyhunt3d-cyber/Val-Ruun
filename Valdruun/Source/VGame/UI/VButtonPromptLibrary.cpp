#include "UI/VButtonPromptLibrary.h"


// =============================================================================
// UVButtonPromptLibrary
// =============================================================================

UTexture2D* UVButtonPromptLibrary::GetIcon(EVInputDeviceType DeviceType, FName ActionName) const
{
    // Select the correct icon set based on the current input device family.
    const FVButtonIconSet* IconSet = nullptr;
    switch (DeviceType)
    {
        case EVInputDeviceType::KeyboardMouse:
            IconSet = &KeyboardMouseIcons;
            break;
        case EVInputDeviceType::XboxGamepad:
            IconSet = &XboxGamepadIcons;
            break;
        case EVInputDeviceType::PlayStationGamepad:
            IconSet = &PlayStationGamepadIcons;
            break;
        default:
            break;
    }

    if (!IconSet)
    {
        // This should never happen unless a new EVInputDeviceType value is added
        // without a corresponding case above. Log to catch authoring errors.
        UE_LOG(LogTemp, Warning,
            TEXT("UVButtonPromptLibrary::GetIcon — unhandled EVInputDeviceType (%d). "
                 "Action: %s. Add a case for the new device type."),
            static_cast<int32>(DeviceType), *ActionName.ToString());
        return nullptr;
    }

    // Look up the texture. FindRef returns the TObjectPtr value (or a default
    // TObjectPtr for missing keys — no crash). Call .Get() to extract the raw pointer.
    UTexture2D* Icon = IconSet->ActionIcons.FindRef(ActionName).Get();
    if (!Icon)
    {
        // Log so designers can see which action names are missing icons in PIE.
        // This is not an error — icons may be filled in progressively during development.
        UE_LOG(LogTemp, Warning,
            TEXT("UVButtonPromptLibrary::GetIcon — no icon found for action '%s' "
                 "on device type %d. Add it to DA_ButtonPromptLibrary's ActionIcons map."),
            *ActionName.ToString(), static_cast<int32>(DeviceType));
    }

    return Icon;
}
