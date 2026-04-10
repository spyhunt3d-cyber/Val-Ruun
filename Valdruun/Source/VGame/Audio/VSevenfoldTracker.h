#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VSevenfoldTracker.generated.h"

// Forward declarations
class UVQuestManager;


/**
 * EVMotifScene
 *
 * Every in-game moment where the Sevenfold Motif (or a fragment of it) plays.
 * Each scene is associated with a specific subset of the 7 notes.
 *
 * The motif is never heard in full before the True Ending. Until then, the
 * player hears only fragments — they may not even recognize it as a recurring
 * theme until the final scene when all 7 notes resolve together.
 *
 * GDD § 21 — "The Sevenfold Motif: 7-note phrase representing the 7 elements.
 * Appears in fragments, never complete before True Ending.
 * The musical spine of the entire score."
 *
 * Note indices used below are 0-based (note 1 of the GDD = index 0 here).
 */
UENUM(BlueprintType)
enum class EVMotifScene : uint8
{
    /**
     * Opening cinematic — notes 1, 2 (indices 0, 1).
     * The Sevenfold motif's first two notes play over the title card
     * as Valdruun is shown from above.
     */
    OpeningCinematic    UMETA(DisplayName = "Opening Cinematic"),

    /**
     * Bram's revelation — notes 1, 2, 3 (indices 0, 1, 2).
     * Elder Bram places the Resonance Disc on the table and reveals
     * what he has measured. The motif gains a third note here.
     */
    BramRevelation      UMETA(DisplayName = "Bram Revelation"),

    /**
     * First Archon defeat — notes 1–4 (indices 0, 1, 2, 3).
     * The first of the nine Archon encounters ends. The motif
     * builds to four notes as the player begins to understand the scale.
     */
    FirstArchonDefeat   UMETA(DisplayName = "First Archon Defeat"),

    /**
     * Kael's Ember dropped — notes 1–4 and 7, out of order (indices 0, 1, 2, 3, 6).
     * The 7th note plays early and out of sequence — signaling that the
     * True Ending path is now accessible but not yet resolved.
     * This is the most important motif appearance before the finale.
     */
    KaelEmberDrop       UMETA(DisplayName = "Kael's Ember Drop"),

    /**
     * New Game+ start — notes 1–7 with a pause before note 7 (all indices 0–6).
     * All 7 notes play, but with a deliberate half-second silence before the last.
     * The implication: the story is complete, but the final moment is still yours.
     */
    NewGamePlus         UMETA(DisplayName = "New Game+ Start"),

    /**
     * Finale chapter announcement — notes 1–6 (indices 0, 1, 2, 3, 4, 5).
     * Fires during the Hold phase of the Finale chapter announcement card as the
     * nine kingdom symbols converge inward. Note 7 (index 6) is deliberately
     * withheld — it plays ONLY in the True Ending.
     *
     * Called by UVChapterAnnouncementWidget when ChapterIndex == 9 (Finale).
     * Phase 57 — Chapter Announcement System.
     */
    FinaleAnnouncement  UMETA(DisplayName = "Finale Announcement"),

    /**
     * True Ending — all 7 notes in full (indices 0–6).
     * The only time the Sevenfold Motif is heard complete and uninterrupted.
     * Gated by VGameFlowManager::IsTrueEndingEligible().
     */
    TrueEnding          UMETA(DisplayName = "True Ending")
};


// Broadcast when a motif fragment plays (e.g. to trigger Blueprint sound playback).
// NoteIndices are the 0-based note positions that played in this appearance.
// Scene identifies which story moment triggered the fragment.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMotifNotesPlayed,
    const TArray<int32>&, NoteIndices,
    EVMotifScene, Scene);

// Broadcast when all 7 notes have been heard for the first time.
// Fires once, permanently, when the bitmask becomes full.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAllMotifNotesHeard);


