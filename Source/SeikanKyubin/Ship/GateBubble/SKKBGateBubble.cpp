#include "Ship/GateBubble/SKKBGateBubble.h"

#include "Ship/Exhaust/SKKBExhaustMath.h"

namespace SKKBGateBubble::Detail
{
	/** Time and frame values are accumulated in doubles: only round-off at a boundary is snapped. */
	constexpr double RoundOff = 1e-6;

	/** params.ts launch.flash.lenF: the form starts when the launch flash is gone. */
	constexpr double LaunchFlashFrames = 6;
	/** params.ts launch.bubble.formF. */
	constexpr double FormFrames = 18;
	/** params.ts launch.bubble.popF: from the pop start until the bubble is gone. */
	constexpr double PopFrames = 6;

	/** params.ts launch.bubble.growShare: the radius share at the form start. */
	constexpr double FormStartRadiusShare = 0.72;
	/** model.ts bubbleFormGrow: the radius gain's slope in and out, in gain per form. */
	constexpr double FormGrowSlopeIn = 1.0;
	constexpr double FormGrowSlopeOut = 0.6;

	/** params.ts breathPct (share of the radius) and breathF (frames). */
	constexpr double BreathShare = 0.018;
	constexpr double BreathPeriodFrames = 48;
	/** model.ts bubble(): the breath window rises and falls over at most these frames, and at most a quarter of the hold. */
	constexpr double BreathRiseFrames = 4;
	constexpr double BreathFallFrames = 8;
	constexpr double BreathWindowShareOfHold = 0.25;

	/** model.ts bubble(): the film deepens over the first half of the form. */
	constexpr double ShellRiseShareOfForm = 0.5;
	/** params.ts clearF: the film and the refraction clear in this many frames from the pop start. */
	constexpr double ClearFrames = 2;
	/** params.ts popFlare: the film's gain on the first pop frame. */
	constexpr double PopFlare = 1.3;
	/** The flare lasts one prototype frame: model.ts tests age === 0. */
	constexpr double PopFlareFrames = 1;

	/** params.ts coronaF, coronaExpand and ringLeadF; model.ts BUBBLE_RING_LEAD_INSET and the level's power. */
	constexpr double RingFrames = 6;
	constexpr double RingExpand = 0.28;
	constexpr double RingLeadFrames = 9;
	constexpr double RingLeadInset = 0.04;
	constexpr double RingLevelPower = 1.35;

	/** params.ts driftDegS. */
	constexpr double DriftDegreesPerSecond = 5;

	/** Frames of a time in seconds, with round-off of a whole frame snapped, so a boundary does not depend on it. */
	double ToFrames(const double Seconds)
	{
		const double Frames = Seconds * SKKBGateBubble::PrototypeFramesPerSecond;
		const double Whole = FMath::RoundToDouble(Frames);
		return FMath::Abs(Frames - Whole) < RoundOff ? Whole : Frames;
	}

	double Ramp(const double Value, const double From, const double To)
	{
		return FMath::Clamp((Value - From) / (To - From), 0.0, 1.0);
	}

	double Smooth(const double Edge0, const double Edge1, const double Value)
	{
		return SKKBExhaustMath::Smoothstep(Edge0, Edge1, Value);
	}

	/** Full-span smooth progression with zero slope at both ends: model.ts smoother. */
	double Smoother(const double Progress)
	{
		const double X = FMath::Clamp(Progress, 0.0, 1.0);
		return X * X * X * (X * (6.0 * X - 15.0) + 10.0);
	}

	double EaseInQuad(const double Progress)
	{
		return Progress * Progress;
	}

	double EaseOutCubic(const double Progress)
	{
		return 1.0 - FMath::Pow(1.0 - Progress, 3.0);
	}

	double EaseInOutQuad(const double Progress)
	{
		const double X = FMath::Clamp(Progress, 0.0, 1.0);
		return X < 0.5 ? 2.0 * X * X : 1.0 - FMath::Square(-2.0 * X + 2.0) / 2.0;
	}

	/** model.ts bubbleFormGrow: a cubic Hermite curve with a positive slope at both ends. */
	double FormGrow(const double Progress)
	{
		const double X = FMath::Clamp(Progress, 0.0, 1.0);
		return FormGrowSlopeIn * X + (3.0 - 2.0 * FormGrowSlopeIn - FormGrowSlopeOut) * X * X
			+ (FormGrowSlopeIn + FormGrowSlopeOut - 2.0) * X * X * X;
	}

