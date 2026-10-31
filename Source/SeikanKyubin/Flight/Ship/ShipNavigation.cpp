#include "Flight/Ship/ShipPawn.h"
#include "Flight/Control/FlightMath.h"
#include "Flight/Ship/ShipBoostComponent.h"
#include "Flight/UI/WarpStreakWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraComponent.h"
#include "NiagaraComponent.h"
#include "Engine/World.h"

void AShipPawn::SetWarpButtonHeld(bool Held)
{
    if (!Held) {
        bWarpButtonHeld=false;
        if (bButtonCharge && BoostComponent->bIsCharging) ReturnToNormalFlight();
        bButtonCharge=false;
        return;
    }
    if (bWarpButtonHeld || bDeliveryOrbit || bFlightControlsBlocked || bDeliveryAimInputCaptured || bEmergencyStopHeld) return;
    bWarpButtonHeld=true;
    if (bWarpRequested || WarpBlend>0 || bWarpArrivalBraking) {
        ReturnToNormalFlight(); // This press only exits; holding it cannot re-enter.
        return;
    }
    StartCharging();bButtonCharge=bWarpRequested;
}

void AShipPawn::SetEmergencyStopHeld(bool Held)
{
    if (!Held) { bEmergencyStopHeld=false;return; }
    if (bDeliveryOrbit || (bWarpRequested && !BoostComponent->bIsCharging)) return;
    if (bWarpRequested || bWarpArrivalBraking) ReturnToNormalFlight();
    bEmergencyStopHeld=true;bAutoNavigation=false;
    Mesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
    Mesh->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    PrevVelocity=FVector::ZeroVector;
    JetPilot.Enter(FVector::ZeroVector,FlightMath::ControlToWorld(GetActorQuat(),GetParams()),GetJetParams());
    { FScopeLock Lock(&CommandLock);Command.bEmergencyStop=true;Command.bAutoNavigation=false; }
}

void AShipPawn::ReturnToNormalFlight(float SpeedMs,bool StopNavigation)
{
    StopWarpTunnel();
    const bool WasCruising=(bWarpRequested && !BoostComponent->bIsCharging) || WarpBlend>0 || bWarpArrivalBraking;
    const FVector Velocity=Mesh->GetPhysicsLinearVelocity();
    const FVector Forward=FlightMath::ControlToWorld(GetActorQuat(),GetParams()).GetForwardVector();
    const float Limit=FMath::Max(GetJetParams().LevelTopSpeed,10.0f)*100;
    const FVector Normal=SpeedMs>=0 ? Velocity.GetSafeNormal(SMALL_NUMBER,Forward)*SpeedMs*100 : WasCruising ? Velocity.GetClampedToMaxSize(Limit) : Velocity;
    bWarpRequested=false;WarpBlend=0;WarpChargeElapsed=0;WarpAcceleration=0;WarpTimeRemaining=0;
    bWarpArrivalBraking=false;bAutomaticWarpStop=false;bButtonCharge=false;
    if (StopNavigation) bAutoNavigation=false;
    BoostComponent->bIsCharging=false;BoostComponent->CurrentCharge=0;BoostComponent->StopBoost();
    ChargeEffect->Deactivate();BoostEffect->Deactivate();ChargeFlash->SetIntensity(0);
    ChargeFOVOffset=0;Camera->PostProcessSettings.SceneFringeIntensity=0;
    if (WarpStreaks) WarpStreaks->Amount=0;
    if (IsValid(WarpPlayback)) { WarpPlayback->Stop();WarpPlayback=nullptr; }
    Mesh->SetPhysicsLinearVelocity(Normal);PrevVelocity=Normal;
    JetPilot.Enter(Normal,FlightMath::ControlToWorld(GetActorQuat(),GetParams()),GetJetParams());
    {
        FScopeLock Lock(&CommandLock);
        Command.WarpBlend=0;Command.WarpAcceleration=0;Command.bWarpArrivalBrake=false;
        Command.bAutoNavigation=bAutoNavigation;Command.Jet.bAfterburner=false;
    }
    WarpInfo=TEXT("NORMAL FLIGHT | W THRUST | Z STOP");WarpInfoUntil=GetWorld()->GetTimeSeconds()+3;
}

void AShipPawn::SetNavigationDestination(FVector Center,float Radius,bool Enabled)
{
    NavigationCenter=Center;NavigationRadius=FMath::Max(Radius,0.0f);bNavigationDestinationEnabled=Enabled;
    if (!Enabled) bAutoNavigation=false;
}

void AShipPawn::ToggleNavigation()
{
    if (bAutoNavigation) { bAutoNavigation=false;WarpInfo=TEXT("MANUAL STEERING");WarpInfoUntil=GetWorld()->GetTimeSeconds()+3;return; }
    if (bDeliveryOrbit || bEmergencyStopHeld || bFlightControlsBlocked || bDeliveryAimInputCaptured) return;
    if (!bNavigationDestinationEnabled) { WarpInfo=TEXT("NO NAVIGATION TARGET");WarpInfoUntil=GetWorld()->GetTimeSeconds()+3;return; }
    if (ShipFuel<=0) return;
    bAutoNavigation=true;bNavigationAvoiding=false;
    NavigationDirection=(NavigationCenter-GetActorLocation()).GetSafeNormal();
    NavigationAlignDot=FVector::DotProduct(NavigationDirection,FlightMath::ControlToWorld(GetActorQuat(),GetParams()).GetForwardVector());
}

