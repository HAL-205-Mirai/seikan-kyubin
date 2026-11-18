#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expressway/ExpresswayMath.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FExpresswayActorSpec, "SKKB.Expressway.Actor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** The transient tunings this test made; AfterEach discards them. */
	TArray<TObjectPtr<USKKBExpresswayTuning>> TempTunings;

	/** A transient tuning that starts at the class defaults. */
	USKKBExpresswayTuning* MakeTuning()
	{
		USKKBExpresswayTuning* ExpresswayTuning = NewObject<USKKBExpresswayTuning>(GetTransientPackage());
		TempTunings.Add(ExpresswayTuning);
		return ExpresswayTuning;
	}

	/** Spawns with construction deferred, so Tuning is set before OnConstruction places the tube. */
	ASKKBExpressway* SpawnExpressway(const FTransform& Where, USKKBExpresswayTuning* ExpresswayTuning)
	{
		if (!World)
		{
			return nullptr;
		}
		ASKKBExpressway* Expressway =
			World->SpawnActorDeferred<ASKKBExpressway>(ASKKBExpressway::StaticClass(), Where);
		if (!Expressway)
		{
			return nullptr;
		}
		Expressway->Tuning = ExpresswayTuning;
		Expressway->FinishSpawning(Where);
		return Expressway;
	}

END_DEFINE_SPEC(FExpresswayActorSpec)

void FExpresswayActorSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
			World = nullptr;
		}
		for (USKKBExpresswayTuning* ExpresswayTuning : TempTunings)
		{
			ExpresswayTuning->MarkAsGarbage();
		}
		TempTunings.Reset();
	});

	It("places the tuning's sizes at the world gates", [this]()
	{
		// Explicit sizes that are not the class defaults: the defaults are pinned only by TuningDefaults.
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->GateRadiusM = 12.f;
		ExpresswayTuning->GateFieldRadiusM = 70.f;
		ExpresswayTuning->FunnelLengthM = 5.f;
		ExpresswayTuning->TubeRadiusM = 18.f;
		ExpresswayTuning->TubeFieldRadiusM = 90.f;

		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform(FRotator(0.0, 90.0, 0.0), FVector(1000.0, 2000.0, 0.0)), ExpresswayTuning);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		TestEqual(TEXT("gate A"), ExpresswayShape.GateACm, FVector(1000.0, 2000.0, 0.0), 1.0e-3f);
		TestEqual(TEXT("gate B"), ExpresswayShape.GateBCm, FVector(1000.0, 202000.0, 0.0), 1.0e-3f);
		TestEqual(TEXT("gate radius, cm"), ExpresswayShape.GateRadiusCm, 1200.0, 1.0e-3);
		TestEqual(TEXT("gate field radius, cm"), ExpresswayShape.GateFieldRadiusCm, 7000.0, 1.0e-3);
		TestEqual(TEXT("funnel length, cm"), ExpresswayShape.FunnelLengthCm, 500.0, 1.0e-3);
		TestEqual(TEXT("tube radius, cm"), ExpresswayShape.TubeRadiusCm, 1800.0, 1.0e-3);
		TestEqual(TEXT("tube field radius, cm"), ExpresswayShape.TubeFieldRadiusCm, 9000.0, 1.0e-3);
	});

	It("falls back to the class defaults when Tuning is null", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, nullptr);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		TestNull(TEXT("Tuning is null"), Expressway->Tuning.Get());

		const USKKBExpresswayTuning* ClassDefaults = GetDefault<USKKBExpresswayTuning>();
		if (!TestNotNull(TEXT("the class defaults"), ClassDefaults))
		{
			return;
		}
		TestTrue(TEXT("GetTuning reads the class defaults"), &Expressway->GetTuning() == ClassDefaults);

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		TestEqual(TEXT("gate radius, cm"), ExpresswayShape.GateRadiusCm,
			static_cast<double>(ClassDefaults->GateRadiusM) * 100.0, 1.0e-3);
		TestEqual(TEXT("gate field radius, cm"), ExpresswayShape.GateFieldRadiusCm,
			static_cast<double>(ClassDefaults->GateFieldRadiusM) * 100.0, 1.0e-3);
		TestEqual(TEXT("funnel length, cm"), ExpresswayShape.FunnelLengthCm,
			static_cast<double>(ClassDefaults->FunnelLengthM) * 100.0, 1.0e-3);
		TestEqual(TEXT("tube radius, cm"), ExpresswayShape.TubeRadiusCm,
			static_cast<double>(ClassDefaults->TubeRadiusM) * 100.0, 1.0e-3);
		TestEqual(TEXT("tube field radius, cm"), ExpresswayShape.TubeFieldRadiusCm,
			static_cast<double>(ClassDefaults->TubeFieldRadiusM) * 100.0, 1.0e-3);
	});

	It("spans the tube from funnel to funnel at the tube radius", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 100.f;
		// Explicit, not the class default: the defaults are pinned only by TuningDefaults.
		ExpresswayTuning->TubeRadiusM = 20.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		if (!TestNotNull(TEXT("tube mesh"), TubeMesh))
		{
			return;
		}

		UStaticMesh* Cylinder = TubeMesh->GetStaticMesh();
		if (TestNotNull(TEXT("the mesh"), Cylinder))
		{
			TestEqualSensitive(TEXT("the engine cylinder"), Cylinder->GetPathName(),
				FString(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		}
		TestTrue(TEXT("no collision"), TubeMesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		TestFalse(TEXT("no shadow"), TubeMesh->CastShadow);
		TestTrue(TEXT("visible"), TubeMesh->GetVisibleFlag());

		// The cylinder is 100 cm across (radius 50 cm) and 100 cm tall: its bounds run from Along 10000 to 190000.
		const FBox SpanBox = TubeMesh->Bounds.GetBox();
		TestEqual(TEXT("span start, cm"), SpanBox.Min.X, 10000.0, 1.0);
		TestEqual(TEXT("span end, cm"), SpanBox.Max.X, 190000.0, 1.0);
		TestEqual(TEXT("tube radius, cm"), SpanBox.Max.Y, 2000.0, 1.0);
		TestEqual(TEXT("tube radius below the axis, cm"), SpanBox.Min.Y, -2000.0, 1.0);
	});

	It("re-places the tube from the live tuning at BeginPlay", [this]()
	{
		// A playing world, like the level PIE duplicates: construction scripts are skipped there, so only BeginPlay can
		// bring the drawing up to date after a planner edits the tuning in the open level.
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		World->InitializeActorsForPlay(FURL());

		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 0.f;
		ExpresswayTuning->TubeRadiusM = 15.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning);
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh()))
		{
			return;
		}
		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		TestEqual(TEXT("placed at construction, cm"), TubeMesh->Bounds.GetBox().Max.Y, 1500.0, 1.0);

		ExpresswayTuning->TubeRadiusM = 20.f;
		TestEqual(TEXT("stale until BeginPlay, cm"), TubeMesh->Bounds.GetBox().Max.Y, 1500.0, 1.0);

		Expressway->DispatchBeginPlay();

		const FBox SpanBox = TubeMesh->Bounds.GetBox();
		TestEqual(TEXT("re-placed at BeginPlay, cm"), SpanBox.Max.Y, 2000.0, 1.0);
		TestEqual(TEXT("below the axis, cm"), SpanBox.Min.Y, -2000.0, 1.0);
	});

	It("hides the mesh when the funnel clamp leaves no tube", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 150000.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning);
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh()))
		{
			return;
		}

		TestEqual(TEXT("the math clamps the funnel to half the gates, cm"),
			SKKBExpresswayMath::FunnelCm(Expressway->GetShape()), 100000.0);
		TestFalse(TEXT("mesh hidden"), Expressway->GetTubeMesh()->GetVisibleFlag());
	});

	It("survives both gates at one point", [this]()
	{
		if (!World)
		{
			return;
		}
		ASKKBExpressway* Expressway =
			World->SpawnActorDeferred<ASKKBExpressway>(ASKKBExpressway::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		Expressway->Tuning = MakeTuning();
		Expressway->GateA = FVector(1000.0, 2000.0, 0.0);
		Expressway->GateB = Expressway->GateA;
		Expressway->FinishSpawning(FTransform::Identity);

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		TestEqual(TEXT("gate A"), ExpresswayShape.GateACm, FVector(1000.0, 2000.0, 0.0), 1.0e-3f);
		TestEqual(TEXT("gate B"), ExpresswayShape.GateBCm, FVector(1000.0, 2000.0, 0.0), 1.0e-3f);
		TestFalse(TEXT("gate A finite"), ExpresswayShape.GateACm.ContainsNaN());
		TestFalse(TEXT("gate B finite"), ExpresswayShape.GateBCm.ContainsNaN());
		TestFalse(TEXT("gate radius finite"), FMath::IsNaN(ExpresswayShape.GateRadiusCm));
		TestFalse(TEXT("tube radius finite"), FMath::IsNaN(ExpresswayShape.TubeRadiusCm));
		if (TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh()))
		{
			TestFalse(TEXT("mesh hidden"), Expressway->GetTubeMesh()->GetVisibleFlag());
		}

		const SKKBExpresswayMath::FProbe GateProbe = SKKBExpresswayMath::Probe(ExpresswayShape, ExpresswayShape.GateACm);
		TestFalse(TEXT("probe axis finite"), GateProbe.Axis.ContainsNaN());
		TestFalse(TEXT("probe along finite"), FMath::IsNaN(GateProbe.AlongCm));
		TestFalse(TEXT("probe offset finite"), GateProbe.OffsetCm.ContainsNaN());
	});

	It("reads each expressway's own tuning asset", [this]()
	{
		USKKBExpresswayTuning* NarrowTuning = MakeTuning();
		NarrowTuning->GateRadiusM = 15.f;
		NarrowTuning->TubeRadiusM = 15.f;
		USKKBExpresswayTuning* WideTuning = MakeTuning();
		WideTuning->GateRadiusM = 30.f;
		WideTuning->TubeRadiusM = 20.f;

		ASKKBExpressway* Narrow = SpawnExpressway(FTransform::Identity, NarrowTuning);
		ASKKBExpressway* Wide = SpawnExpressway(FTransform(FVector(0.0, 5000.0, 0.0)), WideTuning);
		if (!TestNotNull(TEXT("narrow expressway"), Narrow) || !TestNotNull(TEXT("wide expressway"), Wide))
		{
			return;
		}

		TestEqual(TEXT("narrow gate radius, cm"), Narrow->GetShape().GateRadiusCm, 1500.0, 1.0e-3);
		TestEqual(TEXT("wide gate radius, cm"), Wide->GetShape().GateRadiusCm, 3000.0, 1.0e-3);
		TestEqual(TEXT("wide tube radius, cm"), Wide->GetShape().TubeRadiusCm, 2000.0, 1.0e-3);
		TestTrue(TEXT("the two shapes differ"), Narrow->GetShape().GateRadiusCm != Wide->GetShape().GateRadiusCm);
	});

	It("ships the shared tuning asset", [this]()
	{
		// The asset itself, read-only here: its values are the designers' to change, so this only checks that it
		// loads as the expected class (review M2: do not compare it to the class defaults).
		USKKBExpresswayTuning* SharedTuning = LoadObject<USKKBExpresswayTuning>(nullptr,
			TEXT("/Game/Expressway/DA_ExpresswayTuning.DA_ExpresswayTuning"));
		if (!TestNotNull(TEXT("DA_ExpresswayTuning (run the expressway asset creation script)"), SharedTuning))
		{
			return;
		}
		TestTrue(TEXT("an asset"), SharedTuning->IsAsset());
		TestTrue(TEXT("a USKKBExpresswayTuning"), SharedTuning->IsA<USKKBExpresswayTuning>());
		TestFalse(TEXT("not transient"), SharedTuning->HasAnyFlags(RF_Transient));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
