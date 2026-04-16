#include "VCompanionExplorationAbility.h"

#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"

// Subsystems used for gates
#include "Companions/VApprovalSystem.h"
#include "Quests/VQuestManager.h"

UVCompanionExplorationAbility::UVCompanionExplorationAbility()
{
    // Tick OFF by default — enabled selectively in BeginPlay for proximity/passive types.
    // OnInteract abilities are event-driven and never need tick.
    PrimaryComponentTick.bCanEverTick = false;
}

void UVCompanionExplorationAbility::BeginPlay()
{
    Super::BeginPlay();

    if (!AbilityData)
    {
        // No data asset assigned; component is inert.
        UE_LOG(LogTemp, Warning,
            TEXT("VCompanionExplorationAbility: No AbilityData assigned on %s — component is inactive."),
            *GetOwner()->GetName());
        return;
    }

    CachedCompanionID = AbilityData->CompanionID;

    // Enable tick only for trigger types that require per-frame checks.
    // OnInteract type relies purely on TriggerManually() calls from Blueprint.
    const bool bNeedsTick = (AbilityData->TriggerType == EVExplorationTrigger::Passive)
                         || (AbilityData->TriggerType == EVExplorationTrigger::OnProximity);
    PrimaryComponentTick.bCanEverTick = bNeedsTick;
    SetComponentTickEnabled(bNeedsTick);

    bIsInitialized = true;
}

void UVCompanionExplorationAbility::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Super::EndPlay(EndPlayReason);
    SetComponentTickEnabled(false);
}

void UVCompanionExplorationAbility::TickComponent(float DeltaTime,
    ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!bIsInitialized || !AbilityData)
    {
        return;
    }

    if (!IsCooldownElapsed())
    {
        return;
    }

    if (AbilityData->TriggerType == EVExplorationTrigger::Passive)
    {
        // Passive ability — fire immediately once cooldown is up, no proximity needed.
        FireAbility(NAME_None);
    }
    else if (AbilityData->TriggerType == EVExplorationTrigger::OnProximity)
    {
        const FName ContextID = CheckProximity();

        if (ContextID != NAME_None)
        {
            if (!bIsInProximityRange)
            {
                // Entered range — fire once.
                bIsInProximityRange = true;
                FireAbility(ContextID);
            }
            // Already in range — do nothing until the player leaves and re-enters.
        }
        else
        {
            // Outside range — reset so next entry re-fires.
            bIsInProximityRange = false;
        }
    }
}

void UVCompanionExplorationAbility::InitComponent(FName InCompanionID)
{
    if (!AbilityData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VCompanionExplorationAbility::InitComponent called with no AbilityData on %s."),
            *GetOwner()->GetName());
        return;
    }

    CachedCompanionID = InCompanionID;
    bIsInitialized = true;

    // Enable tick now if required (BeginPlay may have already done this, but guard for late init).
    const bool bNeedsTick = (AbilityData->TriggerType == EVExplorationTrigger::Passive)
                         || (AbilityData->TriggerType == EVExplorationTrigger::OnProximity);
    PrimaryComponentTick.bCanEverTick = bNeedsTick;
    SetComponentTickEnabled(bNeedsTick);
}

void UVCompanionExplorationAbility::TriggerManually(FName ContextID)
{
    if (!bIsInitialized || !AbilityData)
    {
        return;
    }

    // Only allow manual trigger on OnInteract type to avoid double-firing.
    if (AbilityData->TriggerType != EVExplorationTrigger::OnInteract)
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("VCompanionExplorationAbility::TriggerManually: %s is not OnInteract type — ignoring manual call."),
            *CachedCompanionID.ToString());
        return;
    }

    if (!IsCooldownElapsed())
    {
        return;
    }

    FireAbility(ContextID);
}

bool UVCompanionExplorationAbility::IsOnCooldown() const
{
    return !IsCooldownElapsed();
}

float UVCompanionExplorationAbility::GetCooldownRemaining() const
{
    if (!AbilityData || !GetWorld())
    {
        return 0.0f;
    }

    const float Now = GetWorld()->GetTimeSeconds();
    const float AbilityCooldownEnd = LastFireTime + GetEffectiveCooldown();
    const float GlobalCooldownEnd  = LastGlobalFireTime + ValdruunConstants::CompanionAbilityGlobalCooldownSeconds;

    // Return the longer of the two remaining cooldowns.
    const float AbilityRemaining = FMath::Max(0.0f, AbilityCooldownEnd - Now);
    const float GlobalRemaining  = FMath::Max(0.0f, GlobalCooldownEnd  - Now);
    return FMath::Max(AbilityRemaining, GlobalRemaining);
}

// ------------------------------------------------------------------
// Private helpers
// ------------------------------------------------------------------

