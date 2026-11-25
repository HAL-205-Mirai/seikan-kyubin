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

/** A camera position around a target: azimuth from the anchor's forward (+X) towards +Y, elevation up from the XY plane. */
struct FViewFlowOrbit
{
	float AzimuthDeg = 0.f;
	float ElevationDeg = 0.f;
	float DistanceCm = 0.f;
};

/** One end of a camera blend, in anchor space. */
struct FViewFlowCameraState
{
	FViewFlowOrbit Orbit;
	FVector TargetCm = FVector::ZeroVector;
	/** Set on a live end: used as is. Unset: look at TargetCm, then roll by RollDeg. */
	TOptional<FQuat> LiveRotation;
	float RollDeg = 0.f;
	float HorizontalFovDeg = 90.f;
	FVector2D OffCenter = FVector2D::ZeroVector;
};

/** The blended camera, in anchor space. */
struct FViewFlowCameraPose
{
	FVector LocationCm = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	float HorizontalFovDeg = 90.f;
	FVector2D OffCenter = FVector2D::ZeroVector;
};

/** The azimuth delta of the last evaluation and the end azimuths it was computed for. */
struct FViewFlowAzimuthTrack
{
	float DeltaDeg = 0.f;
	float FromDeg = 0.f;
	float ToDeg = 0.f;
};

/** Which end of a transition a panel class belongs to; a class on both ends is Both. */
enum class EViewFlowPanelRole : uint8
{
	Neither,
	From,
	To,
	Both
};

/** The two layers of the flow stage: the menu layer shows outside the iris, the world layer inside it. */
enum class EViewFlowStageLayer : uint8
{
	Menu,
	World
};

/** What the stage does with its two layers at one cover. */
struct FViewFlowLayerState
{
	bool bRetainRendering = false;
	bool bMenuShown = false;
	bool bWorldShown = false;
};

namespace ViewFlowMath
{
	/** Maps U, clamped to 0..1, through the curve; every curve runs from 0 to 1. */
	VIEWFLOW_API float Ease(EViewFlowEase Kind, float U);

	/** The cover at U: it moves from FromCover to ToCover only between Window.X and Window.Y, along a cubic in-out curve. */
	VIEWFLOW_API float CoverAt(float FromCover, float ToCover, float U, const FVector2D& Window);

	/** The iris size in pixels: the uncovered share of the superellipse distance (|dx|^p + |dy|^p)^(1/p) from the centre to the farthest screen corner. For p < 1 it is the distance of the cusps from the centre. */
	VIEWFLOW_API float IrisRadius(const FVector2D& CenterPx, const FVector2D& ViewSizePx, float Cover, float ShapeExponent);

	/** The cover of one iris stage: it opens linearly while the progress 1 - Cover moves from Window.X to Window.Y. */
	VIEWFLOW_API float IrisStageCover(float Cover, const FVector2D& Window);

	/** The linear share of a window at Seconds: 0 before StartSec, 1 from StartSec + LengthSec on. A window without length steps at StartSec. */
	VIEWFLOW_API float WindowProgress(float Seconds, float StartSec, float LengthSec);

	/** WindowProgress for a window given as start and end shares of the duration. */
	VIEWFLOW_API float FractionWindowProgress(float Seconds, float DurationSec, const FVector2D& Window);

	/** How far a panel class shows during a transition: 1 on both ends, FromReveal on the start end, ToReveal on the end end, else 0. */
	VIEWFLOW_API float PanelTransitionReveal(EViewFlowPanelRole Role, float FromReveal, float ToReveal);

	/** The menu light weight at a cover: a smoothstep from CoverStart (0) to CoverEnd (1). With CoverStart >= CoverEnd it steps at CoverStart. */
	VIEWFLOW_API float MenuLightWeight(float Cover, float CoverStart, float CoverEnd);

	/** The layers at a cover: only between 0 and 1 are both shown, and then rendering is retained so the iris material can mask them. */
	VIEWFLOW_API FViewFlowLayerState LayerStateForCover(float Cover);

	/** The layer a panel of a view with this cover belongs to: the menu layer at cover 1, the world layer at cover 0. */
	VIEWFLOW_API EViewFlowStageLayer PanelLayerForCover(float Cover);

	/** Whether the layer shows at a cover: the menu layer above 0, the world layer below 1. */
	VIEWFLOW_API bool IsLayerShownAtCover(EViewFlowStageLayer Layer, float Cover);

	/** The menu scene anchor for a subject: its location with only the yaw of its rotation. */
	VIEWFLOW_API FTransform YawOnlyAnchor(const FVector& Location, const FRotator& Rotation);

