#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SKKBBreakerComponent.generated.h"

class USKKBBreakableComponent;

/**
 * Breaks the breakables on the path its owner flew since the last sweep. It ticks in TG_PostPhysics, after the belt has
 * moved this frame's rocks (TG_PrePhysics) and after the physics step wrote the body's pose, so the segment it sweeps is
 * the one the owner actually flew, at the velocity it flew it. A relocation calls ForgetPosition, so the frame after a
 * reset or a teleport sweeps from where the owner landed, never across the gap.
 */
UCLASS(ClassGroup = SKKB, meta = (BlueprintSpawnableComponent))
class SEIKANKYUBIN_API USKKBBreakerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBBreakerComponent();

	/** The sweep sphere's radius, cm. The ship sets it to its collision radius. */
	UPROPERTY(EditAnywhere, Category = "Breakable", meta = (Units = "cm"))
	float RadiusCm = 100.f;

	/** Drops the recorded position: the next SweepTo sweeps nothing and only records where the owner is. */
	void ForgetPosition();

	/**
	 * Sweeps RadiusCm from the recorded position to NowCm and breaks what the segment touches, nearest first; always
	 * records NowCm. Returns 0 for the first call, after ForgetPosition, or for a jump (SKKBBreaking::IsJump): a
	 * relocation under the jump floor is skipped only if it called ForgetPosition. OutBroken, when set, gets the
	 * breakables that broke, in break order.
	 */
	int32 SweepTo(const FVector& NowCm, const FVector& VelocityCmS, float DeltaSeconds,
		TArray<USKKBBreakableComponent*>* OutBroken = nullptr);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Where the last SweepTo left the owner, cm. */
	FVector PreviousCm = FVector::ZeroVector;

	/** False until the first SweepTo (or the first after ForgetPosition): there is no segment to sweep yet. */
	bool bHasPrevious = false;
};
