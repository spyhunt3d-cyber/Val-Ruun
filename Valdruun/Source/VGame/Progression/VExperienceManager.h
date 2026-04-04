#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VLevelUpData.h"           // FVLevelUpResult, EVXPSourceType, UVLevelUpData
#include "VExperienceManager.generated.h"

// Forward-declare to avoid large header pulls into this header.
class AVBaseCharacter;
class UVLevelUpWidget;

/**
 * UVExperienceManager
 *
 * A UGameInstanceSubsystem that is the single entry point for all XP grants.
 * It distributes XP between the protagonist and companions, detects level-ups,
 * and queues VLevelUpWidget display for each character that leveled up.
 *
 * ──────────────────────────────────────────────────────────────────────────
 * XP DISTRIBUTION  (GDD § 5.1)
 * ──────────────────────────────────────────────────────────────────────────
 * All callers use GrantXP(BaseXP, SourceType) — never call AddXP() directly
 * from outside code when distributing a combat/quest/exploration reward.
 *
 *   Protagonist:        BaseXP  (100% — always active)
 *   Active companions:  BaseXP  (100% — via VCompanionManager::GrantXPToAll)
 *   Benched companions: BaseXP × ValdruunConstants::BenchXPMultiplier (100% — same as active)
 *
 * ──────────────────────────────────────────────────────────────────────────
 * CHARACTER REGISTRY
 * ──────────────────────────────────────────────────────────────────────────
 * Characters must call RegisterCharacter() at BeginPlay so VExperienceManager
 * can call AddXP() on them when XP is distributed. Call UnregisterCharacter()
 * from EndPlay to prevent stale pointer access.
 *
 *   Protagonist: RegisterCharacter(FName("Protagonist"), this, ...)
 *   Companions:  RegisterCharacter(CompanionID, this, ...)
 *
 * ──────────────────────────────────────────────────────────────────────────
 * LEVEL-UP DISPLAY FLOW
 * ──────────────────────────────────────────────────────────────────────────
 * When AddXP() triggers a LevelUp(), VExperienceManager:
 *   1. Computes the stat delta (before/after snapshot of BaseStats).
 *   2. Calculates SP awarded and landmark bonus text.
 *   3. Builds a FVLevelUpResult and enqueues it.
 *   4. If no widget is showing, immediately shows VLevelUpWidget for this result.
 *   5. When the player presses Continue, the widget calls NotifyLevelUpDismissed().
 *   6. The next queued result is shown (if any), or bDisplayingLevelUp clears.
 *
 * ──────────────────────────────────────────────────────────────────────────
 * SETUP REQUIRED (Blueprint subclass)
 * ──────────────────────────────────────────────────────────────────────────
 * Create a Blueprint subclass of UVExperienceManager. In its class defaults, assign:
 *   • LevelUpWidgetClass  — the BP_LevelUpWidget Blueprint class
 *   • LevelUpDataAssets   — one UVLevelUpData asset per class (up to 11)
 * This mirrors the setup pattern used by UVCinematicManager.
 *
 * GDD reference:       § 5.1 — Leveling & XP
 *                      § 5.2 — Landmark Level Bonuses
 *                      § 5.3 — Skill Points
 */
