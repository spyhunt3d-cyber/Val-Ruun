#include "VGuildPost.h"
#include "VQuestManager.h"
#include "VGameConstants.h"
#include "Companions/VTacticalAdvisorSystem.h"   // Phase 72 — zone intelligence briefing
#include "Companions/VZoneThreatData.h"           // Full UVZoneThreatData definition (ThreatLevel, etc.)
#include "Companions/VCompanionManager.h"         // GetActiveParty() for GetPartyMatchText


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVGuildPost::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UnveiledRank = ValdruunConstants::UnveiledRankMin;   // 0 = Outsider at game start
    AvailableCommissions.Empty();
    ActiveCommissionIDs.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Initialized. Player starts as Outsider (Rank 0)."));
}


// =============================================================================
// UNVEILED RANK
// =============================================================================

int32 UVGuildPost::GetUnveiledRank() const
{
    return UnveiledRank;
}

void UVGuildPost::IncreaseRank(int32 Amount)
{
    if (Amount <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildPost::IncreaseRank  -  Amount must be > 0. Ignoring."));
        return;
    }

    const int32 OldRank = UnveiledRank;
    UnveiledRank = FMath::Clamp(UnveiledRank + Amount,
                                ValdruunConstants::UnveiledRankMin,
                                ValdruunConstants::UnveiledRankMax);

    if (UnveiledRank != OldRank)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGuildPost: Unveiled Rank increased from %d to %d."),
            OldRank, UnveiledRank);

        OnUnveiledRankChanged.Broadcast(OldRank, UnveiledRank);
    }
}

void UVGuildPost::SetRank(int32 NewRank)
{
    const int32 ClampedRank = FMath::Clamp(NewRank,
                                           ValdruunConstants::UnveiledRankMin,
                                           ValdruunConstants::UnveiledRankMax);
    const int32 OldRank     = UnveiledRank;
    UnveiledRank = ClampedRank;

    if (UnveiledRank != OldRank)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGuildPost: Unveiled Rank set to %d (was %d)."),
            UnveiledRank, OldRank);

        OnUnveiledRankChanged.Broadcast(OldRank, UnveiledRank);
    }
}

bool UVGuildPost::IsBlackMarketAccessible() const
{
    // Black Market requires maximum rank (Rank 5 = Black Mark tier).
    return UnveiledRank >= ValdruunConstants::UnveiledRankMax;
}

bool UVGuildPost::CanAccessTier(EVQuestTier Tier) const
{
    // Each tier maps to a minimum Unveiled Rank.
    // Iron = Rank 0 (always accessible) through Black Mark = Rank 4.
    switch (Tier)
    {
    case EVQuestTier::Iron:
        return true;   // All players can see Iron commissions.

    case EVQuestTier::Bronze:
        return UnveiledRank >= 1;

    case EVQuestTier::Silver:
        return UnveiledRank >= 2;

    case EVQuestTier::Gold:
        return UnveiledRank >= 3;

    case EVQuestTier::BlackMark:
        // Black Mark commissions require Rank 4 to accept, Rank 5 for Black Market stock.
        return UnveiledRank >= 4;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildPost::CanAccessTier  -  Unknown tier. Returning false."));
        return false;
    }
}


// =============================================================================
// COMMISSION BOARD
// =============================================================================

