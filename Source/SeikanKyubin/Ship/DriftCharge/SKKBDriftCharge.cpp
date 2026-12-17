#include "Ship/DriftCharge/SKKBDriftCharge.h"

#include "FlightCoreMath.h"
#include "Ship/Exhaust/SKKBExhaustMath.h"
#include "Ship/SKKBShipTuning.h"

namespace
{
	constexpr int32 LevelCount = 3;
	/** The HUD's epsilon: charges that land on a level's edge in float count as reached. */
	constexpr float LevelEpsilon = 1e-4f;

	/** Time and frame values are accumulated in floats and doubles: only round-off at a boundary is snapped. */
	constexpr double RoundOff = 1e-6;

	/** state.ts chargeAt: the pattern seed's step per level. */
	constexpr int32 PatternSeedPerLevel = 137;
	constexpr double PatternSeedRange = 997;

	/** state.ts airAt. */
	constexpr int32 AirSeedPerBand = 137;
	constexpr int32 AirSeedRange = 997;
	constexpr double AirSeedScale = 0.137;
	constexpr double AirFirstAngle = 0.24;
	constexpr double AirSweepEasing = 1.25;
	constexpr double AirLightRiseFrames = 3;
	constexpr double AirLightFallScale = 3;
	constexpr double AirFrontBase = 0.91;
	constexpr double AirFrontPulse = 0.09;

	double MoveToward(const double Current, const double Target, const double MaxDelta)
	{
		if (FMath::Abs(Target - Current) <= MaxDelta + RoundOff)
		{
			return Target;
		}
		return Current < Target ? Current + MaxDelta : Current - MaxDelta;
	}

	void StartExplosion(SKKBDriftCharge::FState& State, const int32 Level, const bool bRelease)
	{
		SKKBDriftCharge::FExplosion Explosion;
		Explosion.Level = Level;
		Explosion.bRelease = bRelease;
		Explosion.ClockAtStartS = State.ClockS;
		const double ClockFrames = FMath::FloorToDouble(State.ClockS * SKKBDriftCharge::PrototypeFramesPerSecond);
		Explosion.PatternSeed = static_cast<float>(FMath::Fmod(
			SKKBDriftCharge::PatternBaseSeed + ClockFrames + Level * PatternSeedPerLevel, PatternSeedRange));
		State.Explosion = Explosion;
	}

	void AgeExplosion(SKKBDriftCharge::FState& State, const double DeltaSeconds)
	{
		if (!State.Explosion.IsSet())
		{
			return;
		}
		State.Explosion->AgeS += DeltaSeconds;
		const double AgeFrames = State.Explosion->AgeS * SKKBDriftCharge::PrototypeFramesPerSecond;
		if (AgeFrames >= SKKBDriftCharge::ExplosionEndFrames - RoundOff)
		{
			State.Explosion.Reset();
		}
	}
}

int32 SKKBDriftCharge::LevelOf(const float DriftCharge)
{
	const float Scaled = FMath::Clamp(DriftCharge, 0.f, 1.f) * LevelCount;
	return FMath::Clamp(FMath::FloorToInt32(Scaled + LevelEpsilon), 0, LevelCount);
}

bool SKKBDriftCharge::IsActive(const bool bDrifting, const float Throttle)
{
	return bDrifting && Throttle > 0.f;
}

SKKBDriftCharge::EDriftColour SKKBDriftCharge::ChargeColourOf(const int32 Level)
{
	return static_cast<EDriftColour>(FMath::Clamp(Level, 0, HighestLevel));
}

SKKBDriftCharge::EDriftColour SKKBDriftCharge::ExplosionColourOf(const FExplosion& Explosion)
{
	if (Explosion.bRelease && Explosion.Level == HighestLevel)
	{
		return EDriftColour::Rainbow;
	}
	return static_cast<EDriftColour>(FMath::Clamp(Explosion.Level, LowestLevel, HighestLevel) - LowestLevel);
}

