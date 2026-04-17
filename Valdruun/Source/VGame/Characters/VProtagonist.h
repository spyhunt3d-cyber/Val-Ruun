#pragma once

#include "CoreMinimal.h"
#include "VBaseCharacter.h"
#include "VTypes.h"          // EVMasteryStatChoice — for the Lv30 delegate parameter
#include "VProtagonist.generated.h"

// Broadcast when the protagonist reaches Level 30 and must choose a permanent stat bonus.
// Blueprint UI opens the Full Mastery selection screen when this fires.
// The selection is confirmed by calling SetMasteryStatChoice().
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnMasteryChoiceRequired);

// Forward declaration for the half-race basic stat modifier component (Phase 5).
class UVHalfRaceComponent;

// Forward declaration for the underwater movement component (Phase 79).
// Manages eligibility, MaxWalkSpeed scaling, and companion bubble dispatch.
class UVUnderwaterMovementComponent;

// Forward declaration for the full half-race passive logic component (Phase 52).
// Implements all 8 half-race passives with their Phase 1 and Phase 2 logic,
// and tracks bHalfRaceDualActive for the Voryn fight interaction.
class UVHalfRacePassiveManager;

// Forward declaration for the Niagara eye-light particle system.
// Requires the "Niagara" module in Valdruun.Build.cs — see TODO in .cpp.
class UNiagaraComponent;

/**
 * AVProtagonist
 *
 * The player character. Inherits from AVBaseCharacter.
 *
 * Two major responsibilities beyond the base:
 *
 * 1) SHADOW STATE — the protagonist begins as a featureless dark silhouette
 *    (bIsShadow = true). The shadow resolves into their full chosen appearance
 *    at the end of Quest 3 (Elder Bram scene) via ResolveFromShadow().
 *    The shadow look is driven by a Material Parameter Collection (not a separate
 *    mesh) and a Niagara system for the two white eye-lights.
 *
 * 2) CHARACTER CREATION — on resolution, the player sets CharacterName, race,
 *    class, weapon, and an origin choice (OriginChoice 0–3) that sets starting
 *    reputation bonuses with different factions.
 *
 * See ARCHITECTURE.md § 3 (VProtagonist) and GDD § 2 for the full spec.
 */
UCLASS()
class VGAME_API AVProtagonist : public AVBaseCharacter
{
	GENERATED_BODY()

public:

	AVProtagonist();

protected:

	virtual void BeginPlay() override;

	/**
	 * Unregisters the protagonist from VExperienceManager on level unload or actor destroy.
	 * Prevents the character registry from holding a stale pointer.
	 */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Per-frame update used only during the shadow resolution transition.
	 * Disabled at BeginPlay and re-enabled by ResolveFromShadow(); turns itself
	 * off again once the transition completes.
	 */
	virtual void Tick(float DeltaTime) override;


	// ─────────────────────────────────────────────────────────────────────
	// SHADOW STATE
	// ─────────────────────────────────────────────────────────────────────

public:

	/**
	 * True at game start. The character renders as a dark silhouette with
	 * eye-light particles until ResolveFromShadow() is called at the end
	 * of Quest 3. Set false on resolution — never set back to true.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Shadow")
	bool bIsShadow = true;

	/**
	 * The Material Parameter Collection asset that controls the shadow look.
	 * Assign in the editor. The collection should expose a "ShadowIntensity"
	 * scalar parameter (1.0 = full shadow, 0.0 = fully resolved).
	 *
	 * See GDD § 2.2: "Shadow material is a Material Parameter Collection —
	 * not a separate character class. It's a visual layer on VProtagonist."
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shadow")
	TObjectPtr<class UMaterialParameterCollection> ShadowMPC;

	/**
	 * The Niagara particle system for the two white eye-lights.
	 * Assign in the editor. Active while bIsShadow is true,
	 * deactivated once ResolveFromShadow() completes.
	 *
	 * Phase note: Requires "Niagara" in Valdruun.Build.cs (see VProtagonist.cpp TODO).
	 * Particle emission rate = ValdruunConstants::ShadowMoteEmissionRate.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shadow")
	TObjectPtr<UNiagaraComponent> EyeLightComponent;

	/**
	 * Trigger the shadow-to-character transition. Call this when the Quest 3
	 * Elder Bram scene dialogue concludes and character creation completes.
	 *
	 * Starts a timed transition over ValdruunConstants::ShadowResolutionDuration
	 * (0.4 seconds / 12 frames at 30fps) that drives "ShadowIntensity" in
	 * the Material Parameter Collection from 1.0 down to 0.0.
	 * Deactivates the eye-light Niagara system on completion.
	 *
	 * No-op if bIsShadow is already false (cannot resolve twice).
	 */
	UFUNCTION(BlueprintCallable, Category = "Shadow")
	void ResolveFromShadow();

