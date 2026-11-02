#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OrbitActor.generated.h"

class ULineBatchComponent;
class USceneComponent;

/**
 * One orbit guide of the solar system: the centre is its own world location, plus the radius and
 * the plane normal. It holds no angle; the planets that travel the orbit own that, and several
 * planets may share one orbit.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API AOrbitActor : public AActor
{
	GENERATED_BODY()

public:
	AOrbitActor();

	UPROPERTY(EditAnywhere, Category="Orbit") float OrbitRadius = 0.f;
	UPROPERTY(EditAnywhere, Category="Orbit") FVector OrbitNormal = FVector::UpVector;

	/** Alpha is the ring opacity. */
	UPROPERTY(EditAnywhere, Category="Orbit") FLinearColor LineColor;

	UPROPERTY(EditAnywhere, Category="Orbit", meta=(ClampMin="3")) int32 LineSegments = 256;
	UPROPERTY(EditAnywhere, Category="Orbit") bool bDrawLines = true;

	/** Set by the preset workflow to match this actor to a preset entry; placement never reads it. */
	UPROPERTY(VisibleInstanceOnly, AdvancedDisplay, Category="Orbit") FName SourceOrbitId;

	UPROPERTY(VisibleAnywhere, Category="Orbit") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category="Orbit") TObjectPtr<ULineBatchComponent> OrbitLines;

	/**
	 * Sets radius and plane. A zero normal has no plane, so it falls back to +Z and warns.
	 */
	void SetOrbit(float InRadius, const FVector& InNormal);

	/** The authored normal through the actor transform: the plane the ring and its planets share. */
	FVector GetWorldOrbitNormal() const;

	/** World point of this orbit at AngleDegrees, from the shared orbit math. */
	FVector GetPointAtAngle(float AngleDegrees) const;

	void RedrawLines();

	/** Recomputes the ring from the authored fields. Writes no authored field. */
	void RefreshDerived();

	/** ULineBatchComponent::BatchedLines is not reflected, so automation reads the line count here. */
	UFUNCTION(BlueprintPure, Category="Orbit") int32 GetOrbitLineCount() const;

	/** Bounds is not reflected, so automation reads the bounds radius here to confirm UpdateBounds(). */
	UFUNCTION(BlueprintPure, Category="Orbit") float GetOrbitBoundsRadius() const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

#if WITH_EDITOR
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditUndo() override;
#endif

private:
	/** True while RefreshDerived() runs, so an editor callback it triggers cannot recurse. */
	bool bIsRefreshing = false;
};
