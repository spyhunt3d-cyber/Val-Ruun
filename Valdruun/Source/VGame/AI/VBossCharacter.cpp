#include "VBossCharacter.h"

// Full headers for systems called in this file.
#include "VEnemyData.h"
#include "VEnemyAIController.h"     // Phase 73 — SetBehaviorMode() call in UpdatePhaseSkills
#include "Combat/VBreakSystem.h"
#include "Combat/VStatusEffectManager.h"
#include "Combat/VCombatComponent.h"
#include "World/VDifficultySubsystem.h"
#include "Characters/VBaseCharacter.h"

// Phase 89 — boss dialogue component and data asset.
#include "Dialogue/VBossDialogueComponent.h"
#include "Dialogue/VBossDialogueData.h"

// Phase 94 — NG+ gate for optional Archon rematch phases.
#include "Progression/VNewGamePlusManager.h"

#include "Kismet/GameplayStatics.h"


AVBossCharacter::AVBossCharacter()
{
    // Inherits PrimaryActorTick.bCanEverTick = false from AVEnemyCharacter.
    // No additional constructor setup needed  -  phase data loads in InitializeFromData().
}

void AVBossCharacter::BeginPlay()
{
    // Super::BeginPlay() calls InitializeFromData(EnemyDataAsset),
    // which we override below to add phase validation.
    Super::BeginPlay();

    // After initialization, verify this actor is using a boss-tier data asset.
    // Non-bosses can technically be used with AVBossCharacter, but it wastes the
    // phase system and indicates a configuration mistake.
    if (EnemyDataAsset && EnemyDataAsset->Tier < EVEnemyTier::S)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVBossCharacter::BeginPlay  -  '%s' is using data asset '%s' with Tier '%d', "
                 "which is below S-tier. AVBossCharacter is designed for Archon-tier (S, SS, EX) bosses. "
                 "The phase system will still function, but check if the correct actor class is assigned."),
            *GetNameSafe(this),
            *GetNameSafe(EnemyDataAsset),
            static_cast<int32>(EnemyDataAsset->Tier));
    }

    // Phase 89 — Create the dialogue component if a script asset is assigned.
    // We create it here (not in the constructor) so the editor-assigned
    // BossDialogueData property is already populated when we reference it.
    if (BossDialogueData)
    {
        BossDialogueComp = NewObject<UVBossDialogueComponent>(this,
            UVBossDialogueComponent::StaticClass(),
            TEXT("BossDialogueComp"));
        BossDialogueComp->DialogueData = BossDialogueData;
        BossDialogueComp->RegisterComponent();

        // Opening line fires at encounter start — same moment BeginPlay runs
        // for the boss actor (VBattleManager calls InitiateCombat shortly after).
        // For Voryn the opening lines are deliberately timed to play as the
        // camera settles on the boss — Blueprint drives the exact timing via
        // OnBossDialogueLine delegate rather than a C++ delay.
        BossDialogueComp->TryPlayOpeningLine();
    }
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void AVBossCharacter::InitializeFromData(UVEnemyData* Data)
{
    // Let the base class set up stats, apply difficulty scaling, and initialize shields.
    // This also calls OnEnemyInitialized(Data) for Blueprint entrance hooks.
    Super::InitializeFromData(Data);

    // Now validate and cache the phase configuration.
    // We only add boss-specific validation here  -  the base class handles the rest.
    if (!Data)
    {
        // Base class already logged an error for this case.
        return;
    }

    // Cache the number of phase transitions (max 2 = 3-phase boss).
    TotalPhaseTransitions = Data->PhaseTransitions.Num();

    if (TotalPhaseTransitions > 3)
    {
        // Phase 94 — cap raised from 2 to 3 to support the NG+ Archon rematch phase
        // (normal 2-phase Archon + 1 NG+-only phase = 3 transitions, 4 phases total).
        // Any entries beyond index 2 are still ignored.
        UE_LOG(LogTemp, Warning,
            TEXT("AVBossCharacter::InitializeFromData  -  '%s' has %d phase transition entries, "
                 "but the maximum supported is 3 (4-phase NG+ boss). "
                 "Entries beyond index 2 will be ignored."),
            *GetNameSafe(this),
            TotalPhaseTransitions);

        // Clamp to 3 so CheckPhaseTransition doesn't read out of bounds.
        TotalPhaseTransitions = 3;
    }

    // Reset phase index in case InitializeFromData is called again mid-battle
    // (e.g., battle manager reusing a pooled boss for a second encounter).
    CurrentPhaseIndex = 0;

    UE_LOG(LogTemp, Log,
        TEXT("AVBossCharacter::InitializeFromData  -  '%s' initialized as a %d-phase boss "
             "(Phase 0 opening + %d transition%s)."),
        *GetNameSafe(this),
        TotalPhaseTransitions + 1,
        TotalPhaseTransitions,
        TotalPhaseTransitions == 1 ? TEXT("") : TEXT("s"));
}


