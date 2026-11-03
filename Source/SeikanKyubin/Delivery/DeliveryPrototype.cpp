#include "Delivery/DeliveryPrototype.h"
#include "Delivery/PlanetDeliveryDistrict.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "Flight/Ship/ShipPawn.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInterface.h"
#include "InputCoreTypes.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"

ADeliveryPrototype::ADeliveryPrototype()
{
    PrimaryActorTick.bCanEverTick = true;
    DistrictPalette=TSoftObjectPtr<UDeliveryDistrictPalette>(FSoftObjectPath(TEXT("/Game/Delivery/Development/DA_DefaultDistricts.DA_DefaultDistricts")));
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DeliveryBeacon"));
    Beacon->SetupAttachment(RootComponent);
    AimMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AimMarker"));
    AimMarker->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    for (UStaticMeshComponent* Comp : {Beacon.Get(), AimMarker.Get()})
    {
        Comp->SetStaticMesh(Sphere.Object);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetCastShadow(false);
        Comp->SetGenerateOverlapEvents(false);
    }
    AimMarker->SetVisibility(false);
}

void ADeliveryPrototype::BeginPlay()
{
    Super::BeginPlay();
    if (bEnablePlanetDevelopment && !DistrictPalette.IsNull())
        DistrictLoadHandle=UAssetManager::GetStreamableManager().RequestAsyncLoad(DistrictPalette.ToSoftObjectPath());
    if (bUseStationCampaign) InitializeCampaign();
    LoadShipUpgrades();
    DeliveryGoal=FMath::Max(DeliveryGoal,1);
    StartingCargo=FMath::Max(StartingCargo,DeliveryGoal);
    Cargo=StartingCargo;
    ChallengeDuration=FMath::Max(ChallengeDuration,1.0f);
    if (UGameplayStatics::DoesSaveGameExist(TEXT("OrbitExpressRecords"),0))
        if (const UDeliveryChallengeSave* Saved=Cast<UDeliveryChallengeSave>(UGameplayStatics::LoadGameFromSlot(TEXT("OrbitExpressRecords"),0))) BestScore=Saved->BestScore;
    ParcelAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_ParcelWhoosh.S_ParcelWhoosh"));
    SuccessAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_DeliverySuccess.S_DeliverySuccess"));
    MissileAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_RocketLaunch.S_RocketLaunch"));
    ImpactAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_MissileImpact.S_MissileImpact"));
    if (!ImpactAudio) ImpactAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_LaserShot.S_LaserShot"));
    MissileFlightAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_MissileFlight.S_MissileFlight"));
    FuelHitAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_FuelContainerHit.S_FuelContainerHit"));
    FuelLeakAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_FuelLeak.S_FuelLeak"));
    FuelReceiveAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_FuelReceive.S_FuelReceive"));
    FoodThrowAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_FoodThrow.S_FoodThrow"));
    ImpactPulse=CreateCargoMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"),TEXT("/Game/Delivery/Cargo/M_CargoImpact.M_CargoImpact"));
    ImpactPulse->SetVisibility(false);
    if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Delivery/MI_DeliveryBeacon.MI_DeliveryBeacon"))) Beacon->SetMaterial(0,M);
    if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Delivery/MI_DeliveryAim.MI_DeliveryAim"))) AimMarker->SetMaterial(0,M);
    OrbitRadius = FMath::Max(OrbitRadius, PlanetRadius + 2000.0f);
    Beacon->SetWorldScale3D(FVector(FMath::Max(PlanetRadius*0.045f, 30.0f)/50.0f));
    AimMarker->SetWorldScale3D(FVector(FMath::Max(PlanetRadius*0.025f, 20.0f)/50.0f));
    if (Planet)
    {
        // Visual planet assets are often configured as decorations. Delivery supplies the surface logic.
        TArray<UStaticMeshComponent*> Components;
        Planet->GetComponents(Components);
        for (UStaticMeshComponent* Comp : Components) Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}
FVector ADeliveryPrototype::Center() const { return Planet ? Planet->GetActorLocation() : GetActorLocation(); }
static FVector SurfaceDirection(float Longitude, float Latitude)
{
    return FVector(FMath::Cos(Longitude)*FMath::Cos(Latitude),FMath::Sin(Longitude)*FMath::Cos(Latitude),FMath::Sin(Latitude));
}
FVector ADeliveryPrototype::AimPoint() const { return Center()+SurfaceDirection(Angle+AimYaw,DeliveryHoldLatitude+AimLatitude)*PlanetRadius; }
float ADeliveryPrototype::GetReceiverTolerance() const { return IsMovingReceiverActive() ? FMath::Clamp(ReceiverRadiusDegrees,6.0f,25.0f) : GetCargoHitTolerance(); }
bool ADeliveryPrototype::IsDeliveryAimAligned() const
{
    return Ship && Planet && FVector::DotProduct((AimPoint()-Center()).GetSafeNormal(),(GetReceiverLeadPoint()-Center()).GetSafeNormal())>=FMath::Cos(FMath::DegreesToRadians(GetReceiverTolerance()));
}
void ADeliveryPrototype::AdjustDeliveryAim(float Right,float Up)
{
    if (!bOrbiting || bShowOrderBoard || bRunFinished) return;
    SetAimOffset(AimYaw-Right,AimLatitude+Up);
}
FVector ADeliveryPrototype::GetOrbitCameraAnchor() const { return Center()+SurfaceDirection(Angle,DeliveryHoldLatitude)*DeliveryHoldRadius; }
FVector ADeliveryPrototype::TargetPointAt(float Time) const
{
    const float Travel=FMath::Max(0.0f,Time-TargetStartTime);
    const float Phase=Delivered*1.7f;
    const float Latitude=TargetLatitude+0.06f*(FMath::Sin(Travel*.4f+Phase)-FMath::Sin(Phase));
    const float Longitude=TargetAngle+.10f*FMath::Sin(Travel*FMath::Max(.2f,TargetAngularSpeed*4));
    return Center()+SurfaceDirection(Longitude,Latitude)*(PlanetRadius+30.0f);
}
bool ADeliveryPrototype::IsMovingReceiverActive() const
{
    return bUseMovingReceiver && bFreeThrowPrototype && CargoType==EDeliveryCargoType::Food && (!bUseStationCampaign || ActiveDestinationIndex==0);
}
bool ADeliveryPrototype::IsReceiverRushSpeed() const
{
    return false; // Retained for Blueprint compatibility: delivery is now a stationary hold.
}
FVector ADeliveryPrototype::GetReceiverLeadPoint() const
{
    if (!Ship) return TargetPoint();
    float Time=0;
    for (int I=0;I<3;++I) {
        const float Distance=FVector::Dist(GetForwardCargoMuzzle(),TargetPointAt(ChallengeElapsed+Time))/100;
        Time=Distance/FMath::Max(ForwardCargoSpeedMs,10.0f);
        if (ForwardCargoMode && ForwardCargoAccelerationMs>0) Time=(-ForwardCargoSpeedMs+FMath::Sqrt(ForwardCargoSpeedMs*ForwardCargoSpeedMs+2*ForwardCargoAccelerationMs*Distance))/ForwardCargoAccelerationMs;
    }
    return TargetPointAt(ChallengeElapsed+Time);
}
FVector ADeliveryPrototype::TargetPoint() const { return TargetPointAt(ChallengeElapsed); }
FVector ADeliveryPrototype::PredictedTargetPoint() const { return TargetPointAt(ChallengeElapsed+(bChallengeStarted && !bRunFinished ? GetParcelFlightDuration() : 0.0f)); }
float ADeliveryPrototype::GetTimeRemaining() const { return FMath::Max(0.0f,ChallengeDuration-ChallengeElapsed); }
bool ADeliveryPrototype::IsBonusWindowOpen() const { return bChallengeStarted && !bRunFinished && FMath::Fmod(ChallengeElapsed,8.0f)>=5.5f; }
float ADeliveryPrototype::GetWindowSeconds() const
{
    const float Phase=FMath::Fmod(ChallengeElapsed,8.0f);
    return IsBonusWindowOpen() ? 8.0f-Phase : 5.5f-Phase;
}
float ADeliveryPrototype::GetAimErrorDegrees() const
{
    return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct((AimPoint()-Center()).GetSafeNormal(),(PredictedTargetPoint()-Center()).GetSafeNormal()),-1.0,1.0)));
}
FString ADeliveryPrototype::GetResultRank() const
{
    if (!bChallengeComplete) return TEXT("TRY AGAIN");
    return Score>=2000 ? TEXT("S") : Score>=1400 ? TEXT("A") : Score>=900 ? TEXT("B") : TEXT("C");
}
FVector ADeliveryPrototype::ParcelPath(float T) const {
    if (bFreeProjectile) {
        const float U=LaunchTrajectory==1 ? T*T : T;
        return FMath::Lerp(ThrowStart,ThrowEnd,U)+(LaunchTrajectory==2 ? LaunchGravity*(T*T) : FVector::ZeroVector);
    }
    return FMath::Square(1.0f-T)*ThrowStart+2.0f*(1.0f-T)*T*ThrowControl+T*T*ThrowEnd; }
