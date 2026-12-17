#include "Ship/Exhaust/SKKBExhaustShape.h"

#include "Ship/Exhaust/SKKBExhaustMath.h"
#include "Ship/Exhaust/SKKBExhaustNozzle.h"
#include "Ship/SKKBShipTuning.h"

namespace SKKBExhaustShapeDetail
{
	/** The vertex shader's literal 6.2831853 (a GLSL float), kept in double here. */
	constexpr double TwoPi = 6.2831853;

	/** The lifecycle motion's timing (motion.ts:124-151): frames at 60 Hz, a tongue's life, its half-life stagger and the core's pulse. */
	constexpr double FramesPerSecond = 60.0;
	constexpr double TongueLifeFrames = 13.0;
	constexpr double TongueStaggerFrames = TongueLifeFrames / 2.0;
	constexpr double CorePulseFrames = 6.5;

	/** The downward mid-tier tongue that hands over to the long one below the core (motion.ts:144). */
	constexpr int32 HandoffPieceIndex = 6;

	/** evalHemProfile()'s two outputs (candidateH.js:221-246). */
	struct FHemProfile
	{
		double ReachMult = 0.0;
		double SpikeMask = 0.0;
	};

	/** The periodic hem arch and teeth, in P. */
	FHemProfile EvalHemProfile(const FSKKBExhaustPiece& Piece, const double S, const double Alpha)
	{
		FHemProfile Out;
		if (Piece.IsCentral > 0.5f)
		{
			// Central clump: a narrow skirt collar and one dominant long central spike at the tip.
			const double W1 = 0.5 + 0.5 * FMath::Sin(Alpha * 3.0 + Piece.Seed * 6.2831);
			const double W2 = 0.5 + 0.5 * FMath::Cos(Alpha * 5.0 - Piece.Seed * 4.13);
			Out.ReachMult = 0.90 + 0.08 * W1 + 0.04 * W2;
			Out.SpikeMask = 0.30;
		}
		else
		{
			// Skirt piece: the hem arches toward the nozzle (shorter at s = 0, longer at the sides).
			const double Arch = 1.0 - Piece.ArchDepth * (1.0 - S * S);
			const double ToothWave = 0.095 * FMath::Sin(S * 10.5 + Piece.Seed * 6.2831)
				+ 0.068 * FMath::Cos(S * 17.4 - Piece.Seed * 9.17)
				+ 0.042 * FMath::Sin(S * 26.0 + Piece.Seed * 3.71);
			// 1-2 narrow long teeth drawn smoothly out of the same hem.
			const double DA = (S - Piece.SpikeA.X) * Piece.SpikeA.Z;
			const double DB = (S - Piece.SpikeB.X) * Piece.SpikeB.Z;
			const double SpA = Piece.SpikeA.Y * FMath::Exp(-DA * DA);
			const double SpB = Piece.SpikeB.Y * FMath::Exp(-DB * DB);
			const double Spikes = FMath::Max(SpA, SpB);
			// Gently round off the extreme arc endpoints so the side caps stay sleek.
			const double EndRound = 1.0 - 0.12 * SKKBExhaustMath::Smoothstep(0.84, 1.0, FMath::Abs(S));
			Out.ReachMult = FMath::Clamp((Arch + ToothWave + Spikes) * EndRound, 0.45, 1.96);
			Out.SpikeMask = FMath::Clamp(Spikes / FMath::Max(0.05,
				static_cast<double>(FMath::Max(Piece.SpikeA.Y, Piece.SpikeB.Y))), 0.0, 1.0);
		}
		return Out;
	}

	/** The flow wave's push along a piece (shape.ts:197-201); exactly 0 without flow. */
	double EvalFlowDisplacement(const FSKKBExhaustPiece& Piece, const double UC, const double CosAlpha)
	{
		if (Piece.FlowAmount == 0.f)
		{
			return 0.0;
		}
		const double Phase = UC * 9.0 - Piece.FlowPhase + Piece.Seed;
		return Piece.FlowAmount * SKKBExhaustMath::Smoothstep(0.05, 0.95, UC)
			* (0.7 * FMath::Sin(Phase + CosAlpha * 2.0) + 0.3 * FMath::Sin(Phase * 1.6 - CosAlpha * 3.0));
	}

	/** The finite-difference half steps of hEvaluateVertex (candidateH.js:331-332). */
	constexpr double EpsU = 0.012;
	constexpr double EpsA = 0.025;

	/**
	 * The alpha-only terms of evalSurface, computed once per alpha column and stencil offset: s, the hem profile,
	 * phi and its trig and the arc edge fade; for the central clump the flute wave and cos/sin(aC). The
	 * source is candidateH.js:221-245 (evalHemProfile) and 248-318 (evalSurface).
	 */
	struct FAlphaTerms
	{
		double ReachMult = 0.0;
		double SpikeMask = 0.0;
		double CosAlpha = 0.0;   // the uv.x varying's cos(alpha), both branches
		// Skirt branch (candidateH.js:280-317).
		double S = 0.0, DepthSign = 0.0, Phi = 0.0, CosPhi = 0.0, SinPhi = 0.0, ArcEdgeFade = 0.0;
		// Central branch (candidateH.js:269-277).
		double FluteWave = 0.0, CosAC = 0.0, SinAC = 0.0;
	};

	FAlphaTerms MakeAlphaTerms(const FSKKBExhaustPiece& Piece, const double Alpha)
	{
		FAlphaTerms Out;
		Out.CosAlpha = FMath::Cos(Alpha);
		if (Piece.IsCentral > 0.5f)
		{
			const FHemProfile Hem = EvalHemProfile(Piece, 0.0, Alpha);
			Out.ReachMult = Hem.ReachMult;
			Out.SpikeMask = Hem.SpikeMask;
			// Deeply fluted ridges along the central clump, breaking up the silhouette from straight behind.
			Out.FluteWave = 0.22 * FMath::Sin(Alpha * 4.0 + Piece.Seed * 6.2831)
				+ 0.12 * FMath::Cos(Alpha * 7.0 - Piece.Seed * 3.71);
			const double AC = -Alpha;
			Out.CosAC = FMath::Cos(AC);
			Out.SinAC = FMath::Sin(AC);
		}
		else
		{
			Out.S = FMath::Cos(Alpha);
			Out.DepthSign = FMath::Sin(Alpha);
			const FHemProfile Hem = EvalHemProfile(Piece, Out.S, Alpha);
			Out.ReachMult = Hem.ReachMult;
			Out.SpikeMask = Hem.SpikeMask;
			Out.Phi = Piece.PhiCenter + Out.S * Piece.HalfArc;
			Out.CosPhi = FMath::Cos(Out.Phi);
			Out.SinPhi = FMath::Sin(Out.Phi);
			Out.ArcEdgeFade = FMath::Sqrt(FMath::Max(0.0, 1.0 - 0.64 * Out.S * Out.S));
		}
		return Out;
	}

