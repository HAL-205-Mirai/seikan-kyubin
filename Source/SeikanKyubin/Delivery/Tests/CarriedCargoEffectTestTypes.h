#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Presentation/CarriedCargoEffect.h"
#include "CarriedCargoEffectTestTypes.generated.h"

/** Records the calls a carried item's effect gets, and attaches one scene component child to the body in Begin. */
UCLASS()
class URecordingCarriedCargoEffect : public UCarriedCargoEffect
{
	GENERATED_BODY()

public:
	virtual void Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule) override
	{
		Super::Begin(InBody, InRule);
		++BeginCalls;
		BeganBody = &InBody;
		BeganRule = InRule;
		bCouldDeliverAtBegin = InRule && InRule->CanDeliver();
		Child = NewObject<USceneComponent>(InBody.GetOwner());
		Child->SetupAttachment(&InBody);
		Child->RegisterComponent();
		Begun.Add(this);
	}

	virtual void Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame) override
	{
		Super::Advance(DeltaS, Frame);
		++AdvanceCalls;
		LastDeltaS = DeltaS;
		LastFrame = Frame;
	}

	virtual void End() override
	{
		Super::End();
		++EndCalls;
	}

	UNiagaraComponent* AddInactiveNiagara(UNiagaraSystem* System)
	{
		return AddNiagara(System, false);
	}

	int32 BeginCalls = 0;
	int32 AdvanceCalls = 0;
	int32 EndCalls = 0;
	float LastDeltaS = 0.f;
	FCarriedCargoEffectFrame LastFrame;
	TWeakObjectPtr<UStaticMeshComponent> BeganBody;
	TWeakObjectPtr<const UCargoRule> BeganRule;
	bool bCouldDeliverAtBegin = false;
	TWeakObjectPtr<USceneComponent> Child;

	/** Every instance whose Begin ran, in order; a spec clears it before use. */
	inline static TArray<TWeakObjectPtr<URecordingCarriedCargoEffect>> Begun;
};
