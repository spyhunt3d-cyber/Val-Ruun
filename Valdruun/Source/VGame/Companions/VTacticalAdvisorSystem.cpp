#include "Companions/VTacticalAdvisorSystem.h"
#include "Companions/VZoneThreatData.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VApprovalSystem.h"
#include "Codex/VBestiaryManager.h"
#include "World/VDifficultySubsystem.h"
#include "World/VZoneData.h"
#include "Quests/VQuestManager.h"
#include "AI/VEnemyCharacter.h"
#include "AI/VEnemyData.h"
#include "Characters/VCompanion.h"
#include "Items/VInventoryComponent.h"
#include "Items/VWeaponData.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"

/**
 * VTacticalAdvisorSystem.cpp
 *
 * Implementation of zone intelligence aggregation, companion scoring,
 * combat advisories, and dungeon briefings.
 *
 * All methods are read-only queries — no state is mutated here.
 * All scoring logic follows the constants in VGameConstants.h.
 *
 * Phase 72 — Companion Tactical Advisory & Zone Intelligence
 */


// ────────────���──────────────────────���─────────────────────────────────
// UGameInstanceSubsystem lifecycle
// ───────────────────────────────────────────────��─────────────────────

void UVTacticalAdvisorSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache all subsystem pointers once. If any are null after this block,
    // the corresponding public methods guard with null-checks before using them.
    UGameInstance* GI = GetGameInstance();
    CachedCompanionManager    = GI->GetSubsystem<UVCompanionManager>();
    CachedApprovalSystem      = GI->GetSubsystem<UVApprovalSystem>();
    CachedBestiaryManager     = GI->GetSubsystem<UVBestiaryManager>();
    CachedDifficultySubsystem = GI->GetSubsystem<UVDifficultySubsystem>();
    CachedQuestManager        = GI->GetSubsystem<UVQuestManager>();

    // Build ClassElementMap from GDD § 11 class identities.
    // This table is the single source of truth for class → element affinity.
    // Never edit at runtime — it is populated once here and then read-only.
    //
    // EVClassType values verified against VTypes.h:
    //   Ruinedge, Mirrorclad, Gravewarden, Loomcaster, Nullhunter,
    //   Spiritcaller, Veilthread, Voidtracker, Stormcaller, ResonanceBlade,
    //   BloodriteHealer, None
    // Companion racial element map — origin kingdom per GDD § 12.
    // Used for the +1 racial passive score when the companion's race has a
    // natural affinity for the zone's dominant element.
    //   Keth:    Firstaria (Stonemarked/Earth)
    //   Seriva:  Tidegate — Maren Water kingdom
    //   Voss:    Irongate — Rimvael/Frostkin lineage (Ice)
    //   Sylara:  Dawnmere — Luminae Fae (Light)
    //   Cassin:  Duskfall — Umbrel heritage (Shadow)
    //   Talvara: Scorchwall — Embral Fire kingdom
    //   Essa:    Cloudfall — Aethori Air kingdom
    //   Davan:   Fraterna — Ferali beastkin (no elemental passive)
    CompanionRaceElementMap.Add(VCompanionIDs::Keth,    EVElementType::Earth);
    CompanionRaceElementMap.Add(VCompanionIDs::Seriva,  EVElementType::Water);
    CompanionRaceElementMap.Add(VCompanionIDs::Voss,    EVElementType::Ice);
    CompanionRaceElementMap.Add(VCompanionIDs::Sylara,  EVElementType::Light);
    CompanionRaceElementMap.Add(VCompanionIDs::Cassin,  EVElementType::Shadow);
    CompanionRaceElementMap.Add(VCompanionIDs::Talvara, EVElementType::Fire);
    CompanionRaceElementMap.Add(VCompanionIDs::Essa,    EVElementType::Air);
    CompanionRaceElementMap.Add(VCompanionIDs::Davan,   EVElementType::None);

    ClassElementMap.Add(EVClassType::Ruinedge,        EVElementType::Shadow);
    ClassElementMap.Add(EVClassType::Mirrorclad,      EVElementType::Light);
    ClassElementMap.Add(EVClassType::Gravewarden,     EVElementType::Earth);
    ClassElementMap.Add(EVClassType::Loomcaster,      EVElementType::Ice);    // Fate-weaving; cold precision
    ClassElementMap.Add(EVClassType::Nullhunter,      EVElementType::Null);   // Seraphveil counters
    ClassElementMap.Add(EVClassType::Spiritcaller,    EVElementType::Water);  // Water spirits
    ClassElementMap.Add(EVClassType::Veilthread,      EVElementType::Shadow); // Veil = shadow domain
    ClassElementMap.Add(EVClassType::Voidtracker,     EVElementType::Null);   // Cassin — void walker
    ClassElementMap.Add(EVClassType::Stormcaller,     EVElementType::Air);    // GDD: Storm weather bonus
    ClassElementMap.Add(EVClassType::ResonanceBlade,  EVElementType::Light);  // Resonance = radiant
    ClassElementMap.Add(EVClassType::BloodriteHealer, EVElementType::None);   // Healer — non-elemental
    ClassElementMap.Add(EVClassType::None,            EVElementType::None);   // Sentinel / unassigned
}


