#include "Misc/AutomationTest.h"

#include "CoreMinimal.h"
#include "Ship/Exhaust/SKKBExhaustColour.h"
#include "Ship/Exhaust/Tests/Golden/SKKBExhaustGoldenColour.h"
#include "Ship/Exhaust/Tests/SKKBExhaustTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** The 13 colours Evaluate returns, in the golden header's order: Core..RootRim, then the five sparkles. */
	constexpr int32 SKKBExhaustColourOutputCount = 13;
	const TCHAR* const SKKBExhaustColourOutputNames[SKKBExhaustColourOutputCount] = {
		TEXT("Core"), TEXT("Teeth"), TEXT("Deep"), TEXT("NozzleTint"), TEXT("Thruster"), TEXT("Light"),
		TEXT("RootCore"), TEXT("RootRim"), TEXT("Sparkle[0]"), TEXT("Sparkle[1]"), TEXT("Sparkle[2]"),
		TEXT("Sparkle[3]"), TEXT("Sparkle[4]"),
	};

	/** The three flame families' colours, as the tuning holds them. */
	struct FSKKBExhaustColourFamily
	{
		FLinearColor Core;
		FLinearColor Teeth;
		FLinearColor Deep;
	};

	FSKKBExhaustColourFamily LowFamilyOf(const USKKBShipTuning& Tuning)
	{
		return { Tuning.ExhaustLowCoreColour, Tuning.ExhaustLowTeethColour, Tuning.ExhaustLowDeepColour };
	}

	FSKKBExhaustColourFamily FullFamilyOf(const USKKBShipTuning& Tuning)
	{
		return { Tuning.ExhaustFullCoreColour, Tuning.ExhaustFullTeethColour, Tuning.ExhaustFullDeepColour };
	}

	FSKKBExhaustColourFamily BurnerFamilyOf(const USKKBShipTuning& Tuning)
	{
		return { Tuning.ExhaustBurnerCoreColour, Tuning.ExhaustBurnerTeethColour, Tuning.ExhaustBurnerDeepColour };
	}

	FSKKBExhaustColourFamily MixFamilies(const FSKKBExhaustColourFamily& From, const FSKKBExhaustColourFamily& To,
		const float Alpha)
	{
		return { FMath::Lerp(From.Core, To.Core, Alpha), FMath::Lerp(From.Teeth, To.Teeth, Alpha),
			FMath::Lerp(From.Deep, To.Deep, Alpha) };
	}

	FSKKBExhaustColourFamily WhiteFamily()
	{
		return { FLinearColor::White, FLinearColor::White, FLinearColor::White };
	}

	/** The 13 colours Evaluate returns, in the golden header's order, as a plain array. */
	void CopyColours(const FSKKBExhaustColours& Colours, FLinearColor (&Out)[SKKBExhaustColourOutputCount])
	{
		Out[0] = Colours.Core;
		Out[1] = Colours.Teeth;
		Out[2] = Colours.Deep;
		Out[3] = Colours.NozzleTint;
		Out[4] = Colours.Thruster;
		Out[5] = Colours.Light;
		Out[6] = Colours.RootCore;
		Out[7] = Colours.RootRim;
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Out[8 + Index] = Colours.Sparkle[Index];
		}
	}

	bool RgbNear(const FLinearColor& A, const FLinearColor& B, const float Tolerance)
	{
		return FMath::Abs(A.R - B.R) <= Tolerance && FMath::Abs(A.G - B.G) <= Tolerance
			&& FMath::Abs(A.B - B.B) <= Tolerance;
	}
}

