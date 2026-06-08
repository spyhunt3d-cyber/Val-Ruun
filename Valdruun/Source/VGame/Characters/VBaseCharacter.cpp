#include "VBaseCharacter.h"
#include "VGameConstants.h"
#include "Combat/VCombatComponent.h"
#include "Combat/VStatusEffectManager.h"
#include "Combat/VBreakSystem.h"
#include "Combat/VBurstSystem.h"
#include "Combat/VBuffStackManager.h"   // Phase 51 — buff/debuff stat modifiers

// Phase 97: class mastery bonus uses the class data asset's growth profile.
#include "Classes/VClassBase.h"

// Phase 97: difficulty HP multiplier + Nullrift accumulation scaling.
#include "World/VDifficultySubsystem.h"
#include "World/VZoneManager.h"

// Phase 97: IsA<> checks on VEnemyCharacter / VBossCharacter to route difficulty HP scaling.
// These are included in the .cpp only — VBaseCharacter.h never depends on its derived classes.
#include "AI/VEnemyCharacter.h"
#include "AI/VBossCharacter.h"

// Phase 98: NG+ level cap gate in LevelUp() / AddXP().
#include "Progression/VNewGamePlusManager.h"
#include "Items/VEquipmentComponent.h"     // Phase 110 — equipment stat bonus wiring
#include "Items/VInventoryComponent.h"    // Phase 113 — OnWeaponSlotUnlocked broadcast at Lv5


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVBaseCharacter::AVBaseCharacter()
{
	// Characters are event-driven  -  they don't need per-frame ticking.
	// Subclasses that need Tick (e.g., VProtagonist during shadow transition)
	// should re-enable it selectively with SetActorTickEnabled(true).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// Create all four combat components as default subobjects.
	// These are registered with UE5's component system and will appear
	// in the editor's component panel for every character that uses this class.
	CombatComponent     = CreateDefaultSubobject<UVCombatComponent>(TEXT("CombatComponent"));
	StatusEffectManager = CreateDefaultSubobject<UVStatusEffectManager>(TEXT("StatusEffectManager"));
	BreakSystem         = CreateDefaultSubobject<UVBreakSystem>(TEXT("BreakSystem"));
	BurstSystem         = CreateDefaultSubobject<UVBurstSystem>(TEXT("BurstSystem"));
	BuffStackManager    = CreateDefaultSubobject<UVBuffStackManager>(TEXT("BuffStackManager")); // Phase 51
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVBaseCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Sanity-check that the character was configured with valid stats.
	// If MaxHP is 0 here, the editor setup is missing  -  catch it early.
	if (BaseStats.MaxHP <= 0.0f)
	{
		UE_LOG(LogTemp, Error,
			TEXT("AVBaseCharacter [%s]: BeginPlay  -  MaxHP is %.1f (should be > 0). "
			     "Check the character's BaseStats in the editor."),
			*GetName(), BaseStats.MaxHP);
	}

	if (BaseStats.MaxMP < 0.0f)
	{
		UE_LOG(LogTemp, Error,
			TEXT("AVBaseCharacter [%s]: BeginPlay  -  MaxMP is negative (%.1f). "
			     "Check the character's BaseStats in the editor."),
			*GetName(), BaseStats.MaxMP);
	}
}

void AVBaseCharacter::Tick(float DeltaTime)
{
	// Base class Tick does nothing.
	// Subclasses that enable ticking (e.g., VProtagonist during shadow resolution)
	// override this to add their per-frame logic.
	Super::Tick(DeltaTime);
}


// =============================================================================
// COMBAT  -  DAMAGE
// =============================================================================

