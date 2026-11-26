#include "Delivery/Presentation/CargoShotVisualComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Presentation/CargoShotPath.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"

namespace
{
	/** Built by hand: the library's spawn helpers return null without a renderer, which a spec runs under. The caller places, sets floats and activates it. */
	UNiagaraComponent* MakeEffect(AActor& Owner, UNiagaraSystem& System, USceneComponent* Parent, bool bAutoDestroy,
		const FLinearColor& Color)
	{
		UNiagaraComponent* Effect = NewObject<UNiagaraComponent>(&Owner);
		Effect->SetAutoActivate(false);
		Effect->SetAsset(&System);
		Effect->SetAutoDestroy(bAutoDestroy);
		if (Parent)
		{
			Effect->SetupAttachment(Parent);
		}
		Effect->RegisterComponent();
		Effect->SetVariableLinearColor(CargoShotFxParams::Color, Color);
		return Effect;
	}

	FQuat FlightRotation(const FCargoShotDrawing& Drawing, const UCargoShotMotion* Motion, double Alpha, const FVector& Direction)
	{
		const FQuat AlongPath = Direction.ToOrientationQuat();
		if (!Drawing.bAdopted || !Motion || Motion->LaunchTurnShare <= 0.f)
		{
			return AlongPath;
		}
		return FQuat::Slerp(Drawing.AdoptedRotation, AlongPath, FMath::Clamp(Alpha / Motion->LaunchTurnShare, 0.0, 1.0));
	}
}

UCargoShotVisualComponent::UCargoShotVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UCargoShotVisualComponent::Refresh()
{
	const UCargoShotComponent* Shots = GetOwner()->FindComponentByClass<UCargoShotComponent>();
	TSet<int32> LiveOrders;
	if (Shots)
	{
		for (const FCargoShot& Shot : Shots->GetShots())
		{
			LiveOrders.Add(Shot.OrderId.Value);
			FCargoShotDrawing* Drawing = DrawingByOrder.Find(Shot.OrderId.Value);
			if (!Drawing)
			{
				UStaticMeshComponent* NewMesh = CreateMesh(Shot);
				if (!NewMesh)
				{
					continue;
				}
				Drawing = &DrawingByOrder.Add(Shot.OrderId.Value);
				Drawing->Mesh = NewMesh;
				Drawing->Trail = CreateTrail(Shot, *NewMesh);
			}

			const UCargoShotMotion* Motion = Shot.CargoType ? Shot.CargoType->ShotMotion.Get() : nullptr;
			const FVector PathStart = Drawing->bAdopted ? Drawing->AdoptedLocation : Shot.StartLocation;
			const CargoShotPath::FPath Path = CargoShotPath::Make(PathStart, Shot.StartDirection,
				Shots->GetTargetLocation(Shot), Motion ? Motion->LaunchStraightRatio : 0.f, Motion ? Motion->CurveHeightRatio : 0.f);
			const double Alpha = Shot.GetAlpha();
			const double Progress = Drawing->bAdopted && Motion
				? CargoShotPath::LaunchProgress(Alpha, Drawing->StartSpeedShare, Motion->LaunchEaseExponent)
				: Alpha;
			const FVector Location = Path.LocationAt(Progress);
			const FVector Direction = Path.DirectionAt(Progress);
			Drawing->Mesh->SetWorldLocationAndRotation(Location, FlightRotation(*Drawing, Motion, Alpha, Direction));
			Drawing->LastDirection = Direction;
			WriteTrailVelocity(*Drawing, Location, Shot.ElapsedS);
		}
	}

	for (auto It = DrawingByOrder.CreateIterator(); It; ++It)
	{
		if (!LiveOrders.Contains(It.Key()))
		{
			DestroyDrawing(It.Value());
			It.RemoveCurrent();
		}
	}
}