/**
 * UVSevenfoldTracker
 *
 * A UGameInstanceSubsystem that tracks which of the 7 Sevenfold Motif notes
 * the player has heard, and triggers motif playback at the correct story moments.
 *
 * HOW IT WORKS
 * ─────────────
 * The 7 notes are tracked as a bitmask stored in VQuestManager under the flag
 * VDecisionFlags::SevenfoldMotif_Bits. Bit N (0-based) = note N+1 has been heard.
 *
 * When a story moment calls NotifyMotifAppearance(EVMotifScene), the tracker:
 *   1. Determines which note indices this scene should mark as heard.
 *   2. Sets those bits in the SevenfoldMotif_Bits flag.
 *   3. Broadcasts OnMotifNotesPlayed(NoteIndices, Scene) so Blueprint/audio can
 *      play the correct fragment of the motif audio.
 *   4. If all 7 notes are now heard for the first time, also broadcasts
 *      OnAllMotifNotesHeard.
 *
 * AUDIO PLAYBACK
 * ───────────────
 * This subsystem handles TRACKING and EVENTS only — it does not play audio directly.
 * OnMotifNotesPlayed provides the Blueprint with which specific note sounds to play
 * and in what order. NoteAudioAssets (one asset per note) are assigned in the editor.
 * The True Ending scene has a half-second pause before note 7 (NG+) — Blueprint
 * should implement that timing.
 *
 * PERSISTENCE
 * ────────────
 * Stored as VDecisionFlags::SevenfoldMotif_Bits in VQuestManager, which is
 * serialized by VSaveManager as part of FVWorldSaveData. No separate save data.
 *
 * GDD reference: § 21 — "The Sevenfold Motif: the musical spine of the entire score."
 * ARCHITECTURE.md ref: Phase 8 — VDecisionFlag::SevenfoldMotif_Bits
 */
