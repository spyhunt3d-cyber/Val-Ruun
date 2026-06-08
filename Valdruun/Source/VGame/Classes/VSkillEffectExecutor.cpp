#include "VSkillEffectExecutor.h"
#include "VSkillNode.h"
#include "VSkillEffectDamage.h"
#include "VSkillEffectStatus.h"
#include "VSkillEffectBuff.h"
#include "VSkillEffectReposition.h"
#include "VSkillEffectHeal.h"
#include "VSkillEffectSummon.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VCombatComponent.h"
#include "Combat/VChainReactionTracker.h"
#include "Combat/VMomentumGauge.h"
#include "Combat/VBurstSystem.h"
#include "VGameConstants.h"
#include "Engine/World.h"
#include "VSkillStateTracker.h"    // Phase 113 — Perfect Mirror reads available skills from attacker


UVSkillEffectExecutor::UVSkillEffectExecutor()
{
	// This component does not need to tick every frame — it only acts when
	// ExecuteSkill() is called explicitly by VCombatComponent.
	PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// SETUP
// =============================================================================

void UVSkillEffectExecutor::InitializeComponents(
    UVCombatComponent*      InCombatComponent,
    UVChainReactionTracker* InChainTracker,
    UVMomentumGauge*        InMomentumGauge)
{
    CombatComponent = InCombatComponent;
    ChainTracker    = InChainTracker;
    MomentumGauge   = InMomentumGauge;

    // Bind to BurstSystem::OnBurstPhaseEnded so Perfect Mirror auto-ends
    // when the Mirrorclad's Burst Phase expires.
    if (AVBaseCharacter* Owner = Cast<AVBaseCharacter>(GetOwner()))
    {
        if (IsValid(Owner->BurstSystem))
        {
            Owner->BurstSystem->OnBurstPhaseEnded.AddDynamic(
                this, &UVSkillEffectExecutor::EndPerfectMirror);
        }
    }
}

void UVSkillEffectExecutor::ResetForNewBattle()
{
    // Clear all per-battle state flags so the character starts clean
    // for each new encounter (GDD § 5.3 — Forbidden Technique resets per battle).
    bForbiddenTechniqueUsedThisBattle = false;
    bConfluenceActive                 = false;
    bMirrorSkillsActive               = false;
    LastAttacker.Reset();
    LastAttackerSkill  = nullptr;
    OriginalSkillSlots.Empty();
    MirroredSkillSlots.Empty();
}


// =============================================================================
// MAIN EXECUTION ENTRY POINT
// =============================================================================

bool UVSkillEffectExecutor::ExecuteSkill(
    UVSkillNode*                    SkillNode,
    const TArray<AVBaseCharacter*>& AllCombatants,
    AVBaseCharacter*                SelectedTarget)
{
    // ── Pre-flight validation ──────────────────────────────────────────────
    if (!IsValid(SkillNode))
    {
        UE_LOG(LogTemp, Warning, TEXT("VSkillEffectExecutor: ExecuteSkill called with null SkillNode."));
        return false;
    }

    AVBaseCharacter* Owner = Cast<AVBaseCharacter>(GetOwner());
    if (!IsValid(Owner) || !Owner->IsAlive())
    {
        UE_LOG(LogTemp, Warning, TEXT("VSkillEffectExecutor: Owner is null or dead. Cannot execute skill."));
        return false;
    }

    // ── Forbidden Technique gate ────────────────────────────────────────────
    // A second Forbidden Technique is blocked for the entire battle (GDD § 5.3).
    if (SkillNode->NodeType == EVSkillNodeType::Forbidden && bForbiddenTechniqueUsedThisBattle)
    {
        UE_LOG(LogTemp, Log,
            TEXT("VSkillEffectExecutor: Forbidden Technique blocked — already used this battle by %s."),
            *Owner->DisplayName.ToString());
        return false;
    }

    // ── Action slot check ─────────────────────────────────────────────────
    // Verify the owner has the required Primary or Quick action available.
    // Passive skills do not consume an action slot and are always allowed.
    if (!CanAffordActionSlot(SkillNode))
    {
        UE_LOG(LogTemp, Log,
            TEXT("VSkillEffectExecutor: %s lacks the required action slot for skill %s."),
            *Owner->DisplayName.ToString(),
            *SkillNode->NodeID.ToString());
        return false;
    }

    // ── MP cost check ─────────────────────────────────────────────────────
    // Forbidden Techniques drain ALL MP before execution (handled below),
    // so they bypass the normal UseMP() affordability check here.
    const bool bIsForbidden = (SkillNode->NodeType == EVSkillNodeType::Forbidden);
    if (!bIsForbidden)
    {
        // UseMP returns false if the character cannot afford the cost.
        if (!Owner->UseMP(static_cast<float>(SkillNode->MPCost)))
        {
            UE_LOG(LogTemp, Log,
                TEXT("VSkillEffectExecutor: %s cannot afford %.0f MP for skill %s."),
                *Owner->DisplayName.ToString(),
                SkillNode->MPCost,
                *SkillNode->NodeID.ToString());
            return false;
        }
    }

    // ── Forbidden Technique pre-processing ───────────────────────────────
    // Drain all remaining MP before the skill fires.
    // Set the battle-wide Forbidden Technique used flag.
    if (bIsForbidden)
    {
        ProcessForbiddenTechniquePreExecution(Owner);
    }

    // ── Target resolution ─────────────────────────────────────────────────
    TArray<AVBaseCharacter*> Targets = ResolveTargets(Owner, SkillNode, AllCombatants, SelectedTarget);

    // It is valid for Targets to be empty (e.g., all enemies died before resolution).
    // The effects will silently skip empty target lists.

    // ── Spiritcaller Spirit Confluence activation ─────────────────────────
    // The Signature skill "Spirit Confluence" is identified by the SkillNode ID.
    // When it fires, set bConfluenceActive and broadcast to VCombatComponent
    // which will start the 30-second auto-resolve countdown.
    if (SkillNode->NodeID == FName("Spiritcaller_SpiritConfluence") && !bConfluenceActive)
    {
        bConfluenceActive = true;
        OnConfluenceActivated.Broadcast();

        UE_LOG(LogTemp, Log,
            TEXT("VSkillEffectExecutor: Spirit Confluence activated for %s. All targeting rules overridden."),
            *Owner->DisplayName.ToString());
    }

    // ── Build effect list ─────────────────────────────────────────────────
    TArray<UVSkillEffect*> Effects = BuildEffectsFromSkillNode(SkillNode, Owner);

    // ── Execute each effect in sequence ───────────────────────────────────
    UWorld* World = GetWorld();
    for (UVSkillEffect* Effect : Effects)
    {
        if (IsValid(Effect))
        {
            Effect->Execute(Owner, Targets, SkillNode, World);
        }
    }

    // ── Record action with VChainReactionTracker ──────────────────────────
    // The tracker checks element sequences and fires chain reaction delegates.
    // Only record actions with a meaningful target (not self-buffs).
    if (IsValid(ChainTracker) && !Targets.IsEmpty())
    {
        // Use the first target for chain tracking — AoE chains track on the primary.
        AVBaseCharacter* PrimaryTarget = Targets[0];
        if (IsValid(PrimaryTarget))
        {
            ChainTracker->RecordCharacterAction(Owner, SkillNode->NodeID, SkillNode->SkillElement, PrimaryTarget);
        }
    }

    // ── Consume action slot ───────────────────────────────────────────────
    ConsumeActionSlot(SkillNode);

    // ── Broadcast skill executed ──────────────────────────────────────────
    OnSkillExecuted.Broadcast(Owner, SkillNode, Targets);

    UE_LOG(LogTemp, Log,
        TEXT("VSkillEffectExecutor: %s executed skill '%s' on %d target(s)."),
        *Owner->DisplayName.ToString(),
        *SkillNode->NodeID.ToString(),
        Targets.Num());

    return true;
}


// =============================================================================
// MIRRORCLAD — PERFECT MIRROR
// =============================================================================

void UVSkillEffectExecutor::NotifyAttackedBy(AVBaseCharacter* Attacker, const UVSkillNode* AttackerSkill)
{
    if (IsValid(Attacker))
    {
        LastAttacker      = Attacker;
        LastAttackerSkill = AttackerSkill;
    }
}

void UVSkillEffectExecutor::ActivatePerfectMirror()
{
    // Only Mirrorclad can use Perfect Mirror (GDD § 7).
    AVBaseCharacter* Owner = Cast<AVBaseCharacter>(GetOwner());
    if (!IsValid(Owner))
    {
        return;
    }

    AVBaseCharacter* Attacker = LastAttacker.Get();
    if (!IsValid(Attacker))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillEffectExecutor: Perfect Mirror failed — no last attacker recorded for %s."),
            *Owner->DisplayName.ToString());
        return;
    }

    // Snapshot the caster's own current skills so EndPerfectMirror() can restore them.
    UVSkillStateTracker* OwnerTracker = Owner->FindComponentByClass<UVSkillStateTracker>();
    OriginalSkillSlots.Empty();
    if (OwnerTracker)
    {
        OriginalSkillSlots = OwnerTracker->GetAvailableSkills();
    }

    // Copy the attacker's available skills into MirroredSkillSlots.
    // These are used by VCombatComponent to populate the in-battle skill menu
    // for the duration of the mirror window.
    UVSkillStateTracker* AttackerTracker = Attacker->FindComponentByClass<UVSkillStateTracker>();
    MirroredSkillSlots.Empty();
    if (AttackerTracker)
    {
        MirroredSkillSlots = AttackerTracker->GetAvailableSkills();
    }

    bMirrorSkillsActive = true;

    // Broadcast with the real copied skill list so the HUD "Mirroring" indicator
    // can display the attacker's skill names.
    OnMirrorActivated.Broadcast(Attacker, MirroredSkillSlots);

    UE_LOG(LogTemp, Log,
        TEXT("VSkillEffectExecutor: %s mirroring skill set from %s (%d skills)."),
        *Owner->DisplayName.ToString(),
        *Attacker->DisplayName.ToString(),
        MirroredSkillSlots.Num());
}

