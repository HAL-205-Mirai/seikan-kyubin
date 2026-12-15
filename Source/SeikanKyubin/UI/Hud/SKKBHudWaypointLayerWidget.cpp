#include "UI/Hud/SKKBHudWaypointLayerWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Cargo/CargoTargetingComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/DestinationGuide.h"
#include "Delivery/Presentation/DestinationGuideWorld.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpressway.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "UI/Hud/SKKBHudWaypointRanges.h"
#include "UI/Hud/SKKBHudWaypointWidget.h"

namespace
{
	constexpr double CentimetresPerMetre = 100.0;

	/** The cargo icon of the first Offered order that picks up at Place; null when it has none. */
	UTexture2D* PickupIconAt(const TArray<TObjectPtr<UDeliveryOrder>>& Orders, const FDeliveryPlaceRef& Place)
	{
		for (const UDeliveryOrder* Order : Orders)
		{
			if (Order->GetState() == EOrderState::Offered && Order->GetPickupPlace() == Place)
			{
				const UCargoTypeDefinition* Cargo = Order->GetCargoType();
				return Cargo ? Cargo->HudIcon : nullptr;
			}
		}
		return nullptr;
	}
}

void USKKBHudWaypointLayerWidget::SetAvoidedWidgets(TConstArrayView<UWidget*> Widgets)
{
	AvoidedWidgets.Reset();
	for (UWidget* Widget : Widgets)
	{
		AvoidedWidgets.Add(Widget);
	}
}

void USKKBHudWaypointLayerWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!MarkerClass || !MarkerCanvas)
	{
		return;
	}

	const FVector2D LayerSize = MyGeometry.GetLocalSize();
	TArray<FSKKBHudWaypointMarker> Markers = Ranges
		? SKKBHudWaypoint::Build(CollectTargets(LayerSize), LayerSize, Ranges->GetBands(), Tuning, SKKBHudWaypoint::VisibleRectsInLayer(AvoidedWidgets, MyGeometry))
		: TArray<FSKKBHudWaypointMarker>();
	Motion.Advance(Markers, InDeltaTime, Tuning.SmoothingSpeed, Tuning);

	TArray<FSKKBHudWaypointKey> Keys;
	for (const FSKKBHudWaypointMarker& Marker : Markers)
	{
		Keys.Add(Marker.Key);
	}
	Fades.Advance(Keys, InDeltaTime);

	const FVector2D IconCentrePivot = SKKBHudWaypoint::IconCentrePivot(Tuning.ReservedBox);
	PaintedLines.Reset();
	for (int32 Index = 0; Index < Markers.Num(); ++Index)
	{
		const FSKKBHudWaypointMarker& Marker = Markers[Index];
		const float Opacity = Fades.OpacityOf(Marker.Key, Tuning.FadeInSeconds);
		USKKBHudWaypointWidget* Widget = MarkerWidgetAt(Index);
		Widget->Apply(Marker, Opacity);
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		Widget->SetRenderTransformPivot(IconCentrePivot);
		Widget->SetRenderScale(FVector2D(Marker.Scale));
		Cast<UCanvasPanelSlot>(Widget->Slot)->SetPosition(Marker.Centre - FVector2D(Tuning.ReservedBox.Left, Tuning.ReservedBox.Top));
		if (Marker.Line)
		{
			PaintedLines.Add({ *Marker.Line, Opacity });
		}
	}
	for (int32 Index = Markers.Num(); Index < MarkerPool.Num(); ++Index)
	{
		MarkerPool[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
}

int32 USKKBHudWaypointLayerWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 ChildrenLayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const int32 LineLayerId = ChildrenLayerId + 1;
	const float WidgetOpacity = InWidgetStyle.GetColorAndOpacityTint().A;

	const auto DrawLine = [&](const FSKKBHudWaypointLine& Line, const FVector2D& Offset, FLinearColor Colour, float Opacity)
	{
		Colour.A *= Opacity * WidgetOpacity;
		const TArray<FVector2f> Points = { FVector2f(Line.Start + Offset), FVector2f(Line.End + Offset) };
		FSlateDrawElement::MakeLines(OutDrawElements, LineLayerId, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Colour, true, LineThickness);
	};
	for (const FPaintedLine& Painted : PaintedLines)
	{
		DrawLine(Painted.Line, LineShadowOffset, LineShadowColor, Painted.Opacity);
		DrawLine(Painted.Line, FVector2D::ZeroVector, LineColor, Painted.Opacity);
	}
	return LineLayerId;
}

