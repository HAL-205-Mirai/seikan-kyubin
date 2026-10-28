#include "Delivery/PlanetDeliveryDistrict.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

APlanetDeliveryDistrict::APlanetDeliveryDistrict()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("DistrictRoot")));
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    Tags.Add(TEXT("DeliveryDistrict"));
    static ConstructorHelpers::FObjectFinder<UParticleSystem> Explosion(TEXT("/Game/PolygonSciFiSpace/FX/FX_Explosion.FX_Explosion"));
    BuildingExplosion=Explosion.Object;
    DistrictLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("DistrictReadabilityLight"));
    DistrictLight->SetupAttachment(RootComponent);
    DistrictLight->SetCastShadows(false);
    DistrictLight->SetIntensityUnits(ELightUnits::Candelas);
    DistrictLight->SetIntensity(0);
    DistrictLight->SetIndirectLightingIntensity(0);
    DistrictLight->SetVolumetricScatteringIntensity(0);
}

void APlanetDeliveryDistrict::Initialize(AActor* Planet, FVector WorldCenter, float Radius, FVector WorldNormal,
    EDeliveryCargoType Type, const TArray<TObjectPtr<UStaticMesh>>& Meshes, float Duration, UDeliveryDistrictPalette* Palette, float SizeMultiplier)
{
    HostPlanet=Planet; DistrictType=Type; SurfaceRadius=Radius; UrbanPalette=Palette;
    RiseSeconds=FMath::Clamp(Duration,0.4f,5.0f); BuildingSize=FMath::Clamp(SizeMultiplier,0.7f,2.0f);
    SetActorLocation(WorldCenter);
    // Keep the initial world scale; thereafter the district follows the host's rotation/movement.
    if (Planet) AttachToActor(Planet,FAttachmentTransformRules::KeepWorldTransform);
    AnchorNormal=GetActorTransform().InverseTransformVectorNoScale(WorldNormal).GetSafeNormal();
    for (UStaticMesh* Mesh : Meshes) if (Mesh) PaletteMeshes.Add(Mesh);
    DistrictLight->SetRelativeLocation(AnchorNormal*SurfaceRadius*1.4f);
    DistrictLight->SetAttenuationRadius(SurfaceRadius*0.9f);
    DistrictLight->SetLightColor(Type==EDeliveryCargoType::Food ? FLinearColor(1.0f,0.86f,0.70f) : Type==EDeliveryCargoType::Fuel ? FLinearColor(1.0f,0.64f,0.32f) : FLinearColor(0.55f,0.78f,1.0f));
}

FString APlanetDeliveryDistrict::GetDistrictName() const
{
    return DistrictType==EDeliveryCargoType::Fuel ? TEXT("FACTORY DISTRICT") :
        DistrictType==EDeliveryCargoType::Missile ? TEXT("DEFENSE BASE") : TEXT("RESIDENTIAL CITY");
}

void APlanetDeliveryDistrict::AddDeliveryStage()
{
    // One district per planet/type and three growth stages: replay cannot produce unbounded actors.
    if (DevelopmentStage>=3 || PaletteMeshes.IsEmpty()) return;
    const int32 NewBuildings=DevelopmentStage==0 ? 3 : DevelopmentStage==1 ? 3 : 2;
    SetActorTickInterval(0);
    AddUrbanStage(DevelopmentStage);
    AddResidentialLife(DevelopmentStage);
    AddThemedLandmarks(DevelopmentStage);
    ++DevelopmentStage;
    for (int32 I=0;I<NewBuildings;++I) AddBuilding(BuildingCount);
    bGrowing=!Rises.IsEmpty(); SetActorTickEnabled(bGrowing);
}

