/**
 * VGameEventDispatcher.cpp
 *
 * Central event hub that re-broadcasts subsystem delegates for Blueprint.
 * See VGameEventDispatcher.h for architecture notes.
 *
 * Phase 59 — Blueprint Event Hook Library
 */

#include "VGameEventDispatcher.h"

// Subsystems whose delegates we re-broadcast.
#include "Economy/VCurrencyManager.h"
#include "Quests/VQuestManager.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VApprovalSystem.h"
#include "World/VLeyLineSubsystem.h"
#include "World/VNullAnchorManager.h"
#include "World/VNullAnchorData.h"
#include "World/VZoneManager.h"
#include "Audio/VSevenfoldTracker.h"

#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVGameEventDispatcher::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Ensure all subsystems we bind to are initialized before us.
    // Collection.InitializeDependency<> prevents ordering issues.
    Collection.InitializeDependency<UVCurrencyManager>();
    Collection.InitializeDependency<UVQuestManager>();
    Collection.InitializeDependency<UVCompanionManager>();
    Collection.InitializeDependency<UVApprovalSystem>();
    Collection.InitializeDependency<UVLeyLineSubsystem>();
    Collection.InitializeDependency<UVNullAnchorManager>();
    Collection.InitializeDependency<UVZoneManager>();

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameEventDispatcher::Initialize — GetGameInstance() returned null. "
                 "No delegate bindings established."));
        return;
    }

    // ─── Currency ─────────────────────────────────────────────────────────────
    if (UVCurrencyManager* CM = GI->GetSubsystem<UVCurrencyManager>())
    {
        CM->OnGoldChanged.AddDynamic(this, &UVGameEventDispatcher::HandleGoldChanged);
        CM->OnUnveiledMarksChanged.AddDynamic(this, &UVGameEventDispatcher::HandleUnveiledMarksChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameEventDispatcher::Initialize — VCurrencyManager not found; "
                 "OnGoldChanged and OnUnveiledMarksChanged will not re-broadcast."));
    }

    // ─── Quests ───────────────────────────────────────────────────────────────
    if (UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>())
    {
        QM->OnQuestCompleted.AddDynamic(this, &UVGameEventDispatcher::HandleQuestCompleted);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameEventDispatcher::Initialize — VQuestManager not found; "
                 "OnQuestCompleted will not re-broadcast."));
    }

    // ─── Companions ───────────────────────────────────────────────────────────
    if (UVCompanionManager* Comp = GI->GetSubsystem<UVCompanionManager>())
    {
        Comp->OnCompanionRecruited.AddDynamic(this, &UVGameEventDispatcher::HandleCompanionRecruited);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameEventDispatcher::Initialize — VCompanionManager not found; "
                 "OnCompanionRecruited will not re-broadcast."));
    }

    if (UVApprovalSystem* AS = GI->GetSubsystem<UVApprovalSystem>())
    {
        AS->OnApprovalTierChanged.AddDynamic(this, &UVGameEventDispatcher::HandleApprovalTierChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameEventDispatcher::Initialize — VApprovalSystem not found; "
                 "OnApprovalChanged will not re-broadcast."));
    }

    // ─── World ────────────────────────────────────────────────────────────────
    if (UVLeyLineSubsystem* LS = GI->GetSubsystem<UVLeyLineSubsystem>())
    {
        LS->OnNullriftLevelChanged.AddDynamic(this, &UVGameEventDispatcher::HandleNullriftLevelChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameEventDispatcher::Initialize — VLeyLineSubsystem not found; "
                 "OnNullriftLevelChanged will not re-broadcast."));
    }

    if (UVNullAnchorManager* NAM = GI->GetSubsystem<UVNullAnchorManager>())
    {
        NAM->OnAnchorStateChanged.AddDynamic(this, &UVGameEventDispatcher::HandleAnchorStateChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameEventDispatcher::Initialize — VNullAnchorManager not found; "
                 "OnAnchorDestroyed will not re-broadcast."));
    }

    if (UVZoneManager* ZM = GI->GetSubsystem<UVZoneManager>())
    {
        ZM->OnZoneTransitioned.AddDynamic(this, &UVGameEventDispatcher::HandleZoneTransitioned);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameEventDispatcher::Initialize — VZoneManager not found; "
                 "OnZoneTransitioned will not re-broadcast."));
    }
}

