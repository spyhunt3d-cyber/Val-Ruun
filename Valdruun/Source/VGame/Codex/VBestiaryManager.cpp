#include "VBestiaryManager.h"

// SaveGame header for the save/load API.
// VBestiarySaveData is defined in VValdruunSaveGame.h (Phase 22 addition).
#include "Save/VValdruunSaveGame.h"

// UE5 logging.
#include "Misc/CoreMiscDefines.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVBestiaryManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Build the EnemyID → UVBestiaryData* lookup map from the designer-assigned array.
    // This map is used by all query functions for O(1) access instead of linear scans.
    for (UVBestiaryData* Entry : BestiaryDataAssets)
    {
        // Skip null entries that happen if the designer left a slot empty.
        if (!Entry)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVBestiaryManager::Initialize  -  Null entry found in BestiaryDataAssets. "
                     "Fix: remove the empty slot or assign a DA_Bestiary_ asset."));
            continue;
        }

        // Skip entries whose EnemyDataRef was not assigned  -  they can't be identified.
        if (!Entry->EnemyDataRef)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVBestiaryManager::Initialize  -  Entry '%s' has no EnemyDataRef assigned. "
                     "This entry will not appear in the bestiary. "
                     "Fix: assign a DA_Enemy_ asset to the EnemyDataRef field."),
                *GetNameSafe(Entry));
            continue;
        }

        FName ID = Entry->EnemyDataRef->EnemyID;

        // Warn about duplicate IDs  -  only one entry per enemy type is supported.
        if (EntryMap.Contains(ID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVBestiaryManager::Initialize  -  Duplicate EnemyID '%s' in BestiaryDataAssets. "
                     "Keeping the first entry, skipping the duplicate. "
                     "Fix: each enemy type must have exactly one DA_Bestiary_ asset."),
                *ID.ToString());
            continue;
        }

        EntryMap.Add(ID, Entry);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVBestiaryManager::Initialize  -  Registered %d bestiary entries."),
        EntryMap.Num());
}

void UVBestiaryManager::Deinitialize()
{
    Super::Deinitialize();
    // Entry map is cleared by GC  -  no manual cleanup needed.
}


// =============================================================================
// NOTIFICATION API
// =============================================================================

void UVBestiaryManager::NotifyEnemyEncountered(FName EnemyID)
{
    // Quietly ignore None IDs  -  enemies without valid data assets call this
    // too (they've already logged errors in BeginPlay).
    if (EnemyID.IsNone())
    {
        return;
    }

    // If this enemy is already unlocked, do nothing  -  this is the common case
    // (every subsequent spawn of the same enemy type fires this too).
    if (UnlockedEntries.Contains(EnemyID))
    {
        return;
    }

    // First encounter! Unlock the bestiary entry.
    UnlockedEntries.Add(EnemyID);

    UE_LOG(LogTemp, Log,
        TEXT("UVBestiaryManager::NotifyEnemyEncountered  -  First encounter with '%s'. "
             "Bestiary entry unlocked."),
        *EnemyID.ToString());

    // Broadcast the unlock event so VHUD can flash "New Bestiary Entry!" and
    // VBestiaryWidget can refresh its grid if it is currently open.
    OnEntryUnlocked.Broadcast(EnemyID);
}

void UVBestiaryManager::NotifyEnemyDefeated(FName EnemyID)
{
    // Quietly ignore None IDs.
    if (EnemyID.IsNone())
    {
        return;
    }

    // Increment the defeat count for this enemy type.
    // FindOrAdd returns 0 for new keys, so the first defeat sets count to 1.
    int32& Count = DefeatCountMap.FindOrAdd(EnemyID);
    Count++;

    // Verbose logging  -  don't spam the output log every kill.
    UE_LOG(LogTemp, Verbose,
        TEXT("UVBestiaryManager::NotifyEnemyDefeated  -  '%s' defeated (total: %d)."),
        *EnemyID.ToString(),
        Count);
}


// =============================================================================
// QUERY API
// =============================================================================

bool UVBestiaryManager::IsEntryUnlocked(FName EnemyID) const
{
    // NAME_None is never unlocked.
    if (EnemyID.IsNone())
    {
        return false;
    }
    return UnlockedEntries.Contains(EnemyID);
}

int32 UVBestiaryManager::GetDefeatCount(FName EnemyID) const
{
    if (EnemyID.IsNone())
    {
        return 0;
    }

    const int32* CountPtr = DefeatCountMap.Find(EnemyID);
    // Return 0 if the enemy has never been defeated (key not yet in map).
    return CountPtr ? *CountPtr : 0;
}

TArray<UVBestiaryData*> UVBestiaryManager::GetAllEntries() const
{
    // Collect all registered entries in the order they appear in BestiaryDataAssets.
    // This preserves the designer's intended sort order (tier, then story order).
    TArray<UVBestiaryData*> Result;
    Result.Reserve(BestiaryDataAssets.Num());

    for (UVBestiaryData* Entry : BestiaryDataAssets)
    {
        if (Entry && Entry->EnemyDataRef)
        {
            Result.Add(Entry);
        }
    }

    return Result;
}

TArray<UVBestiaryData*> UVBestiaryManager::GetUnlockedEntries() const
{
    TArray<UVBestiaryData*> Result;

    for (UVBestiaryData* Entry : BestiaryDataAssets)
    {
        if (!Entry || !Entry->EnemyDataRef)
        {
            continue;
        }

        // Only include entries the player has actually seen an enemy of.
        if (UnlockedEntries.Contains(Entry->EnemyDataRef->EnemyID))
        {
            Result.Add(Entry);
        }
    }

    return Result;
}

