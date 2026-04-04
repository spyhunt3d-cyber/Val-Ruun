#include "VExperienceManager.h"
#include "VLevelUpWidget.h"
#include "VGameConstants.h"
#include "Characters/VBaseCharacter.h"
#include "Companions/VCompanionManager.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVExperienceManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Reset all runtime state. VSaveManager restores progression on load.
    bDisplayingLevelUp = false;
    PendingLevelUps.Empty();
    CharacterRegistry.Empty();
    CharacterDisplayNames.Empty();

    // Bind to VCompanionManager::OnCompanionXPGranted so that whenever
    // VCompanionManager::GrantXPToAll() fires, companion actors in this registry
    // automatically receive their AddXP() call.
    // This covers the full XP distribution chain:
    //   GrantXP() → GrantXPToAll() → OnCompanionXPGranted → HandleCompanionXPGranted → AddXP()
    UVCompanionManager* CompMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVCompanionManager>()
        : nullptr;

    if (CompMgr)
    {
        CompMgr->OnCompanionXPGranted.AddDynamic(
            this, &UVExperienceManager::HandleCompanionXPGranted);

        UE_LOG(LogTemp, Log,
            TEXT("UVExperienceManager: Bound to VCompanionManager::OnCompanionXPGranted."));
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVExperienceManager::Initialize  -  VCompanionManager not found. "
                 "Companion XP will not trigger AddXP() on companion actors."));
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVExperienceManager: Initialized. Awaiting character registrations."));
}

void UVExperienceManager::Deinitialize()
{
    // Unbind the companion XP delegate before the subsystem shuts down.
    UVCompanionManager* CompMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVCompanionManager>()
        : nullptr;

    if (CompMgr)
    {
        CompMgr->OnCompanionXPGranted.RemoveDynamic(
            this, &UVExperienceManager::HandleCompanionXPGranted);
    }

    // If a level-up widget is still on screen, remove it cleanly.
    if (ActiveLevelUpWidget && ActiveLevelUpWidget->IsInViewport())
    {
        ActiveLevelUpWidget->RemoveFromParent();
    }
    ActiveLevelUpWidget = nullptr;

    PendingLevelUps.Empty();
    CharacterRegistry.Empty();
    CharacterDisplayNames.Empty();

    Super::Deinitialize();
}


// =============================================================================
// CHARACTER REGISTRATION
// =============================================================================

void UVExperienceManager::RegisterCharacter(FName CharacterID,
                                             AVBaseCharacter* Character,
                                             FText DisplayName)
{
    if (CharacterID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVExperienceManager::RegisterCharacter  -  CharacterID is None. Ignoring."));
        return;
    }

    if (!Character)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVExperienceManager::RegisterCharacter  -  null character pointer for '%s'. Ignoring."),
            *CharacterID.ToString());
        return;
    }

    CharacterRegistry.Add(CharacterID, Character);
    CharacterDisplayNames.Add(CharacterID, DisplayName);

    UE_LOG(LogTemp, Log,
        TEXT("UVExperienceManager: Registered '%s' (%s)."),
        *CharacterID.ToString(), *DisplayName.ToString());
}

void UVExperienceManager::UnregisterCharacter(FName CharacterID)
{
    if (CharacterRegistry.Remove(CharacterID) > 0)
    {
        CharacterDisplayNames.Remove(CharacterID);

        UE_LOG(LogTemp, Log,
            TEXT("UVExperienceManager: Unregistered '%s'."),
            *CharacterID.ToString());
    }
}


// =============================================================================
// XP DISTRIBUTION
// =============================================================================

