#include "VGameSpeedManager.h"

#include "VGameConstants.h"
#include "Save/VValdruunSaveGame.h"
#include "UI/VValdruunGameInstance.h"
#include "Engine/GameInstance.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVGameSpeedManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Load saved speed settings before any actor BeginPlay fires.
    // VValdruunGameInstance is guaranteed to exist by this point  -  it is the
    // subsystem's outer object. Cast failure is an unexpected project config error.
    UVValdruunGameInstance* GI = Cast<UVValdruunGameInstance>(GetGameInstance());
    if (GI)
    {
        const FVSettingsSaveData& Settings = GI->GetCurrentSettings();
        SetSpeedFromSettings(
            Settings.SavedCombatSpeed,
            Settings.SavedDialogueSpeed,
            Settings.SavedOverworldSpeed,
            Settings.SavedCutsceneSpeed);

        UE_LOG(LogTemp, Log,
               TEXT("VGameSpeedManager::Initialize  -  speeds loaded: "
                    "Combat=%.1f Dialogue=%.1f Overworld=%.1f Cutscene=%.1f"),
               SpeedSettings[0], SpeedSettings[1], SpeedSettings[2], SpeedSettings[3]);
    }
    else
    {
        // All four default to 1.0  -  no action needed for the array, just log.
        UE_LOG(LogTemp, Warning,
               TEXT("VGameSpeedManager::Initialize  -  UVValdruunGameInstance not found. "
                    "All speed contexts default to 1.0 until ApplySettings() is called."));
    }
}

void UVGameSpeedManager::Deinitialize()
{
    // No external delegates are bound here  -  nothing to unbind.
    Super::Deinitialize();
}


// =============================================================================
// SPEED QUERIES
// =============================================================================

float UVGameSpeedManager::GetEffectiveMultiplier(EVGameSpeedContext Context) const
{
    // Locked moments always play at real-time regardless of player setting.
    if (LockCount > 0)
    {
        return ValdruunConstants::GameSpeedLocked;   // 1.0f
    }

    return SpeedSettings[static_cast<int32>(Context)];
}

float UVGameSpeedManager::GetRawMultiplier(EVGameSpeedContext Context) const
{
    // Return raw setting  -  bypasses lock. Settings screen uses this to show
    // the player their chosen value even during a locked moment.
    return SpeedSettings[static_cast<int32>(Context)];
}


// =============================================================================
// SPEED SETTERS
// =============================================================================

void UVGameSpeedManager::SetSpeedMultiplier(EVGameSpeedContext Context, float Value)
{
    const float Validated = ValidateSpeedValue(Context, Value);
    const int32 Idx       = static_cast<int32>(Context);

    // Skip broadcast if nothing changed  -  prevents redundant UI rebuilds.
    if (FMath::IsNearlyEqual(SpeedSettings[Idx], Validated))
    {
        return;
    }

    SpeedSettings[Idx] = Validated;
    BroadcastSpeedChanged(Context);
}

void UVGameSpeedManager::SetSpeedFromSettings(
    float InCombat, float InDialogue, float InOverworld, float InCutscene)
{
    // Validate and store all four without broadcasting yet.
    SpeedSettings[static_cast<int32>(EVGameSpeedContext::Combat)]    = ValidateSpeedValue(EVGameSpeedContext::Combat,    InCombat);
    SpeedSettings[static_cast<int32>(EVGameSpeedContext::Dialogue)]  = ValidateSpeedValue(EVGameSpeedContext::Dialogue,  InDialogue);
    SpeedSettings[static_cast<int32>(EVGameSpeedContext::Overworld)] = ValidateSpeedValue(EVGameSpeedContext::Overworld, InOverworld);
    SpeedSettings[static_cast<int32>(EVGameSpeedContext::Cutscene)]  = ValidateSpeedValue(EVGameSpeedContext::Cutscene,  InCutscene);

    // Broadcast for all four so all listeners rebuild their cached rates in one go.
    BroadcastSpeedChanged(EVGameSpeedContext::Combat);
    BroadcastSpeedChanged(EVGameSpeedContext::Dialogue);
    BroadcastSpeedChanged(EVGameSpeedContext::Overworld);
    BroadcastSpeedChanged(EVGameSpeedContext::Cutscene);
}


// =============================================================================
// LOCKED MOMENT API
// =============================================================================

void UVGameSpeedManager::NotifyLockedMomentStarted(FName Reason)
{
    const bool bWasUnlocked = (LockCount == 0);
    LockCount++;

    UE_LOG(LogTemp, Log,
           TEXT("VGameSpeedManager  -  lock started: '%s' (LockCount=%d)"),
           *Reason.ToString(), LockCount);

    // Only broadcast on the first lock (0 → 1)  -  listeners should not receive
    // spurious events for nested locks that don't change the effective multiplier.
    if (bWasUnlocked)
    {
        BroadcastSpeedChanged(EVGameSpeedContext::Combat);
        BroadcastSpeedChanged(EVGameSpeedContext::Dialogue);
        BroadcastSpeedChanged(EVGameSpeedContext::Overworld);
        BroadcastSpeedChanged(EVGameSpeedContext::Cutscene);
    }
}

