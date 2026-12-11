#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Misc/Optional.h"
#include "UI/Hud/SKKBHudDestinationArrowFrame.h"
#include "SKKBHudDestinationArrowWidget.generated.h"

/** A paper plane that points at the next waypoint of the current stops, or at the planets when there is no stop. It paints itself; the HUD calls Refresh each tick. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudDestinationArrowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Turns the arrow toward the next waypoint; the widget is hidden when there is none. */
	void Refresh(float DeltaSeconds);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	FSKKBHudDestinationArrowShape Shape;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	FSKKBHudDestinationArrowView View;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	FSKKBHudDestinationArrowStroke Stroke;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	FLinearColor LeftWingColor = FLinearColor::FromSRGBColor(FColor(0xEE, 0xF3, 0xF7));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	FLinearColor RightWingColor = FLinearColor::FromSRGBColor(FColor(0xC4, 0xDC, 0xF4));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	FLinearColor KeelColor = FLinearColor::FromSRGBColor(FColor(0xFF, 0xC6, 0x1A));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	FLinearColor LineColor = FLinearColor::FromSRGBColor(FColor(0x16, 0x30, 0x6B));

private:
	/** The unit direction from the ship to the next waypoint; unset without a ship, a game state or a destination. */
	TOptional<FVector> FindDirectionInWorld() const;

	FLinearColor ColorOf(ESKKBHudDestinationArrowFace Face) const;

	/** Eased toward the waypoint in the world, so a camera turn is not delayed. */
	TOptional<FVector> ShownDirectionInWorld;

	TOptional<FVector> DirectionInCameraSpace;
};
