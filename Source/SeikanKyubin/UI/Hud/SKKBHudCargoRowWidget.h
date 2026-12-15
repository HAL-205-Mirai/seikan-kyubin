#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudRewardLight.h"
#include "SKKBHudCargoRowWidget.generated.h"

class UCargoTypeDefinition;
class UPanelWidget;
class USKKBHudSideSlotWidget;
class UTexture2D;

USTRUCT(BlueprintType)
struct FSKKBHudCargoSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UTexture2D> Icon;

	/** The slot shows plain when any of these is unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<TObjectPtr<const UCargoTypeDefinition>> Cargos;
};

/**
 * The top-right CARGO row: one fixed slot per cargo kind, disabled until one of its cargos is unlocked. An unlock during the
 * round lights its slot, which flashes when the reward effect ends.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudCargoRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The first slot whose light waits for the flash; its Slot is null when none waits. */
	FSKKBHudWaitingSlot GetWaitingSlot() const;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** One entry per child of Slots, left to right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CargoRow")
	TArray<FSKKBHudCargoSlot> CargoSlots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CargoRow")
	FSKKBHudRewardLightTuning Light;

	/** Its children are the WBP_HudSideSlot slots, left to right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> Slots;

private:
	float FlashDelayS(const FSKKBHudCargoSlot& Entry) const;

	/** Per entry of CargoSlots; empty until the first tick, which takes the unlocks the round started with. */
	TArray<bool> WasUnlocked;
	TArray<FSKKBHudRewardLight> Lights;
};
