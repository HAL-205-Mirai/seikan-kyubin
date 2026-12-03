#include "ViewFlowMath.h"

#include "Math/RotationMatrix.h"

namespace
{
	double WrapAzimuth(const double Deg)
	{
		const double Wrapped = FMath::Fmod(Deg + 180.0, 360.0);
		return (Wrapped < 0.0 ? Wrapped + 360.0 : Wrapped) - 180.0;
	}

	FVector OrbitOffset(const double AzimuthDeg, const double ElevationDeg, const double DistanceCm)
	{
		const double Azimuth = FMath::DegreesToRadians(AzimuthDeg);
		const double Elevation = FMath::DegreesToRadians(ElevationDeg);
		const double Horizontal = DistanceCm * FMath::Cos(Elevation);
		return FVector(Horizontal * FMath::Cos(Azimuth), Horizontal * FMath::Sin(Azimuth), DistanceCm * FMath::Sin(Elevation));
	}

	// The 16:9 stage fits the view: it is as tall as the view, or narrower when the view is not wide enough.
	double StageHeight(const FVector2D& ViewSizePx)
	{
		return FMath::Min(ViewSizePx.Y, ViewSizePx.X * 9.0 / 16.0);
	}

	float InOutPower(const float U, const float Power)
	{
		return U < 0.5f ? 0.5f * FMath::Pow(2.f * U, Power) : 1.f - 0.5f * FMath::Pow(2.f - 2.f * U, Power);
	}
}

float ViewFlowMath::Ease(const EViewFlowEase Kind, const float U)
{
	const float Clamped = FMath::Clamp(U, 0.f, 1.f);
	switch (Kind)
	{
	case EViewFlowEase::CubicInOut:
		return InOutPower(Clamped, 3.f);
	case EViewFlowEase::QuintInOut:
		return InOutPower(Clamped, 5.f);
	case EViewFlowEase::Linear:
	default:
		return Clamped;
	}
}

float ViewFlowMath::CoverAt(const float FromCover, const float ToCover, const float U, const FVector2D& Window)
{
	const double WindowLength = Window.Y - Window.X;
	const double InWindow = WindowLength > 0.0 ? (U - Window.X) / WindowLength : (U >= Window.X ? 1.0 : 0.0);
	const float Progress = Ease(EViewFlowEase::CubicInOut, static_cast<float>(InWindow));
	// Not Lerp: this form returns ToCover exactly at Progress 1, which the cover-boundary check relies on.
	return (1.f - Progress) * FromCover + Progress * ToCover;
}

float ViewFlowMath::IrisRadius(const FVector2D& CenterPx, const FVector2D& ViewSizePx, const float Cover, const float ShapeExponent)
{
	const double FarthestX = FMath::Max(FMath::Abs(CenterPx.X), FMath::Abs(CenterPx.X - ViewSizePx.X));
	const double FarthestY = FMath::Max(FMath::Abs(CenterPx.Y), FMath::Abs(CenterPx.Y - ViewSizePx.Y));
	const double Exponent = ShapeExponent;
	const double Distance = FMath::Pow(FMath::Pow(FarthestX, Exponent) + FMath::Pow(FarthestY, Exponent), 1.0 / Exponent);
	return static_cast<float>((1.0 - Cover) * Distance);
}

float ViewFlowMath::IrisStageCover(const float Cover, const FVector2D& Window)
{
	const double Progress = 1.0 - Cover;
	const double WindowLength = Window.Y - Window.X;
	const double Opened = WindowLength > 0.0 ? (Progress - Window.X) / WindowLength : (Progress >= Window.X ? 1.0 : 0.0);
	return static_cast<float>(1.0 - FMath::Clamp(Opened, 0.0, 1.0));
}

float ViewFlowMath::MenuLightWeight(const float Cover, const float CoverStart, const float CoverEnd)
{
	return FMath::SmoothStep(CoverStart, CoverEnd, Cover);
}

FViewFlowLayerState ViewFlowMath::LayerStateForCover(const float Cover)
{
	FViewFlowLayerState State;
	State.bRetainRendering = Cover > 0.f && Cover < 1.f;
	State.bMenuShown = Cover > 0.f;
	State.bWorldShown = Cover < 1.f;
	return State;
}

EViewFlowStageLayer ViewFlowMath::PanelLayerForCover(const float Cover)
{
	return Cover >= 0.5f ? EViewFlowStageLayer::Menu : EViewFlowStageLayer::World;
}

bool ViewFlowMath::IsLayerShownAtCover(const EViewFlowStageLayer Layer, const float Cover)
{
	const FViewFlowLayerState State = LayerStateForCover(Cover);
	return Layer == EViewFlowStageLayer::Menu ? State.bMenuShown : State.bWorldShown;
}

