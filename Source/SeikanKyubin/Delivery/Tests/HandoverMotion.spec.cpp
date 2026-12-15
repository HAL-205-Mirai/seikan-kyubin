#include "Misc/AutomationTest.h"

#include "Delivery/Presentation/HandoverMotion.h"
#include "Delivery/Presentation/SpinHandoverMotion.h"
#include "Misc/DataValidation.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FHandoverMotionSpec, "SKKB.Delivery.HandoverMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FVector RollRightAxis = -FVector::ForwardVector;

	USpinHandoverMotion* MakeMotion(float SpinDurationS, float CargoTravelDurationS) const
	{
		USpinHandoverMotion* NewMotion = NewObject<USpinHandoverMotion>(GetTransientPackage());
		NewMotion->SpinDurationS = SpinDurationS;
		NewMotion->CargoTravelDurationS = CargoTravelDurationS;
		return NewMotion;
	}

	/** A linear 0.9 s forward swing after a linear wind-up. */
	USpinHandoverMotion* MakeWindUpMotion(float WindUpDeg, float WindUpDurationS) const
	{
		USpinHandoverMotion* NewMotion = MakeMotion(0.9f, 0.4f);
		NewMotion->bWindUp = true;
		NewMotion->WindUpDeg = WindUpDeg;
		NewMotion->WindUpDurationS = WindUpDurationS;
		return NewMotion;
	}

	HandoverMotion::FSpinPlan Plan(const FVector& Target, const USpinHandoverMotion& Motion) const
	{
		return HandoverMotion::PlanSpin(FVector::UpVector, Target, RollRightAxis, Motion);
	}

	void TestPlan(const TCHAR* What, const FVector& Target, const USpinHandoverMotion& Motion, const FVector& ExpectedAxis, float ExpectedTriggerDeg)
	{
		const HandoverMotion::FSpinPlan SpinPlan = Plan(Target, Motion);
		TestTrue(*FString::Printf(TEXT("%s: axis %s"), What, *SpinPlan.Axis.ToString()), SpinPlan.Axis.Equals(ExpectedAxis, 1e-4));
		TestEqual(*FString::Printf(TEXT("%s: trigger"), What), SpinPlan.TriggerAngleDeg, ExpectedTriggerDeg, 1e-3f);
	}

END_DEFINE_SPEC(FHandoverMotionSpec)

