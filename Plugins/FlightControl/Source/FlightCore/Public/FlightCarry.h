#pragma once

#include "CoreMinimal.h"

/**
 * One reason's carried velocity command, m/s, world: a velocity the flight law never flies, stepped toward a target
 * at a rate and added to the body's velocity. Plain C++, no UObjects: safe to call from the physics thread.
 */
struct FLIGHTCORE_API FFlightCarryCommand
{
	/** Who set the carry. A command and a state match by reason. */
	FName Reason;

	/** Changes whenever the reason is set anew: a changed serial starts its carried velocity from zero. */
	uint32 Serial = 0;

	/** The velocity the carried velocity moves toward, m/s, world. */
	FVector TargetMs = FVector::ZeroVector;

	/** How fast the carried velocity may change, m/s^2; negative reads as 0. */
	float RateMs2 = 0.f;
};

/** One reason's carried velocity, as the physics step holds it. */
struct FLIGHTCORE_API FFlightCarryState
{
	FName Reason;

	uint32 Serial = 0;

	/** The carried velocity the body flies with, m/s, world. */
	FVector VelocityMs = FVector::ZeroVector;
};

/**
 * The carried-velocity composition. Velocities are in m/s, world. A carry is outside the flight law: the law flies the
 * body's velocity minus every carry (the own velocity), and the carries are added back afterwards. A carry that is
 * dropped or restarted is absorbed: its velocity stays in the body, so the ship never jolts.
 */
namespace FlightCarry
{
	/**
	 * CurrentMs moved toward TargetMs by at most max(RateMs2, 0) x Dt, without overshooting the target. A non-finite
	 * target or rate, or Dt <= 0, returns CurrentMs.
	 */
	FLIGHTCORE_API FVector StepToward(const FVector& CurrentMs, const FVector& TargetMs, float RateMs2, float Dt);

	/**
	 * Matches states to commands by reason. A state whose reason is missing from the commands, or whose serial differs
	 * from its command's, is removed (absorbed: no velocity change). A command with no state gets a zero state with its
	 * serial. A reason appears once; if two commands share one, the first is the one that counts.
	 */
	FLIGHTCORE_API void Reconcile(TArray<FFlightCarryState>& States, const TArray<FFlightCarryCommand>& Commands);

	/** Every state's carried velocity, added up, m/s. */
	FLIGHTCORE_API FVector Sum(const TArray<FFlightCarryState>& States);

	/**
	 * One physics step with carried velocities: reconcile the states with the commands, take the carries out of BodyMs,
	 * fly the own velocity through FlyOwn, step every carry toward its command, and add the stepped carries back.
	 * Dt <= 0 returns BodyMs and changes nothing.
	 */
	FLIGHTCORE_API FVector Fly(TArray<FFlightCarryState>& States, const TArray<FFlightCarryCommand>& Commands, const FVector& BodyMs, TFunctionRef<FVector(const FVector& OwnMs)> FlyOwn, float Dt);
}