FTransform ViewFlowMath::YawOnlyAnchor(const FVector& Location, const FRotator& Rotation)
{
	return FTransform(FRotator(0.0, Rotation.Yaw, 0.0), Location);
}

FTransform ViewFlowMath::RelocationDelta(const FTransform& Current, const FTransform& Target)
{
	return Current.Inverse() * Target;
}

FTransform ViewFlowMath::MenuLevelTransform(const FTransform& SubjectAnchor, const FTransform& Home)
{
	return SubjectAnchor.Inverse() * Home;
}

float ViewFlowMath::Bell(const float Eased)
{
	return static_cast<float>(FMath::Sin(UE_DOUBLE_PI * Eased));
}

float ViewFlowMath::ShortestAzimuthDelta(const float FromDeg, const float ToDeg)
{
	return static_cast<float>(WrapAzimuth(static_cast<double>(ToDeg) - FromDeg));
}

float ViewFlowMath::ResolveAzimuthDelta(const float FromDeg, const float ToDeg, const TOptional<float>& Override)
{
	const double Shortest = ShortestAzimuthDelta(FromDeg, ToDeg);
	if (!Override.IsSet())
	{
		return static_cast<float>(Shortest);
	}
	return static_cast<float>(Shortest + 360.0 * FMath::RoundToDouble((Override.GetValue() - Shortest) / 360.0));
}

FViewFlowAzimuthTrack ViewFlowMath::TrackAzimuth(const FViewFlowAzimuthTrack& Previous, const float FromDeg, const float ToDeg)
{
	const double PreviousSpan = static_cast<double>(Previous.ToDeg) - Previous.FromDeg;
	const double Span = static_cast<double>(ToDeg) - FromDeg;
	return {static_cast<float>(Previous.DeltaDeg + WrapAzimuth(Span - PreviousSpan)), FromDeg, ToDeg};
}

FVector ViewFlowMath::OrbitPosition(const FViewFlowOrbit& Orbit)
{
	return OrbitOffset(Orbit.AzimuthDeg, Orbit.ElevationDeg, Orbit.DistanceCm);
}

FViewFlowOrbit ViewFlowMath::OrbitFromOffset(const FVector& Offset)
{
	const double Distance = Offset.Size();
	if (FMath::IsNearlyZero(Distance))
	{
		return {};
	}
	return {
		static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X))),
		static_cast<float>(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Offset.Z / Distance, -1.0, 1.0)))),
		static_cast<float>(Distance)};
}

FQuat ViewFlowMath::LookAtRotation(const FVector& From, const FVector& Target, const float RollDeg)
{
	const FVector Forward = Target - From;
	const FQuat Look = Forward.IsNearlyZero() ? FQuat::Identity : FRotationMatrix::MakeFromX(Forward).ToQuat();
	// Not an axis-angle quaternion: its X rotation has the opposite sign to the roll of an FRotator.
	return Look * FRotator(0.0, 0.0, RollDeg).Quaternion();
}

FTransform ViewFlowMath::BlendAnchor(const FTransform& A, const FTransform& B, const float Eased)
{
	return FTransform(FQuat::Slerp(A.GetRotation(), B.GetRotation(), Eased), FMath::Lerp(A.GetLocation(), B.GetLocation(), static_cast<double>(Eased)));
}

FViewFlowCameraState ViewFlowMath::LiveState(const FTransform& LocalPOV, const float HorizontalFovDeg, const FVector2D& OffCenter)
{
	FViewFlowCameraState State;
	State.Orbit = OrbitFromOffset(LocalPOV.GetLocation());
	State.LiveRotation = LocalPOV.GetRotation();
	State.HorizontalFovDeg = HorizontalFovDeg;
	State.OffCenter = OffCenter;
	return State;
}

FQuat ViewFlowMath::TrackRotationArc(const TOptional<FQuat>& Previous, const FQuat& Arc)
{
	const double Reference = Previous.IsSet() ? (Previous.GetValue() | Arc) : Arc.W;
	return Reference < 0.0 ? Arc * -1.0 : Arc;
}