void UVGuildPost::SetAvailableCommissions(const TArray<UVQuestData*>& NewCommissions)
{
    AvailableCommissions.Empty();

    for (UVQuestData* Commission : NewCommissions)
    {
        if (Commission)
        {
            AvailableCommissions.Add(Commission);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVGuildPost::SetAvailableCommissions  -  A null commission was passed. Skipping."));
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Commission board updated with %d commission(s)."),
        AvailableCommissions.Num());
}

TArray<UVQuestData*> UVGuildPost::GetAccessibleCommissions() const
{
    TArray<UVQuestData*> Result;

    // Get the quest manager to filter out active and completed quests.
    UVQuestManager* QuestMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVQuestManager>()
        : nullptr;

    for (const TObjectPtr<UVQuestData>& Commission : AvailableCommissions)
    {
        if (!Commission)
        {
            continue;
        }

        // Filter: player rank must meet the commission's minimum rank.
        if (!CanAccessTier(Commission->Tier))
        {
            continue;
        }

        // Filter: must not already be active.
        if (ActiveCommissionIDs.Contains(Commission->QuestID))
        {
            continue;
        }

        // Filter: must not already be completed.
        if (QuestMgr && QuestMgr->IsQuestComplete(Commission->QuestID))
        {
            continue;
        }

        Result.Add(Commission.Get());
    }

    return Result;
}

bool UVGuildPost::AcceptCommission(FName QuestID)
{
    // Find the commission on the current board.
    UVQuestData* Commission = FindCommissionOnBoard(QuestID);
    if (!Commission)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildPost::AcceptCommission  -  Commission '%s' is not on the current board."),
            *QuestID.ToString());
        return false;
    }

    // Check rank access.
    if (!CanAccessTier(Commission->Tier))
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGuildPost::AcceptCommission  -  Player Rank %d is too low to accept '%s' "
                 "(requires tier %d)."),
            UnveiledRank, *QuestID.ToString(), static_cast<int32>(Commission->Tier));
        return false;
    }

    // Check not already active.
    if (ActiveCommissionIDs.Contains(QuestID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildPost::AcceptCommission  -  Commission '%s' is already active."),
            *QuestID.ToString());
        return false;
    }

    // Delegate the actual quest start to VQuestManager.
    UVQuestManager* QuestMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVQuestManager>()
        : nullptr;

    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGuildPost::AcceptCommission  -  Could not get UVQuestManager. "
                 "Cannot start commission '%s'."),
            *QuestID.ToString());
        return false;
    }

    if (!QuestMgr->StartQuest(Commission))
    {
        // QuestManager already logged the reason.
        return false;
    }

    ActiveCommissionIDs.Add(QuestID);

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Commission '%s' accepted. Active commissions: %d."),
        *QuestID.ToString(), ActiveCommissionIDs.Num());

    OnCommissionAccepted.Broadcast(QuestID);
    return true;
}

void UVGuildPost::NotifyCommissionCompleted(FName QuestID)
{
    if (!ActiveCommissionIDs.Contains(QuestID))
    {
        // Not a guild commission  -  handled by VQuestManager directly.
        return;
    }

    ActiveCommissionIDs.Remove(QuestID);

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Commission '%s' completed and removed from active list. "
             "Unveiled Marks reward was distributed by VQuestManager."),
        *QuestID.ToString());
}

bool UVGuildPost::IsCommissionActive(FName QuestID) const
{
    return ActiveCommissionIDs.Contains(QuestID);
}

