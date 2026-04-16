#include "VCampfireSystem.h"
#include "VApprovalSystem.h"
#include "VGameConstants.h"
#include "Quests/VQuestManager.h"
#include "VCompanionManager.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCampfireSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    RegisteredScenes.Empty();
    PlayedScenes.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVCampfireSystem: Initialized. %d / %d campfire scenes registered. "
             "Scene registration will happen via game init Blueprint."),
        RegisteredScenes.Num(),
        ValdruunConstants::TotalCampfireScenes);
}


// =============================================================================
// SCENE REGISTRATION
// =============================================================================

void UVCampfireSystem::RegisterScene(const FVCampfireScene& Scene)
{
    if (Scene.SceneID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCampfireSystem::RegisterScene  -  SceneID is None. Ignoring."));
        return;
    }

    if (Scene.CompanionID_A.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCampfireSystem::RegisterScene  -  Scene '%s' has no primary companion "
                 "(CompanionID_A is None). Ignoring."),
            *Scene.SceneID.ToString());
        return;
    }

    // Guard against accidental duplicate registration.
    for (const FVCampfireScene& Existing : RegisteredScenes)
    {
        if (Existing.SceneID == Scene.SceneID)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCampfireSystem::RegisterScene  -  Scene '%s' is already registered. "
                     "Ignoring duplicate."),
                *Scene.SceneID.ToString());
            return;
        }
    }

    RegisteredScenes.Add(Scene);

    UE_LOG(LogTemp, Verbose,
        TEXT("UVCampfireSystem: Registered scene '%s' (%d / %d total)."),
        *Scene.SceneID.ToString(),
        RegisteredScenes.Num(),
        ValdruunConstants::TotalCampfireScenes);
}

int32 UVCampfireSystem::GetRegisteredSceneCount() const
{
    return RegisteredScenes.Num();
}


// =============================================================================
// INN REST TRIGGER
// =============================================================================

bool UVCampfireSystem::TriggerInnRestFromCurrentParty()
{
    // Gather the live party state from VCompanionManager so Blueprint callers
    // don't have to query it manually before calling TriggerInnRest().
    UVCompanionManager* CompMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVCompanionManager>()
        : nullptr;

    if (!CompMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCampfireSystem::TriggerInnRestFromCurrentParty  -  "
                 "Could not get UVCompanionManager. No campfire scene will trigger."));
        return false;
    }

    return TriggerInnRest(CompMgr->GetAllRecruitedCompanions(), CompMgr->GetActiveParty());
}

bool UVCampfireSystem::TriggerInnRest(const TArray<FName>& RecruitedCompanions,
                                      const TArray<FName>& ActiveParty)
{
    // Walk the registered scene list in priority order (registration order).
    // The first eligible scene wins. Only one scene plays per inn rest.
    for (const FVCampfireScene& Scene : RegisteredScenes)
    {
        if (IsSceneEligible(Scene, RecruitedCompanions, ActiveParty))
        {
            MarkAndBroadcastScene(Scene);
            return true;
        }
    }

    // No eligible scenes  -  either all have played, or no conditions are met yet.
    UE_LOG(LogTemp, Log,
        TEXT("UVCampfireSystem: Inn rest  -  no eligible campfire scene found. "
             "(%d / %d total scenes played.)"),
        PlayedScenes.Num(),
        ValdruunConstants::TotalCampfireScenes);

    return false;
}


// =============================================================================
// SCENE STATE QUERIES
// =============================================================================

bool UVCampfireSystem::HasScenePlayed(FName SceneID) const
{
    return PlayedScenes.Contains(SceneID);
}

int32 UVCampfireSystem::GetPlayedSceneCount() const
{
    return PlayedScenes.Num();
}

int32 UVCampfireSystem::GetPlayedSceneCountForCompanion(FName CompanionID) const
{
    int32 Count = 0;

    for (const FVCampfireScene& Scene : RegisteredScenes)
    {
        // Count scenes where this companion is the primary OR secondary participant.
        const bool bIsParticipant = (Scene.CompanionID_A == CompanionID ||
                                     Scene.CompanionID_B == CompanionID);

        if (bIsParticipant && PlayedScenes.Contains(Scene.SceneID))
        {
            ++Count;
        }
    }

    return Count;
}

