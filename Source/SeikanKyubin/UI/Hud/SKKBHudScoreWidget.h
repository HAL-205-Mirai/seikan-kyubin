#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudScoreCounter.h"
#include "SKKBHudScoreWidget.generated.h"

class UTextBlock;

/** The SCORE readout. A viewmodel sets Score through a View Binding; the shown value counts up to it and pulses. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudScoreWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The target score; named apart from the viewmodel "Score" so both can coexist. In the designer this is a preview value; the binding drives it in game. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, BlueprintSetter=SetTargetScore, Category="Score", meta=(ClampMin="0"))
	double TargetScore = 12000.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score", meta=(ShowOnlyInnerProperties))
	FSKKBHudScoreCounterParams CountUp;

	UFUNCTION(BlueprintCallable, Category="Score")
	void SetTargetScore(double InScore);

	/** The right edge and mid height of the value's layout box, in absolute Slate units. */
	FVector2D GetValueRightAnchorAbsolute() const;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Score", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Value;

	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	FSKKBHudScoreCounter Counter;
};
