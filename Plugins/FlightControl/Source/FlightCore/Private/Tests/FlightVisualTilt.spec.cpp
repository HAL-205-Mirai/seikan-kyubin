#include "Misc/AutomationTest.h"
#include "FlightCoreMath.h"
#include "FlightVisualTilt.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightVisualTiltSpec, "FlightControl.Core.FlightVisualTilt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightControlParams C;
	FFlightBodyParams P;

	static FFlightCommand Stick(float Turn, float Pitch)
	{
		FFlightCommand Command;
		Command.Turn = Turn;
		Command.Pitch = Pitch;
		return Command;
	}

	/** A control-frame vector carried through the tilt: into the mesh frame, rotated by MeshRotation, back out. */
	FVector Tilted(const FFlightVisualTilt& Tilt, const FVector& V, const FQuat& Offset = FQuat::Identity) const
	{
		const FQuat MeshFromControl = FlightCoreMath::MeshFromControl(P);
		return MeshFromControl.UnrotateVector(Tilt.MeshRotation(P, Offset).RotateVector(MeshFromControl.RotateVector(V)));
	}

END_DEFINE_SPEC(FFlightVisualTiltSpec)

void FFlightVisualTiltSpec::Define()
{
	BeforeEach([this]()
	{
		C = FFlightControlParams();
		P = FFlightBodyParams();
	});

	It("follows the stick to MaxVisualRoll and MaxVisualPitch", [this]()
	{
		FFlightVisualTilt Tilt;
		Tilt.Update(Stick(1.f, 1.f), 0.f, 10.f, C);
		TestTrue(TEXT("full right, full up"), FMath::IsNearlyEqual(Tilt.RollDeg, C.MaxVisualRoll, 1e-3f) && FMath::IsNearlyEqual(Tilt.PitchDeg, 20.f, 1e-3f));
		Tilt.Update(Stick(-0.5f, -1.f), 0.f, 10.f, C);
		TestTrue(TEXT("half left, full down"), FMath::IsNearlyEqual(Tilt.RollDeg, -0.5f * C.MaxVisualRoll, 1e-3f) && FMath::IsNearlyEqual(Tilt.PitchDeg, -20.f, 1e-3f));
		Tilt.Update(Stick(0.f, 0.f), 0.f, 10.f, C);
		TestTrue(TEXT("released: back to none"), FMath::IsNearlyZero(Tilt.RollDeg, 1e-3f) && FMath::IsNearlyZero(Tilt.PitchDeg, 1e-3f));
	});

	It("eases at VisualTiltSpeed without passing the target", [this]()
	{
		FFlightVisualTilt Tilt;
		Tilt.Update(Stick(1.f, 0.f), 0.f, 0.05f, C);
		// FInterpTo's clamped linear factor: 0.05 s at 8/s is 0.4 of the target.
		TestEqual(TEXT("0.05 s at 8/s"), Tilt.RollDeg, 0.4f * C.MaxVisualRoll, 1e-3f);
		Tilt.Update(Stick(1.f, 0.f), 0.f, 1.f, C);
		TestEqual(TEXT("a long step lands on it"), Tilt.RollDeg, C.MaxVisualRoll, 1e-3f);
		C.VisualTiltSpeed = 0.f;
		Tilt.Update(Stick(-1.f, 0.f), 0.f, 0.01f, C);
		TestEqual(TEXT("0: at once"), Tilt.RollDeg, -C.MaxVisualRoll, 1e-3f);
	});

	It("clamps the tilt to FlightCoreLimits", [this]()
	{
		C.MaxVisualRoll = 120.f; C.MaxVisualPitch = 60.f;
		FFlightVisualTilt Tilt;
		Tilt.Update(Stick(1.f, 1.f), 0.f, 10.f, C);
		TestTrue(TEXT("90 and 45"), FMath::IsNearlyEqual(Tilt.RollDeg, 90.f, 1e-3f) && FMath::IsNearlyEqual(Tilt.PitchDeg, 45.f, 1e-3f));
	});

	It("never tilts the model past MaxPitch", [this]()
	{
		// Defaults: MaxPitch 70, MaxVisualPitch 20. Long steps land on the target.
		FFlightVisualTilt Tilt;
		Tilt.Update(Stick(0.f, 1.f), 0.f, 10.f, C);
		TestEqual(TEXT("body 0, stick up: all of it"), Tilt.PitchDeg, 20.f, 1e-3f);
		Tilt.Update(Stick(0.f, 1.f), 60.f, 10.f, C);
		TestEqual(TEXT("body 60 leaves 10"), Tilt.PitchDeg, 10.f, 1e-3f);
		Tilt.Update(Stick(0.f, 1.f), 70.f, 10.f, C);
		TestEqual(TEXT("at the limit: none"), Tilt.PitchDeg, 0.f, 1e-3f);
		Tilt.Update(Stick(0.f, 1.f), 75.f, 10.f, C);
		TestEqual(TEXT("past the limit: pulls back"), Tilt.PitchDeg, -5.f, 1e-3f);
		Tilt.Update(Stick(0.f, -1.f), -70.f, 10.f, C);
		TestEqual(TEXT("at -limit, stick down: none"), Tilt.PitchDeg, 0.f, 1e-3f);
		Tilt.Update(Stick(0.f, 1.f), -70.f, 10.f, C);
		TestEqual(TEXT("at -limit, stick up: all of it"), Tilt.PitchDeg, 20.f, 1e-3f);
		Tilt.Update(Stick(0.f, -1.f), 70.f, 10.f, C);
		TestEqual(TEXT("at the limit, stick down: all of it"), Tilt.PitchDeg, -20.f, 1e-3f);

		// The eased value is held inside the window too: at body 65 the model may add only 5.
		Tilt.PitchDeg = 20.f;
		Tilt.Update(Stick(0.f, 1.f), 65.f, 1.f / 120.f, C);
		TestEqual(TEXT("easing does not pass the limit"), Tilt.PitchDeg, 5.f, 1e-4f);

		C.MaxPitch = 40.f;
		Tilt.Update(Stick(0.f, 1.f), 40.f, 10.f, C);
		TestEqual(TEXT("custom MaxPitch 40: none at the limit"), Tilt.PitchDeg, 0.f, 1e-3f);

		// Beyond reach (body 100 > 70 + 20): the model gives all it has, pulling the nose back.
		C.MaxPitch = 70.f;
		Tilt.Update(Stick(0.f, 1.f), 100.f, 10.f, C);
		TestEqual(TEXT("beyond reach: pulls all the way back"), Tilt.PitchDeg, -20.f, 1e-3f);

		// Lower beyond reach (body -100 < -70 - 20): the model gives all it has the other way.
		Tilt.Update(Stick(0.f, -1.f), -100.f, 10.f, C);
		TestEqual(TEXT("lower beyond reach: pulls all the way up"), Tilt.PitchDeg, 20.f, 1e-3f);

		// A zero limit leaves no room at all, even level and with the stick up.
		C.MaxPitch = 0.f;
		Tilt.Update(Stick(0.f, 1.f), 0.f, 10.f, C);
		TestEqual(TEXT("MaxPitch 0: no model pitch"), Tilt.PitchDeg, 0.f, 1e-4f);

		// A zero visual pitch means no extra pitch whatever the body does.
		C.MaxPitch = 70.f;
		C.MaxVisualPitch = 0.f;
		Tilt.Update(Stick(0.f, 1.f), 30.f, 10.f, C);
		TestEqual(TEXT("MaxVisualPitch 0: no extra pitch"), Tilt.PitchDeg, 0.f, 1e-4f);

		// The easing clamp on the negative side: tilt -20 at body -50, then body -65 only allows -5.
		C.MaxVisualPitch = 20.f;
		Tilt.Update(Stick(0.f, -1.f), -50.f, 10.f, C);
		TestEqual(TEXT("body -50: all of it down"), Tilt.PitchDeg, -20.f, 1e-3f);
		Tilt.Update(Stick(0.f, -1.f), -65.f, 1.f / 120.f, C);
		TestEqual(TEXT("easing holds the negative side"), Tilt.PitchDeg, -5.f, 1e-4f);
	});

	It("resets to no tilt", [this]()
	{
		FFlightVisualTilt Tilt;
		Tilt.RollDeg = 40.f; Tilt.PitchDeg = -10.f;
		Tilt.Reset();
		TestTrue(TEXT("zero"), Tilt.RollDeg == 0.f && Tilt.PitchDeg == 0.f);
		TestTrue(TEXT("identity"), Tilt.MeshRotation(P).Equals(FQuat::Identity, 1e-9));
	});

	It("tilts the mesh about the control frame: pitch first, then roll about the nose", [this]()
	{
		const double Sin70 = FMath::Sin(FMath::DegreesToRadians(70.0));
		const double Cos70 = FMath::Cos(FMath::DegreesToRadians(70.0));
		const double Sin20 = FMath::Sin(FMath::DegreesToRadians(20.0));
		const double Cos20 = FMath::Cos(FMath::DegreesToRadians(20.0));

		// With MeshYawOffsetDeg 90: the mesh's nose is +Y.
		P.MeshYawOffsetDeg = 90.f;
		FFlightVisualTilt Tilt;
		Tilt.RollDeg = 70.f;
		TestTrue(TEXT("roll: the nose stays"), Tilted(Tilt, FVector::ForwardVector).Equals(FVector(1.0, 0.0, 0.0), 1e-6));
		TestTrue(TEXT("roll right: the right wing goes down"), Tilted(Tilt, FVector::RightVector).Equals(FVector(0.0, Cos70, -Sin70), 1e-6));

		Tilt.RollDeg = 0.f;
		Tilt.PitchDeg = 20.f;
		TestTrue(TEXT("pitch up: the nose rises"), Tilted(Tilt, FVector::ForwardVector).Equals(FVector(Cos20, 0.0, Sin20), 1e-6));

		Tilt.RollDeg = 70.f;
		TestTrue(TEXT("both: the roll is about the pitched nose"), Tilted(Tilt, FVector::ForwardVector).Equals(FVector(Cos20, 0.0, Sin20), 1e-6));
	});

	It("rolls the right wing about the pitched nose", [this]()
	{
		// MeshYawOffsetDeg 90; roll 70, pitch 20: in the control frame the right (0,1,0) goes to
		// (sin20*sin70, cos70, -cos20*sin70) within 1e-6 (the same Tilted helper as the nose cases): rolled right about
		// the pitched nose, the right wing drops along minus the pitched up axis (-sin20, 0, cos20).
		const double Sin70 = FMath::Sin(FMath::DegreesToRadians(70.0));
		const double Cos70 = FMath::Cos(FMath::DegreesToRadians(70.0));
		const double Sin20 = FMath::Sin(FMath::DegreesToRadians(20.0));
		const double Cos20 = FMath::Cos(FMath::DegreesToRadians(20.0));

		P.MeshYawOffsetDeg = 90.f;
		FFlightVisualTilt Tilt;
		Tilt.RollDeg = 70.f;
		Tilt.PitchDeg = 20.f;
		TestTrue(TEXT("right wing"), Tilted(Tilt, FVector::RightVector).Equals(FVector(Sin20 * Sin70, Cos70, -Cos20 * Sin70), 1e-6));
	});

	It("leaves the rotation unchanged with an identity offset", [this]()
	{
		P.MeshYawOffsetDeg = 90.f;
		FFlightVisualTilt Tilt;
		Tilt.RollDeg = 30.f;
		Tilt.PitchDeg = 15.f;
		const FQuat Plain = Tilt.MeshRotation(P);
		const FQuat WithIdentity = Tilt.MeshRotation(P, FQuat::Identity);
		TestTrue(TEXT("bit for bit"), Plain.X == WithIdentity.X && Plain.Y == WithIdentity.Y && Plain.Z == WithIdentity.Z && Plain.W == WithIdentity.W);
	});

	It("applies the offset after the tilt: a roll offset turns about the pitched nose", [this]()
	{
		const double Sin20 = FMath::Sin(FMath::DegreesToRadians(20.0));
		const double Cos20 = FMath::Cos(FMath::DegreesToRadians(20.0));
		P.MeshYawOffsetDeg = 90.f;
		FFlightVisualTilt Tilt;
		Tilt.PitchDeg = 20.f;
		// Roll right is negative about the nose, as in MeshRotation.
		const FQuat RollRight90(FVector::ForwardVector, FMath::DegreesToRadians(-90.0));
		TestTrue(TEXT("the nose stays pitched"), Tilted(Tilt, FVector::ForwardVector, RollRight90).Equals(FVector(Cos20, 0.0, Sin20), 1e-6));
		TestTrue(TEXT("the right wing drops along minus the pitched up axis"), Tilted(Tilt, FVector::RightVector, RollRight90).Equals(FVector(Sin20, 0.0, -Cos20), 1e-6));
	});

	It("treats a negative model limit as no tilt", [this]()
	{
		C.MaxVisualRoll = -30.f; C.MaxVisualPitch = -10.f;
		FFlightVisualTilt Tilt;
		Tilt.Update(Stick(1.f, 1.f), 0.f, 10.f, C);
		TestTrue(TEXT("none"), FMath::IsNearlyZero(Tilt.RollDeg, 1e-6f) && FMath::IsNearlyZero(Tilt.PitchDeg, 1e-6f));
	});
}

#endif
