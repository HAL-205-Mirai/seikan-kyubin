#include "Cargo/CargoTargetingComponent.h"

#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "CoreGlobals.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"

namespace CargoTargetingPrivate
{
	template <typename TBody>
	CargoTargeting::FSphere SphereOf(const TBody& Body)
	{
		return { Body.GetActorLocation(), Body.GetBodyRadiusCm() };
	}

	// ponytail: every body of every system, rebuilt per target; planets are few. Collect once per frame if that grows.
	TArray<CargoTargeting::FSphere> CollectOccluders(UWorld* World, const AActor& TargetOwner)
	{
		TArray<CargoTargeting::FSphere> Occluders;
		for (const AStar* Star : TActorRange<AStar>(World))
		{
			Occluders.Add(SphereOf(*Star));
		}
		for (const APlanet* Planet : TActorRange<APlanet>(World))
		{
			if (Planet != &TargetOwner)
			{
				Occluders.Add(SphereOf(*Planet));
			}
		}
		return Occluders;
	}
}

bool CargoTargeting::IsInsideShootArea(const FVector2f& ScreenPx, const FVector2f& ViewportPx, const FVector2f& HalfSizeRatio, const float CornerRatio)
{
	const FVector2f Half = ViewportPx * HalfSizeRatio;
	const float Corner = CornerRatio * ViewportPx.Y;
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
	const double FocalPx = 0.5 * ViewportWidthPx / FMath::Tan(FMath::DegreesToRadians(0.5 * HorizontalFovDeg));
	const double RadiusSquared = FMath::Square(Radius);
	return static_cast<float>(FocalPx * Radius * FMath::Sqrt(ViewPos.SizeSquared() - RadiusSquared)
		/ (FMath::Square(ViewPos.X) - RadiusSquared));
}

FVector2f CargoTargeting::SilhouetteCentrePx(const FVector2f& CentrePx, const FVector2f& ViewportPx, const FVector& ViewPos, const double Radius)
{
	const double DepthSquared = FMath::Square(ViewPos.X);
	const float OutwardScale = static_cast<float>(DepthSquared / (DepthSquared - FMath::Square(Radius)));
	const FVector2f ViewportCentre = ViewportPx * 0.5f;
	return ViewportCentre + (CentrePx - ViewportCentre) * OutwardScale;
}

TArray<FShootCandidate> UCargoTargetingComponent::FindShootCandidates(const APlayerController& Controller, const FVector2f& HalfSizeRatio, const float CornerRatio) const
{
	TArray<FShootCandidate> Candidates;
	const UCargoReceiverSubsystem* Receivers = GetWorld()->GetSubsystem<UCargoReceiverSubsystem>();
	if (!Receivers || !Controller.PlayerCameraManager)
	{
		return Candidates;
	}
	const APlayerCameraManager& Camera = *Controller.PlayerCameraManager;
	const FVector Eye = Camera.GetCameraLocation();
	const FRotator ViewRotation = Camera.GetCameraRotation();
	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;
	Controller.GetViewportSize(ViewportWidth, ViewportHeight);
	const FVector2f ViewportPx(ViewportWidth, ViewportHeight);

	for (UCargoReceiverComponent* Receiver : Receivers->GetReceivers())
	{
		const CargoTargeting::FSphere Target{ Receiver->GetComponentLocation(), Receiver->SurfaceRadiusCm };
		const FVector ViewPos = ViewRotation.UnrotateVector(Target.Centre - Eye);
		FVector2D CentrePx;
		if (ViewPos.X <= Target.Radius + GNearClippingPlane
			|| !UGameplayStatics::ProjectWorldToScreen(&Controller, Target.Centre, CentrePx, true))
		{
			continue;
		}
		const FVector2f ScreenPos = CargoTargeting::SilhouetteCentrePx(FVector2f(CentrePx), ViewportPx, ViewPos, Target.Radius);
		if (CargoTargeting::IsInsideShootArea(ScreenPos, ViewportPx, HalfSizeRatio, CornerRatio)
			&& !CargoTargeting::IsOccluded(Eye, Target, CargoTargetingPrivate::CollectOccluders(GetWorld(), *Receiver->GetOwner())))
		{
			Candidates.Add({ Receiver, ScreenPos });
		}
	}
	return Candidates;
}
