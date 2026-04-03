#include "VCodexManager.h"

// Systems we bind delegates from at Initialize().
#include "Quests/VQuestManager.h"
#include "Companions/VCompanionManager.h"

// Save game  -  FVCodexSaveData defined here.
#include "Save/VValdruunSaveGame.h"

// Sorting.
#include "Algo/Sort.h"

// UE5 helper for reaching subsystems.
#include "Engine/GameInstance.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVCodexManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // ── Step 1: Build EntryMap and ConditionToEntriesMap from designer-assigned assets ──
    // Same initialization pattern as VBestiaryManager::Initialize().
    for (UVCodexData* Entry : CodexDataAssets)
    {
        if (!Entry)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCodexManager::Initialize  -  null entry in CodexDataAssets. "
                     "Fix: all DA_Codex_* assets must be assigned in BP_VCodexManager."));
            continue;
        }

        if (Entry->EntryID.IsNone())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCodexManager::Initialize  -  '%s' has no EntryID. "
                     "Fix: set a unique FName on EntryID."),
                *Entry->GetName());
            continue;
        }

        if (EntryMap.Contains(Entry->EntryID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCodexManager::Initialize  -  duplicate EntryID '%s' on '%s'. Skipping."),
                *Entry->EntryID.ToString(), *Entry->GetName());
            continue;
        }

        if (Entry->UnlockCondition.IsNone())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCodexManager::Initialize  -  entry '%s' has no UnlockCondition. "
                     "It can only be unlocked via manual UnlockEntry() call."),
                *Entry->EntryID.ToString());
        }

        EntryMap.Add(Entry->EntryID, Entry);

        // Add to the reverse index so HandleFlagChanged() and HandleCompanionRecruited()
        // can find all affected entries in O(1) without scanning EntryMap.
        if (!Entry->UnlockCondition.IsNone())
        {
            ConditionToEntriesMap.FindOrAdd(Entry->UnlockCondition).Add(Entry->EntryID);
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVCodexManager::Initialize  -  registered %d Codex entries."),
        EntryMap.Num());

    // ── Step 2: Build CategoryMap from designer-assigned category assets ──
    for (UVCodexCategoryData* CatData : CategoryDataAssets)
    {
        if (!CatData)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCodexManager::Initialize  -  null entry in CategoryDataAssets. "
                     "Fix: all 9 DA_CodexCat_* assets must be assigned in BP_VCodexManager."));
            continue;
        }

        const uint8 CatKey = static_cast<uint8>(CatData->Category);
        if (CategoryMap.Contains(CatKey))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCodexManager::Initialize  -  duplicate category '%s' in CategoryDataAssets. Skipping."),
                *CatData->GetName());
            continue;
        }

        CategoryMap.Add(CatKey, CatData);
    }

    // ── Step 3: Bind to VQuestManager::OnDecisionFlagChanged ──
    // When any quest flag changes to a non-zero value, HandleFlagChanged() will
    // look up affected entries via ConditionToEntriesMap and unlock them.
    // This covers kingdoms, races, religions, magic, Seraphveil progression,
    // Vethran Age (Memory Stone SetsFlag), Nullrift events, and Archon defeats.
    UGameInstance* GI = GetGameInstance();
    UVQuestManager* QuestMgr = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;
    if (QuestMgr)
    {
        QuestMgr->OnDecisionFlagChanged.AddDynamic(this, &UVCodexManager::HandleFlagChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCodexManager::Initialize  -  VQuestManager not found. "
                 "Flag-based Codex unlocking will not function."));
    }

    // ── Step 4: Bind to VCompanionManager::OnCompanionRecruited ──
    // Companion lore entries use the CompanionID as their UnlockCondition.
    // When a companion is recruited, HandleCompanionRecruited() looks up entries
    // whose UnlockCondition == CompanionID and unlocks them.
    UVCompanionManager* CompMgr = GI ? GI->GetSubsystem<UVCompanionManager>() : nullptr;
    if (CompMgr)
    {
        CompMgr->OnCompanionRecruited.AddDynamic(this, &UVCodexManager::HandleCompanionRecruited);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCodexManager::Initialize  -  VCompanionManager not found. "
                 "Companion Codex entries will not auto-unlock on recruitment."));
    }
}

