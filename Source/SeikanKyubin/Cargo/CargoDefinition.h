#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CargoDefinition.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** What one kind of cargo looks like. The colour lives in the material instance. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UCargoDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UCargoDefinition();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UStaticMesh> Mesh;

	/** Put on every material slot of the mesh; unset keeps the mesh's own materials. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UMaterialInterface> Material;

	/** The mesh's longest side is scaled to this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "1", Units = "cm"))
	float DisplayEdgeCm = 50.f;

	/** The cargo's turn about its own centre; the ring's orbit is separate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (Units = "deg/s"))
	float SelfSpinDegS = 90.f;

	/** S in the launch speed: the speed towards the aim point before the ship's velocity along that line is added. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "0", Units = "cm/s"))
	float LaunchSpeed = 8000.f;

	/** The launch speed never drops below this, however fast the ship flies away from the aim point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "0", Units = "cm/s"))
	float MinimumLaunchSpeed = 6000.f;

	/** Chaos linear damping after launch. The cargo stops after about speed / damping, so 6000 cm/s at 1 flies ~60 m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "0"))
	float LinearDamping = 1.f;

	/** Seconds from launch until the cargo destroys itself; 0 keeps it forever. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "0", Units = "s"))
	float LaunchLifeSpanS = 0.f;

	/** A flying cargo slower than this joins the nearest cargo field as free cargo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "0", Units = "cm/s"))
	float SettleSpeedCmS = 100.f;

	/** After settling, the time the orbit speed takes to go from 0 to the field's speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "0.01", Units = "s"))
	float SettleRampS = 3.f;

	/** Puts the mesh, its scale and the material on Target. Leaves Target as it was when Mesh is unset. */
	void ApplyTo(UStaticMeshComponent& Target, float SizeScale = 1.f) const;
};
