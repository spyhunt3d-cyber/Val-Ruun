#include "VItemCombatUse.h"

#include "VGameConstants.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VBreakSystem.h"
#include "Combat/VBurstSystem.h"
#include "Combat/VStatusEffectManager.h"
#include "Data/VAllItemsData.h"
#include "Items/VInventoryComponent.h"
#include "Items/VItemData.h"
#include "VTypes.h"


// =============================================================================
// STATIC HELPERS
// =============================================================================

bool UVItemCombatUse::IsItemUsableInCombat(const UVItemData* InItemData)
{
    if (!IsValid(InItemData))
    {
        return false;
    }

    // The 10 items that have defined combat effects in this phase.
    // SmokeBomb is handled by VEscapeSystem, not here.
    static const TArray<FName> CombatItems =
    {
        VItemIDs::Hearthvial,
        VItemIDs::GreaterHearthvial,
        VItemIDs::Spiritdraft,
        VItemIDs::ReviveDust,
        VItemIDs::AntidoteSalve,
        VItemIDs::Clearstone,
        VItemIDs::NullwardTonic,
        VItemIDs::NullAntidote,
        VItemIDs::ElixirOfHaste,
        VItemIDs::BurstTonic,
    };

    return CombatItems.Contains(InItemData->ItemID);
}


// =============================================================================
// MAIN API
// =============================================================================

EVItemUseResult UVItemCombatUse::UseItemInCombat(
    UVItemData*           InItemData,
    AVBaseCharacter*      Target,
    UVInventoryComponent* InInventory)
{
    // Validate inputs before touching any state.
    if (!IsValid(InItemData))
    {
        UE_LOG(LogTemp, Warning, TEXT("VItemCombatUse: UseItemInCombat — ItemData is null."));
        return EVItemUseResult::UnknownItem;
    }
    if (!IsValid(Target))
    {
        UE_LOG(LogTemp, Warning, TEXT("VItemCombatUse: UseItemInCombat — Target is null."));
        return EVItemUseResult::InvalidTarget;
    }
    if (!IsValid(InInventory))
    {
        UE_LOG(LogTemp, Warning, TEXT("VItemCombatUse: UseItemInCombat — Inventory is null."));
        return EVItemUseResult::ItemNotInInventory;
    }

    const FName ID = InItemData->ItemID;

    // Route to the correct item handler.
    // Each handler is responsible for its own inventory consumption.

    if      (ID == VItemIDs::Hearthvial)         return ApplyHearthvial(Target, InInventory, ID);
    else if (ID == VItemIDs::GreaterHearthvial)   return ApplyGreaterHearthvial(Target, InInventory, ID);
    else if (ID == VItemIDs::Spiritdraft)         return ApplySpiritdraft(Target, InInventory, ID);
    else if (ID == VItemIDs::ReviveDust)          return ApplyReviveDust(Target, InInventory, ID);
    else if (ID == VItemIDs::AntidoteSalve)       return ApplyAntidoteSalve(Target, InInventory, ID);
    else if (ID == VItemIDs::Clearstone)          return ApplyClearstone(Target, InInventory, ID);
    else if (ID == VItemIDs::NullwardTonic)       return ApplyNullwardTonic(Target, InInventory, ID);
    else if (ID == VItemIDs::NullAntidote)        return ApplyNullAntidote(Target, InInventory, ID);
    else if (ID == VItemIDs::ElixirOfHaste)       return ApplyElixirOfHaste(Target, InInventory, ID);
    else if (ID == VItemIDs::BurstTonic)          return ApplyBurstTonic(Target, InInventory, ID);

    UE_LOG(LogTemp, Warning,
           TEXT("VItemCombatUse: '%s' is not a recognised combat-use item."),
           *ID.ToString());
    return EVItemUseResult::UnknownItem;
}


// =============================================================================
// ITEM EFFECT IMPLEMENTATIONS
// =============================================================================