void UVSkillEffectExecutor::EndPerfectMirror()
{
    if (!bMirrorSkillsActive)
    {
        // Mirror is not active — nothing to restore.
        return;
    }

    // The owner's skills are stored in VSkillStateTracker (source of truth).
    // OriginalSkillSlots captured them at mirror-start — no SetActiveSkillNodes() call
    // is needed because VCombatComponent reads from the tracker at action selection time.
    // Clearing both arrays ends the mirror window; the tracker's skills are unchanged.
    bMirrorSkillsActive = false;
    OriginalSkillSlots.Empty();
    MirroredSkillSlots.Empty();

    AVBaseCharacter* OwnerChar = Cast<AVBaseCharacter>(GetOwner());
    UE_LOG(LogTemp, Log,
        TEXT("VSkillEffectExecutor: Perfect Mirror ended for %s. Original skills restored."),
        IsValid(OwnerChar) ? *OwnerChar->DisplayName.ToString() : TEXT("(unknown)"));
}


// =============================================================================
// SPIRITCALLER — SPIRIT CONFLUENCE
// =============================================================================

void UVSkillEffectExecutor::EndConfluence()
{
    if (!bConfluenceActive)
    {
        return;
    }

    bConfluenceActive = false;

    UE_LOG(LogTemp, Log,
        TEXT("VSkillEffectExecutor: Spirit Confluence ended for %s (30s timeout)."),
        IsValid(GetOwner()) ? *GetOwner()->GetName() : TEXT("(unknown)"));
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

TArray<AVBaseCharacter*> UVSkillEffectExecutor::ResolveTargets(
    AVBaseCharacter*                Caster,
    const UVSkillNode*              SkillNode,
    const TArray<AVBaseCharacter*>& AllCombatants,
    AVBaseCharacter*                SelectedTarget) const
{
    TArray<AVBaseCharacter*> Resolved;

    // ── Spirit Confluence override ────────────────────────────────────────
    // When active, ALL entities in the battle are targeted regardless of scope.
    if (bConfluenceActive)
    {
        for (AVBaseCharacter* C : AllCombatants)
        {
            if (IsValid(C) && C->IsAlive())
            {
                Resolved.Add(C);
            }
        }
        return Resolved;
    }

    // ── Identify which side the caster is on ─────────────────────────────
    // All player-controlled characters (protagonist + companions) carry the
    // "PartyMember" actor tag, set at spawn time by VSpawnManager / VCompanionManager.
    // All enemies carry the "CombatEnemy" tag (VBattleManager requirement).
    // The ActorHasTag("PartyMember") check is the canonical faction test —
    // it correctly handles the Mirrorclad Perfect Mirror case where the caster
    // may be using an enemy's skills while still being a party member.
    const bool bCasterIsPartyMember = Caster->ActorHasTag(FName("PartyMember"));

    auto IsAllyOf = [&](AVBaseCharacter* Other) -> bool
    {
        return Other->ActorHasTag(FName("PartyMember")) == bCasterIsPartyMember;
    };

    auto IsEnemyOf = [&](AVBaseCharacter* Other) -> bool
    {
        return !IsAllyOf(Other);
    };

    switch (SkillNode->TargetScope)
    {
        case EVTargetScope::SingleEnemy:
        {
            // Use the player-selected target. If null (AI-controlled), pick the
            // first living enemy.
            if (IsValid(SelectedTarget) && SelectedTarget->IsAlive() && IsEnemyOf(SelectedTarget))
            {
                Resolved.Add(SelectedTarget);
            }
            else
            {
                // Fallback: first living enemy in the combatant list.
                for (AVBaseCharacter* C : AllCombatants)
                {
                    if (IsValid(C) && C->IsAlive() && IsEnemyOf(C))
                    {
                        Resolved.Add(C);
                        break;
                    }
                }
            }
            break;
        }

        case EVTargetScope::AllEnemies:
        {
            for (AVBaseCharacter* C : AllCombatants)
            {
                if (IsValid(C) && C->IsAlive() && IsEnemyOf(C))
                {
                    Resolved.Add(C);
                }
            }
            break;
        }

        case EVTargetScope::VanguardRow:
        {
            for (AVBaseCharacter* C : AllCombatants)
            {
                if (IsValid(C) && C->IsAlive() && IsEnemyOf(C) && C->BattleRow == EVBattleRow::Vanguard)
                {
                    Resolved.Add(C);
                }
            }
            break;
        }

        case EVTargetScope::MidRow:
        {
            for (AVBaseCharacter* C : AllCombatants)
            {
                if (IsValid(C) && C->IsAlive() && IsEnemyOf(C) && C->BattleRow == EVBattleRow::Mid)
                {
                    Resolved.Add(C);
                }
            }
            break;
        }

        case EVTargetScope::RearguardRow:
        {
            for (AVBaseCharacter* C : AllCombatants)
            {
                if (IsValid(C) && C->IsAlive() && IsEnemyOf(C) && C->BattleRow == EVBattleRow::Rearguard)
                {
                    Resolved.Add(C);
                }
            }
            break;
        }

        case EVTargetScope::Self:
        {
            // Self-targeting skills only affect the caster (buffs, repositioning).
            Resolved.Add(Caster);
            break;
        }

        case EVTargetScope::SingleAlly:
        {
            // Use selected target if it is a living ally. Otherwise pick self.
            if (IsValid(SelectedTarget) && SelectedTarget->IsAlive() && IsAllyOf(SelectedTarget))
            {
                Resolved.Add(SelectedTarget);
            }
            else
            {
                Resolved.Add(Caster);
            }
            break;
        }

        case EVTargetScope::AllAllies:
        {
            for (AVBaseCharacter* C : AllCombatants)
            {
                if (IsValid(C) && C->IsAlive() && IsAllyOf(C))
                {
                    Resolved.Add(C);
                }
            }
            break;
        }

        default:
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VSkillEffectExecutor: Unknown TargetScope on skill %s. Defaulting to Self."),
                *SkillNode->NodeID.ToString());
            Resolved.Add(Caster);
            break;
        }
    }

    return Resolved;
}