void UVExperienceManager::GrantXP(float BaseXP, EVXPSourceType SourceType)
{
    if (BaseXP <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVExperienceManager::GrantXP  -  BaseXP must be > 0. Got %.1f. Ignoring."),
            BaseXP);
        return;
    }

    const TCHAR* SourceName = (SourceType == EVXPSourceType::Combat)      ? TEXT("Combat")
                            : (SourceType == EVXPSourceType::Quest)       ? TEXT("Quest")
                            : TEXT("Exploration");

    UE_LOG(LogTemp, Log,
        TEXT("UVExperienceManager: Granting %.1f base XP (source: %s)."),
        BaseXP, SourceName);

    // ── Step 1: Give the protagonist their XP ─────────────────────────────
    // The protagonist is always active and always receives 100% base XP.
    // We call GiveXPToCharacter so level-ups are detected and queued for display.
    static const FName ProtagonistID(TEXT("Protagonist"));

    if (TWeakObjectPtr<AVBaseCharacter>* ProtagRef = CharacterRegistry.Find(ProtagonistID))
    {
        if (ProtagRef->IsValid())
        {
            GiveXPToCharacter(ProtagonistID, ProtagRef->Get(), BaseXP, /*bIsProtagonist=*/true);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVExperienceManager::GrantXP  -  Protagonist actor reference is stale. "
                     "XP of %.1f not applied. Call RegisterCharacter() from AVProtagonist::BeginPlay()."),
                BaseXP);
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVExperienceManager::GrantXP  -  Protagonist is not registered. "
                 "XP of %.1f not applied. AVProtagonist::BeginPlay() must call RegisterCharacter()."),
            BaseXP);
    }

    // ── Step 2: Distribute XP to all companions via VCompanionManager ─────
    // VCompanionManager::GrantXPToAll handles the active / bench split:
    //   Active  → BaseXP (100%)
    //   Benched → BaseXP × BenchXPMultiplier (100% — same as active, no penalty for swapping)
    // The broadcast of OnCompanionXPGranted then triggers HandleCompanionXPGranted()
    // which calls GiveXPToCharacter() on each registered companion actor.
    UVCompanionManager* CompMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVCompanionManager>()
        : nullptr;

    if (CompMgr)
    {
        CompMgr->GrantXPToAll(BaseXP);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVExperienceManager::GrantXP  -  VCompanionManager not found. "
                 "Companion XP not distributed."));
    }
}


// =============================================================================
// LEVEL-UP DISPLAY
// =============================================================================

void UVExperienceManager::NotifyLevelUpDismissed()
{
    // Remove the current widget from the player's viewport.
    if (ActiveLevelUpWidget && ActiveLevelUpWidget->IsInViewport())
    {
        ActiveLevelUpWidget->RemoveFromParent();
    }
    ActiveLevelUpWidget = nullptr;
    bDisplayingLevelUp  = false;

    UE_LOG(LogTemp, Log,
        TEXT("UVExperienceManager: Level-up widget dismissed. %d result(s) still queued."),
        PendingLevelUps.Num());

    // Show the next queued result immediately, if any.
    ProcessNextPendingLevelUp();
}

bool UVExperienceManager::IsDisplayingLevelUp() const
{
    return bDisplayingLevelUp;
}

UVLevelUpData* UVExperienceManager::GetLevelUpDataForClass(EVClassType ClassType) const
{
    // Linear search  -  at most 11 entries, so cost is negligible.
    for (const TObjectPtr<UVLevelUpData>& Asset : LevelUpDataAssets)
    {
        if (Asset && Asset->ClassType == ClassType)
        {
            return Asset.Get();
        }
    }
    return nullptr;
}


// =============================================================================
// INTERNAL  -  COMPANION XP DELEGATE HANDLER
// =============================================================================

void UVExperienceManager::HandleCompanionXPGranted(FName CompanionID, float XPAmount)
{
    // VCompanionManager has already applied the bench multiplier before broadcasting.
    // We just need to forward this to the companion actor and detect level-ups.
    TWeakObjectPtr<AVBaseCharacter>* CharRef = CharacterRegistry.Find(CompanionID);

    if (!CharRef || !CharRef->IsValid())
    {
        // Companion hasn't registered yet  -  log at Verbose to avoid noise during
        // early development when companion actors may not exist in the level.
        UE_LOG(LogTemp, Verbose,
            TEXT("UVExperienceManager::HandleCompanionXPGranted  -  '%s' not registered. "
                 "XP of %.1f not applied. Call RegisterCharacter() from AVCompanion::BeginPlay()."),
            *CompanionID.ToString(), XPAmount);
        return;
    }

    GiveXPToCharacter(CompanionID, CharRef->Get(), XPAmount, /*bIsProtagonist=*/false);
}


// =============================================================================
// INTERNAL  -  XP APPLICATION AND LEVEL-UP DETECTION
// =============================================================================

