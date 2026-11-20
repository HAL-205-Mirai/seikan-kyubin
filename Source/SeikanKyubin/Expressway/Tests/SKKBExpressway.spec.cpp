#include "Misc/AutomationTest.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Expressway/ExpresswayLook.h"
#include "Expressway/ExpresswayMath.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "Expressway/Tests/SKKBExpresswayLookDefaults.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Templates/Function.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FExpresswayActorSpec, "SKKB.Expressway.Actor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** The transient tunings this test made; AfterEach discards them. */
	TArray<TObjectPtr<USKKBExpresswayTuning>> TempTunings;

	/** The session's skkb.Expressway.ShowFields value and set-by priority, restored in AfterEach. */
	int32 SavedShowFields = 0;
	EConsoleVariableFlags SavedShowFieldsSetBy = ECVF_SetByConstructor;
	bool bSavedShowFields = false;

	/** The session's skkb.Expressway.ShowDebugLook value and set-by priority, restored in AfterEach. */
	int32 SavedShowDebugLook = 0;
	EConsoleVariableFlags SavedShowDebugLookSetBy = ECVF_SetByConstructor;
	bool bSavedShowDebugLook = false;

	/** A transient tuning that starts at the class defaults. */
	USKKBExpresswayTuning* MakeTuning()
	{
		USKKBExpresswayTuning* ExpresswayTuning = NewObject<USKKBExpresswayTuning>(GetTransientPackage());
		TempTunings.Add(ExpresswayTuning);
		return ExpresswayTuning;
	}

	/**
	 * Spawns with construction deferred, so Tuning, the shape and the look are set before OnConstruction places the
	 * tube. Configure runs after the helper's own assignments and before FinishSpawning, so a test's shape reaches
	 * the construction script.
	 */
	ASKKBExpressway* SpawnExpressway(const FTransform& Where, USKKBExpresswayTuning* ExpresswayTuning,
		const FVector& GateB = FVector(200000.0, 0.0, 0.0), const float MarkerSpacingM = 150.f,
		const float MarkerSizeM = 8.f, TFunction<void(ASKKBExpressway&)> Configure = nullptr)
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
		if (Configure)
		{
			Configure(*Expressway);
		}
		Expressway->FinishSpawning(Where);
		return Expressway;
	}

	/** Every part the debug-look switch controls: the tube, its markers, both gate rings and both funnels. */
	TArray<USceneComponent*> GetDebugLookParts(ASKKBExpressway& Expressway) const
	{
		return {
			Expressway.GetTubeMesh(),
			Expressway.FindComponentByClass<UInstancedStaticMeshComponent>(),
			Expressway.GetGateRing(0),
			Expressway.GetGateRing(1),
			Expressway.GetFunnelMesh(0),
			Expressway.GetFunnelMesh(1),
		};
	}

	/** Every component of the warp gate at gate 0 (A) or 1 (B): its ring, its dish-yaw and its dish-tilt. */
	TArray<USceneComponent*> GetWarpGateParts(ASKKBExpressway& Expressway, const int32 GateIndex) const
	{
		return {
			Expressway.GetWarpGate(GateIndex),
			Expressway.GetWarpGateDishYaw(GateIndex),
			Expressway.GetWarpGateDishTilt(GateIndex),
		};
	}

	/** The real tunnel's parts: its wall and the two funnels. */
	TArray<USceneComponent*> GetTunnelParts(ASKKBExpressway& Expressway) const
	{
		return {
			Expressway.GetTunnelWall(),
			Expressway.GetTunnelFunnel(0),
			Expressway.GetTunnelFunnel(1),
		};
	}

	/**
	 * Checks one tunnel MID's shape parameters: GateACm, AxisDir, SideDir and LengthM from the shape the tunnel was
	 * placed from. The four parameter names and the slide frame live here once, as they do in
	 * SetExpresswayTunnelParameters, so the placement tests cannot drift apart.
	 */
	void TestTunnelMidFollowsShape(UMaterialInstanceDynamic* TunnelMid, const SKKBExpresswayMath::FShape& TunnelShape)
	{
		if (!TestNotNull(TEXT("the tunnel MID"), TunnelMid))
		{
			return;
		}
		FLinearColor Colour;
		if (TestTrue(TEXT("GateACm is readable"),
			TunnelMid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("GateACm")), Colour)))
		{
			TestEqual(TEXT("the MID's GateACm is gate A, cm"), FVector(Colour.R, Colour.G, Colour.B),
				TunnelShape.GateACm, 0.05f);
		}
		const FVector Axis = (TunnelShape.GateBCm - TunnelShape.GateACm).GetSafeNormal();
		FVector SlideUp;
		FVector SlideRight;
		SKKBExpresswayMath::SlideFrame(Axis, SlideUp, SlideRight);
		if (TestTrue(TEXT("AxisDir is readable"),
			TunnelMid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("AxisDir")), Colour)))
		{
			TestEqual(TEXT("the MID's AxisDir is the shape's axis"), FVector(Colour.R, Colour.G, Colour.B), Axis,
				1.0e-5f);
		}
		if (TestTrue(TEXT("SideDir is readable"),
			TunnelMid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("SideDir")), Colour)))
		{
			TestEqual(TEXT("the MID's SideDir is the slide's right"), FVector(Colour.R, Colour.G, Colour.B),
				SlideRight, 1.0e-5f);
		}
		float LengthM = 0.0f;
		if (TestTrue(TEXT("LengthM is readable"),
			TunnelMid->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("LengthM")), LengthM)))
		{
			TestEqual(TEXT("the MID's LengthM is the gate distance"), LengthM,
				static_cast<float>(FVector::Dist(TunnelShape.GateACm, TunnelShape.GateBCm) / 100.0), 1.0e-3f);
		}
	}

END_DEFINE_SPEC(FExpresswayActorSpec)

void FExpresswayActorSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		// skkb.Expressway.ShowFields is process state: remember the session's value and priority (a run in a session
		// with the cvar on must not fail, and must not leave its own priority behind) and start every test at 0.
		if (IConsoleVariable* ShowFields =
			IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Expressway.ShowFields")))
		{
			SavedShowFields = ShowFields->GetInt();
			SavedShowFieldsSetBy = static_cast<EConsoleVariableFlags>(ShowFields->GetFlags() & ECVF_SetByMask);
			bSavedShowFields = true;
			// Normalise the priority to one the test can override: a session that set the cvar from the console
			// (SetByConsole, above SetByCode) would otherwise ignore this baseline and every write the tests make.
			// AfterEach puts the session's value and flags back.
			ShowFields->SetFlags(static_cast<EConsoleVariableFlags>(
				(static_cast<uint32>(ShowFields->GetFlags()) & ~static_cast<uint32>(ECVF_SetByMask))
				| static_cast<uint32>(ECVF_SetByCode)));
			ShowFields->Set(0, ECVF_SetByCode);
		}
		// skkb.Expressway.ShowDebugLook is process state too: same save, priority normalisation and reset, so a
		// session that switched the debug look on neither fails these tests nor loses its value.
		if (IConsoleVariable* ShowDebugLook =
			IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Expressway.ShowDebugLook")))
		{
			SavedShowDebugLook = ShowDebugLook->GetInt();
			SavedShowDebugLookSetBy = static_cast<EConsoleVariableFlags>(
				ShowDebugLook->GetFlags() & ECVF_SetByMask);
			bSavedShowDebugLook = true;
			ShowDebugLook->SetFlags(static_cast<EConsoleVariableFlags>(
				(static_cast<uint32>(ShowDebugLook->GetFlags()) & ~static_cast<uint32>(ECVF_SetByMask))
				| static_cast<uint32>(ECVF_SetByCode)));
			ShowDebugLook->Set(0, ECVF_SetByCode);
		}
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
		// Restore the session's cvar value and priority: lower the priority first, because Set ignores a lower one.
		if (bSavedShowFields)
		{
			if (IConsoleVariable* ShowFields =
				IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Expressway.ShowFields")))
			{
				ShowFields->SetFlags(static_cast<EConsoleVariableFlags>(
					(static_cast<uint32>(ShowFields->GetFlags()) & ~static_cast<uint32>(ECVF_SetByMask))
					| static_cast<uint32>(SavedShowFieldsSetBy)));
				ShowFields->Set(SavedShowFields, SavedShowFieldsSetBy);
			}
			bSavedShowFields = false;
		}
		// Restore skkb.Expressway.ShowDebugLook the same way: lower the priority first, then set the saved value.
		if (bSavedShowDebugLook)
		{
			if (IConsoleVariable* ShowDebugLook =
				IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Expressway.ShowDebugLook")))
			{
				ShowDebugLook->SetFlags(static_cast<EConsoleVariableFlags>(
					(static_cast<uint32>(ShowDebugLook->GetFlags()) & ~static_cast<uint32>(ECVF_SetByMask))
					| static_cast<uint32>(SavedShowDebugLookSetBy)));
				ShowDebugLook->Set(SavedShowDebugLook, SavedShowDebugLookSetBy);
			}
			bSavedShowDebugLook = false;
		}
	});

	It("places this expressway's sizes at the world gates", [this]()
	{
		// Explicit sizes that are not the class defaults: the shape defaults are pinned only by ShapeDefaults.
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();

		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform(FRotator(0.0, 90.0, 0.0), FVector(1000.0, 2000.0, 0.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateRadiusM = 12.f;
				Actor.GateFieldRadiusM = 70.f;
				Actor.FunnelLengthM = 5.f;
				Actor.TubeRadiusM = 18.f;
				Actor.TubeFieldRadiusM = 90.f;
			});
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

		// The shape is the actor's, so it follows the actor's class defaults; only the numbers are pinned, by
		// ShapeDefaults, never by this test.
		const ASKKBExpressway* ShapeDefaults = GetDefault<ASKKBExpressway>();
		if (!TestNotNull(TEXT("the shape defaults"), ShapeDefaults))
		{
			return;
		}
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		TestEqual(TEXT("gate radius, cm"), ExpresswayShape.GateRadiusCm,
			static_cast<double>(ShapeDefaults->GateRadiusM) * 100.0, 1.0e-3);
		TestEqual(TEXT("gate field radius, cm"), ExpresswayShape.GateFieldRadiusCm,
			static_cast<double>(ShapeDefaults->GateFieldRadiusM) * 100.0, 1.0e-3);
		TestEqual(TEXT("funnel length, cm"), ExpresswayShape.FunnelLengthCm,
			static_cast<double>(ShapeDefaults->FunnelLengthM) * 100.0, 1.0e-3);
		TestEqual(TEXT("tube radius, cm"), ExpresswayShape.TubeRadiusCm,
			static_cast<double>(ShapeDefaults->TubeRadiusM) * 100.0, 1.0e-3);
		TestEqual(TEXT("tube field radius, cm"), ExpresswayShape.TubeFieldRadiusCm,
			static_cast<double>(ShapeDefaults->TubeFieldRadiusM) * 100.0, 1.0e-3);
	});

	It("spans the tube from funnel to funnel at the tube radius", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				// Explicit, not the class default: the shape defaults are pinned only by ShapeDefaults.
				Actor.TubeRadiusM = 20.f;
			});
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

	It("re-places the tube from the live shape at BeginPlay", [this]()
	{
		// A playing world, like the level PIE duplicates: construction scripts are skipped there, so only BeginPlay can
		// bring the drawing up to date after a planner edits the actor's shape in the open level.
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		World->InitializeActorsForPlay(FURL());

		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 0.f;
				Actor.TubeRadiusM = 15.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh()))
		{
			return;
		}
		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		TestEqual(TEXT("placed at construction, cm"), TubeMesh->Bounds.GetBox().Max.Y, 1500.0, 1.0);

		Expressway->TubeRadiusM = 20.f;
		TestEqual(TEXT("stale until BeginPlay, cm"), TubeMesh->Bounds.GetBox().Max.Y, 1500.0, 1.0);

		Expressway->DispatchBeginPlay();

		const FBox SpanBox = TubeMesh->Bounds.GetBox();
		TestEqual(TEXT("re-placed at BeginPlay, cm"), SpanBox.Max.Y, 2000.0, 1.0);
		TestEqual(TEXT("below the axis, cm"), SpanBox.Min.Y, -2000.0, 1.0);
	});

	It("pins the debug look start values", [this]()
	{
		// The debug look's crash-test marker numbers and its switches are pinned in the look-defaults table. The
		// playtest asked for markers twice Task 9's size; the test map's actors do not override them, and MarkerSizeM
		// 0 hides the markers (a spacing below 1 m is unreachable in the editor: ClampMin 1).
		const ASKKBExpressway* ClassDefaults = GetDefault<ASKKBExpressway>();
		if (!TestNotNull(TEXT("the class defaults"), ClassDefaults))
		{
			return;
		}
		SKKBExpresswayLookDefaults::TestGroup(*this, ClassDefaults, SKKBExpresswayLookDefaults::EGroup::DebugLook);
	});

	It("places a crash-test station every 150 m, eight markers each", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 0.f;
				// Explicit: the inside markers need a tube wider than the 8 m disc.
				Actor.TubeRadiusM = 30.f;
			});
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
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				// Explicit: the inside markers need a tube wider than the 8 m disc.
				Actor.TubeRadiusM = 30.f;
			});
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
		auto SetNoFunnel = [](ASKKBExpressway& Actor)
		{
			Actor.FunnelLengthM = 0.f;
		};

		ASKKBExpressway* Zero = SpawnExpressway(
			FTransform::Identity, ExpresswayTuning, FVector(200000.0, 0.0, 0.0), 0.f, 8.f, SetNoFunnel);
		if (!TestNotNull(TEXT("expressway with a zero spacing"), Zero))
		{
			return;
		}
		TestEqual(TEXT("no markers with a zero spacing"), Zero->GetMarkerCount(), 0);

		// A spacing below a metre is a typo the guard reads as off, not millions of instances.
		ASKKBExpressway* Tiny = SpawnExpressway(
			FTransform::Identity, ExpresswayTuning, FVector(200000.0, 0.0, 0.0), 0.5f, 8.f, SetNoFunnel);
		if (!TestNotNull(TEXT("expressway with a tiny spacing"), Tiny))
		{
			return;
		}
		TestEqual(TEXT("no markers below one metre of spacing"), Tiny->GetMarkerCount(), 0);
	});

	It("places stations at 150 and 300 m on a 305 m expressway", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform::Identity, ExpresswayTuning, FVector(30500.0, 0.0, 0.0), 150.f, 8.f,
			[](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 0.f;
				// Explicit: the inside markers need a tube wider than the 8 m disc.
				Actor.TubeRadiusM = 30.f;
			});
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
		constexpr float MarkerSizeM = 8.f;
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform(FRotator(0.0, 37.0, 0.0), FVector(1000.0, -2000.0, 500.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, MarkerSizeM, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 0.f;
				// Explicit, not the class defaults: the shape defaults are pinned only by ShapeDefaults.
				Actor.TubeRadiusM = 30.f;
			});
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
		// A 70 m disc is wider than the 30 m tube: it has no inside position at all.
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform::Identity, ExpresswayTuning, FVector(200000.0, 0.0, 0.0), 150.f, 70.f,
			[](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 0.f;
				Actor.TubeRadiusM = 30.f;
			});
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
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 0.f;
			});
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

		// The gate ring and the two field assets are the new look defaults; the components pick them up.
		UStaticMeshComponent* GateRing = Expressway->GetGateRing(0);
		if (TestNotNull(TEXT("gate ring"), GateRing))
		{
			UStaticMesh* RingAsset = GateRing->GetStaticMesh();
			if (TestNotNull(TEXT("the gate ring mesh asset"), RingAsset))
			{
				TestEqualSensitive(TEXT("SM_ExpresswayGateRing"), RingAsset->GetPathName(),
					FString(TEXT("/Game/Expressway/SM_ExpresswayGateRing.SM_ExpresswayGateRing")));
			}
			UMaterialInterface* GateMaterial = GateRing->GetMaterial(0);
			if (TestNotNull(TEXT("the gate material"), GateMaterial))
			{
				TestEqualSensitive(TEXT("M_ExpresswayGate"), GateMaterial->GetPathName(),
					FString(TEXT("/Game/Expressway/M_ExpresswayGate.M_ExpresswayGate")));
			}
		}
		UStaticMeshComponent* GateField = Expressway->GetGateFieldSphere(0);
		if (TestNotNull(TEXT("gate field shell"), GateField))
		{
			UMaterialInterface* FieldMaterial = GateField->GetMaterial(0);
			if (TestNotNull(TEXT("the field material"), FieldMaterial))
			{
				TestEqualSensitive(TEXT("M_ExpresswayField"), FieldMaterial->GetPathName(),
					FString(TEXT("/Game/Expressway/M_ExpresswayField.M_ExpresswayField")));
			}
		}
		// The funnels draw the tube's material, so both sides of the cone read white outside and grey inside.
		UProceduralMeshComponent* Funnel = Expressway->GetFunnelMesh(0);
		if (TestNotNull(TEXT("funnel mesh"), Funnel) && TestNotNull(TEXT("the funnel material"), Funnel->GetMaterial(0)))
		{
			TestEqualSensitive(TEXT("M_ExpresswayTube on the funnel"), Funnel->GetMaterial(0)->GetPathName(),
				FString(TEXT("/Game/Expressway/M_ExpresswayTube.M_ExpresswayTube")));
		}

		TestNotNull(TEXT("SM_ExpresswayTube loads"),
			LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Expressway/SM_ExpresswayTube.SM_ExpresswayTube")));
		TestNotNull(TEXT("SM_ExpresswayGateRing loads"),
			LoadObject<UStaticMesh>(nullptr,
				TEXT("/Game/Expressway/SM_ExpresswayGateRing.SM_ExpresswayGateRing")));
		TestNotNull(TEXT("M_ExpresswayTube loads"),
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Expressway/M_ExpresswayTube.M_ExpresswayTube")));
		TestNotNull(TEXT("M_ExpresswayMarker loads"),
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Expressway/M_ExpresswayMarker.M_ExpresswayMarker")));
		TestNotNull(TEXT("M_ExpresswayGate loads"),
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Expressway/M_ExpresswayGate.M_ExpresswayGate")));
		TestNotNull(TEXT("M_ExpresswayField loads"),
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Expressway/M_ExpresswayField.M_ExpresswayField")));
		TestNotNull(TEXT("T_ExpresswayMarker loads"),
			LoadObject<UTexture2D>(nullptr, TEXT("/Game/Expressway/T_ExpresswayMarker.T_ExpresswayMarker")));
	});

	It("draws the tube field with the tube's mesh asset", [this]()
	{
		// The gravity range's tube cylinder is the same open cylinder as the tube: a planner who swaps TubeMeshAsset
		// must see both follow, or the field shell would keep the constructor's mesh.
		UStaticMesh* const SwappedMesh =
			LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (!TestNotNull(TEXT("the engine cylinder"), SwappedMesh))
		{
			return;
		}
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [SwappedMesh](ASKKBExpressway& Actor)
			{
				Actor.TubeMeshAsset = SwappedMesh;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		UStaticMeshComponent* TubeFieldCylinder = Expressway->GetTubeFieldCylinder();
		if (!TestNotNull(TEXT("tube mesh"), TubeMesh) || !TestNotNull(TEXT("tube field cylinder"), TubeFieldCylinder))
		{
			return;
		}
		if (UStaticMesh* const TubeAsset = TubeMesh->GetStaticMesh())
		{
			TestEqualSensitive(TEXT("the tube follows TubeMeshAsset"), TubeAsset->GetPathName(),
				FString(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		}
		if (UStaticMesh* const FieldAsset = TubeFieldCylinder->GetStaticMesh())
		{
			TestEqualSensitive(TEXT("the tube field cylinder follows TubeMeshAsset"), FieldAsset->GetPathName(),
				FString(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		}
		else
		{
			TestTrue(TEXT("the tube field cylinder has a mesh"), false);
		}
	});

	It("flags the crash-test marker material for instanced static meshes", [this]()
	{
		// The markers are drawn by the actor's UInstancedStaticMeshComponent, so its material needs the usage flag;
		// without it a packaged game falls back to the default material and the editor logs a Map Check warning.
		const ASKKBExpressway* const ClassDefaults = GetDefault<ASKKBExpressway>();
		if (!TestNotNull(TEXT("the expressway class defaults"), ClassDefaults))
		{
			return;
		}
		UMaterialInterface* const MarkerMaterial = ClassDefaults->MarkerMaterial.Get();
		if (!TestNotNull(TEXT("the default marker material"), MarkerMaterial))
		{
			return;
		}
		const UMaterial* const BaseMaterial = MarkerMaterial->GetMaterial();
		if (!TestNotNull(TEXT("M_ExpresswayMarker's base material"), BaseMaterial))
		{
			return;
		}
		TestTrue(TEXT("M_ExpresswayMarker has bUsedWithInstancedStaticMeshes"),
			BaseMaterial->bUsedWithInstancedStaticMeshes);
	});

	It("hides the mesh when the funnel clamp leaves no tube", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 150000.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh()))
		{
			return;
		}

		TestEqual(TEXT("the math clamps the funnel to half the gates, cm"),
			SKKBExpresswayMath::FunnelCm(Expressway->GetShape()), 100000.0);
		TestFalse(TEXT("mesh hidden"), Expressway->GetTubeMesh()->GetVisibleFlag());
		TestEqual(TEXT("no markers without a tube"), Expressway->GetMarkerCount(), 0);
	});

	It("places a ring at each gate, facing along the axis", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform(FRotator(0.0, 90.0, 0.0), FVector(1000.0, 2000.0, 0.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 0.f;
				// Explicit, not the class defaults: the shape defaults are pinned only by ShapeDefaults.
				Actor.GateRadiusM = 30.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* RingA = Expressway->GetGateRing(0);
		UStaticMeshComponent* RingB = Expressway->GetGateRing(1);
		if (!TestNotNull(TEXT("ring A"), RingA) || !TestNotNull(TEXT("ring B"), RingB))
		{
			return;
		}

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		TestTrue(TEXT("ring A visible"), RingA->GetVisibleFlag());
		TestTrue(TEXT("ring B visible"), RingB->GetVisibleFlag());

		// The torus asset's major radius is 50 cm, so a 30 m gate is a world scale of 60 on all axes.
		TestEqual(TEXT("ring A at gate A, cm"), RingA->GetComponentTransform().GetLocation(),
			ExpresswayShape.GateACm, 1.0e-3f);
		TestEqual(TEXT("ring B at gate B, cm"), RingB->GetComponentTransform().GetLocation(),
			ExpresswayShape.GateBCm, 1.0e-3f);
		TestEqual(TEXT("ring A world scale"), RingA->GetComponentTransform().GetScale3D(), FVector(60.0), 1.0e-3f);
		TestEqual(TEXT("ring B world scale"), RingB->GetComponentTransform().GetScale3D(), FVector(60.0), 1.0e-3f);

		// The ring's hole faces along the expressway, so its local Z is the axis.
		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();
		TestEqual(TEXT("ring A faces along the axis"), RingA->GetComponentTransform().GetUnitAxis(EAxis::Z),
			Axis, 1.0e-3f);
		TestEqual(TEXT("ring B faces along the axis"), RingB->GetComponentTransform().GetUnitAxis(EAxis::Z),
			Axis, 1.0e-3f);
	});

	It("hides the rings when the gate radius is zero", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateRadiusM = 0.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* RingA = Expressway->GetGateRing(0);
		UStaticMeshComponent* RingB = Expressway->GetGateRing(1);
		if (!TestNotNull(TEXT("ring A"), RingA) || !TestNotNull(TEXT("ring B"), RingB))
		{
			return;
		}
		TestFalse(TEXT("ring A hidden"), RingA->GetVisibleFlag());
		TestFalse(TEXT("ring B hidden"), RingB->GetVisibleFlag());
	});

	It("draws no funnel without a funnel length", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 0.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* Funnel = Expressway->GetFunnelMesh(GateIndex);
			if (!TestNotNull(TEXT("funnel mesh"), Funnel))
			{
				return;
			}
			TestEqual(TEXT("no funnel section"), Funnel->GetNumSections(), 0);
			TestFalse(TEXT("funnel hidden"), Funnel->GetVisibleFlag());
		}
	});

	It("draws each funnel from the gate radius to the tube radius", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				// Explicit: the shape defaults are pinned only by ShapeDefaults.
				Actor.FunnelLengthM = 100.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();
		const double GateDistanceCm = FVector::Dist(ExpresswayShape.GateACm, ExpresswayShape.GateBCm);
		TestEqual(TEXT("the math's funnel length, cm"), SKKBExpresswayMath::FunnelCm(ExpresswayShape), 10000.0,
			1.0e-3);

		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* Funnel = Expressway->GetFunnelMesh(GateIndex);
			if (!TestNotNull(TEXT("funnel mesh"), Funnel) || !TestEqual(TEXT("one funnel section"),
				Funnel->GetNumSections(), 1))
			{
				return;
			}
			TestTrue(TEXT("funnel visible"), Funnel->GetVisibleFlag());
			FProcMeshSection* Section = Funnel->GetProcMeshSection(0);
			if (!TestNotNull(TEXT("the funnel section"), Section))
			{
				return;
			}
			// 64 columns of a gate and a mouth vertex; two triangles per segment, no caps.
			TestEqual(TEXT("funnel vertices"), Section->ProcVertexBuffer.Num(), 128);
			TestEqual(TEXT("funnel indices"), Section->ProcIndexBuffer.Num(), 64 * 6);

			// The gate end is local z = 0 and the mouth local z = the funnel length. Both funnels are built along
			// local +Z and placed with that axis toward the other gate, so a mouth of funnel B is at Along L - f.
			const FTransform FunnelTransform = Funnel->GetComponentTransform();
			double GateEndRadiusCm = 0.0;
			double MouthRadiusCm = 0.0;
			double NearAlongCm = TNumericLimits<double>::Max();
			double FarAlongCm = -TNumericLimits<double>::Max();
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				const FVector WorldCm = FunnelTransform.TransformPosition(Vertex.Position);
				const FVector FromGateA = WorldCm - ExpresswayShape.GateACm;
				const double AlongCm = FVector::DotProduct(FromGateA, Axis);
				const double RadiusCm = (FromGateA - Axis * AlongCm).Size();
				NearAlongCm = FMath::Min(NearAlongCm, AlongCm);
				FarAlongCm = FMath::Max(FarAlongCm, AlongCm);
				TestFalse(TEXT("no NaN in a funnel vertex"), WorldCm.ContainsNaN());
				// The normals point out of the funnel's surface, so their radial part points away from the axis.
				TestTrue(TEXT("the funnel normal points outward"),
					FVector::DotProduct(Vertex.Normal, FVector(Vertex.Position.X, Vertex.Position.Y, 0.0)) > 0.0);
				if (FMath::Abs(Vertex.Position.Z) < 1.0e-6)
				{
					GateEndRadiusCm = FMath::Max(GateEndRadiusCm, RadiusCm);
				}
				else if (FMath::Abs(Vertex.Position.Z - 10000.0) < 1.0e-6)
				{
					MouthRadiusCm = FMath::Max(MouthRadiusCm, RadiusCm);
				}
				else
				{
					TestTrue(TEXT("a funnel ring is at its gate or its mouth"), false);
				}
			}

			// Funnel A spans Along 0-100 m; funnel B spans Along 1900-2000 m.
			const double ExpectedNearAlongCm = GateIndex == 0 ? 0.0 : GateDistanceCm - 10000.0;
			const double ExpectedFarAlongCm = GateIndex == 0 ? 10000.0 : GateDistanceCm;
			TestEqual(TEXT("the funnel's near edge, cm"), NearAlongCm, ExpectedNearAlongCm, 1.0);
			TestEqual(TEXT("the funnel's far edge, cm"), FarAlongCm, ExpectedFarAlongCm, 1.0);

			// The gate end is the widest ring at 40 m; the mouth is at the tube's 30 m.
			TestEqual(TEXT("the gate end's radius, cm"), GateEndRadiusCm, 4000.0, 1.0);
			TestEqual(TEXT("the mouth's radius, cm"), MouthRadiusCm, 3000.0, 1.0);

			const FBox Bounds = Funnel->Bounds.GetBox();
			TestEqual(TEXT("the funnel bounds' near edge, cm"), Bounds.Min.X, ExpectedNearAlongCm, 1.0);
			TestEqual(TEXT("the funnel bounds' far edge, cm"), Bounds.Max.X, ExpectedFarAlongCm, 1.0);
			TestEqual(TEXT("the bounds' widest radius, cm"), Bounds.Max.Y, 4000.0, 1.0);
			TestEqual(TEXT("the bounds below the axis, cm"), Bounds.Min.Y, -4000.0, 1.0);
		}
	});

	It("clamps a funnel longer than half the expressway", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 150000.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		TestEqual(TEXT("the math clamps the funnel to half the gates, cm"),
			SKKBExpresswayMath::FunnelCm(ExpresswayShape), 100000.0, 1.0e-3);

		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* Funnel = Expressway->GetFunnelMesh(GateIndex);
			if (!TestNotNull(TEXT("funnel mesh"), Funnel) || !TestEqual(TEXT("one clamped funnel section"),
				Funnel->GetNumSections(), 1))
			{
				return;
			}
			FProcMeshSection* Section = Funnel->GetProcMeshSection(0);
			if (!TestNotNull(TEXT("the funnel section"), Section))
			{
				return;
			}
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				TestFalse(TEXT("no NaN in a clamped funnel vertex"), Vertex.Position.ContainsNaN());
				TestFalse(TEXT("no NaN in a clamped funnel normal"), Vertex.Normal.ContainsNaN());
				TestTrue(TEXT("the clamped funnel stays within the expressway"),
					Vertex.Position.Z >= -1.0e-6 && Vertex.Position.Z <= 100000.0 + 1.0e-6);
			}
		}
	});

	It("shows the gravity-range shells when switched on", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
				Actor.GateFieldRadiusM = 80.f;
				Actor.TubeFieldRadiusM = 60.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		UStaticMeshComponent* GateFieldA = Expressway->GetGateFieldSphere(0);
		UStaticMeshComponent* GateFieldB = Expressway->GetGateFieldSphere(1);
		UStaticMeshComponent* TubeFieldCylinder = Expressway->GetTubeFieldCylinder();
		UStaticMeshComponent* TubeFieldEndA = Expressway->GetTubeFieldEndSphere(0);
		UStaticMeshComponent* TubeFieldEndB = Expressway->GetTubeFieldEndSphere(1);
		if (!TestNotNull(TEXT("gate field A"), GateFieldA) || !TestNotNull(TEXT("gate field B"), GateFieldB)
			|| !TestNotNull(TEXT("tube field cylinder"), TubeFieldCylinder)
			|| !TestNotNull(TEXT("tube field end A"), TubeFieldEndA)
			|| !TestNotNull(TEXT("tube field end B"), TubeFieldEndB))
		{
			return;
		}

		TestFalse(TEXT("the switch starts off"), Expressway->bShowGravityRange);
		for (UStaticMeshComponent* Shell : { GateFieldA, GateFieldB, TubeFieldCylinder, TubeFieldEndA, TubeFieldEndB })
		{
			TestFalse(TEXT("the shells start hidden"), Shell->GetVisibleFlag());
		}

		Expressway->SetShowGravityRange(true);
		TestTrue(TEXT("the property follows the call"), Expressway->bShowGravityRange);
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();

		// The engine sphere is 100 cm across, so an 80 m gate field is a world scale of 160.
		TestTrue(TEXT("gate field A visible"), GateFieldA->GetVisibleFlag());
		TestTrue(TEXT("gate field B visible"), GateFieldB->GetVisibleFlag());
		TestEqual(TEXT("gate field A at gate A, cm"), GateFieldA->GetComponentTransform().GetLocation(),
			ExpresswayShape.GateACm, 1.0e-3f);
		TestEqual(TEXT("gate field B at gate B, cm"), GateFieldB->GetComponentTransform().GetLocation(),
			ExpresswayShape.GateBCm, 1.0e-3f);
		TestEqual(TEXT("gate field A scale"), GateFieldA->GetComponentTransform().GetScale3D(), FVector(160.0),
			1.0e-3f);

		// The tube field's cylinder runs from the first mouth (Along 100 m) to the second (1900 m); the tube mesh
		// is 100 cm across and 100 cm tall, so a 60 m field is a 120 scale and the 1800 m span a 1800 scale.
		TestTrue(TEXT("tube field cylinder visible"), TubeFieldCylinder->GetVisibleFlag());
		const FVector CylinderCentreCm = ExpresswayShape.GateACm
			+ (ExpresswayShape.GateBCm - ExpresswayShape.GateACm) * 0.5;
		TestEqual(TEXT("tube field cylinder centre, cm"), TubeFieldCylinder->GetComponentTransform().GetLocation(),
			CylinderCentreCm, 1.0e-3f);
		TestEqual(TEXT("tube field cylinder scale"), TubeFieldCylinder->GetComponentTransform().GetScale3D(),
			FVector(120.0, 120.0, 1800.0), 1.0e-3f);
		TestEqual(TEXT("tube field cylinder faces along the axis"),
			TubeFieldCylinder->GetComponentTransform().GetUnitAxis(EAxis::Z), Axis, 1.0e-3f);

		TestTrue(TEXT("tube field end A visible"), TubeFieldEndA->GetVisibleFlag());
		TestTrue(TEXT("tube field end B visible"), TubeFieldEndB->GetVisibleFlag());
		TestEqual(TEXT("tube field end A at Along 100 m, cm"), TubeFieldEndA->GetComponentTransform().GetLocation(),
			ExpresswayShape.GateACm + Axis * 10000.0, 1.0e-3f);
		TestEqual(TEXT("tube field end B at Along 1900 m, cm"), TubeFieldEndB->GetComponentTransform().GetLocation(),
			ExpresswayShape.GateBCm - Axis * 10000.0, 1.0e-3f);
		TestEqual(TEXT("tube field end A scale"), TubeFieldEndA->GetComponentTransform().GetScale3D(),
			FVector(120.0), 1.0e-3f);

		Expressway->SetShowGravityRange(false);
		TestFalse(TEXT("the property follows the second call"), Expressway->bShowGravityRange);
		for (UStaticMeshComponent* Shell : { GateFieldA, GateFieldB, TubeFieldCylinder, TubeFieldEndA, TubeFieldEndB })
		{
			TestFalse(TEXT("the shells hide again"), Shell->GetVisibleFlag());
		}
	});

	It("shows the gravity-range shells from skkb.Expressway.ShowFields", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
				Actor.GateFieldRadiusM = 80.f;
				Actor.TubeFieldRadiusM = 60.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		IConsoleVariable* ShowFields =
			IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Expressway.ShowFields"));
		if (!TestNotNull(TEXT("skkb.Expressway.ShowFields"), ShowFields))
		{
			return;
		}
		// The cvar is not a cheat: it exists in every build. The spec saved the session's value and priority in
		// BeforeEach, starts every test at 0, and AfterEach restores both (so a session that set the cvar to 1 neither
		// fails this test nor loses its value).
		TestEqual(TEXT("the test's baseline is 0"), ShowFields->GetInt(), 0);
		TestFalse(TEXT("the actor property is off"), Expressway->bShowGravityRange);
		TestFalse(TEXT("the shells start hidden"),
			Expressway->GetGateFieldSphere(0)->GetVisibleFlag());

		ShowFields->Set(1, ECVF_SetByCode);
		Expressway->Tick(0.f);
		TestTrue(TEXT("the cvar shows the shells"), Expressway->GetGateFieldSphere(0)->GetVisibleFlag());
		TestTrue(TEXT("the cvar shows the tube field"), Expressway->GetTubeFieldCylinder()->GetVisibleFlag());

		ShowFields->Set(0, ECVF_SetByCode);
		Expressway->Tick(0.f);
		TestFalse(TEXT("the cvar hides the shells"), Expressway->GetGateFieldSphere(0)->GetVisibleFlag());
		TestFalse(TEXT("the cvar hides the tube field"), Expressway->GetTubeFieldCylinder()->GetVisibleFlag());
	});

	It("sizes the gravity-range shells to the range the math pulls from", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
				// Both fields are smaller than the radius they wrap. ExpresswayMathFieldDepth reads depth 1 out to
				// that radius when the field is smaller, so the shells must reach the radius, not the field's value.
				Actor.GateFieldRadiusM = 10.f;
				Actor.TubeFieldRadiusM = 10.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		Expressway->SetShowGravityRange(true);

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();

		// 35 m beyond gate A, outside the corridor: the math pulls from there because the gate radius is 40 m.
		const FVector GatePointCm = ExpresswayShape.GateACm - Axis * 3500.0;
		const SKKBExpresswayMath::FProbe GateProbe = SKKBExpresswayMath::Probe(ExpresswayShape, GatePointCm);
		TestFalse(TEXT("the 35 m point is outside the corridor"), GateProbe.bInCorridor);
		TestTrue(TEXT("the math pulls from 35 m beyond the gate"), GateProbe.bInField);
		TestEqual(TEXT("the math's depth at 35 m is full"), GateProbe.Depth, 1.0, 1.0e-9);
		UStaticMeshComponent* GateField = Expressway->GetGateFieldSphere(0);
		if (TestNotNull(TEXT("gate field shell"), GateField))
		{
			TestTrue(TEXT("the gate shell is visible"), GateField->GetVisibleFlag());
			// The engine sphere is 100 cm across: the gate radius's 40 m is a world scale of 80.
			TestEqual(TEXT("the gate shell is the gate radius, not the field radius"),
				GateField->GetComponentTransform().GetScale3D(), FVector(80.0), 1.0e-3f);
		}

		// 25 m beside the tube's middle: the math's capsule depth is 1 out to the 30 m tube radius.
		const FVector Reference = FMath::Abs(Axis.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
		const FVector Side = FVector::CrossProduct(Axis, Reference).GetSafeNormal();
		const FVector TubePointCm = ExpresswayShape.GateACm + Axis * 100000.0 + Side * 2500.0;
		const SKKBExpresswayMath::FProbe TubeProbe = SKKBExpresswayMath::Probe(ExpresswayShape, TubePointCm);
		TestEqual(TEXT("the math's depth 25 m beside the tube is full"), TubeProbe.Depth, 1.0, 1.0e-9);
		UStaticMeshComponent* TubeFieldCylinder = Expressway->GetTubeFieldCylinder();
		UStaticMeshComponent* TubeFieldEndA = Expressway->GetTubeFieldEndSphere(0);
		if (TestNotNull(TEXT("tube field cylinder"), TubeFieldCylinder)
			&& TestNotNull(TEXT("tube field end A"), TubeFieldEndA))
		{
			// The tube mesh is 100 cm across: the tube radius's 30 m is a world scale of 60.
			TestEqual(TEXT("the tube field cylinder is the tube radius, not the field radius"),
				TubeFieldCylinder->GetComponentTransform().GetScale3D(), FVector(60.0, 60.0, 1800.0), 1.0e-3f);
			TestEqual(TEXT("the tube field's end sphere is the tube radius, not the field radius"),
				TubeFieldEndA->GetComponentTransform().GetScale3D(), FVector(60.0), 1.0e-3f);
		}

		// A zero field still has the math's full-strength region out to the gate and tube radii, so its shells must
		// be shown rather than dropped from the mask.
		USKKBExpresswayTuning* ZeroFieldTuning = MakeTuning();
		ASKKBExpressway* ZeroField = SpawnExpressway(FTransform(FVector(0.0, 5000.0, 0.0)), ZeroFieldTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
				Actor.GateFieldRadiusM = 0.f;
				Actor.TubeFieldRadiusM = 0.f;
			});
		if (!TestNotNull(TEXT("zero-field expressway"), ZeroField))
		{
			return;
		}
		ZeroField->SetShowGravityRange(true);
		const SKKBExpresswayMath::FShape ZeroShape = ZeroField->GetShape();
		const FVector ZeroAxis = (ZeroShape.GateBCm - ZeroShape.GateACm).GetSafeNormal();
		TestTrue(TEXT("the math still pulls 35 m beyond a zero field's gate"),
			SKKBExpresswayMath::Probe(ZeroShape, ZeroShape.GateACm - ZeroAxis * 3500.0).bInField);
		UStaticMeshComponent* ZeroGateField = ZeroField->GetGateFieldSphere(0);
		UStaticMeshComponent* ZeroCylinder = ZeroField->GetTubeFieldCylinder();
		if (TestNotNull(TEXT("zero-field gate shell"), ZeroGateField)
			&& TestNotNull(TEXT("zero-field tube cylinder"), ZeroCylinder))
		{
			TestTrue(TEXT("a zero field's gate shell is visible"), ZeroGateField->GetVisibleFlag());
			TestEqual(TEXT("a zero field's gate shell is the gate radius"),
				ZeroGateField->GetComponentTransform().GetScale3D(), FVector(80.0), 1.0e-3f);
			TestTrue(TEXT("a zero field's tube cylinder is visible"), ZeroCylinder->GetVisibleFlag());
			TestEqual(TEXT("a zero field's tube cylinder is the tube radius"),
				ZeroCylinder->GetComponentTransform().GetScale3D(), FVector(60.0, 60.0, 1800.0), 1.0e-3f);
		}
	});

	It("hides the debug look in play by default", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 50.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		for (USceneComponent* Part : GetDebugLookParts(*Expressway))
		{
			if (!TestNotNull(TEXT("a debug look part"), Part))
			{
				return;
			}
			// The flag keeps meaning "this part has something to draw"; the game hides the part with bHiddenInGame.
			TestTrue(TEXT("the part has something to draw"), Part->GetVisibleFlag());
			TestTrue(TEXT("the part is hidden in game by default"), Part->bHiddenInGame);
		}
	});

	It("shows the debug look in play from bShowDebugLookInGame", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 50.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const TArray<USceneComponent*> Parts = GetDebugLookParts(*Expressway);
		for (USceneComponent* Part : Parts)
		{
			if (!TestNotNull(TEXT("a debug look part"), Part))
			{
				return;
			}
		}

		Expressway->SetShowDebugLookInGame(true);
		TestTrue(TEXT("the property follows the call"), Expressway->bShowDebugLookInGame);
		for (USceneComponent* Part : Parts)
		{
			TestFalse(TEXT("the part shows in game"), Part->bHiddenInGame);
		}

		Expressway->SetShowDebugLookInGame(false);
		TestFalse(TEXT("the property follows the second call"), Expressway->bShowDebugLookInGame);
		for (USceneComponent* Part : Parts)
		{
			TestTrue(TEXT("the part hides in game again"), Part->bHiddenInGame);
		}
	});

	It("shows the debug look in play from skkb.Expressway.ShowDebugLook", [this]()
	{
		IConsoleVariable* ShowDebugLook =
			IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Expressway.ShowDebugLook"));
		if (!TestNotNull(TEXT("skkb.Expressway.ShowDebugLook"), ShowDebugLook))
		{
			return;
		}
		// The cvar is not a cheat: it exists in every build. The spec saved the session's value and priority in
		// BeforeEach, starts every test at 0, and AfterEach restores both (so a session that set the cvar to 1 neither
		// fails this test nor loses its value).
		TestEqual(TEXT("the test's baseline is 0"), ShowDebugLook->GetInt(), 0);

		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 50.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const TArray<USceneComponent*> Parts = GetDebugLookParts(*Expressway);
		for (USceneComponent* Part : Parts)
		{
			if (!TestNotNull(TEXT("a debug look part"), Part))
			{
				return;
			}
			TestTrue(TEXT("the part starts hidden in game"), Part->bHiddenInGame);
		}

		ShowDebugLook->Set(1, ECVF_SetByCode);
		Expressway->Tick(0.016f);
		for (USceneComponent* Part : Parts)
		{
			TestFalse(TEXT("the cvar shows the part in game"), Part->bHiddenInGame);
		}

		ShowDebugLook->Set(0, ECVF_SetByCode);
		Expressway->Tick(0.016f);
		for (USceneComponent* Part : Parts)
		{
			TestTrue(TEXT("the cvar hides the part in game"), Part->bHiddenInGame);
		}
	});

