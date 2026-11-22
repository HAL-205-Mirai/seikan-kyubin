#include "Ship/SKKBShipTuning.h"

#include "UObject/UnrealType.h"

USKKBShipTuning::USKKBShipTuning()
{
	// The game's numbers, one per line as skkb.Tune prints them. These are the values an asset follows for the
	// fields it leaves unedited; SKKBShipTuningDefaults.spec.cpp pins them, so update its table with any change.
	// Prototype maxSpeed 60 m/s and afterburnerMultiplier 100/60 (100 m/s). Keep the expression: the printed
	// 1.666667f is a few ulps off and would move the afterburner top speed by about 0.00002 m/s.
	Control.TopSpeed = 60.f;
	Control.AfterburnerMultiplier = 100.f / 60.f;
	// The drift's prototype numbers (game.ts ship.driftMinSpeed / driftMaxSpeed / driftBoostAccel / driftBoostSpeed;
	// decision 2 of #3, design 15.1 item 2: the game ship keeps the prototype's drift values).
	Control.DriftMinSpeed = 8.f;
	Control.DriftMaxSpeed = 40.f;
	Control.DriftBoostAccel = 180.f;
	Control.DriftBoostSpeed = 120.f;
	// Speed-keyed framing: measured 16:9 wingspan shares are 15.8% parked, 12.1% cruise, 9.3% burn, 5.5% gate.
	Control.BaseFOV = 100.f;
	Control.AfterburnerFOVBonus = 11.27f; // used only by the spring-arm fallback while the framing curve is on
	Control.MaxVisualRoll = 60.f; // prototype visualRollMax
	Control.bChaseCamera = true;
	Control.ArmLength = 11.f;
	Control.CameraHeight = 2.75f;
	Control.bCameraFramingCurve = true;
	Control.ArmLengthCruise = 12.f;
	Control.FOVCruise = 110.f;
	Control.ArmLengthBurn = 13.f;
	Control.FOVBurn = 120.f;
	Control.ArmLengthGate = 14.f;
	Control.FOVGate = 140.f;
	Control.CameraFramingGateSpeedMs = 432.f;
	Control.CameraBaseTiltDeg = 12.6f;
	Control.CameraSpeedTiltDeg = 2.2f;
	Control.bCameraFollowInShipFrame = true;
	Control.CameraLagSpeed = 10.f;
	// The free look orbits the ship freely, over the top too (#52: the leader asked for a smooth 360 degree look on the
	// mouse and the pad; the prototype stopped at 170 and 80).
	Control.FreeLookYawLimit = 180.f;
	Control.FreeLookPitchLimit = 180.f;
	// Ship-frame inertia and a slowly building, quickly releasing look-ahead shape the turn's swing.
	Control.CameraPositionDamping = 0.6f;
	Control.CameraLookLagSpeed = 10.f;
	Control.CameraLookDamping = 0.6f;
	Control.CameraLookMaxOffsetDeg = 12.f;
	Control.bCameraLookLeads = true; // ignored while look-ahead is enabled
	Control.CameraLookAheadSec = 0.28f;
	Control.CameraLookAheadBuildRate = 3.f;
	Control.CameraLookAheadReleaseRate = 10.f;
	Control.bCameraLookAheadFromVelocity = true;
	// Reduce shake for the closer view.
	Control.CameraShakeAmplitude = 0.0125f;
	Control.CameraBurnShakeAmplitude = 0.021f;
	// The prototype's wing tip trails (game.ts trail), except that the prototype's hard stop at 40 m/s is a fade from 60 to
	// 20, so a slowing ship leaves no flat cut and a drift's 40 m/s shows a fainter trail.
	TrailMinSpeedMs = 20.f;
	TrailFullSpeedMs = 60.f;
	TrailFollowRate = 10.f;
	TrailLifetimeS = 0.8f;
	TrailMaxLengthM = 20.f;
	TrailJumpResetM = 40.f;
	TrailStartWidthM = 0.06f;
	TrailEndWidthM = 0.45f;
	TrailAlpha = 0.3f;
	// The prototype's speed lines (game.ts speedDust; speedDust.ts caps the flow at driftBoostSpeed x 1.5). Its 320 lines
	// stay in view for good. These live 0.6 s (the leader's proposal: 0.4-0.8 s) and show for about half of that, and
	// about a third of the box they start in is in view: 320 / 0.6 / 0.5 / 0.3 is about 3500 a second to see as many.
	// Drawn sharp, that many proved too dense in flight; the leader picked 2000 on PR #40, and 40 m/s, so straight cruise
	// at the top speed already shows a third of them.
	// The prototype draws one-pixel lines. So does M_SpeedDust, inside a sprite that stays over a pixel wide out to where
	// the lines fade: 15 cm is about 1.5 pixels at 30 m, 1280 wide at the game's 128 degree view.
	DustMinSpeedMs = 40.f;
	DustMaxFlowMs = 180.f;
	DustFollowRate = 6.f;
	DustMaxPerSecond = 2000.f;
	DustLifetimeS = 0.6f;
	DustNearM = 4.f;
	DustFarM = 55.f;
	DustStreakS = 0.045f;
	DustLineWidthM = 0.15f;
	DustAlpha = 0.5f;
	DustWhiteness = 1.f;
	// The scout model's motion and glow (#51): start values, judged in PIE.
	WingSwingMaxDeg = 8.f;
	// The swing gain is measured: a PIE probe (#51) measured a pitch-up turn window (0.5 s in to 1.5 s, the soft
	// pitch limit not reached before it) with a median up acceleration of 48.9 m/s^2, so 6 / 48.9 = 0.1227, rounded
	// to 0.12.
	WingSwingGainDegPerMs2 = 0.12f;
	WingSwingFrequencyHz = 2.f;
	WingSwingDampingRatio = 0.4f;
	DishYawSpeedDegS = 45.f;
	DishPitchMinDeg = 0.f;
	DishPitchMaxDeg = 40.f;
	DishPitchPeriodS = 4.f;
	GlowThrusterIntensity = 4.f;
	GlowNoseLensIntensity = 2.f;
	GlowCanopyIntensity = 1.f;
	GlowFeedBallIntensity = 2.f;
	// The engine exhaust (#74): start values, judged in PIE.
	ExhaustRiseS = 0.08f;
	ExhaustFallS = 0.25f;
	ExhaustPlumeFallS = 1.f;
	ExhaustNozzleIdleIntensity = 0.5f;
	ExhaustNozzleRiseS = 0.25f;
	ExhaustNozzleFallS = 1.2f;
	ExhaustNozzleBurnerIntensity = 8.f;
	ExhaustHaloShare = 0.35f;
	ExhaustHaloSizeM = 1.2f;
	ExhaustHazeStrength = 0.15f;
	ExhaustHazeBurnerStrength = 0.3f;
	ExhaustHazeLengthM = 1.8f;
	ExhaustHazeBurnerLengthM = 3.5f;
	ExhaustHazeWidthM = 0.8f;
	ExhaustHazeBurnerWidthM = 1.f;
	ExhaustMotesPerSecond = 300.f;
	ExhaustMotesBurnerPerSecond = 700.f;
	ExhaustMoteLifetimeS = 0.8f;
	ExhaustMoteEjectSpeedMs = 6.f;
	ExhaustMoteSpreadMs = 1.5f;
	ExhaustMoteSizeM = 0.08f;
	ExhaustMoteInheritShare = 0.9f;
	// The blue-violet plume the user chose in PIE: about one ship length at full thrust, two at full burner.
	ExhaustPlumeLengthM = 3.f;
	ExhaustPlumeBurnerLengthM = 6.f;
	ExhaustPlumeIntensity = 1.75f;
	ExhaustPlumeBurnerIntensity = 2.5f;
	ExhaustPlumeWidthM = 0.42f;
	ExhaustPlumeGlowShare = 0.35f;
	ExhaustPlumeGlowWidthScale = 2.4f;
	ExhaustPlumeGlowLengthScale = 0.9f;
	// The scout model's bounds are scaled to a 2.6 m radius; its nose is +Y, turned onto +X.
	ModelRadiusM = 2.6f;
	ModelYawDeg = -90.f;
	// Prototype ship.radius: the collision sphere's radius, which is also its centre's height above the hull.
	CollisionRadiusM = 1.f;
	NormalizeGroundClearance();
}