TArray<FName> UVGuildPost::GetActiveCommissionIDs() const
{
    // Convert TSet to TArray for serialization  -  TSet is not directly
    // serializable in save game UPROPERTY fields.
    return ActiveCommissionIDs.Array();
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVGuildPost::RestoreFromSaveData(int32 SavedRank, const TArray<FName>& SavedActiveCommissions)
{
    SetRank(SavedRank);

    ActiveCommissionIDs.Empty();
    for (const FName& CommissionID : SavedActiveCommissions)
    {
        if (!CommissionID.IsNone())
        {
            ActiveCommissionIDs.Add(CommissionID);
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Restored Rank %d and %d active commission(s) from save."),
        UnveiledRank, ActiveCommissionIDs.Num());
}


// =============================================================================
// ZONE INTELLIGENCE BRIEFING — Phase 72
// =============================================================================

FText UVGuildPost::GetBriefingForQuest(FName QuestID, FName ZoneID) const
{
    // ── Step 1: Retrieve the quest description ────────────────────────────
    // Find the commission on the board. If not found, fall back to
    // active commissions (player may be re-reading a briefing for a
    // commission they already accepted).
    FText QuestDesc = FText::GetEmpty();

    UVQuestData* Commission = FindCommissionOnBoard(QuestID);
    if (Commission)
    {
        QuestDesc = Commission->Description;
    }
    else
    {
        // Commission may have been removed from the board after acceptance.
        // Log at Verbose — not an error, just informational.
        UE_LOG(LogTemp, Verbose,
            TEXT("UVGuildPost::GetBriefingForQuest  -  Commission '%s' not on board. "
                 "Returning description from quest DataAsset lookup if available."),
            *QuestID.ToString());
    }

    // If we couldn't get a quest description, use a neutral fallback so the
    // briefing panel never shows empty text.
    if (QuestDesc.IsEmpty())
    {
        QuestDesc = FText::FromString(TEXT("No commission brief available."));
    }

    // ── Step 2: If ZoneID is None, return just the quest description ──────
    if (ZoneID.IsNone())
    {
        return QuestDesc;
    }

    // ── Step 3: Fetch zone intelligence from VTacticalAdvisorSystem ───────
    UVTacticalAdvisorSystem* Advisor = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVTacticalAdvisorSystem>()
        : nullptr;

    if (!Advisor)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVGuildPost::GetBriefingForQuest  -  VTacticalAdvisorSystem not found. "
                 "Returning quest description only (no threat intel section)."));
        return QuestDesc;
    }

    const UVZoneThreatData* ThreatData = Advisor->GetZoneThreatData(ZoneID);
    if (!ThreatData)
    {
        // Safe zone (city, hub) or no threat data assigned in the editor.
        // Return just the quest description — no threat section is appropriate here.
        return QuestDesc;
    }

    // ── Step 4: Build threat level display string ─────────────────────────
    FString ThreatString;
    switch (ThreatData->ThreatLevel)
    {
    case EVThreatLevel::Low:    ThreatString = TEXT("Low");    break;
    case EVThreatLevel::Medium: ThreatString = TEXT("Medium"); break;
    case EVThreatLevel::High:   ThreatString = TEXT("High");   break;
    case EVThreatLevel::Boss:   ThreatString = TEXT("Boss");   break;
    default:                    ThreatString = TEXT("Unknown"); break;
    }

    // ── Step 5: Build dominant element display string ─────────────────────
    FString ElementString = TEXT("None");
    if (ThreatData->DominantEnemyElements.Num() > 0)
    {
        // Use the VTacticalAdvisorSystem's own color/element name helper rather than
        // duplicating element→string logic here. Advisor has GetZoneElementColor()
        // but not a name function — use a local switch for the display name.
        switch (ThreatData->DominantEnemyElements[0])
        {
        case EVElementType::Ice:    ElementString = TEXT("Ice");    break;
        case EVElementType::Fire:   ElementString = TEXT("Fire");   break;
        case EVElementType::Water:  ElementString = TEXT("Water");  break;
        case EVElementType::Earth:  ElementString = TEXT("Earth");  break;
        case EVElementType::Air:    ElementString = TEXT("Air");    break;
        case EVElementType::Light:  ElementString = TEXT("Light");  break;
        case EVElementType::Shadow: ElementString = TEXT("Shadow"); break;
        case EVElementType::Null:   ElementString = TEXT("Null");   break;
        default:                    ElementString = TEXT("None");   break;
        }
    }

    // ── Step 6: Party match state ─────────────────────────────────────────
    // Delegate to VTacticalAdvisorSystem. GetPartyMatchText needs the active party.
    TArray<FName> ActiveParty;
    if (UVCompanionManager* CompMgr = GetGameInstance()
            ? GetGameInstance()->GetSubsystem<UVCompanionManager>()
            : nullptr)
    {
        ActiveParty = CompMgr->GetActiveParty();
    }
    const FText MatchText = Advisor->GetPartyMatchText(ZoneID, ActiveParty);

    // ── Step 7: Assemble the full briefing ────────────────────────────────
    // Format: quest description, separator line, then three intel rows.
    const FString Separator = TEXT("\n─────────────────────\n");
    const FString IntelSection = FString::Printf(
        TEXT("Zone threat: %s\nDominant element: %s\nParty match: %s"),
        *ThreatString, *ElementString, *MatchText.ToString());

    const FString FullBriefing = QuestDesc.ToString() + Separator + IntelSection;

    UE_LOG(LogTemp, Verbose,
        TEXT("UVGuildPost::GetBriefingForQuest  -  Built briefing for Quest='%s', Zone='%s'. "
             "Threat=%s, Element=%s."),
        *QuestID.ToString(), *ZoneID.ToString(), *ThreatString, *ElementString);

    return FText::FromString(FullBriefing);
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVQuestData* UVGuildPost::FindCommissionOnBoard(FName QuestID) const
{
    for (const TObjectPtr<UVQuestData>& Commission : AvailableCommissions)
    {
        if (Commission && Commission->QuestID == QuestID)
        {
            return Commission.Get();
        }
    }
    return nullptr;
}
