#include "Misc/AutomationTest.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expressway/ExpresswayMath.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "Materials/MaterialInterface.h"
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

	/** Spawns with construction deferred, so Tuning and the look are set before OnConstruction places the tube. */
	ASKKBExpressway* SpawnExpressway(const FTransform& Where, USKKBExpresswayTuning* ExpresswayTuning,
		const FVector& GateB = FVector(200000.0, 0.0, 0.0), const float MarkerSpacingM = 150.f,
		const float MarkerSizeM = 8.f)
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
		Expressway->GateB = GateB;
		Expressway->MarkerSpacingM = MarkerSpacingM;
		Expressway->MarkerSizeM = MarkerSizeM;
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

		UStaticMesh* TubeAsset = TubeMesh->GetStaticMesh();
		if (TestNotNull(TEXT("the mesh"), TubeAsset))
		{
			TestEqualSensitive(TEXT("SM_ExpresswayTube"), TubeAsset->GetPathName(),
				FString(TEXT("/Game/Expressway/SM_ExpresswayTube.SM_ExpresswayTube")));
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

	It("sizes the default crash-test marker at eight metres", [this]()
	{
		// The playtest asked for markers twice Task 9's size; the test map's actors do not override it, so they pick
		// this default up from the class.
		const ASKKBExpressway* ClassDefaults = GetDefault<ASKKBExpressway>();
		if (!TestNotNull(TEXT("the class defaults"), ClassDefaults))
		{
			return;
		}
		TestEqual(TEXT("MarkerSizeM default, m"), ClassDefaults->MarkerSizeM, 8.f);
	});

	It("places a crash-test station every 150 m, eight markers each", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 0.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// A 2000 m tube: stations at 150, 300, ..., 1950 m, thirteen of them, four inside and four outside each.
		TestEqual(TEXT("thirteen stations of eight markers"), Expressway->GetMarkerCount(), 104);
	});

	It("counts the marker stations from the first funnel mouth", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 100.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// Funnel 100 m on a 2000 m span: the tube runs from Along 100 to 1900 m, so the stations sit at Along
		// 250, 400, ..., 1750 m, eleven of them.
		TestEqual(TEXT("eleven stations of eight markers"), Expressway->GetMarkerCount(), 88);
	});

	It("turns the markers off when the spacing is below one metre", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 0.f;

		ASKKBExpressway* Zero = SpawnExpressway(
			FTransform::Identity, ExpresswayTuning, FVector(200000.0, 0.0, 0.0), 0.f);
		if (!TestNotNull(TEXT("expressway with a zero spacing"), Zero))
		{
			return;
		}
		TestEqual(TEXT("no markers with a zero spacing"), Zero->GetMarkerCount(), 0);

		// A spacing below a metre is a typo the guard reads as off, not millions of instances.
		ASKKBExpressway* Tiny = SpawnExpressway(
			FTransform::Identity, ExpresswayTuning, FVector(200000.0, 0.0, 0.0), 0.5f);
		if (!TestNotNull(TEXT("expressway with a tiny spacing"), Tiny))
		{
			return;
		}
		TestEqual(TEXT("no markers below one metre of spacing"), Tiny->GetMarkerCount(), 0);
	});

	It("places stations at 150 and 300 m on a 305 m expressway", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 0.f;
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform::Identity, ExpresswayTuning, FVector(30500.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// The Home-Dense lane: a station at 150 m and one at 300 m, but none at 450.
		TestEqual(TEXT("two stations of eight markers"), Expressway->GetMarkerCount(), 16);
	});

	It("places the inner markers clear of the curved wall and its facets", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 0.f;
		// Explicit, not the class defaults: the defaults are pinned only by TuningDefaults.
		ExpresswayTuning->TubeRadiusM = 30.f;
		constexpr float MarkerSizeM = 8.f;
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform(FRotator(0.0, 37.0, 0.0), FVector(1000.0, -2000.0, 500.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, MarkerSizeM);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UInstancedStaticMeshComponent* Markers = Expressway->FindComponentByClass<UInstancedStaticMeshComponent>();
		if (!TestNotNull(TEXT("markers component"), Markers) || !TestTrue(TEXT("markers placed"),
			Expressway->GetMarkerCount() > 0))
		{
			return;
		}

		// The first instance is the inner marker at 0 degrees of the first station and the second is the outer one
		// there. A flat disc bows away from the inside of the wall by its sagitta, and the drawn wall is a 64-gon
		// whose facets sit R*(1 - cos(pi/64)) inside the nominal circle at their centres, so the inner disc is set
		// back by both plus the 5 cm clearance; the outer disc sits 5 cm outside the wall. At R 30 m and an 8 m
		// disc the terms are 26.786 cm and 3.614 cm, so the inner distance is 2,964.600 cm.
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();
		const double RadiusCm = 3000.0;
		const double MarkerRadiusCm = static_cast<double>(MarkerSizeM) * 100.0 * 0.5;
		const double SagittaCm = RadiusCm - FMath::Sqrt(RadiusCm * RadiusCm - MarkerRadiusCm * MarkerRadiusCm);
		TestEqual(TEXT("the disc's sagitta, cm"), SagittaCm, 26.786, 1.0e-2);
		const double FacetSagittaCm = RadiusCm * (1.0 - FMath::Cos(UE_DOUBLE_PI / 64.0));
		TestEqual(TEXT("the facet sagitta, cm"), FacetSagittaCm, 3.614, 1.0e-2);

		FTransform InnerTransform;
		if (!TestTrue(TEXT("inner instance readable"), Markers->GetInstanceTransform(0, InnerTransform, true)))
		{
			return;
		}
		const FVector InnerFromGateA = InnerTransform.GetLocation() - ExpresswayShape.GateACm;
		const FVector InnerFromAxis = InnerFromGateA - Axis * FVector::DotProduct(InnerFromGateA, Axis);
		TestEqual(TEXT("inner marker distance from the axis, cm"), InnerFromAxis.Size(), 2964.600, 1.0e-2);

		FTransform OuterTransform;
		if (!TestTrue(TEXT("outer instance readable"), Markers->GetInstanceTransform(1, OuterTransform, true)))
		{
			return;
		}
		const FVector OuterFromGateA = OuterTransform.GetLocation() - ExpresswayShape.GateACm;
		const FVector OuterFromAxis = OuterFromGateA - Axis * FVector::DotProduct(OuterFromGateA, Axis);
		TestEqual(TEXT("outer marker distance from the axis, cm"), OuterFromAxis.Size(), RadiusCm + 5.0, 1.0e-3);
	});

	It("keeps only the outer markers when a marker outgrows the tube", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 0.f;
		ExpresswayTuning->TubeRadiusM = 30.f;
		// A 70 m disc is wider than the 30 m tube: it has no inside position at all.
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform::Identity, ExpresswayTuning, FVector(200000.0, 0.0, 0.0), 150.f, 70.f);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// The 2000 m tube makes thirteen stations; with the inner markers skipped, only the four outer markers remain.
		TestEqual(TEXT("only the outer markers"), Expressway->GetMarkerCount(), 52);
	});

	It("draws the tube with the new mesh and material and finds the look assets", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ExpresswayTuning->FunnelLengthM = 0.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning);
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestNotNull(TEXT("tube mesh"),
			Expressway->GetTubeMesh()))
		{
			return;
		}

		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		UStaticMesh* TubeAsset = TubeMesh->GetStaticMesh();
		if (TestNotNull(TEXT("the tube mesh asset"), TubeAsset))
		{
			TestEqualSensitive(TEXT("SM_ExpresswayTube"), TubeAsset->GetPathName(),
				FString(TEXT("/Game/Expressway/SM_ExpresswayTube.SM_ExpresswayTube")));
		}
		UMaterialInterface* TubeMaterial = TubeMesh->GetMaterial(0);
		if (TestNotNull(TEXT("the tube material"), TubeMaterial))
		{
			TestEqualSensitive(TEXT("M_ExpresswayTube"), TubeMaterial->GetPathName(),
				FString(TEXT("/Game/Expressway/M_ExpresswayTube.M_ExpresswayTube")));
		}

		TestNotNull(TEXT("SM_ExpresswayTube loads"),
			LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Expressway/SM_ExpresswayTube.SM_ExpresswayTube")));
		TestNotNull(TEXT("M_ExpresswayTube loads"),
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Expressway/M_ExpresswayTube.M_ExpresswayTube")));
		TestNotNull(TEXT("M_ExpresswayMarker loads"),
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Expressway/M_ExpresswayMarker.M_ExpresswayMarker")));
		TestNotNull(TEXT("T_ExpresswayMarker loads"),
			LoadObject<UTexture2D>(nullptr, TEXT("/Game/Expressway/T_ExpresswayMarker.T_ExpresswayMarker")));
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
		TestEqual(TEXT("no markers without a tube"), Expressway->GetMarkerCount(), 0);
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
		TestEqual(TEXT("no markers between one point's gates"), Expressway->GetMarkerCount(), 0);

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