TArray<FSKKBHudWaypointTarget> USKKBHudWaypointLayerWidget::CollectTargets(const FVector2D& LayerSize) const
{
	TArray<FSKKBHudWaypointTarget> Targets;
	const ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	const ASKKBGameState* GameState = GetWorld()->GetGameState<ASKKBGameState>();
	APlayerController* Player = GetOwningPlayer();
	if (!Ship || !GameState || !Player || !Player->PlayerCameraManager || LayerSize.X <= 0.0 || LayerSize.Y <= 0.0)
	{
		return Targets;
	}

	const TArray<TObjectPtr<UDeliveryOrder>>& Orders = GameState->GetOrderBoard()->GetOrders();
	TArray<FOrderId> OrdersInFlight;
	for (const FCargoShot& Shot : GameState->GetCargoShot()->GetShots())
	{
		OrdersInFlight.Add(Shot.OrderId);
	}
	const bool bCarrying = Orders.ContainsByPredicate([](const UDeliveryOrder* Order) { return Order->GetState() == EOrderState::Carrying; });
	const ESKKBHudWaypointKind Kind = bCarrying ? ESKKBHudWaypointKind::Destination : ESKKBHudWaypointKind::Pickup;

	const APlayerCameraManager& Camera = *Player->PlayerCameraManager;
	const FVector CameraLocation = Camera.GetCameraLocation();
	const FRotator CameraRotation = Camera.GetCameraRotation();
	const float FovDeg = Camera.GetFOVAngle();
	const FVector ShipLocation = Ship->GetActorLocation();

	const TArray<FVector> ShootingGates = GameState->GetDeliveryRouter()->GetShootingGateLocations();
	const TArray<DestinationGuide::FExpresswayEnds> Expressways = DestinationGuide::CollectExpressways(*GetWorld(), *Ship);
	TMap<FVector, double> GateRadiusCmByEntry;
	for (const ASKKBExpressway* Expressway : TActorRange<ASKKBExpressway>(GetWorld()))
	{
		const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
		GateRadiusCmByEntry.Add(Shape.GateACm, Shape.GateRadiusCm);
		GateRadiusCmByEntry.Add(Shape.GateBCm, Shape.GateRadiusCm);
	}

	const TArray<DestinationGuide::FStop> Stops = DestinationGuide::CurrentStops(Orders, OrdersInFlight);
	TArray<FDeliveryPlaceRef> Places;
	for (const DestinationGuide::FStop& Stop : Stops)
	{
		Places.AddUnique(Stop.Place);
	}

	TSet<FVector> SeenPoints;
	for (const FDeliveryPlaceRef& Place : Places)
	{
		const APlanet* Planet = Stops.Contains(DestinationGuide::FStop{ DestinationGuide::EStopKind::Planet, Place })
			? AStellarSystemActor::FindPlanetInWorld(GetWorld(), Place.SystemId, Place.PlanetId)
			: nullptr;
		const bool bGateShot = Stops.Contains(DestinationGuide::FStop{ DestinationGuide::EStopKind::ShootingGate, Place });
		TArray<FVector> StopPoints = bGateShot ? ShootingGates : TArray<FVector>();
		if (Planet)
		{
			StopPoints.Add(Planet->GetActorLocation());
		}
		const TOptional<FVector> Waypoint = DestinationGuide::NextWaypoint(ShipLocation, StopPoints, Expressways);
		if (!Waypoint)
		{
			continue;
		}

		const FVector Point = *Waypoint;
		if (SeenPoints.Contains(Point))
		{
			continue;
		}
		SeenPoints.Add(Point);

		const bool bPlanet = Planet && Point == Planet->GetActorLocation();
		const double* EntryRadiusCm = GateRadiusCmByEntry.Find(Point);
		const double DrawnRadiusCm = bPlanet ? Planet->GetBodyRadiusCm() : (!StopPoints.Contains(Point) && EntryRadiusCm ? *EntryRadiusCm : 0.0);
		const double SurfaceRadiusCm = bPlanet ? DrawnRadiusCm : 0.0;
		const FVector ViewPos = CameraRotation.UnrotateVector(Point - CameraLocation);
		FVector2D Position = FVector2D::ZeroVector;
		const bool bOnScreen = SKKBHudWaypoint::IsDeeperThanSphere(ViewPos, FMath::Max(SurfaceRadiusCm, DrawnRadiusCm), GNearClippingPlane)
			&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Player, Point, Position, true)
			&& Position.X >= 0.0 && Position.X <= LayerSize.X && Position.Y >= 0.0 && Position.Y <= LayerSize.Y;

		FSKKBHudWaypointTarget Target;
		// A planet orbits, so its position is no identity; gates and expressway entries stand still.
		Target.Id = bPlanet ? Planet->GetUniqueID() : GetTypeHash(Point);
		Target.Kind = Kind;
		Target.bOffScreen = !bOnScreen;
		if (!bCarrying)
		{
			Target.Icon = PickupIconAt(Orders, Place);
		}
		if (bOnScreen)
		{
			Target.Centre = Position;
			Target.Radius = CargoTargeting::ProjectedRadiusPx(ViewPos, DrawnRadiusCm, FovDeg, LayerSize.X);
		}
		else
		{
			Target.EdgeDirection = SKKBHudWaypoint::EdgeDirectionOfView(ViewPos);
		}
		Target.DistanceM = static_cast<float>(FMath::Max(0.0, FVector::Distance(ShipLocation, Point) - SurfaceRadiusCm) / CentimetresPerMetre);
		Targets.Add(Target);
	}
	return Targets;
}