#if WITH_EDITOR
	It("keeps the debug look in the editor unless bShowDebugLookInEditor is off", [this]()
	{
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), EditorWorld))
		{
			return;
		}
		// Deferred, so the funnel length reaches the construction script that places the look.
		ASKKBExpressway* Expressway =
			EditorWorld->SpawnActorDeferred<ASKKBExpressway>(ASKKBExpressway::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("editor-world expressway"), Expressway))
		{
			EditorWorld->DestroyWorld(false);
			return;
		}
		Expressway->FunnelLengthM = 100.f;
		Expressway->FinishSpawning(FTransform::Identity);
		if (!TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh())
			|| !TestNotNull(TEXT("gate ring"), Expressway->GetGateRing(0))
			|| !TestNotNull(TEXT("funnel mesh"), Expressway->GetFunnelMesh(0))
			|| !TestNotNull(TEXT("warp gate ring"), Expressway->GetWarpGate(0))
			|| !TestNotNull(TEXT("tunnel wall"), Expressway->GetTunnelWall()))
		{
			EditorWorld->DestroyWorld(false);
			return;
		}
		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		UStaticMeshComponent* GateRing = Expressway->GetGateRing(0);
		UProceduralMeshComponent* Funnel = Expressway->GetFunnelMesh(0);

		// A non-game world draws the debug look unless the actor's editor switch turns it off.
		TestTrue(TEXT("the tube draws in the editor"), TubeMesh->GetVisibleFlag());
		TestTrue(TEXT("the gate ring draws in the editor"), GateRing->GetVisibleFlag());
		TestTrue(TEXT("the funnel draws in the editor"), Funnel->GetVisibleFlag());

		Expressway->bShowDebugLookInEditor = false;
		Expressway->RerunConstructionScripts();
		TestFalse(TEXT("the editor switch hides the tube"), TubeMesh->GetVisibleFlag());
		TestFalse(TEXT("the editor switch hides the gate ring"), GateRing->GetVisibleFlag());
		TestFalse(TEXT("the editor switch hides the funnel"), Funnel->GetVisibleFlag());
		// The editor switch is the debug look's; the real look keeps drawing.
		TestTrue(TEXT("the editor switch leaves the warp gate alone"), Expressway->GetWarpGate(0)->GetVisibleFlag());
		TestTrue(TEXT("the editor switch leaves the tunnel wall alone"), Expressway->GetTunnelWall()->GetVisibleFlag());

		// False -> true must come back on the next placement; nothing may latch the flag off.
		Expressway->bShowDebugLookInEditor = true;
		Expressway->RerunConstructionScripts();
		TestTrue(TEXT("the tube comes back"), TubeMesh->GetVisibleFlag());
		TestTrue(TEXT("the gate ring comes back"), GateRing->GetVisibleFlag());
		TestTrue(TEXT("the funnel comes back"), Funnel->GetVisibleFlag());

		EditorWorld->DestroyWorld(false);
	});

	It("ignores the debug-look cvar in editor worlds", [this]()
	{
		// The cvar is session state. In an editor world only the actor's own flag decides, so a level saved during a
		// session that switched the debug look on does not store bHiddenInGame = false on its parts.
		IConsoleVariable* ShowDebugLook =
			IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Expressway.ShowDebugLook"));
		if (!TestNotNull(TEXT("skkb.Expressway.ShowDebugLook"), ShowDebugLook))
		{
			return;
		}
		ShowDebugLook->Set(1, ECVF_SetByCode);

		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), EditorWorld))
		{
			return;
		}
		ASKKBExpressway* Expressway =
			EditorWorld->SpawnActor<ASKKBExpressway>(ASKKBExpressway::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("editor-world expressway"), Expressway)
			|| !TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh()))
		{
			EditorWorld->DestroyWorld(false);
			return;
		}
		TestFalse(TEXT("the actor's in-game switch is off"), Expressway->bShowDebugLookInGame);
		TestTrue(TEXT("the cvar does not reach an editor world's level data"),
			Expressway->GetTubeMesh()->bHiddenInGame);

		// The actor's own switch still computes the value the level stores.
		Expressway->bShowDebugLookInGame = true;
		Expressway->RerunConstructionScripts();
		TestFalse(TEXT("the actor's switch shows the look in play"),
			Expressway->GetTubeMesh()->bHiddenInGame);

		EditorWorld->DestroyWorld(false);
	});