void AVBaseCharacter::TakeDamage(float Amount, EVElementType Element, AActor* DamageInstigator)
{
	// A dead character can't take further damage  -  ignore the call.
	if (bIsDead)
	{
		return;
	}

	// Negative damage is a logic error in the calling code.
	// Use Heal() instead of passing negative values here.
	if (Amount < 0.0f)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVBaseCharacter [%s]: TakeDamage called with negative Amount (%.1f). "
			     "Call Heal() to restore HP."),
			*GetName(), Amount);
		return;
	}

	// Apply the damage to CurrentHP, never going below 0.
	BaseStats.CurrentHP = FMath::Max(0.0f, BaseStats.CurrentHP - Amount);

	// ── Element-triggered status effects ──────────────────────────────────────
	// Fire damage clears the Frozen status immediately (GDD § 3.6: "cleared by fire skill").
	// This handles the rule without requiring the attacker to explicitly call RemoveEffect.
	if (Element == EVElementType::Fire && StatusEffectManager)
	{
		if (StatusEffectManager->HasEffect(EVStatusEffect::Frozen))
		{
			StatusEffectManager->RemoveEffect(EVStatusEffect::Frozen);

			UE_LOG(LogTemp, Log,
				TEXT("AVBaseCharacter [%s]: Fire damage cleared Frozen status."),
				*GetName());
		}
	}

	// ── Phase 97: NullriftStack accumulation scaled by difficulty + zone corruption ──
	// In heavily corrupted zones or on Hard (Nullborn) difficulty, a single Null hit
	// can apply multiple stacks. Zone corruption (0.0–1.0) from VZoneManager amplifies
	// stacks independently of difficulty so corrupted zones always feel threatening.
	// Difficulty multiplier: WovenPath = 0.5, Unveiled = 1.0, Nullborn = 1.4.
	if (Element == EVElementType::Null && StatusEffectManager)
	{
		// Gather live multipliers — never cache, difficulty can change at any inn.
		float NullriftMult   = 1.0f;
		float ZoneCorruption = 0.0f;

		if (GetWorld())
		{
			if (UVDifficultySubsystem* DS = GetWorld()->GetGameInstance()->GetSubsystem<UVDifficultySubsystem>())
			{
				NullriftMult = DS->GetNullriftAccumulationMultiplier();
			}
			if (UVZoneManager* ZoneMgr = GetWorld()->GetGameInstance()->GetSubsystem<UVZoneManager>())
			{
				// Returns 0.0 when no zone is active (safe to use directly).
				ZoneCorruption = ZoneMgr->GetCurrentZoneNullriftLevel();
			}
		}

		// base 1 stack × difficulty × (1 + corruption).  Always at least 1.
		const int32 StacksToApply = FMath::Max(1,
		    FMath::RoundToInt(NullriftMult * (1.0f + ZoneCorruption)));

		for (int32 i = 0; i < StacksToApply; ++i)
		{
			StatusEffectManager->ApplyEffect(EVStatusEffect::NullriftStack, DamageInstigator);
		}
	}

	// Notify BurstSystem that this character took a hit.
	// The attacker's own NotifyDamageDealt is called by the attack resolution system.
	if (CombatComponent)
	{
		CombatComponent->NotifyDamageTaken();
	}

	UE_LOG(LogTemp, Verbose,
		TEXT("AVBaseCharacter [%s]: Took %.1f %s damage from [%s]. HP: %.1f / %.1f"),
		*GetName(),
		Amount,
		*UEnum::GetValueAsString(Element),
		DamageInstigator ? *DamageInstigator->GetName() : TEXT("None"),
		BaseStats.CurrentHP,
		BaseStats.MaxHP);

	// Trigger death if this hit drained all remaining HP.
	if (BaseStats.CurrentHP <= 0.0f)
	{
		Die();
	}
}


// =============================================================================
// COMBAT  -  HEAL
// =============================================================================

void AVBaseCharacter::Heal(float Amount)
{
	// Healing a dead character is a design error  -  use a dedicated revive skill.
	if (bIsDead)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVBaseCharacter [%s]: Heal() called on a dead character. "
			     "Use a revive item or skill instead."),
			*GetName());
		return;
	}

	if (Amount < 0.0f)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVBaseCharacter [%s]: Heal() called with negative Amount (%.1f). Ignored."),
			*GetName(), Amount);
		return;
	}

	// Restore HP, capped at MaxHP  -  you cannot heal above maximum.
	BaseStats.CurrentHP = FMath::Min(BaseStats.MaxHP, BaseStats.CurrentHP + Amount);

	UE_LOG(LogTemp, Verbose,
		TEXT("AVBaseCharacter [%s]: Healed %.1f. HP: %.1f / %.1f"),
		*GetName(), Amount, BaseStats.CurrentHP, BaseStats.MaxHP);
}


// =============================================================================
// COMBAT  -  REVIVE
// =============================================================================

