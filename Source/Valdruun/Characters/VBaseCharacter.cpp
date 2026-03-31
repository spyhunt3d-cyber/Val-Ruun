#include "VBaseCharacter.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// Phase 3 TODO: Uncomment when combat components are implemented.
// #include "Combat/VCombatComponent.h"
// #include "Combat/VStatusEffectManager.h"
// ─────────────────────────────────────────────────────────────────────────────


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVBaseCharacter::AVBaseCharacter()
{
	// Characters are event-driven — they don't need per-frame ticking.
	// Subclasses that need Tick (e.g., VProtagonist during shadow transition)
	// should re-enable it selectively with SetActorTickEnabled(true).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// Phase 3 TODO: Wire combat components once those headers exist.
	// CombatComponent    = CreateDefaultSubobject<UVCombatComponent>(TEXT("CombatComponent"));
	// StatusEffectManager = CreateDefaultSubobject<UVStatusEffectManager>(TEXT("StatusEffectManager"));
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVBaseCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Sanity-check that the character was configured with valid stats.
	// If MaxHP is 0 here, the editor setup is missing — catch it early.
	if (BaseStats.MaxHP <= 0.0f)
	{
		UE_LOG(LogTemp, Error,
			TEXT("AVBaseCharacter [%s]: BeginPlay — MaxHP is %.1f (should be > 0). "
			     "Check the character's BaseStats in the editor."),
			*GetName(), BaseStats.MaxHP);
	}

	if (BaseStats.MaxMP < 0.0f)
	{
		UE_LOG(LogTemp, Error,
			TEXT("AVBaseCharacter [%s]: BeginPlay — MaxMP is negative (%.1f). "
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
// COMBAT — DAMAGE
// =============================================================================

void AVBaseCharacter::TakeDamage(float Amount, EVElementType Element, AActor* Instigator)
{
	// A dead character can't take further damage — ignore the call.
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
	// Phase 3 TODO: Route through VStatusEffectManager for element-triggered effects:
	//   - Fire damage on a Frozen character clears Frozen immediately.
	//   - Null element bypasses RES stat (per CLAUDE.md: Null is the anti-element).
	//   - NullriftStack accumulation rate is scaled by zone Nullrift level (VLeyLineSubsystem).
	BaseStats.CurrentHP = FMath::Max(0.0f, BaseStats.CurrentHP - Amount);

	UE_LOG(LogTemp, Verbose,
		TEXT("AVBaseCharacter [%s]: Took %.1f %s damage from [%s]. HP: %.1f / %.1f"),
		*GetName(),
		Amount,
		*UEnum::GetValueAsString(Element),
		Instigator ? *Instigator->GetName() : TEXT("None"),
		BaseStats.CurrentHP,
		BaseStats.MaxHP);

	// Trigger death if this hit drained all remaining HP.
	if (BaseStats.CurrentHP <= 0.0f)
	{
		Die();
	}
}


// =============================================================================
// COMBAT — HEAL
// =============================================================================

void AVBaseCharacter::Heal(float Amount)
{
	// Healing a dead character is a design error — use a dedicated revive skill.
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

	// Restore HP, capped at MaxHP — you cannot heal above maximum.
	BaseStats.CurrentHP = FMath::Min(BaseStats.MaxHP, BaseStats.CurrentHP + Amount);

	UE_LOG(LogTemp, Verbose,
		TEXT("AVBaseCharacter [%s]: Healed %.1f. HP: %.1f / %.1f"),
		*GetName(), Amount, BaseStats.CurrentHP, BaseStats.MaxHP);
}


// =============================================================================
// COMBAT — MP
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

	// Not enough MP — tell the caller so they can show the "Not enough MP" UI.
	if (BaseStats.CurrentMP < Amount)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("AVBaseCharacter [%s]: Insufficient MP — skill costs %.1f, character has %.1f."),
			*GetName(), Amount, BaseStats.CurrentMP);
		return false;
	}

	BaseStats.CurrentMP -= Amount;
	return true;
}


// =============================================================================
// COMBAT — DEATH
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

	// Phase 3 TODO: Tell VCombatComponent to remove this character from the turn queue.
	//   CombatComponent->RemoveFromTurnQueue();

	// Phase 3 TODO: Notify game state to evaluate party wipe condition.
	//   (Party wipe = all active party members dead = battle loss screen.)
}