FLinearColor SKKBDriftCharge::TintOf(const EDriftColour Colour, const USKKBShipTuning& Tuning)
{
	switch (Colour)
	{
	case EDriftColour::Blue:
		return Tuning.DriftChargeBlueColour;
	case EDriftColour::Yellow:
		return Tuning.DriftChargeYellowColour;
	case EDriftColour::Red:
		return Tuning.DriftChargeRedColour;
	default:
		return FLinearColor::White;
	}
}

void SKKBDriftCharge::Advance(FState& State, const FInput& Input, const double DeltaSeconds)
{
	const double Delta = DeltaSeconds > 0.0 && FMath::IsFinite(DeltaSeconds) ? DeltaSeconds : 0.0;
	AgeExplosion(State, Delta);

	const int32 Level = LevelOf(Input.DriftCharge);
	const bool bActive = IsActive(Input.bDrifting, Input.Throttle);
	const bool bReleased = Input.ReleaseLevel >= LowestLevel && Input.ReleaseLevel <= HighestLevel;
	const bool bLevelUp = State.bHasPreviousLevel && bActive && Level > State.PreviousLevel;
	const float AlphaBefore = State.Alpha;

	if (bReleased)
	{
		StartExplosion(State, Input.ReleaseLevel, true);
		State.Alpha = 0.f;
	}
	else
	{
		if (bLevelUp)
		{
			StartExplosion(State, Level, false);
		}
		State.Alpha = static_cast<float>(MoveToward(State.Alpha, bActive ? 1.0 : 0.0, Delta / FadeS));
	}

	if (bActive)
	{
		State.ColourLevel = Level;
		State.StoppedAtClockS.Reset();
	}
	else if (!State.StoppedAtClockS.IsSet() && AlphaBefore > 0.f)
	{
		State.StoppedAtClockS = State.ClockS;
	}

	if (State.Alpha <= 0.f)
	{
		State.ClockS = 0.0;
		State.StoppedAtClockS.Reset();
	}
	else if (AlphaBefore > 0.f)
	{
		State.ClockS += Delta;
	}

	State.PreviousLevel = Level;
	State.bHasPreviousLevel = true;
}

float SKKBDriftCharge::RevealOf(const TOptional<FExplosion>& Explosion)
{
	if (!Explosion.IsSet() || Explosion->bRelease)
	{
		return 1.f;
	}
	const double AgeFrames = Explosion->AgeS * PrototypeFramesPerSecond;
	return AgeFrames < RevealStartFrames
		? 0.f
		: static_cast<float>(SKKBExhaustMath::Smoothstep(RevealStartFrames, ExplosionEndFrames, AgeFrames));
}

SKKBDriftCharge::FAir SKKBDriftCharge::AirAt(const double ClockFrames, const double ReleasedFrames, const float Gain)
{
	FAir Air;
	if (!(Gain > 0.f))
	{
		return Air;
	}

	// A band starts every AirIntervalFrames of the clock; none starts after the layer stopped.
	const double LastStartFrame = ReleasedFrames < 0.0 ? ClockFrames : ClockFrames - ReleasedFrames - 1.0;
	for (int32 Index = FMath::FloorToInt32(LastStartFrame / AirIntervalFrames);
		Index >= 0 && Air.BandCount < MaxAirBands; --Index)
	{
		const double Age = ClockFrames - Index * AirIntervalFrames;
		if (Age >= AirLifetimeFrames)
		{
			break;
		}
		const double Life = Age / (AirLifetimeFrames - 1.0);
		FAirBand& Band = Air.Bands[Air.BandCount++];
		Band.Angle = static_cast<float>(AirFirstAngle
			+ (UE_DOUBLE_PI * AirTraverse - AirFirstAngle) * (1.0 - FMath::Pow(1.0 - Life, AirSweepEasing)));
		Band.Light = static_cast<float>(FMath::Min3(1.0, (Age + 1.0) / AirLightRiseFrames, (1.0 - Life) * AirLightFallScale));
		Band.Seed = static_cast<float>(((Index * AirSeedPerBand + AirSeed) % AirSeedRange) * AirSeedScale);
	}

	Air.Gain = Gain;
	Air.Front = static_cast<float>(AirFront * (AirFrontBase + AirFrontPulse * FMath::Cos(2.0 * UE_DOUBLE_PI * ClockFrames / AirIntervalFrames)));
	return Air;
}

