#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/PlanetCaptureSettings.h"
#include "World/SolarSystemPreset.h"
#include "PlanetActor.generated.h"

class AOrbitActor;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialInterface;
class USceneComponent;
class USphereComponent;
class UStaticMesh;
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

	/**
	 * Derived by the owning system's refresh: the actor its Star reference names keeps the star
	 * material, and no other body is ever marked. Never saved, because a refresh derives it again
	 * from the reference.
	 */
	UPROPERTY(VisibleAnywhere, Transient, Category="Planet") bool bIsStar = false;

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

	/** The capture tuning this planet shares with others; null uses the class defaults of FPlanetCaptureTuning. */
	UPROPERTY(EditAnywhere, Category="Capture") TObjectPtr<UPlanetCaptureSettings> CaptureSettings;

	/** Values of CaptureSettings this planet replaces; only the ticked ones apply. */
	UPROPERTY(EditAnywhere, Category="Capture") FPlanetCaptureOverrides CaptureOverrides;

	/** CaptureSettings with CaptureOverrides applied. */
	FPlanetCaptureTuning GetCaptureTuning() const;

	/** VisualRadius times the tuning's CaptureRadiusScale; 0 for the star, which never captures. */
	float GetCaptureRadius() const;

	bool CanCapture() const { return GetCaptureRadius() > 0.f; }

	/** Draws the capture sphere, in the editor and in play; seikan.Planet.ShowCaptureSphere 1 also draws it in play. */
	UPROPERTY(EditAnywhere, Category="Capture") bool bDrawCaptureSphere = false;

	/** The beam's rings. Its local +X must point along the flow; it must loop and warm up to fill the beam. */
	UPROPERTY(EditDefaultsOnly, Category="Capture") TObjectPtr<UNiagaraSystem> AbsorbEffect;

	/** Starts the beam on the surface at HitDirection from the centre, already full of rings; null without an asset. */
	UNiagaraComponent* StartAbsorbBeam(const FVector& HitDirection);

	/** Stops the beam making rings after the tuning's EffectStopDelayS; the rings in flight finish their path. */
	void StopAbsorbBeam(UNiagaraComponent* Beam);

	/** Called when a captured cargo reaches the surface; HitDirection points from the centre to where it hit. */
	void PlayImpulse(const FVector& HitDirection);

	/** Shows CaptureSphere when bDrawCaptureSphere or the console variable asks for it. */
	void ApplyCaptureSphereVisibility();

	/**
	 * The two glow shells, decided by bEnabled and never by bIsStar. A planet tints its core from
	 * Color; the star carries authored colours on both shells.
	 */
	UPROPERTY(EditAnywhere, Category="Glow") FGlowPreset Glow;
	UPROPERTY(EditAnywhere, Category="Glow") FGlowPreset GlowHaze;

	/**
	 * The one material both shells instance. EditDefaultsOnly: the glow material belongs to the class
	 * or a Blueprint subclass, not to a placed actor, because the shells' material slots are code-owned.
	 */
	UPROPERTY(EditDefaultsOnly, Category="Glow") TObjectPtr<UMaterialInterface> GlowMaterial;

	/**
	 * The body asset and the two body materials belong to the class or a Blueprint subclass, not to a
	 * placed actor: the mesh scale and the material slots are code-owned.
	 */
	UPROPERTY(EditDefaultsOnly, Category="Planet") TObjectPtr<UStaticMesh> BodyMesh;
	UPROPERTY(EditDefaultsOnly, Category="Planet") TObjectPtr<UMaterialInterface> PlanetMaterial;
	UPROPERTY(EditDefaultsOnly, Category="Planet") TObjectPtr<UMaterialInterface> StarMaterial;

	/** Set by the preset workflow to match this actor to a preset entry; placement never reads them. */
	UPROPERTY(VisibleInstanceOnly, AdvancedDisplay, Category="Orbit") FName SourceOrbitId;
	UPROPERTY(VisibleInstanceOnly, AdvancedDisplay, Category="Planet") FName SourcePlanetId;

	UPROPERTY(VisibleAnywhere, Category="Planet") TObjectPtr<USceneComponent> Root;
	/** Scale stays 1, so SetSphereRadius takes world units directly. */
	UPROPERTY(VisibleAnywhere, Category="Planet") TObjectPtr<USphereComponent> Collider;
	UPROPERTY(VisibleAnywhere, Category="Planet") TObjectPtr<UStaticMeshComponent> Body;
	/** Shape and gizmo only: no collision. A flying cargo tests itself against CaptureRadius. */
	UPROPERTY(VisibleAnywhere, Category="Capture") TObjectPtr<USphereComponent> CaptureSphere;

	/**
	 * The glow shells are the effects that attach under Root here. ApplyGlow() owns their scale and
	 * visibility, so the editor eye icon is not the switch: bEnabled on Glow or GlowHaze is.
	 */
	UPROPERTY(VisibleAnywhere, Category="Glow") TObjectPtr<UStaticMeshComponent> GlowShell;
	UPROPERTY(VisibleAnywhere, Category="Glow") TObjectPtr<UStaticMeshComponent> GlowHazeShell;

	/** Recomputes the mesh scale, the material instance and the placement. Writes no authored field. */
	void RefreshDerived();

	/** Derives OrbitAngleDegrees from the current world location, projected onto the orbit plane. */
	void CaptureAngleFromWorldLocation();

	/**
	 * Syncs the Outliner attachment to the orbit reference. Called from construction, play, a
	 * property edit, the preset workflow and the undo path; the move path excludes it because a
	 * gizmo drag already owns a transaction. RefreshDerived() never calls it.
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

	/** The angle the runtime revolution is at: the authored angle plus the elapsed play time. */
	float CurrentOrbitAngleDegrees() const;

	void UpdateTickState();
	void ApplyAppearance();
	void ApplyBodyMaterial();

	/** Binds, scales and shows or hides the two glow shells from Glow and GlowHaze. */
	void ApplyGlow();

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ColorMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlowShellMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlowHazeMaterial;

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
	/** One report per actor: a glow material that is missing or cannot build an instance is not
	 * re-logged on every refresh. */
	bool bReportedMissingGlowMaterial = false;

	/** Elapsed play time the runtime speed advances from, restarted at BeginPlay. */
	double RevolvedSeconds = 0.0;
};
