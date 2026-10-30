#include "Flight/Ship/ShipPawn.h"
#include "Flight/Ship/ShipBoostComponent.h"
#include "Particles/ParticleSystem.h"
#include "Flight/UI/WarpStreakWidget.h"
#include "Particles/ParticleSystemComponent.h"

void AShipPawn::ConfigureWarpTunnel()
{
    if (!WarpTunnel || !PolygonWarpTunnelAsset) return;
    // Migrate the original serialized defaults too: +90 faces the one-sided tunnel away.
    if (WarpTunnelRotation.Equals(FRotator(90,0,0),0.1f) && WarpTunnelOffset.Equals(FVector(3500,0,0),1.0f)) {
        WarpTunnelRotation=FRotator(-90,0,0);
        WarpTunnelOffset=FVector(-40000,0,0);
    }
    // Face the original mesh down camera +X, with the camera inside its moving sections.
    // The imported effect already uses local-space particles and continuous looping.
    WarpTunnel->SetTemplate(PolygonWarpTunnelAsset);
    WarpTunnel->SetVisibility(false,true);
    UE_LOG(LogTemp,Display,TEXT("Polygon Warp Tunnel ready: %s"),*PolygonWarpTunnelAsset->GetPathName());
}
void AShipPawn::StopWarpTunnel()
{
    if (WarpStreaks) WarpStreaks->Amount=0;
    if (!WarpTunnel || (!WarpTunnel->IsActive() && !WarpTunnel->IsVisible())) return;
    WarpTunnel->SetVisibility(false,true);
    WarpTunnel->DeactivateImmediate();
    // Cascade's gameplay Complete() keeps rewound emitter instances unless explicitly emptied.
    WarpTunnel->ResetParticles(true);
}
void AShipPawn::UpdateWarpTunnelVisual()
{
    if (!WarpTunnel) return;
    const bool ShouldRun=bUsePolygonWarpTunnel && bWarpRequested && !BoostComponent->bIsCharging && !bDeliveryOrbit && !bWarpArrivalBraking;
    if (!ShouldRun) { if (WarpTunnel->IsVisible() || WarpTunnel->IsActive()) StopWarpTunnel();return; }
    WarpTunnel->SetRelativeLocationAndRotation(WarpTunnelOffset,WarpTunnelRotation);
    WarpTunnel->SetRelativeScale3D(FVector(FMath::Clamp(WarpTunnelScale,1.0f,40.0f)));
    if (!WarpTunnel->IsActive()) { WarpTunnel->SetVisibility(true,true);WarpTunnel->ActivateSystem(true); }
}
