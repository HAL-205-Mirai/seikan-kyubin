#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Input/SKKBPadState.h"
#include "SKKBPadKeyWidget.generated.h"

class UImage;
class UTexture2D;
class UTextBlock;

/** The colours of one key state. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPadKeyColours
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key")
	FLinearColor Fill = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key")
	FLinearColor Text = FLinearColor::White;
};

/**
 * One gamepad key: a tinted frame with the key's name on it. It reads the owning player's live pad state every tick.
 * It serves as a badge that stays in place (Travel Px 0) and as a cap that moves with its stick.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBPadKeyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USKKBPadKeyWidget(const FObjectInitializer& ObjectInitializer);

	/** Sets the colours when the active flag changes, and the render translation (Travel Px times the stick) when it changes. */
	void ApplyInput(bool bActive, const FVector2D& Stick);

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key")
	ESKKBPadKey Key = ESKKBPadKey::LS;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key")
	FSKKBPadKeyColours Normal;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key")
	FSKKBPadKeyColours Active;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key")
	TObjectPtr<UTexture2D> Frame;

	/** The frame's side in design units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key", meta=(ClampMin="0.0"))
	float FrameSize = 40.f;

	/** The key name's font size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key", meta=(ClampMin="1.0"))
	float TextSize = 20.f;

	/** How far a full stick deflection moves the widget; 0 keeps it in place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pad Key", meta=(ClampMin="0.0"))
	float TravelPx = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Pad Key", meta=(BindWidget))
	TObjectPtr<UImage> Img_Frame;

	UPROPERTY(BlueprintReadOnly, Category="Pad Key", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Key;

	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void ApplyColours(const FSKKBPadKeyColours& Colours);

	bool bShownActive = false;
	FVector2D ShownStick = FVector2D::ZeroVector;
};
