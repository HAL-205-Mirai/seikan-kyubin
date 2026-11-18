#include "Expressway/SKKBExpresswayRiderComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "FlightControlMath.h"
#include "FlightControlParams.h"
#include "FlightShipPawn.h"
#include "Ship/SKKBShipReasons.h"

namespace
{
	/** The inputs a ride silences (R4: the player's input only; the carries keep flowing): the afterburner, the
	 *  handbrake and the stick's turn and pitch, so the nose is left to the align bias. */
	constexpr int32 ExpresswayRiderBlockMask =
		static_cast<int32>(EFlightInputMask::Afterburner) | static_cast<int32>(EFlightInputMask::Handbrake)
		| static_cast<int32>(EFlightInputMask::Turn) | static_cast<int32>(EFlightInputMask::Pitch);

	/** The rate a side exit's flow and slide fades follow their curve at, m/s^2: high enough that the ship flies the
	 *  curve itself rather than lagging behind it. */
	constexpr float ExpresswaySideFadeRateMs2 = 10000.f;

	/** The expressway's numbers, or the class defaults when it has no tuning asset and no owner. */
	const USKKBExpresswayTuning& ExpresswayRiderTuningOf(const ASKKBExpressway* Expressway)
	{
		return Expressway ? Expressway->GetTuning() : *GetDefault<USKKBExpresswayTuning>();
	}
}

namespace SKKBExpresswayMath
{
	ESKKBExpresswayRide NextRide(ESKKBExpresswayRide Current, const FProbe& Probe,
		bool bApproaching, bool bHit, bool bReentryLocked)
	{
		switch (Current)
		{
		case ESKKBExpresswayRide::Free:
			if (Probe.bInRegion && bApproaching)
			{
				return Probe.bInCorridor && !bReentryLocked
					? ESKKBExpresswayRide::Riding : ESKKBExpresswayRide::Captured;
			}
			return ESKKBExpresswayRide::Free;
		case ESKKBExpresswayRide::Captured:
			if (Probe.bInCorridor && !bReentryLocked)
			{
				return ESKKBExpresswayRide::Riding;
			}
			return Probe.bInRegion ? ESKKBExpresswayRide::Captured : ESKKBExpresswayRide::Free;
		case ESKKBExpresswayRide::Riding:
			if (bHit)
			{
				return ESKKBExpresswayRide::Captured;
			}
			if (Probe.AlongCm < 0.0 || Probe.AlongCm > Probe.LengthCm)
			{
				return ESKKBExpresswayRide::GateCooldown;
			}
			return Probe.bInCorridor ? ESKKBExpresswayRide::Riding : ESKKBExpresswayRide::Captured;
		case ESKKBExpresswayRide::GateCooldown:
			return Probe.bInRegion ? ESKKBExpresswayRide::GateCooldown : ESKKBExpresswayRide::Free;
		}
		return ESKKBExpresswayRide::Free;
	}
}

USKKBExpresswayRiderComponent::USKKBExpresswayRiderComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void USKKBExpresswayRiderComponent::BeginPlay()
{
	Super::BeginPlay();

	// The ship's tick reads the flight velocity and the frame's levers, so it runs after this component's.
	if (AActor* Actor = GetOwner())
	{
		Actor->PrimaryActorTick.AddPrerequisite(this, PrimaryComponentTick);
	}

	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->OnContact.AddDynamic(this, &USKKBExpresswayRiderComponent::HandleContact);
		Ship->OnAfterburnerChanged.AddDynamic(this, &USKKBExpresswayRiderComponent::HandleAfterburnerChanged);
	}
}

void USKKBExpresswayRiderComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->OnContact.RemoveDynamic(this, &USKKBExpresswayRiderComponent::HandleContact);
		Ship->OnAfterburnerChanged.RemoveDynamic(this, &USKKBExpresswayRiderComponent::HandleAfterburnerChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void USKKBExpresswayRiderComponent::HandleContact(const FFlightContactEvent& Contact)
{
	NotifyHit();
}

void USKKBExpresswayRiderComponent::HandleAfterburnerChanged(bool bLit)
{
	bAfterburnerLit = bLit;
}

void USKKBExpresswayRiderComponent::NotifyHit()
{
	bHitLatched = true;
}

void USKKBExpresswayRiderComponent::ResetRide()
{
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->ClearCarryVelocity(SKKBShipReasons::ExpresswayFlow);
		Ship->ClearCarryVelocity(SKKBShipReasons::ExpresswayPull);
		Ship->ClearCarryVelocity(SKKBShipReasons::ExpresswayStrafe);
		Ship->ClearSpeedOverride(SKKBShipReasons::ExpresswayHit);
		Ship->ClearSteerBias(SKKBShipReasons::ExpresswayAlign);
		Ship->UnblockInput(SKKBShipReasons::Expressway);
	}

	Ride = ESKKBExpresswayRide::Free;
	Flow = ESKKBExpresswayFlow::None;
	Owner = nullptr;
	bReentryLocked = false;
	bRecovering = false;
	bHitLatched = false;
	RecoveryHalfLifeS = 0.0;
	FadeGateExitDecelMs2 = 0.0;
	FadeHitRecoveryHalfLifeS = 0.0;
	FadeStrafeAccelMs2 = -1.0;
	SideFadeShape = SKKBExpresswayMath::FShape();
	bSideFade = false;
	SideFadeStartS = 0.0;
	SideFadeDurationS = 0.0;
	SideFadeFlowMs = FVector::ZeroVector;
	SideFadeStrafeMs = FVector::ZeroVector;
	bSideSlideHeld = false;
	SideSlideEaseStartS = 0.0;
}

double USKKBExpresswayRiderComponent::HitHalfLifeSeconds() const
{
	// R9: the half-life the recovery uses is recorded when the hit lands; an owner change never alters a running recovery.
	if (const ASKKBExpressway* Expressway = Owner.Get())
	{
		return Expressway->GetTuning().HitRecoveryHalfLifeS;
	}
	if (Flow == ESKKBExpresswayFlow::GateFade || Flow == ESKKBExpresswayFlow::SideFade || bSideFade)
	{
		return FadeHitRecoveryHalfLifeS;
	}
	return GetDefault<USKKBExpresswayTuning>()->HitRecoveryHalfLifeS;
}

void USKKBExpresswayRiderComponent::ApplyOutput(const FSKKBExpresswayOutput& Output)
{
	AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner());
	if (!Ship)
	{
		return;
	}

	if (Output.Flow.bActive)
	{
		Ship->SetCarryVelocity(SKKBShipReasons::ExpresswayFlow, Output.Flow.TargetMs, Output.Flow.RateMs2);
	}
	else
	{
		Ship->ClearCarryVelocity(SKKBShipReasons::ExpresswayFlow);
	}

	if (Output.Pull.bActive)
	{
		Ship->SetCarryVelocity(SKKBShipReasons::ExpresswayPull, Output.Pull.TargetMs, Output.Pull.RateMs2);
	}
	else
	{
		Ship->ClearCarryVelocity(SKKBShipReasons::ExpresswayPull);
	}

	if (Output.Strafe.bActive)
	{
		Ship->SetCarryVelocity(SKKBShipReasons::ExpresswayStrafe, Output.Strafe.TargetMs, Output.Strafe.RateMs2);
	}
	else
	{
		Ship->ClearCarryVelocity(SKKBShipReasons::ExpresswayStrafe);
	}

	if (Output.Align.bActive)
	{
		Ship->SetSteerBias(SKKBShipReasons::ExpresswayAlign, Output.Align.Turn, Output.Align.Pitch);
	}
	else
	{
		Ship->ClearSteerBias(SKKBShipReasons::ExpresswayAlign);
	}

	if (Output.bHitOverride)
	{
		Ship->SetSpeedOverride(SKKBShipReasons::ExpresswayHit, Output.HitSpeedMs, Output.HitRateMs2);
	}
	else
	{
		Ship->ClearSpeedOverride(SKKBShipReasons::ExpresswayHit);
	}

	if (Output.bBlockInput)
	{
		Ship->BlockInput(SKKBShipReasons::Expressway, ExpresswayRiderBlockMask);
	}
	else
	{
		Ship->UnblockInput(SKKBShipReasons::Expressway);
	}
}