TArray<FName> UVCampfireSystem::GetAllPlayedSceneIDs() const
{
    return PlayedScenes.Array();
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVCampfireSystem::RestoreFromSaveData(const TArray<FName>& SavedPlayedScenes)
{
    PlayedScenes.Empty();

    for (const FName& SceneID : SavedPlayedScenes)
    {
        if (!SceneID.IsNone())
        {
            PlayedScenes.Add(SceneID);
        }
    }

    // NOTE: RegisteredScenes is NOT restored from save. It is rebuilt at game start
    // by the initialization Blueprint registering all 28 scenes in order.
    // This is correct  -  scene definitions are static content, not player state.

    UE_LOG(LogTemp, Log,
        TEXT("UVCampfireSystem: Restored %d played scene(s) from save."),
        PlayedScenes.Num());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

bool UVCampfireSystem::IsSceneEligible(const FVCampfireScene& Scene,
                                       const TArray<FName>& RecruitedCompanions,
                                       const TArray<FName>& ActiveParty)
{
    // Condition 1: Scene must not have been played already.
    if (PlayedScenes.Contains(Scene.SceneID))
    {
        return false;
    }

    // Condition 2: The primary companion (CompanionID_A) must be recruited.
    // Even if not in the active party  -  bench companions can still have scenes.
    if (!RecruitedCompanions.Contains(Scene.CompanionID_A))
    {
        return false;
    }

    // Condition 3: For pair scenes, the secondary companion must also be recruited.
    if (!Scene.CompanionID_B.IsNone() &&
        !RecruitedCompanions.Contains(Scene.CompanionID_B))
    {
        return false;
    }

    // Condition 4: Approval tier check.
    // VApprovalSystem is a sibling GameInstanceSubsystem  -  retrieve it via GameInstance.
    // This is safe at this call site because inn rest happens in world context.
    UVApprovalSystem* ApprovalSystem = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVApprovalSystem>()
        : nullptr;

    if (!ApprovalSystem)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCampfireSystem::IsSceneEligible  -  Could not get UVApprovalSystem. "
                 "Skipping scene '%s'."),
            *Scene.SceneID.ToString());
        return false;
    }

    if (!ApprovalSystem->IsAtLeastTier(Scene.CompanionID_A, Scene.MinApprovalTier))
    {
        // Approval not high enough  -  scene isn't unlocked yet.
        return false;
    }

    // Condition 5: Prerequisite quest must be completed (if specified).
    if (!Scene.PrerequisiteQuestID.IsNone())
    {
        UVQuestManager* QuestMgr = GetGameInstance()
            ? GetGameInstance()->GetSubsystem<UVQuestManager>()
            : nullptr;

        if (!QuestMgr || !QuestMgr->IsQuestComplete(Scene.PrerequisiteQuestID))
        {
            // Prerequisite not met  -  too early for this scene.
            return false;
        }
    }

    // Condition 6: Expiry quest must NOT be completed (if specified).
    // Once this quest is done, the scene can never trigger  -  its story moment has passed.
    if (!Scene.ExpiryQuestID.IsNone())
    {
        UVQuestManager* QuestMgr = GetGameInstance()
            ? GetGameInstance()->GetSubsystem<UVQuestManager>()
            : nullptr;

        if (QuestMgr && QuestMgr->IsQuestComplete(Scene.ExpiryQuestID))
        {
            // Expired  -  mark it played so we never check it again.
            // This keeps the eligibility loop fast for late-game saves.
            PlayedScenes.Add(Scene.SceneID);

            UE_LOG(LogTemp, Verbose,
                TEXT("UVCampfireSystem: Scene '%s' expired (quest '%s' complete). "
                     "Permanently skipping."),
                *Scene.SceneID.ToString(),
                *Scene.ExpiryQuestID.ToString());

            return false;
        }
    }

    return true;
}

void UVCampfireSystem::MarkAndBroadcastScene(const FVCampfireScene& Scene)
{
    // Mark as played BEFORE broadcasting so any listeners that call HasScenePlayed()
    // immediately see it as played and don't double-trigger.
    PlayedScenes.Add(Scene.SceneID);

    UE_LOG(LogTemp, Log,
        TEXT("UVCampfireSystem: Triggering campfire scene '%s' (companion: '%s'%s). "
             "%d / %d scenes played."),
        *Scene.SceneID.ToString(),
        *Scene.CompanionID_A.ToString(),
        Scene.CompanionID_B.IsNone()
            ? TEXT("")
            : *FString::Printf(TEXT(" + '%s'"), *Scene.CompanionID_B.ToString()),
        PlayedScenes.Num(),
        ValdruunConstants::TotalCampfireScenes);

    OnCampfireSceneTriggered.Broadcast(Scene.SceneID);
}
