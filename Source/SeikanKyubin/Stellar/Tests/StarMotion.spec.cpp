#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

BEGIN_DEFINE_SPEC(FStellarStarMotionSpec, "SKKB.Stellar.StarMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;

	AStar* BeginStar(const FStarMotion& Motion, float TimeScale, const FTransform& SystemTransform = FTransform::Identity,
		const FVector& Location = FVector::ZeroVector)
	{
		const FTransform Transform(SystemTransform.GetRotation(), Location);
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), Transform);
		FStarSpawnParams Params;
		Params.Motion = Motion;
		Params.TimeScale = TimeScale;
		Params.SystemTransform = SystemTransform;
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(Transform);
		Star->DispatchBeginPlay();
		return Star;
	}

	static UStaticMeshComponent* MeshOf(const AStar& Star)
	{
		return Star.FindComponentByClass<UStaticMeshComponent>();
	}

	static FQuat PivotRotation(const AStar& Star)
	{
		return MeshOf(Star)->GetAttachParent()->GetRelativeRotation().Quaternion();
	}

	static FVector LocalDirectionTo(const AStar& Star, const AStar& Other)
	{
		return MeshOf(Star)->GetComponentTransform().InverseTransformVectorNoScale(Other.GetActorLocation() - Star.GetActorLocation()).GetSafeNormal();
	}
END_DEFINE_SPEC(FStellarStarMotionSpec)

void FStellarStarMotionSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
	});

	It("spins the mesh on a pivot by speed, time and time scale while the root stays still", [this]()
	{
		FStarMotion Motion;
		Motion.SpinSpeedDegS = 30.f;
		AStar* Star = BeginStar(Motion, 2.f);
		TestTrue(TEXT("ticks"), Star->IsActorTickEnabled());
		TestTrue(TEXT("mesh under a pivot"), MeshOf(*Star)->GetAttachParent() != Star->GetRootComponent());
		Star->Tick(1.5f);
		TestTrue(TEXT("spin"), PivotRotation(*Star).Equals(FQuat(FVector::UpVector, FMath::DegreesToRadians(90.0)), 0.0001));
		TestTrue(TEXT("root still"), Star->GetActorQuat().Equals(FQuat::Identity, 0.0001));
	});

	It("sways instead of spinning while the amplitude is above zero", [this]()
	{
		FStarMotion Motion;
		Motion.SpinAxis = FVector(FMath::Sin(FMath::DegreesToRadians(8.0)), 0, FMath::Cos(FMath::DegreesToRadians(8.0)));
		Motion.SpinSpeedDegS = 30.f;
		Motion.SwayAmplitudeDeg = 20.f;
		Motion.SwayPeriodS = 10.f;
		AStar* Star = BeginStar(Motion, 1.f);
		Star->Tick(2.5f);
		TestTrue(TEXT("one side"), PivotRotation(*Star).Equals(FQuat(Motion.SpinAxis, FMath::DegreesToRadians(20.0)), 0.0001));
		Star->Tick(2.5f);
		TestTrue(TEXT("centre"), PivotRotation(*Star).Equals(FQuat::Identity, 0.0001));
		Star->Tick(2.5f);
		TestTrue(TEXT("other side"), PivotRotation(*Star).Equals(FQuat(Motion.SpinAxis, FMath::DegreesToRadians(-20.0)), 0.0001));
	});

	It("orbits around the system's Z axis through its initial location", [this]()
	{
		FStarMotion Motion;
		Motion.OrbitalSpeedDegS = 45.f;
		const FTransform SystemTransform(FRotator(0, 90, 0), FVector(10000, 0, 0));
		AStar* Star = BeginStar(Motion, 2.f, SystemTransform, SystemTransform.TransformPosition(FVector(4000, 0, 300)));
		Star->Tick(1.f);
		TestTrue(TEXT("quarter orbit"), Star->GetActorLocation().Equals(SystemTransform.TransformPosition(FVector(0, 4000, 300)), 0.01));
	});

	It("stays still without a tick when nothing moves or time is paused", [this]()
	{
		TestFalse(TEXT("no motion"), BeginStar(FStarMotion(), 1.f)->IsActorTickEnabled());
		FStarMotion Motion;
		Motion.SpinSpeedDegS = 30.f;
		TestFalse(TEXT("paused"), BeginStar(Motion, 0.f)->IsActorTickEnabled());
	});

	It("keeps tidally locked twin stars facing each other from the definition", [this]()
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>();
		for (const float X : {-4000.f, 4000.f})
		{
			FStarDefinition& Entry = Definition->Stars.AddDefaulted_GetRef();
			Entry.StarClass = AStar::StaticClass();
			Entry.InitialTransform = FTransform(FVector(X, 0, 0));
			Entry.Motion.OrbitalSpeedDegS = 18.f;
			Entry.Motion.SpinSpeedDegS = 18.f;
		}
		Definition->AssignMissingIds();
		const FTransform SystemTransform(FRotator(0, 30, 0), FVector(5000, 0, 0));
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), SystemTransform);
		System->Definition = Definition;
		System->FinishSpawning(SystemTransform);
		System->RebuildBodies();
		AStar* First = System->FindStar(TEXT("star-0"));
		AStar* Second = System->FindStar(TEXT("star-1"));
		if (!TestNotNull(TEXT("first"), First) || !TestNotNull(TEXT("second"), Second)) return;
		First->DispatchBeginPlay();
		Second->DispatchBeginPlay();
		const FVector FacingBefore = LocalDirectionTo(*First, *Second);
		First->Tick(5.f);
		Second->Tick(5.f);
		TestTrue(TEXT("first moved a quarter orbit"),
			First->GetActorLocation().Equals(SystemTransform.TransformPosition(FVector(0, -4000, 0)), 0.01));
		TestTrue(TEXT("opposite"), (First->GetActorLocation() + Second->GetActorLocation()).Equals(2 * SystemTransform.GetLocation(), 0.01));
		TestTrue(TEXT("same face"), LocalDirectionTo(*First, *Second).Equals(FacingBefore, 0.0001));
	});
}

#endif
