#include "Delivery/DeliveryPrototype.h"
#include "Flight/Ship/ShipPawn.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"

FVector ADeliveryPrototype::GetStationPoint() const { return MissionStation ? MissionStation->GetActorLocation()+StationDockOffset : GetActorLocation(); }
bool ADeliveryPrototype::IsNearStation() const { return Ship && MissionStation && FVector::DistSquared(Ship->GetActorLocation(),GetStationPoint())<=FMath::Square(StationInteractionRadius); }
bool ADeliveryPrototype::RefillAtStation() {
    if (!bUseStationCampaign || !Ship || bOrbiting || !IsNearStation()) {
        Message=TEXT("REFUEL AT MINING STATION | Approach the dispatch dock in free flight.");
        MessageTime=4.0f;
        return false;
    }
    if (Ship->GetVelocity().Size()>2500.0f) {
        Message=TEXT("TOO FAST TO REFUEL | Hold B and slow below 25 m/s at the station.");
        MessageTime=4.0f;
        return false;
    }
    const float Added=Ship->RefuelShip();
    if (Added>0.0f) PlayCargoClip(FuelReceiveAudio,0.65f,1.1f);
    Message=Added>0.0f ? FString::Printf(TEXT("STATION REFUEL | +%.0f SHIP FUEL | TANK FULL"),Added) : TEXT("STATION REFUEL | SHIP FUEL ALREADY FULL");
    if (bOrderAccepted && !bRunFinished) Message+=TEXT(" | Current order continues.");
    MessageTime=4.0f;
    return true;
}
bool ADeliveryPrototype::IsNavigatingToStation() const { return bUseStationCampaign && (!bOrderAccepted || bRunFinished); }
FVector ADeliveryPrototype::GetNavigationPoint() const { return IsNavigatingToStation() ? GetStationPoint() : Center(); }
FString ADeliveryPrototype::GetNavigationName() const {
    if (IsNavigatingToStation()) return TEXT("MINING STATION - DISPATCH");
    return bUseStationCampaign && Destinations.IsValidIndex(ActiveDestinationIndex) ? Destinations[ActiveDestinationIndex].Name : TEXT("DELIVERY PLANET");
}
float ADeliveryPrototype::GetNavigationRange() const { return IsNavigatingToStation() ? StationInteractionRadius : OrbitRadius*2.8f; }
bool ADeliveryPrototype::IsDestinationUnlocked(int32 Index) const { return Destinations.IsValidIndex(Index) && Index<UnlockedPlanetCount && IsValid(Destinations[Index].Planet); }
float ADeliveryPrototype::GetBarrierRadius(int32 Index) const { return Destinations.IsValidIndex(Index) ? (Destinations[Index].Radius*1.8f+1600.0f)*3.3f : 0.0f; }
void ADeliveryPrototype::UpdateWarpApproach() {
    if (!Ship) return;
    if (!bUseStationCampaign || bOrbiting) {
        Ship->SetNavigationDestination(FVector::ZeroVector,0.0f,false);
        Ship->SetWarpDestination(FVector::ZeroVector,0.0f,false);
        return;
    }
    Ship->SetNavigationDestination(GetNavigationPoint(),IsNavigatingToStation() ? FMath::Min(3200.0f,StationInteractionRadius*0.64f) : OrbitRadius*2.2f,true);
    TArray<FVector> Hazards;TArray<float> HazardRadii;
    for (int32 I=0;I<Destinations.Num();++I) {
        if (!IsValid(Destinations[I].Planet) || (!IsNavigatingToStation() && I==ActiveDestinationIndex)) continue;
        Hazards.Add(Destinations[I].Planet->GetActorLocation());HazardRadii.Add(IsDestinationUnlocked(I) ? Destinations[I].Radius*1.3f : GetBarrierRadius(I)+1500.0f);
    }
    Ship->SetNavigationObstacles(Hazards,HazardRadii);
    // Navigation has an explicit destination; the departure station must not become its arrival target.
    // Other planets remain hazards for the navigation steering and collision probes above.
    if (Ship->IsAutoNavigating()) {
        Ship->SetWarpDestination(GetNavigationPoint(),IsNavigatingToStation() ? FMath::Min(3200.0f,StationInteractionRadius*0.64f) : OrbitRadius*2.2f,true);
        return;
    }
    const FVector Position=Ship->GetActorLocation();
    const FVector Velocity=Ship->GetVelocity();
    const FVector Direction=Velocity.SizeSquared()>10000.0f ? Velocity.GetSafeNormal()
        : Ship->GetActorQuat().RotateVector(FRotator(0.0f,Ship->GetParams().MeshYawOffsetDeg,0.0f).Vector());
    FVector ApproachCenter=GetNavigationPoint();
    float ApproachRadius=IsNavigatingToStation() ? FMath::Min(3200.0f,StationInteractionRadius*0.64f) : OrbitRadius*2.2f;
    double FirstEntry=MAX_dbl;
    // Stop at the first useful approach sphere on the flight path, including unselected planets.
    auto Consider=[&](const FVector& Location,float Radius) {
        const FVector Delta=Location-Position;
        const double Along=FVector::DotProduct(Delta,Direction);
        if (Along<=0.0) return;
        const double PerpendicularSq=FMath::Max(0.0,Delta.SizeSquared()-Along*Along);
        const double RadiusSq=FMath::Square(static_cast<double>(Radius));
        if (PerpendicularSq>RadiusSq) return;
        const double Entry=FMath::Max(0.0,Along-FMath::Sqrt(RadiusSq-PerpendicularSq));
        if (Entry<FirstEntry) { FirstEntry=Entry; ApproachCenter=Location; ApproachRadius=Radius; }
    };
    if (MissionStation) Consider(GetStationPoint(),FMath::Min(3200.0f,StationInteractionRadius*0.64f));
    for (int32 I=0;I<Destinations.Num();++I) {
        if (!IsValid(Destinations[I].Planet)) continue;
        const float Radius=IsDestinationUnlocked(I) ? (Destinations[I].Radius*1.8f+1600.0f)*2.2f : GetBarrierRadius(I)+2500.0f;
        Consider(Destinations[I].Planet->GetActorLocation(),Radius);
    }
    Ship->SetWarpDestination(ApproachCenter,ApproachRadius,true);
}
void ADeliveryPrototype::CycleDestination(int32 Direction) {
    if (!bUseStationCampaign || !bShowOrderBoard || !IsNearStation() || UnlockedPlanetCount<=0) return;
    BoardDestinationIndex=(BoardDestinationIndex+(Direction>=0 ? 1 : -1)+UnlockedPlanetCount)%UnlockedPlanetCount;
}
void ADeliveryPrototype::ActivateDestination(int32 Index) {
    if (!Destinations.IsValidIndex(Index)) return;
    ActiveDestinationIndex=Index;
    Planet=Destinations[Index].Planet; PlanetRadius=Destinations[Index].Radius;
    OrbitRadius=PlanetRadius*1.8f+1600.0f;
    Beacon->SetWorldScale3D(FVector(FMath::Max(PlanetRadius*0.045f,30.0f)/50.0f));
    AimMarker->SetWorldScale3D(FVector(FMath::Max(PlanetRadius*0.025f,20.0f)/50.0f));
}
void ADeliveryPrototype::InitializeCampaign() {
    // Configuration errors fall back to the original playable delivery mode.
    Destinations.RemoveAll([](const FDeliveryDestination& D){return !IsValid(D.Planet);});
    if (!MissionStation || Destinations.IsEmpty()) { bUseStationCampaign=false; UE_LOG(LogTemp,Warning,TEXT("Station campaign needs a station and destinations")); return; }
    SetActorEnableCollision(true);
    bShowOrderBoard=false; bOrderAccepted=false;
    CompletedDestinationMask=0;
    if (bSaveProgress && UGameplayStatics::DoesSaveGameExist(TEXT("OrbitExpressProgress"),0))
        if (const UDeliveryCampaignSave* Saved=Cast<UDeliveryCampaignSave>(UGameplayStatics::LoadGameFromSlot(TEXT("OrbitExpressProgress"),0))) CompletedDestinationMask=Saved->CompletedMask;
    int32 PrefixMask=0;
    for (int32 I=0;I<Destinations.Num();++I) { if (!(CompletedDestinationMask&(1<<I))) break;PrefixMask|=1<<I; }
    CompletedDestinationMask=PrefixMask;
    UnlockedPlanetCount=1;
    while (UnlockedPlanetCount<Destinations.Num() && (CompletedDestinationMask & (1<<(UnlockedPlanetCount-1)))) ++UnlockedPlanetCount;
    ActivateDestination(0);
    Message=TEXT("WELCOME, COURIER | Fly to MINING STATION dispatch dock, then press E to take an order.");
    StationBeacon=CreateCargoMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"),TEXT("/Game/Delivery/MI_DeliveryAim.MI_DeliveryAim"));
    StationBeacon->SetWorldLocation(GetStationPoint()); StationBeacon->SetWorldScale3D(FVector(4.0f));
    UStaticMesh* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    UStaticMesh* Rock=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Delivery/Collision/SM_AsteroidFragment_1_Collision.SM_AsteroidFragment_1_Collision"));
    UMaterialInterface* DustMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Delivery/M_PlanetLockDust.M_PlanetLockDust"));
    for (int32 I=0;I<Destinations.Num();++I) {
        const float Radius=GetBarrierRadius(I);
        const FVector Location=Destinations[I].Planet->GetActorLocation();
        USphereComponent* Blocker=NewObject<USphereComponent>(this);
        Blocker->SetSphereRadius(Radius); Blocker->SetCollisionProfileName(TEXT("BlockAll"));
        Blocker->SetGenerateOverlapEvents(false); AddInstanceComponent(Blocker); Blocker->RegisterComponent();
        Blocker->SetWorldLocation(Location); PlanetBarriers.Add(Blocker);
        UStaticMeshComponent* Dust=NewObject<UStaticMeshComponent>(this);
        Dust->SetStaticMesh(Sphere); Dust->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Dust->SetCastShadow(false); AddInstanceComponent(Dust); Dust->RegisterComponent();
        Dust->SetWorldLocation(Location); Dust->SetWorldScale3D(FVector(Radius/50.0f));
        if (DustMaterial) Dust->SetMaterial(0,DustMaterial);
        PlanetDust.Add(Dust);
        UInstancedStaticMeshComponent* Rocks=NewObject<UInstancedStaticMeshComponent>(this);
        Rocks->SetStaticMesh(Rock); Rocks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Rocks->SetCastShadow(false); AddInstanceComponent(Rocks); Rocks->RegisterComponent(); Rocks->SetWorldLocation(Location);
        // One instanced component per planet keeps the barrier inexpensive.
        for (int32 J=0;J<72;++J) {
            const float Z=1.0f-2.0f*(J+0.5f)/72.0f, A=J*2.399963f;
            const FVector N(FMath::Sqrt(1-Z*Z)*FMath::Cos(A),FMath::Sqrt(1-Z*Z)*FMath::Sin(A),Z);
            Rocks->AddInstance(FTransform(FRotator(J*17.0f,J*41.0f,J*9.0f),N*Radius,FVector(8.0f+(J%5)*3.0f)));
        }
        BarrierRocks.Add(Rocks);
    }
    RefreshBarriers();
}
void ADeliveryPrototype::RefreshBarriers() {
    for (int32 I=0;I<PlanetBarriers.Num();++I) {
        const bool Locked=!IsDestinationUnlocked(I);
        PlanetBarriers[I]->SetCollisionEnabled(Locked ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        PlanetDust[I]->SetVisibility(Locked); BarrierRocks[I]->SetVisibility(Locked);
    }
}
void ADeliveryPrototype::CompleteCampaignDestination() {
    if (!IsDestinationUnlocked(ActiveDestinationIndex)) return;
    const int32 Before=CompletedDestinationMask;
    CompletedDestinationMask|=(1<<ActiveDestinationIndex);
    while (UnlockedPlanetCount<Destinations.Num() && (CompletedDestinationMask & (1<<(UnlockedPlanetCount-1)))) ++UnlockedPlanetCount;
    RefreshBarriers();
    if (Before!=CompletedDestinationMask && bSaveProgress && bSaveRecords && (!bEnableAdventure || SessionSavePrefix==TEXT("OrbitExpressSession"))) {
        UDeliveryCampaignSave* Saved=Cast<UDeliveryCampaignSave>(UGameplayStatics::CreateSaveGameObject(UDeliveryCampaignSave::StaticClass()));
        Saved->CompletedMask=CompletedDestinationMask;
        if (!UGameplayStatics::SaveGameToSlot(Saved,TEXT("OrbitExpressProgress"),0)) UE_LOG(LogTemp,Warning,TEXT("Could not save planet progress"));
    }
}
