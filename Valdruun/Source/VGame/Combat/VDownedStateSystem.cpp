#include "Combat/VDownedStateSystem.h"
#include "Characters/VBaseCharacter.h"
#include "Characters/VProtagonist.h"
#include "VGameConstants.h"
#include "World/VDifficultySubsystem.h"

using namespace ValdruunConstants;

// ─── Lifecycle ─────────────────────────────────────────────────────────────────

void UVDownedStateSystem::InitializeCombatants(
    const TArray<AVBaseCharacter*>& PartyMembers,
    UObject* WorldContext)
{
    // Reset from any previous encounter.
    DownedEntries.Empty();
    CombatStates.Empty();

    // Phase 94 — reset the Easy auto-revive token each new encounter.
    bEasyAutoReviveUsed = false;

    CachedWorldContext = WorldContext;

    // Register every party member as Active at the start of combat.
    for (AVBaseCharacter* Member : PartyMembers)
    {
        if (!Member) { continue; }
        CombatStates.Add(Member, EVCharacterCombatState::Active);
    }

    UE_LOG(LogTemp, Log, TEXT("[VDownedStateSystem] Initialized with %d party members."),
           PartyMembers.Num());
}

void UVDownedStateSystem::Shutdown()
{
    DownedEntries.Empty();
    CombatStates.Empty();
    CachedWorldContext.Reset();

    UE_LOG(LogTemp, Log, TEXT("[VDownedStateSystem] Shutdown complete."));
}

// ─── Downed State Management ───────────────────────────────────────────────────

bool UVDownedStateSystem::NotifyCharacterKnockedOut(AVBaseCharacter* Character, int32 CurrentTurn)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VDownedStateSystem] NotifyCharacterKnockedOut called with null character."));
        return false;
    }

    // The protagonist cannot enter the downed state — party wipe is handled separately.
    if (Character->IsA<AVProtagonist>())
    {
        UE_LOG(LogTemp, Log, TEXT("[VDownedStateSystem] Protagonist cannot be downed; skipping."));
        return false;
    }

    // Guard: already downed or dead.
    EVCharacterCombatState* CurrentState = CombatStates.Find(Character);
    if (CurrentState && (*CurrentState == EVCharacterCombatState::Downed
                      || *CurrentState == EVCharacterCombatState::Dead))
    {
        UE_LOG(LogTemp, Warning, TEXT("[VDownedStateSystem] %s is already downed/dead."),
               *Character->GetName());
        return false;
    }

    // Transition to Downed.
    CombatStates.Add(Character, EVCharacterCombatState::Downed);
    DownedEntries.Add(FVDownedEntry(Character, CurrentTurn));

    UE_LOG(LogTemp, Log, TEXT("[VDownedStateSystem] %s has been downed on turn %d."),
           *Character->GetName(), CurrentTurn);

    // ── Phase 94: Easy difficulty auto-revive ────────────────────────────
    // GDD: "The Woven Path (Easy): 1× auto-revive per battle."
    // On the first knockdown of the encounter on Easy, immediately revive the
    // character without broadcasting OnCompanionDowned — from the player's
    // perspective the companion never actually fell.
    if (!bEasyAutoReviveUsed)
    {
        UObject* WorldCtx = CachedWorldContext.Get();
        UWorld* World = WorldCtx ? WorldCtx->GetWorld() : nullptr;
        UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
        UVDifficultySubsystem* DS = GI ? GI->GetSubsystem<UVDifficultySubsystem>() : nullptr;

        if (DS && DS->GetCurrentDifficulty() == EVDifficulty::WovenPath)
        {
            bEasyAutoReviveUsed = true;

            // Remove from downed list and flip to Revived state.
            DownedEntries.RemoveAll([Character](const FVDownedEntry& E)
            {
                return E.Character.Get() == Character;
            });
            CombatStates.Add(Character, EVCharacterCombatState::Revived);

            // Restore HP using the standard revive amount (Reviver = nullptr → companion rate = 25%).
            ApplyReviveHP(Character, nullptr);

            UE_LOG(LogTemp, Log,
                TEXT("[VDownedStateSystem] Easy auto-revive consumed for %s."),
                *Character->GetName());

            // Broadcast revived (not downed) — Blueprint plays the revive animation, not KO.
            OnCompanionRevived.Broadcast(Character);
            return true;
        }
    }

    OnCompanionDowned.Broadcast(Character);
    return true;
}

bool UVDownedStateSystem::AttemptRevive(AVBaseCharacter* Downed, AVBaseCharacter* Reviver)
{
    if (!Downed || !Reviver)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VDownedStateSystem] AttemptRevive: null character(s)."));
        return false;
    }

    FVDownedEntry* Entry = FindDownedEntry(Downed);
    if (!Entry)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VDownedStateSystem] %s is not downed; cannot revive."),
               *Downed->GetName());
        return false;
    }

    if (Entry->bReviveInProgress)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VDownedStateSystem] Revive for %s already in progress."),
               *Downed->GetName());
        return false;
    }

    Entry->bReviveInProgress = true;

    // Restore HP — amount depends on who is reviving.
    ApplyReviveHP(Downed, Reviver);

    // Remove from downed list and update state.
    DownedEntries.RemoveAll([Downed](const FVDownedEntry& E)
    {
        return E.Character.Get() == Downed;
    });
    CombatStates.Add(Downed, EVCharacterCombatState::Revived);

    UE_LOG(LogTemp, Log, TEXT("[VDownedStateSystem] %s has been revived by %s."),
           *Downed->GetName(), *Reviver->GetName());

    OnCompanionRevived.Broadcast(Downed);
    return true;
}