#endif

	It("leaves the gravity-range shells to their own switch", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateFieldRadiusM = 80.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* GateField = Expressway->GetGateFieldSphere(0);
		if (!TestNotNull(TEXT("gate field shell"), GateField))
		{
			return;
		}
		TestFalse(TEXT("the debug look is off in play"), Expressway->bShowDebugLookInGame);

		Expressway->SetShowGravityRange(true);
		TestTrue(TEXT("the shell's own switch shows it"), GateField->GetVisibleFlag());
		TestFalse(TEXT("the debug look's in-game hiding leaves the shell alone"), GateField->bHiddenInGame);
	});

	It("gives the gate, funnel and field components no collision", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		TArray<UPrimitiveComponent*> LookComponents;
		LookComponents.Add(Expressway->GetGateRing(0));
		LookComponents.Add(Expressway->GetGateRing(1));
		LookComponents.Add(Expressway->GetFunnelMesh(0));
		LookComponents.Add(Expressway->GetFunnelMesh(1));
		LookComponents.Add(Expressway->GetGateFieldSphere(0));
		LookComponents.Add(Expressway->GetGateFieldSphere(1));
		LookComponents.Add(Expressway->GetTubeFieldCylinder());
		LookComponents.Add(Expressway->GetTubeFieldEndSphere(0));
		LookComponents.Add(Expressway->GetTubeFieldEndSphere(1));
		for (UPrimitiveComponent* Component : LookComponents)
		{
			if (!TestNotNull(TEXT("a look component"), Component))
			{
				return;
			}
			TestTrue(TEXT("no collision"), Component->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestFalse(TEXT("no shadow"), Component->CastShadow);
			TestFalse(TEXT("no navigation"), Component->CanEverAffectNavigation());
		}

		// The crash-test markers are an instanced static mesh: no instance may collide either.
		UInstancedStaticMeshComponent* Markers = Expressway->FindComponentByClass<UInstancedStaticMeshComponent>();
		if (TestNotNull(TEXT("markers component"), Markers))
		{
			TestTrue(TEXT("markers: no collision"), Markers->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestFalse(TEXT("markers: no shadow"), Markers->CastShadow);
			TestFalse(TEXT("markers: no navigation"), Markers->CanEverAffectNavigation());
		}
	});

	It("places a warp gate at each gate, front facing away from the tube", [this]()
	{
		// The class's own shape decides every number here, so a tuned default moves the expectation with it.
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning());
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();
		const double ExpectedScale = ExpresswayShape.GateRadiusCm / SKKBExpresswayLook::WarpGateInnerRadiusCm;

		UStaticMeshComponent* GateA = Expressway->GetWarpGate(0);
		UStaticMeshComponent* GateB = Expressway->GetWarpGate(1);
		if (!TestNotNull(TEXT("gate A's ring"), GateA) || !TestNotNull(TEXT("gate B's ring"), GateB))
		{
			return;
		}
		TestEqual(TEXT("gate A's ring at gate A, cm"), GateA->GetComponentTransform().GetLocation(),
			ExpresswayShape.GateACm, 1.0e-3f);
		TestEqual(TEXT("gate B's ring at gate B, cm"), GateB->GetComponentTransform().GetLocation(),
			ExpresswayShape.GateBCm, 1.0e-3f);
		TestEqual(TEXT("gate A's front faces away from the tube"),
			GateA->GetComponentTransform().GetUnitAxis(EAxis::Y), -Axis, 1.0e-3f);
		TestEqual(TEXT("gate B's front faces away from the tube"),
			GateB->GetComponentTransform().GetUnitAxis(EAxis::Y), Axis, 1.0e-3f);
		TestEqual(TEXT("gate A's scale is the gate radius"), GateA->GetComponentTransform().GetScale3D(),
			FVector(ExpectedScale), 1.0e-3);
		TestEqual(TEXT("gate B's scale is the gate radius"), GateB->GetComponentTransform().GetScale3D(),
			FVector(ExpectedScale), 1.0e-3);

		// The Polyfork meshes are the constructor defaults (Task 3's import); the radar parts hang off their sockets.
		struct FMeshRow
		{
			UStaticMeshComponent* Component;
			const TCHAR* Path;
		};
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			const FMeshRow Rows[] =
			{
				{ Expressway->GetWarpGate(GateIndex),
					TEXT("/Game/Expressway/Gate/SM_SKKBWarpGateRing.SM_SKKBWarpGateRing") },
				{ Expressway->GetWarpGateDishYaw(GateIndex),
					TEXT("/Game/Expressway/Gate/SM_SKKBWarpGateDishYaw.SM_SKKBWarpGateDishYaw") },
				{ Expressway->GetWarpGateDishTilt(GateIndex),
					TEXT("/Game/Expressway/Gate/SM_SKKBWarpGateDishTilt.SM_SKKBWarpGateDishTilt") },
			};
			for (const FMeshRow& Row : Rows)
			{
				UStaticMesh* const Mesh = Row.Component ? Row.Component->GetStaticMesh() : nullptr;
				if (TestNotNull(TEXT("a warp gate mesh"), Mesh))
				{
					TestEqualSensitive(TEXT("the Polyfork mesh"), Mesh->GetPathName(), FString(Row.Path));
				}
			}
		}
	});

	It("places the warp gates from a rotated actor", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform(FRotator(0.0, 90.0, 0.0), FVector::ZeroVector), MakeTuning(), FVector(200000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* GateB = Expressway->GetWarpGate(1);
		if (!TestNotNull(TEXT("gate B's ring"), GateB))
		{
			return;
		}
		TestEqual(TEXT("gate B's ring at the turned gate B, cm"), GateB->GetComponentTransform().GetLocation(),
			FVector(0.0, 200000.0, 0.0), 1.0e-3f);
		TestEqual(TEXT("gate B's front faces out along +Y"), GateB->GetComponentTransform().GetUnitAxis(EAxis::Y),
			FVector(0.0, 1.0, 0.0), 1.0e-3f);
	});

	It("scales the opening with GateRadiusM", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateRadiusM = 60.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UStaticMeshComponent* Ring = Expressway->GetWarpGate(GateIndex);
			if (!TestNotNull(TEXT("a ring"), Ring))
			{
				return;
			}
			TestEqual(TEXT("the ring's scale follows GateRadiusM"), Ring->GetComponentTransform().GetScale3D(),
				FVector(6000.0 / SKKBExpresswayLook::WarpGateInnerRadiusCm), 1.0e-3);
		}
	});

