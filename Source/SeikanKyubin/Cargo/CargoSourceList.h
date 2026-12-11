#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoActor.h"
#include "Engine/DataAsset.h"
#include "Math/Interval.h"
#include "CargoSourceList.generated.h"

class AActor;
class ACargoSourceActor;
class AStellarSystemActor;
class UCargoDefinition;
class ULineBatchComponent;
class UStellarSystemDefinition;
struct FRandomStream;

/** One generated cargo: where it floats, how it tumbles, and its size as a multiple of the source's CargoScale. */
struct FFieldCargo
{
	FCargoOrbit Orbit;
	FCargoSpin Spin;
	float Scale = 1.f;
};

/** How a value changes between two ends over 0 to 1; every preset has no other parameter. */
UENUM(BlueprintType)
enum class ECargoEase : uint8
{
	Linear,
	/** Slow at the start, fast at the end. */
	EaseIn,
	/** Fast at the start, slow at the end. */
	EaseOut,
	EaseInOut,
};

/** What ACargoSourceSpawner resolves from the world for one source before it generates. */
struct FCargoSourceContext
{
	FVector CentreCm = FVector::ZeroVector;
	TWeakObjectPtr<AActor> CentreActor;
	/** The system actor of the item's System. */
	TWeakObjectPtr<AActor> SystemActor;
	/** Every body and player start the cargo must not start inside; the source adds its own clearance. */
	TArray<FSphere> Obstacles;
	/** The distances from the centre that each moving or sweeping body passes through, grown by its radius only. */
	TArray<TInterval<double>> SweptRadii;
	/** The spawner's seed plus the item's index in the list. */
	int32 Seed = 0;

	/** The centre actor's location now, or CentreCm without one. */
	FVector GetCentreNow() const
	{
		const AActor* Actor = CentreActor.Get();
		return Actor ? Actor->GetActorLocation() : CentreCm;
	}
};

/** One item of a cargo source list: which system it belongs to, which cargo it makes, and the look of that cargo. */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced)
class SEIKANKYUBIN_API UCargoSource : public UObject
{
	GENERATED_BODY()

public:
	/** The system whose actor in the level is this item's centre. An item with no actor in the level is skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UStellarSystemDefinition> System;

	/** Unset keeps ACargoActor's default look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UCargoDefinition> Cargo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0.01"))
	float CargoScale = 1.f;

	/** Each cargo's size is CargoScale times a value in this range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FFloatInterval ScaleRange = FFloatInterval(0.7f, 1.5f);

	/** The main spin's speed about a random axis; the direction is random too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FFloatInterval SpinDegSRange = FFloatInterval(20.f, 120.f);

	/** How fast the spin axis itself turns about a second random axis; 0 to 0 spins about one axis only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FFloatInterval WobbleDegSRange = FFloatInterval(0.f, 30.f);

	virtual TArray<FFieldCargo> Generate(const FCargoSourceContext& Context) const PURE_VIRTUAL(UCargoSource::Generate, return {};);

	/** The actor class that runs this item. */
	virtual TSubclassOf<ACargoSourceActor> GetActorClass() const PURE_VIRTUAL(UCargoSource::GetActorClass, return nullptr;);

	/** Draws this item's range into the editor line batch. */
	virtual void DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const {}

	/** The actor the cargo of this item floats round, found in the item's system actor; null skips the item. The system actor itself here. */
	virtual AActor* FindCentreActor(const AStellarSystemActor& SystemActor) const;

	FCargoSpin RollSpin(FRandomStream& Stream) const;

	static FVector GetAnyPerpendicular(const FVector& Axis);
};

/** Cargo scattered in a shell round the system's centre. Each cargo floats on its own great circle through its start point. */
UCLASS(DisplayName = "Scatter")
class SEIKANKYUBIN_API UScatterCargoSource : public UCargoSource
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0"))
	int32 Count = 60;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm/s"))
	FFloatInterval SpeedRangeCmS = FFloatInterval(300.f, 1000.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float MinRadiusCm = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float MaxRadiusCm = 23200.f;

	/** Half the shell's height along the system actor's up axis; below MaxRadiusCm the shell is a flattened ellipsoid. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float MaxHeightCm = 23200.f;

	/** The least gap between a start point and a planet's bounds or a player start, and between an orbit and a moving planet's path. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float ClearanceCm = 1000.f;

	/** Start points tried per cargo; a cargo with no free point is left out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "1"))
	int32 MaxPlacementTries = 200;

	/** The time a place stays empty after its cargo was taken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "s"))
	float RespawnDelayS = 5.f;

	/**
	 * Each cargo draws from its own seed made from Context.Seed and its index, so a larger Count keeps the cargo before.
	 * Each start lies outside every obstacle grown by ClearanceCm and its orbit has a radius outside every swept interval.
	 * The look draws from its own stream, so a change to the look ranges never moves an orbit.
	 */
	virtual TArray<FFieldCargo> Generate(const FCargoSourceContext& Context) const override;

	virtual TSubclassOf<ACargoSourceActor> GetActorClass() const override;

	virtual void DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	/** Scales the part of Offset along the centre actor's up axis by MaxHeightCm over MaxRadiusCm. */
	FVector Flatten(const FVector& Offset, const FCargoSourceContext& Context) const;
};

