#include "UI/VCompanionQuickStatusWidget.h"
#include "Companions/VCompanionManager.h"
#include "Characters/VCompanion.h"
#include "Combat/VStatusEffectManager.h"
#include "Core/VGameEventDispatcher.h"
#include "EngineUtils.h"   // TActorIterator

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionQuickStatusWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VCompanionQuickStatusWidget::NativeConstruct — no GameInstance."));
        return;
    }

    // Cache the companion manager for active party queries.
    CachedCompanionMgr = GI->GetSubsystem<UVCompanionManager>();
    if (!CachedCompanionMgr)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VCompanionQuickStatusWidget::NativeConstruct — VCompanionManager not found."));
    }

    // Cache the event dispatcher and bind refresh triggers.
    CachedEventDispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
    if (CachedEventDispatcher)
    {
        // Refresh after combat ends so HP/MP reflect post-combat values.
        CachedEventDispatcher->OnCombatEnded.AddDynamic(
            this, &UVCompanionQuickStatusWidget::HandleCombatEnded);

        // Refresh after any level-up so MaxHP/MaxMP bars scale correctly.
        CachedEventDispatcher->OnLevelUp.AddDynamic(
            this, &UVCompanionQuickStatusWidget::HandleLevelUp);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VCompanionQuickStatusWidget::NativeConstruct — VGameEventDispatcher not found. "
                 "Auto-refresh will not fire."));
    }
}

void UVCompanionQuickStatusWidget::NativeDestruct()
{
    // Unbind delegates to prevent stale callbacks after widget is removed.
    if (CachedEventDispatcher)
    {
        CachedEventDispatcher->OnCombatEnded.RemoveDynamic(
            this, &UVCompanionQuickStatusWidget::HandleCombatEnded);
        CachedEventDispatcher->OnLevelUp.RemoveDynamic(
            this, &UVCompanionQuickStatusWidget::HandleLevelUp);
    }

    CachedCompanionMgr   = nullptr;
    CachedEventDispatcher = nullptr;

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionQuickStatusWidget::RefreshStatus()
{
    TArray<FVCompanionStatusEntry> Entries;

    if (!CachedCompanionMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VCompanionQuickStatusWidget::RefreshStatus — no companion manager."));
        OnStatusReady(Entries);
        return;
    }

    // GetActiveParty() returns up to 3 companion FName IDs.
    const TArray<FName> PartyIDs = CachedCompanionMgr->GetActiveParty();

    for (const FName& CompanionID : PartyIDs)
    {
        FVCompanionStatusEntry Entry;
        Entry.CompanionID = CompanionID;

        // Resolve the companion actor by iterating world actors.
        // This is the same pattern used by VUnderwaterMovementComponent (plan note).
        // AVCompanion stores its CompanionID in a public FName property.
        AVCompanion* CompanionActor = nullptr;
        for (TActorIterator<AVCompanion> It(GetWorld()); It; ++It)
        {
            if ((*It)->CompanionID == CompanionID)
            {
                CompanionActor = *It;
                break;
            }
        }

        if (!CompanionActor)
        {
            UE_LOG(LogTemp, VeryVerbose,
                TEXT("VCompanionQuickStatusWidget::RefreshStatus — companion actor not found "
                     "for ID %s. Skipping."), *CompanionID.ToString());
            continue;
        }

        // Read live stats from the companion's base stats struct.
        const FVCharacterStats& Stats = CompanionActor->BaseStats;
        Entry.DisplayName = FText::FromName(CompanionID); // Blueprint resolves proper display name
        Entry.Level       = Stats.Level;

        // Compute HP and MP as fractions in [0, 1]. Clamp to handle rounding.
        Entry.HPPercent = Stats.MaxHP > 0.f
            ? FMath::Clamp(Stats.CurrentHP / Stats.MaxHP, 0.f, 1.f)
            : 0.f;

        Entry.MPPercent = Stats.MaxMP > 0.f
            ? FMath::Clamp(Stats.CurrentMP / Stats.MaxMP, 0.f, 1.f)
            : 0.f;

        // A companion is downed when HP has reached 0 (HP == 0).
        Entry.bIsDowned = (Stats.CurrentHP <= 0.f);

        // Collect up to 2 active status effects for the icon overlay.
        // VStatusEffectManager::HasEffect() is the public query interface.
        // We check the most visually meaningful effects and add the first 2 found.
        if (UVStatusEffectManager* SEM = CompanionActor->StatusEffectManager)
        {
            // Priority order for display: Stun/Frozen first (action-blocking), then DoTs.
            static const TArray<EVStatusEffect> CheckOrder = {
                EVStatusEffect::Stun,   EVStatusEffect::Frozen, EVStatusEffect::Paranoia,
                EVStatusEffect::Bleed,  EVStatusEffect::Poison, EVStatusEffect::Burn,
                EVStatusEffect::Slow,   EVStatusEffect::Blind,  EVStatusEffect::Dizzy,
                EVStatusEffect::NullriftStack
            };
            for (EVStatusEffect Effect : CheckOrder)
            {
                if (SEM->HasEffect(Effect))
                {
                    Entry.ActiveStatusEffects.Add(Effect);
                    if (Entry.ActiveStatusEffects.Num() >= 2)
                    {
                        break; // At most 2 icons shown per companion
                    }
                }
            }
        }

        Entries.Add(Entry);
    }

    OnStatusReady(Entries);
}

void UVCompanionQuickStatusWidget::NotifyPortraitTapped(FName CompanionID)
{
    // Propagate to Blueprint so it can open the character page for this companion.
    OnPortraitTapped(CompanionID);
}


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATE HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionQuickStatusWidget::HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned)
{
    // Signature matches FVOnCombatEnded: (bool bVictory, int32 GoldEarned, int32 XPEarned).
    // Refresh regardless of victory/defeat — HP may have changed during combat.
    RefreshStatus();
}

void UVCompanionQuickStatusWidget::HandleLevelUp(FName CharacterName, int32 NewLevel)
{
    // Signature matches FVOnLevelUp: (FName CharacterName, int32 NewLevel).
    // Refresh to update the level number and recalculate MaxHP/MaxMP percentages.
    RefreshStatus();
}
