#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "CargoShotComponent.generated.h"

class APawn;
class APlanet;
class UCargoTypeDefinition;

/** One cargo a shooting gate launched, on its way to the target planet. */
USTRUCT()
struct FCargoShot
{
	GENERATED_BODY()

	FOrderId OrderId;
	uint64 ShotId = 0;
	TWeakObjectPtr<APawn> Ship;

	UPROPERTY(Transient)
	TObjectPtr<const UCargoTypeDefinition> CargoType;

	FVector StartLocation = FVector::ZeroVector;
	/** Unit vector the cargo leaves the gate along; it does not change the flight's duration. */
	FVector StartDirection = FVector::ZeroVector;
	FDeliveryPlaceRef Target;
	float ElapsedS = 0.f;
	float DurationS = 0.f;

	/** 0 at launch, 1 at impact; 1 for a shot without duration. */
	float GetAlpha() const { return DurationS > 0.f ? FMath::Clamp(ElapsedS / DurationS, 0.f, 1.f) : 1.f; }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCargoShotCancelled, const FCargoShot&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCargoShotLanded, const FCargoShot&);

/**
 * Holds the cargo in flight between a shooting gate and its planet, and reports each impact to the owner's
 * UDeliveryRouterComponent once the shot's game time is up. Draws nothing.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCargoShotComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCargoShotComponent();

	/** Starts a shot and returns its ID. Its duration uses CargoType's ShotMotion and the target's distance. */
	uint64 Launch(FOrderId OrderId, APawn* Ship, const UCargoTypeDefinition* CargoType, const FVector& StartLocation,
		const FVector& StartDirection, const FDeliveryPlaceRef& Target);

	/** Moves every shot on by game seconds and reports the ones whose time is up; TickComponent calls it. */
	void Advance(float DeltaS);

	/** Ends every shot Ship launched without an impact and returns its order to Offered on the board. */
	void CancelShotsOf(const APawn* Ship);

	TConstArrayView<FCargoShot> GetShots() const { return Shots; }

	/** The target planet's location now, or the shot's start when the planet is gone. */
	FVector GetTargetLocation(const FCargoShot& Shot) const;

	/** Broadcast for each cancelled shot, before its order is returned; EndPlay broadcasts nothing. */
	FOnCargoShotCancelled OnShotCancelled;

	/** Broadcast for each shot that reaches its planet without a delivery, as after the round's end. */
	FOnCargoShotLanded OnShotLandedUndelivered;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	const APlanet* FindTargetPlanet(const FCargoShot& Shot) const;
	void CancelShot(const FCargoShot& Shot);
	float ComputeDurationS(const UCargoTypeDefinition* CargoType, const FCargoShot& Shot);

	UPROPERTY(Transient)
	TArray<FCargoShot> Shots;

	uint64 NextShotId = 1;
	bool bWarnedNoShotMotion = false;
};