void AVBaseCharacter::Revive()
{
	// Clear the dead flag and zero out HP so the caller can then call Heal()
	// to restore HP to the desired amount.  We zero HP rather than setting a
	// positive value so that Heal()'s bIsDead guard doesn't block the restore.
	bIsDead              = false;
	BaseStats.CurrentHP  = 0.0f;

	UE_LOG(LogTemp, Log,
		TEXT("AVBaseCharacter [%s]: Revive() called — bIsDead cleared, HP zeroed. "
		     "Follow with Heal() to restore HP."),
		*GetName());
}


// =============================================================================
// COMBAT  -  FULL RESTORE
// =============================================================================

void AVBaseCharacter::FullRestore()
{
    // Clear dead state — inn rest fully revives any downed party members.
    bIsDead = false;

    // Set HP and MP to their unmodified max values.
    // BaseStats.MaxHP/MaxMP are the naked stats before buffs; for an inn rest
    // this is the correct cap (buffs don't inflate the inn heal ceiling).
    BaseStats.CurrentHP = BaseStats.MaxHP;
    BaseStats.CurrentMP = BaseStats.MaxMP;

    UE_LOG(LogTemp, Log,
        TEXT("AVBaseCharacter [%s]: FullRestore() — HP %.0f/%0.f, MP %.0f/%.0f."),
        *GetName(),
        BaseStats.CurrentHP, BaseStats.MaxHP,
        BaseStats.CurrentMP, BaseStats.MaxMP);
}


// =============================================================================
// COMBAT  -  MP
// =============================================================================

bool AVBaseCharacter::UseMP(float Amount)
{
	if (Amount < 0.0f)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("AVBaseCharacter [%s]: UseMP() called with negative Amount (%.1f). Ignored."),
			*GetName(), Amount);
		return false;
	}

	// Not enough MP  -  tell the caller so they can show the "Not enough MP" UI.
	if (BaseStats.CurrentMP < Amount)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("AVBaseCharacter [%s]: Insufficient MP  -  skill costs %.1f, character has %.1f."),
			*GetName(), Amount, BaseStats.CurrentMP);
		return false;
	}

	BaseStats.CurrentMP -= Amount;
	return true;
}


// =============================================================================
// COMBAT  -  DEATH
// =============================================================================

void AVBaseCharacter::Die()
{
	// Guard: Die() can be called from multiple paths (HP drain, instant-kill effects).
	// Only execute once per life.
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	BaseStats.CurrentHP = 0.0f; // Ensure HP is exactly 0, not a floating-point negative.

	UE_LOG(LogTemp, Log, TEXT("AVBaseCharacter [%s]: Died."), *GetName());

	// Notify Blueprint side for animation / VFX.
	OnDied();

	// Remove this character from the active turn queue so the battle manager
	// doesn't try to give them a turn. Safe to call if not currently in a battle.
	if (CombatComponent)
	{
		CombatComponent->RemoveFromTurnQueue();
	}

	// Party-wipe detection is handled by VBattleManager::CheckCombatEnd() which runs
	// after each turn's OnTurnEnded event. VBattleManager counts alive party members
	// and routes to the Defeat path when none remain — no direct notification needed here.
}


// =============================================================================
// COMBAT  -  STATE QUERY
// =============================================================================

bool AVBaseCharacter::IsAlive() const
{
	// Both checks are intentional: bIsDead is the authoritative flag,
	// but we also guard against any edge case where HP drained without Die() firing.
	return !bIsDead && BaseStats.CurrentHP > 0.0f;
}


// =============================================================================
// STATS  -  MODIFIERS
// =============================================================================