// =============================================================================
// DAMAGE  -  PHASE CHECK
// =============================================================================

void AVBossCharacter::TakeDamage(float Amount, EVElementType Element, AActor* DamageInstigator)
{
    // Apply damage first (HP reduction, death check) via the chain:
    // AVBossCharacter → AVEnemyCharacter → AVBaseCharacter::TakeDamage
    // AVEnemyCharacter doesn't override TakeDamage, so this goes to the base class.
    Super::TakeDamage(Amount, Element, DamageInstigator);

    // After HP is updated, check if we crossed a phase threshold.
    // Skip if the boss is already dead  -  Die() was called above and the
    // encounter is resolving. No point triggering phase transitions on a corpse.
    if (IsAlive())
    {
        CheckPhaseTransition();
    }
}


// =============================================================================
// PHASE LOGIC
// =============================================================================

void AVBossCharacter::CheckPhaseTransition()
{
    // No transitions configured (single-phase boss or uninitialized).
    if (TotalPhaseTransitions == 0 || !EnemyDataAsset)
    {
        return;
    }

    // All available transitions have already fired.
    if (CurrentPhaseIndex >= TotalPhaseTransitions)
    {
        return;
    }

    // Check the NEXT transition (the one we haven't triggered yet).
    // CurrentPhaseIndex tracks how many transitions have fired.
    // So the next pending transition is at index CurrentPhaseIndex.
    const FVBossPhaseData& NextTransition =
        EnemyDataAsset->PhaseTransitions[CurrentPhaseIndex];

    float CurrentHPPercent = GetHPPercent();

    // Fire the transition if HP is at or below the threshold.
    if (CurrentHPPercent <= NextTransition.HPThresholdPercent)
    {
        // ExecutePhaseTransition increments CurrentPhaseIndex, so the next call
        // to CheckPhaseTransition won't re-fire this same transition.
        ExecutePhaseTransition(CurrentPhaseIndex);
    }
}

