#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoColour.h"
#include "Cargo/ShipCargoTuning.h"
#include "GameFramework/Actor.h"
#include "Ship/InertialOffset.h"
#include "CargoRing.generated.h"

class ACargoActor;
class UCargoDefinition;
class UCargoReceiverComponent;
class UInstancedStaticMeshComponent;

/** What the ring needs from a free cargo to take it. */
USTRUCT(BlueprintType)
struct FCargoPickup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	TObjectPtr<const UCargoDefinition> Definition;

	/** The cargo's mesh as drawn, in world space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	FTransform MeshTransform;
};

/** One held cargo and its ring angle, blended from FromDeg to ToDeg while the ring re-spaces. */
USTRUCT()
struct FCargoRingSlot
{
	GENERATED_BODY()

	/** Null draws the default look. */
	UPROPERTY()
	TObjectPtr<const UCargoDefinition> Definition;

	float FromDeg = 0.f;
	float ToDeg = 0.f;

	/** Where the cargo sits in the ring's radius range and height range, 0 to 1; drawn once when it joins. */
	float RadiusAlpha = 0.f;
	float HeightAlpha = 0.f;

	/** Where a picked-up cargo's mesh was when it joined, in world space; it blends from here to its place over PickupBlendS. */
	TOptional<FTransform> JoinFrom;
	float JoinElapsedS = 0.f;
};

