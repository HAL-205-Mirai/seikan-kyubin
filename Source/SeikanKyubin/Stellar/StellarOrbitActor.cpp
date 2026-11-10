#include "Stellar/StellarOrbitActor.h"

#include "Components/LineBatchComponent.h"
#include "Components/SceneComponent.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"

namespace StellarOrbitActorPrivate
{
	// FromSRGBColor gamma-decodes RGB only and keeps A as 0x73 / 255, which is the opacity the
	// renderer wants, so the 8-digit literal owns the whole colour.
	const FLinearColor OrbitLineColor = FLinearColor::FromSRGBColor(FColor(0xFF, 0xFF, 0xFF, 0x73));
}

AStellarOrbitActor::AStellarOrbitActor()
{
	LineColor = StellarOrbitActorPrivate::OrbitLineColor;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	OrbitLines = CreateDefaultSubobject<ULineBatchComponent>(TEXT("OrbitLines"));
	OrbitLines->SetupAttachment(Root);
	OrbitLines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbitLines->SetGenerateOverlapEvents(false);
	OrbitLines->SetCastShadow(false);
	OrbitLines->PrimaryComponentTick.bCanEverTick = false;
}

void AStellarOrbitActor::InitializeFromDefinition(const FOrbitDefinition& Definition)
{
	OrbitId = Definition.OrbitId;
	SemiMajorAxis = Definition.SemiMajorAxis;
	SemiMinorAxis = StellarOrbitMath::SemiMinorAxisOf(Definition);
	RedrawLines();
}

FVector AStellarOrbitActor::GetOrbitPosition(float PhaseDeg) const
{
	return GetActorTransform().TransformPosition(
		StellarOrbitMath::LocalPointAtPhase(SemiMajorAxis, SemiMinorAxis, PhaseDeg));
}

void AStellarOrbitActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RedrawLines();
}

void AStellarOrbitActor::RedrawLines()
{
	// Flush first: BatchedLines accumulates and would otherwise grow on every rebuild.
	OrbitLines->Flush();
	const int32 Segments = FMath::Max(LineSegments, 3);
	for (int32 Segment = 0; Segment < Segments; ++Segment)
	{
		const float StartPhase = 360.f * Segment / Segments;
		const float EndPhase = 360.f * ((Segment + 1) % Segments) / Segments;
		// The line proxy ignores LocalToWorld, so endpoints must already be in world space.
		// Thickness must be non-zero: FBatchedElements::AddTranslucentLine sends a zero-thickness line
		// to LineVertices, which BatchedElements.cpp draws with SE_BLEND_Opaque, dropping alpha.
		// A non-zero thickness takes the ThickLines path, which uses SE_BLEND_AlphaBlend.
		OrbitLines->DrawLine(GetOrbitPosition(StartPhase), GetOrbitPosition(EndPhase), LineColor,
			SDPG_World, 2.f, 0.f);
	}
	// DrawLine does not recompute bounds after registration. Without this the empty cached bounds
	// cull the ring when the actor leaves view. Accurate bounds encompass all BatchedLines.
	OrbitLines->UpdateBounds();
}
