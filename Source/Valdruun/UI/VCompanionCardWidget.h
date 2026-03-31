#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "Companions/VCompanionData.h"
#include "VCompanionCardWidget.generated.h"

// Forward declarations — full headers included in .cpp only.
class UVCompanionDisplayData;
class UVCompanionManager;
class UVApprovalSystem;
class UVQuestManager;
class AVBaseCharacter;


/**
 * EVCompanionCardState
 *
 * The visual state of a companion card in the party swap screen.
 * Controls greying, locked overlays, and available interactions.
 *
 * GDD § 12: "companion roster screen shows all 8 companions with recruit status."
 */
UENUM(BlueprintType)
enum class EVCompanionCardState : uint8
{
    /**
     * Companion is currently in the active party (one of the two slots).
     * Card is fully opaque and highlighted with the active party indicator.
     */
    Active      UMETA(DisplayName = "Active"),

    /**
     * Companion is recruited but sitting on the bench.
     * Card is slightly dimmed (CompanionCardBenchedOpacity) to distinguish
     * from active, but fully interactive — can be swapped in.
     */
    Benched     UMETA(DisplayName = "Benched"),

    /**
     * Companion has not yet been recruited.
     * Card shows a locked overlay with the recruitment zone / chapter hint.
     * Not interactive — cannot be dragged or selected for swap.
     */
    Unrecruited UMETA(DisplayName = "Unrecruited")
};


/**
 * EVPersonalQuestStatus
 *
 * Display status for a companion's personal quest on the party card.
 * Used only by the card widget — the actual quest tracking lives in VQuestManager.
 *
 * GDD § 12: personal quests unlock at Trusted approval tier (61+).
 */
UENUM(BlueprintType)
enum class EVPersonalQuestStatus : uint8
{
    /**
     * Approval is below Trusted tier (< 61).
     * The personal quest slot on the card shows a lock icon with no quest name.
     */
    Locked      UMETA(DisplayName = "Locked"),

    /**
     * Approval reached Trusted tier but the quest hasn't been started yet.
     * Card shows the PersonalQuestTeaser from VCompanionDisplayData.
     */
    Available   UMETA(DisplayName = "Available"),

    /**
     * Quest is active in VQuestManager.
     * Card shows the PersonalQuestName and an "In Progress" indicator.
     */
    InProgress  UMETA(DisplayName = "In Progress"),

    /**
     * Quest has been completed.
     * Card shows the PersonalQuestName with a "Complete" checkmark.
     */
    Complete    UMETA(DisplayName = "Complete")
};