// ─────────────────────────────────────────────────��───────────────────
// ZONE THREAT DATA REGISTRY
// ─────────────────────────────────────────────────────────────────────

UVZoneThreatData* UVTacticalAdvisorSystem::GetZoneThreatData(FName ZoneID) const
{
    // NAME_None is a valid "no zone" signal — VeryVerbose so it doesn't spam logs.
    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("[VTacticalAdvisorSystem] GetZoneThreatData called with NAME_None."));
        return nullptr;
    }

    const TObjectPtr<UVZoneThreatData>* Found = ZoneThreatDataRegistry.Find(ZoneID);
    if (!Found || !(*Found))
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("[VTacticalAdvisorSystem] No ThreatData registered for zone: %s"),
            *ZoneID.ToString());
        return nullptr;
    }

    return Found->Get();
}

void UVTacticalAdvisorSystem::BuildTooltipData(FName ZoneID, FVZoneTooltipData& OutData) const
{
    // Reset to safe defaults before populating.
    OutData = FVZoneTooltipData();
    OutData.ThreatLevel = EVThreatLevel::Low;
    OutData.bIsRevealed = false;

    if (ZoneID.IsNone()) return;

    // For now, treat all zones as "revealed" for tooltip purposes.
    // When VMapRevealManager integration is added, check EVMapRevealState here.
    // The tooltip is only shown by Blueprint after its hover delay timer fires,
    // so Blueprint additionally gates the tooltip on map reveal state in its own logic.
    OutData.bIsRevealed = true;
    OutData.ZoneName = FText::FromName(ZoneID);   // Blueprint overrides with proper display name

    const UVZoneThreatData* ThreatData = GetZoneThreatData(ZoneID);
    if (!ThreatData) return;   // Safe defaults already set — city or unregistered zone

    OutData.ThreatLevel = ThreatData->ThreatLevel;

    // Populate up to 3 dominant elements for the element icon row.
    const int32 MaxElements = 3;
    for (int32 i = 0; i < FMath::Min(ThreatData->DominantEnemyElements.Num(), MaxElements); ++i)
    {
        OutData.DominantElements.Add(ThreatData->DominantEnemyElements[i]);
    }
}

FLinearColor UVTacticalAdvisorSystem::GetZoneElementColor(FName ZoneID) const
{
    const UVZoneThreatData* ThreatData = GetZoneThreatData(ZoneID);
    if (!ThreatData || ThreatData->DominantEnemyElements.Num() == 0)
    {
        return FLinearColor::White;
    }

    return GetElementColor(ThreatData->DominantEnemyElements[0]);
}

// static
FLinearColor UVTacticalAdvisorSystem::GetElementColor(EVElementType Element)
{
    // Color palette matches VNullShieldVisualComponent (Phase 64).
    // These are editorial art direction values — do not tune here.
    switch (Element)
    {
        case EVElementType::Ice:    return FLinearColor(0.659f, 0.831f, 0.941f);  // #A8D4F0
        case EVElementType::Fire:   return FLinearColor(0.910f, 0.439f, 0.188f);  // #E87030
        case EVElementType::Water:  return FLinearColor(0.188f, 0.565f, 0.659f);  // #3090A8
        case EVElementType::Earth:  return FLinearColor(0.565f, 0.376f, 0.188f);  // #906030
        case EVElementType::Air:    return FLinearColor(0.847f, 0.910f, 0.941f);  // #D8E8F0
        case EVElementType::Light:  return FLinearColor(0.941f, 0.847f, 0.282f);  // #F0D848
        case EVElementType::Shadow: return FLinearColor(0.290f, 0.157f, 0.439f);  // #4A2870
        case EVElementType::Null:   return FLinearColor(0.894f, 0.878f, 0.878f);  // #E4E0E0 (pulse in BP)
        default:                    return FLinearColor::White;
    }
}


