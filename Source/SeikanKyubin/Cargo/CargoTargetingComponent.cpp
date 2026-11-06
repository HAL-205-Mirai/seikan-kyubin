#include "Cargo/CargoTargetingComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "CoreGlobals.h"
#include "Flight/Game/FCSPlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Ship/SeikanShipPawn.h"
#include "UI/HudTypes.h"
#include "World/PlanetActor.h"
#include "World/SolarSystemActor.h"

namespace CargoTargetingPrivate
{
	TAutoConsoleVariable<int32> CVarInstantLock(
		TEXT("seikan.Aim.InstantLock"), 0,
		TEXT("1: a planet that enters the TRACK frame is locked at once, without the one-second acquisition."));

	CargoTargeting::FSphere SphereOf(const APlanetActor& Body)
	{
		return { Body.GetActorLocation(), Body.VisualRadius };
	}

	TArray<CargoTargeting::FSphere> CollectOccluders(const ASolarSystemActor& System, const APlanetActor& Target)
	{
		TArray<CargoTargeting::FSphere> Occluders;
		if (IsValid(System.Star))
		{
			Occluders.Add(SphereOf(*System.Star));
		}
		for (const APlanetActor* Planet : System.Planets)
		{
			if (IsValid(Planet) && Planet != &Target)
			{
				Occluders.Add(SphereOf(*Planet));
			}
		}
		return Occluders;
	}
}

bool CargoTargeting::IsInsideAimFrame(const FVector2f& ScreenPx, const FVector2f& ViewportPx)
{
	const float S = FMath::Min(ViewportPx.X / FHudMetrics::DesignW, ViewportPx.Y / FHudMetrics::DesignH);
	const FVector2f Half = FVector2f(FHudAimFrame::HalfWidth, FHudAimFrame::HalfHeight) * S;
	const float Corner = FHudAimFrame::Corner * S;
	const FVector2f FromCentre = (ScreenPx - ViewportPx * 0.5f).GetAbs();
	if (FromCentre.X > Half.X || FromCentre.Y > Half.Y)
	{
		return false;
	}
	const FVector2f PastCornerCentre(
		FMath::Max(0.f, FromCentre.X - (Half.X - Corner)),
		FMath::Max(0.f, FromCentre.Y - (Half.Y - Corner)));
	return PastCornerCentre.SizeSquared() <= Corner * Corner;
}

bool CargoTargeting::IsOccluded(const FVector& Eye, const FSphere& Target, TConstArrayView<FSphere> Occluders)
{
	const FVector ToTarget = Target.Centre - Eye;
	const double TargetDistance = ToTarget.Size();
	const FVector Direction = ToTarget / TargetDistance;
	const double ClearDistance = TargetDistance - Target.Radius;
	for (const FSphere& Occluder : Occluders)
	{
		const FVector ToOccluder = Occluder.Centre - Eye;
		const double OutsideSquared = ToOccluder.SizeSquared() - FMath::Square(Occluder.Radius);
		if (OutsideSquared <= 0.0)
		{
			continue;
		}
		const double Along = FVector::DotProduct(ToOccluder, Direction);
		const double Discriminant = FMath::Square(Along) - OutsideSquared;
		if (Along <= 0.0 || Discriminant < 0.0)
		{
			continue;
		}
		if (Along - FMath::Sqrt(Discriminant) < ClearDistance)
		{
			return true;
		}
	}
	return false;
}

float CargoTargeting::ProjectedRadiusPx(const FVector& ViewPos, const double Radius, const float HorizontalFovDeg, const float ViewportWidthPx)
{
	const double Depth = ViewPos.X;
	const double FocalPx = 0.5 * ViewportWidthPx / FMath::Tan(FMath::DegreesToRadians(0.5 * HorizontalFovDeg));
	// The sphere's silhouette stretches away from the axis; this factor keeps the ring round it off centre too.
	const double OffAxisStretch = FMath::Sqrt(1.0 + (FMath::Square(ViewPos.Y) + FMath::Square(ViewPos.Z)) / FMath::Square(Depth));
	return static_cast<float>(FocalPx * Radius / (Depth - Radius) * OffAxisStretch);
}

UCargoTargetingComponent::UCargoTargetingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCargoTargetingComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	const AFCSPlayerController* Controller = Ship ? Cast<AFCSPlayerController>(Ship->GetController()) : nullptr;
	const ASolarSystemActor* System = Ship ? Ship->GetSolarSystem() : nullptr;
	if (!Controller || !Controller->IsAimHeld() || !Controller->PlayerCameraManager || !System)
	{
		Targets.Reset();
		return;
	}
	RefreshTargets(*Controller, *System, DeltaTime);
}

void UCargoTargetingComponent::RefreshTargets(const APlayerController& Controller, const ASolarSystemActor& System, const float DeltaTime)
{
	// ponytail: the camera cache is last frame's (the camera manager updates after every tick group), so rings trail the
	// view by one frame; re-project in the HUD gather if that ever shows.
	const APlayerCameraManager& Camera = *Controller.PlayerCameraManager;
	const FVector Eye = Camera.GetCameraLocation();
	const FRotator ViewRotation = Camera.GetCameraRotation();
	const float FovDeg = Camera.GetFOVAngle();
	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;
	Controller.GetViewportSize(ViewportWidth, ViewportHeight);
	const FVector2f ViewportPx(ViewportWidth, ViewportHeight);
	const float StartAgeS = CargoTargetingPrivate::CVarInstantLock.GetValueOnGameThread() != 0 ? FCargoTarget::LockAgeS : 0.f;

	TArray<FCargoTarget> Next;
	for (APlanetActor* Planet : System.Planets)
	{
		if (!IsValid(Planet) || Next.Num() >= MaxTargets)
		{
			continue;
		}
		const CargoTargeting::FSphere Target = CargoTargetingPrivate::SphereOf(*Planet);
		const FVector ViewPos = ViewRotation.UnrotateVector(Target.Centre - Eye);
		FVector2D ScreenPx;
		if (ViewPos.X <= Target.Radius + GNearClippingPlane
			|| !UGameplayStatics::ProjectWorldToScreen(&Controller, Target.Centre, ScreenPx, true)
			|| !CargoTargeting::IsInsideAimFrame(FVector2f(ScreenPx), ViewportPx)
			|| CargoTargeting::IsOccluded(Eye, Target, CargoTargetingPrivate::CollectOccluders(System, *Planet)))
		{
			continue;
		}
		const FCargoTarget* Tracked = Targets.FindByPredicate([Planet](const FCargoTarget& Existing) { return Existing.Planet == Planet; });
		Next.Add({
			Planet,
			Tracked ? Tracked->AgeS + DeltaTime : StartAgeS,
			FVector2f(ScreenPx),
			CargoTargeting::ProjectedRadiusPx(ViewPos, Target.Radius, FovDeg, ViewportPx.X) });
	}
	Targets = MoveTemp(Next);
}
