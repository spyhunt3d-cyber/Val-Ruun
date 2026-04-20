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

// Phase 99: VCurrencyManager — the single authoritative gold entry point.
#include "Economy/VCurrencyManager.h"

// Phase 100: HP bar widget — floating UMG widget above the enemy sprite in combat.
#include "UI/VEnemyHPBarWidget.h"
#include "Components/WidgetComponent.h"
#include "Combat/VBreakSystem.h"


AVEnemyCharacter::AVEnemyCharacter()
{
    // Enemies don't use the UE5 tick  -  all per-frame logic is turn-based.
    // Disabling tick saves CPU cycles across potentially many simultaneous enemies.
    PrimaryActorTick.bCanEverTick = false;

    // ── Phase 100: HP bar widget component ───────────────────────────────
    // UWidgetComponent in Screen space projects a fixed-pixel-size UMG widget
    // above the enemy sprite automatically. The widget class is set at runtime
    // from HPBarWidgetClass (EditAnywhere UPROPERTY) so each enemy Blueprint
    // can assign WBP_EnemyHPBar independently. Boss enemies leave HPBarWidgetClass
    // null — their HP is shown by VBossHPBarWidget on the VHUD instead.
    HPBarWidgetComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("HPBarWidget"));
    HPBarWidgetComponent->SetupAttachment(RootComponent);
    HPBarWidgetComponent->SetWidgetSpace(EWidgetSpace::Screen);
    HPBarWidgetComponent->SetRelativeLocation(FVector(0.f, 0.f, ValdruunConstants::EnemyHPBarWorldOffsetZ));
    HPBarWidgetComponent->SetDrawSize(FVector2D(ValdruunConstants::EnemyHPBarDrawWidth,
                                               ValdruunConstants::EnemyHPBarDrawHeight));
    // No collision — this component is purely visual.
    HPBarWidgetComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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

    // ── Phase 100: Initialize HP bar widget ──────────────────────────────
    // Set the widget class on the component now that the world is ready.
    // GetUserWidgetObject() returns null until SetWidgetClass() is called,
    // which is why this cannot go in the constructor.
    if (HPBarWidgetComponent && HPBarWidgetClass)
    {
        HPBarWidgetComponent->SetWidgetClass(HPBarWidgetClass);
        HPBarWidget = Cast<UVEnemyHPBarWidget>(HPBarWidgetComponent->GetUserWidgetObject());

        if (HPBarWidget && EnemyDataAsset)
        {
            // InitFromEnemy caches DisplayName, TotalShieldLayers, and fires
            // the initial OnHPUpdated + OnShieldLayersChanged BIEs (snap, no animation).
            HPBarWidget->InitFromEnemy(this);
        }
        else if (!HPBarWidget)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVEnemyCharacter::BeginPlay  -  '%s': HP bar widget class '%s' was set "
                     "but Cast<UVEnemyHPBarWidget> failed. Ensure WBP_EnemyHPBar is parented "
                     "to UVEnemyHPBarWidget in the Widget Blueprint settings."),
                *GetNameSafe(this), *GetNameSafe(HPBarWidgetClass));
        }
    }
    // If HPBarWidgetClass is null: no HP bar shown for this enemy (boss/riftborn variant).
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
    // ── Phase 100: Hide HP bar widget immediately on death ────────────────
    // The enemy's sprite may linger briefly for a death animation, but the
    // HP bar should vanish at the moment of death so the bar doesn't show
    // 0 HP on a corpse. Blueprint handles any death VFX separately.
    if (HPBarWidgetComponent)
    {
        HPBarWidgetComponent->SetVisibility(false);
    }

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

        // ── Phase 99: Route gold drop through VCurrencyManager ─────────────
        // VCurrencyManager is the single authoritative gold entry point — it updates
        // the inventory component, broadcasts OnGoldChanged, and marks the save dirty.
        // Zero-reward enemies (e.g. story constructs) are silently skipped.
        if (EnemyDataAsset->GoldReward > 0)
        {
            UVCurrencyManager* CurrencyMgr = GetWorld()
                ? GetWorld()->GetGameInstance()
                    ? GetWorld()->GetGameInstance()->GetSubsystem<UVCurrencyManager>()
                    : nullptr
                : nullptr;
            if (CurrencyMgr)
            {
                CurrencyMgr->AddGold(EnemyDataAsset->GoldReward);
                UE_LOG(LogTemp, Log, TEXT("[VEnemyCharacter] %s dropped %d Vethri."),
                       *GetName(), EnemyDataAsset->GoldReward);
            }
            else
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("[VEnemyCharacter] VCurrencyManager not found — %d Vethri from '%s' were lost."),
                    EnemyDataAsset->GoldReward, *GetName());
            }
        }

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

// =============================================================================
// INTENT TELEGRAPH (Phase 98)
// =============================================================================

