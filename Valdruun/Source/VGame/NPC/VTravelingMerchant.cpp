#include "VTravelingMerchant.h"

// Shop component  -  handles item transactions with Fettlewick's premium pricing.
#include "NPC/VShopkeeperComponent.h"
#include "NPC/VNPCData.h"

// Game flow  -  chapter binding to update city schedule.
#include "VGameFlowManager.h"

// Economy constants  -  FettlewickPricePremium (1.20x).
#include "VGameConstants.h"

// Scheduler subsystem  -  registers this actor as the authoritative Fettlewick source.
#include "NPC/VFettlewickScheduler.h"

// UE5 helpers.
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVTravelingMerchant::AVTravelingMerchant()
{
    // No tick needed  -  all event-driven.
    PrimaryActorTick.bCanEverTick = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void AVTravelingMerchant::BeginPlay()
{
    // Run the base NPC initialization (registers with VNPCManager, etc.)
    Super::BeginPlay();

    // Bind to VGameFlowManager::OnChapterTransition to update Fettlewick's
    // current city when the chapter changes.
    UGameInstance* GI = GetGameInstance();
    UVGameFlowManager* FlowMgr = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;
    if (FlowMgr)
    {
        FlowMgr->OnChapterTransition.AddDynamic(
            this, &AVTravelingMerchant::HandleChapterTransition);

        // Set the initial city based on the current chapter.
        CurrentCityThisChapter = GetCityForChapter(FlowMgr->GetCurrentChapter());
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVTravelingMerchant::BeginPlay  -  VGameFlowManager not found. "
                 "Fettlewick's chapter-city schedule will not update automatically."));
    }

    // Set up the shopkeeper component with Fettlewick's inventory.
    // ShopkeeperComp is created by the Blueprint subclass  -  assign it there.
    if (ShopkeeperComp)
    {
        ShopkeeperComp->StandardInventoryIDs = FettlewickInventoryIDs;
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVTravelingMerchant::BeginPlay  -  ShopkeeperComp is null on Fettlewick. "
                 "Assign the VShopkeeperComponent reference in BP_Fettlewick::BeginPlay."));
    }

    // Register with VFettlewickScheduler so quest/achievement systems can
    // query Fettlewick's city without holding an actor reference.
    UGameInstance* GIForScheduler = GetGameInstance();
    UVFettlewickScheduler* Scheduler = GIForScheduler
        ? GIForScheduler->GetSubsystem<UVFettlewickScheduler>()
        : nullptr;
    if (Scheduler)
    {
        Scheduler->RegisterMerchant(this);
    }

    UE_LOG(LogTemp, Log,
        TEXT("AVTravelingMerchant::BeginPlay  -  Fettlewick initialized. "
             "Current city this chapter: '%s'."),
        *CurrentCityThisChapter.ToString());
}

void AVTravelingMerchant::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Unbind chapter transition delegate.
    UGameInstance* GI = GetGameInstance();
    UVGameFlowManager* FlowMgr = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;
    if (FlowMgr)
    {
        FlowMgr->OnChapterTransition.RemoveDynamic(
            this, &AVTravelingMerchant::HandleChapterTransition);
    }

    // Unregister from the scheduler so it knows no merchant is active.
    UVFettlewickScheduler* Scheduler = GI
        ? GI->GetSubsystem<UVFettlewickScheduler>()
        : nullptr;
    if (Scheduler)
    {
        Scheduler->UnregisterMerchant();
    }

    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// CHAPTER SCHEDULE
// =============================================================================

FName AVTravelingMerchant::GetCityForChapter(int32 ChapterIndex) const
{
    const FName* Found = ChapterCitySchedule.Find(ChapterIndex);
    return Found ? *Found : NAME_None;
}

bool AVTravelingMerchant::IsInCity(FName CityID) const
{
    if (CityID.IsNone() || CurrentCityThisChapter.IsNone())
    {
        return false;
    }
    return CurrentCityThisChapter == CityID;
}

bool AVTravelingMerchant::IsActiveThisChapter() const
{
    return !CurrentCityThisChapter.IsNone();
}


// =============================================================================
// INTERACTION OVERRIDES
// =============================================================================

bool AVTravelingMerchant::CanInteract_Implementation(AActor* Interactor) const
{
    // Base NPC checks (chapter, hidden, dialogue active).
    if (!Super::CanInteract_Implementation(Interactor))
    {
        return false;
    }

    // Additional Fettlewick check: must be in the current city.
    // The level designer places the Fettlewick actor in every city level but
    // hides it in cities he's not visiting this chapter. CanInteract gates
    // the interaction prompt so the hidden actor doesn't accept inputs.
    if (CurrentCityThisChapter.IsNone())
    {
        return false;    // Fettlewick isn't present this chapter.
    }

    // We check by city ID matching the NPC's registered HomeCity for this
    // actor instance  -  each city level has its own Fettlewick actor placed
    // at the town square. Only the one matching CurrentCityThisChapter is shown.
    const FName ActorHomeCity = GetHomeCity();
    return ActorHomeCity == CurrentCityThisChapter;
}

FText AVTravelingMerchant::GetInteractPromptText_Implementation() const
{
    // Fettlewick uses a distinctive prompt  -  not the default "Talk to [Name]".
    return FText::FromString("Browse Fettlewick's Wares");
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void AVTravelingMerchant::HandleChapterTransition(int32 OldChapter, int32 NewChapter)
{
    const FName PreviousCity = CurrentCityThisChapter;
    CurrentCityThisChapter = GetCityForChapter(NewChapter);

    // Fire departure event for the old city if Fettlewick was present.
    if (!PreviousCity.IsNone() && PreviousCity != CurrentCityThisChapter)
    {
        OnFettlewickDeparted(PreviousCity);
    }

    // Fire arrival event for the new city if Fettlewick is present.
    if (!CurrentCityThisChapter.IsNone())
    {
        OnFettlewickArrived(CurrentCityThisChapter);

        UE_LOG(LogTemp, Log,
            TEXT("AVTravelingMerchant::HandleChapterTransition  -  Fettlewick arrives in '%s' "
                 "for chapter %d."),
            *CurrentCityThisChapter.ToString(), NewChapter);
    }
    else
    {
        UE_LOG(LogTemp, Log,
            TEXT("AVTravelingMerchant::HandleChapterTransition  -  Fettlewick is not "
                 "present in chapter %d."), NewChapter);
    }

    // Refresh shopkeeper stock for the new chapter.
    if (ShopkeeperComp)
    {
        ShopkeeperComp->RefreshStock();
    }
}
