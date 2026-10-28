#include "Delivery/DeliveryPrototype.h"
#include "Delivery/ForwardCargoShot.h"
#include "Flight/Ship/ShipPawn.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Kismet/GameplayStatics.h"

void ADeliveryPrototype::SelectForwardCargoMode(int32 Mode)
{
    if (bShowOrderBoard) return;
    ForwardCargoMode=Mode==1 ? 1 : 0;
    Message=ForwardCargoMode ? TEXT("CARGO: ACCELERATING | A FIRE FORWARD") : TEXT("CARGO: CONSTANT SPEED | A FIRE FORWARD");MessageTime=3;
}
bool ADeliveryPrototype::CanLaunchCargo() const
{
    if (bSessionMenuOpen || !Ship || !Planet || !bOrbiting || !Ship->IsInDeliveryOrbit() || !bOrderAccepted || bShowOrderBoard || bRunFinished || Cargo<=0 || Parcel || Ship->HullHealth<=0 || Ship->IsWarpRequested() || Ship->GetWarpAmount()>.01f) return false;
    const auto* PC=Cast<AFCSPlayerController>(UGameplayStatics::GetPlayerController(this,0));
    return !PC || !PC->IsPrototypeDebugOpen();
}
FVector ADeliveryPrototype::GetForwardCargoMuzzle() const
{
    if(!Ship) return FVector::ZeroVector;
    const FVector Direction=Ship->GetFlightForward();
    // Camera gauges and inactive warp particles must never enlarge the launcher.
    const UStaticMeshComponent* Hull=Cast<UStaticMeshComponent>(Ship->GetRootComponent());
    TArray<UStaticMeshComponent*> Components;Ship->GetComponents(Components);
    for(const auto* Component:Components) if(Component->GetFName()==TEXT("CosmeticHull") && Component->GetStaticMesh()) {Hull=Component;break;}
    float Nose=100;
    if(Hull) Nose=FMath::Max(100.0,FVector::DotProduct(Hull->Bounds.Origin-Ship->GetActorLocation(),Direction)+FVector::DotProduct(Hull->Bounds.BoxExtent,Direction.GetAbs()));
    Nose+=ForwardCargoSizeM*FMath::Clamp(CargoVisualMultiplier,1.f,8.f)*50+50;
    if(Planet) Nose=FMath::Min(Nose,static_cast<float>(FVector::Dist(Ship->GetActorLocation(),AimPoint())*.25));
    return Ship->GetActorLocation()+Direction*Nose;
}
void ADeliveryPrototype::FireForwardCargo()
{
    if (!CanLaunchCargo()) return;
    const auto* PC=Cast<AFCSPlayerController>(UGameplayStatics::GetPlayerController(this,0));
    if (PC && PC->IsPrototypeDebugOpen()) return;
    UpdateAssistAim();
    const float Now=GetWorld()->GetTimeSeconds();if (Now-LastForwardCargoFire<.2f) return;
    const bool Counts=bOrderAccepted && !bRunFinished;
    if (Counts && Cargo<=0) return;
    UStaticMesh* Visual=CargoType==EDeliveryCargoType::Fuel ? FuelCargoMesh.Get() : CargoType==EDeliveryCargoType::Missile ? MissileCargoMesh.Get() : FoodCargoMesh.Get();
    if (!Visual) Visual=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/SFCrates/StaticMeshes/SM_Crate_03.SM_Crate_03"));
    if (!Visual) return;
    FVector Direction=Ship->GetFlightForward();
    const FVector Muzzle=GetForwardCargoMuzzle();
    FVector Target=Planet ? Center() : FVector::ZeroVector;
    float Radius=Planet ? PlanetRadius : 0;
    LastShotAimScale=1;LastShotSpreadMeters=0;
    if (bUseAssistAiming) { Target=AimPoint();Direction=(Target-Muzzle).GetSafeNormal(); }
    // The displayed circle is the actual dispersion disk at the aimed surface point.
    // The contracted window has no scatter; wide shots may miss the planet entirely.
    if (bUseAssistAiming && IsAssistAimLocked() && AssistAimTarget==Planet) {
        const float Spread=GetCargoSpreadRadius();
        if (Spread>0) {
            FVector Right,Up;Direction.FindBestAxisVectors(Right,Up);
            const float A=FMath::FRand()*2*PI,Offset=Spread*FMath::Sqrt(FMath::FRand());
            Direction=(Target+Right*(FMath::Cos(A)*Offset)+Up*(FMath::Sin(A)*Offset)-Muzzle).GetSafeNormal();
            LastShotSpreadMeters=Offset/100;
        }
    }
    if(bUseAssistAiming && IsAssistAimLocked()) LastShotAimScale=GetAssistAimScale();
    if (bUseAssistAiming && IsAssistAimLocked() && AssistAimTarget!=Planet) {
        Target=AssistAimPoint;
        const float Distance=FVector::Dist(Muzzle,Target)/100;
        float Time=Distance/FMath::Max(ForwardCargoSpeedMs,10.0f);
        if (ForwardCargoMode && ForwardCargoAccelerationMs>0) Time=(-ForwardCargoSpeedMs+FMath::Sqrt(ForwardCargoSpeedMs*ForwardCargoSpeedMs+2*ForwardCargoAccelerationMs*Distance))/ForwardCargoAccelerationMs;
        Target+=AssistAimTarget->GetVelocity()*Time;
        Direction=(Target-Muzzle).GetSafeNormal();
        Radius=GetAssistAimTargetRadius();
        LastShotAimScale=GetAssistAimScale();
        const float Spread=Radius*FMath::Clamp(AssistAimMaxSpreadRadius,0.0f,3.0f)*GetAssistAimSpreadAlpha();
        if (Spread>0) {
            FVector Right,Up;Direction.FindBestAxisVectors(Right,Up);
            const float ScatterAngle=FMath::FRand()*2*PI;
            const float Offset=Spread*FMath::Sqrt(FMath::FRand()); // Uniform disk, not a centre-biased cone.
            const FVector Error=(Right*FMath::Cos(ScatterAngle)+Up*FMath::Sin(ScatterAngle))*Offset;
            Direction=(Target+Error-Muzzle).GetSafeNormal();
            LastShotSpreadMeters=Offset/100;
            // Target stays at the real body centre: never move the collision sphere to the error point.
        }
    }
    FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AForwardCargoShot* Shot=GetWorld()->SpawnActor<AForwardCargoShot>(Muzzle,Direction.Rotation(),Params);
    if (!Shot) return;
    const bool MovingReceiver=true; // Always collide with the real planet surface.
    Shot->Launch(Visual,Direction,ForwardCargoSpeedMs,ForwardCargoMode ? ForwardCargoAccelerationMs : 0,ForwardCargoSizeM,ForwardCargoSpinDeg,Ship,this,ForwardCargoGeneration,Counts,MovingReceiver ? Center() : Target,MovingReceiver ? PlanetRadius : Radius,IsAssistAimLocked() && bUseAssistAiming ? AssistAimTarget.Get() : Planet.Get(),bUseAssistAiming && bUseRhythmicAim && IsAssistAimLocked() && GetAssistAimSpreadAlpha()<.06f,(MovingReceiver ? IsReceiverRushSpeed() : Ship->GetVelocity().Size()/100>=SkillHighSpeedMs),FMath::Clamp(CargoVisualMultiplier,1.0f,8.0f));
    LastForwardCargoFire=Now;
    if (Counts) { --Cargo;++ThrowsAttempted;++ForwardCargoPending;bChallengeStarted=true; }
    PlayCargoClip(ParcelAudio,.6f,1);
    Message=Counts ? TEXT("CARGO AWAY | FORWARD SHOT") : TEXT("PRACTICE CARGO | A FIRE | DPAD UP/DOWN TYPE");MessageTime=2;
}
void ADeliveryPrototype::OnForwardCargoFinished(int32 Generation,bool Hit,FVector Point,bool Precise,bool Fast)
{
    if (Generation!=ForwardCargoGeneration || !bOrderAccepted || bRunFinished) return;
    ForwardCargoPending=FMath::Max(0,ForwardCargoPending-1);
    const bool Receiver=true; // Forward cargo must reach the marked receiver, even after leaving hold.
    float Error=180;
    if (Receiver && Hit) {
        Error=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct((Point-Center()).GetSafeNormal(),(TargetPoint()-Center()).GetSafeNormal()),-1.0,1.0)));
        Hit=Error<=GetReceiverTolerance();
    }
    bFreeProjectile=true;bThrowHit=Hit;bThrowPerfect=Receiver && Hit && Error<=GetCargoPerfectTolerance();bThrowWindow=bThrowPerfect && (IsBonusWindowOpen() || Precise);
    ThrowEnd=Point;ThrowCargoBonus=GetCargoRewardBonus()+(Receiver && Hit && Fast ? 150 : 0);
    if (Hit && (Receiver ? bThrowPerfect : Precise)) AwardFlightSkill(Fast ? EFlightSkillEvent::HighSpeedAim : EFlightSkillEvent::PrecisionAim);
    CompleteThrow();
}


