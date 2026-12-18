#include "UI/Components/SKKBRankingBadgeWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"

void USKKBRankingBadgeWidget::ShowDuration(float DurationSeconds)
{
	const bool bEligible = FMath::IsNearlyEqual(DurationSeconds, 180.f);
	Background->SetColorAndOpacity(FLinearColor::FromSRGBColor(bEligible ? FColor(255, 198, 26) : FColor(221, 232, 241)));
	Txt_Ranking->SetColorAndOpacity(FLinearColor::FromSRGBColor(bEligible ? FColor(22, 48, 107) : FColor(63, 85, 143)));
	Txt_Ranking->SetText(bEligible
		? NSLOCTEXT("SKKBRanking", "Eligible", "\u30e9\u30f3\u30ad\u30f3\u30b0\u5bfe\u8c61")
		: NSLOCTEXT("SKKBRanking", "Disabled", "\u30e9\u30f3\u30ad\u30f3\u30b0\u7121\u52b9"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
}
