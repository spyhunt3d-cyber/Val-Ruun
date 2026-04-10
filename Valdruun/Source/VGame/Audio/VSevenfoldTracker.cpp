#include "VSevenfoldTracker.h"

// VQuestManager holds SevenfoldMotif_Bits flag
#include "Quests/VQuestManager.h"

// VDecisionFlag has the SevenfoldMotif_Bits constant
#include "Save/VDecisionFlag.h"

// Constants  -  SevenfoldTotalNotes = 7
#include "VGameConstants.h"

// Logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogSevenfold, Log, All);

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVSevenfoldTracker::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Load which notes have already been heard from the save state.
    // VQuestManager holds this as a decision flag bitmask.
    SyncFromQuestManager();

    // If all notes are already heard (loaded save), mark the event as already fired
    // so we don't re-broadcast OnAllMotifNotesHeard when loading a complete game.
    bAllNotesHeardEventFired = AreAllNotesHeard();

    UE_LOG(LogSevenfold, Log,
        TEXT("VSevenfoldTracker initialized. Notes heard: %d/%d (bitmask: %d)."),
        GetHeardNoteCount(), ValdruunConstants::SevenfoldTotalNotes, CachedNoteBitmask);
}


// ─────────────────────────────────────────────────────────────────────────────
// MOTIF TRIGGERING
// ─────────────────────────────────────────────────────────────────────────────

