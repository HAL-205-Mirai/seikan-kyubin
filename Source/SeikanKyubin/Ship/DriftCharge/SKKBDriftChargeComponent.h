#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ship/DriftCharge/SKKBDriftCharge.h"
#include "SKKBDriftChargeComponent.generated.h"

class ASKKBShipPawn;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class USphereComponent;
class USKKBShipTuning;

/**
 * The drift charge around the ship: while it drifts and thrusts, a coloured sphere with a windward airflow surrounds the
 * hull and grows with the charge level; a level up and a release raise an explosion event, drawn as a second, larger
 * sphere of facets that breaks apart. Folded shards fly into the ship while it charges, and chips fly out when the
 * explosion fractures. The rules are in SKKBDriftCharge and SKKBDriftShards; this component reads the flight telemetry,
 * keeps the state and writes the meshes and materials: the two spheres and one mesh of shards and chips. Each is one
 * procedural mesh under a shared bounds sphere at the hull's centre, turned to the camera every frame; the explosion
 * plays on although the charge sphere is hidden. While charging, the hull flashes in the charge colour: one frame at each
 * period of the charge clock, written through ASKKBShipPawn::SetHullGlow under the source "DriftCharge". The only release
 * trigger is AFlightShipPawn::OnDriftBoost. Ticks in game time, so a pause stops it; it ticks while paused only to take the
 * hull's flash off, so a paused game never holds the pulse.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBDriftChargeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBDriftChargeComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	const SKKBDriftCharge::FState& GetState() const { return State; }

	/** -1: the airflow starts on the left of the picture, 1: on the right. */
	int32 GetWindwardSide() const { return Side; }

	/** Drops the charge, the explosion and a hold at once: a relocation leaves nothing behind. */
	void Clear();

	/** Freezes State and the windward side for captures. Real events and telemetry are ignored while held. */
	void SetHold(const SKKBDriftCharge::FState& HeldState, int32 HeldSide);

	/** Ends the hold and drops its state. */
	void ClearHold();

	bool IsHeld() const { return bHeld; }

	/** Reads the hull's box again: the model's size or the sphere's diameter changed. */
	void RefreshShape();

	/** The sphere's centre in the visual root's frame and its radius, cm, as the last refresh measured them; 0 radius without a hull. */
	const FVector& GetShellCentreCm() const { return ShellCentreCm; }
	float GetShellRadiusCm() const { return ShellRadiusCm; }

	/** The sphere's mesh and its bounds; null until the sphere is first shown. */
	UProceduralMeshComponent* GetShellMesh() const { return ShellMesh; }
	USphereComponent* GetShellBounds() const { return ShellBounds; }

	/** The explosion's sphere: the same mesh and material as the charge sphere; null until the first charge or explosion. */
	UProceduralMeshComponent* GetExplosionMesh() const { return ExplosionMesh; }

	/** The shards and chips: one mesh with a fixed vertex count; null until the first charge or explosion. */
	UProceduralMeshComponent* GetStrokeMesh() const { return StrokeMesh; }

	UPROPERTY(EditDefaultsOnly, Category = "DriftCharge")
	TObjectPtr<UMaterialInterface> ShellMaterial;

	/** The additive, depth-tested material of the shards and chips. */
	UPROPERTY(EditDefaultsOnly, Category = "DriftCharge")
	TObjectPtr<UMaterialInterface> StrokeMaterial;

private:
	UFUNCTION()
	void HandleDriftBoost(int32 Level);

	ASKKBShipPawn* GetShip() const;

	/** Makes the bounds and the sphere the first time they are needed. False when they cannot be made yet. */
	bool EnsureShell(const ASKKBShipPawn& Ship);

	/** Measures the hull's box and sizes the bounds. False without a hull box. */
	bool MeasureShape(const ASKKBShipPawn& Ship, const USKKBShipTuning& Tuning);

	/** A hidden procedural mesh under the shared bounds, sorted SortOffset cm nearer than the bounds' centre. */
	UProceduralMeshComponent* NewChargeMesh(const TCHAR* Name, float SortOffset);

	/** One sphere mesh under the shared bounds, with its own material instance. */
	UProceduralMeshComponent* CreateSphereMesh(const TCHAR* Name, float SortOffset, TObjectPtr<UMaterialInstanceDynamic>& OutMaterial);

	/** The shards and chips' mesh, with the vertex count of the most it ever draws. Null without StrokeMaterial. */
	UProceduralMeshComponent* CreateStrokeMesh(float SortOffset);

	/** Lights the hull with this frame's pulse, or takes the last one off. A hold shows the pulse on every frame. */
	void UpdateHullFlash(ASKKBShipPawn& Ship, const USKKBShipTuning& Tuning, const SKKBDriftCharge::FShell& Shell);

	/** Takes the hull's flash off, without touching the flash period. */
	void ClearHullFlash();

	/** Turns the meshes to the camera and writes their materials; each is hidden while it has nothing to show. */
	void UpdateShell();

	void HideMeshes();

	/** The charge sphere: hidden when Shell.Gain is 0. */
	void UpdateChargeSphere(const SKKBDriftCharge::FShell& Shell, const USKKBShipTuning& Tuning, const FQuat& CameraRotation);

	/** The explosion sphere: hidden when there is no explosion or its kick is 0. */
	void UpdateExplosionSphere(const USKKBShipTuning& Tuning, const FQuat& CameraRotation);

	/** The charge's shards and the explosion's chips: hidden when there are neither. */
	void UpdateStrokes(const SKKBDriftCharge::FShell& Shell, const USKKBShipTuning& Tuning, const FQuat& CameraRotation);

	/** The camera whose rotation the sphere takes; the ship's own camera component. */
	UCameraComponent* GetCamera() const;

	SKKBDriftCharge::FState State;
	int32 Side = -1;
	/** Side as the spheres show it, -1..1: between the two while they carry over. */
	float ShownSide = -1.f;
	/** The level OnDriftBoost gave since the last tick, 0 for none. */
	int32 PendingReleaseLevel = 0;
	bool bHeld = false;
	bool bShapeDirty = true;
	bool bWarnedMissingMaterial = false;
	bool bWarnedMissingStrokeMaterial = false;
	FVector ShellCentreCm = FVector::ZeroVector;
	float ShellRadiusCm = 0.f;
	/** The flash period of the last rendered frame while the layer runs; a new period makes the next pulse. */
	TOptional<int32> LastFlashPeriod;

	UPROPERTY(Transient)
	TObjectPtr<USphereComponent> ShellBounds;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> ShellMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShellMid;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> ExplosionMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ExplosionMid;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> StrokeMesh;

	TWeakObjectPtr<UCameraComponent> Camera;
};
