#include "Ship/Exhaust/SKKBDriftBoost.h"

#include "Ship/Exhaust/SKKBExhaustColour.h"
#include "Ship/Exhaust/SKKBExhaustMath.h"
#include "Ship/Exhaust/SKKBExhaustShape.h"
#include "Ship/SKKBShipTuning.h"

namespace
{
	/** boost.ts burstSchema, the values the tuning does not expose. */
	constexpr double BurstRingFrames = 9.0;
	constexpr double BurstEdgeNoise = 0.9;
	constexpr double BurstBaseNoiseCap = 0.65;
	constexpr double BurstBreakup = 0.72;
	constexpr double BurstCurl = 0.4;
	constexpr double BurstRimDepth = 0.72;
	constexpr double BurstArcReachSetting = 1.0;
	/** burstAt's strength of the camera kick and the ripple, by tier: level 1 has none. */
	constexpr double BurstFeedbackStrengthByTier[3] = { 0.0, 0.45, 1.0 };
	/** The kick comes in over the first frames and is out by this frame; level 2 ends at 70 % of it. */
	constexpr double KickRiseEndFrames = 2.0;
	constexpr double KickEndFrames = 10.0;
	constexpr double KickEndShareAtLevel2 = 0.7;
	/** The ripple's ring around the nozzle exit: this radius plus the arc reach times the ring's growth, prototype units. */
	constexpr double WaveRadiusBaseUnits = 1.5;
	constexpr double WaveRadiusReachUnits = 10.0;
	/** The spread's width and the grow curve's attack, by tier (levels 1 to 3). */
	constexpr double BurstWidthByTier[3] = { 2.0, 2.5, 3.0 };
	constexpr double BurstAttackByTier[3] = { 3.6, 2.6, 2.0 };

	/** The live clock accumulates fractional frames: only round-off at a frame boundary is snapped (boost.ts frameIndex). */
	constexpr double FrameIndexEpsilon = 1e-8;

	/** createBurst's seeds: the rng key and the strips' vertex layout. */
	constexpr uint32 BurstRngStep = 14;
	constexpr uint32 BurstRngSalt = 73;
	constexpr double BurstPhaseRange = 6.28;
	constexpr double Tau = 2.0 * UE_DOUBLE_PI;

	enum class EBurstStripKind : int32
	{
		Tongue = 0,
		Ring = 1,
		Fleck = 2,
	};

	/** What the burst's vertex shader reads per vertex: u along the strip, v across it (-1 or 1) and the strip's seed. */
	struct FBurstVertexSeed
	{
		double U = 0.0;
		double V = 0.0;
		EBurstStripKind Kind = EBurstStripKind::Tongue;
		double Radius = 0.0;
		double Angle = 0.0;
		double Reach = 0.0;
		double Phase = 0.0;
	};

	struct FBurstLayout
	{
		TArray<FBurstVertexSeed> Seeds;
		TArray<int32> Triangles;
	};

	/** One strip as createBurst's strip(): Count + 1 steps of two vertices, every strip's seed drawn in the prototype's order. */
	void AddBurstStrip(FBurstLayout& Layout, FSKKBExhaustRng& Rng, const EBurstStripKind Kind, const double Radius,
		const double Angle, const int32 Count)
	{
		const int32 Start = Layout.Seeds.Num();
		const double Reach = 0.52 + Rng.Next() * 0.69;
		const double Phase = Rng.Next() * BurstPhaseRange;
		for (int32 Step = 0; Step <= Count; ++Step)
		{
			for (const double V : { -1.0, 1.0 })
			{
				FBurstVertexSeed Seed;
				Seed.U = static_cast<double>(Step) / Count;
				Seed.V = V;
				Seed.Kind = Kind;
				Seed.Radius = Radius;
				Seed.Angle = Angle;
				Seed.Reach = Reach;
				Seed.Phase = Phase;
				Layout.Seeds.Add(Seed);
			}
			if (Step > 0)
			{
				const int32 A = Start + 2 * Step;
				Layout.Triangles.Append({ A - 2, A - 1, A, A, A - 1, A + 1 });
			}
		}
	}

