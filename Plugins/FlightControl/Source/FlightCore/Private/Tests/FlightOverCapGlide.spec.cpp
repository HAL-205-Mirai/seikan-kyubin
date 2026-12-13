#include "Misc/AutomationTest.h"
#include "FlightControlMath.h"
#include "FlightControlParams.h"
#include "FlightDriftState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightOverCapGlideSpec, "FlightControl.Core.OverCapGlide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightControlParams C;
	FFlightDriftState Drift;

	static constexpr float Dt = 1.f / 120.f;

	static FFlightCommand Fly(float Thrust, bool bAfterburner = false, bool bHandbrake = false)
	{
		FFlightCommand Out;
		Out.Thrust = Thrust;
		Out.bAfterburner = bAfterburner;
		Out.bHandbrake = bHandbrake;
		return Out;
	}

	/** One 120 Hz step with the nose at +X. */
	FVector Step(const FVector& VelocityMs, const FFlightCommand& Command)
	{
		return FlightControlMath::NextVelocityMs(Drift, VelocityMs, FVector::ForwardVector, Command, C, Dt);
	}

	/** Steps until the glide ends or Steps run out; answers the last velocity. */
	FVector StepUntilGlideEnds(FVector VelocityMs, const FFlightCommand& Command, int32 Steps)
	{
		for (int32 Index = 0; Index < Steps && Drift.OverCapGlideRateMs2 > 0.f; ++Index)
		{
			VelocityMs = Step(VelocityMs, Command);
		}
		return VelocityMs;
	}

END_DEFINE_SPEC(FFlightOverCapGlideSpec)

void FFlightOverCapGlideSpec::Define()
{
	BeforeEach([this]()
	{
		C = FFlightControlParams();
		Drift = FFlightDriftState();
	});

	It("slows a thrusting ship above the cap at the glide rate", [this]()
	{
		Drift.OverCapGlideRateMs2 = 360.f;
		TestEqual(TEXT("400 - 360/120"), Step(FVector(400.0, 0.0, 0.0), Fly(1.f)), FVector(397.0, 0.0, 0.0), 1e-4);
		TestEqual(TEXT("still gliding"), Drift.OverCapGlideRateMs2, 360.f);
	});

	It("slows a coasting ship above the cap at the glide rate, down to the cap only", [this]()
	{
		Drift.OverCapGlideRateMs2 = 360.f;
		TestEqual(TEXT("400 - 360/120 without thrust"), Step(FVector(400.0, 0.0, 0.0), Fly(0.f)), FVector(397.0, 0.0, 0.0), 1e-4);
		TestEqual(TEXT("121 stops at the cap 120"), Step(FVector(121.0, 0.0, 0.0), Fly(0.f)), FVector(120.0, 0.0, 0.0), 1e-4);
		TestEqual(TEXT("the glide ended at the cap"), Drift.OverCapGlideRateMs2, 0.f);
		TestEqual(TEXT("then the usual deceleration"), Step(FVector(120.0, 0.0, 0.0), Fly(0.f)), FVector(120.0 - 20.0 / 120.0, 0.0, 0.0), 1e-4);
	});

	It("ends at the afterburner's cap with the afterburner lit", [this]()
	{
		Drift.OverCapGlideRateMs2 = 360.f;
		const FVector End = StepUntilGlideEnds(FVector(400.0, 0.0, 0.0), Fly(1.f, true), 1000);
		TestEqual(TEXT("120 x 1.8"), End, FVector(216.0, 0.0, 0.0), 1e-3);
		TestEqual(TEXT("the glide ended"), Drift.OverCapGlideRateMs2, 0.f);
	});

	It("ends at DriftMaxSpeed with the handbrake held", [this]()
	{
		Drift.OverCapGlideRateMs2 = 360.f;
		const FVector End = StepUntilGlideEnds(FVector(400.0, 0.0, 0.0), Fly(1.f, false, true), 1000);
		TestEqual(TEXT("the handbrake's cap"), End.Size(), static_cast<double>(C.DriftMaxSpeed), 1e-3);
		TestEqual(TEXT("the glide ended"), Drift.OverCapGlideRateMs2, 0.f);
	});

	It("never slows slower than Deceleration", [this]()
	{
		Drift.OverCapGlideRateMs2 = 1.f;
		TestEqual(TEXT("the deceleration wins"), Step(FVector(400.0, 0.0, 0.0), Fly(1.f)), FVector(400.0 - 20.0 / 120.0, 0.0, 0.0), 1e-4);
	});

	It("leaves the over-cap deceleration alone without a glide", [this]()
	{
		TestEqual(TEXT("an afterburner release still slows at Deceleration"), Step(FVector(216.0, 0.0, 0.0), Fly(1.f)), FVector(216.0 - 20.0 / 120.0, 0.0, 0.0), 1e-4);
	});

	It("ends under a speed hold", [this]()
	{
		Drift.OverCapGlideRateMs2 = 360.f;
		FFlightCommand Hold = Fly(1.f);
		Hold.bSpeedHold = true;
		Hold.SpeedHoldMs = 60.f;
		Hold.SpeedHoldRateMs2 = 100.f;
		Step(FVector(400.0, 0.0, 0.0), Hold);
		TestEqual(TEXT("the hold ends the glide"), Drift.OverCapGlideRateMs2, 0.f);
	});

	It("ends in the backward split", [this]()
	{
		Drift.OverCapGlideRateMs2 = 360.f;
		Step(FVector(-400.0, 0.0, 0.0), Fly(1.f));
		TestEqual(TEXT("the split ends the glide"), Drift.OverCapGlideRateMs2, 0.f);
	});

	It("is cleared by the drift state's reset", [this]()
	{
		Drift.OverCapGlideRateMs2 = 360.f;
		Drift.Reset();
		TestEqual(TEXT("reset"), Drift.OverCapGlideRateMs2, 0.f);
	});
}

#endif