void APlanetDeliveryDistrict::AddBuilding(int32 Slot)
{
    // A bounded 24 buildings per planet uses shared meshes and original material permutations.
    // Ordinary components avoid requiring imported master materials to support instancing.
    UStaticMeshComponent* Group=NewObject<UStaticMeshComponent>(this);
    Group->SetStaticMesh(PaletteMeshes[Slot%PaletteMeshes.Num()]);
    Group->SetMobility(EComponentMobility::Movable);
    Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Group->SetGenerateOverlapEvents(false);
    Group->SetCanEverAffectNavigation(false);
    Group->SetCastShadow(false);
    Group->SetupAttachment(RootComponent);
    AddInstanceComponent(Group);
    const FBox Bounds=Group->GetStaticMesh()->GetBoundingBox();
    const FVector Size=Bounds.GetSize();
    FVector Right,Forward; DistrictBasis(Right,Forward);
    // Two aligned frontage rows leave clear streets and a central intersection.
    const float Y[4]={-0.44f,-0.17f,0.17f,0.44f};
    const float Side=Slot%2==0 ? -1.0f : 1.0f;
    const FVector Normal=(AnchorNormal*SurfaceRadius+Right*(Side*SurfaceRadius*0.29f)+Forward*(Y[Slot/2]*SurfaceRadius)).GetSafeNormal();
    // Local Y follows the avenue; alternate frontages face into the street.
    FVector StreetForward=FVector::VectorPlaneProject(Forward,Normal).GetSafeNormal();
    const FQuat Rotation=FRotationMatrix::MakeFromYZ(StreetForward,Normal).ToQuat()*FRotator(0,Side>0 ? 180.0f : 0.0f,0).Quaternion();
    const float Height=SurfaceRadius*(0.13f+0.025f*(Slot%3))*(DistrictType==EDeliveryCargoType::Fuel && Slot%3==2 ? 1.45f : 1.0f);
    const float Scale=BuildingSize*FMath::Min(Height/FMath::Max(static_cast<float>(Size.Z),1.0f),
        SurfaceRadius*0.15f/FMath::Max(static_cast<float>(FMath::Max(Size.X,Size.Y)),1.0f));
    const FVector PivotXY(Bounds.GetCenter().X,Bounds.GetCenter().Y,0);
    const FVector Position=Normal*(SurfaceRadius-SurfaceRadius*0.002f-Bounds.Min.Z*Scale)-Rotation.RotateVector(PivotXY*Scale);
    FPlanetBuildingRise Rise;
    Rise.Component=Group; Rise.Target=FTransform(Rotation,Position,FVector(Scale));
    Rise.Up=Normal; Rise.Depth=FMath::Max(Size.Z*Scale+SurfaceRadius*0.02f,SurfaceRadius*0.13f);
    Rise.bBuilding=true;
    Rise.Age=-FMath::Max(BuildingBurstSpacing,0.1f)*(Slot%3);
    Group->SetVisibility(false);
    FTransform Buried=Rise.Target; Buried.AddToTranslation(-Normal*Rise.Depth);
    Group->SetRelativeTransform(Buried); Group->RegisterComponent();
    BuildingGroups.Add(Group);
    Rises.Add(Rise); ++BuildingCount;
}