	/**
	 * The u-only terms of evalSurface, computed once per grid row and stencil offset: uC, the central radius profile
	 * and its pow, the flute smoothstep, the bell curve, the spike smoothsteps, alongThin, tipClosure and the lean
	 * scale. Source: candidateH.js:248-318.
	 */
	struct FUTerms
	{
		double UC = 0.0, LeanScale = 0.0;
		// Central branch (candidateH.js:255-274).
		double RProf = 0.0, RProfPow = 0.0, FluteSmooth = 0.0, SpikeOut = 0.0;
		// Skirt branch (candidateH.js:288-313).
		double BellCurve = 0.0, SpikeFlareSmooth = 0.0, SpikeThinSmooth = 0.0, AlongThin = 0.0, TipClosure = 0.0;
		// A moving tongue's coordinates (shape.ts:230-237); a piece without a packet keeps Distance = uc, PhiScale = 1.
		double Distance = 0.0, PhiScale = 1.0;
	};

	FUTerms MakeUTerms(const FSKKBExhaustPiece& Piece, const double U)
	{
		FUTerms Out;
		Out.UC = FMath::Clamp(U, 0.0, 1.0);
		const double UC = Out.UC;
		Out.LeanScale = UC * UC * Piece.Length;
		if (Piece.IsCentral > 0.5f)
		{
			double RProf;
			if (UC >= 0.999)
			{
				RProf = 0.0;
			}
			else if (UC <= 0.24)
			{
				const double T = UC / 0.24;
				RProf = FMath::Lerp(0.76, 1.0, FMath::Sin(T * 1.5707963));
			}
			else
			{
				const double T = (UC - 0.24) / 0.76;
				RProf = FMath::Pow(FMath::Max(0.0, 1.0 - T), 0.92);
			}
			Out.RProf = RProf;
			Out.RProfPow = FMath::Pow(FMath::Max(0.0, RProf), 0.88);
			Out.FluteSmooth = SKKBExhaustMath::Smoothstep(0.05, 0.45, UC);
			Out.SpikeOut = SKKBExhaustMath::Smoothstep(0.42, 0.95, UC);
		}
		else
		{
			Out.Distance = UC;
			if (Piece.Packet.IsSet())
			{
				Out.Distance = FMath::Lerp(Piece.Packet->Start, Piece.Packet->End, UC);
				Out.PhiScale = 0.2 + 0.86 * FMath::Sin(UC * 2.68);
				Out.LeanScale = Out.Distance * Out.Distance * Piece.Length;
			}
			Out.BellCurve = FMath::Pow(FMath::Max(0.0001, Out.Distance), 0.82)
				* (1.0 - 0.08 * SKKBExhaustMath::Smoothstep(0.70, 1.0, UC));
			Out.SpikeFlareSmooth = SKKBExhaustMath::Smoothstep(0.25, 0.98, UC);
			Out.SpikeThinSmooth = SKKBExhaustMath::Smoothstep(0.32, 0.88, UC);
			Out.AlongThin = FMath::Pow(FMath::Max(0.0, 1.0 - UC), 0.64);
			Out.TipClosure = SKKBExhaustMath::Smoothstep(1.0, 0.88, UC);
		}
		return Out;
	}

	/**
	 * The cheap per-stencil-point combine of the cached terms. Every mixed expression keeps the source's operation
	 * order (for example `RootRadius + Length * FlareSlope * BellCurve * SpikeFlare`), so the result equals
	 * EvalSurface's up to double rounding.
	 */
	FVector3d CombineSurface(const FSKKBExhaustPiece& Piece, const FUTerms& U, const FAlphaTerms& A,
		double& OutThickness, double& OutSpike, double& OutDisplacement)
	{
		OutDisplacement = EvalFlowDisplacement(Piece, U.UC, A.CosAlpha);
		if (Piece.IsCentral > 0.5f)
		{
			const double ZLen = Piece.Length * A.ReachMult;
			const double Flute = 1.0 + A.FluteWave * U.FluteSmooth;
			const double R = Piece.RootRadius * U.RProf * (Flute + OutDisplacement * 0.18);
			OutThickness = FMath::Clamp(U.RProfPow * (0.92 + 0.16 * A.FluteWave), 0.0, 1.0);
			OutSpike = U.SpikeOut;
			const double OffsetX = Piece.Lean.X * U.LeanScale;
			const double OffsetY = Piece.Lean.Y * U.LeanScale;
			return FVector3d(A.CosAC * R + OffsetX, A.SinAC * R + OffsetY, -U.UC * ZLen);
		}

		const bool bPacket = Piece.Packet.IsSet();
		const double ZPos = bPacket
			? -Piece.Length * (Piece.Packet->Start + (U.Distance - Piece.Packet->Start) * A.ReachMult
				+ U.UC * OutDisplacement * 0.035)
			: -U.UC * Piece.Length * (A.ReachMult + OutDisplacement * 0.035);
		const double SpikeFlare = 1.0 + 0.28 * A.SpikeMask * U.SpikeFlareSmooth;
		const double RCenter = Piece.RootRadius + Piece.Length * Piece.FlareSlope * U.BellCurve * SpikeFlare;
		const double SpikeThin = FMath::Lerp(1.0, 0.56, A.SpikeMask * U.SpikeThinSmooth);
		const double HalfThick = (Piece.MinTipThick + (Piece.RootThick * 0.5 - Piece.MinTipThick) * U.AlongThin)
			* SpikeThin * U.TipClosure;
		const double R = FMath::Max(0.04, RCenter + A.DepthSign * HalfThick + OutDisplacement * Piece.RootRadius * 0.18);
		OutThickness = FMath::Clamp(U.AlongThin * SpikeThin * A.ArcEdgeFade, 0.0, 1.0)
			* (1.0 - (bPacket ? Piece.Packet->Start : 0.0));
		OutSpike = A.SpikeMask;

		// A packet's arc narrows along its length, so its phi depends on u and cannot come from the alpha cache.
		double CosPhi = A.CosPhi;
		double SinPhi = A.SinPhi;
		if (bPacket)
		{
			const double Phi = Piece.PhiCenter + A.S * Piece.HalfArc * U.PhiScale;
			CosPhi = FMath::Cos(Phi);
			SinPhi = FMath::Sin(Phi);
		}
		return FVector3d(CosPhi * R + Piece.Lean.X * U.LeanScale,
			SinPhi * R + Piece.Lean.Y * U.LeanScale, ZPos);
	}
}

