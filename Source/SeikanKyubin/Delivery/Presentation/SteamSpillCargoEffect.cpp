#include "Delivery/Presentation/SteamSpillCargoEffect.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoRule.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

float SteamSpill::PickSpillSide(const FVector& CargoRight, const FVector& WorldUp)
{
	return FVector::DotProduct(CargoRight, WorldUp) > 0.0 ? -1.f : 1.f;
}

void USteamSpillCargoEffect::Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule)
{
	Super::Begin(InBody, InRule);
	SteamChild = AddNiagara(Steam);
}

void USteamSpillCargoEffect::Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame)
{
	Super::Advance(DeltaS, Frame);
	if (bSpilled || !Rule || !Rule->HasFailed() || !IsValid(Body))
	{
		return;
	}
	bSpilled = true;
	if (IsValid(SteamChild))
	{
		SteamChild->Deactivate();
	}
	if (UNiagaraComponent* SpillChild = AddNiagara(Spill, false))
	{
		SpillChild->SetVariableFloat(SteamSpillFxParams::SpillSide, SteamSpill::PickSpillSide(Body->GetRightVector(), FVector::UpVector));
		SpillChild->SetVariableFloat(SteamSpillFxParams::LeakDelay, LeakDelaySeconds);
		SpillChild->SetVariableFloat(SteamSpillFxParams::LeakPeriod, LeakPeriodSeconds);
		SpillChild->Activate(true);
	}
}
