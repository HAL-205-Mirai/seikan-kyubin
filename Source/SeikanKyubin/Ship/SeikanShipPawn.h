#pragma once

#include "CoreMinimal.h"
#include "FlightShipPawn.h"
#include "SeikanShipPawn.generated.h"

class ASolarSystemActor;
class UStaticMesh;
class UStaticMeshComponent;
class USceneComponent;

/**
 * The game's ship: the flight plugin's ship with the game's visible transport model and the attach points gameplay
 * reads, plus the distance to the solar system's centre the HUD shows. The model and the wing tips hang on the plugin's
 * VisualRoot, so they follow the model tilt; the cargo muzzle hangs on the body, so a cargo shot follows the flight
 * frame and not the model's bank and extra pitch.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ASeikanShipPawn : public AFlightShipPawn
{
	GENERATED_BODY()

public:
	ASeikanShipPawn();

	/** Player 0's ship; nullptr without a world, a player controller, or a Seikan ship as the pawn. */
	UFUNCTION(BlueprintPure, Category = "Ship", meta = (WorldContext = "WorldContextObject"))
	static ASeikanShipPawn* GetPlayerShip(const UObject* WorldContextObject);

	/** The cargo muzzle's world transform: where a cargo shot leaves the ship, and its frame. */
	UFUNCTION(BlueprintPure, Category = "Ship")
	FTransform GetCargoMuzzleTransform() const;

	/**
	 * The distance from the ship to the solar system's centre, in metres: the first ASolarSystemActor's location, or
	 * the world origin when the level has no solar system.
	 */
	UFUNCTION(BlueprintPure, Category = "Ship")
	float GetSystemRadiusM() const;

	UFUNCTION(BlueprintPure, Category = "Ship")
	UStaticMeshComponent* GetShipModel() const { return ShipModel; }

	UFUNCTION(BlueprintPure, Category = "Ship")
	USceneComponent* GetCargoMuzzle() const { return CargoMuzzle; }

	UFUNCTION(BlueprintPure, Category = "Ship")
	USceneComponent* GetWingTipLeft() const { return WingTipLeft; }

	UFUNCTION(BlueprintPure, Category = "Ship")
	USceneComponent* GetWingTipRight() const { return WingTipRight; }

	/** The visible transport model. Visual only: no collision and no overlap events. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> ShipModel;

	/** Where cargo leaves the ship: it hangs on the body, not on the model. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USceneComponent> CargoMuzzle;

	/** The wing tips follow the model tilt, so trails and effects leave from the visible wings. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USceneComponent> WingTipLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USceneComponent> WingTipRight;

	/** The mesh ShipModel shows; left empty, the model shows nothing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMesh> ShipModelMesh;

	/** ShipModel's transform relative to the visual root. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	FTransform ShipModelTransform;

	/** CargoMuzzle's location relative to the body, in centimetres. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	FVector CargoMuzzleOffset = FVector(140.0, 0.0, 0.0);

	/** WingTipRight's location relative to the visual root, in centimetres; the left wing tip mirrors its Y. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	FVector WingTipRightOffset = FVector::ZeroVector;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	/** The system actor the last GetSystemRadiusM() found; weak, so a streamed-out actor is looked up again. */
	mutable TWeakObjectPtr<ASolarSystemActor> CachedSolarSystem;
};
