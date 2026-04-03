#include "VEnemyCharacter.h"

// Full headers required for the systems we call in this file.
#include "VEnemyData.h"
#include "Combat/VBreakSystem.h"
#include "World/VDifficultySubsystem.h"
#include "Companions/VCompanionManager.h"

// VExperienceManager is the single XP entry point (Phase 16).
// Die() routes XP through it so the protagonist and companions all receive XP
// and level-up detection fires correctly.
#include "Progression/VExperienceManager.h"

// VBestiaryManager is the single point of contact for bestiary unlock and defeat tracking (Phase 22).
// Notified from BeginPlay() (first encounter) and Die() (defeat count).
#include "Codex/VBestiaryManager.h"

// UE5 helper to reach the game instance from any actor.
#include "Kismet/GameplayStatics.h"


AVEnemyCharacter::AVEnemyCharacter()
{
    // Enemies don't use the UE5 tick  -  all per-frame logic is turn-based.
    // Disabling tick saves CPU cycles across potentially many simultaneous enemies.
    PrimaryActorTick.bCanEverTick = false;
}

void AVEnemyCharacter::BeginPlay()
{
    // Always call Super::BeginPlay() first so UE5's ACharacter initialization
    // runs before we try to access the world and subsystems.
    Super::BeginPlay();

    // Initialize from the data asset if one was assigned.
    // Log a clear error if the designer forgot to assign it in the editor.
    if (EnemyDataAsset)
    {
        InitializeFromData(EnemyDataAsset);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVEnemyCharacter::BeginPlay  -  '%s' has no EnemyDataAsset assigned. "
                 "This enemy will have no stats, shields, or rewards. "
                 "Fix: assign a DA_Enemy_ asset to the EnemyDataAsset property in the editor."),
            *GetNameSafe(this));
    }
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void AVEnemyCharacter::InitializeFromData(UVEnemyData* Data)
{
    // Null guard  -  caller already logs an error if Data is null in BeginPlay.
    // This guard also protects manual calls from the battle manager.
    if (!Data)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVEnemyCharacter::InitializeFromData  -  '%s' called with a null Data asset. "
                 "Skipping initialization."),
            *GetNameSafe(this));
        return;
    }

    // ── Step 1: Copy display name ─────────────────────────────────────────
    // DisplayName is shown in the HUD turn queue and in the bestiary.
    DisplayName = Data->DisplayName;

    // ── Step 2: Copy base stats ───────────────────────────────────────────
    // BaseStats.MaxHP and BaseStats.ATK will be overwritten by scaling below.
    // We copy the rest (DEF, SPD, MAG, RES) as-is  -  they are not difficulty-scaled.
    BaseStats.MaxHP = Data->BaseHP;
    BaseStats.ATK   = Data->BaseATK;
    BaseStats.DEF   = Data->BaseDEF;
    BaseStats.SPD   = Data->BaseSPD;
    BaseStats.MAG   = Data->BaseMAG;
    BaseStats.RES   = Data->BaseRES;

    // ── Step 3: Read live difficulty and chapter ──────────────────────────
    // NEVER cache these  -  difficulty can change at runtime (GDD § 4.1).
    UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
    UVDifficultySubsystem* DiffSys = GI ? GI->GetSubsystem<UVDifficultySubsystem>() : nullptr;

    float HPMultiplier      = 1.0f;
    float ATKMultiplier     = 1.0f;
    float ChapterMultiplier = 1.0f;
    EVDifficulty Difficulty = EVDifficulty::Unveiled; // Default to Normal if subsystem missing.

    if (DiffSys)
    {
        Difficulty = DiffSys->GetCurrentDifficulty();

        // Difficulty multipliers for enemy HP and ATK (GDD § 4.1).
        HPMultiplier  = DiffSys->GetEnemyHPMultiplier();
        ATKMultiplier = DiffSys->GetEnemyATKMultiplier();

        // Chapter scaling stacks on top of difficulty (GDD § 3  -  Chapter Scaling).
        // GetCurrentChapter() on VDifficultySubsystem is 1-based (1 = Prologue chapter 1).
        ChapterMultiplier = DiffSys->GetChapterScalingMultiplier(DiffSys->GetCurrentChapter());
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVEnemyCharacter::InitializeFromData  -  '%s': VDifficultySubsystem not found. "
                 "Using unscaled base stats. "
                 "Fix: set Game Instance Class to UVValdruunGameInstance in Project Settings."),
            *GetNameSafe(this));
    }

    // ── Step 4 & 5: Apply HP and ATK scaling ─────────────────────────────
    // Formula: FinalStat = BaseStat * DifficultyMultiplier * ChapterMultiplier
    BaseStats.MaxHP = Data->BaseHP  * HPMultiplier  * ChapterMultiplier;
    BaseStats.ATK   = Data->BaseATK * ATKMultiplier * ChapterMultiplier;

    // Clamp to at least 1  -  a zero-HP enemy would cause division-by-zero in GetHPPercent.
    BaseStats.MaxHP = FMath::Max(1.0f, BaseStats.MaxHP);
    BaseStats.ATK   = FMath::Max(1.0f, BaseStats.ATK);

    // ── Step 6: Start at full HP ──────────────────────────────────────────
    BaseStats.CurrentHP = BaseStats.MaxHP;

    // ── Step 7: Initialize Null Shields ──────────────────────────────────
    // BreakSystem is created in AVBaseCharacter's constructor and is never null.
    // InitializeShields applies the difficulty modifier (+/-1 layer).
    if (BreakSystem && Data->BaseShieldElements.Num() > 0)
    {
        BreakSystem->InitializeShields(Data->BaseShieldElements, Difficulty);
    }
    // If BaseShieldElements is empty (F/E-tier), shields stay empty  -  correct behavior.

    // ── Step 8: Notify Blueprint ──────────────────────────────────────────
    // Blueprint can use this to play entrance animations, spawn VFX, etc.
    OnEnemyInitialized(Data);

    // ── Step 9: Notify bestiary manager ───────────────────────────────────
    // Must come AFTER step 8 so the data asset is guaranteed valid.
    // The manager de-duplicates  -  only the first spawn of each EnemyID
    // triggers the unlock event.
    NotifyBestiaryEncountered();
}


