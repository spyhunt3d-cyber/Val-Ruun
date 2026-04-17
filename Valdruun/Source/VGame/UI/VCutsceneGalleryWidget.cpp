#include "UI/VCutsceneGalleryWidget.h"
#include "Cinematics/VCinematicManager.h"
#include "Cinematics/VCinematicData.h"
#include "Quests/VQuestManager.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVCutsceneGalleryWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the cinematic manager and bind the playback-finished delegate so
    // the gallery can reappear automatically after a scene ends.
    if (UGameInstance* GI = GetGameInstance())
    {
        CachedCinematicManager = GI->GetSubsystem<UVCinematicManager>();
        if (CachedCinematicManager)
        {
            CachedCinematicManager->OnCinematicEnded.AddDynamic(
                this, &UVCutsceneGalleryWidget::HandleCinematicFinished);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VCutsceneGalleryWidget::NativeConstruct — "
                     "VCinematicManager not found. Gallery playback will not function."));
        }
    }

    // Populate the gallery on first construct so Blueprint finds data immediately.
    RefreshGallery();
}

void UVCutsceneGalleryWidget::NativeDestruct()
{
    if (CachedCinematicManager)
    {
        CachedCinematicManager->OnCinematicEnded.RemoveDynamic(
            this, &UVCutsceneGalleryWidget::HandleCinematicFinished);
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVCutsceneGalleryWidget::RefreshGallery()
{
    BuildEntryList();
    SetActiveCategory(ActiveCategory);  // Re-apply current filter + fire OnGalleryListReady.
}

void UVCutsceneGalleryWidget::SetActiveCategory(EVGalleryCategory Category)
{
    ActiveCategory = Category;

    // Build the filtered subset for Blueprint.
    TArray<FVGalleryEntry> Filtered;
    Filtered.Reserve(AllEntries.Num());

    for (const FVGalleryEntry& Entry : AllEntries)
    {
        if (Entry.Category == Category)
        {
            Filtered.Add(Entry);
        }
    }

    // Locked entries sort to the back so players can see what they haven't found.
    Filtered.Sort([](const FVGalleryEntry& A, const FVGalleryEntry& B)
    {
        // Unlocked before locked.
        if (A.bIsUnlocked != B.bIsUnlocked)
        {
            return A.bIsUnlocked > B.bIsUnlocked;
        }
        // Within same unlock state, preserve declaration order via stable name compare.
        return A.SceneID.LexicalLess(B.SceneID);
    });

    OnGalleryListReady(Filtered);
}

void UVCutsceneGalleryWidget::PlaySelectedScene(FName SceneID)
{
    if (SceneID.IsNone() || !CachedCinematicManager)
    {
        return;
    }

    // Confirm the scene is unlocked before playing — this is a client-side
    // safeguard; Blueprint should already hide locked slot interaction.
    if (!IsSceneUnlocked(SceneID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VCutsceneGalleryWidget::PlaySelectedScene — "
                 "attempted to play locked scene '%s'. Ignoring."),
            *SceneID.ToString());
        return;
    }

    ActiveSceneID = SceneID;

    // Notify Blueprint so it can hide the gallery before the scene starts.
    OnScenePlaybackStarted(SceneID);

    CachedCinematicManager->PlaySceneByID(SceneID);
}

int32 UVCutsceneGalleryWidget::GetUnlockedCountForCategory(EVGalleryCategory Category) const
{
    int32 Count = 0;
    for (const FVGalleryEntry& Entry : AllEntries)
    {
        if (Entry.Category == Category && Entry.bIsUnlocked)
        {
            ++Count;
        }
    }
    return Count;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL
// ─────────────────────────────────────────────────────────────────────────────

void UVCutsceneGalleryWidget::BuildEntryList()
{
    AllEntries.Empty();

    if (!CachedCinematicManager)
    {
        return;
    }

    // Ask VCinematicManager for all registered scene data assets.
    const TArray<TObjectPtr<UVCinematicData>>& AllScenes = CachedCinematicManager->GetRegisteredGalleryScenes();
    AllEntries.Reserve(AllScenes.Num());

    for (const UVCinematicData* SceneData : AllScenes)
    {
        if (!SceneData)
        {
            continue;
        }

        // Skip cinematics not intended for the gallery (no DisplayTitle set).
        if (SceneData->DisplayTitle.IsEmpty())
        {
            continue;
        }

        FVGalleryEntry Entry;
        Entry.SceneID          = SceneData->CinematicID;
        Entry.DisplayTitle     = SceneData->DisplayTitle;
        Entry.Category         = SceneData->GalleryCategory;
        Entry.bIsUnlocked      = IsSceneUnlocked(SceneData->CinematicID);
        Entry.ThumbnailTexture = SceneData->GalleryThumbnail;

        AllEntries.Add(Entry);
    }
}

bool UVCutsceneGalleryWidget::IsSceneUnlocked(FName SceneID) const
{
    // Scene unlock is tracked as a flag: "scene_<SceneID>_seen" = 1.
    // This reuses the existing VQuestManager flag system — no new persistence
    // infrastructure needed.
    if (SceneID.IsNone())
    {
        return false;
    }

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return false;
    }

    UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>();
    if (!QuestMgr)
    {
        return false;
    }

    // Build the flag name: "scene_ThroneRoomReveal_seen"
    const FName UnlockFlag = FName(*FString::Printf(TEXT("scene_%s_seen"), *SceneID.ToString()));
    return QuestMgr->GetFlag(UnlockFlag) != 0;
}

void UVCutsceneGalleryWidget::HandleCinematicFinished(FName CinematicID, bool /*bWasSkipped*/)
{
    if (CinematicID != ActiveSceneID)
    {
        // A different scene finished (e.g. triggered from elsewhere) — ignore it.
        return;
    }

    ActiveSceneID = NAME_None;

    // Tell Blueprint the gallery should reappear.
    OnScenePlaybackFinished();
}