FViewFlowCameraPose ViewFlowMath::BlendCamera(const FViewFlowCameraState& From, const FViewFlowCameraState& To,
	const float AzimuthDeltaDeg, const float ArcDistanceCm, const float ArcElevationDeg, const float Eased, const float BellValue, TOptional<FQuat>& InOutRotationArc)
{
	const double E = Eased;
	const double Azimuth = From.Orbit.AzimuthDeg + static_cast<double>(AzimuthDeltaDeg) * E;
	const double Elevation = FMath::Lerp<double>(From.Orbit.ElevationDeg, To.Orbit.ElevationDeg, E) + static_cast<double>(ArcElevationDeg) * BellValue;
	const double Distance = FMath::Lerp<double>(From.Orbit.DistanceCm, To.Orbit.DistanceCm, E) + static_cast<double>(ArcDistanceCm) * BellValue;
	const FVector Target = FMath::Lerp(From.TargetCm, To.TargetCm, E);

	FViewFlowCameraPose Pose;
	Pose.LocationCm = Target + OrbitOffset(Azimuth, Elevation, Distance);
	Pose.HorizontalFovDeg = FMath::Lerp(From.HorizontalFovDeg, To.HorizontalFovDeg, Eased);
	Pose.OffCenter = FMath::Lerp(From.OffCenter, To.OffCenter, E);

	if (From.LiveRotation.IsSet() || To.LiveRotation.IsSet())
	{
		const auto RotationOf = [&](const FViewFlowCameraState& End)
		{
			return End.LiveRotation.IsSet() ? End.LiveRotation.GetValue() : LookAtRotation(Pose.LocationCm, Target, End.RollDeg);
		};
		const FQuat FromRotation = RotationOf(From);
		// The shortest arc flips side when the ends are about 180 degrees apart, so the arc is kept continuous between frames.
		InOutRotationArc = TrackRotationArc(InOutRotationArc, FromRotation.Inverse() * RotationOf(To));
		Pose.Rotation = FromRotation * FQuat::SlerpFullPath(FQuat::Identity, InOutRotationArc.GetValue(), E);
	}
	else
	{
		Pose.Rotation = LookAtRotation(Pose.LocationCm, Target, FMath::Lerp(From.RollDeg, To.RollDeg, Eased));
	}
	return Pose;
}

float ViewFlowMath::StageHorizontalFov(const float VerticalFovDeg, const FVector2D& ViewSizePx)
{
	const double HalfTangent = FMath::Tan(FMath::DegreesToRadians(static_cast<double>(VerticalFovDeg)) * 0.5) * ViewSizePx.X / StageHeight(ViewSizePx);
	return static_cast<float>(2.0 * FMath::RadiansToDegrees(FMath::Atan(HalfTangent)));
}

FVector2D ViewFlowMath::StageOffCenter(const FVector2D& ScreenOffset, const FVector2D& ViewSizePx)
{
	const double Height = StageHeight(ViewSizePx);
	const double Width = Height * 16.0 / 9.0;
	return FVector2D(-2.0 * ScreenOffset.X * Width / ViewSizePx.X, -2.0 * ScreenOffset.Y * Height / ViewSizePx.Y);
}

float ViewFlowMath::ParallaxStepAlpha(const float Smoothing, const float DeltaSeconds)
{
	return 1.f - FMath::Pow(1.f - Smoothing, DeltaSeconds * 60.f);
}

FVector2D ViewFlowMath::ParallaxTarget(const FVector2D& Look, const bool bLookContextAdded)
{
	return bLookContextAdded ? Look : FVector2D::ZeroVector;
}

FVector2D ViewFlowMath::SmoothParallax(const FVector2D& Current, const FVector2D& Target, const float Smoothing, const float DeltaSeconds)
{
	return Current + (Target - Current) * ParallaxStepAlpha(Smoothing, DeltaSeconds);
}

FQuat ViewFlowMath::ParallaxCameraLook(const FVector2D& Parallax, const FVector2D& CameraDeg, const float Cover)
{
	return FRotator(-Parallax.Y * CameraDeg.Y * Cover, Parallax.X * CameraDeg.X * Cover, 0.0).Quaternion();
}

float ViewFlowMath::WindowProgress(const float Seconds, const float StartSec, const float LengthSec)
{
	if (LengthSec <= 0.f)
	{
		return Seconds >= StartSec ? 1.f : 0.f;
	}
	return FMath::Clamp((Seconds - StartSec) / LengthSec, 0.f, 1.f);
}

float ViewFlowMath::FractionWindowProgress(const float Seconds, const float DurationSec, const FVector2D& Window)
{
	return WindowProgress(Seconds, static_cast<float>(Window.X) * DurationSec, static_cast<float>(Window.Y - Window.X) * DurationSec);
}

float ViewFlowMath::PanelTransitionReveal(const EViewFlowPanelRole Role, const float FromReveal, const float ToReveal)
{
	switch (Role)
	{
	case EViewFlowPanelRole::From:
		return FromReveal;
	case EViewFlowPanelRole::To:
		return ToReveal;
	case EViewFlowPanelRole::Both:
		return 1.f;
	default:
		return 0.f;
	}
}
