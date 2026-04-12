#include "VQuestTrackerWidget.h"

// VQuestManager is the authoritative source for the currently tracked quest.
#include "Quests/VQuestManager.h"

// VPlayerController owns the OnInputContextChanged delegate we bind to.
#include "Input/VPlayerController.h"

// GameInstance lets us get subsystem references via GetSubsystem<>().
#include "VValdruunGameInstance.h"

// Kismet helpers for getting the game instance and player controller.
#include "Kismet/GameplayStatics.h"


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestTrackerWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // ── Bind to VQuestManager::OnTrackedQuestChanged ──────────────────────
    // VQuestManager is a GameInstanceSubsystem — it outlives this widget.
    // We bind here so any quest tracking change automatically refreshes the HUD.
    UVQuestManager* QuestManager = nullptr;

    if (UGameInstance* GI = UGameplayStatics::GetGameInstance(this))
    {
        QuestManager = GI->GetSubsystem<UVQuestManager>();
    }

    if (QuestManager)
    {
        // HandleTrackedQuestChanged has UFUNCTION() — required for AddDynamic.
        QuestManager->OnTrackedQuestChanged.AddDynamic(
            this, &UVQuestTrackerWidget::HandleTrackedQuestChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestTrackerWidget::NativeConstruct — VQuestManager not found. "
                 "Quest tracker will not update reactively."));
    }

    // ── Bind to VPlayerController::OnInputContextChanged ─────────────────
    // The tracker shows only in Exploration; binds the delegate so the widget
    // reacts to context changes without polling every frame.
    if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
    {
        if (AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC))
        {
            VPC->OnInputContextChanged.AddDynamic(
                this, &UVQuestTrackerWidget::HandleInputContextChanged);

            // Sync initial visibility with the current context right now —
            // the widget may have been added mid-session in non-Exploration context.
            const EVInputContext InitCtx = VPC->GetCurrentInputContext();
            bIsVisible = (InitCtx == EVInputContext::Exploration);
        }
    }

    // Populate the tracker with whatever quest is currently tracked.
    RefreshTrackedQuest();
}

void UVQuestTrackerWidget::NativeDestruct()
{
    // ── Unbind from VQuestManager ─────────────────────────────────────────
    // CRITICAL: must unbind before the widget is destroyed to prevent the
    // delegate from firing into a dead UObject and crashing.
    if (UGameInstance* GI = UGameplayStatics::GetGameInstance(this))
    {
        if (UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>())
        {
            QM->OnTrackedQuestChanged.RemoveDynamic(
                this, &UVQuestTrackerWidget::HandleTrackedQuestChanged);
        }
    }

    // ── Unbind from VPlayerController ─────────────────────────────────────
    if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
    {
        if (AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC))
        {
            VPC->OnInputContextChanged.RemoveDynamic(
                this, &UVQuestTrackerWidget::HandleInputContextChanged);
        }
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// PUBLIC API
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestTrackerWidget::RefreshTrackedQuest()
{
    // Ask VQuestManager for the currently tracked quest ID and rebuild the entry.
    UVQuestManager* QuestManager = nullptr;

    if (UGameInstance* GI = UGameplayStatics::GetGameInstance(this))
    {
        QuestManager = GI->GetSubsystem<UVQuestManager>();
    }

    if (!QuestManager)
    {
        bHasActiveQuest = false;
        return;
    }

    // VQuestManager::GetTrackedQuestID() returns NAME_None when nothing is tracked.
    const FName TrackedID = QuestManager->GetTrackedQuestID();
    PopulateEntry(TrackedID);
}


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATE HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestTrackerWidget::HandleTrackedQuestChanged(FName NewQuestID)
{
    // The player switched which quest they are tracking.
    // Play a brief flash animation, then update the displayed data.
    OnTrackerFlash();
    PopulateEntry(NewQuestID);
}

void UVQuestTrackerWidget::HandleInputContextChanged(EVInputContext OldContext,
                                                     EVInputContext NewContext)
{
    // Show the tracker only during Exploration.
    // Hide it for Combat, Menu, and Cutscene contexts.
    const bool bShouldBeVisible = (NewContext == EVInputContext::Exploration);
    SetTrackerVisible(bShouldBeVisible);
}


// ─────────────────────────────────────────────────────────────────────────────
// PRIVATE HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestTrackerWidget::PopulateEntry(FName QuestID)
{
    // NAME_None means nothing is tracked — clear the display.
    if (QuestID.IsNone())
    {
        bHasActiveQuest = false;
        CurrentEntry    = FVQuestTrackerEntry();
        OnTrackerUpdated(CurrentEntry);
        return;
    }

    // Look up the quest data asset from VQuestManager.
    UVQuestManager* QuestManager = nullptr;
    if (UGameInstance* GI = UGameplayStatics::GetGameInstance(this))
    {
        QuestManager = GI->GetSubsystem<UVQuestManager>();
    }

    if (!QuestManager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestTrackerWidget::PopulateEntry — VQuestManager not found."));
        return;
    }

    // GetQuestData() returns the UVQuestData DataAsset for this quest ID.
    const UVQuestData* QuestData = QuestManager->GetQuestData(QuestID);
    if (!QuestData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestTrackerWidget::PopulateEntry — No QuestData found for ID: %s"),
            *QuestID.ToString());
        bHasActiveQuest = false;
        return;
    }

    // Build the tracker entry from the data asset.
    CurrentEntry.QuestID      = QuestID;
    CurrentEntry.DisplayName  = QuestData->DisplayName;
    CurrentEntry.TotalObjectives = QuestData->ObjectiveIDs.Num();

    // Ask VQuestManager for the active objective index for this quest.
    const int32 ActiveIdx = QuestManager->GetActiveObjectiveIndex(QuestID);
    CurrentEntry.ActiveObjectiveIndex = ActiveIdx;

    // Populate the objective text — guard against out-of-range index.
    if (QuestData->ObjectiveDescriptions.IsValidIndex(ActiveIdx))
    {
        CurrentEntry.CurrentObjectiveText = QuestData->ObjectiveDescriptions[ActiveIdx];
    }
    else
    {
        CurrentEntry.CurrentObjectiveText = FText::GetEmpty();
    }

    bHasActiveQuest = true;

    // Fire the Blueprint event so UMG text widgets update immediately.
    OnTrackerUpdated(CurrentEntry);
}

void UVQuestTrackerWidget::SetTrackerVisible(bool bVisible)
{
    // Guard against duplicate events (e.g. two Exploration broadcasts in a row).
    if (bVisible == bIsVisible)
    {
        return;
    }

    bIsVisible = bVisible;

    if (bIsVisible)
    {
        OnTrackerShown();
    }
    else
    {
        OnTrackerHidden();
    }
}
