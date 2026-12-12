#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/CargoRule.h"
#include "SeedRule.generated.h"

/** 種子便: the order can be delivered only after RequiredCargoCount normal cargo reached planets since the pickup. */
UCLASS(meta=(DisplayName="Seed"))
class SEIKANKYUBIN_API USeedRule : public UCargoRule
{
	GENERATED_BODY()

public:
	USeedRule();

	virtual void Begin() override;
	/** Speed is ignored; the rule never fails. */
	virtual bool Sample(float SpeedMs, float DeltaS) override;
	virtual void NotifyCargoReceived() override;
	virtual bool CanDeliver() const override;
	virtual bool HasFailed() const override;
	virtual FHudSpeedRequirement HudRequirement() const override;

	int32 GetDeliveredCount() const { return DeliveredCount; }

	/** Delivered count over the required count, 0 to 1. */
	float Progress01() const;

	/** Normal cargo that must reach planets before the order can be delivered. */
	UPROPERTY(EditAnywhere, Category="Rule", meta=(ClampMin=1))
	int32 RequiredCargoCount = 10;

	/** The HUD shows the intro text this long after the pickup. */
	UPROPERTY(EditAnywhere, Category="Rule", meta=(ClampMin=0, Units="s"))
	float IntroSeconds = 3.f;

	/** The title once the requirement is met. */
	UPROPERTY(EditAnywhere, Category="Rule")
	FText ReadyText;

private:
	int32 DeliveredCount = 0;
	float ElapsedS = 0.f;
};
