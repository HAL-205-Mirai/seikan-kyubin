#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "FlightBodyParams.h"
#include "FlightChaseCamera.h"
#include "FlightControlParams.h"
#include "GameFramework/SpringArmComponent.h"
#include "FlightChaseArmComponent.generated.h"

class UCameraComponent;

/**
 * The ship's camera arm. With the chase camera off it is the engine's spring arm. With it on (SetChase), it flies
 * FFlightChaseCamera instead: the camera's own position lags behind its boom point and the camera always looks at the
 * ship. It runs in the spring arm's post-physics tick, so it reads the body where physics left it this frame; a frame
 * with the arm's location lag off (the ship's ResetTo / TeleportTo snap) snaps the chase camera too.
 */
UCLASS(ClassGroup = Camera)
class FLIGHTSHIP_API UFlightChaseArmComponent : public USpringArmComponent
{
	GENERATED_BODY()

public:
	/**
	 * Set by the ship every tick, before the arm's own tick: whether to fly the chase camera, the tuning it flies (the
	 * body's for the nose, the control's for the camera) and the free look's rotation (FFlightFreeLook::Rotation).
	 * Turning it off resets the chase camera, so turning it back on snaps.
	 */
	void SetChase(bool bInChase, const FFlightBodyParams& InBody, const FFlightControlParams& InControl, const FQuat& InFreeLook);

	/** Set by the ship every tick, before the arm's own tick: the chase camera flies without inertia (FFlightChaseCamera::bInertiaBlocked). */
	void SetInertiaBlocked(bool bBlocked) { Chase.bInertiaBlocked = bBlocked; }
	/** Set whether the chase camera holds framing. */
	void SetFramingHeld(bool bHeld) { Chase.bFramingHeld = bHeld; }
	/** Set the pawn camera and override to update on the arm's post-physics tick. */
	void SetFOVInputs(UCameraComponent* InCamera, const TOptional<float>& InOverrideFOV) { FOVCamera = InCamera; OverrideFOV = InOverrideFOV; }

	/** Whether the arm flies the chase camera. */
	bool IsChasing() const { return bChase; }

	/** The chase camera's state: its lagged location and tilt. */
	const FFlightChaseCamera& GetChaseCamera() const { return Chase; }

	/** A world origin shift moves the chase camera's lagged location too. */
	virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift) override;

protected:
	virtual void UpdateDesiredArmLocation(bool bDoTrace, bool bDoLocationLag, bool bDoRotationLag, float DeltaTime) override;

private:
	bool bChase = false;
	/** The last update flew the chase camera: the next spring-arm update reseeds the spring arm's lag state. */
	bool bWasChasing = false;
	FFlightBodyParams Body;
	FFlightControlParams Control;
	FQuat FreeLook = FQuat::Identity;
	FFlightChaseCamera Chase;
	TWeakObjectPtr<UCameraComponent> FOVCamera;
	TOptional<float> OverrideFOV;
};