// =============================================================================
// COMBAT — STATE QUERY
// =============================================================================

bool AVBaseCharacter::IsAlive() const
{
	// Both checks are intentional: bIsDead is the authoritative flag,
	// but we also guard against any edge case where HP drained without Die() firing.
	return !bIsDead && BaseStats.CurrentHP > 0.0f;
}


// =============================================================================
// STATS — MODIFIERS
// =============================================================================

FVCharacterStats AVBaseCharacter::GetStatWithModifiers() const
{
	// Start from the raw base stats and layer modifiers on top.
	FVCharacterStats Modified = BaseStats;

	// Phase 3 TODO: Apply status effect penalties (VStatusEffectManager):
	//   - Slow: Modified.SPD *= ValdruunConstants::SlowSPDMultiplier
	//   - Brunt: Modified.DEF *= (1.0f - ValdruunConstants::BruntDefPenalty)
	//   - NullriftStack: Each stack reduces all stats by NullriftStatPenaltyPerStack
	//   - Frenzy: Modified.ATK *= (1.0f + FrenzyATKBonus); Modified.DEF *= (1.0f - FrenzyDEFPenalty)

	// Phase 4 TODO: Apply equipment bonuses (VInventoryComponent).

	// Phase 4 TODO: Apply class mastery bonus at Level 20+:
	//   +ValdruunConstants::ClassMasteryStatBonus to the class's primary stat.

	// Runtime TODO: Apply difficulty HP multiplier from VDifficultySubsystem.
	//   IMPORTANT: Read from the subsystem every call — never cache difficulty
	//   at spawn time. Players can change difficulty at any inn (per CLAUDE.md).

	return Modified;
}


// =============================================================================
// PROGRESSION — XP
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
	while (BaseStats.CurrentXP >= BaseStats.XPToNextLevel
	       && BaseStats.Level < ValdruunConstants::LevelCapStandard)
	{
		// Subtract the threshold and carry the remainder into the new level.
		BaseStats.CurrentXP -= BaseStats.XPToNextLevel;
		LevelUp();
	}
}

void AVBaseCharacter::LevelUp()
{
	// Enforce the standard level cap (30). NG+ cap (50) is not checked here —
	// TODO NG+: Read active cap from VSaveManager / VValdruunGameInstance.
	if (BaseStats.Level >= ValdruunConstants::LevelCapStandard)
	{
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Already at level cap (%d). LevelUp ignored."),
			*GetName(), ValdruunConstants::LevelCapStandard);
		return;
	}

	BaseStats.Level++;

	UE_LOG(LogTemp, Log,
		TEXT("AVBaseCharacter [%s]: Leveled up to %d."),
		*GetName(), BaseStats.Level);

	// Apply class-specific stat growth for the new level.
	// Base no-ops — VProtagonist and VCompanion override with grade tables.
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
// PROGRESSION — XP CURVE
//
// Milestone cumulative XP values are from GDD Technical § 5.1.
// Intermediate levels are linearly interpolated between their nearest milestones
// so the curve is smooth without hardcoding every single level.
// =============================================================================

