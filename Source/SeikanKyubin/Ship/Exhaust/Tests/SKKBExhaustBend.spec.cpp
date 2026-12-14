#include "Misc/AutomationTest.h"

#include <limits>

#include "Ship/Exhaust/SKKBExhaustBend.h"
#include "Ship/SKKBShipTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBExhaustBendSpec, "SKKB.Ship.Exhaust.Bend",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USKKBShipTuning* Tuning = nullptr;

	void TestBend(const TCHAR* Label, const FVector2f& Actual, const FVector2f& Expected)
	{
		TestEqual(FString::Printf(TEXT("%s yaw"), Label), Actual.X, Expected.X, 1e-4f);
		TestEqual(FString::Printf(TEXT("%s pitch"), Label), Actual.Y, Expected.Y, 1e-4f);
	}

END_DEFINE_SPEC(FSKKBExhaustBendSpec)

void FSKKBExhaustBendSpec::Define()
{
	BeforeEach([this]()
	{
		Tuning = NewObject<USKKBShipTuning>(GetTransientPackage());
		Tuning->ExhaustTurnBendMaxDeg = 10.f;
		Tuning->ExhaustTurnBendFullRateDegS = 90.f;
		Tuning->ExhaustTurnBendLagS = 0.15f;
	});

	It("follows a drift turn with a lag", [this]()
	{
		FSKKBExhaustBend Bend;
		const FVector2f Expected(6.321206f, 0.f);
		TestBend(TEXT("one step"), Bend.Advance(FVector2f(90.f, 0.f), 0.15f, *Tuning), Expected);

		FSKKBExhaustBend SmallSteps;
		for (int32 Index = 0; Index < 15; ++Index)
		{
			SmallSteps.Advance(FVector2f(90.f, 0.f), 0.01f, *Tuning);
		}
		TestBend(TEXT("15 steps"), SmallSteps.GetBendDeg(), Expected);
	});

	It("scales the turn rate", [this]()
	{
		FSKKBExhaustBend Bend;
		TestBend(TEXT("45 deg/s"), Bend.Advance(FVector2f(45.f, 0.f), 10.f, *Tuning), FVector2f(5.f, 0.f));
		TestBend(TEXT("60 deg/s"), Bend.Advance(FVector2f(60.f, 0.f), 10.f, *Tuning), FVector2f(6.666667f, 0.f));
		TestBend(TEXT("180 deg/s"), Bend.Advance(FVector2f(180.f, 0.f), 10.f, *Tuning), FVector2f(10.f, 0.f));
	});

	It("clamps a diagonal turn", [this]()
	{
		FSKKBExhaustBend Bend;
		TestBend(TEXT("yaw and pitch together"), Bend.Advance(FVector2f(90.f, 90.f), 10.f, *Tuning),
			FVector2f(7.071068f, 7.071068f));
	});

	It("settles at once on a long step", [this]()
	{
		FSKKBExhaustBend Bend;
		TestBend(TEXT("half-second hitch"), Bend.Advance(FVector2f(90.f, 0.f), 0.5f, *Tuning),
			FVector2f(9.643260f, 0.f));
	});

	It("lets go with the same lag", [this]()
	{
		FSKKBExhaustBend Bend;
		Bend.Advance(FVector2f(90.f, 0.f), 10.f, *Tuning);
		for (int32 Index = 0; Index < 18; ++Index)
		{
			Bend.Advance(FVector2f::ZeroVector, 1.f / 60.f, *Tuning);
		}
		TestBend(TEXT("after 0.3 s without a turn"), Bend.GetBendDeg(), FVector2f(1.353353f, 0.f));
	});

	It("follows at once with no lag", [this]()
	{
		Tuning->ExhaustTurnBendLagS = 0.f;
		FSKKBExhaustBend Bend;
		TestBend(TEXT("one short step"), Bend.Advance(FVector2f(45.f, 0.f), 0.01f, *Tuning), FVector2f(5.f, 0.f));
	});

	It("does nothing on a zero or broken step", [this]()
	{
		FSKKBExhaustBend Bend;
		Bend.Advance(FVector2f(90.f, 0.f), 10.f, *Tuning);
		const FVector2f Expected(10.f, 0.f);
		const float NaN = std::numeric_limits<float>::quiet_NaN();
		TestBend(TEXT("zero dt"), Bend.Advance(FVector2f::ZeroVector, 0.f, *Tuning), Expected);
		TestBend(TEXT("negative dt"), Bend.Advance(FVector2f::ZeroVector, -1.f, *Tuning), Expected);
		TestBend(TEXT("non-finite dt"), Bend.Advance(FVector2f::ZeroVector, NaN, *Tuning), Expected);
		TestBend(TEXT("non-finite rate"), Bend.Advance(FVector2f(NaN, 0.f), 0.1f, *Tuning), Expected);
	});

	It("turns off at zero", [this]()
	{
		FSKKBExhaustBend Bend;
		Tuning->ExhaustTurnBendMaxDeg = 0.f;
		TestBend(TEXT("zero max bend"), Bend.Advance(FVector2f(90.f, 0.f), 10.f, *Tuning), FVector2f::ZeroVector);
		Tuning->ExhaustTurnBendMaxDeg = 10.f;
		Tuning->ExhaustTurnBendFullRateDegS = 0.f;
		TestBend(TEXT("zero full rate"), Bend.Advance(FVector2f(90.f, 0.f), 10.f, *Tuning), FVector2f::ZeroVector);
	});

	It("caps the largest bend", [this]()
	{
		Tuning->ExhaustTurnBendMaxDeg = 60.f;
		FSKKBExhaustBend Bend;
		TestBend(TEXT("45 deg cap"), Bend.Advance(FVector2f(90.f, 0.f), 10.f, *Tuning), FVector2f(45.f, 0.f));
	});

	It("resets straight", [this]()
	{
		FSKKBExhaustBend Bend;
		Bend.Advance(FVector2f(90.f, 90.f), 0.15f, *Tuning);
		Bend.Reset();
		TestBend(TEXT("after reset"), Bend.GetBendDeg(), FVector2f::ZeroVector);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
