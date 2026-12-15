#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/PropertyText.h"
#include "Stellar/StarLight.h"
#include "Stellar/StarMotion.h"
#include "Stellar/StellarValidation.h"
#include "StellarSystemDefinition.generated.h"

class APlanet;
class AStar;
class UMaterialInstance;

UENUM(BlueprintType)
enum class EStellarOrbitShape : uint8
{
	Circle,
	Ellipse
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FStarDefinition
{
	GENERATED_BODY()

	/** Assigned automatically; the system actor finds the star by this ID (FindStar). */
	UPROPERTY(VisibleAnywhere, Category="Identity") FName StarId;
	/** The star Blueprint to spawn; must derive from AStar. */
	UPROPERTY(EditAnywhere, Category="Class") TSoftClassPtr<AStar> StarClass;
	/** Location and rotation relative to the system actor; the scale part is ignored, use Scale. */
	UPROPERTY(EditAnywhere, Category="Transform") FTransform InitialTransform = FTransform::Identity;
	/** Mesh scale; the body and collision radius is the mesh bounds radius times this value. */
	UPROPERTY(EditAnywhere, Category="Transform", meta=(ClampMin="0.001")) float Scale = 1.f;
	/** The light the star gives its system; the planets' materials take their sun from it. */
	UPROPERTY(EditAnywhere, Category="Light") FStarLight Light;
	/** Spin, sway and orbit around the system centre; all zero keeps the star still. */
	UPROPERTY(EditAnywhere, Category="Motion") FStarMotion Motion;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FOrbitDefinition
{
	GENERATED_BODY()

	/** Assigned automatically; planets select their orbit by this ID. */
	UPROPERTY(VisibleAnywhere, Category="Identity") FName OrbitId;
	/** Circle uses SemiMajorAxis as the radius; Ellipse also uses SemiMinorAxis. */
	UPROPERTY(EditAnywhere, Category="Shape") EStellarOrbitShape Shape = EStellarOrbitShape::Circle;
	/** Centre of the orbit relative to the system actor, in cm. */
	UPROPERTY(EditAnywhere, Category="Shape") FVector CenterOffset = FVector::ZeroVector;
	/** Half the orbit's length along its local X axis, in cm; the radius of a circle. */
	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="0")) float SemiMajorAxis = 5000.f;
	/** Half the orbit's length along its local Y axis, in cm; ellipse only, and at most SemiMajorAxis. */
	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="0", EditCondition="Shape==EStellarOrbitShape::Ellipse")) float SemiMinorAxis = 5000.f;
	/** Tilt of the orbit plane; zero lies flat on the system actor's XY plane. */
	UPROPERTY(EditAnywhere, Category="Shape") FRotator PlaneOrientation = FRotator::ZeroRotator;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FPlanetDefinition
{
	GENERATED_BODY()

	/** Assigned automatically; the system actor finds the planet by this ID (FindPlanet). */
	UPROPERTY(VisibleAnywhere, Category="Identity") FName PlanetId;
	/** The name the HUD shows for this planet, e.g. as an order's destination; empty shows PlanetId. */
	UPROPERTY(EditAnywhere, Category="Identity") FText DisplayName;
	/** The planet Blueprint to spawn; must derive from APlanet and select a visual with a mesh. */
	UPROPERTY(EditAnywhere, Category="Class") TSoftClassPtr<APlanet> PlanetClass;
	/** The look in PlanetClass's VisualDefinition; None uses the class's own VisualId. */
	UPROPERTY(EditAnywhere, Category="Visual", meta=(GetOptions="GetVisualIdOptions")) FName VisualId;
	/** The orbit this planet moves on. */
	UPROPERTY(EditAnywhere, Category="Orbit", meta=(GetOptions="GetOrbitIdOptions")) FName OrbitId;
	/** Start position on the orbit, in degrees; 0 is the orbit's local +X axis, 90 is +Y. */
	UPROPERTY(EditAnywhere, Category="Orbit") float InitialPhaseDeg = 0.f;
	/** Degrees per second along the orbit; positive moves from +X towards +Y, negative the other way, 0 stops. */
	UPROPERTY(EditAnywhere, Category="Orbit") float OrbitalSpeedDegS = 30.f;
	/** Seconds for one orbit at the system TimeScale; read-only. */
	UPROPERTY(VisibleAnywhere, Transient, Category="Orbit") FString OrbitPeriod;
	/** Spin axis in the planet's own space; a zero vector uses +Z. */
	UPROPERTY(EditAnywhere, Category="Rotation") FVector SpinAxis = FVector::UpVector;
	/** Degrees per second around SpinAxis; negative spins the other way, 0 stops. */
	UPROPERTY(EditAnywhere, Category="Rotation") float SpinSpeedDegS = 90.f;
	/** Seconds for one spin at the system TimeScale; read-only. */
	UPROPERTY(VisibleAnywhere, Transient, Category="Rotation") FString SpinPeriod;
	/** Mesh scale; the body radius is the visual's mesh bounds radius times this value. */
	UPROPERTY(EditAnywhere, Category="Transform", meta=(ClampMin="0.001")) float Scale = 1.f;
	/** Collision radius over the body radius; 1 matches the visible surface. */
	UPROPERTY(EditAnywhere, Category="Collision", meta=(ClampMin="0.001")) float CollisionScale = 1.f;
};

UCLASS(BlueprintType)
class SEIKANKYUBIN_API UStellarSystemDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Multiplies every orbit and spin speed in this system; 0 pauses all motion. */
	UPROPERTY(EditAnywhere, Category="Time", meta=(ClampMin="0")) float TimeScale = 1.f;
	/** Stars of the system; each moves by its Motion. */
	UPROPERTY(EditAnywhere, Category="Bodies") TArray<FStarDefinition> Stars;
	/** Orbit paths; each planet selects one. */
	UPROPERTY(EditAnywhere, Category="Bodies") TArray<FOrbitDefinition> Orbits;
	/** Planets of the system; an invalid entry is skipped and listed in Issues. */
	UPROPERTY(EditAnywhere, Category="Bodies") TArray<FPlanetDefinition> Planets;
	/** Material of every orbit line in this system; it sets the width, colour and opacity. Empty draws no line. */
	UPROPERTY(EditAnywhere, Category="Orbit Lines") TSoftObjectPtr<UMaterialInstance> OrbitLineMaterial;

	/** Extra gap, in cm, added to the collision radii when looking for potential collisions; validation only. */
	UPROPERTY(EditAnywhere, Category="Validation", meta=(ClampMin="0")) float SafetyMarginCm = 200.f;
	/** Problems found after the last edit; the same list goes to the Message Log on save or Validate. */
	UPROPERTY(VisibleAnywhere, Transient, Category="Validation") TArray<FStellarValidationIssue> Issues;
	/** Star and planet pairs whose paths come closer than their collision radii plus SafetyMarginCm. */
	UPROPERTY(VisibleAnywhere, Transient, Category="Validation") TArray<FStellarPotentialCollision> PotentialCollisions;

	UFUNCTION() TArray<FPropertyTextFName> GetOrbitIdOptions() const;
	// A dropdown cannot see its own array entry, so this lists the visuals of every planet class in the system.
	UFUNCTION() TArray<FPropertyTextFName> GetVisualIdOptions() const;

	void AssignMissingIds();
	void RefreshDerivedPeriods();

	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& Event) override;
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
