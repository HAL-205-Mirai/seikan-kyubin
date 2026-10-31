#include "Delivery/ForwardCargoShot.h"
#include "Delivery/DeliveryPrototype.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

AForwardCargoShot::AForwardCargoShot()
{
    PrimaryActorTick.bCanEverTick=true;
    Crate=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SciFiCrate"));SetRootComponent(Crate);
    Crate->SetCollisionEnabled(ECollisionEnabled::NoCollision);Crate->SetCastShadow(false);
}
void AForwardCargoShot::Launch(UStaticMesh* Visual,FVector Direction,float Speed,float Acceleration,float Size,float Spin,AActor* Ship,ADeliveryPrototype* Director,int32 Token,bool CountsForOrder,FVector PlanetCenter,float PlanetRadius,AActor* TargetActor,bool Precise,bool Fast,float VisualMultiplier)
{
    Crate->SetStaticMesh(Visual); // Its original materials remain untouched.
    const FVector Extent=Visual ? Visual->GetBoundingBox().GetSize() : FVector(100);
    Crate->SetWorldScale3D(FVector(FMath::Clamp(Size,.2f,10.0f)*FMath::Clamp(VisualMultiplier,1.0f,8.0f)*100/FMath::Max3(Extent.X,Extent.Y,Extent.Z)));
    StartPosition=GetActorLocation();InitialDirection=Direction.GetSafeNormal();
    InitialSpeedMs=FMath::Clamp(Speed,10.0f,1000.0f);AccelerationMs=FMath::Clamp(Acceleration,0.0f,500.0f);
    const float Rate=FMath::Clamp(Spin,0.0f,720.0f);
    SpinRate=FRotator(FMath::FRandRange(-Rate,Rate),FMath::FRandRange(-Rate,Rate),FMath::FRandRange(-Rate,Rate));
    bPreciseShot=Precise;bFastShot=Fast;bDestructiveCargo=Director && Director->CargoType==EDeliveryCargoType::Missile;
    SourceShip=Ship;Recipient=Director;Generation=Token;bCounts=CountsForOrder;TargetCenter=PlanetCenter;TargetRadius=PlanetRadius;CollisionTarget=TargetActor;
    ProbeRadius=FMath::Clamp(Size*25.0f,5.0f,100.0f);
}
void AForwardCargoShot::Finish(bool Hit,FVector Point)
{
    if (bFinished) return;bFinished=true;
    if (bCounts && Recipient.IsValid()) Recipient->OnForwardCargoFinished(Generation,Hit,Point,bPreciseShot,bFastShot);
    Destroy();
}
void AForwardCargoShot::Tick(float Dt)
{
    Super::Tick(Dt);
    const FVector Previous=GetActorLocation();Age+=FMath::Max(Dt,0.0f);
    FVector Next=StartPosition+InitialDirection*((InitialSpeedMs*Age+.5f*AccelerationMs*Age*Age)*100);
    const FVector Segment=Next-Previous;
    double PlanetHit=2;
    if (TargetRadius>0) {
        const FVector Delta=Previous-TargetCenter;
        const double A=Segment.SizeSquared(),B=2*FVector::DotProduct(Delta,Segment),C=Delta.SizeSquared()-FMath::Square(TargetRadius);
        const double Disc=B*B-4*A*C;
        if (A>SMALL_NUMBER && Disc>=0) { const double T=(-B-FMath::Sqrt(Disc))/(2*A);if (T>=0 && T<=1) PlanetHit=T; }
    }
    FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(ForwardCargo),false,this);
    if (SourceShip.IsValid()) Query.AddIgnoredActor(SourceShip.Get());
    if (Recipient.IsValid()) Query.AddIgnoredActor(Recipient.Get());
    if (CollisionTarget.IsValid()) {
        Query.AddIgnoredActor(CollisionTarget.Get());
        TArray<AActor*> Visuals;CollisionTarget->GetAttachedActors(Visuals,true,true);Query.AddIgnoredActors(Visuals);
    }
    const bool WorldHit=GetWorld()->SweepSingleByChannel(Hit,Previous,Next,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(ProbeRadius),Query);
    if (PlanetHit<=1 && (!WorldHit || PlanetHit<=Hit.Time)) { UE_LOG(LogTemp,Verbose,TEXT("Cargo surface hit: %s age %.3f"),*GetName(),Age);TryDestroyObstacle(CollisionTarget.Get(),CollisionTarget.IsValid() ? Cast<UPrimitiveComponent>(CollisionTarget->GetRootComponent()) : nullptr,INDEX_NONE,Previous+Segment*PlanetHit);Finish(true,Previous+Segment*PlanetHit);return; }
    if (WorldHit) TryDestroyObstacle(Hit.GetActor(),Hit.GetComponent(),Hit.Item,Hit.ImpactPoint);
    if (WorldHit) { UE_LOG(LogTemp,Verbose,TEXT("Cargo blocked: %s by %s at %s"),*GetName(),*GetNameSafe(Hit.GetActor()),*Hit.ImpactPoint.ToString());Finish(false,Hit.ImpactPoint);return; }
    SetActorLocation(Next);AddActorLocalRotation(SpinRate*Dt);
    if (Age>=8) Finish(false,Next);
}

bool AForwardCargoShot::TryDestroyObstacle(AActor* Rock,UPrimitiveComponent* Part,int32 Instance,FVector Point)
{
    if (!bDestructiveCargo || !Recipient.IsValid() || !Rock || Generation!=Recipient->ForwardCargoGeneration) return false;
    if (!(Rock->ActorHasTag(TEXT("Asteroid")) || Rock->ActorHasTag(TEXT("SkillDestructible")) || Rock->GetClass()->GetName().Contains(TEXT("AsteroidField")))) return false;
    bool Destroyed=false;
    if (auto* Instances=Cast<UInstancedStaticMeshComponent>(Part)) {
        if (Instance>=0 && Instance<Instances->GetInstanceCount()) Destroyed=Instances->RemoveInstance(Instance);
    } else {
        // A field has many rocks: only a valid per-instance physics hit may remove one.
        TArray<UInstancedStaticMeshComponent*> Fields;Rock->GetComponents(Fields);
        if (Fields.IsEmpty()) Destroyed=Rock->Destroy();
    }
    if (Destroyed) Recipient->NotifySkillDestruction(Point);
    return Destroyed;
}
