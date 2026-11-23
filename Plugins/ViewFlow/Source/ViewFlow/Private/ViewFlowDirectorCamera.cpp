#include "ViewFlowDirector.h"

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "ViewFlowCameraModifier.h"
#include "ViewFlowMath.h"

namespace
{
	FViewFlowCameraState OrbitState(const FViewFlowCamera& Camera, const FVector2D& ViewSizePx)
	{
		FViewFlowCameraState State;
		State.Orbit = { Camera.AzimuthDeg, Camera.ElevationDeg, Camera.DistanceCm };
		State.TargetCm = Camera.TargetOffsetCm;
		State.RollDeg = Camera.RollDeg;
		State.HorizontalFovDeg = ViewFlowMath::StageHorizontalFov(Camera.StageVerticalFovDeg, ViewSizePx);
		State.OffCenter = ViewFlowMath::StageOffCenter(Camera.ScreenOffset, ViewSizePx);
		return State;
	}

	/** One end of the blend in Anchor space: the view's orbit, or Live for a Live view. */
	FViewFlowCameraState GetEndpointState(const FViewFlowView& View, const FViewFlowLiveCamera& Live, const FTransform& Anchor, const FVector2D& ViewSizePx)
	{
		if (View.Camera.Source == EViewFlowCameraSource::Orbit)
		{
			return OrbitState(View.Camera, ViewSizePx);
		}
		return ViewFlowMath::LiveState(Live.Transform.GetRelativeTransform(Anchor), Live.FovDeg, Live.OffCenter);
	}
}

void AViewFlowDirector::EvaluateCamera(FMinimalViewInfo& InOutPOV, const FVector2D& ViewSizePx)
{
	const FViewFlowView* From = Flow ? Flow->FindView(Frame.From) : nullptr;
	const FViewFlowView* To = Flow ? Flow->FindView(Frame.To) : nullptr;
	if (!From || !To || (!Run.Active.IsSet() && To->Camera.Source == EViewFlowCameraSource::Live))
	{
		return;
	}

	const FViewFlowLiveCamera Live{ FTransform(InOutPOV.Rotation, InOutPOV.Location), InOutPOV.FOV, InOutPOV.OffCenterProjectionOffset };
	const FViewFlowCameraPath Path = Run.Active.IsSet() ? Run.Active->CameraPath : FViewFlowCameraPath();

	const FTransform FromAnchor = GetViewAnchor(*From);
	const FTransform Anchor = ViewFlowMath::BlendAnchor(FromAnchor, GetViewAnchor(*To), Frame.Eased);

	const bool bCaptureStart = Run.Active.IsSet() && Path.bCaptureLiveAtStart && From->Camera.Source == EViewFlowCameraSource::Live;
	const FViewFlowLiveCamera StartLive = bCaptureStart ? CaptureStartCamera(Live, FromAnchor) : Live;

	const FViewFlowCameraState FromState = GetEndpointState(*From, StartLive, Anchor, ViewSizePx);
	const FViewFlowCameraState ToState = GetEndpointState(*To, Live, Anchor, ViewSizePx);
	const float AzimuthDeltaDeg = Run.Active.IsSet() ? AdvanceAzimuthDelta(FromState.Orbit.AzimuthDeg, ToState.Orbit.AzimuthDeg, Path) : 0.f;

	TOptional<FQuat> SettledRotationArc;
	const FViewFlowCameraPose Pose = ViewFlowMath::BlendCamera(FromState, ToState, AzimuthDeltaDeg,
		Path.ArcDistanceCm, Path.ArcElevationDeg, Frame.Eased, ViewFlowMath::Bell(Frame.Eased),
		Run.Active.IsSet() ? CameraRun.RotationArc : SettledRotationArc);

	InOutPOV.Location = Anchor.TransformPosition(Pose.LocationCm);
	InOutPOV.Rotation = (Anchor.GetRotation() * Pose.Rotation).Rotator();
	InOutPOV.FOV = Pose.HorizontalFovDeg;
	InOutPOV.OffCenterProjectionOffset = Pose.OffCenter;
	InOutPOV.Rotation = (InOutPOV.Rotation.Quaternion() * ViewFlowMath::ParallaxCameraLook(Parallax, Flow->Parallax.Camera, Frame.Cover)).Rotator();
}

FViewFlowLiveCamera AViewFlowDirector::CaptureStartCamera(const FViewFlowLiveCamera& Live, const FTransform& StartAnchor)
{
	if (!CameraRun.CapturedStart.IsSet())
	{
		CameraRun.CapturedStart = FViewFlowLiveCamera{ Live.Transform.GetRelativeTransform(StartAnchor), Live.FovDeg, Live.OffCenter };
	}
	const FViewFlowLiveCamera& Captured = CameraRun.CapturedStart.GetValue();
	return { Captured.Transform * StartAnchor, Captured.FovDeg, Captured.OffCenter };
}

float AViewFlowDirector::AdvanceAzimuthDelta(const float FromAzimuthDeg, const float ToAzimuthDeg, const FViewFlowCameraPath& Path)
{
	if (CameraRun.AzimuthTrack.IsSet())
	{
		CameraRun.AzimuthTrack = ViewFlowMath::TrackAzimuth(CameraRun.AzimuthTrack.GetValue(), FromAzimuthDeg, ToAzimuthDeg);
	}
	else
	{
		const TOptional<float> Override = Path.bOverride_AzimuthDeltaDeg ? TOptional<float>(Path.AzimuthDeltaDeg) : TOptional<float>();
		CameraRun.AzimuthTrack = FViewFlowAzimuthTrack{ ViewFlowMath::ResolveAzimuthDelta(FromAzimuthDeg, ToAzimuthDeg, Override), FromAzimuthDeg, ToAzimuthDeg };
	}
	return CameraRun.AzimuthTrack->DeltaDeg;
}

FTransform AViewFlowDirector::GetViewAnchor(const FViewFlowView& View) const
{
	const APawn* Subject = View.Anchor == EViewFlowAnchor::Subject ? GetSubject() : nullptr;
	if (!Subject)
	{
		return MenuScene.Anchor;
	}
	return View.AnchorRotation == EViewFlowAnchorRotation::YawOnly
		? ViewFlowMath::YawOnlyAnchor(Subject->GetActorLocation(), Subject->GetActorRotation())
		: FTransform(Subject->GetActorQuat(), Subject->GetActorLocation());
}

void AViewFlowDirector::AddCameraModifier()
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	APlayerCameraManager* Manager = Controller ? Controller->PlayerCameraManager.Get() : nullptr;
	if (!Manager)
	{
		return;
	}
	CameraModifier = Cast<UViewFlowCameraModifier>(Manager->AddNewCameraModifier(UViewFlowCameraModifier::StaticClass()));
	if (CameraModifier.IsValid())
	{
		CameraModifier->Director = this;
	}
}

void AViewFlowDirector::RemoveCameraModifier()
{
	UViewFlowCameraModifier* Modifier = CameraModifier.Get();
	if (!Modifier)
	{
		return;
	}
	// UCameraModifier::CameraOwner is protected; the camera manager creates a modifier with itself as the outer.
	if (APlayerCameraManager* Manager = Cast<APlayerCameraManager>(Modifier->GetOuter()))
	{
		Manager->RemoveCameraModifier(Modifier);
	}
	CameraModifier.Reset();
}
