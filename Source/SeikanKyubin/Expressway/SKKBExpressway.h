#pragma once

#include "CoreMinimal.h"
#include "Expressway/ExpresswayMath.h"
#include "GameFramework/Actor.h"
#include "SKKBExpressway.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class USKKBExpresswayTuning;

/**
 * One expressway: two gates the planner drags in the level, a tube drawn between them from an open cylinder, and the
 * tuning asset holding every size and flight number. Crash-test markers line the tube every MarkerSpacingM. The ride
 * reads GetShape() and GetTuning().
 *
 * The gates are in the actor's own frame, in centimetres, so moving or turning the actor moves the whole expressway.
 * The drawn tube spans the same funnel-clamped section the corridor math reads: from the first funnel's mouth to the
 * second's, at the tube radius.
 */
UCLASS()
class SEIKANKYUBIN_API ASKKBExpressway : public AActor
{
	GENERATED_BODY()

public:
	ASKKBExpressway();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The numbers this expressway reads: the Tuning asset, or the class defaults when it is null. */
	const USKKBExpresswayTuning& GetTuning() const;

	/** The gates in world centimetres and the tuning's sizes converted to centimetres. */
	SKKBExpresswayMath::FShape GetShape() const;

	/** The drawn tube; OnConstruction places it from the funnel and tube radii. */
	UStaticMeshComponent* GetTubeMesh() const { return TubeMesh; }

	/** The crash-test marker instances the last placement made: eight per station, zero when the tube is hidden. */
	int32 GetMarkerCount() const;

	/** Gate A, in the actor's own frame, cm: the near end of the tube. Drag either gate in the viewport. */
	UPROPERTY(EditAnywhere, Category = "Expressway", meta = (MakeEditWidget))
	FVector GateA = FVector::ZeroVector;

	/** Gate B, in the actor's own frame, cm: the far end of the tube. */
	UPROPERTY(EditAnywhere, Category = "Expressway", meta = (MakeEditWidget))
	FVector GateB = FVector(200000.0, 0.0, 0.0);

	/** The numbers this expressway flies. Defaults to the shared DA_ExpresswayTuning. */
	UPROPERTY(EditAnywhere, Category = "Expressway")
	TObjectPtr<USKKBExpresswayTuning> Tuning;

	/** The mesh the tube is drawn with: an open cylinder 100 cm across and 100 cm tall along its local Z. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UStaticMesh> TubeMeshAsset;

	/** The tube's material: unlit and two-sided, so the inside and the outside both show it. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> TubeMaterial;

	/** The crash-test markers' material: unlit, two-sided and masked by the marker texture. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> MarkerMaterial;

	/** A station of crash-test markers every this many metres along the tube, measured from the first mouth. Below 1 m turns them off. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look", meta = (ClampMin = "1", UIMin = "1"))
	float MarkerSpacingM = 150.f;

	/** How far across one crash-test marker is, m. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	float MarkerSizeM = 8.f;

private:
	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> TubeMesh;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UInstancedStaticMeshComponent> Markers;

	/** Stretches the cylinder from funnel mouth to funnel mouth, or hides it when that span has closed; rebuilds the markers from the same span. */
	void PlaceTubeMesh();

	/** Draws the gates, funnels, axis and pull fields while skkb.Expressway.Show is non-zero. Development builds only. */
	void DrawDebugShape() const;
};
