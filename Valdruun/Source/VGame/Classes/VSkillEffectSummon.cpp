#include "VSkillEffectSummon.h"
#include "VSkillNode.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VCombatComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"  // TActorIterator


// Delegate broadcast when a spirit beast enters battle.
// VHUDWidget listens to add the spirit's health bar to the UI.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnSpiritBeastSummoned,
    AVBaseCharacter*, SpiritBeast);


void UVSkillEffectSummon::Execute(
    AVBaseCharacter*                Caster,
    const TArray<AVBaseCharacter*>& Targets,
    const UVSkillNode*              SkillNode,
    UWorld*                         World)
{
    // Guard: a valid spirit beast class is required.
    if (!SpiritBeastClass)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillEffectSummon: SpiritBeastClass is null for skill %s. Assign it in the skill data asset."),
            IsValid(SkillNode) ? *SkillNode->NodeID.ToString() : TEXT("(null)"));
        return;
    }

    if (!IsValid(World))
    {
        UE_LOG(LogTemp, Warning, TEXT("VSkillEffectSummon: World is null. Skipping summon."));
        return;
    }

    // ── Cap check ────────────────────────────────────────────────────────
    // Count active spirit beasts already in the field by checking if the owner
    // character has previously summoned spirits tracked by VCombatComponent.
    // Spirit Confluence (bConfluenceOverride) bypasses this cap so all 6 forms
    // can be summoned simultaneously (GDD § 7 — "Spirit Confluence").
    if (!bConfluenceOverride)
    {
        // Count spirit beasts already present by finding actors of SpiritBeastClass in the world.
        // Phase 51 will add a dedicated spirit beast registry to VCombatComponent.
        // For now, iterate actors of the matching class to enforce the cap.
        int32 ActiveCount = 0;
        for (TActorIterator<AVBaseCharacter> It(World); It; ++It)
        {
            if (*It != Caster && (*It)->IsA(SpiritBeastClass) && (*It)->IsAlive())
            {
                ++ActiveCount;
            }
        }

        if (ActiveCount >= MaxActiveSpiritBeasts)
        {
            UE_LOG(LogTemp, Log,
                TEXT("VSkillEffectSummon: MaxActiveSpiritBeasts (%d) reached for %s. Skipping summon."),
                MaxActiveSpiritBeasts,
                *Caster->DisplayName.ToString());
            return;
        }
    }

    // ── Spawn the spirit beast ───────────────────────────────────────────
    const FVector SpawnLocation = Caster->GetActorLocation() + SpawnOffset;
    const FRotator SpawnRotation = Caster->GetActorRotation();

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    SpawnParams.Instigator = Caster;

    AVBaseCharacter* SpiritBeast = World->SpawnActor<AVBaseCharacter>(
        SpiritBeastClass,
        SpawnLocation,
        SpawnRotation,
        SpawnParams);

    if (!IsValid(SpiritBeast))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillEffectSummon: SpawnActor failed for class %s. Check collision settings."),
            *SpiritBeastClass->GetName());
        return;
    }

    // ── Inject spirit beast into the battle turn queue ───────────────────
    // Phase 51 will add AVBaseCharacter::CombatComponent::AddToTurnQueue().
    // For now, SortTurnQueueBySPD() on the spirit's own component is sufficient
    // to have it act at the correct turn order when VCombatComponent processes it.
    if (IsValid(SpiritBeast->CombatComponent))
    {
        SpiritBeast->CombatComponent->SortTurnQueueBySPD();
    }

    UE_LOG(LogTemp, Log,
        TEXT("VSkillEffectSummon: Spawned spirit beast %s for %s via skill %s"),
        *SpiritBeast->GetName(),
        *Caster->DisplayName.ToString(),
        IsValid(SkillNode) ? *SkillNode->NodeID.ToString() : TEXT("(null)"));
}
