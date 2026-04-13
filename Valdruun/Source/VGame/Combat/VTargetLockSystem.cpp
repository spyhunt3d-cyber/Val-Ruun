// VTargetLockSystem.cpp
// Phase 75 — Target Lock, AOE Preview & Interrupts

#include "Combat/VTargetLockSystem.h"
#include "Characters/VBaseCharacter.h"

// ── Setup ─────────────────────────────────────────────────────────────────────

void UVTargetLockSystem::InitializeTargets(const TArray<AVBaseCharacter*>& Enemies)
{
    LivingEnemies.Reset();
    for (AVBaseCharacter* Enemy : Enemies)
    {
        if (Enemy)
        {
            LivingEnemies.Add(Enemy);
        }
    }

    if (LivingEnemies.Num() > 0)
    {
        CurrentEnemyIndex = 0;
        // Lock onto the first enemy immediately. OldTarget = null (no previous lock).
        ApplyLock(LivingEnemies[0].Get(), nullptr);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VTargetLockSystem::InitializeTargets called with empty enemy list."));
    }
}

void UVTargetLockSystem::Shutdown()
{
    LivingEnemies.Reset();
    LockedTarget.Reset();
    CurrentEnemyIndex = 0;
}

// ── Target control ────────────────────────────────────────────────────────────

void UVTargetLockSystem::SetLockedTarget(AVBaseCharacter* TargetCharacter)
{
    for (int32 i = 0; i < LivingEnemies.Num(); ++i)
    {
        if (LivingEnemies[i].Get() == TargetCharacter)
        {
            AVBaseCharacter* OldTarget = LockedTarget.Get();
            CurrentEnemyIndex = i;
            ApplyLock(TargetCharacter, OldTarget);
            return;
        }
    }

    UE_LOG(LogTemp, Warning, TEXT("VTargetLockSystem::SetLockedTarget: %s not in living enemy list."),
           TargetCharacter ? *TargetCharacter->GetName() : TEXT("null"));
}

void UVTargetLockSystem::CycleTargetForward()
{
    if (LivingEnemies.Num() == 0)
    {
        return;
    }

    AVBaseCharacter* OldTarget = LockedTarget.Get();
    CurrentEnemyIndex = (CurrentEnemyIndex + 1) % LivingEnemies.Num();
    ApplyLock(LivingEnemies[CurrentEnemyIndex].Get(), OldTarget);
}

void UVTargetLockSystem::CycleTargetBack()
{
    if (LivingEnemies.Num() == 0)
    {
        return;
    }

    AVBaseCharacter* OldTarget = LockedTarget.Get();
    // Use (index - 1 + Count) % Count to avoid implementation-defined negative modulo in C++.
    CurrentEnemyIndex = (CurrentEnemyIndex - 1 + LivingEnemies.Num()) % LivingEnemies.Num();
    ApplyLock(LivingEnemies[CurrentEnemyIndex].Get(), OldTarget);
}

void UVTargetLockSystem::NotifyEnemyDied(AVBaseCharacter* DeadCharacter)
{
    // Remove the dead enemy from the living list.
    for (int32 i = LivingEnemies.Num() - 1; i >= 0; --i)
    {
        if (LivingEnemies[i].Get() == DeadCharacter)
        {
            LivingEnemies.RemoveAt(i);

            // If this was the current index, keep index in bounds.
            if (CurrentEnemyIndex >= LivingEnemies.Num())
            {
                CurrentEnemyIndex = FMath::Max(0, LivingEnemies.Num() - 1);
            }
            break;
        }
    }

    // If the dead character was the locked target, advance to the next living enemy.
    if (LockedTarget.Get() == DeadCharacter)
    {
        AVBaseCharacter* OldTarget = DeadCharacter;
        if (LivingEnemies.Num() > 0)
        {
            ApplyLock(LivingEnemies[CurrentEnemyIndex].Get(), OldTarget);
        }
        else
        {
            // No living enemies remain — clear the lock.
            LockedTarget.Reset();
            OnTargetLockChanged.Broadcast(OldTarget, nullptr);
        }
    }
}

// ── Queries ───────────────────────────────────────────────────────────────────

int32 UVTargetLockSystem::GetLockedTargetIndex() const
{
    for (int32 i = 0; i < LivingEnemies.Num(); ++i)
    {
        if (LivingEnemies[i].Get() == LockedTarget.Get())
        {
            return i;
        }
    }
    return -1;
}

// ── Internal ──────────────────────────────────────────────────────────────────

void UVTargetLockSystem::ApplyLock(AVBaseCharacter* NewTarget, AVBaseCharacter* OldTarget)
{
    LockedTarget = NewTarget;
    OnTargetLockChanged.Broadcast(OldTarget, NewTarget);
}
