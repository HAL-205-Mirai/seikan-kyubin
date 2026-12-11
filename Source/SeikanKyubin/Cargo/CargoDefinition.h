#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoColour.h"
#include "Engine/DataAsset.h"
#include "CargoDefinition.generated.h"

class UMaterialInterface;
class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** What one kind of cargo looks like. The colour reaches the cargo's material through custom primitive data. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UCargoDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UCargoDefinition();

	/** Tints the mesh: custom primitive data 1 to 3. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	FLinearColor Colour = FLinearColor(0.322794f, 1.f, 0.f);

	/** Extra emissive on top of the material's glow, times the tinted base colour: custom primitive data 4. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0"))
	float GlowBoost = 0.f;

	/** The planet colour this cargo is delivered to; None is never launched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	EPlanetColour PlanetColour = EPlanetColour::None;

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

	/** The fixed speed of a launched cargo towards its receiver. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Launch", meta = (ClampMin = "100", Units = "cm/s"))
	float LaunchSpeed = 8000.f;

	/** Puts the mesh, its scale, the material and the colour on Target. Leaves Target as it was when Mesh is unset. */
	void ApplyTo(UStaticMeshComponent& Target, float SizeScale = 1.f) const;

	/** The mesh component scale that draws the mesh's longest side at DisplayEdgeCm times SizeScale. */
	FVector GetMeshScale(float SizeScale) const;

	/** Writes Colour into Target's custom primitive data 1 to 3 and GlowBoost into 4. */
	void ApplyColourTo(UPrimitiveComponent& Target) const;
};
