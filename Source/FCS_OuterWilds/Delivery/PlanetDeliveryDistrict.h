#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "Delivery/DeliveryPrototype.h"
#include "PlanetDeliveryDistrict.generated.h"

class UParticleSystem;
class UStaticMesh;
class UPointLightComponent;
class UStaticMeshComponent;

// A cooked data asset references only the selected meshes and their original materials.
UCLASS(BlueprintType)
class FCS_OUTERWILDS_API UDeliveryDistrictPalette : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UStaticMesh>> HousingMeshes;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UStaticMesh>> FactoryMeshes;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UStaticMesh>> BaseMeshes;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> RoadMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> SidewalkMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> PlazaMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> TreeMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> ShrubMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> GrassMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> StreetLampMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> BenchMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> PlanterMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> CafeSignMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> CarMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> CarGlassMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> AirshipMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> ShuttleMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UStaticMesh>> ShuttleDetailMeshes;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> FactoryTankMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> FactoryChimneyMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> FactoryPumpMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> FactoryPipeMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> BaseWallMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> BaseGateMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> BaseLandingPadMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> BaseRadarMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> BaseRadarTopMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> BaseCannonMesh;
};

USTRUCT()
struct FPlanetBuildingRise
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Component;
    UPROPERTY() FTransform Target;
    UPROPERTY() FVector Up=FVector::UpVector;
    UPROPERTY() float Age=0;
    UPROPERTY() float Depth=0;
    UPROPERTY() bool bBuilding=false;
    UPROPERTY() bool bExplosionPlayed=false;
};

USTRUCT()
struct FResidentialTraffic
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Component;
    UPROPERTY() FVector Scale=FVector::OneVector;
    UPROPERTY() FVector PivotXY=FVector::ZeroVector;
    UPROPERTY() float MinZ=0;
    UPROPERTY() float CreatedAt=0;
    UPROPERTY() float Phase=0;
    UPROPERTY() float Rate=0.1f;
    UPROPERTY() float Height=0;
    UPROPERTY() float HeadingOffset=0;
    UPROPERTY() uint8 Route=0;
};

UCLASS(BlueprintType)
class FCS_OUTERWILDS_API APlanetDeliveryDistrict : public AActor
{
    GENERATED_BODY()
public:
    APlanetDeliveryDistrict();
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> HostPlanet;
    UPROPERTY(BlueprintReadOnly) EDeliveryCargoType DistrictType=EDeliveryCargoType::Food;
    UPROPERTY(BlueprintReadOnly) int32 DevelopmentStage=0;
    UPROPERTY(BlueprintReadOnly) int32 BuildingCount=0;
    UPROPERTY(BlueprintReadOnly) int32 RoadCount=0;
    UPROPERTY(BlueprintReadOnly) int32 TreeCount=0;
    UPROPERTY(BlueprintReadOnly) int32 PlantCount=0;
    UPROPERTY(BlueprintReadOnly) int32 GroundTrafficCount=0;
    UPROPERTY(BlueprintReadOnly) int32 AirTrafficCount=0;
    UPROPERTY(BlueprintReadOnly) int32 ResidentialPropCount=0;
    UPROPERTY(BlueprintReadOnly) int32 IndustrialPropCount=0;
    UPROPERTY(BlueprintReadOnly) int32 MilitaryPropCount=0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UStaticMeshComponent>> AmbientVehicles;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UStaticMeshComponent>> SceneryComponents;
    UPROPERTY(BlueprintReadOnly) FVector AnchorNormal=FVector::UpVector;
    UPROPERTY(BlueprintReadOnly) float SurfaceRadius=0;
    UPROPERTY(BlueprintReadOnly) float RiseSeconds=1.8f;
    UPROPERTY(BlueprintReadOnly) float BuildingSize=1.45f;
    UPROPERTY(BlueprintReadOnly) bool bGrowing=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UPointLightComponent> DistrictLight;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UStaticMeshComponent>> BuildingGroups;
    // Original imported effect, shared by all three cargo district types.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Growth FX") TObjectPtr<UParticleSystem> BuildingExplosion;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Growth FX", meta=(ClampMin="0.0", ClampMax="1.0")) float SmokeLeadSeconds=0.25f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Growth FX", meta=(ClampMin="0.1", ClampMax="2.0")) float BuildingBurstSpacing=0.28f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Growth FX", meta=(ClampMin="0.1", ClampMax="3.0")) float BuildingExplosionScale=1.5f;
    UPROPERTY(BlueprintReadOnly, Category="Growth FX") int32 BuildingExplosionCount=0;
    void Initialize(AActor* Planet, FVector WorldCenter, float Radius, FVector WorldNormal,
        EDeliveryCargoType Type, const TArray<TObjectPtr<UStaticMesh>>& Meshes, float Duration, UDeliveryDistrictPalette* Palette, float SizeMultiplier);
    UFUNCTION(BlueprintCallable) void AddDeliveryStage();
    UFUNCTION(BlueprintPure) FString GetDistrictName() const;
protected:
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TArray<FPlanetBuildingRise> Rises;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> PaletteMeshes;
    UPROPERTY() TObjectPtr<UDeliveryDistrictPalette> UrbanPalette;
    UPROPERTY() TArray<FResidentialTraffic> Traffic;
    float TrafficTime=0;
    void AddBuilding(int32 Slot);
    void AddResidentialLife(int32 Stage);
    void AddThemedLandmarks(int32 Stage);
    void AddTraffic(UStaticMesh* Mesh,uint8 Route,float Phase);
    void AddVehicleDetail(UStaticMeshComponent* Parent,UStaticMesh* Mesh);
    void UpdateTraffic(float DeltaSeconds);
    void AddUrbanStage(int32 Stage);
    void DistrictBasis(FVector& Right,FVector& Forward) const;
    UStaticMeshComponent* AddUrbanMesh(UStaticMesh* Mesh,FVector2D Position,FVector TargetSize,float Yaw,float Delay,bool bStretch=false);
};
