#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/StarLight.h"
#include "UObject/PropertyText.h"
#include "World/PlanetCaptureSettings.h"
#include "Planet.generated.h"

class AStar;
class AStellarOrbitActor;
class UCargoReceiverComponent;
class UMaterialInterface;
class USceneComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

struct FPlanetSpawnParams
{
	FName PlanetId;
	/** None keeps the class's VisualId. */
	FName VisualId;
	AStellarOrbitActor* Orbit = nullptr;
	float TimeScale = 1.f;
	float InitialPhaseDeg = 0.f;
	float OrbitalSpeedDegS = 0.f;
	FVector SpinAxis = FVector::UpVector;
	float SpinSpeedDegS = 0.f;
	float Scale = 1.f;
	float CollisionScale = 1.f;
	TArray<TObjectPtr<AStar>> Stars;
};

// Bodies are transient and rebuilt from the system definition, so actor-level settings would never persist.
UCLASS(Blueprintable, HideCategories=(Rendering, Actor, Replication, Networking, Input, Physics, Game, HLOD, Cooking, DataLayers, WorldPartition, LevelInstance, Tick))
class SEIKANKYUBIN_API APlanet : public AActor
{
	GENERATED_BODY()

public:
	APlanet();
	/** Stores the system's params; call it between SpawnActorDeferred and FinishSpawning, whose construction applies them. */
	void InitializeFromSystem(const FPlanetSpawnParams& Params);
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category="Planet")
	float GetBodyRadiusCm() const;

	UFUNCTION(BlueprintPure, Category="Collision")
	float GetCollisionRadiusCm() const;
	/** Returns the planet's collision sphere. */
	USphereComponent* GetCollisionSphere() const { return Collision; }

	/** Mesh radius of VisualId in the class's VisualDefinition; None uses the class's own VisualId. */
	static TOptional<float> GetBaseRadiusCmFromClass(TSubclassOf<APlanet> PlanetClass, FName VisualId = NAME_None);

	/** Whether the class's VisualDefinition has VisualId. */
	static bool ClassHasVisual(TSubclassOf<APlanet> PlanetClass, FName VisualId);

	/** The only source of this planet's mesh, material and glow; without it the planet has no mesh. */
	UPROPERTY(EditDefaultsOnly, Category="Visual") TObjectPtr<UPlanetVisualDefinition> VisualDefinition;
	/** The look in VisualDefinition; its mesh sets the body radius. */
	UPROPERTY(EditDefaultsOnly, Category="Visual", meta=(GetOptions="GetVisualIdOptions")) FName VisualId;

	UFUNCTION() TArray<FPropertyTextFName> GetVisualIdOptions() const;

	/** Runs after each construction that applied the system's params: visual, radii, collision and orbit position are set. */
	UFUNCTION(BlueprintImplementableEvent, Category="Planet")
	void OnInitializedFromSystem();

	UPROPERTY(VisibleInstanceOnly, Category="Planet") FName PlanetId;
	UPROPERTY(VisibleInstanceOnly, Category="Orbit") TObjectPtr<AStellarOrbitActor> Orbit;
	UPROPERTY(VisibleInstanceOnly, Category="Orbit") float TimeScale = 1.f;
	UPROPERTY(VisibleInstanceOnly, Category="Orbit") float InitialPhaseDeg = 0.f;
	UPROPERTY(VisibleInstanceOnly, Category="Orbit") float OrbitalSpeedDegS = 0.f;
	UPROPERTY(VisibleInstanceOnly, Category="Rotation") FVector SpinAxis = FVector::UpVector;
	UPROPERTY(VisibleInstanceOnly, Category="Rotation") float SpinSpeedDegS = 0.f;
	UPROPERTY(VisibleInstanceOnly, Category="Transform") float Scale = 1.f;
	UPROPERTY(VisibleInstanceOnly, Category="Collision") float CollisionScale = 1.f;

	/** The capture tuning this planet shares with others; null uses the class defaults of FPlanetCaptureTuning. */
	UPROPERTY(EditDefaultsOnly, Category="Capture") TObjectPtr<UPlanetCaptureSettings> CaptureSettings;

	/** Values of CaptureSettings this planet replaces; only the ticked ones apply. */
	UPROPERTY(EditDefaultsOnly, Category="Capture") FPlanetCaptureOverrides CaptureOverrides;

	/** Draws the capture sphere, in the editor and in play; skkb.Stellar.ShowCaptureSphere 1 also draws it in play. */
	UPROPERTY(EditDefaultsOnly, Category="Capture") bool bDrawCaptureSphere = false;

	/** CaptureSettings with CaptureOverrides applied. */
	FPlanetCaptureTuning GetCaptureTuning() const;

	/** GetBodyRadiusCm() times the tuning's CaptureRadiusScale; a scale of 0 turns the capture off. */
	float GetCaptureRadius() const;

	bool CanCapture() const { return GetCaptureRadius() > 0.f; }

	/** The target that counts the cargo delivered to this planet; its OnCargoReceived plays the impulse. */
	UCargoReceiverComponent* GetCargoReceiver() const { return CargoReceiver; }

	/** Called when a captured cargo reaches the surface; HitDirection points from the centre to where it hit. */
	void PlayImpulse(const FVector& HitDirection);

	/** Hides the impulse at once; another effect answers this hit. */
	void StopImpulse();

	/** Shows CaptureSphere when bDrawCaptureSphere or the console variable asks for it. */
	void ApplyCaptureSphereVisibility();

	/** The shell that draws the visual's atmosphere; null when the visual has none. Not spun. */
	UStaticMeshComponent* GetAtmosphereShell() const { return AtmosphereShell; }

	/** The flat cylinder that draws the visual's ring across the spin axis; null when the visual has none. Not spun. */
	UStaticMeshComponent* GetRing() const { return RingMesh; }

	/** The flat cylinders that draw the visual's orbit lines, one per line with a material. Not spun. */
	TArray<UStaticMeshComponent*> GetOrbitLines() const { return TArray<UStaticMeshComponent*>(OrbitLineMeshes); }

	/** The shell that draws the visual's shield; null when the visual has none. Not spun. */
	UStaticMeshComponent* GetShield() const { return ShieldShell; }

	/** A shell just outside the body that draws the surface impulse; hidden until PlayImpulse. Not spun. */
	UPROPERTY(VisibleAnywhere, Category="Capture") TObjectPtr<UStaticMeshComponent> ImpulseShell;
	/** Shape and gizmo only: no collision. A flying cargo tests itself against GetCaptureRadius(). */
	UPROPERTY(VisibleAnywhere, Category="Capture") TObjectPtr<USphereComponent> CaptureSphere;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USceneComponent> RotationPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> PrimaryMesh;
	UPROPERTY(VisibleAnywhere, Category="Cargo") TObjectPtr<UCargoReceiverComponent> CargoReceiver;