	/**
	 * Called when the shadow transition finishes (ShadowIntensity reaches 0.0).
	 * Implement in Blueprint to play the cinematic beat, resume dialogue,
	 * and update any UI that was waiting for the protagonist to resolve.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Shadow")
	void OnShadowResolved();


	// ─────────────────────────────────────────────────────────────────────
	// CHARACTER CREATION DATA
	// These are set by the character creation screen (Quest 3 trigger).
	// All default to blank/zero — invalid until creation completes.
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * The name the player entered on Screen 3 of character creation.
	 * The narrator speaks this name once in the post-creation cutscene.
	 * Empty until character creation completes.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Creation")
	FString CharacterName;

	/**
	 * The full race chosen on Screen 1 of character creation.
	 * Determines the primary racial passive ability.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Creation")
	EVRaceType PrimaryRace = EVRaceType::Rimvael; // Default shown in picker; not valid until set

	/**
	 * The half-race variant chosen on Screen 2.
	 * At Level 15, the secondary racial passive from this half-race activates.
	 * Managed by VHalfRaceComponent (Phase 5).
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Creation")
	EVHalfRaceType SecondaryRace = EVHalfRaceType::Frostkin; // Default; not valid until set

	/**
	 * The class chosen on Screen 4 of character creation.
	 * Determines skill tree options and stat growth grades (GDD § 5.4).
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Creation")
	EVClassType ChosenClass = EVClassType::Ruinedge; // Default shown in picker; not valid until set

	/**
	 * The starting weapon chosen on Screen 5 of character creation.
	 * Must be one of the class's recommended weapons.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Creation")
	EVWeaponType ChosenWeapon = EVWeaponType::Longsword; // Default; not valid until set

	/**
	 * The origin backstory chosen on Screen 6 of character creation.
	 * Values 0–3 map to different starting reputation bonuses:
	 *   0 = +5 Selmyra Standing
	 *   1 = +5 Unveiled Rank
	 *   2 = +5 Ferakhul Standing
	 *   3 = +5 Maren Contact Access
	 *
	 * -1 = not yet set (before character creation).
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Creation")
	int32 OriginChoice = -1;

	/**
	 * True once character creation has been completed.
	 * Checked by any system that depends on creation data being valid
	 * (dialogue, reputation systems, etc.).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Creation")
	bool bCreationComplete = false;

	/**
	 * The Level 30 permanent stat bonus choice.
	 * Default = None (not yet chosen). Set once via SetMasteryStatChoice().
	 * Persisted through VSaveManager → FVProtagonistSaveData::SelectedMasteryBonus.
	 * Phase 95 — Lv30 Mastery Stat Choice.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Progression")
	EVMasteryStatChoice SelectedMasteryBonus = EVMasteryStatChoice::None;

	/**
	 * Called by the character creation screen to commit all creation choices.
	 * Sets bCreationComplete = true and triggers ResolveFromShadow().
	 *
	 * @param Name      The player-entered name.
	 * @param Race      Full race selection.
	 * @param HalfRace  Half-race variant selection.
	 * @param Class     Class selection.
	 * @param Weapon    Starting weapon selection.
	 * @param Origin    Origin choice index (0–3).
	 */
	UFUNCTION(BlueprintCallable, Category = "Creation")
	void CompleteCharacterCreation(
		const FString& Name,
		EVRaceType     Race,
		EVHalfRaceType HalfRace,
		EVClassType    Class,
		EVWeaponType   Weapon,
		int32          Origin);


	// ─────────────────────────────────────────────────────────────────────
	// LV30 MASTERY STAT CHOICE (Phase 95)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Fires when the protagonist reaches Level 30 for the first time.
	 * Blueprint Full Mastery selection UI binds this and calls SetMasteryStatChoice()
	 * when the player confirms their selection.
	 *
	 * Only fires once per playthrough — if the player has already made their choice
	 * (SelectedMasteryBonus != None), the Level 30 handler is skipped entirely.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Progression")
	FVOnMasteryChoiceRequired OnMasteryChoiceRequired;

	/**
	 * Confirm the player's Level 30 stat bonus selection.
	 *
	 * Called by Blueprint after the player confirms the Full Mastery selection screen.
	 * Applies the permanent bonus to BaseStats, stores the choice in SelectedMasteryBonus,
	 * and logs the selection. Does nothing if a choice has already been applied.
	 *
	 * @param Choice  The stat the player chose to permanently boost.
	 */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void SetMasteryStatChoice(EVMasteryStatChoice Choice);

