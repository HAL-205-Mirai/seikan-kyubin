#include "World/OrbitActor.h"

#include "Components/LineBatchComponent.h"
#include "World/PlanetActor.h"
#include "World/SolarSystemLayout.h"
#include "World/SolarSystemPreset.h"

DEFINE_LOG_CATEGORY_STATIC(LogOrbitActor, Log, All);

AOrbitActor::AOrbitActor()
{
	LineColor = SolarSystemOrbitLineColor();

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	OrbitLines = CreateDefaultSubobject<ULineBatchComponent>(TEXT("OrbitLines"));
	OrbitLines->SetupAttachment(Root);
	OrbitLines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbitLines->SetGenerateOverlapEvents(false);
	OrbitLines->SetCastShadow(false);
	OrbitLines->PrimaryComponentTick.bCanEverTick = false;
}

void AOrbitActor::SetOrbit(float InRadius, const FVector& InNormal)
{
	OrbitRadius = FMath::Max(InRadius, 0.f);

	const double NormalLength = InNormal.Size();
	if (NormalLength < UE_KINDA_SMALL_NUMBER)
	{
		// Defensive: the current generator always emits a unit normal, so this guards a future
		// generator change, not a case that happens today. A zero normal has no plane: every segment
		// of the ring would collapse into one point and every planet on the orbit would stack at the
		// centre.
		UE_LOG(LogOrbitActor, Warning, TEXT("%s: orbit normal %s has no direction; using %s."),
			*GetActorNameOrLabel(), *InNormal.ToString(), *FVector::UpVector.ToString());
		OrbitNormal = FVector::UpVector;
		return;
	}

	OrbitNormal = InNormal / NormalLength;
}

FVector AOrbitActor::GetWorldOrbitNormal() const
{
	const FVector WorldNormal = GetActorTransform().TransformVectorNoScale(OrbitNormal).GetSafeNormal();
	if (WorldNormal.IsNearlyZero())
	{
		// A plane needs a direction, and every consumer of the normal builds a basis from it.
		return FVector::UpVector;
	}
	return WorldNormal;
}

FVector AOrbitActor::GetPointAtAngle(float AngleDegrees) const
{
	// The editor does not clamp the authored field, so the read clamps it.
	return SolarSystemLayout::OrbitPointAtAngle(
		GetActorLocation(), FMath::Max(OrbitRadius, 0.f), GetWorldOrbitNormal(), AngleDegrees);
}

int32 AOrbitActor::GetOrbitLineCount() const
{
	return OrbitLines ? OrbitLines->BatchedLines.Num() : 0;
}

float AOrbitActor::GetOrbitBoundsRadius() const
{
	return OrbitLines ? static_cast<float>(OrbitLines->Bounds.SphereRadius) : 0.f;
}

void AOrbitActor::RedrawLines()
{
	if (!OrbitLines)
	{
		return;
	}

	// Flush first: BatchedLines accumulates and would otherwise grow on every rebuild.
	OrbitLines->Flush();

	if (!bDrawLines)
	{
		OrbitLines->UpdateBounds();
		return;
	}

	// Line batches store raw world-space positions and their proxy ignores LocalToWorld, so the
	// ring is built around the actor location instead of being moved by the transform.
	const FVector Center = GetActorLocation();
	const FVector Normal = GetWorldOrbitNormal();
	const float Radius = FMath::Max(OrbitRadius, 0.f);
	const int32 Segments = FMath::Max(LineSegments, 3);

	auto PointAtSegment = [&Center, &Normal, Radius, Segments](int32 Segment)
	{
		const float Angle = 360.f * static_cast<float>(Segment) / static_cast<float>(Segments);
		return SolarSystemLayout::OrbitPointAtAngle(Center, Radius, Normal, Angle);
	};

	for (int32 Segment = 0; Segment < Segments; ++Segment)
	{
		// Thickness must be non-zero: FBatchedElements::AddTranslucentLine sends a zero-thickness line
		// to LineVertices, which BatchedElements.cpp draws with SE_BLEND_Opaque, so the colour alpha is
		// dropped. A non-zero thickness takes the ThickLines path, which blends with SE_BLEND_AlphaBlend.
		OrbitLines->DrawLine(PointAtSegment(Segment), PointAtSegment((Segment + 1) % Segments), LineColor,
			SDPG_World, 2.0f, 0.0f);
	}

	// DrawLine does not recompute bounds, and the component is already registered here, so the
	// cached bounds still describe an empty batch. Without this the proxy keeps the degenerate
	// bounds around the actor and culls the ring once the actor is out of view.
	// ULineBatchComponent keeps bCalculateAccurateBounds true, so CalcBounds boxes BatchedLines.
	OrbitLines->UpdateBounds();
}

void AOrbitActor::RefreshDerived()
{
	if (bIsRefreshing)
	{
		// Construction and the editor hooks can arrive nested; a second pass would draw the same
		// ring again and flush the batch between the two.
		return;
	}
	TGuardValue<bool> RefreshScope(bIsRefreshing, true);

	RedrawLines();

	// The bodies place themselves from this ring, and an edit of the radius or the plane reaches this
	// actor alone, so its riders are refreshed here.
	TArray<AActor*> Riders;
	GetAttachedActors(Riders);
	for (AActor* Rider : Riders)
	{
		if (APlanetActor* Planet = Cast<APlanetActor>(Rider))
		{
			Planet->RefreshDerived();
		}
	}
}

void AOrbitActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	RefreshDerived();
}

#if WITH_EDITOR
void AOrbitActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);

	RefreshDerived();
}

void AOrbitActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// A Details panel edit never moves the actor, so PostEditMove() does not cover radius, normal,
	// colour, segment count or the line switch.
	RefreshDerived();
}

void AOrbitActor::PostEditUndo()
{
	Super::PostEditUndo();

	RefreshDerived();
}
#endif
