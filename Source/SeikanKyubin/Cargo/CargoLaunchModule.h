#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoTargetingComponent.h"
#include "Ship/SKKBShipModuleComponent.h"
#include "CargoLaunchModule.generated.h"

class ACargoRing;
class APlayerController;
class UCargoReceiverComponent;
class UInputAction;

namespace CargoLaunchTargets
{
	/** The receiver whose surface is nearest the ship among those that accept cargo, are of a held colour and lie within RangeCm of the ship; null when none. */
	SEIKANKYUBIN_API UCargoReceiverComponent* PickAutoSendTarget(const FVector& ShipLocation, TConstArrayView<UCargoReceiverComponent*> Receivers, const ACargoRing& Ring, double RangeCm);

	/** The candidate nearest ViewportCentrePx among those that accept cargo, are of a held colour and lie within RangeCm of the ship; null when none. */
	SEIKANKYUBIN_API UCargoReceiverComponent* PickShootTarget(const FVector& ShipLocation, TConstArrayView<FShootCandidate> Candidates, const FVector2f& ViewportCentrePx, const ACargoRing& Ring, double RangeCm);
}

/**
 * The ship's cargo launcher, in two modes that share the ring's cooldown. Auto send launches at the nearest receiver
 * within the tuning's AutoSendRangeM of the ship, without a key. Shoot on button launches while LaunchAction is held, at
 * the receiver in clear view nearest the screen centre inside the shoot area and within ShootRangeM. The ring's
 * UShipCargoTuning holds these numbers.
 */
UCLASS(Blueprintable, ClassGroup = (Ship), meta = (BlueprintSpawnableComponent))
class SEIKANKYUBIN_API UCargoLaunchModule : public USKKBShipModuleComponent
{
	GENERATED_BODY()

public:
	UCargoLaunchModule();

	/** IA_CargoLaunch: gamepad X, left mouse. Bound on Triggered: a press shoots once, and holding shoots once per cooldown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch")
	TObjectPtr<UInputAction> LaunchAction;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Launches at the candidate nearest ViewportSize's centre; split from ShootOnButton so a spec can drive it. */
	void ShootAtViewport(const APlayerController& Controller, const FVector2f& ViewportSize);

protected:
	virtual void BindShipInput_Implementation(UEnhancedInputComponent* Input) override;

private:
	void ShootOnButton();
};