void UVDownedStateSystem::TickDownedTimers(int32 CurrentTurn, int32 InMaxDownedTurns)
{
    // Collect characters whose timer has expired — avoid modifying DownedEntries mid-iteration.
    TArray<AVBaseCharacter*> ToKill;

    for (FVDownedEntry& Entry : DownedEntries)
    {
        AVBaseCharacter* Character = Entry.Character.Get();
        if (!Character) { continue; } // Actor was destroyed externally.

        Entry.TurnsSpentDowned = CurrentTurn - Entry.TurnDownedAt;

        if (Entry.TurnsSpentDowned >= InMaxDownedTurns)
        {
            ToKill.Add(Character);
        }
    }

    for (AVBaseCharacter* Character : ToKill)
    {
        KillDownedCharacter(Character);
    }
}

// ─── Queries ───────────────────────────────────────────────────────────────────

bool UVDownedStateSystem::IsCharacterDowned(AVBaseCharacter* Character) const
{
    const EVCharacterCombatState* State = CombatStates.Find(Character);
    return State && (*State == EVCharacterCombatState::Downed);
}

bool UVDownedStateSystem::AnyPartyMemberDowned() const
{
    for (const FVDownedEntry& Entry : DownedEntries)
    {
        if (Entry.Character.IsValid()) { return true; }
    }
    return false;
}

TArray<AVBaseCharacter*> UVDownedStateSystem::GetDownedCharacters() const
{
    TArray<AVBaseCharacter*> Result;
    for (const FVDownedEntry& Entry : DownedEntries)
    {
        AVBaseCharacter* Character = Entry.Character.Get();
        if (Character) { Result.Add(Character); }
    }
    return Result;
}

int32 UVDownedStateSystem::GetDownedTurnsRemaining(AVBaseCharacter* Character,
                                                    int32 InMaxDownedTurns) const
{
    const FVDownedEntry* Entry = FindDownedEntryConst(Character);
    if (!Entry) { return -1; }
    return FMath::Max(0, InMaxDownedTurns - Entry->TurnsSpentDowned);
}

EVCharacterCombatState UVDownedStateSystem::GetCombatState(AVBaseCharacter* Character) const
{
    const EVCharacterCombatState* State = CombatStates.Find(Character);
    return State ? *State : EVCharacterCombatState::Active;
}

// ─── Private Helpers ───────────────────────────────────────────────────────────

FVDownedEntry* UVDownedStateSystem::FindDownedEntry(AVBaseCharacter* Character)
{
    return DownedEntries.FindByPredicate([Character](const FVDownedEntry& E)
    {
        return E.Character.Get() == Character;
    });
}

const FVDownedEntry* UVDownedStateSystem::FindDownedEntryConst(AVBaseCharacter* Character) const
{
    return DownedEntries.FindByPredicate([Character](const FVDownedEntry& E)
    {
        return E.Character.Get() == Character;
    });
}

void UVDownedStateSystem::ApplyReviveHP(AVBaseCharacter* Downed, AVBaseCharacter* Reviver)
{
    if (!Downed) { return; }

    // Choose HP restore percent based on who is reviving.
    // Protagonist revives at 20%; companion-to-companion revives at 25%.
    const bool bReviverIsProtagonist = Reviver && Reviver->IsA<AVProtagonist>();
    const float HPPercent = bReviverIsProtagonist ? DownedReviveHPPercent : DownedCompanionReviveHP;

    const float RestoreAmount = Downed->BaseStats.MaxHP * HPPercent;
    Downed->BaseStats.CurrentHP = FMath::Clamp(RestoreAmount, 1.0f, Downed->BaseStats.MaxHP);

    UE_LOG(LogTemp, Log, TEXT("[VDownedStateSystem] Restored %.0f HP (%.0f%%) to %s."),
           RestoreAmount, HPPercent * 100.0f, *Downed->GetName());
}

void UVDownedStateSystem::KillDownedCharacter(AVBaseCharacter* Character)
{
    if (!Character) { return; }

    // Remove from the downed list.
    DownedEntries.RemoveAll([Character](const FVDownedEntry& E)
    {
        return E.Character.Get() == Character;
    });

    // Transition to the permanent Dead state.
    CombatStates.Add(Character, EVCharacterCombatState::Dead);

    UE_LOG(LogTemp, Log, TEXT("[VDownedStateSystem] %s has died (downed timer expired)."),
           *Character->GetName());

    OnCompanionDied.Broadcast(Character);
}
