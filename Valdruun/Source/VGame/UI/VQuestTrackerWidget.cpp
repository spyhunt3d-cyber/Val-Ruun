#include "VQuestTrackerWidget.h"
#include "Quests/VQuestManager.h"
#include "Core/VGameEventDispatcher.h"
#include "Cinematics/VCinematicManager.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVQuestTrackerWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVQuestTrackerWidget::NativeConstruct — GameInstance is null. "
                 "Delegate bindings will not be set up."));
        return;
    }

    CachedQuestManager     = GI->GetSubsystem<UVQuestManager>();
    CachedDispatcher       = GI->GetSubsystem<UVGameEventDispatcher>();
    CachedCinematicManager = GI->GetSubsystem<UVCinematicManager>();

    // Bind VQuestManager delegates to track tracked-quest changes and
    // objective/quest completion events.
    if (CachedQuestManager.IsValid())
    {
        CachedQuestManager->OnTrackedQuestChanged.AddDynamic(
            this, &UVQuestTrackerWidget::HandleTrackedQuestChanged);
        CachedQuestManager->OnObjectiveCompleted.AddDynamic(
            this, &UVQuestTrackerWidget::HandleObjectiveCompleted);
        CachedQuestManager->OnQuestCompleted.AddDynamic(
            this, &UVQuestTrackerWidget::HandleQuestCompleted);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestTrackerWidget::NativeConstruct — UVQuestManager subsystem not found."));
    }

    // Bind VGameEventDispatcher delegates to gate visibility on combat.
    if (CachedDispatcher.IsValid())
    {
        CachedDispatcher->OnCombatStarted.AddDynamic(
            this, &UVQuestTrackerWidget::HandleCombatStarted);
        CachedDispatcher->OnCombatEnded.AddDynamic(
            this, &UVQuestTrackerWidget::HandleCombatEnded);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestTrackerWidget::NativeConstruct — UVGameEventDispatcher subsystem not found."));
    }

    // Bind VCinematicManager delegates to gate visibility during cinematics.
    if (CachedCinematicManager.IsValid())
    {
        CachedCinematicManager->OnCinematicStarted.AddDynamic(
            this, &UVQuestTrackerWidget::HandleCinematicStarted);
        CachedCinematicManager->OnCinematicEnded.AddDynamic(
            this, &UVQuestTrackerWidget::HandleCinematicEnded);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestTrackerWidget::NativeConstruct — UVCinematicManager subsystem not found."));
    }

    // Auto-select the first active quest if none is tracked yet.
    // This ensures the tracker is immediately useful when it first appears
    // without requiring the player to manually open the journal.
    if (CachedQuestManager.IsValid() && CachedQuestManager->GetTrackedQuestID().IsNone())
    {
        const TArray<FVQuestInstance> Active = CachedQuestManager->GetAllActiveQuests();
        if (Active.Num() > 0 && Active[0].IsValid())
        {
            CachedQuestManager->SetTrackedQuest(Active[0].QuestData->QuestID);
        }
    }

    RefreshVisibility();
}

void UVQuestTrackerWidget::NativeDestruct()
{
    // Unbind all delegates. This MUST happen before Super::NativeDestruct()
    // because the widget is destroyed after this call and any pending
    // delegate callbacks would fire on a dangling 'this' pointer.
    if (CachedQuestManager.IsValid())
    {
        CachedQuestManager->OnTrackedQuestChanged.RemoveDynamic(
            this, &UVQuestTrackerWidget::HandleTrackedQuestChanged);
        CachedQuestManager->OnObjectiveCompleted.RemoveDynamic(
            this, &UVQuestTrackerWidget::HandleObjectiveCompleted);
        CachedQuestManager->OnQuestCompleted.RemoveDynamic(
            this, &UVQuestTrackerWidget::HandleQuestCompleted);
    }

    if (CachedDispatcher.IsValid())
    {
        CachedDispatcher->OnCombatStarted.RemoveDynamic(
            this, &UVQuestTrackerWidget::HandleCombatStarted);
        CachedDispatcher->OnCombatEnded.RemoveDynamic(
            this, &UVQuestTrackerWidget::HandleCombatEnded);
    }

    if (CachedCinematicManager.IsValid())
    {
        CachedCinematicManager->OnCinematicStarted.RemoveDynamic(
            this, &UVQuestTrackerWidget::HandleCinematicStarted);
        CachedCinematicManager->OnCinematicEnded.RemoveDynamic(
            this, &UVQuestTrackerWidget::HandleCinematicEnded);
    }

    Super::NativeDestruct();
}


// =============================================================================
// PUBLIC API
// =============================================================================

void UVQuestTrackerWidget::CycleTrackedQuest()
{
    if (!CachedQuestManager.IsValid()) { return; }

    const TArray<FVQuestInstance> Active = CachedQuestManager->GetAllActiveQuests();
    if (Active.Num() == 0) { return; }

    // Find the current tracked quest in the active list.
    const FName Current = CachedQuestManager->GetTrackedQuestID();
    int32 CurrentIdx = Active.IndexOfByPredicate([&Current](const FVQuestInstance& Q)
    {
        return Q.IsValid() && Q.QuestData->QuestID == Current;
    });

    // Advance by 1 and wrap around. INDEX_NONE means no quest is tracked — start at 0.
    const int32 NextIdx = (CurrentIdx == INDEX_NONE)
        ? 0
        : (CurrentIdx + 1) % Active.Num();

    if (Active[NextIdx].IsValid())
    {
        CachedQuestManager->SetTrackedQuest(Active[NextIdx].QuestData->QuestID);
    }
}