void UVGameSpeedManager::NotifyLockedMomentEnded(FName Reason)
{
    if (LockCount <= 0)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VGameSpeedManager::NotifyLockedMomentEnded('%s')  -  "
                    "called without a matching NotifyLockedMomentStarted. "
                    "LockCount is already 0."),
               *Reason.ToString());
        return;
    }

    LockCount--;

    UE_LOG(LogTemp, Log,
           TEXT("VGameSpeedManager  -  lock ended: '%s' (LockCount=%d)"),
           *Reason.ToString(), LockCount);

    // Only broadcast on the final unlock (1 → 0)  -  effective multiplier only
    // changes at this transition.
    if (LockCount == 0)
    {
        BroadcastSpeedChanged(EVGameSpeedContext::Combat);
        BroadcastSpeedChanged(EVGameSpeedContext::Dialogue);
        BroadcastSpeedChanged(EVGameSpeedContext::Overworld);
        BroadcastSpeedChanged(EVGameSpeedContext::Cutscene);
    }
}


// =============================================================================
// COMBAT DELAY HELPERS
// =============================================================================

float UVGameSpeedManager::GetTurnTransitionDelay() const
{
    const float Multiplier = GetEffectiveMultiplier(EVGameSpeedContext::Combat);

    // Multiplier > 1 means "faster"  -  divide the base delay.
    // Guard against division-by-zero (Instant mode is not valid for Combat,
    // but validate defensively).
    if (FMath::IsNearlyZero(Multiplier))
    {
        return ValdruunConstants::CombatSpeedMinDelay;
    }

    // Clamp to CombatSpeedMinDelay so extremely high speeds (3×) don't cause
    // sub-frame delays that could break Blueprint sequence nodes.
    return FMath::Max(
        ValdruunConstants::CombatSpeedMinDelay,
        ValdruunConstants::CombatTurnTransitionDelay / Multiplier);
}

float UVGameSpeedManager::GetEnemyActionDelay() const
{
    const float Multiplier = GetEffectiveMultiplier(EVGameSpeedContext::Combat);

    if (FMath::IsNearlyZero(Multiplier))
    {
        return ValdruunConstants::CombatSpeedMinDelay;
    }

    return FMath::Max(
        ValdruunConstants::CombatSpeedMinDelay,
        ValdruunConstants::CombatEnemyActionDelay / Multiplier);
}

bool UVGameSpeedManager::IsDialogueInstant() const
{
    // SavedDialogueSpeed == 0.0 is the Instant setting.
    // We check the effective multiplier so Instant is also suppressed during locked moments.
    return FMath::IsNearlyZero(GetEffectiveMultiplier(EVGameSpeedContext::Dialogue));
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

float UVGameSpeedManager::ValidateSpeedValue(EVGameSpeedContext Context, float Value) const
{
    // Each context accepts a specific set of float values.
    // Snap to the nearest valid value to be robust against minor floating-point drift
    // from save data or settings slider rounding.
    switch (Context)
    {
        case EVGameSpeedContext::Combat:
        {
            // 1x / 1.5x / 2x / 3x
            constexpr float ValidCombat[] = { 1.0f, 1.5f, 2.0f, 3.0f };
            float Best = ValidCombat[0];
            float BestDelta = FMath::Abs(Value - Best);
            for (float V : ValidCombat)
            {
                const float D = FMath::Abs(Value - V);
                if (D < BestDelta) { Best = V; BestDelta = D; }
            }
            if (!FMath::IsNearlyEqual(Value, Best, 0.01f))
            {
                UE_LOG(LogTemp, Warning,
                       TEXT("VGameSpeedManager: Combat speed %.2f is not a valid step. "
                            "Snapping to %.2f."), Value, Best);
            }
            return Best;
        }

        case EVGameSpeedContext::Dialogue:
        {
            // 0x (Instant) / 1x / 1.5x / 2x
            constexpr float ValidDialogue[] = { 0.0f, 1.0f, 1.5f, 2.0f };
            float Best = ValidDialogue[1];   // Default to 1×  -  not Instant
            float BestDelta = FMath::Abs(Value - Best);
            for (float V : ValidDialogue)
            {
                const float D = FMath::Abs(Value - V);
                if (D < BestDelta) { Best = V; BestDelta = D; }
            }
            if (!FMath::IsNearlyEqual(Value, Best, 0.01f))
            {
                UE_LOG(LogTemp, Warning,
                       TEXT("VGameSpeedManager: Dialogue speed %.2f is not a valid step. "
                            "Snapping to %.2f."), Value, Best);
            }
            return Best;
        }

        case EVGameSpeedContext::Overworld:
        case EVGameSpeedContext::Cutscene:
        {
            // 1x / 1.5x / 2x
            constexpr float ValidStd[] = { 1.0f, 1.5f, 2.0f };
            float Best = ValidStd[0];
            float BestDelta = FMath::Abs(Value - Best);
            for (float V : ValidStd)
            {
                const float D = FMath::Abs(Value - V);
                if (D < BestDelta) { Best = V; BestDelta = D; }
            }
            if (!FMath::IsNearlyEqual(Value, Best, 0.01f))
            {
                UE_LOG(LogTemp, Warning,
                       TEXT("VGameSpeedManager: Overworld/Cutscene speed %.2f is not a valid step. "
                            "Snapping to %.2f."), Value, Best);
            }
            return Best;
        }

        default:
            return 1.0f;
    }
}

void UVGameSpeedManager::BroadcastSpeedChanged(EVGameSpeedContext Context)
{
    // Pass the effective multiplier (post-lock) so listeners do not need
    // to call GetEffectiveMultiplier() themselves.
    OnGameSpeedChanged.Broadcast(Context, GetEffectiveMultiplier(Context));
}