void AShipPawn::UpdateNavigation(float Dt,const FShipInput& Input,const FJetCommand& Jet,const FDriveCommand& Drive)
{
    if (!bAutoNavigation) return;
    if (!bNavigationDestinationEnabled || bDeliveryOrbit || bFlightControlsBlocked || ShipFuel<=0) { bAutoNavigation=false;return; }
    const FVector Position=GetActorLocation();
    const FVector ToGoal=NavigationCenter-Position;
    const float Speed=Mesh->GetPhysicsLinearVelocity().Size();
    const float Decel=FMath::Max(ArrivalDecelerationMs,100.0f)*100;
    if (!bWarpRequested && !bWarpArrivalBraking && ToGoal.Size()<=NavigationRadius+FMath::Max(Speed*Speed/(2*Decel),1200.0f)) {
        ReturnToNormalFlight(ArrivalExitSpeedMs,true);
        WarpInfo=TEXT("ARRIVED | MANUAL CONTROL | W THRUST, Z STOP");WarpInfoUntil=GetWorld()->GetTimeSeconds()+5;return;
    }
    const FVector Direct=ToGoal.GetSafeNormal();
    FVector Right=FVector::CrossProduct(FVector::UpVector,Direct).GetSafeNormal();
    if (Right.IsNearlyZero()) Right=GetActorRightVector();
    const FVector Up=FVector::CrossProduct(Direct,Right).GetSafeNormal();
    const float Yaw=ControlMode==EShipControlMode::Drive ? Drive.Turn+Drive.Aim.X : ControlMode==EShipControlMode::Jet ? Jet.Yaw : Input.Look.X;
    const float Pitch=ControlMode==EShipControlMode::Drive ? Drive.Aim.Y : ControlMode==EShipControlMode::Jet ? Jet.Pitch : Input.Look.Y;
    FVector Desired=(Direct+Right*FMath::Clamp(Yaw,-1.0f,1.0f)*.18f+Up*FMath::Clamp(Pitch,-1.0f,1.0f)*.12f).GetSafeNormal();
    const float Probe=FMath::Clamp(static_cast<float>(Mesh->Bounds.SphereRadius)+150,350.0f,1600.0f);
    const float LookAhead=FMath::Min(static_cast<float>(ToGoal.Size()-NavigationRadius),FMath::Max(30000.0f,Speed*3.0f));
    const float Length=FMath::Max(LookAhead,1000.0f);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ShipNavigation),false,this);
    auto Clearance=[&](const FVector& Direction) {
        FHitResult Hit;float Available=Length;
        if (GetWorld()->SweepSingleByChannel(Hit,Position,Position+Direction*Length,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(Probe),Query)) Available=FMath::Max(0.0f,Hit.Distance);
        for (int32 I=0;I<FMath::Min(NavigationObstacleCenters.Num(),NavigationObstacleRadii.Num());++I) {
            const FVector Delta=NavigationObstacleCenters[I]-Position;
            const double Radius=NavigationObstacleRadii[I]+Probe;
            const double Along=FVector::DotProduct(Delta,Direction);
            const double Disc=Radius*Radius-(Delta.SizeSquared()-Along*Along);
            if (Along>0 && Disc>=0) Available=FMath::Min(Available,static_cast<float>(FMath::Max(0.0,Along-FMath::Sqrt(Disc))));
        }
        return Available;
    };
    float Space=Clearance(Desired);bNavigationAvoiding=Space<Length*.97f;
    if (bNavigationAvoiding) {
        float Best=Space/Length;
        for (const FVector& Offset : {Right,-Right,Up,-Up,(Right+Up).GetSafeNormal(),(-Right+Up).GetSafeNormal()}) {
            const FVector Candidate=(Direct+Offset*.85f).GetSafeNormal();
            const float Room=Clearance(Candidate);
            const float Score=Room/Length-.04f*(1-FVector::DotProduct(Candidate,Direct));
            if (Score>Best+.025f) { Best=Score;Desired=Candidate;Space=Room; }
        }
    }
    NavigationSpeedLimit=Space>=Length*.97f ? WarpSpeedMs*100 : FMath::Sqrt(FMath::Max(0.0f,Space-Probe)*Decel*.7f);
    NavigationDirection=FMath::VInterpTo(NavigationDirection,Desired,Dt,4.0f).GetSafeNormal();
    const float ForwardIntent=ControlMode==EShipControlMode::Drive ? Drive.Thrust : ControlMode==EShipControlMode::Jet ? Jet.Throttle : Input.Translate.Y;
    NavigationNormalSpeed=FMath::Lerp(NavigationCruiseSpeedMs,GetJetParams().LevelTopSpeed,FMath::Clamp(ForwardIntent,0.0f,1.0f))*100;
    NavigationAlignDot=FVector::DotProduct(FlightMath::ControlToWorld(GetActorQuat(),GetParams()).GetForwardVector(),NavigationDirection);
}
