#include "Items/VEnchantmentSystem.h"
#include "Items/VEquipmentSlot.h"
#include "VGameConstants.h"
#include "Engine/Engine.h"

// ─── GC: manual reference reporting ──────────────────────────────────────────

void UVEnchantmentSystem::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
    // Walk the nested TMap<FName, TArray<TObjectPtr<>>> that UHT cannot track.
    // Without this, the GC may collect UVEnchantmentData assets while the subsystem
    // still holds live TObjectPtr references to them inside the inner arrays.
    UVEnchantmentSystem* This = CastChecked<UVEnchantmentSystem>(InThis);
    for (TPair<FName, TArray<TObjectPtr<UVEnchantmentData>>>& Pair : This->AppliedEnchantments)
    {
        for (TObjectPtr<UVEnchantmentData>& Ptr : Pair.Value)
        {
            Collector.AddReferencedObject(Ptr);
        }
    }
    // Always call Super last so the base class reports its own references.
    Super::AddReferencedObjects(InThis, Collector);
}

// ─── Registry ────────────────────────────────────────────────────────────────

void UVEnchantmentSystem::RegisterEnchantmentData(UVEnchantmentData* EnchantmentAsset)
{
    // Ignore null or already-registered assets (safe to call multiple times)
    if (!IsValid(EnchantmentAsset))
    {
        return;
    }
    if (EnchantmentRegistry.Contains(EnchantmentAsset->EnchantmentID))
    {
        return;
    }
    EnchantmentRegistry.Add(EnchantmentAsset->EnchantmentID, EnchantmentAsset);
}

UVEnchantmentData* UVEnchantmentSystem::GetEnchantmentData(FName EnchantmentID) const
{
    const TObjectPtr<UVEnchantmentData>* Found = EnchantmentRegistry.Find(EnchantmentID);
    return Found ? Found->Get() : nullptr;
}

TArray<UVEnchantmentData*> UVEnchantmentSystem::GetAllRegisteredEnchantments() const
{
    // Iterate the registry and return all valid registered enchantment assets.
    // Used by VEnchantmentWidget to build the available enchantment list for the
    // current item, filtering by type and already-applied set.
    TArray<UVEnchantmentData*> Result;
    Result.Reserve(EnchantmentRegistry.Num());
    for (const TPair<FName, TObjectPtr<UVEnchantmentData>>& Pair : EnchantmentRegistry)
    {
        if (IsValid(Pair.Value))
        {
            Result.Add(Pair.Value.Get());
        }
    }
    return Result;
}

// ─── Query ───────────────────────────────────────────────────────────────────

bool UVEnchantmentSystem::CanApplyEnchantment(FName ItemKey,
                                               int32 MaxSlotsOnItem,
                                               bool bItemIsWeapon,
                                               int32 PlayerEnchantLevel,
                                               UVEnchantmentData* EnchantmentAsset,
                                               EVEnchantFailReason& OutFailReason) const
{
    OutFailReason = EVEnchantFailReason::None;

    // Null asset guard
    if (!IsValid(EnchantmentAsset))
    {
        OutFailReason = EVEnchantFailReason::NullData;
        return false;
    }

    // Validate item-type match:
    // Imprint = weapon only, Weave/Binding = armor/accessory only
    const bool bIsImprintType = (EnchantmentAsset->EnchantmentType == EVEnchantmentType::Imprint);
    if (bIsImprintType && !bItemIsWeapon)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentSystem] Imprint enchantment '%s' cannot be applied to armor."),
               *EnchantmentAsset->EnchantmentID.ToString());
        OutFailReason = EVEnchantFailReason::WrongItemType;
        return false;
    }
    if (!bIsImprintType && bItemIsWeapon && EnchantmentAsset->EnchantmentType != EVEnchantmentType::None)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VEnchantmentSystem] Weave/Binding enchantment '%s' cannot be applied to weapons."),
               *EnchantmentAsset->EnchantmentID.ToString());
        OutFailReason = EVEnchantFailReason::WrongItemType;
        return false;
    }

    // Enchanting level requirement
    if (PlayerEnchantLevel < EnchantmentAsset->RequiredEnchantingLevel)
    {
        OutFailReason = EVEnchantFailReason::LevelTooLow;
        return false;
    }

    // Check if already applied on this item
    const TArray<TObjectPtr<UVEnchantmentData>>* Current = AppliedEnchantments.Find(ItemKey);
    if (Current)
    {
        for (const TObjectPtr<UVEnchantmentData>& Existing : *Current)
        {
            if (IsValid(Existing) && Existing->EnchantmentID == EnchantmentAsset->EnchantmentID)
            {
                OutFailReason = EVEnchantFailReason::AlreadyApplied;
                return false;
            }
        }
    }

    // Slot count check — respect both item's MaxEnchantmentSlots and the hard cap
    const int32 UsedSlots = Current ? Current->Num() : 0;
    const int32 EffectiveCap = FMath::Min(MaxSlotsOnItem, ValdruunConstants::EnchantmentMaxSlotsHardCap);
    if (UsedSlots >= EffectiveCap)
    {
        OutFailReason = EVEnchantFailReason::SlotsAtMax;
        return false;
    }

    return true;
}