FSKKBExhaustRng::FSKKBExhaustRng(const uint32 Step, const uint32 Salt)
{
	// makeRng()'s seed (common.js:9): a = ((step + 1) * 0x9e3779b1 ^ (salt * 0x85ebca6b)) >>> 0. Both products are
	// JavaScript numbers (doubles), and JS ToInt32 of a non-negative double is its value modulo 2^32, so a step whose
	// product passes 2^53 rounds exactly as the prototype's double does. UE 5.7 compiles MSVC with /fp:fast, but each
	// operand here is a single product rounded once, and the golden RNG row at step 4,000,000 (whose product is above
	// 2^53) pins the 32-bit pattern this build must produce.
	const double StepProduct = (static_cast<double>(Step) + 1.0) * 2654435761.0;
	const double SaltProduct = static_cast<double>(Salt) * 2246822507.0;
	const uint32 StepBits = static_cast<uint32>(static_cast<uint64>(FMath::Fmod(StepProduct, 4294967296.0)));
	const uint32 SaltBits = static_cast<uint32>(static_cast<uint64>(FMath::Fmod(SaltProduct, 4294967296.0)));
	State = StepBits ^ SaltBits;
}

double FSKKBExhaustRng::Next()
{
	// Mulberry32 with Math.imul's 32-bit products and >>>'s logical shifts (common.js:11-14).
	State = State + 0x6d2b79f5u;
	uint32 T = (State ^ (State >> 15)) * (1u | State);
	T = (T + (T ^ (T >> 7)) * (61u | T)) ^ T;
	return static_cast<double>(T ^ (T >> 14)) / 4294967296.0;
}

namespace SKKBExhaustShape
{
	FSKKBExhaustRoll Roll(const uint32 Step)
	{
		// rollStep(), candidateH.js:722-810, in the prototype's draw order.
		FSKKBExhaustRoll Out;
		FSKKBExhaustRng Rng(Step, RollSalt);

		// Slot 0: the central pointed clump (narrowest, longest, pointed trailing tip).
		const double CLeanAng = Rng.Next() * UE_DOUBLE_PI * 2.0;
		const double CLeanMag = 0.015 + Rng.Next() * 0.030;
		FSKKBExhaustRolledPiece& Central = Out.Pieces[0];
		Central.bCentral = true;
		Central.Tier = 3;
		Central.PhiCenter = 0.0;
		Central.HalfArc = UE_DOUBLE_PI;
		Central.LenJitter = 0.94 + Rng.Next() * 0.14;
		Central.FlareJitter = 1.0;
		Central.ThickMult = 1.0;
		Central.ArchDepth = 0.0;
		Central.LeanX = FMath::Cos(CLeanAng) * CLeanMag;
		Central.LeanY = FMath::Sin(CLeanAng) * CLeanMag;
		Central.SpikeA = FVector3d(0.0, 0.0, 10.0);
		Central.SpikeB = FVector3d(0.0, 0.0, 10.0);
		Central.Seed = 3.0 + Rng.Next() * 97.0;

		// 4 nested skirt tiers, staggered ~68 degrees so the pieces never align into concentric rings.
		const double BaseRot = Rng.Next() * UE_DOUBLE_PI * 2.0;
		for (int32 TierLoop = 0; TierLoop < 4; ++TierLoop)
		{
			const int32 Tier = TierLoop;
			const double TierBasePhi = BaseRot + TierLoop * 1.18 + (Rng.Next() * 2.0 - 1.0) * 0.25;
			for (int32 PieceInTier = 0; PieceInTier < 3; ++PieceInTier)
			{
				// Three pieces around 360 degrees, each covering ~88-116 degrees with real gaps.
				const double PhiCenter = TierBasePhi + (PieceInTier / 3.0) * UE_DOUBLE_PI * 2.0 + (Rng.Next() * 2.0 - 1.0) * 0.22;
				const double HalfArc = (44.0 + Rng.Next() * 14.0) * UE_DOUBLE_PI / 180.0;

				// A subtle outward lean in the piece's own radial direction.
				const double LeanMag = 0.025 + Rng.Next() * 0.040;

				// 1-2 narrow long drawn-out teeth on the hem.
				const double SPosA = (Rng.Next() < 0.5 ? -1.0 : 1.0) * (0.36 + Rng.Next() * 0.42);
				const double SPosB = -FMath::Sign(SPosA) * (0.28 + Rng.Next() * 0.48);
				const double BoostA = 0.42 + Rng.Next() * 0.30;
				const double BoostB = Rng.Next() < 0.78 ? (0.24 + Rng.Next() * 0.28) : 0.0;
				const double WidthInvA = 7.2 + Rng.Next() * 3.8;
				const double WidthInvB = 7.4 + Rng.Next() * 4.2;

				FSKKBExhaustRolledPiece& Piece = Out.Pieces[1 + TierLoop * 3 + PieceInTier];
				Piece.bCentral = false;
				Piece.Tier = Tier;
				Piece.PhiCenter = PhiCenter;
				Piece.HalfArc = HalfArc;
				Piece.LenJitter = 0.88 + Rng.Next() * 0.24;
				Piece.FlareJitter = 0.88 + Rng.Next() * 0.24;
				Piece.ThickMult = 0.90 + Rng.Next() * 0.22;
				Piece.ArchDepth = 0.22 + Rng.Next() * 0.16;
				Piece.LeanX = FMath::Cos(PhiCenter) * LeanMag;
				Piece.LeanY = FMath::Sin(PhiCenter) * LeanMag;
				Piece.SpikeA = FVector3d(SPosA, BoostA, WidthInvA);
				Piece.SpikeB = FVector3d(SPosB, BoostB, WidthInvB);
				Piece.Seed = 7.0 + Rng.Next() * 91.0 + (TierLoop * 3 + PieceInTier) * 19.3;
			}
		}

		// 5 subtle 4-point sparkles on the afterburner only, from the same stream.
		for (int32 SparkleIndex = 0; SparkleIndex < SparkleCount; ++SparkleIndex)
		{
			const double Ang = Rng.Next() * UE_DOUBLE_PI * 2.0;
			const double Rad = 1.55 + Rng.Next() * 1.95;
			FSKKBExhaustRolledSparkle& Sparkle = Out.Sparkles[SparkleIndex];
			Sparkle.bActive = Rng.Next() < 0.72;
			Sparkle.X = FMath::Cos(Ang) * Rad;
			Sparkle.Y = FMath::Sin(Ang) * Rad;
			Sparkle.Z = -(1.6 + Rng.Next() * 5.8);
			Sparkle.Size = 0.55 + Rng.Next() * 0.56;
			Sparkle.Alpha = 0.56 + Rng.Next() * 0.34;
		}
		return Out;
	}