TArray<FBox2D> SKKBHudWaypoint::VisibleRectsInLayer(TConstArrayView<TWeakObjectPtr<UWidget>> Widgets, const FGeometry& LayerGeometry)
{
	TArray<FBox2D> Rects;
	for (const TWeakObjectPtr<UWidget>& Weak : Widgets)
	{
		const UWidget* Widget = Weak.Get();
		if (!Widget || !Widget->IsVisible())
		{
			continue;
		}
		const FGeometry& Geometry = Widget->GetCachedGeometry();
		const FVector2D Size = Geometry.GetLocalSize();
		if (Size.X <= 0.0 || Size.Y <= 0.0)
		{
			continue;
		}
		FBox2D Box(ForceInit);
		for (const FVector2D& Corner : { FVector2D(0.0, 0.0), FVector2D(Size.X, 0.0), FVector2D(0.0, Size.Y), Size })
		{
			Box += LayerGeometry.AbsoluteToLocal(Geometry.LocalToAbsolute(Corner));
		}
		Rects.Add(Box);
	}
	return Rects;
}

USKKBHudWaypointWidget* USKKBHudWaypointLayerWidget::MarkerWidgetAt(int32 Index)
{
	while (MarkerPool.Num() <= Index)
	{
		USKKBHudWaypointWidget* Widget = CreateWidget<USKKBHudWaypointWidget>(this, MarkerClass);
		UCanvasPanelSlot* CanvasSlot = MarkerCanvas->AddChildToCanvas(Widget);
		CanvasSlot->SetAutoSize(true);
		CanvasSlot->SetAnchors(FAnchors(0.f, 0.f));
		CanvasSlot->SetAlignment(FVector2D::ZeroVector);
		MarkerPool.Add(Widget);
	}
	return MarkerPool[Index];
}