FVector ADeliveryPrototype::PreviewPath(float T) const
{
    if (!Ship) return AimPoint();
    const FVector Start=Ship->GetActorLocation();
    FVector End=AimPoint();
    const float Dot=FVector::DotProduct((End-Center()).GetSafeNormal(),(PredictedTargetPoint()-Center()).GetSafeNormal());
    if (Dot>=FMath::Cos(FMath::DegreesToRadians(GetCargoHitTolerance()))) End=PredictedTargetPoint();
    const FVector Tangent(-FMath::Sin(Angle),FMath::Cos(Angle),0.0f);
    const FVector Control=(Start+End)*0.5f+Tangent*OrbitRadius*0.4f+FVector::UpVector*PlanetRadius*0.3f;
    return FMath::Square(1-T)*Start+2*(1-T)*T*Control+T*T*End;
}
void ADeliveryPrototype::NextTarget()
{
    TargetStartTime=ChallengeElapsed;
    TargetAngle = Angle + (Delivered%3-1)*.22f;
    TargetLatitude = DeliveryHoldLatitude+(Delivered%3-1)*.12f;
    Beacon->SetWorldLocation(TargetPoint());
}
void ADeliveryPrototype::ToggleOrbit()
{
    if (!Ship || !Planet) return;
    if (bUseStationCampaign && !bOrbiting && IsNearStation())
    {
        if (RefillAtStation() && (!bOrderAccepted || bRunFinished) && !bShowOrderBoard) ToggleOrderBoard();
        return;
    }
    if (bUseStationCampaign && !bOrbiting && IsNavigatingToStation()) { ToggleOrderBoard(); return; }
    if (!bOrderAccepted) { bShowOrderBoard=true; Message=TEXT("SELECT AN ORDER | Press 1, 2 or 3 before departure."); return; }
    if (bOrbiting)
    {
        bOrbiting=false; bAutoDeliverySuppressed=true;
        OrbitTrimOffset=FVector2D::ZeroVector; OrbitTrimVelocity=FVector2D::ZeroVector;
        Ship->SetDeliveryOrbit(false,FVector::ZeroVector,FVector::ZeroVector,Center());
        bAiming=false;
        Message=IsNavigatingToStation() ? TEXT("FREE FLIGHT | Return to MINING STATION and press E to choose the next order.") : TEXT("FREE FLIGHT | Leave the approach area, then return for automatic delivery.");
        return;
    }
    if (FVector::Dist(Ship->GetActorLocation(),Center()) > OrbitRadius*2.8f)
    {
        Message=TEXT("Too far away. Fly closer to the marked planet.");
        return;
    }
    const FVector Relative=Ship->GetActorLocation()-Center();
    Angle=FMath::Atan2(Relative.Y,Relative.X);
    DeliveryHoldRadius=FMath::Max(static_cast<float>(Relative.Size()),PlanetRadius+2000);
    DeliveryHoldLatitude=FMath::Asin(FMath::Clamp(static_cast<float>(Relative.Z/FMath::Max(Relative.Size(),1.0)),-1.0f,1.0f));
    AimYaw=0.0f; AimLatitude=0.0f;
    bOrbiting=true;
    OrbitTrimOffset=FVector2D::ZeroVector; OrbitTrimVelocity=FVector2D::ZeroVector;
    if (!bChallengeStarted && !bRunFinished)
    {
        bChallengeStarted=true;
        ChallengeElapsed=0.0f;
        NextTarget();
    }
    Ship->SetDeliveryOrbit(true,GetOrbitCameraAnchor(),FVector::ZeroVector,Center());
    Ship->SetDeliveryFacingPoint(AimPoint());
    Message=TEXT("DELIVERY HOLD | MOUSE / RIGHT STICK AIM | WASD SMALL TRIM | LMB / RT / A DELIVER");
    MessageTime=4.0f;
}
void ADeliveryPrototype::AimAtTarget()
{
    const FVector Direction=(GetReceiverLeadPoint()-Center()).GetSafeNormal();
    SetAimOffset(FMath::FindDeltaAngleRadians(Angle,FMath::Atan2(Direction.Y,Direction.X)),FMath::Asin(Direction.Z)-DeliveryHoldLatitude);
}
void ADeliveryPrototype::SetAimOffset(float Longitude,float Latitude)
{
    AimYaw=FMath::Clamp(Longitude,-.65f,.65f);
    AimLatitude=FMath::Clamp(Latitude,-0.45f,0.45f);
}
void ADeliveryPrototype::ThrowPackage()
{
    if (!CanLaunchCargo()) return;
    if (bFreeThrowPrototype) { LaunchFreePackage(); return; }
    if (!Ship || !bOrbiting || !bOrderAccepted || bShowOrderBoard || Parcel || Cargo<=0 || bRunFinished) return;
    bFreeProjectile=false;
    if (CargoType==EDeliveryCargoType::Missile)
    {
        if (MissileAudio)
        {
            MissilePlayback=UGameplayStatics::SpawnSound2D(this,MissileAudio,0.35f);
            if (MissilePlayback) MissilePlayback->SetUISound(false);
        }
        if (MissileFlightAudio)
        {
            MissileFlightPlayback=UGameplayStatics::SpawnSound2D(this,MissileFlightAudio,0.32f);
            if (MissileFlightPlayback) MissileFlightPlayback->SetUISound(false);
        }
    }
    else if (CargoType==EDeliveryCargoType::Food && FoodThrowAudio) PlayCargoClip(FoodThrowAudio,0.55f,0.75f);
    else if (ParcelAudio) PlayCargoClip(ParcelAudio,0.65f,0.8f);
    ThrowDuration=GetParcelFlightDuration();
    ThrowCargoBonus=GetCargoRewardBonus();
    ThrowStart=Ship->GetActorLocation();
    const FVector A=(AimPoint()-Center()).GetSafeNormal();
    const FVector B=(PredictedTargetPoint()-Center()).GetSafeNormal();
    LastMissAngle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(A,B),-1.0,1.0)));
    bThrowHit=LastMissAngle<=GetCargoHitTolerance();
    bThrowPerfect=LastMissAngle<=GetCargoPerfectTolerance();
    bThrowWindow=bThrowPerfect && IsBonusWindowOpen();
    ++ThrowsAttempted;
    ThrowEnd=bThrowHit ? PredictedTargetPoint() : AimPoint();
    const FVector Tangent(-FMath::Sin(Angle),FMath::Cos(Angle),0.0f);
    ThrowControl=(ThrowStart+ThrowEnd)*0.5f+Tangent*OrbitRadius*0.4f+FVector::UpVector*PlanetRadius*0.3f;
    const bool Missile=CargoType==EDeliveryCargoType::Missile, Fuel=CargoType==EDeliveryCargoType::Fuel;
    const TCHAR* Material=CargoType==EDeliveryCargoType::Food ? TEXT("/Game/Delivery/Cargo/M_CargoFood.M_CargoFood") : Fuel ? TEXT("/Game/Delivery/Cargo/M_CargoFuel.M_CargoFuel") : Missile ? TEXT("/Game/Delivery/Cargo/M_CargoMissile.M_CargoMissile") : TEXT("/Game/Delivery/MI_DeliveryParcel.MI_DeliveryParcel");
    Parcel=CreateCargoMesh(Missile || Fuel ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder") : TEXT("/Engine/BasicShapes/Cube.Cube"),Material);
    Parcel->SetWorldLocation(ThrowStart);
    Parcel->SetWorldScale3D((Missile ? FVector(0.4f,0.4f,2.0f) : Fuel ? FVector(0.9f,0.9f,1.3f) : FVector(0.8f))*FMath::Clamp(CargoVisualMultiplier,1.0f,8.0f));
    UStaticMesh* CargoVisual=CargoType==EDeliveryCargoType::Food ? FoodCargoMesh.Get() : Fuel ? FuelCargoMesh.Get() : Missile ? MissileCargoMesh.Get() : nullptr;
    if (CargoVisual) {
        Parcel->SetStaticMesh(CargoVisual);
        Parcel->EmptyOverrideMaterials(); // Preserve imported crate materials.
        const FVector Size=CargoVisual->GetBoundingBox().GetSize();
        Parcel->SetWorldScale3D(FVector(FMath::Clamp(CargoVisualMultiplier,1.0f,8.0f)*(Missile ? 200.0f : Fuel ? 150.0f : 120.0f)/FMath::Max3(Size.X,Size.Y,Size.Z)));
    }
    if (Missile)
    {
        if (!CargoVisual) {
        MissileNose=CreateCargoMesh(TEXT("/Engine/BasicShapes/Cone.Cone"),Material);
        MissileNose->SetWorldScale3D(FVector(0.6f,0.6f,0.7f));
        }
        MissileFlame=CreateCargoMesh(TEXT("/Engine/BasicShapes/Cone.Cone"),TEXT("/Game/Delivery/Cargo/M_CargoFlame.M_CargoFlame"));
    }
    FlightTime=0.0f;
    --Cargo;
    Message=FString::Printf(TEXT("%s AWAY!"),*GetCargoName());
}
void ADeliveryPrototype::CompleteThrow()
{
    DestroyParcel();
    if (CargoType==EDeliveryCargoType::Missile || bFreeProjectile)
    {
        // A missed receiver still impacts the planet, but earns no delivery reward.
        ImpactPulseTime=0.45f;
        ImpactPulse->SetWorldLocation(ThrowEnd);
        ImpactPulse->SetVisibility(true);
        PlayCargoClip(ImpactAudio,0.65f,1.6f);
    }
    if (bThrowHit)
    {
        DevelopPlanetAtImpact();
        ++Delivered; ++Combo;
        if (bThrowPerfect) ++PerfectDeliveries;
        if (bThrowWindow) ++WindowHits;
        if (SuccessAudio) UGameplayStatics::PlaySound2D(this,SuccessAudio,0.7f,bThrowWindow ? 1.25f : bThrowPerfect ? 1.12f : 1.0f);
        const int32 Reward=(bThrowPerfect ? 150 : 100)*FMath::Min(Combo,3)+(bThrowWindow ? 200 : 0)+ThrowCargoBonus;
        CargoBonusScore+=ThrowCargoBonus;
        if (CargoType==EDeliveryCargoType::Fuel) PlayCargoClip(FuelReceiveAudio,0.45f,1.4f);
        Score+=Reward;
        Message=FString::Printf(TEXT("%s DELIVERED! +%d (CARGO +%d) | DELIVERY STREAK %d"),*GetCargoName(),Reward,ThrowCargoBonus,Combo);
        if (!LastDevelopmentMessage.IsEmpty()) Message+=TEXT(" | ")+LastDevelopmentMessage;
        if (Delivered>=DeliveryGoal) FinishChallenge(true);
        else NextTarget();
    }
    else { Combo=0; Message=TEXT("MISSED | Aim ahead of the moving zone. Spare parcels available."); }
    if (Cargo<=0 && ForwardCargoPending<=0 && !bRunFinished) FinishChallenge(false);
    MessageTime=3.0f;
}
void ADeliveryPrototype::FinishChallenge(bool bSuccess)
{
    if (bRunFinished) return;
    if (bSuccess) AwardUpgradeParts(8);
    BankFlightSkillChain();
    bResultDismissed=false;
    bRunFinished=true; bChallengeComplete=bSuccess; bAiming=false;
    TimeBonus=bSuccess ? FMath::FloorToInt(GetTimeRemaining())*5 : 0;
    Score+=TimeBonus;
    LastRunScore=Score;
    if (bSuccess && Score>BestScore)
    {
        BestScore=Score;
        if (bSaveRecords && (!bEnableAdventure || SessionSavePrefix==TEXT("OrbitExpressSession")))
        {
            UDeliveryChallengeSave* Record=Cast<UDeliveryChallengeSave>(UGameplayStatics::CreateSaveGameObject(UDeliveryChallengeSave::StaticClass()));
            Record->BestScore=BestScore;
            if (!UGameplayStatics::SaveGameToSlot(Record,TEXT("OrbitExpressRecords"),0)) UE_LOG(LogTemp,Warning,TEXT("Could not save Orbit Express best score"));
        }
    }
    if (bSuccess && bUseStationCampaign) CompleteCampaignDestination();
    const bool bFuelReward=bSuccess && bOrderAccepted && Delivered>=DeliveryGoal && CargoType==EDeliveryCargoType::Fuel && Ship;
    const float FuelAdded=bFuelReward ? Ship->RefuelShip(40.0f) : 0.0f;
    if (FuelAdded>0.0f) PlayCargoClip(FuelReceiveAudio,0.65f,1.1f);
    if (bUseStationCampaign && bSuccess)
        Message=FString::Printf(TEXT("ORDER COMPLETE | %d / %d PLANETS OPEN | Return to MINING STATION for a new order."),UnlockedPlanetCount,Destinations.Num());
    else Message=bSuccess ? TEXT("CHALLENGE COMPLETE | Press R to try for a better score.") : TEXT("OUT OF PARCELS | Press R for a fresh challenge.");
    if (bSuccess) Message+=TEXT(" | +8 PARTS");
    if (bSuccess && !LastDevelopmentMessage.IsEmpty()) Message+=TEXT(" | ")+LastDevelopmentMessage;
    if (bFuelReward) Message+=FuelAdded>0.0f ? FString::Printf(TEXT(" SHIP FUEL +%.0f."),FuelAdded) : TEXT(" SHIP FUEL REWARD: TANK FULL.");
    if (bSessionStarted) SaveSession();
}
void ADeliveryPrototype::RestartRoute()
{
    ++ForwardCargoGeneration;ForwardCargoPending=0;
    if (bUseStationCampaign && !bOrderAccepted) return;
    StopCargoAudio();
    DestroyParcel();
    LastDevelopmentMessage.Reset();
    ResetFlightSkills();
    Delivered=0; Score=0; Combo=0; Cargo=StartingCargo; AimYaw=0; AimLatitude=0;
    OrbitTrimOffset=FVector2D::ZeroVector; OrbitTrimVelocity=FVector2D::ZeroVector;
    ChallengeElapsed=0.0f; TimeBonus=0; PerfectDeliveries=0; WindowHits=0; ThrowsAttempted=0;
    bResultDismissed=false;
    bRunFinished=false; bChallengeComplete=false; bChallengeStarted=bOrbiting;
    bThrowHit=false; bThrowPerfect=false; bThrowWindow=false; bFreeProjectile=false; bAiming=false; AimCycleTime=0;
    OrderElapsed=0.0f; FuelIntegrity=100.0f; CargoBonusScore=0; ThrowCargoBonus=0;
    ImpactPulseTime=0.0f;
    if (ImpactPulse) ImpactPulse->SetVisibility(false);
    NextTarget();
    Message=bUseAssistAiming && bFreeThrowPrototype ? FString::Printf(TEXT("%s ORDER | Deliver %d cargo. Approach the planet to enter delivery automatically, then fire on the small ring."),*GetCargoName(),DeliveryGoal) : FString::Printf(TEXT("%s ORDER | Deliver %d cargo. Green window + precise aim = bonus!"),*GetCargoName(),DeliveryGoal);
    MessageTime=3.0f;
}
void ADeliveryPrototype::Tick(float Dt)
{
    if (bUsePolygonScene && !bPolygonSceneApplied) ApplyPolygonScene();
    // First tick runs after level Blueprint construction and BeginPlay material setup.
    if (!bPlanetStyleApplied && StyleTestPlanet && StyleTestMaterial) {
        TArray<UStaticMeshComponent*> Surfaces;
        StyleTestPlanet->GetComponents(Surfaces);
        for (UStaticMeshComponent* Surface : Surfaces) {
            const FString Name=Surface->GetName();
            if (Name==TEXT("SM_Planet_Sphere") || Name==TEXT("SM_Planet_Sphere_Baked"))
                for (int32 Slot=0;Slot<Surface->GetNumMaterials();++Slot) Surface->SetMaterial(Slot,StyleTestMaterial);
        }
        bPlanetStyleApplied=true;
    }

    Super::Tick(Dt);
    UpdateCargoAudio();
    APlayerController* PC=UGameplayStatics::GetPlayerController(this,0);
    if (!PC || !Planet) return;
    // The director drives the old ship only: hull damage events, warp destination and upgrades are AShipPawn state
    // the plugin ship does not have, and the director is not in the new ship's level.
    AShipPawn* Current=Cast<AShipPawn>(PC->GetPawn());
    if (Current!=Ship)
    {
        if (Ship) { Ship->bMiningAimInputCaptured=false;Ship->OnHullDamaged.RemoveDynamic(this,&ADeliveryPrototype::OnCargoHullDamage); Ship->SetWarpDestination(FVector::ZeroVector,0.0f,false); }
        Ship=Current; bOrbiting=false;
        if (Ship) Ship->OnHullDamaged.AddDynamic(this,&ADeliveryPrototype::OnCargoHullDamage);
        if (Ship) {
            for (TActorIterator<AActor> It(GetWorld()); It; ++It)
            {
                if (It->GetClass()->GetName().Contains(TEXT("BP_BlackHole")))
                {
                    const FBox Bounds=It->GetComponentsBoundingBox(true);
                    const FVector Extent=Bounds.GetExtent();
                    Ship->SetSceneBounds(Bounds.GetCenter(),FMath::Min3(Extent.X,Extent.Y,Extent.Z)*0.85f);
                    break;
                }
            }
            Ship->SetPartsUpgrades(EngineLevel,FuelLevel,CannonLevel);
            Ship->bDeliveryHUDActive=true;
            Ship->SetGravityEnabled(false);
            Ship->AddTickPrerequisiteActor(this); }
    }
    if (!Ship) return;
    if (bEnableAdventure && TickAdventure(Dt)) return;
    UpdateWarpApproach();
    if (bUseStationCampaign && bShowOrderBoard && !IsNearStation()) bShowOrderBoard=false;
    if (bOrderAccepted && !bRunFinished) OrderElapsed+=Dt;
    if (bChallengeStarted && !bRunFinished)
    {
        const float Previous=ChallengeElapsed;
        ChallengeElapsed+=Dt;
        if (Previous<ChallengeDuration && ChallengeElapsed>=ChallengeDuration)
        {
            Message=TEXT("TIME BONUS EXPIRED | Keep delivering. Precision bonuses still count!");
            MessageTime=4.0f;
        }
    }
    if (!Overlay)
    {
        Overlay=CreateWidget<UDeliveryOverlay>(PC);
        Overlay->Delivery=this;
        Overlay->SetVisibility(ESlateVisibility::HitTestInvisible);
        Overlay->AddToViewport(10);
    }
    Ship->bFlightControlsBlocked=bShowOrderBoard || (bRunFinished && !bResultDismissed);
    UpdateAssistAim();
    UpdateFlightSkills(Dt);
    UpdateShipUpgrades(Dt);
    const bool E=PC->IsInputKeyDown(EKeys::E), Space=PC->IsInputKeyDown(EKeys::SpaceBar), R=PC->IsInputKeyDown(EKeys::R);
    const bool Tab=PC->IsInputKeyDown(EKeys::Tab);
    if (Tab && !bTabWasDown) ToggleOrderBoard();
    bTabWasDown=Tab;
    const bool Left=PC->IsInputKeyDown(EKeys::Left), Right=PC->IsInputKeyDown(EKeys::Right);
    if (bShowOrderBoard && bUseStationCampaign) {
        if (Left && !bBoardLeftWasDown) CycleDestination(-1);
        if (Right && !bBoardRightWasDown) CycleDestination(1);
    }
    bBoardLeftWasDown=Left; bBoardRightWasDown=Right;
    const FKey OrderKeys[3]={EKeys::One,EKeys::Two,EKeys::Three};
    for (int32 I=0;I<3;++I)
    {
        const bool Held=PC->IsInputKeyDown(OrderKeys[I]);
        if (Held && !bOrderKeyWasDown[I] && bShowOrderBoard) { if (bShowShipyard) BuyShipUpgrade(I); else SelectOrder(static_cast<EDeliveryCargoType>(I+1)); }
        bOrderKeyWasDown[I]=Held;
    }
    const float AutoRange=OrbitRadius*FMath::Clamp(AutoDeliveryRangeMultiplier,1.f,2.8f);
    const float ApproachDistance=FVector::Distance(Ship->GetActorLocation(),Center());
    if (ApproachDistance>AutoRange*1.15f || !bOrderAccepted) bAutoDeliverySuppressed=false;
    if (bAutoEnterDelivery && !E && !bAutoDeliverySuppressed && !bOrbiting && bOrderAccepted && !bRunFinished && !bShowOrderBoard &&
        !Ship->bFlightControlsBlocked && !Ship->IsWarpRequested() && Ship->GetWarpAmount()<.01f && !Ship->bWarpArrivalBraking &&
        (!bUseStationCampaign || (IsDestinationUnlocked(ActiveDestinationIndex) && !IsNearStation())) && ApproachDistance<=AutoRange) {
        ToggleOrbit();
    }
    if (E && !bEWasDown) InteractDelivery();
    if (R && !bRWasDown) RestartRoute();
    if (bOrbiting && !Ship->IsInDeliveryOrbit()) { bOrbiting=false; OrbitTrimOffset=FVector2D::ZeroVector; OrbitTrimVelocity=FVector2D::ZeroVector; }
    if (bOrbiting)
    {
        const auto* AimPC=Cast<AFCSPlayerController>(PC);
        if (!bRunFinished && !bShowOrderBoard && (!AimPC || !AimPC->IsPrototypeDebugOpen())) {
            float MX=0,MY=0,RX=0,RY=0;PC->GetInputMouseDelta(MX,MY);
            PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_RightStick,RX,RY);
            RX=FMath::Abs(RX)>.15f ? RX : 0;RY=FMath::Abs(RY)>.15f ? RY : 0;
            AdjustDeliveryAim(MX*.003f+(RX+float(PC->IsInputKeyDown(EKeys::Right))-float(PC->IsInputKeyDown(EKeys::Left)))*Dt*.6f,
                MY*.003f+(RY+float(PC->IsInputKeyDown(EKeys::Up))-float(PC->IsInputKeyDown(EKeys::Down)))*Dt*.45f);
        }
        FVector2D Input=bOrbitTrimOverride ? OrbitTrimInputOverride : FVector2D(float(PC->IsInputKeyDown(EKeys::D))-float(PC->IsInputKeyDown(EKeys::A)),float(PC->IsInputKeyDown(EKeys::W))-float(PC->IsInputKeyDown(EKeys::S)));
        if (bShowOrderBoard || bRunFinished || (AimPC && AimPC->IsPrototypeDebugOpen())) Input=FVector2D::ZeroVector;
        OrbitTrimVelocity=FMath::Vector2DInterpTo(OrbitTrimVelocity,Input.GetClampedToMaxSize(1.0f)*FMath::Min(OrbitTrimSpeed,600.f),Dt,7.0f);
        const FVector2D Previous=OrbitTrimOffset;OrbitTrimOffset+=OrbitTrimVelocity*Dt;
        const float H=FMath::Min(1200.f,OrbitRadius*.05f),V=FMath::Min(800.f,OrbitRadius*.035f);
        OrbitTrimOffset.X=FMath::Clamp(OrbitTrimOffset.X,-static_cast<double>(H),static_cast<double>(H));
        OrbitTrimOffset.Y=FMath::Clamp(OrbitTrimOffset.Y,-static_cast<double>(V),static_cast<double>(V));
        const FVector2D Rate=(OrbitTrimOffset-Previous)/FMath::Max(Dt,.001f);
        const FVector TrimRight(FMath::Sin(Angle),-FMath::Cos(Angle),0);
        const FVector Up=FVector::CrossProduct(-SurfaceDirection(Angle,DeliveryHoldLatitude),TrimRight).GetSafeNormal();
        Ship->SetDeliveryOrbit(true,GetOrbitCameraAnchor()+TrimRight*OrbitTrimOffset.X+Up*OrbitTrimOffset.Y,TrimRight*Rate.X+Up*Rate.Y,Center());
        Ship->SetDeliveryFacingPoint(AimPoint());
        Ship->SetDeliveryCameraAnchor(GetOrbitCameraAnchor(),PlanetRadius);
    }
    const bool Mode=PC->IsInputKeyDown(EKeys::F6), Fire=PC->IsInputKeyDown(EKeys::LeftMouseButton);
    const bool Trajectory=PC->IsInputKeyDown(EKeys::T);
    if (Mode && !bModeWasDown) SetFreeThrowMode(!bFreeThrowPrototype);
    if (Trajectory && !bTrajectoryWasDown) CycleTrajectory();
    Ship->bDeliveryAimInputCaptured=bOrbiting && bFreeThrowPrototype && !bUseAssistAiming && !bShowOrderBoard && bOrderAccepted && (PC->IsInputKeyDown(EKeys::RightMouseButton) || PC->IsInputKeyDown(EKeys::Gamepad_LeftTrigger));
    if (bFreeThrowPrototype) {
        if (bUseAssistAiming) {
            bAiming=IsAssistAimLocked();
            if (Fire && !bFireWasDown) FireForwardCargo();
        } else {
            SetFreeAimHeld(PC->IsInputKeyDown(EKeys::RightMouseButton) || PC->IsInputKeyDown(EKeys::Gamepad_LeftTrigger));
            if (bAiming) AimCycleTime+=Dt;
            if (Fire && !bFireWasDown && bAiming) ThrowPackage();
        }
    } else {
        bAiming=bOrbiting && !bShowOrderBoard && Space && !Parcel && Cargo>0 && !bRunFinished;
        if (bSpaceWasDown && !Space && bOrbiting) ThrowPackage();
    }
    bModeWasDown=Mode; bFireWasDown=Fire; bTrajectoryWasDown=Trajectory;
    bEWasDown=E; bSpaceWasDown=Space; bRWasDown=R;
    Beacon->SetVisibility(bOrbiting && bOrderAccepted && !bRunFinished);
    Beacon->SetWorldLocation(TargetPoint());
    AimMarker->SetVisibility(bAiming && !bFreeThrowPrototype);
    if (bAiming) AimMarker->SetWorldLocation(AimPoint());
    if (Parcel)
    {
        const FVector PreviousParcel=Parcel->GetComponentLocation();
        FlightTime+=Dt;
        const float T=FMath::Clamp(FlightTime/ThrowDuration,0.0f,1.0f);
        Parcel->SetWorldLocation(ParcelPath(T));
        if (CargoType==EDeliveryCargoType::Missile)
        {
            const FVector Direction=(ParcelPath(FMath::Min(T+0.01f,1.0f))-ParcelPath(FMath::Max(T-0.01f,0.0f))).GetSafeNormal();
            const FQuat Rotation=FQuat::FindBetweenNormals(FVector::UpVector,Direction);
            Parcel->SetWorldRotation(Rotation);
            if (MissileNose) MissileNose->SetWorldLocationAndRotation(Parcel->GetComponentLocation()+Direction*125.0f,Rotation);
            MissileFlame->SetWorldLocationAndRotation(Parcel->GetComponentLocation()-Direction*(160.0f*FMath::Clamp(CargoVisualMultiplier,1.0f,8.0f)),FQuat::FindBetweenNormals(FVector::UpVector,-Direction));
            MissileFlame->SetWorldScale3D(FVector(0.6f,0.6f,2.0f+0.4f*FMath::Sin(FlightTime*45.0f))*FMath::Clamp(CargoVisualMultiplier,1.0f,8.0f));
        }
        else Parcel->AddWorldRotation(FRotator(Dt*100.0f,Dt*70.0f,0.0f));
        if (bFreeProjectile) {
            // Swept analytic sphere: visual planet meshes have collision disabled.
            // Score only after the flying cargo actually crosses the planet surface.
            const FVector Segment=Parcel->GetComponentLocation()-PreviousParcel;
            const FVector Offset=PreviousParcel-Center();
            const double A=Segment.SizeSquared(), B=2*FVector::DotProduct(Offset,Segment);
            const double C=Offset.SizeSquared()-FMath::Square(PlanetRadius);
            const double Disc=B*B-4*A*C;
            if (A>SMALL_NUMBER && Disc>=0) {
                const double HitT=(-B-FMath::Sqrt(Disc))/(2*A);
                if (HitT>=0 && HitT<=1) {
                    ThrowEnd=PreviousParcel+Segment*HitT; bThrowHit=true; CompleteThrow();
                } else if (T>=1) CompleteThrow();
            } else if (T>=1) CompleteThrow();
        } else if (T>=1.0f) CompleteThrow();
    }
    if (ImpactPulseTime>0.0f)
    {
        ImpactPulseTime=FMath::Max(0.0f,ImpactPulseTime-Dt);
        ImpactPulse->SetWorldScale3D(FVector(3.0f+(0.45f-ImpactPulseTime)*70.0f));
        if (ImpactPulseTime<=0.0f) ImpactPulse->SetVisibility(false);
    }
    MessageTime=FMath::Max(0.0f,MessageTime-Dt);
}
void ADeliveryPrototype::EndPlay(const EEndPlayReason::Type Reason)
{
    if (bSessionStarted && Reason!=EEndPlayReason::EndPlayInEditor) SaveSession();
    if (SessionMenu) SessionMenu->RemoveFromParent();
    StopCargoAudio();
    DestroyParcel();
    if (Overlay) Overlay->RemoveFromParent();
    if (Ship) Ship->OnHullDamaged.RemoveDynamic(this,&ADeliveryPrototype::OnCargoHullDamage);
    if (Ship) { Ship->bMiningAimInputCaptured=false;Ship->bDeliveryAimInputCaptured=false; Ship->SetDeliveryOrbit(false,FVector::ZeroVector,FVector::ZeroVector,Center()); Ship->SetWarpDestination(FVector::ZeroVector,0.0f,false); Ship->RemoveTickPrerequisiteActor(this); }
    for (APlanetDeliveryDistrict* District : PlanetDistricts) if (IsValid(District)) District->Destroy();
    PlanetDistricts.Empty(); DistrictLoadHandle.Reset();
    Super::EndPlay(Reason);
}






