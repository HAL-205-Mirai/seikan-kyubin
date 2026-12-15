#include "UI/Hud/SKKBHudScoreWidget.h"

#include "Components/TextBlock.h"

void USKKBHudScoreWidget::SetTargetScore(double InScore)
{
	TargetScore = InScore;
	if (IsDesignTime() && Txt_Value)
	{
		Txt_Value->SetText(SKKBHudScore::FormatScore(TargetScore));
	}
}

FVector2D USKKBHudScoreWidget::GetValueRightAnchorAbsolute() const
{
	const FGeometry& Geometry = Txt_Value->GetCachedGeometry();
	const FVector2D LocalSize = Geometry.GetLocalSize();
	return Geometry.GetAccumulatedLayoutTransform().TransformPoint(FVector2D(LocalSize.X, LocalSize.Y * 0.5));
}

void USKKBHudScoreWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (Txt_Value)
	{
		// The pulse grows the text from its left edge at the baseline.
		Txt_Value->SetRenderTransformPivot(FVector2D(0.f, 0.88f));
	}
	SetTargetScore(TargetScore);
}

void USKKBHudScoreWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (const UWorld* World = GetWorld(); World && World->IsPaused())
	{
		return;
	}
	Counter.Advance(TargetScore, InDeltaTime, CountUp);
	if (Txt_Value)
	{
		Txt_Value->SetText(SKKBHudScore::FormatScore(Counter.GetDisplayed()));
		Txt_Value->SetRenderScale(FVector2D(Counter.GetPulseScale(CountUp)));
	}
}
