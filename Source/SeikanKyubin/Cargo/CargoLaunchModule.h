#pragma once

#include "CoreMinimal.h"
#include "Ship/SeikanShipModuleComponent.h"
#include "CargoLaunchModule.generated.h"

class UInputAction;

/**
 * The ship's cargo launcher: while LaunchAction is held it asks the ship's cargo ring for a launch every frame, and the
 * ring's cooldown sets the rate.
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

	/** The world point a launch now aims at: the camera's centre while aiming, else the visual nose. The owner must be a flight ship. */
	FVector GetAimPoint() const;

protected:
	virtual void BindShipInput_Implementation(UEnhancedInputComponent* Input) override;

private:
	void QueueLaunchAtAimPoint();
};
