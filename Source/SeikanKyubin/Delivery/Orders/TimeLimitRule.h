#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/CargoRule.h"
#include "TimeLimitRule.generated.h"

namespace TimeLimitRule
{
	/** The seconds left as shown: whole seconds, or DecimalPlaces decimals under DecimalBelowS. Rounded up to the shown precision. */
	SEIKANKYUBIN_API FString CountdownNumber(float Seconds, float DecimalBelowS, int32 DecimalPlaces);
}

/** 特急便: the cargo must be delivered within LimitSeconds of the countdown start. */
UCLASS(meta=(DisplayName="Time Limit"))
class SEIKANKYUBIN_API UTimeLimitRule : public UCargoRule
{
	GENERATED_BODY()

public:
	UTimeLimitRule();

	virtual void Begin() override;
	/** Speed is ignored. */
	virtual bool Sample(float SpeedMs, float DeltaS) override;
	virtual bool HasFailed() const override;
	virtual FHudSpeedRequirement HudRequirement() const override;
	virtual EHudBannerKind PickupBannerKind() const override { return EHudBannerKind::TimeLimitPickup; }

	/** True until the arm delay has passed; the countdown does not run meanwhile. */
	bool IsArming() const;

	/** LimitSeconds while arming, then counts down; never under zero, zero once failed. */
	float GetTimeLeftS() const;

	/** The countdown length. */
	UPROPERTY(EditAnywhere, Category="Rule", meta=(ClampMin=0, Units="s"))
	float LimitSeconds = 30.f;

	/** The countdown starts this long after the pickup. */
	UPROPERTY(EditAnywhere, Category="Rule", meta=(ClampMin=0, Units="s"))
	float ArmDelaySeconds = 3.f;

	/** Under this many seconds left the title shows decimals; 0 keeps whole seconds. */
	UPROPERTY(EditAnywhere, Category="Hud", meta=(ClampMin=0, Units="s"))
	float DecimalBelowS = 10.f;

	/** Decimals shown while under DecimalBelowS. */
	UPROPERTY(EditAnywhere, Category="Hud", meta=(ClampMin=0, ClampMax=3))
	int32 DecimalPlaces = 1;

private:
	float ElapsedS = 0.f;
	bool bFailed = false;
};
