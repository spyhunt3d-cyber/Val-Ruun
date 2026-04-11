#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "VRadialMenuWidget.generated.h"

// ─── Forward Declarations ────────────────────────────────────────────────────

class UVHotbarComponent;

/**
 * FVRadialSector
 *
 * Data for one sector of the 8-way radial quick-select overlay.
 *
 * Sectors 0–3: skill hotbar slots
 * Sectors 4–5: item hotbar slots
 * Sector 6:    weapon swap (activates primary ↔ secondary swap)
 * Sector 7:    cancel / close (triggered when stick magnitude < 0.3)
 *
 * Phase 71 — Hotbar & Control Layout
 */
USTRUCT(BlueprintType)
struct FVRadialSector
{
    GENERATED_BODY()

    /** Clockwise index from 12 o'clock: 0 = top, 7 = top-left. */
    UPROPERTY(BlueprintReadOnly, Category = "Radial Menu")
    int32 SectorIndex = 0;

    /** Type of hotbar slot this sector represents. */
    UPROPERTY(BlueprintReadOnly, Category = "Radial Menu")
    EVHotbarSlotType SlotType = EVHotbarSlotType::Empty;

    /** ID of the skill, item, or weapon assigned to this sector's slot. */
    UPROPERTY(BlueprintReadOnly, Category = "Radial Menu")
    FName SlotID = NAME_None;

    /** Short display label shown inside the sector (skill/item name or "Cancel"). */
    UPROPERTY(BlueprintReadOnly, Category = "Radial Menu")
    FText DisplayLabel;

    /** True when this sector is currently highlighted by the analog stick. */
    UPROPERTY(BlueprintReadOnly, Category = "Radial Menu")
    bool bIsActive = false;
};

/**
 * UVRadialMenuWidget
 *
 * 8-sector radial quick-select overlay for controller input.
 * Opened by holding LB (Xbox) / L1 (PS) or the Alt key on keyboard.
 *
 * TIME DILATION NOTE:
 *   Blueprint is responsible for calling:
 *     UGameplayStatics::SetGlobalTimeDilation(GetWorld(), RadialMenuTimeScaleFactor)
 *   BEFORE calling OpenRadial(). C++ does NOT set time dilation — this belongs
 *   to the Blueprint game loop where the World context is guaranteed.
 *   Likewise, Blueprint must restore time dilation (SetGlobalTimeDilation(World, 1.0f))
 *   inside the OnRadialClosed event handler.
 *
 * Phase 71 — Hotbar & Control Layout
 */
UCLASS(Abstract)
class VGAME_API UVRadialMenuWidget : public UUserWidget
{
    GENERATED_BODY()

protected:

    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

public:

    // ── Open / Close ──────────────────────────────────────────────────────────

    /**
     * Populate and display the radial menu from the protagonist's hotbar state.
     * Fires OnRadialOpened(Sectors) with all 8 sector entries.
     *
     * NOTE: Blueprint must call UGameplayStatics::SetGlobalTimeDilation before
     * this function — C++ does not own time dilation state.
     */
    UFUNCTION(BlueprintCallable, Category = "Radial Menu")
    void OpenRadial(UVHotbarComponent* HotbarComponent);

    /**
     * Close the radial menu.
     * @param bConfirmed — true if the player confirmed a selection; false if cancelled.
     * Fires OnRadialClosed(SelectedSectorIndex, bConfirmed).
     * Blueprint restores time dilation in the OnRadialClosed handler.
     */
    UFUNCTION(BlueprintCallable, Category = "Radial Menu")
    void CloseRadial(bool bConfirmed);

    // ── Input ─────────────────────────────────────────────────────────────────

    /**
     * Feed the current analog stick input to the radial menu each frame.
     * When the highlighted sector changes, fires OnSectorHighlighted(SectorIndex).
     * Stick magnitude < 0.3 selects the cancel sector (index 7).
     */
    UFUNCTION(BlueprintCallable, Category = "Radial Menu")
    void NotifyAnalogInput(FVector2D StickInput);

    /**
     * Player pressed Confirm while the radial is open.
     * Closes the menu with bConfirmed = true using the currently highlighted sector.
     * Blueprint then calls VHotbarComponent::UseSlot(SectorIndex) for sectors 0–5,
     * or initiates the weapon swap for sector 6.
     */
    UFUNCTION(BlueprintCallable, Category = "Radial Menu")
    void NotifyConfirmInput();

    // ── Queries ───────────────────────────────────────────────────────────────

    /**
     * Returns the index of the sector currently highlighted by the analog stick.
     * Returns -1 when no sector is highlighted (radial closed or stick centred).
     */
    UFUNCTION(BlueprintPure, Category = "Radial Menu")
    int32 GetHighlightedSectorIndex() const { return HighlightedSectorIndex; }

    // ── Blueprint Events ──────────────────────────────────────────────────────

    /**
     * Fired by OpenRadial() with all 8 populated sector entries.
     * Blueprint renders the circular layout from this array.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Radial Menu")
    void OnRadialOpened(const TArray<FVRadialSector>& Sectors);

    /**
     * Fired when the highlighted sector changes.
     * Blueprint plays a highlight animation on the newly selected sector tile.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Radial Menu")
    void OnSectorHighlighted(int32 SectorIndex);

    /**
     * Fired when the radial menu closes.
     * @param SelectedSector — index of the confirmed sector (-1 = cancel).
     * @param bConfirmed     — true if the player pressed Confirm, false if cancelled.
     * Blueprint routes to VHotbarComponent::UseSlot or triggers weapon swap.
     * Blueprint MUST restore time dilation here:
     *   UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f)
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Radial Menu")
    void OnRadialClosed(int32 SelectedSector, bool bConfirmed);

private:

    /**
     * Compute which sector index corresponds to the given stick direction.
     * Divides the 360° circle into 8 equal 45° arcs starting at 12 o'clock.
     * Returns 7 (cancel) when stick magnitude is below the dead zone threshold.
     */
    int32 ComputeSectorFromInput(FVector2D StickInput) const;

    /** Cached hotbar component reference (weak — may be GC'd). */
    UPROPERTY()
    TWeakObjectPtr<UVHotbarComponent> CachedComponent;

    /** All 8 sector data entries. Populated by OpenRadial(). */
    TArray<FVRadialSector> Sectors;

    /** Currently highlighted sector index. -1 when radial is closed. */
    int32 HighlightedSectorIndex = -1;

    /** True while the radial menu is open and accepting input. */
    bool bIsOpen = false;

    /**
     * Minimum stick deflection magnitude to leave the cancel zone.
     * Below this threshold, sector 7 (cancel) is selected.
     */
    static constexpr float RadialDeadZone = 0.3f;
};
