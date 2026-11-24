#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShootingGate.generated.h"

class APawn;
class ASKKBShipPawn;
class UDeliveryRouterComponent;
class UShootingGateTuning;
class UStaticMeshComponent;

/**
 * A flat round opening in the level. Player 0's ship that crosses the disc, in either direction, launches the cargo it
 * carries for a gate shot. The disc lies in the actor's YZ plane and the gate's axis is the actor's forward.
 */
UCLASS()
class SEIKANKYUBIN_API AShootingGate : public AActor
{
	GENERATED_BODY()

public:
	AShootingGate();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Tests the ship's movement since the last check against the disc; the first check of a ship only remembers it. */
	void CheckShipCrossing(APawn& Ship);

	/** The next check only remembers the ship's location, as after a teleport. */
	void ForgetShipLocation();

	/** The disc's radius; the ring mesh is scaled so its opening matches. */
	UPROPERTY(EditAnywhere, Category = "Shooting Gate")
	TObjectPtr<UShootingGateTuning> Tuning;

	/** The ring mesh's opening radius in its own units, cm; the same number as ASKKBExpressway::WarpGateMeshOpeningRadiusCm. */
	UPROPERTY(EditDefaultsOnly, Category = "Shooting Gate", meta = (ClampMin = "1"))
	float RingMeshOpeningRadiusCm = 368.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleShipReset();

	void BindToPlayerShip(ASKKBShipPawn* Ship);
	UDeliveryRouterComponent* FindRouter() const;

	UPROPERTY(VisibleAnywhere, Category = "Shooting Gate")
	TObjectPtr<UStaticMeshComponent> Ring;

	TWeakObjectPtr<ASKKBShipPawn> BoundShip;
	TWeakObjectPtr<APawn> TrackedShip;
	FVector LastShipLocation = FVector::ZeroVector;
	bool bWarnedNoTuning = false;
};