	FSKKBExhaustRoll LifecycleRoll(const double MotionTimeS)
	{
		// lifecycle() of motion.ts:124-151 with mode M7v1R, shapeSpeed 1 and tipTurbulence 1 folded in.
		using namespace SKKBExhaustShapeDetail;
		FSKKBExhaustRoll Out = Roll(0);
		const double Frame = MotionTimeS * FramesPerSecond;

		const double CorePhase = Frame * 2.0 * UE_DOUBLE_PI / CorePulseFrames;
		FSKKBExhaustRolledPiece& Core = Out.Pieces[0];
		Core.LenJitter *= 0.86 + 0.09 * FMath::Sin(CorePhase);
		Core.FlowPhase = CorePhase;
		Core.FlowAmount = 0.65;

		for (int32 PieceIndex = 1; PieceIndex < PieceCount; ++PieceIndex)
		{
			FSKKBExhaustRolledPiece& Piece = Out.Pieces[PieceIndex];
			const double Clock = (Frame + (PieceIndex % 2) * TongueStaggerFrames + (PieceIndex % 3) * 1.35
				+ Piece.Tier * 0.42) / TongueLifeFrames;
			const double Generation = FMath::FloorToDouble(Clock);
			const double Age = Clock - Generation;
			FSKKBExhaustRng Rng(static_cast<uint32>(Generation), static_cast<uint32>(PieceIndex));
			const double Swell = FMath::Sin(UE_DOUBLE_PI * Age);
			const double Fork = SKKBExhaustMath::Smoothstep(0.32, 0.78, Age);

			// One draw per statement: the prototype's evaluation order fixes which number each field gets.
			const double PhiDraw = Rng.Next();
			Piece.PhiCenter = ((PieceIndex + Piece.Tier) % 3 - 1) * 1.85 - UE_DOUBLE_PI / 2.0 + (PhiDraw - 0.5) * 1.26;
			const double HalfArcDraw = Rng.Next();
			Piece.HalfArc *= (0.32 + 0.82 * Swell) * (0.8 + 0.4 * HalfArcDraw);
			Piece.LeanX = FMath::Cos(Piece.PhiCenter) * 0.06;
			Piece.LeanY = FMath::Sin(Piece.PhiCenter) * 0.06;
			const double FlareDraw = Rng.Next();
			Piece.FlareJitter *= 0.9 + 0.35 * FlareDraw;
			Piece.ArchDepth *= Fork;
			const double SpikeAXDraw = Rng.Next();
			const double SpikeAYDraw = Rng.Next();
			const double SpikeAZDraw = Rng.Next();
			Piece.SpikeA = FVector3d(-0.34 - SpikeAXDraw * 0.4, (0.35 + 0.28 * SpikeAYDraw) * Fork, 4.0 + 3.0 * SpikeAZDraw);
			const double SpikeBXDraw = Rng.Next();
			const double SpikeBYDraw = Rng.Next();
			const double SpikeBZDraw = Rng.Next();
			Piece.SpikeB = FVector3d(0.3 + SpikeBXDraw * 0.45, (0.15 + 0.3 * SpikeBYDraw) * Fork, 5.0 + 3.0 * SpikeBZDraw);
			Piece.FlowPhase = Age * 10.0;
			Piece.FlowAmount = 1.0;

			const bool bHandoff = PieceIndex == HandoffPieceIndex;
			const double Detach = bHandoff ? 0.92 : 0.81;
			Piece.Packet = FSKKBExhaustPacket{ 0.84 * SKKBExhaustMath::Smoothstep(Detach, 1.0, Age),
				Age * 1.08 + 0.38 * Swell,
				SKKBExhaustMath::Smoothstep(0.0, 0.24, Age) * SKKBExhaustMath::Smoothstep(1.0, bHandoff ? 0.88 : 0.62, Age) };
		}
		return Out;
	}