void AVBossCharacter::ExecutePhaseTransition(int32 TransitionIndex)
{
    // Bounds check  -  should not happen given CheckPhaseTransition's guard, but be safe.
    if (!EnemyDataAsset || TransitionIndex >= EnemyDataAsset->PhaseTransitions.Num())
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVBossCharacter::ExecutePhaseTransition  -  '%s': "
                 "TransitionIndex %d is out of bounds (PhaseTransitions.Num() = %d). "
                 "Skipping phase transition."),
            *GetNameSafe(this),
            TransitionIndex,
            EnemyDataAsset ? EnemyDataAsset->PhaseTransitions.Num() : 0);
        return;
    }

    // ── Phase 94: NG+ gate ────────────────────────────────────────────────
    // If the matching PhaseDataAsset marks bRequiresNGPlus and the player is NOT
    // in a NG+ run, silently consume the transition slot (CurrentPhaseIndex++)
    // without applying any phase effects.  This keeps CheckPhaseTransition from
    // re-triggering the same index on subsequent hits.
    if (PhaseDataAssets.IsValidIndex(TransitionIndex))
    {
        UVBossSkillPhaseData* PhaseAsset = PhaseDataAssets[TransitionIndex].Get();
        if (PhaseAsset && PhaseAsset->bRequiresNGPlus)
        {
            UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
            UVNewGamePlusManager* NGPlusMgr = GI ? GI->GetSubsystem<UVNewGamePlusManager>() : nullptr;
            if (!NGPlusMgr || !NGPlusMgr->IsNewGamePlus())
            {
                CurrentPhaseIndex++;
                UE_LOG(LogTemp, Log,
                    TEXT("AVBossCharacter::ExecutePhaseTransition — '%s' Phase %d "
                         "is NG+ exclusive. Skipping on standard playthrough."),
                    *GetNameSafe(this), CurrentPhaseIndex);
                return;
            }
        }
    }

    const FVBossPhaseData& PhaseData = EnemyDataAsset->PhaseTransitions[TransitionIndex];

    // ── Step 1: Advance phase index ───────────────────────────────────────
    // Increment first so that CurrentPhaseIndex is already correct when
    // OnPhaseTransition fires  -  Blueprint can call GetCurrentPhase() to
    // read the NEW phase value.
    CurrentPhaseIndex++;

    UE_LOG(LogTemp, Log,
        TEXT("AVBossCharacter::ExecutePhaseTransition  -  '%s' entering Phase %d "
             "(HP was at %.1f%%)."),
        *GetNameSafe(this),
        CurrentPhaseIndex,
        GetHPPercent() * 100.0f);

    // ── Step 2: Reset Null Shields ────────────────────────────────────────
    // A new phase = new shields = new Break challenge for the player.
    // Only reset if the data asset specifies new shield elements for this phase.
    if (BreakSystem && PhaseData.NewShieldElements.Num() > 0)
    {
        // Read the live difficulty so the shield modifier is applied correctly.
        UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
        UVDifficultySubsystem* DiffSys = GI ? GI->GetSubsystem<UVDifficultySubsystem>() : nullptr;

        EVDifficulty Difficulty = EVDifficulty::Unveiled;
        if (DiffSys)
        {
            Difficulty = DiffSys->GetCurrentDifficulty();
        }

        BreakSystem->InitializeShields(PhaseData.NewShieldElements, Difficulty);

        UE_LOG(LogTemp, Log,
            TEXT("AVBossCharacter::ExecutePhaseTransition  -  '%s' Phase %d shields reset "
                 "to %d layers."),
            *GetNameSafe(this),
            CurrentPhaseIndex,
            PhaseData.NewShieldElements.Num());
    }

    // ── Step 2.5: Update AI skill set and behavior mode ──────────────────
    // PHASE 73 — After shields are reset, tell the AI to adopt the new phase's
    // behavior mode and apply any NullriftStacks defined in the PhaseDataAsset.
    // Must fire BEFORE ApplyStatusToParty so the boss is already in its new
    // tactical posture when the party's debuff response begins.
    UpdatePhaseSkills(TransitionIndex);

    // ── Step 3: Apply mass status effect ─────────────────────────────────
    // Applying a debuff to the whole party on phase transition creates tension
    // and signals to the player that a new phase has begun.
    if (PhaseData.TransitionStatusEffect != EVStatusEffect::None)
    {
        ApplyStatusToParty(PhaseData.TransitionStatusEffect);
    }

    // ── Step 4: Notify Blueprint ──────────────────────────────────────────
    // Blueprint handles visual/audio reactions: cutscene, sprite swap, music change.
    OnPhaseTransition(CurrentPhaseIndex);

    // ── Step 5: Phase dialogue line ───────────────────────────────────────
    // Fires after OnPhaseTransition so Blueprint has already started any
    // cutscene/camera shake before the spoken line begins.
    if (BossDialogueComp)
    {
        BossDialogueComp->TryPlayPhaseTransitionLine(CurrentPhaseIndex);
    }
}

void AVBossCharacter::ApplyStatusToParty(EVStatusEffect Effect)
{
    // Validate.
    if (Effect == EVStatusEffect::None)
    {
        return;
    }

    // Guard: CombatComponent provides access to the TurnQueue (all combatants).
    if (!CombatComponent)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVBossCharacter::ApplyStatusToParty  -  '%s' has no CombatComponent. "
                 "Cannot apply phase transition status effect to the party."),
            *GetNameSafe(this));
        return;
    }

    int32 AffectedCount = 0;

    for (const TWeakObjectPtr<AVBaseCharacter>& WeakChar : CombatComponent->TurnQueue)
    {
        AVBaseCharacter* Character = WeakChar.Get();

        // Skip null, dead characters, and enemies (we apply only to party members).
        if (!Character || !Character->IsAlive())
        {
            continue;
        }

        // Enemy characters are AVEnemyCharacter subclasses  -  skip them.
        // We're applying to PARTY members only.
        if (Cast<AVEnemyCharacter>(Character) != nullptr)
        {
            continue;
        }

        // Apply the status effect via VStatusEffectManager.
        // The manager handles refreshing existing effects and stacking NullriftStack.
        if (Character->StatusEffectManager)
        {
            Character->StatusEffectManager->ApplyEffect(Effect, this);
            AffectedCount++;
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("AVBossCharacter::ApplyStatusToParty  -  '%s' Phase %d transition applied "
             "status effect %d to %d party member(s)."),
        *GetNameSafe(this),
        CurrentPhaseIndex,
        static_cast<int32>(Effect),
        AffectedCount);
}


// =============================================================================
// QUERIES
// =============================================================================

int32 AVBossCharacter::GetCurrentPhase() const
{
    return CurrentPhaseIndex;
}

int32 AVBossCharacter::GetTotalPhases() const
{
    // Total phases = number of transitions + 1 (the opening phase).
    return TotalPhaseTransitions + 1;
}

