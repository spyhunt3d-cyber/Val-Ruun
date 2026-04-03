#include "UI/VMapIconData.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVMapIconData  -  Icon Lookup
// ─────────────────────────────────────────────────────────────────────────────

FVMapIconEntry UVMapIconData::GetIconEntry(EVMapIconType IconType) const
{
    // Cast the enum to uint8 for the TMap lookup.
    const uint8 Key = static_cast<uint8>(IconType);

    if (const FVMapIconEntry* Entry = IconEntries.Find(Key))
    {
        return *Entry;
    }

    // Icon not assigned in the DataAsset  -  log so the artist can fix it.
    // This is a Warning, not an Error, because missing icons silently render nothing
    // rather than crashing (handled by Blueprint nullchecking IconTexture).
    UE_LOG(LogTemp, Warning,
        TEXT("UVMapIconData::GetIconEntry  -  No icon entry found for icon type %d. "
             "Assign all icon entries in DA_MapIconData."),
        static_cast<int32>(IconType));

    // Return a default-constructed entry (null texture, white tint, scale 1.0).
    // Blueprint should check IconTexture != null before rendering.
    return FVMapIconEntry();
}


// ─────────────────────────────────────────────────────────────────────────────
// UVMapIconData  -  Kingdom Tint Lookup
// ─────────────────────────────────────────────────────────────────────────────

FLinearColor UVMapIconData::GetKingdomTint(FName KingdomID) const
{
    // Look up the pre-authored tint for this kingdom.
    if (const FLinearColor* Tint = KingdomTints.Find(KingdomID))
    {
        return *Tint;
    }

    // Kingdom not in the map  -  can happen during development when zone IDs
    // aren't yet populated, or for the tutorial area before kingdom assignment.
    // Return the default slate-blue panel color rather than plain black.
    UE_LOG(LogTemp, Verbose,
        TEXT("UVMapIconData::GetKingdomTint  -  No tint found for kingdom '%s'. "
             "Using DefaultTint. Assign all 9 kingdom tints in DA_MapIconData."),
        *KingdomID.ToString());

    return DefaultTint;
}
