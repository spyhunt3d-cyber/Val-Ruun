#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

// Quest data types for displaying tracked quest info
#include "Quests/VQuestData.h"

// Input context enum (EVInputContext) so we can show/hide per context
#include "Input/VInputConfig.h"

#include "VQuestTrackerWidget.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// FVQuestTrackerEntry
//
// Snapshot of the data needed to render one quest row in the tracker HUD.
// Blueprint binds each field to the appropriate text/icon widget in UMG.
// ─────────────────────────────────────────────────────────────────────────────

USTRUCT(BlueprintType)
struct FVQuestTrackerEntry
{
    GENERATED_BODY()

    // Unique quest identifier — matches VQuestData::QuestID
    UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
    FName QuestID;

    // Human-readable quest name shown at the top of the tracker card
    UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
    FText DisplayName;

    // Short text for the current active objective (single line)
    UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
    FText CurrentObjectiveText;

    // Index into VQuestData::ObjectiveIDs for the active objective.
    // Blueprint uses this to drive a step-counter display (e.g. "2 / 5").
    UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
    int32 ActiveObjectiveIndex = 0;

    // Total number of objectives in this quest
    UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
    int32 TotalObjectives = 0;
};


// ─────────────────────────────────────────────────────────────────────────────
// UVQuestTrackerWidget
//
// Exploration-HUD overlay that shows the player's tracked quest name and
// current objective. Shown only in Exploration context; hidden in Combat,
// Menu, and Cutscene contexts.
//
// Blueprint creates BP_VQuestTrackerWidget (child of this abstract class)
// and assigns it to VHUD. VHUD adds it at QuestTrackerWidgetZOrder (35).
// ─────────────────────────────────────────────────────────────────────────────

UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVQuestTrackerWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Lifecycle ────────────────────────────────────────────────────────────

    // Binds to VQuestManager::OnTrackedQuestChanged and
    // VPlayerController::OnInputContextChanged.
    virtual void NativeConstruct() override;

    // Removes all delegate bindings to prevent dangling-pointer crashes.
    virtual void NativeDestruct() override;


    // ── Public API (called by VHUD / Blueprint) ───────────────────────────

    // Manually refresh the tracker with the currently tracked quest.
    // Called by VHUD on first show and after any save/load.
    UFUNCTION(BlueprintCallable, Category = "Quest Tracker")
    void RefreshTrackedQuest();

    // Returns the current tracker entry (for Blueprint reads outside the delegate flow).
    UFUNCTION(BlueprintPure, Category = "Quest Tracker")
    FVQuestTrackerEntry GetCurrentEntry() const { return CurrentEntry; }

    // Returns true when the tracker has valid quest data to display.
    UFUNCTION(BlueprintPure, Category = "Quest Tracker")
    bool HasActiveQuest() const { return bHasActiveQuest; }


    // ── Blueprint Implementable Events ────────────────────────────────────

    // Called when the tracked quest or objective changes.
    // Blueprint should refresh all text/icon bindings.
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
    void OnTrackerUpdated(const FVQuestTrackerEntry& Entry);

    // Called when the tracker should become visible (Exploration context entered).
    // Blueprint animates the card in.
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
    void OnTrackerShown();

    // Called when the tracker should hide (Combat/Menu/Cutscene context entered).
    // Blueprint animates the card out.
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
    void OnTrackerHidden();

    // Called briefly when the tracked quest switches — Blueprint can play
    // a flash animation (QuestTrackerCycleFlashSeconds = 0.15s).
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
    void OnTrackerFlash();


protected:

    // ── Delegate Handlers (must have UFUNCTION for dynamic delegate binding) ──

    // Fired by VQuestManager::OnTrackedQuestChanged (FName QuestID).
    UFUNCTION()
    void HandleTrackedQuestChanged(FName NewQuestID);

    // Fired by VPlayerController::OnInputContextChanged.
    // Shows the tracker only during Exploration; hides it otherwise.
    UFUNCTION()
    void HandleInputContextChanged(EVInputContext OldContext, EVInputContext NewContext);


private:

    // The snapshot shown in the HUD right now.
    FVQuestTrackerEntry CurrentEntry;

    // True when CurrentEntry holds valid quest data.
    bool bHasActiveQuest = false;

    // Tracks whether the card is currently visible so we don't fire
    // redundant Show/Hide events on identical context transitions.
    bool bIsVisible = false;

    // Helper: looks up VQuestManager, builds CurrentEntry, fires OnTrackerUpdated.
    void PopulateEntry(FName QuestID);

    // Helper: fires OnTrackerShown/OnTrackerHidden without duplicate calls.
    void SetTrackerVisible(bool bVisible);
};
