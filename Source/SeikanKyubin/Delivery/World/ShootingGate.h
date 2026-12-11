#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShootingGate.generated.h"

class AFlightShipPawn;
class APawn;
class ASKKBShipPawn;
class UDeliveryRouterComponent;
class UShootingGateShapeComponent;
class UMaterialInstanceDynamic;
class UShootingGateTuning;
class UStaticMeshComponent;
enum class EGateCrossing : int8;

class AShootingGate;

/** Fires after a ship crossed the gate's disc, in either direction. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnShootingGateCrossed, const AShootingGate& /*Gate*/, EGateCrossing /*Crossing*/);

/** A ring or star material the flash drives, with the intensity and colour it has at no charge. */
USTRUCT()
struct FGateFlashMaterial
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	float Intensity = 0.f;
	FLinearColor Color = FLinearColor::Black;
};

/**
 * A flat round opening in the level. Player 0's ship that crosses the disc along the axis launches the cargo it carries
 * for a gate shot toward its own forward. A crossing in either direction gets a speed boost along the crossing
 * direction. Inside the snap field, unless it moves away from the disc, it is pulled onto the axis, drawn through the
 * disc and its nose turned toward the gate direction; after a crossing the snap waits until the ship has left the field.
 * A crossing along the axis also rolls the ship's model about its nose, in game seconds.
 * A star in the opening turns at an idle rate. A charge rises from 0 where the snap takes a ship before the disc to 1 at
 * the crossing along the axis, then decays; it speeds the star up and flashes the ring and the star toward white.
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

	/** Moves the ship model's roll on by game seconds; Tick calls it with its frame time, so slow motion stretches the roll. */
	void AdvanceRoll(float DeltaSeconds);

	/** 0-1: rises over the snap's approach, 1 at a crossing along the axis, then decays. */
	float GetCharge() const { return Charge; }

	UStaticMeshComponent* GetStar() const { return Star; }

	FOnShootingGateCrossed OnShipCrossed;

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
	/** Rolls Ship's model from level; a running handover spin on it ends first. */
	void StartRoll(AFlightShipPawn& Ship);
	/** Leaves the rolled ship's model level. */
	void StopRoll();
	/** Raises the charge with a pulled ship's progress from where the snap took it to the disc; only before the disc. */
	void ChargeWithSnap(const FVector& ShipLocation);
	/** Shows the star with the tuning's material and size, or hides it when the tuning has none. */
	void ApplyStarLook();
	void CreateFlashMaterials();
	/** Decays the charge while no snap draws a ship in, turns the star and writes the flash. */
	void AdvanceStarAndFlash(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Shooting Gate")
	TObjectPtr<UStaticMeshComponent> Ring;

	UPROPERTY(VisibleAnywhere, Category = "Shooting Gate")
	TObjectPtr<UStaticMeshComponent> Star;

	UPROPERTY(Transient)
	TArray<FGateFlashMaterial> FlashMaterials;

	/** The ship's distance before the disc's plane when the snap took it; unset while no snap draws a ship in. */
	TOptional<double> SnapStartDistanceCm;
	float Charge = 0.f;
	float StarAngleDeg = 0.f;

	UPROPERTY()
	TObjectPtr<UShootingGateShapeComponent> ShapeMarker;

	/** The ship this gate holds a pull carry and steer bias on; empty when there is none. */
	TWeakObjectPtr<AFlightShipPawn> PulledShip;

	/** Set by a crossing: the snap ignores the ship until it is outside the field. */
	bool bSnapCoolingDown = false;

	/** The ship whose model this gate rolls; empty when there is no roll. */
	TWeakObjectPtr<AFlightShipPawn> RolledShip;
	float RollElapsedS = 0.f;

	TWeakObjectPtr<ASKKBShipPawn> BoundShip;
	FDelegateHandle BeforeCommandHandle;
	TWeakObjectPtr<APawn> TrackedShip;
	FVector LastShipLocation = FVector::ZeroVector;
	bool bWarnedNoTuning = false;
};
