#include "Delivery/DeliveryPrototype.h"
#include "Flight/Ship/ShipPawn.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"

void ADeliveryPrototype::LoadShipUpgrades()
{
    UpgradeParts=EngineLevel=FuelLevel=CannonLevel=0;
    if (bSaveProgress && UGameplayStatics::DoesSaveGameExist(UpgradeSaveSlot,0)) {
        if (const auto* Saved=Cast<UDeliveryUpgradeSave>(UGameplayStatics::LoadGameFromSlot(UpgradeSaveSlot,0))) {
            UpgradeParts=FMath::Clamp(Saved->Parts,0,999999);
            EngineLevel=FMath::Clamp(Saved->Engine,0,3);FuelLevel=FMath::Clamp(Saved->Fuel,0,3);CannonLevel=FMath::Clamp(Saved->Cannon,0,3);
        }
    }
    if (Ship) Ship->SetPartsUpgrades(EngineLevel,FuelLevel,CannonLevel);
    CannonAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_LaserShot.S_LaserShot"));
}
bool ADeliveryPrototype::SaveShipUpgrades()
{
    if (!bSaveProgress || !bSaveRecords) return false;
    auto* Saved=Cast<UDeliveryUpgradeSave>(UGameplayStatics::CreateSaveGameObject(UDeliveryUpgradeSave::StaticClass()));
    Saved->Parts=UpgradeParts;Saved->Engine=EngineLevel;Saved->Fuel=FuelLevel;Saved->Cannon=CannonLevel;
    const bool Ok=UGameplayStatics::SaveGameToSlot(Saved,UpgradeSaveSlot,0);
    if (!Ok) UE_LOG(LogTemp,Warning,TEXT("Could not save ship upgrades"));
    if (Ok && bSessionStarted) SaveSession();
    return Ok;
}
void ADeliveryPrototype::AwardUpgradeParts(int32 Amount)
{
    if (Amount<=0) return;
    UpgradeParts=static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(UpgradeParts)+Amount,0,999999));
    SaveShipUpgrades();
}
int32 ADeliveryPrototype::GetShipUpgradeLevel(int32 Type) const
{
    return Type==0 ? EngineLevel : Type==1 ? FuelLevel : Type==2 ? CannonLevel : -1;
}
int32 ADeliveryPrototype::GetShipUpgradeCost(int32 Type) const
{
    const int32 Level=GetShipUpgradeLevel(Type);
    return Level<0 || Level>=3 ? 0 : (Type==2 ? 8 : 6)*(Level+1);
}
void ADeliveryPrototype::ToggleShipyard()
{
    if (bShowShipyard) { bShowShipyard=false;bShowOrderBoard=false;return; }
    if (!bUseStationCampaign || !IsNearStation() || !Ship || bOrbiting || Ship->IsInDeliveryOrbit() || Ship->IsWarpRequested() || Ship->HullHealth<=0 || Ship->GetVelocity().Size()>2500) {
        Message=TEXT("SHIPYARD | Return to MINING STATION and slow below 25 m/s");MessageTime=3;return;
    }
    Ship->SetNavigationDestination(FVector::ZeroVector,0,false);
    bShowOrderBoard=true;bShowShipyard=true;
}
bool ADeliveryPrototype::BuyShipUpgrade(int32 Type)
{
    if (Type<0 || Type>2 || !bShowShipyard || !bShowOrderBoard || !IsNearStation() || !Ship || bOrbiting || Ship->IsInDeliveryOrbit() || Ship->IsWarpRequested() || Ship->HullHealth<=0 || Ship->GetVelocity().Size()>2500) return false;
    const int32 Level=GetShipUpgradeLevel(Type),Cost=GetShipUpgradeCost(Type);
    if (Level>=3) { Message=TEXT("UPGRADE ALREADY AT MAX LEVEL");MessageTime=3;return false; }
    if (UpgradeParts<Cost) { Message=TEXT("NOT ENOUGH PARTS | Complete orders (+8) or break asteroids (+1)");MessageTime=4;return false; }
    UpgradeParts-=Cost;
    if (Type==0) ++EngineLevel;else if(Type==1) ++FuelLevel;else ++CannonLevel;
    Ship->SetPartsUpgrades(EngineLevel,FuelLevel,CannonLevel);
    const bool Saved=SaveShipUpgrades();PlayCargoClip(SuccessAudio,.6f,1.1f);
    Message=FString::Printf(TEXT("UPGRADE INSTALLED | -%d PARTS | ENGINE %d FUEL %d CANNON %d"),Cost,EngineLevel,FuelLevel,CannonLevel);MessageTime=4;
    if (bSaveProgress && bSaveRecords && !Saved) Message+=TEXT(" | SAVE FAILED");
    return true;
}
bool ADeliveryPrototype::CanFireMiningCannon() const
{
    const auto* PC=Cast<AFCSPlayerController>(UGameplayStatics::GetPlayerController(this,0));
    return !bSessionMenuOpen && Ship && CannonLevel>0 && !bShowOrderBoard && !bOrbiting && !Ship->IsInDeliveryOrbit() && !Ship->IsWarpRequested() && Ship->GetWarpAmount()<.01f && !Ship->bWarpArrivalBraking && !(bRunFinished && !bResultDismissed) && Ship->HullHealth>0 && Ship->ShipFuel>=.35f && (!PC || !PC->IsPrototypeDebugOpen());
}
bool ADeliveryPrototype::FireMiningCannon()
{
    if (!CanFireMiningCannon() || GetWorld()->GetTimeSeconds()<NextMiningCannonTime) return false;
    NextMiningCannonTime=GetWorld()->GetTimeSeconds()+.30f-.05f*CannonLevel;
    Ship->ShipFuel=FMath::Max(0.0f,Ship->ShipFuel-.35f);++CannonShotsFired;
    const FVector Direction=Ship->GetFlightForward();
    const FVector Start=Ship->GetCannonMuzzlePoint(1);
    const FVector End=Start+Direction*GetMiningCannonRangeM()*100;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MiningCannon),false,Ship);Query.AddIgnoredActor(this);
    FHitResult Hit;const bool Blocked=GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Query);
    const FVector Impact=Blocked ? Hit.ImpactPoint : End;
    // Short travelling pulses keep weapon range independent of visible beam length.
    FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (float Side:{-1.0f,1.0f}) {
    const FVector BeamStart=Ship->GetCannonMuzzlePoint(Side),BeamDirection=(Impact-BeamStart).GetSafeNormal();
    const float Distance=FVector::Dist(BeamStart,Impact), Length=FMath::Min(800.f,Distance);
    // A small muzzle flash makes close-range hits readable without extending
    // the laser across the whole screen or changing its damage trace.
    if(auto* Flash=GetWorld()->SpawnActor<AStaticMeshActor>(BeamStart,FRotator::ZeroRotator,Params)) {
        auto* Glow=Flash->GetStaticMeshComponent();Glow->SetMobility(EComponentMobility::Movable);
        Glow->SetCollisionEnabled(ECollisionEnabled::NoCollision);Glow->SetCastShadow(false);
        Glow->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Delivery/Weapons/M_MiningLaser.M_MiningLaser"))) Glow->SetMaterial(0,Material);
        Flash->SetActorScale3D(FVector(FMath::Clamp(CannonBeamWidthCm,28.f,100.f)*1.2f/100.f));
        Flash->Tags.Add(TEXT("MiningCannonMuzzleFlash"));Flash->SetLifeSpan(.12f);
    }
    // A level-one 400m pulse remains readable long enough to read from the chase camera.
    const float TravelDistance=FMath::Max(0.f,Distance-Length);
    const float PulseLife=FMath::Clamp(TravelDistance/30000.f,.18f,3.f);
    const float PulseSpeed=TravelDistance/PulseLife;
    if (auto* Beam=GetWorld()->SpawnActor<AStaticMeshActor>(BeamStart+BeamDirection*(Length*.5f),FQuat::FindBetweenNormals(FVector::UpVector,BeamDirection).Rotator(),Params)) {
        auto* Mesh=Beam->GetStaticMeshComponent();Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetCastShadow(false);Mesh->SetBoundsScale(32.f);
        Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
        if (auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Delivery/Weapons/M_MiningLaser.M_MiningLaser"))) Mesh->SetMaterial(0,Material);
        Beam->Tags.Add(TEXT("MiningCannonBeam"));
        Beam->SetActorScale3D(FVector(FMath::Clamp(CannonBeamWidthCm,8.f,100.f)/100,FMath::Clamp(CannonBeamWidthCm,8.f,100.f)/100,Length/100));
        auto* Movement=NewObject<UProjectileMovementComponent>(Beam);
        Beam->AddInstanceComponent(Movement);Movement->SetUpdatedComponent(Mesh);
        Movement->ProjectileGravityScale=0;Movement->bSweepCollision=false;
        Movement->bInitialVelocityInLocalSpace=false;
        Movement->Velocity=BeamDirection*PulseSpeed;Movement->RegisterComponent();
        Beam->SetLifeSpan(PulseLife);
    }
    }
    PlayCargoClip(CannonAudio,.35f,1);
    AActor* Rock=Hit.GetActor();UPrimitiveComponent* Part=Hit.GetComponent();
    if (!Blocked || !Rock || !Part || !(Rock->ActorHasTag(TEXT("Asteroid")) || Rock->ActorHasTag(TEXT("SkillDestructible")) || Rock->GetClass()->GetName().Contains(TEXT("AsteroidField")))) return true;
    bool Destroyed=false;
    if (auto* Instances=Cast<UInstancedStaticMeshComponent>(Part)) {
        if (Hit.Item>=0 && Hit.Item<Instances->GetInstanceCount()) Destroyed=Instances->RemoveInstance(Hit.Item);
    } else {
        TArray<UInstancedStaticMeshComponent*> Fields;Rock->GetComponents(Fields);
        if (Fields.IsEmpty()) Destroyed=Rock->Destroy();
    }
    if (Destroyed) { NotifySkillDestruction(Impact);PlayCargoClip(ImpactAudio,.45f,1.2f);Message=TEXT("ASTEROID SALVAGED | +1 PART");MessageTime=2; }
    return true;
}
bool ADeliveryPrototype::ProcessMiningWeaponInput(bool PrimaryHeld,bool PadAimHeld,float PadTrigger)
{
    const bool Orbit=Ship && Ship->IsInDeliveryOrbit();
    const bool PadFire=PadTrigger>.2f;
    if (Orbit!=bWeaponWasInOrbit) {
        bWeaponWasInOrbit=Orbit;bPadDeliveryFireWasDown=PadFire;
        bPadTriggerNeedsRelease=PadFire;bPrimaryNeedsRelease=PrimaryHeld;
    }
    if (!PadFire) bPadTriggerNeedsRelease=false;
    if (!PrimaryHeld) bPrimaryNeedsRelease=false;
    if (Orbit) {
        if (Ship) Ship->bMiningAimInputCaptured=false;
        const bool Pressed=PadFire && !bPadDeliveryFireWasDown && !bPadTriggerNeedsRelease;
        bPadDeliveryFireWasDown=PadFire;
        if (Pressed) FireForwardCargo(); // Same guarded cargo entry used by gamepad A.
        return false; // No weapon shot can occur in delivery mode.
    }
    bPadDeliveryFireWasDown=PadFire;
    if (Ship) Ship->bMiningAimInputCaptured=PadAimHeld && CanFireMiningCannon();
    return ((PrimaryHeld && !bPrimaryNeedsRelease) || (PadAimHeld && PadFire && !bPadTriggerNeedsRelease)) && FireMiningCannon();
}
void ADeliveryPrototype::UpdateShipUpgrades(float Dt)
{
    const auto* PC=UGameplayStatics::GetPlayerController(this,0);if (!PC) return;
    const bool YardKey=PC->IsInputKeyDown(EKeys::U);
    if (YardKey && !bShipyardKeyWasDown) ToggleShipyard();bShipyardKeyWasDown=YardKey;
    const bool PadAim=PC->IsInputKeyDown(EKeys::Gamepad_LeftTrigger) || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)>.2f;
    const float Trigger=FMath::Max(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis),PC->IsInputKeyDown(EKeys::Gamepad_RightTrigger) ? 1.0f : 0.0f);
    ProcessMiningWeaponInput(PC->IsInputKeyDown(EKeys::LeftMouseButton),PadAim,Trigger);
}

