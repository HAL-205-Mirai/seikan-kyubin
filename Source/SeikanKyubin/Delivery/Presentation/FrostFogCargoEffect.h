#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Presentation/CarriedCargoEffect.h"
#include "FrostFogCargoEffect.generated.h"

class UMaterialInstanceDynamic;

/** The material parameters the surface material exposes. A name the material lacks does nothing. */
namespace FrostFogFxParams
{
	/** Scalar in [0, 1]: how much frost covers the surface. */
	inline const FName Freeze01(TEXT("Freeze01"));
}

namespace FrostFog
{
	/** The frost the speed rule asks for: 0 while it holds, rising to 1 as the grace runs out, 1 once failed. */
	SEIKANKYUBIN_API float FreezeTarget(const MinSpeedRule::FState& State, const MinSpeedRule::FParams& Params);

	/** A higher target is taken at once; a lower one is approached at 1 per ThawSeconds and never undershot. */
	SEIKANKYUBIN_API float StepFreeze(float Current, float Target, float DeltaS, float ThawSeconds);
}

/** 冷凍便: fog all the time; frost on the surface grows while the ship is too slow, a fully frozen box has failed, and it thaws when the speed is back. */
UCLASS(meta = (DisplayName = "Frost And Fog"))
class SEIKANKYUBIN_API UFrostFogCargoEffect : public UCarriedCargoEffect
{
	GENERATED_BODY()

public:
	virtual void Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule) override;
	virtual void Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame) override;

	float GetFreeze01() const { return Freeze01; }

	/** Plays on the body from the pickup. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UNiagaraSystem> Fog;

	/** The body's material slot that takes the frost. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	FName SurfaceSlot = TEXT("M_SC_C17_Surface");

	/** Time from full frost to none once the speed is back. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = 0, Units = "s"))
	float ThawSeconds = 0.5f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SurfaceMaterial;

	float Freeze01 = 0.f;
};