void APlanetDeliveryDistrict::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // A small non-shadowing fill makes night-side silhouettes readable; no material overrides.
    DistrictLight->SetIntensity(FMath::FInterpConstantTo(DistrictLight->Intensity,1500.0f,DeltaSeconds,1500.0f/RiseSeconds));
    for (int32 I=Rises.Num()-1;I>=0;--I) {
        FPlanetBuildingRise& Rise=Rises[I]; Rise.Age+=DeltaSeconds;
        if (Rise.bBuilding && Rise.Age>=0 && !Rise.bExplosionPlayed) {
            Rise.bExplosionPlayed=true;
            Rise.Age=0; // Begin the lead-in now, even after a loading hitch.
            // Place the burst on the curved surface, independent of imported mesh pivots.
            const FVector Surface=Rise.Up*(SurfaceRadius+SurfaceRadius*0.002f);
            const float Footprint=Rise.Component->GetStaticMesh()->GetBoundingBox().GetSize().GetAbsMax()*Rise.Target.GetScale3D().GetMax();
            const float FXScale=FMath::Clamp(Footprint/600.0f,0.25f,100.0f)*FMath::Clamp(BuildingExplosionScale,0.1f,3.0f);
            UParticleSystemComponent* Burst=BuildingExplosion ? UGameplayStatics::SpawnEmitterAttached(
                BuildingExplosion,RootComponent,NAME_None,Surface,FRotationMatrix::MakeFromZ(Rise.Up).Rotator(),
                FVector(FXScale),EAttachLocation::KeepRelativeOffset,true,EPSCPoolMethod::None,true) : nullptr;
            if (Burst) {
                Burst->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Burst->SetCastShadow(false);
                Burst->CustomTimeDilation=0.5f; // Keep the original smoke around while the building emerges.
                ++BuildingExplosionCount;
                // A hard lifetime bounds even a future accidentally looping replacement asset.
                TWeakObjectPtr<UParticleSystemComponent> WeakBurst(Burst);
                FTimerHandle Cleanup;
                GetWorldTimerManager().SetTimer(Cleanup,[WeakBurst]() {
                    if (WeakBurst.IsValid()) WeakBurst->DestroyComponent();
                },8.0f,false);
            }
        }
        const float Lead=Rise.bBuilding ? FMath::Clamp(SmokeLeadSeconds,0.0f,1.0f) : 0.0f;
        if (Rise.bBuilding) Rise.Component->SetVisibility(Rise.Age>=Lead);
        const float T=FMath::Clamp((Rise.Age-Lead)/RiseSeconds,0.0f,1.0f);
        const float Smooth=T*T*(3-2*T);
        FTransform Transform=Rise.Target;
        Transform.AddToTranslation(-Rise.Up*Rise.Depth*(1-Smooth));
        Rise.Component->SetRelativeTransform(Transform);
        if (T>=1) Rises.RemoveAtSwap(I);
    }
    bGrowing=!Rises.IsEmpty();
    UpdateTraffic(DeltaSeconds);
    if (!bGrowing && Traffic.IsEmpty()) SetActorTickEnabled(false);
}


void APlanetDeliveryDistrict::DistrictBasis(FVector& Right,FVector& Forward) const
{
    Right=FVector::CrossProduct(AnchorNormal,FVector::UpVector).GetSafeNormal();
    if (Right.IsNearlyZero()) Right=FVector::RightVector;
    Forward=FVector::CrossProduct(Right,AnchorNormal).GetSafeNormal();
}

UStaticMeshComponent* APlanetDeliveryDistrict::AddUrbanMesh(UStaticMesh* Mesh,FVector2D Position,FVector TargetSize,float Yaw,float Delay,bool bStretch)
{
    if (!Mesh) return nullptr;
    FVector Right,Forward; DistrictBasis(Right,Forward);
    const FVector Normal=(AnchorNormal*SurfaceRadius+Right*Position.X+Forward*Position.Y).GetSafeNormal();
    const FVector StreetForward=FVector::VectorPlaneProject(Forward,Normal).GetSafeNormal();
    const FQuat Rotation=FRotationMatrix::MakeFromYZ(StreetForward,Normal).ToQuat()*FRotator(0,Yaw,0).Quaternion();
    const FBox Bounds=Mesh->GetBoundingBox(); const FVector Size=Bounds.GetSize();
    FVector Scale(TargetSize.X/FMath::Max(Size.X,1.0),TargetSize.Y/FMath::Max(Size.Y,1.0),TargetSize.Z/FMath::Max(Size.Z,1.0));
    // Trees, shrubs and lamps retain their original proportions; surfaces fit the street grid.
    if (!bStretch && TargetSize.Z>SurfaceRadius*0.02f) Scale=FVector(FMath::Min3(Scale.X,Scale.Y,Scale.Z));
    const FVector PivotXY(Bounds.GetCenter().X,Bounds.GetCenter().Y,0);
    const FVector Location=Normal*(SurfaceRadius+SurfaceRadius*0.0008f-Bounds.Min.Z*Scale.Z)-Rotation.RotateVector(PivotXY*Scale);
    UStaticMeshComponent* Part=NewObject<UStaticMeshComponent>(this);
    Part->SetStaticMesh(Mesh); Part->SetMobility(EComponentMobility::Movable);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false); Part->SetCastShadow(false);
    Part->SetCullDistance(SurfaceRadius*(TargetSize.Z>SurfaceRadius*0.02f ? 10.0f : 14.0f));
    Part->SetupAttachment(RootComponent); AddInstanceComponent(Part);
    FPlanetBuildingRise Rise;
    Rise.Component=Part; Rise.Target=FTransform(Rotation,Location,Scale); Rise.Up=Normal;
    Rise.Depth=FMath::Max(static_cast<float>(Size.Z*Scale.Z)+SurfaceRadius*0.012f,SurfaceRadius*0.035f);
    Rise.Age=-Delay;
    FTransform Start=Rise.Target; Start.AddToTranslation(-Normal*Rise.Depth);
    Part->SetRelativeTransform(Start); Part->RegisterComponent();
    SceneryComponents.Add(Part); Rises.Add(Rise);
    return Part;
}

