#include "VFettlewickScheduler.h"

#include "VTravelingMerchant.h"
#include "VGameConstants.h"
#include "Story/VChapterStateMachine.h"
#include "Story/VChapterData.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVFettlewickScheduler::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to chapter transitions so the scheduler can update city state and
    // fire arrival/departure events at the same time AVTravelingMerchant does.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVChapterStateMachine* ChapterSM = GI->GetSubsystem<UVChapterStateMachine>())
        {
            ChapterSM->OnChapterTransitionBegin.AddDynamic(
                this, &UVFettlewickScheduler::HandleChapterTransition);

            UE_LOG(LogTemp, Log,
                   TEXT("VFettlewickScheduler: Bound to VChapterStateMachine::OnChapterTransitionBegin."));
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("VFettlewickScheduler: VChapterStateMachine not found. ")
                   TEXT("City state will not auto-refresh on chapter boundaries."));
        }
    }

    // Seed the inventory for chapter 0 (Prologue, Fettlewick not present).
    RefreshInventorySeed(0);

    UE_LOG(LogTemp, Log,
           TEXT("VFettlewickScheduler: Initialized. InventorySubsetSeed=%d."), InventorySubsetSeed);
}

void UVFettlewickScheduler::Deinitialize()
{
    // Remove the chapter state machine binding.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVChapterStateMachine* ChapterSM = GI->GetSubsystem<UVChapterStateMachine>())
        {
            ChapterSM->OnChapterTransitionBegin.RemoveDynamic(
                this, &UVFettlewickScheduler::HandleChapterTransition);
        }
    }

    // Clear the merchant reference.
    // NOTE: We do NOT call UnregisterMerchant() here because AVTravelingMerchant::EndPlay()
    // does so independently, and the order of Deinitialize() vs EndPlay() is not guaranteed.
    CachedMerchant.Reset();

    Super::Deinitialize();
}


// =============================================================================
// ACTOR REGISTRATION
// =============================================================================

void UVFettlewickScheduler::RegisterMerchant(AVTravelingMerchant* Merchant)
{
    if (!IsValid(Merchant))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFettlewickScheduler::RegisterMerchant: Null or invalid merchant passed. Ignored."));
        return;
    }

    // Warn if a second merchant registers — two Fettlewick actors in one level
    // is a content error; the last registration wins.
    if (CachedMerchant.IsValid())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFettlewickScheduler::RegisterMerchant: A merchant was already registered. ")
               TEXT("Replacing with new instance. Check for duplicate Fettlewick actors in the level."));
    }

    CachedMerchant = Merchant;

    // Sync current city state immediately from the merchant's live schedule.
    // This is important when RegisterMerchant() fires after a chapter transition
    // has already run (i.e. the merchant spawned mid-chapter, not at chapter start).
    CurrentCityID = Merchant->IsActiveThisChapter()
        ? Merchant->GetCityForChapter(CurrentChapterIndex)
        : NAME_None;

    UE_LOG(LogTemp, Log,
           TEXT("VFettlewickScheduler: Merchant registered. Chapter=%d City='%s'."),
           CurrentChapterIndex, *CurrentCityID.ToString());
}

void UVFettlewickScheduler::UnregisterMerchant()
{
    if (!CachedMerchant.IsValid())
    {
        // Already cleared (actor GC'd, or called twice). Safe no-op.
        return;
    }

    CachedMerchant.Reset();
    CurrentCityID = NAME_None;

    UE_LOG(LogTemp, Log,
           TEXT("VFettlewickScheduler: Merchant unregistered. CurrentCityID cleared."));
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVFettlewickScheduler::IsFettlewickActive() const
{
    if (!CachedMerchant.IsValid())
    {
        return false;
    }

    return CachedMerchant->IsActiveThisChapter();
}


// =============================================================================
// STATE MUTATIONS
// =============================================================================

void UVFettlewickScheduler::NotifyPlayerVisited()
{
    if (bPlayerVisitedThisChapter)
    {
        return;
    }

    bPlayerVisitedThisChapter = true;

    UE_LOG(LogTemp, Log,
           TEXT("VFettlewickScheduler: Player visited Fettlewick's shop this chapter (Chapter %d)."),
           CurrentChapterIndex);
}


// =============================================================================
// INTERNAL HANDLERS
// =============================================================================

void UVFettlewickScheduler::HandleChapterTransition(int32 OldChapterIndex, UVChapterData* NewChapterData)
{
    // Get the new chapter index from VChapterStateMachine — it is the authoritative source.
    // OldChapterIndex is provided by the delegate but we need the NEW index for schedule lookup.
    int32 NewChapterIndex = OldChapterIndex + 1; // safe fallback if subsystem is unavailable
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVChapterStateMachine* ChapterSM = GI->GetSubsystem<UVChapterStateMachine>())
        {
            NewChapterIndex = ChapterSM->GetCurrentChapterIndex();
        }
    }

    // Capture the previous city before clearing state — needed for the departure event.
    const FName PreviousCity = CurrentCityID;

    // Reset per-chapter state.
    bPlayerVisitedThisChapter = false;
    CurrentChapterIndex       = NewChapterIndex;

    // Determine new city from the merchant's schedule.
    FName NewCity = NAME_None;
    if (CachedMerchant.IsValid())
    {
        NewCity = CachedMerchant->GetCityForChapter(NewChapterIndex);
    }

    // Fire departure event if Fettlewick was in a city and is leaving it.
    if (PreviousCity != NAME_None)
    {
        OnFettlewickDeparted(PreviousCity);
    }

    CurrentCityID = NewCity;

    // Fire arrival event if Fettlewick is present in the new chapter.
    if (NewCity != NAME_None)
    {
        LastActiveChapterIndex = NewChapterIndex;
        OnFettlewickArrived(NewCity);
    }

    // Rebuild the deterministic inventory seed for this chapter.
    RefreshInventorySeed(NewChapterIndex);

    UE_LOG(LogTemp, Log,
           TEXT("VFettlewickScheduler: Chapter %d started. Fettlewick city='%s'. Seed=%d."),
           NewChapterIndex, *NewCity.ToString(), InventorySubsetSeed);
}

void UVFettlewickScheduler::RefreshInventorySeed(int32 ChapterIndex)
{
    // Deterministic formula — the same chapter always produces the same seed,
    // so the 6-item subset (FettlewickInventorySubsetSize) is consistent across
    // save/load cycles and session restarts within the same chapter.
    //
    // 7919 is a prime chosen to spread consecutive chapter indices far apart.
    // XOR with a fixed constant prevents seed = 0 at Chapter 0 (Prologue).
    InventorySubsetSeed = (ChapterIndex * 7919) ^ static_cast<int32>(0xDEADBEEF);
}
