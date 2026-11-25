#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Ship/InertialOffset.h"
#include "CargoRing.generated.h"

class ACargoActor;
class UCargoDefinition;

/** One held cargo and its ring angle, blended from FromDeg to ToDeg while the ring re-spaces. */
USTRUCT()
struct FCargoRingSlot
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<ACargoActor> Cargo;

	float FromDeg = 0.f;
	float ToDeg = 0.f;

	/** Where a picked-up cargo was when it joined; it slides from here to its place while the cargo's join runs. */
	TOptional<FTransform> JoinFrom;
};

/**
 * The held cargo, spread evenly on a spinning ring around the ship (a Saturn ring). OrbitRoot carries the tilt and
 * the spin for every cargo at once; each cargo keeps only its angle on the ring. When the count changes, the cargo
 * slide from where they are drawn to their new even spacing over RespaceS.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ACargoRing : public AActor
{
	GENERATED_BODY()

public:
	ACargoRing();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (ClampMin = "0", Units = "cm"))
	float RadiusCm = 200.f;

	/** Positive turns clockwise seen from above (+Z), negative counter-clockwise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (Units = "deg/s"))
	float OrbitSpeedDegS = 60.f;

	/** The ring's tilt from the ship's XY plane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring")
	FRotator OrbitPlaneRotation = FRotator::ZeroRotator;

	/** 0 re-spaces at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (ClampMin = "0", Units = "s"))
	float RespaceS = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (ClampMin = "1", ClampMax = "12"))
	int32 Capacity = 5;

	/** Clamped to 0..Capacity when play begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (ClampMin = "0", ClampMax = "12"))
	int32 InitialCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring")
	TSubclassOf<ACargoActor> CargoClass;

	/** Unset keeps ACargoActor's default look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring")
	TObjectPtr<UCargoDefinition> DefaultDefinition;

	/** Times the definition's DisplayEdgeCm; a change while playing applies to the held cargo on the next step. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (ClampMin = "0.01"))
	float CargoScale = 1.f;

	/**
	 * How fast the ring's centre swings back to its attach point, as on a damped spring hung from the ship. The centre
	 * keeps its own velocity when the ship's changes: it falls behind a ship that speeds up, runs ahead of one that
	 * slows and swings to the outside of a turn. 0 stays on the point.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Lag", meta = (ClampMin = "0", Units = "Hz"))
	float PositionSpringHz = 0.f;

	/** 1 settles without passing the point; lower values swing past it and back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Lag", meta = (ClampMin = "0"))
	float PositionDampingRatio = 0.6f;

	/** The farthest the centre is off its attach point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Lag", meta = (ClampMin = "0", Units = "cm"))
	float MaxPositionLagCm = 200.f;

	/** Seconds the ring takes to follow the ship visual's extra pitch (a time constant); 0 follows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Lag", meta = (ClampMin = "0", Units = "s"))
	float PitchLagS = 0.15f;

	/** Seconds the ring takes to follow the ship visual's bank; 0 follows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Lag", meta = (ClampMin = "0", Units = "s"))
	float RollLagS = 0.15f;

	/** Seconds after a launch before the next one; a request in that time is dropped, so a held key fires at this rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Launch", meta = (ClampMin = "0", Units = "s"))
	float LaunchCooldownS = 0.3f;

	/**
	 * Asks for one launch at AimPoint on the next step, which picks the cargo and launches it once the cargo are placed
	 * for this frame. Requests before that step merge into the latest one.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cargo|Ring")
	void QueueLaunch(const FVector& AimPoint);

	/**
	 * QueueLaunch for several aim points at once: one cargo each, in order, all on the same step and under one cooldown.
	 * Aim points past the held count are dropped.
	 */
	void QueueVolley(TArray<FVector> AimPoints);

	/** Adds up to Count cargo, never past Capacity; returns how many were added. */
	UFUNCTION(BlueprintCallable, Category = "Cargo|Ring")
	int32 AddCargo(int32 Count = 1);

	/** Seconds a picked-up cargo takes to slide, scale and turn into its place on the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Pickup", meta = (ClampMin = "0", Units = "s"))
	float PickupBlendS = 0.5f;

	/**
	 * Takes a free cargo onto the ring: it joins as the last slot and blends from where it is over PickupBlendS, while
	 * the ring keeps spinning. False, and nothing changed, when the ring is full.
	 */
	bool PickUp(ACargoActor& FreeCargo);

	/** Destroys the cargo at Index and re-spaces the rest; false, and nothing changed, for an invalid index. */
	UFUNCTION(BlueprintCallable, Category = "Cargo|Ring")
	bool RemoveCargoAt(int32 Index);

	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	int32 GetHeldCount() const { return Slots.Num(); }

	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	int32 GetCapacity() const { return Capacity; }

	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	bool IsFull() const { return Slots.Num() >= Capacity; }

	/** The cargo's angle on the ring now, in [0, 360), without the ring's spin; false for an invalid index. */
	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	bool GetSlotAngleDeg(int32 Index, float& OutDeg) const;

	/** Null for an invalid index. */
	ACargoActor* GetCargoAt(int32 Index) const;

	USceneComponent* GetOrbitRoot() const { return OrbitRoot; }

	/** FromDeg plus the shortest turn to TargetDeg, so a slide across 0 degrees never goes the long way round. */
	static float GetShortestTargetDeg(float FromDeg, float TargetDeg);

	/** One frame of lag, spin and re-spacing; Tick runs it, and so do the specs. */
	void StepRing(float DeltaSeconds);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	float GetRespaceAlpha() const;
	float GetDrawnAngleDeg(const FCargoRingSlot& Slot) const;
	void Respace();
	void PlaceCargoOnRing();
	void DropDestroyedCargo();
	void ApplyCargoScaleIfChanged();
	void FollowAttachParentWithLag(float DeltaSeconds);
	void LaunchPendingIfReady(float DeltaSeconds);
	/** Launches the held cargo nearest AimPoint's direction; false when none is held or the launch is refused. */
	bool LaunchOneAt(const FVector& AimPoint);
	/** The held cargo nearest AimPoint's direction on the ring; INDEX_NONE when none is held. */
	int32 FindLaunchIndex(const FVector& AimPoint) const;

	UPROPERTY(VisibleAnywhere, Category = "Cargo|Ring")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Cargo|Ring")
	TObjectPtr<USceneComponent> OrbitRoot;

	UPROPERTY(Transient)
	TArray<FCargoRingSlot> Slots;

	float SpinDeg = 0.f;
	float RespaceElapsedS = 0.f;
	float AppliedCargoScale = 1.f;

	/** Unset until the first step on a parent, so the ring starts aligned instead of swinging in. */
	FInertialOffset PositionOffset;
	float LaggedPitchDeg = 0.f;
	float LaggedRollDeg = 0.f;

	TArray<FVector> PendingAimPoints;
	float LaunchCooldownLeftS = 0.f;
};
