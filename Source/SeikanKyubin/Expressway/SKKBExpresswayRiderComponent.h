#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Expressway/ExpresswayMath.h"
#include "FlightShipEvents.h"
#include "SKKBExpresswayRiderComponent.generated.h"

class ASKKBExpressway;

/**
 * Where the ship is relative to one expressway:
 * - Free: no expressway holds it;
 * - Captured: an expressway's field holds it, but it is not in the corridor (or its re-entry is locked);
 * - Riding: the flow carries it along the corridor;
 * - GateCooldown: it left through a gate, and that expressway ignores it until it leaves the region.
 */
UENUM(BlueprintType)
enum class ESKKBExpresswayRide : uint8
{
	Free,
	Captured,
	Riding,
	GateCooldown
};

/**
 * What the flow is doing this frame: riding along the corridor, or one of the two exits' glides (the released flow
 * speed gliding down to the ship's cap, through a gate or through the side).
 */
UENUM(BlueprintType)
enum class ESKKBExpresswayFlow : uint8
{
	None,
	Ride,
	GateFade,
	SideFade
};

/** One frame's reading of the ship, as StepRide needs it: world centimetres for the position and body velocity, m/s for every carry and the limit. */
struct FSKKBExpresswaySample
{
	FVector PositionCm = FVector::ZeroVector;
	FVector VelocityCmS = FVector::ZeroVector;
	FVector Nose = FVector::ForwardVector;
	/** The player's shaped stick before the ride's input block: + turn right, + nose up. */
	float StickTurn = 0.f;
	float StickPitch = 0.f;
	FVector FlowCarryMs = FVector::ZeroVector;
	FVector PullCarryMs = FVector::ZeroVector;
	FVector StrafeCarryMs = FVector::ZeroVector;
	FVector TotalCarryMs = FVector::ZeroVector;
	double LimitMs = 0.0;
	bool bHit = false;
	/** Game time of the frame, s: the side exit's fade runs on it (0 in hand-made samples that do not set it). */
	double TimeS = 0.0;
};

/** One carry reason's order for the frame: set TargetMs at RateMs2, or clear it when inactive; bRelease clears it with
 *  AFlightShipPawn::ReleaseCarryVelocity at GlideRateMs2 instead. */
struct FSKKBCarryOrder
{
	bool bActive = false;
	FVector TargetMs = FVector::ZeroVector;
	float RateMs2 = 0.f;
	bool bRelease = false;
	float GlideRateMs2 = 0.f;
};

/** The flow's steer bias order for the frame: set Turn and Pitch, or clear it when inactive. */
struct FSKKBSteerOrder
{
	bool bActive = false;
	float Turn = 0.f;
	float Pitch = 0.f;
};

/** The frame's levers, computed before anything is applied to the ship. */
struct FSKKBExpresswayOutput
{
	FSKKBCarryOrder Flow;
	FSKKBCarryOrder Pull;
	FSKKBCarryOrder Strafe;
	FSKKBSteerOrder Align;
	bool bHitOverride = false;
	float HitSpeedMs = 0.f;
	float HitRateMs2 = 0.f;
	bool bBlockInput = false;
	bool bAbsorbedHit = false;
};

namespace SKKBExpresswayMath
{
	/**
	 * The ride's state machine. The probe is the owner's (an empty probe when no expressway owns the ship), and
	 * bApproaching is IsApproaching for it; bReentryLocked is set after a hit until the ship leaves the corridor once.
	 * bCrossedGateOpening says how a Riding ship that is past a gate plane got there (CrossesGateOpening between the
	 * previous and the current sample): through the gate's opening it is a gate exit (GateCooldown); across the wall
	 * first it is a side exit (Captured, the probe is not in the corridor). It is read only for a Riding ship past a
	 * gate plane; the default, a gate exit, is what the current sample alone used to mean.
	 */
	SEIKANKYUBIN_API ESKKBExpresswayRide NextRide(ESKKBExpresswayRide Current, const FProbe& Probe,
		bool bApproaching, bool bHit, bool bReentryLocked, bool bCrossedGateOpening = true);
}

/**
 * The expressway ride on the game ship: each frame it decides whether the ship is free, held by an expressway's field,
 * riding its flow or cooling down after a gate; then it applies the frame's levers to the ship: the flow and the pull
 * as carried velocities, the slide across the flow that the stick asks for, the flow's steer bias that turns the nose
 * toward the flow, the hit recovery as a speed override, and the input block while riding. All the decisions are pure
 * state; StepRide can be called with a hand-made sample, which the specs do.
 *
 * The ride has no tick of its own. The ship's Tick calls it from AFlightShipPawn::OnBeforeCommand, after the stick is
 * read and shaped and before the frame's blocks, biases and carries are read into the command: it sees the stick of the
 * frame it flies in (the first frame's included), the body as the last physics step left it, and every lever it sets
 * flies in that same frame's command.
 */
