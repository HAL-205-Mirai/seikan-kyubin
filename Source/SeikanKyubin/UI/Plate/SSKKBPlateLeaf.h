#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

/** Draws one brush over its box grown by the bleed, and reports its size every frame. */
class SSKKBPlateLeaf : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSKKBPlateLeaf) {}
		SLATE_ARGUMENT(const FSlateBrush*, Brush)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		Brush = InArgs._Brush;
		SetCanTick(true);
	}

	TFunction<void(const FVector2D&, float)> OnTickPlate;
	float Bleed = 0.f;

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		if (OnTickPlate)
		{
			OnTickPlate(FVector2D(AllottedGeometry.GetLocalSize()), InDeltaTime);
		}
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		if (Brush && Brush->GetResourceObject())
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToInflatedPaintGeometry(FVector2D(Bleed)), Brush,
				ESlateDrawEffect::None, InWidgetStyle.GetColorAndOpacityTint());
		}
		return LayerId;
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D::ZeroVector;
	}

private:
	const FSlateBrush* Brush = nullptr;
};
