#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "SKKBHudScoreViewModel.generated.h"

/** The total score for the SCORE widget. The widget counts up to it. */
UCLASS()
class SEIKANKYUBIN_API USKKBHudScoreViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetScore(double InScore);
	double GetScore() const { return Score; }

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	double Score = 0.0;
};