EVItemUseResult UVItemCombatUse::ApplyHearthvial(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    // Hearthvial cannot revive a dead character — only living targets.
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Restore 30% of the character's maximum HP.
    const FVCharacterStats Stats   = Target->GetStatWithModifiers();
    const float            HealAmt = Stats.MaxHP * ValdruunConstants::HearthvialHPPercent;
    Target->Heal(HealAmt);

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: Hearthvial — healed %s for %.1f HP (30%% of MaxHP %.1f)."),
           *Target->GetName(), HealAmt, Stats.MaxHP);

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplyGreaterHearthvial(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Restore 70% of MaxHP.
    const FVCharacterStats Stats   = Target->GetStatWithModifiers();
    const float            HealAmt = Stats.MaxHP * ValdruunConstants::GreaterHearthvialHPPercent;
    Target->Heal(HealAmt);

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: Greater Hearthvial — healed %s for %.1f HP (70%% of MaxHP %.1f)."),
           *Target->GetName(), HealAmt, Stats.MaxHP);

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplySpiritdraft(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Directly add MP to the character's base stats, capped at MaxMP.
    // MP lives on BaseStats; we add directly and clamp.
    const FVCharacterStats Stats   = Target->GetStatWithModifiers();
    const float            NewMP   = FMath::Min(
        Target->BaseStats.CurrentMP + ValdruunConstants::SpiritdraftMPRestore,
        Stats.MaxMP);

    Target->BaseStats.CurrentMP = NewMP;

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: Spiritdraft — restored %.0f MP to %s (new MP: %.0f/%.0f)."),
           static_cast<float>(ValdruunConstants::SpiritdraftMPRestore),
           *Target->GetName(), NewMP, Stats.MaxMP);

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplyReviveDust(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    // Revive Dust is ONLY valid on a dead target.
    if (Target->IsAlive())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VItemCombatUse: ReviveDust — target '%s' is still alive. Invalid use."),
               *Target->GetName());
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Restore the target to life at ReviveDustHPPercent% of MaxHP.
    // Revive() on VBaseCharacter sets IsAlive back to true and sets CurrentHP.
    const FVCharacterStats Stats    = Target->GetStatWithModifiers();
    const float            ReviveHP = Stats.MaxHP * ValdruunConstants::ReviveDustHPPercent;
    Target->Revive(ReviveHP);

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: ReviveDust — revived %s at %.1f HP (25%% of MaxHP %.1f)."),
           *Target->GetName(), ReviveHP, Stats.MaxHP);

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplyAntidoteSalve(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Antidote Salve removes the three "damage-over-time" ailments.
    UVStatusEffectManager* SEM = Target->StatusEffectManager;
    if (IsValid(SEM))
    {
        SEM->RemoveEffect(EVStatusEffect::Poison);
        SEM->RemoveEffect(EVStatusEffect::Bleed);
        SEM->RemoveEffect(EVStatusEffect::Burn);
    }

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: AntidoteSalve — cleared Poison/Bleed/Burn from %s."),
           *Target->GetName());

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplyClearstone(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Clearstone removes the three "control" ailments.
    UVStatusEffectManager* SEM = Target->StatusEffectManager;
    if (IsValid(SEM))
    {
        SEM->RemoveEffect(EVStatusEffect::Stun);
        SEM->RemoveEffect(EVStatusEffect::Dizzy);
        SEM->RemoveEffect(EVStatusEffect::Blind);
    }

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: Clearstone — cleared Stun/Dizzy/Blind from %s."),
           *Target->GetName());

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplyNullwardTonic(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Nullward Tonic does not remove stacks — it suppresses further stacking
    // for NullwardTonicSuppressTurns turns. This is implemented by adding a special
    // buff via the status effect manager's suppression API.
    // DESIGN NOTE: The suppression timer is managed by VStatusEffectManager's
    // existing buff tick. Blueprint shows a "Nullrift Suppressed" icon on the target.
    UVStatusEffectManager* SEM = Target->StatusEffectManager;
    if (IsValid(SEM))
    {
        SEM->SuppressNullriftStacking(ValdruunConstants::NullwardTonicSuppressTurns);
    }

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: NullwardTonic — suppressed NullriftStack on %s for %d turns."),
           *Target->GetName(), ValdruunConstants::NullwardTonicSuppressTurns);

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplyNullAntidote(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Null Antidote removes every NullriftStack at once (pass max possible stacks).
    UVStatusEffectManager* SEM = Target->StatusEffectManager;
    if (IsValid(SEM))
    {
        // NullriftStack max is 5 (see VGameConstants::NullriftMaxStacks).
        // Pass max so all stacks are cleared regardless of current count.
        SEM->RemoveNullriftStacks(ValdruunConstants::NullriftMaxStacks);
    }

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: NullAntidote — removed all NullriftStacks from %s."),
           *Target->GetName());

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplyElixirOfHaste(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Apply an SPD buff via the status effect manager's buff pipeline.
    // The buff is a flat additive bonus applied for ElixirOfHasteDurationTurns turns.
    UVStatusEffectManager* SEM = Target->StatusEffectManager;
    if (IsValid(SEM))
    {
        FVStatusEffectInstance HasteEffect;
        HasteEffect.EffectType     = EVStatusEffect::None;   // Not a debuff — use None tag
        HasteEffect.RemainingTurns = ValdruunConstants::ElixirOfHasteDurationTurns;
        HasteEffect.StackCount     = 1;
        // The SPD bonus is written into the buff via VBuffStackManager.
        // We apply via AddBuff on the owning character to go through the standard pipeline.
        Target->AddBuff(EVBuffStatTarget::SPD,
                        ValdruunConstants::ElixirOfHasteSPDBonus,
                        /*bIsPercent=*/false,
                        ValdruunConstants::ElixirOfHasteDurationTurns,
                        TEXT("Elixir of Haste"));
    }

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: ElixirOfHaste — applied SPD+%d buff (%d turns) to %s."),
           ValdruunConstants::ElixirOfHasteSPDBonus,
           ValdruunConstants::ElixirOfHasteDurationTurns,
           *Target->GetName());

    return EVItemUseResult::Success;
}

EVItemUseResult UVItemCombatUse::ApplyBurstTonic(
    AVBaseCharacter* Target, UVInventoryComponent* Inv, FName ItemID)
{
    if (!Target->IsAlive())
    {
        return EVItemUseResult::InvalidTarget;
    }
    if (!ConsumeItem(Inv, ItemID)) { return EVItemUseResult::ItemNotInInventory; }

    // Fill the Burst Bar completely. AddBurstCharge() will internally call
    // TriggerBurstPhase() when the bar reaches BurstBarMax (100).
    UVBurstSystem* Burst = Target->FindComponentByClass<UVBurstSystem>();
    if (IsValid(Burst))
    {
        Burst->AddBurstCharge(ValdruunConstants::BurstBarMax);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VItemCombatUse: BurstTonic — target '%s' has no VBurstSystem component."),
               *Target->GetName());
    }

    UE_LOG(LogTemp, Log,
           TEXT("VItemCombatUse: BurstTonic — filled burst bar on %s."),
           *Target->GetName());

    return EVItemUseResult::Success;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

bool UVItemCombatUse::ConsumeItem(UVInventoryComponent* Inv, FName ItemID) const
{
    if (!IsValid(Inv))
    {
        return false;
    }

    if (!Inv->HasItem(ItemID, 1))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VItemCombatUse: ConsumeItem — '%s' not found in inventory."),
               *ItemID.ToString());
        return false;
    }

    Inv->RemoveItem(ItemID, 1);
    return true;
}