TArray<UVEnchantmentData*> UVEnchantmentSystem::GetAppliedEnchantments(FName ItemKey) const
{
    TArray<UVEnchantmentData*> Result;
    const TArray<TObjectPtr<UVEnchantmentData>>* Found = AppliedEnchantments.Find(ItemKey);
    if (Found)
    {
        for (const TObjectPtr<UVEnchantmentData>& Ptr : *Found)
        {
            if (IsValid(Ptr))
            {
                Result.Add(Ptr.Get());
            }
        }
    }
    return Result;
}

int32 UVEnchantmentSystem::GetUsedSlotCount(FName ItemKey) const
{
    const TArray<TObjectPtr<UVEnchantmentData>>* Found = AppliedEnchantments.Find(ItemKey);
    return Found ? Found->Num() : 0;
}

FVEquipmentStatBonuses UVEnchantmentSystem::GetEnchantmentStatBonuses(FName ItemKey) const
{
    // Start with a zeroed bonus struct — returns zero if no enchantments
    FVEquipmentStatBonuses Total;

    const TArray<TObjectPtr<UVEnchantmentData>>* Applied = AppliedEnchantments.Find(ItemKey);
    if (!Applied)
    {
        return Total;
    }

    for (const TObjectPtr<UVEnchantmentData>& EnchantPtr : *Applied)
    {
        if (!IsValid(EnchantPtr))
        {
            continue;
        }

        const UVEnchantmentData* E = EnchantPtr.Get();

        switch (E->EnchantmentType)
        {
            case EVEnchantmentType::Imprint:
                // Imprint adds flat ATK and MAG to the weapon's bonus total
                Total.ATKBonus += E->ImprintATKBonus;
                Total.MAGBonus += E->ImprintMAGBonus;
                break;

            case EVEnchantmentType::Weave:
                // Weave adds to whichever stat the StatTag identifies
                if (E->WeaveStatTag == FName("ATK"))         { Total.ATKBonus    += E->WeaveStatBonus; }
                else if (E->WeaveStatTag == FName("DEF"))    { Total.DEFBonus    += E->WeaveStatBonus; }
                else if (E->WeaveStatTag == FName("MAG"))    { Total.MAGBonus    += E->WeaveStatBonus; }
                else if (E->WeaveStatTag == FName("RES"))    { Total.RESBonus    += E->WeaveStatBonus; }
                else if (E->WeaveStatTag == FName("SPD"))    { Total.SPDBonus    += E->WeaveStatBonus; }
                else if (E->WeaveStatTag == FName("MaxHP"))  { Total.MaxHPBonus  += E->WeaveStatBonus; }
                else if (E->WeaveStatTag == FName("MaxMP"))  { Total.MaxMPBonus  += E->WeaveStatBonus; }
                else
                {
                    UE_LOG(LogTemp, Warning,
                           TEXT("[VEnchantmentSystem] Weave enchantment '%s' has unknown StatTag '%s' — bonus skipped."),
                           *E->EnchantmentID.ToString(), *E->WeaveStatTag.ToString());
                }
                break;

            case EVEnchantmentType::Binding:
                // Binding adds flat RES (magic resistance)
                Total.RESBonus += E->BindingRESBonus;
                break;

            default:
                break;
        }
    }

    return Total;
}

// ─── Mutation ────────────────────────────────────────────────────────────────

