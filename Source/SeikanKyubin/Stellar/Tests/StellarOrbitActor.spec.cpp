#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Components/LineBatchComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"

BEGIN_DEFINE_SPEC(FStellarOrbitActorSpec, "SeikanKyubin.Stellar.OrbitActor",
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
		Orbit->InitializeFromDefinition(Definition);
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

	It("draws a closed persistent world-space ring with accurate bounds and alpha", [this]()
	{
		Orbit->SetActorRotation(FRotator::ZeroRotator);
		FOrbitDefinition Definition;
		Definition.SemiMajorAxis = 1000.f;
		Definition.SemiMinorAxis = 20.f;
		Orbit->InitializeFromDefinition(Definition);
		ULineBatchComponent* Lines = Orbit->FindComponentByClass<ULineBatchComponent>();
		if (!TestNotNull(TEXT("line component"), Lines) ||
			!TestEqual(TEXT("segments"), Lines->BatchedLines.Num(), Orbit->LineSegments))
		{
			return;
		}
		TestEqual(TEXT("circle uses major axis"), Orbit->SemiMinorAxis, 1000.f);
		TestTrue(TEXT("bounds cover the major axis"), Lines->Bounds.SphereRadius >= 1000.0);
		TestTrue(TEXT("world endpoint"), Lines->BatchedLines[0].Start.Equals(FVector(1500, 0, 0), 0.01));
		TestTrue(TEXT("closed seam"), Lines->BatchedLines.Last().End.Equals(Lines->BatchedLines[0].Start, 0.01));
		TestFalse(TEXT("lines never expire by ticking"), Lines->PrimaryComponentTick.bCanEverTick);
		for (int32 Index = 0; Index < Lines->BatchedLines.Num(); ++Index)
		{
			const FBatchedLine& Line = Lines->BatchedLines[Index];
			TestTrue(TEXT("connected"), Line.End.Equals(Lines->BatchedLines[(Index + 1) % Lines->BatchedLines.Num()].Start, 0.01));
			TestEqual(TEXT("nonzero thickness"), Line.Thickness, 2.f);
			TestEqual(TEXT("alpha"), Line.Color.A, 115.f / 255.f);
		}
	});

	It("flushes old segments on reconstruction and updates moved endpoints", [this]()
	{
		FOrbitDefinition Definition;
		Definition.Shape = EStellarOrbitShape::Ellipse;
		Definition.SemiMajorAxis = 2000.f;
		Definition.SemiMinorAxis = 1000.f;
		Orbit->InitializeFromDefinition(Definition);
		Orbit->LineSegments = 32;
		Orbit->SetActorLocation(FVector(2000, 3000, 4000));
		Orbit->RerunConstructionScripts();
		ULineBatchComponent* Lines = Orbit->FindComponentByClass<ULineBatchComponent>();
		if (!TestNotNull(TEXT("line component"), Lines) || !TestEqual(TEXT("only new segments"), Lines->BatchedLines.Num(), 32))
		{
			return;
		}
		TestTrue(TEXT("moved endpoint"), Lines->BatchedLines[0].Start.Equals(Orbit->GetOrbitPosition(0), 0.01));
		TestTrue(TEXT("updated bounds origin"), Lines->Bounds.Origin.Equals(Orbit->GetActorLocation(), 0.01));
		Orbit->LineSegments = 0;
		Orbit->RerunConstructionScripts();
		Lines = Orbit->FindComponentByClass<ULineBatchComponent>();
		TestEqual(TEXT("minimum closed polygon"), Lines->BatchedLines.Num(), 3);
	});
}

#endif
