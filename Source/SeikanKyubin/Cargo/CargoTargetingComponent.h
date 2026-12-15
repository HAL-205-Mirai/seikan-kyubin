#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CargoTargetingComponent.generated.h"

class APlayerController;
class UCargoReceiverComponent;

namespace CargoTargeting
{
	struct FSphere
	{
		FVector Centre = FVector::ZeroVector;
		double Radius = 0.0;
	};

	/**
	 * A centred rounded rectangle in viewport pixels. HalfSizeRatio is the half width as a share of the viewport width and
	 * the half height as a share of the viewport height; CornerRatio is the corner radius as a share of the viewport height.
	 */
	SEIKANKYUBIN_API bool IsInsideShootArea(const FVector2f& ScreenPx, const FVector2f& ViewportPx, const FVector2f& HalfSizeRatio, float CornerRatio);

	/** True when an occluder crosses the line from Eye to the target before the target's near surface. An occluder round Eye is skipped. */
	SEIKANKYUBIN_API bool IsOccluded(const FVector& Eye, const FSphere& Target, TConstArrayView<FSphere> Occluders);

	/**
	 * The semi-major axis of the sphere's silhouette ellipse, so a circle of this radius round SilhouetteCentrePx just
	 * covers it. ViewPos is in UE view axes (X depth, Y right, Z up) and must be deeper than Radius; HorizontalFovDeg is a
	 * UE camera's FOV, which is horizontal.
	 */
	SEIKANKYUBIN_API float ProjectedRadiusPx(const FVector& ViewPos, double Radius, float HorizontalFovDeg, float ViewportWidthPx);

	/**
	 * The sphere's silhouette ellipse's centre, from the projection of the sphere's centre: off the axis it lies farther out.
	 * ViewPos.X must exceed Radius.
	 */
	SEIKANKYUBIN_API FVector2f SilhouetteCentrePx(const FVector2f& CentrePx, const FVector2f& ViewportPx, const FVector& ViewPos, double Radius);
}

/** A receiver the player can shoot at: inside the shoot area and in clear view. */
struct FShootCandidate
{
	UCargoReceiverComponent* Receiver = nullptr;
	/** The receiver's silhouette centre, viewport pixels. */
	FVector2f ScreenPos = FVector2f::ZeroVector;
};

/** Finds the receivers a shot can aim at from the player's view; it holds no state. */
UCLASS(ClassGroup = (Ship))
class SEIKANKYUBIN_API UCargoTargetingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Every receiver whose silhouette centre is inside the shoot area and which no star or other planet hides. */
	TArray<FShootCandidate> FindShootCandidates(const APlayerController& Controller, const FVector2f& HalfSizeRatio, float CornerRatio) const;
};
