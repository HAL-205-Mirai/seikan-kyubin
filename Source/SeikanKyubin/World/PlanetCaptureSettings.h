#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PlanetCaptureSettings.generated.h"

/** How a planet captures a launched cargo and draws the absorb beam. */
USTRUCT(BlueprintType)
struct FPlanetCaptureTuning
{
	GENERATED_BODY()

	/** The capture sphere's radius over the planet's VisualRadius; a larger sphere starts the capture and beam earlier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float CaptureRadiusScale = 1.1f;

	/** cm/s² on a captured cargo's speed: 0 keeps the speed it came in with, above 0 speeds it up, below slows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AccelerationCmS2 = 0.f;

	/** The speed a negative AccelerationCmS2 cannot slow a captured cargo below, so it always reaches the surface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float MinimumSpeedCmS = 100.f;

	/** Seconds the beam keeps making rings after the cargo reaches the surface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float EffectStopDelayS = 0.f;

	/** How far the beam reaches out from the surface, from the innermost ring to the outermost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float BeamLengthCm = 1200.f;

	/** Rings the beam shows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float RingLayers = 4.f;

	/**
	 * cm/s a ring flows toward the surface. BeamLengthCm over this is a ring's lifetime, which must stay within the
	 * warmup of NS_CargoAbsorb (about 2.9 s), or the beam starts without its outer rings.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float RingSpeedCmS = 800.f;

	/** The radius both ring scales multiply; it is the ring sprite's half width, and the material draws the ring at 0.8 of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float RingBaseRadiusCm = 50.f;

	/** The outermost ring's radius over RingBaseRadiusCm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.01")) float OuterRingScale = 4.f;

	/** The innermost ring's radius, on the surface, over RingBaseRadiusCm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float InnerRingScale = 2.f;

	/** Seconds a ring takes to fade in after it appears at the outer end; 0 shows it at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float RingFadeInS = 0.1f;

	/** Seconds a ring takes to fade out before it reaches the surface; 0 removes it at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float RingFadeOutS = 0.2f;

	/** Seconds the whole beam takes to fade in at capture; it starts already full of rings, so each ring's own fade in is long done. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float BeamFadeInS = 0.15f;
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

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_EffectStopDelayS = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_EffectStopDelayS", ClampMin="0")) float EffectStopDelayS = 0.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_BeamLengthCm = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_BeamLengthCm", ClampMin="1")) float BeamLengthCm = 1200.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_RingLayers = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_RingLayers", ClampMin="1")) float RingLayers = 4.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_RingSpeedCmS = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_RingSpeedCmS", ClampMin="1")) float RingSpeedCmS = 800.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_RingBaseRadiusCm = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_RingBaseRadiusCm", ClampMin="0")) float RingBaseRadiusCm = 50.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_OuterRingScale = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_OuterRingScale", ClampMin="0.01")) float OuterRingScale = 4.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_InnerRingScale = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_InnerRingScale", ClampMin="0")) float InnerRingScale = 2.f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_RingFadeInS = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_RingFadeInS", ClampMin="0")) float RingFadeInS = 0.1f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_RingFadeOutS = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_RingFadeOutS", ClampMin="0")) float RingFadeOutS = 0.2f;

	UPROPERTY(EditAnywhere, meta=(InlineEditConditionToggle)) bool bOverride_BeamFadeInS = false;
	UPROPERTY(EditAnywhere, meta=(EditCondition="bOverride_BeamFadeInS", ClampMin="0")) float BeamFadeInS = 0.15f;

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
		Pick(bOverride_EffectStopDelayS, EffectStopDelayS, Shared.EffectStopDelayS);
		Pick(bOverride_BeamLengthCm, BeamLengthCm, Shared.BeamLengthCm);
		Pick(bOverride_RingLayers, RingLayers, Shared.RingLayers);
		Pick(bOverride_RingSpeedCmS, RingSpeedCmS, Shared.RingSpeedCmS);
		Pick(bOverride_RingBaseRadiusCm, RingBaseRadiusCm, Shared.RingBaseRadiusCm);
		Pick(bOverride_OuterRingScale, OuterRingScale, Shared.OuterRingScale);
		Pick(bOverride_InnerRingScale, InnerRingScale, Shared.InnerRingScale);
		Pick(bOverride_RingFadeInS, RingFadeInS, Shared.RingFadeInS);
		Pick(bOverride_RingFadeOutS, RingFadeOutS, Shared.RingFadeOutS);
		Pick(bOverride_BeamFadeInS, BeamFadeInS, Shared.BeamFadeInS);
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
