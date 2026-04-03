#include "VDifficultySubsystem.h"
#include "VGameConstants.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVDifficultySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Default to Normal difficulty (The Unveiled) at game start.
    // This matches the GDD's intent: Normal is the baseline experience.
    CurrentDifficulty = EVDifficulty::Unveiled;
    CurrentChapter    = 1;

    UE_LOG(LogTemp, Log,
        TEXT("UVDifficultySubsystem: Initialized. Default difficulty: The Unveiled (Normal)."));
}


// =============================================================================
// DIFFICULTY  -  GET / SET
// =============================================================================

EVDifficulty UVDifficultySubsystem::GetCurrentDifficulty() const
{
    // Always query this at the moment you need it  -  never cache.
    // Difficulty can change at any inn without warning.
    return CurrentDifficulty;
}

void UVDifficultySubsystem::SetDifficulty(EVDifficulty NewDifficulty)
{
    if (CurrentDifficulty == NewDifficulty)
    {
        // No change  -  no need to broadcast or log.
        return;
    }

    const EVDifficulty OldDifficulty = CurrentDifficulty;
    CurrentDifficulty = NewDifficulty;

    UE_LOG(LogTemp, Log,
        TEXT("UVDifficultySubsystem: Difficulty changed from %d to %d. "
             "All scaling systems will read the new values at their next query."),
        static_cast<int32>(OldDifficulty),
        static_cast<int32>(NewDifficulty));

    // Notify all listening systems (VBreakSystem, VBurstSystem, spawn systems, etc.)
    OnDifficultyChanged.Broadcast(NewDifficulty);
}


// =============================================================================
// DIFFICULTY MULTIPLIERS
// =============================================================================

float UVDifficultySubsystem::GetEnemyHPMultiplier() const
{
    // GDD § 4.1: Easy 0.70 | Normal 1.00 | Hard 1.40
    switch (CurrentDifficulty)
    {
    case EVDifficulty::WovenPath: return ValdruunConstants::EasyEnemyHPMultiplier;
    case EVDifficulty::Unveiled:  return ValdruunConstants::NormalEnemyHPMultiplier;
    case EVDifficulty::Nullborn:  return ValdruunConstants::HardEnemyHPMultiplier;
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::GetEnemyHPMultiplier  -  Unrecognized difficulty. Returning 1.0."));
        return 1.0f;
    }
}

float UVDifficultySubsystem::GetEnemyATKMultiplier() const
{
    // GDD § 4.1: Easy 0.60 | Normal 1.00 | Hard 1.50
    switch (CurrentDifficulty)
    {
    case EVDifficulty::WovenPath: return ValdruunConstants::EasyEnemyATKMultiplier;
    case EVDifficulty::Unveiled:  return ValdruunConstants::NormalEnemyATKMultiplier;
    case EVDifficulty::Nullborn:  return ValdruunConstants::HardEnemyATKMultiplier;
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::GetEnemyATKMultiplier  -  Unrecognized difficulty. Returning 1.0."));
        return 1.0f;
    }
}

float UVDifficultySubsystem::GetPartyHPMultiplier() const
{
    // GDD § 4.1: Easy 1.30 | Normal 1.00 | Hard 0.80
    switch (CurrentDifficulty)
    {
    case EVDifficulty::WovenPath: return ValdruunConstants::EasyPartyHPMultiplier;
    case EVDifficulty::Unveiled:  return ValdruunConstants::NormalPartyHPMultiplier;
    case EVDifficulty::Nullborn:  return ValdruunConstants::HardPartyHPMultiplier;
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::GetPartyHPMultiplier  -  Unrecognized difficulty. Returning 1.0."));
        return 1.0f;
    }
}

float UVDifficultySubsystem::GetBurstBarFillMultiplier() const
{
    // GDD § 4.1: Easy 1.40 | Normal 1.00 | Hard 0.75
    // VBurstSystem::AddBurstCharge() multiplies the fill amount by this value.
    switch (CurrentDifficulty)
    {
    case EVDifficulty::WovenPath: return ValdruunConstants::EasyBurstFillMultiplier;
    case EVDifficulty::Unveiled:  return ValdruunConstants::NormalBurstFillMultiplier;
    case EVDifficulty::Nullborn:  return ValdruunConstants::HardBurstFillMultiplier;
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::GetBurstBarFillMultiplier  -  Unrecognized difficulty. Returning 1.0."));
        return 1.0f;
    }
}