/**
 * The held cargo, spread evenly on a spinning ring around the ship (a Saturn ring). A held cargo is data only: the ring
 * draws every cargo of one definition as the instances of one instanced mesh. OrbitRoot carries the tilt and the spin
 * for every cargo at once; each cargo keeps only its angle on the ring. When the count changes, the cargo slide from
 * where they are drawn to their new even spacing over RespaceS, and shrink together once they no longer fit. Cargo of
 * one definition sit next to each other, as one arc of the ring. A launched cargo becomes an ACargoActor.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ACargoRing : public AActor
{
	GENERATED_BODY()

public:
	ACargoRing();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (ClampMin = "0", Units = "cm"))
	float InnerRadiusCm = 200.f;

	/** Each cargo keeps one radius between the two, uniform in the ring's area; below InnerRadiusCm counts as equal to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (ClampMin = "0", Units = "cm"))
	float OuterRadiusCm = 200.f;

	/** Each cargo keeps one height in this range, along the ring's normal; this makes the ring thick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (Units = "cm"))
	FFloatInterval HeightRangeCm = FFloatInterval(0.f, 0.f);

	/** Seeds each cargo's radius and height, so every play places them the same. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring")
	int32 Seed = 12345;

	/** Positive turns clockwise seen from above (+Z), negative counter-clockwise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (Units = "deg/s"))
	float OrbitSpeedDegS = 60.f;

	/** The ring's tilt from the ship's XY plane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring")
	FRotator OrbitPlaneRotation = FRotator::ZeroRotator;

	/** 0 re-spaces at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring", meta = (ClampMin = "0", Units = "s"))
	float RespaceS = 0.3f;

	/** The ship's cargo numbers; unset uses the class defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring")
	TObjectPtr<UShipCargoTuning> Tuning;

	const UShipCargoTuning& GetTuning() const { return Tuning ? *Tuning : *GetDefault<UShipCargoTuning>(); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring")
	TSubclassOf<ACargoActor> CargoClass;

	/** Unset keeps ACargoActor's default look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring")
	TObjectPtr<UCargoDefinition> DefaultDefinition;

	/** The largest a held cargo is, times its definition's DisplayEdgeCm; a crowded ring draws them smaller. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Size", meta = (ClampMin = "0.01"))
	float MaxCargoScale = 1.f;

	/** The share of its arc on the inner radius a cargo's edge may fill before every cargo shrinks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Size", meta = (ClampMin = "0.01", ClampMax = "1"))
	float FillRatio = 0.8f;

	/** Past this many held cargo, the cargo keep their size and the ring grows thicker instead, like an asteroid belt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Size", meta = (ClampMin = "1"))
	int32 ShrinkStopCount = 60;

	/** Added to HeightRangeCm for each further ShrinkStopCount cargo held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Size", meta = (ClampMin = "0", Units = "cm"))
	float ThicknessPerExtraRingCm = 30.f;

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

	/** True when the cooldown after the last launch is over. */
	bool IsLaunchReady() const { return LaunchCooldownLeftS <= 0.f; }

	/** True when a held cargo's definition (the default look's when it has none) has this PlanetColour; None never matches. */
	bool HasCargoOf(EPlanetColour Colour) const;

	/**
	 * Launches the held cargo of Receiver's colour that sits nearest the receiver's direction on the ring, at once from
	 * where it is drawn, and reserves its place at Receiver. False, and nothing changed, while the cooldown runs, when
	 * no held cargo has that colour, when Receiver accepts no more cargo, or while the round is out of play.
	 */
	bool TryLaunchAt(UCargoReceiverComponent& Receiver);

	/** Adds up to Count cargo of the default look, never past Capacity or its colour's capacity; returns how many were added. */
	UFUNCTION(BlueprintCallable, Category = "Cargo|Ring")
	int32 AddCargo(int32 Count = 1);

	/** Seconds a picked-up cargo takes to slide, scale and turn into its place on the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Pickup", meta = (ClampMin = "0", Units = "s"))
	float PickupBlendS = 0.5f;

	/**
	 * Takes a cargo onto the ring: it joins after the last cargo of its definition, or as the last slot, and blends
	 * from where its mesh is over PickupBlendS, while the ring keeps spinning. False, and nothing changed, when the ring
	 * or the cargo's colour share is full, or the ring is locked, or the round is out of play.
	 */
	bool PickUp(const FCargoPickup& Pickup);

	/** Seconds the held cargo take to spiral into the ring's centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Absorb", meta = (ClampMin = "0", Units = "s"))
	float AbsorbDurationS = 0.8f;

	/** The spin at the end of the spiral, times OrbitSpeedDegS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Ring|Absorb", meta = (ClampMin = "1"))
	float AbsorbSpinMultiplier = 6.f;

	/**
	 * Locks the ring and draws the held cargo into its centre over AbsorbDurationS: the spin speeds up while each
	 * cargo's radius, height and size fall to zero, then the cargo are destroyed. The cargo it launched that still fly
	 * are destroyed at once. A locked ring takes no pickup and no launch until RemoveAllCargo. Does nothing on a locked
	 * ring.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cargo|Ring")
	void AbsorbAll();

	/** Destroys every held cargo and every cargo it launched that still flies at once, and unlocks the ring. */
	UFUNCTION(BlueprintCallable, Category = "Cargo|Ring")
	void RemoveAllCargo();

	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	bool IsLocked() const { return bLocked; }

	/** True from the start of an absorb until the cargo is cleared; IsLocked stays true after it. */
	bool IsAbsorbing() const { return AbsorbElapsedS.IsSet(); }

	/** Destroys the cargo at Index and re-spaces the rest; false, and nothing changed, for an invalid index. */
	UFUNCTION(BlueprintCallable, Category = "Cargo|Ring")
	bool RemoveCargoAt(int32 Index);

	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	int32 GetHeldCount() const { return Slots.Num(); }

	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	int32 GetCapacity() const { return UpgradedCapacity > 0 ? UpgradedCapacity : GetTuning().Capacity; }

	/** Replaces the tuning's Capacity (the ship's PickupRange upgrade); 0 goes back to it. Held cargo past it stay. */
	void SetUpgradedCapacity(int32 InCapacity) { UpgradedCapacity = InCapacity; }

	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	bool IsFull() const { return Slots.Num() >= GetCapacity(); }

	/** The most cargo of one colour the ring holds: the capacity times the tuning's MaxColourShare, at least 1. */
	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	int32 GetColourCapacity() const;

	/** Held cargo whose definition (the default look's when it has none) has this PlanetColour; None counts as a colour. */
	int32 GetHeldCountOf(EPlanetColour Colour) const;

	/** True when neither the ring nor Colour's share of it is full. */
	bool CanTake(EPlanetColour Colour) const;

	/** The cargo's angle on the ring now, in [0, 360), without the ring's spin; false for an invalid index. */
	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	bool GetSlotAngleDeg(int32 Index, float& OutDeg) const;

	/** The cargo's definition; null for an invalid index or a cargo with no definition. */
	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	const UCargoDefinition* GetSlotDefinition(int32 Index) const;

	/** The world transform of the cargo's mesh as drawn; identity for an invalid index. */
	UFUNCTION(BlueprintPure, Category = "Cargo|Ring")
	FTransform GetSlotTransform(int32 Index) const;

	USceneComponent* GetOrbitRoot() const { return OrbitRoot; }

	/** FromDeg plus the shortest turn to TargetDeg, so a slide across 0 degrees never goes the long way round. */
	static float GetShortestTargetDeg(float FromDeg, float TargetDeg);

	/** One frame of lag, spin and re-spacing; Tick runs it, and so do the specs. */
	void StepRing(float DeltaSeconds);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	float GetRespaceAlpha() const;
	float GetDrawnAngleDeg(const FCargoRingSlot& Slot) const;
	void Respace();
	/** Writes every slot's drawn transform into its kind's instanced mesh. */
	void DrawCargo();
	void ClearCargo();
	/** Destroys the cargo this ring launched that still fly; their EndPlay releases each receiver's reservation. */
	void DestroyFlyingCargo();
	/** The round clock on the world's game state is in play; true without a game state or a clock. */
	bool IsRoundInPlay() const;
	void DrawSlotPlace(FCargoRingSlot& Slot);
	int32 FindJoinIndex(const UCargoDefinition* Definition) const;
	/** The largest edge that fits one cargo's arc on the inner radius now, blended while the ring re-spaces. */
	float GetFittingEdgeCm() const;
	FVector GetHeldMeshScale(const UCargoDefinition& Kind) const;
	FVector GetSlotLocation(const FCargoRingSlot& Slot) const;
	FTransform GetSlotWorldTransform(const FCargoRingSlot& Slot) const;
	UInstancedStaticMeshComponent& FindOrAddKindMesh(const UCargoDefinition& Kind);
	/** 0 before AbsorbAll and 1 at the centre; eased in, so the spiral starts slow and ends fast. */
	float GetAbsorbAlpha() const;
	void FollowAttachParentWithLag(float DeltaSeconds);
	/** The held cargo of Receiver's colour nearest the receiver's direction on the ring; INDEX_NONE when none is held. */
	int32 FindLaunchIndex(const UCargoReceiverComponent& Receiver) const;

	UPROPERTY(VisibleAnywhere, Category = "Cargo|Ring")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Cargo|Ring")
	TObjectPtr<USceneComponent> OrbitRoot;

	UPROPERTY(Transient)
	TArray<FCargoRingSlot> Slots;

	/** One instanced mesh per kind drawn, keyed by its definition; the default look is keyed by the default definition. */
	UPROPERTY(Transient)
	TMap<TObjectPtr<const UCargoDefinition>, TObjectPtr<UInstancedStaticMeshComponent>> KindMeshes;

	/** Seconds the ring has run; each kind turns by this times its SelfSpinDegS. */
	double SelfSpinClockS = 0.0;
	float SpinDeg = 0.f;
	float RespaceElapsedS = 0.f;
	/** One cargo's share of the ring before and after the last count change: 1 / count (at most ShrinkStopCount), and 0 for an empty ring. */
	float FromArcShare = 0.f;
	float ToArcShare = 0.f;
	/** The height range's widening before and after the last count change (ShrinkStopCount, ThicknessPerExtraRingCm). */
	float FromExtraThicknessCm = 0.f;
	float ToExtraThicknessCm = 0.f;
	int32 UpgradedCapacity = 0;
	FRandomStream PlaceStream;

	bool bLocked = false;
	TOptional<float> AbsorbElapsedS;

	/** Unset until the first step on a parent, so the ring starts aligned instead of swinging in. */
	FInertialOffset PositionOffset;
	float LaggedPitchDeg = 0.f;
	float LaggedRollDeg = 0.f;

	float LaunchCooldownLeftS = 0.f;
};