float ADeliveryPrototype::GetApproachDistanceM() const
{
    return Ship ? FMath::Max(0.0f,static_cast<float>(FVector::Dist(Ship->GetActorLocation(),GetNavigationPoint()))-GetNavigationRange())/100.0f : 0.0f;
}
float ADeliveryPrototype::GetApproachSeconds() const
{
    if (!Ship || !Planet) return -1.0f;
    const float Distance=GetApproachDistanceM();
    if (Distance<=0.0f) return 0.0f;
    const float Closing=FVector::DotProduct(Ship->GetVelocity(),(GetNavigationPoint()-Ship->GetActorLocation()).GetSafeNormal())/100.0f;
    return Closing>1.0f ? Distance/Closing : -1.0f;
}
FString ADeliveryPrototype::GetNavigationHint() const
{
    if (bUseStationCampaign && !bOrbiting && IsNearStation())
    {
        if (Ship->GetVelocity().Size()>2500.0f) return TEXT("STATION APPROACH | HOLD B TO SLOW BELOW 25 m/s FOR REFUEL");
        return bOrderAccepted && !bRunFinished ? TEXT("MINING STATION | E REFILL SHIP FUEL | CURRENT ORDER CONTINUES") : TEXT("MINING STATION | E REFILL SHIP FUEL AND OPEN ORDERS");
    }
    if (Ship && Ship->bWarpArrivalBraking) return TEXT("AUTO ARRIVAL BRAKING | WARP DISENGAGED AT APPROACH RANGE");
    if (Ship && !bOrbiting && Ship->ShipFuel<=0.0f) return TEXT("FUEL EMPTY | COAST TO MINING STATION FOR REFUEL | B BRAKES");
    if (IsNavigatingToStation()) return TEXT("FOLLOW THE STATION MARKER | HOLD SPACE WARP | Q AUTO NAV | E REFUEL / ORDERS");
    if (!bOrderAccepted) return TEXT("1 FOOD | 2 FUEL | 3 MISSILE  -  SELECT AN ORDER");
    if (!Ship || !Planet) return TEXT("LOCATING DELIVERY PLANET...");
    if (bRunFinished) return bFreeThrowPrototype ? TEXT("ORDER FINISHED | RETURN TO STATION | R RETRY") : TEXT("R  REPLAY CHALLENGE | E  LEAVE ORBIT");
    if (!bOrbiting) return GetApproachDistanceM()<=0 ? TEXT("APPROACH PLANET | DELIVERY STARTS AUTOMATICALLY IN RANGE") : TEXT("APPROACH DELIVERY PLANET | AUTOMATIC DELIVERY IN RANGE");
    if (bFreeThrowPrototype && bUseAssistAiming) return IsAssistAimLocked() ? TEXT("TARGET LOCK | LMB / A / V FIRE | 1/2 OR DPAD UP/DOWN TYPE") : TEXT("MOVE TARGET INTO AIM AREA | NO LOCK: SHIP-FORWARD SHOT | F2 TUNE");
    if (bFreeThrowPrototype) return CanFreeAim() ? TEXT("RMB AIM / LMB TIMING THROW | PAD A FORWARD CARGO | DPAD UP/DOWN TYPE | F2 TUNE") : TEXT("APPROACH PLANET | PAD A FORWARD CARGO | DPAD UP/DOWN TYPE | F2 TUNE");
    if (bOrbiting) return IsBonusWindowOpen() ? TEXT("GREEN BONUS WINDOW! PERFECT RELEASE EARNS +200") : TEXT("AIM AHEAD OF THE MOVING DROP ZONE | RELEASE SPACE TO THROW");
    if (Ship->bComfortBraking) return TEXT("BRAKING | HOLD B TO STOP");
    if (GetApproachDistanceM()<=0.0f) return TEXT("IN RANGE | PRESS E TO ENTER ORBIT");
    const float Speed=Ship->GetVelocity().Size()/100.0f;
    const float StopDistance=Speed*Speed/(2.0f*FMath::Max(Ship->BrakeDecelerationMs,10.0f));
    const float Closing=FVector::DotProduct(Ship->GetVelocity(),(Center()-Ship->GetActorLocation()).GetSafeNormal());
    if (Closing>100.0f && GetApproachDistanceM()<StopDistance+200.0f) return TEXT("SLOW DOWN | HOLD B TO BRAKE");
    return bUseStationCampaign ? TEXT("APPROACH DELIVERY PLANET | Q AUTO NAV | HOLD SPACE WARP | Z STOP") : TEXT("APPROACH DELIVERY PLANET | B TO BRAKE");
}




