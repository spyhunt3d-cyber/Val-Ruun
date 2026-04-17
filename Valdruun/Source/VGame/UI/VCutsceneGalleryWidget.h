#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"          // EVGalleryCategory
#include "VGameConstants.h"  // CutsceneGalleryWidgetZOrder
#include "VCutsceneGalleryWidget.generated.h"

// Forward declarations — full headers in .cpp
class UVCinematicManager;

// ─────────────────────────────────────────────────────────────────────────────
// Structs
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Describes a single entry in the cutscene gallery.
 * C++ populates this from VCinematicManager; Blueprint uses it to populate
 * each gallery slot widget.
 */
USTRUCT(BlueprintType)
struct FVGalleryEntry
{
    GENERATED_BODY()

    /** Unique scene ID — matches VCinematicData::SceneID. */
    UPROPERTY(BlueprintReadOnly, Category = "Gallery")
    FName SceneID;

    /** Localized display title shown in the gallery slot. */
    UPROPERTY(BlueprintReadOnly, Category = "Gallery")
    FText DisplayTitle;

    /** Which category tab this entry belongs to. */
    UPROPERTY(BlueprintReadOnly, Category = "Gallery")
    EVGalleryCategory Category = EVGalleryCategory::StoryMoments;

    /** True if the player has triggered this scene at least once in this save. */
    UPROPERTY(BlueprintReadOnly, Category = "Gallery")
    bool bIsUnlocked = false;

    /**
     * Thumbnail texture soft reference — Blueprint loads this asynchronously
     * to avoid hitching the gallery while scrolling. Not resolved here in C++.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Gallery")
    TSoftObjectPtr<UTexture2D> ThumbnailTexture;
};


/**
 * UVCutsceneGalleryWidget
 *
 * UUserWidget (Abstract) that implements the pause-menu Cutscene Gallery.
 * Presents all cutscenes the player has witnessed, grouped by category tab.
 * Locked scenes show a silhouette thumbnail with a "???" title.
 *
 * DATA FLOW
 * ──────────
 * C++ populates a TArray<FVGalleryEntry> by querying VCinematicManager for
 * all known scenes and checking per-scene unlock flags.
 * Blueprint receives the filtered list via OnGalleryListReady and binds
 * each entry to a slot widget.
 *
 * PLAYBACK
 * ─────────
 * When the player selects an unlocked entry, Blueprint calls
 * PlaySelectedScene(SceneID) which delegates to VCinematicManager.
 * The widget hides itself while the scene plays; VCinematicManager's
 * OnCinematicFinished callback restores it.
 *
 * CATEGORY FILTER
 * ────────────────
 * SetActiveCategory() filters the master entry list by EVGalleryCategory.
 * Blueprint calls this on tab button click.
 *
 * Phase 85 — Cutscene Gallery
 * GDD reference: § 6 — Extras / Gallery
 */
UCLASS(Abstract)
class VGAME_API UVCutsceneGalleryWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build the full gallery list from VCinematicManager and apply the
     * default category filter (StoryMoments). Fires OnGalleryListReady.
     * Call from Blueprint's OnVisible or NativeConstruct.
     */
    UFUNCTION(BlueprintCallable, Category = "Gallery")
    void RefreshGallery();

    /**
     * Filter the displayed list to the given category and fire OnGalleryListReady
     * with the filtered subset.
     *
     * @param Category  The tab category to show.
     */
    UFUNCTION(BlueprintCallable, Category = "Gallery")
    void SetActiveCategory(EVGalleryCategory Category);

    /**
     * Trigger playback of the selected scene.
     * No-op if the scene is locked or not found in VCinematicManager.
     *
     * @param SceneID  The scene to play.
     */
    UFUNCTION(BlueprintCallable, Category = "Gallery")
    void PlaySelectedScene(FName SceneID);

    /** Returns the currently active category filter. */
    UFUNCTION(BlueprintPure, Category = "Gallery")
    EVGalleryCategory GetActiveCategory() const { return ActiveCategory; }

    /**
     * Returns the count of scenes unlocked in a given category.
     * Blueprint can use this to display a "3 / 7" counter on each tab button.
     *
     * @param Category  The category to count.
     * @return          Number of unlocked entries in that category.
     */
    UFUNCTION(BlueprintPure, Category = "Gallery")
    int32 GetUnlockedCountForCategory(EVGalleryCategory Category) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after RefreshGallery() or SetActiveCategory() populates the list.
     * Blueprint iterates Entries to populate gallery slot widgets.
     *
     * @param Entries  The filtered (and sorted) gallery entries to display.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Gallery")
    void OnGalleryListReady(const TArray<FVGalleryEntry>& Entries);

    /**
     * Fires when PlaySelectedScene() begins playing a scene.
     * Blueprint should hide the gallery UI so it does not cover the cutscene.
     *
     * @param SceneID  The scene that is about to play.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Gallery")
    void OnScenePlaybackStarted(FName SceneID);

    /**
     * Fires when the playing cutscene ends and the gallery should reappear.
     * Blueprint re-adds the widget to the viewport and resets scroll position.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Gallery")
    void OnScenePlaybackFinished();


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds AllEntries by querying VCinematicManager for all registered
     * scene IDs and checking unlock flags in the active save.
     */
    void BuildEntryList();

    /**
     * Checks whether a scene has been unlocked in the current save.
     * Reads the per-scene flag from VQuestManager (same flag system as decisions).
     *
     * @param SceneID  The scene to check.
     */
    bool IsSceneUnlocked(FName SceneID) const;

    /**
     * Called by VCinematicManager's cinematic-finished delegate so the
     * gallery can restore itself after the scene ends.
     *
     * @param FinishedSceneID  The ID of the scene that just finished.
     */
    UFUNCTION()
    void HandleCinematicFinished(FName CinematicID, bool bWasSkipped);


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All known gallery entries (unlocked + locked) built once per RefreshGallery().
     * SetActiveCategory() filters this list without rebuilding it.
     */
    TArray<FVGalleryEntry> AllEntries;

    /** The category tab currently selected. Initialized to StoryMoments. */
    EVGalleryCategory ActiveCategory = EVGalleryCategory::StoryMoments;

    /**
     * The scene currently playing (if any).
     * NAME_None when no scene is in progress.
     */
    FName ActiveSceneID = NAME_None;

    /** Cached cinematic manager for scene query and playback calls. */
    UPROPERTY()
    TObjectPtr<UVCinematicManager> CachedCinematicManager;
};
