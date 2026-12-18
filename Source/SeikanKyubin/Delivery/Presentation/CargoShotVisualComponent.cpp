#include "Delivery/Presentation/CargoShotVisualComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CargoShotCapture.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Presentation/CargoShotPath.h"
#include "Delivery/Presentation/CargoShotRealTime.h"
#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Ship/GateBubble/SKKBGateBubbleComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"

namespace
{
	/** Real seconds the capture fades in over, the same time the delivery site's shell fades out. */
	constexpr float CaptureFadeInS = 0.6f;

	const UCargoShotMotion* ShotMotionOf(const UCargoTypeDefinition* CargoType)
	{
		return CargoType ? CargoType->ShotMotion.Get() : nullptr;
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

UNiagaraComponent* UCargoShotVisualComponent::MakeEffect(AActor& EffectOwner, UNiagaraSystem& System, USceneComponent* Parent,
	const FLinearColor& Color, float DetailScale)
{
	// Built by hand: the library's spawn helpers return null without a renderer, which a spec runs under. The caller places, sets floats and activates it.
	UNiagaraComponent* Effect = NewObject<UNiagaraComponent>(&EffectOwner);
	Effect->SetAutoActivate(false);
	Effect->SetAsset(&System);
	if (Parent)
	{
		Effect->SetupAttachment(Parent);
	}
	Effect->RegisterComponent();
	Effect->SetForceSolo(true);
	UWorld* World = GetWorld();
	if (World)
	{
		Effect->SetCustomTimeDilation(SKKBShotRealTime::RealTimeDilation(*World));
	}
	Effect->SetVariableLinearColor(CargoShotFxParams::Color, Color);
	FLiveEffect& Entry = LiveEffects.AddDefaulted_GetRef();
	Entry.Effect = Effect;
	Entry.DetailScale = DetailScale;
	Entry.StartRealS = World ? World->GetRealTimeSeconds() : 0.0;
	return Effect;
}

void UCargoShotVisualComponent::WriteLiveEffects()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	LiveEffects.RemoveAll([](const FLiveEffect& Entry) { return !IsValid(Entry.Effect.Get()); });
	const SKKBShotRealTime::FPlayerView View = SKKBShotRealTime::PlayerView(*World);
	const FVector CameraLocation = View.bValid ? View.LocationCm : FVector::ZeroVector;
	const float Scale = SKKBShotRealTime::PixelScale(View);
	const float Dilation = SKKBShotRealTime::RealTimeDilation(*World);
	const double NowRealS = World->GetRealTimeSeconds();
	for (const FLiveEffect& Entry : LiveEffects)
	{
		UNiagaraComponent* Effect = Entry.Effect.Get();
		if (!IsValid(Effect))
		{
			continue;
		}
		Effect->SetCustomTimeDilation(Dilation);
		Effect->SetVariableVec3(CargoShotFxParams::CameraLocation, CameraLocation);
		Effect->SetVariableFloat(CargoShotFxParams::PixelScale, Scale * Entry.DetailScale);
		Effect->SetVariableFloat(CargoShotFxParams::AgeS, static_cast<float>(NowRealS - Entry.StartRealS));
		Effect->SetVariableFloat(CargoShotFxParams::ViewDistanceScale, 1.f);
	}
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
			if (!Drawing || !IsValid(Drawing->Mesh))
			{
				UStaticMeshComponent* NewMesh = CreateMesh(Shot);
				if (!NewMesh)
				{
					continue;
				}
				if (Drawing)
				{
					ReleaseTrail(*Drawing);
					DestroyCapture(*Drawing);
				}
				Drawing = &DrawingByOrder.Add(Shot.OrderId.Value);
				Drawing->Mesh = NewMesh;
				Drawing->Trail = CreateTrail(Shot, *NewMesh);
				Drawing->Capture = CreateCapture(Shot);
			}

			const UCargoShotMotion* Motion = ShotMotionOf(Shot.CargoType);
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
			WriteCapture(*Drawing, Shot, Progress, Motion);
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
	WriteLiveEffects();
}

void UCargoShotVisualComponent::AdoptCargoMesh(FOrderId OrderId, UStaticMeshComponent* Mesh, const FVector& ShipVelocityCmS)
{
	FCargoShotDrawing& Drawing = DrawingByOrder.FindOrAdd(OrderId.Value);
	DestroyDrawing(Drawing);
	Drawing = FCargoShotDrawing();
	USceneComponent* PlaceOnShip = Mesh->GetAttachParent();
	ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(Mesh->GetOwner());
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
	const UCargoShotMotion* Motion = ShotMotionOf(Shot->CargoType);
	const double StartSpeedCmS = ShipVelocityCmS.Size() + (Motion ? Motion->LaunchLeadSpeedCmS : 0.f);
	Drawing.StartSpeedShare = DistanceCm > 0.0 ? FMath::Clamp(StartSpeedCmS * Shot->DurationS / DistanceCm, 0.0, 1.0) : 1.0;
	Drawing.Trail = CreateTrail(*Shot, *Mesh);
	Drawing.Capture = CreateCapture(*Shot);
	if (PlaceOnShip && Motion && Motion->LaunchEffect)
	{
		UNiagaraComponent* Launch = MakeEffect(*GetOwner(), *Motion->LaunchEffect, PlaceOnShip, Motion->LaunchColor);
		Launch->SetRelativeLocation(LocationOnShip);
		Launch->Activate(true);
		Launch->SetAutoDestroy(true);
		LastLaunch = Launch;
		++LaunchesPlayed;
	}
	if (PlaceOnShip && Ship && Ship->GateBubble)
	{
		const USlowMotionPreset* SlowMotion = Shot->CargoType ? Shot->CargoType->LaunchSlowMotion.Get() : nullptr;
		const double PopStartS = SlowMotion ? SlowMotion->GetTotalDurationS() : 1.0;
		Ship->GateBubble->Play(Motion ? Motion->Bubble : FSKKBGateBubbleLook(), PopStartS);
		Ship->GateBubble->PlayRim(Motion ? Motion->LaunchHullRim : 0.f);
	}
	WriteLiveEffects();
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

UNiagaraComponent* UCargoShotVisualComponent::GetCapture(int32 OrderIdValue) const
{
	const FCargoShotDrawing* Drawing = DrawingByOrder.Find(OrderIdValue);
	return Drawing ? Drawing->Capture.Get() : nullptr;
}

UStaticMeshComponent* UCargoShotVisualComponent::CreateMesh(const FCargoShot& Shot) const
{
	const UCargoTypeDefinition* CargoType = Shot.CargoType;
	UStaticMeshComponent* Mesh = CargoType ? CargoType->Look.NewMeshComponent(*GetOwner()) : nullptr;
	if (!Mesh)
	{
		return nullptr;
	}
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->RegisterComponent();
	Mesh->SetWorldScale3D(CargoType->Look.Scale);
	return Mesh;
}

UNiagaraComponent* UCargoShotVisualComponent::CreateTrail(const FCargoShot& Shot, UStaticMeshComponent& Mesh)
{
	const UCargoShotMotion* Motion = ShotMotionOf(Shot.CargoType);
	if (!Motion || !Motion->TrailEffect)
	{
		return nullptr;
	}
	UNiagaraComponent* Trail = MakeEffect(*GetOwner(), *Motion->TrailEffect, &Mesh, Motion->TrailColor);
	Trail->SetUsingAbsoluteScale(true);
	Trail->Activate(true);
	return Trail;
}

UNiagaraComponent* UCargoShotVisualComponent::CreateCapture(const FCargoShot& Shot)
{
	const UCargoShotMotion* Motion = ShotMotionOf(Shot.CargoType);
	if (!Motion || !Motion->CaptureEffect)
	{
		return nullptr;
	}
	APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(GetWorld(), Shot.Target.SystemId, Shot.Target.PlanetId);
	if (!IsValid(Planet) || Planet->IsActorBeingDestroyed() || Planet->GetBodyRadiusCm() <= 0.f)
	{
		return nullptr;
	}
	// The planet owns the component, so the Niagara Engine.Owner namespace is the planet.
	UNiagaraComponent* Capture = MakeEffect(*Planet, *Motion->CaptureEffect, Planet->GetRootComponent(), Motion->CaptureColor);
	Capture->Activate(true);
	return Capture;
}

void UCargoShotVisualComponent::WriteCapture(FCargoShotDrawing& Drawing, const FCargoShot& Shot, double Progress, const UCargoShotMotion* Motion)
{
	UWorld* World = GetWorld();
	if (!Drawing.Capture || !World)
	{
		return;
	}
	Drawing.CaptureRingAngleDeg = SKKBCargoShotCapture::RingAngleAt(Drawing.CaptureRingAngleDeg, Progress, World->DeltaRealTimeSeconds);
	APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(World, Shot.Target.SystemId, Shot.Target.PlanetId);
	if (!IsValid(Planet))
	{
		return;
	}
	const SKKBShotRealTime::FPlayerView View = SKKBShotRealTime::PlayerView(*World);
	const double RemainingS = SKKBCargoShotCapture::RemainingRealS(FMath::Max(0.f, Shot.DurationS - Shot.ElapsedS),
		World->GetWorldSettings()->GetEffectiveTimeDilation());
	const float BodyRadiusCm = Planet->GetBodyRadiusCm();
	UNiagaraComponent* Capture = Drawing.Capture;
	Capture->SetVariableFloat(CargoShotFxParams::BodyRadius, BodyRadiusCm);
	Capture->SetVariableFloat(CargoShotFxParams::CaptureRadius, Planet->GetCaptureRadius());
	Capture->SetVariableFloat(CargoShotFxParams::Progress, static_cast<float>(Progress));
	Capture->SetVariableFloat(CargoShotFxParams::RemainingS, static_cast<float>(RemainingS));
	Capture->SetVariableFloat(CargoShotFxParams::Closing, static_cast<float>(SKKBCargoShotCapture::ClosingAt(RemainingS, Motion ? Motion->CaptureClosingS : 0.f)));
	Capture->SetVariableFloat(CargoShotFxParams::RingAngle, static_cast<float>(Drawing.CaptureRingAngleDeg));
	Capture->SetVariableVec3(CargoShotFxParams::HitDirection, (-Drawing.LastDirection).GetSafeNormal());
	Capture->SetVariableFloat(CargoShotFxParams::FadeIn, CaptureFadeInS);
	Capture->SetVariableFloat(CargoShotFxParams::PlanetFade, SKKBShotRealTime::PlanetFade(BodyRadiusCm, Planet->GetActorLocation(), View));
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
		const UCargoShotMotion* Motion = ShotMotionOf(CargoType);
		if (Motion && Motion->ImpactEffect)
		{
			// The planet owns the component, so world-space modules read its location from the Niagara Engine.Owner namespace.
			// Scale the contact flash, glints and ring widths together without inflating the planet.
			constexpr float ContactDetailScale = 2.5f;
			UNiagaraComponent* Impact = MakeEffect(*Planet, *Motion->ImpactEffect, Planet->GetRootComponent(),
				Motion->ImpactColor, ContactDetailScale);
			const SKKBShotRealTime::FPlayerView View = SKKBShotRealTime::PlayerView(*GetWorld());
			const float BodyRadiusCm = Planet->GetBodyRadiusCm();
			Impact->SetVariableFloat(CargoShotFxParams::StartRadius, BodyRadiusCm);
			Impact->SetVariableFloat(CargoShotFxParams::Radius, Motion->ImpactRadiusCm);
			// The hit direction points from the planet's centre to the side the cargo came from.
			Impact->SetVariableVec3(CargoShotFxParams::HitDirection, (-Drawing->LastDirection).GetSafeNormal());
			Impact->SetVariableVec3(CargoShotFxParams::CameraLocation, View.bValid ? View.LocationCm : FVector::ZeroVector);
			Impact->SetVariableFloat(CargoShotFxParams::PixelScale, ContactDetailScale * SKKBShotRealTime::PixelScale(View));
			Impact->SetVariableFloat(CargoShotFxParams::PlanetFade, SKKBShotRealTime::PlanetFade(BodyRadiusCm, Planet->GetActorLocation(), View));
			Impact->Activate(true);
			Impact->SetAutoDestroy(true);
			LastImpact = Impact;
			++ImpactsPlayed;
		}
	}

	// The trail of a landed shot ends at once, with no fade out.
	DestroyTrail(*Drawing);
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

void UCargoShotVisualComponent::DestroyTrail(FCargoShotDrawing& Drawing) const
{
	if (UNiagaraComponent* Trail = Drawing.Trail)
	{
		Trail->DestroyComponent();
	}
	Drawing.Trail = nullptr;
}

void UCargoShotVisualComponent::DestroyCapture(FCargoShotDrawing& Drawing) const
{
	if (UNiagaraComponent* Capture = Drawing.Capture)
	{
		Capture->DestroyComponent();
	}
	Drawing.Capture = nullptr;
}

void UCargoShotVisualComponent::DestroyDrawing(FCargoShotDrawing& Drawing) const
{
	DestroyCapture(Drawing);
	ReleaseTrail(Drawing);
	FCarriedCargoLook::DestroyMeshComponent(Drawing.Mesh);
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
		DestroyTrail(Entry.Value);
		DestroyCapture(Entry.Value);
		FCarriedCargoLook::DestroyMeshComponent(Entry.Value.Mesh);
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
