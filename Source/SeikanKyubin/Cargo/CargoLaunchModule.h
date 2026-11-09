#pragma once

#include "CoreMinimal.h"
#include "Ship/SeikanShipModuleComponent.h"
#include "CargoLaunchModule.generated.h"

class UInputAction;

/**
 * The ship's cargo launcher: while LaunchAction is held it asks the ship's cargo ring for a volley every frame, and the
 * ring's cooldown sets the rate. A volley sends one cargo at each tracked target, locked ones first; with none tracked,
 * one cargo at GetAimPoint().
 */
UCLASS(Blueprintable, ClassGroup = (Ship), meta = (BlueprintSpawnableComponent))
class SEIKANKYUBIN_API UCargoLaunchModule : public USeikanShipModuleComponent
{
	GENERATED_BODY()

public:
	/** IA_CargoLaunch: gamepad X, left mouse. Bound on Triggered, so it fires every frame while held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch")
	TObjectPtr<UInputAction> LaunchAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "0", Units = "m"))
	float AimDistanceM = 50.f;

	/** A target still acquiring is hit somewhere in a cone of this half angle round its centre; a locked one at its centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float AcquiringSpreadDeg = 5.f;

	/** The world point a launch now aims at: the camera's centre while aiming, else the visual nose. The owner must be a flight ship. */
	FVector GetAimPoint() const;

	/** One aim point per tracked target, locked ones first, in the targeting order otherwise; GetAimPoint() alone when none is tracked. */
	TArray<FVector> GetVolleyAimPoints() const;

protected:
	virtual void BindShipInput_Implementation(UEnhancedInputComponent* Input) override;

private:
	void QueueVolley();
};