bool ADeliveryPrototype::SelectOrder(EDeliveryCargoType Type)
{
    if (bShowShipyard) return false;
    if (Type==EDeliveryCargoType::Parcel) return false;
    if (bUseStationCampaign && IsCargoDistrictFull(BoardDestinationIndex,Type)) {
        Message=TEXT("DISTRICT FULL | Choose another cargo type or another unlocked planet");MessageTime=5;return false;
    }
    if (bUseStationCampaign) {
        if (!IsNearStation() || !bShowOrderBoard || !IsDestinationUnlocked(BoardDestinationIndex) || (bOrderAccepted && !bRunFinished)) return false;
        ActivateDestination(BoardDestinationIndex);
    }
    if ((bChallengeStarted && !bRunFinished) || Parcel || static_cast<uint8>(Type)>static_cast<uint8>(EDeliveryCargoType::Missile)) return false;
    ++ForwardCargoGeneration;ForwardCargoPending=0;
    CargoType=Type; bOrderAccepted=true; bShowOrderBoard=false; bAutoDeliverySuppressed=false;
    RestartRoute();
    return true;
}
void ADeliveryPrototype::ToggleOrderBoard()
{
    if (bShowShipyard) { bShowShipyard=false;bShowOrderBoard=false;return; }
    if (bUseStationCampaign) {
        if (bOrbiting || !IsNearStation()) { Message=TEXT("GO TO MINING STATION | Approach the marked dispatch dock and press E."); return; }
        if (bOrderAccepted && !bRunFinished) { Message=TEXT("DELIVER THE CURRENT ORDER FIRST | R retries the same cargo."); return; }
        bShowOrderBoard=!bShowOrderBoard;
        if (bShowOrderBoard) BoardDestinationIndex=FMath::Max(0,UnlockedPlanetCount-1);
        return;
    }
    if (bChallengeStarted && !bRunFinished) { Message=TEXT("FINISH THIS ORDER FIRST | R restarts the current cargo."); return; }
    bShowOrderBoard=bOrderAccepted ? !bShowOrderBoard : true;
}
FString ADeliveryPrototype::GetCargoName() const
{
    switch (CargoType)
    {
        case EDeliveryCargoType::Food: return TEXT("FOOD");
        case EDeliveryCargoType::Fuel: return TEXT("FUEL");
        case EDeliveryCargoType::Missile: return TEXT("MISSILE");
        default: return TEXT("PARCEL");
    }
}
float ADeliveryPrototype::GetFoodFreshnessRemaining() const { return FMath::Max(0.0f,FoodFreshDuration-OrderElapsed); }
int32 ADeliveryPrototype::GetCargoRewardBonus() const
{
    switch (CargoType)
    {
        case EDeliveryCargoType::Food: return FMath::RoundToInt(100.0f*FMath::Clamp(GetFoodFreshnessRemaining()/FMath::Max(1.0f,FoodFreshDuration),0.0f,1.0f));
        case EDeliveryCargoType::Fuel: return FMath::RoundToInt(125.0f*FMath::Clamp(FuelIntegrity/100.0f,0.0f,1.0f));
        case EDeliveryCargoType::Missile: return 100;
        default: return 0;
    }
}
FString ADeliveryPrototype::GetCargoStatus() const
{
    if (!bOrderAccepted) return TEXT("NO ORDER | PRESS 1 / 2 / 3");
    if (CargoType==EDeliveryCargoType::Food) return FString::Printf(TEXT("FOOD  FRESH %.0fs | CARGO BONUS +%d / HIT"),GetFoodFreshnessRemaining(),GetCargoRewardBonus());
    if (CargoType==EDeliveryCargoType::Fuel) return FString::Printf(TEXT("FUEL CARGO %.0f%% INTACT | +%d / HIT | FULL ORDER +40 SHIP FUEL"),FuelIntegrity,GetCargoRewardBonus());
    if (CargoType==EDeliveryCargoType::Missile) return TEXT("MISSILE  BASE RECEIVER | AIM <=5 DEG | CARGO BONUS +100 / HIT");
    return TEXT("STANDARD PARCEL | CLASSIC DELIVERY");
}
float ADeliveryPrototype::GetCargoHitTolerance() const { return CargoType==EDeliveryCargoType::Missile ? 5.0f : 12.0f; }
float ADeliveryPrototype::GetCargoPerfectTolerance() const { return CargoType==EDeliveryCargoType::Missile ? 2.0f : 4.0f; }
float ADeliveryPrototype::GetParcelFlightDuration() const { return CargoType==EDeliveryCargoType::Missile ? 1.2f : 1.8f; }
void ADeliveryPrototype::OnCargoHullDamage(float Damage)
{
    if (Damage>0) BreakFlightSkillChain();
    if (!bOrderAccepted || bRunFinished || CargoType!=EDeliveryCargoType::Fuel || Damage<=0.0f) return;
    const float PreviousIntegrity=FuelIntegrity;
    FuelIntegrity=FMath::Max(0.0f,FuelIntegrity-Damage*0.8f);
    if (FuelIntegrity<PreviousIntegrity)
    {
        PlayCargoClip(FuelHitAudio,0.65f,0.7f);
        PlayCargoClip(FuelLeakAudio,0.35f,1.1f);
    }
    Message=FString::Printf(TEXT("FUEL CONTAINER DAMAGED | Integrity %.0f%%. Fly carefully!"),FuelIntegrity);
    MessageTime=4.0f;
}
UStaticMeshComponent* ADeliveryPrototype::CreateCargoMesh(const TCHAR* MeshPath,const TCHAR* MaterialPath)
{
    UStaticMeshComponent* Comp=NewObject<UStaticMeshComponent>(this);
    Comp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,MeshPath));
    Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Comp->SetCastShadow(false); Comp->SetGenerateOverlapEvents(false);
    AddInstanceComponent(Comp); Comp->RegisterComponent();
    if (UMaterialInterface* M=LoadObject<UMaterialInterface>(nullptr,MaterialPath)) Comp->SetMaterial(0,M);
    return Comp;
}
void ADeliveryPrototype::DestroyParcel()
{
    for (UStaticMeshComponent* Comp : {Parcel.Get(),MissileNose.Get(),MissileFlame.Get()})
        if (Comp) Comp->DestroyComponent();
    Parcel=nullptr; MissileNose=nullptr; MissileFlame=nullptr;
    if (IsValid(MissilePlayback)) MissilePlayback->FadeOut(0.15f,0.0f);
    MissilePlayback=nullptr;
    if (IsValid(MissileFlightPlayback)) MissileFlightPlayback->FadeOut(0.10f,0.0f);
    MissileFlightPlayback=nullptr;
}


