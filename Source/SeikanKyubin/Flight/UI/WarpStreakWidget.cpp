#include "Flight/UI/WarpStreakWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Engine/World.h"
#include "Flight/Ship/FlightShipQuery.h"

int32 UWarpStreakWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bParentEnabled);
	const FVector2D Size = Geometry.GetLocalSize();
	const FVector2D Center = Size * 0.5;
	const double Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Amount > 0.001f)
	{
		TArray<FVector2D> Points;
		Points.Reserve(2);
		for (int32 Index = 0; Index < 48; ++Index)
		{
			// Fixed screen-space rays: only radial motion, never angular rotation.
            const double Angle = Index * (2.0 * PI / 48.0);
            const double Seed = FMath::Frac(FMath::Abs(FMath::Sin((Index+1)*127.1)*43758.5453));
			const double Phase = FMath::Frac(Seed + Time * (0.45 + Amount * 1.8) * (0.85 + Seed * 0.3));
			const double Radius = 0.15 + Phase * 1.1;
			const FVector2D Ray(FMath::Cos(Angle) * Size.X * 0.65, FMath::Sin(Angle) * Size.Y * 0.65);
			Points.Reset();
			Points.Add(Center + Ray * FMath::Max(0.1, Radius - Amount * 0.22));
			Points.Add(Center + Ray * Radius);
			const float Alpha = Amount * FMath::Sin(Phase * PI) * 0.8f;
			FSlateDrawElement::MakeLines(Elements, Base + 1, Geometry.ToPaintGeometry(), Points,
				ESlateDrawEffect::None, FLinearColor(1.0f, 0.35f, 0.65f, Alpha), true, 1.0f + Amount);
		}
	}
	if (const IFlightShipQuery* Ship=Cast<IFlightShipQuery>(GetOwningPlayerPawn()); Ship && Ship->IsDeliveryHUDActive()) return Base+2;
	static const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", 14);
	const FString Status = Amount > 0.001f ? FString::Printf(TEXT("WARP %d%%  |  SPACE: EXIT"), FMath::RoundToInt(Amount * 100.0f)) : TEXT("HOLD SPACE: WARP | Q: NAV | Z: STOP");
	FSlateDrawElement::MakeText(Elements, Base + 2, Geometry.ToPaintGeometry(FVector2D(360, 28), FSlateLayoutTransform(FVector2D(24, Size.Y - 44))),
		Status, Font, ESlateDrawEffect::None, FLinearColor(0.4f, 0.85f, 1.0f));
	return Base + 2;
}
