#include "Stellar/StellarOrbitActor.h"

#include "Components/SceneComponent.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"

namespace StellarOrbitActorPrivate
{
	FVector LocalTangentAtPhase(double SemiMajorAxis, double SemiMinorAxis, double PhaseDeg)
	{
		const double PhaseRad = FMath::DegreesToRadians(PhaseDeg);
		return FVector(-SemiMajorAxis * FMath::Sin(PhaseRad), SemiMinorAxis * FMath::Cos(PhaseRad), 0.0).GetSafeNormal();
	}
}

AStellarOrbitActor::AStellarOrbitActor()
{
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	OrbitLine = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("OrbitLine"));
	OrbitLine->SetupAttachment(Root);
	OrbitLine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbitLine->SetGenerateOverlapEvents(false);
	OrbitLine->SetCanEverAffectNavigation(false);
	OrbitLine->SetCastShadow(false);
}

void AStellarOrbitActor::InitializeFromDefinition(const FOrbitDefinition& Definition, UMaterialInterface* InLineMaterial)
{
	OrbitId = Definition.OrbitId;
	SemiMajorAxis = Definition.SemiMajorAxis;
	SemiMinorAxis = StellarOrbitMath::SemiMinorAxisOf(Definition);
	LineMaterial = InLineMaterial;
	RebuildLineMesh();
}

FVector AStellarOrbitActor::GetOrbitPosition(float PhaseDeg) const
{
	return GetActorTransform().TransformPosition(
		StellarOrbitMath::LocalPointAtPhase(SemiMajorAxis, SemiMinorAxis, PhaseDeg));
}

void AStellarOrbitActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildLineMesh();
}

void AStellarOrbitActor::RebuildLineMesh()
{
	OrbitLine->ClearAllMeshSections();
	if (!LineMaterial)
	{
		return;
	}
	// Both vertices of a pair sit on the orbit; the material pushes them apart, facing the camera,
	// by UV0.Y (-1 or +1) times its half width, so the ribbon keeps a minimum width in pixels.
	const int32 Segments = FMath::Max(LineSegments, 3);
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector2D> UV0;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Triangles;
	for (int32 Point = 0; Point <= Segments; ++Point)
	{
		const double PhaseDeg = 360.0 * Point / Segments;
		const FVector Position = StellarOrbitMath::LocalPointAtPhase(SemiMajorAxis, SemiMinorAxis, PhaseDeg);
		const FVector Tangent = StellarOrbitActorPrivate::LocalTangentAtPhase(SemiMajorAxis, SemiMinorAxis, PhaseDeg);
		for (const double Side : {-1.0, 1.0})
		{
			Vertices.Add(Position);
			Normals.Add(FVector::UpVector);
			UV0.Add(FVector2D(static_cast<double>(Point) / Segments, Side));
			Tangents.Add(FProcMeshTangent(Tangent, false));
		}
	}
	for (int32 Segment = 0; Segment < Segments; ++Segment)
	{
		const int32 First = Segment * 2;
		Triangles.Append({First, First + 2, First + 1, First + 1, First + 2, First + 3});
	}
	OrbitLine->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UV0, {}, Tangents, false);
	OrbitLine->SetMaterial(0, LineMaterial);
}