UAudioComponent* ADeliveryPrototype::PlayCargoClip(USoundBase* Sound,float Volume,float MaxDuration)
{
    if (!Sound || !GetWorld()) return nullptr;
    UAudioComponent* Playback=UGameplayStatics::SpawnSound2D(this,Sound,Volume);
    if (Playback)
    {
        Playback->SetUISound(false);
        CargoEffectPlaybacks.Add(Playback);
        CargoEffectStopTimes.Add(GetWorld()->GetTimeSeconds()+MaxDuration);
    }
    return Playback;
}
void ADeliveryPrototype::UpdateCargoAudio()
{
    const float Now=GetWorld()->GetTimeSeconds();
    for (int32 I=CargoEffectPlaybacks.Num()-1;I>=0;--I)
    {
        UAudioComponent* Playback=CargoEffectPlaybacks[I];
        if (!IsValid(Playback) || !Playback->IsPlaying() || Now>=CargoEffectStopTimes[I])
        {
            if (IsValid(Playback) && Playback->IsPlaying()) Playback->FadeOut(0.08f,0.0f);
            CargoEffectPlaybacks.RemoveAtSwap(I);
            CargoEffectStopTimes.RemoveAtSwap(I);
        }
    }
}
void ADeliveryPrototype::StopCargoAudio()
{
    for (UAudioComponent* Playback : CargoEffectPlaybacks) if (IsValid(Playback)) Playback->Stop();
    CargoEffectPlaybacks.Reset(); CargoEffectStopTimes.Reset();
    if (IsValid(MissileFlightPlayback)) MissileFlightPlayback->Stop();
    MissileFlightPlayback=nullptr;
    if (IsValid(MissilePlayback)) MissilePlayback->Stop();
    MissilePlayback=nullptr;
}