void UVCodexManager::Deinitialize()
{
    // Unbind delegates before the subsystem is destroyed.
    // Unbinding from a null subsystem is a no-op (safe).
    UGameInstance* GI = GetGameInstance();

    UVQuestManager* QuestMgr = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;
    if (QuestMgr)
    {
        QuestMgr->OnDecisionFlagChanged.RemoveDynamic(this, &UVCodexManager::HandleFlagChanged);
    }

    UVCompanionManager* CompMgr = GI ? GI->GetSubsystem<UVCompanionManager>() : nullptr;
    if (CompMgr)
    {
        CompMgr->OnCompanionRecruited.RemoveDynamic(this, &UVCodexManager::HandleCompanionRecruited);
    }

    Super::Deinitialize();
}


// =============================================================================
// MANUAL UNLOCK
// =============================================================================

void UVCodexManager::UnlockEntry(FName EntryID)
{
    // De-duplicate  -  do nothing if already unlocked.
    if (UnlockedEntries.Contains(EntryID))
    {
        return;
    }

    // Validate the entry exists.
    if (!EntryMap.Contains(EntryID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCodexManager::UnlockEntry  -  EntryID '%s' is not registered. "
                 "Fix: assign the DA_Codex_* asset to BP_VCodexManager::CodexDataAssets."),
            *EntryID.ToString());
        return;
    }

    UnlockedEntries.Add(EntryID);
    OnEntryUnlocked.Broadcast(EntryID);

    UE_LOG(LogTemp, Log,
        TEXT("UVCodexManager::UnlockEntry  -  unlocked '%s'. Total unlocked: %d."),
        *EntryID.ToString(),
        UnlockedEntries.Num());
}


// =============================================================================
// QUERY API
// =============================================================================

bool UVCodexManager::IsEntryUnlocked(FName EntryID) const
{
    return UnlockedEntries.Contains(EntryID);
}

UVCodexData* UVCodexManager::GetEntryByID(FName EntryID) const
{
    const TObjectPtr<UVCodexData>* Found = EntryMap.Find(EntryID);
    if (!Found || !(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCodexManager::GetEntryByID  -  EntryID '%s' not found."),
            *EntryID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVCodexData*> UVCodexManager::GetEntriesByCategory(EVCodexCategory Category) const
{
    TArray<UVCodexData*> Result;

    for (const auto& Pair : EntryMap)
    {
        UVCodexData* Entry = Pair.Value;
        if (!Entry || Entry->Category != Category)
        {
            continue;
        }

        // Secret entries are excluded from the list until unlocked.
        // Non-secret locked entries ARE included (shown as silhouettes).
        if (Entry->bIsSecret && !UnlockedEntries.Contains(Entry->EntryID))
        {
            continue;
        }

        Result.Add(Entry);
    }

    // Sort alphabetically by Title for consistent widget display.
    Algo::Sort(Result, [](const UVCodexData* A, const UVCodexData* B)
    {
        return A->Title.ToString() < B->Title.ToString();
    });

    return Result;
}

TArray<UVCodexData*> UVCodexManager::GetUnlockedEntriesByCategory(EVCodexCategory Category) const
{
    TArray<UVCodexData*> Result;

    for (const auto& Pair : EntryMap)
    {
        UVCodexData* Entry = Pair.Value;
        if (Entry && Entry->Category == Category && UnlockedEntries.Contains(Entry->EntryID))
        {
            Result.Add(Entry);
        }
    }

    Algo::Sort(Result, [](const UVCodexData* A, const UVCodexData* B)
    {
        return A->Title.ToString() < B->Title.ToString();
    });

    return Result;
}

TArray<UVCodexData*> UVCodexManager::SearchEntries(const FString& Keyword) const
{
    // Only search unlocked entries  -  locked content has not been revealed to the player.
    TArray<UVCodexData*> Result;

    if (Keyword.IsEmpty())
    {
        return Result;
    }

    // Convert keyword to lowercase once for case-insensitive comparison.
    const FString KeyLower = Keyword.ToLower();

    for (const auto& Pair : EntryMap)
    {
        UVCodexData* Entry = Pair.Value;
        if (!Entry || !UnlockedEntries.Contains(Entry->EntryID))
        {
            continue;
        }

        // Check if the keyword appears in the title or content (case-insensitive).
        const bool bTitleMatch   = Entry->Title.ToString().ToLower().Contains(KeyLower);
        const bool bContentMatch = Entry->Content.ToString().ToLower().Contains(KeyLower);

        if (bTitleMatch || bContentMatch)
        {
            Result.Add(Entry);
        }
    }

    // Sort search results by category first, then alphabetically within category.
    Algo::Sort(Result, [](const UVCodexData* A, const UVCodexData* B)
    {
        if (A->Category != B->Category)
        {
            return static_cast<uint8>(A->Category) < static_cast<uint8>(B->Category);
        }
        return A->Title.ToString() < B->Title.ToString();
    });

    return Result;
}

UVCodexCategoryData* UVCodexManager::GetCategoryData(EVCodexCategory Category) const
{
    const uint8 Key = static_cast<uint8>(Category);
    const TObjectPtr<UVCodexCategoryData>* Found = CategoryMap.Find(Key);
    if (!Found || !(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCodexManager::GetCategoryData  -  no CategoryData asset assigned for category %d. "
                 "Fix: assign all 9 DA_CodexCat_* assets in BP_VCodexManager::CategoryDataAssets."),
            static_cast<int32>(Category));
        return nullptr;
    }
    return *Found;
}

int32 UVCodexManager::GetCategoryTotalCount(EVCodexCategory Category) const
{
    // Use the designer-declared total from the category data asset.
    // This includes entries that may not yet be registered (some may be added later in
    // development) and gives the player a concrete goal.
    UVCodexCategoryData* CatData = GetCategoryData(Category);
    return CatData ? CatData->TotalEntriesInCategory : 0;
}

int32 UVCodexManager::GetCategoryUnlockedCount(EVCodexCategory Category) const
{
    int32 Count = 0;
    for (const auto& Pair : EntryMap)
    {
        if (Pair.Value && Pair.Value->Category == Category
            && UnlockedEntries.Contains(Pair.Key))
        {
            ++Count;
        }
    }
    return Count;
}

int32 UVCodexManager::GetTotalEntryCount() const
{
    // Total across all 9 categories  -  use designer-declared totals.
    int32 Total = 0;
    for (const auto& Pair : CategoryMap)
    {
        if (Pair.Value)
        {
            Total += Pair.Value->TotalEntriesInCategory;
        }
    }
    return Total;
}

int32 UVCodexManager::GetTotalUnlockedCount() const
{
    return UnlockedEntries.Num();
}


// =============================================================================
// SAVE / LOAD
// =============================================================================

void UVCodexManager::SaveToSaveGame(UVValdruunSaveGame* SaveGame) const
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCodexManager::SaveToSaveGame  -  SaveGame is null. Cannot save Codex progress."));
        return;
    }

    // TSet → TArray for UPROPERTY serialization.
    SaveGame->CodexData.UnlockedEntryIDs.Reset();
    for (const FName& EntryID : UnlockedEntries)
    {
        SaveGame->CodexData.UnlockedEntryIDs.Add(EntryID);
    }
}

