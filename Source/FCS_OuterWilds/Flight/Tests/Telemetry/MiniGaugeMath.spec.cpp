#include "Misc/AutomationTest.h"
#include "Flight/Telemetry/MiniGaugeMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FMiniGaugeMathSpec, "FCS.Flight.Telemetry.MiniGaugeMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FShipFlightParams P;

END_DEFINE_SPEC(FMiniGaugeMathSpec)

void FMiniGaugeMathSpec::Define()
{
	BeforeEach([this]() { P = FShipFlightParams(); });

	It("stretches only the cubes facing the given vector", [this]()
	{
		const FVector ForwardRightUp(1.0, 0.5, 0.25); // control frame: forward, right, up
		const float Size = 0.6f;
		const float Max = 6.f;
		TestEqual(TEXT("forward"), MiniGaugeMath::StretchedLength(EThrustCube::Forward, ForwardRightUp, Size, Max), Size + Max, 1e-4f);
		TestEqual(TEXT("back"), MiniGaugeMath::StretchedLength(EThrustCube::Back, ForwardRightUp, Size, Max), Size, 1e-4f);
		TestEqual(TEXT("right"), MiniGaugeMath::StretchedLength(EThrustCube::Right, ForwardRightUp, Size, Max), Size + 0.5f * Max, 1e-4f);
		TestEqual(TEXT("left"), MiniGaugeMath::StretchedLength(EThrustCube::Left, ForwardRightUp, Size, Max), Size, 1e-4f);
		TestEqual(TEXT("up"), MiniGaugeMath::StretchedLength(EThrustCube::Up, ForwardRightUp, Size, Max), Size + 0.25f * Max, 1e-4f);
		TestEqual(TEXT("down"), MiniGaugeMath::StretchedLength(EThrustCube::Down, ForwardRightUp, Size, Max), Size, 1e-4f);
		TestEqual(TEXT("back thrust"), MiniGaugeMath::StretchedLength(EThrustCube::Back, FVector(-1.0, 0.0, 0.0), Size, Max), Size + Max, 1e-4f);
		TestEqual(TEXT("down thrust"), MiniGaugeMath::StretchedLength(EThrustCube::Down, FVector(0.0, 0.0, -0.5), Size, Max), Size + 0.5f * Max, 1e-4f);
	});

	It("lays the mini cubes out around the gauge centre in the control frame", [this]()
	{
		const FTransform Idle = MiniGaugeMath::CubeTransform(EThrustCube::Forward, P.MiniCubeSize, P);
		// Inner face at MiniCoreRadius 3 cm, centre half a cube (0.75 cm) further out, along +X.
		TestTrue(*FString::Printf(TEXT("forward at %s"), *Idle.GetLocation().ToString()), Idle.GetLocation().Equals(FVector(3.75, 0.0, 0.0), 1e-3));
		TestTrue(TEXT("scale"), Idle.GetScale3D().Equals(FVector(P.MiniCubeSize, P.MiniCubeSize, P.MiniCubeSize), 1e-5));
		const float Full = MiniGaugeMath::StretchedLength(EThrustCube::Down, FVector(0.0, 0.0, -1.0), P.MiniCubeSize, P.MiniMaxStretch);
		const FTransform Down = MiniGaugeMath::CubeTransform(EThrustCube::Down, Full, P);
		TestTrue(*FString::Printf(TEXT("down at %s"), *Down.GetLocation().ToString()), Down.GetLocation().Equals(FVector(0.0, 0.0, -(3.0 + 50.0 * Full)), 1e-3));
		TestTrue(TEXT("down cube points down"), Down.GetRotation().GetForwardVector().Equals(FVector(0.0, 0.0, -1.0), 1e-4));
		const FTransform Left = MiniGaugeMath::CubeTransform(EThrustCube::Left, P.MiniCubeSize, P);
		TestTrue(TEXT("left on -Y"), Left.GetLocation().Y < 0.0 && FMath::IsNearlyZero(Left.GetLocation().X, 1e-3));
	});

	It("shows exhaust on the mini gauge: thrust stretches the opposite cube", [this]()
	{
		const FVector ForwardRightUp(1.0, 0.5, 0.25);
		const float Size = P.MiniCubeSize;
		const float Max = P.MiniMaxStretch;
		TestEqual(TEXT("forward cube idle"), MiniGaugeMath::CubeLength(EThrustCube::Forward, ForwardRightUp, P), Size, 1e-6f);
		TestEqual(TEXT("back cube full"), MiniGaugeMath::CubeLength(EThrustCube::Back, ForwardRightUp, P), Size + Max, 1e-6f);
		TestEqual(TEXT("right cube idle"), MiniGaugeMath::CubeLength(EThrustCube::Right, ForwardRightUp, P), Size, 1e-6f);
		TestEqual(TEXT("left cube half"), MiniGaugeMath::CubeLength(EThrustCube::Left, ForwardRightUp, P), Size + 0.5f * Max, 1e-6f);
		TestEqual(TEXT("up cube idle"), MiniGaugeMath::CubeLength(EThrustCube::Up, ForwardRightUp, P), Size, 1e-6f);
		TestEqual(TEXT("down cube quarter"), MiniGaugeMath::CubeLength(EThrustCube::Down, ForwardRightUp, P), Size + 0.25f * Max, 1e-6f);
	});

	It("tilts the mini gauge so up stays vertical on screen and forward is visible", [this]()
	{
		const FQuat Q = MiniGaugeMath::Rotation(P);
		const FVector Up = Q.RotateVector(FVector::UpVector);
		TestEqual(TEXT("up has no sideways lean"), Up.Y, 0.0, 1e-6);
		TestTrue(TEXT("up leans toward the camera (seen from above)"), Up.X < 0.0 && Up.Z > 0.9);
		const FVector Forward = Q.RotateVector(FVector::ForwardVector);
		TestTrue(*FString::Printf(TEXT("forward not end-on: %s"), *Forward.ToString()), FMath::Abs(Forward.Y) > 0.5);
	});

	It("anchors the mini gauge in the lower left of the view", [this]()
	{
		// FOV 90 at 1 m: half width 100 cm; 16:9 gives half height 56.25 cm.
		const FVector Anchor = MiniGaugeMath::Anchor(90.f, 16.f / 9.f, P);
		TestTrue(*FString::Printf(TEXT("anchor %s"), *Anchor.ToString()), Anchor.Equals(FVector(100.0, -78.0, -34.875), 1e-3));
		const FVector Wide = MiniGaugeMath::Anchor(90.f, 21.f / 9.f, P);
		TestTrue(TEXT("wider screen keeps it inside the shorter view"), Wide.Z > Anchor.Z);
	});
}

#endif
