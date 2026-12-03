#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Kismet/KismetMathLibrary.h"
#include "SlowMotionPreset.generated.h"

/**
 * A slow motion envelope for the whole world: ease in to TimeScale, hold, ease out to 1. Times are real seconds.
 * The defaults have no effect: every tuned value belongs in the asset, and IsDataValid rejects a preset left at them.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USlowMotionPreset : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The world's time dilation while the slow motion holds; 1 is normal speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slow Motion", meta=(ClampMin="0.01", ClampMax="1"))
	float TimeScale = 1.f;
	/** Real seconds to ease from the current time dilation to TimeScale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slow Motion", meta=(ClampMin="0"))
	float EaseInS = 0.f;
	/** The curve of the ease in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slow Motion")
	TEnumAsByte<EEasingFunc::Type> EaseInFunc = EEasingFunc::Linear;
	/** Real seconds the time dilation stays at TimeScale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slow Motion", meta=(ClampMin="0"))
	float HoldS = 0.f;
	/** Real seconds to ease from TimeScale back to 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slow Motion", meta=(ClampMin="0"))
	float EaseOutS = 0.f;
	/** The curve of the ease out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slow Motion")
	TEnumAsByte<EEasingFunc::Type> EaseOutFunc = EEasingFunc::Linear;

	float GetTotalDurationS() const { return EaseInS + HoldS + EaseOutS; }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
