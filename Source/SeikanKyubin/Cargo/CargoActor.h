#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CargoActor.generated.h"

class UCargoDefinition;
class UCargoReceiverComponent;
class USphereComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ECargoState : uint8
{
	/** Spawned by the ring and not yet launched. */
	Held,
	/** Launched; flies straight at its receiver each tick until it reaches the receiver's surface. */
	Flying,
};

/**
 * A circle about the centre in the plane of StartAxis and TangentAxis; the cargo is at StartAxis when AngleRad is 0.
 * The centre is CentreActor's location now, so the circle moves with it, or CentreCm without one.
 */
USTRUCT(BlueprintType)
struct FCargoOrbit
{
	GENERATED_BODY()

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	TWeakObjectPtr<AActor> CentreActor;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FVector CentreCm = FVector::ZeroVector;

	/** Unit length for a circle; a squashed pair of axes makes the path an ellipse. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FVector StartAxis = FVector::ForwardVector;

	/** Unit length and perpendicular to StartAxis for a circle. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FVector TangentAxis = FVector::RightVector;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	double RadiusCm = 0.0;

	/** The sign picks the direction round the circle. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	double AngularSpeedRadS = 0.0;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	double AngleRad = 0.0;

	/** Moves the whole circle along its normal, StartAxis x TangentAxis. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	double HeightOffsetCm = 0.0;

	FVector GetCentre() const
	{
		const AActor* Actor = CentreActor.Get();
		return Actor ? Actor->GetActorLocation() : CentreCm;
	}

	/** The middle of the circle: the centre moved by HeightOffsetCm along the normal. */
	FVector GetCircleCentre() const
	{
		return GetCentre() + HeightOffsetCm * FVector::CrossProduct(StartAxis, TangentAxis);
	}

	FVector GetPoint() const
	{
		return GetCircleCentre() + RadiusCm * (FMath::Cos(AngleRad) * StartAxis + FMath::Sin(AngleRad) * TangentAxis);
	}
};

/**
 * A tumble made of two turns: the spin about SpinAxis, while SpinAxis itself turns slower about WobbleAxis.
 * A negative speed turns the other way.
 */
USTRUCT(BlueprintType)
struct FCargoSpin
{
	GENERATED_BODY()

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FQuat StartRotation = FQuat::Identity;

	/** Unit length. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FVector SpinAxis = FVector::UpVector;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	float SpinDegS = 0.f;

	/** Unit length. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FVector WobbleAxis = FVector::UpVector;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	float WobbleDegS = 0.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	float SpinDeg = 0.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	float WobbleDeg = 0.f;

	void Advance(const float DeltaSeconds)
	{
		SpinDeg = FMath::Fmod(SpinDeg + SpinDegS * DeltaSeconds, 360.f);
		WobbleDeg = FMath::Fmod(WobbleDeg + WobbleDegS * DeltaSeconds, 360.f);
	}

	FQuat GetRotation() const
	{
		const FQuat Wobble(WobbleAxis, FMath::DegreesToRadians(WobbleDeg));
		const FQuat Spin(SpinAxis, FMath::DegreesToRadians(SpinDeg));
		return Wobble * Spin * StartRotation;
	}
};

/**
 * One launched cargo. A cargo on the ring or floating round a source is not an actor: the ring and the source draw it
 * as an instance, and the ring spawns an actor only at launch.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ACargoActor : public AActor
{
	GENERATED_BODY()

public:
	ACargoActor();

	/** The Cargo object type that DefaultEngine.ini names. */
	static constexpr ECollisionChannel CollisionChannel = ECC_GameTraceChannel1;

	/** Null keeps the class default look (a cube with its own material). SizeScale multiplies DisplayEdgeCm. */
	UFUNCTION(BlueprintCallable, Category = "Cargo")
	void SetDefinition(const UCargoDefinition* NewDefinition, float SizeScale = 1.f);

	UFUNCTION(BlueprintPure, Category = "Cargo")
	const UCargoDefinition* GetDefinition() const { return Definition; }

	UFUNCTION(BlueprintPure, Category = "Cargo")
	ECargoState GetState() const { return State; }

	/**
	 * Leaves the ring where the cargo is now and flies at Receiver, which it always reaches. Does not reserve a place at
	 * the receiver: the caller does. False, and nothing changed, unless the cargo is held.
	 */
	bool Launch(UCargoReceiverComponent& Receiver);

	UStaticMeshComponent* GetMesh() const { return Mesh; }

	virtual void Tick(float DeltaSeconds) override;

	/** The velocity of the last flight step; the kinematic move leaves the root's velocity at zero. */
	virtual FVector GetVelocity() const override { return FlightVelocity; }

protected:
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	const UCargoDefinition& GetDefinitionOrDefault() const;

	/** Counts a delivery on the score of the pawn that launched this cargo, if it has one. */
	void NotifyLauncherOfDelivery() const;

	/** The shrink and the faster spin in the last tenth of the receiver's surface radius. */
	void ApplyNearSurfaceLook(float ToSurfaceCm, float SurfaceRadiusCm, float DeltaSeconds);

	/** Never simulated: the cargo moves kinematically. */
	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<USphereComponent> PhysicsRoot;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	TObjectPtr<const UCargoDefinition> Definition;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	ECargoState State = ECargoState::Held;

	float SelfSpinDeg = 0.f;

	FVector FlightVelocity = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	TWeakObjectPtr<UCargoReceiverComponent> FlyingReceiver;

	/** Set once the receiver took the cargo, so EndPlay does not release a place that is already used. */
	bool bArrived = false;

	/** The mesh scale at launch, which the near-surface shrink starts from. */
	FVector LaunchMeshScale = FVector::OneVector;
};
