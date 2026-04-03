#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"   // EVRaceType, EVHalfRaceType, EVClassType, EVWeaponType
#include "VCharacterCreationManager.generated.h"

// Forward declarations
class AVProtagonist;
class UVCityStanding;
class UVQuestManager;


// =============================================================================
// EVCreationScreen
// =============================================================================

/**
 * EVCreationScreen
 *
 * The six creation screens shown in sequence during character creation
 * (triggered at the end of Quest 3 — Elder Bram's Secret).
 * VCharacterCreationManager tracks which screen is currently active.
 *
 * GDD reference: § 7 — Character Creation, six-screen flow
 */
UENUM(BlueprintType)
enum class EVCreationScreen : uint8
{
    /** Screen 1 — Choose from 8 playable races. */
    Race      UMETA(DisplayName = "Race Selection"),

    /**
     * Screen 2 — Review and confirm the half-race variant of the chosen race.
     * Each race has exactly one half-race (e.g. Rimvael → Frostkin).
     * The half-race variant is auto-determined from the race choice; this screen
     * shows its passive ability so the player can go Back if desired.
     */
    HalfRace  UMETA(DisplayName = "Half-Race Confirmation"),

    /** Screen 3 — Enter the protagonist's name (free text, max CharacterCreationNameMaxLength). */
    Name      UMETA(DisplayName = "Name Entry"),

    /** Screen 4 — Choose from 11 playable classes with progression preview. */
    Class     UMETA(DisplayName = "Class Selection"),

    /** Screen 5 — Choose a starting weapon; class-recommended weapons highlighted. */
    Weapon    UMETA(DisplayName = "Weapon Selection"),

    /** Screen 6 — Choose an origin background that sets opening reputation bonuses. */
    Origin    UMETA(DisplayName = "Origin Selection"),

    /** All six screens complete — FinalizeCreation() has been called. */
    Complete  UMETA(DisplayName = "Complete")
};


// =============================================================================
// FVCreationDraft
// =============================================================================

/**
 * FVCreationDraft
 *
 * Holds all pending character creation choices before they are committed to
 * AVProtagonist via VCharacterCreationManager::FinalizeCreation().
 *
 * Choices with defaults (Race, Class, Weapon) track an explicit selection flag
 * so CanProceedFromCurrentScreen() can distinguish "player hasn't chosen yet"
 * from "player left the default."
 */
USTRUCT(BlueprintType)
struct FVCreationDraft
{
    GENERATED_BODY()

    // ── SCREEN 1: RACE ──────────────────────────────────────────────────

    /** Chosen primary race. Defaults to Rimvael; not valid until bRaceChosen is true. */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    EVRaceType PrimaryRace = EVRaceType::Rimvael;

    /** True once the player has explicitly clicked a race card on Screen 1. */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    bool bRaceChosen = false;

    // ── SCREEN 2: HALF-RACE ─────────────────────────────────────────────

    /**
     * Half-race variant — auto-set from PrimaryRace by SetRaceChoice().
     * Always valid once bRaceChosen is true. Screen 2 is a confirmation screen.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    EVHalfRaceType HalfRaceVariant = EVHalfRaceType::Frostkin;

    // ── SCREEN 3: NAME ──────────────────────────────────────────────────

    /**
     * Protagonist name entered on Screen 3.
     * Valid when Len() >= 1 (see CharacterCreationNameMaxLength for upper bound).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    FString CharacterName;

    // ── SCREEN 4: CLASS ─────────────────────────────────────────────────

    /** Chosen class. Defaults to Ruinedge; not valid until bClassChosen is true. */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    EVClassType ChosenClass = EVClassType::Ruinedge;

    /** True once the player has explicitly clicked a class card on Screen 4. */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    bool bClassChosen = false;

    // ── SCREEN 5: WEAPON ────────────────────────────────────────────────

    /** Chosen starting weapon. Defaults to Longsword; not valid until bWeaponChosen is true. */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    EVWeaponType ChosenWeapon = EVWeaponType::Longsword;

    /** True once the player has explicitly selected a weapon on Screen 5. */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    bool bWeaponChosen = false;

    // ── SCREEN 6: ORIGIN ────────────────────────────────────────────────