void APlanetDeliveryDistrict::AddUrbanStage(int32 Stage)
{
    if (!UrbanPalette) return;
    const float R=SurfaceRadius;
    if (Stage==0) {
        // Short tangent tiles follow curvature instead of a floating flat road over the planet.
        for (int32 I=-8;I<=8;++I) {
            if (I==0 || DistrictType==EDeliveryCargoType::Fuel || (DistrictType==EDeliveryCargoType::Missile && I>2)) continue;
            if (AddUrbanMesh(UrbanPalette->RoadMesh,FVector2D(0,I*R*0.065f),FVector(R*0.060f,R*0.067f,R*0.0015f),0,0)) ++RoadCount;
        }
        for (int32 I=-6;I<=6;++I) {
            if (I==0 || DistrictType==EDeliveryCargoType::Missile) continue;
            if (AddUrbanMesh(UrbanPalette->RoadMesh,FVector2D(I*R*0.065f,0),FVector(R*0.060f,R*0.067f,R*0.0015f),90,0)) ++RoadCount;
        }
        if (AddUrbanMesh(DistrictType==EDeliveryCargoType::Food ? UrbanPalette->PlazaMesh : UrbanPalette->RoadMesh,FVector2D::ZeroVector,FVector(R*0.12f,R*0.12f,R*0.0018f),0,0)) ++RoadCount;
        for (int32 Side : {-1,1}) {
            for (int32 I=-3;I<=3;++I)
                if (DistrictType==EDeliveryCargoType::Food) AddUrbanMesh(UrbanPalette->SidewalkMesh,FVector2D(Side*R*0.043f,I*R*0.145f),FVector(R*0.022f,R*0.147f,R*0.002f),Side>0 ? 180 : 0,0.06f);
            for (int32 End : {-1,1})
                AddUrbanMesh(UrbanPalette->StreetLampMesh,FVector2D(Side*R*0.055f,End*R*0.25f),FVector(R*0.025f,R*0.025f,R*0.065f),Side>0 ? 180 : 0,0.3f);
        }
    }
    const bool Residential=DistrictType==EDeliveryCargoType::Food;
    const int32 Plants=Residential ? 4 : DistrictType==EDeliveryCargoType::Missile && Stage==0 ? 2 : 0;
    for (int32 I=0;I<Plants;++I) {
        const int32 Index=Stage*Plants+I;
        const float Side=Index%2==0 ? -1.0f : 1.0f;
        const float ResidentialRows[6]={-0.44f,-0.29f,-0.13f,0.13f,0.29f,0.44f};
        const float ServiceRows[3]={-0.40f,0.18f,0.40f};
        const float Y=Residential ? ResidentialRows[Index/2] : ServiceRows[Index/2];
        const FVector2D Location(Side*R*0.09f,Y*R);
        if (AddUrbanMesh(UrbanPalette->GrassMesh,Location,FVector(R*0.055f,R*0.085f,R*0.003f),0,0.1f)) ++PlantCount;
        if (AddUrbanMesh(UrbanPalette->TreeMesh,Location,FVector(R*0.055f,R*0.055f,R*0.09f),(Index%4)*90.0f,0.35f+(I%2)*0.12f)) ++TreeCount;
        if (AddUrbanMesh(UrbanPalette->ShrubMesh,Location+FVector2D(0,R*0.029f),FVector(R*0.035f,R*0.025f,R*0.025f),0,0.22f)) ++PlantCount;
    }
}