BEGIN_DEFINE_SPEC(FSKKBExhaustColourSpec, "SKKB.Ship.Exhaust.Colour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** Fails with the row, its drive levels and the colour's name unless every channel is within Tolerance of Expected. */
	void CheckColour(int32 RowIndex, const SKKBExhaustGolden::FColourRow& Row, const TCHAR* Name,
		const FLinearColor& Actual, const double (&Expected)[3], double Tolerance)
	{
		const FString Where = FString::Printf(
			TEXT("ColourRows[%d] (Throttle %.4f, Burner %.4f, WarpMix %.4f, WarpPhase %.4f) %s"),
			RowIndex, Row.Throttle, Row.Burner, Row.WarpMix, Row.WarpPhase, Name);
		TestTrue(*FString::Printf(
			TEXT("%s: (%.9f, %.9f, %.9f) matches the prototype's (%.9f, %.9f, %.9f) within %g"),
			*Where, Actual.R, Actual.G, Actual.B, Expected[0], Expected[1], Expected[2], Tolerance),
			FMath::Abs(Actual.R - Expected[0]) <= Tolerance
				&& FMath::Abs(Actual.G - Expected[1]) <= Tolerance
				&& FMath::Abs(Actual.B - Expected[2]) <= Tolerance);
	}

	/** Fails unless Core, Teeth and Deep are the expected family's colours within 1e-5. */
	void CheckFamily(const FString& Label, const FSKKBExhaustColours& Actual, const FSKKBExhaustColourFamily& Expected)
	{
		const auto Check = [this, &Label](const TCHAR* Name, const FLinearColor& ActualColour, const FLinearColor& ExpectedColour)
		{
			TestTrue(*FString::Printf(TEXT("%s: %s (%.6f, %.6f, %.6f) is the expected (%.6f, %.6f, %.6f)"), *Label, Name,
				ActualColour.R, ActualColour.G, ActualColour.B, ExpectedColour.R, ExpectedColour.G, ExpectedColour.B),
				RgbNear(ActualColour, ExpectedColour, 1e-5f));
		};
		Check(TEXT("Core"), Actual.Core, Expected.Core);
		Check(TEXT("Teeth"), Actual.Teeth, Expected.Teeth);
		Check(TEXT("Deep"), Actual.Deep, Expected.Deep);
	}

	/**
	 * Fails unless the colours of Warped are the colours of Unwarped for Core, Teeth and Deep, and the nozzle tint, the
	 * root glow and the sparkles follow the expected gates: a gate that is open moves its colours, a closed one does not.
	 */
	void CheckWarpGates(const FString& Label, const FSKKBExhaustColours& Unwarped, const FSKKBExhaustColours& Warped,
		const bool bNozzleGateOpen, const bool bSparkleGateOpen)
	{
		const auto CheckMoved = [this, &Label](const TCHAR* Name, const FLinearColor& A, const FLinearColor& B, const bool bExpectMoved)
		{
			TestTrue(*FString::Printf(TEXT("%s: %s %s"), *Label, Name, bExpectMoved ? TEXT("moves") : TEXT("stays")),
				!RgbNear(A, B, 1e-6f) == bExpectMoved);
		};
		CheckMoved(TEXT("Core"), Unwarped.Core, Warped.Core, false);
		CheckMoved(TEXT("Teeth"), Unwarped.Teeth, Warped.Teeth, false);
		CheckMoved(TEXT("Deep"), Unwarped.Deep, Warped.Deep, false);
		CheckMoved(TEXT("NozzleTint"), Unwarped.NozzleTint, Warped.NozzleTint, bNozzleGateOpen);
		CheckMoved(TEXT("RootCore"), Unwarped.RootCore, Warped.RootCore, bNozzleGateOpen);
		CheckMoved(TEXT("RootRim"), Unwarped.RootRim, Warped.RootRim, bNozzleGateOpen);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			CheckMoved(*FString::Printf(TEXT("Sparkle[%d]"), Index), Unwarped.Sparkle[Index], Warped.Sparkle[Index],
				bSparkleGateOpen);
		}
	}

END_DEFINE_SPEC(FSKKBExhaustColourSpec)