/** Abstract base for sources that sit on one star or planet of the system, chosen by ID. */
UCLASS(Abstract)
class SEIKANKYUBIN_API UBodyCargoSource : public UCargoSource
{
	GENERATED_BODY()

public:
	/** The star or planet of System that the cargo follows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (GetOptions = "GetBodyIdOptions"))
	FName BodyId;

	/** Every star ID, then every planet ID, of System; empty without a System. */
	UFUNCTION()
	TArray<FName> GetBodyIdOptions() const;

	virtual AActor* FindCentreActor(const AStellarSystemActor& SystemActor) const override;
};

/** Cargo in a ring round a body, each on a flat circle of its own height, all turning the same way; HeightRangeCm gives the ring its thickness. */
UCLASS(DisplayName = "Ring")
class SEIKANKYUBIN_API URingCargoSource : public UBodyCargoSource
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0"))
	int32 Count = 60;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm/s"))
	FFloatInterval SpeedRangeCmS = FFloatInterval(200.f, 500.f);

	/** Measured from the body's centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float InnerRadiusCm = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float OuterRadiusCm = 9000.f;

	/** Each cargo's flat circle sits at a fixed height in this range, along the ring normal; this makes the ring thick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (Units = "cm"))
	FFloatInterval HeightRangeCm = FFloatInterval(-300.f, 300.f);

	/** The ring plane's rotation, local to the body: zero lies flat in the body's XY plane. The ring does not turn with the body after it is generated. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	FRotator PlaneRotation = FRotator::ZeroRotator;

	/** The time a place stays empty after its cargo was taken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "s"))
	float RespawnDelayS = 5.f;

	/**
	 * Each cargo draws from its own seed made from Context.Seed and its index. Every orbit is a flat circle whose normal
	 * is the centre actor's rotation applied to PlaneRotation, read once here. Obstacles and swept radii are ignored.
	 */
	virtual TArray<FFieldCargo> Generate(const FCargoSourceContext& Context) const override;

	virtual TSubclassOf<ACargoSourceActor> GetActorClass() const override;

	virtual void DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	/** The ring's unit normal for a body that has BodyRotation: PlaneRotation local to the body. */
	FVector GetRingNormal(const FQuat& BodyRotation) const;

protected:
	FVector GetRingNormal(const FCargoSourceContext& Context) const;
};

/** One belt segment's arc, in degrees round the ring from the angle 0 direction. */
struct FCargoBeltSegment
{
	double StartDeg = 0.0;
	double ArcDeg = 0.0;
};

/** Cargo in clumps, the clumps grouped into arc segments with gaps between them, the whole belt turning as one. */
UCLASS(DisplayName = "Belt")
class SEIKANKYUBIN_API UBeltCargoSource : public URingCargoSource
{
	GENERATED_BODY()

public:
	/** Arc segments round the belt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "1"))
	int32 SegmentCount = 6;

	/** The arc of one segment; what is left of 360 / SegmentCount is the gap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "deg"))
	float SegmentArcDeg = 35.f;

	/** 0 splits the belt evenly; towards 1 each segment starts later inside its own share of the circle and its arc gets shorter, by a draw of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", ClampMax = "1"))
	float SegmentRandomness = 0.f;

	/** Clumps in one segment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "1"))
	int32 ClustersPerSegment = 4;

	/** The radius of one clump. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float ClusterRadiusCm = 1500.f;

	/** Added to the spawner's seed for this belt only, so another value gives another layout and leaves the other sources as they are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	int32 SeedOffset = 0;

	/** Where segment SegmentIndex lies for the belt seed (the spawner's seed plus the item index plus SeedOffset). */
	FCargoBeltSegment GetSegment(int32 BeltSeed, int32 SegmentIndex) const;

