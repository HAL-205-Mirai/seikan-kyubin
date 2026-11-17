#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"

BEGIN_DEFINE_SPEC(FStellarOrbitActorSpec, "SKKB.Stellar.OrbitActor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	AStellarOrbitActor* Orbit = nullptr;
END_DEFINE_SPEC(FStellarOrbitActorSpec)

void FStellarOrbitActorSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		Orbit = World->SpawnActor<AStellarOrbitActor>(FVector(500, 0, 0), FRotator(20, 30, 10));
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		Orbit = nullptr;
	});

	It("initializes identity and returns positions in the actor world transform", [this]()
	{
		FOrbitDefinition Definition;
		Definition.OrbitId = FName(TEXT("orbit-7"));
		Definition.Shape = EStellarOrbitShape::Ellipse;
		Definition.SemiMajorAxis = 2000.f;
		Definition.SemiMinorAxis = 1000.f;
		Orbit->InitializeFromDefinition(Definition, nullptr);
		TestEqual(TEXT("identity"), Orbit->OrbitId, Definition.OrbitId);
		TestEqual(TEXT("major axis"), Orbit->SemiMajorAxis, 2000.f);
		TestEqual(TEXT("minor axis"), Orbit->SemiMinorAxis, 1000.f);
		for (const float Phase : {0.f, 37.f, 90.f, 180.f, 270.f})
		{
			const FVector Expected = Orbit->GetActorTransform().TransformPosition(
				StellarOrbitMath::LocalPointAtPhase(2000, 1000, Phase));
			TestTrue(TEXT("world position"), Orbit->GetOrbitPosition(Phase).Equals(Expected, 0.01));
		}
	});

	It("builds a closed ribbon of vertex pairs on the orbit with the line material", [this]()
	{
		Orbit->SetActorRotation(FRotator::ZeroRotator);
		FOrbitDefinition Definition;
		Definition.SemiMajorAxis = 1000.f;
		Definition.SemiMinorAxis = 20.f;
		UMaterialInterface* Material = UMaterial::GetDefaultMaterial(MD_Surface);
		Orbit->InitializeFromDefinition(Definition, Material);
		UProceduralMeshComponent* Line = Orbit->FindComponentByClass<UProceduralMeshComponent>();
		const FProcMeshSection* Section = Line ? Line->GetProcMeshSection(0) : nullptr;
		if (!TestNotNull(TEXT("ribbon section"), Section) ||
			!TestEqual(TEXT("one pair per point plus the seam pair"), Section->ProcVertexBuffer.Num(), (Orbit->LineSegments + 1) * 2))
		{
			return;
		}
		const TArray<FProcMeshVertex>& Vertices = Section->ProcVertexBuffer;
		const FTransform& ToWorld = Line->GetComponentTransform();
		TestEqual(TEXT("circle uses major axis"), Orbit->SemiMinorAxis, 1000.f);
		TestEqual(TEXT("two triangles per segment"), Section->ProcIndexBuffer.Num(), Orbit->LineSegments * 6);
		TestEqual(TEXT("material"), Line->GetMaterial(0), Material);
		TestTrue(TEXT("bounds cover the major axis"), Line->Bounds.SphereRadius >= 1000.0);
		TestTrue(TEXT("first pair on the orbit"), ToWorld.TransformPosition(Vertices[0].Position).Equals(FVector(1500, 0, 0), 0.01));
		TestTrue(TEXT("pair shares its point"), Vertices[1].Position.Equals(Vertices[0].Position, 0.01));
		TestTrue(TEXT("closed seam"), Vertices.Last().Position.Equals(Vertices[0].Position, 0.01));
		TestEqual(TEXT("left side"), Vertices[0].UV0.Y, -1.0);
		TestEqual(TEXT("right side"), Vertices[1].UV0.Y, 1.0);
		TestTrue(TEXT("tangent at phase 0"), Vertices[0].Tangent.TangentX.Equals(FVector::YAxisVector, 0.001));
		TestEqual(TEXT("no collision"), Line->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	});

	It("draws no ribbon without a material", [this]()
	{
		FOrbitDefinition Definition;
		Orbit->InitializeFromDefinition(Definition, nullptr);
		const UProceduralMeshComponent* Line = Orbit->FindComponentByClass<UProceduralMeshComponent>();
		TestEqual(TEXT("no section"), Line->GetNumSections(), 0);
	});

	It("rebuilds the ribbon on reconstruction and follows a moved actor", [this]()
	{
		FOrbitDefinition Definition;
		Definition.Shape = EStellarOrbitShape::Ellipse;
		Definition.SemiMajorAxis = 2000.f;
		Definition.SemiMinorAxis = 1000.f;
		Orbit->InitializeFromDefinition(Definition, UMaterial::GetDefaultMaterial(MD_Surface));
		Orbit->LineSegments = 32;
		Orbit->SetActorLocation(FVector(2000, 3000, 4000));
		Orbit->RerunConstructionScripts();
		UProceduralMeshComponent* Line = Orbit->FindComponentByClass<UProceduralMeshComponent>();
		const FProcMeshSection* Section = Line ? Line->GetProcMeshSection(0) : nullptr;
		if (!TestNotNull(TEXT("ribbon section"), Section) || !TestEqual(TEXT("only new pairs"), Section->ProcVertexBuffer.Num(), 66))
		{
			return;
		}
		const FVector FirstPoint = Line->GetComponentTransform().TransformPosition(Section->ProcVertexBuffer[0].Position);
		TestTrue(TEXT("moved point"), FirstPoint.Equals(Orbit->GetOrbitPosition(0), 0.01));
		TestTrue(TEXT("updated bounds origin"), Line->Bounds.Origin.Equals(Orbit->GetActorLocation(), 0.01));
		Orbit->LineSegments = 0;
		Orbit->RerunConstructionScripts();
		TestEqual(TEXT("minimum closed polygon"), Line->GetProcMeshSection(0)->ProcVertexBuffer.Num(), 8);
	});
}

#endif