FVCharacterStats AVBaseCharacter::GetStatWithModifiers() const
{
	// Start from the raw base stats and layer modifiers on top.
	FVCharacterStats Modified = BaseStats;

	// ── Status effect penalties ───────────────────────────────────────────────
	// VStatusEffectManager applies all active debuff modifiers (Slow, Brunt,
	// NullriftStack, Frenzy) in the correct order. This is the primary reason
	// this function must be called instead of reading BaseStats directly.
	if (StatusEffectManager)
	{
		StatusEffectManager->ApplyStatModifiers(Modified);
	}

	// ── Stagger damage multiplier (for callers computing incoming damage) ─────
	// GetStatWithModifiers() does not apply the ×1.5 stagger damage multiplier here  - 
	// that multiplier is applied BY THE ATTACKER when resolving hit damage by reading
	// Target->BreakSystem->GetIncomingDamageMultiplier(). Keeping it separate avoids
	// double-applying the multiplier through the stat system.

	// ── Buff / debuff stat modifiers (Phase 51 — VBuffStackManager) ──────────────
	// BuffStackManager tracks ATK buffs, DEF debuffs, Frenzy's paired modifiers,
	// racial bonuses, and enemy debuffs. Each stat is adjusted in two steps:
	//   1. Multiplicative modifier: Stat *= (1.0 + GetTotalStatModifier(Stat))
	//      e.g. a +25% ATK buff → ATK *= 1.25
	//   2. Flat additive bonus: Stat += GetTotalFlatBonus(Stat)
	//      e.g. Stonemarked +18 DEF → DEF += 18
	// Multiplicative is applied before additive so flat bonuses don't get scaled.
	if (BuffStackManager)
	{
		// ATK
		Modified.ATK *= (1.0f + BuffStackManager->GetTotalStatModifier(EVStatType::ATK));
		Modified.ATK += BuffStackManager->GetTotalFlatBonus(EVStatType::ATK);

		// DEF
		Modified.DEF *= (1.0f + BuffStackManager->GetTotalStatModifier(EVStatType::DEF));
		Modified.DEF += BuffStackManager->GetTotalFlatBonus(EVStatType::DEF);

		// SPD
		Modified.SPD *= (1.0f + BuffStackManager->GetTotalStatModifier(EVStatType::SPD));
		Modified.SPD += BuffStackManager->GetTotalFlatBonus(EVStatType::SPD);

		// MAG
		Modified.MAG *= (1.0f + BuffStackManager->GetTotalStatModifier(EVStatType::MAG));
		Modified.MAG += BuffStackManager->GetTotalFlatBonus(EVStatType::MAG);

		// RES
		Modified.RES *= (1.0f + BuffStackManager->GetTotalStatModifier(EVStatType::RES));
		Modified.RES += BuffStackManager->GetTotalFlatBonus(EVStatType::RES);

		// Clamp all stats to a minimum of 1.0 — zero or negative stats would break
		// the damage formula (DEF / (DEF + 100) becomes undefined near zero).
		Modified.ATK = FMath::Max(1.0f, Modified.ATK);
		Modified.DEF = FMath::Max(1.0f, Modified.DEF);
		Modified.SPD = FMath::Max(1.0f, Modified.SPD);
		Modified.MAG = FMath::Max(1.0f, Modified.MAG);
		Modified.RES = FMath::Max(1.0f, Modified.RES);
	}

	// ── Equipment bonuses (Phase 110: wired via FindComponentByClass) ───────────
	// VEquipmentComponent lives on every character that has gear; FindComponentByClass
	// is inexpensive for components stored in the component array (no iteration).
	// Returns a zeroed FVEquipmentStatBonuses when the character has no EquipmentComponent
	// (e.g. trivial enemies) so the logic below is always safe.
	if (UVEquipmentComponent* EquipComp = FindComponentByClass<UVEquipmentComponent>())
	{
		const FVEquipmentStatBonuses Bonuses = EquipComp->GetAggregateStatBonuses();

		// Additive flat bonuses on top of the growth-table / difficulty-scaled stats.
		// MaxHP/MaxMP are stats on FVCharacterStats — adding here keeps them live-read
		// and avoids permanently inflating BaseStats (matching the mastery bonus pattern).
		Modified.ATK   += Bonuses.ATKBonus;
		Modified.DEF   += Bonuses.DEFBonus;
		Modified.MAG   += Bonuses.MAGBonus;
		Modified.RES   += Bonuses.RESBonus;
		Modified.SPD   += Bonuses.SPDBonus;
		Modified.MaxHP += Bonuses.MaxHPBonus;
		Modified.MaxMP += Bonuses.MaxMPBonus;

		// Clamp CurrentHP/MP so they never exceed the new (higher) MaxHP/MP.
		Modified.CurrentHP = FMath::Min(Modified.CurrentHP, Modified.MaxHP);
		Modified.CurrentMP = FMath::Min(Modified.CurrentMP, Modified.MaxMP);
	}

	// ── Phase 97: Class Mastery bonus at Level 20+ ────────────────────────────────
	// ClassDataAsset->MasteryPrimaryStat stores the EVStatGrowthGrade (e.g. S) that
	// identifies the class's primary stat. We find which combat stat has that grade
	// and apply a flat +15% multiplier. This is a live modifier — recalculated every
	// call — so it does not permanently inflate BaseStats (no double-boosting on save).
	if (Modified.Level >= ValdruunConstants::LandmarkLevel_ClassMastery && ClassDataAsset)
	{
		const EVStatGrowthGrade MastGrade = ClassDataAsset->MasteryPrimaryStat;
		const FVStatGrowthProfile& GP     = ClassDataAsset->StatGrowthProfile;
		constexpr float MastBonus         = 1.0f + ValdruunConstants::ClassMasteryStatBonus;

		if (GP.ATK == MastGrade) { Modified.ATK *= MastBonus; }
		if (GP.DEF == MastGrade) { Modified.DEF *= MastBonus; }
		if (GP.SPD == MastGrade) { Modified.SPD *= MastBonus; }
		if (GP.MAG == MastGrade) { Modified.MAG *= MastBonus; }
		if (GP.RES == MastGrade) { Modified.RES *= MastBonus; }
		// HP mastery is handled by SetMasteryStatChoice at Lv30 (permanently baked
		// into BaseStats) — not applied here to avoid re-scaling an already-saved value.
	}

	// ── Phase 97: Difficulty HP scaling ──────────────────────────────────────────
	// IMPORTANT: Read from the subsystem every call — difficulty can change at any
	// inn at any time. Never cache this value at spawn.
	// Party members (protagonist + companions) scale UP on Easy and DOWN on Hard.
	// Enemy characters scale DOWN on Easy and UP on Hard.
	if (GetWorld())
	{
		if (UVDifficultySubsystem* DS = GetWorld()->GetGameInstance()->GetSubsystem<UVDifficultySubsystem>())
		{
			const bool bIsEnemy = IsA<AVEnemyCharacter>() || IsA<AVBossCharacter>();
			const float HPMult  = bIsEnemy ? DS->GetEnemyHPMultiplier()
			                               : DS->GetPartyHPMultiplier();
			Modified.MaxHP *= HPMult;

			// Clamp CurrentHP so it never exceeds the newly scaled MaxHP.
			Modified.CurrentHP = FMath::Min(Modified.CurrentHP, Modified.MaxHP);
		}
	}

	return Modified;
}