UCLASS()
class VGAME_API UVExperienceManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Binds HandleCompanionXPGranted to VCompanionManager::OnCompanionXPGranted
     * so companion actors receive AddXP() calls when XP is distributed.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds delegates and removes any active widget from the viewport.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // CHARACTER REGISTRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a character actor so VExperienceManager can give it XP.
     *
     * The protagonist always registers as FName("Protagonist").
     * Companions register with their CompanionID from VCompanionData.
     * Call this from AVProtagonist::BeginPlay() and AVCompanion::BeginPlay().
     *
     * @param CharacterID  Stable FName identifier. Must be unique per character.
     * @param Character    Pointer to the character actor (stored as a weak reference).
     * @param DisplayName  Human-readable name for the level-up widget header.
     */
    UFUNCTION(BlueprintCallable, Category = "Experience")
    void RegisterCharacter(FName CharacterID, AVBaseCharacter* Character, FText DisplayName);

    /**
     * Remove a character from the registry when it is destroyed or despawned.
     * Call this from AVProtagonist::EndPlay() and AVCompanion::EndPlay().
     *
     * @param CharacterID  The ID used at RegisterCharacter() time.
     */
    UFUNCTION(BlueprintCallable, Category = "Experience")
    void UnregisterCharacter(FName CharacterID);


    // ─────────────────────────────────────────────────────────────────────
    // XP DISTRIBUTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The single entry point for all XP grants.
     *
     * Distributes BaseXP to:
     *   • Protagonist  — BaseXP (100%, always active)
     *   • Active companions  — BaseXP (100%, via VCompanionManager::GrantXPToAll)
     *   • Benched companions — BaseXP × BenchXPMultiplier (100%, same as active)
     *
     * If any character levels up, a FVLevelUpResult is queued and VLevelUpWidget
     * will display it. The protagonist's result is processed first.
     *
     * CALLERS:
     *   VEnemyCharacter::Die()  → EVXPSourceType::Combat
     *   VQuestManager           → EVXPSourceType::Quest
     *   Exploration triggers    → EVXPSourceType::Exploration
     *
     * @param BaseXP      Full XP amount active party members receive.
     * @param SourceType  Where the XP came from (for logging and future bonuses).
     */
    UFUNCTION(BlueprintCallable, Category = "Experience")
    void GrantXP(float BaseXP, EVXPSourceType SourceType);


    // ─────────────────────────────────────────────────────────────────────
    // LEVEL-UP DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by VLevelUpWidget's "Continue" button (via OnContinuePressed()).
     * Removes the active widget and shows the next queued level-up, if any.
     * Sets bDisplayingLevelUp = false when the queue is empty.
     */
    UFUNCTION(BlueprintCallable, Category = "Experience")
    void NotifyLevelUpDismissed();

    /**
     * Returns true while a VLevelUpWidget is being shown.
     * Use this to suppress other HUD popups during level-up display.
     */
    UFUNCTION(BlueprintPure, Category = "Experience")
    bool IsDisplayingLevelUp() const;

    /**
     * Returns the VLevelUpData display asset for the given class type, or nullptr
     * if none is found in LevelUpDataAssets. VLevelUpWidget calls this for styling.
     *
     * @param ClassType  The EVClassType to look up.
     * @return           Matching UVLevelUpData, or nullptr.
     */
    UFUNCTION(BlueprintPure, Category = "Experience")
    UVLevelUpData* GetLevelUpDataForClass(EVClassType ClassType) const;

    /**
     * Returns the registered character actor for the given ID, or nullptr if the
     * actor is not registered or has been garbage collected.
     *
     * Used by VCompanionCardWidget (Phase 19) to read HP/MP/Level from a live actor
     * for the party swap screen display. Returns nullptr for benched companions that
     * have no spawned actor — the caller handles this gracefully.
     *
     * @param CharacterID  The ID used at RegisterCharacter() time.
     *                     Protagonist = FName("Protagonist"); companions = their CompanionID.
     * @return             The live character actor, or nullptr.
     */
    UFUNCTION(BlueprintPure, Category = "Experience")
    AVBaseCharacter* GetRegisteredCharacter(FName CharacterID) const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a level-up result is about to be displayed.
     * The HUD or notification toast system can listen to show a brief banner
     * ("Keth reached Level 8!") before the full widget appears.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLevelUpQueued, const FVLevelUpResult&, Result);

    UPROPERTY(BlueprintAssignable, Category = "Experience")
    FOnLevelUpQueued OnLevelUpQueued;


    // ─────────────────────────────────────────────────────────────────────
    // EDITOR SETUP (set these in the Blueprint subclass defaults)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The VLevelUpWidget Blueprint class to spawn for each level-up display.
     * MUST be set in a Blueprint subclass's class defaults.
     * If null, level-ups are internally tracked and logged but never shown to the player.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TSubclassOf<UVLevelUpWidget> LevelUpWidgetClass;

    /**
     * One UVLevelUpData DataAsset per playable class (up to 11 entries).
     * Assign in the Blueprint subclass editor. Used by VLevelUpWidget for class colors
     * and banner textures. Missing entries are silently tolerated (default styling used).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TArray<TObjectPtr<UVLevelUpData>> LevelUpDataAssets;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * CharacterID → character actor.
     * Weak pointers so this subsystem does not prevent actor garbage collection.
     * Populated by RegisterCharacter() and cleared by UnregisterCharacter().
     */
    UPROPERTY()
    TMap<FName, TWeakObjectPtr<AVBaseCharacter>> CharacterRegistry;

    /**
     * CharacterID → display name for the level-up widget header.
     * Populated alongside CharacterRegistry at RegisterCharacter() time.
     */
    TMap<FName, FText> CharacterDisplayNames;

    /**
     * Level-up results waiting to be shown by VLevelUpWidget.
     * Protagonist result is always enqueued first (processed synchronously in GrantXP).
     * Companion results follow, in the order their OnCompanionXPGranted callbacks fire.
     * Results are displayed one at a time — each dismissed before the next is shown.
     */
    TArray<FVLevelUpResult> PendingLevelUps;

    /**
     * The level-up widget currently displayed on the player's viewport.
     * Null when no level-up is being shown.
     */
    UPROPERTY()
    TObjectPtr<UVLevelUpWidget> ActiveLevelUpWidget;

    /**
     * True while a VLevelUpWidget is shown on screen.
     * Guards against ProcessNextPendingLevelUp() spawning a second widget
     * before the first is dismissed.
     */
    bool bDisplayingLevelUp = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Callback bound to VCompanionManager::OnCompanionXPGranted in Initialize().
     * Finds the companion actor in CharacterRegistry and calls GiveXPToCharacter().
     * VCompanionManager has already applied the bench multiplier to XPAmount.
     *
     * @param CompanionID  The companion that received XP.
     * @param XPAmount     The XP amount (bench-multiplied if benched).
     */
    UFUNCTION()
    void HandleCompanionXPGranted(FName CompanionID, float XPAmount);

    /**
     * Snapshot a character's stats, call AddXP(), then compare to detect a level-up.
     * If the character's Level increased, builds a FVLevelUpResult and enqueues it.
     *
     * @param CharacterID    Registry key.
     * @param Character      Character to give XP.
     * @param Amount         XP amount to grant.
     * @param bIsProtagonist True when granting to the protagonist.
     */
    void GiveXPToCharacter(FName CharacterID, AVBaseCharacter* Character,
                           float Amount, bool bIsProtagonist);

    /**
     * Build a FVLevelUpResult from before/after stat snapshots and push it to
     * PendingLevelUps. Also broadcasts OnLevelUpQueued. If no widget is currently
     * showing, immediately calls ProcessNextPendingLevelUp().
     *
     * @param CharacterID    Registry key.
     * @param OldLevel       Level before AddXP() was called.
     * @param OldStats       Full stats snapshot before AddXP() was called.
     * @param Character      Character actor (for post-AddXP state).
     * @param bIsProtagonist True for the protagonist.
     */
    void BuildAndEnqueueResult(FName CharacterID,
                               int32 OldLevel,
                               const FVCharacterStats& OldStats,
                               AVBaseCharacter* Character,
                               bool bIsProtagonist);

    /**
     * Show VLevelUpWidget for the next result in PendingLevelUps.
     * Does nothing if the queue is empty or LevelUpWidgetClass is not set.
     * On success, sets bDisplayingLevelUp = true.
     */
    void ProcessNextPendingLevelUp();

    /**
     * Sum the Skill Points earned for each level crossed from OldLevel+1 to NewLevel.
     * Formula per level: 2 base + 1 bonus if the level is divisible by 5.
     *
     * @param OldLevel  Level before the XP grant.
     * @param NewLevel  Level after the XP grant.
     * @return          Total SP earned across all gained levels.
     */
    static int32 ComputeTotalSPGained(int32 OldLevel, int32 NewLevel);

    /**
     * Returns the landmark bonus FText for the HIGHEST milestone level crossed
     * between OldLevel and NewLevel. Returns FText::GetEmpty() if no milestone
     * was crossed. Uses UVLevelUpData::GetLandmarkBonusText() for the text.
     *
     * @param OldLevel  Level before the grant.
     * @param NewLevel  Level after the grant.
     * @return          Highest landmark bonus text crossed, or empty FText.
     */
    static FText GetLandmarkTextForRange(int32 OldLevel, int32 NewLevel);
};
