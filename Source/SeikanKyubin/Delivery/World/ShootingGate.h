#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShootingGate.generated.h"

class AFlightShipPawn;
class APawn;
class ASKKBShipPawn;
class UDeliveryRouterComponent;
class UShootingGateShapeComponent;
class UShootingGateTuning;
class UStaticMeshComponent;
enum class EGateCrossing : int8;

/**
 * A flat round opening in the level. Player 0's ship that crosses the disc along the axis launches the cargo it carries
 * for a gate shot toward its own forward. A crossing in either direction gets a speed boost along the crossing
 * direction. Inside the snap field, unless it moves away from the disc, it is pulled onto the axis, drawn through the
 * disc and its nose turned toward the gate direction; after a crossing the snap waits until the ship has left the field.
 * The disc lies in the actor's YZ plane and the gate's axis is the actor's forward.
 */
UCLASS()
class SEIKANKYUBIN_API AShootingGate : public AActor
{
	GENERATED_BODY()

public:
	AShootingGate();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Tests the ship's movement since the last check against the disc (the first check of a ship only remembers it), then steps the snap. */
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

	void HandleBeforeCommand(float DeltaSeconds);
	void BindToPlayerShip(ASKKBShipPawn* Ship);
	UDeliveryRouterComponent* FindRouter() const;
	void ReportCrossing(APawn& Ship, AFlightShipPawn* FlightShip, EGateCrossing Crossing);
	void UpdateSnap(AFlightShipPawn& Ship);
	void ReleasePull();

	UPROPERTY(VisibleAnywhere, Category = "Shooting Gate")
	TObjectPtr<UStaticMeshComponent> Ring;

	UPROPERTY()
	TObjectPtr<UShootingGateShapeComponent> ShapeMarker;

	/** The ship this gate holds a pull carry and steer bias on; empty when there is none. */
	TWeakObjectPtr<AFlightShipPawn> PulledShip;

	/** Set by a crossing: the snap ignores the ship until it is outside the field. */
	bool bSnapCoolingDown = false;

	TWeakObjectPtr<ASKKBShipPawn> BoundShip;
	FDelegateHandle BeforeCommandHandle;
	TWeakObjectPtr<APawn> TrackedShip;
	FVector LastShipLocation = FVector::ZeroVector;
	bool bWarnedNoTuning = false;
};