// ──────────────────────────────────────────────────���──────────────────
// COMPANION RECOMMENDATIONS
// ───────────────────────────────────────────���─────────────────────────

TArray<FVCompanionRecommendation> UVTacticalAdvisorSystem::GetRecommendedCompanions(FName ZoneID) const
{
    const UVZoneThreatData* ThreatData = GetZoneThreatData(ZoneID);
    if (!ThreatData)
    {
        // No threat data for this zone — no recommendations to show.
        return {};
    }

    if (!CachedCompanionManager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VTacticalAdvisorSystem] GetRecommendedCompanions: CompanionManager is null."));
        return {};
    }

    // Score all 8 companions. Static array of IDs avoids allocation every call.
    // This list is the canonical companion roster — matches VCompanionIDs namespace.
    static const TArray<FName> AllCompanions = {
        VCompanionIDs::Keth,
        VCompanionIDs::Seriva,
        VCompanionIDs::Voss,
        VCompanionIDs::Sylara,
        VCompanionIDs::Cassin,
        VCompanionIDs::Talvara,
        VCompanionIDs::Essa,
        VCompanionIDs::Davan
    };

    TArray<FVCompanionRecommendation> Scored;
    Scored.Reserve(AllCompanions.Num());
    for (const FName& ID : AllCompanions)
    {
        Scored.Add(ScoreCompanion(ID, ThreatData));
    }

    // Sort descending by score so the best match is first.
    Scored.Sort([](const FVCompanionRecommendation& A, const FVCompanionRecommendation& B)
    {
        return A.Score > B.Score;
    });

    // Return only the top TacticalAdvisoryTopN (3) entries.
    const int32 Count = FMath::Min(Scored.Num(), ValdruunConstants::TacticalAdvisoryTopN);
    return TArray<FVCompanionRecommendation>(Scored.GetData(), Count);
}

