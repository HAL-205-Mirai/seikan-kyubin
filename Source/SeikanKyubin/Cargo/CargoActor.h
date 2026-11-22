#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CargoActor.generated.h"

class UCargoDefinition;
class USphereComponent;
class UStaticMeshComponent;
class APlanet;

UENUM(BlueprintType)
enum class ECargoState : uint8
{
	/** On the ring; the ring owns the transform. */
	Held,
	/** Launched; Chaos moves the physics root. */
	Flying,
	/** Free in space on its own great circle; the cargo moves itself. */
	Floating,
	/** Flying straight into a planet; destroyed on its surface. */
	Absorbed,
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
 * One cargo. While held, the ring owns the actor's transform; the cargo only turns its mesh about its own centre, so
 * the actor's transform stays free for the ring and, after launch, for the physics root.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ACargoActor : public AActor
{
	GENERATED_BODY()

public:
	ACargoActor();

	/** Floating cargo's object type, so a pickup query finds the free cargo only; DefaultEngine.ini names it Cargo. */
	static constexpr ECollisionChannel CollisionChannel = ECC_GameTraceChannel1;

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

	/**
	 * Puts the cargo on Orbit now; from then on each tick moves it along the circle and turns its mesh by NewSpin.
	 * A cargo that is not floating spins about its mesh's up axis at its definition's SelfSpinDegS instead.
	 * A set TargetAngularSpeedRadS ramps the orbit's speed to it over the definition's SettleRampS.
	 */
	void StartFloating(const FCargoOrbit& NewOrbit, const FCargoSpin& NewSpin = FCargoSpin(),
		TOptional<double> TargetAngularSpeedRadS = {});

	/**
	 * Makes the cargo Held for a ring that places it. Over DurationS the mesh scales to TargetMeshScale and turns from
	 * its tumble into the held self-spin; the ring reads GetJoinAlpha to blend the position the same way.
	 */
	void BeginJoinRing(const FVector& TargetMeshScale, float DurationS);

	/** Smoothed 0 to 1 over the join; 1 once it is done, or for a cargo that never joined. */
	float GetJoinAlpha() const;

	const FCargoOrbit& GetOrbit() const { return Orbit; }

	const FCargoSpin& GetSpin() const { return Spin; }

	UStaticMeshComponent* GetMesh() const { return Mesh; }

	/** The additive halo round a floating cargo; its custom primitive data 0 is the fade, 0 to 1. */
	UStaticMeshComponent* GetGlowShell() const { return GlowShell; }

	/** The glow shell's radius as a multiple of the mesh's bounding sphere radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Glow", meta = (ClampMin = "1"))
	float GlowExtent = 1.6f;

	/**
	 * A launched cargo is spent on the first rock it breaks: it is destroyed instead of flying on. PR 2's flung cargo
	 * sets this false and keeps flying after breaking a rock (design 12).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	bool bSpentOnBreak = true;

	virtual void Tick(float DeltaSeconds) override;

private:
	const UCargoDefinition& GetDefinitionOrDefault() const;

	/** Fits the glow shell round the mesh at its current scale. */
	void FitGlowShell();

	/** 1 once the orbit speed reaches its target; during the settle ramp it rises with the speed. */
	float GetGlowFade() const;

	/** Stops the physics and hands the cargo to the nearest cargo field, which puts it on an orbit. */
	void Settle();

	/** The capturing planet whose capture sphere this tick's flight segment touched, or null. */
	APlanet* FindCapturingPlanet() const;

	/** Stops the physics; TickAbsorb flies the cargo into the planet at its own speed. */
	void BeginAbsorb(APlanet& Planet);

	void TickAbsorb(float DeltaSeconds);

	/** Counts a delivery on the score of the pawn that launched this cargo, if it has one. */
	void NotifyLauncherOfDelivery() const;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<USphereComponent> PhysicsRoot;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// TODO: Temporary approach. Each shell is its own translucent draw call, so around 1000 cargo the draw calls may
	// cost frame time. Consider one ISM on ACargoField instead; additive needs no sorting, so one draw covers every glow.
	/** On the root, not on Mesh, so the halo stays still while the mesh tumbles. */
	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<UStaticMeshComponent> GlowShell;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	TObjectPtr<const UCargoDefinition> Definition;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	ECargoState State = ECargoState::Held;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FCargoOrbit Orbit;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	FCargoSpin Spin;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	double TargetAngularSpeedRadS = 0.0;

	float SelfSpinDeg = 0.f;
	bool bJoiningRing = false;
	float JoinDurationS = 0.f;
	float JoinElapsedS = 0.f;
	FQuat JoinFromMeshRotation = FQuat::Identity;
	FVector JoinFromMeshScale = FVector::OneVector;
	FVector JoinToMeshScale = FVector::OneVector;

	/** Where the cargo was last tick while flying, so a fast flight cannot step over a capture sphere. */
	FVector LastFlyingLocation = FVector::ZeroVector;

	/** Planets whose capture sphere held the launch point; they capture this cargo only when it reaches their body. */
	TArray<TWeakObjectPtr<APlanet>> PlanetsAroundLaunch;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	TWeakObjectPtr<APlanet> AbsorbingPlanet;
	double AbsorbSpeedCmS = 0.0;
	double AbsorbFromDistanceCm = 0.0;
	FVector AbsorbFromMeshScale = FVector::OneVector;
	FVector AbsorbHitDirection = FVector::UpVector;
};
