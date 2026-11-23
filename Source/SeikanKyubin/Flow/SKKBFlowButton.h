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

	/** Multiplied into the button's text and icons (UButton Color And Opacity). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Look", meta=(sRGB="true"))
	FLinearColor Content = FLinearColor::White;

	FSKKBFlowButtonLook() = default;
	FSKKBFlowButtonLook(const FLinearColor& InBackground, const FLinearColor& InContent)
		: Background(InBackground), Content(InContent)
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
	FSKKBFlowButtonLook NormalLook{FLinearColor(FColor(5, 5, 13, 153)), FLinearColor::White};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks")
	FSKKBFlowButtonLook SelectedLook{FLinearColor(FColor(125, 46, 204, 230)), FLinearColor::White};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks")
	FSKKBFlowButtonLook PressedLook{FLinearColor(FColor(87, 31, 143, 230)), FLinearColor::White};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks")
	FSKKBFlowButtonLook LockedLook{FLinearColor(FColor(5, 5, 13, 77)), FLinearColor(FColor(140, 140, 166, 255))};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button|Looks", meta=(DisplayName="Locked Selected"))
	FSKKBFlowButtonLook LockedSelectedLook{FLinearColor(FColor(38, 38, 51, 204)), FLinearColor::White};

	/** Applies the look of the current state; the owning panel calls it every frame with the button's focus. */
	void RefreshLook(bool bSelected);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FReply HandleSlateClicked();
	const FSKKBFlowButtonLook& GetLook(ESKKBFlowButtonState State) const;
};