void UVSevenfoldTracker::NotifyMotifAppearance(EVMotifScene Scene)
{
    // Get the note indices this scene reveals.
    TArray<int32> NoteIndices = GetNotesForScene(Scene);

    if (NoteIndices.Num() == 0)
    {
        UE_LOG(LogSevenfold, Warning,
            TEXT("VSevenfoldTracker::NotifyMotifAppearance: Scene '%s' has no note indices defined."),
            *UEnum::GetValueAsString(Scene));
        return;
    }

    // Mark the notes as heard and persist to VQuestManager.
    MarkNotesHeard(NoteIndices);

    // Broadcast the playback event so Blueprint audio plays the correct fragment.
    OnMotifNotesPlayed.Broadcast(NoteIndices, Scene);

    UE_LOG(LogSevenfold, Log,
        TEXT("VSevenfoldTracker: Motif scene '%s' triggered  -  %d notes played. Total heard: %d/%d."),
        *UEnum::GetValueAsString(Scene),
        NoteIndices.Num(),
        GetHeardNoteCount(),
        ValdruunConstants::SevenfoldTotalNotes);

    // Check if all notes are now heard for the first time.
    if (!bAllNotesHeardEventFired && AreAllNotesHeard())
    {
        bAllNotesHeardEventFired = true;
        OnAllMotifNotesHeard.Broadcast();

        UE_LOG(LogSevenfold, Log,
            TEXT("VSevenfoldTracker: All 7 motif notes now heard. OnAllMotifNotesHeard broadcast."));
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

bool UVSevenfoldTracker::IsNoteHeard(int32 NoteIndex) const
{
    // Validate range. Notes are 0-based; valid range is [0, SevenfoldTotalNotes - 1].
    if (NoteIndex < 0 || NoteIndex >= ValdruunConstants::SevenfoldTotalNotes)
    {
        UE_LOG(LogSevenfold, Warning,
            TEXT("VSevenfoldTracker::IsNoteHeard: NoteIndex %d is out of range [0, %d]."),
            NoteIndex, ValdruunConstants::SevenfoldTotalNotes - 1);
        return false;
    }

    // Test the corresponding bit in the bitmask.
    return (CachedNoteBitmask & (1 << NoteIndex)) != 0;
}

int32 UVSevenfoldTracker::GetHeardNoteCount() const
{
    // Count the set bits (built-in popcount is not available in all C++ standards,
    // so we loop over all 7 note positions explicitly).
    int32 Count = 0;
    for (int32 i = 0; i < ValdruunConstants::SevenfoldTotalNotes; ++i)
    {
        if ((CachedNoteBitmask & (1 << i)) != 0)
        {
            ++Count;
        }
    }
    return Count;
}

bool UVSevenfoldTracker::AreAllNotesHeard() const
{
    // All 7 notes heard = all 7 bits set.
    // Build the full mask: (1 << 7) - 1 = 0b1111111 = 127.
    const int32 FullMask = (1 << ValdruunConstants::SevenfoldTotalNotes) - 1;
    return (CachedNoteBitmask & FullMask) == FullMask;
}

TArray<int32> UVSevenfoldTracker::GetNotesForScene(EVMotifScene Scene) const
{
    // Note indices are 0-based: index 0 = GDD "note 1", index 6 = GDD "note 7".
    // Defined per GDD § 21 motif appearance table.
    switch (Scene)
    {
        case EVMotifScene::OpeningCinematic:
            // GDD: "Opening cinematic: notes 1, 2"
            return { 0, 1 };

        case EVMotifScene::BramRevelation:
            // GDD: "Bram revelation: notes 1, 2, 3"
            return { 0, 1, 2 };

        case EVMotifScene::FirstArchonDefeat:
            // GDD: "First Archon defeat: notes 1–4"
            return { 0, 1, 2, 3 };

        case EVMotifScene::KaelEmberDrop:
            // GDD: "Kael Ember drop: notes 1–4, 7 out of order"
            // Note 7 (index 6) plays early and out of sequence  -  signals True Ending path.
            return { 0, 1, 2, 3, 6 };

        case EVMotifScene::FinaleAnnouncement:
            // Phase 57: Finale chapter announcement — notes 1–6 only (indices 0–5).
            // Note 7 (index 6) is deliberately absent — it is withheld until the True Ending.
            // Blueprint plays these 6 notes as the 9 kingdom symbols converge inward on the card.
            return { 0, 1, 2, 3, 4, 5 };

        case EVMotifScene::NewGamePlus:
            // GDD: "NG+ start: notes 1–7, pause before 7"
            // All 7 notes  -  Blueprint handles the 0.5s pause before index 6.
            return { 0, 1, 2, 3, 4, 5, 6 };

        case EVMotifScene::TrueEnding:
            // GDD: "True Ending: all 7 complete"
            return { 0, 1, 2, 3, 4, 5, 6 };

        default:
            UE_LOG(LogSevenfold, Warning,
                TEXT("VSevenfoldTracker::GetNotesForScene: Unhandled EVMotifScene value."));
            return {};
    }
}

int32 UVSevenfoldTracker::GetNoteBitmask() const
{
    return CachedNoteBitmask;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVSevenfoldTracker::MarkNotesHeard(const TArray<int32>& NoteIndices)
{
    for (int32 Index : NoteIndices)
    {
        // Validate each index before setting its bit.
        if (Index < 0 || Index >= ValdruunConstants::SevenfoldTotalNotes)
        {
            UE_LOG(LogSevenfold, Error,
                TEXT("VSevenfoldTracker::MarkNotesHeard: Index %d out of range [0, %d]. Skipping."),
                Index, ValdruunConstants::SevenfoldTotalNotes - 1);
            continue;
        }

        // Set the bit for this note (idempotent  -  already-set bits stay set).
        CachedNoteBitmask |= (1 << Index);
    }

    // Persist the updated bitmask to the save flag.
    FlushToQuestManager();
}

void UVSevenfoldTracker::SyncFromQuestManager()
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogSevenfold, Error,
            TEXT("VSevenfoldTracker::SyncFromQuestManager: No GameInstance. Starting from 0."));
        CachedNoteBitmask = 0;
        return;
    }

    UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>();
    if (!QM)
    {
        UE_LOG(LogSevenfold, Error,
            TEXT("VSevenfoldTracker::SyncFromQuestManager: VQuestManager not found. Starting from 0."));
        CachedNoteBitmask = 0;
        return;
    }

    // Read the bitmask from the decision flag. Returns 0 if never set (new game).
    CachedNoteBitmask = QM->GetFlag(VDecisionFlags::SevenfoldMotif_Bits);
}

void UVSevenfoldTracker::FlushToQuestManager()
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogSevenfold, Error,
            TEXT("VSevenfoldTracker::FlushToQuestManager: No GameInstance. Bitmask not persisted."));
        return;
    }

    UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>();
    if (!QM)
    {
        UE_LOG(LogSevenfold, Error,
            TEXT("VSevenfoldTracker::FlushToQuestManager: VQuestManager not found. Bitmask not persisted."));
        return;
    }

    // Write the updated bitmask. VSaveManager will serialize this via GetAllDecisionFlags().
    QM->SetFlag(VDecisionFlags::SevenfoldMotif_Bits, CachedNoteBitmask);
}
