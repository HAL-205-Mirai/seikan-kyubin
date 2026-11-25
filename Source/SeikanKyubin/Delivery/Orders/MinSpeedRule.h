#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/CargoRule.h"
#include "MinSpeedRule.generated.h"

/** The keep-a-speed rule as plain data and functions, so its spec needs no world. */
namespace MinSpeedRule
{
	struct FParams
	{
		float MinSpeedMs = 75.f;
		float ArmDelayS = 3.f;
		float GraceS = 5.f;
	};

	enum class EPhase : uint8
	{
		/** After a pickup, until the speed first reaches the threshold or the arm delay runs out. */
		Arming,
		Above,
		/** Under the threshold; BelowS counts towards the grace. */
		Below,
		Failed,
	};

	struct FState
	{
		EPhase Phase = EPhase::Arming;
		float SinceBeginS = 0.f;
		float BelowS = 0.f;
	};

	/** Seconds left before a failure while Below; the full grace otherwise, zero once failed. */
	float GraceLeftS(const FState& State, const FParams& Params);

	/** Advances State by DeltaS at SpeedMs; returns true on the step the rule fails. */
	bool Step(FState& State, float SpeedMs, float DeltaS, const FParams& Params);
}

/** 冷凍便: the carrier must not stay under MinSpeedMs for GraceSeconds in a row. */
UCLASS(meta=(DisplayName="Min Speed"))
class SEIKANKYUBIN_API UMinSpeedRule : public UCargoRule
{
	GENERATED_BODY()

public:
	virtual void Begin() override;
	virtual bool Sample(float SpeedMs, float DeltaS) override;
	virtual bool HasFailed() const override;

	MinSpeedRule::FParams GetParams() const;
	const MinSpeedRule::FState& GetState() const { return State; }

	UPROPERTY(EditAnywhere, Category="Rule", meta=(ClampMin=0, Units="MetersPerSecond"))
	float MinSpeedMs = 75.f;

	/** Judging starts once the speed first reaches MinSpeedMs, or this long after the pickup, whichever comes first. */
	UPROPERTY(EditAnywhere, Category="Rule", meta=(ClampMin=0, Units="s"))
	float ArmDelaySeconds = 3.f;

	/** Time under MinSpeedMs in a row that fails the rule; reaching the speed again restarts it. */
	UPROPERTY(EditAnywhere, Category="Rule", meta=(ClampMin=0, Units="s"))
	float GraceSeconds = 5.f;

private:
	MinSpeedRule::FState State;
};
