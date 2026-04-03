#include "VLevelUpWidget.h"
#include "VExperienceManager.h"
#include "Engine/GameInstance.h"


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVLevelUpWidget::InitializeForResult(const FVLevelUpResult& InResult)
{
    // Store the result so Blueprint can access it at any time via GetCurrentResult().
    CurrentResult = InResult;

    UE_LOG(LogTemp, Log,
        TEXT("UVLevelUpWidget: Initializing for '%s'  -  Lv%d → Lv%d. "
             "HP+%.0f ATK+%.0f DEF+%.0f SPD+%.0f MAG+%.0f RES+%.0f. "
             "SP: +%d. Landmark: %s"),
        *InResult.CharacterID.ToString(),
        InResult.OldLevel, InResult.NewLevel,
        InResult.StatDelta.MaxHP,
        InResult.StatDelta.ATK,
        InResult.StatDelta.DEF,
        InResult.StatDelta.SPD,
        InResult.StatDelta.MAG,
        InResult.StatDelta.RES,
        InResult.SkillPointsAwarded,
        InResult.LandmarkBonusText.IsEmpty() ? TEXT("(none)") : *InResult.LandmarkBonusText.ToString());

    // Fire the Blueprint implementation hook so BP_LevelUpWidget can populate
    // all visual elements (portrait, level number, stat rows, SP, landmark panel).
    OnLevelUpDataReady(InResult);
}

FVLevelUpResult UVLevelUpWidget::GetCurrentResult() const
{
    return CurrentResult;
}


// =============================================================================
// PLAYER INPUT  -  CONTINUE BUTTON
// =============================================================================

void UVLevelUpWidget::OnContinuePressed()
{
    // Notify Blueprint so it can play a dismiss animation or sound.
    // VExperienceManager will remove the widget immediately after this call,
    // so animations should already be complete (or triggered here for a 1-frame flash).
    OnDismissRequested();

    // Notify VExperienceManager that this widget is done.
    // It will call RemoveFromParent() on this widget and show the next queued
    // level-up result (if any), or clear bDisplayingLevelUp if the queue is empty.
    UGameInstance* GI = GetGameInstance();
    UVExperienceManager* ExpMgr = GI ? GI->GetSubsystem<UVExperienceManager>() : nullptr;

    if (ExpMgr)
    {
        ExpMgr->NotifyLevelUpDismissed();
    }
    else
    {
        // If the subsystem is somehow gone, remove ourselves to avoid being stuck.
        UE_LOG(LogTemp, Error,
            TEXT("UVLevelUpWidget::OnContinuePressed  -  VExperienceManager not found. "
                 "Calling RemoveFromParent() directly as a fallback."));
        RemoveFromParent();
    }
}