void UVGameEventDispatcher::Deinitialize()
{
    // Remove all dynamic bindings before we're destroyed.
    // Prevents callback attempts into a dead dispatcher.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        if (UVCurrencyManager* CM = GI->GetSubsystem<UVCurrencyManager>())
        {
            CM->OnGoldChanged.RemoveDynamic(this, &UVGameEventDispatcher::HandleGoldChanged);
            CM->OnUnveiledMarksChanged.RemoveDynamic(this, &UVGameEventDispatcher::HandleUnveiledMarksChanged);
        }
        if (UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>())
        {
            QM->OnQuestCompleted.RemoveDynamic(this, &UVGameEventDispatcher::HandleQuestCompleted);
        }
        if (UVCompanionManager* Comp = GI->GetSubsystem<UVCompanionManager>())
        {
            Comp->OnCompanionRecruited.RemoveDynamic(this, &UVGameEventDispatcher::HandleCompanionRecruited);
        }
        if (UVApprovalSystem* AS = GI->GetSubsystem<UVApprovalSystem>())
        {
            AS->OnApprovalTierChanged.RemoveDynamic(this, &UVGameEventDispatcher::HandleApprovalTierChanged);
        }
        if (UVLeyLineSubsystem* LS = GI->GetSubsystem<UVLeyLineSubsystem>())
        {
            LS->OnNullriftLevelChanged.RemoveDynamic(this, &UVGameEventDispatcher::HandleNullriftLevelChanged);
        }
        if (UVNullAnchorManager* NAM = GI->GetSubsystem<UVNullAnchorManager>())
        {
            NAM->OnAnchorStateChanged.RemoveDynamic(this, &UVGameEventDispatcher::HandleAnchorStateChanged);
        }
        if (UVZoneManager* ZM = GI->GetSubsystem<UVZoneManager>())
        {
            ZM->OnZoneTransitioned.RemoveDynamic(this, &UVGameEventDispatcher::HandleZoneTransitioned);
        }
    }

    Super::Deinitialize();
}


// =============================================================================
// BROADCAST METHODS (called by VBlueprintEventLibrary)
// =============================================================================

void UVGameEventDispatcher::BroadcastCombatStarted(FName FirstEnemyName, bool bIsBossEncounter)
{
    // Entering combat clears any active traversal — the party has stopped moving.
    bIsTraversing  = false;
    bIsUnderwater  = false;
    CurrentTraversalType = EVTraversalPathType::Standard;

    OnCombatStarted.Broadcast(FirstEnemyName, bIsBossEncounter);
}

void UVGameEventDispatcher::BroadcastCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned)
{
    OnCombatEnded.Broadcast(bVictory, GoldEarned, XPEarned);
}

void UVGameEventDispatcher::BroadcastTurnBegan(FName CharacterName, bool bIsPlayerControlled)
{
    OnTurnBegan.Broadcast(CharacterName, bIsPlayerControlled);
}

void UVGameEventDispatcher::BroadcastBurstPhaseStarted(FName CharacterName)
{
    OnBurstPhaseStarted.Broadcast(CharacterName);
}

void UVGameEventDispatcher::BroadcastBurstPhaseEnded(FName CharacterName)
{
    OnBurstPhaseEnded.Broadcast(CharacterName);
}

void UVGameEventDispatcher::BroadcastCharacterDied(FName CharacterName, bool bIsPartyMember)
{
    OnCharacterDied.Broadcast(CharacterName, bIsPartyMember);
}

void UVGameEventDispatcher::BroadcastLevelUp(FName CharacterName, int32 NewLevel)
{
    OnLevelUp.Broadcast(CharacterName, NewLevel);
}

void UVGameEventDispatcher::BroadcastSkillUnlocked(FName CharacterName, FName NodeID)
{
    OnSkillUnlocked.Broadcast(CharacterName, NodeID);
}

void UVGameEventDispatcher::BroadcastChapterAnnounced(int32 ChapterIndex)
{
    OnChapterAnnounced.Broadcast(ChapterIndex);
}

void UVGameEventDispatcher::BroadcastItemPickedUp(FName ItemID, int32 Quantity)
{
    OnItemPickedUp.Broadcast(ItemID, Quantity);
}

void UVGameEventDispatcher::BroadcastShadowResolved(FName ChosenCharacterName)
{
    OnShadowResolved.Broadcast(ChosenCharacterName);
}

void UVGameEventDispatcher::BroadcastSevenfoldNote(int32 NoteIndex)
{
    // Every note trigger is logged to the Sevenfold tracker as well.
    // We map the NoteIndex to a motif scene type for the tracker's save-flag system.
    // Most programmatic triggers use EVMotifScene::Standard; specific scenes
    // (Finale, etc.) are set by the caller via TriggerSevenfoldNote in the event library.
    OnSevenfoldNoteTriggered.Broadcast(NoteIndex);
}

void UVGameEventDispatcher::BroadcastDayChanged(int32 NewDayNumber)
{
    OnDayChanged.Broadcast(NewDayNumber);
}

void UVGameEventDispatcher::SetTraversalActive(FName ZoneID, EVTraversalPathType PathType)
{
    bIsTraversing        = true;
    CurrentTraversalType = PathType;
    bIsUnderwater        = (PathType == EVTraversalPathType::Underwater);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameEventDispatcher::SetTraversalActive — ZoneID=%s, PathType=%d"),
        *ZoneID.ToString(), static_cast<int32>(PathType));
}

void UVGameEventDispatcher::ClearTraversal(FName ZoneID)
{
    bIsTraversing        = false;
    bIsUnderwater        = false;
    CurrentTraversalType = EVTraversalPathType::Standard;

    UE_LOG(LogTemp, Log,
        TEXT("UVGameEventDispatcher::ClearTraversal — ZoneID=%s, traversal state cleared."),
        *ZoneID.ToString());
}


