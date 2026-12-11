#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBHudWaypointWidget.generated.h"

class UImage;
class UTextBlock;
struct FSKKBHudWaypointMarker;

/** One waypoint marker. The WBP holds the layout and the look; Apply only switches the symbol and writes the texts. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudWaypointWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Apply(const FSKKBHudWaypointMarker& Marker, float Opacity);

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_Destination;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_Pickup;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Number;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Unit;

	/** The chevron of an edge marker; the WBP centres it on the icon centre. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UImage> Img_Arrow;

	/** Half size of the box the chevron slides along, relative to the icon centre. */
	UPROPERTY(EditAnywhere, Category = "Waypoint")
	FVector2D ArrowBoxHalfSize = FVector2D(74.0, 31.0);

	/** Centre of that box, relative to the icon centre. */
	UPROPERTY(EditAnywhere, Category = "Waypoint")
	FVector2D ArrowBoxCentre = FVector2D(-37.0, 0.0);

private:
	/** The brush the WBP gave Img_Pickup, shown when the marker has no cargo icon. */
	FSlateBrush DefaultPickupBrush;
};
