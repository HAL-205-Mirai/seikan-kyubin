#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Progression/ShipUpgradeDefinition.h"
#include "UI/Hud/SKKBHudRewardLight.h"
#include "SKKBHudUpgradeRowWidget.generated.h"

class UPanelWidget;
class USKKBHudSideSlotWidget;
class USKKBProgressionComponent;

namespace SKKBHudUpgradeRow
{
	/** One upgrade per slot: the gained ones in the order they were first gained, then the rest in RestOrder. */
	SEIKANKYUBIN_API TArray<EShipUpgrade> SlotOrder(TConstArrayView<EShipUpgrade> GainOrder, TConstArrayView<EShipUpgrade> RestOrder);
}

/**
 * The top-right UPGRADE row: the upgrades in the order they are first gained this round, each with its level; the kinds not
 * gained yet fill the rest at level 0, disabled. A gain lights its slot, which flashes and shows the new level when the reward
 * effect ends. Reads the progression component every tick.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudUpgradeRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The first slot whose light waits for the flash; its Slot is null when none waits. */
	FSKKBHudWaitingSlot GetWaitingSlot() const;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** The order the level-0 slots take. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpgradeRow")
	TArray<EShipUpgrade> RestOrder = { EShipUpgrade::MaxSpeed, EShipUpgrade::Afterburner, EShipUpgrade::Turning, EShipUpgrade::PickupRange };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpgradeRow")
	FSKKBHudRewardLightTuning Light;

	/** Its children are the WBP_HudSideSlot slots, left to right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> Slots;

private:
	void TrackLevels(const USKKBProgressionComponent& Progression);
	float FlashDelayS(EShipUpgrade Upgrade) const;

	TArray<EShipUpgrade> GainOrder;
	int32 SeenLevels[ShipUpgrade::Count] = {};
	/** The level each slot showed before its gain; it shows until flash 1. */
	int32 LevelsBeforeGain[ShipUpgrade::Count] = {};
	FSKKBHudRewardLight Lights[ShipUpgrade::Count];
	/** The slot each kind showed in on the last tick. */
	TWeakObjectPtr<USKKBHudSideSlotWidget> SlotsByKind[ShipUpgrade::Count];
};