void UVCodexManager::LoadFromSaveGame(const UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCodexManager::LoadFromSaveGame  -  SaveGame is null. Cannot restore Codex progress."));
        return;
    }

    // Restore unlocked entries without re-firing OnEntryUnlocked.
    // The player already saw those unlocks before saving  -  re-firing would be misleading.
    UnlockedEntries.Reset();
    for (const FName& EntryID : SaveGame->CodexData.UnlockedEntryIDs)
    {
        UnlockedEntries.Add(EntryID);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVCodexManager::LoadFromSaveGame  -  loaded %d unlocked Codex entries."),
        UnlockedEntries.Num());
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVCodexManager::HandleFlagChanged(FName FlagName, int32 NewValue)
{
    // Only unlock entries when the flag moves to a non-zero value.
    // Flag being set to 0 (cleared) does NOT re-lock entries.
    if (NewValue == 0)
    {
        return;
    }

    // Look up all entries whose UnlockCondition matches this flag name.
    // The ConditionToEntriesMap was built at Initialize() for O(1) lookup.
    const TArray<FName>* AffectedEntries = ConditionToEntriesMap.Find(FlagName);
    if (!AffectedEntries)
    {
        // No Codex entries use this flag  -  common case, no log needed.
        return;
    }

    for (const FName& EntryID : *AffectedEntries)
    {
        UnlockEntry(EntryID);
    }
}

void UVCodexManager::HandleCompanionRecruited(FName CompanionID)
{
    // Companion lore entries use the CompanionID as their UnlockCondition.
    // This reuses the same ConditionToEntriesMap  -  companion IDs were indexed
    // at Initialize() alongside flag names.
    const TArray<FName>* AffectedEntries = ConditionToEntriesMap.Find(CompanionID);
    if (!AffectedEntries)
    {
        // No Codex entries use this companion ID as their unlock condition.
        return;
    }

    for (const FName& EntryID : *AffectedEntries)
    {
        UnlockEntry(EntryID);
    }
}