void APlanetDeliveryDistrict::AddVehicleDetail(UStaticMeshComponent* Parent,UStaticMesh* Mesh)
{
    if (!Parent || !Mesh) return;
    UStaticMeshComponent* Part=NewObject<UStaticMeshComponent>(this);
    Part->SetStaticMesh(Mesh); Part->SetMobility(EComponentMobility::Movable);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false); Part->SetCastShadow(false);
    Part->SetCullDistance(SurfaceRadius*14); Part->SetupAttachment(Parent);
    AddInstanceComponent(Part); Part->RegisterComponent(); SceneryComponents.Add(Part);
}

void APlanetDeliveryDistrict::AddTraffic(UStaticMesh* Mesh,uint8 Route,float Phase)
{
    if (!Mesh) return;
    const float R=SurfaceRadius;
    const FVector TargetSize=Route==0 ? FVector(R*0.019f,R*0.04f,R*0.018f) :
        Route==1 ? FVector(R*0.25f,R*0.25f,R*0.09f) : FVector(R*0.11f,R*0.11f,R*0.045f);
    UStaticMeshComponent* Vehicle=AddUrbanMesh(Mesh,FVector2D::ZeroVector,TargetSize,0,0);
    if (!Vehicle) return;
    Rises.RemoveAll([Vehicle](const FPlanetBuildingRise& Rise){return Rise.Component==Vehicle;});
    const FBox Bounds=Mesh->GetBoundingBox(); const FVector Size=Bounds.GetSize();
    const float Scale=FMath::Min3(TargetSize.X/FMath::Max(Size.X,1.0),TargetSize.Y/FMath::Max(Size.Y,1.0),TargetSize.Z/FMath::Max(Size.Z,1.0));
    FResidentialTraffic Item;
    Item.Component=Vehicle; Item.Scale=FVector(Scale);
    Item.PivotXY=FVector(Bounds.GetCenter().X,Bounds.GetCenter().Y,0); Item.MinZ=Bounds.Min.Z;
    Item.CreatedAt=TrafficTime; Item.Phase=Phase; Item.Route=Route;
    Item.Rate=Route==0 ? 0.10f : Route==1 ? 0.035f : 0.12f;
    Item.Height=Route==0 ? R*0.0025f : Route==1 ? R*0.38f : R*0.53f;
    Item.HeadingOffset=Size.Y>Size.X ? -90.0f : 0;
    Vehicle->SetVisibility(false,true);
    Traffic.Add(Item); AmbientVehicles.Add(Vehicle);
    if (Route==0) { ++GroundTrafficCount; AddVehicleDetail(Vehicle,UrbanPalette->CarGlassMesh); }
    else {
        ++AirTrafficCount;
        if (Route==2) for (UStaticMesh* Detail : UrbanPalette->ShuttleDetailMeshes) AddVehicleDetail(Vehicle,Detail);
    }
}

