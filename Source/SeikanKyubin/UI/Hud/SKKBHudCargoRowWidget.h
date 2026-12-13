#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBHudCargoRowWidget.generated.h"

class UCargoTypeDefinition;
class UPanelWidget;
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

/** The top-right CARGO row: one fixed slot per cargo kind, disabled until one of its cargos is unlocked. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudCargoRowWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** One entry per child of Slots, left to right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CargoRow")
	TArray<FSKKBHudCargoSlot> CargoSlots;

	/** Its children are the WBP_HudSideSlot slots, left to right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> Slots;
};
