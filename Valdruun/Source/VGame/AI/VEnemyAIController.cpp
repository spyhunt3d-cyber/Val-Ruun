#include "VEnemyAIController.h"

// Full headers for all types we use in this file.
// (Headers only forward-declared these  -  the .cpp needs the full definitions.)
#include "VEnemyCharacter.h"
#include "VEnemyData.h"
#include "VBossCharacter.h"         // Phase 73 — boss phase index read for behavior mode
#include "VEnemySkillData.h"        // Phase 73 — passed to ExecuteAISkill BIE
#include "VEnemyAIDecisionTree.h"   // Phase 73 — skill selection tree
#include "Characters/VBaseCharacter.h"
#include "Combat/VCombatComponent.h"
#include "Combat/VStatusEffectManager.h"
#include "World/VDifficultySubsystem.h"
#include "VGameConstants.h"         // ValdruunConstants:: AI threshold constants

// UE5 helper  -  lets us call GetGameInstance() from a non-AActor context.
#include "Kismet/GameplayStatics.h"


AVEnemyAIController::AVEnemyAIController()
{
    // Turn-based combat means we never need the NavMesh agent.
    // Disabling it prevents the engine from registering a navigation component
    // on every enemy, saving resources and avoiding unwanted pathfinding init logs.
    bWantsPlayerState = false;
}


// =============================================================================
// POSSESSION / UNPOSSESSION
// =============================================================================

void AVEnemyAIController::OnPossess(APawn* InPawn)
{
    // Always call Super first so UE5's internal possession completes
    // before we try to access the pawn's components.
    Super::OnPossess(InPawn);

    // Cast the pawn to AVEnemyCharacter so we can access CombatComponent.
    AVEnemyCharacter* EnemyChar = Cast<AVEnemyCharacter>(InPawn);
    if (!EnemyChar)
    {
        // This means AVEnemyAIController was accidentally assigned to a non-enemy actor.
        UE_LOG(LogTemp, Error,
            TEXT("AVEnemyAIController::OnPossess  -  Possessed pawn '%s' is not an AVEnemyCharacter. "
                 "AI will not function. Fix: set AIControllerClass to AVEnemyAIController "
                 "only on AVEnemyCharacter subclasses."),
            *GetNameSafe(InPawn));
        return;
    }

    // Ensure the enemy has a CombatComponent to bind to.
    if (!EnemyChar->CombatComponent)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVEnemyAIController::OnPossess  -  '%s' has no CombatComponent. "
                 "Cannot bind OnTurnBegun. Enemy will not take turns."),
            *GetNameSafe(EnemyChar));
        return;
    }

    // Bind HandleTurnBegun to the enemy's turn-start delegate.
    // When the battle manager calls BeginTurn() on this enemy, HandleTurnBegun fires
    // and we run our AI decision for the turn.
    EnemyChar->CombatComponent->OnTurnBegun.AddDynamic(this, &AVEnemyAIController::HandleTurnBegun);

    // PHASE 73 — Decision tree initialization.
    // Only create the tree when the enemy has a SkillSet assigned.
    // Enemies without a SkillSet continue using the legacy SelectAction / ExecuteAITurn path.
    UVEnemyData* EnemyData = EnemyChar->GetEnemyData();
    if (EnemyData && EnemyData->SkillSet)
    {
        DecisionTree = NewObject<UVEnemyAIDecisionTree>(this);
        DecisionTree->Initialize(EnemyData->SkillSet, GetNameSafe(EnemyChar));
    }
}

void AVEnemyAIController::OnUnPossess()
{
    // Unbind the turn delegate before the pawn is released.
    // If we don't unbind, the delegate list on CombatComponent will hold a stale
    // reference to this controller and could fire after the pawn is dead.
    AVEnemyCharacter* EnemyChar = Cast<AVEnemyCharacter>(GetPawn());
    if (EnemyChar && EnemyChar->CombatComponent)
    {
        EnemyChar->CombatComponent->OnTurnBegun.RemoveDynamic(
            this, &AVEnemyAIController::HandleTurnBegun);
    }

    Super::OnUnPossess();
}


// =============================================================================
// TURN HANDLING
// =============================================================================

