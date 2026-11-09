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

	/** Puts the mesh, its scale and the material on Target. Leaves Target as it was when Mesh is unset. */
	void ApplyTo(UStaticMeshComponent& Target, float SizeScale = 1.f) const;
};