UCLASS(ClassGroup = (Ship))
class SEIKANKYUBIN_API USKKBExpresswayRiderComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBExpresswayRiderComponent();

	UFUNCTION(BlueprintPure, Category = "Expressway")
	ESKKBExpresswayRide GetRide() const { return Ride; }

	UFUNCTION(BlueprintPure, Category = "Expressway")
	ESKKBExpresswayFlow GetFlow() const { return Flow; }

	UFUNCTION(BlueprintPure, Category = "Expressway")
	ASKKBExpressway* GetExpressway() const { return Owner.Get(); }

	UFUNCTION(BlueprintPure, Category = "Expressway")
	bool IsRecoveringFromHit() const { return bRecovering; }

	/** Clears every lever and the input block, and forgets the owner, the lock, the recovery and its half-life. */
	void ResetRide();

	/** Latches one hit for the next StepRide: the ship's OnContact and its world-boundary contacts call this. */
	void NotifyHit();

	/**
	 * One frame: the state machine, the flow, pull, strafe and align orders, the recovery override and the input
	 * block, applied to the owner ship (Set or Clear each carry reason, set or clear the steer bias and the hit
	 * override, block or unblock). Returns what it applied. StepFromShip builds the sample from the ship; the specs
	 * pass their own.
	 */
	FSKKBExpresswayOutput StepRide(const FSKKBExpresswaySample& Sample);

	/**
	 * One frame from the ship's own state: reads the body, the carries, the limit and the unblocked stick, and steps
	 * the ride. The ship's OnBeforeCommand calls this once per Tick; it is public so the specs can drive the real path
	 * with a hand-set ship.
	 */
	void StepFromShip();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleContact(const FFlightContactEvent& Contact);

	UFUNCTION()
	void HandleAfterburnerChanged(bool bLit);

	/** The ship's OnBeforeCommand: steps the ride on this frame's stick, before the command is built. */
	void HandleBeforeCommand(float DeltaSeconds);

	/** Applies Output's orders to the owner ship; a missing owner ship leaves the state alone. */
	void ApplyOutput(const FSKKBExpresswayOutput& Output);

	/** The half-life a hit's recovery uses: the running fade's recorded one, else the owner's, else the class default. */
	double HitHalfLifeSeconds() const;

	ESKKBExpresswayRide Ride = ESKKBExpresswayRide::Free;
	ESKKBExpresswayFlow Flow = ESKKBExpresswayFlow::None;

	TWeakObjectPtr<ASKKBExpressway> Owner;

	/** The expressway whose flow the ship rode last, kept through its exit fades and the owner's release: a hit's
	 *  re-entry lock belongs to it, not to an expressway that has just captured the ship. */
	TWeakObjectPtr<ASKKBExpressway> FlowSource;

	/** Set by a hit; the ship must leave the owner's corridor once before it may ride again. */
	bool bReentryLocked = false;

	/** True while a hit's speed override runs down to the ship's limit. */
	bool bRecovering = false;

	/** A hit that arrived since the last StepRide. */
	bool bHitLatched = false;

	/** The afterburner state OnAfterburnerChanged last reported: the speed limit's multiplier follows it. */
	bool bAfterburnerLit = false;

	/** The binding on the ship's OnBeforeCommand, removed in EndPlay. */
	FDelegateHandle BeforeCommandHandle;

	/** The last sample's position, cm: the exit decision reads the path from it to the current sample. Forgotten by
	 *  ResetRide, so the first sample after a reset has no path. */
	FVector PreviousPositionCm = FVector::ZeroVector;
	bool bHavePreviousPosition = false;

	/** The hit's recorded half-life (R9): an owner change never alters a running recovery. */
	double RecoveryHalfLifeS = 0.0;

	/** The fading flow's tuning snapshot: the exit numbers it keeps after its owner is released. */
	double FadeHitRecoveryHalfLifeS = 0.0;

	/** The exiting expressway's slide acceleration and region, snapshotted on a side exit: the slide's hold and ease
	 *  keep them even when the owner is gone. The acceleration is negative until a side exit sets it (a gate exit
	 *  has no side snapshot). */
	double FadeStrafeAccelMs2 = -1.0;
	SKKBExpresswayMath::FShape SideFadeShape;

	/** A side exit's slide: it holds its exit carry while the ship is in the exited expressway's region, from
	 *  ExitFadeStartS for up to ExitFadeDurationS (SideExitFadeS, snapshotted at the exit), then eases out. */
	double ExitFadeStartS = 0.0;
	double ExitFadeDurationS = 0.0;

	/** True during a side exit's slide: its hold and its ease (the flow's own fade is the Flow state). */
	bool bSideFade = false;
	FVector SideFadeStrafeMs = FVector::ZeroVector;

	/** True while the slide holds its exit carry; once the hold ends, SideSlideEaseStartS is when the ease begins. */
	bool bSideSlideHeld = false;
	double SideSlideEaseStartS = 0.0;
};
