// VArchonSkillComponent.cpp
// Per-Archon signature ability implementations.
//
// Each handler:
//   1. Applies mechanical C++ effects (status, damage, state changes).
//   2. Fires the matching BlueprintImplementableEvent for presentation.
//
// Blueprint is responsible for: VFX, camera shake, voice lines, animations.
// C++ is responsible for: all gameplay state changes (stats, status, HP).

#include "VArchonSkillComponent.h"
#include "VBossCharacter.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VStatusEffectManager.h"
#include "Combat/VDamageCalculator.h"
#include "VGameConstants.h"

// -----------------------------------------------------------------------
// Construction
// -----------------------------------------------------------------------

UVArchonSkillComponent::UVArchonSkillComponent()
{
    // Tick is not needed — this component is driven by explicit method calls.
    PrimaryComponentTick.bCanEverTick = false;
}

void UVArchonSkillComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache the boss owner. This component should only ever be on AVBossCharacter.
    CachedBossOwner = Cast<AVBossCharacter>(GetOwner());
    if (!CachedBossOwner)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VArchonSkillComponent::BeginPlay — owner '%s' is not an AVBossCharacter. "
                 "All ExecuteCustomSkill calls will be no-ops."),
            *GetOwner()->GetName());
    }

    if (ArchonIndex < 1 || ArchonIndex > 7)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VArchonSkillComponent::BeginPlay — ArchonIndex %d is out of range [1–7] on '%s'. "
                 "Set ArchonIndex in the Blueprint class defaults."),
            ArchonIndex, *GetOwner()->GetName());
    }
}

// -----------------------------------------------------------------------
// Primary dispatch
// -----------------------------------------------------------------------

bool UVArchonSkillComponent::ExecuteCustomSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets)
{
    if (!CachedBossOwner)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VArchonSkillComponent::ExecuteCustomSkill — no valid boss owner. Skipping."));
        return false;
    }

    if (ArchonIndex < 1 || ArchonIndex > 7)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VArchonSkillComponent::ExecuteCustomSkill — ArchonIndex %d is invalid on '%s'. Skipping."),
            ArchonIndex, *GetOwner()->GetName());
        return false;
    }

    // Dispatch by Archon identity.
    switch (ArchonIndex)
    {
    case 1: ExecuteVethkarSkill(SkillID, Targets);    break;
    case 2: ExecuteEmbralSkill(SkillID, Targets);     break;
    case 3: ExecuteMarenSkill(SkillID, Targets);      break;
    case 4: ExecuteVerdantSkill(SkillID, Targets);    break;
    case 5: ExecuteAethoriSkill(SkillID, Targets);    break;
    case 6: ExecuteLuminaeSkill(SkillID, Targets);    break;
    case 7: ExecuteSeraphveilSkill(SkillID, Targets); break;
    default: return false;
    }

    return true;
}

// -----------------------------------------------------------------------
// Archon 1 — Vethkar (Ice): Glacial Entombment
// Freezes all party members. Fires OnGlacialEntombment BIE.
// -----------------------------------------------------------------------

void UVArchonSkillComponent::ExecuteVethkarSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets)
{
    // "EnemySkill_GlacialEntombment" — check SkillID for future additional Vethkar skills.
    ApplyStatusToAll(Targets, EVStatusEffect::Frozen);
    OnGlacialEntombment(Targets);
}

// -----------------------------------------------------------------------
// Archon 2 — Embral (Fire): Ashen Eruption
// Applies Burn + Bleed to all party members. Fires OnAshenEruption BIE.
// -----------------------------------------------------------------------

void UVArchonSkillComponent::ExecuteEmbralSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets)
{
    ApplyStatusToAll(Targets, EVStatusEffect::Burn);
    ApplyStatusToAll(Targets, EVStatusEffect::Bleed);
    OnAshenEruption(Targets);
}

// -----------------------------------------------------------------------
// Archon 3 — Maren (Water): Tidelock Spiral
// Applies Slow + Dizzy to party, drains 30% current MP. Fires OnTidelockSpiral BIE.
// -----------------------------------------------------------------------

void UVArchonSkillComponent::ExecuteMarenSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets)
{
    ApplyStatusToAll(Targets, EVStatusEffect::Slow);
    ApplyStatusToAll(Targets, EVStatusEffect::Dizzy);

    // Drain 30% of current MP from each target.
    for (AVBaseCharacter* Target : Targets)
    {
        if (!Target || !Target->IsAlive())
        {
            continue;
        }

        const int32 Drain = FMath::FloorToInt(Target->BaseStats.CurrentMP * 0.30f);
        Target->BaseStats.CurrentMP = FMath::Max(0, Target->BaseStats.CurrentMP - Drain);
    }

    OnTidelockSpiral(Targets);
}

// -----------------------------------------------------------------------
// Archon 4 — Verdant (Earth): Rootbind Surge
// Stuns the highest-ATK party member; applies Brunt to the rest.
// Fires OnRootbindSurge BIE.
// -----------------------------------------------------------------------

void UVArchonSkillComponent::ExecuteVerdantSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets)
{
    AVBaseCharacter* BindTarget = FindHighestATKTarget(Targets);

    TArray<AVBaseCharacter*> BruntTargets;
    for (AVBaseCharacter* Target : Targets)
    {
        if (!Target || !Target->IsAlive())
        {
            continue;
        }

        if (Target == BindTarget)
        {
            // Stun the highest-ATK target — they lose their next turn.
            if (Target->StatusEffectManager)
            {
                Target->StatusEffectManager->ApplyEffect(EVStatusEffect::Stun, CachedBossOwner);
            }
        }
        else
        {
            // Apply Brunt to the rest — they take +25% damage from the next hit.
            if (Target->StatusEffectManager)
            {
                Target->StatusEffectManager->ApplyEffect(EVStatusEffect::Brunt, CachedBossOwner);
            }
            BruntTargets.Add(Target);
        }
    }

    OnRootbindSurge(BindTarget, BruntTargets);
}