	const FBurstLayout& GetBurstLayout()
	{
		static const FBurstLayout Layout = []()
		{
			FBurstLayout Built;
			Built.Seeds.Reserve(SKKBDriftBoost::BurstVertexCount);
			FSKKBExhaustRng Rng(BurstRngStep, BurstRngSalt);
			AddBurstStrip(Built, Rng, EBurstStripKind::Ring, 1.0, 0.0, SKKBDriftBoost::BurstRingSteps);
			for (int32 Index = 0; Index < SKKBDriftBoost::BurstLongTongueCount; ++Index)
			{
				const double Angle = (Index + 0.45 * Rng.Next()) * Tau / SKKBDriftBoost::BurstLongTongueCount;
				AddBurstStrip(Built, Rng, EBurstStripKind::Tongue, 1.0, Angle, SKKBDriftBoost::BurstTongueSteps);
			}
			for (int32 Index = 0; Index < SKKBDriftBoost::BurstShortTongueCount; ++Index)
			{
				const double Angle = (Index + Rng.Next()) * Tau / SKKBDriftBoost::BurstShortTongueCount;
				AddBurstStrip(Built, Rng, EBurstStripKind::Tongue, 0.48, Angle, SKKBDriftBoost::BurstTongueSteps);
			}
			for (int32 Index = 0; Index < SKKBDriftBoost::BurstFleckCount; ++Index)
			{
				const double Angle = (Index + Rng.Next()) * Tau / SKKBDriftBoost::BurstFleckCount;
				AddBurstStrip(Built, Rng, EBurstStripKind::Fleck, 1.0, Angle, SKKBDriftBoost::BurstFleckSteps);
			}
			return Built;
		}();
		return Layout;
	}

	/** The burst vertex shader's result in the burst's own units: across the nozzle plane, and Z aft of the exit (positive). */
	struct FBurstPoint
	{
		FVector2D Plane = FVector2D::ZeroVector;
		double Aft = 0.0;
	};

	double Mix(const double From, const double To, const double T)
	{
		return From + (To - From) * T;
	}

	/** The vertex shader's main(), line for line (src/exhaust/burst.ts). */
	FBurstPoint EvaluateBurstVertex(const FBurstVertexSeed& Seed, const SKKBDriftBoost::FBurst& Burst, const FVector2f& Lean)
	{
		const double Age = Burst.AgeFrames;
		const double Tier = Burst.Tier;
		const double U = Seed.U;
		const double V = Seed.V;
		double Angle = Seed.Angle;
		const double Wave = FMath::Sin(Seed.Phase + 9.0 * U - Age * 0.64);

		double Radius;
		double Width;
		double Aft;
		if (Seed.Kind == EBurstStripKind::Ring)
		{
			Angle = U * Tau;
			const double Scallop = 0.55 * FMath::Sin(Angle * 5.0 + Age * 0.2) + 0.45 * FMath::Sin(Angle * 11.0);
			Radius = 0.65 + Burst.ArcReach * 9.2 * Burst.Ring * (1.0 + 0.08 * Scallop - 0.18 * FMath::Max(0.0, FMath::Sin(Angle)));
			Width = (0.29 + 0.085 * Tier) * (1.0 - 0.55 * Burst.Ring) * (1.0 + 0.5 * Scallop);
			Aft = 0.45 + Burst.Ring * (2.0 + 1.2 * FMath::Max(0.0, -FMath::Sin(Angle)));
		}
		else if (Seed.Kind == EBurstStripKind::Fleck)
		{
			Radius = (Age * 0.62 + U * 0.92) * Seed.Reach;
			Angle += 0.04 * FMath::Sin(U * 3.14 + Seed.Phase) + Age * 0.013;
			Width = 0.24 * FMath::Sin(U * 3.14159);
			Aft = Age * 0.31 + Seed.Reach + U;
		}
		else
		{
			const double T = Mix(Burst.Tear, 1.0, U);
			Radius = 0.25 + (1.0 - 0.39 * FMath::Max(0.0, FMath::Sin(Angle))) * Seed.Radius * T
				* (1.2 + Burst.Spread * 1.96 + Burst.Tear * 6.0) * Seed.Reach;
			Angle += Burst.Curl * T * (0.096 * Wave + 0.19 * FMath::Sin(Seed.Phase + Age * 0.36));
			Width = (0.44 + 0.4 * Burst.Spread) * (1.0 - U * U) * (0.86 + 0.14 * Wave);
			Aft = 0.15 + T * (2.4 + Burst.Spread * 1.35 + Burst.Tear * (8.0 + 2.0 * FMath::Sin(Seed.Phase)))
				* (1.55 - 0.57 * Seed.Radius + 0.18 * FMath::Cos(Seed.Phase)) + 0.23 * V * FMath::Sin(Seed.Phase);
			if (Burst.Impact > 0)
			{
				Radius *= (Burst.Impact == 1 ? 1.55 : 1.85) + 0.16 * Tier;
				Width *= 0.8;
				Aft *= 0.8;
			}
		}

		const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
		const FVector2D Across = Seed.Kind == EBurstStripKind::Ring ? Direction : FVector2D(-Direction.Y, Direction.X);
		FBurstPoint Point;
		Point.Plane = Direction * Radius + Across * (Width * V) + FVector2D(Lean) * (Aft * Aft * 0.12);
		Point.Aft = Aft;
		return Point;
	}

