#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SKKBButtonStyle.generated.h"

class USKKBPlateStyle;

UENUM(BlueprintType)
enum class ESKKBFlowButtonState : uint8
{
	Normal,
	Selected,
	Pressed,
	Locked,
	LockedSelected
};

/** What a flow button shows in one state. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBFlowButtonLook
{
	GENERATED_BODY()

	/** The style of the button's plate. A button without a plate takes its background from this style's Fill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TObjectPtr<USKKBPlateStyle> Plate;

	/** The theme palette name multiplied into the button's text and icons; None is white. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(GetOptions="GetThemeTokenOptions"))
	FName ContentToken;

	/** How far the button moves towards the viewer inside a ViewFlow Tilt Box, in stage units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin="0"))
	float Lift = 0.f;
};

/** How one kind of flow button looks in each of its states, and how fast it changes between them. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBButtonStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Timing", meta=(ClampMin="0"))
	float TransitionSec = 0.12f;

	/** The time the selection fill of the plate takes to grow or shrink. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Timing", meta=(ClampMin="0"))
	float SelectionFillSec = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Looks") FSKKBFlowButtonLook Normal;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Looks") FSKKBFlowButtonLook Selected;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Looks") FSKKBFlowButtonLook Pressed;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Looks") FSKKBFlowButtonLook Locked;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Looks", meta=(DisplayName="Locked Selected")) FSKKBFlowButtonLook LockedSelected;

	const FSKKBFlowButtonLook& GetLook(ESKKBFlowButtonState State) const;

	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;
};