void FSKKBExhaustColourSpec::Define()
{
	It("matches the prototype's colour state where the look is unchanged", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}

		// The rows left are the states whose family did not change: low throttle, full throttle with no burner, and the
		// full burner. The golden Burner column is the afterburner here, so Burner 1 means AfterburnerMix 1.
		const int32 RowCount = static_cast<int32>(UE_ARRAY_COUNT(SKKBExhaustGolden::ColourRows));
		for (int32 Index = 0; Index < RowCount; ++Index)
		{
			const SKKBExhaustGolden::FColourRow& Row = SKKBExhaustGolden::ColourRows[Index];
			const FSKKBExhaustColours Colours = SKKBExhaustColour::Evaluate(static_cast<float>(Row.Throttle),
				static_cast<float>(Row.Burner), static_cast<float>(Row.Burner), static_cast<float>(Row.WarpMix),
				static_cast<float>(Row.WarpPhase), *Tuning);

			CheckColour(Index, Row, TEXT("Core"), Colours.Core, Row.Core, 1e-4);
			CheckColour(Index, Row, TEXT("Teeth"), Colours.Teeth, Row.Teeth, 1e-4);
			CheckColour(Index, Row, TEXT("Deep"), Colours.Deep, Row.Deep, 1e-4);
			CheckColour(Index, Row, TEXT("NozzleTint"), Colours.NozzleTint, Row.NozzleTint, 1e-4);
			CheckColour(Index, Row, TEXT("Thruster"), Colours.Thruster, Row.Thruster, 1e-4);
			CheckColour(Index, Row, TEXT("Light"), Colours.Light, Row.Light, 1e-4);
			CheckColour(Index, Row, TEXT("RootCore"), Colours.RootCore, Row.RootCore, 1e-4);
			CheckColour(Index, Row, TEXT("RootRim"), Colours.RootRim, Row.RootRim, 1e-4);
			for (int32 Sparkle = 0; Sparkle < 5; ++Sparkle)
			{
				const FString Name = FString::Printf(TEXT("Sparkle[%d]"), Sparkle);
				CheckColour(Index, Row, *Name, Colours.Sparkle[Sparkle], Row.Sparkle[Sparkle], 1e-4);
			}
		}
	});

	It("goes from the low to the full family by the throttle", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}
		const FSKKBExhaustColourFamily Low = LowFamilyOf(*Tuning);
		const FSKKBExhaustColourFamily Full = FullFamilyOf(*Tuning);

		CheckFamily(TEXT("throttle at the low end"),
			SKKBExhaustColour::Evaluate(Tuning->ExhaustLowEndThrottle, 0.f, 0.f, 0.f, 0.f, *Tuning), Low);
		CheckFamily(TEXT("throttle at the full end"),
			SKKBExhaustColour::Evaluate(Tuning->ExhaustFullThrottle, 0.f, 0.f, 0.f, 0.f, *Tuning), Full);
		CheckFamily(TEXT("throttle above the full end"),
			SKKBExhaustColour::Evaluate(Tuning->ExhaustFullThrottle + 0.2f, 0.f, 0.f, 0.f, 0.f, *Tuning), Full);
		CheckFamily(TEXT("throttle 0"), SKKBExhaustColour::Evaluate(0.f, 0.f, 0.f, 0.f, 0.f, *Tuning), Low);

		const float MidThrottle = 0.5f * (Tuning->ExhaustLowEndThrottle + Tuning->ExhaustFullThrottle);
		CheckFamily(TEXT("throttle in the middle"),
			SKKBExhaustColour::Evaluate(MidThrottle, 0.f, 0.f, 0.f, 0.f, *Tuning), MixFamilies(Low, Full, 0.5f));
	});

	It("goes through white to the burner family by the afterburner mix", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}
		const FSKKBExhaustColourFamily Low = LowFamilyOf(*Tuning);
		const FSKKBExhaustColourFamily Full = FullFamilyOf(*Tuning);
		const FSKKBExhaustColourFamily Burner = BurnerFamilyOf(*Tuning);

		CheckFamily(TEXT("mix 0.5 at full throttle is white"),
			SKKBExhaustColour::Evaluate(1.f, 1.f, 0.5f, 0.f, 0.f, *Tuning), WhiteFamily());
		CheckFamily(TEXT("mix 1 at full throttle is the burner family"),
			SKKBExhaustColour::Evaluate(1.f, 1.f, 1.f, 0.f, 0.f, *Tuning), Burner);
		CheckFamily(TEXT("mix 1 at throttle 0 is the burner family"),
			SKKBExhaustColour::Evaluate(0.f, 1.f, 1.f, 0.f, 0.f, *Tuning), Burner);
		CheckFamily(TEXT("mix 0.25 at full throttle is half way from full to white"),
			SKKBExhaustColour::Evaluate(1.f, 1.f, 0.25f, 0.f, 0.f, *Tuning), MixFamilies(Full, WhiteFamily(), 0.5f));
		CheckFamily(TEXT("mix 0.75 at full throttle is half way from white to burner"),
			SKKBExhaustColour::Evaluate(1.f, 1.f, 0.75f, 0.f, 0.f, *Tuning), MixFamilies(WhiteFamily(), Burner, 0.5f));

		// The mix counts as throttle for the low-to-full break points: 0.25 is below the low end, so the base stays low.
		CheckFamily(TEXT("mix 0.25 at throttle 0 starts from the low family"),
			SKKBExhaustColour::Evaluate(0.f, 1.f, 0.25f, 0.f, 0.f, *Tuning), MixFamilies(Low, WhiteFamily(), 0.5f));
	});

	It("does not use the burner colours in a drift boost", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}

		CheckFamily(TEXT("a boost at full throttle stays full"),
			SKKBExhaustColour::Evaluate(1.f, 1.f, 0.f, 0.f, 0.f, *Tuning), FullFamilyOf(*Tuning));
		CheckFamily(TEXT("a boost at throttle 0 stays low"),
			SKKBExhaustColour::Evaluate(0.f, 1.f, 0.f, 0.f, 0.f, *Tuning), LowFamilyOf(*Tuning));
	});

	It("keeps the break points apart by 0.02", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}
		// The guard the settled break points never engage: low end above full end minus 0.02, so the span is 0.78 to 0.80.
		Tuning->ExhaustLowEndThrottle = 0.9f;
		Tuning->ExhaustFullThrottle = 0.8f;
		const FSKKBExhaustColourFamily Low = LowFamilyOf(*Tuning);
		const FSKKBExhaustColourFamily Full = FullFamilyOf(*Tuning);

		CheckFamily(TEXT("throttle 0.78"), SKKBExhaustColour::Evaluate(0.78f, 0.f, 0.f, 0.f, 0.f, *Tuning), Low);
		CheckFamily(TEXT("throttle 0.79"), SKKBExhaustColour::Evaluate(0.79f, 0.f, 0.f, 0.f, 0.f, *Tuning),
			MixFamilies(Low, Full, 0.5f));
		CheckFamily(TEXT("throttle 0.80"), SKKBExhaustColour::Evaluate(0.8f, 0.f, 0.f, 0.f, 0.f, *Tuning), Full);
	});

	It("opens the warp gates at the prototype's cutoffs", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}

		// Each cutoff is probed with the two adjacent float32 values that straddle it: the prototype compares a float
		// drive level against a double literal, so a gate rewritten with a float literal picks the other side for one.
		const float WarpPhase = 0.37f;
		const FSKKBExhaustColours Unwarped = SKKBExhaustColour::Evaluate(0.3f, 0.f, 0.f, 0.f, WarpPhase, *Tuning);
		const auto Warped = [Tuning, WarpPhase](const float WarpMix)
		{
			return SKKBExhaustColour::Evaluate(0.3f, 0.f, 0.f, WarpMix, WarpPhase, *Tuning);
		};

		CheckWarpGates(TEXT("below the nozzle gate"), Unwarped, Warped(0.00009999999747378752f), false, false);
		CheckWarpGates(TEXT("above the nozzle gate"), Unwarped, Warped(0.00010000000474974513f), true, false);
		CheckWarpGates(TEXT("below the sparkle gate"), Unwarped, Warped(0.0009999999310821295f), true, false);
		CheckWarpGates(TEXT("above both gates"), Unwarped, Warped(0.0010000000474974513f), true, true);
	});

	It("matches the HUD rainbow slot", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}

		const int32 RowCount = static_cast<int32>(UE_ARRAY_COUNT(SKKBExhaustGolden::WarpSlotRows));
		for (int32 Index = 0; Index < RowCount; ++Index)
		{
			const SKKBExhaustGolden::FWarpSlotRow& Row = SKKBExhaustGolden::WarpSlotRows[Index];
			const FLinearColor Actual = SKKBExhaustColour::WarpSlot(static_cast<float>(Row.Hue),
				static_cast<float>(Row.UiScale), static_cast<float>(Row.Val), Tuning->ExhaustWarpSaturation);
			TestTrue(*FString::Printf(
				TEXT("WarpSlotRows[%d] (Hue %.4f, UiScale %.4f, Val %.4f): (%.9f, %.9f, %.9f) matches the prototype's (%.9f, %.9f, %.9f) within 1e-5"),
				Index, Row.Hue, Row.UiScale, Row.Val, Actual.R, Actual.G, Actual.B, Row.Rgb[0], Row.Rgb[1], Row.Rgb[2]),
				FMath::Abs(Actual.R - Row.Rgb[0]) <= 1e-5
					&& FMath::Abs(Actual.G - Row.Rgb[1]) <= 1e-5
					&& FMath::Abs(Actual.B - Row.Rgb[2]) <= 1e-5);
		}
	});

	It("keeps every channel between 0 and 1", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}

		const float Throttles[] = { 0.f, 0.71f, 0.80f, 0.92f, 1.f };
		const float Burners[] = { 0.f, 0.30f, 1.f };
		const float AfterburnerMixes[] = { 0.f, 0.20f, 0.50f, 0.80f, 1.f };
		const float WarpMixes[] = { 0.f, 0.10f, 0.60f, 1.f };
		const float WarpPhases[] = { 0.f, 0.13f, 0.37f, 0.71f };
		FString Offenders;
		int32 Sampled = 0;
		for (const float Throttle : Throttles)
		{
			for (const float Burner : Burners)
			{
				for (const float AfterburnerMix : AfterburnerMixes)
				{
					for (const float WarpMix : WarpMixes)
					{
						for (const float WarpPhase : WarpPhases)
						{
							const FSKKBExhaustColours Colours = SKKBExhaustColour::Evaluate(
								Throttle, Burner, AfterburnerMix, WarpMix, WarpPhase, *Tuning);
							++Sampled;
							FLinearColor All[SKKBExhaustColourOutputCount];
							CopyColours(Colours, All);
							for (int32 ColourIndex = 0; ColourIndex < SKKBExhaustColourOutputCount; ++ColourIndex)
							{
								const FLinearColor& Colour = All[ColourIndex];
								const auto InRange = [](const float Channel)
								{
									return FMath::IsFinite(Channel) && Channel >= 0.f && Channel <= 1.f;
								};
								if (!(InRange(Colour.R) && InRange(Colour.G) && InRange(Colour.B)) && Offenders.Len() < 480)
								{
									Offenders += FString::Printf(
										TEXT(" (Throttle %.2f, Burner %.2f, Afterburner %.2f, WarpMix %.2f, WarpPhase %.2f) %s (%.6f, %.6f, %.6f);"),
										Throttle, Burner, AfterburnerMix, WarpMix, WarpPhase,
										SKKBExhaustColourOutputNames[ColourIndex], Colour.R, Colour.G, Colour.B);
								}
							}
						}
					}
				}
			}
		}
		const FString Detail = Offenders.IsEmpty() ? TEXT("") : FString::Printf(TEXT("; offenders:%s"), *Offenders);
		TestTrue(*FString::Printf(TEXT("%d samples (%d colours each) keep every channel within 0 to 1%s"),
			Sampled, SKKBExhaustColourOutputCount, *Detail), Offenders.IsEmpty());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
