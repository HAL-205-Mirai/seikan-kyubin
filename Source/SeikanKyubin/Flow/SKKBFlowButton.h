#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "SKKBFlowButton.generated.h"

UENUM(BlueprintType)
enum class ESKKBFlowButtonState : uint8
{
	Normal,
	Selected,
	Pressed,
	Locked,
	LockedSelected
};

/** The colours a flow button shows in one state. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBFlowButtonLook
{
	GENERATED_BODY()

	/** The button plate colour (UButton Background Color). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Look", meta=(sRGB="true"))
	FLinearColor Background = FLinearColor::White;

	/** A theme palette name that replaces Background; None keeps Background. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Look", meta=(GetOptions="GetThemeTokenOptions"))
	FName BackgroundToken;

	/** Multiplied into the button's text and icons (UButton Color And Opacity). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Look", meta=(sRGB="true"))
	FLinearColor Content = FLinearColor::White;

	/** A theme palette name that replaces Content; None keeps Content. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Look", meta=(GetOptions="GetThemeTokenOptions"))
	FName ContentToken;

	/** How far the button moves towards the viewer inside a ViewFlow Tilt Box, in widget units. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Look", meta=(ClampMin="0"))
	float Lift = 0.f;

	FSKKBFlowButtonLook() = default;
	FSKKBFlowButtonLook(const FLinearColor& InBackground, const FName InBackgroundToken, const FLinearColor& InContent, const FName InContentToken, const float InLift)
		: Background(InBackground), BackgroundToken(InBackgroundToken), Content(InContent), ContentToken(InContentToken), Lift(InLift)
	{
	}
};

SEIKANKYUBIN_API ESKKBFlowButtonState ResolveFlowButtonState(bool bLocked, bool bSelected, bool bPressed);

/**
 * A button for the flow panels. Selected means keyboard or gamepad focus. A locked button takes focus like any other
 * but swallows its click, because Slate navigation skips disabled widgets.
 */
UCLASS()
class SEIKANKYUBIN_API USKKBFlowButton : public UButton
{
	GENERATED_BODY()

public:
	USKKBFlowButton();

	/** A locked button can be selected but does not fire On Clicked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button", meta=(DisplayName="Locked"))
	bool bLocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks")
	FSKKBFlowButtonLook NormalLook{FLinearColor(FColor(5, 5, 13, 153)), TEXT("glass"), FLinearColor::White, TEXT("ink"), 0.f};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks")
	FSKKBFlowButtonLook SelectedLook{FLinearColor(FColor(125, 46, 204, 230)), TEXT("sel"), FLinearColor::White, TEXT("selInk"), 38.4f};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks")
	FSKKBFlowButtonLook PressedLook{FLinearColor(FColor(87, 31, 143, 230)), TEXT("sel"), FLinearColor::White, TEXT("selInk"), 11.52f};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks")
	FSKKBFlowButtonLook LockedLook{FLinearColor(FColor(5, 5, 13, 77)), TEXT("glass"), FLinearColor(FColor(140, 140, 166, 255)), TEXT("dim"), 0.f};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks", meta=(DisplayName="Locked Selected"))
	FSKKBFlowButtonLook LockedSelectedLook{FLinearColor(FColor(38, 38, 51, 204)), TEXT("glass2"), FLinearColor::White, TEXT("ink"), 15.36f};

	/** Applies the look of the current state and returns it; the owning panel calls it every frame with the button's focus. */
	UFUNCTION(BlueprintCallable, Category="Flow Button")
	const FSKKBFlowButtonLook& RefreshLook(bool bSelected);

	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;

	const FSKKBFlowButtonLook& GetLook(ESKKBFlowButtonState State) const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FReply HandleSlateClicked();
};