void UCargoShotVisualComponent::AdoptCargoMesh(FOrderId OrderId, UStaticMeshComponent* Mesh, const FVector& ShipVelocityCmS)
{
	FCargoShotDrawing& Drawing = DrawingByOrder.FindOrAdd(OrderId.Value);
	DestroyDrawing(Drawing);
	Drawing = FCargoShotDrawing();
	USceneComponent* PlaceOnShip = Mesh->GetAttachParent();
	const FVector LocationOnShip = Mesh->GetRelativeLocation();
	Mesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	Drawing.Mesh = Mesh;
	Drawing.bAdopted = true;
	Drawing.AdoptedLocation = Mesh->GetComponentLocation();
	Drawing.AdoptedRotation = Mesh->GetComponentQuat();
	Mesh->SetMobility(EComponentMobility::Movable);

	const UCargoShotComponent* Shots = GetOwner()->FindComponentByClass<UCargoShotComponent>();
	const FCargoShot* Shot = Shots
		? Shots->GetShots().FindByPredicate([OrderId](const FCargoShot& Each) { return Each.OrderId == OrderId; })
		: nullptr;
	if (!Shot)
	{
		return;
	}
	// The straight distance stands in for the path's length.
	const double DistanceCm = FVector::Distance(Drawing.AdoptedLocation, Shots->GetTargetLocation(*Shot));
	const UCargoShotMotion* Motion = Shot->CargoType ? Shot->CargoType->ShotMotion.Get() : nullptr;
	const double StartSpeedCmS = ShipVelocityCmS.Size() + (Motion ? Motion->LaunchLeadSpeedCmS : 0.f);
	Drawing.StartSpeedShare = DistanceCm > 0.0 ? FMath::Clamp(StartSpeedCmS * Shot->DurationS / DistanceCm, 0.0, 1.0) : 1.0;
	Drawing.Trail = CreateTrail(*Shot, *Mesh);
	if (PlaceOnShip && Motion && Motion->LaunchEffect)
	{
		UNiagaraComponent* Launch = MakeEffect(*GetOwner(), *Motion->LaunchEffect, PlaceOnShip, true, Motion->LaunchColor);
		Launch->SetRelativeLocation(LocationOnShip);
		Launch->Activate(true);
		LastLaunch = Launch;
		++LaunchesPlayed;
	}
}

UStaticMeshComponent* UCargoShotVisualComponent::GetMesh(int32 OrderIdValue) const
{
	const FCargoShotDrawing* Drawing = DrawingByOrder.Find(OrderIdValue);
	return Drawing ? Drawing->Mesh.Get() : nullptr;
}

UNiagaraComponent* UCargoShotVisualComponent::GetTrail(int32 OrderIdValue) const
{
	const FCargoShotDrawing* Drawing = DrawingByOrder.Find(OrderIdValue);
	return Drawing ? Drawing->Trail.Get() : nullptr;
}

UStaticMeshComponent* UCargoShotVisualComponent::CreateMesh(const FCargoShot& Shot) const
{
	const UCargoTypeDefinition* CargoType = Shot.CargoType;
	UStaticMesh* StaticMesh = CargoType ? CargoType->Look.Mesh.LoadSynchronous() : nullptr;
	if (!StaticMesh)
	{
		return nullptr;
	}
	const FCarriedCargoLook& Look = CargoType->Look;
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(GetOwner());
	Mesh->SetStaticMesh(StaticMesh);
	if (UMaterialInterface* Material = Look.Material.LoadSynchronous())
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, Material);
		}
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->RegisterComponent();
	Mesh->SetWorldScale3D(Look.Scale);
	return Mesh;
}

UNiagaraComponent* UCargoShotVisualComponent::CreateTrail(const FCargoShot& Shot, UStaticMeshComponent& Mesh) const
{
	const UCargoShotMotion* Motion = Shot.CargoType ? Shot.CargoType->ShotMotion.Get() : nullptr;
	if (!Motion || !Motion->TrailEffect)
	{
		return nullptr;
	}
	UNiagaraComponent* Trail = MakeEffect(*GetOwner(), *Motion->TrailEffect, &Mesh, false, Motion->TrailColor);
	Trail->SetUsingAbsoluteScale(true);
	Trail->Activate(true);
	return Trail;
}

void UCargoShotVisualComponent::WriteTrailVelocity(FCargoShotDrawing& Drawing, const FVector& Location, double ElapsedS)
{
	const double StepS = ElapsedS - Drawing.LastElapsedS;
	if (Drawing.Trail && (!Drawing.LastLocation || StepS > 0.0))
	{
		const FVector Velocity = Drawing.LastLocation ? (Location - *Drawing.LastLocation) / StepS : FVector::ZeroVector;
		Drawing.Trail->SetVariableVec3(CargoShotFxParams::Velocity, Velocity);	}
	if (!Drawing.LastLocation || StepS > 0.0)
	{
		Drawing.LastLocation = Location;
		Drawing.LastElapsedS = ElapsedS;
	}
}