#if WITH_EDITOR
	It("follows a moved actor and a re-dragged gate", [this]()
	{
		// RerunConstructionScripts is editor-only; the game target compiles this spec without it.
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning());
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		Expressway->SetActorTransform(FTransform(FRotator(0.0, 30.0, 0.0), FVector(500.0, -300.0, 200.0)));
		Expressway->GateB = FVector(150000.0, 20000.0, 5000.0);
		// A funnel, so the tunnel funnels have a cone to build and the tunnel wall a span to show.
		Expressway->FunnelLengthM = 100.f;
		Expressway->RerunConstructionScripts();

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UStaticMeshComponent* Ring = Expressway->GetWarpGate(GateIndex);
			UStaticMeshComponent* DishYaw = Expressway->GetWarpGateDishYaw(GateIndex);
			UStaticMeshComponent* DishTilt = Expressway->GetWarpGateDishTilt(GateIndex);
			if (!TestNotNull(TEXT("the ring"), Ring) || !TestNotNull(TEXT("the dish-yaw"), DishYaw)
				|| !TestNotNull(TEXT("the dish-tilt"), DishTilt))
			{
				return;
			}
			const FTransform Expected = SKKBExpresswayLook::WarpGateTransform(ExpresswayShape, GateIndex);
			const FTransform RingTransform = Ring->GetComponentTransform();
			TestEqual(TEXT("the ring is at its new transform, cm"), RingTransform.GetLocation(),
				Expected.GetLocation(), 1.0e-2f);
			TestEqual(TEXT("the ring faces the new axis"), RingTransform.Rotator(), Expected.Rotator(), 1.0e-2f);
			TestEqual(TEXT("the ring's scale is its new radius"), RingTransform.GetScale3D(),
				Expected.GetScale3D(), 1.0e-3);
			TestEqual(TEXT("the dish-yaw sits on the ring's socket, cm"),
				DishYaw->GetComponentTransform().GetLocation(),
				RingTransform.TransformPosition(FVector(0.0, 0.0, 513.21)), 0.1f);
			TestEqual(TEXT("the dish-tilt sits on the dish-yaw's socket, cm"),
				DishTilt->GetComponentTransform().GetLocation(),
				DishYaw->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, 18.0)), 0.1f);
		}

		// The tunnel follows the same moved, turned and re-dragged shape: the wall is the debug tube's span, the funnels
		// are the debug funnels' cones, and the MID takes the new gates, axis and length.
		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		UStaticMeshComponent* TunnelWall = Expressway->GetTunnelWall();
		UMaterialInstanceDynamic* TunnelMid = Expressway->GetTunnelMaterial();
		if (!TestNotNull(TEXT("tube mesh"), TubeMesh) || !TestNotNull(TEXT("tunnel wall"), TunnelWall)
			|| !TestNotNull(TEXT("the tunnel MID"), TunnelMid))
		{
			return;
		}
		const FTransform TubeTransform = TubeMesh->GetComponentTransform();
		const FTransform WallTransform = TunnelWall->GetComponentTransform();
		TestEqual(TEXT("the tunnel wall follows the debug tube, cm"), WallTransform.GetLocation(),
			TubeTransform.GetLocation(), 1.0e-2f);
		TestEqual(TEXT("the tunnel wall faces the debug tube's way"), WallTransform.Rotator(),
			TubeTransform.Rotator(), 1.0e-2f);
		TestEqual(TEXT("the tunnel wall takes the debug tube's scale"), WallTransform.GetScale3D(),
			TubeTransform.GetScale3D(), 1.0e-3);
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* DebugFunnel = Expressway->GetFunnelMesh(GateIndex);
			UProceduralMeshComponent* TunnelFunnel = Expressway->GetTunnelFunnel(GateIndex);
			if (!TestNotNull(TEXT("debug funnel"), DebugFunnel) || !TestNotNull(TEXT("tunnel funnel"), TunnelFunnel))
			{
				return;
			}
			TestTrue(TEXT("the tunnel funnel has something to draw"), TunnelFunnel->GetVisibleFlag());
			TestEqual(TEXT("the tunnel funnel sits at the debug funnel's gate, cm"),
				TunnelFunnel->GetComponentTransform().GetLocation(),
				DebugFunnel->GetComponentTransform().GetLocation(), 1.0e-2f);
			TestEqual(TEXT("the tunnel funnel faces the debug funnel's way"),
				TunnelFunnel->GetComponentTransform().Rotator(),
				DebugFunnel->GetComponentTransform().Rotator(), 1.0e-2f);
			TestEqual(TEXT("the tunnel funnel has one section"), TunnelFunnel->GetNumSections(), 1);
		}

		TestTunnelMidFollowsShape(TunnelMid, ExpresswayShape);
	});