	FSKKBExhaustFrame Scale(const FSKKBExhaustRoll& Rolled, const float Throttle, const float Burner,
		const USKKBShipTuning& Tuning)
	{
		// candidateH.js update() (candidateH.js:744-808): br is the burner ramp, th the effective throttle.
		FSKKBExhaustFrame Frame;
		const double Br = FMath::Clamp(static_cast<double>(Burner), 0.0, 1.0);
		const double Th = FMath::Clamp(FMath::Max(static_cast<double>(Throttle), Br), 0.0, 1.0);
		const double EffLevel = Th + 0.35 * Br;
		if (EffLevel <= 0.002)
		{
			// The prototype hides the whole group at rest: no piece, root glow or sparkle; the sparkle fade is 0.
			return Frame;
		}

		const double OffFade = SKKBExhaustMath::Smoothstep(0.0, 0.14, Th);

		// Continuous power drives: the length, flare, thickness and brightness ramps.
		const double TLow = FMath::Clamp(Th / 0.5, 0.0, 1.0);
		const double TMid = FMath::Clamp((Th - 0.5) / 0.5, 0.0, 1.0);
		const double LengthFull = Tuning.ExhaustLengthFull;
		const double HalfLen = LengthFull * 0.78;

		const double LenTh = Th <= 0.5
			? HalfLen * (0.08 + 0.92 * TLow)
			: FMath::Lerp(HalfLen, LengthFull, TMid);
		const double LengthBase = FMath::Lerp(LenTh,
			LengthFull * static_cast<double>(Tuning.ExhaustBurnerLenMult), Br);

		const double FlareTh = Tuning.ExhaustFlareSlope * (Th <= 0.5
			? (0.85 + 0.39 * TLow)
			: FMath::Lerp(1.24, 1.0, TMid));
		const double FlareBase = FMath::Lerp(FlareTh,
			static_cast<double>(Tuning.ExhaustFlareSlope) * static_cast<double>(Tuning.ExhaustBurnerFlareMult), Br);

		const double ThickTh = Tuning.ExhaustRootThick * (Th <= 0.5 ? (0.55 + 0.45 * TLow) : 1.0);
		const double ThickBase = FMath::Lerp(ThickTh, Tuning.ExhaustRootThick * 1.12, Br);

		const double BrightTh = Tuning.ExhaustIntensity * (Th <= 0.5
			? FMath::Lerp(0.88, 0.949, TLow)
			: FMath::Lerp(0.949, 1.0, TMid));
		const double PowerBright = FMath::Lerp(BrightTh, Tuning.ExhaustIntensity * 1.10, Br);

		// Smooth piece growth: tier 0 and tier 1 from rest, tier 2 across th 0.50-0.92, tier 3 across br 0.00-0.85.
		const double TierGrow[4] = {
			1.0,
			1.0,
			SKKBExhaustMath::Smoothstep(0.50, 0.92, Th),
			SKKBExhaustMath::Smoothstep(0.00, 0.85, Br),
		};
		const double HalfToFullRad = SKKBExhaustMath::Smoothstep(0.50, 0.95, Th);

		const double TierFrac[4] = { Tuning.ExhaustShortFrac, Tuning.ExhaustMidFrac, 0.86, 0.74 };
		const int32 TierBaseOrder[4] = { 50, 40, 26, 34 };
		const double TierRootRad[4] = { 0.55, 0.51, 0.46, 0.48 };
		const double TierFlareMult[4] = { 1.24, 1.08, 0.94, 1.02 };

		// The central pointed clump: drawn first, thickest at the root and tapering to a pointed tip.
		{
			FSKKBExhaustPiece& Piece = Frame.Pieces[0];
			const FSKKBExhaustRolledPiece& D = Rolled.Pieces[0];
			Piece.bVisible = true;
			Piece.RenderOrder = 20;
			Piece.AnchorDz = 0.10f;
			Piece.IsCentral = 1.0f;
			// The prototype leaves the material defaults on the central piece; its surface ignores them.
			Piece.PhiCenter = 0.0f;
			Piece.HalfArc = 1.0f;
			const double CRadMult = FMath::Lerp(FMath::Lerp(0.88, 1.0, HalfToFullRad), 1.12, Br);
			Piece.RootRadius = static_cast<float>(0.54 * CRadMult);
			Piece.RootThick = static_cast<float>(ThickBase);
			Piece.MinTipThick = Tuning.ExhaustMinTipThick;
			Piece.Length = static_cast<float>(LengthBase * Tuning.ExhaustCentralLenMult * D.LenJitter);
			Piece.FlareSlope = 0.0f;
			Piece.ArchDepth = 0.0f;
			Piece.Lean = FVector2f(static_cast<float>(D.LeanX), static_cast<float>(D.LeanY));
			Piece.SpikeA = FVector3f(-0.65f, 0.55f, 10.0f);
			Piece.SpikeB = FVector3f(0.72f, 0.42f, 11.0f);
			Piece.Seed = static_cast<float>(D.Seed);
			Piece.SkirtIndex = 3.0f;
			Piece.TeethAmp = Tuning.ExhaustTeethAmp;
			Piece.PieceFade = static_cast<float>(OffFade);
			Piece.Intensity = static_cast<float>(PowerBright);
			Piece.FlowPhase = static_cast<float>(D.FlowPhase);
			Piece.FlowAmount = static_cast<float>(D.FlowAmount);
		}

		// The 12 staggered skirt pieces, in roll order; the tier counter feeds the draw order.
		int32 TierCount[4] = { 0, 0, 0, 0 };
		for (int32 PieceIndex = 1; PieceIndex < PieceCount; ++PieceIndex)
		{
			const FSKKBExhaustRolledPiece& D = Rolled.Pieces[PieceIndex];
			const int32 Tier = D.Tier;
			const int32 PIdx = TierCount[Tier]++;
			const double Grow = TierGrow[Tier];
			const bool bShow = Grow > 0.002 && PIdx < 3;

			FSKKBExhaustPiece& Piece = Frame.Pieces[PieceIndex];
			Piece.bVisible = bShow;
			if (!bShow)
			{
				continue;
			}

			Piece.RenderOrder = TierBaseOrder[Tier] + PIdx;
			Piece.AnchorDz = static_cast<float>(0.12 - Tier * 0.015);
			const double LenGrow = FMath::Lerp(0.18, 1.0, Grow);
			const double ThickGrow = FMath::Lerp(0.45, 1.0, Grow);
			const double Fade = OffFade * SKKBExhaustMath::Smoothstep(0.0, 0.55, Grow)
				* (D.Packet.IsSet() ? D.Packet->Fade : 1.0);

			Piece.IsCentral = 0.0f;
			Piece.PhiCenter = static_cast<float>(D.PhiCenter);
			Piece.HalfArc = static_cast<float>(D.HalfArc * FMath::Lerp(1.0, 1.06, Br));
			Piece.RootRadius = static_cast<float>(TierRootRad[Tier] * FMath::Lerp(0.90, 1.0, HalfToFullRad));
			Piece.RootThick = static_cast<float>(ThickBase * D.ThickMult * (Tier == 0 ? 0.92 : 1.0) * ThickGrow);
			Piece.MinTipThick = Tuning.ExhaustMinTipThick;
			Piece.Length = static_cast<float>(LengthBase * TierFrac[Tier] * D.LenJitter * LenGrow);
			Piece.FlareSlope = static_cast<float>(FlareBase * TierFlareMult[Tier] * D.FlareJitter);
			Piece.ArchDepth = static_cast<float>(D.ArchDepth);
			Piece.Lean = FVector2f(static_cast<float>(D.LeanX), static_cast<float>(D.LeanY));
			Piece.SpikeA = FVector3f(static_cast<float>(D.SpikeA.X), static_cast<float>(D.SpikeA.Y * Tuning.ExhaustSpikeBoost),
				static_cast<float>(D.SpikeA.Z));
			Piece.SpikeB = FVector3f(static_cast<float>(D.SpikeB.X), static_cast<float>(D.SpikeB.Y * Tuning.ExhaustSpikeBoost),
				static_cast<float>(D.SpikeB.Z));
			Piece.Seed = static_cast<float>(D.Seed);
			Piece.SkirtIndex = static_cast<float>(Tier);
			Piece.TeethAmp = Tuning.ExhaustTeethAmp;
			Piece.PieceFade = static_cast<float>(Fade);
			Piece.Intensity = static_cast<float>(PowerBright);
			Piece.Packet = D.Packet;
			Piece.FlowPhase = static_cast<float>(D.FlowPhase);
			Piece.FlowAmount = static_cast<float>(D.FlowAmount);
		}

		// The recessed root glow in the inner bore (candidateH.js:184-197).
		Frame.bRootGlowVisible = EffLevel > 0.002 && OffFade > 0.002;
		if (Frame.bRootGlowVisible)
		{
			const double BoreD = SKKBExhaustNozzle::ProtoInnerExitDiameter;
			Frame.RootGlowWidth = static_cast<float>(BoreD * (0.56 + 0.03 * FMath::Min(1.2, EffLevel)));
			Frame.RootGlowDepth = 0.46f;
			Frame.RootGlowPower = static_cast<float>(
				Tuning.ExhaustRootGlow * (0.40 + 0.60 * FMath::Min(1.15, EffLevel)) * OffFade);
			Frame.RootGlowDz = -0.02f;
		}

		// The burner sparkles fade in across br 0.20-0.90 (candidateH.js:895-912).
		const double SparkleFade = Tuning.bExhaustBurnerSparkles ? SKKBExhaustMath::Smoothstep(0.20, 0.90, Br) : 0.0;
		Frame.SparkleFade = static_cast<float>(SparkleFade);
		for (int32 SparkleIndex = 0; SparkleIndex < SparkleCount; ++SparkleIndex)
		{
			const FSKKBExhaustRolledSparkle& Sparkle = Rolled.Sparkles[SparkleIndex];
			const bool bSparkleVisible = SparkleFade > 0.005 && Sparkle.bActive;
			Frame.bSparkleVisible[SparkleIndex] = bSparkleVisible;
			if (bSparkleVisible)
			{
				Frame.SparkleAlpha[SparkleIndex] = static_cast<float>(Sparkle.Alpha * SparkleFade);
				Frame.SparkleSizeP[SparkleIndex] = static_cast<float>(Sparkle.Size);
				Frame.SparkleOffsetP[SparkleIndex] = FVector3f(static_cast<float>(Sparkle.X),
					static_cast<float>(Sparkle.Y), static_cast<float>(Sparkle.Z));
			}
			else
			{
				// The prototype's fresh-billboard snapshot; a hidden sparkle is not drawn.
				Frame.SparkleAlpha[SparkleIndex] = 0.82f;
				Frame.SparkleSizeP[SparkleIndex] = 1.0f;
				Frame.SparkleOffsetP[SparkleIndex] = FVector3f(0.0f, -1.40625f, 4.96f);
			}
		}

		return Frame;
	}

