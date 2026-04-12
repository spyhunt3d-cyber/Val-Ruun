#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

// EVInputDeviceType (KeyboardMouse/XboxGamepad/PlayStationGamepad) from Phase 68
#include "VTypes.h"

#include "VPlatformHookLibrary.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVPlatformHookLibrary
//
// Static Blueprint Function Library that maps 11 action names × 3 device
// types to platform-correct button label text. Keeps all button-label strings
// in one place so designers only need to update this file when button
// assignments change.
//
// Usage from Blueprint or C++:
//   UVPlatformHookLibrary::GetButtonLabel(this, "Confirm", CurrentDevice)
//   → "A" (Xbox), "Cross" (PlayStation), "Enter" (KB/M)
// ─────────────────────────────────────────────────────────────────────────────

UCLASS()
class VGAME_API UVPlatformHookLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:

    // Returns the platform-correct button label text for the given action name
    // and input device. Returns an empty FText if ActionName is unrecognised.
    //
    // Supported ActionName values (11 total):
    //   "Confirm"     "Cancel"    "PrimaryAction"   "ReactionAction"
    //   "QuickAction" "TriggerBurst" "SwitchRowForward" "SwitchRowBack"
    //   "OpenMenu"    "Interact"  "Skip"
    UFUNCTION(BlueprintPure, Category = "Platform | Button Labels",
              meta = (WorldContext = "WorldContextObject"))
    static FText GetButtonLabel(const UObject*   WorldContextObject,
                                const FString&   ActionName,
                                EVInputDeviceType DeviceType);

    // Convenience: returns a short button label suitable for inline HUD use
    // (e.g. "[A] Confirm" → "A"). Identical to GetButtonLabel for most actions.
    UFUNCTION(BlueprintPure, Category = "Platform | Button Labels",
              meta = (WorldContext = "WorldContextObject"))
    static FText GetShortButtonLabel(const UObject*   WorldContextObject,
                                     const FString&   ActionName,
                                     EVInputDeviceType DeviceType);

    // Returns true if the current device is a gamepad (Xbox or PlayStation).
    UFUNCTION(BlueprintPure, Category = "Platform | Device",
              meta = (WorldContext = "WorldContextObject"))
    static bool IsGamepadActive(const UObject* WorldContextObject,
                                EVInputDeviceType DeviceType);
};
