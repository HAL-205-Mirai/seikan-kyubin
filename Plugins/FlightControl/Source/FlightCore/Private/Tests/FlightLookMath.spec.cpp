#include "Misc/AutomationTest.h"
#include "FlightCoreLimits.h"
#include "FlightLookMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightLookMathSpec, "FlightControl.Core.FlightLookMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightControlParams C;

	void ExpectNear(const TCHAR* What, const FVector2D& Actual, const FVector2D& Expected, double Tolerance = 1e-3)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

END_DEFINE_SPEC(FFlightLookMathSpec)

void FFlightLookMathSpec::Define()
{
	BeforeEach([this]() { C = FFlightControlParams(); });

	Describe("Camera", [this]()
	{
		It("engages stick look past the threshold", [this]()
		{
			TestFalse(TEXT("noise"), FlightLookMath::IsStickLooking(FVector2D(0.03, 0.03), C));
			TestTrue(TEXT("push"), FlightLookMath::IsStickLooking(FVector2D(0.1, 0.0), C));
		});
		It("turns the view with mouse and stick, up is +Y, within the limits", [this]()
		{
			ExpectNear(TEXT("mouse"), FlightLookMath::UpdateFreeLook(FVector2D::ZeroVector, FVector2D(10.0, 5.0), FVector2D::ZeroVector, true, 0.016f, C), FVector2D(66.0, 33.0));
			ExpectNear(TEXT("stick one second"), FlightLookMath::UpdateFreeLook(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D(0.5, -0.25), true, 1.f, C), FVector2D(70.0, -35.0));
			ExpectNear(TEXT("limits"), FlightLookMath::UpdateFreeLook(FVector2D(160.0, 75.0), FVector2D(100.0, 100.0), FVector2D::ZeroVector, true, 0.016f, C), FVector2D(170.0, 80.0));
			C.bInvertFreeLookPitch = true;
			ExpectNear(TEXT("inverted"), FlightLookMath::UpdateFreeLook(FVector2D::ZeroVector, FVector2D(0.0, 5.0), FVector2D::ZeroVector, true, 0.016f, C), FVector2D(0.0, -33.0));
		});
		It("eases back to centre when released, without overshoot on a long frame", [this]()
		{
			ExpectNear(TEXT("half way"), FlightLookMath::UpdateFreeLook(FVector2D(40.0, -20.0), FVector2D::ZeroVector, FVector2D::ZeroVector, false, 1.f / 16.f, C), FVector2D(20.0, -10.0));
			ExpectNear(TEXT("long frame"), FlightLookMath::UpdateFreeLook(FVector2D(40.0, -20.0), FVector2D::ZeroVector, FVector2D::ZeroVector, false, 10.f, C), FVector2D::ZeroVector);
		});
		It("composes free look on the arm's mesh yaw", [this]()
		{
			const FRotator R = FlightLookMath::ArmRotation(FVector2D(-20.0, 10.0), 90.f);
			TestEqual(TEXT("pitch"), R.Pitch, 10.0, 1e-6);
			TestEqual(TEXT("yaw"), R.Yaw, 70.0, 1e-6);
			TestEqual(TEXT("roll"), R.Roll, 0.0, 1e-6);
		});
		It("eases the FOV toward base plus the afterburner bonus", [this]()
		{
			TestEqual(TEXT("afterburner, long frame"), FlightLookMath::UpdateFOV(90.f, true, 10.f, C), 104.f, 1e-4f);
			TestEqual(TEXT("back to base"), FlightLookMath::UpdateFOV(104.f, false, 10.f, C), 90.f, 1e-4f);
			TestEqual(TEXT("an eighth of a second"), FlightLookMath::UpdateFOV(90.f, true, 0.125f, C), 97.f, 1e-4f);
			C.BaseFOV = 500.f;
			TestEqual(TEXT("clamped"), FlightLookMath::UpdateFOV(90.f, false, 10.f, C), 170.f, 1e-4f);
		});
		It("leaves the FOV rule bit for bit alone without an override", [this]()
		{
			const float First = FlightLookMath::UpdateFOV(90.f, true, 0.125f, C);
			const float Second = FlightLookMath::UpdateFOV(90.f, true, 0.125f, C);
			TestTrue(TEXT("the same inputs give the same bits"), First == Second);
			TestTrue(TEXT("the afterburner rule still says 97"), First == 97.f);
		});
		It("eases the FOV toward a gameplay override, past the afterburner bonus", [this]()
		{
			const float From90 = FlightLookMath::UpdateFOV(90.f, true, 0.125f, C, 75.f);
			TestEqual(TEXT("an eighth of a second toward 75"), From90, 82.5f, 1e-4f);
			TestTrue(TEXT("above the override"), From90 > 75.f);
		});
		It("clamps an override to the camera limits", [this]()
		{
			TestEqual(TEXT("below the minimum"), FlightLookMath::UpdateFOV(90.f, false, 10.f, C, 5.f), FlightCoreLimits::MinCameraFOV, 1e-4f);
			TestEqual(TEXT("above the maximum"), FlightLookMath::UpdateFOV(90.f, false, 10.f, C, 200.f), FlightCoreLimits::MaxCameraFOV, 1e-4f);
		});
	});
}

#endif
