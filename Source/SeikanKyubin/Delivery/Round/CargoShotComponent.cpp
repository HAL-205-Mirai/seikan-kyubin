#include "Delivery/Round/CargoShotComponent.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/SpecialCargoRunComponent.h"
#include "GameFramework/Pawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"

UCargoShotComponent::UCargoShotComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UCargoShotComponent::Launch(FOrderId OrderId, APawn* Ship, const UCargoTypeDefinition* CargoType,
	const FVector& StartLocation, const FVector& StartDirection, const FDeliveryPlaceRef& Target)
{
	FCargoShot Shot;
	Shot.OrderId = OrderId;
	Shot.Ship = Ship;
	Shot.CargoType = CargoType;
	Shot.StartLocation = StartLocation;
	Shot.StartDirection = StartDirection.GetSafeNormal();
	Shot.Target = Target;
	Shot.DurationS = ComputeDurationS(CargoType, Shot);
	Shots.Add(Shot);
	SetComponentTickEnabled(true);
	UE_LOG(LogSpecialCargo, Log, TEXT("Cargo of order %d launched to %s; lands in %.2f s"),
		OrderId.Value, *Target.PlanetId.ToString(), Shot.DurationS);
}

void UCargoShotComponent::Advance(float DeltaS)
{
	TArray<FCargoShot> Landed;
	for (FCargoShot& Shot : Shots)
	{
		Shot.ElapsedS += DeltaS;
		if (Shot.ElapsedS >= Shot.DurationS)
		{
			Landed.Add(Shot);
		}
	}
	Shots.RemoveAll([](const FCargoShot& Shot) { return Shot.ElapsedS >= Shot.DurationS; });
	if (Shots.IsEmpty())
	{
		SetComponentTickEnabled(false);
	}

	UDeliveryRouterComponent* Router = GetOwner()->FindComponentByClass<UDeliveryRouterComponent>();
	if (!Router)
	{
		return;
	}
	for (const FCargoShot& Shot : Landed)
	{
		if (!Router->ReportCargoImpact(Shot.Ship.Get(), Shot.OrderId, Shot.Target, GetTargetLocation(Shot)))
		{
			OnShotLandedUndelivered.Broadcast(Shot);
		}
	}
}

void UCargoShotComponent::CancelShotsOf(const APawn* Ship)
{
	TArray<FCargoShot> Cancelled = Shots.FilterByPredicate([Ship](const FCargoShot& Shot) { return Shot.Ship.Get() == Ship; });
	if (Cancelled.IsEmpty())
	{
		return;
	}
	Shots.RemoveAll([Ship](const FCargoShot& Shot) { return Shot.Ship.Get() == Ship; });
	if (Shots.IsEmpty())
	{
		SetComponentTickEnabled(false);
	}

	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	for (const FCargoShot& Shot : Cancelled)
	{
		UE_LOG(LogSpecialCargo, Log, TEXT("Shot of order %d cancelled: its ship reset"), Shot.OrderId.Value);
		OnShotCancelled.Broadcast(Shot);
		if (Board)
		{
			Board->ReturnToOffered(Shot.OrderId, Shot.Ship.Get());
		}
	}
}

FVector UCargoShotComponent::GetTargetLocation(const FCargoShot& Shot) const
{
	const APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(GetWorld(), Shot.Target.SystemId, Shot.Target.PlanetId);
	return Planet ? Planet->GetActorLocation() : Shot.StartLocation;
}

void UCargoShotComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Shots.Reset();
	Super::EndPlay(EndPlayReason);
}

void UCargoShotComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Advance(DeltaTime);
}

float UCargoShotComponent::ComputeDurationS(const UCargoTypeDefinition* CargoType, const FCargoShot& Shot)
{
	const UCargoShotMotion* Motion = CargoType ? CargoType->ShotMotion.Get() : nullptr;
	if (!Motion)
	{
		if (!bWarnedNoShotMotion)
		{
			bWarnedNoShotMotion = true;
			UE_LOG(LogSpecialCargo, Warning, TEXT("Cargo type %s has no ShotMotion; its shots land at once"),
				CargoType ? *CargoType->GetName() : TEXT("(none)"));
		}
		return 0.f;
	}
	return Motion->GetFlightDurationS(FVector::Distance(Shot.StartLocation, GetTargetLocation(Shot)));
}
