#include "Dialogue/VBossDialogueComponent.h"

// VQuestManager  -  GetFlag() used to evaluate flag gates on lines.
#include "Quests/VQuestManager.h"

// GameInstance  -  subsystem access.
#include "Engine/GameInstance.h"

// UWorld  -  GetGameInstance().
#include "Engine/World.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVBossDialogueComponent::UVBossDialogueComponent()
{
    // All work is event-driven — no per-frame logic needed.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// PUBLIC API
// =============================================================================

void UVBossDialogueComponent::TryPlayOpeningLine()
{
    if (!DialogueData)
    {
        return;
    }

    TryFireFromArray(DialogueData->OpeningLines, TEXT("Opening"));
}

void UVBossDialogueComponent::TryPlayPhaseTransitionLine(int32 NewPhaseIndex)
{
    if (!DialogueData)
    {
        return;
    }

    // NewPhaseIndex is 1-based (Phase 2 = 1, Phase 3 = 2).
    // PhaseTransitionLines is 0-based (index 0 = entering Phase 2).
    const int32 ArrayIndex = NewPhaseIndex - 1;

    if (!DialogueData->PhaseTransitionLines.IsValidIndex(ArrayIndex))
    {
        // No transition lines configured for this phase — silent no-op.
        return;
    }

    const FString Context = FString::Printf(TEXT("Phase%d"), NewPhaseIndex + 1);
    TryFireFromArray(DialogueData->PhaseTransitionLines[ArrayIndex].Lines, Context);
}

void UVBossDialogueComponent::TryPlayDefeatLine(bool bTrueEndingEligible)
{
    if (!DialogueData)
    {
        return;
    }

    if (bTrueEndingEligible)
    {
        // True Ending path  -  separate array so the final "Good." line with its
        // special audio bus can be authored entirely independently of the standard path.
        const bool bFired = TryFireFromArray(DialogueData->TrueEndingDefeatLines, TEXT("DefeatTE"));

        if (!bFired)
        {
            // Fallback to standard defeat lines if the True Ending array is empty.
            TryFireFromArray(DialogueData->DefeatLines, TEXT("Defeat"));
        }
    }
    else
    {
        TryFireFromArray(DialogueData->DefeatLines, TEXT("Defeat"));
    }
}


// =============================================================================
// PRIVATE
// =============================================================================

bool UVBossDialogueComponent::IsLineEligible(const FVBossDialogueLine& Line) const
{
    UWorld* World = GetWorld();
    UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
    UVQuestManager* QuestMgr = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;

    if (QuestMgr)
    {
        // RequiredFlagName: line fires only when the flag meets the minimum value.
        if (Line.RequiredFlagName != NAME_None)
        {
            if (QuestMgr->GetFlag(Line.RequiredFlagName) < Line.RequiredFlagMinValue)
            {
                return false;
            }
        }

        // ExcludesIfFlagName: line is suppressed once this flag is set.
        if (Line.ExcludesIfFlagName != NAME_None)
        {
            if (QuestMgr->GetFlag(Line.ExcludesIfFlagName) >= 1)
            {
                return false;
            }
        }
    }
    else if (Line.RequiredFlagName != NAME_None)
    {
        // If QuestManager is unreachable and the line has a flag gate,
        // conservatively hide it — same pattern as VAmbientDialogueBankComponent.
        UE_LOG(LogTemp, Warning,
            TEXT("UVBossDialogueComponent [%s]: IsLineEligible  -  "
                 "VQuestManager not found. Line with RequiredFlagName '%s' skipped."),
            *GetOwner()->GetName(), *Line.RequiredFlagName.ToString());
        return false;
    }

    return true;
}

FName UVBossDialogueComponent::MakeLineKey(const FString& Context, int32 LineIndex) const
{
    // Key format: "<BossID>_<Context>_<LineIndex>"
    // e.g. "VorynArchon_Phase2_0"
    const FString BossIDStr = DialogueData ? DialogueData->BossID.ToString() : TEXT("Unknown");
    return FName(*FString::Printf(TEXT("%s_%s_%d"), *BossIDStr, *Context, LineIndex));
}

void UVBossDialogueComponent::FireLine(const FVBossDialogueLine& Line,
                                       const FString& Context, int32 LineIndex)
{
    if (Line.bIsOneShot)
    {
        PlayedLineKeys.Add(MakeLineKey(Context, LineIndex));
    }

    const FName BossID = DialogueData ? DialogueData->BossID : NAME_None;

    UE_LOG(LogTemp, Log,
        TEXT("UVBossDialogueComponent [%s]: firing '%s_%s_%d'  Voice='%s'"),
        *GetOwner()->GetName(),
        *BossID.ToString(),
        *Context,
        LineIndex,
        *Line.VoiceLineID.ToString());

    OnBossDialogueLine.Broadcast(BossID, Line.LineText, Line.VoiceLineID);
}

bool UVBossDialogueComponent::TryFireFromArray(const TArray<FVBossDialogueLine>& Lines,
                                               const FString& Context)
{
    for (int32 i = 0; i < Lines.Num(); ++i)
    {
        const FVBossDialogueLine& Line = Lines[i];

        // Skip one-shots that have already fired this session.
        if (Line.bIsOneShot && PlayedLineKeys.Contains(MakeLineKey(Context, i)))
        {
            continue;
        }

        // Skip lines that fail quest flag gates.
        if (!IsLineEligible(Line))
        {
            continue;
        }

        FireLine(Line, Context, i);
        return true; // fire at most one line per call
    }

    return false;
}
