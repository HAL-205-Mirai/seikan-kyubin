#include "Breakable/SKKBBreaking.h"

#include "Breakable/SKKBBreakableComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace SKKBBreaking
{
	namespace
	{
		/** The breakable on Actor whose collider is Collider; null when none of the actor's breakables owns it. */
		USKKBBreakableComponent* FindBreakableForCollider(AActor& Actor, const UPrimitiveComponent& Collider)
		{
			TInlineComponentArray<USKKBBreakableComponent*> Breakables;
			Actor.GetComponents(Breakables);
			for (USKKBBreakableComponent* Breakable : Breakables)
			{
				if (Breakable && Breakable->GetCollider() == &Collider)
				{
					return Breakable;
				}
			}
			return nullptr;
		}
	}

	bool IsJump(const FVector& FromCm, const FVector& ToCm, double SpeedCmS, double DeltaSeconds)
	{
		return FVector::Dist(FromCm, ToCm) > FMath::Max(2.0 * SpeedCmS * DeltaSeconds, 100.0);
	}

	int32 BreakAlong(UWorld& World, const FVector& FromCm, const FVector& ToCm, double RadiusCm, AActor& Breaker,
		const FVector& BreakerVelocityCmS, TArray<USKKBBreakableComponent*>* OutBroken)
	{
		TArray<FHitResult> Hits;
		FCollisionQueryParams QueryParams(TEXT("SKKBBreakAlong"), false, &Breaker);
		World.SweepMultiByObjectType(Hits, FromCm, ToCm, FQuat::Identity,
			FCollisionObjectQueryParams(USKKBBreakableComponent::CollisionChannel),
			FCollisionShape::MakeSphere(static_cast<float>(RadiusCm)), QueryParams);

		// Initial overlaps (time 0) first, then the touches along the segment: the breaks happen nearest first.
		Hits.StableSort([](const FHitResult& A, const FHitResult& B) { return A.Time < B.Time; });

		int32 BrokenCount = 0;
		TSet<USKKBBreakableComponent*> Considered;
		for (const FHitResult& Hit : Hits)
		{
			AActor* HitActor = Hit.GetActor();
			UPrimitiveComponent* HitCollider = Hit.GetComponent();
			if (!HitActor || !HitCollider)
			{
				continue;
			}

			USKKBBreakableComponent* Breakable = FindBreakableForCollider(*HitActor, *HitCollider);
			if (!Breakable || Considered.Contains(Breakable))
			{
				continue;
			}
			Considered.Add(Breakable);

			FSKKBBreakContext BreakContext;
			BreakContext.Breaker = &Breaker;
			BreakContext.PointCm =
				Hit.bStartPenetrating ? HitCollider->GetComponentLocation() : FVector(Hit.ImpactPoint);
			BreakContext.BreakerVelocityCmS = BreakerVelocityCmS;
			if (Breakable->Break(BreakContext))
			{
				++BrokenCount;
				if (OutBroken)
				{
					OutBroken->Add(Breakable);
				}
			}
		}
		return BrokenCount;
	}
}