void FHandoverMotionSpec::Define()
{
	It("spins about a unit axis with no yaw that turns the up onto the planet at the trigger", [this]()
	{
		const USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
		struct FNamedTarget
		{
			const TCHAR* Name;
			FVector Direction;
		};
		const FNamedTarget Targets[] = {
			{ TEXT("left"), -FVector::RightVector },
			{ TEXT("right"), FVector::RightVector },
			{ TEXT("ahead"), FVector::ForwardVector },
			{ TEXT("behind"), -FVector::ForwardVector },
			{ TEXT("diagonal ahead-left"), FVector(1.0, -1.0, 0.0) },
			{ TEXT("below"), -FVector::UpVector },
			{ TEXT("below, ahead and left"), FVector(0.4, -0.3, -1.0) },
			{ TEXT("above and behind"), FVector(-0.5, 0.2, 1.0) },
		};
		for (const FNamedTarget& Target : Targets)
		{
			const HandoverMotion::FSpinPlan SpinPlan = Plan(Target.Direction * 300.0, *Motion);
			TestEqual(*FString::Printf(TEXT("%s: no yaw"), Target.Name), SpinPlan.Axis.Z, 0.0, 1e-6);
			TestEqual(*FString::Printf(TEXT("%s: unit"), Target.Name), SpinPlan.Axis.Size(), 1.0, 1e-6);
			const FVector Spun = FQuat(SpinPlan.Axis, FMath::DegreesToRadians(SpinPlan.TriggerAngleDeg)).RotateVector(FVector::UpVector);
			TestTrue(*FString::Printf(TEXT("%s: up onto the planet"), Target.Name), Spun.Equals(Target.Direction.GetSafeNormal(), 1e-4));
		}
	});

	It("rolls toward a planet to a side and pitches toward one ahead", [this]()
	{
		const USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
		TestPlan(TEXT("right: roll right"), FVector::RightVector, *Motion, RollRightAxis, 90.f);
		TestPlan(TEXT("left: roll left"), -FVector::RightVector, *Motion, FVector::ForwardVector, 90.f);
		TestPlan(TEXT("ahead: nose down"), FVector::ForwardVector, *Motion, FVector::RightVector, 90.f);
	});

	It("takes the angle between the up and the planet, in [0, 180]", [this]()
	{
		const USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
		TestEqual(TEXT("up and right"), Plan(FVector(0.0, 300.0, 300.0), *Motion).TriggerAngleDeg, 45.f, 1e-3f);
		TestEqual(TEXT("ahead and down"), Plan(FVector(1.0, 0.0, -1.0), *Motion).TriggerAngleDeg, 135.f, 1e-3f);
	});

	It("rolls right when the planet lies straight above or below", [this]()
	{
		const USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
		TestPlan(TEXT("below"), -FVector::UpVector, *Motion, RollRightAxis, 180.f);
		TestTrue(TEXT("almost below"), Plan(FVector(0.001, 0.0, -1.0), *Motion).Axis.Equals(RollRightAxis, 1e-4));
		TestPlan(TEXT("above"), FVector(0.0, 0.0, 500.0), *Motion, RollRightAxis, 0.f);
	});

	It("moves the trigger back by the release lead, not below 0 without a wind-up", [this]()
	{
		USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
		Motion->ReleaseLeadDeg = 90.f;
		const FVector At150Deg(0.0, 0.5, -FMath::Sqrt(3.0) / 2.0);
		TestPlan(TEXT("150 less 90"), At150Deg, *Motion, RollRightAxis, 60.f);
		TestPlan(TEXT("lead past the planet: at once"), FVector(0.0, 1.0, 1.0), *Motion, RollRightAxis, 0.f);
		TestPlan(TEXT("below: from 180"), -FVector::UpVector, *Motion, RollRightAxis, 90.f);
	});

	It("lets the trigger go back to the wound-up angle, not below it", [this]()
	{
		USpinHandoverMotion* Motion = MakeWindUpMotion(60.f, 0.3f);
		Motion->ReleaseLeadDeg = 120.f;
		TestPlan(TEXT("90 less 120"), FVector::RightVector, *Motion, RollRightAxis, -30.f);
		Motion->ReleaseLeadDeg = 180.f;
		TestPlan(TEXT("clamped at -WindUpDeg"), FVector::RightVector, *Motion, RollRightAxis, -60.f);
		USpinHandoverMotion* NoWindUpTime = MakeWindUpMotion(60.f, 0.f);
		NoWindUpTime->ReleaseLeadDeg = 180.f;
		TestPlan(TEXT("no wind-up time: clamped at 0"), FVector::RightVector, *NoWindUpTime, RollRightAxis, 0.f);
	});

	It("spins 0 to 360 over the spin duration without a wind-up", [this]()
	{
		const USpinHandoverMotion* Plain = MakeMotion(0.9f, 0.4f);
		const USpinHandoverMotion* NoWindUpTime = MakeWindUpMotion(60.f, 0.f);
		const USpinHandoverMotion* NoWindUpAngle = MakeWindUpMotion(0.f, 0.3f);
		USpinHandoverMotion* WindUpSwitchedOff = MakeWindUpMotion(60.f, 0.3f);
		WindUpSwitchedOff->bWindUp = false;
		for (const USpinHandoverMotion* Motion : { Plain, NoWindUpTime, NoWindUpAngle, const_cast<const USpinHandoverMotion*>(WindUpSwitchedOff) })
		{
			TestEqual(TEXT("start"), HandoverMotion::SpinAngleDeg(*Motion, 0.f), 0.f, KINDA_SMALL_NUMBER);
			TestEqual(TEXT("half way"), HandoverMotion::SpinAngleDeg(*Motion, 0.45f), 180.f, 1e-3f);
			TestEqual(TEXT("end"), HandoverMotion::SpinAngleDeg(*Motion, 0.9f), 360.f, KINDA_SMALL_NUMBER);
			TestEqual(TEXT("after"), HandoverMotion::SpinAngleDeg(*Motion, 5.f), 360.f, KINDA_SMALL_NUMBER);
		}
		TestEqual(TEXT("no duration"), HandoverMotion::SpinAngleDeg(*MakeMotion(0.f, 0.4f), 0.f), 360.f, KINDA_SMALL_NUMBER);
	});

	It("winds up to -WindUpDeg, then swings forward to 360", [this]()
	{
		const USpinHandoverMotion* Motion = MakeWindUpMotion(60.f, 0.3f);
		TestEqual(TEXT("start"), HandoverMotion::SpinAngleDeg(*Motion, 0.f), 0.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("half the wind-up"), HandoverMotion::SpinAngleDeg(*Motion, 0.15f), -30.f, 1e-3f);
		TestEqual(TEXT("end of the wind-up"), HandoverMotion::SpinAngleDeg(*Motion, 0.3f), -60.f, 1e-3f);
		TestEqual(TEXT("half the forward swing"), HandoverMotion::SpinAngleDeg(*Motion, 0.75f), 150.f, 1e-3f);
		TestEqual(TEXT("end"), HandoverMotion::SpinAngleDeg(*Motion, 1.2f), 360.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("after"), HandoverMotion::SpinAngleDeg(*Motion, 5.f), 360.f, KINDA_SMALL_NUMBER);
	});

	It("finds the real time of a spin angle", [this]()
	{
		const USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
		TestEqual(TEXT("start"), HandoverMotion::SpinTimeAtAngleS(*Motion, 0.f), 0.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("before the start"), HandoverMotion::SpinTimeAtAngleS(*Motion, -10.f), 0.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("half way"), HandoverMotion::SpinTimeAtAngleS(*Motion, 180.f), 0.45f, 1e-4f);
		TestEqual(TEXT("end"), HandoverMotion::SpinTimeAtAngleS(*Motion, 360.f), 0.9f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("after the end"), HandoverMotion::SpinTimeAtAngleS(*Motion, 400.f), 0.9f, KINDA_SMALL_NUMBER);
	});

	It("finds the time on the forward swing after a wind-up", [this]()
	{
		const USpinHandoverMotion* Motion = MakeWindUpMotion(60.f, 0.3f);
		TestEqual(TEXT("wound-up angle: the wind-up's end"), HandoverMotion::SpinTimeAtAngleS(*Motion, -60.f), 0.3f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("below it"), HandoverMotion::SpinTimeAtAngleS(*Motion, -100.f), 0.3f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("-30 on the forward swing, not in the wind-up"), HandoverMotion::SpinTimeAtAngleS(*Motion, -30.f), 0.3f + 0.9f * 30.f / 420.f, 1e-4f);
		TestEqual(TEXT("0 on the forward swing"), HandoverMotion::SpinTimeAtAngleS(*Motion, 0.f), 0.3f + 0.9f * 60.f / 420.f, 1e-4f);
		TestEqual(TEXT("end"), HandoverMotion::SpinTimeAtAngleS(*Motion, 360.f), 1.2f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("after the end"), HandoverMotion::SpinTimeAtAngleS(*Motion, 400.f), 1.2f, KINDA_SMALL_NUMBER);
	});

	It("inverts an eased spin", [this]()
	{
		for (const EEasingFunc::Type EaseFunc : { EEasingFunc::EaseInOut, EEasingFunc::CircularInOut })
		{
			USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
			Motion->SpinEaseFunc = EaseFunc;
			for (const float AngleDeg : { 10.f, 90.f, 180.f, 300.f })
			{
				const float TimeS = HandoverMotion::SpinTimeAtAngleS(*Motion, AngleDeg);
				TestEqual(*FString::Printf(TEXT("ease %d, %.0f deg"), static_cast<int32>(EaseFunc), AngleDeg), HandoverMotion::SpinAngleDeg(*Motion, TimeS), AngleDeg, 0.5f);
			}
		}
	});

	It("inverts an eased forward swing after an eased wind-up", [this]()
	{
		USpinHandoverMotion* Motion = MakeWindUpMotion(60.f, 0.3f);
		Motion->WindUpEaseFunc = EEasingFunc::EaseOut;
		Motion->SpinEaseFunc = EEasingFunc::EaseInOut;
		for (const float AngleDeg : { -45.f, 0.f, 90.f, 300.f })
		{
			const float TimeS = HandoverMotion::SpinTimeAtAngleS(*Motion, AngleDeg);
			TestTrue(*FString::Printf(TEXT("%.0f deg: on the forward swing"), AngleDeg), TimeS >= 0.3f);
			TestEqual(*FString::Printf(TEXT("%.0f deg"), AngleDeg), HandoverMotion::SpinAngleDeg(*Motion, TimeS), AngleDeg, 0.5f);
		}
	});

	It("moves the cargo 0 to 1 over the travel duration", [this]()
	{
		const USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
		TestEqual(TEXT("start"), HandoverMotion::CargoTravelAlpha(*Motion, 0.f), 0.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("half way"), HandoverMotion::CargoTravelAlpha(*Motion, 0.2f), 0.5f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("end"), HandoverMotion::CargoTravelAlpha(*Motion, 0.4f), 1.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("after"), HandoverMotion::CargoTravelAlpha(*Motion, 5.f), 1.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("no duration"), HandoverMotion::CargoTravelAlpha(*MakeMotion(0.9f, 0.f), 0.f), 1.f, KINDA_SMALL_NUMBER);
	});

	It("starts the forward swing at -WindUpDeg with a wind-up and at 0 without", [this]()
	{
		TestEqual(TEXT("no wind-up"), HandoverMotion::SwingStartAngleDeg(*MakeMotion(0.9f, 0.4f)), 0.f);
		TestEqual(TEXT("wind-up"), HandoverMotion::SwingStartAngleDeg(*MakeWindUpMotion(60.f, 0.3f)), -60.f);
		TestEqual(TEXT("a wind-up with no time is none"), HandoverMotion::SwingStartAngleDeg(*MakeWindUpMotion(60.f, 0.f)), 0.f);
		const USpinHandoverMotion* Motion = MakeWindUpMotion(60.f, 0.3f);
		TestEqual(TEXT("the angle the swing starts from"), HandoverMotion::SpinAngleDeg(*Motion, 0.3f), HandoverMotion::SwingStartAngleDeg(*Motion), 1e-3f);
	});

	Describe("the far side from the spin axis", [this]()
	{
		const FVector PortTip(-47.0, -208.0, -30.0);
		const FVector Nose(143.0, 0.0, 0.0);

		It("is the wing tip in a roll, the nose in a pitch, and whichever is farther from a slanted axis", [this, PortTip, Nose]()
		{
			const FVector Points[] = { PortTip, Nose };
			TestTrue(TEXT("roll: the wing tip, without its part along the axis"),
				HandoverMotion::FarSideFromSpinAxis(-FVector::ForwardVector, Points).Equals(FVector(0.0, -208.0, -30.0), 1e-6));
			TestTrue(TEXT("pitch: the nose"), HandoverMotion::FarSideFromSpinAxis(FVector::RightVector, Points).Equals(Nose, 1e-6));

			const FVector Slanted = FVector(1.0, 1.0, 0.0).GetSafeNormal();
			const FVector FarSide = HandoverMotion::FarSideFromSpinAxis(Slanted, Points);
			TestEqual(TEXT("slanted: normal to the axis"), FVector::DotProduct(FarSide, Slanted), 0.0, 1e-6);
			// The tip is 117.7 cm from this axis and the nose 101.1 cm.
			TestEqual(TEXT("slanted: the tip's radius"), FarSide.Size(), 117.7, 0.1);
			TestTrue(TEXT("slanted: on the tip's side"), FVector::DotProduct(FarSide, PortTip) > 0.0);
		});

		It("is the first of equals, and zero when every point lies on the axis", [this, PortTip]()
		{
			const FVector Mirrored[] = { PortTip, FVector(PortTip.X, -PortTip.Y, PortTip.Z) };
			TestTrue(TEXT("port before starboard"), HandoverMotion::FarSideFromSpinAxis(FVector::ForwardVector, Mirrored).Y < 0.0);
			const FVector OnAxis[] = { FVector(0.0, 300.0, 0.0), FVector::ZeroVector };
			TestTrue(TEXT("on the axis"), HandoverMotion::FarSideFromSpinAxis(FVector::RightVector, OnAxis).IsZero());
			TestTrue(TEXT("no points"), HandoverMotion::FarSideFromSpinAxis(FVector::RightVector, TConstArrayView<FVector>()).IsZero());
		});
	});

	Describe("the ring's rotation", [this]()
	{
		const FVector Normal = FVector::UpVector;
		const FVector Reference = FVector::ForwardVector;

		It("keeps the plane as it is when it faces the viewer more than MinFacing, from either side", [this, Normal, Reference]()
		{
			const FVector Views[] = {
				Normal,
				-Normal,
				FVector(FMath::Sin(FMath::DegreesToRadians(30.0)), 0.0, FMath::Cos(FMath::DegreesToRadians(30.0))),
				FVector(0.0, -FMath::Sin(FMath::DegreesToRadians(40.0)), -FMath::Cos(FMath::DegreesToRadians(40.0))),
			};
			for (const FVector& View : Views)
			{
				const FQuat Rotation = HandoverMotion::RingRotation(Normal, Reference, View, 0.35f);
				TestTrue(*FString::Printf(TEXT("normal kept for view %s"), *View.ToCompactString()), Rotation.GetUpVector().Equals(Normal, 1e-4));
				TestTrue(*FString::Printf(TEXT("reference kept for view %s"), *View.ToCompactString()), Rotation.GetForwardVector().Equals(Reference, 1e-4));
			}
		});

		It("turns an edge-on plane toward the viewer until |normal . view| is MinFacing, taking the reference along", [this, Normal, Reference]()
		{
			const float MinFacing = 0.35f;
			const FVector View = FVector::ForwardVector;
			const FQuat Rotation = HandoverMotion::RingRotation(Normal, Reference, View, MinFacing);
			TestEqual(TEXT("facing"), FVector::DotProduct(Rotation.GetUpVector(), View), static_cast<double>(MinFacing), 1e-4);
			TestTrue(TEXT("turned toward the viewer"), Rotation.GetUpVector().X > 0.0);
			TestEqual(TEXT("reference stays in the plane"), FVector::DotProduct(Rotation.GetForwardVector(), Rotation.GetUpVector()), 0.0, 1e-4);
			// About normal x view = +Y by asin(MinFacing), the reference (+X) turns to (cos, 0, -sin).
			const double Sin = MinFacing;
			TestTrue(TEXT("reference turned the same way"), Rotation.GetForwardVector().Equals(FVector(FMath::Sqrt(1.0 - Sin * Sin), 0.0, -Sin), 1e-4));
		});

		It("turns the plane the shorter way when the viewer is on its other side", [this, Normal, Reference]()
		{
			const float MinFacing = 0.35f;
			const FVector View = FVector(1.0, 0.0, -0.1).GetSafeNormal();
			const FQuat Rotation = HandoverMotion::RingRotation(Normal, Reference, View, MinFacing);
			TestEqual(TEXT("facing"), FVector::DotProduct(Rotation.GetUpVector(), View), -static_cast<double>(MinFacing), 1e-4);
			TestTrue(TEXT("away from the viewer's side, the normal turns toward -view"), Rotation.GetUpVector().X < 0.0);
		});

		It("does not turn at MinFacing 0, and turns a tilted plane fully face-on at MinFacing 1", [this, Normal, Reference]()
		{
			const FVector EdgeOn = FVector::ForwardVector;
			TestTrue(TEXT("0: kept"), HandoverMotion::RingRotation(Normal, Reference, EdgeOn, 0.f).GetUpVector().Equals(Normal, 1e-4));
			const FVector Tilted = FVector(1.0, 0.0, 1.0).GetSafeNormal();
			TestTrue(TEXT("1: face-on"), HandoverMotion::RingRotation(Normal, Reference, Tilted, 1.f).GetUpVector().Equals(Tilted, 1e-4));
		});
	});

	Describe("the hull rim after an accent", [this]()
	{
		It("is the full strength on the accent, half of it half way and gone once the fade is over", [this]()
		{
			TestEqual(TEXT("on the accent"), HandoverMotion::HullRimAfterAccent(0.4f, 0.2f, 0.f), 0.4f);
			TestEqual(TEXT("half way"), HandoverMotion::HullRimAfterAccent(0.4f, 0.2f, 0.1f), 0.2f, 1e-5f);
			TestEqual(TEXT("at the fade's end"), HandoverMotion::HullRimAfterAccent(0.4f, 0.2f, 0.2f), 0.f);
			TestEqual(TEXT("after the fade"), HandoverMotion::HullRimAfterAccent(0.4f, 0.2f, 1.f), 0.f);
		});

		It("is dark before the accent and, without a fade, after it", [this]()
		{
			TestEqual(TEXT("before"), HandoverMotion::HullRimAfterAccent(0.4f, 0.2f, -0.01f), 0.f);
			TestEqual(TEXT("no fade"), HandoverMotion::HullRimAfterAccent(0.4f, 0.f, 0.001f), 0.f);
		});
	});

#if WITH_EDITOR
	It("is invalid data while a duration is 0", [this]()
	{
		FDataValidationContext NewMotionContext;
		const USpinHandoverMotion* Neutral = NewObject<USpinHandoverMotion>(GetTransientPackage());
		TestTrue(TEXT("a new motion"), Neutral->IsDataValid(NewMotionContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("one error per duration"), static_cast<int32>(NewMotionContext.GetNumErrors()), 2);

		FDataValidationContext NoSpinContext;
		TestTrue(TEXT("no spin duration"), MakeMotion(0.f, 0.4f)->IsDataValid(NoSpinContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("the spin error"), static_cast<int32>(NoSpinContext.GetNumErrors()), 1);

		FDataValidationContext NoTravelContext;
		TestTrue(TEXT("no travel duration"), MakeMotion(0.9f, 0.f)->IsDataValid(NoTravelContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("the travel error"), static_cast<int32>(NoTravelContext.GetNumErrors()), 1);
	});

	It("is invalid data with the wind-up switched on but no angle or no time", [this]()
	{
		FDataValidationContext NoTimeContext;
		TestTrue(TEXT("no time"), MakeWindUpMotion(60.f, 0.f)->IsDataValid(NoTimeContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("the wind-up error"), static_cast<int32>(NoTimeContext.GetNumErrors()), 1);

		FDataValidationContext NoAngleContext;
		TestTrue(TEXT("no angle"), MakeWindUpMotion(0.f, 0.3f)->IsDataValid(NoAngleContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("the wind-up error"), static_cast<int32>(NoAngleContext.GetNumErrors()), 1);
	});

	It("is invalid data with a hull rim strength but no fade time", [this]()
	{
		USpinHandoverMotion* Motion = MakeMotion(0.9f, 0.4f);
		Motion->HullRimOnCargoArrived = 0.4f;
		FDataValidationContext NoFadeContext;
		TestTrue(TEXT("no fade time"), Motion->IsDataValid(NoFadeContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("the hull rim error"), static_cast<int32>(NoFadeContext.GetNumErrors()), 1);

		Motion->HullRimFadeS = 0.133f;
		FDataValidationContext FadeContext;
		TestTrue(TEXT("with a fade time"), Motion->IsDataValid(FadeContext) == EDataValidationResult::Valid);
	});

	It("is valid data with the wind-up switched off, whatever its values", [this]()
	{
		USpinHandoverMotion* Motion = MakeWindUpMotion(60.f, 0.f);
		Motion->bWindUp = false;
		FDataValidationContext Context;
		TestTrue(TEXT("valid"), Motion->IsDataValid(Context) == EDataValidationResult::Valid);
	});

	It("is valid data with both durations, with or without a wind-up", [this]()
	{
		FDataValidationContext Context;
		TestTrue(TEXT("valid"), MakeMotion(0.9f, 0.4f)->IsDataValid(Context) == EDataValidationResult::Valid);
		TestTrue(TEXT("valid with a wind-up"), MakeWindUpMotion(60.f, 0.3f)->IsDataValid(Context) == EDataValidationResult::Valid);
		TestEqual(TEXT("no error"), static_cast<int32>(Context.GetNumErrors()), 0);
	});
#endif
}

#endif
