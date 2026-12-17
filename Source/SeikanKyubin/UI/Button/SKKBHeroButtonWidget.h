#pragma once

#include "CoreMinimal.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "SKKBHeroButtonWidget.generated.h"

class UImage;
class USKKBBox;

/** The large button of a screen: an icon with a fill ring over it, a label and chevrons that nudge while the button has focus. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHeroButtonWidget : public USKKBButtonWidget
{
	GENERATED_BODY()

public:
	/** Shows the chevrons and the underline of the plate, the marks of a screen's main action. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button")
	bool bShowAccents = true;

	/** The style role of the label: ActionLarge for a full-width button, Action for a button that shares its row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button")
	ESKKBTextRole LabelRole = ESKKBTextRole::ActionLarge;

	/** The theme palette name of the ring's bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill Ring", meta=(GetOptions="GetThemeTokenOptions"))
	FName RingColorToken = TEXT("pop");

	/** The colour of the part of the ring that is not filled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill Ring")
	FLinearColor RingTrackColor = FLinearColor::Transparent;

	/** The share of the ring's radius that the ring covers, from the outer edge inwards (0 to 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill Ring", meta=(ClampMin="0", ClampMax="1"))
	float RingThickness = 0.1f;

	/** The theme palette name of the chevrons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chevrons", meta=(GetOptions="GetThemeTokenOptions"))
	FName ChevronColorToken = TEXT("pop");

	/** How far the chevrons move to the right while the button has focus, in stage units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chevrons")
	float ChevronNudgeDistance = 9.f;

	/** How fast the chevrons close the distance to their target: higher is faster, 0 jumps at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chevrons", meta=(ClampMin="0"))
	float ChevronNudgeSpeed = 10.f;

	/** The share of the ring that is filled (0 to 1). */
	UFUNCTION(BlueprintCallable, Category="Hero")
	void SetFill(float Progress);

	/** Writes the theme colours to the ring and the chevrons. */
	void ApplyTheme();

	float GetChevronOffset() const { return ChevronOffset; }

protected:
	UPROPERTY(BlueprintReadOnly, Category="Hero", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_FillRing;

	UPROPERTY(BlueprintReadOnly, Category="Hero", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_Chevrons;

	UPROPERTY(BlueprintReadOnly, Category="Hero", meta=(BindWidgetOptional))
	TObjectPtr<USKKBBox> Box;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void HandlePaletteChanged();
	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;

	float ChevronOffset = 0.f;
};