void AVBossCharacter::PlayDefeatDialogue(bool bTrueEndingEligible)
{
    // VBattleManager calls this after the kill is confirmed so the line fires
    // after HP hits zero rather than mid-combat.
    if (BossDialogueComp)
    {
        BossDialogueComp->TryPlayDefeatLine(bTrueEndingEligible);
    }
}


// =============================================================================
// PHASE 73 — PHASE SKILL UPDATE
// =============================================================================

void AVBossCharacter::UpdatePhaseSkills(int32 TransitionIndex)
{
    // ── A. Update AI behavior mode ────────────────────────────────────────
    // If this boss has a SkillSet, each phase can define a new behavior mode
    // (e.g., Phase 1 → Aggressive, Phase 2 → Desperate).
    // We read it from the SkillSet's phase override and push it to the controller
    // so the decision tree immediately uses the new mode on the very next turn.
    if (EnemyDataAsset && EnemyDataAsset->SkillSet)
    {
        AVEnemyAIController* AIController = Cast<AVEnemyAIController>(GetController());
        if (AIController)
        {
            // GetBehaviorModeForPhase uses CurrentPhaseIndex (already incremented in Step 1)
            // so this correctly reads the mode defined for the NEW phase.
            EVAIBehaviorMode NewMode = EnemyDataAsset->SkillSet->GetBehaviorModeForPhase(CurrentPhaseIndex);
            AIController->SetBehaviorMode(NewMode);

            UE_LOG(LogTemp, Log,
                TEXT("AVBossCharacter::UpdatePhaseSkills  -  '%s' Phase %d: "
                     "AI behavior mode updated to %d."),
                *GetNameSafe(this),
                CurrentPhaseIndex,
                static_cast<int32>(NewMode));
        }
        else
        {
            // Boss is not yet possessed or is using a non-AI controller.
            // Behavior mode will default to Balanced and auto-shift via HP thresholds.
            UE_LOG(LogTemp, Warning,
                TEXT("AVBossCharacter::UpdatePhaseSkills  -  '%s' has no AVEnemyAIController. "
                     "Behavior mode not updated for Phase %d. "
                     "This is expected if the boss was not yet possessed."),
                *GetNameSafe(this),
                CurrentPhaseIndex);
        }
    }

    // ── B. Apply NullriftStacks from PhaseDataAsset ───────────────────────
    // PhaseDataAssets[TransitionIndex] is the optional presentation asset for
    // this specific phase transition. If NullriftStacksOnEntry > 0, each alive
    // party member receives that many NullriftStacks immediately on transition.
    //
    // This fires BEFORE ApplyStatusToParty (Step 3) so the Nullrift stacks
    // are already applied when the transition status debuff lands — maximum
    // pressure on the player during the phase change window.
    if (!PhaseDataAssets.IsValidIndex(TransitionIndex))
    {
        // No phase data asset assigned for this transition — skip silently.
        // Phase data assets are optional; the phase system works without them.
        return;
    }

    UVBossSkillPhaseData* PhaseAsset = PhaseDataAssets[TransitionIndex].Get();
    if (!PhaseAsset)
    {
        // Slot is in the array but the reference is null (asset not assigned in editor).
        return;
    }

    if (PhaseAsset->NullriftStacksOnEntry <= 0)
    {
        // No stacks to apply.
        return;
    }

    if (!CombatComponent)
    {
        // No combat component — skip gracefully. Error already logged by ApplyStatusToParty
        // if it fires after this, so no need to duplicate the warning here.
        return;
    }

    int32 StacksApplied = 0;

    for (const TWeakObjectPtr<AVBaseCharacter>& WeakChar : CombatComponent->TurnQueue)
    {
        AVBaseCharacter* Character = WeakChar.Get();

        // Skip null, dead, and enemy characters.
        if (!Character || !Character->IsAlive())
        {
            continue;
        }
        if (Cast<AVEnemyCharacter>(Character) != nullptr)
        {
            continue;
        }

        if (!Character->StatusEffectManager)
        {
            continue;
        }

        // Apply NullriftStacksOnEntry stacks to this party member.
        // ApplyEffect caps at 5 and handles full-corruption internally.
        for (int32 i = 0; i < PhaseAsset->NullriftStacksOnEntry; ++i)
        {
            Character->StatusEffectManager->ApplyEffect(EVStatusEffect::NullriftStack, this);
        }

        StacksApplied += PhaseAsset->NullriftStacksOnEntry;
    }

    UE_LOG(LogTemp, Log,
        TEXT("AVBossCharacter::UpdatePhaseSkills  -  '%s' Phase %d: "
             "Applied %d NullriftStack(s) per party member (%d total stacks applied)."),
        *GetNameSafe(this),
        CurrentPhaseIndex,
        PhaseAsset->NullriftStacksOnEntry,
        StacksApplied);
}