	/**
	 * Returns the stat choice made at Level 30. EVMasteryStatChoice::None if not yet chosen.
	 * Blueprint uses this to initialise the UI when entering the selection screen.
	 */
	UFUNCTION(BlueprintPure, Category = "Progression")
	EVMasteryStatChoice GetMasteryStatChoice() const { return SelectedMasteryBonus; }


	// ─────────────────────────────────────────────────────────────────────
	// HALF-RACE COMPONENT (Phase 5)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Manages the dual racial passive system — stat modifiers and basic phase tracking.
	 * Primary passive is active from game start (after CompleteCharacterCreation).
	 * Secondary (half-race) passive activates permanently at Level 15.
	 *
	 * This component handles STAT MODIFIERS (ApplyRacialModifiers).
	 * For complex conditional passive logic (immunity, dodge, Voryn interaction),
	 * see HalfRacePassiveManager below.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UVHalfRaceComponent> HalfRaceComponent;

	/**
	 * Implements the full executable logic for all 8 half-race passives.
	 * Phase 1 activates from character creation; Phase 2 activates at Level 15.
	 *
	 * Handles: immunity checks (Frostkin), dodge rolls (Tidesoul), fire bonuses
	 * (Ashblood), DEF-double thresholds (Stonemarked), bonus action grants
	 * (Glimmerborn), once-per-battle abilities (Veilborn), Primal Surge
	 * (Wildheart), and the Voryn dual-passive interaction flag.
	 *
	 * bHalfRaceDualActive is set true when both Phase 1 and Phase 2 are
	 * simultaneously active — VorynAI reads this to determine if copying fails.
	 *
	 * Phase 52 — Half-Race Passive Manager
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UVHalfRacePassiveManager> HalfRacePassiveManager;

	// ─────────────────────────────────────────────────────────────────────
	// UNDERWATER MOVEMENT (Phase 79)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Handles underwater state transitions for the protagonist — eligibility
	 * checking, MaxWalkSpeed scaling, VGameEventDispatcher flag, and the
	 * OnUnderwaterStateChanged delegate. Also reads Tidestone / racial passives
	 * to produce the correct speed multiplier tier.
	 *
	 * Also present on every AVCompanion. VUnderwaterZoneComponent calls
	 * UpdateCompanionUnderwaterEligibility() before dispatching to companions.
	 *
	 * GDD Phase 79 — Underwater Movement & Tidestone System.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UVUnderwaterMovementComponent> UnderwaterMovementComponent;

	/**
	 * Called by VUnderwaterZoneComponent after the protagonist enters water.
	 * Iterates all active-party AVCompanion actors in the world and sets their
	 * VUnderwaterMovementComponent::bForcedEligible = true when this protagonist
	 * has the Tidesoul secondary racial passive active (the "bubble" rule).
	 * Clears bForcedEligible on all companions when Tidesoul is NOT active.
	 *
	 * Uses TActorIterator<AVCompanion> + VCompanionManager::GetActiveParty()
	 * (the established pattern from VOverworldFollowSubsystem / VInnInteractable).
	 */
	UFUNCTION(BlueprintCallable, Category = "Underwater")
	void UpdateCompanionUnderwaterEligibility();


protected:

	// ─────────────────────────────────────────────────────────────────────
	// INTERNAL: SHADOW TRANSITION STATE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * How far through the shadow-to-character transition we are (0.0–1.0).
	 * 0.0 = full shadow; 1.0 = fully resolved.
	 * Advanced in Tick() while bIsResolvingFromShadow is true.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Shadow")
	float ShadowResolutionProgress = 0.0f;

	/** True only during the active shadow transition — enables Tick. */
	bool bIsResolvingFromShadow = false;


	// ─────────────────────────────────────────────────────────────────────
	// OVERRIDES FROM VBASECHARACTER
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Protagonist-specific stat growth using the chosen class's grade table.
	 * Phase 4 TODO: Reads the grade table from VClassBase data assets.
	 */
	virtual void ApplyStatGrowth() override;

	/**
	 * Extends the base landmark bonus handler to activate the half-race
	 * secondary passive at Level 15 (per GDD § 5.2).
	 * Calls Super::ApplyLandmarkBonus() first so base bonuses still fire.
	 */
	virtual void ApplyLandmarkBonus(int32 NewLevel) override;
};
