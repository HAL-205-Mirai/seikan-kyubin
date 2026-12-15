#pragma once

#include "CoreMinimal.h"
#include "Delivery/Presentation/CarriedCargoEffect.h"
#include "SteamSpillCargoEffect.generated.h"

/** The user parameters the Spill system exposes. A name the asset lacks does nothing. */
namespace SteamSpillFxParams
{
	/** Float: +1 when the cargo's right side is the lower one, -1 when the left side is. */
	inline const FName SpillSide(TEXT("User.SpillSide"));
	/** Float, in seconds: from the spill to the first leak. */
	inline const FName LeakDelay(TEXT("User.LeakDelay"));
	/** Float, in seconds: between two leaks. */
	inline const FName LeakPeriod(TEXT("User.LeakPeriod"));
}

namespace SteamSpill
{
	/** -1 when the cargo's right side is above the horizontal (the left side is lower), else +1. */
	SEIKANKYUBIN_API float PickSpillSide(const FVector& CargoRight, const FVector& WorldUp);
}

/** グルメ便: steam while the rule holds; when it fails the steam stops and the cargo spills from its lower side, then leaks. */
UCLASS(meta = (DisplayName = "Steam And Spill"))
class SEIKANKYUBIN_API USteamSpillCargoEffect : public UCarriedCargoEffect
{
	GENERATED_BODY()

public:
	virtual void Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule) override;
	virtual void Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame) override;

	/** Plays on the body from the pickup until the rule fails. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UNiagaraSystem> Steam;

	/** Plays once on the failure; it bursts and then leaks from the SteamSpillFxParams. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UNiagaraSystem> Spill;

	/** Written to the Spill system as LeakDelay. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = 0, Units = "s"))
	float LeakDelaySeconds = 0.517f;

	/** Written to the Spill system as LeakPeriod. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = 0, Units = "s"))
	float LeakPeriodSeconds = 0.6f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SteamChild;

	bool bSpilled = false;
};