// -----------------------------------------------------------------------
// Archon 5 — Aethori (Air): Gale Fracture
// GravityAbility: deals 50% of current HP to all (cannot KO).
// Fires OnGaleFracture BIE (Blueprint handles the row-push animation).
// -----------------------------------------------------------------------

void UVArchonSkillComponent::ExecuteAethoriSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets)
{
    for (AVBaseCharacter* Target : Targets)
    {
        if (!Target || !Target->IsAlive())
        {
            continue;
        }

        // GravityAbility: 50% of current HP, floored at ValdruunConstants::GravityAbilityMinHPPercent.
        const float CurrentHP = static_cast<float>(Target->BaseStats.CurrentHP);
        const float MaxHP = static_cast<float>(Target->BaseStats.MaxHP);
        const float MinHPFloor = MaxHP * ValdruunConstants::GravityAbilityMinHPPercent;

        const float Damage = CurrentHP * 0.50f;
        const float NewHP = FMath::Max(MinHPFloor, CurrentHP - Damage);

        Target->BaseStats.CurrentHP = FMath::Max(1, FMath::RoundToInt(NewHP));
    }

    OnGaleFracture(Targets);
    // NOTE: Blueprint handles pushing all surviving party members to Rearguard row.
    // C++ cannot directly manipulate formation — that lives in the battle manager Blueprint.
}

// -----------------------------------------------------------------------
// Archon 6 — Luminae (Light): Radiant Crucible
// Blinds all party members. Heals Archon for 15% of MaxHP. Fires OnRadiantCrucible BIE.
// -----------------------------------------------------------------------

void UVArchonSkillComponent::ExecuteLuminaeSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets)
{
    ApplyStatusToAll(Targets, EVStatusEffect::Blind);

    // Heal the Archon (boss owner) for 15% of its MaxHP.
    float HealAmount = 0.0f;
    if (CachedBossOwner && CachedBossOwner->IsAlive())
    {
        HealAmount = static_cast<float>(CachedBossOwner->BaseStats.MaxHP) * 0.15f;
        const int32 IntHeal = FMath::RoundToInt(HealAmount);

        CachedBossOwner->BaseStats.CurrentHP = FMath::Min(
            CachedBossOwner->BaseStats.MaxHP,
            CachedBossOwner->BaseStats.CurrentHP + IntHeal);
    }

    OnRadiantCrucible(Targets, HealAmount);
}

// -----------------------------------------------------------------------
// Archon 7 — Seraphveil (Null): Null Consuming
// Adds 2x NullriftStack to all party members. Activates Mirror state.
// Fires OnNullConsuming BIE.
// -----------------------------------------------------------------------

void UVArchonSkillComponent::ExecuteSeraphveilSkill(FName SkillID, const TArray<AVBaseCharacter*>& Targets)
{
    // Apply 2 NullriftStack to each party member.
    for (AVBaseCharacter* Target : Targets)
    {
        if (!Target || !Target->IsAlive() || !Target->StatusEffectManager)
        {
            continue;
        }

        // ApplyEffect for NullriftStack is called twice — stacks are additive and cap at 5.
        Target->StatusEffectManager->ApplyEffect(EVStatusEffect::NullriftStack, CachedBossOwner);
        Target->StatusEffectManager->ApplyEffect(EVStatusEffect::NullriftStack, CachedBossOwner);
    }

    // Activate Mirror state: next player skill is reflected.
    bMirrorStateActive = true;
    MirrorTurnsRemaining = ValdruunConstants::MirrorAbilityActiveTurns;

    OnNullConsuming(Targets, bMirrorStateActive);
}

// -----------------------------------------------------------------------
// Mirror state management
// -----------------------------------------------------------------------

void UVArchonSkillComponent::TickMirrorState()
{
    if (!bMirrorStateActive)
    {
        return;
    }

    MirrorTurnsRemaining = FMath::Max(0, MirrorTurnsRemaining - 1);
    if (MirrorTurnsRemaining == 0)
    {
        bMirrorStateActive = false;
    }
}

// -----------------------------------------------------------------------
// Helper utilities
// -----------------------------------------------------------------------

void UVArchonSkillComponent::ApplyStatusToAll(const TArray<AVBaseCharacter*>& Targets, EVStatusEffect Effect)
{
    for (AVBaseCharacter* Target : Targets)
    {
        if (Target && Target->IsAlive() && Target->StatusEffectManager)
        {
            Target->StatusEffectManager->ApplyEffect(Effect, CachedBossOwner);
        }
    }
}

AVBaseCharacter* UVArchonSkillComponent::FindHighestATKTarget(const TArray<AVBaseCharacter*>& Targets) const
{
    AVBaseCharacter* Best = nullptr;
    float BestATK = -1.0f;

    for (AVBaseCharacter* Target : Targets)
    {
        if (!Target || !Target->IsAlive())
        {
            continue;
        }

        const float ATK = static_cast<float>(Target->BaseStats.ATK);
        if (ATK > BestATK)
        {
            BestATK = ATK;
            Best = Target;
        }
    }

    return Best;
}
