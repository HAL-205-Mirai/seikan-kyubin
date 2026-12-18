#include "Misc/AutomationTest.h"

#include "Ship/GateBubble/SKKBGateBubble.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBGateBubbleSpecDetail
{
	/** The prototype's frame of the gate crossing in the ship-bubble preset; every row below is a frame of the prototype's run. */
	constexpr int32 CrossingFrame = 240;
	/** The end of the slow motion (events.recovered) of the prototype's run. */
	constexpr int32 PopStartFrame = 300;
	/** The look's SlowGrow in the ship-bubble preset: the radius share at the pop. */
	constexpr double GrowScale = 1.4;
	/** The look's BreathPct: the outline breathes by this share of the radius. */
	constexpr double BreathAmplitude = 0.018;
	constexpr double Tolerance = 1e-3;

	double AgeOf(const int32 PrototypeFrame)
	{
		return (PrototypeFrame - CrossingFrame) / SKKBGateBubble::PrototypeFramesPerSecond;
	}

	SKKBGateBubble::FState StateAtFrame(const int32 PrototypeFrame)
	{
		return SKKBGateBubble::StateAt(AgeOf(PrototypeFrame), AgeOf(PopStartFrame), GrowScale);
	}

	/** One row of the prototype's bubble state, taken by running model.ts bubble() with the ship-bubble preset. */
	struct FRow
	{
		int32 Frame;
		double Form;
		double Erosion;
		double RadiusShare;
		double BuildGain;
		double FilmGain;
		double Shell;
		double RingRadius;
		double RingLevel;
		double DriftRad;
		double Hue;
	};

	// Frame, Form, Erosion, RadiusShare, BuildGain, FilmGain, Shell, RingRadius, RingLevel, DriftRad, Hue
	const FRow Rows[] = {
		{ 246, 0.0, 1.0, 0.72, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
		{ 252, 0.333333, 0.740741, 0.82163, 1.0, 0.740741, 0.740741, 0.0, 0.0, 0.008727, 0.0 },
		{ 258, 0.666667, 0.259259, 0.923259, 1.0, 1.0, 1.0, 0.0, 0.0, 0.017453, 0.0 },
		{ 264, 1.0, 0.0, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.02618, 0.0 },
		{ 276, 1.0, 0.0, 1.07503, 1.0, 1.0, 1.0, 0.0, 0.0, 0.043633, 0.209877 },
		{ 288, 1.0, 0.0, 1.294423, 1.0, 1.0, 1.0, 0.0, 0.0, 0.061087, 0.790123 },
		{ 295, 1.0, 0.0, 1.386792, 1.0, 1.0, 1.0, 0.967901, 0.197531, 0.071268, 0.97848 },
		{ 300, 1.0, 0.0, 1.4, 1.3, 1.3, 1.0, 1.0, 1.0, 0.07854, 1.0 },
		{ 301, 1.0, 0.0, 1.4, 0.75, 0.75, 0.75, 1.117963, 0.781817, 0.079994, 1.0 },
		{ 302, 1.0, 0.0, 1.4, 0.0, 0.0, 0.0, 1.197037, 0.578465, 0.081449, 1.0 },
		{ 303, 1.0, 0.0, 1.4, 0.0, 0.0, 0.0, 1.245, 0.392292, 0.082903, 1.0 },
	};

	bool AllFinite(const SKKBGateBubble::FState& State)
	{
		return FMath::IsFinite(State.Form) && FMath::IsFinite(State.Erosion) && FMath::IsFinite(State.RadiusShare)
			&& FMath::IsFinite(State.BuildGain) && FMath::IsFinite(State.FilmGain) && FMath::IsFinite(State.Shell)
			&& FMath::IsFinite(State.RingRadius) && FMath::IsFinite(State.RingLevel) && FMath::IsFinite(State.DriftRad)
			&& FMath::IsFinite(State.Hue);
	}
}

BEGIN_DEFINE_SPEC(FSKKBGateBubbleSpec, "SKKB.Ship.GateBubble",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBGateBubbleSpec)

void FSKKBGateBubbleSpec::Define()
{
	using namespace SKKBGateBubbleSpecDetail;

	Describe("The times", [this]()
	{
		It("starts the form after the 6 frame flash, ends it 18 frames later, and pops 6 frames long", [this]()
		{
			const SKKBGateBubble::FTimes Times = SKKBGateBubble::TimesFor(AgeOf(PopStartFrame));
			TestEqual(TEXT("form start"), Times.FormStartS, 6.0 / 60.0, 1e-9);
			TestEqual(TEXT("formed"), Times.FormedS, 24.0 / 60.0, 1e-9);
			TestEqual(TEXT("pop start"), Times.PopStartS, 1.0, 1e-9);
			TestEqual(TEXT("end"), Times.EndS, 1.0 + 6.0 / 60.0, 1e-9);
		});

		It("is formed at the pop start when the slow motion ends before the form would", [this]()
		{
			const SKKBGateBubble::FTimes Times = SKKBGateBubble::TimesFor(0.2);
			TestEqual(TEXT("formed"), Times.FormedS, 0.2, 1e-9);
			TestEqual(TEXT("end"), Times.EndS, 0.2 + 6.0 / 60.0, 1e-9);
		});
	});

	Describe("The state against the prototype", [this]()
	{
		It("matches every frame of the table", [this]()
		{
			for (const FRow& Row : Rows)
			{
				const FString Name = FString::Printf(TEXT("f%d"), Row.Frame);
				const SKKBGateBubble::FState State = StateAtFrame(Row.Frame);
				TestTrue(*(Name + TEXT(": active")), State.bActive);
				TestEqual(*(Name + TEXT(": Form")), State.Form, Row.Form, Tolerance);
				TestEqual(*(Name + TEXT(": Erosion")), State.Erosion, Row.Erosion, Tolerance);
				TestEqual(*(Name + TEXT(": RadiusShare")), State.RadiusShare, Row.RadiusShare, Tolerance);
				TestEqual(*(Name + TEXT(": BuildGain")), State.BuildGain, Row.BuildGain, Tolerance);
				TestEqual(*(Name + TEXT(": FilmGain")), State.FilmGain, Row.FilmGain, Tolerance);
				TestEqual(*(Name + TEXT(": Shell")), State.Shell, Row.Shell, Tolerance);
				TestEqual(*(Name + TEXT(": RingRadius")), State.RingRadius, Row.RingRadius, Tolerance);
				TestEqual(*(Name + TEXT(": RingLevel")), State.RingLevel, Row.RingLevel, Tolerance);
				TestEqual(*(Name + TEXT(": DriftRad")), State.DriftRad, Row.DriftRad, Tolerance);
				TestEqual(*(Name + TEXT(": Hue")), State.Hue, Row.Hue, Tolerance);
			}
		});

		It("flares for one prototype frame from the pop start", [this]()
		{
			const double PopStartS = AgeOf(PopStartFrame);
			const double HalfFrameS = 0.5 / SKKBGateBubble::PrototypeFramesPerSecond;
			// With the form complete the shell is the level, so the ratio of the gain to it is the flare.
			const auto FlareAt = [&](const double AgeS)
			{
				const SKKBGateBubble::FState State = SKKBGateBubble::StateAt(AgeS, PopStartS, GrowScale);
				return State.BuildGain / State.Shell;
			};
			TestEqual(TEXT("just before the pop"), FlareAt(PopStartS - HalfFrameS), 1.0, Tolerance);
			TestEqual(TEXT("the flare frame"), FlareAt(PopStartS + HalfFrameS), 1.3, Tolerance);
			TestEqual(TEXT("the next frame"), FlareAt(PopStartS + 3.0 * HalfFrameS), 1.0, Tolerance);
		});
	});

	Describe("The life", [this]()
	{
		It("is inactive before the form start and from the end on", [this]()
		{
			for (const int32 Frame : { 150, CrossingFrame, 245, 306, 309, 400 })
			{
				const SKKBGateBubble::FState State = StateAtFrame(Frame);
				TestFalse(*FString::Printf(TEXT("f%d: inactive"), Frame), State.bActive);
				TestEqual(*FString::Printf(TEXT("f%d: nothing drawn"), Frame), State.RadiusShare + State.BuildGain + State.FilmGain + State.RingLevel, 0.0, 1e-9);
			}
			TestTrue(TEXT("f246 is the first active frame"), StateAtFrame(246).bActive);
			TestTrue(TEXT("f305 is the last active frame"), StateAtFrame(305).bActive);
		});

		It("never shrinks from the form start to the pop start by more than the breath", [this]()
		{
			const SKKBGateBubble::FTimes Times = SKKBGateBubble::TimesFor(AgeOf(PopStartFrame));
			constexpr double StepS = 0.05 / SKKBGateBubble::PrototypeFramesPerSecond;
			double Highest = 0.0;
			double LargestDrop = 0.0;
			for (double AgeS = Times.FormStartS; AgeS <= Times.PopStartS; AgeS += StepS)
			{
				const double Share = SKKBGateBubble::StateAt(AgeS, Times.PopStartS, GrowScale).RadiusShare;
				Highest = FMath::Max(Highest, Share);
				LargestDrop = FMath::Max(LargestDrop, Highest - Share);
			}
			TestTrue(*FString::Printf(TEXT("largest drop %.5f"), LargestDrop), LargestDrop <= BreathAmplitude);
		});

		It("gives finite values at every age for a pop start of 0 s and of 0.2 s", [this]()
		{
			constexpr double StepS = 1.0 / 600.0;
			for (const double PopStartS : { 0.0, 0.2 })
			{
				bool bActiveSeen = false;
				for (double AgeS = -0.1; AgeS <= 1.0; AgeS += StepS)
				{
					const SKKBGateBubble::FState State = SKKBGateBubble::StateAt(AgeS, PopStartS, GrowScale);
					bActiveSeen |= State.bActive;
					if (!AllFinite(State))
					{
						AddError(FString::Printf(TEXT("pop start %.1f s, age %.4f s: a value is not finite"), PopStartS, AgeS));
						break;
					}
				}
				TestEqual(*FString::Printf(TEXT("pop start %.1f s: ever active"), PopStartS), bActiveSeen, PopStartS > 0.1);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
