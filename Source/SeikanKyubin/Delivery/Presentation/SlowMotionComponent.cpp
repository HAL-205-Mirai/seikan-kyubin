#include "Delivery/Presentation/SlowMotionComponent.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/SlowMotion.h"
#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/SpecialCargoRunComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Ship/SKKBShipPawn.h"

USlowMotionComponent::USlowMotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void USlowMotionComponent::HandleFact(const FDeliveryFact& Fact)
{
	const APawn* Ship = Fact.Ship.Get();
	if (!Ship || !Cast<APlayerController>(Ship->GetController()))
	{
		return;
	}
	const UCargoTypeDefinition* CargoType = Fact.CargoType.Get();
	if (Fact.Type == DeliveryTags::CargoPickedUp)
	{
		Play(CargoType ? CargoType->PickupSlowMotion.Get() : nullptr);
	}
	else if (Fact.Type == DeliveryTags::CargoDelivered && Fact.DeliveryMethod != EDestinationKind::GateShot)
	{
		Play(CargoType ? CargoType->DeliverySlowMotion.Get() : nullptr);
	}
	else if (Fact.Type == DeliveryTags::CargoLaunched)
	{
		Play(CargoType ? CargoType->LaunchSlowMotion.Get() : nullptr);
	}
	else if (Fact.Type == DeliveryTags::CargoDropped)
	{
		Stop();
	}
}

void USlowMotionComponent::Play(const USlowMotionPreset* Preset)
{
	if (!Preset)
	{
		return;
	}
	StartScale = GetWorld()->GetWorldSettings()->TimeDilation;
	CurrentPreset = Preset;
	ElapsedRealS = 0.f;
	BindToPlayerShip();
	SetComponentTickEnabled(true);
	UE_LOG(LogSpecialCargo, Log, TEXT("Slow motion %s started: scale %.2f for %.2f s"),
		*Preset->GetName(), Preset->TimeScale, Preset->GetTotalDurationS());
}

void USlowMotionComponent::Stop()
{
	if (const USlowMotionPreset* Preset = CurrentPreset.Get())
	{
		UE_LOG(LogSpecialCargo, Log, TEXT("Slow motion %s ended after %.2f s"), *Preset->GetName(), ElapsedRealS);
	}
	CurrentPreset = nullptr;
	ElapsedRealS = 0.f;
	SetComponentTickEnabled(false);
	if (AWorldSettings* WorldSettings = GetWorld() ? GetWorld()->GetWorldSettings() : nullptr)
	{
		WorldSettings->SetTimeDilation(1.f);
	}
}

void USlowMotionComponent::Advance(float RealDeltaS)
{
	const USlowMotionPreset* Preset = CurrentPreset.Get();
	if (!Preset)
	{
		return;
	}
	ElapsedRealS += RealDeltaS;
	if (ElapsedRealS >= Preset->GetTotalDurationS())
	{
		Stop();
		return;
	}
	GetWorld()->GetWorldSettings()->SetTimeDilation(SlowMotion::ScaleAt(*Preset, ElapsedRealS, StartScale));
}

void USlowMotionComponent::BeginPlay()
{
	Super::BeginPlay();

	Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>();
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		FactHandle = RoundEvents->OnFact.AddUObject(this, &USlowMotionComponent::HandleFact);
	}
}

void USlowMotionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		RoundEvents->OnFact.Remove(FactHandle);
	}
	if (ASKKBShipPawn* OldShip = BoundShip.Get())
	{
		OldShip->OnReset.RemoveDynamic(this, &USlowMotionComponent::HandleShipReset);
	}
	BoundShip.Reset();
	Stop();
	Super::EndPlay(EndPlayReason);
}

void USlowMotionComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	BindToPlayerShip();
	Advance(GetWorld()->DeltaRealTimeSeconds);
}

void USlowMotionComponent::HandleShipReset()
{
	Stop();
}

void USlowMotionComponent::BindToPlayerShip()
{
	ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	if (Ship == BoundShip.Get())
	{
		return;
	}
	if (ASKKBShipPawn* OldShip = BoundShip.Get())
	{
		OldShip->OnReset.RemoveDynamic(this, &USlowMotionComponent::HandleShipReset);
	}
	BoundShip = Ship;
	if (Ship)
	{
		Ship->OnReset.AddDynamic(this, &USlowMotionComponent::HandleShipReset);
	}
}