// =============================================================================
// COMBAT OVERRIDES
// =============================================================================

void AVEnemyCharacter::Die()
{
    // Only grant rewards if we actually have a data asset.
    // (Enemies without data assets already logged an error in BeginPlay.)
    if (EnemyDataAsset)
    {
        // ── Grant XP ─────────────────────────────────────────────────────
        // VExperienceManager is the single XP entry point (Phase 16).
        // It distributes XP to both the protagonist (directly) and all companions
        // (via VCompanionManager::GrantXPToAll), handles the active/bench split,
        // detects level-ups, and queues VLevelUpWidget display.
        UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
        UVExperienceManager* ExpMgr = GI ? GI->GetSubsystem<UVExperienceManager>() : nullptr;

        if (ExpMgr)
        {
            ExpMgr->GrantXP(static_cast<float>(EnemyDataAsset->XPReward),
                            EVXPSourceType::Combat);
        }
        else
        {
            // Log the XP value so it doesn't silently vanish during development.
            UE_LOG(LogTemp, Warning,
                TEXT("AVEnemyCharacter::Die  -  '%s': VExperienceManager not found. "
                     "XP reward of %d was NOT granted. "
                     "This is expected during early development before Phase 16 subsystems are live."),
                *GetNameSafe(this),
                EnemyDataAsset->XPReward);
        }

        // ── Grant Gold ────────────────────────────────────────────────────
        // Gold is added to the protagonist's inventory via VInventoryComponent (Phase 6).
        // The inventory component doesn't have a direct "AddGold" function  -  gold is
        // tracked as an item stack. Log the amount for now until the battle reward
        // screen (Phase 12B) wires the gold display properly.
        //
        // TODO (Phase 12B  -  Battle Manager): route gold through VInventoryComponent
        //   by adding it as a stack of GoldCoin item (DA_Item_GoldCoin).
        UE_LOG(LogTemp, Log,
            TEXT("AVEnemyCharacter::Die  -  '%s' dropped %d gold (Vethri). "
                 "Gold reward pending VInventoryComponent integration in Phase 12B."),
            *GetNameSafe(this),
            EnemyDataAsset->GoldReward);

        // ── Notify bestiary defeat counter ────────────────────────────────
        // Must be called BEFORE Super::Die() so the EnemyDataAsset is still valid.
        // Die() in AVBaseCharacter may clear references or fire events that
        // remove the character from play.
        NotifyBestiaryDefeated();
    }

    // Call Super::Die() to set bIsDead, zero HP, fire OnDied Blueprint event,
    // and remove this character from the CombatComponent TurnQueue.
    Super::Die();
}


// =============================================================================
// QUERIES
// =============================================================================

UVEnemyData* AVEnemyCharacter::GetEnemyData() const
{
    return EnemyDataAsset;
}

float AVEnemyCharacter::GetHPPercent() const
{
    // Guard against division by zero if MaxHP was not set (misconfigured data asset).
    if (BaseStats.MaxHP <= 0.0f)
    {
        return 0.0f;
    }

    // Clamp to [0, 1] to prevent out-of-range percentages if CurrentHP was
    // modified outside of the normal TakeDamage/Heal flow.
    return FMath::Clamp(BaseStats.CurrentHP / BaseStats.MaxHP, 0.0f, 1.0f);
}


// =============================================================================
// BESTIARY INTEGRATION (Phase 22)
// =============================================================================

void AVEnemyCharacter::NotifyBestiaryEncountered()
{
    // Guard: we need a valid EnemyID to report. If the data asset is missing,
    // BeginPlay has already logged the error  -  don't double-log here.
    if (!EnemyDataAsset || EnemyDataAsset->EnemyID.IsNone())
    {
        return;
    }

    // Look up the bestiary manager via the game instance.
    UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
    UVBestiaryManager* Bestiary = GI ? GI->GetSubsystem<UVBestiaryManager>() : nullptr;

    if (Bestiary)
    {
        // The manager de-duplicates  -  safe to call every spawn.
        Bestiary->NotifyEnemyEncountered(EnemyDataAsset->EnemyID);
    }
    else
    {
        // Non-fatal: bestiary manager is optional. Log at Verbose so it doesn't
        // spam the output log during early development before Phase 22 is integrated.
        UE_LOG(LogTemp, Verbose,
            TEXT("AVEnemyCharacter::NotifyBestiaryEncountered  -  '%s': VBestiaryManager "
                 "not found. Bestiary will not record this encounter. "
                 "Expected during development before BP_VBestiaryManager is configured."),
            *GetNameSafe(this));
    }
}

void AVEnemyCharacter::NotifyBestiaryDefeated()
{
    // Guard: same as NotifyBestiaryEncountered  -  need a valid EnemyID.
    if (!EnemyDataAsset || EnemyDataAsset->EnemyID.IsNone())
    {
        return;
    }

    UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
    UVBestiaryManager* Bestiary = GI ? GI->GetSubsystem<UVBestiaryManager>() : nullptr;

    if (Bestiary)
    {
        Bestiary->NotifyEnemyDefeated(EnemyDataAsset->EnemyID);
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AVEnemyCharacter::NotifyBestiaryDefeated  -  '%s': VBestiaryManager "
                 "not found. Defeat count not recorded."),
            *GetNameSafe(this));
    }
}
