#include "FlightChaseArmComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Camera/CameraComponent.h"
#include "FlightCoreMath.h"
#include "FlightShipPawn.h"

void UFlightChaseArmComponent::SetChase(bool bInChase, const FFlightBodyParams& InBody, const FFlightControlParams& InControl,
	const FQuat& InFreeLook)
{
	if (bChase && !bInChase)
	{
		Chase.Reset();
	}
	bChase = bInChase;
	Body = InBody;
	Control = InControl;
	FreeLook = InFreeLook;
}

void UFlightChaseArmComponent::ApplyWorldOffset(const FVector& InOffset, bool bWorldShift)
{
	Super::ApplyWorldOffset(InOffset, bWorldShift);
	// The chase camera's lagged location is in world space, like the spring arm's own lag state the engine shifts.
	if (Chase.bStarted)
	{
		Chase.LocationCm += InOffset;
		Chase.CameraLocationCm += InOffset;
		Chase.PreviousBoomPointCm += InOffset;
		Chase.PreviousShipCm += InOffset;
	}
}

void UFlightChaseArmComponent::UpdateDesiredArmLocation(bool bDoTrace, bool bDoLocationLag, bool bDoRotationLag, float DeltaTime)
{
	if (!bChase)
	{
		// The chase camera never runs the spring arm's update, so the spring arm's lag state is where it last ran
		// (maybe the spawn): its first frame back runs without lag, which reseeds that state on the ship's pose.
		const bool bReseed = bWasChasing;
		bWasChasing = false;
		Super::UpdateDesiredArmLocation(bDoTrace, bDoLocationLag && !bReseed, bDoRotationLag && !bReseed, DeltaTime);
		return;
	}
	bWasChasing = true;

	// The ship is the arm's parent, the body: its location, its nose (the control frame's, as GetFlightForward reads
	// it), its speed and the arc rate and healthy side of its latest drift step, all as physics left them this frame.
	USceneComponent* Parent = GetAttachParent();
	const FTransform ShipTransform = Parent ? Parent->GetComponentTransform() : GetComponentTransform();
	const FVector Nose = FlightCoreMath::ControlToWorld(ShipTransform.GetRotation(), Body).GetForwardVector();
	UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Parent);
	Chase.ShipVelocityCmS = Primitive ? Primitive->GetPhysicsLinearVelocity() : FVector::ZeroVector;
	const double SpeedMs = Chase.ShipVelocityCmS.Size() / FlightCoreMath::CmPerMeter;
	const AFlightShipPawn* DriftShip = Cast<AFlightShipPawn>(GetOwner());
	Chase.DriftArcRateDegS = DriftShip ? DriftShip->GetDriftArcRateDegS() : 0.0;
	Chase.DriftSide = DriftShip ? DriftShip->GetDriftSide() : 0;
	const FQuat Rotation = Chase.Update(ShipTransform.GetLocation(), Nose, FreeLook, SpeedMs, DeltaTime, !bDoLocationLag, Control);
	if (UCameraComponent* Camera = FOVCamera.Get())
	{
		Camera->SetFieldOfView(FFlightChaseCamera::UpdateFOV(Camera->FieldOfView,
			Control.bCameraFramingCurve ? Chase.FramingSpeedMs : SpeedMs, DeltaTime, Control, OverrideFOV));
	}

	// The camera hangs on the arm's socket: hand it the chase camera's world transform the way the spring arm does.
	// The shake moves only what the camera shows: the camera's own location stays on the smooth lagged path.
	const FVector ShownCm = Chase.CameraLocationCm + Rotation.RotateVector(FFlightChaseCamera::ShakeOffsetCm(Chase.ShakeSeconds, SpeedMs, Control));
	bIsCameraFixed = false;
	UnfixedCameraPosition = ShownCm;
	const FTransform Relative = FTransform(Rotation, ShownCm).GetRelativeTransform(GetComponentTransform());
	RelativeSocketLocation = Relative.GetLocation();
	RelativeSocketRotation = Relative.GetRotation();
	UpdateChildTransforms();
}
