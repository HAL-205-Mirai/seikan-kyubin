#include "Breakable/SKKBBreakerComponent.h"

#include "Breakable/SKKBBreaking.h"
#include "FlightShipPawn.h"
#include "GameFramework/Actor.h"

USKKBBreakerComponent::USKKBBreakerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the belt has moved and spun this frame's rocks (TG_PrePhysics) and after the physics step wrote the body's
	// pose: the sweep sees this frame's world, and the score steps the same segment one frame later.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void USKKBBreakerComponent::ForgetPosition()
{
	bHasPrevious = false;
}

int32 USKKBBreakerComponent::SweepTo(const FVector& NowCm, const FVector& VelocityCmS, float DeltaSeconds,
	TArray<USKKBBreakableComponent*>* OutBroken)
{
	const FVector FromCm = PreviousCm;
	const bool bSweep = bHasPrevious && !SKKBBreaking::IsJump(FromCm, NowCm, VelocityCmS.Size(), DeltaSeconds);
	PreviousCm = NowCm;
	bHasPrevious = true;

	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!bSweep || !Owner || !World)
	{
		return 0;
	}
	return SKKBBreaking::BreakAlong(*World, FromCm, NowCm, RadiusCm, *Owner, VelocityCmS, OutBroken);
}

void USKKBBreakerComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	// GetFlightVelocity is the body's physics velocity in cm/s already (FlightShipPawn.h): never rescale it. Any other
	// owner reports its own component velocity.
	const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(Owner);
	const FVector VelocityCmS = Ship ? Ship->GetFlightVelocity() : Owner->GetVelocity();
	SweepTo(Owner->GetActorLocation(), VelocityCmS, DeltaTime);
}
