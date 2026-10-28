#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WarpStreakWidget.generated.h"

UCLASS()
class FCS_OUTERWILDS_API UWarpStreakWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	float Amount = 0.0f;
protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
