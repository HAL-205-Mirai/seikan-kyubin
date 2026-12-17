#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ship/Exhaust/SKKBDriftBoost.h"
#include "SKKBDriftBoostComponent.generated.h"

class ASKKBShipPawn;
class UCameraComponent;
class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class USKKBShipTuning;

/**
 * Keeps the last released drift boost while it accelerates the ship, and hands the exhaust flame its tint. It also owns
 * the nozzle burst: one procedural mesh under the exhaust's shared bounds that plays for a fixed time from the event.
 * With the burst come two more effects of its clock: the ship's camera moves back along its view axis for a moment, and
 * a camera-facing quad at the nozzle exit refracts the picture behind it in a ripple.
 * The only trigger is AFlightShipPawn::OnDriftBoost; the pure rules (fade, warp, the live test, the burst's shape) are in
 * SKKBDriftBoost. Ticks in game time, so a pause stops it and slow motion slows it.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBDriftBoostComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBDriftBoostComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	/** The tint the flame draws now; Level 0 when there is no release. */
	SKKBDriftBoost::FFlameTint GetFlameTint() const;

	bool HasRelease() const { return Release.IsSet(); }
	const TOptional<SKKBDriftBoost::FRelease>& GetRelease() const { return Release; }

	/** Drops the release and the burst at once: a relocation leaves no tint and no burst behind. */
	void ClearRelease();

	/** Freezes a release and its burst of Level at AgeFrames prototype frames, full activity, for captures. Real events are ignored while held. */
	void SetHold(int32 Level, double AgeFrames);

	/** Ends the hold and drops its release and burst. */
	void ClearHold();

	bool IsHeld() const { return bHeld; }

	/** The burst's clock, set while a burst plays. */
	const TOptional<SKKBDriftBoost::FRelease>& GetBurst() const { return Burst; }

	/** The burst's mesh; null until the first burst plays. */
	UProceduralMeshComponent* GetBurstMesh() const { return BurstMesh; }

	/** The ripple's quad; null until the first burst with a ripple plays. */
	UMaterialBillboardComponent* GetWaveBillboard() const { return WaveBillboard; }

	/** The ship's camera that the pullback moves; null before BeginPlay finds it. */
	UCameraComponent* GetPullbackCamera() const { return PullbackCamera.Get(); }

	/** The camera's relative location as BeginPlay found it: where every pullback returns to. */
	const FVector& GetCameraBaseRelativeLocation() const { return CameraBaseRelativeLocation; }

	UPROPERTY(EditDefaultsOnly, Category = "DriftBoost")
	TObjectPtr<UMaterialInterface> BurstMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "DriftBoost")
	TObjectPtr<UMaterialInterface> WaveMaterial;

private:
	UFUNCTION()
	void HandleDriftBoost(int32 Level);

	ASKKBShipPawn* GetShip() const;

	/** The exhaust's warp rule: the rainbow is mixed in, or the ship rides at the warp speed. */
	bool IsWarpActive(const ASKKBShipPawn& Ship, const USKKBShipTuning& Tuning) const;

	/** Makes the burst mesh under the exhaust's bounds the first time a burst plays. False when it cannot be made yet. */
	bool EnsureBurstMesh(const ASKKBShipPawn& Ship);

	/** Builds and uploads this frame's burst and writes its material; hides the mesh when no burst plays. */
	void UpdateBurst();

	/** Makes the ripple's quad at the nozzle exit the first time a ripple plays. False when it cannot be made yet. */
	bool EnsureWaveBillboard(const ASKKBShipPawn& Ship);

	/** Sizes the ripple's quad and writes its material for Playing, or hides the quad when the ripple is 0. */
	void UpdateWave(const SKKBDriftBoost::FBurst& Playing);

	/** Puts the camera PullbackM metres back along its view axis from its BeginPlay location; 0 puts it back. */
	void ApplyCameraPullback(double PullbackM);

	TOptional<SKKBDriftBoost::FRelease> Release;

	/** The burst's own clock: it plays its full time even after the tint's release is gone. */
	TOptional<SKKBDriftBoost::FRelease> Burst;
	bool bHeld = false;
	bool bWarnedMissingBurstMaterial = false;
	bool bWarnedMissingWaveMaterial = false;

	/** The pullback written to the camera now, m, so an unchanged value writes nothing. */
	double AppliedPullbackM = 0.0;
	float AppliedWaveHalfExtentCm = -1.f;
	FVector CameraBaseRelativeLocation = FVector::ZeroVector;
	TWeakObjectPtr<UCameraComponent> PullbackCamera;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> BurstMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BurstMid;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> WaveBillboard;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WaveMid;
};
