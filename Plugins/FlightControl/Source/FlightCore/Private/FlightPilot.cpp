#include "FlightPilot.h"

#include "FlightControlMath.h"
#include "FlightCoreMath.h"
#include "FlightLookMath.h"

void FFlightPilot::Reset()
{
	Thrust = 0.f;
	bAfterburner = false;
	bFreeLook = false;
	FreeLook = FFlightFreeLook();
}

FFlightCommand FFlightPilot::Update(const FFlightRawInput& Raw, float Dt, const FFlightBodyParams& P, const FFlightControlParams& C)
{
	const FFlightCommand Cmd = FlightControlMath::ShapeInput(Raw, P, C);
	Thrust = Cmd.Thrust;
	bAfterburner = Cmd.bAfterburner;

	// The free look turns with the mouse and the right stick; the view eases back to centre once released.
	const FVector2D Stick = FlightCoreMath::ShapeStick(Raw.LookStick, P.StickDeadzone, P.StickExponent);
	bFreeLook = Raw.bFreeLook || FlightLookMath::IsStickLooking(Stick, C);
	FlightLookMath::UpdateFreeLook(FreeLook, Raw.bFreeLook ? Raw.Look : FVector2D::ZeroVector, Stick, bFreeLook, Dt, C);
	return Cmd;
}
