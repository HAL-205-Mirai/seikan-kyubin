#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlanetActor.generated.h"

class AOrbitActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * One body of the solar system: its own transform, its collision sphere and its mesh. Its orbit
 * reference supplies the centre, the radius and the plane, and the body owns the angle. A
 * constrained body without an orbit sits at the system origin; an unconstrained one keeps the
 * transform the author gave it. The explicit star flag, not the missing orbit, decides the
 * material.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API APlanetActor : public AActor
{
	GENERATED_BODY()

public:
	APlanetActor();

	/** Derived by the owning system's refresh: the actor its Star reference names keeps the star
	 * material, and no other body is ever marked. */
	UPROPERTY(VisibleAnywhere, Category="Planet") bool bIsStar = false;

	/** nullptr for the star. This reference, not an array index, decides the orbit. */
	UPROPERTY(EditInstanceOnly, Category="Orbit") TObjectPtr<AOrbitActor> Orbit;

	/** Degrees. The editor drag rewrites it; the runtime speed never does. */
	UPROPERTY(EditAnywhere, Category="Orbit") float OrbitAngleDegrees = 0.f;

	/** Off keeps the authored transform instead of snapping the body back onto the orbit ring. */
	UPROPERTY(EditAnywhere, Category="Orbit") bool bConstrainToOrbit = true;

	/** Degrees per second. Zero keeps the scene static. */
	UPROPERTY(EditAnywhere, Category="Orbit") float OrbitalSpeedDegreesPerSecond = 0.f;

	UPROPERTY(EditAnywhere, Category="Planet") float VisualRadius = 400.f;
	UPROPERTY(EditAnywhere, Category="Planet") float CollisionRadius = 400.f;
	UPROPERTY(EditAnywhere, Category="Planet") FLinearColor Color = FLinearColor::White;

	/** Set by the preset workflow to match this actor to a preset entry; placement never reads them. */
	UPROPERTY(VisibleInstanceOnly, AdvancedDisplay, Category="Orbit") FName SourceOrbitId;
	UPROPERTY(VisibleInstanceOnly, AdvancedDisplay, Category="Planet") FName SourcePlanetId;

	UPROPERTY(VisibleAnywhere, Category="Planet") TObjectPtr<USceneComponent> Root;
	/** Scale stays 1, so SetSphereRadius takes world units directly. */
	UPROPERTY(VisibleAnywhere, Category="Planet") TObjectPtr<USphereComponent> Collider;
	UPROPERTY(VisibleAnywhere, Category="Planet") TObjectPtr<UStaticMeshComponent> Body;

	// TODO: future effects (glow shell, atmosphere, dust trail) attach under Root here; this pass
	// draws none of them.

	/** Recomputes the mesh scale, the material instance and the placement. Writes no authored field. */
	void RefreshDerived();

	/** Derives OrbitAngleDegrees from the current world location, projected onto the orbit plane. */
	void CaptureAngleFromWorldLocation();

	/**
	 * Syncs the Outliner attachment to the orbit reference. Called from construction, play, a
	 * property edit and the preset workflow only: attaching opens an undo record on this actor and
	 * on the old parent, so the refresh path must not run it inside a move or an undo.
	 */
	void SyncParentToOrbit();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

#if WITH_EDITOR
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditUndo() override;
#endif

private:
	/** The mesh scale that renders Body at VisualRadius, derived from the asset bounds. */
	static float UniformScaleForRadius(const UStaticMeshComponent* BodyComponent, float VisualRadius);

	/** Places the body from its orbit and angle, or at the system origin without an orbit. */
	void UpdatePlacement();

	void UpdateTickState();
	void ApplyAppearance();
	void ApplyBodyMaterial();

	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> PlanetBaseMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> StarMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ColorMaterial;

	/**
	 * True once this body has an authored placement, so a free body is not pulled back later.
	 * Persisted rather than transient: a level reload must not make an unconstrained body look
	 * unplaced and snap it back onto the ring.
	 */
	UPROPERTY() bool bHasPlacedOnOrbit = false;
	/** The world location UpdatePlacement() last wrote, so PostEditUndo() can tell an undone
	 * transform from an undone angle. */
	FVector LastPlacedWorldLocation = FVector::ZeroVector;
	/** True while RefreshDerived() runs, so an editor callback it triggers cannot recurse. */
	bool bIsRefreshing = false;
	bool bReportedMissingBaseColor = false;

	/** The angle and elapsed time the runtime speed advances from, fixed at BeginPlay. */
	float InitialAngleDegrees = 0.f;
	double RevolvedSeconds = 0.0;
};
