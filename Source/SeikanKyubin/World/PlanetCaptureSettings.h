#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PlanetCaptureSettings.generated.h"

/** How a planet captures a launched cargo and draws the impulse where it hits. */
USTRUCT(BlueprintType)
struct FPlanetCaptureTuning
{
	GENERATED_BODY()

	/** The capture sphere's radius over the planet's VisualRadius; a larger sphere starts the capture earlier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float CaptureRadiusScale = 1.1f;

	/** cm/s² on a captured cargo's speed: 0 keeps the speed it came in with, above 0 speeds it up, below slows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AccelerationCmS2 = 0.f;

	/** The speed a negative AccelerationCmS2 cannot slow a captured cargo below, so it always reaches the surface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float MinimumSpeedCmS = 100.f;

	/** Seconds the surface impulse ring takes to spread out and fade away after the cargo hits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.01")) float ImpulseDurationS = 1.f;

	/** How far over the surface the impulse ring spreads, as the angle from the hit point at the planet's centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="180")) float ImpulseMaxAngleDeg = 45.f;

	/** The impulse ring's half width, as an angle at the planet's centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1", ClampMax="90")) float ImpulseWidthDeg = 6.f;
};

/** Per-planet overrides of FPlanetCaptureTuning; only a ticked value replaces the shared one. */
USTRUCT(BlueprintType)
struct FPlanetCaptureOverrides
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_CaptureRadiusScale = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_CaptureRadiusScale", ClampMin="0")) float CaptureRadiusScale = 1.1f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_AccelerationCmS2 = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_AccelerationCmS2")) float AccelerationCmS2 = 0.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_MinimumSpeedCmS = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_MinimumSpeedCmS", ClampMin="1")) float MinimumSpeedCmS = 100.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_ImpulseDurationS = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_ImpulseDurationS", ClampMin="0.01")) float ImpulseDurationS = 1.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_ImpulseMaxAngleDeg = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_ImpulseMaxAngleDeg", ClampMin="0", ClampMax="180")) float ImpulseMaxAngleDeg = 45.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_ImpulseWidthDeg = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_ImpulseWidthDeg", ClampMin="0.1", ClampMax="90")) float ImpulseWidthDeg = 6.f;

	/** Shared with every ticked value of this struct put in its place. */
	FPlanetCaptureTuning ApplyTo(FPlanetCaptureTuning Shared) const
	{
		const auto Pick = [](const bool bOverride, const float Override, float& Value)
		{
			if (bOverride)
			{
				Value = Override;
			}
		};
		Pick(bOverride_CaptureRadiusScale, CaptureRadiusScale, Shared.CaptureRadiusScale);
		Pick(bOverride_AccelerationCmS2, AccelerationCmS2, Shared.AccelerationCmS2);
		Pick(bOverride_MinimumSpeedCmS, MinimumSpeedCmS, Shared.MinimumSpeedCmS);
		Pick(bOverride_ImpulseDurationS, ImpulseDurationS, Shared.ImpulseDurationS);
		Pick(bOverride_ImpulseMaxAngleDeg, ImpulseMaxAngleDeg, Shared.ImpulseMaxAngleDeg);
		Pick(bOverride_ImpulseWidthDeg, ImpulseWidthDeg, Shared.ImpulseWidthDeg);
		return Shared;
	}
};

/** The capture tuning planets share; a planet points at one and overrides single values on itself. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UPlanetCaptureSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Capture", meta=(ShowOnlyInnerProperties))
	FPlanetCaptureTuning Tuning;
};