void UVExperienceManager::GiveXPToCharacter(FName CharacterID, AVBaseCharacter* Character,
                                              float Amount, bool bIsProtagonist)
{
    if (!Character)
    {
        return;
    }

    // Snapshot stats BEFORE AddXP so we can compute the delta if a level-up occurs.
    // BaseStats is a public UPROPERTY on AVBaseCharacter  -  reading it here is safe.
    const int32            OldLevel = Character->BaseStats.Level;
    const FVCharacterStats OldStats = Character->BaseStats;

    // Apply the XP. VBaseCharacter::AddXP loops internally to handle multi-level gains,
    // calling LevelUp() once per level crossed. Each LevelUp() call:
    //   1. Increments BaseStats.Level
    //   2. Calls ApplyStatGrowth() (VProtagonist/VCompanion override applies grade tables)
    //   3. Awards SkillPoints (2 base + 1 bonus every 5 levels)
    //   4. Calls ApplyLandmarkBonus() for milestone levels
    //   5. Fires OnLeveledUp() BlueprintImplementableEvent
    Character->AddXP(Amount);

    // Check whether a level-up occurred.
    const int32 NewLevel = Character->BaseStats.Level;
    if (NewLevel > OldLevel)
    {
        // Build and queue the level-up result for widget display.
        BuildAndEnqueueResult(CharacterID, OldLevel, OldStats, Character, bIsProtagonist);
    }
}


// =============================================================================
// INTERNAL  -  BUILDING THE LEVEL-UP RESULT
// =============================================================================

void UVExperienceManager::BuildAndEnqueueResult(FName CharacterID,
                                                  int32 OldLevel,
                                                  const FVCharacterStats& OldStats,
                                                  AVBaseCharacter* Character,
                                                  bool bIsProtagonist)
{
    const int32            NewLevel = Character->BaseStats.Level;
    const FVCharacterStats NewStats = Character->BaseStats;

    FVLevelUpResult Result;
    Result.CharacterID    = CharacterID;
    Result.bIsProtagonist = bIsProtagonist;
    Result.OldLevel       = OldLevel;
    Result.NewLevel       = NewLevel;

    // Look up the display name stored at RegisterCharacter() time.
    if (const FText* NamePtr = CharacterDisplayNames.Find(CharacterID))
    {
        Result.CharacterDisplayName = *NamePtr;
    }

    // Compute stat deltas  -  how much each stat increased across all levels gained.
    // These are the raw numbers the widget displays as "+X" per stat row.
    // Only the stat fields are meaningful; XP and SP fields in StatDelta are left at 0.
    Result.StatDelta.MaxHP = NewStats.MaxHP - OldStats.MaxHP;
    Result.StatDelta.MaxMP = NewStats.MaxMP - OldStats.MaxMP;
    Result.StatDelta.ATK   = NewStats.ATK   - OldStats.ATK;
    Result.StatDelta.DEF   = NewStats.DEF   - OldStats.DEF;
    Result.StatDelta.SPD   = NewStats.SPD   - OldStats.SPD;
    Result.StatDelta.MAG   = NewStats.MAG   - OldStats.MAG;
    Result.StatDelta.RES   = NewStats.RES   - OldStats.RES;

    // Compute SP awarded across all levels gained.
    // (2 base + 1 bonus every 5 levels, summed for each level crossed.)
    Result.SkillPointsAwarded = ComputeTotalSPGained(OldLevel, NewLevel);

    // Check whether a landmark level was crossed and get its display text.
    Result.LandmarkBonusText = GetLandmarkTextForRange(OldLevel, NewLevel);

    UE_LOG(LogTemp, Log,
        TEXT("UVExperienceManager: '%s' leveled up %d → %d. "
             "+%d HP, +%d ATK, +%d DEF, +%d SPD, +%d MAG, +%d RES. "
             "SP awarded: %d. Landmark: %s"),
        *CharacterID.ToString(), OldLevel, NewLevel,
        FMath::RoundToInt(Result.StatDelta.MaxHP),
        FMath::RoundToInt(Result.StatDelta.ATK),
        FMath::RoundToInt(Result.StatDelta.DEF),
        FMath::RoundToInt(Result.StatDelta.SPD),
        FMath::RoundToInt(Result.StatDelta.MAG),
        FMath::RoundToInt(Result.StatDelta.RES),
        Result.SkillPointsAwarded,
        Result.LandmarkBonusText.IsEmpty() ? TEXT("(none)") : *Result.LandmarkBonusText.ToString());

    // Broadcast so HUD toasts and other listeners can react immediately.
    OnLevelUpQueued.Broadcast(Result);

    // Push to the back of the display queue.
    PendingLevelUps.Add(Result);

    // If no widget is currently showing, start showing immediately.
    if (!bDisplayingLevelUp)
    {
        ProcessNextPendingLevelUp();
    }
}


// =============================================================================
// INTERNAL  -  WIDGET DISPLAY
// =============================================================================

