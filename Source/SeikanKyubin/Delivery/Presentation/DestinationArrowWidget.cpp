#include "Delivery/Presentation/DestinationArrowWidget.h"

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/Image.h"
#include "Delivery/Presentation/DestinationArrowActor.h"
#include "Delivery/Presentation/DestinationArrowConfig.h"
#include "Delivery/Presentation/DestinationArrowLook.h"
#include "Delivery/Presentation/DestinationArrowPose.h"
#include "Delivery/Presentation/DestinationGuide.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/PlayerController.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"

namespace
{
	constexpr float ArrowMeshLengthCm = 100.f;
}

void UDestinationArrowWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (IsDesignTime())
	{
		return;
	}
	if (DesignerFrame)
	{
		DesignerFrame->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (!Config || !Config->DefaultLook)
	{
		return;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.ObjectFlags = RF_Transient;
	Arrow = GetWorld()->SpawnActor<ADestinationArrowActor>(SpawnParams);
	Arrow->Initialize(*Config);
	Arrow->ApplyLook(*Config->DefaultLook);
	Arrow->AttachToActor(GetOwningPlayer()->PlayerCameraManager, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
}

void UDestinationArrowWidget::NativeDestruct()
{
	if (Arrow)
	{
		Arrow->Destroy();
		Arrow = nullptr;
	}
	Super::NativeDestruct();
}

void UDestinationArrowWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Arrow)
	{
		return;
	}
	if (const TOptional<FTransform> Pose = FindArrowPose(MyGeometry))
	{
		Arrow->Refresh(*Pose);
	}
	else
	{
		Arrow->Hide();
	}
}

TOptional<FTransform> UDestinationArrowWidget::FindArrowPose(const FGeometry& MyGeometry) const
{
	const TOptional<FVector> Direction = FindDirectionInCameraSpace();
	if (!Direction.IsSet())
	{
		return {};
	}
	const APlayerController* Player = GetOwningPlayer();
	const FVector2D LocalSize = MyGeometry.GetLocalSize();
	if (LocalSize.X <= 0.0 || LocalSize.Y <= 0.0)
	{
		return {};
	}
	// Deprojection follows the view's real projection, whichever FOV axis the aspect ratio constraint keeps.
	const FRotator CameraRotation = Player->PlayerCameraManager->GetCameraRotation();
	const auto SlotPointAtDepth = [&](const FVector2D& Local) -> TOptional<FVector>
	{
		FVector2D PixelPosition;
		FVector2D ViewportPosition;
		USlateBlueprintLibrary::LocalToViewport(this, MyGeometry, Local, PixelPosition, ViewportPosition);
		FVector RayOrigin;
		FVector RayDirection;
		if (!Player->DeprojectScreenPositionToWorld(PixelPosition.X, PixelPosition.Y, RayOrigin, RayDirection))
		{
			return {};
		}
		return DestinationArrowPose::PointAtDepth(CameraRotation.UnrotateVector(RayDirection), Config->DepthCm);
	};
	const TOptional<FVector> Centre = SlotPointAtDepth(LocalSize * 0.5);
	const TOptional<FVector> Top = SlotPointAtDepth(FVector2D(LocalSize.X * 0.5, 0.0));
	const TOptional<FVector> Bottom = SlotPointAtDepth(FVector2D(LocalSize.X * 0.5, LocalSize.Y));
	if (!Centre || !Top || !Bottom)
	{
		return {};
	}
	const double LengthCm = FVector::Distance(*Top, *Bottom) * Config->LengthInSlot;
	return FTransform(
		DestinationArrowPose::TiltedArrowRotation(*Direction, Config->ViewElevationDeg),
		*Centre,
		FVector(LengthCm / ArrowMeshLengthCm));
}

TOptional<FVector> UDestinationArrowWidget::FindDirectionInCameraSpace() const
{
	const ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	const ASKKBGameState* GameState = GetWorld()->GetGameState<ASKKBGameState>();
	const APlayerController* Player = GetOwningPlayer();
	if (!Ship || !GameState || !Player || !Player->PlayerCameraManager)
	{
		return {};
	}
	TArray<FOrderId> OrdersInFlight;
	for (const FCargoShot& Shot : GameState->GetCargoShot()->GetShots())
	{
		OrdersInFlight.Add(Shot.OrderId);
	}
	TArray<FVector> StopLocations;
	for (const DestinationGuide::FStop& Stop : DestinationGuide::CurrentStops(GameState->GetOrderBoard()->GetOrders(), OrdersInFlight))
	{
		if (Stop.Kind == DestinationGuide::EStopKind::ShootingGate)
		{
			StopLocations.Append(GameState->GetDeliveryRouter()->GetShootingGateLocations());
		}
		else if (const APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(GetWorld(), Stop.Place.SystemId, Stop.Place.PlanetId))
		{
			StopLocations.Add(Planet->GetActorLocation());
		}
	}
	const USKKBExpresswayRiderComponent* Rider = Ship->ExpresswayRider;
	const ASKKBExpressway* RiddenExpressway = Rider->GetRide() == ESKKBExpresswayRide::Riding ? Rider->GetExpressway() : nullptr;
	TArray<DestinationGuide::FExpresswayEnds> Expressways;
	for (const ASKKBExpressway* Expressway : TActorRange<ASKKBExpressway>(GetWorld()))
	{
		const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
		Expressways.Add({ Shape.GateACm, Shape.GateBCm, Expressway == RiddenExpressway });
	}
	const FVector ShipLocation = Ship->GetActorLocation();
	const TOptional<FVector> Destination = DestinationGuide::NextWaypoint(ShipLocation, StopLocations, Expressways);
	if (!Destination.IsSet())
	{
		return {};
	}
	return Player->PlayerCameraManager->GetCameraRotation().UnrotateVector(*Destination - ShipLocation);
}
