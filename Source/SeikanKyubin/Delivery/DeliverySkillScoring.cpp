#include "Delivery/DeliveryPrototype.h"
#include "Flight/Ship/ShipPawn.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Components/PrimitiveComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"

float ADeliveryPrototype::GetSkillMultiplier() const
{
    return 1.0f+4.0f*FMath::Clamp(SkillCombo-1,0,9)/9.0f;
}
void ADeliveryPrototype::AwardFlightSkill(EFlightSkillEvent Event)
{
    if (!bUseSkillScoring || bShowOrderBoard || (bRunFinished && !bResultDismissed)) return;
    int32 Points=0;const TCHAR* Name=TEXT("");
    switch(Event) {
        case EFlightSkillEvent::HighSpeed:Points=100;Name=TEXT("HIGH SPEED");break;
        case EFlightSkillEvent::Drift:Points=150;Name=TEXT("DRIFT");break;
        case EFlightSkillEvent::HighSpeedDrift:Points=250;Name=TEXT("HIGH-SPEED DRIFT");break;
        case EFlightSkillEvent::PrecisionAim:Points=150;Name=TEXT("PRECISE DELIVERY");break;
        case EFlightSkillEvent::HighSpeedAim:Points=250;Name=TEXT("HIGH-SPEED AIM");break;
        case EFlightSkillEvent::Destruction:Points=200;Name=TEXT("ASTEROID DESTROYED");break;
        case EFlightSkillEvent::NearMiss:Points=200;Name=TEXT("NEAR MISS");break;
        default:return;
    }
    SkillCombo=FMath::Min(SkillCombo+1,10);SkillChainBasePoints+=Points;
    SkillChainTimeLeft=FMath::Clamp(SkillChainTimeout,1.0f,30.0f);SkillFeedbackSeconds=2.5f;
    SkillEventText=FString::Printf(TEXT("%s +%d"),Name,Points);LastSkillBank=0;
}
void ADeliveryPrototype::BankFlightSkillChain()
{
    if (SkillChainBasePoints<=0) return;
    LastSkillBank=FMath::RoundToInt(SkillChainBasePoints*GetSkillMultiplier());
    SkillScore+=LastSkillBank;Score+=LastSkillBank;
    SkillCombo=0;SkillChainBasePoints=0;SkillChainTimeLeft=0;
    SkillEventText=TEXT("CHAIN BANKED");SkillFeedbackSeconds=3;
}
void ADeliveryPrototype::BreakFlightSkillChain()
{
    if (SkillChainBasePoints>0) {SkillEventText=TEXT("CHAIN LOST - COLLISION");SkillFeedbackSeconds=2.5f;LastSkillBank=0;}
    SkillCombo=0;SkillChainBasePoints=0;SkillChainTimeLeft=0;SkillNearActor.Reset();
}
void ADeliveryPrototype::ResetFlightSkills()
{
    SkillCombo=0;SkillChainBasePoints=0;SkillScore=0;LastSkillBank=0;SkillChainTimeLeft=0;SkillFeedbackSeconds=0;SkillEventText.Empty();
    SkillSpeedHold=0;SkillDriftHold=0;SkillDriftRelease=0;SkillNearScanClock=0;
    bSkillSpeedAwarded=false;bSkillDriftAwarded=false;bSkillHavePosition=false;
    SkillNearActor.Reset();SkillLastNearActor.Reset();SkillLastNearTime=-1000;
    SkillObservedCollisionCount=Ship ? Ship->AsteroidCollisionCount : 0;
}
void ADeliveryPrototype::NotifySkillDestruction(FVector Position)
{
    AwardFlightSkill(EFlightSkillEvent::Destruction);
    AwardUpgradeParts(1);
    // Only called after RemoveInstance/Destroy actually succeeded; imported source effect unchanged.
    if (UParticleSystem* Asset=LoadObject<UParticleSystem>(nullptr,TEXT("/Game/PolygonSciFiSpace/FX/FX_Explosion.FX_Explosion"))) {
        if (UParticleSystemComponent* FX=UGameplayStatics::SpawnEmitterAtLocation(GetWorld(),Asset,Position,FRotator::ZeroRotator,FVector(4),true)) {
            TWeakObjectPtr<UParticleSystemComponent> WeakFX(FX);FTimerHandle Cleanup;
            GetWorldTimerManager().SetTimer(Cleanup,[WeakFX](){if(WeakFX.IsValid())WeakFX->DestroyComponent();},8.0f,false);
        }
    }
}
void ADeliveryPrototype::UpdateFlightSkills(float Dt)
{
    SkillFeedbackSeconds=FMath::Max(0.0f,SkillFeedbackSeconds-Dt);
    if (SkillChainBasePoints>0) {
        SkillChainTimeLeft=FMath::Max(0.0f,SkillChainTimeLeft-Dt);
        if (SkillChainTimeLeft<=0) BankFlightSkillChain();
    }
    if (!Ship) return;
    if (SkillObservedCollisionCount!=Ship->AsteroidCollisionCount) {
        BreakFlightSkillChain();SkillObservedCollisionCount=Ship->AsteroidCollisionCount;
    }
    const auto* PC=Cast<AFCSPlayerController>(UGameplayStatics::GetPlayerController(this,0));
    const bool Suppressed=!bUseSkillScoring || bShowOrderBoard || (bRunFinished && !bResultDismissed) || bOrbiting || Ship->IsWarpRequested() || Ship->GetWarpAmount()>.01f || Ship->IsAutoNavigating() || Ship->bFlightControlsBlocked || (PC && PC->IsPrototypeDebugOpen());
    if (Suppressed || GetWorld()->GetTimeSeconds()-Ship->LastHullDamageTime<1.0f) {
        SkillSpeedHold=0;SkillDriftHold=0;SkillDriftRelease=0;bSkillSpeedAwarded=false;bSkillDriftAwarded=false;
        SkillNearActor.Reset();bSkillHavePosition=false;return;
    }
    const FVector Velocity=Ship->GetVelocity(),Position=Ship->GetActorLocation();
    const float Speed=Velocity.Size()/100,Threshold=FMath::Clamp(SkillHighSpeedMs,20.0f,500.0f),HoldDt=FMath::Min(Dt,.1f);
    if (Speed>=Threshold) {
        SkillSpeedHold+=HoldDt;
        if (SkillSpeedHold>=2 && !bSkillSpeedAwarded) {AwardFlightSkill(EFlightSkillEvent::HighSpeed);bSkillSpeedAwarded=true;}
    } else {SkillSpeedHold=0;if (Speed<Threshold*.75f) bSkillSpeedAwarded=false;}
    const float Slip=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Velocity.GetSafeNormal(),Ship->GetFlightForward()),-1.0,1.0)));
    if (Speed>=30 && Slip>=FMath::Clamp(SkillDriftAngleDeg,10.0f,70.0f) && Slip<120.0f) {
        SkillDriftRelease=0;SkillDriftHold+=HoldDt;
        if (SkillDriftHold>=.65f && !bSkillDriftAwarded) {AwardFlightSkill(Speed>=Threshold ? EFlightSkillEvent::HighSpeedDrift : EFlightSkillEvent::Drift);bSkillDriftAwarded=true;}
    } else {SkillDriftHold=0;SkillDriftRelease+=HoldDt;if(SkillDriftRelease>=.5f)bSkillDriftAwarded=false;}
    const float Now=GetWorld()->GetTimeSeconds();
    if (SkillNearActor.IsValid()) {
        if (Now-SkillNearStarted>2.5f) SkillNearActor.Reset();
        else if (FVector::DotProduct(Position-SkillNearCenter,Velocity)>0 && FVector::Dist(Position,SkillNearCenter)>SkillNearRadius+SkillNearMissGapM*25) {
            AwardFlightSkill(EFlightSkillEvent::NearMiss);SkillLastNearActor=SkillNearActor;SkillLastNearInstance=SkillNearInstance;SkillLastNearTime=Now;SkillNearActor.Reset();
        }
    }
    if (!bSkillHavePosition || FVector::DistSquared(Position,SkillNearSweepStart)>FMath::Square(50000.0f)) {
        SkillNearSweepStart=Position;bSkillHavePosition=true;SkillNearActor.Reset();SkillNearScanClock=0;return;
    }
    SkillNearScanClock+=Dt;if(SkillNearScanClock<.1f)return;SkillNearScanClock=0;
    const FVector SweepStart=SkillNearSweepStart;SkillNearSweepStart=Position;
    if (Speed<30 || SkillNearActor.IsValid()) return;
    const auto* Body=Cast<UPrimitiveComponent>(Ship->GetRootComponent());
    const float ShipRadius=Body ? Body->Bounds.SphereRadius : 150;
    FCollisionObjectQueryParams Objects;Objects.AddObjectTypesToQuery(ECC_WorldStatic);Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SkillNearMiss),false,Ship);Query.AddIgnoredActor(this);
    TArray<FHitResult> Hits;
    GetWorld()->SweepMultiByObjectType(Hits,SweepStart,Position,FQuat::Identity,Objects,FCollisionShape::MakeSphere(ShipRadius+FMath::Clamp(SkillNearMissGapM,2.0f,30.0f)*100),Query);
    for (const FHitResult& Hit:Hits) {
        AActor* Rock=Hit.GetActor();auto* Part=Hit.GetComponent();
        if (!Rock || !Part || !(Rock->ActorHasTag(TEXT("Asteroid")) || Rock->ActorHasTag(TEXT("SkillObstacle")) || Rock->GetClass()->GetName().Contains(TEXT("AsteroidField"))))continue;
        if (SkillLastNearActor==Rock && SkillLastNearInstance==Hit.Item && Now-SkillLastNearTime<8)continue;
        const float Gap=FMath::PointDistToSegment(Hit.ImpactPoint,SweepStart,Position)-ShipRadius;
        if(Gap<5 || Gap>SkillNearMissGapM*100)continue;
        FVector RockCenter=Part->Bounds.Origin;float RockRadius=Part->Bounds.SphereRadius;
        if(auto* Instances=Cast<UInstancedStaticMeshComponent>(Part)) {
            FTransform Instance;
            if(Hit.Item<0 || !Instances->GetInstanceTransform(Hit.Item,Instance,true) || !Instances->GetStaticMesh())continue;
            const FBoxSphereBounds Bounds=Instances->GetStaticMesh()->GetBounds();RockCenter=Instance.TransformPosition(Bounds.Origin);RockRadius=Bounds.SphereRadius*Instance.GetScale3D().GetAbsMax();
        }
        SkillNearActor=Rock;SkillNearInstance=Hit.Item;SkillNearCenter=RockCenter;SkillNearRadius=RockRadius+ShipRadius;SkillNearStarted=Now;break;
    }
}