UCLASS()
class VGAME_API UVSevenfoldTracker : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Reads the SevenfoldMotif_Bits flag from VQuestManager to restore
     * which notes have been heard in a loaded save.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // NOTE AUDIO ASSETS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * One audio asset per motif note (exactly SevenfoldTotalNotes = 7 entries).
     * Index 0 = note 1, index 6 = note 7.
     * Played by Blueprint when OnMotifNotesPlayed fires.
     * Assign in the editor: Content/Audio/Music/Motif/SevenfoldNote_01.wav, etc.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sevenfold Motif")
    TArray<TObjectPtr<USoundBase>> NoteAudioAssets;


    // ─────────────────────────────────────────────────────────────────────
    // MOTIF TRIGGERING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call this at the correct story moment to trigger a motif appearance.
     *
     * Steps:
     *   1. Looks up the note indices for this scene (GetNotesForScene).
     *   2. Marks each note as heard in the SevenfoldMotif_Bits flag.
     *   3. Broadcasts OnMotifNotesPlayed with the note indices and scene.
     *   4. If all 7 notes are now heard for the first time, broadcasts OnAllMotifNotesHeard.
     *
     * Callers:
     *   - Opening cinematic Blueprint → OpeningCinematic
     *   - Elder Bram dialogue manager → BramRevelation
     *   - VGameFlowManager (post-boss) → FirstArchonDefeat
     *   - Quest manager (Kael's Ember drop event) → KaelEmberDrop
     *   - VGameFlowManager (NG+ level load) → NewGamePlus
     *   - VGameFlowManager (True Ending cutscene) → TrueEnding
     *
     * @param Scene  The story moment that triggered the motif.
     */
    UFUNCTION(BlueprintCallable, Category = "Sevenfold Motif")
    void NotifyMotifAppearance(EVMotifScene Scene);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the given note (0-based index) has been heard.
     * Note index 0 = note 1, note index 6 = note 7.
     *
     * @param NoteIndex  0-based note index (0–6).
     */
    UFUNCTION(BlueprintPure, Category = "Sevenfold Motif")
    bool IsNoteHeard(int32 NoteIndex) const;

    /**
     * Returns how many of the 7 notes have been heard so far.
     * Range: 0 (none heard) to 7 (all heard = True Ending accessible or complete).
     */
    UFUNCTION(BlueprintPure, Category = "Sevenfold Motif")
    int32 GetHeardNoteCount() const;

    /**
     * Returns true if all 7 notes have been heard.
     * Used by VGameFlowManager to confirm the True Ending state is fully unlocked.
     */
    UFUNCTION(BlueprintPure, Category = "Sevenfold Motif")
    bool AreAllNotesHeard() const;

    /**
     * Returns the note indices (0-based) associated with a given motif scene.
     * Used internally by NotifyMotifAppearance() and exposed to Blueprint so
     * UI or debug tools can query which notes a scene will reveal.
     *
     * GDD note assignments per scene:
     *   OpeningCinematic    → {0, 1}           (notes 1, 2)
     *   BramRevelation      → {0, 1, 2}        (notes 1, 2, 3)
     *   FirstArchonDefeat   → {0, 1, 2, 3}     (notes 1-4)
     *   KaelEmberDrop       → {0, 1, 2, 3, 6}  (notes 1-4 and 7, out of order)
     *   FinaleAnnouncement  → {0, 1, 2, 3, 4, 5}(notes 1-6; note 7 withheld — True Ending only)
     *   NewGamePlus         → {0,1,2,3,4,5,6}  (all 7, note 7 plays after a pause)
     *   TrueEnding          → {0,1,2,3,4,5,6}  (all 7, complete sequence)
     *
     * @param Scene  The motif scene to query.
     * @return       Array of 0-based note indices that play in this scene.
     */
    UFUNCTION(BlueprintPure, Category = "Sevenfold Motif")
    TArray<int32> GetNotesForScene(EVMotifScene Scene) const;

    /**
     * Returns the current note heard bitmask as an int32.
     * Bit 0 = note 1, bit 6 = note 7. Used by debug overlays.
     */
    UFUNCTION(BlueprintPure, Category = "Sevenfold Motif")
    int32 GetNoteBitmask() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a motif fragment plays.
     * Blueprint audio rig binds this to play NoteAudioAssets[i] for each index,
     * in order, at the correct BPM spacing.
     * For NG+ scene: Blueprint should insert a 0.5s pause before the last note.
     */
    UPROPERTY(BlueprintAssignable, Category = "Sevenfold Motif")
    FOnMotifNotesPlayed OnMotifNotesPlayed;

    /**
     * Broadcast once when all 7 notes have been heard for the first time.
     * VGameFlowManager may listen to this to update eligibility display.
     * Will not fire again — use AreAllNotesHeard() for repeated queries.
     */
    UPROPERTY(BlueprintAssignable, Category = "Sevenfold Motif")
    FOnAllMotifNotesHeard OnAllMotifNotesHeard;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached bitmask of which notes have been heard.
     * Bit N = note (N+1) has been heard. Loaded from VQuestManager at Initialize().
     * Written back to VQuestManager via SevenfoldMotif_Bits on every update.
     *
     * We cache this locally to avoid a map lookup on every IsNoteHeard() call.
     */
    int32 CachedNoteBitmask = 0;

    /**
     * Whether we have already broadcast OnAllMotifNotesHeard in this session.
     * Prevents re-firing the delegate when loading a fully-complete save.
     * Reset at Initialize() based on whether all notes are already heard.
     */
    bool bAllNotesHeardEventFired = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Mark the notes at the given indices as heard.
     * Sets the corresponding bits in CachedNoteBitmask and writes the updated
     * bitmask to VQuestManager::SetFlag(SevenfoldMotif_Bits).
     *
     * @param NoteIndices  0-based note indices to mark as heard.
     */
    void MarkNotesHeard(const TArray<int32>& NoteIndices);

    /**
     * Read the SevenfoldMotif_Bits flag from VQuestManager and update
     * CachedNoteBitmask. Called at Initialize() to restore save state.
     */
    void SyncFromQuestManager();

    /**
     * Write CachedNoteBitmask to VQuestManager::SetFlag(SevenfoldMotif_Bits).
     * Called after any notes are marked as heard.
     */
    void FlushToQuestManager();
};