float SKKBDriftCharge::LateralSpeedInView(const FVector& VelocityCmS, const FVector& Nose, const FVector& CameraRight)
{
	const FVector ShipRight = (FVector::UpVector ^ Nose).GetSafeNormal();
	return static_cast<float>((VelocityCmS | ShipRight) * (ShipRight | CameraRight) / FlightCoreMath::CmPerMeter);
}

int32 SKKBDriftCharge::SideAfter(const int32 PreviousSide, const float LateralSpeedMs)
{
	return FMath::Abs(LateralSpeedMs) >= MinSideSpeedMs ? (LateralSpeedMs > 0.f ? 1 : -1) : PreviousSide;
}

float SKKBDriftCharge::ShownSideAfter(const float ShownSide, const int32 Side, const bool bVisible, const double DeltaSeconds)
{
	constexpr double LeftToRight = 2.0;
	return bVisible
		? static_cast<float>(MoveToward(ShownSide, Side, FMath::Max(0.0, DeltaSeconds) * LeftToRight / SideSwitchS))
		: static_cast<float>(Side);
}

SKKBDriftCharge::FState SKKBDriftCharge::HeldState(const int32 Level, const double ClockFrames, const int32 ExplosionLevel,
	const double ExplosionFrame, const bool bRelease)
{
	FState State;
	State.Alpha = 1.f;
	State.ClockS = ClockFrames / PrototypeFramesPerSecond;
	State.PreviousLevel = Level;
	State.bHasPreviousLevel = true;
	State.ColourLevel = Level;
	if (ExplosionLevel >= LowestLevel && ExplosionLevel <= HighestLevel)
	{
		StartExplosion(State, ExplosionLevel, bRelease);
		State.Explosion->AgeS = ExplosionFrame / PrototypeFramesPerSecond;
		State.Alpha = bRelease ? 0.f : 1.f;
	}
	return State;
}

SKKBDriftCharge::FExplosionPose SKKBDriftCharge::ExplosionAt(const FExplosion& Explosion, const USKKBShipTuning& Tuning)
{
	const double Frame = FMath::Max(0.0, Explosion.AgeS * PrototypeFramesPerSecond);
	const int32 Level = FMath::Clamp(Explosion.Level, LowestLevel, HighestLevel);

	const double Power = Tuning.DriftChargeExplosionStrength * (ExplosionPowerBase + ExplosionPowerPerLevel * Level);
	const double Decay = FMath::Clamp((ExplosionEndFrames - Frame) / (ExplosionEndFrames - ExplosionReboundFrames), 0.0, 1.0);
	const double Unswollen = FMath::Max(0.0, 1.0 - Frame / ExplosionReboundFrames);
	const double Expansion = 1.0 - Unswollen * Unswollen;
	const double Peak = ExplosionPeakBase + ExplosionPeakPerLevel * Level;

	FExplosionPose Pose;
	Pose.Kick = static_cast<float>(Power * FMath::Sqrt(Decay));
	Pose.Fracture = static_cast<float>(1.0 - Decay);
	Pose.Expansion = static_cast<float>(Expansion);
	Pose.Scale = static_cast<float>(ExplosionRestScale + (Peak - ExplosionRestScale) * Expansion
		+ ExplosionSettleGrowth * (1.0 - Decay * Decay));
	Pose.bCut = Explosion.AgeS <= 0.0;
	Pose.Chips = 1.0 - Decay > RoundOff ? ExplosionChipsBase + ExplosionChipsPerLevel * Level : 0;
	const double Turns = (Explosion.ClockAtStartS + Explosion.AgeS) * PrototypeFramesPerSecond / RainbowPeriodFrames;
	Pose.RainbowPhase = static_cast<float>(Turns - FMath::FloorToDouble(Turns));
	return Pose;
}

