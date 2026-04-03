#include "VValdruunSaveGame.h"
#include "VGameConstants.h"

// USaveGame has no logic of its own  -  UE5's serialization system handles
// everything automatically via the UPROPERTY() fields on the header.
// This constructor sets safe defaults for any field that needs a non-zero start.

UVValdruunSaveGame::UVValdruunSaveGame()
{
    // Default difficulty: The Unveiled (Normal).
    // Overwritten immediately when a real save is loaded or a new game begins.
    Difficulty = EVDifficulty::Unveiled;

    // Waystone defaults match VGameConstants  -  safe fallback if WorldData is blank.
    WorldData.CurrentWaystoneCharges = ValdruunConstants::WaystoneChargesDefault;
    WorldData.MaxWaystoneCharges     = ValdruunConstants::WaystoneChargesDefault;

    // Start of Day (normalized 0.333 = ~8AM in-game).
    // Most saves will overwrite this with the actual time, but new-game saves
    // from the tutorial start here.
    WorldData.TimeOfDay = ValdruunConstants::DayStartTime;

    UE_LOG(LogTemp, Verbose,
        TEXT("UVValdruunSaveGame: Constructed with safe defaults. "
             "All fields will be overwritten by VSaveManager before saving, "
             "or populated by UE5 deserialization on load."));
}