FVCompanionRecommendation UVTacticalAdvisorSystem::ScoreCompanion(
    FName CompanionID,
    const UVZoneThreatData* ThreatData) const
{
    FVCompanionRecommendation Result;
    Result.CompanionID = CompanionID;
    Result.bIsRecruited = CachedCompanionManager->IsRecruited(CompanionID);
    Result.bIsCurrentlyActive = CachedCompanionManager->IsInParty(CompanionID);

    // Look up the companion's class and its primary element.
    const EVClassType CompanionClass = CachedCompanionManager->GetCompanionClass(CompanionID);
    const EVElementType* ClassElemPtr = ClassElementMap.Find(CompanionClass);
    const EVElementType ClassElem = ClassElemPtr ? *ClassElemPtr : EVElementType::None;

    // +3: class primary element is in the zone's recommended elements.
    // This is the strongest indicator of a good match.
    if (ClassElem != EVElementType::None &&
        ThreatData->RecommendedElements.Contains(ClassElem))
    {
        Result.Score += ValdruunConstants::AdvisoryScoreClassAffinity;
        Result.ReasonText = FText::Format(
            NSLOCTEXT("Advisory", "ClassAffinity", "{0} skills are strong here."),
            FText::FromName(CompanionID));
    }

    // Phase 95D — WovenPath (Easy): aggressive companion AI.
    // GDD: "Easy: aggressive companion AI" — companions whose class element matches
    // the zone's recommended elements receive an extra +1 score on top of the base
    // affinity bonus, making offensive picks rank above neutrals more consistently.
    // This only fires when both conditions are already true: WovenPath + element match.
    if (CachedDifficultySubsystem &&
        CachedDifficultySubsystem->GetCurrentDifficulty() == EVDifficulty::WovenPath &&
        ClassElem != EVElementType::None &&
        ThreatData->RecommendedElements.Contains(ClassElem))
    {
        Result.Score += ValdruunConstants::AdvisoryScoreEasyOffensiveBonus;
    }

    // +2: companion's equipped weapon has an element that matches the zone's recommended elements.
    // Requires finding the companion actor in the world — only fires for spawned (active party)
    // companions. Benched companions that are not spawned simply skip the bonus.
    // Uses TActorIterator once per companion; acceptable cost for zone-transition frequency.
    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<AVCompanion> It(World); It; ++It)
        {
            if (It->CompanionID != CompanionID)
            {
                continue;
            }

            // Found the matching companion actor — check their weapon element.
            UVInventoryComponent* Inv = It->FindComponentByClass<UVInventoryComponent>();
            if (Inv)
            {
                for (int32 SlotIdx = 0; SlotIdx < ValdruunConstants::MaxWeaponSlots; ++SlotIdx)
                {
                    const UVWeaponData* Weapon = Inv->GetEquippedWeapon(SlotIdx);
                    if (Weapon &&
                        Weapon->ElementType != EVElementType::None &&
                        ThreatData->RecommendedElements.Contains(Weapon->ElementType))
                    {
                        Result.Score += ValdruunConstants::AdvisoryScoreWeaponMatch;
                        // Only override ReasonText if class affinity didn't already set it.
                        if (Result.ReasonText.IsEmpty())
                        {
                            Result.ReasonText = FText::Format(
                                NSLOCTEXT("Advisory", "WeaponMatch",
                                    "{0}'s weapon is effective here."),
                                FText::FromName(CompanionID));
                        }
                        break;   // One matching weapon slot is enough for the +2.
                    }
                }
            }
            break;   // Found the actor — stop iterating.
        }
    }

    // +1: companion's racial element matches the zone's recommended elements.
    // Uses CompanionRaceElementMap built in Initialize() from GDD § 12 origin kingdoms.
    // Skips the bonus if the racial element is the same as the class element to avoid
    // double-counting when a companion's class and race share the same affinity.
    const EVElementType* RaceElemPtr = CompanionRaceElementMap.Find(CompanionID);
    const EVElementType RaceElem = RaceElemPtr ? *RaceElemPtr : EVElementType::None;
    if (RaceElem != EVElementType::None &&
        RaceElem != ClassElem &&
        ThreatData->RecommendedElements.Contains(RaceElem))
    {
        Result.Score += ValdruunConstants::AdvisoryScoreRacialPassive;
    }

    // -1: class element is in AvoidElements — less effective against zone enemies.
    if (ClassElem != EVElementType::None &&
        ThreatData->AvoidElements.Contains(ClassElem))
    {
        Result.Score += ValdruunConstants::AdvisoryScoreWeaknessPenalty;
        if (Result.ReasonText.IsEmpty())
        {
            Result.ReasonText = NSLOCTEXT("Advisory", "Weakness",
                "Less effective against these enemies.");
        }
    }

    // -2: companion is benched (recruited but not in active party).
    // Penalizes benched companions to encourage players to swap if needed.
    if (Result.bIsRecruited && !Result.bIsCurrentlyActive)
    {
        Result.Score += ValdruunConstants::AdvisoryScoreBenchPenalty;
    }

    // Unrecruited companions get a neutral reason — they appear as "consider recruiting" hints.
    if (!Result.bIsRecruited)
    {
        Result.ReasonText = NSLOCTEXT("Advisory", "NotRecruited", "Not yet recruited.");
    }

    // Ensure reason text is always set — widget must never display an empty line.
    if (Result.ReasonText.IsEmpty())
    {
        Result.ReasonText = NSLOCTEXT("Advisory", "Neutral",
            "No special advantage or weakness here.");
    }

    return Result;
}

EVPartyMatchState UVTacticalAdvisorSystem::GetPartyMatchState(
    FName ZoneID,
    const TArray<FName>& ActiveParty) const
{
    const UVZoneThreatData* ThreatData = GetZoneThreatData(ZoneID);
    if (!ThreatData)
    {
        // No threat data = safe default (city or unregistered zone).
        return EVPartyMatchState::WellSuited;
    }

    if (!CachedCompanionManager)
    {
        return EVPartyMatchState::WellSuited;
    }

    // NULL ELEMENT RULE: Any party member with a Null-element class bypasses all
    // elemental resistances (GDD § 8 — Seraphveil). Always WellSuited.
    for (const FName& ID : ActiveParty)
    {
        const EVClassType Class = CachedCompanionManager->GetCompanionClass(ID);
        const EVElementType* ElemPtr = ClassElementMap.Find(Class);
        if (ElemPtr && *ElemPtr == EVElementType::Null)
        {
            return EVPartyMatchState::WellSuited;
        }
    }

    // Count active party members who have a recommended element for this zone.
    int32 MatchCount = 0;
    for (const FName& ID : ActiveParty)
    {
        const EVClassType Class = CachedCompanionManager->GetCompanionClass(ID);
        const EVElementType* ElemPtr = ClassElementMap.Find(Class);
        if (ElemPtr && ThreatData->RecommendedElements.Contains(*ElemPtr))
        {
            MatchCount++;
        }
    }

    // Thresholds: 2+ matches = WellSuited; 1 = PartiallySuited; 0 = NotSuited.
    if (MatchCount >= 2) return EVPartyMatchState::WellSuited;
    if (MatchCount == 1) return EVPartyMatchState::PartiallySuited;
    return EVPartyMatchState::NotSuited;
}

