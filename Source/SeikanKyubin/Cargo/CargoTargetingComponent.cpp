#include "Cargo/CargoTargetingComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "CoreGlobals.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Ship/SeikanShipPawn.h"
#include "UI/HudTypes.h"
#include "EngineUtils.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"

namespace CargoTargetingPrivate
{
	TAutoConsoleVariable<int32> CVarInstantLock(
		TEXT("seikan.Aim.InstantLock"), 0,
		TEXT("1: a planet that enters the TRACK frame is locked at once, without the one-second acquisition."));

	template <typename TBody>
	CargoTargeting::FSphere SphereOf(const TBody& Body)
	{
		return { Body.GetActorLocation(), Body.GetBodyRadiusCm() };
	}

	// ponytail: every body of every system, rebuilt per target; planets are few. Collect once per frame if that grows.
	TArray<CargoTargeting::FSphere> CollectOccluders(UWorld* World, const APlanet& Target)
	{
		TArray<CargoTargeting::FSphere> Occluders;
		for (const AStar* Star : TActorRange<AStar>(World))
		{
			Occluders.Add(SphereOf(*Star));
		}
		for (const APlanet* Planet : TActorRange<APlanet>(World))
		{
			if (Planet != &Target)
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

UCargoTargetingComponent::UCargoTargetingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// The camera manager updates between TG_PostPhysics and this group, so the rings use the view this frame renders.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UCargoTargetingComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	const ASKKBPlayerController* Controller = Ship ? Cast<ASKKBPlayerController>(Ship->GetController()) : nullptr;
	if (!Controller || !Controller->IsAimHeld() || !Controller->PlayerCameraManager)
	{
		Targets.Reset();
		return;
	}
	RefreshTargets(*Controller, DeltaTime);
}

void UCargoTargetingComponent::RefreshTargets(const APlayerController& Controller, const float DeltaTime)
{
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
	for (APlanet* Planet : TActorRange<APlanet>(GetWorld()))
	{
		if (Next.Num() >= MaxTargets)
		{
			break;
		}
		const CargoTargeting::FSphere Target = CargoTargetingPrivate::SphereOf(*Planet);
		const FVector ViewPos = ViewRotation.UnrotateVector(Target.Centre - Eye);
		FVector2D CentrePx;
		if (ViewPos.X <= Target.Radius + GNearClippingPlane
			|| !UGameplayStatics::ProjectWorldToScreen(&Controller, Target.Centre, CentrePx, true))
		{
			continue;
		}
		const FVector2f RingCentrePx = CargoTargeting::SilhouetteCentrePx(FVector2f(CentrePx), ViewportPx, ViewPos, Target.Radius);
		if (!CargoTargeting::IsInsideAimFrame(RingCentrePx, ViewportPx)
			|| CargoTargeting::IsOccluded(Eye, Target, CargoTargetingPrivate::CollectOccluders(GetWorld(), *Planet)))
		{
			continue;
		}
		const FCargoTarget* Tracked = Targets.FindByPredicate([Planet](const FCargoTarget& Existing) { return Existing.Planet == Planet; });
		Next.Add({
			Planet,
			Tracked ? Tracked->AgeS + DeltaTime : StartAgeS,
			RingCentrePx,
			CargoTargeting::ProjectedRadiusPx(ViewPos, Target.Radius, FovDeg, ViewportPx.X) });
	}
	Targets = MoveTemp(Next);
}
