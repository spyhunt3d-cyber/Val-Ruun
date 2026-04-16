#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VGameConstants.h"  // SoundTestWidgetZOrder
#include "VSoundTestWidget.generated.h"

// Forward declarations — full headers in .cpp
class UVAudioManager;
class UVQuestManager;

// ─────────────────────────────────────────────────────────────────────────────
// Struct
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Describes a single track entry in the Sound Test listing.
 * All fields populated by C++ from VAudioManager + save data.
 * Blueprint binds each entry to a list-row widget.
 */
USTRUCT(BlueprintType)
struct FVSoundTestEntry
{
    GENERATED_BODY()

    /** Unique track ID — matches the ID used in VAudioManager and save data. */
    UPROPERTY(BlueprintReadOnly, Category = "Sound Test")
    FName TrackID;

    /** Localized display title shown in the track list. */
    UPROPERTY(BlueprintReadOnly, Category = "Sound Test")
    FText DisplayTitle;

    /**
     * Localized flavor text describing where / when this track is heard.
     * Shown when the track row is selected.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Sound Test")
    FText FlavorText;

    /** True if the player has heard this track at least once in this save. */
    UPROPERTY(BlueprintReadOnly, Category = "Sound Test")
    bool bIsUnlocked = false;

    /** Which zone the track was first heard in (for the flavor text footer). */
    UPROPERTY(BlueprintReadOnly, Category = "Sound Test")
    FName FirstHeardZoneID;
};


/**
 * UVSoundTestWidget
 *
 * UUserWidget (Abstract) for the pause-menu Sound Test screen.
 * Lets the player listen to any music track they have encountered in-game.
 * Locked (not-yet-heard) tracks show as "???" in the list.
 *
 * UNLOCK LOGIC
 * ─────────────
 * A track unlocks the first time the player hears it. VFettlewickScheduler /
 * VMusicCrossfadeManager calls UnlockTrack(TrackID, ZoneID) so the
 * SoundTestData field on the save is updated without coupling those managers
 * to this widget.
 *
 * PLAYBACK
 * ─────────
 * PlayTrack(TrackID) stops the current world music and plays the selected
 * track via VAudioManager::PlayMusicTrack. StopTrack() restores the world
 * music via RestoreWorldMusic().
 *
 * SAVE PERSISTENCE
 * ─────────────────
 * Track unlock state is stored in FVSoundTestSaveData on FVProtagonistSaveData
 * (Phase 85 save field). VSaveManager handles serialization.
 *
 * Phase 85 — Sound Test Widget
 * GDD reference: § 6 — Extras / Sound Test
 */
UCLASS(Abstract)
class VGAME_API UVSoundTestWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // STATIC UNLOCK ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record that a track has been heard for the first time.
     * Called by VMusicCrossfadeManager / VFettlewickScheduler when a new
     * music track starts playing. Does nothing if already unlocked.
     * Updates FVSoundTestSaveData through VSaveManager.
     *
     * @param World     World context for subsystem access.
     * @param TrackID   The track that just started.
     * @param ZoneID    The zone where it was first heard.
     */
    UFUNCTION(BlueprintCallable, Category = "Sound Test",
        meta = (WorldContext = "World"))
    static void UnlockTrack(UObject* World, FName TrackID, FName ZoneID);


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Rebuild the track list from VAudioManager and current save data.
     * Fires OnTrackListReady. Call on NativeConstruct or when returning from
     * a playback session.
     */
    UFUNCTION(BlueprintCallable, Category = "Sound Test")
    void RefreshTrackList();

    /**
     * Begin playing the selected track.
     * Stops current world music via VAudioManager. No-op if the track is locked.
     *
     * @param TrackID  The track to play.
     */
    UFUNCTION(BlueprintCallable, Category = "Sound Test")
    void PlayTrack(FName TrackID);

    /**
     * Stop the currently playing sound-test track and restore world music.
     * No-op if no track is active.
     */
    UFUNCTION(BlueprintCallable, Category = "Sound Test")
    void StopTrack();

    /** Returns the TrackID currently playing, or NAME_None if idle. */
    UFUNCTION(BlueprintPure, Category = "Sound Test")
    FName GetActiveTrackID() const { return ActiveTrackID; }

    /** Returns how many tracks are unlocked in the current save. */
    UFUNCTION(BlueprintPure, Category = "Sound Test")
    int32 GetUnlockedTrackCount() const;

    /** Returns the total number of tracks registered in VAudioManager. */
    UFUNCTION(BlueprintPure, Category = "Sound Test")
    int32 GetTotalTrackCount() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after RefreshTrackList() builds the display list.
     * Blueprint populates the scroll list with one row per entry.
     *
     * @param Tracks  All tracks (unlocked + locked) sorted by unlock order.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Sound Test")
    void OnTrackListReady(const TArray<FVSoundTestEntry>& Tracks);

    /**
     * Fires when a track begins playing.
     * Blueprint can update the "Now Playing" label and highlight the row.
     *
     * @param TrackID  The track that started.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Sound Test")
    void OnTrackStarted(FName TrackID);

    /**
     * Fires when the track is stopped and world music is restored.
     * Blueprint clears the "Now Playing" label.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Sound Test")
    void OnTrackStopped();


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** TrackID currently playing in the Sound Test. NAME_None = idle. */
    FName ActiveTrackID = NAME_None;

    /**
     * If a world music track was playing when the Sound Test opened,
     * its ID is stored here so StopTrack() can resume it.
     * NAME_None if no world music was active.
     */
    FName PreviewPreviousTrackID = NAME_None;

    /** Cached audio manager for playback calls. */
    UPROPERTY()
    TObjectPtr<UVAudioManager> CachedAudioManager;
};
