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
	Counter.Advance(TargetScore, InDeltaTime, CountUp);
	if (Txt_Value)
	{
		Txt_Value->SetText(SKKBHudScore::FormatScore(Counter.GetDisplayed()));
		Txt_Value->SetRenderScale(FVector2D(Counter.GetPulseScale(CountUp)));
	}
}
