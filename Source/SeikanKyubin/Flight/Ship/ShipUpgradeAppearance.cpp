#include "Flight/Ship/ShipPawn.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

void AShipPawn::RefreshUpgradeAppearance()
{
    for (UStaticMeshComponent* Part:UpgradeVisualParts) if (IsValid(Part)) Part->DestroyComponent();
    UpgradeVisualParts.Reset();UpgradeExhausts.Reset();
    if (!GetWorld() || !GetWorld()->IsGameWorld()) return;
    auto* Parent=CosmeticHull && CosmeticHull->GetStaticMesh() ? CosmeticHull.Get() : Mesh.Get();
    if (!Parent || !Parent->GetStaticMesh()) return;
    const FBox Bounds=Parent->GetStaticMesh()->GetBoundingBox();
    const FVector Center=Bounds.GetCenter(),Extent=Bounds.GetExtent();
    const FVector Forward=Parent==CosmeticHull ? CosmeticHull->GetRelativeRotation().UnrotateVector(FRotator(0,GetParams().MeshYawOffsetDeg,0).Vector()).GetSafeNormal() : FRotator(0,GetParams().MeshYawOffsetDeg,0).Vector();
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Forward).GetSafeNormal();
    const float L=FMath::Max(100.0,FVector::DotProduct(Extent,Forward.GetAbs()));
    const float W=FMath::Max(60.0,FVector::DotProduct(Extent,Right.GetAbs()));
    const FQuat Facing=Forward.Rotation().Quaternion();
    auto Add=[&](const TCHAR* Path,FName Tag,FVector Position,float Length,FQuat Rotation,float Mirror=1.0f) -> UStaticMeshComponent* {
        UStaticMesh* Asset=LoadObject<UStaticMesh>(nullptr,Path);if(!Asset)return nullptr;
        auto* Part=NewObject<UStaticMeshComponent>(this);Part->SetupAttachment(Parent);
        Part->SetStaticMesh(Asset);Part->SetMobility(EComponentMobility::Movable);Part->SetCollisionProfileName(TEXT("NoCollision"));
        Part->SetGenerateOverlapEvents(false);Part->SetCanEverAffectNavigation(false);Part->SetCastShadow(false);Part->ComponentTags.Add(Tag);
        AddInstanceComponent(Part);Part->RegisterComponent();
        const FBox Box=Asset->GetBoundingBox();const float Scale=Length/FMath::Max(1.0,Box.GetSize().GetMax());
        const FVector Scale3(Scale,Scale*Mirror,Scale);
        Part->SetRelativeTransform(FTransform(Rotation,Position-Rotation.RotateVector(Box.GetCenter()*Scale3),Scale3));
        UpgradeVisualParts.Add(Part);return Part;
    };
    // Each subsystem occupies one compact mounting pair. Levels improve that
    // pair rather than multiplying large modules across the silhouette.
    if(EngineUpgradeLevel>0) for(int Side:{-1,1}) {
        const float EngineLength=L*(.27f+.055f*EngineUpgradeLevel);
        const FVector Position=Center-Forward*(L*.74f)+Right*(Side*W*1.04f)-FVector(0,0,Extent.Z*.02f);
        Add(TEXT("/Game/PolygonSciFiSpace/Meshes/Vehicles/SM_Veh_Part_Engine_01.SM_Veh_Part_Engine_01"),TEXT("UpgradeEngine"),Position,EngineLength,Facing*FRotator(0,-90,0).Quaternion());
        auto* Flame=Add(TEXT("/Engine/BasicShapes/Cone.Cone"),TEXT("UpgradeExhaust"),Position-Forward*(EngineLength*.52f),EngineLength*.35f,FQuat::FindBetweenNormals(FVector::UpVector,-Forward));
        if(Flame) {
            Flame->SetRelativeScale3D(Flame->GetRelativeScale3D()*FVector(.27f,.27f,1.f));
            if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Delivery/Upgrades/M_UpgradeExhaust.M_UpgradeExhaust"))) Flame->SetMaterial(0,Material);
            Flame->SetVisibility(false);UpgradeExhausts.Add(Flame);
        }
    }
    if(FuelTankUpgradeLevel>0) for(int Side:{-1,1})
        Add(TEXT("/Game/PolygonSciFiSpace/Meshes/Vehicles/SM_Ship_Transport_CargoPod_01.SM_Ship_Transport_CargoPod_01"),TEXT("UpgradeFuel"),Center+Forward*(L*.05f)+Right*(Side*W*1.03f)-FVector(0,0,Extent.Z*.05f),L*(.24f+.04f*FuelTankUpgradeLevel),Facing);
    if(CannonUpgradeLevel>0) for(int Side:{-1,1}) {
        if(CannonUpgradeLevel>=2)
            Add(TEXT("/Game/PolygonSciFiSpace/Meshes/Vehicles/SM_Veh_Part_Wing_01.SM_Veh_Part_Wing_01"),TEXT("UpgradeWing"),Center-Forward*(L*.16f)+Right*(Side*W*1.08f)-FVector(0,0,Extent.Z*.08f),W*(.72f+.12f*(CannonUpgradeLevel-2)),Facing*FRotator(0,90,0).Quaternion());
        Add(TEXT("/Game/PolygonSciFiSpace/Meshes/Vehicles/SM_Ship_Galactic_Carrier_Gun_01.SM_Ship_Galactic_Carrier_Gun_01"),TEXT("UpgradeCannon"),Center+Forward*(L*.35f)+Right*(Side*W*.85f)+FVector(0,0,Extent.Z*.82f),L*(.17f+.035f*CannonUpgradeLevel),Facing*FRotationMatrix::MakeFromXZ(FVector(0,.9784f,.2064f),FVector::UpVector).ToQuat().Inverse());
    }
}
void AShipPawn::UpdateUpgradeExhausts(bool Active)
{
    for(UStaticMeshComponent* Flame:UpgradeExhausts) if(IsValid(Flame)) Flame->SetVisibility(Active);
}

FVector AShipPawn::GetCannonMuzzlePoint(float Side) const
{
    // Use the gun component's local muzzle, so ship pitch, roll and cosmetic scale
    // all follow the actual mounted model instead of a world-space hull AABB.
    const FVector Right=FVector::CrossProduct(FVector::UpVector,GetFlightForward()).GetSafeNormal();
    const UStaticMeshComponent* Selected=nullptr;
    float Best=-FLT_MAX;
    for(const UStaticMeshComponent* Part:UpgradeVisualParts) {
        if(!IsValid(Part) || !Part->ComponentHasTag(TEXT("UpgradeCannon")) || !Part->GetStaticMesh()) continue;
        if(FVector::DotProduct(Part->Bounds.Origin-GetActorLocation(),Right)*Side<0) continue;
        const float Ahead=FVector::DotProduct(Part->Bounds.Origin,GetFlightForward());
        if(Ahead>Best){Best=Ahead;Selected=Part;}
    }
    if(Selected) {
        for(FName Socket:{FName(TEXT("Muzzle")),FName(TEXT("muzzle")),FName(TEXT("FirePoint"))})
            if(Selected->DoesSocketExist(Socket)) return Selected->GetSocketLocation(Socket);
        // Calibrated to the two barrel openings of SM_Ship_Galactic_Carrier_Gun_01
        // in its native (Y-forward) coordinates; imported materials remain untouched.
        const FVector LocalMuzzle(Side<0 ? -39.664185f : 40.139648f,515.823242f,248.139771f);
        return Selected->GetComponentTransform().TransformPosition(LocalMuzzle);
    }
    return GetActorLocation();
}