TArray<UVSkillEffect*> UVSkillEffectExecutor::BuildEffectsFromSkillNode(
    const UVSkillNode* SkillNode,
    AVBaseCharacter*   Caster) const
{
    TArray<UVSkillEffect*> Effects;

    // Guard — SkillNode was already validated by ExecuteSkill().
    if (!IsValid(SkillNode))
    {
        return Effects;
    }

    // ── 1. Damage effect ──────────────────────────────────────────────────
    // Created first so damage resolves before any secondary effects (like on-hit status).
    if (SkillNode->bIsDamageSkill)
    {
        UVSkillEffectDamage* DamageEffect = NewObject<UVSkillEffectDamage>(GetTransientPackage());

        // Set self-damage for Forbidden Techniques (GDD § 5.3).
        // ForbiddenSelfDamagePercent is designer-assigned per skill node (default 0.15 = 15% HP).
        DamageEffect->bApplySelfDamage   = (SkillNode->NodeType == EVSkillNodeType::Forbidden);
        DamageEffect->SelfDamagePercent  = SkillNode->ForbiddenSelfDamagePercent;

        Effects.Add(DamageEffect);
    }

    // ── 2. Status effect ──────────────────────────────────────────────────
    // Applied after damage so "on-hit status" timing is correct.
    if (SkillNode->AppliedStatusEffect != EVStatusEffect::None)
    {
        UVSkillEffectStatus* StatusEffect = NewObject<UVSkillEffectStatus>(GetTransientPackage());
        Effects.Add(StatusEffect);
    }

    // ── 3. Buff effect ────────────────────────────────────────────────────
    // bIsBuffSkill covers both buffs and debuffs. The stat target and multiplier
    // will be read from the SkillNode in Phase 51 — for now a placeholder 10% ATK buff.
    if (SkillNode->bIsBuffSkill)
    {
        UVSkillEffectBuff* BuffEffect = NewObject<UVSkillEffectBuff>(GetTransientPackage());
        BuffEffect->StatTarget  = EVBuffStatTarget::ATK;  // Phase 51: read from SkillNode
        BuffEffect->Multiplier  = 0.10f;                  // Phase 51: read from SkillNode
        BuffEffect->Duration    = SkillNode->StatusEffectDuration > 0 ? SkillNode->StatusEffectDuration : 2;
        BuffEffect->bIsDebuff   = false;                  // Phase 51: read from SkillNode
        Effects.Add(BuffEffect);
    }

    // ── 4. Reposition effect ──────────────────────────────────────────────
    if (SkillNode->bIsRepositionSkill)
    {
        UVSkillEffectReposition* RepositionEffect = NewObject<UVSkillEffectReposition>(GetTransientPackage());
        RepositionEffect->TargetRow = EVBattleRow::Mid;   // Phase 51: read from SkillNode
        Effects.Add(RepositionEffect);
    }

    // ── 5. Heal effect ────────────────────────────────────────────────────
    if (SkillNode->bIsHealingSkill)
    {
        UVSkillEffectHeal* HealEffect = NewObject<UVSkillEffectHeal>(GetTransientPackage());
        HealEffect->HealType = EVHealType::HP;

        // HealAmount = Caster.MAG * SkillNode.PowerMultiplier (GDD § 3.5).
        const FVCharacterStats CasterStats = Caster->GetStatWithModifiers();
        HealEffect->HealAmount = CasterStats.MAG * SkillNode->PowerMultiplier;
        HealEffect->bIsRevive  = SkillNode->bIsReviveSkill;

        Effects.Add(HealEffect);
    }

    // ── 6. Summon effect ─────────────────────────────────────────────────
    // bIsSummonSkill is set by designers on Spiritcaller DataAssets only.
    // UVSkillEffectSummon handles the spawn, active-cap check, and turn-queue
    // injection. Spirit Confluence (bConfluenceActive) bypasses the cap so all
    // 6 forms can be summoned simultaneously (GDD § 7 — "Spirit Confluence").
    if (SkillNode->bIsSummonSkill)
    {
        if (!SkillNode->SpiritBeastClass)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VSkillEffectExecutor: Skill %s has bIsSummonSkill=true but "
                     "SpiritBeastClass is null. Assign the BP_SpiritBeast_* subclass "
                     "in the DataAsset editor."),
                *SkillNode->NodeID.ToString());
        }
        else
        {
            UVSkillEffectSummon* SummonEffect =
                NewObject<UVSkillEffectSummon>(GetTransientPackage());
            SummonEffect->SpiritBeastClass      = SkillNode->SpiritBeastClass;
            SummonEffect->MaxActiveSpiritBeasts  = SkillNode->MaxSpiritBeasts;
            // Spirit Confluence bypasses the cap — all 6 forms at once.
            SummonEffect->bConfluenceOverride    = bConfluenceActive;

            Effects.Add(SummonEffect);
        }
    }

    return Effects;
}


