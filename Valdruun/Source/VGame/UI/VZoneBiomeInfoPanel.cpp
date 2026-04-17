#include "UI/VZoneBiomeInfoPanel.h"
#include "Companions/VTacticalAdvisorSystem.h"
#include "Companions/VZoneThreatData.h"
#include "Companions/VCompanionManager.h"
#include "Kismet/GameplayStatics.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// PopulateForZone
// ─────────────────────────────────────────────────────────────────────────────

void UVZoneBiomeInfoPanel::PopulateForZone(FName ZoneID)
{
    if (ZoneID == NAME_None)
    {
        UE_LOG(LogTemp, Warning, TEXT("VZoneBiomeInfoPanel::PopulateForZone — ZoneID is None. Ignoring."));
        return;
    }

    ActiveZoneID = ZoneID;
    bIsPanelOpen = true;

    // Get the tactical advisor to build the full panel data struct.
    UVTacticalAdvisorSystem* Advisor = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVTacticalAdvisorSystem>()
        : nullptr;

    if (!Advisor)
    {
        UE_LOG(LogTemp, Warning, TEXT("VZoneBiomeInfoPanel::PopulateForZone — VTacticalAdvisorSystem not found. Panel shows empty data."));
        OnPanelPopulated(FVBiomePanelData{});
        return;
    }

    // Retrieve the threat data for this zone (may be null for safe zones).
    const UVZoneThreatData* ThreatData = Advisor->GetZoneThreatData(ZoneID);

    // Build the full panel data struct from all 5 sections.
    FVBiomePanelData PanelData;

    // ── Section 1: Zone Identity ──────────────────────────────────────────

    // Zone name comes from VZoneManager; we use a plain FText built from
    // the ZoneID string as a fallback — Blueprint can override from VZoneData.
    PanelData.ZoneName         = FText::FromName(ZoneID);
    PanelData.ThreatLevel      = ThreatData ? ThreatData->ThreatLevel      : EVThreatLevel::Low;
    PanelData.bIsSeraphveilZone = ThreatData ? ThreatData->bIsSeraphveilZone : false;

    // ── Section 2: Elemental Profile ──────────────────────────────────────

    if (ThreatData)
    {
        PanelData.DominantEnemyElements   = ThreatData->DominantEnemyElements;
        PanelData.DominantEnemyWeaknesses = ThreatData->DominantEnemyWeaknesses;
        PanelData.AvoidElements           = ThreatData->AvoidElements;
    }
    // No ThreatData → empty arrays (safe zone; Blueprint shows "–" placeholders).

    // ── Section 3: Party Suitability ──────────────────────────────────────

    // Both GetPartyMatchState and GetPartyMatchText need the active party list.
    TArray<FName> ActiveParty;
    if (UVCompanionManager* CompMgr = GetGameInstance()
            ? GetGameInstance()->GetSubsystem<UVCompanionManager>()
            : nullptr)
    {
        ActiveParty = CompMgr->GetActiveParty();
    }

    PanelData.MatchState         = Advisor->GetPartyMatchState(ZoneID, ActiveParty);
    PanelData.MatchStateText     = Advisor->GetPartyMatchText(ZoneID, ActiveParty);
    PanelData.TopRecommendations = Advisor->GetRecommendedCompanions(ZoneID);

    // ── Section 4: Bestiary Preview ───────────────────────────────────────

    if (ThreatData)
    {
        // Limit to ZoneBiomeBestiaryPreviewCount (4) entries.
        const int32 MaxEntries = ValdruunConstants::ZoneBiomeBestiaryPreviewCount;
        const int32 Count      = FMath::Min(ThreatData->KnownEnemyIDs.Num(), MaxEntries);
        for (int32 i = 0; i < Count; ++i)
        {
            PanelData.KnownEnemyIDs.Add(ThreatData->KnownEnemyIDs[i]);
        }
    }

    // ── Section 5: Intel Text ─────────────────────────────────────────────

    // Build a tooltip struct first — bIsRevealed maps to the "full intel" gate
    // (a revealed zone = player has visited/scanned it = full biome info available).
    FVZoneTooltipData TooltipData;
    Advisor->BuildTooltipData(ZoneID, TooltipData);
    PanelData.bHasFullIntel = TooltipData.bIsRevealed;

    if (ThreatData && PanelData.bHasFullIntel)
    {
        PanelData.BriefingText  = ThreatData->BriefingText;
        PanelData.SpecialHazard = ThreatData->SpecialHazard;
    }
    // Else: BriefingText stays empty — Blueprint shows a locked intel placeholder.

    // Fire the event — Blueprint renders all 5 sections.
    OnPanelPopulated(PanelData);
}

// ─────────────────────────────────────────────────────────────────────────────
// ClearPanel
// ─────────────────────────────────────────────────────────────────────────────

void UVZoneBiomeInfoPanel::ClearPanel()
{
    // Guard — avoid a spurious animation trigger when already cleared.
    if (!bIsPanelOpen)
    {
        return;
    }

    bIsPanelOpen = false;
    ActiveZoneID = NAME_None;

    OnPanelCleared();
}

// ─────────────────────────────────────────────────────────────────────────────
// NotifyQuickActionPressed
// ─────────────────────────────────────────────────────────────────────────────

void UVZoneBiomeInfoPanel::NotifyQuickActionPressed()
{
    if (ActiveZoneID == NAME_None)
    {
        UE_LOG(LogTemp, Warning, TEXT("VZoneBiomeInfoPanel::NotifyQuickActionPressed — no active zone. Ignoring."));
        return;
    }

    OnQuickActionActivated(ActiveZoneID);
}