#endif // WITH_EDITOR

	It("re-places the warp gates at BeginPlay", [this]()
	{
		// A playing world, like the level PIE duplicates: construction scripts are skipped there.
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		World->InitializeActorsForPlay(FURL());
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning());
		if (!TestNotNull(TEXT("expressway"), Expressway)
			|| !TestNotNull(TEXT("gate B's ring"), Expressway->GetWarpGate(1)))
		{
			return;
		}
		const double ConstructionScale =
			Expressway->GetShape().GateRadiusCm / SKKBExpresswayLook::WarpGateInnerRadiusCm;
		TestEqual(TEXT("placed at construction"), Expressway->GetWarpGate(1)->GetComponentTransform().GetScale3D(),
			FVector(ConstructionScale), 1.0e-3);

		Expressway->GateB = FVector(100000.0, 50000.0, 0.0);
		Expressway->GateRadiusM = 45.f;
		TestEqual(TEXT("stale until BeginPlay"), Expressway->GetWarpGate(1)->GetComponentTransform().GetScale3D(),
			FVector(ConstructionScale), 1.0e-3);

		Expressway->DispatchBeginPlay();

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UStaticMeshComponent* Ring = Expressway->GetWarpGate(GateIndex);
			if (!TestNotNull(TEXT("a ring"), Ring))
			{
				return;
			}
			const FTransform Expected = SKKBExpresswayLook::WarpGateTransform(ExpresswayShape, GateIndex);
			TestEqual(TEXT("the ring follows the live shape at BeginPlay, cm"),
				Ring->GetComponentTransform().GetLocation(), Expected.GetLocation(), 1.0e-2f);
			TestEqual(TEXT("the ring's live scale"), Ring->GetComponentTransform().GetScale3D(),
				Expected.GetScale3D(), 1.0e-3);
		}
	});

	It("pins the warp gate look start values", [this]()
	{
		// The one place the warp-gate start values are pinned is the look-defaults table; this test reads its group
		// back. The behaviour tests set their own inputs.
		const ASKKBExpressway* ClassDefaults = GetDefault<ASKKBExpressway>();
		if (!TestNotNull(TEXT("the expressway class defaults"), ClassDefaults))
		{
			return;
		}
		SKKBExpresswayLookDefaults::TestGroup(*this, ClassDefaults, SKKBExpresswayLookDefaults::EGroup::WarpGate);
	});

	It("hides the warp gates at a zero gate radius or with both gates at one point", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* ZeroRadius = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateRadiusM = 0.f;
			});
		ASKKBExpressway* OnePoint = SpawnExpressway(FTransform(FVector(0.0, 50000.0, 0.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateA = FVector(1000.0, 2000.0, 0.0);
				Actor.GateB = Actor.GateA;
			});
		// A valid control: the hiding below means something only if a gate with a radius does show.
		ASKKBExpressway* Valid = SpawnExpressway(FTransform(FVector(0.0, 100000.0, 0.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("the zero-radius expressway"), ZeroRadius)
			|| !TestNotNull(TEXT("the one-point expressway"), OnePoint)
			|| !TestNotNull(TEXT("the valid control expressway"), Valid))
		{
			return;
		}

		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			for (USceneComponent* Part : GetWarpGateParts(*Valid, GateIndex))
			{
				if (!TestNotNull(TEXT("a warp gate part"), Part))
				{
					return;
				}
				TestTrue(TEXT("the control gate with a radius shows"), Part->GetVisibleFlag());
			}
		}

		for (ASKKBExpressway* Expressway : { ZeroRadius, OnePoint })
		{
			for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
			{
				for (USceneComponent* Part : GetWarpGateParts(*Expressway, GateIndex))
				{
					if (!TestNotNull(TEXT("a warp gate part"), Part))
					{
						return;
					}
					TestFalse(TEXT("the degenerate gate is hidden"), Part->GetVisibleFlag());
					TestFalse(TEXT("the degenerate gate's transform is finite"),
						Part->GetComponentTransform().ContainsNaN());
				}
			}
		}
	});

	It("keeps the warp gates in play while the debug look is hidden", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning());
		if (!TestNotNull(TEXT("expressway"), Expressway)
			|| !TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh()))
		{
			return;
		}
		// The Tick is what hides the debug look when the switches are off; the warp gates are real look.
		Expressway->Tick(0.016f);
		TestTrue(TEXT("the debug tube is hidden in game"), Expressway->GetTubeMesh()->bHiddenInGame);
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			for (USceneComponent* Part : GetWarpGateParts(*Expressway, GateIndex))
			{
				if (!TestNotNull(TEXT("a warp gate part"), Part))
				{
					return;
				}
				TestTrue(TEXT("the warp gate has something to draw"), Part->GetVisibleFlag());
				TestFalse(TEXT("the warp gate stays visible in game"), Part->bHiddenInGame);
			}
		}
	});

	It("seats the dish on the ring and tilts it upward", [this]()
	{
		// A distinctive tilt, not the default: the test pins the angle the property asks for, not only its sign. A
		// hard-coded tilt (or a wrong use of the property) fails the magnitude checks below.
		constexpr float DishTiltDeg = 35.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [DishTiltDeg](ASKKBExpressway& Actor)
			{
				Actor.WarpGateDishTiltDeg = DishTiltDeg;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UStaticMeshComponent* Ring = Expressway->GetWarpGate(GateIndex);
			UStaticMeshComponent* DishYaw = Expressway->GetWarpGateDishYaw(GateIndex);
			UStaticMeshComponent* DishTilt = Expressway->GetWarpGateDishTilt(GateIndex);
			if (!TestNotNull(TEXT("the ring"), Ring) || !TestNotNull(TEXT("the dish-yaw"), DishYaw)
				|| !TestNotNull(TEXT("the dish-tilt"), DishTilt))
			{
				return;
			}
			const FTransform RingTransform = Ring->GetComponentTransform();
			TestEqual(TEXT("the dish-yaw sits on the ring's socket, cm"),
				DishYaw->GetComponentTransform().GetLocation(),
				RingTransform.TransformPosition(FVector(0.0, 0.0, 513.21)), 1.0f);
			// The dish's opening is its local +Y; a negative roll raises it towards the ring's +Z by exactly the
			// property's angle (usage note section 5), so the tilt's magnitude is pinned, not only its direction.
			TestEqual(TEXT("the dish-tilt's relative roll is the negated property"),
				DishTilt->GetRelativeRotation().Roll, static_cast<double>(-DishTiltDeg), 1.0e-3);
			const FVector DishOpening = DishTilt->GetComponentTransform().GetUnitAxis(EAxis::Y);
			const FVector RingUp = RingTransform.GetUnitAxis(EAxis::Z);
			TestEqual(TEXT("the dish's opening rises by the property's angle"),
				FVector::DotProduct(DishOpening, RingUp),
				static_cast<double>(FMath::Sin(FMath::DegreesToRadians(DishTiltDeg))), 1.0e-4);
		}
	});

	It("spins the dish in play", [this]()
	{
		constexpr float SpinDegS = 30.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [SpinDegS](ASKKBExpressway& Actor)
			{
				Actor.WarpGateDishSpinDegS = SpinDegS;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		float BeforeYawDeg[2] = { 0.f, 0.f };
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UStaticMeshComponent* DishYaw = Expressway->GetWarpGateDishYaw(GateIndex);
			if (!TestNotNull(TEXT("a dish-yaw"), DishYaw))
			{
				return;
			}
			BeforeYawDeg[GateIndex] = DishYaw->GetRelativeRotation().Yaw;
		}

		Expressway->Tick(1.0f);

		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UStaticMeshComponent* DishYaw = Expressway->GetWarpGateDishYaw(GateIndex);
			const double SpinDeltaDeg = FMath::FindDeltaAngleDegrees(
				static_cast<double>(BeforeYawDeg[GateIndex]),
				static_cast<double>(DishYaw->GetRelativeRotation().Yaw));
			TestEqual(TEXT("the dish-yaw spun a second's worth (mod 360)"), SpinDeltaDeg,
				static_cast<double>(SpinDegS), 1.0e-2);
		}
	});

	It("feeds the glow numbers to the ring's glow slots", [this]()
	{
		const FLinearColor EnergyColor(0.1f, 0.2f, 0.3f, 1.0f);
		const FLinearColor LampColor(0.4f, 0.5f, 0.6f, 1.0f);
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [&EnergyColor, &LampColor](ASKKBExpressway& Actor)
			{
				Actor.WarpGateEnergyColor = EnergyColor;
				Actor.WarpGateEnergyIntensity = 3.5f;
				Actor.WarpGateLampColor = LampColor;
				Actor.WarpGateLampIntensity = 1.25f;
				Actor.WarpGatePulseAmount = 0.75f;
				Actor.WarpGatePulseHz = 1.5f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const auto CheckGlow = [this](UMaterialInstanceDynamic* Mid, const FLinearColor& ExpectedColor,
			const float ExpectedIntensity, const float ExpectedPulseAmount, const float ExpectedPulseHz)
		{
			FLinearColor Color;
			if (TestTrue(TEXT("the glow Color is readable"),
				Mid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), Color)))
			{
				TestEqual(TEXT("the glow Color R"), Color.R, ExpectedColor.R, 1.0e-6f);
				TestEqual(TEXT("the glow Color G"), Color.G, ExpectedColor.G, 1.0e-6f);
				TestEqual(TEXT("the glow Color B"), Color.B, ExpectedColor.B, 1.0e-6f);
				TestEqual(TEXT("the glow Color A"), Color.A, ExpectedColor.A, 1.0e-6f);
			}
			float Value = 0.0f;
			if (TestTrue(TEXT("Intensity is readable"),
				Mid->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Intensity")), Value)))
			{
				TestEqual(TEXT("Intensity"), Value, ExpectedIntensity, 1.0e-6f);
			}
			if (TestTrue(TEXT("PulseAmount is readable"),
				Mid->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("PulseAmount")), Value)))
			{
				TestEqual(TEXT("PulseAmount"), Value, ExpectedPulseAmount, 1.0e-6f);
			}
			if (TestTrue(TEXT("PulseHz is readable"),
				Mid->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("PulseHz")), Value)))
			{
				TestEqual(TEXT("PulseHz"), Value, ExpectedPulseHz, 1.0e-6f);
			}
		};

		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UStaticMeshComponent* Ring = Expressway->GetWarpGate(GateIndex);
			if (!TestNotNull(TEXT("the ring"), Ring))
			{
				return;
			}
			UMaterialInstanceDynamic* EnergyMid = Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(1));
			UMaterialInstanceDynamic* LampMid = Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(2));
			if (!TestNotNull(TEXT("the energy slot is a MID"), EnergyMid)
				|| !TestNotNull(TEXT("the lamp slot is a MID"), LampMid))
			{
				return;
			}
			TestTrue(TEXT("the energy MID follows WarpGateEnergyMaterial"),
				EnergyMid->Parent == Expressway->WarpGateEnergyMaterial);
			TestTrue(TEXT("the lamp MID follows WarpGateLampMaterial"),
				LampMid->Parent == Expressway->WarpGateLampMaterial);
			CheckGlow(EnergyMid, EnergyColor, 3.5f, 0.75f, 1.5f);
			CheckGlow(LampMid, LampColor, 1.25f, 0.75f, 1.5f);
		}
	});

	It("gives the warp gate components no collision", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning());
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			for (USceneComponent* Part : GetWarpGateParts(*Expressway, GateIndex))
			{
				const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Part);
				if (!TestNotNull(TEXT("a warp gate primitive"), Primitive))
				{
					return;
				}
				TestTrue(TEXT("no collision"), Primitive->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
				TestFalse(TEXT("no shadow"), Primitive->CastShadow);
				TestFalse(TEXT("no navigation"), Primitive->CanEverAffectNavigation());
			}
		}
	});

	It("spans the tunnel wall from mouth to mouth like the debug tube", [this]()
	{
		// The default shape and a 50 m funnel: the wall is the tube mesh placed exactly like the debug tube, from the
		// same funnel-clamped span.
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Default = SpawnExpressway(FTransform::Identity, ExpresswayTuning);
		ASKKBExpressway* Funnelled = SpawnExpressway(FTransform(FVector(0.0, 5000.0, 0.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 50.f;
			});
		if (!TestNotNull(TEXT("the default expressway"), Default)
			|| !TestNotNull(TEXT("the funnelled expressway"), Funnelled))
		{
			return;
		}
		for (ASKKBExpressway* Expressway : { Default, Funnelled })
		{
			UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
			UStaticMeshComponent* TunnelWall = Expressway->GetTunnelWall();
			if (!TestNotNull(TEXT("tube mesh"), TubeMesh) || !TestNotNull(TEXT("tunnel wall"), TunnelWall))
			{
				return;
			}
			const FTransform TubeTransform = TubeMesh->GetComponentTransform();
			const FTransform WallTransform = TunnelWall->GetComponentTransform();
			TestTrue(TEXT("the tunnel wall has something to draw"), TunnelWall->GetVisibleFlag());
			TestEqual(TEXT("the wall sits where the debug tube sits, cm"), WallTransform.GetLocation(),
				TubeTransform.GetLocation(), 1.0e-2f);
			TestEqual(TEXT("the wall faces where the debug tube faces"), WallTransform.Rotator(),
				TubeTransform.Rotator(), 1.0e-2f);
			TestEqual(TEXT("the wall's scale is the debug tube's"), WallTransform.GetScale3D(),
				TubeTransform.GetScale3D(), 1.0e-3);
		}
	});

	It("spans the tunnel from a rotated actor", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform(FRotator(0.0, 90.0, 0.0), FVector::ZeroVector), MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		UStaticMeshComponent* TunnelWall = Expressway->GetTunnelWall();
		UMaterialInstanceDynamic* TunnelMid = Expressway->GetTunnelMaterial();
		if (!TestNotNull(TEXT("tube mesh"), TubeMesh) || !TestNotNull(TEXT("tunnel wall"), TunnelWall)
			|| !TestNotNull(TEXT("the tunnel MID"), TunnelMid))
		{
			return;
		}
		const FTransform TubeTransform = TubeMesh->GetComponentTransform();
		const FTransform WallTransform = TunnelWall->GetComponentTransform();
		TestEqual(TEXT("the wall sits where the debug tube sits, cm"), WallTransform.GetLocation(),
			TubeTransform.GetLocation(), 1.0e-2f);
		TestEqual(TEXT("the wall faces where the debug tube faces"), WallTransform.Rotator(),
			TubeTransform.Rotator(), 1.0e-2f);
		TestEqual(TEXT("the wall's scale is the debug tube's"), WallTransform.GetScale3D(),
			TubeTransform.GetScale3D(), 1.0e-3);

		// The tunnel funnels are the same cones as the debug ones, from the same gates.
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* DebugFunnel = Expressway->GetFunnelMesh(GateIndex);
			UProceduralMeshComponent* TunnelFunnel = Expressway->GetTunnelFunnel(GateIndex);
			if (!TestNotNull(TEXT("debug funnel"), DebugFunnel) || !TestNotNull(TEXT("tunnel funnel"), TunnelFunnel))
			{
				return;
			}
			TestTrue(TEXT("the tunnel funnel has something to draw"), TunnelFunnel->GetVisibleFlag());
			TestEqual(TEXT("the tunnel funnel sits at the debug funnel's gate, cm"),
				TunnelFunnel->GetComponentTransform().GetLocation(),
				DebugFunnel->GetComponentTransform().GetLocation(), 1.0e-2f);
			TestEqual(TEXT("the tunnel funnel faces the debug funnel's way"),
				TunnelFunnel->GetComponentTransform().Rotator(),
				DebugFunnel->GetComponentTransform().Rotator(), 1.0e-2f);
			if (TestEqual(TEXT("the tunnel funnel has one section"), TunnelFunnel->GetNumSections(), 1)
				&& TestEqual(TEXT("the debug funnel has one section"), DebugFunnel->GetNumSections(), 1))
			{
				const FProcMeshSection* TunnelSection = TunnelFunnel->GetProcMeshSection(0);
				const FProcMeshSection* DebugSection = DebugFunnel->GetProcMeshSection(0);
				if (TestNotNull(TEXT("the tunnel funnel section"), TunnelSection)
					&& TestNotNull(TEXT("the debug funnel section"), DebugSection))
				{
					TestEqual(TEXT("the tunnel funnel has the debug funnel's vertices"),
						TunnelSection->ProcVertexBuffer.Num(), DebugSection->ProcVertexBuffer.Num());
					TestEqual(TEXT("the tunnel funnel has the debug funnel's indices"),
						TunnelSection->ProcIndexBuffer.Num(), DebugSection->ProcIndexBuffer.Num());
				}
			}
		}

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		TestTunnelMidFollowsShape(TunnelMid, ExpresswayShape);
	});

	It("re-places the tunnel at BeginPlay", [this]()
	{
		// A playing world, like the level PIE duplicates: construction scripts are skipped there.
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		World->InitializeActorsForPlay(FURL());
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 50.f;
				Actor.TubeRadiusM = 15.f;
			});
		UStaticMeshComponent* TubeMesh = Expressway ? Expressway->GetTubeMesh() : nullptr;
		UStaticMeshComponent* TunnelWall = Expressway ? Expressway->GetTunnelWall() : nullptr;
		UMaterialInstanceDynamic* TunnelMid = Expressway ? Expressway->GetTunnelMaterial() : nullptr;
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestNotNull(TEXT("tube mesh"), TubeMesh)
			|| !TestNotNull(TEXT("tunnel wall"), TunnelWall) || !TestNotNull(TEXT("the tunnel MID"), TunnelMid))
		{
			return;
		}
		// A 50 m funnel each end: the radius axes are 15 m / 50 = 30, the span is 2000 - 2 x 50 m = 1900.
		const FVector ConstructionScale = TunnelWall->GetComponentTransform().GetScale3D();
		TestEqual(TEXT("placed at construction, radius"), ConstructionScale.X, 30.0, 1.0e-3);
		TestEqual(TEXT("placed at construction, length"), ConstructionScale.Z, 1900.0, 1.0e-3);
		TestEqual(TEXT("the wall spans the debug tube at construction"), ConstructionScale,
			TubeMesh->GetComponentTransform().GetScale3D(), 1.0e-3);

		Expressway->GateB = FVector(100000.0, 50000.0, 0.0);
		Expressway->TubeRadiusM = 20.f;
		TestEqual(TEXT("stale until BeginPlay"), TunnelWall->GetComponentTransform().GetScale3D().X, 30.0,
			1.0e-3);

		Expressway->DispatchBeginPlay();

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		const FVector LiveScale = TunnelWall->GetComponentTransform().GetScale3D();
		TestEqual(TEXT("re-placed at BeginPlay, radius"), LiveScale.X, 40.0, 1.0e-3);
		TestEqual(TEXT("re-placed at BeginPlay, length"), LiveScale.Z,
			(FVector::Dist(ExpresswayShape.GateACm, ExpresswayShape.GateBCm)
				- 2.0 * SKKBExpresswayMath::FunnelCm(ExpresswayShape)) / 100.0, 1.0e-3);
		TestEqual(TEXT("the wall follows the live tube"), LiveScale,
			TubeMesh->GetComponentTransform().GetScale3D(), 1.0e-3);
		TestEqual(TEXT("the wall sits at the live span's centre, cm"), TunnelWall->GetComponentTransform().GetLocation(),
			TubeMesh->GetComponentTransform().GetLocation(), 1.0e-2f);

		// The funneled path re-places the tunnel funnels and the material from the live shape too.
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* DebugFunnel = Expressway->GetFunnelMesh(GateIndex);
			UProceduralMeshComponent* TunnelFunnel = Expressway->GetTunnelFunnel(GateIndex);
			if (!TestNotNull(TEXT("debug funnel"), DebugFunnel) || !TestNotNull(TEXT("tunnel funnel"), TunnelFunnel))
			{
				return;
			}
			TestTrue(TEXT("the tunnel funnel has something to draw"), TunnelFunnel->GetVisibleFlag());
			TestEqual(TEXT("the tunnel funnel sits at the debug funnel's gate, cm"),
				TunnelFunnel->GetComponentTransform().GetLocation(),
				DebugFunnel->GetComponentTransform().GetLocation(), 1.0e-2f);
			TestEqual(TEXT("the tunnel funnel faces the debug funnel's way"),
				TunnelFunnel->GetComponentTransform().Rotator(),
				DebugFunnel->GetComponentTransform().Rotator(), 1.0e-2f);
			if (TestEqual(TEXT("one tunnel funnel section"), TunnelFunnel->GetNumSections(), 1)
				&& TestEqual(TEXT("one debug funnel section"), DebugFunnel->GetNumSections(), 1))
			{
				const FProcMeshSection* TunnelSection = TunnelFunnel->GetProcMeshSection(0);
				const FProcMeshSection* DebugSection = DebugFunnel->GetProcMeshSection(0);
				if (TestNotNull(TEXT("the tunnel funnel section"), TunnelSection)
					&& TestNotNull(TEXT("the debug funnel section"), DebugSection))
				{
					TestEqual(TEXT("the tunnel funnel has the debug funnel's vertices"),
						TunnelSection->ProcVertexBuffer.Num(), DebugSection->ProcVertexBuffer.Num());
				}
			}
		}
		TestTunnelMidFollowsShape(TunnelMid, ExpresswayShape);
	});

	It("pins the tunnel look start values", [this]()
	{
		// The one place the tunnel start values are pinned is the look-defaults table; this test reads its group back.
		// The behaviour tests set their own inputs.
		const ASKKBExpressway* ClassDefaults = GetDefault<ASKKBExpressway>();
		if (!TestNotNull(TEXT("the expressway class defaults"), ClassDefaults))
		{
			return;
		}
		SKKBExpresswayLookDefaults::TestGroup(*this, ClassDefaults, SKKBExpresswayLookDefaults::EGroup::Tunnel);
	});

	It("keeps the placement-only look numbers out of Blueprint's write reach", [this]()
	{
		// A runtime Blueprint write to these would leave the tunnel wall's MID (or a dish's rotation) stale until the
		// next placement, so they are BlueprintReadOnly; the details panel still edits them. TunnelColorA and
		// TunnelColorB are also read every frame by the camera layer, but their write is still only applied at
		// placement, so the same staleness applies. The dish spin and the five camera-layer numbers take a write at
		// once and stay writable.
		static const TCHAR* const PlacementOnly[] =
		{
			TEXT("TunnelColorA"),
			TEXT("TunnelColorB"),
			TEXT("TunnelOpacity"),
			TEXT("TunnelGlow"),
			TEXT("TunnelStreakDensity"),
			TEXT("TunnelSparkleDensity"),
			TEXT("WarpGateDishTiltDeg"),
			TEXT("WarpGateEnergyColor"),
			TEXT("WarpGateEnergyIntensity"),
			TEXT("WarpGateLampColor"),
			TEXT("WarpGateLampIntensity"),
			TEXT("WarpGatePulseAmount"),
			TEXT("WarpGatePulseHz"),
		};
		for (const TCHAR* FieldName : PlacementOnly)
		{
			const FProperty* Property = FindFProperty<FProperty>(ASKKBExpressway::StaticClass(), FName(FieldName));
			if (TestNotNull(*FString::Printf(TEXT("%s exists"), FieldName), Property))
			{
				TestTrue(*FString::Printf(TEXT("%s is BlueprintReadOnly"), FieldName),
					Property->HasAnyPropertyFlags(CPF_BlueprintReadOnly));
			}
		}
		static const TCHAR* const PerFrame[] =
		{
			TEXT("TunnelGateFadeM"),
			TEXT("TunnelWallFadeM"),
			TEXT("TunnelStreaksPerSecond"),
			TEXT("TunnelVignette"),
			TEXT("TunnelFringe"),
			TEXT("WarpGateDishSpinDegS"),
		};
		for (const TCHAR* FieldName : PerFrame)
		{
			const FProperty* Property = FindFProperty<FProperty>(ASKKBExpressway::StaticClass(), FName(FieldName));
			if (TestNotNull(*FString::Printf(TEXT("%s exists"), FieldName), Property))
			{
				TestFalse(*FString::Printf(TEXT("%s stays writable from Blueprint"), FieldName),
					Property->HasAnyPropertyFlags(CPF_BlueprintReadOnly));
			}
		}
	});

	It("builds the tunnel funnels from the gate radius to the tube radius", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 100.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();
		TestEqual(TEXT("the math's funnel length, cm"), SKKBExpresswayMath::FunnelCm(ExpresswayShape), 10000.0,
			1.0e-3);

		// The gate end is local z = 0 and the mouth local z = the funnel length, as for the debug funnel.
		const auto RingRadii = [&ExpresswayShape, &Axis](UProceduralMeshComponent* Funnel, double& OutGateRadiusCm,
			double& OutMouthRadiusCm)
		{
			OutGateRadiusCm = 0.0;
			OutMouthRadiusCm = 0.0;
			if (!Funnel || Funnel->GetNumSections() != 1)
			{
				return;
			}
			const FProcMeshSection* Section = Funnel->GetProcMeshSection(0);
			if (!Section)
			{
				return;
			}
			const FTransform FunnelTransform = Funnel->GetComponentTransform();
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				const FVector WorldCm = FunnelTransform.TransformPosition(Vertex.Position);
				const FVector FromGateA = WorldCm - ExpresswayShape.GateACm;
				const double AlongCm = FVector::DotProduct(FromGateA, Axis);
				const double RadiusCm = (FromGateA - Axis * AlongCm).Size();
				if (FMath::Abs(Vertex.Position.Z) < 1.0e-6)
				{
					OutGateRadiusCm = FMath::Max(OutGateRadiusCm, RadiusCm);
				}
				else if (FMath::Abs(Vertex.Position.Z - 10000.0) < 1.0e-6)
				{
					OutMouthRadiusCm = FMath::Max(OutMouthRadiusCm, RadiusCm);
				}
			}
		};

		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* TunnelFunnel = Expressway->GetTunnelFunnel(GateIndex);
			UProceduralMeshComponent* DebugFunnel = Expressway->GetFunnelMesh(GateIndex);
			if (!TestNotNull(TEXT("tunnel funnel"), TunnelFunnel) || !TestNotNull(TEXT("debug funnel"), DebugFunnel))
			{
				return;
			}
			TestTrue(TEXT("the tunnel funnel is visible"), TunnelFunnel->GetVisibleFlag());
			if (!TestEqual(TEXT("one tunnel funnel section"), TunnelFunnel->GetNumSections(), 1))
			{
				return;
			}
			const FProcMeshSection* TunnelSection = TunnelFunnel->GetProcMeshSection(0);
			const FProcMeshSection* DebugSection = DebugFunnel->GetProcMeshSection(0);
			if (!TestNotNull(TEXT("the tunnel funnel section"), TunnelSection)
				|| !TestNotNull(TEXT("the debug funnel section"), DebugSection))
			{
				return;
			}
			TestEqual(TEXT("the tunnel funnel's vertices"), TunnelSection->ProcVertexBuffer.Num(),
				DebugSection->ProcVertexBuffer.Num());
			TestEqual(TEXT("the tunnel funnel's indices"), TunnelSection->ProcIndexBuffer.Num(),
				DebugSection->ProcIndexBuffer.Num());

			double TunnelGateRadiusCm = 0.0;
			double TunnelMouthRadiusCm = 0.0;
			double DebugGateRadiusCm = 0.0;
			double DebugMouthRadiusCm = 0.0;
			RingRadii(TunnelFunnel, TunnelGateRadiusCm, TunnelMouthRadiusCm);
			RingRadii(DebugFunnel, DebugGateRadiusCm, DebugMouthRadiusCm);
			TestEqual(TEXT("the tunnel funnel's gate end, cm"), TunnelGateRadiusCm, 4000.0, 1.0);
			TestEqual(TEXT("the tunnel funnel's mouth, cm"), TunnelMouthRadiusCm, 3000.0, 1.0);
			TestEqual(TEXT("the tunnel funnel's gate end matches the debug funnel's"), TunnelGateRadiusCm,
				DebugGateRadiusCm, 1.0);
			TestEqual(TEXT("the tunnel funnel's mouth matches the debug funnel's"), TunnelMouthRadiusCm,
				DebugMouthRadiusCm, 1.0);
		}
	});

	It("hides the tunnel when there is no tube", [this]()
	{
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		// A valid control first: the hiding below means something only if a drawable shape shows.
		ASKKBExpressway* Valid = SpawnExpressway(FTransform::Identity, ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 50.f;
			});
		// Both gates at one point, and a zero tube radius with a funnel: neither has a tube to line.
		ASKKBExpressway* OnePoint = SpawnExpressway(FTransform(FVector(0.0, 50000.0, 0.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateA = FVector(1000.0, 2000.0, 0.0);
				Actor.GateB = Actor.GateA;
				Actor.FunnelLengthM = 50.f;
			});
		ASKKBExpressway* ZeroRadius = SpawnExpressway(FTransform(FVector(0.0, 100000.0, 0.0)), ExpresswayTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.TubeRadiusM = 0.f;
				Actor.FunnelLengthM = 50.f;
			});
		if (!TestNotNull(TEXT("the valid control expressway"), Valid)
			|| !TestNotNull(TEXT("the one-point expressway"), OnePoint)
			|| !TestNotNull(TEXT("the zero-radius expressway"), ZeroRadius))
		{
			return;
		}

		for (USceneComponent* Part : GetTunnelParts(*Valid))
		{
			if (!TestNotNull(TEXT("a valid tunnel part"), Part))
			{
				return;
			}
			TestTrue(TEXT("the valid tunnel shows"), Part->GetVisibleFlag());
		}

		for (ASKKBExpressway* Expressway : { OnePoint, ZeroRadius })
		{
			for (USceneComponent* Part : GetTunnelParts(*Expressway))
			{
				if (!TestNotNull(TEXT("a degenerate tunnel part"), Part))
				{
					return;
				}
				TestFalse(TEXT("the degenerate tunnel is hidden"), Part->GetVisibleFlag());
				TestFalse(TEXT("the degenerate tunnel's transform is finite"),
					Part->GetComponentTransform().ContainsNaN());
			}
			for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
			{
				if (UProceduralMeshComponent* TunnelFunnel = Expressway->GetTunnelFunnel(GateIndex))
				{
					TestEqual(TEXT("no funnel section without a tube"), TunnelFunnel->GetNumSections(), 0);
				}
			}
		}
	});

	It("keeps the tunnel funnels when the funnel clamps to half", [this]()
	{
		// 2000 m gates with a 1500 m funnel: the clamp takes the funnel to half the distance, so the straight tube has
		// no length, but the two cones from each gate to the midpoint still have a surface.
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 1500.f;
				Actor.GateRadiusM = 40.f;
				Actor.TubeRadiusM = 30.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		TestEqual(TEXT("the math clamps the funnel to half the gates, cm"),
			SKKBExpresswayMath::FunnelCm(ExpresswayShape), 100000.0, 1.0e-3);
		UStaticMeshComponent* TubeMesh = Expressway->GetTubeMesh();
		UStaticMeshComponent* TunnelWall = Expressway->GetTunnelWall();
		if (!TestNotNull(TEXT("tube mesh"), TubeMesh) || !TestNotNull(TEXT("tunnel wall"), TunnelWall))
		{
			return;
		}
		TestFalse(TEXT("the debug tube is hidden without a straight section"), TubeMesh->GetVisibleFlag());
		TestFalse(TEXT("the tunnel wall is hidden without a straight section"), TunnelWall->GetVisibleFlag());

		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* TunnelFunnel = Expressway->GetTunnelFunnel(GateIndex);
			if (!TestNotNull(TEXT("tunnel funnel"), TunnelFunnel))
			{
				return;
			}
			TestTrue(TEXT("the tunnel funnel still draws at the half clamp"), TunnelFunnel->GetVisibleFlag());
			if (!TestEqual(TEXT("one tunnel funnel section"), TunnelFunnel->GetNumSections(), 1))
			{
				return;
			}
			const FProcMeshSection* Section = TunnelFunnel->GetProcMeshSection(0);
			if (!TestNotNull(TEXT("the tunnel funnel section"), Section))
			{
				return;
			}
			// The gate end is local z = 0 and the mouth local z = the clamped 100000 cm at the midway point.
			const FTransform FunnelTransform = TunnelFunnel->GetComponentTransform();
			double GateEndRadiusCm = 0.0;
			double MouthRadiusCm = 0.0;
			double MouthAlongCm = 0.0;
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				const FVector WorldCm = FunnelTransform.TransformPosition(Vertex.Position);
				const FVector FromGateA = WorldCm - ExpresswayShape.GateACm;
				const double AlongCm = FVector::DotProduct(FromGateA, Axis);
				const double RadiusCm = (FromGateA - Axis * AlongCm).Size();
				TestFalse(TEXT("no NaN in a half-clamp funnel vertex"), WorldCm.ContainsNaN());
				if (FMath::Abs(Vertex.Position.Z) < 1.0e-6)
				{
					GateEndRadiusCm = FMath::Max(GateEndRadiusCm, RadiusCm);
				}
				else if (FMath::Abs(Vertex.Position.Z - 100000.0) < 1.0e-6)
				{
					MouthRadiusCm = FMath::Max(MouthRadiusCm, RadiusCm);
					MouthAlongCm = AlongCm;
				}
			}
			TestEqual(TEXT("the gate end's radius, cm"), GateEndRadiusCm, 4000.0, 1.0);
			TestEqual(TEXT("the mouth's radius, cm"), MouthRadiusCm, 3000.0, 1.0);
			TestEqual(TEXT("the mouth sits at the midpoint, cm"), MouthAlongCm, 100000.0, 1.0);
		}
	});

	It("feeds the tunnel material the gates, axis and numbers", [this]()
	{
		const FLinearColor ColorA(0.2f, 0.3f, 0.9f, 1.0f);
		const FLinearColor ColorB(0.9f, 0.3f, 0.4f, 1.0f);
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [&ColorA, &ColorB](ASKKBExpressway& Actor)
			{
				Actor.TunnelColorA = ColorA;
				Actor.TunnelColorB = ColorB;
				Actor.TunnelOpacity = 0.45f;
				Actor.TunnelGlow = 2.25f;
				Actor.TunnelStreakDensity = 1.75f;
				Actor.TunnelSparkleDensity = 0.5f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* TunnelWall = Expressway->GetTunnelWall();
		UMaterialInstanceDynamic* TunnelMid = Expressway->GetTunnelMaterial();
		if (!TestNotNull(TEXT("tunnel wall"), TunnelWall) || !TestNotNull(TEXT("the tunnel MID"), TunnelMid))
		{
			return;
		}

		// One MID, worn by the wall and both funnels. That its parent is the actor's TunnelWallMaterial is checked by
		// the swap at the end of this test; asserting it here only restated what GetTunnelMaterial returns.
		TestTrue(TEXT("the wall wears the MID"), TunnelWall->GetMaterial(0) == TunnelMid);
		// The wall and both funnels sort under everything else, so the ship's trails and speed lines stay readable over
		// them from inside the tunnel (the translucency ruling). Nothing else fails if the -1 is dropped.
		TestTrue(TEXT("the wall sorts under the other translucency"), TunnelWall->TranslucencySortPriority < 0);
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			UProceduralMeshComponent* TunnelFunnel = Expressway->GetTunnelFunnel(GateIndex);
			if (TestNotNull(TEXT("tunnel funnel"), TunnelFunnel))
			{
				TestTrue(TEXT("the funnel wears the same MID"), TunnelFunnel->GetMaterial(0) == TunnelMid);
				TestTrue(TEXT("the funnel sorts under the other translucency"),
					TunnelFunnel->TranslucencySortPriority < 0);
			}
		}

		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		const FVector Axis = (ExpresswayShape.GateBCm - ExpresswayShape.GateACm).GetSafeNormal();
		FVector SlideUp;
		FVector SlideRight;
		SKKBExpresswayMath::SlideFrame(Axis, SlideUp, SlideRight);

		FLinearColor Colour;
		if (TestTrue(TEXT("GateACm is readable"),
			TunnelMid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("GateACm")), Colour)))
		{
			TestEqual(TEXT("GateACm is gate A, cm"), FVector(Colour.R, Colour.G, Colour.B),
				ExpresswayShape.GateACm, 0.05f);
		}
		if (TestTrue(TEXT("AxisDir is readable"),
			TunnelMid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("AxisDir")), Colour)))
		{
			TestEqual(TEXT("AxisDir is the shape's axis"), FVector(Colour.R, Colour.G, Colour.B), Axis, 1.0e-5f);
		}
		if (TestTrue(TEXT("SideDir is readable"),
			TunnelMid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("SideDir")), Colour)))
		{
			TestEqual(TEXT("SideDir is the slide's right"), FVector(Colour.R, Colour.G, Colour.B), SlideRight,
				1.0e-5f);
		}
		if (TestTrue(TEXT("ColorA is readable"),
			TunnelMid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("ColorA")), Colour)))
		{
			TestEqual(TEXT("ColorA R"), Colour.R, ColorA.R, 1.0e-6f);
			TestEqual(TEXT("ColorA G"), Colour.G, ColorA.G, 1.0e-6f);
			TestEqual(TEXT("ColorA B"), Colour.B, ColorA.B, 1.0e-6f);
			TestEqual(TEXT("ColorA A"), Colour.A, ColorA.A, 1.0e-6f);
		}
		if (TestTrue(TEXT("ColorB is readable"),
			TunnelMid->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("ColorB")), Colour)))
		{
			TestEqual(TEXT("ColorB R"), Colour.R, ColorB.R, 1.0e-6f);
			TestEqual(TEXT("ColorB G"), Colour.G, ColorB.G, 1.0e-6f);
			TestEqual(TEXT("ColorB B"), Colour.B, ColorB.B, 1.0e-6f);
			TestEqual(TEXT("ColorB A"), Colour.A, ColorB.A, 1.0e-6f);
		}
		const auto CheckScalar = [this, TunnelMid](const TCHAR* Name, const float Expected)
		{
			float Value = 0.0f;
			if (TestTrue(*FString::Printf(TEXT("%s is readable"), Name),
				TunnelMid->GetScalarParameterValue(FHashedMaterialParameterInfo(Name), Value)))
			{
				TestEqual(*FString::Printf(TEXT("%s"), Name), Value, Expected, 1.0e-6f);
			}
		};
		CheckScalar(TEXT("LengthM"), 2000.0f);
		CheckScalar(TEXT("Opacity"), 0.45f);
		CheckScalar(TEXT("Glow"), 2.25f);
		CheckScalar(TEXT("StreakDensity"), 1.75f);
		CheckScalar(TEXT("SparkleDensity"), 0.5f);

		// A swapped TunnelWallMaterial reaches the slot's MID: re-place the actor with another parent and the wall and
		// both funnels wear a new instance of it. A hard-coded parent or a stale MID left in place fails here.
		UMaterialInterface* const SwappedMaterial = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Expressway/M_ExpresswayTube.M_ExpresswayTube"));
		if (TestNotNull(TEXT("the swapped tunnel material"), SwappedMaterial))
		{
			Expressway->TunnelWallMaterial = SwappedMaterial;
			Expressway->DispatchBeginPlay();
			UMaterialInstanceDynamic* const SwappedMid = Expressway->GetTunnelMaterial();
			TestNotNull(TEXT("the swapped MID"), SwappedMid);
			TestTrue(TEXT("the swapped MID is a new instance"), SwappedMid != TunnelMid);
			TestTrue(TEXT("the swapped MID follows the new material"),
				SwappedMid && SwappedMid->Parent == SwappedMaterial);
			TestTrue(TEXT("the wall wears the swapped MID"), TunnelWall->GetMaterial(0) == SwappedMid);
			for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
			{
				UProceduralMeshComponent* const TunnelFunnel = Expressway->GetTunnelFunnel(GateIndex);
				if (TestNotNull(TEXT("tunnel funnel"), TunnelFunnel))
				{
					TestTrue(TEXT("the funnel wears the swapped MID"), TunnelFunnel->GetMaterial(0) == SwappedMid);
				}
			}
		}
	});

	It("keeps the tunnel in play while the debug look is hidden", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 50.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway)
			|| !TestNotNull(TEXT("tube mesh"), Expressway->GetTubeMesh()))
		{
			return;
		}
		// The Tick is what hides the debug look when the switches are off; the tunnel is real look.
		Expressway->Tick(0.016f);
		TestTrue(TEXT("the debug tube is hidden in game"), Expressway->GetTubeMesh()->bHiddenInGame);
		for (USceneComponent* Part : GetTunnelParts(*Expressway))
		{
			if (!TestNotNull(TEXT("a tunnel part"), Part))
			{
				return;
			}
			TestTrue(TEXT("the tunnel part has something to draw"), Part->GetVisibleFlag());
			TestFalse(TEXT("the tunnel stays visible in game"), Part->bHiddenInGame);
		}
	});

	It("gives the tunnel components no collision", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning(), FVector(200000.0, 0.0, 0.0),
			150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.FunnelLengthM = 50.f;
			});
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		for (USceneComponent* Part : GetTunnelParts(*Expressway))
		{
			const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Part);
			if (!TestNotNull(TEXT("a tunnel primitive"), Primitive))
			{
				return;
			}
			TestTrue(TEXT("no collision"), Primitive->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestFalse(TEXT("no shadow"), Primitive->CastShadow);
			TestFalse(TEXT("no navigation"), Primitive->CanEverAffectNavigation());
		}
	});