void UVExperienceManager::ProcessNextPendingLevelUp()
{
    if (PendingLevelUps.IsEmpty())
    {
        bDisplayingLevelUp = false;
        return;
    }

    if (!LevelUpWidgetClass)
    {
        // No widget class assigned  -  level-ups are tracked but never displayed.
        // This is expected during early development before the widget is created.
        UE_LOG(LogTemp, Warning,
            TEXT("UVExperienceManager::ProcessNextPendingLevelUp  -  LevelUpWidgetClass is not set. "
                 "Level-ups are tracked but will NOT be shown. "
                 "Assign LevelUpWidgetClass in a Blueprint subclass of UVExperienceManager."));
        return;
    }

    // Retrieve the player controller to create and add the widget to the viewport.
    APlayerController* PC = (GetGameInstance() && GetGameInstance()->GetWorld())
        ? GetGameInstance()->GetWorld()->GetFirstPlayerController()
        : nullptr;

    if (!PC)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVExperienceManager::ProcessNextPendingLevelUp  -  No PlayerController found. "
                 "Level-up result discarded. This may happen during map transitions."));
        PendingLevelUps.RemoveAt(0);
        return;
    }

    // Pop the next result off the front of the queue.
    const FVLevelUpResult NextResult = PendingLevelUps[0];
    PendingLevelUps.RemoveAt(0);

    // Create the widget and add it to the viewport at a high Z-order so it sits
    // above the combat HUD (Z=0) and other overlays.
    UVLevelUpWidget* Widget = CreateWidget<UVLevelUpWidget>(PC, LevelUpWidgetClass);
    if (!Widget)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVExperienceManager::ProcessNextPendingLevelUp  -  CreateWidget returned null. "
                 "Level-up result for '%s' discarded."),
            *NextResult.CharacterID.ToString());
        return;
    }

    Widget->AddToViewport(/*ZOrder=*/10);
    Widget->InitializeForResult(NextResult);

    ActiveLevelUpWidget = Widget;
    bDisplayingLevelUp  = true;

    UE_LOG(LogTemp, Log,
        TEXT("UVExperienceManager: Displaying level-up widget for '%s' (Lv%d → Lv%d). "
             "%d result(s) still in queue."),
        *NextResult.CharacterID.ToString(),
        NextResult.OldLevel, NextResult.NewLevel,
        PendingLevelUps.Num());
}


// =============================================================================
// CHARACTER REGISTRY  -  QUERY
// =============================================================================

AVBaseCharacter* UVExperienceManager::GetRegisteredCharacter(FName CharacterID) const
{
    // Look up the weak pointer entry in the registry.
    const TWeakObjectPtr<AVBaseCharacter>* WeakPtr = CharacterRegistry.Find(CharacterID);
    if (!WeakPtr)
    {
        // Character is not registered  -  either never called RegisterCharacter() or
        // already called UnregisterCharacter(). This is normal for benched companions.
        return nullptr;
    }

    // Resolve the weak pointer. Returns nullptr if the actor has been garbage collected.
    return WeakPtr->Get();
}


// =============================================================================
// STATIC HELPERS
// =============================================================================

int32 UVExperienceManager::ComputeTotalSPGained(int32 OldLevel, int32 NewLevel)
{
    // Sum the SP award for each level crossed from OldLevel+1 to NewLevel.
    // Formula: 2 base SP per level, +1 bonus SP at every level divisible by 5.
    // This mirrors the formula in AVBaseCharacter::LevelUp() exactly.
    int32 Total = 0;
    for (int32 Level = OldLevel + 1; Level <= NewLevel; ++Level)
    {
        Total += ValdruunConstants::SkillPointsPerLevel;                       // +2

        if (Level % ValdruunConstants::SkillPointBonusInterval == 0)
        {
            Total += 1;   // +1 bonus at Lv5, 10, 15, 20, 25, 30
        }
    }
    return Total;
}

FText UVExperienceManager::GetLandmarkTextForRange(int32 OldLevel, int32 NewLevel)
{
    // Check landmark levels from HIGHEST to LOWEST so the most impactful bonus
    // is shown when multiple milestones are crossed in a single XP grant.
    // (Rare in practice, but theoretically possible with a very large early-game reward.)
    static const int32 LandmarkLevels[] = { 30, 25, 20, 15, 10, 5 };

    for (const int32 Landmark : LandmarkLevels)
    {
        // A landmark was crossed if the character was below it and is now at or above it.
        if (OldLevel < Landmark && NewLevel >= Landmark)
        {
            return UVLevelUpData::GetLandmarkBonusText(Landmark);
        }
    }

    return FText::GetEmpty();
}
