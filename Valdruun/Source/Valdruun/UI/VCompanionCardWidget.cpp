#include "UI/VCompanionCardWidget.h"
#include "Companions/VCompanionDisplayData.h"
#include "Companions/VCompanionData.h"
#include "Companions/VApprovalSystem.h"
#include "Quests/VQuestManager.h"
#include "Progression/VExperienceManager.h"
#include "Characters/VBaseCharacter.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVCompanionCardWidget  -  Initialization
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionCardWidget::InitializeCard(FName InCompanionID,
                                           UVCompanionDisplayData* InDisplayData,
                                           EVCompanionCardState InCardState)
{
    // Validate the display data asset  -  the card cannot display anything meaningful without it.
    if (!IsValid(InDisplayData))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCompanionCardWidget::InitializeCard  -  DisplayData is null for companion '%s'. "
                 "Assign a UVCompanionDisplayData asset in VCompanionManager::DisplayDataAssets."),
            *InCompanionID.ToString());
        return;
    }

    // Cache all identity data.
    CompanionID        = InCompanionID;
    CachedDisplayData  = InDisplayData;
    CardState          = InCardState;
    bIsSelected        = false;

    // Query live approval tier from VApprovalSystem.
    // For unrecruited companions this returns Guarded (the safe default)  - 
    // unrecruited companions have no approval entry and should never show
    // anything tier-gated.
    CachedApprovalTier = QueryApprovalTier();

    // Determine personal quest status using approval tier and quest state.
    // Pass the PersonalQuestID from UVCompanionData via the display asset's matching ID.
    // VCompanionDisplayData carries the same CompanionID used to look up VCompanionData.
    CachedQuestStatus = QueryPersonalQuestStatus(InDisplayData->CompanionID);

    // Cache HP/MP/Level from the live character actor (if one exists).
    // Unrecruited companions and benched companions without an active actor
    // will have these cached as 0.
    CacheCharacterStats();

    // Fire the Blueprint event now that all data is ready.
    // Blueprint populates every visual element from this single call.
    OnCardDataReady(CachedDisplayData,
                    CachedApprovalTier,
                    CachedQuestStatus,
                    CachedLevel,
                    CachedCurrentHP, CachedMaxHP,
                    CachedCurrentMP, CachedMaxMP);
}

void UVCompanionCardWidget::SetCardState(EVCompanionCardState NewState)
{
    // No-op if nothing actually changed  -  avoids unnecessary Blueprint event spam.
    if (CardState == NewState)
    {
        return;
    }

    CardState = NewState;

    // Notify Blueprint so it can update opacity, overlays, and state indicators.
    OnCardStateChanged(NewState);
}

void UVCompanionCardWidget::SetSelected(bool bSelected)
{
    // No-op if the selection state isn't changing.
    if (bIsSelected == bSelected)
    {
        return;
    }

    bIsSelected = bSelected;

    // Notify Blueprint to draw or clear the selection highlight ring.
    OnSelectionChanged(bIsSelected);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompanionCardWidget  -  State Queries
// ─────────────────────────────────────────────────────────────────────────────

bool UVCompanionCardWidget::CanBeSwapped() const
{
    // Unrecruited companions are display-only  -  they cannot be moved into the party.
    // Their card shows a lock overlay with a recruitment hint and is non-interactive.
    return CardState != EVCompanionCardState::Unrecruited;
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompanionCardWidget  -  User Interaction
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionCardWidget::NativeOnCardClicked()
{
    // Broadcast to VPartySwapWidget. The parent widget handles all swap logic  - 
    // the card itself never decides whether a swap is valid.
    OnCardClicked.Broadcast(CompanionID);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompanionCardWidget  -  Display Helpers
// ─────────────────────────────────────────────────────────────────────────────

UTexture2D* UVCompanionCardWidget::GetCurrentPortraitTexture() const
{
    if (!IsValid(CachedDisplayData))
    {
        return nullptr;
    }

    // Choose the expression key based on the current approval tier.
    // "bond"    at Bond tier (86+)   -  warmth, full trust.
    // "guarded" at Guarded tier      -  closed off, cautious.
    // "neutral" for Open / Trusted   -  default resting expression.
    FName ExpressionKey;
    switch (CachedApprovalTier)
    {
        case EVApprovalTier::Bond:
            ExpressionKey = FName("bond");
            break;
        case EVApprovalTier::Guarded:
            ExpressionKey = FName("guarded");
            break;
        default:
            ExpressionKey = FName("neutral");
            break;
    }

    // GetPortraitTexture() handles the bond tier guard and the "neutral" fallback.
    return CachedDisplayData->GetPortraitTexture(ExpressionKey, CachedApprovalTier);
}

bool UVCompanionCardWidget::ShouldShowFullBio() const
{
    // BioFull is only shown at Trusted tier (61+) or Bond (86+).
    // At Guarded / Open the player has not yet earned the companion's full story.
    return CachedApprovalTier == EVApprovalTier::Trusted
        || CachedApprovalTier == EVApprovalTier::Bond;
}

float UVCompanionCardWidget::GetHPFraction() const
{
    // Prevent divide-by-zero. Returns 0.0 for unrecruited companions.
    if (CachedMaxHP <= 0.0f)
    {
        return 0.0f;
    }

    return FMath::Clamp(CachedCurrentHP / CachedMaxHP, 0.0f, 1.0f);
}

float UVCompanionCardWidget::GetMPFraction() const
{
    // Prevent divide-by-zero. Returns 0.0 for unrecruited companions.
    if (CachedMaxMP <= 0.0f)
    {
        return 0.0f;
    }

    return FMath::Clamp(CachedCurrentMP / CachedMaxMP, 0.0f, 1.0f);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompanionCardWidget  -  Internal Helpers
// ─────────────────────────────────────────────────────────────────────────────

EVApprovalTier UVCompanionCardWidget::QueryApprovalTier() const
{
    // Unrecruited companions have no approval entry  -  always Guarded.
    if (CardState == EVCompanionCardState::Unrecruited)
    {
        return EVApprovalTier::Guarded;
    }

    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionCardWidget::QueryApprovalTier  -  GameInstance is null. "
                 "Returning Guarded as safe default."));
        return EVApprovalTier::Guarded;
    }

    const UVApprovalSystem* ApprovalSys = GI->GetSubsystem<UVApprovalSystem>();
    if (!IsValid(ApprovalSys))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionCardWidget::QueryApprovalTier  -  VApprovalSystem subsystem "
                 "not found. Returning Guarded as safe default."));
        return EVApprovalTier::Guarded;
    }

    return ApprovalSys->GetApprovalTier(CompanionID);
}