void AVEnemyCharacter::SetPendingIntent(UVEnemySkillData* SelectedSkill)
{
    if (!SelectedSkill)
    {
        // Null skill (e.g., fallback failed): hide the icon.
        PendingIntentType = EVActionIntentType::Unknown;
        return;
    }

    // Map EVEnemySkillType (AI categorisation) → EVActionIntentType (HUD icon).
    switch (SelectedSkill->SkillType)
    {
        case EVEnemySkillType::PhysicalAttack:
            // Standard melee / ranged physical damage — sword icon.
            PendingIntentType = EVActionIntentType::PhysicalAttack;
            break;

        case EVEnemySkillType::ElementalAttack:
            // Single-target elemental damage. Null element bypasses resistances
            // and gets its own distinct icon; everything else uses the magic icon.
            PendingIntentType = (SelectedSkill->ElementType == EVElementType::Null)
                ? EVActionIntentType::NullAttack
                : EVActionIntentType::MagicAttack;
            break;

        case EVEnemySkillType::AoEAttack:
            // Multi-target damage — expanding circle icon.
            PendingIntentType = EVActionIntentType::AoEAttack;
            break;

        case EVEnemySkillType::StatusApplication:
            // Inflicts a debuff without dealing damage — magic circle icon.
            PendingIntentType = EVActionIntentType::MagicAttack;
            break;

        case EVEnemySkillType::SelfBuff:
            // Enemy buffs itself — upward arrow icon.
            PendingIntentType = EVActionIntentType::Buff;
            break;

        case EVEnemySkillType::PartyDebuff:
            // Debuffs the whole player party — magic circle icon.
            PendingIntentType = EVActionIntentType::MagicAttack;
            break;

        case EVEnemySkillType::Shield:
            // Re-applies Null Shield layers — shield icon.
            PendingIntentType = EVActionIntentType::Guard;
            break;

        case EVEnemySkillType::Summon:
            // Spawns additional enemy units — spawn icon.
            PendingIntentType = EVActionIntentType::Summon;
            break;

        case EVEnemySkillType::PhaseTransition:
            // Boss phase change — always shown regardless of difficulty gating.
            PendingIntentType = EVActionIntentType::PhaseTransition;
            break;

        case EVEnemySkillType::Signature:
            // Boss-unique named ability (e.g. Archon Rend) — skull icon.
            // These are powerful enough that the skull telegraph is warranted.
            PendingIntentType = EVActionIntentType::HighDamage;
            break;

        case EVEnemySkillType::NullAbility:
            // Seraphveil: bypasses resistances, causes NullriftStack — null pulse icon.
            PendingIntentType = EVActionIntentType::NullAttack;
            break;

        case EVEnemySkillType::MirrorAbility:
            // Seraphveil: reflects the last player skill — magic circle icon.
            PendingIntentType = EVActionIntentType::MagicAttack;
            break;

        case EVEnemySkillType::GravityAbility:
            // HP-percent damage that cannot KO — skull icon (dangerous but non-lethal).
            PendingIntentType = EVActionIntentType::HighDamage;
            break;

        default:
            UE_LOG(LogTemp, Warning,
                TEXT("AVEnemyCharacter::SetPendingIntent  -  '%s': unhandled "
                     "EVEnemySkillType %d. Defaulting to PhysicalAttack icon."),
                *GetNameSafe(this),
                static_cast<int32>(SelectedSkill->SkillType));
            PendingIntentType = EVActionIntentType::PhysicalAttack;
            break;
    }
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


// =============================================================================
// HP BAR WIDGET INTERFACE (Phase 100)
// =============================================================================

void AVEnemyCharacter::RefreshHPBar()
{
    // Push the current live HP values to the widget.
    // Called by VBattleManager::NotifyActionResolved() after any damage or heal resolves.
    // No-op if the widget wasn't initialized (boss enemy with no HPBarWidgetClass).
    if (HPBarWidget)
    {
        HPBarWidget->UpdateHP(BaseStats.CurrentHP, BaseStats.MaxHP);
    }
}

void AVEnemyCharacter::NotifyHPBarShieldBroken(int32 RemainingLayers)
{
    // Notify the widget that one Null Shield layer was just broken.
    // Widget updates the shield icon row (greys out the broken slot).
    if (HPBarWidget)
    {
        HPBarWidget->NotifyShieldLayerBroken(RemainingLayers);
    }
}

void AVEnemyCharacter::NotifyHPBarStaggered(bool bIsStaggered)
{
    // Toggle the stagger flash overlay on the HP bar widget.
    if (HPBarWidget)
    {
        HPBarWidget->SetStaggered(bIsStaggered);
    }
}

float AVEnemyCharacter::GetCurrentHP() const
{
    // Exposes BaseStats.CurrentHP to external callers without giving them
    // direct access to the BaseStats struct (which is protected on VBaseCharacter).
    return BaseStats.CurrentHP;
}

float AVEnemyCharacter::GetMaxHP() const
{
    // Exposes the live MaxHP value — already difficulty+chapter-scaled by InitializeFromData.
    return BaseStats.MaxHP;
}

int32 AVEnemyCharacter::GetCurrentShieldLayerCount() const
{
    // Returns the number of unbroken Null Shield layers remaining.
    // ShieldLayers is a TArray on UVBreakSystem — Num() = remaining count.
    // Returns 0 if BreakSystem is null (enemy has no shields — F/E tier).
    return BreakSystem ? BreakSystem->ShieldLayers.Num() : 0;
}