void APlanetDeliveryDistrict::AddResidentialLife(int32 Stage)
{
    if (DistrictType!=EDeliveryCargoType::Food || !UrbanPalette) return;
    const float R=SurfaceRadius;
    if (Stage==0) {
        for (int32 Side : {-1,1}) for (int32 End : {-1,1}) {
            if (AddUrbanMesh(UrbanPalette->BenchMesh,FVector2D(Side*R*0.14f,End*R*0.31f),FVector(R*0.028f,R*0.018f,R*0.018f),Side>0 ? 180 : 0,0.25f)) ++ResidentialPropCount;
            if (AddUrbanMesh(UrbanPalette->PlanterMesh,FVector2D(Side*R*0.075f,End*R*0.075f),FVector(R*0.025f,R*0.025f,R*0.025f),0,0.2f)) ++ResidentialPropCount;
            if (AddUrbanMesh(UrbanPalette->CafeSignMesh,FVector2D(Side*R*0.17f,End*R*0.17f),FVector(R*0.025f,R*0.018f,R*0.03f),Side>0 ? 180 : 0,0.4f)) ++ResidentialPropCount;
        }
        AddTraffic(UrbanPalette->CarMesh,0,0);
    } else if (Stage==1) {
        if (AddUrbanMesh(UrbanPalette->SidewalkMesh,FVector2D(R*0.45f,0),FVector(R*0.09f,R*0.08f,R*0.002f),0,0)) ++ResidentialPropCount;
        UStaticMeshComponent* Parked=AddUrbanMesh(UrbanPalette->CarMesh,FVector2D(R*0.45f,R*0.015f),FVector(R*0.019f,R*0.04f,R*0.018f),90,0.35f);
        if (Parked) { ++ResidentialPropCount; AddVehicleDetail(Parked,UrbanPalette->CarGlassMesh); }
        AddTraffic(UrbanPalette->CarMesh,0,PI);
        AddTraffic(UrbanPalette->ShuttleMesh,2,0.5f);
    } else if (Stage==2) {
        AddTraffic(UrbanPalette->AirshipMesh,1,1.5f);
        AddTraffic(UrbanPalette->ShuttleMesh,2,PI+0.5f);
    }
}

void APlanetDeliveryDistrict::UpdateTraffic(float DeltaSeconds)
{
    if (Traffic.IsEmpty()) return;
    TrafficTime+=DeltaSeconds;
    const APawn* Player=UGameplayStatics::GetPlayerPawn(this,0);
    const bool Near=!Player || FVector::DistSquared(Player->GetActorLocation(),GetActorLocation())<FMath::Square(SurfaceRadius*15);
    if (Near) {
        FVector Right,Forward; DistrictBasis(Right,Forward);
        for (FResidentialTraffic& Item : Traffic) {
            if (!IsValid(Item.Component)) continue;
            const float T=TrafficTime*Item.Rate+Item.Phase;
            const float X=SurfaceRadius*(Item.Route==0 ? 0.013f : Item.Route==1 ? 0.36f : 0.43f);
            const float Y=SurfaceRadius*(Item.Route==0 ? 0.47f : Item.Route==1 ? 0.43f : 0.34f);
            const FVector Normal=(AnchorNormal*SurfaceRadius+Right*(X*FMath::Cos(T))+Forward*(Y*FMath::Sin(T))).GetSafeNormal();
            const FVector Direction=FVector::VectorPlaneProject(Right*(-X*FMath::Sin(T))+Forward*(Y*FMath::Cos(T)),Normal).GetSafeNormal();
            const FQuat Rotation=FRotationMatrix::MakeFromXZ(Direction,Normal).ToQuat()*FRotator(0,Item.HeadingOffset,0).Quaternion();
            const float Appear=FMath::Clamp((TrafficTime-Item.CreatedAt)/0.9f,0.01f,1.0f);
            const FVector Scale=Item.Scale*Appear;
            const FVector Location=Normal*(SurfaceRadius+Item.Height*Appear-Item.MinZ*Scale.Z)-Rotation.RotateVector(Item.PivotXY*Scale);
            Item.Component->SetRelativeTransform(FTransform(Rotation,Location,Scale));
            Item.Component->SetVisibility(true,true);
        }
    }
    if (!bGrowing) SetActorTickInterval(Near ? 0.05f : 0.5f);
}


