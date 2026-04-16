#include "World/VPuzzleHintSystem.h"
#include "World/VDifficultySubsystem.h"
#include "VGameConstants.h"

using namespace ValdruunConstants;

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVPuzzleHintSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Start the repeating 30-second tick that drives all puzzle hint timers.
    // A single shared timer is more efficient than one per puzzle.
    if (UWorld* World = GetGameInstance()->GetWorld())
    {
        World->GetTimerManager().SetTimer(
            TickTimerHandle,
            this,
            &UVPuzzleHintSystem::TickPuzzleTimers,
            PuzzleHintTickInterval,
            /*bLoop=*/true);
    }
}

void UVPuzzleHintSystem::Deinitialize()
{
    // TIMER_SAFETY_PATTERN: clear the shared tick timer before the subsystem
    // is destroyed so TickPuzzleTimers() cannot fire during shutdown.
    if (UWorld* World = GetGameInstance()->GetWorld())
    {
        World->GetTimerManager().ClearTimer(TickTimerHandle);
    }

    PuzzleTimers.Empty();
    HintLevelsGiven.Empty();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVPuzzleHintSystem::NotifyPuzzleEntered(FName PuzzleID)
{
    if (PuzzleID.IsNone())
    {
        return;
    }

    // Idempotent — if already tracking this puzzle, keep the existing timer.
    // This handles re-entries (player left briefly and came back) gracefully.
    if (!PuzzleTimers.Contains(PuzzleID))
    {
        PuzzleTimers.Add(PuzzleID, 0.0f);
    }
}

void UVPuzzleHintSystem::NotifyPuzzleExited(FName PuzzleID)
{
    // Discard elapsed time — re-entry restarts the hint clock.
    // Hint levels already given are NOT cleared here, only the timer.
    // This means if the player already received a hint, re-entry resumes
    // from the next tier (they don't see the same hint twice).
    PuzzleTimers.Remove(PuzzleID);
}

void UVPuzzleHintSystem::NotifyPuzzleSolved(FName PuzzleID)
{
    // Clear both maps — solved puzzles never trigger hints.
    PuzzleTimers.Remove(PuzzleID);
    HintLevelsGiven.Remove(PuzzleID);
}

void UVPuzzleHintSystem::DeliverHint(FName PuzzleID)
{
    if (!PuzzleTimers.Contains(PuzzleID))
    {
        // Puzzle is not active — no hint to deliver.
        return;
    }

    const int32 CurrentLevel = HintLevelsGiven.FindRef(PuzzleID);  // 0 if not in map
    const int32 NextLevel    = CurrentLevel + 1;

    if (NextLevel > 3)
    {
        // All three hint tiers have already been delivered.
        return;
    }

    // Record that this tier has been delivered.
    HintLevelsGiven.FindOrAdd(PuzzleID) = NextLevel;

    // Retrieve and broadcast the hint text.
    const FText HintText = GetHintText(PuzzleID, NextLevel);
    OnPuzzleHintDelivered.Broadcast(PuzzleID, NextLevel, HintText);
}

FText UVPuzzleHintSystem::GetHintText(FName PuzzleID, int32 HintLevel) const
{
    // Dispatch to known puzzle IDs first, then fall back to a generic message.
    // Hint text is authored here in C++ so localization can wrap NSLOCTEXT.
    // Designers add new PuzzleID branches as the world is built out.

    if (PuzzleID == FName("puzzle_seal_lock"))
    {
        switch (HintLevel)
        {
        case 1:
            return NSLOCTEXT("VPuzzle", "SealLock_L1",
                "The Resonance Disc responds to certain glyphs. "
                "Look for the matching symbols carved near the entrance.");
        case 2:
            return NSLOCTEXT("VPuzzle", "SealLock_L2",
                "Each glyph corresponds to an element. "
                "Align the Disc to the same element order as the wall reliefs, "
                "reading left to right.");
        case 3:
            return NSLOCTEXT("VPuzzle", "SealLock_L3",
                "The correct sequence is: Shadow, Fire, Water. "
                "Rotate the Disc until each segment matches that order, "
                "then press the central lock.");
        default: break;
        }
    }

    if (PuzzleID == FName("puzzle_ley_bridge"))
    {
        switch (HintLevel)
        {
        case 1:
            return NSLOCTEXT("VPuzzle", "LeyBridge_L1",
                "The bridge panels activate in the order the Ley Beacons were originally lit. "
                "The beacons still flicker — watch the timing.");
        case 2:
            return NSLOCTEXT("VPuzzle", "LeyBridge_L2",
                "Count the flicker bursts on each beacon — the number of bursts "
                "is the panel's step in the sequence.");
        case 3:
            return NSLOCTEXT("VPuzzle", "LeyBridge_L3",
                "Beacon sequence: North (2 bursts), East (1 burst), South (3 bursts), "
                "West (2 bursts). Step on each panel in that order.");
        default: break;
        }
    }

    // Generic fallback for puzzles not yet authored in C++.
    switch (HintLevel)
    {
    case 1:
        return NSLOCTEXT("VPuzzle", "Generic_L1",
            "Look carefully at the environment for recurring patterns or symbols.");
    case 2:
        return NSLOCTEXT("VPuzzle", "Generic_L2",
            "The solution relates to the objects in this room. "
            "Try interacting with each one in turn.");
    case 3:
        return NSLOCTEXT("VPuzzle", "Generic_L3",
            "The answer is in front of you. Take a moment and observe "
            "what changes when you interact with different elements.");
    default:
        return NSLOCTEXT("VPuzzle", "Generic_None",
            "No further hints are available for this puzzle.");
    }
}

int32 UVPuzzleHintSystem::GetCurrentHintLevel(FName PuzzleID) const
{
    // FindRef returns 0 for absent keys — 0 means no hints delivered.
    return HintLevelsGiven.FindRef(PuzzleID);
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL
// ─────────────────────────────────────────────────────────────────────────────

void UVPuzzleHintSystem::TickPuzzleTimers()
{
    // Only offer hints if difficulty allows it.
    if (!ShouldHint())
    {
        return;
    }

    // Increment each active puzzle's elapsed time by the tick interval (30 s).
    // The tick interval IS the increment — this avoids storing a separate
    // last-tick timestamp and keeps the logic O(N) per tick.
    for (auto& Pair : PuzzleTimers)
    {
        Pair.Value += PuzzleHintTickInterval;
        CheckThresholdsForPuzzle(Pair.Key, Pair.Value);
    }
}

void UVPuzzleHintSystem::CheckThresholdsForPuzzle(FName PuzzleID, float ElapsedSeconds)
{
    const int32 CurrentLevel = HintLevelsGiven.FindRef(PuzzleID);

    // HINT GATING: tiers unlock in order 1 → 2 → 3.
    // L1 becomes available with no prerequisite.
    // L2 only unlocks after L1 has been delivered (CurrentLevel >= 1).
    // L3 only unlocks after L2 has been delivered (CurrentLevel >= 2).

    const int32 NextLevel = CurrentLevel + 1;
    if (NextLevel > 3)
    {
        // All tiers delivered — nothing left to check.
        return;
    }

    const float Threshold = GetThresholdForLevel(NextLevel);
    if (ElapsedSeconds >= Threshold)
    {
        // Threshold crossed — offer the hint. The player must accept via Blueprint
        // before the text is delivered; we broadcast the "available" delegate here.
        OnPuzzleHintAvailable.Broadcast(PuzzleID, NextLevel);
    }
}

float UVPuzzleHintSystem::GetThresholdForLevel(int32 Level) const
{
    // Look up the current difficulty — thresholds scale with difficulty tier.
    // Nullborn returns FLT_MAX so thresholds are never crossed.
    UVDifficultySubsystem* DiffSys =
        GetGameInstance()->GetSubsystem<UVDifficultySubsystem>();

    const EVDifficulty Difficulty = DiffSys
        ? DiffSys->GetCurrentDifficulty()
        : EVDifficulty::Unveiled;  // Safe fallback if subsystem not ready.

    switch (Difficulty)
    {
    case EVDifficulty::WovenPath:
        // Easy: hints come sooner — 3, 7, 12 minutes.
        switch (Level)
        {
        case 1: return PuzzleHintWoven_L1;   // 180 s
        case 2: return PuzzleHintWoven_L2;   // 420 s
        case 3: return PuzzleHintWoven_L3;   // 720 s
        default: return FLT_MAX;
        }

    case EVDifficulty::Unveiled:
        // Normal: 5, 10, 15 minutes.
        switch (Level)
        {
        case 1: return PuzzleHintUnveiled_L1;  // 300 s
        case 2: return PuzzleHintUnveiled_L2;  // 600 s
        case 3: return PuzzleHintUnveiled_L3;  // 900 s
        default: return FLT_MAX;
        }

    case EVDifficulty::Nullborn:
        // Hard: hints are never offered. FLT_MAX ensures the threshold is
        // never crossed regardless of elapsed time.
        return FLT_MAX;

    default:
        return FLT_MAX;
    }
}

bool UVPuzzleHintSystem::ShouldHint() const
{
    UVDifficultySubsystem* DiffSys =
        GetGameInstance()->GetSubsystem<UVDifficultySubsystem>();

    if (!DiffSys)
    {
        // Cannot determine difficulty — default to allowing hints.
        return true;
    }

    // GDD § 7: Nullborn (Hard) never receives hints. All other difficulties do.
    return DiffSys->GetCurrentDifficulty() != EVDifficulty::Nullborn;
}
