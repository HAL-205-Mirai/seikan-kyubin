#pragma once

#include "CoreMinimal.h"
#include "Expressway/ExpresswayMath.h"
#include "GameFramework/Actor.h"
#include "SKKBExpressway.generated.h"

class UStaticMeshComponent;
class USKKBExpresswayTuning;

/**
 * One expressway: two gates the planner drags in the level, a tube drawn between them with the engine's cylinder, and
 * the tuning asset holding every size and flight number. The ride reads GetShape() and GetTuning().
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

	/** Gate A, in the actor's own frame, cm: the near end of the tube. Drag either gate in the viewport. */
	UPROPERTY(EditAnywhere, Category = "Expressway", meta = (MakeEditWidget))
	FVector GateA = FVector::ZeroVector;

	/** Gate B, in the actor's own frame, cm: the far end of the tube. */
	UPROPERTY(EditAnywhere, Category = "Expressway", meta = (MakeEditWidget))
	FVector GateB = FVector(200000.0, 0.0, 0.0);

	/** The numbers this expressway flies. Defaults to the shared DA_ExpresswayTuning. */
	UPROPERTY(EditAnywhere, Category = "Expressway")
	TObjectPtr<USKKBExpresswayTuning> Tuning;

private:
	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> TubeMesh;

	/** Stretches the cylinder from funnel mouth to funnel mouth, or hides it when that span has closed. */
	void PlaceTubeMesh();

	/** Draws the gates, funnels, axis and pull fields while skkb.Expressway.Show is non-zero. Development builds only. */
	void DrawDebugShape() const;
};