	double BurstDurationFrames(const USKKBShipTuning& Tuning)
	{
		return (Tuning.DriftBoostBurstPeakS + Tuning.DriftBoostBurstDecayS) * SKKBDriftBoost::PrototypeFramesPerSecond;
	}

	/** The level whose sparkles take rainbow slots instead of the edge colour. */
	constexpr int32 RainbowLevel = 3;

	/** colour.ts boostColoursAt: the rainbow slot's hue starts here, drifts with the age and steps per sparkle. */
	constexpr double SparkleHueStart = 0.58;
	constexpr double SparkleHuePerAgeFrame = 0.028;
	constexpr double SparkleHuePerSparkle = 0.17;
	constexpr float SparkleSlotScale = 1.f;
	constexpr float SparkleSlotValue = 0.92f;

	double MoveActivityToward(const double Current, const double Target, const double MaxDelta)
	{
		return Current < Target ? FMath::Min(Target, Current + MaxDelta) : FMath::Max(Target, Current - MaxDelta);
	}

	/** Mixes in double and rounds once, like SKKBExhaustColour; alpha stays From's. */
	FLinearColor MixColours(const FLinearColor& From, const FLinearColor& To, const double T)
	{
		return FLinearColor(
			static_cast<float>(From.R + (To.R - From.R) * T),
			static_cast<float>(From.G + (To.G - From.G) * T),
			static_cast<float>(From.B + (To.B - From.B) * T),
			From.A);
	}

	void BodyAndEdgeOf(const int32 Level, const USKKBShipTuning& Tuning, FLinearColor& OutBody, FLinearColor& OutEdge)
	{
		switch (Level)
		{
		case 1:
			OutBody = Tuning.DriftBoostBlueBodyColour;
			OutEdge = Tuning.DriftBoostBlueEdgeColour;
			break;
		case 2:
			OutBody = Tuning.DriftBoostYellowBodyColour;
			OutEdge = Tuning.DriftBoostYellowEdgeColour;
			break;
		default:
			OutBody = Tuning.DriftBoostRedBodyColour;
			OutEdge = Tuning.DriftBoostRedEdgeColour;
			break;
		}
	}
}

SKKBDriftBoost::FRelease SKKBDriftBoost::Begin(const int32 Level)
{
	FRelease Release;
	Release.Level = Level;
	Release.Activity = 1.f;
	return Release;
}

bool SKKBDriftBoost::IsWarpActive(const float WarpMix, const bool bRiding, const float SpeedMs, const USKKBShipTuning& Tuning)
{
	return WarpMix > 0.f || (bRiding && SpeedMs >= Tuning.ExhaustWarpMinSpeedMs);
}

bool SKKBDriftBoost::Advance(FRelease& Release, const double DeltaSeconds, const float BoostRemaining, const float SlipDeg,
	const bool bWarpActive)
{
	if (bWarpActive)
	{
		return false;
	}
	if (!Release.bFirstFrameShown)
	{
		Release.bFirstFrameShown = true;
		return true;
	}
	if (!(DeltaSeconds > 0.0) || !FMath::IsFinite(DeltaSeconds))
	{
		return true;
	}

	const bool bBoostRunning = BoostRemaining > 0.f;
	const bool bLive = bBoostRunning && SlipDeg <= MaxLiveSlipDeg;
	Release.AgeS += DeltaSeconds;
	Release.Activity = static_cast<float>(MoveActivityToward(Release.Activity, bLive ? 1.0 : 0.0, DeltaSeconds / FadeS));
	return bBoostRunning || Release.Activity > 0.f;
}