void AVEnemyAIController::HandleTurnBegun(AVBaseCharacter* InCharacter)
{
    // The OnTurnBegun delegate fires for ANY character's turn  -  including party
    // members  -  because it's a multicast on the enemy's own CombatComponent.
    // We verify this is actually our pawn's turn before acting.
    if (InCharacter != GetPawn())
    {
        return;
    }

    // If the enemy already died this frame (e.g., killed by a reflect effect
    // before their turn began), skip the AI decision entirely.
    AVEnemyCharacter* EnemyChar = GetEnemyCharacter();
    if (!EnemyChar || !EnemyChar->IsAlive())
    {
        return;
    }

    // Read the live difficulty from the subsystem.
    // NEVER cache this  -  difficulty can change at runtime (GDD § 4.1).
    UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
    UVDifficultySubsystem* DiffSys = GI ? GI->GetSubsystem<UVDifficultySubsystem>() : nullptr;

    EVDifficulty CurrentDifficulty = EVDifficulty::Unveiled; // Default to Normal if subsystem missing.
    if (DiffSys)
    {
        CurrentDifficulty = DiffSys->GetCurrentDifficulty();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVEnemyAIController::HandleTurnBegun  -  VDifficultySubsystem not found. "
                 "Defaulting to Normal difficulty for AI decisions. "
                 "Fix: set Game Instance Class to UVValdruunGameInstance in Project Settings."));
    }

    // ── Build alive party member list ────────────────────────────────────
    // Collected here (not inside SelectTarget) so the decision tree can also
    // use it for targeting context without changing SelectTarget's signature.
    TArray<AVBaseCharacter*> AlivePartyMembers;
    if (EnemyChar->CombatComponent)
    {
        for (const TWeakObjectPtr<AVBaseCharacter>& WeakChar : EnemyChar->CombatComponent->TurnQueue)
        {
            AVBaseCharacter* Candidate = WeakChar.Get();
            if (!Candidate || !Candidate->IsAlive())
            {
                continue;
            }
            // Non-enemy characters (protagonist, companions) are party members.
            if (Cast<AVEnemyCharacter>(Candidate) == nullptr)
            {
                AlivePartyMembers.Add(Candidate);
            }
        }
    }

    // ── Select Target ────────────────────────────────────────────────────
    AVBaseCharacter* Target = SelectTarget(EnemyChar, CurrentDifficulty);

    if (!Target)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVEnemyAIController::HandleTurnBegun  -  '%s' found no valid targets. "
                 "Battle manager should have ended the encounter already. "
                 "Ending turn without action."),
            *GetNameSafe(EnemyChar));

        if (EnemyChar->CombatComponent)
        {
            EnemyChar->CombatComponent->EndTurn();
        }
        return;
    }

    // ── PHASE 73: Decision tree path (when SkillSet is assigned) ─────────
    if (DecisionTree && DecisionTree->IsInitialized())
    {
        // Auto-update behaviour mode based on current HP — these override the
        // phase-set mode when the boss is critically low. Phase mode is preserved
        // for Balanced/Aggressive/Erratic (non-desperate) states.
        const float HPPercent = EnemyChar->GetHPPercent();
        if (HPPercent <= ValdruunConstants::AIDesperateModeHPThreshold)
        {
            CurrentBehaviorMode = EVAIBehaviorMode::Desperate;
        }
        else if (HPPercent <= ValdruunConstants::AIDefensiveModeHPThreshold &&
                 CurrentBehaviorMode == EVAIBehaviorMode::Balanced)
        {
            // Only shift to Defensive from Balanced — do not override Aggressive/Erratic.
            CurrentBehaviorMode = EVAIBehaviorMode::Defensive;
        }

        // Get boss phase index (0 for non-boss enemies).
        int32 BossPhaseIndex = 0;
        if (AVBossCharacter* Boss = Cast<AVBossCharacter>(EnemyChar))
        {
            // Use the public accessor — CurrentPhaseIndex is private.
            BossPhaseIndex = Boss->GetCurrentPhase();
        }

        const bool bIsNullborn = (CurrentDifficulty == EVDifficulty::Nullborn);

        UVEnemySkillData* SelectedSkill = DecisionTree->SelectSkill(
            BossPhaseIndex,
            HPPercent,
            CurrentBehaviorMode,
            bIsNullborn,
            AlivePartyMembers);

        if (SelectedSkill)
        {
            // Telegraph the chosen action to VTurnOrderWidget via the enemy's
            // portrait icon. Called before ExecuteAISkill so the icon is visible
            // during the brief "action confirmation" frame before animation starts.
            EnemyChar->SetPendingIntent(SelectedSkill);

            // Put skill on cooldown immediately (before BIE fires) so the
            // cooldown is registered even if Blueprint execution is interrupted.
            DecisionTree->RegisterSkillUsed(SelectedSkill);

            // Fire the skill-path BIE — Blueprint handles animation and effects.
            // Blueprint must call NotifySkillExecuted(SkillID) when done.
            ExecuteAISkill(Target, SelectedSkill);
        }
        else
        {
            // SelectSkill should never return null after a valid Initialize,
            // but guard defensively — fall through to EndTurn.
            UE_LOG(LogTemp, Warning,
                TEXT("AVEnemyAIController::HandleTurnBegun  -  DecisionTree returned null skill on '%s'. "
                     "Ending turn without action."),
                *GetNameSafe(EnemyChar));

            if (EnemyChar->CombatComponent)
            {
                EnemyChar->CombatComponent->EndTurn();
            }
        }

        return; // Decision tree path handled — do not fall into legacy path.
    }

    // ── Legacy path (no SkillSet) ─────────────────────────────────────────
    // Choose what type of action to take based on difficulty rules.
    EVAIActionType ChosenAction = SelectAction(EnemyChar, Target, CurrentDifficulty);

    // Telegraph the chosen action type as an intent icon.
    // EVAIActionType is a coarser categorisation than EVEnemySkillType; map it
    // to the closest intent type for portrait display purposes.
    switch (ChosenAction)
    {
        case EVAIActionType::BasicAttack:
            EnemyChar->SetPendingIntentType(EVActionIntentType::PhysicalAttack);
            break;
        case EVAIActionType::ElementalSkill:
            EnemyChar->SetPendingIntentType(EVActionIntentType::MagicAttack);
            break;
        case EVAIActionType::StatusSkill:
            EnemyChar->SetPendingIntentType(EVActionIntentType::MagicAttack);
            break;
        case EVAIActionType::HealSelf:
            EnemyChar->SetPendingIntentType(EVActionIntentType::Buff);
            break;
        default:
            EnemyChar->SetPendingIntentType(EVActionIntentType::PhysicalAttack);
            break;
    }

    // Hand off to Blueprint for skill animation, damage application,
    // and action economy resolution (UsePrimaryAction / EndTurn).
    ExecuteAITurn(Target, ChosenAction);
}