FText UVTacticalAdvisorSystem::GetPartyMatchText(
    FName ZoneID,
    const TArray<FName>& ActiveParty) const
{
    const EVPartyMatchState State = GetPartyMatchState(ZoneID, ActiveParty);
    switch (State)
    {
        case EVPartyMatchState::WellSuited:
            return NSLOCTEXT("Advisory", "MatchWell",
                "Party is well-suited for this zone.");

        case EVPartyMatchState::PartiallySuited:
            return NSLOCTEXT("Advisory", "MatchPartial",
                "Party has some advantage — consider reinforcing your element coverage.");

        case EVPartyMatchState::NotSuited:
            return NSLOCTEXT("Advisory", "MatchNot",
                "Party may struggle here. Consider swapping in a better-matched companion.");

        default:
            return FText::GetEmpty();
    }
}

bool UVTacticalAdvisorSystem::HasFullZoneIntel(FName ZoneID, const UVZoneThreatData* ThreatData) const
{
    // Voidtracker Null Scent Lv3: grants full intel on all zones.
    if (CachedQuestManager &&
        CachedQuestManager->GetFlag(FName("VoidtrackerNullScent_Lv3")) != 0)
    {
        return true;
    }

    // Cassin Bond + Seraphveil zone: full intel via Bond ability.
    if (ThreatData && ThreatData->bIsSeraphveilZone && CachedApprovalSystem)
    {
        const EVApprovalTier CassinTier =
            CachedApprovalSystem->GetApprovalTier(VCompanionIDs::Cassin);
        if (CassinTier == EVApprovalTier::Bond)
        {
            return true;
        }
    }

    // Default: full intel requires zone to be fully revealed (map reveal state).
    // Phase 72 simplification: treat all registered zones as "partially revealed."
    // When VMapRevealManager integration is needed, check EVMapRevealState::FullyRevealed here.
    return false;
}


// ─────────────────────────────────────────────────────────────────────
// COMBAT ADVISORY
// ────────────────────────────────────────────��────────────────────────

FVCombatAdvisory UVTacticalAdvisorSystem::GetCombatAdvisory(AVEnemyCharacter* Target) const
{
    FVCombatAdvisory Result;
    // bIsValid stays false until all checks pass.

    if (!Target)
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("[VTacticalAdvisorSystem] GetCombatAdvisory: Target is null."));
        return Result;
    }

    // Access enemy data via the DataAsset reference on AVEnemyCharacter (Phase 64).
    // GetEnemyID() and GetPrimaryWeakness() do not exist on the actor — use the data asset directly.
    const UVEnemyData* EnemyData = Target->EnemyDataAsset;
    if (!EnemyData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VTacticalAdvisorSystem] GetCombatAdvisory: EnemyDataAsset is null on target."));
        return Result;
    }

    const FName EnemyID = EnemyData->EnemyID;

    // Check intel unlock conditions — any one suffices to show the advisory.
    // WovenPath: always unlocked. Bestiary/Hunter/Scan: earned through gameplay.
    const bool bWovenPath = CachedDifficultySubsystem &&
        CachedDifficultySubsystem->GetCurrentDifficulty() == EVDifficulty::WovenPath;

    const bool bBestiaryKnown = CachedBestiaryManager &&
        CachedBestiaryManager->IsEntryUnlocked(EnemyID);

    const bool bHuntersMark = CachedQuestManager &&
        CachedQuestManager->GetFlag(FName("HuntersMark_Active")) != 0;

    const bool bResonanceScan = CachedQuestManager &&
        CachedQuestManager->GetFlag(FName("ResonanceScan_UsedThisCombat")) != 0;

    if (!bWovenPath && !bBestiaryKnown && !bHuntersMark && !bResonanceScan)
    {
        // Player has not earned intel for this enemy — return invalid advisory.
        return Result;
    }

    // Intel unlocked — populate the advisory.
    Result.bIsValid = true;
    Result.WeaknessElement = EnemyData->PrimaryElement;

    // Build a readable weakness text.
    // Blueprint can also display the icon for WeaknessElement instead.
    if (Result.WeaknessElement != EVElementType::None)
    {
        Result.ReasonText = FText::Format(
            NSLOCTEXT("Advisory", "CombatWeak", "Weak to {0}."),
            FText::FromString(
                UEnum::GetValueAsString(Result.WeaknessElement)));
    }
    else
    {
        Result.ReasonText = NSLOCTEXT("Advisory", "CombatNoWeak",
            "No known elemental weakness.");
    }

    // RecommendedSkillID and RecommendedCharacterID are left as NAME_None.
    // Future phase: look up skills that match WeaknessElement from active party skill trees.

    return Result;
}


