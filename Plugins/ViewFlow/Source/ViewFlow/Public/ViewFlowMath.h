#pragma once

#include "CoreMinimal.h"
#include "ViewFlowMath.generated.h"

UENUM(BlueprintType)
enum class EViewFlowEase : uint8
{
	Linear,
	CubicInOut,
	QuintInOut
};

namespace ViewFlowMath
{
	/** Maps U, clamped to 0..1, through the curve; every curve runs from 0 to 1. */
	VIEWFLOW_API float Ease(EViewFlowEase Kind, float U);

	/** The cover at U: it moves from FromCover to ToCover only between Window.X and Window.Y, along a cubic in-out curve. */
	VIEWFLOW_API float CoverAt(float FromCover, float ToCover, float U, const FVector2D& Window);

	/** The iris radius in pixels: the uncovered share of the distance from the centre to the farthest screen corner. */
	VIEWFLOW_API float IrisRadius(const FVector2D& CenterPx, const FVector2D& ViewSizePx, float Cover);

	/** The menu scene anchor for a subject: its location with only the yaw of its rotation. */
	VIEWFLOW_API FTransform YawOnlyAnchor(const FVector& Location, const FRotator& Rotation);

	/** The transform that carries every actor of a scene anchored at Current to the same place relative to Target; apply it as ActorTransform * Delta. */
	VIEWFLOW_API FTransform RelocationDelta(const FTransform& Current, const FTransform& Target);

	/** Where to load the menu level so that its subject anchor lands on Home; apply it as AnchorInLevel * Result. */
	VIEWFLOW_API FTransform MenuLevelTransform(const FTransform& SubjectAnchor, const FTransform& Home);
}
