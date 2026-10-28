#include "Flight/Control/Jet/JetPilot.h"

#include "Flight/Control/FlightMath.h"

void FJetPilot::Enter(const FVector& VelocityCmS, const FQuat& ControlWorld, const FJetControlParams& J)
{
	const double ForwardMs = FVector::DotProduct(VelocityCmS, ControlWorld.GetForwardVector()) / FlightMath::CmPerMeter;
	Throttle = JetMath::ThrottleForSpeed(ForwardMs, J);
	bAfterburner = false;
	bFreeLook = false;
	FreeLookOffset = FVector2D::ZeroVector;
}

void FJetPilot::Exit()
{
	bAfterburner = false;
	bFreeLook = false;
	FreeLookOffset = FVector2D::ZeroVector;
}

FJetCommand FJetPilot::Update(const FJetRawInput& Raw, float Dt, const FShipFlightParams& P, const FJetControlParams& J)
{
	const FJetInput In = JetMath::ShapeInput(Raw, P);
	Throttle = JetMath::UpdateThrottle(Throttle, In.ThrottleInput, Dt, J);
	bAfterburner = In.bAfterburner;

	// The mouse only turns the view while the right button is held; the stick engages by being pushed.
	const FVector2D Stick = FlightMath::ShapeStick(Raw.LookStick, P.StickDeadzone, P.StickExponent);
	bFreeLook = Raw.bFreeLook || JetMath::IsStickLooking(Stick, J);
	FreeLookOffset = JetMath::UpdateFreeLook(FreeLookOffset, Raw.bFreeLook ? Raw.Look : FVector2D::ZeroVector, Stick, bFreeLook, Dt, J);

	FJetCommand Cmd;
	Cmd.Pitch = J.bInvertPitch ? -In.Pitch : In.Pitch;
	Cmd.Roll = In.Roll;
	Cmd.Yaw = In.Yaw;
	Cmd.Throttle = Throttle;
	Cmd.bAfterburner = bAfterburner;
	Cmd.bAutoLevel = In.bAutoLevel;
	return Cmd;
}