// =============================================================================
// TARGET SELECTION
// =============================================================================

AVBaseCharacter* AVEnemyAIController::SelectTarget(AVEnemyCharacter* EnemyChar,
                                                    EVDifficulty     Difficulty) const
{
    // Validate that we have a CombatComponent with a populated TurnQueue.
    if (!EnemyChar || !EnemyChar->CombatComponent)
    {
        return nullptr;
    }

    // ── Gather alive, non-enemy party members ────────────────────────────
    // The TurnQueue contains all combatants (party + enemies).
    // A party member is any character that is NOT an AVEnemyCharacter subclass.
    TArray<AVBaseCharacter*> AlivePartyMembers;

    for (const TWeakObjectPtr<AVBaseCharacter>& WeakChar : EnemyChar->CombatComponent->TurnQueue)
    {
        AVBaseCharacter* Candidate = WeakChar.Get();

        // Skip null or dead entries.
        if (!Candidate || !Candidate->IsAlive())
        {
            continue;
        }

        // Skip enemies  -  we only target party members.
        // A successful cast to AVEnemyCharacter means it's an enemy, so we exclude it.
        if (Cast<AVEnemyCharacter>(Candidate) != nullptr)
        {
            continue;
        }

        AlivePartyMembers.Add(Candidate);
    }

    // No valid targets.
    if (AlivePartyMembers.Num() == 0)
    {
        return nullptr;
    }

    // ── Woven Path  -  random target ───────────────────────────────────────
    if (Difficulty == EVDifficulty::WovenPath)
    {
        // FMath::RandRange picks a random valid index.
        // This is intentionally "dumb"  -  Easy mode should feel forgiving.
        int32 RandomIndex = FMath::RandRange(0, AlivePartyMembers.Num() - 1);
        return AlivePartyMembers[RandomIndex];
    }

    // ── Normal / Hard  -  target lowest HP ────────────────────────────────
    // Finds the party member with the smallest CurrentHP value.
    // This creates a "focus-fire" feeling that teaches players to protect low-HP members.
    AVBaseCharacter* LowestHPTarget = nullptr;
    float            LowestHP       = TNumericLimits<float>::Max();

    for (AVBaseCharacter* PartyMember : AlivePartyMembers)
    {
        // Read the live stats (includes status effect modifiers, equipment, etc.)
        // For HP targeting we want the raw current HP, so we read BaseStats directly.
        // GetStatWithModifiers() returns max HP and stat caps, not current HP.
        float CurrentHP = PartyMember->BaseStats.CurrentHP;
        if (CurrentHP < LowestHP)
        {
            LowestHP       = CurrentHP;
            LowestHPTarget = PartyMember;
        }
    }

    return LowestHPTarget;
}