    /**
     * Chosen origin index (0–3). -1 = no selection yet.
     *   0 = "Selmyran local"   → Selmyra Standing +5
     *   1 = "Traveling scholar" → Unveiled Rank +1 tier
     *   2 = "Ferakhul trader"  → Ferakhul Standing +5
     *   3 = "Former Maren agent" → Maren Tidal Court access flag
     *
     * See VOriginSelectWidget.h for full FVOriginChoiceData definitions.
     * See VGameConstants::CharacterCreationOriginCount for the count (4).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Draft")
    int32 OriginChoice = -1;
};


// =============================================================================
// UVCharacterCreationManager
// =============================================================================

/**
 * UVCharacterCreationManager
 *
 * Game instance subsystem that orchestrates the six-screen character creation flow.
 * Triggered at the end of Quest 3 ("Elder Bram's Secret") when the Resonance Disc
 * responds to the shadow protagonist — exactly the moment described in GDD § 6.
 *
 * FLOW
 * ────
 * 1. Something (Elder Bram's dialogue Blueprint, VDialogueManager::OnDialogueEnded)
 *    calls BeginCreation(AVProtagonist*).
 * 2. VCharacterCreationWidget opens and binds to OnScreenChanged.
 * 3. Player navigates six screens; each sub-widget calls Set*Choice() on this manager.
 * 4. AdvanceScreen() guards with CanProceedFromCurrentScreen() — cannot proceed without
 *    a valid choice on the current screen.
 * 5. After Screen 6, FinalizeCreation() is called:
 *    - Applies all draft choices to AVProtagonist
 *    - Calls AVProtagonist::ResolveFromShadow() (12-frame / 0.4s visual transition)
 *    - Applies origin bonuses via VCityStanding and VQuestManager
 *    - Fires OnCreationComplete
 * 6. OnCreationComplete → VGameFlowManager resumes story, triggers Elder Bram's
 *    post-creation dialogue.
 *
 * RACE → HALF-RACE MAPPING (GDD § 7, fixed one-to-one)
 * ─────────────────────────────────────────────────────
 *   Rimvael    → Frostkin      Aethori → Galeborn    Maren  → Tidesoul
 *   Embral     → Ashblood      Dwarf   → Stonemarked  LuminaeFae → Glimmerborn
 *   Umbrel     → Veilborn      Ferali  → Wildheart
 *
 * GDD reference: § 7 — Character creation six-screen flow; § 6 — Shadow protagonist
 * Phase 31 — Character Creation Screen
 */
UCLASS()
class VALDRUUN_API UVCharacterCreationManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // FLOW CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begins the character creation flow.
     * Resets draft, caches protagonist reference, transitions to the Race screen,
     * and fires OnCreationStarted so VCharacterCreationWidget can open.
     *
     * @param InProtagonist  The protagonist actor that will receive the final choices.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void BeginCreation(AVProtagonist* InProtagonist);

    /**
     * Advances to the next creation screen if the current screen is complete.
     * Calls CanProceedFromCurrentScreen() — no-ops (with a warning) if incomplete.
     * Fires OnScreenChanged with the new screen on success.
     * Calls FinalizeCreation() when advancing past the final screen (Origin).
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void AdvanceScreen();

    /**
     * Returns to the previous creation screen.
     * Cannot go back from Screen 1 (Race) — no-op with a Verbose log.
     * Fires OnScreenChanged with the previous screen.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void GoBackScreen();

    /**
     * Returns true if the current screen's required choice has been made.
     * Used by AdvanceScreen() and by the Next button widget to enable/disable itself.
     *
     * Per-screen rules:
     *   Race      — bRaceChosen == true
     *   HalfRace  — always true (auto-determined from race)
     *   Name      — CharacterName.Len() >= 1
     *   Class     — bClassChosen == true
     *   Weapon    — bWeaponChosen == true
     *   Origin    — OriginChoice in [0, CharacterCreationOriginCount)
     */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    bool CanProceedFromCurrentScreen() const;

    /**
     * Returns true while a creation flow is active (BeginCreation called,
     * FinalizeCreation not yet complete).
     */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    bool IsCreationActive() const { return bCreationActive; }

    /** Returns the screen currently being shown. */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    EVCreationScreen GetCurrentScreen() const { return CurrentScreen; }

    /** Returns a read-only copy of the current draft choices for Blueprint display. */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    const FVCreationDraft& GetCurrentDraft() const { return Draft; }


    // ─────────────────────────────────────────────────────────────────────
    // CHOICE SETTERS (called by sub-widgets as player makes selections)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Records the player's race selection and auto-determines the half-race variant.
     * Sets bRaceChosen = true and fires OnDraftUpdated.
     * Also fires OnHalfRaceAutoSelected so VRaceSelectWidget can show the variant details.
     *
     * @param Race  The race the player clicked on Screen 1.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void SetRaceChoice(EVRaceType Race);

    /**
     * Records the player's name entry from Screen 3's text field.
     * Name is trimmed of leading/trailing whitespace. Does NOT fire OnDraftUpdated
     * on every keystroke — Blueprint should call this on text commit (Enter / focus lost).
     *
     * @param Name  The protagonist name text.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void SetName(const FString& Name);

    /**
     * Records the player's class choice. Sets bClassChosen = true. Fires OnDraftUpdated.
     *
     * @param Class  The class the player clicked on Screen 4.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void SetClassChoice(EVClassType Class);

    /**
     * Records the player's weapon choice. Sets bWeaponChosen = true. Fires OnDraftUpdated.
     *
     * @param Weapon  The weapon the player clicked on Screen 5.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void SetWeaponChoice(EVWeaponType Weapon);

    /**
     * Records the player's origin choice (0–3). Fires OnDraftUpdated.
     * Index must be in [0, CharacterCreationOriginCount) — logs a warning and ignores
     * out-of-range values.
     *
     * @param Index  0=Selmyran local, 1=Traveling scholar, 2=Ferakhul trader, 3=Maren agent.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Creation")
    void SetOriginChoice(int32 Index);


    // ─────────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the half-race type that corresponds to the given primary race.
     * Mapping is fixed per GDD § 7 (one half-race per race, no player choice).
     * Static so VRaceSelectWidget can call it without a manager reference.
     *
     * @param Race  Primary race to look up.
     * @return      Corresponding half-race variant enum value.
     */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    static EVHalfRaceType GetHalfRaceForRace(EVRaceType Race);

