#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "World/WorldBoundaryActor.h"

BEGIN_DEFINE_SPEC(FWorldBoundaryActorSpec, "SeikanKyubin.World.WorldBoundaryActor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	UWorld* World = nullptr;
	const TCHAR* Error = nullptr;
END_DEFINE_SPEC(FWorldBoundaryActorSpec)

void FWorldBoundaryActorSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Error = nullptr;
	});

	AfterEach([this]()
	{
		World->DestroyWorld(false);
		World = nullptr;
	});

	It("finds no boundary in a level without one", [this]()
	{
		TestNull(TEXT("no boundary"), AWorldBoundaryActor::FindSingle(*World, Error));
		TestNull(TEXT("no error"), Error);
	});

	It("finds the level's one boundary actor", [this]()
	{
		AWorldBoundaryActor* Boundary = World->SpawnActor<AWorldBoundaryActor>();
		TestTrue(TEXT("the boundary"), AWorldBoundaryActor::FindSingle(*World, Error) == Boundary);
		TestNull(TEXT("no error"), Error);
	});

	It("refuses two boundary actors as ambiguous", [this]()
	{
		World->SpawnActor<AWorldBoundaryActor>();
		World->SpawnActor<AWorldBoundaryActor>();
		TestNull(TEXT("no boundary"), AWorldBoundaryActor::FindSingle(*World, Error));
		TestNotNull(TEXT("an error"), Error);
	});

	It("refuses a scaled boundary actor", [this]()
	{
		World->SpawnActor<AWorldBoundaryActor>()->SetActorScale3D(FVector(2.0));
		TestNull(TEXT("no boundary"), AWorldBoundaryActor::FindSingle(*World, Error));
		TestNotNull(TEXT("an error"), Error);
	});

	It("takes the boundary's centre and rotation from the actor and its size and shape from its properties", [this]()
	{
		const FTransform Where(FRotator(0.0, 30.0, 0.0), FVector(100.0, 200.0, 300.0));
		AWorldBoundaryActor* Actor = World->SpawnActor<AWorldBoundaryActor>(AWorldBoundaryActor::StaticClass(), Where);
		Actor->ExtentCm = 5000.f;
		Actor->HeightCm = 1500.f;
		Actor->Shape = EWorldBoundaryShape::Spheroid;
		const WorldBoundaryMath::FBoundary Boundary = Actor->GetBoundary();
		TestTrue(TEXT("spheroid"), Boundary.Shape == EWorldBoundaryShape::Spheroid);
		TestEqual(TEXT("extent"), Boundary.Extent, 5000.0);
		TestEqual(TEXT("height"), Boundary.Height, 1500.0);
		TestEqual(TEXT("centre"), Boundary.Centre, Where.GetLocation());
		TestTrue(TEXT("rotation"), Boundary.Rotation.Equals(Where.GetRotation(), 1e-6));
	});
}

#endif
