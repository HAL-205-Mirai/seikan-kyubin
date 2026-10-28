#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ForwardCargoShot.generated.h"
class ADeliveryPrototype;
class UStaticMeshComponent;
class UStaticMesh;
class UPrimitiveComponent;

/** Real-time cargo projectile. Trajectory and spin are snapshotted at launch. */
UCLASS()
class FCS_OUTERWILDS_API AForwardCargoShot : public AActor
{
    GENERATED_BODY()
public:
    AForwardCargoShot();
    void Launch(UStaticMesh* Visual,FVector Direction,float Speed,float Acceleration,float Size,float Spin,AActor* Ship,ADeliveryPrototype* Director,int32 Token,bool CountsForOrder,FVector PlanetCenter,float PlanetRadius,AActor* TargetActor,bool Precise=false,bool Fast=false,float VisualMultiplier=1);
    virtual void Tick(float Dt) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Crate;
    UPROPERTY(BlueprintReadOnly) FVector InitialDirection=FVector::ForwardVector;
    UPROPERTY(BlueprintReadOnly) FVector StartPosition=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) float InitialSpeedMs=0;
    UPROPERTY(BlueprintReadOnly) float AccelerationMs=0;
    UPROPERTY(BlueprintReadOnly) float Age=0;
    UPROPERTY(BlueprintReadOnly) FRotator SpinRate=FRotator::ZeroRotator;
    UFUNCTION(BlueprintPure) FVector GetFlightVelocity() const { return InitialDirection*(InitialSpeedMs+AccelerationMs*Age)*100; }
private:
    TWeakObjectPtr<ADeliveryPrototype> Recipient;
    TWeakObjectPtr<AActor> SourceShip;
    TWeakObjectPtr<AActor> CollisionTarget;
    int32 Generation=0;
    bool bCounts=false,bFinished=false,bPreciseShot=false,bFastShot=false,bDestructiveCargo=false;
    FVector TargetCenter=FVector::ZeroVector;
    float TargetRadius=0,ProbeRadius=30;
    void Finish(bool Hit,FVector Point);
    bool TryDestroyObstacle(AActor* Rock,UPrimitiveComponent* Part,int32 Instance,FVector Point);
};