#if WITH_EDITOR
	It("keeps the glow and tunnel MIDs across a re-placement", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning());
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* Ring = Expressway->GetWarpGate(0);
		UMaterialInstanceDynamic* EnergyMid = Ring ? Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(1)) : nullptr;
		UMaterialInstanceDynamic* TunnelMid = Expressway->GetTunnelMaterial();
		if (!TestNotNull(TEXT("the energy MID"), EnergyMid) || !TestNotNull(TEXT("the tunnel MID"), TunnelMid))
		{
			return;
		}

		Expressway->WarpGateEnergyIntensity = 4.25f;
		Expressway->TunnelOpacity = 0.7f;
		Expressway->RerunConstructionScripts();

		TestTrue(TEXT("the energy slot keeps its MID"), Ring->GetMaterial(1) == EnergyMid);
		TestTrue(TEXT("the tunnel keeps its MID"), Expressway->GetTunnelMaterial() == TunnelMid);
		float Value = 0.0f;
		if (TestTrue(TEXT("the energy Intensity is readable"),
			EnergyMid->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Intensity")), Value)))
		{
			TestEqual(TEXT("the reused energy MID takes the new intensity"), Value, 4.25f, 1.0e-6f);
		}
		if (TestTrue(TEXT("the tunnel Opacity is readable"),
			TunnelMid->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Opacity")), Value)))
		{
			TestEqual(TEXT("the reused tunnel MID takes the new opacity"), Value, 0.7f, 1.0e-6f);
		}
	});

	It("falls back to the mesh's own material for a cleared glow and hides a cleared tunnel", [this]()
	{
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, MakeTuning());
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		UStaticMeshComponent* Ring = Expressway->GetWarpGate(0);
		UStaticMeshComponent* TunnelWall = Expressway->GetTunnelWall();
		if (!TestNotNull(TEXT("the ring"), Ring) || !TestNotNull(TEXT("the tunnel wall"), TunnelWall))
		{
			return;
		}
		TestNotNull(TEXT("the energy slot starts as a MID"), Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(1)));
		TestNotNull(TEXT("the tunnel starts as a MID"),
			Cast<UMaterialInstanceDynamic>(TunnelWall->GetMaterial(0)));

		Expressway->WarpGateEnergyMaterial = nullptr;
		Expressway->TunnelWallMaterial = nullptr;
		Expressway->RerunConstructionScripts();

		// A cleared glow material falls back to the mesh's own slot material instead of keeping the old MID...
		TestNull(TEXT("the energy slot no longer holds a MID"), Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(1)));
		TestTrue(TEXT("the energy slot is the mesh's own material"),
			Ring->GetMaterial(1) == (Ring->GetStaticMesh() ? Ring->GetStaticMesh()->GetMaterial(1) : nullptr));
		// ...but no tunnel material means no tunnel: the wall and both funnels hide rather than showing the mesh's
		// own material (the ruling).
		TestNull(TEXT("GetTunnelMaterial is null"), Expressway->GetTunnelMaterial());
		for (USceneComponent* Part : GetTunnelParts(*Expressway))
		{
			if (!TestNotNull(TEXT("a tunnel part"), Part))
			{
				return;
			}
			TestFalse(TEXT("the tunnel hides without a material"), Part->GetVisibleFlag());
		}
	});