bool ADeliveryPrototype::CanFreeAim() const
{
    if (!CanLaunchCargo() || ForwardCargoPending>0) return false;
    const FVector Delta=Center()-Ship->GetActorLocation();
    const APlayerController* PC=UGameplayStatics::GetPlayerController(this,0);
    const FVector Forward=PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Vector() : Ship->GetActorForwardVector();
    return Delta.Size()>PlanetRadius+100 && Delta.Size()<=OrbitRadius*2.8f && FVector::DotProduct(Forward,Delta.GetSafeNormal())>=0.34f;
}
float ADeliveryPrototype::GetTimingQuality() const
{
    return 0.5f-0.5f*FMath::Cos(2*PI*AimCycleTime/FMath::Max(AimCycleSeconds,0.5f));
}
void ADeliveryPrototype::SetFreeAimHeld(bool Held)
{
    const bool Active=bFreeThrowPrototype && Held && CanFreeAim();
    if (Active && !bAiming) AimCycleTime=0;
    bAiming=Active;
}
void ADeliveryPrototype::SetFreeThrowMode(bool Enabled)
{
    if (Parcel) { Message=TEXT("WAIT FOR CARGO BEFORE CHANGING MODE"); return; }
    // Switching aiming style must not silently leave the required delivery orbit.
    bFreeThrowPrototype=Enabled; bAiming=false; AimCycleTime=0;
    Message=Enabled ? TEXT("AUTO DELIVERY | APPROACH PLANET, THEN FIRE ON SMALL GREEN RING") : TEXT("AUTO DELIVERY | SPACE RELEASE TO THROW");
}
void ADeliveryPrototype::CycleTrajectory()
{
    if (!bFreeThrowPrototype || Parcel || bShowOrderBoard) return;
    TrajectoryMode=(TrajectoryMode+1)%3;
}
FString ADeliveryPrototype::GetTrajectoryName() const
{
    return TrajectoryMode==1 ? TEXT("ACCELERATING") : TrajectoryMode==2 ? TEXT("PLANET GRAVITY") : TEXT("STRAIGHT");
}
void ADeliveryPrototype::LaunchFreePackage()
{
    if (!bAiming || !CanFreeAim()) return;
    LastTimingQuality=GetTimingQuality();
    // Reuse cargo visuals/audio and bookkeeping; replace only trajectory and scoring.
    bFreeThrowPrototype=false;
    const bool WasOrbiting=bOrbiting; bOrbiting=true;
    ThrowPackage();
    bOrbiting=WasOrbiting; bFreeThrowPrototype=true;
    if (!Parcel) return;
    bChallengeStarted=true; bFreeProjectile=true; bAiming=false;
    LaunchTrajectory=TrajectoryMode;
    bThrowHit=false; bThrowPerfect=LastTimingQuality>=0.92f; bThrowWindow=bThrowPerfect && IsBonusWindowOpen();
    const FVector Forward=(Center()-ThrowStart).GetSafeNormal();
    const FVector Side=FVector::CrossProduct(Forward,FVector::UpVector).GetSafeNormal(SMALL_NUMBER,FVector::RightVector);
    // Deterministic offset makes timing learnable. Wide ring can miss the whole planet.
    ThrowEnd=Center()+Forward*PlanetRadius+Side*(PlanetRadius*1.8f*(1-LastTimingQuality));
    LaunchGravity=Forward*(PlanetRadius*0.65f);
    if (LaunchTrajectory==2) ThrowEnd-=LaunchGravity;
    ThrowDuration=FMath::Clamp(FVector::Dist(ThrowStart,Center())/FMath::Max(ProjectileSpeed,100.0f),0.7f,8.0f);
    Message=LastTimingQuality>=0.92f ? TEXT("PERFECT RELEASE!") : LastTimingQuality>=0.55f ? TEXT("GOOD RELEASE") : TEXT("WIDE RELEASE - MAY MISS");
}