    /**
     * Returns the EVCreationScreen that comes before the given one.
     * Returns Race when called with Race (cannot go before the first screen).
     */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    static EVCreationScreen GetPreviousScreen(EVCreationScreen Screen);

    /**
     * Returns the EVCreationScreen that comes after the given one.
     * Returns Complete when called with Origin.
     */
    UFUNCTION(BlueprintPure, Category = "Character Creation")
    static EVCreationScreen GetNextScreen(EVCreationScreen Screen);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when BeginCreation() is called. VCharacterCreationWidget opens on this event.
     * Blueprint creates and AddToViewports the creation widget at CharacterCreationWidgetZOrder.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnCreationStarted);
    UPROPERTY(BlueprintAssignable, Category = "Character Creation")
    FVOnCreationStarted OnCreationStarted;

    /**
     * Fired when the active screen changes (AdvanceScreen / GoBackScreen).
     * VCharacterCreationWidget binds this to show/hide sub-widget panels.
     *
     * @param NewScreen  The screen that is now active.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnScreenChanged, EVCreationScreen, NewScreen);
    UPROPERTY(BlueprintAssignable, Category = "Character Creation")
    FVOnScreenChanged OnScreenChanged;

    /**
     * Fired whenever any draft field is updated (race, name, class, weapon, origin).
     * VCreationPreviewWidget binds this to refresh the live preview panel.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnDraftUpdated);
    UPROPERTY(BlueprintAssignable, Category = "Character Creation")
    FVOnDraftUpdated OnDraftUpdated;

    /**
     * Fired from SetRaceChoice() after the half-race is auto-determined.
     * VRaceSelectWidget binds this to prepare the Screen 2 confirmation panel.
     *
     * @param HalfRace  The automatically selected half-race variant.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnHalfRaceAutoSelected, EVHalfRaceType, HalfRace);
    UPROPERTY(BlueprintAssignable, Category = "Character Creation")
    FVOnHalfRaceAutoSelected OnHalfRaceAutoSelected;

    /**
     * Fired when FinalizeCreation() successfully applies all choices to the protagonist.
     * VGameFlowManager binds this to resume the story and trigger Elder Bram's
     * post-creation dialogue (Quest 3 continuation).
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnCreationComplete);
    UPROPERTY(BlueprintAssignable, Category = "Character Creation")
    FVOnCreationComplete OnCreationComplete;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** All pending creation choices — committed to protagonist in FinalizeCreation(). */
    FVCreationDraft Draft;

    /** Which creation screen the player is currently on. */
    EVCreationScreen CurrentScreen = EVCreationScreen::Race;

    /** True while a creation session is in progress. */
    bool bCreationActive = false;

    /** The protagonist actor that will receive the finalized creation choices. */
    UPROPERTY()
    TObjectPtr<AVProtagonist> CachedProtagonist;

    /** Cached VCityStanding for applying origin reputation bonuses. */
    UPROPERTY()
    TObjectPtr<UVCityStanding> CachedCityStanding;

    /** Cached VQuestManager for setting origin flags and completing Quest 3 creation trigger. */
    UPROPERTY()
    TObjectPtr<UVQuestManager> CachedQuestManager;


    // ─────────────────────────────────────────────────────────────────────
    // FINALIZE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Commits all draft choices to AVProtagonist and applies origin bonuses.
     * Called automatically by AdvanceScreen() when advancing past the Origin screen.
     *
     * Steps:
     *   1. Set protagonist name, race, class, weapon, origin
     *   2. Call AVProtagonist::ResolveFromShadow() — triggers 12-frame visual transition
     *   3. Apply origin bonus (standing change or access flag via VCityStanding/VQuestManager)
     *   4. Mark bCreationComplete on protagonist
     *   5. Broadcast OnCreationComplete
     */
    void FinalizeCreation();

    /**
     * Applies the origin standing bonus based on Draft.OriginChoice.
     *   0 — Selmyran local:     VCityStanding Selmyra +OriginReputationBonus
     *   1 — Traveling scholar:  sets Quest flag "Origin_Scholar" = 1 (VGuildPost reads on init)
     *   2 — Ferakhul trader:    VCityStanding Ferakhul +OriginReputationBonus
     *   3 — Former Maren agent: sets Quest flag "MarenTidalCourt_Access" = 1
     */
    void ApplyOriginBonus();
};