private:
	void ApplyVisualDefinition();
	void ApplyGlow(const FPlanetGlow& Glow, UStaticMesh* BodyMesh, UMaterialInterface* GlowMaterial);
	void DestroyGlow();
	void ApplyAtmosphere(const FPlanetAtmosphere& Atmosphere, UStaticMesh* BodyMesh);
	void DestroyAtmosphere();
	void ApplyRing(const FPlanetRing& Ring);
	void DestroyRing();
	UStaticMeshComponent* CreateUnspunOverlay(UStaticMesh* Mesh, UMaterialInterface* Material);
	void ApplyOrbitLines(const TArray<FPlanetOrbitLine>& Lines);
	void DestroyOrbitLines();
	void ApplyOrbitLineShapes();
	void ApplyShield(const FPlanetShield& Shield, UStaticMesh* BodyMesh);
	void DestroyShield();
	void ApplySurfacePoleAxis();
	void ApplySunLight();
	void ApplyScaleAndCollision();
	void PlaceAtInitialPhase();
	bool HasMotion() const;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> GlowMesh;
	float GlowExtent = 1.f;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> AtmosphereShell;
	float AtmosphereShellExtent = 1.f;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> RingMesh;
	// Over the body radius; both 0 without a ring, which the surface material reads as no ring shadow.
	float RingInnerRadius = 0.f;
	float RingOuterRadius = 0.f;
	float RingThickness = 0.f;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> OrbitLineMeshes;
	// One entry per mesh in OrbitLineMeshes.
	TArray<FPlanetOrbitLine> OrbitLineShapes;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShieldShell;
	float ShieldExtent = 1.f;
	UPROPERTY(Transient) TArray<TObjectPtr<AStar>> Stars;
	double ElapsedS = 0.0;
	bool bInitializedFromSystem = false;
	bool bReportedMissingMesh = false;
	bool bReportedMissingVisual = false;
	FTimerHandle ImpulseHideTimer;
};