void UVQuestTrackerWidget::NotifyMenuStateChanged(bool bOpen)
{
    // Called by VHUD Blueprint whenever any menu screen opens or closes.
    bMenuOpen = bOpen;
    RefreshVisibility();
}

FText UVQuestTrackerWidget::GetTrackedQuestTitle() const
{
    if (!CachedQuestManager.IsValid()) { return FText::GetEmpty(); }

    const FVQuestInstance Inst = CachedQuestManager->GetTrackedQuestInstance();
    if (!Inst.IsValid()) { return FText::GetEmpty(); }

    // UVQuestData uses 'DisplayName' (not 'QuestTitle').
    return Inst.QuestData->DisplayName;
}

FText UVQuestTrackerWidget::GetCurrentObjectiveText() const
{
    if (!CachedQuestManager.IsValid()) { return FText::GetEmpty(); }

    const FVQuestInstance Inst = CachedQuestManager->GetTrackedQuestInstance();
    if (!Inst.IsValid()) { return FText::GetEmpty(); }

    // UVQuestData uses parallel arrays: ObjectiveIDs (FName) and
    // ObjectiveDescriptions (FText) at the same index.
    // Find the first objective whose ID is not yet in CompletedObjectiveIDs.
    const int32 ObjCount = Inst.QuestData->ObjectiveIDs.Num();
    for (int32 i = 0; i < ObjCount; ++i)
    {
        const FName ObjID = Inst.QuestData->ObjectiveIDs[i];
        if (!Inst.CompletedObjectiveIDs.Contains(ObjID))
        {
            // Validate that the parallel descriptions array has an entry at this index.
            if (!Inst.QuestData->ObjectiveDescriptions.IsValidIndex(i))
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("UVQuestTrackerWidget::GetCurrentObjectiveText — "
                         "Quest '%s' has no ObjectiveDescription at index %d. "
                         "ObjectiveIDs and ObjectiveDescriptions are out of sync."),
                    *Inst.QuestData->QuestID.ToString(), i);
                return FText::GetEmpty();
            }

            FString Str = Inst.QuestData->ObjectiveDescriptions[i].ToString();

            // Truncate long objectives so they don't overflow the HUD strip.
            if (Str.Len() > ValdruunConstants::QuestTrackerMaxObjectiveChars)
            {
                // Left() trims to N chars; append Unicode ellipsis (U+2026).
                Str = Str.Left(ValdruunConstants::QuestTrackerMaxObjectiveChars)
                      + TEXT("\u2026");
            }

            return FText::FromString(Str);
        }
    }

    // All objectives completed but quest not yet finalized — show nothing.
    return FText::GetEmpty();
}

bool UVQuestTrackerWidget::ShouldBeVisible() const
{
    // Hide during combat, cinematics, and menu screens.
    if (bCombatActive || bCutsceneActive || bMenuOpen) { return false; }

    // Hide if the subsystem is unavailable.
    if (!CachedQuestManager.IsValid()) { return false; }

    // Hide if no quest is tracked.
    return !CachedQuestManager->GetTrackedQuestID().IsNone();
}

int32 UVQuestTrackerWidget::GetActiveQuestCount() const
{
    if (!CachedQuestManager.IsValid()) { return 0; }
    return CachedQuestManager->GetAllActiveQuests().Num();
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVQuestTrackerWidget::RefreshVisibility()
{
    const bool bNowVisible = ShouldBeVisible();
    if (bNowVisible != bWasVisible)
    {
        bWasVisible = bNowVisible;
        OnVisibilityChanged(bNowVisible);
    }
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVQuestTrackerWidget::HandleTrackedQuestChanged(FName NewQuestID)
{
    // The tracked quest itself changed — refresh both content and visibility.
    OnTrackerContentChanged();
    RefreshVisibility();
}

void UVQuestTrackerWidget::HandleObjectiveCompleted(FName QuestID, FName ObjectiveID)
{
    // Only refresh if the completed objective was inside the tracked quest.
    // Completing an objective in a different quest should not flicker the tracker.
    if (CachedQuestManager.IsValid() && QuestID == CachedQuestManager->GetTrackedQuestID())
    {
        OnTrackerContentChanged();
    }
}

void UVQuestTrackerWidget::HandleQuestCompleted(FName QuestID)
{
    // VQuestManager::FinalizeQuestCompletion already calls SetTrackedQuest(NAME_None)
    // if this was the tracked quest, so HandleTrackedQuestChanged will fire.
    // This handler is a safety-net visibility refresh in case the subsystem
    // sequence differs slightly on a future refactor.
    RefreshVisibility();
}

void UVQuestTrackerWidget::HandleCombatStarted(FName FirstEnemy, bool bIsBoss)
{
    bCombatActive = true;
    RefreshVisibility();
}

void UVQuestTrackerWidget::HandleCombatEnded(bool bVictory, int32 Gold, int32 XP)
{
    bCombatActive = false;
    RefreshVisibility();
}

void UVQuestTrackerWidget::HandleCinematicStarted(FName CinematicID)
{
    bCutsceneActive = true;
    RefreshVisibility();
}

void UVQuestTrackerWidget::HandleCinematicEnded(FName CinematicID, bool bWasSkipped)
{
    bCutsceneActive = false;
    RefreshVisibility();
}