bool UVEnchantmentSystem::ApplyEnchantment(FName ItemKey,
                                            int32 MaxSlotsOnItem,
                                            bool bItemIsWeapon,
                                            int32 PlayerEnchantLevel,
                                            UVEnchantmentData* EnchantmentAsset)
{
    EVEnchantFailReason FailReason = EVEnchantFailReason::None;
    if (!CanApplyEnchantment(ItemKey, MaxSlotsOnItem, bItemIsWeapon, PlayerEnchantLevel,
                             EnchantmentAsset, FailReason))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VEnchantmentSystem] ApplyEnchantment failed for '%s' on item '%s' — reason: %d"),
               IsValid(EnchantmentAsset) ? *EnchantmentAsset->EnchantmentID.ToString() : TEXT("null"),
               *ItemKey.ToString(),
               static_cast<int32>(FailReason));
        return false;
    }

    // Add to applied list — create the array entry if this is the first enchantment on this item
    TArray<TObjectPtr<UVEnchantmentData>>& SlotArray = AppliedEnchantments.FindOrAdd(ItemKey);
    SlotArray.Add(EnchantmentAsset);

    OnEnchantmentApplied.Broadcast(ItemKey, EnchantmentAsset->EnchantmentID);
    return true;
}

bool UVEnchantmentSystem::RemoveEnchantment(FName ItemKey, FName EnchantmentID)
{
    TArray<TObjectPtr<UVEnchantmentData>>* SlotArray = AppliedEnchantments.Find(ItemKey);
    if (!SlotArray)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VEnchantmentSystem] RemoveEnchantment — no enchantments found for item '%s'."),
               *ItemKey.ToString());
        return false;
    }

    // Find by ID and remove
    const int32 Before = SlotArray->Num();
    SlotArray->RemoveAll([&](const TObjectPtr<UVEnchantmentData>& Ptr)
    {
        return IsValid(Ptr) && Ptr->EnchantmentID == EnchantmentID;
    });

    if (SlotArray->Num() == Before)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VEnchantmentSystem] RemoveEnchantment — enchantment '%s' not found on item '%s'."),
               *EnchantmentID.ToString(), *ItemKey.ToString());
        return false;
    }

    // Clean up empty array entries so the map stays tidy
    if (SlotArray->Num() == 0)
    {
        AppliedEnchantments.Remove(ItemKey);
    }

    OnEnchantmentRemoved.Broadcast(ItemKey, EnchantmentID);
    return true;
}

void UVEnchantmentSystem::ClearEnchantments(FName ItemKey)
{
    AppliedEnchantments.Remove(ItemKey);
}

// ─── Save / Load ─────────────────────────────────────────────────────────────

void UVEnchantmentSystem::SaveToSaveData(TMap<FName, FVEnchantmentSlotIDs>& OutData) const
{
    OutData.Reset();
    for (const TPair<FName, TArray<TObjectPtr<UVEnchantmentData>>>& Pair : AppliedEnchantments)
    {
        FVEnchantmentSlotIDs Slot;
        Slot.EnchantmentIDs.Reserve(Pair.Value.Num());
        for (const TObjectPtr<UVEnchantmentData>& Ptr : Pair.Value)
        {
            if (IsValid(Ptr))
            {
                Slot.EnchantmentIDs.Add(Ptr->EnchantmentID);
            }
        }
        if (Slot.EnchantmentIDs.Num() > 0)
        {
            OutData.Add(Pair.Key, MoveTemp(Slot));
        }
    }
}

void UVEnchantmentSystem::LoadFromSaveData(const TMap<FName, FVEnchantmentSlotIDs>& InData)
{
    AppliedEnchantments.Reset();

    for (const TPair<FName, FVEnchantmentSlotIDs>& Pair : InData)
    {
        TArray<TObjectPtr<UVEnchantmentData>> ResolvedList;
        ResolvedList.Reserve(Pair.Value.EnchantmentIDs.Num());

        for (const FName& EnchID : Pair.Value.EnchantmentIDs)
        {
            UVEnchantmentData* Asset = GetEnchantmentData(EnchID);
            if (IsValid(Asset))
            {
                ResolvedList.Add(Asset);
            }
            else
            {
                // Registry not yet populated or asset was removed — log and skip
                // The item will have fewer enchantments than expected, but won't crash
                UE_LOG(LogTemp, Warning,
                       TEXT("[VEnchantmentSystem] LoadFromSaveData — enchantment '%s' not found in registry (item '%s'). Assign DA_Enchant assets in BP_DataRegistry."),
                       *EnchID.ToString(), *Pair.Key.ToString());
            }
        }

        if (ResolvedList.Num() > 0)
        {
            AppliedEnchantments.Add(Pair.Key, MoveTemp(ResolvedList));
        }
    }
}