/**
 * UVCompanionCardWidget
 *
 * A self-contained card widget representing one companion in the party swap screen.
 * Displays the companion's portrait, name, race, class, level, weapon,
 * approval tier icon, HP/MP bars, and personal quest status.
 *
 * STATES
 * ──────
 * Each card has a state (EVCompanionCardState) set by VPartySwapWidget
 * when the screen opens and updated when swaps happen.
 *
 * SELECTION
 * ──────────
 * VPartySwapWidget manages selection state. A card becomes "selected" when
 * the player clicks it (button swap path). The parent widget highlights the
 * card via SetSelected(true). Dragging uses UE5's DragDropOperation instead.
 *
 * DISPLAY DATA
 * ─────────────
 * Visual assets (portrait, full body art, background, tier icons, bios) come
 * from UVCompanionDisplayData. Stats (HP/MP, level) are read from the live
 * AVBaseCharacter actor found via the character registry in VExperienceManager,
 * or from a snapshot struct when the character is benched without an active actor.
 *
 * GDD reference:   § 12 — Companion Roster
 * Phase:           19 (Party Swap Screen) — Patch D
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VALDRUUN_API UVCompanionCardWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initialize this card for a specific companion.
     * Must be called by VPartySwapWidget after CreateWidget<> before AddToViewport.
     *
     * Reads all display data from DisplayData asset, queries VApprovalSystem
     * and VQuestManager for live state, and calls RefreshAllDisplay() to push
     * everything to Blueprint.
     *
     * @param InCompanionID      FName key from VCompanionIDs namespace.
     * @param InDisplayData      The display DataAsset for this companion.
     * @param InCardState        Whether this companion is Active, Benched, or Unrecruited.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion Card")
    void InitializeCard(FName InCompanionID,
                        UVCompanionDisplayData* InDisplayData,
                        EVCompanionCardState InCardState);

    /**
     * Update the card's visual state (Active / Benched / Unrecruited) without
     * rebuilding everything. Called by VPartySwapWidget when a swap occurs in
     * the pending state (before confirmation).
     *
     * @param NewState  The new card state.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion Card")
    void SetCardState(EVCompanionCardState NewState);

    /**
     * Mark or unmark this card as "selected" in the button-swap flow.
     * VPartySwapWidget manages which card is selected — a card cannot select itself.
     *
     * @param bSelected  True = draw the selection highlight; false = clear it.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion Card")
    void SetSelected(bool bSelected);


    // ─────────────────────────────────────────────────────────────────────
    // STATE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the CompanionID this card was initialized with. */
    UFUNCTION(BlueprintPure, Category = "Companion Card")
    FName GetCompanionID() const { return CompanionID; }

    /** Returns the current visual state of this card. */
    UFUNCTION(BlueprintPure, Category = "Companion Card")
    EVCompanionCardState GetCardState() const { return CardState; }

    /** Returns true if this card is currently in the selected state. */
    UFUNCTION(BlueprintPure, Category = "Companion Card")
    bool IsSelected() const { return bIsSelected; }

    /**
     * Returns true if this card can participate in a swap.
     * Unrecruited cards cannot be swapped — they are display-only.
     */
    UFUNCTION(BlueprintPure, Category = "Companion Card")
    bool CanBeSwapped() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS — fired by C++, implemented in Blueprint
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called once during InitializeCard after all data is ready.
     * Blueprint should populate all static display elements:
     *   - Portrait texture (use GetCurrentPortraitTexture())
     *   - Full body art
     *   - Card background
     *   - Companion name, race label, class label
     *   - Trait tags
     *   - Approval tier icon (icon only — no tier name, no number)
     *   - Bio text (BioShort; BioFull only if Trusted+)
     *   - Personal quest status panel
     *   - Recruitment zone / chapter hint (Unrecruited cards only)
     *
     * @param DisplayData       The companion's full display asset.
     * @param ApprovalTier      Current approval tier (used to select portrait/bio).
     * @param QuestStatus       Current personal quest status for the quest panel.
     * @param CompanionLevel    Current level of the companion (0 if unrecruited).
     * @param CurrentHP         Current HP (0 if unrecruited or no actor).
     * @param MaxHP             Max HP (0 if unrecruited).
     * @param CurrentMP         Current MP (0 if unrecruited or no actor).
     * @param MaxMP             Max MP (0 if unrecruited).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion Card")
    void OnCardDataReady(UVCompanionDisplayData* DisplayData,
                         EVApprovalTier ApprovalTier,
                         EVPersonalQuestStatus QuestStatus,
                         int32 CompanionLevel,
                         float CurrentHP, float MaxHP,
                         float CurrentMP, float MaxMP);

    /**
     * Called whenever the card state changes (Active/Benched/Unrecruited).
     * Blueprint should update opacity, overlay visibility, and any state indicators.
     *
     * Recommended Blueprint behavior:
     *   Active     → full opacity (1.0), no overlay, green party indicator
     *   Benched    → dimmed opacity (CompanionCardBenchedOpacity = 0.75),
     *                no overlay, no party indicator
     *   Unrecruited → very dimmed (CompanionCardUnrecruitedOpacity = 0.4),
     *                 show lock overlay with recruitment hint text
     *
     * @param NewState  The new card state.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion Card")
    void OnCardStateChanged(EVCompanionCardState NewState);

    /**
     * Called when the selection state changes.
     * Blueprint draws or clears the selection highlight ring.
     *
     * @param bNowSelected  True = draw selection ring; false = remove it.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Companion Card")
    void OnSelectionChanged(bool bNowSelected);

    /**
     * Called when the player clicks this card.
     * VPartySwapWidget listens to this via the OnCardClicked delegate.
     * Blueprint should NOT handle the swap logic here — just fire the event.
     * The swap decision lives entirely in VPartySwapWidget.
     *
     * Blueprint calls NativeOnCardClicked() (see below) which broadcasts the delegate.
     */
    UFUNCTION(BlueprintCallable, Category = "Companion Card")
    void NativeOnCardClicked();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES (listened to by VPartySwapWidget)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when the player clicks this card.
     * VPartySwapWidget binds to this delegate from each card it creates.
     * Passes the CompanionID so the parent widget can identify which card was clicked.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCompanionCardClicked, FName, ClickedCompanionID);

    UPROPERTY(BlueprintAssignable, Category = "Companion Card")
    FOnCompanionCardClicked OnCardClicked;


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY HELPERS (callable from Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the portrait texture appropriate for the current approval tier.
     * Selects "bond" portrait if tier is Bond; "guarded" if Guarded;
     * otherwise "neutral". The exact expression key is determined here so
     * Blueprint only needs to display what it receives.
     */
    UFUNCTION(BlueprintPure, Category = "Companion Card")
    UTexture2D* GetCurrentPortraitTexture() const;

    /**
     * Returns true if the full biography (BioFull) should be shown.
     * Only true at Trusted tier (approval >= 61) or above.
     */
    UFUNCTION(BlueprintPure, Category = "Companion Card")
    bool ShouldShowFullBio() const;

    /**
     * Returns the formatted HP bar fraction (0.0–1.0).
     * Returns 0.0 for unrecruited companions (no HP data available).
     */
    UFUNCTION(BlueprintPure, Category = "Companion Card")
    float GetHPFraction() const;

    /**
     * Returns the formatted MP bar fraction (0.0–1.0).
     * Returns 0.0 for unrecruited companions (no MP data available).
     */
    UFUNCTION(BlueprintPure, Category = "Companion Card")
    float GetMPFraction() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (set during InitializeCard)
    // ─────────────────────────────────────────────────────────────────────

    /** The companion this card represents. Set in InitializeCard(). */
    UPROPERTY()
    FName CompanionID;

    /** The display DataAsset for this companion. Set in InitializeCard(). */
    UPROPERTY()
    TObjectPtr<UVCompanionDisplayData> CachedDisplayData;

    /** Current visual state of this card. Set in InitializeCard(), updated by SetCardState(). */
    UPROPERTY()
    EVCompanionCardState CardState = EVCompanionCardState::Unrecruited;

    /** Whether this card is currently in the "selected" state for button-swap. */
    UPROPERTY()
    bool bIsSelected = false;

    /** Cached approval tier, read during InitializeCard(). */
    UPROPERTY()
    EVApprovalTier CachedApprovalTier = EVApprovalTier::Guarded;

    /** Cached HP fraction (CurrentHP / MaxHP). 0.0 for unrecruited. */
    UPROPERTY()
    float CachedHPFraction = 0.0f;

    /** Cached HP values for GetHPFraction() and OnCardDataReady params. */
    UPROPERTY()
    float CachedCurrentHP = 0.0f;

    UPROPERTY()
    float CachedMaxHP = 0.0f;

    /** Cached MP fraction (CurrentMP / MaxMP). 0.0 for unrecruited. */
    UPROPERTY()
    float CachedMPFraction = 0.0f;

    /** Cached MP values for GetMPFraction() and OnCardDataReady params. */
    UPROPERTY()
    float CachedCurrentMP = 0.0f;

    UPROPERTY()
    float CachedMaxMP = 0.0f;

    /** Cached companion level. 0 for unrecruited. */
    UPROPERTY()
    int32 CachedLevel = 0;

    /** Cached personal quest status. Set during InitializeCard(). */
    UPROPERTY()
    EVPersonalQuestStatus CachedQuestStatus = EVPersonalQuestStatus::Locked;

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Reads VApprovalSystem and returns the current tier for CachedCompanionID.
     * Returns Guarded as a safe default if the subsystem is unavailable.
     */
    EVApprovalTier QueryApprovalTier() const;

    /**
     * Determines the personal quest status by querying VApprovalSystem and VQuestManager.
     * Returns Locked if below Trusted tier, Available/InProgress/Complete otherwise.
     *
     * @param PersonalQuestID  The quest ID from UVCompanionData::PersonalQuestID.
     */
    EVPersonalQuestStatus QueryPersonalQuestStatus(FName PersonalQuestID) const;

    /**
     * Looks up the live AVBaseCharacter actor for this companion via VExperienceManager
     * and caches HP/MP/Level values. Safe to call even if the actor is null
     * (sets cached values to 0 and logs a notice for benched companions with no actor).
     */
    void CacheCharacterStats();
};