void UVCompanionExplorationAbility::FireAbility(FName ContextID)
{
    if (!GetWorld())
    {
        return;
    }

    // Check approval tier gate before firing.
    if (UGameInstance* GI = GetWorld()->GetGameInstance())
    {
        if (UVApprovalSystem* ApprovalSys = GI->GetSubsystem<UVApprovalSystem>())
        {
            if (!ApprovalSys->IsAtLeastTier(CachedCompanionID, AbilityData->MinApprovalTier))
            {
                // Not enough approval — silent skip (not an error).
                return;
            }
        }

        // Quest flag gate.
        if (AbilityData->RequiredQuestFlag != NAME_None)
        {
            if (UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>())
            {
                if (QM->GetFlag(AbilityData->RequiredQuestFlag) == 0)
                {
                    return;
                }
            }
        }
    }

    const float Now = GetWorld()->GetTimeSeconds();

    // Determine if this is a Bond-tier enhanced fire.
    bool bIsBond = false;
    if (UGameInstance* GI = GetWorld()->GetGameInstance())
    {
        if (UVApprovalSystem* AS = GI->GetSubsystem<UVApprovalSystem>())
        {
            bIsBond = AS->IsAtLeastTier(CachedCompanionID, EVApprovalTier::Bond);
        }
    }

    // Record fire times for cooldown tracking.
    LastFireTime       = Now;
    LastGlobalFireTime = Now;

    // Broadcast delegates for listeners (VBanterManager, VCombatAdvisoryWidget, etc.).
    if (bIsBond)
    {
        OnBondAbilityTriggered.Broadcast(CachedCompanionID, ContextID);
    }
    else
    {
        OnAbilityTriggered.Broadcast(CachedCompanionID, ContextID);
    }

    // Notify Blueprint for animation and voice line.
    OnAbilityAnimationRequested(AbilityData->AbilityName.ToString() == TEXT("") ? CachedCompanionID : ContextID, ContextID);

    UE_LOG(LogTemp, Log,
        TEXT("VCompanionExplorationAbility: Fired ability for %s (ContextID=%s, Bond=%d)."),
        *CachedCompanionID.ToString(), *ContextID.ToString(), (int32)bIsBond);
}

FName UVCompanionExplorationAbility::CheckProximity() const
{
    // Check distance from owning actor to all actors with the ability's companion-detection tag.
    // The specific detection target tags are per-ability; Blueprint decorates world actors
    // with the tag matching the CompanionID (e.g. tag "veilbound_detection" for Cassin).
    // C++ performs the radius check; Blueprint handles which specific actor tag to use.
    //
    // For now, we use the CompanionID as the detection tag so Blueprint can populate
    // world actors with that tag. Blueprint may override this via TriggerManually(ActorTag).

    if (!GetOwner() || !GetWorld())
    {
        return NAME_None;
    }

    const float Range = GetEffectiveRange();
    const FVector OwnerLocation = GetOwner()->GetActorLocation();

    // Iterate all actors with the detection tag.
    TArray<AActor*> TaggedActors;
    UGameplayStatics::GetAllActorsWithTag(GetWorld(), CachedCompanionID, TaggedActors);

    for (AActor* Actor : TaggedActors)
    {
        if (!IsValid(Actor))
        {
            continue;
        }

        const float DistSq = FVector::DistSquared(OwnerLocation, Actor->GetActorLocation());
        if (DistSq <= FMath::Square(Range))
        {
            // Return the actor's primary tag as the context ID.
            // First tag is typically the actor's identifying tag.
            const FName ActorTag = (Actor->Tags.Num() > 0) ? Actor->Tags[0] : CachedCompanionID;
            return ActorTag;
        }
    }

    return NAME_None;
}

float UVCompanionExplorationAbility::GetEffectiveRange() const
{
    if (!AbilityData)
    {
        return ValdruunConstants::CassinVeilboundDetectionRange; // sensible fallback
    }

    // Check if the companion is at Bond tier to use expanded range.
    if (GetWorld())
    {
        if (UGameInstance* GI = GetWorld()->GetGameInstance())
        {
            if (UVApprovalSystem* AS = GI->GetSubsystem<UVApprovalSystem>())
            {
                if (AS->IsAtLeastTier(CachedCompanionID, EVApprovalTier::Bond))
                {
                    return AbilityData->BondActivationRange;
                }
            }
        }
    }

    return AbilityData->ActivationRange;
}

float UVCompanionExplorationAbility::GetEffectiveCooldown() const
{
    if (!AbilityData)
    {
        return ValdruunConstants::CompanionAbilityDefaultCooldownSeconds;
    }

    // 0.0 means "use the default constant".
    return (AbilityData->CooldownSeconds > 0.0f)
        ? AbilityData->CooldownSeconds
        : ValdruunConstants::CompanionAbilityDefaultCooldownSeconds;
}

bool UVCompanionExplorationAbility::IsCooldownElapsed() const
{
    if (!GetWorld())
    {
        return false;
    }

    const float Now = GetWorld()->GetTimeSeconds();

    // Per-ability cooldown check.
    if ((Now - LastFireTime) < GetEffectiveCooldown())
    {
        return false;
    }

    // Global cooldown check (shared across all abilities on this character).
    if ((Now - LastGlobalFireTime) < ValdruunConstants::CompanionAbilityGlobalCooldownSeconds)
    {
        return false;
    }

    return true;
}