void UCargoShotVisualComponent::HandleFact(const FDeliveryFact& Fact)
{
	if (Fact.Type == DeliveryTags::CargoDelivered)
	{
		PlayImpactAndRemoveDrawing(Fact.OrderId, Fact.Place, Fact.CargoType.Get());
	}
}

void UCargoShotVisualComponent::HandleShotLandedUndelivered(const FCargoShot& Shot)
{
	PlayImpactAndRemoveDrawing(Shot.OrderId, Shot.Target, Shot.CargoType);
}

void UCargoShotVisualComponent::PlayImpactAndRemoveDrawing(FOrderId OrderId, const FDeliveryPlaceRef& Place,
	const UCargoTypeDefinition* CargoType)
{
	FCargoShotDrawing* Drawing = DrawingByOrder.Find(OrderId.Value);
	if (!Drawing)
	{
		return;
	}

	APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(GetWorld(), Place.SystemId, Place.PlanetId);
	if (Planet)
	{
		const UCargoShotMotion* Motion = CargoType ? CargoType->ShotMotion.Get() : nullptr;
		if (Motion && Motion->ImpactEffect)
		{
			UNiagaraComponent* Impact = MakeEffect(*GetOwner(), *Motion->ImpactEffect, Planet->GetRootComponent(), true, Motion->ImpactColor);
			Impact->SetVariableFloat(CargoShotFxParams::StartRadius, Planet->GetBodyRadiusCm());
			Impact->SetVariableFloat(CargoShotFxParams::Radius, Motion->ImpactRadiusCm);
			Impact->Activate(true);
			LastImpact = Impact;
			++ImpactsPlayed;
		}
		// The hit direction points from the planet's centre to the side the cargo came from, as the handover motion's does.
		Planet->PlayImpulse(-Drawing->LastDirection);
	}

	DestroyDrawing(*Drawing);
	DrawingByOrder.Remove(OrderId.Value);
}

void UCargoShotVisualComponent::ReleaseTrail(FCargoShotDrawing& Drawing) const
{
	if (UNiagaraComponent* Trail = Drawing.Trail)
	{
		Trail->SetAutoDestroy(true);
		Trail->Deactivate();
		Trail->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	}
	Drawing.Trail = nullptr;
}

void UCargoShotVisualComponent::DestroyDrawing(FCargoShotDrawing& Drawing) const
{
	ReleaseTrail(Drawing);
	if (Drawing.Mesh)
	{
		Drawing.Mesh->DestroyComponent();
	}
	Drawing.Mesh = nullptr;
}

void UCargoShotVisualComponent::BeginPlay()
{
	Super::BeginPlay();

	Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>();
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		FactHandle = RoundEvents->OnFact.AddUObject(this, &UCargoShotVisualComponent::HandleFact);
	}
	RoundCargoShots = GetOwner()->FindComponentByClass<UCargoShotComponent>();
	if (UCargoShotComponent* RoundShots = RoundCargoShots.Get())
	{
		ShotLandedHandle = RoundShots->OnShotLandedUndelivered.AddUObject(this, &UCargoShotVisualComponent::HandleShotLandedUndelivered);
	}
}

void UCargoShotVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		RoundEvents->OnFact.Remove(FactHandle);
	}
	if (UCargoShotComponent* RoundShots = RoundCargoShots.Get())
	{
		RoundShots->OnShotLandedUndelivered.Remove(ShotLandedHandle);
	}
	for (TPair<int32, FCargoShotDrawing>& Entry : DrawingByOrder)
	{
		if (Entry.Value.Trail)
		{
			Entry.Value.Trail->DestroyComponent();
		}
		if (Entry.Value.Mesh)
		{
			Entry.Value.Mesh->DestroyComponent();
		}
	}
	DrawingByOrder.Reset();
	Super::EndPlay(EndPlayReason);
}

void UCargoShotVisualComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Refresh();
}