	virtual TArray<FFieldCargo> Generate(const FCargoSourceContext& Context) const override;
};

/**
 * One stream of cargo particles: each is born at the body's centre, leaves in a random direction inside a cone and is
 * destroyed when its lifetime ends.
 */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FCargoThrustEmitter
{
	GENERATED_BODY()

	/** The most cargo alive at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emission", meta = (ClampMin = "0"))
	int32 MaxCount = 25;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emission", meta = (ClampMin = "0.05", Units = "s"))
	float EmitIntervalS = 0.8f;

	/** Cargo per emission, limited by the room left under MaxCount. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emission", meta = (ClampMin = "1"))
	int32 BurstCount = 1;

	/** The cone's half angle about its axis; 180 sends the cargo in every direction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Emission", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float ConeHalfAngleDeg = 35.f;

	/** Each cargo's base speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = "0", Units = "cm/s"))
	FFloatInterval SpeedRangeCmS = FFloatInterval(400.f, 800.f);

	/** The speed is the base speed times a multiplier that goes from Start at birth to End at the end of life along SpeedEase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	float SpeedMultiplierStart = 1.f;

	/** May be below Start and may be negative, which brings the cargo back towards the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	float SpeedMultiplierEnd = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	ECargoEase SpeedEase = ECargoEase::EaseOut;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lifetime", meta = (ClampMin = "0.1", Units = "s"))
	FFloatInterval LifetimeSRange = FFloatInterval(15.f, 20.f);

	/** The time a cargo takes to grow from nothing after its birth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lifetime", meta = (ClampMin = "0", Units = "s"))
	float ScaleInS = 1.f;

	/** The time a cargo takes to shrink to nothing before the end of its life. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lifetime", meta = (ClampMin = "0", Units = "s"))
	float ScaleOutS = 2.f;

	/** The distance one step of DeltaS adds to a cargo at AgeS, with the speed taken at the middle of the step. */
	double GetStepDistanceCm(double BaseSpeedCmS, double AgeS, double LifetimeS, double DeltaS) const;

	/** How far a cargo of the middle speed and lifetime is from the body at the end of its life. */
	double GetReachCm() const;

	/** 0 to 1: the share of the cargo's own size it shows at AgeS of LifetimeS. */
	float GetScaleAlpha(double AgeS, double LifetimeS) const;
};

/**
 * A body that throws cargo particles two ways at once: Jet streams them behind the body's travel along its orbit, and
 * Explosion bursts them to every side at an interval. ACargoThrustActor emits them in play.
 */
UCLASS(DisplayName = "Thrust")
class SEIKANKYUBIN_API UThrustCargoSource : public UBodyCargoSource
{
	GENERATED_BODY()

public:
	UThrustCargoSource();

	/** A steady stream whose cone points behind the body's travel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thrust")
	FCargoThrustEmitter Jet;

	/** Bursts to every side; its cone has no direction of its own at a half angle of 180. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thrust")
	FCargoThrustEmitter Explosion;

	/** Evaluates the preset at Alpha, 0 to 1: 0 at 0 and 1 at 1. */
	static float EvaluateEase(ECargoEase Ease, float Alpha);

	/** A uniform random direction inside the cone of HalfAngleDeg about ConeAxis. */
	static FVector RollConeDirection(FRandomStream& Stream, const FVector& ConeAxis, float HalfAngleDeg);

	/** The unit axis of Jet now: against a planet's travel on its orbit, or from the system actor to a body that does not orbit. */
	FVector GetJetAxis(const FCargoSourceContext& Context) const;

	/** The jet axis from plain values. A zero OrbitDegS means the body does not orbit; FromOrbitCentre is the body's offset from its orbit's centre. */
	static FVector GetJetAxis(double OrbitDegS, const FVector& OrbitUp, const FVector& FromOrbitCentre, const FVector& FromSystemCentre);

	/** Places nothing: the cargo are emitted in play. */
	virtual TArray<FFieldCargo> Generate(const FCargoSourceContext& Context) const override { return {}; }

	virtual TSubclassOf<ACargoSourceActor> GetActorClass() const override;

	/** Draws each emitter's reach: lines along the rim of its cone, and a sphere for a cone wider than a half space. */
	virtual void DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};

UCLASS(BlueprintType)
class SEIKANKYUBIN_API UCargoSourceList : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Instanced, Category = "Cargo")
	TArray<TObjectPtr<UCargoSource>> Sources;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
