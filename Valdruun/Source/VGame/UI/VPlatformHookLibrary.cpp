#include "VPlatformHookLibrary.h"


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL LOOKUP TABLE
//
// One row per action × 3 device columns.
// "static const" — initialized once at program start, zero heap allocation.
// Not constexpr: FString constructors are not constexpr-compatible in UE5.
// ─────────────────────────────────────────────────────────────────────────────

namespace
{
    // One row in the button label table.
    struct FButtonRow
    {
        const TCHAR* ActionName;
        const TCHAR* KBM;         // Keyboard/Mouse label
        const TCHAR* Xbox;        // Xbox Gamepad label
        const TCHAR* PlayStation; // PlayStation Gamepad label
    };

    // 11 actions × 3 device types.
    // Update these strings here when button assignments change in the project.
    static const FButtonRow GButtonTable[] =
    {
        //  ActionName          KB/M          Xbox         PlayStation
        { TEXT("Confirm"),      TEXT("Enter"),  TEXT("A"),    TEXT("Cross")    },
        { TEXT("Cancel"),       TEXT("Esc"),    TEXT("B"),    TEXT("Circle")   },
        { TEXT("PrimaryAction"),TEXT("Z"),      TEXT("A"),    TEXT("Cross")    },
        { TEXT("ReactionAction"),TEXT("X"),     TEXT("X"),    TEXT("Square")   },
        { TEXT("QuickAction"),  TEXT("C"),      TEXT("Y"),    TEXT("Triangle") },
        { TEXT("TriggerBurst"), TEXT("Space"),  TEXT("LB"),   TEXT("L1")       },
        { TEXT("SwitchRowForward"),TEXT("W"),   TEXT("LT"),   TEXT("L2")       },
        { TEXT("SwitchRowBack"),TEXT("S"),      TEXT("RT"),   TEXT("R2")       },
        { TEXT("OpenMenu"),     TEXT("Esc"),    TEXT("Start"),TEXT("Options")  },
        { TEXT("Interact"),     TEXT("E"),      TEXT("A"),    TEXT("Cross")    },
        { TEXT("Skip"),         TEXT("Enter"),  TEXT("A"),    TEXT("Cross")    },
    };

    // Number of rows in the table — computed at compile time.
    constexpr int32 GButtonTableSize = sizeof(GButtonTable) / sizeof(GButtonTable[0]);

} // anonymous namespace


// ─────────────────────────────────────────────────────────────────────────────
// GetButtonLabel
// ─────────────────────────────────────────────────────────────────────────────

FText UVPlatformHookLibrary::GetButtonLabel(const UObject*   WorldContextObject,
                                            const FString&   ActionName,
                                            EVInputDeviceType DeviceType)
{
    // Linear search through the table — 11 entries, negligible cost.
    for (int32 i = 0; i < GButtonTableSize; ++i)
    {
        if (ActionName.Equals(GButtonTable[i].ActionName, ESearchCase::IgnoreCase))
        {
            const TCHAR* LabelStr = nullptr;

            switch (DeviceType)
            {
            case EVInputDeviceType::XboxGamepad:
                LabelStr = GButtonTable[i].Xbox;
                break;
            case EVInputDeviceType::PlayStationGamepad:
                LabelStr = GButtonTable[i].PlayStation;
                break;
            case EVInputDeviceType::KeyboardMouse:
            default:
                LabelStr = GButtonTable[i].KBM;
                break;
            }

            return FText::FromString(FString(LabelStr));
        }
    }

    // Unrecognised action name — log once and return empty text so Blueprint
    // can display a fallback rather than showing a blank or crashing.
    UE_LOG(LogTemp, Warning,
        TEXT("UVPlatformHookLibrary::GetButtonLabel — Unknown action name: '%s'. "
             "Add it to GButtonTable in VPlatformHookLibrary.cpp."),
        *ActionName);

    return FText::GetEmpty();
}


// ─────────────────────────────────────────────────────────────────────────────
// GetShortButtonLabel
// ─────────────────────────────────────────────────────────────────────────────

FText UVPlatformHookLibrary::GetShortButtonLabel(const UObject*   WorldContextObject,
                                                 const FString&   ActionName,
                                                 EVInputDeviceType DeviceType)
{
    // For Valdruun's needs the short label is identical to the full label.
    // This exists as a separate function so Blueprint can distinguish between
    // "Press [A] to Confirm" (full) vs just "[A]" (short) in layout.
    return GetButtonLabel(WorldContextObject, ActionName, DeviceType);
}


// ─────────────────────────────────────────────────────────────────────────────
// IsGamepadActive
// ─────────────────────────────────────────────────────────────────────────────

bool UVPlatformHookLibrary::IsGamepadActive(const UObject* WorldContextObject,
                                            EVInputDeviceType DeviceType)
{
    return (DeviceType == EVInputDeviceType::XboxGamepad ||
            DeviceType == EVInputDeviceType::PlayStationGamepad);
}