	/** The outline's breath from the formed frame to the end of the hold; zero at both ends of the hold. */
	double BreathWindow(const double Frame, const double FormedFrame, const double HoldEndFrame)
	{
		const double Hold = HoldEndFrame - FormedFrame;
		if (Hold <= 0.0)
		{
			return 0.0;
		}
		const double Quarter = Hold * BreathWindowShareOfHold;
		return Smooth(FormedFrame, FormedFrame + FMath::Min(BreathRiseFrames, Quarter), Frame)
			* (1.0 - Smooth(HoldEndFrame - FMath::Min(BreathFallFrames, Quarter), HoldEndFrame, Frame));
	}
}

namespace SKKBGateBubble
{
	using namespace Detail;
}

SKKBGateBubble::FTimes SKKBGateBubble::TimesFor(const double PopStartS)
{
	FTimes Times;
	Times.FormStartS = LaunchFlashFrames / PrototypeFramesPerSecond;
	Times.FormedS = FMath::Min(Times.FormStartS + FormFrames / PrototypeFramesPerSecond, PopStartS);
	Times.PopStartS = PopStartS;
	Times.EndS = PopStartS + PopFrames / PrototypeFramesPerSecond;
	return Times;
}

SKKBGateBubble::FState SKKBGateBubble::StateAt(const double AgeS, const double PopStartS, const double GrowScale)
{
	const FTimes Times = TimesFor(PopStartS);
	const double Frame = ToFrames(AgeS);
	const double StartFrame = ToFrames(Times.FormStartS);
	const double FormedFrame = ToFrames(Times.FormedS);
	const double PopStartFrame = ToFrames(Times.PopStartS);
	const double EndFrame = ToFrames(Times.EndS);

	FState State;
	if (Frame < StartFrame || Frame >= EndFrame || EndFrame <= StartFrame)
	{
		return State;
	}
	State.bActive = true;

	const double FormSpan = FormedFrame - StartFrame;
	State.Form = FormSpan > 0.0 ? Ramp(Frame, StartFrame, FormedFrame) : 1.0;
	const bool bForming = State.Form < 1.0;
	State.Erosion = bForming ? 1.0 - Smooth(0.0, 1.0, State.Form) : 0.0;

	const double FormRadiusShare = FMath::Lerp(FormStartRadiusShare, 1.0, FormGrow(State.Form));
	const double HoldSpan = PopStartFrame - FormedFrame;
	const double HoldProgress = HoldSpan > 0.0 ? Ramp(Frame, FormedFrame, PopStartFrame) : (Frame >= PopStartFrame ? 1.0 : 0.0);
	const double HoldScale = FMath::Lerp(1.0, GrowScale, EaseInOutQuad(HoldProgress));
	const double Breath = 1.0 + BreathShare * FMath::Sin(2.0 * UE_DOUBLE_PI * (Frame - StartFrame) / BreathPeriodFrames)
		* BreathWindow(Frame, FormedFrame, PopStartFrame);
	State.RadiusShare = FormRadiusShare * HoldScale * Breath;

	const double PopAge = Frame - PopStartFrame;
	const double Level = 1.0 - EaseInQuad(Ramp(PopAge, 0.0, ClearFrames));
	State.Shell = Smooth(0.0, ShellRiseShareOfForm, State.Form) * Level;
	const double Flare = PopAge >= 0.0 && PopAge < PopFlareFrames ? PopFlare : 1.0;
	State.BuildGain = Level * Flare;
	State.FilmGain = State.Shell * Flare;

	const double LeadStartFrame = FMath::Min(PopStartFrame, FMath::Max3(FormedFrame, StartFrame, PopStartFrame - RingLeadFrames));
	const double LeadSpan = PopStartFrame - LeadStartFrame;
	const bool bLeading = LeadSpan > 0.0 && Frame >= LeadStartFrame && Frame < PopStartFrame;
	const double LeadProgress = bLeading ? (Frame - LeadStartFrame) / LeadSpan : 0.0;
	if (PopAge >= 0.0 && PopAge < RingFrames)
	{
		State.RingRadius = 1.0 + RingExpand * EaseOutCubic(Ramp(PopAge, 0.0, RingFrames));
		State.RingLevel = FMath::Pow(1.0 - PopAge / RingFrames, RingLevelPower);
	}
	else if (bLeading)
	{
		State.RingRadius = FMath::Lerp(1.0 - RingLeadInset, 1.0, EaseInQuad(LeadProgress));
		State.RingLevel = EaseInQuad(LeadProgress);
	}

	State.DriftRad = FMath::DegreesToRadians(DriftDegreesPerSecond * (Frame - StartFrame) / PrototypeFramesPerSecond);
	State.Hue = PopStartFrame > FormedFrame ? Smoother(Ramp(Frame, FormedFrame, PopStartFrame)) : (Frame >= FormedFrame ? 1.0 : 0.0);
	return State;
}

double SKKBGateBubble::DrawnAgeS(const double AgeS, const double PreviousAgeS, const double PopStartS)
{
	return AgeS >= PopStartS && PreviousAgeS < PopStartS ? PopStartS : AgeS;
}