void APlanetDeliveryDistrict::AddThemedLandmarks(int32 Stage)
{
    if (!UrbanPalette) return;
    const float R=SurfaceRadius;
    if (DistrictType==EDeliveryCargoType::Fuel) {
        if (Stage==0) {
            if (AddUrbanMesh(UrbanPalette->FactoryPipeMesh,FVector2D::ZeroVector,FVector(R*0.12f,R*0.12f,R*0.075f),0,0.25f)) ++IndustrialPropCount;
            for (int32 Side : {-1,1}) for (int32 End : {-1,1})
                if (AddUrbanMesh(UrbanPalette->FactoryTankMesh,FVector2D(Side*R*0.46f,End*R*0.32f),FVector(R*0.10f,R*0.10f,R*0.20f),0,0.2f)) ++IndustrialPropCount;
        } else if (Stage==1) {
            for (int32 Side : {-1,1}) {
                if (AddUrbanMesh(UrbanPalette->FactoryPumpMesh,FVector2D(0,Side*R*0.29f),FVector(R*0.12f,R*0.12f,R*0.10f),Side>0 ? 0 : 180,0.2f)) ++IndustrialPropCount;
                if (AddUrbanMesh(UrbanPalette->FactoryChimneyMesh,FVector2D(Side*R*0.46f,R*0.10f),FVector(R*0.08f,R*0.08f,R*0.32f),0,0.3f)) ++IndustrialPropCount;
            }
        } else {
            for (int32 Side : {-1,1}) for (int32 End : {-1,1})
                if (AddUrbanMesh(UrbanPalette->FactoryPipeMesh,FVector2D(Side*R*0.24f,End*R*0.53f),FVector(R*0.13f,R*0.08f,R*0.045f),90,0.2f)) ++IndustrialPropCount;
        }
    } else if (DistrictType==EDeliveryCargoType::Missile) {
        if (Stage==0) {
            for (int32 Side : {-1,1}) for (int32 I=-2;I<=2;++I)
                if (AddUrbanMesh(UrbanPalette->BaseWallMesh,FVector2D(Side*R*0.52f,I*R*0.20f),FVector(R*0.205f,R*0.018f,R*0.055f),90,0.15f,true)) ++MilitaryPropCount;
            for (int32 End : {-1,1}) for (int32 I=-2;I<=2;++I) {
                if (End<0 && I==0) continue;
                if (AddUrbanMesh(UrbanPalette->BaseWallMesh,FVector2D(I*R*0.20f,End*R*0.52f),FVector(R*0.205f,R*0.018f,R*0.055f),0,0.15f,true)) ++MilitaryPropCount;
            }
            if (AddUrbanMesh(UrbanPalette->BaseGateMesh,FVector2D(0,-R*0.52f),FVector(R*0.205f,R*0.05f,R*0.09f),0,0.25f,true)) ++MilitaryPropCount;
        } else if (Stage==1) {
            if (AddUrbanMesh(UrbanPalette->BaseLandingPadMesh,FVector2D(0,R*0.30f),FVector(R*0.24f,R*0.24f,R*0.012f),0,0.2f)) ++MilitaryPropCount;
            UStaticMeshComponent* Radar=AddUrbanMesh(UrbanPalette->BaseRadarMesh,FVector2D::ZeroVector,FVector(R*0.12f,R*0.12f,R*0.18f),0,0.25f);
            if (Radar) { ++MilitaryPropCount; AddVehicleDetail(Radar,UrbanPalette->BaseRadarTopMesh); }
        } else {
            if (AddUrbanMesh(UrbanPalette->BaseCannonMesh,FVector2D(0,-R*0.29f),FVector(R*0.13f,R*0.13f,R*0.13f),180,0.25f)) ++MilitaryPropCount;
            UStaticMeshComponent* Parked=AddUrbanMesh(UrbanPalette->ShuttleMesh,FVector2D(0,R*0.30f),FVector(R*0.11f,R*0.11f,R*0.045f),0,0.35f);
            if (Parked) { ++MilitaryPropCount; for (UStaticMesh* Detail : UrbanPalette->ShuttleDetailMeshes) AddVehicleDetail(Parked,Detail); }
        }
    }
}