uint32 USKKBShipTuning::GetEditVersion() const
{
	return EditVersion;
}

void USKKBShipTuning::NotifyEdited()
{
	NormalizeGroundClearance();
	++EditVersion;
}

void USKKBShipTuning::PostLoad()
{
	Super::PostLoad();
	NormalizeGroundClearance();
}

#if WITH_EDITOR
void USKKBShipTuning::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	// Normalize and count the edit before the base broadcast, so observers see the corrected clearance and version.
	NotifyEdited();
	Super::PostEditChangeProperty(PropertyChangedEvent);
}

void USKKBShipTuning::PostEditUndo()
{
	// The base calls PostEditChange(), which dispatches to PostEditChangeProperty and counts the undo as one edit;
	// calling NotifyEdited here as well would count it twice.
	Super::PostEditUndo();
}
#endif

void USKKBShipTuning::NormalizeGroundClearance()
{
	Body.GroundClearance = CollisionRadiusM;
}

namespace
{
	/** A number the way skkb.Tune prints it: 70, 121.28, 1.666667, -0.5. */
	FString FormatTuningNumber(const double Value, const bool bIsFloat)
	{
		double Normalized = Value;
		if (FMath::RoundToDouble(Normalized * 1.0e6) == 0.0)
		{
			Normalized = 0.0; // no negative zero, and nothing smaller than the printed precision
		}

		if (Normalized == FMath::TruncToDouble(Normalized))
		{
			return FString::Printf(TEXT("%.0f"), Normalized);
		}

		// At most six decimals. Take the shortest that reads back as the value, so a float such as 121.28 prints
		// 121.28 and not the 121.279999 its binary form really holds; a value needing all six (100/60) keeps them.
		FString Text;
		for (int32 Decimals = 1; Decimals <= 6; ++Decimals)
		{
			const FString Candidate = FString::Printf(TEXT("%.*f"), Decimals, Normalized);
			double Parsed = 0.0;
			LexTryParseString(Parsed, *Candidate);
			const bool bSame = bIsFloat
				? static_cast<float>(Parsed) == static_cast<float>(Normalized)
				: Parsed == Normalized;
			if (bSame)
			{
				Text = Candidate;
				break;
			}
		}
		if (Text.IsEmpty())
		{
			Text = FString::Printf(TEXT("%.6f"), Normalized);
		}
		while (Text.EndsWith(TEXT("0")))
		{
			Text.LeftChopInline(1);
		}
		if (Text.EndsWith(TEXT(".")))
		{
			Text.LeftChopInline(1);
		}
		return Text;
	}
}

FString SKKBShipTuningConsole::FormatLine(const FString& Path, const FProperty& Property, const void* Container)
{
	FString Value;
	if (const FFloatProperty* FloatProperty = CastField<FFloatProperty>(&Property))
	{
		Value = FormatTuningNumber(FloatProperty->GetPropertyValue_InContainer(Container), true);
	}
	else if (const FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(&Property))
	{
		Value = FormatTuningNumber(DoubleProperty->GetPropertyValue_InContainer(Container), false);
	}
	else if (const FIntProperty* IntProperty = CastField<FIntProperty>(&Property))
	{
		Value = FString::FromInt(IntProperty->GetPropertyValue_InContainer(Container));
	}
	else if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(&Property))
	{
		Value = BoolProperty->GetPropertyValue_InContainer(Container) ? TEXT("true") : TEXT("false");
	}

	if (Value.IsEmpty())
	{
		return FString();
	}
	return FString::Printf(TEXT("%s = %s"), *Path, *Value);
}
