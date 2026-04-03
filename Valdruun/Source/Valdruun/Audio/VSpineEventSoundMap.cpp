#include "VSpineEventSoundMap.h"

// For FMath::RandRange  -  used to pick random sounds and compute pitch variance.
#include "Math/UnrealMathUtility.h"

// Logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpineSound, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// LOOKUP HELPERS
// ─────────────────────────────────────────────────────────────────────────────

const FVSpineEventSoundEntry* UVSpineEventSoundMap::FindEntry(const FString& SpineEventName) const
{
    // Walk the entries array and return a pointer to the first matching entry.
    // The array is intentionally kept small (8–12 entries per character) so
    // linear search is fast enough  -  no TMap overhead needed.
    for (const FVSpineEventSoundEntry& Entry : EventSoundEntries)
    {
        if (Entry.SpineEventName == SpineEventName)
        {
            return &Entry;
        }
    }

    // No matching entry  -  caller should fall back to default behavior or silence.
    return nullptr;
}

USoundBase* UVSpineEventSoundMap::PickRandomSound(const FVSpineEventSoundEntry& Entry)
{
    // Build a temporary list of non-null sound assets to pick from.
    // Null entries in the array are legal (an artist may have left a slot empty)
    // and must be skipped so we never return a null sound accidentally.
    TArray<USoundBase*> ValidSounds;
    ValidSounds.Reserve(Entry.SoundAssets.Num());

    for (TObjectPtr<USoundBase> Asset : Entry.SoundAssets)
    {
        if (Asset != nullptr)
        {
            ValidSounds.Add(Asset);
        }
    }

    if (ValidSounds.Num() == 0)
    {
        // No valid sounds to pick from. Caller should handle silence gracefully.
        UE_LOG(LogSpineSound, Warning,
            TEXT("UVSpineEventSoundMap::PickRandomSound: Entry '%s' has no valid sound assets."),
            *Entry.SpineEventName);
        return nullptr;
    }

    // Pick a uniformly random index from the valid set.
    // This is what prevents the "machine gun" effect on repeated events like footsteps.
    const int32 PickedIndex = FMath::RandRange(0, ValidSounds.Num() - 1);
    return ValidSounds[PickedIndex];
}

USoundBase* UVSpineEventSoundMap::PickSoundForSurface(const FVSpineEventSoundEntry& Entry,
                                                       FName SurfaceName)
{
    // First, check if a surface-specific override exists for this surface name.
    // This is only meaningful for footstep-type events (e.g. "footstep")  -  for other
    // events, SurfaceVariants will be empty and we fall straight through to PickRandomSound.
    if (SurfaceName != NAME_None)
    {
        const TObjectPtr<USoundBase>* FoundSound = Entry.SurfaceVariants.Find(SurfaceName);
        if (FoundSound != nullptr && *FoundSound != nullptr)
        {
            // Surface-specific override found  -  use it.
            return FoundSound->Get();
        }
    }

    // No surface override  -  fall back to the random pool.
    return PickRandomSound(Entry);
}

float UVSpineEventSoundMap::GetRandomizedPitch(const FVSpineEventSoundEntry& Entry)
{
    // If there's no variance configured, return the neutral pitch of 1.0 immediately.
    // This avoids a needless random call and keeps pitch consistent for sounds that
    // must be tonally stable (e.g. "level_up" chimes, cutscene stings).
    if (Entry.PitchVariance <= 0.0f)
    {
        return 1.0f;
    }

    // Compute a random offset in the range [-PitchVariance, +PitchVariance] and
    // add it to the neutral pitch of 1.0.
    // e.g. PitchVariance=0.05 → final pitch in [0.95, 1.05], which sounds natural
    //      on repeated footsteps without drifting far from the authored tone.
    const float Offset = FMath::RandRange(-Entry.PitchVariance, Entry.PitchVariance);
    return 1.0f + Offset;
}