int32 UVDifficultySubsystem::GetNullShieldModifier() const
{
    // GDD § 4.1: Easy -1 (fewer shields) | Normal 0 | Hard +1 (extra shield)
    // VBreakSystem clamps total layers to a minimum of 1 after applying this.
    switch (CurrentDifficulty)
    {
    case EVDifficulty::WovenPath: return ValdruunConstants::EasyNullShieldModifier;
    case EVDifficulty::Unveiled:  return ValdruunConstants::NormalNullShieldModifier;
    case EVDifficulty::Nullborn:  return ValdruunConstants::HardNullShieldModifier;
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::GetNullShieldModifier  -  Unrecognized difficulty. Returning 0."));
        return 0;
    }
}

float UVDifficultySubsystem::GetNullriftAccumulationMultiplier() const
{
    // GDD § 4.1: Easy 0.50 | Normal 1.00 | Hard 1.40
    // VLeyLineSubsystem multiplies zone Nullrift growth by this value.
    switch (CurrentDifficulty)
    {
    case EVDifficulty::WovenPath: return ValdruunConstants::NullriftEasyMultiplier;
    case EVDifficulty::Unveiled:  return ValdruunConstants::NullriftNormalMultiplier;
    case EVDifficulty::Nullborn:  return ValdruunConstants::NullriftHardMultiplier;
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::GetNullriftAccumulationMultiplier  -  Unrecognized difficulty. Returning 1.0."));
        return 1.0f;
    }
}

float UVDifficultySubsystem::GetBurstPhaseDurationModifier() const
{
    // Only Hard difficulty modifies the Burst Phase duration.
    // Hard: -1 second (shorter window). Easy/Normal: no penalty.
    // Added to the base duration inside VBurstSystem::GetBurstPhaseDuration().
    switch (CurrentDifficulty)
    {
    case EVDifficulty::WovenPath: return 0.0f;
    case EVDifficulty::Unveiled:  return 0.0f;
    case EVDifficulty::Nullborn:  return ValdruunConstants::HardBurstPhasePenalty;  // -1.0
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::GetBurstPhaseDurationModifier  -  Unrecognized difficulty. Returning 0.0."));
        return 0.0f;
    }
}

float UVDifficultySubsystem::GetCampRestorePercent() const
{
    // When the player camps without an inn, HP/MP restoration is reduced on Hard.
    // Easy/Normal: 60% restore | Hard: 40% restore (GDD § 4.1)
    switch (CurrentDifficulty)
    {
    case EVDifficulty::WovenPath: return ValdruunConstants::CampRestRestorePercent;   // 0.60
    case EVDifficulty::Unveiled:  return ValdruunConstants::CampRestRestorePercent;   // 0.60
    case EVDifficulty::Nullborn:  return ValdruunConstants::HardCampRestPercent;      // 0.40
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::GetCampRestorePercent  -  Unrecognized difficulty. Returning 0.6."));
        return ValdruunConstants::CampRestRestorePercent;
    }
}


// =============================================================================
// CHAPTER SCALING
// =============================================================================

float UVDifficultySubsystem::GetChapterScalingMultiplier(int32 Chapter) const
{
    // Clamp to valid chapter range. Chapter 0 or below gets Chapter 1 scaling;
    // chapters beyond TotalGameChapters get the final chapter's scaling.
    const int32 ClampedChapter = FMath::Clamp(Chapter, 1, ValdruunConstants::TotalGameChapters);

    // ChapterScalingValues is indexed 0-based (index 0 = Chapter 1).
    const int32 Index = ClampedChapter - 1;

    return ValdruunConstants::ChapterScalingValues[Index];
}

void UVDifficultySubsystem::SetCurrentChapter(int32 NewChapter)
{
    if (NewChapter < 1 || NewChapter > ValdruunConstants::TotalGameChapters)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVDifficultySubsystem::SetCurrentChapter  -  Chapter %d is out of range (1–%d). "
                 "Chapter not updated."),
            NewChapter, ValdruunConstants::TotalGameChapters);
        return;
    }

    CurrentChapter = NewChapter;

    UE_LOG(LogTemp, Log,
        TEXT("UVDifficultySubsystem: Chapter set to %d. "
             "Enemy chapter scaling multiplier: %.2f."),
        CurrentChapter,
        GetChapterScalingMultiplier(CurrentChapter));
}

int32 UVDifficultySubsystem::GetCurrentChapter() const
{
    return CurrentChapter;
}