#endif // WITH_EDITOR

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
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			if (UStaticMeshComponent* Ring = Expressway->GetGateRing(GateIndex))
			{
				TestFalse(TEXT("ring hidden"), Ring->GetVisibleFlag());
			}
			if (UProceduralMeshComponent* Funnel = Expressway->GetFunnelMesh(GateIndex))
			{
				TestEqual(TEXT("no funnel section"), Funnel->GetNumSections(), 0);
			}
			if (UStaticMeshComponent* GateField = Expressway->GetGateFieldSphere(GateIndex))
			{
				TestFalse(TEXT("gate field hidden"), GateField->GetVisibleFlag());
			}
		}
		// Even switched on, a degenerate shape has no gravity range to shell.
		Expressway->SetShowGravityRange(true);
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			if (UStaticMeshComponent* GateField = Expressway->GetGateFieldSphere(GateIndex))
			{
				TestFalse(TEXT("degenerate gate field stays hidden"), GateField->GetVisibleFlag());
			}
			if (UStaticMeshComponent* TubeFieldEnd = Expressway->GetTubeFieldEndSphere(GateIndex))
			{
				TestFalse(TEXT("degenerate tube field stays hidden"), TubeFieldEnd->GetVisibleFlag());
			}
		}
		if (UStaticMeshComponent* TubeFieldCylinder = Expressway->GetTubeFieldCylinder())
		{
			TestFalse(TEXT("degenerate tube field cylinder stays hidden"), TubeFieldCylinder->GetVisibleFlag());
		}

		const SKKBExpresswayMath::FProbe GateProbe = SKKBExpresswayMath::Probe(ExpresswayShape, ExpresswayShape.GateACm);
		TestFalse(TEXT("probe axis finite"), GateProbe.Axis.ContainsNaN());
		TestFalse(TEXT("probe along finite"), FMath::IsNaN(GateProbe.AlongCm));
		TestFalse(TEXT("probe offset finite"), GateProbe.OffsetCm.ContainsNaN());
	});

	It("reads each expressway's own shape and tuning asset", [this]()
	{
		USKKBExpresswayTuning* NarrowTuning = MakeTuning();
		USKKBExpresswayTuning* WideTuning = MakeTuning();

		ASKKBExpressway* Narrow = SpawnExpressway(FTransform::Identity, NarrowTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateRadiusM = 15.f;
				Actor.TubeRadiusM = 15.f;
			});
		ASKKBExpressway* Wide = SpawnExpressway(FTransform(FVector(0.0, 5000.0, 0.0)), WideTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.GateRadiusM = 30.f;
				Actor.TubeRadiusM = 20.f;
			});
		if (!TestNotNull(TEXT("narrow expressway"), Narrow) || !TestNotNull(TEXT("wide expressway"), Wide))
		{
			return;
		}

		TestTrue(TEXT("each expressway reads its own tuning asset"),
			&Narrow->GetTuning() == NarrowTuning && &Wide->GetTuning() == WideTuning);
		TestEqual(TEXT("narrow gate radius, cm"), Narrow->GetShape().GateRadiusCm, 1500.0, 1.0e-3);
		TestEqual(TEXT("wide gate radius, cm"), Wide->GetShape().GateRadiusCm, 3000.0, 1.0e-3);
		TestEqual(TEXT("wide tube radius, cm"), Wide->GetShape().TubeRadiusCm, 2000.0, 1.0e-3);
		TestTrue(TEXT("the two shapes differ"), Narrow->GetShape().GateRadiusCm != Wide->GetShape().GateRadiusCm);
	});

	It("reads each expressway's own shape when two share one tuning", [this]()
	{
		// The shape belongs to the actor, so two expressways can differ while flying the same feel.
		USKKBExpresswayTuning* SharedTuning = MakeTuning();
		ASKKBExpressway* Narrow = SpawnExpressway(FTransform::Identity, SharedTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.TubeRadiusM = 20.f;
			});
		ASKKBExpressway* Wide = SpawnExpressway(FTransform(FVector(0.0, 5000.0, 0.0)), SharedTuning,
			FVector(200000.0, 0.0, 0.0), 150.f, 8.f, [](ASKKBExpressway& Actor)
			{
				Actor.TubeRadiusM = 35.f;
			});
		if (!TestNotNull(TEXT("narrow expressway"), Narrow) || !TestNotNull(TEXT("wide expressway"), Wide)
			|| !TestNotNull(TEXT("narrow tube mesh"), Narrow->GetTubeMesh())
			|| !TestNotNull(TEXT("wide tube mesh"), Wide->GetTubeMesh()))
		{
			return;
		}

		TestTrue(TEXT("both expressways fly the same asset"), Narrow->Tuning == Wide->Tuning);
		TestEqual(TEXT("narrow tube radius, cm"), Narrow->GetShape().TubeRadiusCm, 2000.0, 1.0e-3);
		TestEqual(TEXT("wide tube radius, cm"), Wide->GetShape().TubeRadiusCm, 3500.0, 1.0e-3);
		// The bounds are world space and the wide one is offset in Y, so read the half-extent, not Max.Y.
		TestEqual(TEXT("narrow tube mesh radius, cm"), Narrow->GetTubeMesh()->Bounds.BoxExtent.Y, 2000.0, 1.0);
		TestEqual(TEXT("wide tube mesh radius, cm"), Wide->GetTubeMesh()->Bounds.BoxExtent.Y, 3500.0, 1.0);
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
