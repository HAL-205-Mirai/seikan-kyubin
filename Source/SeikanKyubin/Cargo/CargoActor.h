#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CargoActor.generated.h"

class UCargoDefinition;
class USphereComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ECargoState : uint8
{
	/** On the ring; the ring owns the transform. */
	Held,
	/** Launched; Chaos moves the physics root. */
	Flying,
	/** Free in space on its own great circle; the cargo moves itself. */
	Floating,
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

	/** Unit length. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FVector StartAxis = FVector::ForwardVector;

	/** Unit length and perpendicular to StartAxis. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FVector TangentAxis = FVector::RightVector;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	double RadiusCm = 0.0;

	/** The sign picks the direction round the circle. */
	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	double AngularSpeedRadS = 0.0;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	double AngleRad = 0.0;

	FVector GetCentre() const
	{
		const AActor* Actor = CentreActor.Get();
		return Actor ? Actor->GetActorLocation() : CentreCm;
	}

	FVector GetPoint() const
	{
		return GetCentre() + RadiusCm * (FMath::Cos(AngleRad) * StartAxis + FMath::Sin(AngleRad) * TangentAxis);
	}
};

/**
 * One cargo. While held, the ring owns the actor's transform; the cargo only turns its mesh about its own centre, so
 * the actor's transform stays free for the ring and, after launch, for the physics root.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ACargoActor : public AActor
{
	GENERATED_BODY()

public:
	ACargoActor();

	/** Null keeps the class default look (a cube with its own material). SizeScale multiplies DisplayEdgeCm. */
	UFUNCTION(BlueprintCallable, Category = "Cargo")
	void SetDefinition(const UCargoDefinition* NewDefinition, float SizeScale = 1.f);

	UFUNCTION(BlueprintPure, Category = "Cargo")
	const UCargoDefinition* GetDefinition() const { return Definition; }

	UFUNCTION(BlueprintPure, Category = "Cargo")
	ECargoState GetState() const { return State; }

	/**
	 * Leaves the ring where the cargo is now and flies straight at AimPoint: only the ship's velocity along that line
	 * is kept, so the start velocity always points at AimPoint. False, and nothing changed, unless the cargo is held
	 * and AimPoint is away from it.
	 */
	bool Launch(const FVector& AimPoint, const FVector& ShipVelocity);

	/** Puts the cargo on Orbit now; from then on each tick moves it along the circle. */
	void StartFloating(const FCargoOrbit& NewOrbit);

	const FCargoOrbit& GetOrbit() const { return Orbit; }

	UStaticMeshComponent* GetMesh() const { return Mesh; }

	virtual void Tick(float DeltaSeconds) override;

private:
	const UCargoDefinition& GetDefinitionOrDefault() const;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<USphereComponent> PhysicsRoot;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	TObjectPtr<const UCargoDefinition> Definition;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	ECargoState State = ECargoState::Held;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FCargoOrbit Orbit;
};
