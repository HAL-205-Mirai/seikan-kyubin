#include "Ship/SKKBShipTuning.h"

#include "UObject/UnrealType.h"
#include "World/PlanetContactMath.h"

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
	Control.DriftHoldSpeed = 30.f;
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
	// A critically damped ship-frame position spring and a direct look-ahead along the slower of the nose and the path
	// keep turns, drift entries and drift releases free of bounce.
	Control.CameraPositionDamping = 1.f;
	Control.CameraLookLagSpeed = 10.f;
	Control.CameraLookDamping = 1.f;
	Control.CameraLookMaxOffsetDeg = 12.f;
	Control.bCameraLookLeads = true; // ignored while look-ahead is enabled
	Control.CameraLookAheadSec = 0.10f;
	Control.CameraLookAheadBuildRate = 6.f;
	Control.CameraLookAheadReleaseRate = 12.f;
	Control.bCameraLookAheadFromVelocity = false; // ignored with the slower heading
	Control.bCameraLookAheadSlowerHeading = true;
	// A drift shows its slide: the ship slides out across the background, a third of what the spring arm showed.
	Control.CameraDriftSlideLagSec = 0.03f;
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
	GlowThrusterIntensity = 2.f;
	GlowNoseLensIntensity = 2.f;
	GlowCanopyIntensity = 1.f;
	GlowFeedBallIntensity = 2.f;
	// The exhaust flame (#74): the approved three.js Candidate H's numbers from the prototype's params.js. The nozzle
	// glow, the light and the thruster's idle and burner brightness are matched to the approved look in the game view.
	ExhaustThrottleRiseRate = 2.2f;
	ExhaustThrottleFallRate = 1.8f;
	ExhaustBurnerRampS = 0.3f;
	ExhaustWarpFadeS = 0.5f;
	ExhaustWarpCycleS = 1.5f;
	ExhaustWarpMinSpeedMs = 200.f;
	ExhaustRerollHz = 30.f;
	ExhaustLengthFull = 4.72f;
	ExhaustCentralLenMult = 1.32f;
	ExhaustBurnerLenMult = 1.40f;
	ExhaustBurnerFlareMult = 1.16f;
	ExhaustFlareSlope = 0.31f;
	ExhaustNormalFlareMult = 0.75f;
	ExhaustRootThick = 0.50f;
	ExhaustMinTipThick = 0.058f;
	ExhaustShortFrac = 0.40f;
	ExhaustMidFrac = 0.62f;
	ExhaustSpikeBoost = 1.28f;
	ExhaustThickWhiteThresh = 0.37f;
	ExhaustTeethAmp = 0.27f;
	ExhaustEdgeSoftness = 0.20f;
	ExhaustTailOpacity = 0.95f;
	ExhaustIntensity = 1.15f;
	ExhaustRootGlow = 0.80f;
	bExhaustBurnerSparkles = true;
	ExhaustLowEndThrottle = 0.70f;
	ExhaustFullThrottle = 1.00f;
	ExhaustWarpBandFreq = 0.85f;
	ExhaustWarpSaturation = 0.60f;
	// The colour families, sRGB bytes with alpha 255; the golden headers carry the same bytes for the low family only.
	// Never build these with FColor(uint32).
	ExhaustLowCoreColour = FLinearColor(FColor(0xB8, 0xEC, 0xFF, 255));
	ExhaustLowTeethColour = FLinearColor(FColor(0x73, 0xF3, 0xFF, 255));
	ExhaustLowDeepColour = FLinearColor(FColor(0x66, 0xE0, 0xFF, 255));
	ExhaustFullCoreColour = FLinearColor(FColor(0xFF, 0xFF, 0xFF, 255));
	ExhaustFullTeethColour = FLinearColor(FColor(0x26, 0x84, 0xFF, 255));
	ExhaustFullDeepColour = FLinearColor(FColor(0x63, 0xE7, 0xFF, 255));
	ExhaustBurnerCoreColour = FLinearColor(FColor(0xFF, 0xFF, 0xFF, 255));
	ExhaustBurnerTeethColour = FLinearColor(FColor(0xFF, 0xD5, 0x2E, 255));
	ExhaustBurnerDeepColour = FLinearColor(FColor(0xFF, 0x34, 0x3C, 255));
	ExhaustNozzleGlowStrength = 0.21f;
	ExhaustNozzleGlowRadius = 1.3f;
	ExhaustThrusterIdleColour = FLinearColor(FColor(0x22, 0x60, 0x78, 255)); // the prototype's #226078
	ExhaustThrusterIdleIntensity = 0.2f;
	ExhaustThrusterBurnerIntensity = 2.5f;
	ExhaustThrusterPreheatColour = FLinearColor(FColor(0xFF, 0xB6, 0x50, 255)); // amber #FFB650
	ExhaustThrusterPreheatIntensityMin = 0.2f;
	ExhaustThrusterPreheatIntensityMax = 0.6f;
	ExhaustThrusterPreheatPeriodS = 2.f;
	ExhaustLightIntensity = 0.4f;
	ExhaustLightRadius = 9.5f;

	ExhaustTurnBendMaxDeg = 20.f;
	ExhaustTurnBendFullRateDegS = 90.f;
	ExhaustTurnBendLagS = 0.15f;

	// The drift boost's flame colours, sRGB bytes with alpha 255 (the exhaust prototype's boost palette).
	DriftBoostBlueBodyColour = FLinearColor(FColor(0x26, 0x84, 0xFF, 255));
	DriftBoostBlueEdgeColour = FLinearColor(FColor(0x63, 0xE7, 0xFF, 255));
	DriftBoostYellowBodyColour = FLinearColor(FColor(0xFF, 0xD5, 0x2E, 255));
	DriftBoostYellowEdgeColour = FLinearColor(FColor(0xFF, 0x95, 0x1F, 255));
	DriftBoostRedBodyColour = FLinearColor(FColor(0xFF, 0x34, 0x3C, 255));
	DriftBoostRedEdgeColour = FLinearColor(FColor(0xD9, 0x09, 0x42, 255));
	DriftBoostFlashStrength = 1.f;
	DriftBoostBurstScale = 0.6667f;
	DriftBoostBurstPeakS = 0.1667f;
	DriftBoostBurstDecayS = 0.1167f;
	DriftBoostCameraPullbackM = 0.40f;
	DriftBoostRefractionPx = 2.4f;

	// The drift charge's sphere: sRGB bytes with alpha 255 (the drift shell prototype's palette).
	DriftChargeBlueColour = FLinearColor(FColor(0x25, 0x8A, 0xFF, 255));
	DriftChargeYellowColour = FLinearColor(FColor(0xFF, 0xCE, 0x13, 255));
	DriftChargeRedColour = FLinearColor(FColor(0xFF, 0x23, 0x3C, 255));
	DriftChargeShellDiameter = 1.15f;
	DriftChargeAirflowOpacity = 0.22f;
	DriftChargeExplosionStrength = 1.50f;
	DriftChargeIntakeOpacity = 0.45f;
	DriftChargeHullFlashStrength = 0.55f;
	DriftChargeHullFlashPeriodS = 0.10f;

	// The scout model's bounds are scaled to a 2.6 m radius; its nose is +Y, turned onto +X.
	ModelRadiusM = 2.6f;
	ModelYawDeg = -90.f;
	// Prototype ship.radius: the collision sphere's radius, which is also its centre's height above the hull.
	CollisionRadiusM = 1.f;
	// Spec section 5; the cooldown is the user's 1.5 s.
	PlanetBounce = 0.55f;
	PlanetSlideKeep = 0.92f;
	PlanetMinBounceSpeedMs = 2.f;
	PlanetMaxBounceSpeedMs = 10.f;
	PlanetBounceCooldownSeconds = 1.5f;
	NormalizeGroundClearance();
}

PlanetContactMath::FParams USKKBShipTuning::GetPlanetContactParams() const
{
	return { PlanetBounce, PlanetSlideKeep, PlanetMinBounceSpeedMs * 100.0, PlanetMaxBounceSpeedMs * 100.0,
		PlanetBounceCooldownSeconds };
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
