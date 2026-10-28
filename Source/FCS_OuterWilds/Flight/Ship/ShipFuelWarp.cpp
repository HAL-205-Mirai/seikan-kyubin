#include "Flight/Ship/ShipPawn.h"
#include "Flight/Ship/ShipBoostComponent.h"
#include "Flight/UI/WarpStreakWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraComponent.h"
#include "NiagaraComponent.h"
#include "Engine/World.h"

float AShipPawn::RefuelShip(float Amount)
{
    const float Before=ShipFuel;
    ShipFuel=FMath::Clamp(Amount<0.0f ? MaxShipFuel : ShipFuel+Amount,0.0f,MaxShipFuel);
    return ShipFuel-Before;
}

void AShipPawn::SetWarpDestination(FVector Center,float ArrivalRadius,bool bEnabled)
{
    WarpDestinationCenter=Center;
    WarpDestinationRadius=FMath::Max(ArrivalRadius,0.0f);
    bWarpDestinationEnabled=bEnabled;
}

void AShipPawn::BeginWarpStop(FVector StopPoint,bool bAutomatic,const FString& Status)
{
    StopWarpTunnel();
    bWarpRequested=false;
    WarpBlend=0.0f;
    WarpChargeElapsed=0.0f;
    WarpStopPoint=StopPoint;
    bWarpArrivalBraking=true;
    bAutomaticWarpStop=bAutomatic;
    if (bAutomatic) ++WarpArrivalCount;
    WarpInfo=Status;
    WarpInfoUntil=GetWorld()->GetTimeSeconds()+5.0f;
    BoostComponent->bIsCharging=false;
    BoostComponent->CurrentCharge=0.0f;
    BoostComponent->StopBoost();
    ChargeEffect->Deactivate();
    BoostEffect->Deactivate();
    ChargeFlash->SetIntensity(0.0f);
    Camera->PostProcessSettings.SceneFringeIntensity=0.0f;
    if (WarpStreaks) WarpStreaks->Amount=0.0f;
    if (IsValid(WarpPlayback)) WarpPlayback->FadeOut(0.15f,0.0f);
}

FString AShipPawn::GetWarpStatus() const
{
    if (ShipFuel<=0.0f) return TEXT("FUEL EMPTY | Hold Backspace for emergency tow; refill at station");
    if (bWarpArrivalBraking) return bAutomaticWarpStop ? TEXT("AUTO ARRIVAL | SLOWING TO MANUAL FLIGHT") : TEXT("WARP EXIT | Braking, then release thrust");
    if (bWarpRequested) return BoostComponent->bIsCharging ? TEXT("HOLD SPACE | CHARGING / ALIGNING") : TEXT("WARP ACTIVE | SPACE EXITS | AUTO ARRIVAL");
    if (bEmergencyStopHeld) return TEXT("EMERGENCY STOP | RELEASE Z TO FLY");
    if (bAutoNavigation) return bNavigationAvoiding ? TEXT("AUTO NAV | AVOIDING / SLOWING") : TEXT("AUTO NAV | SPACE WARP | STEER TO TRIM");
    return GetWorld() && GetWorld()->GetTimeSeconds()<WarpInfoUntil ? WarpInfo : FString();
}

void AShipPawn::UpdateFuelAndArrival(float Dt,FShipInput& Input,FJetCommand& Jet,FDriveCommand& Drive)
{
    const FVector Velocity=Mesh->GetPhysicsLinearVelocity();
    const FVector Position=GetActorLocation();
    const float Speed=Velocity.Size();
    const float Deceleration=FMath::Max(ArrivalDecelerationMs,100.0f)*100.0f;
    const float ThrustIntent=FMath::Max3(static_cast<float>(Input.Translate.Size())+FMath::Abs(Input.Vertical),Jet.Throttle,FMath::Abs(Drive.Thrust));

    // Intersect the actual flight path, so passing beside or away from a planet does not stop warp.
    if (bWarpRequested && !BoostComponent->bIsCharging && bWarpDestinationEnabled && !bDeliveryOrbit && Speed>100.0f)
    {
        const FVector Direction=Velocity/Speed;
        const FVector Toward=WarpDestinationCenter-Position;
        const double Along=FVector::DotProduct(Toward,Direction);
        const double Discriminant=FMath::Square(WarpDestinationRadius)-(Toward.SizeSquared()-Along*Along);
        if (Along>0.0 && Discriminant>=0.0)
        {
            const double Entry=FMath::Max(Along-FMath::Sqrt(Discriminant),0.0);
            const double BrakeDistance=Speed*Speed/(2.0*Deceleration)+Speed*0.2+5000.0;
            if (Entry<=BrakeDistance)
                BeginWarpStop(Position+Direction*Entry,true,TEXT("ARRIVED | E to orbit / dock"));
        }
    }

    if (!bDeliveryOrbit && !bWarpArrivalBraking && !bComfortBraking && !bEmergencyStopHeld)
    {
        float Burn=FlightFuelBurn*FMath::Clamp(bAutoNavigation ? FMath::Max(ThrustIntent,0.5f) : ThrustIntent,0.0f,1.0f);
        if (bWarpRequested) Burn=BoostComponent->bIsCharging ? 0.5f : WarpFuelBurn;
        else if (Jet.bAfterburner) Burn+=1.2f;
        ShipFuel=FMath::Max(ShipFuel-Burn*FMath::Clamp(FuelEfficiency,0.1f,1.0f)*FMath::Max(Dt,0.0f),0.0f);
    }
    if (ShipFuel<=0.0f && bWarpRequested)
        BeginWarpStop(Position+Velocity.GetSafeNormal()*(Speed*Speed/(2.0f*Deceleration)),false,TEXT("FUEL EMPTY | Emergency braking"));

    if (bWarpArrivalBraking && bAutomaticWarpStop && Speed<(ArrivalExitSpeedMs+3.0f)*100.0f && FVector::DistSquared(Position,WarpStopPoint)<FMath::Square(1800.0f)) {
        ReturnToNormalFlight(ArrivalExitSpeedMs,true);
        WarpInfo=TEXT("ARRIVED | MANUAL CONTROL | W THRUST, Z STOP");WarpInfoUntil=GetWorld()->GetTimeSeconds()+5;
    }
    else if (bWarpArrivalBraking && !bAutomaticWarpStop && Speed<200.0f && FVector::DistSquared(Position,WarpStopPoint)<250000.0) bWarpArrivalBraking=false;
    if (ShipFuel<=0.0f || bWarpArrivalBraking || bComfortBraking || bEmergencyStopHeld)
    {
        Input.Translate=FVector2D::ZeroVector;
        Input.Vertical=0.0f;
        Jet.Throttle=0.0f;
        Jet.bAfterburner=false;
        Drive.Thrust=0.0f;
        JetPilot.Throttle=0.0f;
        JetPilot.bAfterburner=false;
    }
}
