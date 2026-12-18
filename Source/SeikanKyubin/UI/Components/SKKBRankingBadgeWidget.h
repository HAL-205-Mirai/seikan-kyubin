#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBRankingBadgeWidget.generated.h"

class UImage;
class UTextBlock;

UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBRankingBadgeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowDuration(float DurationSeconds);

private:
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UImage> Background;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Ranking;
};