FSKKBExpresswayOutput USKKBExpresswayRiderComponent::StepRide(const FSKKBExpresswaySample& Sample)
{
	FSKKBExpresswayOutput Output;

	// The velocity's boundary: the pawn's body publishes cm/s; every carry and every tuning number is m/s.
	const FVector VelocityMs = Sample.VelocityCmS * 0.01;

	// 1. Release. A destroyed owner clears everything; a living owner that no longer holds the ship releases it, and
	//    its flow fade keeps the snapshot it took when it started.
	if (Owner.IsStale())
	{
		ResetRide();
		return Output;
	}

	const bool bHit = Sample.bHit || bHitLatched;
	bHitLatched = false;

	SKKBExpresswayMath::FProbe Probe;
	bool bHaveOwnerProbe = false;
	if (ASKKBExpressway* Expressway = Owner.Get())
	{
		Probe = SKKBExpresswayMath::Probe(Expressway->GetShape(), Sample.PositionCm);
		bHaveOwnerProbe = true;
		// A degenerate expressway (both gates at one point) has no corridor to hold a ship in: it never owns one, and
		// an owner that becomes degenerate loses the ship.
		if (Probe.LengthCm < 1.0
			|| (!Probe.bInRegion && Ride != ESKKBExpresswayRide::Riding))
		{
			Owner = nullptr;
			Ride = ESKKBExpresswayRide::Free;
			bReentryLocked = false;
			Probe = SKKBExpresswayMath::FProbe();
			bHaveOwnerProbe = false;
		}
	}

	// 2. Scan. With no owner, the first expressway (TActorRange order) whose region holds the ship and which the ship
	//    approaches takes it. A degenerate expressway cannot be one.
	if (!bHaveOwnerProbe)
	{
		if (UWorld* World = GetWorld())
		{
			for (ASKKBExpressway* Expressway : TActorRange<ASKKBExpressway>(World))
			{
				if (!IsValid(Expressway))
				{
					continue;
				}
				const SKKBExpresswayMath::FProbe Candidate =
					SKKBExpresswayMath::Probe(Expressway->GetShape(), Sample.PositionCm);
				if (Candidate.LengthCm < 1.0
					|| !Candidate.bInRegion
					|| !SKKBExpresswayMath::IsApproaching(Candidate, Sample.VelocityCmS))
				{
					continue;
				}
				Owner = Expressway;
				Probe = Candidate;
				bHaveOwnerProbe = true;
				bReentryLocked = false;
				break;
			}
		}
	}

	const bool bApproaching = bHaveOwnerProbe
		&& SKKBExpresswayMath::IsApproaching(Probe, Sample.VelocityCmS);

	// 3. Hit transaction. A hit while riding, while any flow is still running, or while the side exit's slide is
	//    still carried (its hold, its ease, or a leftover strafe carry) absorbs the flow, the pull and the slide:
	//    their velocity stays with the body as own, and a speed override brings it down to the limit at the recorded
	//    half-life. The re-entry locks until the ship leaves the corridor once. Any other hit is ignored.
	if (bHit && (Ride == ESKKBExpresswayRide::Riding || Flow != ESKKBExpresswayFlow::None || bSideFade
		|| Sample.StrafeCarryMs.Size() > 0.5))
	{
		// The absorbed carries are the flow's, the pull's and the slide's; a third-party carry keeps flowing and stays
		// subtracted.
		const FVector RemainingCarryMs =
			Sample.TotalCarryMs - Sample.FlowCarryMs - Sample.PullCarryMs - Sample.StrafeCarryMs;
		const double OwnMs = (VelocityMs - RemainingCarryMs).Size();
		const double HalfLifeS = HitHalfLifeSeconds();

		Flow = ESKKBExpresswayFlow::None;
		bSideFade = false;
		bSideSlideHeld = false;
		bRecovering = true;
		RecoveryHalfLifeS = HalfLifeS;
		Output.bHitOverride = true;
		Output.HitSpeedMs = static_cast<float>(Sample.LimitMs);
		Output.HitRateMs2 = static_cast<float>(
			SKKBExpresswayMath::FadeRateMs2(OwnMs - Sample.LimitMs, RecoveryHalfLifeS));
		bReentryLocked = true;
		Ride = SKKBExpresswayMath::NextRide(Ride, Probe, bApproaching, /*bHit*/true, bReentryLocked);
		Output.bBlockInput = false;
		Output.bAbsorbedHit = true;
		ApplyOutput(Output);
		return Output;
	}

	// 4. State. The lock clears once the ship is outside the owner's corridor.
	const ESKKBExpresswayRide PreviousRide = Ride;
	Ride = SKKBExpresswayMath::NextRide(Ride, Probe, bApproaching, /*bHit*/false, bReentryLocked);
	if (!bHaveOwnerProbe || !Probe.bInCorridor)
	{
		bReentryLocked = false;
	}

	const USKKBExpresswayTuning& Tuning = ExpresswayRiderTuningOf(Owner.Get());
	const bool bFlowFaded = SKKBExpresswayMath::IsFaded(Sample.FlowCarryMs.Size(), 0.0);

	// 5. Flow. Riding sets the flow along the ride direction; leaving it starts one of the two exits' fades (a gate
	//    exit through an end at a constant deceleration, a side exit eased out from its exit speed); a fade keeps its
	//    snapshot, and a new ride replaces it.
	if (Ride == ESKKBExpresswayRide::Riding)
	{
		const int32 Sign = SKKBExpresswayMath::RideSign(Probe.Axis, Sample.VelocityCmS, Sample.Nose);
		Output.Flow.bActive = true;
		Output.Flow.TargetMs = Probe.Axis * (static_cast<double>(Sign) * static_cast<double>(Tuning.FlowTopSpeedMs));
		Output.Flow.RateMs2 = Tuning.FlowAccelMs2;
		Flow = ESKKBExpresswayFlow::Ride;
		// Re-entering the corridor during a side exit's fade ends it: Riding takes over as usual.
		bSideFade = false;
		bSideSlideHeld = false;
		FadeStrafeAccelMs2 = -1.0;
	}
	else if (PreviousRide == ESKKBExpresswayRide::Riding && Ride == ESKKBExpresswayRide::GateCooldown)
	{
		FadeGateExitDecelMs2 = static_cast<double>(Tuning.GateExitDecelMs2);
		FadeHitRecoveryHalfLifeS = static_cast<double>(Tuning.HitRecoveryHalfLifeS);
		Flow = ESKKBExpresswayFlow::GateFade;
		bSideFade = false;
		bSideSlideHeld = false;
		if (FadeGateExitDecelMs2 <= 0.0 || bFlowFaded)
		{
			// R5: no deceleration means no fade; the ship keeps its velocity and slows by its own law.
			Flow = ESKKBExpresswayFlow::None;
		}
		else
		{
			Output.Flow.bActive = true;
			Output.Flow.TargetMs = FVector::ZeroVector;
			Output.Flow.RateMs2 = static_cast<float>(FadeGateExitDecelMs2);
		}
	}
	else if (PreviousRide == ESKKBExpresswayRide::Riding)
	{
		// A side exit: the flow eases from the carry it had at the exit, and the slide's exit behaviour starts at the
		// same moment (step 8). Both keep the exiting expressway's numbers and region, so they survive an owner
		// release in the usual full-stick exit.
		const ASKKBExpressway* Exiting = Owner.Get();
		FadeGateExitDecelMs2 = static_cast<double>(Tuning.GateExitDecelMs2);
		FadeHitRecoveryHalfLifeS = static_cast<double>(Tuning.HitRecoveryHalfLifeS);
		FadeStrafeAccelMs2 = static_cast<double>(Tuning.StrafeAccelMs2);
		SideFadeShape = Exiting ? Exiting->GetShape() : SKKBExpresswayMath::FShape();
		bSideFade = true;
		SideFadeStartS = Sample.TimeS;
		SideFadeDurationS = static_cast<double>(Tuning.SideExitFadeS);
		SideFadeFlowMs = Sample.FlowCarryMs;
		SideFadeStrafeMs = Sample.StrafeCarryMs;
		if (SideFadeDurationS > 0.0)
		{
			// The slide holds while the ship is in the exited region, up to the fade's duration.
			bSideSlideHeld = true;
		}
		else
		{
			// A zero fade has no hold either: the slide starts its own ease at once.
			bSideSlideHeld = false;
			SideSlideEaseStartS = Sample.TimeS;
		}
		Flow = ESKKBExpresswayFlow::SideFade;
		if (!(SideFadeDurationS > 0.0) || bFlowFaded)
		{
			// No fade absorbs the flow at once, like R5's gate case.
			Flow = ESKKBExpresswayFlow::None;
		}
		else
		{
			Output.Flow.bActive = true;
			Output.Flow.TargetMs = SideFadeFlowMs;
			Output.Flow.RateMs2 = ExpresswaySideFadeRateMs2;
		}
	}
	else if (Flow == ESKKBExpresswayFlow::GateFade)
	{
		if (FadeGateExitDecelMs2 <= 0.0 || bFlowFaded)
		{
			Flow = ESKKBExpresswayFlow::None;
		}
		else
		{
			Output.Flow.bActive = true;
			Output.Flow.TargetMs = FVector::ZeroVector;
			Output.Flow.RateMs2 = static_cast<float>(FadeGateExitDecelMs2);
		}
	}
	else if (Flow == ESKKBExpresswayFlow::SideFade)
	{
		const double ElapsedS = Sample.TimeS - SideFadeStartS;
		if (ElapsedS >= SideFadeDurationS || bFlowFaded)
		{
			Flow = ESKKBExpresswayFlow::None;
		}
		else
		{
			Output.Flow.bActive = true;
			Output.Flow.TargetMs = SideFadeFlowMs *
				SKKBExpresswayMath::EaseOutSpeed(1.0, ElapsedS, SideFadeDurationS);
			Output.Flow.RateMs2 = ExpresswaySideFadeRateMs2;
		}
	}
	else
	{
		Flow = ESKKBExpresswayFlow::None;
	}

	// 6. Align. While riding, the flow pushes the stick toward its own direction (R13: riding only; the hit
	//    transaction returns above with the order inactive, and every other state clears it).
	if (Ride == ESKKBExpresswayRide::Riding && Tuning.AlignAssist > 0.f)
	{
		const int32 Sign = SKKBExpresswayMath::RideSign(Probe.Axis, Sample.VelocityCmS, Sample.Nose);
		const FVector2D Bias = SKKBExpresswayMath::AlignBias(Sample.Nose,
			Probe.Axis * static_cast<double>(Sign),
			static_cast<double>(Tuning.AlignAssist), static_cast<double>(Tuning.AlignFullErrorDeg));
		Output.Align.bActive = true;
		Output.Align.Turn = static_cast<float>(Bias.X);
		Output.Align.Pitch = static_cast<float>(Bias.Y);
	}

	// 7. Pull. The owner pulls while the ship is captured or riding and approaching (R7: even while re-entry is
	//    locked); otherwise a leftover pull carry runs down to zero.
	if (bHaveOwnerProbe
		&& (Ride == ESKKBExpresswayRide::Captured || Ride == ESKKBExpresswayRide::Riding)
		&& bApproaching)
	{
		Output.Pull.bActive = true;
		Output.Pull.TargetMs = SKKBExpresswayMath::PullTargetMs(Probe, Sample.VelocityCmS,
			Tuning.CenteringTimeS, Tuning.CenteringLeadS, Tuning.MaxPullSpeedMs);
		Output.Pull.RateMs2 = static_cast<float>(
			static_cast<double>(Tuning.MaxPullAccelMs2) *
			SKKBExpresswayMath::PullStrength(Tuning.GetPullCurve(), Probe.Depth));
	}
	else if (Sample.PullCarryMs.Size() > 0.5)
	{
		Output.Pull.bActive = true;
		Output.Pull.TargetMs = FVector::ZeroVector;
		Output.Pull.RateMs2 = Tuning.MaxPullAccelMs2;
	}

	// 8. Strafe. Riding slides the ship across the flow by the stick: the flow's direction picks the lateral axes, and
	//    the unblocked stick picks the side and the amount. A side exit holds the slide while the ship is in the
	//    exited expressway's region (up to the fade's duration), then eases it out at a duration chosen so its peak
	//    deceleration is the exiting expressway's slide acceleration.
	if (Ride == ESKKBExpresswayRide::Riding)
	{
		const int32 Sign = SKKBExpresswayMath::RideSign(Probe.Axis, Sample.VelocityCmS, Sample.Nose);
		Output.Strafe.bActive = true;
		Output.Strafe.TargetMs = SKKBExpresswayMath::StrafeTargetMs(Probe.Axis * static_cast<double>(Sign),
			Sample.StickTurn, Sample.StickPitch, static_cast<double>(Tuning.StrafeSpeedMs));
		Output.Strafe.RateMs2 = Tuning.StrafeAccelMs2;
	}
	else if (bSideFade)
	{
		const double ElapsedS = Sample.TimeS - SideFadeStartS;
		if (bSideSlideHeld)
		{
			const SKKBExpresswayMath::FProbe ExitProbe = SKKBExpresswayMath::Probe(SideFadeShape, Sample.PositionCm);
			if (ExitProbe.bInRegion && ElapsedS < SideFadeDurationS)
			{
				Output.Strafe.bActive = true;
				Output.Strafe.TargetMs = SideFadeStrafeMs;
				Output.Strafe.RateMs2 = 0.f;
			}
			else
			{
				bSideSlideHeld = false;
				SideSlideEaseStartS = Sample.TimeS;
			}
		}
		if (!bSideSlideHeld)
		{
			// The ease's duration makes its peak deceleration the exiting expressway's slide acceleration: the
			// smoothstep's steepest slope is 1.5 * V0 / Duration.
			const double EaseDurationS = 1.5 * SideFadeStrafeMs.Size() / FMath::Max(FadeStrafeAccelMs2, 1.0);
			const double EaseElapsedS = Sample.TimeS - SideSlideEaseStartS;
			if (EaseElapsedS >= EaseDurationS || Sample.StrafeCarryMs.Size() <= 0.5)
			{
				bSideFade = false;
			}
			else
			{
				Output.Strafe.bActive = true;
				Output.Strafe.TargetMs = SideFadeStrafeMs *
					SKKBExpresswayMath::EaseOutSpeed(1.0, EaseElapsedS, EaseDurationS);
				Output.Strafe.RateMs2 = ExpresswaySideFadeRateMs2;
			}
		}
	}
	else if (Sample.StrafeCarryMs.Size() > 0.5)
	{
		Output.Strafe.bActive = true;
		Output.Strafe.TargetMs = FVector::ZeroVector;
		Output.Strafe.RateMs2 = static_cast<float>(FadeStrafeAccelMs2 >= 0.0
			? FadeStrafeAccelMs2 : static_cast<double>(Tuning.StrafeAccelMs2));
	}

	// 9. Recovery. The override follows the ship's own speed down to the limit at the hit's recorded half-life; once
	//    that is faded it clears and the recovery, and its half-life, are forgotten.
	if (bRecovering)
	{
		const double OwnMs = (VelocityMs - Sample.TotalCarryMs).Size();
		if (SKKBExpresswayMath::IsFaded(OwnMs, Sample.LimitMs))
		{
			bRecovering = false;
			RecoveryHalfLifeS = 0.0;
		}
		else
		{
			Output.bHitOverride = true;
			Output.HitSpeedMs = static_cast<float>(Sample.LimitMs);
			Output.HitRateMs2 = static_cast<float>(
				SKKBExpresswayMath::FadeRateMs2(OwnMs - Sample.LimitMs, RecoveryHalfLifeS));
		}
	}

	// 10. Block: riding silences the afterburner, the handbrake and the stick; everything else leaves the input alone.
	Output.bBlockInput = Ride == ESKKBExpresswayRide::Riding;

	ApplyOutput(Output);
	return Output;
}

void USKKBExpresswayRiderComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner());
	if (!Ship)
	{
		return;
	}

	FSKKBExpresswaySample Sample;
	Sample.TimeS = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Sample.PositionCm = Ship->GetBody() ? Ship->GetBody()->GetComponentLocation() : Ship->GetActorLocation();
	Sample.VelocityCmS = Ship->GetFlightVelocity();
	Sample.Nose = Ship->GetFlightForward();
	// The stick the player pushes, before the ride's block silences the command: the slide follows it.
	float StickTurn = 0.f;
	float StickPitch = 0.f;
	if (Ship->GetUnblockedStick(StickTurn, StickPitch))
	{
		Sample.StickTurn = StickTurn;
		Sample.StickPitch = StickPitch;
	}

	// Both reason carries and the total come from one snapshot, so they belong to the same physics step (V3-M1).
	TMap<FName, FVector> CarryByReasonMs;
	FVector TotalCarryMs = FVector::ZeroVector;
	Ship->GetCarrySnapshot(CarryByReasonMs, TotalCarryMs);
	Sample.FlowCarryMs = CarryByReasonMs.FindRef(SKKBShipReasons::ExpresswayFlow);
	Sample.PullCarryMs = CarryByReasonMs.FindRef(SKKBShipReasons::ExpresswayPull);
	Sample.StrafeCarryMs = CarryByReasonMs.FindRef(SKKBShipReasons::ExpresswayStrafe);
	Sample.TotalCarryMs = TotalCarryMs;

	FFlightControlParams Control;
	Ship->GetEffectiveControlParams(Control);
	Sample.LimitMs = FlightControlMath::SpeedLimit(bAfterburnerLit, Control);

	// The latch stays set for StepRide, which consumes it; the sample's own flag repeats it for this frame.
	Sample.bHit = bHitLatched;

	StepRide(Sample);
}
