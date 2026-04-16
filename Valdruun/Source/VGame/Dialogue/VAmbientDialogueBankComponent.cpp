#include "Dialogue/VAmbientDialogueBankComponent.h"

// VQuestManager  -  GetFlag() used to evaluate RequiredFlag / ExcludeAfterFlag.
#include "Quests/VQuestManager.h"

// GameInstance  -  subsystem access.
#include "Engine/GameInstance.h"

// UWorld  -  GetTimeSeconds() for cooldown tracking.
#include "Engine/World.h"

// FMath::RandRange and FMath::FRandRange  -  weighted random selection.
#include "Math/UnrealMathUtility.h"

// VGameConstants  -  AmbientLineDefaultCooldownSeconds.
#include "VGameConstants.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVAmbientDialogueBankComponent::UVAmbientDialogueBankComponent()
{
    // This component runs no per-frame logic  -  all work is on-demand in TryGetLine().
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// PUBLIC API
// =============================================================================

bool UVAmbientDialogueBankComponent::TryGetLine(FText& OutLineText, FName& OutVoiceLineID)
{
    // Nothing to pick from if the bank isn't assigned or is empty.
    if (!BankAsset || BankAsset->Lines.IsEmpty())
    {
        return false;
    }

    const float CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

    // --- Build the list of eligible lines with their accumulated weights ---
    // We collect (line index, cumulative weight) pairs so we can do a single
    // weighted random pass without allocating extra memory per call.
    struct FEligibleEntry
    {
        int32 LineIndex;
        float CumulativeWeight;
    };

    TArray<FEligibleEntry> Eligible;
    float TotalWeight = 0.0f;

    for (int32 i = 0; i < BankAsset->Lines.Num(); ++i)
    {
        if (IsLineEligible(i, CurrentTime))
        {
            TotalWeight += BankAsset->Lines[i].Weight;
            Eligible.Add({ i, TotalWeight });
        }
    }

    // No eligible lines found  -  caller falls back to normal dialogue or stays silent.
    if (Eligible.IsEmpty())
    {
        return false;
    }

    // --- Weighted random pick ---
    // Pick a float in [0, TotalWeight) then walk the cumulative list.
    const float Roll = FMath::FRandRange(0.0f, TotalWeight);
    int32 PickedIndex = Eligible.Last().LineIndex; // fallback: last eligible

    for (const FEligibleEntry& Entry : Eligible)
    {
        if (Roll < Entry.CumulativeWeight)
        {
            PickedIndex = Entry.LineIndex;
            break;
        }
    }

    // --- Output and cooldown bookkeeping ---
    const FVAmbientLine& Picked = BankAsset->Lines[PickedIndex];
    OutLineText    = Picked.LineText;
    OutVoiceLineID = Picked.VoiceLineID;
    MarkLinePlayed(PickedIndex, CurrentTime);

    return true;
}


// =============================================================================
// PRIVATE
// =============================================================================

bool UVAmbientDialogueBankComponent::IsLineEligible(int32 LineIndex, float CurrentTime) const
{
    if (!BankAsset || !BankAsset->Lines.IsValidIndex(LineIndex))
    {
        return false;
    }

    const FVAmbientLine& Line = BankAsset->Lines[LineIndex];

    // Zero or negative weight = designer-disabled line.
    if (Line.Weight <= 0.0f)
    {
        return false;
    }

    // Cooldown check: has this line been played too recently?
    const float* LastPlayed = LineLastPlayedTime.Find(LineIndex);
    const float Cooldown    = (BankAsset->CooldownSeconds > 0.0f)
                                ? BankAsset->CooldownSeconds
                                : ValdruunConstants::AmbientLineDefaultCooldownSeconds;

    if (LastPlayed && (CurrentTime - *LastPlayed) < Cooldown)
    {
        return false;
    }

    // Flag checks require the VQuestManager subsystem.
    UWorld* World = GetWorld();
    UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
    UVQuestManager* QuestMgr = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;

    if (QuestMgr)
    {
        // RequiredFlag: line is only eligible if the flag meets the minimum value.
        if (Line.RequiredFlag != NAME_None)
        {
            if (QuestMgr->GetFlag(Line.RequiredFlag) < Line.RequiredFlagMinValue)
            {
                return false;
            }
        }

        // ExcludeAfterFlag: line is suppressed once this flag is set.
        if (Line.ExcludeAfterFlag != NAME_None)
        {
            if (QuestMgr->GetFlag(Line.ExcludeAfterFlag) >= 1)
            {
                return false;
            }
        }
    }
    else if (Line.RequiredFlag != NAME_None)
    {
        // If QuestManager is unreachable and this line has a flag gate,
        // conservatively hide it rather than show a potentially wrong line.
        UE_LOG(LogTemp, Warning,
            TEXT("UVAmbientDialogueBankComponent [%s]: IsLineEligible  -  "
                 "VQuestManager not found. Line '%d' with RequiredFlag '%s' skipped."),
            *GetOwner()->GetName(), LineIndex, *Line.RequiredFlag.ToString());
        return false;
    }

    return true;
}

void UVAmbientDialogueBankComponent::MarkLinePlayed(int32 LineIndex, float CurrentTime)
{
    // Insert or overwrite the last-played time for this line index.
    LineLastPlayedTime.FindOrAdd(LineIndex) = CurrentTime;
}