void UVGameEventDispatcher::BroadcastTraversalStarted(EVTraversalPathType PathType)
{
    // Delegate to SetTraversalActive with NAME_None — callers don't have a destination
    // ZoneID at start, only the path type.
    SetTraversalActive(NAME_None, PathType);
}

void UVGameEventDispatcher::BroadcastTraversalCompleted()
{
    ClearTraversal(NAME_None);
}


// =============================================================================
// PRIVATE RE-BROADCAST HANDLERS
// =============================================================================

void UVGameEventDispatcher::HandleGoldChanged(int32 NewTotal, int32 Delta)
{
    // Direct pass-through — same parameter types as VCurrencyManager::OnGoldChanged.
    OnGoldChanged.Broadcast(NewTotal, Delta);
}

void UVGameEventDispatcher::HandleUnveiledMarksChanged(int32 NewTotal, int32 Delta)
{
    OnUnveiledMarksChanged.Broadcast(NewTotal, Delta);
}

void UVGameEventDispatcher::HandleQuestCompleted(FName QuestID)
{
    OnQuestCompleted.Broadcast(QuestID);
}

void UVGameEventDispatcher::HandleCompanionRecruited(FName CompanionID)
{
    OnCompanionRecruited.Broadcast(CompanionID);
}

void UVGameEventDispatcher::HandleApprovalTierChanged(FName CompanionID,
                                                       EVApprovalTier OldTier,
                                                       EVApprovalTier NewTier)
{
    OnApprovalChanged.Broadcast(CompanionID, OldTier, NewTier);
}

void UVGameEventDispatcher::HandleNullriftLevelChanged(FName ZoneID, float NewLevel, EVNullriftStage NewStage)
{
    // VLeyLineSubsystem::OnNullriftLevelChanged fires with (ZoneID, NewLevel, NewStage).
    // The dispatcher's delegate only carries ZoneID + NewLevel — stage is discarded here
    // because Blueprint that needs the stage should bind to VLeyLineSubsystem directly.
    OnNullriftLevelChanged.Broadcast(ZoneID, NewLevel);
}

void UVGameEventDispatcher::HandleAnchorStateChanged(FName AnchorID, EVAnchorState NewState)
{
    // Only broadcast OnAnchorDestroyed — other state changes are not wired through the
    // dispatcher (Blueprint that needs PartiallyWeakened etc. should bind to VNullAnchorManager
    // directly). This keeps Blueprint bindings focused on the most common case.
    if (NewState == EVAnchorState::Destroyed)
    {
        OnAnchorDestroyed.Broadcast(AnchorID);
    }
}

void UVGameEventDispatcher::HandleZoneTransitioned(FName PreviousZoneID, FName NewZoneID, UVZoneData* /*NewZoneData*/)
{
    // Zone transitions always clear traversal state — the party is entering a new zone.
    bIsTraversing        = false;
    bIsUnderwater        = false;
    CurrentTraversalType = EVTraversalPathType::Standard;

    // Re-broadcast as the slimmer 2-param dispatcher event that all other systems bind to.
    OnZoneTransitioned.Broadcast(NewZoneID, PreviousZoneID);
}

// =============================================================================
// PHASE 78 — COMPANION RELATIONSHIP BROADCAST METHODS
// =============================================================================

void UVGameEventDispatcher::BroadcastRelationshipTierChanged(FName SubjectCompanionID,
                                                              FName ObjectCompanionID,
                                                              EVRelationshipTier NewTier)
{
    // Called by VCompanionRelationshipManager::ApplyDelta() whenever a relationship
    // value crosses a tier boundary. Blueprint binds OnRelationshipTierChanged to
    // drive portrait effects, campfire unlocks, and tier milestone notifications.
    OnRelationshipTierChanged.Broadcast(SubjectCompanionID, ObjectCompanionID, NewTier);
}

void UVGameEventDispatcher::BroadcastPartyReactionFired(const FVBanterLine& ReactionLine)
{
    // Called by VPartyReactionSystem::FireReactionLine() after a party reaction line
    // passes all eligibility and cooldown gates. Blueprint routes this to VBanterWidget
    // using the same display pipeline as normal banter — the FVBanterLine struct
    // carries all necessary display data (SpeakerID, text, voice line ID).
    OnPartyReactionFired.Broadcast(ReactionLine);
}

void UVGameEventDispatcher::BroadcastObservationFired(const FVBanterLine& ObservationLine)
{
    // Called by VCompanionObservationSystem::FireObservationLine() when a world
    // observation clears all gates and is selected for playback. Reuses FVBanterLine
    // and the VBanterWidget pipeline — Blueprint can apply distinct visual treatment
    // (e.g. different portrait frame colour) by binding to this delegate instead of
    // the standard OnBanterLineReady delegate.
    OnObservationFired.Broadcast(ObservationLine);
}