SKKBDriftBoost::FFlameTint SKKBDriftBoost::FlameTintAt(const FRelease& Release, const USKKBShipTuning& Tuning)
{
	FFlameTint Tint;
	if (Release.Level < LowestLevel || Release.Level > HighestLevel)
	{
		return Tint;
	}

	const bool bBlue = Release.Level == 1;
	const double AgeFrames = Release.AgeS * PrototypeFramesPerSecond;
	const double Entry = bBlue ? SKKBExhaustMath::Smoothstep(0.0, BlueEntryFrames, AgeFrames) : 1.0;
	const double Fade = SKKBExhaustMath::Smoothstep(0.0, 1.0, Release.Activity);

	Tint.Level = Release.Level;
	Tint.Weight = static_cast<float>(Entry * Fade);
	Tint.Highlight = bBlue ? static_cast<float>(2.0 * Entry * (1.0 - Entry) * Fade * Tuning.DriftBoostFlashStrength) : 0.f;
	Tint.RedRoot = RedRoot;
	Tint.RainbowStart = RainbowStart;
	Tint.AgeFrames = static_cast<float>(AgeFrames);
	BodyAndEdgeOf(Release.Level, Tuning, Tint.Body, Tint.Edge);
	Tint.Red = Tuning.DriftBoostRedBodyColour;
	return Tint;
}

bool SKKBDriftBoost::AdvanceBurst(FRelease& Burst, const double DeltaSeconds, const bool bWarpActive,
	const USKKBShipTuning& Tuning)
{
	if (bWarpActive)
	{
		return false;
	}
	if (!Burst.bFirstFrameShown)
	{
		Burst.bFirstFrameShown = true;
		return true;
	}
	if (!(DeltaSeconds > 0.0) || !FMath::IsFinite(DeltaSeconds))
	{
		return true;
	}
	Burst.AgeS += DeltaSeconds;
	return Burst.AgeS * PrototypeFramesPerSecond < BurstDurationFrames(Tuning);
}

SKKBDriftBoost::FBurst SKKBDriftBoost::BurstAt(const FRelease& Release, const USKKBShipTuning& Tuning)
{
	FBurst Burst;
	const double PeakFrames = Tuning.DriftBoostBurstPeakS * PrototypeFramesPerSecond;
	const double DecayFrames = Tuning.DriftBoostBurstDecayS * PrototypeFramesPerSecond;
	const double Age = Release.AgeS * PrototypeFramesPerSecond;
	if (Release.Level < LowestLevel || Release.Level > HighestLevel || Age < 0.0 || Age >= PeakFrames + DecayFrames)
	{
		return Burst;
	}

	const int32 Tier = Release.Level - LowestLevel;
	const double Progress = FMath::Min(1.0, Age / PeakFrames);
	const double Grow = 1.0 - 0.8 * FMath::Pow(1.0 - Progress, BurstAttackByTier[Tier]);
	const double Fall = SKKBExhaustMath::Smoothstep(PeakFrames, PeakFrames + DecayFrames, Age);
	const double Weathering = 0.2 + 0.8 * Progress + Fall;
	const double BaseNoise = FMath::Min(BurstBaseNoiseCap, BurstEdgeNoise);
	const double Ring = FMath::Clamp((Age - 1.0) / (BurstRingFrames - 2.0 + Tier), 0.0, 1.0);
	const int32 Pose = FMath::FloorToInt32(Age + FrameIndexEpsilon);

	Burst.bActive = true;
	Burst.Level = Release.Level;
	Burst.Tier = Tier;
	Burst.Impact = Pose == 0 ? 1 : (Tier == 2 && Pose == 1 ? 2 : 0);
	Burst.AgeFrames = Age;
	Burst.Scale = Tuning.DriftBoostBurstScale;
	Burst.ArcReach = BurstArcReachSetting * (0.72 + Tier * 0.21);
	Burst.Spread = BurstWidthByTier[Tier] * Grow * (1.0 - Fall);
	Burst.Curl = BurstCurl;
	Burst.Ring = Ring;
	Burst.RingAlpha = Ring == 1.0 ? 0.0 : FMath::Square(FMath::Sin(UE_DOUBLE_PI * Ring));
	Burst.Tear = Fall * BurstBreakup;
	Burst.Fragments = SKKBExhaustMath::Smoothstep(PeakFrames * 0.5, PeakFrames, Age) * (1.0 - Fall);
	Burst.Accent = Tuning.DriftBoostFlashStrength;
	Burst.Flash = Burst.Accent * (1.0 - SKKBExhaustMath::Smoothstep(1.0, 6.0, Age));
	Burst.Alpha = 1.0 - Fall;
	const double FeedbackStrength = BurstFeedbackStrengthByTier[Tier];
	const double KickEnd = FMath::Min(PeakFrames + DecayFrames, KickEndFrames * (Tier == 1 ? KickEndShareAtLevel2 : 1.0));
	Burst.Kick = Tuning.DriftBoostCameraPullbackM * FeedbackStrength
		* SKKBExhaustMath::Smoothstep(0.0, KickRiseEndFrames, Age) * (1.0 - SKKBExhaustMath::Smoothstep(KickRiseEndFrames, KickEnd, Age));
	Burst.Wave = Tuning.DriftBoostRefractionPx * FeedbackStrength * Burst.RingAlpha * Burst.Alpha;
	Burst.WaveRadiusUnits = (WaveRadiusBaseUnits + Burst.ArcReach * WaveRadiusReachUnits * Ring) * Burst.Scale;
	Burst.Erosion = BaseNoise * Weathering;
	Burst.RimNoise = (BurstEdgeNoise - BaseNoise) * Weathering;
	Burst.RimDepth = BurstRimDepth;
	Burst.RedRoot = RedRoot;
	Burst.RainbowStart = RainbowStart;
	BodyAndEdgeOf(Release.Level, Tuning, Burst.Body, Burst.Edge);
	Burst.Red = Tuning.DriftBoostRedBodyColour;
	return Burst;
}