void UVSkillEffectExecutor::ProcessForbiddenTechniquePreExecution(AVBaseCharacter* Caster)
{
    // Drain all remaining MP to 0 before the skill fires (GDD § 5.3).
    const float CurrentMP = Caster->BaseStats.CurrentMP;
    Caster->BaseStats.CurrentMP = 0.0f;

    // Lock further Forbidden Technique use this battle.
    bForbiddenTechniqueUsedThisBattle = true;

    // Notify listeners (VHUDWidget shows "Forbidden Technique used" warning).
    OnForbiddenTechniqueUsed.Broadcast(Caster);

    UE_LOG(LogTemp, Log,
        TEXT("VSkillEffectExecutor: Forbidden Technique used by %s. Drained %.1f MP to 0."),
        *Caster->DisplayName.ToString(),
        CurrentMP);
}


void UVSkillEffectExecutor::ConsumeActionSlot(const UVSkillNode* SkillNode)
{
    if (!IsValid(CombatComponent) || !IsValid(SkillNode))
    {
        return;
    }

    switch (SkillNode->ActionSlotType)
    {
        case EVSkillActionSlot::Primary:
            // Primary action: main offensive skills, healing skills.
            CombatComponent->UsePrimaryAction();
            break;

        case EVSkillActionSlot::Quick:
            // Quick action: repositioning, instant buffs, free-action skills.
            CombatComponent->UseQuickAction();
            break;

        case EVSkillActionSlot::Passive:
            // Passive nodes do not consume an action slot —
            // they trigger automatically on conditions (e.g., on-hit, on-turn-start).
            // No action consumed here.
            break;

        default:
            UE_LOG(LogTemp, Warning,
                TEXT("VSkillEffectExecutor: Unknown ActionSlotType on skill %s. No action consumed."),
                *SkillNode->NodeID.ToString());
            break;
    }
}


bool UVSkillEffectExecutor::CanAffordActionSlot(const UVSkillNode* SkillNode) const
{
    if (!IsValid(CombatComponent) || !IsValid(SkillNode))
    {
        // If CombatComponent is null (e.g., pre-battle), allow the skill through.
        return true;
    }

    switch (SkillNode->ActionSlotType)
    {
        case EVSkillActionSlot::Primary:
            return CombatComponent->CanUsePrimaryAction();

        case EVSkillActionSlot::Quick:
            return CombatComponent->CanUseQuickAction();

        case EVSkillActionSlot::Passive:
            // Passive skills do not need an action slot.
            return true;

        default:
            return true;
    }
}
