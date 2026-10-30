#include "Flight/Ship/ShipPawn.h"
#include "Flight/Control/FlightMath.h"
#include "GameFramework/SpringArmComponent.h"

FVector AShipPawn::GetFlightForward() const { return FlightMath::ControlToWorld(GetActorQuat(),GetParams()).GetForwardVector(); }
void AShipPawn::UpdateGamepadCamera(float Dt,const FDriveRawInput& Raw)
{
    if (!bArcadeGamepadActive || bDeliveryOrbit) { GamepadViewOffset=FVector2D::ZeroVector;return; }
    const FVector2D Stick=FlightMath::ShapeStick(Raw.Look,GetParams().StickDeadzone,GetParams().StickExponent);
    GamepadViewOffset.X=FMath::UnwindDegrees(GamepadViewOffset.X+Stick.X*FMath::Clamp(GamepadViewSpeedDeg,10.0f,360.0f)*Dt);
    GamepadViewOffset.Y=FMath::Clamp(GamepadViewOffset.Y+Stick.Y*FMath::Clamp(GamepadViewSpeedDeg,10.0f,360.0f)*Dt,-70.0,70.0);
    SpringArm->SetRelativeRotation(FRotator(GamepadViewOffset.Y,GetParams().MeshYawOffsetDeg+GamepadViewOffset.X,0));
}