	void FocusFlare(FSKKBExhaustFrame& Frame, const float Burner, const float WarpMix, const USKKBShipTuning& Tuning)
	{
		const float Weight = (1.f - FMath::Clamp(Burner, 0.f, 1.f)) * (1.f - FMath::Clamp(WarpMix, 0.f, 1.f));
		const float Factor = FMath::Lerp(1.f, Tuning.ExhaustNormalFlareMult, Weight);
		for (FSKKBExhaustPiece& Piece : Frame.Pieces)
		{
			if (Piece.IsCentral < 0.5f)
			{
				Piece.FlareSlope *= Factor;
			}
		}
	}

	void ApplyTurnBend(FSKKBExhaustFrame& Frame, const FVector2f& BendDeg)
	{
		if (BendDeg.IsZero())
		{
			return;
		}

		const double AngleDeg = FVector2D(BendDeg).Size();
		const double TanPerDegree = FMath::Tan(FMath::DegreesToRadians(AngleDeg)) / AngleDeg;
		// Prototype axes are -X for the ship's right and +Y for up.
		const FVector2D TurnLean(-BendDeg.X * TanPerDegree, BendDeg.Y * TanPerDegree);
		for (FSKKBExhaustPiece& Piece : Frame.Pieces)
		{
			Piece.Lean = FVector2f(FVector2D(Piece.Lean) + TurnLean);
		}

		const double CentralLength = Frame.Pieces[0].Length;
		if (CentralLength > 0.0)
		{
			for (FVector3f& Offset : Frame.SparkleOffsetP)
			{
				const double Depth = -Offset.Z;
				const FVector2D Shift = TurnLean * (Depth * Depth / CentralLength);
				Offset.X = static_cast<float>(Offset.X + Shift.X);
				Offset.Y = static_cast<float>(Offset.Y + Shift.Y);
			}
		}
	}

	FVector3d EvalSurface(const FSKKBExhaustPiece& Piece, const double U, const double Alpha,
		double& OutThickness, double& OutSpike, double& OutDisplacement)
	{
		// evalSurface() of the vertex shader (candidateH.js:248-318, shape.ts:194-243), in double.
		const double UC = FMath::Clamp(U, 0.0, 1.0);

		if (Piece.IsCentral > 0.5f)
		{
			OutDisplacement = SKKBExhaustShapeDetail::EvalFlowDisplacement(Piece, UC, FMath::Cos(Alpha));
			// The central pointed clump: a solid 3D flame body tapering to a long narrow pointed tip.
			const SKKBExhaustShapeDetail::FHemProfile Hem = SKKBExhaustShapeDetail::EvalHemProfile(Piece, 0.0, Alpha);
			const double ZLen = Piece.Length * Hem.ReachMult;
			double RProf;
			if (UC >= 0.999)
			{
				RProf = 0.0;
			}
			else if (UC <= 0.24)
			{
				const double T = UC / 0.24;
				RProf = FMath::Lerp(0.76, 1.0, FMath::Sin(T * 1.5707963));
			}
			else
			{
				const double T = (UC - 0.24) / 0.76;
				RProf = FMath::Pow(FMath::Max(0.0, 1.0 - T), 0.92);
			}
			// Deeply fluted ridges along the clump, breaking up the circular silhouette from straight behind.
			const double FluteWave = 0.22 * FMath::Sin(Alpha * 4.0 + Piece.Seed * 6.2831)
				+ 0.12 * FMath::Cos(Alpha * 7.0 - Piece.Seed * 3.71);
			const double Flute = 1.0 + FluteWave * SKKBExhaustMath::Smoothstep(0.05, 0.45, UC);
			const double R = Piece.RootRadius * RProf * (Flute + OutDisplacement * 0.18);

			OutThickness = FMath::Clamp(FMath::Pow(FMath::Max(0.0, RProf), 0.88) * (0.92 + 0.16 * FluteWave), 0.0, 1.0);
			OutSpike = SKKBExhaustMath::Smoothstep(0.42, 0.95, UC);
			const double LeanScale = UC * UC * Piece.Length;
			const double OffsetX = Piece.Lean.X * LeanScale;
			const double OffsetY = Piece.Lean.Y * LeanScale;
			const double AC = -Alpha;
			return FVector3d(FMath::Cos(AC) * R + OffsetX, FMath::Sin(AC) * R + OffsetY, -UC * ZLen);
		}

		// A staggered skirt piece: a closed thick crescent-arc shell, s = cos(alpha) across the arc and
		// sin(alpha) the outer (+1) vs inner (-1) wall.
		const double S = FMath::Cos(Alpha);
		const double DepthSign = FMath::Sin(Alpha);
		const SKKBExhaustShapeDetail::FHemProfile Hem = SKKBExhaustShapeDetail::EvalHemProfile(Piece, S, Alpha);
		OutSpike = Hem.SpikeMask;
		OutDisplacement = SKKBExhaustShapeDetail::EvalFlowDisplacement(Piece, UC, S);

		const bool bPacket = Piece.Packet.IsSet();
		const double Distance = bPacket ? FMath::Lerp(Piece.Packet->Start, Piece.Packet->End, UC) : UC;
		const double ZPos = bPacket
			? -Piece.Length * (Piece.Packet->Start + (Distance - Piece.Packet->Start) * Hem.ReachMult
				+ UC * OutDisplacement * 0.035)
			: -UC * Piece.Length * (Hem.ReachMult + OutDisplacement * 0.035);
		const double Phi = Piece.PhiCenter + S * Piece.HalfArc * (bPacket ? 0.2 + 0.86 * FMath::Sin(UC * 2.68) : 1.0);

		// The skirt body keeps the sleek bell curve; only the drawn-out spike teeth extend along the flaring jet.
		const double BellCurve = FMath::Pow(FMath::Max(0.0001, Distance), 0.82)
			* (1.0 - 0.08 * SKKBExhaustMath::Smoothstep(0.70, 1.0, UC));
		const double SpikeFlare = 1.0 + 0.28 * Hem.SpikeMask * SKKBExhaustMath::Smoothstep(0.25, 0.98, UC);
		const double RCenter = Piece.RootRadius + Piece.Length * Piece.FlareSlope * BellCurve * SpikeFlare;

		// Physical wall thickness: thick at the nozzle root, thinning into the jagged hem and the drawn-out teeth.
		const double AlongThin = FMath::Pow(FMath::Max(0.0, 1.0 - UC), 0.64);
		const double SpikeThin = FMath::Lerp(1.0, 0.56, Hem.SpikeMask * SKKBExhaustMath::Smoothstep(0.32, 0.88, UC));
		const double TipClosure = SKKBExhaustMath::Smoothstep(1.0, 0.88, UC);
		const double HalfThick = (Piece.MinTipThick + (Piece.RootThick * 0.5 - Piece.MinTipThick) * AlongThin)
			* SpikeThin * TipClosure;

		// Outer wall (+halfThick) vs inner wall (-halfThick), closed at the arc ends.
		const double R = FMath::Max(0.04, RCenter + DepthSign * HalfThick + OutDisplacement * Piece.RootRadius * 0.18);

		const double ArcEdgeFade = FMath::Sqrt(FMath::Max(0.0, 1.0 - 0.64 * S * S));
		OutThickness = FMath::Clamp(AlongThin * SpikeThin * ArcEdgeFade, 0.0, 1.0)
			* (1.0 - (bPacket ? Piece.Packet->Start : 0.0));

		const double LeanScale = bPacket ? Distance * Distance * Piece.Length : UC * UC * Piece.Length;
		return FVector3d(FMath::Cos(Phi) * R + Piece.Lean.X * LeanScale,
			FMath::Sin(Phi) * R + Piece.Lean.Y * LeanScale, ZPos);
	}

