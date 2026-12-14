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

	/**
	 * One focused branch case: the float inputs the spec passes, whether the overlapping-break-point tuning is used,
	 * and every colour the prototype returns.
	 *
	 * The golden ColourRows cannot pin the narrow branches: their burner endpoints sit on the branch, so removing it
	 * moves every channel by under 2.4e-7, and their warp mixes sit far from the 0.0001/0.001 gates and the break
	 * points never engage the 0.02 guard. These cases sit just inside each branch (or between the gates), where a
	 * removed branch or a moved gate changes a channel by 1e-6 or more.
	 *
	 * The gate cases use the two adjacent float32 values that straddle each double cutoff (0.0001, 0.001, 0.9999): the
	 * prototype compares a float drive level against a double literal, so a comparison rewritten with a float literal
	 * (`>= 0.0001f`, `> 0.001f`, `>= 0.9999f`) picks the other side for one of the pair and fails.
	 *
	 * The expected colours were computed by the prototype's own evaluateHColorState, rootGlowColours and sparkleColour
	 * from the read-only source, with every drive level and tuning number rounded to float32 the way this fixture
	 * passes them, then rounded to float32 for the comparison; the script is
	 * D:\WORKPLACE\UE_proj\_tools\SeikanExhaustFx\ue\t4\colour_branch_cases.mjs (run with node; its output is in the
	 * Task 4 report). The comments state each case's inputs and the prototype's break-point positions.
	 */
	struct FSKKBExhaustColourBranchCase
	{
		const TCHAR* Name;
		float Throttle;
		float Burner;
		float WarpMix;
		float WarpPhase;
		bool bOverlapBreakpoints;
		float Expected[13][3];
	};

	const FSKKBExhaustColourBranchCase SKKBExhaustColourBranchCases[] = {
		// Low/full endpoint branches, burner 0 (settled break points 0.7 and 1.0).
		// Throttle 0.700015: LowToFull 5.0068e-5 <= 0.0001 (the low branch).
		{ TEXT("low family endpoint"), 0.700015f, 0.0f, 0.0f, 0.0f, false,
		  {
			{ 0.479320168f, 0.838799f, 1.0f }, // Core
			{ 0.171441108f, 0.896269381f, 1.0f }, // Teeth
			{ 0.13286832f, 0.745404184f, 1.0f }, // Deep
			{ 0.171441108f, 0.896269381f, 1.0f }, // NozzleTint
			{ 0.289977103f, 0.874142826f, 1.0f }, // Thruster
			{ 0.279198766f, 0.876154721f, 1.0f }, // Light
			{ 0.479320168f, 0.838799f, 1.0f }, // RootCore
			{ 0.171441108f, 0.896269381f, 1.0f }, // RootRim
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[0]
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[1]
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[2]
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[3]
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[4]
		  } },
		// Throttle 0.999985: LowToFull 0.9999499 >= 0.9999 (the full branch).
		{ TEXT("full family endpoint"), 0.999985f, 0.0f, 0.0f, 0.0f, false,
		  {
			{ 1.0f, 0.846873224f, 0.479320168f }, // Core
			{ 1.0f, 0.48514995f, 0.171441108f }, // Teeth
			{ 0.887923121f, 0.327778101f, 0.119538426f }, // Deep
			{ 1.0f, 0.48514995f, 0.171441108f }, // NozzleTint
			{ 1.0f, 0.684094787f, 0.340772063f }, // Thruster
			{ 1.0f, 0.611753106f, 0.279198766f }, // Light
			{ 1.0f, 0.846873224f, 0.479320168f }, // RootCore
			{ 1.0f, 0.48514995f, 0.171441108f }, // RootRim
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[0]
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[1]
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[2]
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[3]
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[4]
		  } },
		// Burner endpoint branches: 0.0001f is the largest float below the 0.0001 gate, and 0.9999000430107117 is
		// the smallest float at or above the 0.9999 gate.
		{ TEXT("burner low endpoint"), 0.85f, 0.0001f, 0.0f, 0.0f, false,
		  {
			{ 0.842974246f, 0.843090534f, 0.568369925f }, // Core
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // Teeth
			{ 0.717987716f, 0.642201781f, 0.370301187f }, // Deep
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // NozzleTint
			{ 0.753929257f, 0.749067664f, 0.433467329f }, // Thruster
			{ 0.734276891f, 0.728316665f, 0.403694123f }, // Light
			{ 0.842974246f, 0.843090534f, 0.568369925f }, // RootCore
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // RootRim
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[0]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[1]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[2]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[3]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[4]
		  } },
		// Burner 0.00010000000474974513 is the smallest float above the 0.0001 gate, so the OKLCh blend runs instead
		// of the copy; a copy comparison that reaches this neighbour (for example `<= 0.00010000000474974513`) copies
		// here and fails.
		{ TEXT("burner above the low gate"), 0.85f, 0.00010000000474974513f, 0.0f, 0.0f, false,
		  {
			{ 0.842990518f, 0.843076587f, 0.568351686f }, // Core
			{ 0.675777316f, 0.666478813f, 0.314970046f }, // Teeth
			{ 0.717993677f, 0.642151475f, 0.37022984f }, // Deep
			{ 0.675777316f, 0.666478813f, 0.314970046f }, // NozzleTint
			{ 0.753952682f, 0.749041677f, 0.433430851f }, // Thruster
			{ 0.734301925f, 0.728288054f, 0.403653622f }, // Light
			{ 0.842990518f, 0.843076587f, 0.568351686f }, // RootCore
			{ 0.675777316f, 0.666478813f, 0.314970046f }, // RootRim
			{ 0.767744541f, 0.763607562f, 0.454329938f }, // Sparkle[0]
			{ 0.767744541f, 0.763607562f, 0.454329938f }, // Sparkle[1]
			{ 0.767744541f, 0.763607562f, 0.454329938f }, // Sparkle[2]
			{ 0.767744541f, 0.763607562f, 0.454329938f }, // Sparkle[3]
			{ 0.767744541f, 0.763607562f, 0.454329938f }, // Sparkle[4]
		  } },
		// Burner 0.9998999834060669 is the largest float below the 0.9999 gate, so the blend runs; a gate written as
		// `>= 0.9999f` copies here and fails.
		{ TEXT("burner below the high gate"), 0.9f, 0.9998999834060669f, 0.0f, 0.0f, false,
		  {
			{ 1.0f, 0.693880916f, 0.491012335f }, // Core
			{ 1.0f, 0.274691403f, 0.171431869f }, // Teeth
			{ 0.830788672f, 0.165142462f, 0.111927204f }, // Deep
			{ 1.0f, 0.274691403f, 0.171431869f }, // NozzleTint
			{ 1.0f, 0.585908532f, 0.408696651f }, // Thruster
			{ 1.0f, 0.421407759f, 0.283285022f }, // Light
			{ 1.0f, 0.693880916f, 0.491012335f }, // RootCore
			{ 1.0f, 0.274691403f, 0.171431869f }, // RootRim
			{ 1.0f, 0.505245626f, 0.347201139f }, // Sparkle[0]
			{ 1.0f, 0.505245626f, 0.347201139f }, // Sparkle[1]
			{ 1.0f, 0.505245626f, 0.347201139f }, // Sparkle[2]
			{ 1.0f, 0.505245626f, 0.347201139f }, // Sparkle[3]
			{ 1.0f, 0.505245626f, 0.347201139f }, // Sparkle[4]
		  } },
		// Burner 0.9999000430107117 is the smallest float at or above the 0.9999 gate, so the copy runs.
		{ TEXT("burner high endpoint"), 0.9f, 0.9999000430107117f, 0.0f, 0.0f, false,
		  {
			{ 1.0f, 0.693871737f, 0.491020858f }, // Core
			{ 1.0f, 0.274677306f, 0.171441108f }, // Teeth
			{ 0.830769897f, 0.165132195f, 0.111932427f }, // Deep
			{ 1.0f, 0.274677306f, 0.171441108f }, // NozzleTint
			{ 1.0f, 0.585898101f, 0.408705354f }, // Thruster
			{ 1.0f, 0.421395361f, 0.283294022f }, // Light
			{ 1.0f, 0.693871737f, 0.491020858f }, // RootCore
			{ 1.0f, 0.274677306f, 0.171441108f }, // RootRim
			{ 1.0f, 0.505234241f, 0.34720996f }, // Sparkle[0]
			{ 1.0f, 0.505234241f, 0.34720996f }, // Sparkle[1]
			{ 1.0f, 0.505234241f, 0.34720996f }, // Sparkle[2]
			{ 1.0f, 0.505234241f, 0.34720996f }, // Sparkle[3]
			{ 1.0f, 0.505234241f, 0.34720996f }, // Sparkle[4]
		  } },
		// Warp gates: nozzle tint and root glow from > 0.0001, sparkles from > 0.001; phase 0.37. Each gate is probed
		// with the two adjacent float32 values that straddle its double cutoff.
		// Warp mix 0.00009999999747378752 is the largest float below the nozzle gate, so nothing warps; a gate
		// written as `>= 0.0001f` warps here and fails.
		{ TEXT("warp below the nozzle gate"), 0.85f, 0.0f, 0.00009999999747378752f, 0.37f, false,
		  {
			{ 0.842974246f, 0.843090534f, 0.568369925f }, // Core
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // Teeth
			{ 0.717987716f, 0.642201781f, 0.370301187f }, // Deep
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // NozzleTint
			{ 0.753926039f, 0.749064267f, 0.433462441f }, // Thruster
			{ 0.734276891f, 0.728316665f, 0.403694123f }, // Light
			{ 0.842974246f, 0.843090534f, 0.568369925f }, // RootCore
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // RootRim
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[0]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[1]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[2]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[3]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[4]
		  } },
		// Warp mix 0.00010000000474974513 is the smallest float above the nozzle gate and below the sparkle gate.
		{ TEXT("warp above the nozzle gate"), 0.85f, 0.0f, 0.00010000000474974513f, 0.37f, false,
		  {
			{ 0.842974246f, 0.843090534f, 0.568369925f }, // Core
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // Teeth
			{ 0.717987716f, 0.642201781f, 0.370301187f }, // Deep
			{ 0.675715744f, 0.666538f, 0.315038592f }, // NozzleTint
			{ 0.753909051f, 0.749076307f, 0.433470994f }, // Thruster
			{ 0.734256208f, 0.728331387f, 0.403704554f }, // Light
			{ 0.842956245f, 0.843093514f, 0.568383992f }, // RootCore
			{ 0.675713301f, 0.66653192f, 0.315044343f }, // RootRim
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[0]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[1]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[2]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[3]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[4]
		  } },
		// Warp mix 0.0009999999310821295 is the largest float below the sparkle gate, so only the sparkles stay
		// un-warped. Both `> 0.001` and a gate written as `> 0.001f` skip the warp here; a gate lowered to this float
		// warps here and fails.
		{ TEXT("warp between the gates"), 0.85f, 0.0f, 0.0009999999310821295f, 0.37f, false,
		  {
			{ 0.842974246f, 0.843090534f, 0.568369925f }, // Core
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // Teeth
			{ 0.717987716f, 0.642201781f, 0.370301187f }, // Deep
			{ 0.675429106f, 0.666742086f, 0.315182775f }, // NozzleTint
			{ 0.753756464f, 0.749185026f, 0.433547765f }, // Thruster
			{ 0.734069884f, 0.728464067f, 0.403798252f }, // Light
			{ 0.842794538f, 0.843120217f, 0.56851089f }, // RootCore
			{ 0.675404787f, 0.66668117f, 0.315240264f }, // RootRim
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[0]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[1]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[2]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[3]
			{ 0.767722249f, 0.763631701f, 0.454363614f }, // Sparkle[4]
		  } },
		// Warp mix 0.0010000000474974513 is the smallest float at or above the sparkle gate, so the sparkles shift
		// per index as well; a sparkle gate written as `> 0.001f` promotes to this same float, skips the warp here and
		// fails.
		{ TEXT("warp above both gates"), 0.85f, 0.0f, 0.0010000000474974513f, 0.37f, false,
		  {
			{ 0.842974246f, 0.843090534f, 0.568369925f }, // Core
			{ 0.675747573f, 0.666515291f, 0.315022558f }, // Teeth
			{ 0.717987716f, 0.642201781f, 0.370301187f }, // Deep
			{ 0.675429106f, 0.666742086f, 0.315182775f }, // NozzleTint
			{ 0.753756464f, 0.749185026f, 0.433547765f }, // Thruster
			{ 0.734069884f, 0.728464067f, 0.403798252f }, // Light
			{ 0.842794538f, 0.843120217f, 0.56851089f }, // RootCore
			{ 0.675404787f, 0.66668117f, 0.315240264f }, // RootRim
			{ 0.767287433f, 0.763700485f, 0.454352081f }, // Sparkle[0]
			{ 0.767687023f, 0.763700485f, 0.4542422f }, // Sparkle[1]
			{ 0.76778692f, 0.763290942f, 0.4542422f }, // Sparkle[2]
			{ 0.76778692f, 0.763200998f, 0.454661727f }, // Sparkle[3]
			{ 0.767357409f, 0.763200998f, 0.454741627f }, // Sparkle[4]
		  } },
		// The 0.02 break-point guard with overlapping tuned break points (0.9 and 0.8): LowEnd = 0.78,
		// FullEnd = 0.80, so these three throttles are LowToFull 0, 0.5 and 1.
		{ TEXT("overlapping break points, low end"), 0.78f, 0.0f, 0.0f, 0.0f, true,
		  {
			{ 0.479320168f, 0.838799f, 1.0f }, // Core
			{ 0.171441108f, 0.896269381f, 1.0f }, // Teeth
			{ 0.13286832f, 0.745404184f, 1.0f }, // Deep
			{ 0.171441108f, 0.896269381f, 1.0f }, // NozzleTint
			{ 0.303521216f, 0.871614575f, 1.0f }, // Thruster
			{ 0.279198766f, 0.876154721f, 1.0f }, // Light
			{ 0.479320168f, 0.838799f, 1.0f }, // RootCore
			{ 0.171441108f, 0.896269381f, 1.0f }, // RootRim
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[0]
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[1]
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[2]
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[3]
			{ 0.340774596f, 0.86466068f, 1.0f }, // Sparkle[4]
		  } },
		{ TEXT("overlapping break points, middle"), 0.79f, 0.0f, 0.0f, 0.0f, true,
		  {
			{ 0.842974365f, 0.843090534f, 0.568369687f }, // Core
			{ 0.675747871f, 0.666515231f, 0.315022349f }, // Teeth
			{ 0.717988074f, 0.642201662f, 0.370300919f }, // Deep
			{ 0.675747871f, 0.666515231f, 0.315022349f }, // NozzleTint
			{ 0.748407781f, 0.743237197f, 0.425101757f }, // Thruster
			{ 0.734277129f, 0.728316545f, 0.403693914f }, // Light
			{ 0.842974365f, 0.843090534f, 0.568369687f }, // RootCore
			{ 0.675747871f, 0.666515231f, 0.315022349f }, // RootRim
			{ 0.767722428f, 0.763631642f, 0.454363376f }, // Sparkle[0]
			{ 0.767722428f, 0.763631642f, 0.454363376f }, // Sparkle[1]
			{ 0.767722428f, 0.763631642f, 0.454363376f }, // Sparkle[2]
			{ 0.767722428f, 0.763631642f, 0.454363376f }, // Sparkle[3]
			{ 0.767722428f, 0.763631642f, 0.454363376f }, // Sparkle[4]
		  } },
		{ TEXT("overlapping break points, full end"), 0.8f, 0.0f, 0.0f, 0.0f, true,
		  {
			{ 1.0f, 0.846873224f, 0.479320168f }, // Core
			{ 1.0f, 0.48514995f, 0.171441108f }, // Teeth
			{ 0.887923121f, 0.327778101f, 0.119538426f }, // Deep
			{ 1.0f, 0.48514995f, 0.171441108f }, // NozzleTint
			{ 1.0f, 0.644308209f, 0.306907892f }, // Thruster
			{ 1.0f, 0.611753106f, 0.279198766f }, // Light
			{ 1.0f, 0.846873224f, 0.479320168f }, // RootCore
			{ 1.0f, 0.48514995f, 0.171441108f }, // RootRim
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[0]
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[1]
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[2]
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[3]
			{ 1.0f, 0.684097767f, 0.340774596f }, // Sparkle[4]
		  } },
	};
}

