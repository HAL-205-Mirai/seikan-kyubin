#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CargoTargetingComponent.generated.h"

class APlanetActor;
class APlayerController;
class ASolarSystemActor;

namespace CargoTargeting
{
	struct FSphere
	{
		FVector Centre = FVector::ZeroVector;
		double Radius = 0.0;
	};

	/** The HUD's TRACK frame (FHudAimFrame) round the viewport centre, as a rounded rectangle in viewport pixels. */
	SEIKANKYUBIN_API bool IsInsideAimFrame(const FVector2f& ScreenPx, const FVector2f& ViewportPx);

	/** True when an occluder crosses the line from Eye to the target before the target's near surface. An occluder round Eye is skipped. */
	SEIKANKYUBIN_API bool IsOccluded(const FVector& Eye, const FSphere& Target, TConstArrayView<FSphere> Occluders);

	/**
	 * The semi-major axis of the sphere's silhouette ellipse, so a circle of this radius round SilhouetteCentrePx just
	 * covers it. ViewPos is in UE view axes (X depth, Y right, Z up) and must be deeper than Radius; HorizontalFovDeg is a
	 * UE camera's FOV, which is horizontal.
	 */
	SEIKANKYUBIN_API float ProjectedRadiusPx(const FVector& ViewPos, double Radius, float HorizontalFovDeg, float ViewportWidthPx);

	/**
	 * The silhouette ellipse's centre, from the projection of the sphere's centre: off the axis it lies farther out.
	 * ViewPos.X must exceed Radius.
	 */
	SEIKANKYUBIN_API FVector2f SilhouetteCentrePx(const FVector2f& CentrePx, const FVector2f& ViewportPx, const FVector& ViewPos, double Radius);
}

struct FCargoTarget
{
	static constexpr float LockAgeS = 1.f;

	TWeakObjectPtr<APlanetActor> Planet;
	float AgeS = 0.f;
	/** The ring's centre, viewport pixels: the silhouette's centre, not the projection of the planet's centre. */
	FVector2f ScreenPos = FVector2f::ZeroVector;
	float ProjectedRadiusPx = 0.f;

	bool IsLocked() const { return AgeS >= LockAgeS; }
};

/**
 * Tracks the planets the player frames while aim is held: each one whose ring centre is inside the TRACK frame and in
 * clear view gains age, and locks at FCargoTarget::LockAgeS. One that leaves the frame or is hidden is dropped and starts over.
 */
UCLASS(ClassGroup = (Ship))
class SEIKANKYUBIN_API UCargoTargetingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxTargets = 10;

	UCargoTargetingComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Empty while aim is not held. */
	const TArray<FCargoTarget>& GetTargets() const { return Targets; }

private:
	void RefreshTargets(const APlayerController& Controller, const ASolarSystemActor& System, float DeltaTime);

	TArray<FCargoTarget> Targets;
};