	FVector ToUe(const FVector3d& P, const double UnitsToCm)
	{
		// PORTING-H.md section 1: X_ue = z_p, Y_ue = -x_p, Z_ue = y_p.
		return FVector(P.Z * UnitsToCm, -P.X * UnitsToCm, P.Y * UnitsToCm);
	}

	void BuildPiece(const FSKKBExhaustPiece& Piece, const float UnitsToCm, FSKKBExhaustMeshData& Out)
	{
		// The normals stay the prototype's five-evaluation finite differences, but the alpha-only and u-only terms of
		// evalSurface are cached and computed once per piece: 15 rows x 3 u offsets and 45 columns x 3 alpha offsets
		// (180 evaluations), then every stencil point is a cheap combine. SKKB.Ship.Exhaust.Shape pins this path
		// equal to the direct EvalSurface.
		constexpr int32 Stride = SegAlpha + 1;
		const int32 VertexCount = (SegU + 1) * Stride;
		Out.Positions.Reset(VertexCount);
		Out.Normals.Reset(VertexCount);
		Out.UV0.Reset(VertexCount);
		Out.UV1.Reset(VertexCount);
		Out.UV2.Reset(VertexCount);
		Out.UV3.Reset(VertexCount);

		// The u-only cache: index 0 = max(0, u - epsU), 1 = u, 2 = min(1, u + epsU), as hEvaluateVertex clamps. Both
		// caches are fixed-size stack storage (45 u entries and 135 alpha entries), so a build allocates no heap.
		SKKBExhaustShapeDetail::FUTerms UTerms[(SegU + 1) * 3];
		for (int32 IU = 0; IU <= SegU; ++IU)
		{
			const double U = static_cast<double>(IU) / SegU;
			UTerms[IU * 3 + 0] = SKKBExhaustShapeDetail::MakeUTerms(Piece,
				FMath::Max(0.0, U - SKKBExhaustShapeDetail::EpsU));
			UTerms[IU * 3 + 1] = SKKBExhaustShapeDetail::MakeUTerms(Piece, U);
			UTerms[IU * 3 + 2] = SKKBExhaustShapeDetail::MakeUTerms(Piece,
				FMath::Min(1.0, U + SKKBExhaustShapeDetail::EpsU));
		}

		// The alpha-only cache: index 0 = alpha - epsA, 1 = alpha, 2 = alpha + epsA (the source does not clamp alpha).
		SKKBExhaustShapeDetail::FAlphaTerms AlphaTerms[(SegAlpha + 1) * 3];
		for (int32 IA = 0; IA <= SegAlpha; ++IA)
		{
			const double Alpha = (static_cast<double>(IA) / SegAlpha) * SKKBExhaustShapeDetail::TwoPi;
			AlphaTerms[IA * 3 + 0] = SKKBExhaustShapeDetail::MakeAlphaTerms(Piece,
				Alpha - SKKBExhaustShapeDetail::EpsA);
			AlphaTerms[IA * 3 + 1] = SKKBExhaustShapeDetail::MakeAlphaTerms(Piece, Alpha);
			AlphaTerms[IA * 3 + 2] = SKKBExhaustShapeDetail::MakeAlphaTerms(Piece,
				Alpha + SKKBExhaustShapeDetail::EpsA);
		}

		for (int32 IU = 0; IU <= SegU; ++IU)
		{
			const double U = static_cast<double>(IU) / SegU;
			for (int32 IA = 0; IA <= SegAlpha; ++IA)
			{
				const double AlphaNorm = static_cast<double>(IA) / SegAlpha;
				const double Alpha = AlphaNorm * SKKBExhaustShapeDetail::TwoPi;
				const SKKBExhaustShapeDetail::FUTerms& U0 = UTerms[IU * 3 + 1];
				const SKKBExhaustShapeDetail::FAlphaTerms& A0 = AlphaTerms[IA * 3 + 1];

				double Thickness = 0.0;
				double Spike = 0.0;
				double Displacement = 0.0;
				double DummyThickness = 0.0;
				double DummySpike = 0.0;
				double DummyDisplacement = 0.0;
				const FVector3d P0 = SKKBExhaustShapeDetail::CombineSurface(Piece, U0, A0, Thickness, Spike, Displacement);
				const FVector3d PU1 = SKKBExhaustShapeDetail::CombineSurface(Piece, UTerms[IU * 3 + 2], A0,
					DummyThickness, DummySpike, DummyDisplacement);
				const FVector3d PU0 = SKKBExhaustShapeDetail::CombineSurface(Piece, UTerms[IU * 3 + 0], A0,
					DummyThickness, DummySpike, DummyDisplacement);
				const FVector3d PA1 = SKKBExhaustShapeDetail::CombineSurface(Piece, U0, AlphaTerms[IA * 3 + 2],
					DummyThickness, DummySpike, DummyDisplacement);
				const FVector3d PA0 = SKKBExhaustShapeDetail::CombineSurface(Piece, U0, AlphaTerms[IA * 3 + 0],
					DummyThickness, DummySpike, DummyDisplacement);

				const FVector3d DU = PU1 - PU0;
				const FVector3d DA = PA1 - PA0;
				// Both the skirt pieces and the central clump (with aC = -alpha) share cross(dA, dU) as their normal.
				const FVector3d NRaw = FVector3d::CrossProduct(DA, DU);
				const double NLen = NRaw.Size();
				const FVector3d Normal = NLen > 1e-5
					? NRaw / NLen
					: FVector3d(P0.X, P0.Y, -0.25).GetSafeNormal();

				// The prototype's mesh positions are relative to the nozzle exit: the surface plus AnchorDz along
				// the exhaust axis. The normal is mapped with the same axes, unit scale.
				const FVector3d PositionP(P0.X, P0.Y, P0.Z + Piece.AnchorDz);
				Out.Positions.Add(ToUe(PositionP, UnitsToCm));
				Out.Normals.Add(ToUe(Normal, 1.0));
				Out.UV0.Add(FVector2D(U, A0.CosAlpha));
				Out.UV1.Add(FVector2D(Alpha, Thickness));
				Out.UV2.Add(FVector2D(Spike, Displacement));
				Out.UV3.Add(FVector2D(BoostPositionHue(PositionP), 0.0));
			}
		}
	}

