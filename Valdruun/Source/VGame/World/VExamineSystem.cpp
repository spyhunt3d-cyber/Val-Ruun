#include "VExamineSystem.h"

#include "VGameConstants.h"
#include "Quests/VQuestManager.h"
#include "Companions/VCompanionManager.h"
#include "World/VZoneManager.h"
#include "Engine/World.h"

AVExamineSystem::AVExamineSystem()
{
    // Examine actors are purely data/event — no tick needed.
    PrimaryActorTick.bCanEverTick = false;
}

void AVExamineSystem::BeginPlay()
{
    Super::BeginPlay();

    if (!ExamineData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVExamineSystem: No ExamineData assigned on %s — actor will never interact."),
            *GetName());
    }
}

// ------------------------------------------------------------------
// IVInteractable interface
// ------------------------------------------------------------------

FText AVExamineSystem::GetInteractPromptText_Implementation() const
{
    // "Examine" is the standard prompt for all examine points.
    return NSLOCTEXT("VExamineSystem", "PromptExamine", "Examine");
}

void AVExamineSystem::Interact_Implementation(AVValdruunPlayerController* PlayerController)
{
    if (!ExamineData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVExamineSystem::Interact: No ExamineData on %s."), *GetName());
        return;
    }

    const FText DisplayText   = ResolveDisplayText();
    const bool  bHasComment   = ShouldShowCompanionComment();
    const FText CompanionText = bHasComment ? ExamineData->CompanionCommentText : FText::GetEmpty();

    // Broadcast to any C++ listeners (e.g. achievement tracker).
    OnExamineTriggered.Broadcast(ExamineData->ExamineID, DisplayText, bHasComment);

    // Notify Blueprint to show the popup widget.
    OnExaminePopupRequested(DisplayText, CompanionText, bHasComment);

    UE_LOG(LogTemp, Log,
        TEXT("AVExamineSystem: Player examined '%s' (CompanionComment=%d)."),
        *ExamineData->ExamineID.ToString(), (int32)bHasComment);
}

bool AVExamineSystem::CanInteract_Implementation(AVValdruunPlayerController* PlayerController) const
{
    if (!ExamineData)
    {
        return false;
    }

    // Chapter gate: hide interact prompt before the required chapter.
    if (ExamineData->RequiredChapter > 0)
    {
        if (UWorld* World = GetWorld())
        {
            if (UGameInstance* GI = World->GetGameInstance())
            {
                // VZoneManager is the authoritative source for the current chapter index.
                if (UVZoneManager* ZM = GI->GetSubsystem<UVZoneManager>())
                {
                    if (ZM->GetCurrentChapter() < ExamineData->RequiredChapter)
                    {
                        return false;
                    }
                }
            }
        }
    }

    return true;
}

// ------------------------------------------------------------------
// Private helpers
// ------------------------------------------------------------------

FText AVExamineSystem::ResolveDisplayText() const
{
    if (!ExamineData)
    {
        return FText::GetEmpty();
    }

    // Check alternate text gate first.
    if (ExamineData->AlternateRequiredFlag != NAME_None && !ExamineData->AlternateText.IsEmpty())
    {
        if (UWorld* World = GetWorld())
        {
            if (UGameInstance* GI = World->GetGameInstance())
            {
                if (UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>())
                {
                    if (QM->GetFlag(ExamineData->AlternateRequiredFlag) != 0)
                    {
                        return ExamineData->AlternateText;
                    }
                }
            }
        }
    }

    return ExamineData->ExamineText;
}

bool AVExamineSystem::ShouldShowCompanionComment() const
{
    if (!ExamineData || ExamineData->CompanionCommentCompanionID == NAME_None)
    {
        return false;
    }

    if (!ExamineData->CompanionCommentText.IsEmpty() == false)
    {
        return false;
    }

    if (UWorld* World = GetWorld())
    {
        if (UGameInstance* GI = World->GetGameInstance())
        {
            if (UVCompanionManager* CM = GI->GetSubsystem<UVCompanionManager>())
            {
                return CM->IsCompanionActive(ExamineData->CompanionCommentCompanionID);
            }
        }
    }

    return false;
}