// ──────────────────────────────────────────────────���──────────────────
// DUNGEON BRIEFING (Guild Post integration)
// ─────────────────────────────────────────────────────────────────────

FVDungeonBriefing UVTacticalAdvisorSystem::GetDungeonBriefing(FName QuestZoneID) const
{
    FVDungeonBriefing Result;
    Result.ZoneID = QuestZoneID;

    const UVZoneThreatData* ThreatData = GetZoneThreatData(QuestZoneID);
    if (!ThreatData)
    {
        // No threat data for this zone — briefing will show "no data available."
        Result.bHasThreatData = false;
        return Result;
    }

    Result.bHasThreatData = true;

    // Determine Cassin's approval tier to set briefing quality.
    // If approval system is unavailable, default to Basic.
    EVApprovalTier CassinTier = EVApprovalTier::Guarded;
    if (CachedApprovalSystem)
    {
        CassinTier = CachedApprovalSystem->GetApprovalTier(VCompanionIDs::Cassin);
    }

    // Map approval tier to briefing quality.
    // Bond tier + Seraphveil zone → Bond quality. Otherwise Open → Full, Guarded → Basic.
    if (CassinTier == EVApprovalTier::Bond && ThreatData->bIsSeraphveilZone)
    {
        Result.Quality = EVBriefingQuality::Bond;
    }
    else if (CassinTier >= EVApprovalTier::Open)
    {
        Result.Quality = EVBriefingQuality::Full;
    }
    else
    {
        Result.Quality = EVBriefingQuality::Basic;
    }

    // Build the element summary — always populated when threat data exists.
    if (ThreatData->DominantEnemyElements.Num() > 0)
    {
        Result.ElementSummary = FText::Format(
            NSLOCTEXT("Advisory", "BriefingElement", "Expect {0} enemies."),
            FText::FromString(
                UEnum::GetValueAsString(ThreatData->DominantEnemyElements[0])));
    }
    else
    {
        Result.ElementSummary = NSLOCTEXT("Advisory", "BriefingNoElement",
            "No elemental data available for this zone.");
    }

    // Full-tier text: weakness breakdown.
    if (Result.Quality >= EVBriefingQuality::Full &&
        ThreatData->DominantEnemyWeaknesses.Num() > 0)
    {
        // Build a comma-separated weakness list.
        FString WeaknessStr;
        for (int32 i = 0; i < ThreatData->DominantEnemyWeaknesses.Num(); ++i)
        {
            if (i > 0) WeaknessStr += TEXT(", ");
            WeaknessStr += UEnum::GetValueAsString(ThreatData->DominantEnemyWeaknesses[i]);
        }
        Result.WeaknessBreakdown = FText::Format(
            NSLOCTEXT("Advisory", "BriefingWeakness", "Bring {0} skills."),
            FText::FromString(WeaknessStr));
    }

    // Bond-tier text: Cassin's positional intel.
    if (Result.Quality == EVBriefingQuality::Bond)
    {
        Result.BondIntelLine = NSLOCTEXT("Advisory", "BriefingBond",
            "Cassin has marked all known enemy positions in this zone.");
    }

    return Result;
}
