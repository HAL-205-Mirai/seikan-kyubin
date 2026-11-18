#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ship/SKKBShipModelMotion.h"
#include "SKKBShipModelMotionComponent.generated.h"

class USKKBShipTuning;

/**
 * The tuning's four wing fields as swing parameters, with hand edits the details panel's limits would have stopped
 * made safe: a negative or non-finite limit or gain becomes 0, the frequency is clamped to the panel's 0.1-10 Hz
 * (a hand-edited 0 would freeze the wing) and the damping to 0.05-3, so the spring can neither invert nor run away
 * at the substep sizes Step uses.
 */
SEIKANKYUBIN_API FSKKBWingSwingParams SKKBMakeWingSwingParams(const USKKBShipTuning& Numbers);

/**
 * The scout model's own motion: each wing swings on a spring-damper whose target the acceleration of its reference
 * point along the model's up axis drives, and the radar dish turns without end and tilts between its limits. Each step
 * reads the numbers from the owner's tuning, so an edit applies on the next step, and writes the parts' rotations
 * relative to their sockets. The ship owns it and starts it at rest on BeginPlay.
 */
UCLASS(ClassGroup=Ship)
class SEIKANKYUBIN_API USKKBShipModelMotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBShipModelMotionComponent();

	/** Adds the owner's actor tick as a prerequisite, starts both wings level and the radar's time at zero. */
	virtual void BeginPlay() override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * One step: measures each wing's reference point, steps its swing, advances the radar, writes the part rotations.
	 * A Dt that is not positive, or is non-finite, does nothing; a wing or radar part without a mesh is skipped. The
	 * owner must be an ASKKBShipPawn.
	 */
	void StepMotion(float Dt);

	/**
	 * Zeroes both wings, writes their rotations at once and drops their acceleration history, so the next two steps
	 * measure nothing; the radar keeps its phase. For a teleport, a respawn or a fresh spawn.
	 */
	void ResetMotion();

	/**
	 * Drops both wings' acceleration history without touching their angles, their rotations or the radar, so the next
	 * two steps measure nothing. For a model edit that moves the wings' reference points in one frame (a size or yaw
	 * change), which would otherwise read as a velocity spike.
	 */
	void ResetMeasurement();

	/** The wing's angle from level, deg; + is its tip up. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Model Motion")
	float GetWingAngleDeg(bool bLeft) const;

	/** The filtered acceleration of the wing's reference point along the model's up axis the last step used, m/s^2. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Model Motion")
	float GetWingAccelUpMs2(bool bLeft) const;

	/** The frame time the last step ran with, s. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Model Motion")
	float GetLastStepDt() const;

	/** How many steps StepMotion has run. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Model Motion")
	int64 GetStepCount() const;

	/** The radar's yaw, deg, wrapped to [0, 360). */
	UFUNCTION(BlueprintCallable, Category = "Ship|Model Motion")
	float GetDishYawDeg() const;

	/** The radar's pitch, deg above horizontal. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Model Motion")
	float GetDishPitchDeg() const;

private:
	/** Measures WingSwings[Side]'s reference point, steps the swing and writes its rotation; a wing without a mesh is level and still. */
	void StepWing(int32 Side, const FTransform& RootWorld, const FVector& Up, float Dt, const FSKKBWingSwingParams& Params);

	/** Writes both wings' rotations from their angles; a wing without a mesh is skipped. */
	void WriteWingRotations();

	/** One wing's spring, [0] the pilot's left and [1] the right. */
	FSKKBWingSwing WingSwings[2];

	/** The same wings' reference point acceleration histories. */
	FSKKBPointAccel WingPointAccels[2];

	/** The filtered a_up each wing's last step used, m/s^2, the same order. */
	float WingAccelUpMs2[2] = {0.f, 0.f};

	/** The frame time of the last step, s. */
	float LastStepDt = 0.f;

	/** The steps run since construction. */
	int64 StepCount = 0;

	/** The radar's time, s; it advances with the game and keeps its phase across a reset. */
	double RadarTimeS = 0.0;

	/** The radar's angles the last step wrote, deg. */
	float DishYawDeg = 0.f;
	float DishPitchDeg = 0.f;
};