	/** The transform that carries every actor of a scene anchored at Current to the same place relative to Target; apply it as ActorTransform * Delta. */
	VIEWFLOW_API FTransform RelocationDelta(const FTransform& Current, const FTransform& Target);

	/** Where to load the menu level so that its subject anchor lands on Home; apply it as AnchorInLevel * Result. */
	VIEWFLOW_API FTransform MenuLevelTransform(const FTransform& SubjectAnchor, const FTransform& Home);

	/** The arc bump of an eased progress: sin(pi * Eased), 0 at both ends and 1 in the middle. */
	VIEWFLOW_API float Bell(float Eased);

	/** To - From wrapped to [-180, 180). */
	VIEWFLOW_API float ShortestAzimuthDelta(float FromDeg, float ToDeg);

	/** The shortest delta, or the delta equal to it modulo 360 that is closest to Override. */
	VIEWFLOW_API float ResolveAzimuthDelta(float FromDeg, float ToDeg, const TOptional<float>& Override);

	/** The previous delta plus how much the two end azimuths turned relative to each other since the previous evaluation, so From + Delta stays equal to To modulo 360. */
	VIEWFLOW_API FViewFlowAzimuthTrack TrackAzimuth(const FViewFlowAzimuthTrack& Previous, float FromDeg, float ToDeg);

	/** The offset of an orbit from its target. */
	VIEWFLOW_API FVector OrbitPosition(const FViewFlowOrbit& Orbit);

	/** The inverse of OrbitPosition; a zero offset gives an all-zero orbit. */
	VIEWFLOW_API FViewFlowOrbit OrbitFromOffset(const FVector& Offset);

	/** Looks from From at Target with world up +Z, then rolls about the forward axis. */
	VIEWFLOW_API FQuat LookAtRotation(const FVector& From, const FVector& Target, float RollDeg);

	/** Lerps the location and slerps the rotation; the result has unit scale. */
	VIEWFLOW_API FTransform BlendAnchor(const FTransform& A, const FTransform& B, float Eased);

	/** A live camera pose, given in anchor space, as a blend end: an orbit around the anchor that keeps the live rotation. */
	VIEWFLOW_API FViewFlowCameraState LiveState(const FTransform& LocalPOV, float HorizontalFovDeg, const FVector2D& OffCenter);

	/** Arc or -Arc (the same rotation): the sign with a non-negative W without a Previous, otherwise the sign closest to Previous. */
	VIEWFLOW_API FQuat TrackRotationArc(const TOptional<FQuat>& Previous, const FQuat& Arc);

	/** The camera between two ends: azimuth turns by AzimuthDeltaDeg, the arc adds to elevation and distance by Bell, everything else blends by Eased. A Live end slerps along InOutRotationArc, which the caller keeps between frames. */
	VIEWFLOW_API FViewFlowCameraPose BlendCamera(const FViewFlowCameraState& From, const FViewFlowCameraState& To,
		float AzimuthDeltaDeg, float ArcDistanceCm, float ArcElevationDeg, float Eased, float BellValue, TOptional<FQuat>& InOutRotationArc);

	// ponytail: the stage is fixed at 16:9; to support other ratios, read the design size from UViewFlowSettings::DesignSize.
	/** The horizontal FOV that keeps the vertical FOV of the 16:9 stage that fits the view height. */
	VIEWFLOW_API float StageHorizontalFov(float VerticalFovDeg, const FVector2D& ViewSizePx);

	/** The off-centre projection offset in NDC for a screen offset given in stage units. */
	VIEWFLOW_API FVector2D StageOffCenter(const FVector2D& ScreenOffset, const FVector2D& ViewSizePx);

	/** The share of the way to the target that one frame covers: Smoothing per 1/60 s, whatever the frame rate. */
	VIEWFLOW_API float ParallaxStepAlpha(float Smoothing, float DeltaSeconds);

	/** The target the parallax follows: the look value as it is (X right, Y up), or zero while the look context is off. */
	VIEWFLOW_API FVector2D ParallaxTarget(const FVector2D& Look, bool bLookContextAdded);

	/** Moves Current towards Target by ParallaxStepAlpha. */
	VIEWFLOW_API FVector2D SmoothParallax(const FVector2D& Current, const FVector2D& Target, float Smoothing, float DeltaSeconds);

	/** The rotation added to the camera, in its local frame: yaw Parallax.X * CameraDeg.X, pitch -Parallax.Y * CameraDeg.Y (a positive Parallax Y pitches down), both times Cover. */
	VIEWFLOW_API FQuat ParallaxCameraLook(const FVector2D& Parallax, const FVector2D& CameraDeg, float Cover);
}
