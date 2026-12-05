#include "Delivery/Round/CargoShotComponent.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/SpecialCargoRunComponent.h"
#include "GameFramework/Pawn.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"

UCargoShotComponent::UCargoShotComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

uint64 UCargoShotComponent::Launch(FOrderId OrderId, APawn* Ship, const UCargoTypeDefinition* CargoType,
	const FVector& StartLocation, const FVector& StartDirection, const FDeliveryPlaceRef& Target)
{
	FCargoShot Shot;
	Shot.OrderId = OrderId;
	Shot.ShotId = NextShotId++;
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
	return Shot.ShotId;
}

void UCargoShotComponent::Advance(float DeltaS)
{
	TArray<uint64> Landed;
	for (FCargoShot& Shot : Shots)
	{
		Shot.ElapsedS += DeltaS;
		if (Shot.ElapsedS >= Shot.DurationS)
		{
			Landed.Add(Shot.ShotId);
		}
	}
	UDeliveryRouterComponent* Router = GetOwner()->FindComponentByClass<UDeliveryRouterComponent>();
	for (const uint64 ShotId : Landed)
	{
		// A delivery listener can reset the ship before another due shot is processed.
		const int32 Index = Shots.IndexOfByPredicate([ShotId](const FCargoShot& Shot) { return Shot.ShotId == ShotId; });
		if (Index == INDEX_NONE)
		{
			continue;
		}
		const FCargoShot Shot = Shots[Index];
		Shots.RemoveAt(Index);
		const APlanet* Planet = FindTargetPlanet(Shot);
		const bool bLauncherGoneInPlay = !Shot.Ship.IsValid() && UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner());
		if (!Planet || bLauncherGoneInPlay)
		{
			CancelShot(Shot);
		}
		else if (Router && !Router->ReportLandedCargoShot(Shot, Planet->GetActorLocation()))
		{
			OnShotLandedUndelivered.Broadcast(Shot);
		}
	}
	if (Shots.IsEmpty())
	{
		SetComponentTickEnabled(false);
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

	for (const FCargoShot& Shot : Cancelled)
	{
		UE_LOG(LogSpecialCargo, Log, TEXT("Shot of order %d cancelled: its ship reset"), Shot.OrderId.Value);
		CancelShot(Shot);
	}
}

void UCargoShotComponent::CancelShot(const FCargoShot& Shot)
{
	OnShotCancelled.Broadcast(Shot);
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	const UDeliveryOrder* Order = Board ? Board->FindOrder(Shot.OrderId) : nullptr;
	if (Order && Order->GetActiveShotId() == Shot.ShotId && UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		Board->ReturnToOffered(Shot.OrderId, Shot.Ship.Get());
	}
}

FVector UCargoShotComponent::GetTargetLocation(const FCargoShot& Shot) const
{
	const APlanet* Planet = FindTargetPlanet(Shot);
	return Planet ? Planet->GetActorLocation() : Shot.StartLocation;
}

const APlanet* UCargoShotComponent::FindTargetPlanet(const FCargoShot& Shot) const
{
	const APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(GetWorld(), Shot.Target.SystemId, Shot.Target.PlanetId);
	return IsValid(Planet) && !Planet->IsActorBeingDestroyed() ? Planet : nullptr;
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
