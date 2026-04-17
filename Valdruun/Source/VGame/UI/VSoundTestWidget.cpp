#include "UI/VSoundTestWidget.h"
#include "Audio/VAudioManager.h"
#include "Audio/VMusicLayer.h"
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
    // GetSlotSaveData(3) returns the auto-save slot's UObject — we write to it
    // in-place so the next MarkDirty() + auto-save flush persists the unlock.
    UVValdruunSaveGame* SaveSlot = SaveMgr->GetSlotSaveData(3);
    if (!SaveSlot) SaveSlot = SaveMgr->GetSlotSaveData(0);
    if (!SaveSlot)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSoundTestWidget::UnlockTrack — no save slot found, unlock lost."));
        return;
    }

    FVSoundTestSaveData& SoundData = SaveSlot->ProtagonistData.SoundTestData;

    // Idempotent — ignore if already unlocked.
    if (SoundData.UnlockedTrackIDs.Contains(TrackID))
    {
        return;
    }

    SoundData.UnlockedTrackIDs.Add(TrackID);
    SoundData.TrackFirstHeardZone.Add(TrackID, ZoneID);

    // Mark the save dirty so the next auto-save or manual save persists the unlock.
    SaveMgr->MarkDirty();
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

    UVValdruunSaveGame* SaveSlot = SaveMgr ? SaveMgr->GetSlotSaveData(3) : nullptr;
    if (!SaveSlot && SaveMgr) SaveSlot = SaveMgr->GetSlotSaveData(0);

    const FVSoundTestSaveData* SoundData = SaveSlot
        ? &SaveSlot->ProtagonistData.SoundTestData
        : nullptr;

    // Build entry list from every registered regional music asset.
    // Each region's KingdomID is treated as the TrackID — the Sound Test plays
    // the ambient (Layer 1) track for the selected kingdom.
    TArray<FVSoundTestEntry> Entries;
    Entries.Reserve(CachedAudioManager->AllRegionalMusicData.Num());

    for (const TObjectPtr<UVRegionalMusicData>& RegionalData : CachedAudioManager->AllRegionalMusicData)
    {
        if (!RegionalData || RegionalData->KingdomID.IsNone())
        {
            continue;
        }

        const FName TrackID = RegionalData->KingdomID;

        FVSoundTestEntry Entry;
        Entry.TrackID   = TrackID;
        Entry.bIsUnlocked = SoundData && SoundData->UnlockedTrackIDs.Contains(TrackID);

        if (Entry.bIsUnlocked)
        {
            // Use the region's display name as the track title.
            Entry.DisplayTitle = RegionalData->DisplayName;
            Entry.FlavorText   = FText::GetEmpty(); // No per-track flavor text in VAudioManager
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
        UVValdruunSaveGame* SlotData = SaveMgr->GetSlotSaveData(3);
        if (!SlotData) SlotData = SaveMgr->GetSlotSaveData(0);
        if (!SlotData || !SlotData->ProtagonistData.SoundTestData.UnlockedTrackIDs.Contains(TrackID))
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

    // Remember which kingdom was playing so we can restore it on StopTrack().
    // VAudioManager is kingdom-based — GetCurrentKingdomID() is the correct API.
    PreviewPreviousTrackID = CachedAudioManager->GetCurrentKingdomID();

    ActiveTrackID = TrackID;
    // TrackIDs in the Sound Test are kingdom IDs — SetCurrentKingdom() is correct.
    CachedAudioManager->SetCurrentKingdom(TrackID);

    OnTrackStarted(TrackID);
}

void UVSoundTestWidget::StopTrack()
{
    if (ActiveTrackID.IsNone() || !CachedAudioManager)
    {
        return;
    }

    ActiveTrackID = NAME_None;

    // Restore world music — if there was a prior kingdom, resume it.
    // Otherwise, stop music entirely (world will restart it on next area change).
    if (!PreviewPreviousTrackID.IsNone())
    {
        CachedAudioManager->SetCurrentKingdom(PreviewPreviousTrackID);
        PreviewPreviousTrackID = NAME_None;
    }
    else
    {
        CachedAudioManager->StopAllMusicImmediate();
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

    UVValdruunSaveGame* SlotData = SaveMgr->GetSlotSaveData(3);
    if (!SlotData) SlotData = SaveMgr->GetSlotSaveData(0);
    return SlotData ? SlotData->ProtagonistData.SoundTestData.UnlockedTrackIDs.Num() : 0;
}

int32 UVSoundTestWidget::GetTotalTrackCount() const
{
    if (!CachedAudioManager)
    {
        return 0;
    }

    // Total tracks = total number of regional music data assets registered.
    // Each kingdom contributes one Sound Test entry (its ambient Layer 1 track).
    return CachedAudioManager->AllRegionalMusicData.Num();
}
