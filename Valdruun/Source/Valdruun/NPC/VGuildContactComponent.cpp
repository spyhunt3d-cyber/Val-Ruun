#include "VGuildContactComponent.h"

// Guild systems  -  commission board and rank.
#include "Quests/VGuildPost.h"
#include "Quests/VQuestData.h"

// City standing  -  check if player is Exiled before opening the board.
#include "Quests/VCityStanding.h"

// NPC owner  -  to read the home city for standing check.
#include "NPC/VNPCCharacter.h"
#include "NPC/VNPCData.h"

// UE5 helpers.
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVGuildContactComponent::UVGuildContactComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVGuildContactComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache VGuildPost subsystem.
    UGameInstance* GI = GetOwner() ? GetOwner()->GetGameInstance() : nullptr;
    CachedGuildPost = GI ? GI->GetSubsystem<UVGuildPost>() : nullptr;

    if (!CachedGuildPost)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildContactComponent::BeginPlay  -  owner '%s' cannot find VGuildPost. "
                 "Commission board will not function."),
            *GetOwner()->GetName());
    }

    // Copy ContactCity from the owner NPC if not explicitly set.
    if (ContactCity.IsNone())
    {
        AVNPCCharacter* OwnerNPC = Cast<AVNPCCharacter>(GetOwner());
        if (OwnerNPC && OwnerNPC->NPCDataAsset)
        {
            ContactCity = OwnerNPC->NPCDataAsset->HomeCity;
        }
    }

    if (ContactCity.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildContactComponent::BeginPlay  -  guild contact on '%s' has no ContactCity. "
                 "Standing checks for board access will not apply. "
                 "Assign HomeCity on the NPC data asset or override ContactCity."),
            *GetOwner()->GetName());
    }
}


// =============================================================================
// BOARD ACTIONS
// =============================================================================

void UVGuildContactComponent::OpenGuildBoard(AActor* Interactor)
{
    if (!CachedGuildPost)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGuildContactComponent::OpenGuildBoard  -  VGuildPost not available. "
                 "Cannot open the commission board."));
        return;
    }

    // Check if player is Exiled from this city  -  guild contacts refuse Exiled players.
    if (!ContactCity.IsNone())
    {
        UGameInstance* GI = GetOwner() ? GetOwner()->GetGameInstance() : nullptr;
        UVCityStanding* CitySub = GI ? GI->GetSubsystem<UVCityStanding>() : nullptr;
        if (CitySub && CitySub->IsExiled(ContactCity))
        {
            UE_LOG(LogTemp, Log,
                TEXT("UVGuildContactComponent::OpenGuildBoard  -  player is Exiled from '%s'. "
                     "Firing OnGuildBoardRefused."),
                *ContactCity.ToString());
            OnGuildBoardRefused();
            return;
        }
    }

    // Push this contact's commission list to VGuildPost.
    // VGuildPost::GetAccessibleCommissions() then filters by player rank.
    TArray<UVQuestData*> RawCommissions;
    for (const TObjectPtr<UVQuestData>& Quest : AvailableCommissions)
    {
        if (Quest)
        {
            RawCommissions.Add(Quest.Get());
        }
    }

    CachedGuildPost->SetAvailableCommissions(RawCommissions);

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildContactComponent::OpenGuildBoard  -  loaded %d commissions from '%s' "
             "contact into VGuildPost. Opening board."),
        RawCommissions.Num(),
        *ContactCity.ToString());

    // Notify Blueprint  -  the Blueprint opens the VGuildPostWidget.
    OnGuildBoardOpened();
}

void UVGuildContactComponent::RefreshCommissions(const TArray<UVQuestData*>& NewCommissions)
{
    AvailableCommissions.Empty(NewCommissions.Num());
    for (UVQuestData* Quest : NewCommissions)
    {
        if (Quest)
        {
            AvailableCommissions.Add(Quest);
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildContactComponent::RefreshCommissions  -  refreshed to %d commissions "
             "for contact in '%s'."),
        AvailableCommissions.Num(), *ContactCity.ToString());
}


// =============================================================================
// QUERIES
// =============================================================================

FText UVGuildContactComponent::GetPlayerRankDisplayName() const
{
    if (!CachedGuildPost)
    {
        return FText::FromString("Outsider");
    }

    // Map the integer rank to a display name.
    // GDD § 8.1  -  five rank tiers above Outsider: Iron, Bronze, Silver, Gold, Black Mark.
    const int32 Rank = CachedGuildPost->GetUnveiledRank();

    switch (Rank)
    {
        case 0:  return FText::FromString("Outsider");
        case 1:  return FText::FromString("Iron");
        case 2:  return FText::FromString("Bronze");
        case 3:  return FText::FromString("Silver");
        case 4:  return FText::FromString("Gold");
        case 5:  return FText::FromString("Black Mark");
        default: return FText::FromString("Unknown");
    }
}
