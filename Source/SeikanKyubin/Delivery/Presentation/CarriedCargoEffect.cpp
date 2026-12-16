#include "Delivery/Presentation/CarriedCargoEffect.h"

#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

void UCarriedCargoEffect::Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule)
{
	Body = &InBody;
	Rule = InRule;
}

void UCarriedCargoEffect::Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame)
{
	LatestFrame = Frame;
	for (UNiagaraComponent* Child : NiagaraChildren)
	{
		if (IsValid(Child))
		{
			WriteFrame(*Child, Frame);
		}
	}
}

void UCarriedCargoEffect::End()
{
	for (UNiagaraComponent* Child : NiagaraChildren)
	{
		if (IsValid(Child))
		{
			Child->Deactivate();
		}
	}
}

UNiagaraComponent* UCarriedCargoEffect::AddNiagara(UNiagaraSystem* System, bool bActivate)
{
	AActor* Owner = IsValid(Body) ? Body->GetOwner() : nullptr;
	if (!System || !Owner)
	{
		return nullptr;
	}
	// Built by hand: the library's spawn helpers return null without a renderer, which a spec runs under.
	UNiagaraComponent* Child = NewObject<UNiagaraComponent>(Owner);
	Child->SetAutoActivate(false);
	Child->SetAsset(System);
	Child->SetupAttachment(Body);
	// The cargo mesh is placed in TG_PostPhysics; an earlier Niagara tick would use last frame's position.
	Child->SetTickBehavior(ENiagaraTickBehavior::ForceTickLast);
	Child->LightingChannels = Body->LightingChannels;
	Child->RegisterComponent();
	if (LatestFrame)
	{
		WriteFrame(*Child, *LatestFrame);
	}
	if (bActivate)
	{
		Child->Activate(true);
	}
	NiagaraChildren.Add(Child);
	return Child;
}

UMaterialInstanceDynamic* UCarriedCargoEffect::MakeSlotMaterial(FName SlotName)
{
	const int32 SlotIndex = IsValid(Body) ? Body->GetMaterialIndex(SlotName) : INDEX_NONE;
	return SlotIndex == INDEX_NONE ? nullptr : Body->CreateDynamicMaterialInstance(SlotIndex);
}

void UCarriedCargoEffect::WriteFrame(UNiagaraComponent& Child, const FCarriedCargoEffectFrame& Frame) const
{
	Child.SetVariableFloat(CarriedCargoFxParams::Speed01, FMath::Clamp(Frame.ShipSpeedCmS / FMath::Max(FullSpeedCmS, 1.f), 0.f, 1.f));
	Child.SetVariablePosition(CarriedCargoFxParams::ShipLocation, Frame.ShipLocation);
	Child.SetVariableVec3(CarriedCargoFxParams::ShipForward, Frame.ShipForward);
}
