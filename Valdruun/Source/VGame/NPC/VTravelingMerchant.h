#pragma once

#include "CoreMinimal.h"
#include "NPC/VNPCCharacter.h"    // AVNPCCharacter — base class
#include "VTravelingMerchant.generated.h"

// Forward declarations — full includes in .cpp.
class UVShopkeeperComponent;


// =============================================================================
// TRAVELING MERCHANT — FETTLEWICK
// =============================================================================

/**
 * AVTravelingMerchant
 *
 * A specialised AVNPCCharacter subclass representing Fettlewick, the only
 * traveling merchant in Valdruun. Fettlewick moves between cities on a
 * chapter-by-chapter schedule, appearing in one city per chapter.
 *
 * WHO IS FETTLEWICK
 * ──────────────────
 * Fettlewick is a cheerful Luminae Fae merchant who has spent decades
 * circumnavigating Valdruun. He is not affiliated with The Unveiled, though
 * he knows everyone. He sells rare items the player can't find anywhere else:
 * legendary material fragments, Resonance Disc shard components, and unique
 * curiosities. His prices are always 20% above standard (FettlewickPricePremium).
 *
 * CHAPTER APPEARANCE SCHEDULE
 * ────────────────────────────
 * Fettlewick appears in exactly one city per chapter. He is in the same spot
 * in that city every day (no daily schedule — he camps at the main square).
 * ChapterCitySchedule maps chapter index → city ID.
 *
 * Default GDD schedule (from § 7 — Fettlewick):
 *   Chapter 0 (Prologue): not present
 *   Chapter 1: Firstaria
 *   Chapter 2: Traderna
 *   Chapter 3: Irongate
 *   Chapter 4: Dawnmere
 *   Chapter 5: Cloudfall
 *   Chapter 6: Scorchwall
 *   Chapter 7: Duskfall
 *   Finale:    Fraterna (final appearance)
 *
 * PRICE PREMIUM
 * ─────────────
 * CalculateSellPrice() overrides the base implementation in VShopkeeperComponent.
 * It multiplies the standing-adjusted price by FettlewickPricePremium (1.20).
 * This makes Fettlewick expensive but worth it for exclusive stock.
 *
 * SHOP COMPONENT
 * ──────────────
 * The Blueprint subclass creates a VShopkeeperComponent and assigns it to
 * ShopkeeperComp. C++ calls it when the player interacts to open the shop.
 * FettlewickInventoryIDs is assigned in the editor (rare rotating stock).
 *
 * GDD reference: § 7 — Fettlewick, traveling merchant
 * Phase 26 — NPC System
 */
UCLASS(BlueprintType, Blueprintable)
class VALDRUUN_API AVTravelingMerchant : public AVNPCCharacter
{
    GENERATED_BODY()

public:

    AVTravelingMerchant();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Chapter → city schedule for Fettlewick.
     * Key = chapter index (0-based, matching VGameFlowManager).
     * Value = FName city ID (VCityIDs namespace).
     *
     * Assign in the editor on the BP_Fettlewick Blueprint.
     * Default schedule is listed in the class doc above.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fettlewick")
    TMap<int32, FName> ChapterCitySchedule;

    /**
     * The item IDs in Fettlewick's rotating rare shop.
     * Assigned in editor. These are available in all cities Fettlewick visits.
     * Phase 48 TODO: randomise a subset per chapter visit for replayability.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fettlewick")
    TArray<FName> FettlewickInventoryIDs;

    /**
     * Reference to the VShopkeeperComponent created by the Blueprint subclass.
     * Set via the Blueprint's BeginPlay or the component creation event.
     * C++ uses this to call GetFilteredInventory() and route transactions.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Fettlewick")
    TObjectPtr<UVShopkeeperComponent> ShopkeeperComp;


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER SCHEDULE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the city where Fettlewick appears in the given chapter.
     * Returns NAME_None if Fettlewick is not present in that chapter.
     *
     * @param ChapterIndex  The 0-based chapter index.
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    FName GetCityForChapter(int32 ChapterIndex) const;

    /**
     * Returns true if Fettlewick is present in the given city in the current chapter.
     * AVNPCCharacter::CanInteract() calls this to gate the interaction prompt.
     *
     * @param CityID  The city to check (VCityIDs namespace).
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    bool IsInCity(FName CityID) const;

    /**
     * Returns true if Fettlewick is present in ANY city in the current chapter.
     * Used by future achievement and quest checks.
     */
    UFUNCTION(BlueprintPure, Category = "Fettlewick")
    bool IsActiveThisChapter() const;


    // ─────────────────────────────────────────────────────────────────────
    // INTERACTION OVERRIDE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Override CanInteract to also check IsInCity().
     * Fettlewick is only interactable when the player is in his current chapter city.
     */
    virtual bool CanInteract_Implementation(AActor* Interactor) const override;

    /**
     * Returns "Browse Fettlewick's Wares" as the interaction prompt.
     * (Overrides AVNPCCharacter's "Talk to [Name]" default.)
     */
    virtual FText GetInteractPromptText_Implementation() const override;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when Fettlewick arrives in a new city (chapter transition).
     * Blueprint plays the arrival dialogue and any special entrance animation.
     *
     * @param NewCity  The city Fettlewick has arrived in.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fettlewick")
    void OnFettlewickArrived(FName NewCity);

    /**
     * Fired when Fettlewick leaves a city (next chapter transition).
     * Blueprint can play a departure quip.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Fettlewick")
    void OnFettlewickDeparted(FName OldCity);


private:

    /**
     * The city Fettlewick is currently stationed in this chapter.
     * Determined from ChapterCitySchedule on chapter transition.
     * NAME_None = not present this chapter.
     */
    FName CurrentCityThisChapter = NAME_None;

    /**
     * Bound to VGameFlowManager::OnChapterTransition.
     * Updates CurrentCityThisChapter, fires arrival/departure events.
     */
    UFUNCTION()
    void HandleChapterTransition(int32 NewChapter, FName DestLevelName);
};