BEGIN_DEFINE_SPEC(FSKKBExhaustColourSpec, "SKKB.Ship.Exhaust.Colour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/**
	 * True when a colour has all three linear channels at 0.99 or above: this spec's colour-state white threshold. The
	 * displayed-pixel look rule flags a pixel only when all three displayed channels reach 254/255 after the composite;
	 * that condition belongs to the composited-frame checks, not to this evaluator-level test.
	 */
	static bool IsPureWhite(const FLinearColor& Colour)
	{
		return Colour.R >= 0.99f && Colour.G >= 0.99f && Colour.B >= 0.99f;
	}

	/** The 13 colours Evaluate returns, in the golden header's order, as a plain array for the white checks. */
	static void CopyColours(const FSKKBExhaustColours& Colours, FLinearColor (&Out)[13])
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

	/** Fails with the case, its inputs and the colour's name unless every channel is within 1e-6 of Expected. */
	void CheckBranchColour(const FSKKBExhaustColourBranchCase& Case, const TCHAR* Name,
		const FLinearColor& Actual, const float (&Expected)[3])
	{
		constexpr float Tolerance = 1e-6f;
		TestTrue(*FString::Printf(
			TEXT("branch case %s (Throttle %.6f, Burner %.6f, WarpMix %.6f, WarpPhase %.6f) %s: (%.9f, %.9f, %.9f) matches the prototype's (%.9f, %.9f, %.9f) within %g"),
			Case.Name, Case.Throttle, Case.Burner, Case.WarpMix, Case.WarpPhase, Name,
			Actual.R, Actual.G, Actual.B, Expected[0], Expected[1], Expected[2], Tolerance),
			FMath::Abs(Actual.R - Expected[0]) <= Tolerance
				&& FMath::Abs(Actual.G - Expected[1]) <= Tolerance
				&& FMath::Abs(Actual.B - Expected[2]) <= Tolerance);
	}

END_DEFINE_SPEC(FSKKBExhaustColourSpec)

void FSKKBExhaustColourSpec::Define()
{
	It("matches the prototype's colour state", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}

		const int32 RowCount = static_cast<int32>(UE_ARRAY_COUNT(SKKBExhaustGolden::ColourRows));
		for (int32 Index = 0; Index < RowCount; ++Index)
		{
			const SKKBExhaustGolden::FColourRow& Row = SKKBExhaustGolden::ColourRows[Index];
			const FSKKBExhaustColours Colours =
				SKKBExhaustColour::Evaluate(static_cast<float>(Row.Throttle), static_cast<float>(Row.Burner),
					static_cast<float>(Row.WarpMix), static_cast<float>(Row.WarpPhase), *Tuning);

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

	It("matches the prototype's narrow colour branches", [this]()
	{
		for (const FSKKBExhaustColourBranchCase& Case : SKKBExhaustColourBranchCases)
		{
			USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
			if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
			{
				return;
			}
			if (Case.bOverlapBreakpoints)
			{
				// The guard the settled break points never engage: low end above full end minus 0.02.
				Tuning->ExhaustLowEndThrottle = 0.9f;
				Tuning->ExhaustFullThrottle = 0.8f;
			}

			const FSKKBExhaustColours Colours = SKKBExhaustColour::Evaluate(
				Case.Throttle, Case.Burner, Case.WarpMix, Case.WarpPhase, *Tuning);
			FLinearColor Actual[SKKBExhaustColourOutputCount];
			CopyColours(Colours, Actual);
			for (int32 Index = 0; Index < SKKBExhaustColourOutputCount; ++Index)
			{
				CheckBranchColour(Case, SKKBExhaustColourOutputNames[Index], Actual[Index], Case.Expected[Index]);
			}
		}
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

	It("never outputs pure white", [this]()
	{
		const USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a tuning carrying the prototype's numbers"), Tuning))
		{
			return;
		}

		// The golden grid.
		const int32 RowCount = static_cast<int32>(UE_ARRAY_COUNT(SKKBExhaustGolden::ColourRows));
		for (int32 Index = 0; Index < RowCount; ++Index)
		{
			const SKKBExhaustGolden::FColourRow& Row = SKKBExhaustGolden::ColourRows[Index];
			const FSKKBExhaustColours Colours =
				SKKBExhaustColour::Evaluate(static_cast<float>(Row.Throttle), static_cast<float>(Row.Burner),
					static_cast<float>(Row.WarpMix), static_cast<float>(Row.WarpPhase), *Tuning);

			FLinearColor All[SKKBExhaustColourOutputCount];
			CopyColours(Colours, All);
			for (int32 ColourIndex = 0; ColourIndex < SKKBExhaustColourOutputCount; ++ColourIndex)
			{
				const FLinearColor& Colour = All[ColourIndex];
				TestFalse(*FString::Printf(
					TEXT("ColourRows[%d] (Throttle %.4f, Burner %.4f, WarpMix %.4f, WarpPhase %.4f) %s: (%.6f, %.6f, %.6f) is not pure white"),
					Index, Row.Throttle, Row.Burner, Row.WarpMix, Row.WarpPhase,
					SKKBExhaustColourOutputNames[ColourIndex], Colour.R, Colour.G, Colour.B),
					IsPureWhite(Colour));
			}
		}

		// Independent samples off the golden grid: fine steps through the low-to-full blend, the burner ramp and the
		// warp ramp (including phases between the golden rows), where the pastel lift and the rainbow overlap.
		const float Throttles[] = { 0.71f, 0.75f, 0.80f, 0.86f, 0.92f, 0.97f };
		const float Burners[] = { 0.05f, 0.30f, 0.60f, 0.90f };
		const float WarpMixes[] = { 0.10f, 0.30f, 0.60f, 0.90f, 1.0f };
		const float WarpPhases[] = { 0.0f, 0.13f, 0.37f, 0.50f, 0.71f, 0.90f };
		FString Offenders;
		int32 Sampled = 0;
		for (const float Throttle : Throttles)
		{
			for (const float Burner : Burners)
			{
				for (const float WarpMix : WarpMixes)
				{
					for (const float WarpPhase : WarpPhases)
					{
						const FSKKBExhaustColours Colours = SKKBExhaustColour::Evaluate(
							Throttle, Burner, WarpMix, WarpPhase, *Tuning);
						++Sampled;
						FLinearColor All[SKKBExhaustColourOutputCount];
						CopyColours(Colours, All);
						for (int32 ColourIndex = 0; ColourIndex < SKKBExhaustColourOutputCount; ++ColourIndex)
						{
							const FLinearColor& Colour = All[ColourIndex];
							if (IsPureWhite(Colour) && Offenders.Len() < 480)
							{
								Offenders += FString::Printf(
									TEXT(" (Throttle %.2f, Burner %.2f, WarpMix %.2f, WarpPhase %.2f) %s (%.6f, %.6f, %.6f);"),
									Throttle, Burner, WarpMix, WarpPhase,
									SKKBExhaustColourOutputNames[ColourIndex], Colour.R, Colour.G, Colour.B);
							}
						}
					}
				}
			}
		}
		const FString Detail = Offenders.IsEmpty() ? TEXT("") : FString::Printf(TEXT("; offenders:%s"), *Offenders);
		TestTrue(*FString::Printf(TEXT("%d independent blend and warp samples (%d colours each) contain no pure white%s"),
			Sampled, SKKBExhaustColourOutputCount, *Detail), Offenders.IsEmpty());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