	const TArray<int32>& GetPieceTriangles()
	{
		static const TArray<int32> Triangles = []()
		{
			// createSkirtManifoldGeometry()'s (a, b, c, b, d, c) winding (candidateH.js:82-91). The axis map has
			// determinant -1, so this order already faces outward under UE's own face rule.
			TArray<int32> Out;
			const int32 Stride = SegAlpha + 1;
			Out.Reserve(SegU * SegAlpha * 6);
			for (int32 IU = 0; IU < SegU; ++IU)
			{
				for (int32 IA = 0; IA < SegAlpha; ++IA)
				{
					const int32 A = IU * Stride + IA;
					const int32 B = A + 1;
					const int32 C = (IU + 1) * Stride + IA;
					const int32 D = C + 1;
					Out.Add(A);
					Out.Add(B);
					Out.Add(C);
					Out.Add(B);
					Out.Add(D);
					Out.Add(C);
				}
			}
			return Out;
		}();
		return Triangles;
	}

	void BuildRootGlow(const FSKKBExhaustFrame& Frame, const float UnitsToCm, FSKKBExhaustMeshData& Out)
	{
		// THREE.SphereGeometry(0.5, 24, 16): 17 rows x 25 columns.
		constexpr int32 WidthSegments = 24;
		constexpr int32 HeightSegments = 16;
		constexpr double Radius = 0.5;
		const double Width = Frame.RootGlowWidth;
		const double Depth = Frame.RootGlowDepth;
		const double Dz = Frame.RootGlowDz;

		Out.Positions.Reset((WidthSegments + 1) * (HeightSegments + 1));
		Out.Normals.Reset((WidthSegments + 1) * (HeightSegments + 1));
		Out.UV0.Reset((WidthSegments + 1) * (HeightSegments + 1));
		Out.UV1.Reset((WidthSegments + 1) * (HeightSegments + 1));
		Out.UV2.Reset((WidthSegments + 1) * (HeightSegments + 1));

		for (int32 IY = 0; IY <= HeightSegments; ++IY)
		{
			const double V = static_cast<double>(IY) / HeightSegments;
			const double Theta = V * UE_DOUBLE_PI;
			for (int32 IX = 0; IX <= WidthSegments; ++IX)
			{
				const double U = static_cast<double>(IX) / WidthSegments;
				const double Phi = U * UE_DOUBLE_PI * 2.0;
				const double X = -Radius * FMath::Cos(Phi) * FMath::Sin(Theta);
				const double Y = Radius * FMath::Cos(Theta);
				const double Z = Radius * FMath::Sin(Phi) * FMath::Sin(Theta);

				// The sphere's own normal (SphereGeometry normalizes the vertex), scaled by the mesh's (Width,
				// Width, Depth) and carried to UE by the inverse transpose, as the prototype's normalMatrix does.
				// A hidden frame has Width = Depth = 0, where the inverse transpose is undefined: fall back to the
				// unit sphere's own normals so the mesh stays finite (the component may build on a hidden frame).
				const FVector3d LocalNormal = FVector3d(X, Y, Z).GetSafeNormal();
				FVector3d ScaledNormal = LocalNormal;
				if (Width > 0.0 && Depth > 0.0)
				{
					ScaledNormal = FVector3d(LocalNormal.X / Width, LocalNormal.Y / Width, LocalNormal.Z / Depth);
					ScaledNormal.Normalize();
				}

				// Scaled (Width, Width, Depth) in P, with the mesh's RootGlowDz from the nozzle exit.
				const FVector3d PositionP(X * Width, Y * Width, Z * Depth + Dz);
				Out.Positions.Add(ToUe(PositionP, UnitsToCm));
				Out.Normals.Add(ToUe(ScaledNormal, 1.0));
				// UV0.x is the unscaled local z, which the root-glow material's aft fade reads.
				Out.UV0.Add(FVector2D(Z, 0.0));
				Out.UV1.Add(FVector2D::ZeroVector);
				Out.UV2.Add(FVector2D::ZeroVector);
			}
		}
	}

	const TArray<int32>& GetRootGlowTriangles()
	{
		static const TArray<int32> Triangles = []()
		{
			// SphereGeometry's own order for phiStart 0 / phiLength 2 pi / thetaStart 0 / thetaLength pi: the top
			// row has only (b, c, d) and the bottom row only (a, b, d).
			constexpr int32 WidthSegments = 24;
			constexpr int32 HeightSegments = 16;
			const int32 Stride = WidthSegments + 1;
			TArray<int32> Out;
			Out.Reserve(WidthSegments * ((HeightSegments - 1) * 2 + 2) * 3);
			for (int32 IY = 0; IY < HeightSegments; ++IY)
			{
				for (int32 IX = 0; IX < WidthSegments; ++IX)
				{
					const int32 A = IY * Stride + IX + 1;
					const int32 B = IY * Stride + IX;
					const int32 C = (IY + 1) * Stride + IX;
					const int32 D = (IY + 1) * Stride + IX + 1;
					if (IY != 0)
					{
						Out.Add(A);
						Out.Add(B);
						Out.Add(D);
					}
					if (IY != HeightSegments - 1)
					{
						Out.Add(B);
						Out.Add(C);
						Out.Add(D);
					}
				}
			}
			return Out;
		}();
		return Triangles;
	}

	float MaxSparkleSizeP(const USKKBShipTuning& /*Tuning*/)
	{
		// rollStep() draws Size = 0.55 + rng() * 0.56 with rng() in [0, 1), so 1.11 is the range's upper bound. A
		// sparkle's quad is a fixed unit plane; Scale does not grow it.
		return 1.11f;
	}
}