void ADeliveryPrototype::InteractDelivery()
{
    if (bShowShipyard) { bShowShipyard=false;bShowOrderBoard=false;return; }
    // Closing a result is independent of proximity to the station or orbit mode.
    if (bRunFinished && !bResultDismissed && !bShowOrderBoard) {
        bResultDismissed=true;
        if (bOrbiting) ToggleOrbit();
        return;
    }
    if (!bShowOrderBoard || (bUseStationCampaign && !bOrbiting && IsNearStation())) ToggleOrbit();
}

void ADeliveryPrototype::DevelopPlanetAtImpact()
{
    LastDevelopmentMessage.Reset();
    if (!bEnablePlanetDevelopment || !Planet || CargoType==EDeliveryCargoType::Parcel) return;
    UDeliveryDistrictPalette* Palette=DistrictPalette.LoadSynchronous();
    if (!Palette) { UE_LOG(LogTemp,Warning,TEXT("Delivery district palette missing; delivery score remains valid.")); return; }
    APlanetDeliveryDistrict* Existing=nullptr;
    for (APlanetDeliveryDistrict* District : PlanetDistricts) {
        if (!IsValid(District) || District->HostPlanet!=Planet) continue;
        if (District->DistrictType==CargoType) { Existing=District; break; }
    }
    if (!Existing) {
        const TArray<TObjectPtr<UStaticMesh>>& Meshes=CargoType==EDeliveryCargoType::Fuel ? Palette->FactoryMeshes :
            CargoType==EDeliveryCargoType::Missile ? Palette->BaseMeshes : Palette->HousingMeshes;
        if (Meshes.IsEmpty()) return;
        // Prefer the actual landing spot; only move aside when another district occupies it.
        const FVector ImpactNormal=(ThrowEnd-Center()).GetSafeNormal();
        FVector Axis=FVector::CrossProduct(ImpactNormal,FVector::UpVector).GetSafeNormal();
        if (Axis.IsNearlyZero()) Axis=FVector::RightVector;
        FVector Normal=ImpactNormal;
        for (int32 Attempt=0;Attempt<8;++Attempt) {
            bool Occupied=false;
            for (APlanetDeliveryDistrict* Other : PlanetDistricts) {
                if (IsValid(Other) && Other->HostPlanet==Planet &&
                    FVector::DotProduct(Normal,Other->GetActorTransform().TransformVectorNoScale(Other->AnchorNormal))>0.40f) {
                    Occupied=true; break;
                }
            }
            if (!Occupied) break;
            const FVector CandidateAxis=FQuat(ImpactNormal,Attempt*2.39996323f).RotateVector(Axis);
            Normal=FQuat(CandidateAxis,1.25f).RotateVector(ImpactNormal);
        }
        FActorSpawnParameters Params; Params.Owner=this;
        Existing=GetWorld()->SpawnActor<APlanetDeliveryDistrict>(APlanetDeliveryDistrict::StaticClass(),FTransform::Identity,Params);
        if (!Existing) return;
        Existing->Initialize(Planet,Center(),PlanetRadius,Normal,CargoType,Meshes,DistrictRiseSeconds,Palette,DistrictBuildingSize);
        PlanetDistricts.Add(Existing);
    }
    const int32 OldStage=Existing->DevelopmentStage;
    Existing->AddDeliveryStage();
    LastDevelopmentMessage=FString::Printf(TEXT("%s %s | STAGE %d / 3"),*Existing->GetDistrictName(),
        Existing->DevelopmentStage>OldStage ? TEXT("RISING") : TEXT("ESTABLISHED"),Existing->DevelopmentStage);
}