FVector2f SKKBDriftBoost::CentralLean(const FVector2f& TurnBendDeg, const double MotionTimeS)
{
	const FSKKBExhaustRoll Roll = SKKBExhaustShape::LifecycleRoll(MotionTimeS);
	FSKKBExhaustFrame Frame;
	Frame.Pieces[0].Lean = FVector2f(static_cast<float>(Roll.Pieces[0].LeanX), static_cast<float>(Roll.Pieces[0].LeanY));
	SKKBExhaustShape::ApplyTurnBend(Frame, TurnBendDeg);
	return Frame.Pieces[0].Lean;
}

void SKKBDriftBoost::BuildBurstMesh(const FBurst& Burst, const FVector2f& Lean, const double UnitsToCm, FBurstMeshData& Out)
{
	const TArray<FBurstVertexSeed>& Seeds = GetBurstLayout().Seeds;
	Out.Positions.Reset(Seeds.Num());
	Out.UV0.Reset(Seeds.Num());
	Out.UV1.Reset(Seeds.Num());
	Out.UV2.Reset(Seeds.Num());
	for (const FBurstVertexSeed& Seed : Seeds)
	{
		const FBurstPoint Point = EvaluateBurstVertex(Seed, Burst, Lean);
		// The prototype scales the whole mesh about the nozzle exit and its hue term reads that scaled position.
		const FVector3d PositionP(Point.Plane.X * Burst.Scale, Point.Plane.Y * Burst.Scale, -Point.Aft * Burst.Scale);
		Out.Positions.Add(SKKBExhaustShape::ToUe(PositionP, UnitsToCm));
		Out.UV0.Add(FVector2D(Seed.U, Seed.V));
		Out.UV1.Add(FVector2D(static_cast<double>(Seed.Kind), Seed.Phase));
		Out.UV2.Add(FVector2D(SKKBExhaustShape::BoostPositionHue(PositionP), 0.0));
	}
}

const TArray<int32>& SKKBDriftBoost::GetBurstTriangles()
{
	return GetBurstLayout().Triangles;
}

void SKKBDriftBoost::ApplyTint(FSKKBExhaustColours& Colours, const FFlameTint& Tint, const float WarpSaturation)
{
	if (Tint.Level == 0)
	{
		return;
	}
	const auto Tinted = [&Tint](const FLinearColor& Colour, const FLinearColor& Target)
	{
		return MixColours(MixColours(Colour, Target, Tint.Weight), FLinearColor::White, Tint.Highlight);
	};

	Colours.NozzleTint = Tinted(Colours.NozzleTint, Tint.Body);
	Colours.RootRim = Tinted(Colours.RootRim, Tint.Body);
	Colours.RootCore = Tinted(Colours.RootCore, FLinearColor::White);
	Colours.Light = Tinted(Colours.Light, Tint.Body);
	Colours.Thruster = Tinted(Colours.Thruster, Tint.Body);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Colours.Sparkle); ++Index)
	{
		const double Hue = SparkleHueStart - Tint.AgeFrames * SparkleHuePerAgeFrame - Index * SparkleHuePerSparkle;
		const FLinearColor Target = Tint.Level == RainbowLevel
			? SKKBExhaustColour::WarpSlot(static_cast<float>(Hue), SparkleSlotScale, SparkleSlotValue, WarpSaturation)
			: Tint.Edge;
		Colours.Sparkle[Index] = Tinted(Colours.Sparkle[Index], Target);
	}
}
