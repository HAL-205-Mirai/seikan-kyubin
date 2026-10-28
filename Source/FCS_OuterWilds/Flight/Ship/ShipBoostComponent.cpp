#include "ShipBoostComponent.h"

UShipBoostComponent::UShipBoostComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UShipBoostComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UShipBoostComponent::TickComponent(
	float DeltaTime,
	ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction
)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bIsCharging)
	{
		CurrentCharge += DeltaTime;

		CurrentCharge = FMath::Clamp(CurrentCharge, 0.0f, FMath::Max(CurrentTime, 0.001f));
	}
}

void UShipBoostComponent::StartBoost()
{
	bIsBoosting = true;
}

void UShipBoostComponent::StopBoost()
{
	bIsBoosting = false;
}

void UShipBoostComponent::StartCharging()
{
	bIsCharging = true;
	CurrentCharge = 0.0f;
}

float UShipBoostComponent::ReleaseWarp()
{
	bIsCharging = false;

	float ChargePercent = FMath::Clamp(CurrentCharge / FMath::Max(CurrentTime, 0.001f), 0.0f, 1.0f);

	CurrentCharge = 0.0f;

	return ChargePercent;
}