// =============================================================================
// PROGRESSION  -  XP
// =============================================================================

void AVBaseCharacter::AddXP(float Amount)
{
	if (Amount <= 0.0f)
	{
		return; // Nothing to do.
	}

	BaseStats.CurrentXP += Amount;

	// Loop to handle multi-level gains (e.g., a big XP reward that spans two levels).
	// Each iteration of the loop processes exactly one level-up.
	// Active cap is 30 normally, 50 in NG+ — read live each iteration so a mid-loop
	// NG+ transition (extremely rare) is handled correctly.
	UGameInstance* GI_XP = GetGameInstance();
	UVNewGamePlusManager* NGPMgr_XP = GI_XP ? GI_XP->GetSubsystem<UVNewGamePlusManager>() : nullptr;
	const int32 ActiveLevelCap_XP = (NGPMgr_XP && NGPMgr_XP->IsNewGamePlus())
	    ? ValdruunConstants::LevelCapNewGamePlus
	    : ValdruunConstants::LevelCapStandard;

	while (BaseStats.CurrentXP >= BaseStats.XPToNextLevel
	       && BaseStats.Level < ActiveLevelCap_XP)
	{
		// Subtract the threshold and carry the remainder into the new level.
		BaseStats.CurrentXP -= BaseStats.XPToNextLevel;
		LevelUp();
	}
}

