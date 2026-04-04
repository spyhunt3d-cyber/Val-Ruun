#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VSkillNode.h"
#include "VClassBase.generated.h"

/**
 * UVClassBase
 *
 * A data asset that defines one of the 11 playable classes in Valdruun.
 * Create one DataAsset instance per class in the Content Browser
 * (e.g. DA_Class_Ruinedge, DA_Class_Gravewarden, etc.) and configure
 * all fields in the editor.
 *
 * WHAT THIS CLASS OWNS
 * ─────────────────────
 * • ClassType:         Which of the 11 classes this asset represents
 * • StatGrowthProfile: S/A/B/C/D grade per stat (from GDD § 5.4)
 * • Nodes:             The 8 skill nodes that make up this class's tree
 * • RecommendedWeapons:Which weapons this class uses most effectively
 *
 * STAT GROWTH (GDD § 5.4)
 * ────────────────────────
 * When a character of this class levels up, VProtagonist/VCompanion calls
 * ApplyStatGrowth() which adds the grade-appropriate flat amount per stat.
 * This replaces the stub in VBaseCharacter::ApplyStatGrowth().
 *
 * Growth amounts are defined in VGameConstants.h (StatGrowth_HP_S, etc.).
 *
 * SKILL TREE STRUCTURE (GDD § 5.3)
 * ──────────────────────────────────
 * Each class tree has exactly 8 nodes across 5 tiers:
 *   Tier 1–3: Standard nodes (3–4 total, SPCost 1–2 each)
 *   Tier 4:   One Signature skill (SPCost 3, MinLevel 16)
 *   Tier 5:   One Forbidden Technique (SPCost 5, MinLevel 25)
 * Full class tree costs 28 SP total (GDD § 5.3).
 *
 * The Nodes array here defines the AVAILABLE nodes. Per-character tracking
 * of which nodes are UNLOCKED lives in UVSkillTree (held by the character).
 *
 * GDD reference:       § 5.3 — Skill Points, § 5.4 — Stat Growth
 * ARCHITECTURE.md ref: § 4 — VClassBase spec
 */
UCLASS(BlueprintType)
class VGAME_API UVClassBase : public UDataAsset
{
	GENERATED_BODY()

public:

	// ─────────────────────────────────────────────────────────────────────
	// IDENTITY
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Which of the 11 classes this DataAsset represents.
	 * Used by VProtagonist and VCompanion to apply class-specific logic
	 * (e.g. class mastery bonus at Level 20 targets this class's primary stat).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	EVClassType ClassType = EVClassType::Ruinedge;

	/**
	 * The name displayed in the class selection screen and HUD tooltip.
	 * Localization-ready. Example: "Ruinedge"
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText ClassDisplayName;

	/**
	 * Short flavor description shown on the class selection screen.
	 * Should convey the class's role and fantasy in 1–2 sentences.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
	FText ClassDescription;


	// ─────────────────────────────────────────────────────────────────────
	// STAT GROWTH
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Per-stat growth grades for this class (S / A / B / C / D).
	 * Set these in the editor to match GDD § 5.4.
	 *
	 * Example for Ruinedge (from GDD):
	 *   HP=A, MP=C, ATK=S, DEF=C, SPD=B, MAG=D, RES=C
	 *
	 * ApplyStatGrowth() converts these grades to flat per-level numbers
	 * using the lookup table in GetStatGrowthForGrade().
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat Growth")
	FVStatGrowthProfile StatGrowthProfile;


	// ─────────────────────────────────────────────────────────────────────
	// SKILL TREE NODES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * The 8 skill nodes that define this class's skill tree.
	 * Assign UVSkillNode DataAsset references here in the editor.
	 *
	 * Expected layout (Tier → quantity):
	 *   Tier 1: 2 nodes | Tier 2: 2 nodes | Tier 3: 2 nodes
	 *   Tier 4: 1 Signature | Tier 5: 1 Forbidden
	 *
	 * IMPORTANT: All 8 nodes must have unique NodeIDs.
	 * The Tier 4 node must have NodeType == Signature.
	 * The Tier 5 node must have NodeType == Forbidden.
	 * Run ValidateNodeSetup() in BeginPlay to catch configuration errors.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Tree")
	TArray<TObjectPtr<UVSkillNode>> Nodes;


	// ─────────────────────────────────────────────────────────────────────
	// COMBAT CAPABILITIES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Whether characters of this class can execute a Parry (QTE sequence).
	 *
	 * Parry-capable classes: Ruinedge, Mirrorclad, Resonance Blade.
	 * All other classes can only Guard (damage reduction) or Dodge (Quick Action).
	 *
	 * This flag is read once when a character's class is assigned and cached on
	 * UVGuardParrySystem via SetCanParry().  Enemies always have this false —
	 * VGuardParrySystem is attached to enemies for Guard only.
	 *
	 * GDD reference: § 3.1 — Reaction Action Economy
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat Capabilities")
	bool bCanParry = false;


	// ─────────────────────────────────────────────────────────────────────
	// WEAPONS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Weapon types this class is designed to use.
	 * Shown on the class selection screen as recommendations.
	 * Does NOT restrict which weapons the character can equip — it's guidance only.
	 *
	 * Example for Ruinedge: { Longsword, Greatsword, WarHammer }
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	TArray<EVWeaponType> RecommendedWeapons;


	// ─────────────────────────────────────────────────────────────────────
	// STAT GROWTH — RUNTIME
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Add the per-level stat growth for this class to the provided stats struct.
	 * Call this from VProtagonist::ApplyStatGrowth() and VCompanion::ApplyStatGrowth()
	 * inside LevelUp().
	 *
	 * Each grade maps to a flat per-level addition (from VGameConstants.h):
	 *   HP:  S=+40, A=+30, B=+22, C=+15, D=+8
	 *   MP:  S=+20, A=+15, B=+10, C=+7,  D=+3
	 *   ATK/DEF/SPD/MAG/RES:  S=+8, A=+6, B=+4, C=+3, D=+1
	 *
	 * @param InOutStats  The character's base stats struct, modified in place.
	 *                    MaxHP and MaxMP are increased; CurrentHP/MP are also
	 *                    bumped by the same amount so the level-up feels good.
	 */
	UFUNCTION(BlueprintCallable, Category = "Class")
	void ApplyStatGrowth(FVCharacterStats& InOutStats) const;

	/**
	 * Returns the flat per-level stat growth amount for the given grade.
	 * bIsHP and bIsMP select which lookup table to use — HP and MP have
	 * larger absolute values than combat stats.
	 *
	 * @param Grade  The growth grade (S/A/B/C/D).
	 * @param bIsHP  True when computing HP growth (uses StatGrowth_HP_* constants).
	 * @param bIsMP  True when computing MP growth (uses StatGrowth_MP_* constants).
	 * @return       Flat amount to add to the stat per level-up.
	 */
	UFUNCTION(BlueprintPure, Category = "Class")
	static float GetStatGrowthForGrade(EVStatGrowthGrade Grade, bool bIsHP, bool bIsMP);


	// ─────────────────────────────────────────────────────────────────────
	// SKILL TREE QUERIES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Return a pointer to a node by its NodeID, or nullptr if not found.
	 * VSkillTree uses this to resolve prerequisite chains without searching
	 * the whole array itself.
	 *
	 * @param NodeID  The unique identifier to look up.
	 * @return        The matching UVSkillNode, or nullptr.
	 */
	UFUNCTION(BlueprintPure, Category = "Class")
	UVSkillNode* GetNodeByID(FName NodeID) const;

	/**
	 * Returns the total SP cost to unlock every node in this class's tree.
	 * Should equal 28 SP for a fully configured class (GDD § 5.3).
	 * Use this in editor validation to catch misconfigured trees.
	 */
	UFUNCTION(BlueprintPure, Category = "Class")
	int32 GetTotalTreeSPCost() const;

	/**
	 * Validate that the Nodes array is correctly configured.
	 * Logs errors for: missing nodes, duplicate NodeIDs, wrong node types at
	 * tier 4/5, and missing Signature / Forbidden nodes.
	 *
	 * Call this from BeginPlay in a development build to catch data errors early.
	 * Returns true if everything is valid.
	 */
	UFUNCTION(BlueprintCallable, Category = "Class")
	bool ValidateNodeSetup() const;


	// ─────────────────────────────────────────────────────────────────────
	// CLASS MASTERY (GDD § 5.2 — Level 20 unlock)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * The stat that receives the Class Mastery bonus at Level 20.
	 * Ruinedge: ATK | Gravewarden: DEF | Loomcaster: MAG | Veilthread: SPD, etc.
	 *
	 * GetStatWithModifiers() in AVBaseCharacter checks Level >= 20 and applies
	 * ValdruunConstants::ClassMasteryStatBonus (+15%) to this stat.
	 * Set this to match the class's S-grade stat.
	 *
	 * Phase 4 TODO: wire this into AVBaseCharacter::GetStatWithModifiers()
	 * once the character holds a TObjectPtr<UVClassBase> reference.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class Mastery")
	EVStatGrowthGrade MasteryPrimaryStat = EVStatGrowthGrade::S;
};