EVPersonalQuestStatus UVCompanionCardWidget::QueryPersonalQuestStatus(FName PersonalQuestID) const
{
    // Below Trusted tier: personal quest is completely hidden. Show lock icon only.
    if (CachedApprovalTier < EVApprovalTier::Trusted)
    {
        return EVPersonalQuestStatus::Locked;
    }

    // No quest ID assigned to this companion (shouldn't happen but guard it).
    if (PersonalQuestID.IsNone())
    {
        return EVPersonalQuestStatus::Locked;
    }

    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        return EVPersonalQuestStatus::Available;
    }

    const UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>();
    if (!IsValid(QuestMgr))
    {
        return EVPersonalQuestStatus::Available;
    }

    // Check completion first  -  completed quests stay shown as Complete even if
    // they were started before Trusted tier (edge case with early approval scripts).
    if (QuestMgr->IsQuestCompleted(PersonalQuestID))
    {
        return EVPersonalQuestStatus::Complete;
    }

    // Check if the quest is currently active (started but not completed).
    if (QuestMgr->IsQuestActive(PersonalQuestID))
    {
        return EVPersonalQuestStatus::InProgress;
    }

    // Trusted tier, quest exists, but not started yet  -  show the teaser.
    return EVPersonalQuestStatus::Available;
}

void UVCompanionCardWidget::CacheCharacterStats()
{
    // Reset all stat caches to 0  -  these will stay 0 for unrecruited companions.
    CachedCurrentHP = 0.0f;
    CachedMaxHP     = 0.0f;
    CachedCurrentMP = 0.0f;
    CachedMaxMP     = 0.0f;
    CachedLevel     = 0;

    // Unrecruited companions have no character actor  -  nothing to read.
    if (CardState == EVCompanionCardState::Unrecruited)
    {
        return;
    }

    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionCardWidget::CacheCharacterStats  -  GameInstance unavailable "
                 "for companion '%s'. HP/MP bars will be empty."),
            *CompanionID.ToString());
        return;
    }

    // VExperienceManager holds a registry of character actors by CompanionID.
    // Active companions will have a registered actor; benched companions may not.
    const UVExperienceManager* ExpMgr = GI->GetSubsystem<UVExperienceManager>();
    if (!IsValid(ExpMgr))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionCardWidget::CacheCharacterStats  -  VExperienceManager not found "
                 "for companion '%s'. HP/MP bars will be empty."),
            *CompanionID.ToString());
        return;
    }

    // GetRegisteredCharacter() returns nullptr for benched companions without an actor.
    // That's expected  -  we just leave the cached values at 0 and the bars show empty.
    const AVBaseCharacter* Char = ExpMgr->GetRegisteredCharacter(CompanionID);
    if (!IsValid(Char))
    {
        // Not an error  -  benched companions don't always have active actors.
        // Bars will show empty, which is acceptable for off-party members.
        return;
    }

    // Read stats directly from the character's BaseStats struct.
    // Note: we show BaseStats HP/MP (not modified stats) because this is a roster
    // screen, not a battle screen. The player sees potential, not buffed/debuffed state.
    CachedCurrentHP = Char->BaseStats.CurrentHP;
    CachedMaxHP     = Char->BaseStats.MaxHP;
    CachedCurrentMP = Char->BaseStats.CurrentMP;
    CachedMaxMP     = Char->BaseStats.MaxMP;
    CachedLevel     = Char->BaseStats.Level;
}