void AVBaseCharacter::LevelUp()
{
	// Enforce the active level cap. Standard run = 30, NG+ = 50 (GDD § 41).
	UGameInstance* GI_LU = GetGameInstance();
	UVNewGamePlusManager* NGPMgr_LU = GI_LU ? GI_LU->GetSubsystem<UVNewGamePlusManager>() : nullptr;
	const int32 ActiveLevelCap = (NGPMgr_LU && NGPMgr_LU->IsNewGamePlus())
	    ? ValdruunConstants::LevelCapNewGamePlus
	    : ValdruunConstants::LevelCapStandard;

	if (BaseStats.Level >= ActiveLevelCap)
	{
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Already at level cap (%d). LevelUp ignored."),
			*GetName(), ActiveLevelCap);
		return;
	}

	BaseStats.Level++;

	UE_LOG(LogTemp, Log,
		TEXT("AVBaseCharacter [%s]: Leveled up to %d."),
		*GetName(), BaseStats.Level);

	// Apply class-specific stat growth for the new level.
	// Base no-ops  -  VProtagonist and VCompanion override with grade tables.
	ApplyStatGrowth();

	// Award Skill Points: 2 base per level, +1 bonus every 5 levels.
	// (Lv5 = 3 SP, Lv10 = 3 SP, Lv15 = 3 SP, ... all other levels = 2 SP)
	int32 SPGained = ValdruunConstants::SkillPointsPerLevel;
	if (BaseStats.Level % ValdruunConstants::SkillPointBonusInterval == 0)
	{
		SPGained += 1;
	}
	BaseStats.SkillPointsAvailable += SPGained;

	// Update XPToNextLevel so AddXP()'s while-loop uses the correct new threshold.
	// XPToNextLevel = (cumulative XP for Level+1) - (cumulative XP for Level).
	const float CumulativeThisLevel = GetCumulativeXPForLevel(BaseStats.Level);
	const float CumulativeNextLevel = GetCumulativeXPForLevel(BaseStats.Level + 1);
	BaseStats.XPToNextLevel         = CumulativeNextLevel - CumulativeThisLevel;

	// Apply any gameplay effects that fire at milestone levels (Lv5, 10, 15, 20, 25, 30).
	ApplyLandmarkBonus(BaseStats.Level);

	// Notify Blueprint for the level-up fanfare (animation, sound, UI).
	OnLeveledUp(BaseStats.Level);
}


// =============================================================================
// PROGRESSION  -  XP CURVE
//
// Milestone cumulative XP values are from GDD Technical § 5.1.
// Intermediate levels are linearly interpolated between their nearest milestones
// so the curve is smooth without hardcoding every single level.
// =============================================================================

float AVBaseCharacter::GetCumulativeXPForLevel(int32 Level)
{
	// Clamp to the valid range  -  NG+ extends to 50, standard cap is 30.
	Level = FMath::Clamp(Level, 1, ValdruunConstants::LevelCapNewGamePlus);

	// Known GDD milestone values (index = level, value = cumulative XP from level 1).
	// Levels between these milestones are linearly interpolated below.
	// NG+ levels 31–50 are extrapolated at a consistent growth rate.
	struct FXPMilestone { int32 Level; float CumulativeXP; };

	static const FXPMilestone Milestones[] =
	{
		{  1,       0.0f },   // Starting point  -  no XP needed to be level 1
		{  2,     100.0f },   // GDD § 5.1
		{  5,    1500.0f },   // GDD § 5.1
		{ 10,    8000.0f },   // GDD § 5.1
		{ 15,   22500.0f },   // GDD § 5.1
		{ 20,   50000.0f },   // GDD § 5.1
		{ 25,   92000.0f },   // GDD § 5.1
		{ 30,  145000.0f },   // GDD § 5.1  -  standard level cap
		// NG+ continuation: extrapolated to match the Lv25→30 growth slope
		{ 40,  260000.0f },
		{ 50,  420000.0f },
	};

	static const int32 MilestoneCount = UE_ARRAY_COUNT(Milestones);

	// Exact milestone match  -  return it directly without interpolation.
	for (int32 i = 0; i < MilestoneCount; ++i)
	{
		if (Milestones[i].Level == Level)
		{
			return Milestones[i].CumulativeXP;
		}
	}

	// Intermediate level  -  find the two surrounding milestones and lerp.
	for (int32 i = 0; i < MilestoneCount - 1; ++i)
	{
		if (Level > Milestones[i].Level && Level < Milestones[i + 1].Level)
		{
			// T is 0.0 at the lower milestone and 1.0 at the upper milestone.
			const float T = static_cast<float>(Level              - Milestones[i].Level)
			              / static_cast<float>(Milestones[i + 1].Level - Milestones[i].Level);

			return FMath::Lerp(Milestones[i].CumulativeXP, Milestones[i + 1].CumulativeXP, T);
		}
	}

	// This should never happen  -  Level is clamped above, and the milestone table
	// covers the full [1, 50] range. Log an error if it does.
	UE_LOG(LogTemp, Error,
		TEXT("AVBaseCharacter::GetCumulativeXPForLevel  -  Could not resolve XP for level %d. "
		     "Check the Milestones table in VBaseCharacter.cpp."),
		Level);
	return 0.0f;
}


