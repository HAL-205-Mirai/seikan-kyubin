#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Progression/ShipUpgradeDefinition.h"
#include "SKKBHudUpgradeRowWidget.generated.h"

class UPanelWidget;
class USKKBProgressionComponent;

namespace SKKBHudUpgradeRow
{
	/** One upgrade per slot: the gained ones in the order they were first gained, then the rest in RestOrder. */
	SEIKANKYUBIN_API TArray<EShipUpgrade> SlotOrder(TConstArrayView<EShipUpgrade> GainOrder, TConstArrayView<EShipUpgrade> RestOrder);

	/** A stamp's landing at Progress 0 - 1: from From down to Under over the first 48 %, then back to 1. */
	SEIKANKYUBIN_API float PopScale(float Progress, float From, float Under);

	/** A new slot's share of its plain look over its disabled one: eases in over the first 60 % of the pop. */
	SEIKANKYUBIN_API float FadeInShare(float Progress);
}

USTRUCT(BlueprintType)
struct FSKKBHudPopTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.01", Units = "s"))
	float Seconds = 0.24f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float From = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Under = 0.97f;
};

/**
 * The top-right UPGRADE row: the upgrades in the order they are first gained this round, each with its level; the kinds not
 * gained yet fill the rest at level 0, disabled. A gain pops its slot. Reads the progression component every tick.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudUpgradeRowWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** The order the level-0 slots take. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpgradeRow")
	TArray<EShipUpgrade> RestOrder = { EShipUpgrade::MaxSpeed, EShipUpgrade::Afterburner, EShipUpgrade::Turning, EShipUpgrade::PickupRange };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpgradeRow")
	FSKKBHudPopTuning Pop;

	/** Its children are the WBP_HudSideSlot slots, left to right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> Slots;

private:
	void TrackLevels(const USKKBProgressionComponent& Progression);

	TArray<EShipUpgrade> GainOrder;
	int32 SeenLevels[ShipUpgrade::Count] = {};
	float PopAgeSeconds[ShipUpgrade::Count] = { UE_BIG_NUMBER, UE_BIG_NUMBER, UE_BIG_NUMBER, UE_BIG_NUMBER };
	bool bPopFadesIn[ShipUpgrade::Count] = {};
};