// =============================================================================
// ACTION SELECTION
// =============================================================================

EVAIActionType AVEnemyAIController::SelectAction(AVEnemyCharacter* EnemyChar,
                                                  AVBaseCharacter*  Target,
                                                  EVDifficulty      Difficulty) const
{
    // Null guards  -  if we can't read the data, fall back to BasicAttack.
    if (!EnemyChar || !Target)
    {
        return EVAIActionType::BasicAttack;
    }

    UVEnemyData* Data = EnemyChar->GetEnemyData();
    if (!Data)
    {
        return EVAIActionType::BasicAttack;
    }

    // ── Woven Path  -  random action ───────────────────────────────────────
    // Easy mode enemies pick randomly between BasicAttack and ElementalSkill.
    // They never apply status effects  -  Easy should feel consistently manageable.
    if (Difficulty == EVDifficulty::WovenPath)
    {
        // 50/50 chance. If the enemy has no primary element, always BasicAttack.
        bool bHasElement = (Data->PrimaryElement != EVElementType::None);
        if (bHasElement && FMath::RandBool())
        {
            return EVAIActionType::ElementalSkill;
        }
        return EVAIActionType::BasicAttack;
    }

    // ── Hard  -  prioritize healing, then status, then elemental ──────────
    if (Difficulty == EVDifficulty::Nullborn)
    {
        // 1. HealSelf: if the enemy can heal and is at or below the threshold, heal.
        if (Data->bCanHealSelf && EnemyChar->GetHPPercent() <= Data->HealSelfHPThreshold)
        {
            return EVAIActionType::HealSelf;
        }

        // 2. StatusSkill: if the enemy has a preferred debuff AND the target
        //    doesn't already have it, apply it. Hard enemies are relentless
        //    about stacking debuffs on vulnerable targets.
        if (Data->PreferredStatusEffect != EVStatusEffect::None && Target->StatusEffectManager)
        {
            if (!Target->StatusEffectManager->HasEffect(Data->PreferredStatusEffect))
            {
                return EVAIActionType::StatusSkill;
            }
        }

        // 3. ElementalSkill: Hard enemies always use their element when possible.
        //    They never resort to basic attacks on Nullborn difficulty.
        if (Data->PrimaryElement != EVElementType::None)
        {
            return EVAIActionType::ElementalSkill;
        }

        // Fallback: enemy has no element and no special skills  -  basic attack.
        return EVAIActionType::BasicAttack;
    }

    // ── Normal (The Unveiled)  -  balanced decision tree ───────────────────
    // Normal enemies are smart enough to apply debuffs opportunistically but
    // won't sacrifice elemental damage to reapply an existing status.

    // 1. StatusSkill: if target lacks the preferred debuff, apply it.
    if (Data->PreferredStatusEffect != EVStatusEffect::None && Target->StatusEffectManager)
    {
        if (!Target->StatusEffectManager->HasEffect(Data->PreferredStatusEffect))
        {
            return EVAIActionType::StatusSkill;
        }
    }

    // 2. ElementalSkill: use the primary element if available.
    if (Data->PrimaryElement != EVElementType::None)
    {
        return EVAIActionType::ElementalSkill;
    }

    // 3. BasicAttack: fallback for non-elemental enemies.
    return EVAIActionType::BasicAttack;
}


// =============================================================================
// PHASE 73 — SKILL EXECUTION NOTIFICATION
// =============================================================================

void AVEnemyAIController::NotifySkillExecuted(FName SkillID)
{
    // Blueprint calls this after the skill animation resolves.
    // We tick cooldowns here so all other skills in the set decrement correctly.
    // (RegisterSkillUsed was already called at selection time.)
    if (DecisionTree)
    {
        DecisionTree->TickCooldowns();
    }
}


// =============================================================================
// QUERIES
// =============================================================================

AVEnemyCharacter* AVEnemyAIController::GetEnemyCharacter() const
{
    // GetPawn() returns the possessed pawn. Cast it to AVEnemyCharacter.
    // Returns nullptr if the possessed actor is not an enemy character subclass,
    // or if no pawn is currently possessed.
    return Cast<AVEnemyCharacter>(GetPawn());
}
