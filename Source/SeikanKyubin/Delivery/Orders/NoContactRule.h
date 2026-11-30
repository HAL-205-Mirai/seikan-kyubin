#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/CargoRule.h"
#include "NoContactRule.generated.h"

/** グルメ便: the carrier must not touch anything once the arm delay has passed. */
UCLASS(meta=(DisplayName="No Contact"))
class SEIKANKYUBIN_API UNoContactRule : public UCargoRule
{
	GENERATED_BODY()

public:
	UNoContactRule();

	virtual void Begin() override;
	/** Speed is ignored. */
	virtual bool Sample(float SpeedMs, float DeltaS) override;
	virtual void NotifyContact() override;
	virtual bool HasFailed() const override;
	virtual FHudSpeedRequirement HudRequirement() const override;

	/** True until the arm delay has passed. */
	bool IsArming() const;

	/** Contacts do not count this long after the pickup. */
	UPROPERTY(EditAnywhere, Category="Rule", meta=(ClampMin=0, Units="s"))
	float ArmDelaySeconds = 3.f;

private:
	float ElapsedS = 0.f;
	bool bFailureUnreported = false;
	bool bFailed = false;
};