// =============================================================================
// PROGRESSION  -  STAT GROWTH (VIRTUAL HOOK)
// =============================================================================

void AVBaseCharacter::ApplyStatGrowth()
{
	// Base implementation is intentionally empty.
	// VProtagonist and VCompanion override this to apply their class growth grades
	// from GDD Technical § 5.4 (S/A/B/C/D per stat per class).
	//
	// Example growth grade amounts (Phase 4 will define these in VCharacterStats.h):
	//   S = +8 per level, A = +6, B = +4, C = +3, D = +1 (HP/MP use larger values)
}


// =============================================================================
// PROGRESSION  -  LANDMARK BONUSES (VIRTUAL HOOK)
// =============================================================================

void AVBaseCharacter::ApplyLandmarkBonus(int32 NewLevel)
{
	// These are the milestone-level gameplay unlocks defined in GDD § 5.2.
	// VProtagonist overrides this (calls Super first) to also handle
	// protagonist-specific unlocks like the half-race passive at Lv15.

	switch (NewLevel)
	{
	case 5:
		// Lv5: Second weapon slot unlocks  -  the character can now carry
		// and swap between two weapons freely outside combat (GDD § 5.2).
		// VInventoryComponent::EquipWeapon() already self-gates on CharacterLevel >= 5;
		// this broadcast lets the inventory UI reveal the second slot without polling.
		{
			UVInventoryComponent* InvComp = FindComponentByClass<UVInventoryComponent>();
			if (InvComp)
			{
				InvComp->OnWeaponSlotUnlocked.Broadcast(1);
			}
			UE_LOG(LogTemp, Log,
				TEXT("AVBaseCharacter [%s]: Lv5  -  Second weapon slot unlocked."), *GetName());
		}
		break;

	case 10:
		// Lv10: Burst Phase window extends by 1 second.
		// VBurstSystem reads the character's Level at runtime to apply this bonus  - 
		// no state change is needed here. This log confirms the threshold was reached.
		// See ValdruunConstants::BurstPhaseDurationLv10Bonus for the value.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv10  -  Burst Phase window +%.1fs."),
			*GetName(), ValdruunConstants::BurstPhaseDurationLv10Bonus);
		break;

	case 15:
		// Lv15: Half-race second passive activates permanently.
		// Protagonist-specific  -  VProtagonist override handles the actual activation.
		// Generic characters log the milestone and take no further action.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv15  -  Half-race passive threshold reached."), *GetName());
		break;

	case 20:
		// Lv20: Class Mastery  -  passive +15% to the class's primary stat.
		// Applied inside GetStatWithModifiers() once VClassBase is implemented (Phase 4).
		// See ValdruunConstants::ClassMasteryStatBonus for the multiplier.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv20  -  Class Mastery active (+%.0f%% primary stat)."),
			*GetName(), ValdruunConstants::ClassMasteryStatBonus * 100.0f);
		break;

	case 25:
		// Lv25: Forbidden Technique node becomes unlockable in the skill tree.
		// The skill tree UI checks Level >= 25 before showing the Forbidden node.
		// See ValdruunConstants::ForbiddenTechniqueMinLevel.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv25  -  Forbidden Technique is now unlockable."), *GetName());
		break;

	case 30:
		// Lv30: Full Mastery  -  player chooses one stat to permanently treat as S-grade.
		// AVProtagonist overrides ApplyLandmarkBonus() and fires the OnMasteryChoiceRequired
		// delegate at case 30, which Blueprint listens to for opening the selection UI.
		// Generic characters (companions, enemies) have no mastery choice — log only.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv30  -  Full Mastery reached. Awaiting player stat selection."),
			*GetName());
		break;

	default:
		// Non-milestone levels have no special bonus  -  this is expected.
		break;
	}
}
