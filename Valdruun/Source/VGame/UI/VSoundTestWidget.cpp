#include "UI/VSoundTestWidget.h"
#include "Audio/VAudioManager.h"
#include "Save/VSaveManager.h"
#include "Save/VValdruunSaveGame.h"

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVSoundTestWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (UGameInstance* GI = GetGameInstance())
    {
        CachedAudioManager = GI->GetSubsystem<UVAudioManager>();
        if (!CachedAudioManager)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VSoundTestWidget::NativeConstruct — "
                     "VAudioManager not found. Playback will not function."));
        }
    }

    RefreshTrackList();
}

void UVSoundTestWidget::NativeDestruct()
{
    // If the player closes the widget while a track is playing, restore world
    // music so the game is not left in silence.
    if (!ActiveTrackID.IsNone())
    {
        StopTrack();
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// STATIC UNLOCK ENTRY POINT
// ─────────────────────────────────────────────────────────────────────────────

void UVSoundTestWidget::UnlockTrack(UObject* World, FName TrackID, FName ZoneID)
{
    if (!World || TrackID.IsNone())
    {
        return;
    }

    UGameInstance* GI = World->GetWorld()
        ? World->GetWorld()->GetGameInstance()
        : nullptr;

    if (!GI)
    {
        return;
    }

    UVSaveManager* SaveMgr = GI->GetSubsystem<UVSaveManager>();
    if (!SaveMgr)
    {
        return;
    }

    // Read the current save, update the SoundTestData block, write back.
    FVProtagonistSaveData& ProtagData = SaveMgr->GetMutableProtagonistSaveData();
    FVSoundTestSaveData&   SoundData  = ProtagData.SoundTestData;

    // Idempotent — ignore if already unlocked.
    if (SoundData.UnlockedTrackIDs.Contains(TrackID))
    {
        return;
    }

    SoundData.UnlockedTrackIDs.Add(TrackID);
    SoundData.TrackFirstHeardZone.Add(TrackID, ZoneID);

    // Mark the save dirty so the next auto-save or manual save persists the unlock.
    SaveMgr->MarkSaveDirty();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVSoundTestWidget::RefreshTrackList()
{
    if (!CachedAudioManager)
    {
        return;
    }

    // Get unlock state from save data.
    UVSaveManager* SaveMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVSaveManager>()
        : nullptr;

    const FVSoundTestSaveData* SoundData = SaveMgr
        ? &SaveMgr->GetProtagonistSaveData().SoundTestData
        : nullptr;

    // Build entry list from every registered track in VAudioManager.
    TArray<FVSoundTestEntry> Entries;
    const TArray<FName>& AllTrackIDs = CachedAudioManager->GetAllMusicTrackIDs();
    Entries.Reserve(AllTrackIDs.Num());

    for (const FName& TrackID : AllTrackIDs)
    {
        FVSoundTestEntry Entry;
        Entry.TrackID   = TrackID;
        Entry.bIsUnlocked = SoundData && SoundData->UnlockedTrackIDs.Contains(TrackID);

        if (Entry.bIsUnlocked)
        {
            Entry.DisplayTitle   = CachedAudioManager->GetTrackDisplayTitle(TrackID);
            Entry.FlavorText     = CachedAudioManager->GetTrackFlavorText(TrackID);
            Entry.FirstHeardZoneID = SoundData
                ? SoundData->TrackFirstHeardZone.FindRef(TrackID)
                : NAME_None;
        }
        else
        {
            // Locked tracks show placeholder text — the title is revealed on unlock.
            Entry.DisplayTitle = NSLOCTEXT("VSoundTest", "LockedTrack", "???");
            Entry.FlavorText   = NSLOCTEXT("VSoundTest", "LockedFlavorText",
                "Discover this track in the world to unlock it.");
        }

        Entries.Add(Entry);
    }

    // Unlocked tracks first, locked tracks at the bottom.
    Entries.Sort([](const FVSoundTestEntry& A, const FVSoundTestEntry& B)
    {
        if (A.bIsUnlocked != B.bIsUnlocked)
        {
            return A.bIsUnlocked > B.bIsUnlocked;
        }
        return A.TrackID.LexicalLess(B.TrackID);
    });

    OnTrackListReady(Entries);
}

void UVSoundTestWidget::PlayTrack(FName TrackID)
{
    if (TrackID.IsNone() || !CachedAudioManager)
    {
        return;
    }

    // Guard: only unlocked tracks can be played.
    UVSaveManager* SaveMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVSaveManager>()
        : nullptr;

    if (SaveMgr)
    {
        const FVSoundTestSaveData& SoundData = SaveMgr->GetProtagonistSaveData().SoundTestData;
        if (!SoundData.UnlockedTrackIDs.Contains(TrackID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VSoundTestWidget::PlayTrack — '%s' is locked. Ignoring."),
                *TrackID.ToString());
            return;
        }
    }

    // If a track is already playing, stop it first.
    if (!ActiveTrackID.IsNone())
    {
        StopTrack();
    }

    // Remember which world track was playing so we can restore it on StopTrack().
    PreviewPreviousTrackID = CachedAudioManager->GetCurrentMusicTrackID();

    ActiveTrackID = TrackID;
    CachedAudioManager->PlayMusicTrack(TrackID);

    OnTrackStarted(TrackID);
}

void UVSoundTestWidget::StopTrack()
{
    if (ActiveTrackID.IsNone() || !CachedAudioManager)
    {
        return;
    }

    ActiveTrackID = NAME_None;

    // Restore world music — if there was a prior world track, resume it.
    // Otherwise, stop music entirely (world will restart it on next area change).
    if (!PreviewPreviousTrackID.IsNone())
    {
        CachedAudioManager->PlayMusicTrack(PreviewPreviousTrackID);
        PreviewPreviousTrackID = NAME_None;
    }
    else
    {
        CachedAudioManager->StopMusic();
    }

    OnTrackStopped();
}

int32 UVSoundTestWidget::GetUnlockedTrackCount() const
{
    UVSaveManager* SaveMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVSaveManager>()
        : nullptr;

    if (!SaveMgr)
    {
        return 0;
    }

    return SaveMgr->GetProtagonistSaveData().SoundTestData.UnlockedTrackIDs.Num();
}

int32 UVSoundTestWidget::GetTotalTrackCount() const
{
    if (!CachedAudioManager)
    {
        return 0;
    }

    return CachedAudioManager->GetAllMusicTrackIDs().Num();
}