SKKBDriftCharge::FShell SKKBDriftCharge::ShellAt(const FState& State)
{
	FShell Shell;
	Shell.Alpha = State.Alpha;
	Shell.Gain = State.Alpha * RevealOf(State.Explosion);
	Shell.Colour = ChargeColourOf(State.ColourLevel);
	Shell.ClockFrames = State.ClockS * PrototypeFramesPerSecond;
	const double Turns = Shell.ClockFrames / RainbowPeriodFrames;
	Shell.RainbowPhase = static_cast<float>(Turns - FMath::FloorToDouble(Turns));
	Shell.ReleasedFrames = State.StoppedAtClockS.IsSet()
		? (State.ClockS - *State.StoppedAtClockS) * PrototypeFramesPerSecond
		: -1.0;
	Shell.Air = AirAt(Shell.ClockFrames, Shell.ReleasedFrames, Shell.Gain);
	return Shell;
}

int32 SKKBDriftCharge::FlashPeriodOf(const double ClockFrames, const float PeriodS)
{
	const double PeriodFrames = FMath::Max(PeriodS, MinHullFlashPeriodS) * PrototypeFramesPerSecond;
	return FMath::FloorToInt32(ClockFrames / PeriodFrames + RoundOff);
}

SKKBDriftCharge::FHullFlash SKKBDriftCharge::HullFlashAt(const FShell& Shell, const TOptional<int32>& LastPeriod, const USKKBShipTuning& Tuning)
{
	FHullFlash Flash;
	const bool bLayerRunning = Shell.Alpha > 0.f && Shell.ReleasedFrames < 0.0;
	if (!bLayerRunning)
	{
		return Flash;
	}
	Flash.Period = FlashPeriodOf(Shell.ClockFrames, Tuning.DriftChargeHullFlashPeriodS);
	if (!LastPeriod.IsSet() || *LastPeriod != *Flash.Period)
	{
		Flash.Strength = Tuning.DriftChargeHullFlashStrength * Shell.Gain;
	}
	Flash.Colour = Shell.Colour;
	Flash.RainbowPhase = Shell.RainbowPhase;
	return Flash;
}

const SKKBDriftCharge::FSphereMeshData& SKKBDriftCharge::GetSphereMesh()
{
	static const FSphereMeshData Mesh = []()
	{
		FSphereMeshData Built;
		const int32 Columns = SphereSegments + 1;
		const int32 VertexCount = Columns * (SphereRings + 1);
		Built.Positions.Reserve(VertexCount);
		Built.Normals.Reserve(VertexCount);
		Built.UV0.Reserve(VertexCount);
		Built.UV1.Reserve(VertexCount);
		Built.Triangles.Reserve(SphereSegments * SphereRings * 6);

		for (int32 Ring = 0; Ring <= SphereRings; ++Ring)
		{
			const double Polar = UE_DOUBLE_PI * Ring / SphereRings;
			for (int32 Segment = 0; Segment <= SphereSegments; ++Segment)
			{
				const double Azimuth = 2.0 * UE_DOUBLE_PI * Segment / SphereSegments;
				const FVector Point(FMath::Sin(Polar) * FMath::Cos(Azimuth), FMath::Sin(Polar) * FMath::Sin(Azimuth), FMath::Cos(Polar));
				Built.Positions.Add(Point);
				Built.Normals.Add(Point);
				// Camera frame X forward, Y right, Z up to the prototype's view space x right, y up, z to the viewer.
				Built.UV0.Add(FVector2D(Point.Y, Point.Z));
				Built.UV1.Add(FVector2D(-Point.X, 0.0));
			}
		}
		for (int32 Ring = 0; Ring < SphereRings; ++Ring)
		{
			for (int32 Segment = 0; Segment < SphereSegments; ++Segment)
			{
				const int32 A = Ring * Columns + Segment;
				const int32 B = A + 1;
				const int32 C = A + Columns;
				const int32 D = C + 1;
				// Measured in PIE: this order is the one a one-sided material draws on the outside of a procedural mesh.
				Built.Triangles.Append({ A, B, C, B, D, C });
			}
		}
		return Built;
	}();
	return Mesh;
}