TArray<UVBestiaryData*> UVBestiaryManager::GetFilteredEntries(
    EVEnemyTier TierFilter,
    FName KingdomFilter,
    EVElementType ElementFilter,
    bool bUnlockedOnly) const
{
    TArray<UVBestiaryData*> Result;

    // Sentinel values that mean "no filter applied for this criterion".
    // EVEnemyTier::EX is the highest valid tier  -  using the uint8 max (255) as sentinel
    // would be out of enum range, so we use a bool flag approach instead.
    // The widget passes these values when a filter tab is set to "All".
    //
    // Convention agreed with VBestiaryWidget:
    //   TierFilter    = EVEnemyTier::EX with bFilterByTier=false → skip tier check
    //   KingdomFilter = NAME_None                                → skip kingdom check
    //   ElementFilter = EVElementType::None                      → skip element check
    // We receive a single EVEnemyTier value, so we check if KingdomFilter and
    // ElementFilter are at their "no filter" sentinels directly.

    for (UVBestiaryData* Entry : BestiaryDataAssets)
    {
        if (!Entry || !Entry->EnemyDataRef)
        {
            continue;
        }

        UVEnemyData* EnemyData = Entry->EnemyDataRef.Get();
        FName ID = EnemyData->EnemyID;

        // ── Filter: unlocked only ─────────────────────────────────────────
        if (bUnlockedOnly && !UnlockedEntries.Contains(ID))
        {
            continue;
        }

        // ── Filter: by tier ───────────────────────────────────────────────
        // Caller passes the EX tier as "no filter" since EX covers everything
        // on a "view all" tab. If caller wants ONLY EX enemies they must also
        // pass a kingdom or element filter to disambiguate  -  or the widget
        // provides separate "filter active" bool params in future refactor.
        // For now: skip tier filter when TierFilter == EVEnemyTier::EX and
        // no other discriminating filters are set.
        //
        // Simpler approach used here: the widget sends a valid tier value when
        // filtering is active; it sends EVEnemyTier::EX (the last enum value)
        // ONLY on the "All" tab. This matches how AchievementManager uses
        // EVAchievementCategory as its filter sentinel.
        bool bTierFilterActive = (TierFilter != EVEnemyTier::EX);
        if (bTierFilterActive && EnemyData->Tier != TierFilter)
        {
            continue;
        }

        // ── Filter: by kingdom ────────────────────────────────────────────
        // Skip the kingdom check when KingdomFilter is NAME_None.
        if (!KingdomFilter.IsNone())
        {
            // The entry must list this kingdom in its KingdomIDs array.
            if (!Entry->KingdomIDs.Contains(KingdomFilter))
            {
                continue;
            }
        }

        // ── Filter: by primary element ────────────────────────────────────
        // Skip the element check when ElementFilter is EVElementType::None.
        if (ElementFilter != EVElementType::None)
        {
            if (EnemyData->PrimaryElement != ElementFilter)
            {
                continue;
            }
        }

        Result.Add(Entry);
    }

    return Result;
}

UVBestiaryData* UVBestiaryManager::GetEntryByID(FName EnemyID) const
{
    if (EnemyID.IsNone())
    {
        return nullptr;
    }

    TObjectPtr<UVBestiaryData> const* Found = EntryMap.Find(EnemyID);
    if (!Found)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBestiaryManager::GetEntryByID  -  No bestiary entry registered for EnemyID '%s'. "
                 "Fix: add a DA_Bestiary_%s asset to BP_VBestiaryManager's BestiaryDataAssets."),
            *EnemyID.ToString(),
            *EnemyID.ToString());
        return nullptr;
    }

    return Found->Get();
}

int32 UVBestiaryManager::GetTotalEntryCount() const
{
    return EntryMap.Num();
}

int32 UVBestiaryManager::GetUnlockedEntryCount() const
{
    return UnlockedEntries.Num();
}


// =============================================================================
// SAVE / LOAD
// =============================================================================

void UVBestiaryManager::SaveToSaveGame(UVValdruunSaveGame* SaveGame) const
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVBestiaryManager::SaveToSaveGame  -  SaveGame is null. Bestiary progress NOT saved."));
        return;
    }

    // Copy the unlocked set into the save data array.
    SaveGame->BestiaryData.UnlockedEnemyIDs = UnlockedEntries.Array();

    // Copy the defeat count map verbatim.
    SaveGame->BestiaryData.DefeatCounts = DefeatCountMap;

    UE_LOG(LogTemp, Log,
        TEXT("UVBestiaryManager::SaveToSaveGame  -  Saved %d unlocked entries, %d defeat count entries."),
        SaveGame->BestiaryData.UnlockedEnemyIDs.Num(),
        SaveGame->BestiaryData.DefeatCounts.Num());
}

void UVBestiaryManager::LoadFromSaveGame(const UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVBestiaryManager::LoadFromSaveGame  -  SaveGame is null. Bestiary progress NOT restored."));
        return;
    }

    // Restore unlocked entries from the save data. Use a TSet for O(1) lookups.
    UnlockedEntries.Empty();
    for (const FName& ID : SaveGame->BestiaryData.UnlockedEnemyIDs)
    {
        UnlockedEntries.Add(ID);
    }

    // Restore defeat counts.
    DefeatCountMap = SaveGame->BestiaryData.DefeatCounts;

    // Do NOT re-fire OnEntryUnlocked for restored entries  -  the player has
    // already seen those unlock notifications in previous sessions.

    UE_LOG(LogTemp, Log,
        TEXT("UVBestiaryManager::LoadFromSaveGame  -  Restored %d unlocked entries, %d defeat count entries."),
        UnlockedEntries.Num(),
        DefeatCountMap.Num());
}
