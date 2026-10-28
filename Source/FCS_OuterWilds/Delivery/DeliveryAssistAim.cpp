#include "Delivery/DeliveryPrototype.h"
#include "Flight/Ship/ShipPawn.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

void ADeliveryPrototype::UpdateAssistAim()
{
    const auto* PC=Cast<AFCSPlayerController>(UGameplayStatics::GetPlayerController(this,0));
    if (!bUseAssistAiming || !bFreeThrowPrototype || !Ship || !PC || !PC->PlayerCameraManager || bShowOrderBoard || !CanLaunchCargo() || (bRunFinished && !bResultDismissed) || Ship->IsWarpRequested() || PC->IsPrototypeDebugOpen()) { AssistAimTarget=nullptr;return; }
    const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
    const FVector View=PC->PlayerCameraManager->GetCameraRotation().Vector();
    const float Range=FMath::Clamp(AssistAimRangeM,100.0f,5000.0f)*100;
    const float Cone=FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(AssistAimConeDeg,5.0f,40.0f)));
    auto Eligible=[&](AActor* Target) {
        if (!IsValid(Target) || Target==Ship || Target->IsHidden()) return false;
        if (Target!=Planet && bOrderAccepted && !bRunFinished) return false;
        const FVector Delta=Target->GetActorLocation()-Eye;
        if (Delta.Size()>Range || FVector::DotProduct(Delta.GetSafeNormal(),View)<Cone) return false;
        FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(CargoAssistAim),false,Ship);
        Query.AddIgnoredActor(Target);Query.AddIgnoredActor(this);
        TArray<AActor*> Visuals;Target->GetAttachedActors(Visuals,true,true);Query.AddIgnoredActors(Visuals);
        if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,Target->GetActorLocation(),ECC_Visibility,Query)) {
            UE_LOG(LogTemp,Verbose,TEXT("Cargo aim occluded: %s -> %s by %s"),*Eye.ToString(),*Target->GetName(),*GetNameSafe(Hit.GetActor()));return false;
        }
        return true;
    };
    // Keep the first acquired target. A closer/new candidate never steals a valid lock.
    if (Eligible(AssistAimTarget)) { AssistAimPoint=AssistAimTarget==Planet && bOrbiting ? TargetPoint() : AssistAimTarget->GetActorLocation();return; }
    AssistAimTarget=nullptr;
    AssistAimCycleStartTime=GetWorld()->GetTimeSeconds();
    if (Eligible(Planet)) AssistAimTarget=Planet;
    if (!AssistAimTarget) for (AActor* Target:AdditionalAimTargets) if (Eligible(Target)) { AssistAimTarget=Target;break; }
    if (!AssistAimTarget) {
        if (GetWorld()->GetTimeSeconds()>=NextAimTargetScan) {
            NextAimTargetScan=GetWorld()->GetTimeSeconds()+.5f;TaggedAimTargets.Reset();
            TArray<AActor*> Actors;UGameplayStatics::GetAllActorsWithTag(this,TEXT("CargoAimTarget"),Actors);
            for (AActor* Target:Actors) TaggedAimTargets.Add(Target);
        }
        for (auto Target:TaggedAimTargets) if (Eligible(Target.Get())) { AssistAimTarget=Target.Get();break; }
    }
    if (AssistAimTarget) AssistAimPoint=AssistAimTarget==Planet && bOrbiting ? TargetPoint() : AssistAimTarget->GetActorLocation();
}

float ADeliveryPrototype::GetAssistAimSpreadAlpha() const
{
    if (!bUseRhythmicAim || !IsAssistAimLocked() || !GetWorld()) return 0;
    const float Phase=FMath::Fmod(FMath::Max(0.0f,GetWorld()->GetTimeSeconds()-AssistAimCycleStartTime),FMath::Clamp(AssistAimPulseSeconds,0.5f,8.0f))/FMath::Clamp(AssistAimPulseSeconds,0.5f,8.0f);
    // Begin wide, contract to a precise shot, then expand; keeping a lock never restarts it.
    return 0.5f+0.5f*FMath::Cos(2*PI*Phase);
}
float ADeliveryPrototype::GetAssistAimScale() const
{
    return FMath::Lerp(1.0f,FMath::Clamp(AssistAimPulseMaxScale,1.0f,2.0f),GetAssistAimSpreadAlpha());
}
float ADeliveryPrototype::GetAssistAimTargetRadius() const
{
    if (!IsAssistAimLocked()) return 0;
    return AssistAimTarget==Planet ? PlanetRadius*FMath::Sin(FMath::DegreesToRadians(GetReceiverTolerance())) : FMath::Max(50.0,AssistAimTarget->GetComponentsBoundingBox().GetExtent().Size());
}
