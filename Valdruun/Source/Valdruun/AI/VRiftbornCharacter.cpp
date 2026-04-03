#include "VRiftbornCharacter.h"

// Full headers for systems used in this file.
#include "VEnemyData.h"
#include "VEnemyCharacter.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VCombatComponent.h"
#include "Combat/VStatusEffectManager.h"


AVRiftbornCharacter::AVRiftbornCharacter()
{
    // Inherits PrimaryActorTick.bCanEverTick = false from AVEnemyCharacter.
    // The aura is driven by OnTurnBegun (event-based), not Tick.
}

void AVRiftbornCharacter::BeginPlay()
{
    // Super::BeginPlay() runs InitializeFromData() which sets up stats and shields.
    Super::BeginPlay();

    // ── Validate Riftborn data asset flag ─────────────────────────────────
    // AVRiftbornCharacter should always be paired with a data asset that has
    // bIsRiftborn = true. Warn if a designer accidentally used the wrong class.
    if (EnemyDataAsset && !EnemyDataAsset->bIsRiftborn)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVRiftbornCharacter::BeginPlay  -  '%s' is using data asset '%s' "
                 "which has bIsRiftborn = false. AVRiftbornCharacter should only be used "
                 "with Riftborn enemy data assets. The Nullrift aura will still pulse, "
                 "but check the data asset assignment."),
            *GetNameSafe(this),
            *GetNameSafe(EnemyDataAsset));
    }

    // ── Bind aura to turn-start delegate ─────────────────────────────────
    // ApplyNullriftAura is called each time ANY character's turn begins
    // (OnTurnBegun is multicast). The function checks Character == this
    // to only act on the Riftborn's own turn.
    if (CombatComponent)
    {
        CombatComponent->OnTurnBegun.AddDynamic(
            this, &AVRiftbornCharacter::ApplyNullriftAura);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVRiftbornCharacter::BeginPlay  -  '%s' has no CombatComponent. "
                 "Nullrift aura will NOT pulse. This enemy will behave as a standard enemy."),
            *GetNameSafe(this));
    }
}


// =============================================================================
// AURA LOGIC
// =============================================================================

void AVRiftbornCharacter::ApplyNullriftAura(AVBaseCharacter* Character)
{
    // The OnTurnBegun delegate on CombatComponent fires for any character's turn
    // (the delegate is on the Riftborn's CombatComponent, but the battle manager
    // calls BeginTurn on each character in sequence using the shared TurnQueue).
    // We only pulse the aura on THIS Riftborn's own turn.
    if (Character != this)
    {
        return;
    }

    // Don't pulse if we're dead  -  Die() should have been called, but be safe.
    if (!IsAlive())
    {
        return;
    }

    // ── Apply 1 NullriftStack to every alive party member ─────────────────
    // "Party member" = any character in the TurnQueue that is NOT an enemy.
    // We identify non-enemies by checking that Cast<AVEnemyCharacter> returns null.
    if (!CombatComponent)
    {
        return;
    }

    int32 AffectedCount = 0;

    for (const TWeakObjectPtr<AVBaseCharacter>& WeakChar : CombatComponent->TurnQueue)
    {
        AVBaseCharacter* Target = WeakChar.Get();

        // Skip null or dead entries in the queue.
        if (!Target || !Target->IsAlive())
        {
            continue;
        }

        // Skip enemy characters  -  the aura targets party members only.
        if (Cast<AVEnemyCharacter>(Target) != nullptr)
        {
            continue;
        }

        // Skip party members whose StatusEffectManager is missing
        // (configuration error  -  all VBaseCharacter subclasses should have one).
        if (!Target->StatusEffectManager)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVRiftbornCharacter::ApplyNullriftAura  -  Party member '%s' "
                     "has no StatusEffectManager. Cannot apply NullriftStack."),
                *GetNameSafe(Target));
            continue;
        }

        // ApplyEffect handles capping at NullriftMaxStacks (5) internally.
        // It will log a warning if the target is already at max stacks.
        Target->StatusEffectManager->ApplyEffect(EVStatusEffect::NullriftStack, this);
        AffectedCount++;
    }

    // Log the aura pulse for debugging. Only fires once per enemy turn  - 
    // not per-frame  -  so this won't spam the log.
    if (AffectedCount > 0)
    {
        UE_LOG(LogTemp, Log,
            TEXT("AVRiftbornCharacter::ApplyNullriftAura  -  '%s' pulsed Nullrift aura. "
                 "Applied 1 NullriftStack to %d party member(s)."),
            *GetNameSafe(this),
            AffectedCount);
    }

    // Notify Blueprint to play the visual aura effect.
    // This fires even if AffectedCount == 0 (e.g., all stacks already capped)
    // so Blueprint can show a "resisted" or "already corrupted" visual.
    OnNullriftAuraPulsed();
}
