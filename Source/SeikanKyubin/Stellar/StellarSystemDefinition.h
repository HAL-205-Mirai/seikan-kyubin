#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/PropertyText.h"
#include "Stellar/StellarValidation.h"
#include "StellarSystemDefinition.generated.h"

class APlanet;
class AStar;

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

	UPROPERTY(VisibleAnywhere, Category="Identity") FName StarId;
	UPROPERTY(EditAnywhere, Category="Class") TSoftClassPtr<AStar> StarClass;
	// Relative to the owning system's location and rotation; transform scale is ignored.
	UPROPERTY(EditAnywhere, Category="Transform") FTransform InitialTransform = FTransform::Identity;
	UPROPERTY(EditAnywhere, Category="Transform", meta=(ClampMin="0.001")) float Scale = 1.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FOrbitDefinition
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Identity") FName OrbitId;
	UPROPERTY(EditAnywhere, Category="Shape") EStellarOrbitShape Shape = EStellarOrbitShape::Circle;
	UPROPERTY(EditAnywhere, Category="Shape") FVector CenterOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="0")) float SemiMajorAxis = 5000.f;
	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="0", EditCondition="Shape==EStellarOrbitShape::Ellipse")) float SemiMinorAxis = 5000.f;
	UPROPERTY(EditAnywhere, Category="Shape") FRotator PlaneOrientation = FRotator::ZeroRotator;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FPlanetDefinition
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Identity") FName PlanetId;
	UPROPERTY(EditAnywhere, Category="Class") TSoftClassPtr<APlanet> PlanetClass;
	UPROPERTY(EditAnywhere, Category="Orbit", meta=(GetOptions="GetOrbitIdOptions")) FName OrbitId;
	UPROPERTY(EditAnywhere, Category="Orbit") float InitialPhaseDeg = 0.f;
	UPROPERTY(EditAnywhere, Category="Orbit") float OrbitalSpeedDegS = 30.f;
	UPROPERTY(VisibleAnywhere, Transient, Category="Orbit") FString OrbitPeriod;
	UPROPERTY(EditAnywhere, Category="Rotation") FVector SpinAxis = FVector::UpVector;
	UPROPERTY(EditAnywhere, Category="Rotation") float SpinSpeedDegS = 90.f;
	UPROPERTY(VisibleAnywhere, Transient, Category="Rotation") FString SpinPeriod;
	UPROPERTY(EditAnywhere, Category="Transform", meta=(ClampMin="0.001")) float Scale = 1.f;
	UPROPERTY(EditAnywhere, Category="Collision", meta=(ClampMin="0.001")) float CollisionScale = 1.f;
};

UCLASS(BlueprintType)
class SEIKANKYUBIN_API UStellarSystemDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Time", meta=(ClampMin="0")) float TimeScale = 1.f;
	UPROPERTY(EditAnywhere, Category="Bodies") TArray<FStarDefinition> Stars;
	UPROPERTY(EditAnywhere, Category="Bodies") TArray<FOrbitDefinition> Orbits;
	UPROPERTY(EditAnywhere, Category="Bodies") TArray<FPlanetDefinition> Planets;

	// Validation only; gameplay collision is unaffected.
	UPROPERTY(EditAnywhere, Category="Validation", meta=(ClampMin="0")) float SafetyMarginCm = 200.f;
	UPROPERTY(VisibleAnywhere, Transient, Category="Validation") TArray<FStellarValidationIssue> Issues;
	UPROPERTY(VisibleAnywhere, Transient, Category="Validation") TArray<FStellarPotentialCollision> PotentialCollisions;

	UFUNCTION() TArray<FPropertyTextFName> GetOrbitIdOptions() const;

	void AssignMissingIds();
	void RefreshDerivedPeriods();

	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& Event) override;
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