float AVBaseCharacter::GetCumulativeXPForLevel(int32 Level)
{
	// Clamp to the valid range — NG+ extends to 50, standard cap is 30.
	Level = FMath::Clamp(Level, 1, ValdruunConstants::LevelCapNewGamePlus);

	// Known GDD milestone values (index = level, value = cumulative XP from level 1).
	// Levels between these milestones are linearly interpolated below.
	// NG+ levels 31–50 are extrapolated at a consistent growth rate.
	struct FXPMilestone { int32 Level; float CumulativeXP; };

	static const FXPMilestone Milestones[] =
	{
		{  1,       0.0f },   // Starting point — no XP needed to be level 1
		{  2,     100.0f },   // GDD § 5.1
		{  5,    1500.0f },   // GDD § 5.1
		{ 10,    8000.0f },   // GDD § 5.1
		{ 15,   22500.0f },   // GDD § 5.1
		{ 20,   50000.0f },   // GDD § 5.1
		{ 25,   92000.0f },   // GDD § 5.1
		{ 30,  145000.0f },   // GDD § 5.1 — standard level cap
		// NG+ continuation: extrapolated to match the Lv25→30 growth slope
		{ 40,  260000.0f },
		{ 50,  420000.0f },
	};

	static const int32 MilestoneCount = UE_ARRAY_COUNT(Milestones);

	// Exact milestone match — return it directly without interpolation.
	for (int32 i = 0; i < MilestoneCount; ++i)
	{
		if (Milestones[i].Level == Level)
		{
			return Milestones[i].CumulativeXP;
		}
	}

	// Intermediate level — find the two surrounding milestones and lerp.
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

	// This should never happen — Level is clamped above, and the milestone table
	// covers the full [1, 50] range. Log an error if it does.
	UE_LOG(LogTemp, Error,
		TEXT("AVBaseCharacter::GetCumulativeXPForLevel — Could not resolve XP for level %d. "
		     "Check the Milestones table in VBaseCharacter.cpp."),
		Level);
	return 0.0f;
}


// =============================================================================
// PROGRESSION — STAT GROWTH (VIRTUAL HOOK)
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
// PROGRESSION — LANDMARK BONUSES (VIRTUAL HOOK)
// =============================================================================

void AVBaseCharacter::ApplyLandmarkBonus(int32 NewLevel)
{
	// These are the milestone-level gameplay unlocks defined in GDD § 5.2.
	// VProtagonist overrides this (calls Super first) to also handle
	// protagonist-specific unlocks like the half-race passive at Lv15.

	switch (NewLevel)
	{
	case 5:
		// Lv5: Second weapon slot unlocks — the character can now carry
		// and swap between two weapons freely outside combat.
		// Phase 4 TODO: Notify VInventoryComponent to enable the second weapon slot.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv5 — Second weapon slot unlocked."), *GetName());
		break;

	case 10:
		// Lv10: Burst Phase window extends by 1 second.
		// VBurstSystem reads the character's Level at runtime to apply this bonus —
		// no state change is needed here. This log confirms the threshold was reached.
		// See ValdruunConstants::BurstPhaseDurationLv10Bonus for the value.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv10 — Burst Phase window +%.1fs."),
			*GetName(), ValdruunConstants::BurstPhaseDurationLv10Bonus);
		break;

	case 15:
		// Lv15: Half-race second passive activates permanently.
		// Protagonist-specific — VProtagonist override handles the actual activation.
		// Generic characters log the milestone and take no further action.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv15 — Half-race passive threshold reached."), *GetName());
		break;

	case 20:
		// Lv20: Class Mastery — passive +15% to the class's primary stat.
		// Applied inside GetStatWithModifiers() once VClassBase is implemented (Phase 4).
		// See ValdruunConstants::ClassMasteryStatBonus for the multiplier.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv20 — Class Mastery active (+%.0f%% primary stat)."),
			*GetName(), ValdruunConstants::ClassMasteryStatBonus * 100.0f);
		break;

	case 25:
		// Lv25: Forbidden Technique node becomes unlockable in the skill tree.
		// The skill tree UI checks Level >= 25 before showing the Forbidden node.
		// See ValdruunConstants::ForbiddenTechniqueMinLevel.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv25 — Forbidden Technique is now unlockable."), *GetName());
		break;

	case 30:
		// Lv30: Full Mastery — player chooses one stat to permanently treat as S-grade.
		// Phase 4/5 TODO: Open the Full Mastery selection UI via VSkillTreeWidget.
		UE_LOG(LogTemp, Log,
			TEXT("AVBaseCharacter [%s]: Lv30 — Full Mastery reached. Awaiting player stat selection."),
			*GetName());
		break;

	default:
		// Non-milestone levels have no special bonus — this is expected.
		break;
	}
}
