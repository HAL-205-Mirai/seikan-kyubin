#include "Delivery/World/DeliverySite.h"

#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/SpecialCargoRun.h"
#include "DrawDebugHelpers.h"
#include "Ship/SKKBShipPawn.h"

ADeliverySite::ADeliverySite()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ADeliverySite::Initialize(EDeliverySitePurpose InPurpose, float InRadiusCm, FOrderId InOrderId,
	const FDeliveryPlaceRef& InPlace, UOrderBoardComponent* InBoard, UDeliveryRouterComponent* InRouter)
{
	Purpose = InPurpose;
	RadiusCm = InRadiusCm;
	OrderId = InOrderId;
	Place = InPlace;
	Board = InBoard;
	Router = InRouter;
}

void ADeliverySite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this))
	{
		CheckShipArrival(*Ship);
	}

#if ENABLE_DRAW_DEBUG
	if (!IsActorBeingDestroyed())
	{
		const FColor Color = Purpose == EDeliverySitePurpose::Pickup ? FColor::Green : FColor::Yellow;
		DrawDebugSphere(GetWorld(), GetActorLocation(), RadiusCm, 32, Color, false, -1.f, SDPG_World, 5.f);
	}
#endif
}

void ADeliverySite::CheckShipArrival(APawn& Ship)
{
	const FVector ShipLocation = Ship.GetActorLocation();
	const FVector SegmentStart = TrackedShip.Get() == &Ship ? LastShipLocation : ShipLocation;
	TrackedShip = &Ship;
	LastShipLocation = ShipLocation;

	if (!SpecialCargoRun::SegmentHitsSphere(SegmentStart, ShipLocation, { GetActorLocation(), RadiusCm }))
	{
		return;
	}
	if (Purpose == EDeliverySitePurpose::Pickup)
	{
		if (CanShipHoldOrderCargo(Ship))
		{
			Board->TryPickup(OrderId, &Ship);
		}
	}
	else
	{
		Router->ReportShipArrival(&Ship, OrderId, Place);
	}
}

bool ADeliverySite::CanShipHoldOrderCargo(const APawn& Ship) const
{
	const UCargoHoldComponent* Hold = Ship.FindComponentByClass<UCargoHoldComponent>();
	const UDeliveryOrder* Order = Board->FindOrder(OrderId);
	return !Hold || !Order || Hold->CanAccept(Order->GetCargoType());
}

void ADeliverySite::ForgetShipLocation()
{
	TrackedShip.Reset();
}
