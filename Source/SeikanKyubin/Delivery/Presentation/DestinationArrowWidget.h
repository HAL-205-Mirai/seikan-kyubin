#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DestinationArrowWidget.generated.h"

class ADestinationArrowActor;
class UDestinationArrowConfig;
class UDestinationArrowLook;
class UImage;

/**
 * Shows a 3D arrow toward the nearest pickup or delivery planet. The widget draws nothing itself: each frame it reads the
 * order board and places its ADestinationArrowActor, attached to the player camera, so the arrow covers the widget's rectangle.
 */
UCLASS()
class SEIKANKYUBIN_API UDestinationArrowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Changes the arrow's colour preset. */
	UFUNCTION(BlueprintCallable, Category="Destination Arrow")
	void SetLook(const UDestinationArrowLook* Look);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(EditAnywhere, Category="Destination Arrow")
	TObjectPtr<UDestinationArrowConfig> Config;

	/** Marks the widget's rectangle in the UMG designer; collapsed in game. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UImage> DesignerFrame;

private:
	/** The arrow relative to the camera, covering MyGeometry on screen; unset without a stop, a ship, a camera or a size. */
	TOptional<FTransform> FindArrowPose(const FGeometry& MyGeometry) const;
	/** The direction toward the nearest stop in the camera's frame; unset without a stop, a ship or a camera. */
	TOptional<FVector> FindDirectionInCameraSpace() const;

	UPROPERTY(Transient)
	TObjectPtr<ADestinationArrowActor> Arrow;
};