void ADeliveryPrototype::ApplyPolygonScene()
{
    // Blueprint construction may recreate instance components. Apply once after BeginPlay.
    auto HideOriginal=[](AActor* Actor) {
        if (!Actor) return;
        TArray<UStaticMeshComponent*> Parts; Actor->GetComponents(Parts);
        for (UStaticMeshComponent* Part : Parts) Part->SetVisibility(false,false);
    };
    HideOriginal(MissionStation);
    for (int32 I=0;I<FMath::Min(3,Destinations.Num());++I) HideOriginal(Destinations[I].Planet);
    // Explicit map tags mark only replaced planet hosts; never hide stars or black holes.
    for (TActorIterator<AActor> It(GetWorld());It;++It) {
        if (It->ActorHasTag(TEXT("PolygonPlanetHost")) && !It->GetClass()->GetName().Contains(TEXT("Star"))) HideOriginal(*It);
    }
    if (!StyleAsteroidMeshes.IsEmpty()) {
        for (TActorIterator<AActor> It(GetWorld());It;++It) {
            if (!It->GetClass()->GetName().Contains(TEXT("AsteroidField"))) continue;
            TArray<UInstancedStaticMeshComponent*> Groups; It->GetComponents(Groups);
            int32 Index=0;
            for (UInstancedStaticMeshComponent* Group : Groups) {
                UStaticMesh* Old=Group->GetStaticMesh();
                UStaticMesh* New=StyleAsteroidMeshes[Index++%StyleAsteroidMeshes.Num()];
                if (!Old || !New || Old==New) continue;
                const FVector A=Old->GetBoundingBox().GetSize(), B=New->GetBoundingBox().GetSize();
                const float Factor=A.GetMax()/FMath::Max(B.GetMax(),1.0);
                TArray<FTransform> Instances;
                for (int32 I=0;I<Group->GetInstanceCount();++I) { FTransform T;Group->GetInstanceTransform(I,T,false);T.SetScale3D(T.GetScale3D()*Factor);Instances.Add(T); }
                Group->SetStaticMesh(New);Group->EmptyOverrideMaterials();
                for (int32 I=0;I<Instances.Num();++I) Group->UpdateInstanceTransform(I,Instances[I],false,I==Instances.Num()-1,true);
                Group->SetCollisionProfileName(TEXT("BlockAll"));
            }
        }
    }
    bPolygonSceneApplied=true;
}


int32 ADeliveryPrototype::GetPlanetBuildingStages(int32 Index) const {
    if (!Destinations.IsValidIndex(Index)) return 0;
    int32 Total=0;
    for (const APlanetDeliveryDistrict* D:PlanetDistricts) if (IsValid(D) && D->HostPlanet==Destinations[Index].Planet) Total+=FMath::Clamp(D->DevelopmentStage,0,3);
    return FMath::Clamp(Total,0,9);
}
bool ADeliveryPrototype::IsCargoDistrictFull(int32 Index,EDeliveryCargoType Type) const {
    if (!Destinations.IsValidIndex(Index)) return false;
    for (const APlanetDeliveryDistrict* D:PlanetDistricts) if (IsValid(D) && D->HostPlanet==Destinations[Index].Planet && D->DistrictType==Type && D->DevelopmentStage>=3) return true;
    return false;
}
float ADeliveryPrototype::GetCargoSpreadRadius() const {
    if (!bUseRhythmicAim || !bUseAssistAiming || !IsAssistAimLocked()) return 0;
    const float Alpha=GetAssistAimSpreadAlpha();
    return Alpha<.06f ? 0 : PlanetRadius*FMath::Clamp(AssistAimMaxSpreadRadius,0.f,3.f)*Alpha;
}
