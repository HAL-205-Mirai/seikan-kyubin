#include "Misc/AutomationTest.h"

#include <limits>

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "Ship/SKKBShipModelMotion.h"
#include "Ship/SKKBShipModelMotionComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipModelMotionComponentSpec, "SKKB.Ship.ModelMotionComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A bare game world, like the parts spec's: no game mode and no player controller. */
	UWorld* World = nullptr;

	/** The temp tunings this test made; AfterEach discards them. */
	FSKKBShipTempTunings TempTunings;

	/** The engine cube, 100 cm across and centred on its origin; every mesh here is a copy of it. */
	UStaticMesh* Cube = nullptr;

	/** The copies this test made: the transient package owns them and the ship's properties keep them alive. */
	TArray<UStaticMesh*> Copies;

	/**
	 * A USKKBShipTuning asset in /Temp, never the designers' asset, with the motion numbers these tests' expectations
	 * are worked out from pinned so a change to the game's defaults cannot move them.
	 */
	USKKBShipTuning* MakeTuning()
	{
		USKKBShipTuning* Tuning = TempTunings.Make(TEXT("MotionTuning"));
		if (Tuning)
		{
			Tuning->ModelYawDeg = -90.f;
			Tuning->ModelRadiusM = 2.f;
			Tuning->WingSwingMaxDeg = 8.f;
			Tuning->WingSwingGainDegPerMs2 = 0.1f;
			Tuning->WingSwingFrequencyHz = 2.f;
			Tuning->WingSwingDampingRatio = 0.4f;
			Tuning->DishYawSpeedDegS = 45.f;
			Tuning->DishPitchMinDeg = 0.f;
			Tuning->DishPitchMaxDeg = 40.f;
			Tuning->DishPitchPeriodS = 4.f;
		}
		return Tuning;
	}

	/** A copy of the engine cube in the transient package; the engine asset itself never gets a socket. */
	UStaticMesh* CopyCube(const TCHAR* Name)
	{
		UStaticMesh* Copy = Cube ? DuplicateObject<UStaticMesh>(Cube, GetTransientPackage(), FName(Name)) : nullptr;
		if (Copy)
		{
			Copies.Add(Copy);
		}
		return Copy;
	}

	/**
	 * A copy of the cube whose bounds are a box of HalfSizeCm around OffsetCm in its own frame: a swapped mesh whose
	 * bounds centre moves the wing's reference point while the model's union box stays the same.
	 */
	UStaticMesh* CopyCubeWithBounds(const TCHAR* Name, const FVector& OffsetCm, const double HalfSizeCm)
	{
		UStaticMesh* Copy = CopyCube(Name);
		if (Copy)
		{
			const FVector Extent(HalfSizeCm);
			Copy->SetExtendedBounds(FBoxSphereBounds(OffsetCm, Extent, Extent.Size()));
		}
		return Copy;
	}

	/** Adds a socket at Location (cm, Mesh's own frame) to a mesh copy. */
	static void AddSocket(UStaticMesh* Mesh, const FName Name, const FVector& Location)
	{
		if (!Mesh)
		{
			return;
		}
		UStaticMeshSocket* Socket = NewObject<UStaticMeshSocket>(Mesh);
		Socket->SocketName = Name;
		Socket->RelativeLocation = Location;
		Mesh->AddSocket(Socket);
	}

	/** A hull copy with the three sockets the parts hang on. */
	UStaticMesh* MakeHull(const TCHAR* Name)
	{
		UStaticMesh* Hull = CopyCube(Name);
		AddSocket(Hull, ASKKBShipPawn::WingLeft, FVector(50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::WingRight, FVector(-50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::DishBase, FVector(0.0, 0.0, 50.0));
		return Hull;
	}

	/** A dish base copy with the dish's socket. */
	UStaticMesh* MakeDishBase(const TCHAR* Name)
	{
		UStaticMesh* DishBase = CopyCube(Name);
		AddSocket(DishBase, ASKKBShipPawn::Dish, FVector(0.0, 0.0, 50.0));
		return DishBase;
	}

	/** Spawns the ship deferred, so the meshes and tuning are the authored properties construction reads. */
	ASKKBShipPawn* SpawnWithParts(UStaticMesh* Hull, UStaticMesh* WingLeft, UStaticMesh* WingRight,
		UStaticMesh* DishBase, UStaticMesh* Dish, USKKBShipTuning* Tuning)
	{
		ASKKBShipPawn* Ship = World
			? World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity)
			: nullptr;
		if (!Ship)
		{
			return nullptr;
		}
		Ship->ShipModelMesh = Hull;
		Ship->ShipWingLeftMesh = WingLeft;
		Ship->ShipWingRightMesh = WingRight;
		Ship->ShipDishBaseMesh = DishBase;
		Ship->ShipDishMesh = Dish;
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(FTransform::Identity);
		return Ship;
	}

	/** Registers a motion component on Ship the way the pawn registers its subobject; a bare world never begins play. */
	USKKBShipModelMotionComponent* AddMotion(ASKKBShipPawn* Ship)
	{
		if (!Ship)
		{
			return nullptr;
		}
		USKKBShipModelMotionComponent* Motion = NewObject<USKKBShipModelMotionComponent>(Ship);
		if (Motion)
		{
			Motion->RegisterComponent();
		}
		TestTrue(TEXT("the motion component registers"), Motion && Motion->IsRegistered());
		return Motion;
	}

	/** Steps the component Count frames of 1/60 s, without moving the ship. */
	static void StepMotionTimes(USKKBShipModelMotionComponent* Motion, int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Motion->StepMotion(1.f / 60.f);
		}
	}

	/** Puts the visual root at HeightCm along world Z, upright. */
	static void SetRootHeight(const ASKKBShipPawn* Ship, const double HeightCm)
	{
		if (USceneComponent* Root = Ship ? Ship->GetVisualRoot() : nullptr)
		{
			Root->SetWorldLocation(FVector(0.0, 0.0, HeightCm));
		}
	}

	/** Rolls the visual root about its own X from rest, holding its origin. */
	static void SetRootRoll(const ASKKBShipPawn* Ship, const double RollDeg)
	{
		if (USceneComponent* Root = Ship ? Ship->GetVisualRoot() : nullptr)
		{
			Root->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator(0.0, 0.0, RollDeg));
		}
	}

	/**
	 * The wing's reference point in the world, exactly as the component measures it: the visual root's world transform,
	 * the part's rest transform and the wing mesh's bounds origin.
	 */
	static FVector WingReferencePoint(const ASKKBShipPawn* Ship, const ESKKBShipPart Wing)
	{
		const USceneComponent* Root = Ship ? Ship->GetVisualRoot() : nullptr;
		const UStaticMesh* Mesh = Ship ? Ship->GetPartMesh(Wing) : nullptr;
		if (!Root || !Mesh)
		{
			return FVector::ZeroVector;
		}
		return Root->GetComponentTransform().TransformPosition(
			Ship->ComputePartRestTransform(Wing).TransformPosition(Mesh->GetBounds().Origin));
	}

	/** WitnessPoint (cm, Part's own frame) in the visual root's frame. */
	static FVector WitnessInRoot(const ASKKBShipPawn* Ship, const ESKKBShipPart Part, const FVector& WitnessPoint)
	{
		const USceneComponent* Component = Ship ? Ship->GetPartComponent(Part) : nullptr;
		const USceneComponent* Root = Ship ? Ship->GetVisualRoot() : nullptr;
		if (!Component || !Root)
		{
			return FVector::ZeroVector;
		}
		return Root->GetComponentTransform().InverseTransformPosition(
			Component->GetComponentTransform().TransformPosition(WitnessPoint));
	}

END_DEFINE_SPEC(FSKKBShipModelMotionComponentSpec)

void FSKKBShipModelMotionComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		TestNotNull(TEXT("test world"), World);
		TestNotNull(TEXT("the engine cube"), Cube);
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		Copies.Reset();
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("keeps the wings level at rest", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("RestHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("RestDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("RestWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("RestWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("RestDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		StepMotionTimes(Motion, 120);

		TestEqual(TEXT("the left wing stays level"), Motion->GetWingAngleDeg(true), 0.f, 0.f);
		TestEqual(TEXT("the right wing stays level"), Motion->GetWingAngleDeg(false), 0.f, 0.f);
	});

	It("swings both wings down when the model accelerates up", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("UpHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("UpDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("UpWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("UpWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("UpDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		// Constant 30 m/s^2 up: Z = 0.5 * 3000 cm/s^2 * t^2.
		for (int32 StepIndex = 1; StepIndex <= 60; ++StepIndex)
		{
			const double TimeS = StepIndex / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
		}

		const float LeftAngle = Motion->GetWingAngleDeg(true);
		const float RightAngle = Motion->GetWingAngleDeg(false);
		TestTrue(*FString::Printf(TEXT("the left wing swings down: %.4f"), LeftAngle), LeftAngle < -1.f);
		TestTrue(*FString::Printf(TEXT("the right wing swings down: %.4f"), RightAngle), RightAngle < -1.f);
		TestEqual(TEXT("the wings swing alike"), LeftAngle, RightAngle, 1e-3f);
	});

	It("swings the wings opposite ways in a roll", [this]()
	{
		// Hull and wings only: without the dish on top the model box is centred on Z 0, so both reference points lie in
		// the roll plane and only the roll drives them.
		UStaticMesh* Hull = MakeHull(TEXT("RollHull"));
		UStaticMesh* WingLeft = CopyCube(TEXT("RollWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("RollWingRight"));
		USKKBShipTuning* Tuning = MakeTuning();
		if (Tuning)
		{
			Tuning->ModelRadiusM = 2.6f;
		}
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, nullptr, nullptr, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		// The three-cube union, worked out from the boxes: corners at X +-100, Y +-50, Z +-50.
		TestEqual(TEXT("the fixture's union radius"), Ship->ComputeModelLocalBounds().SphereRadius, 122.4745, 1e-3);
		TestEqual(TEXT("the model's scale"), Ship->ComputeModelTransform().GetScale3D().X, 2.122891, 1e-3);

		// Constant 20 rad/s^2 about the visual root's X from rest; the last sample is at 29/60 s.
		for (int32 SampleIndex = 0; SampleIndex < 30; ++SampleIndex)
		{
			const double TimeS = SampleIndex / 60.0;
			SetRootRoll(Ship, FMath::RadiansToDegrees(0.5 * 20.0 * TimeS * TimeS));
			Motion->StepMotion(1.f / 60.f);
		}

		const float LeftAngle = Motion->GetWingAngleDeg(true);
		const float RightAngle = Motion->GetWingAngleDeg(false);
		TestEqual(TEXT("the left wing's swing"), FMath::Abs(LeftAngle), 3.678f, 0.1f);
		TestEqual(TEXT("the right wing's swing"), FMath::Abs(RightAngle), 3.678f, 0.1f);
		TestTrue(*FString::Printf(TEXT("the wings swing opposite ways: %.4f and %.4f"), LeftAngle, RightAngle),
			LeftAngle * RightAngle < 0.f);
		TestTrue(*FString::Printf(TEXT("the swings cancel: %.4f"), LeftAngle + RightAngle),
			FMath::Abs(LeftAngle + RightAngle) < 0.05f);
	});

	It("points positive angles tip up", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("TipHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("TipDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("TipWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("TipWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("TipDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		// The outward witness of each wing: the edge of its bounds on its own outward side.
		const FVector LeftWitness(WingLeft ? WingLeft->GetBounds().GetBox().Max.X : 0.0, 0.0, 0.0);
		const FVector RightWitness(WingRight ? WingRight->GetBounds().GetBox().Min.X : 0.0, 0.0, 0.0);
		const double LeftZAtRest = WitnessInRoot(Ship, ESKKBShipPart::WingLeft, LeftWitness).Z;
		const double RightZAtRest = WitnessInRoot(Ship, ESKKBShipPart::WingRight, RightWitness).Z;

		// Constant 30 m/s^2 down.
		for (int32 StepIndex = 1; StepIndex <= 60; ++StepIndex)
		{
			const double TimeS = StepIndex / 60.0;
			SetRootHeight(Ship, -0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
		}

		TestTrue(*FString::Printf(TEXT("the left angle is positive: %.4f"), Motion->GetWingAngleDeg(true)),
			Motion->GetWingAngleDeg(true) > 0.f);
		TestTrue(*FString::Printf(TEXT("the right angle is positive: %.4f"), Motion->GetWingAngleDeg(false)),
			Motion->GetWingAngleDeg(false) > 0.f);
		const double LeftZNow = WitnessInRoot(Ship, ESKKBShipPart::WingLeft, LeftWitness).Z;
		const double RightZNow = WitnessInRoot(Ship, ESKKBShipPart::WingRight, RightWitness).Z;
		TestTrue(*FString::Printf(TEXT("the left tip rose: %.3f -> %.3f"), LeftZAtRest, LeftZNow), LeftZNow > LeftZAtRest);
		TestTrue(*FString::Printf(TEXT("the right tip rose: %.3f -> %.3f"), RightZAtRest, RightZNow), RightZNow > RightZAtRest);
	});

	It("zeroes on a direct reset and measures nothing across the jump", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("ResetHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("ResetDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("ResetWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("ResetWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("ResetDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		for (int32 StepIndex = 1; StepIndex <= 30; ++StepIndex)
		{
			const double TimeS = StepIndex / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
		}
		TestTrue(TEXT("the accelerate left a swing to clear"), FMath::Abs(Motion->GetWingAngleDeg(true)) > 0.01f);

		Motion->ResetMotion();
		TestEqual(TEXT("the left wing is level at once"), Motion->GetWingAngleDeg(true), 0.f, 0.f);
		TestEqual(TEXT("the right wing is level at once"), Motion->GetWingAngleDeg(false), 0.f, 0.f);
		const USceneComponent* LeftWing = Ship->GetPartComponent(ESKKBShipPart::WingLeft);
		const USceneComponent* RightWing = Ship->GetPartComponent(ESKKBShipPart::WingRight);
		TestTrue(TEXT("the left wing's rotation is level at once"),
			LeftWing && LeftWing->GetRelativeRotation().IsNearlyZero(1e-4f));
		TestTrue(TEXT("the right wing's rotation is level at once"),
			RightWing && RightWing->GetRelativeRotation().IsNearlyZero(1e-4f));

		// A 1 km jump: the dropped history must not read as acceleration on the next two steps.
		SetRootHeight(Ship, 100000.0);
		for (int32 StepIndex = 0; StepIndex < 2; ++StepIndex)
		{
			Motion->StepMotion(1.f / 60.f);
			TestEqual(*FString::Printf(TEXT("step %d: the left wing stays level"), StepIndex),
				Motion->GetWingAngleDeg(true), 0.f, 0.f);
			TestEqual(*FString::Printf(TEXT("step %d: the right wing stays level"), StepIndex),
				Motion->GetWingAngleDeg(false), 0.f, 0.f);
			TestEqual(*FString::Printf(TEXT("step %d: nothing is measured on the left"), StepIndex),
				Motion->GetWingAccelUpMs2(true), 0.f, 0.f);
			TestEqual(*FString::Printf(TEXT("step %d: nothing is measured on the right"), StepIndex),
				Motion->GetWingAccelUpMs2(false), 0.f, 0.f);
		}
	});

	It("turns and tilts the radar", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("RadarHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("RadarDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("RadarWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("RadarWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("RadarDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		// The dish facing +Y: a point 50 cm out along it proves which way a positive pitch moves the dish.
		const FVector DishWitness(0.0, 50.0, 0.0);
		const USceneComponent* DishComponent = Ship->GetPartComponent(ESKKBShipPart::Dish);
		const USceneComponent* DishBaseComponent = Ship->GetPartComponent(ESKKBShipPart::DishBase);
		const double WitnessZAtRest = WitnessInRoot(Ship, ESKKBShipPart::Dish, DishWitness).Z;
		const double DishScale = DishComponent ? DishComponent->GetComponentScale().Z : 1.0;

		// 45 deg/s: one second turns it 45 deg; the 4 s sweep reaches its top at half of it.
		StepMotionTimes(Motion, 60);
		TestEqual(TEXT("the yaw after 1 s"), Motion->GetDishYawDeg(), 45.f, 1e-3f);
		TestTrue(TEXT("the dish base turned"),
			DishBaseComponent && FMath::IsNearlyEqual(DishBaseComponent->GetRelativeRotation().Yaw, 45.f, 1e-3f));

		StepMotionTimes(Motion, 60);
		TestEqual(TEXT("the pitch at half the sweep"), Motion->GetDishPitchDeg(), 40.f, 1e-3f);
		const FRotator DishRotation = DishComponent ? DishComponent->GetRelativeRotation() : FRotator::ZeroRotator;
		TestTrue(*FString::Printf(TEXT("the dish tilts up by a negative roll: %s"), *DishRotation.ToString()),
			FMath::IsNearlyZero(DishRotation.Pitch, 1e-3f) && FMath::IsNearlyZero(DishRotation.Yaw, 1e-3f)
			&& FMath::IsNearlyEqual(DishRotation.Roll, -40.f, 1e-3f));
		const double WitnessZNow = WitnessInRoot(Ship, ESKKBShipPart::Dish, DishWitness).Z;
		TestEqual(*FString::Printf(TEXT("the witness rose from %.3f to %.3f"), WitnessZAtRest, WitnessZNow),
			WitnessZNow - WitnessZAtRest, 50.0 * FMath::Sin(FMath::DegreesToRadians(40.0)) * DishScale, 1e-2);
	});

	It("uses edited radar numbers next step", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("RadarEditHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("RadarEditDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("RadarEditWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("RadarEditWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("RadarEditDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion)
			|| !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		StepMotionTimes(Motion, 60);
		Tuning->DishYawSpeedDegS = 90.f;
		Motion->StepMotion(1.f / 60.f);
		TestEqual(TEXT("the edited speed applies from the next step"), Motion->GetDishYawDeg(),
			SKKBDishMotion::YawDeg(61.0 / 60.0, 90.f), 1e-3f);

		Tuning->DishPitchMaxDeg = 20.f;
		Motion->StepMotion(1.f / 60.f);
		TestTrue(*FString::Printf(TEXT("the edited range caps the pitch: %.4f"), Motion->GetDishPitchDeg()),
			Motion->GetDishPitchDeg() <= 20.f + 1e-4f);
	});

	It("clamps hand-edited wing numbers to the panel's range", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		// A hand-edited asset can hold values the details panel would not: the conversion must clamp them, and a zero
		// frequency must become the panel's floor rather than stop the spring.
		Tuning->WingSwingFrequencyHz = 50.f;
		Tuning->WingSwingDampingRatio = 0.f;
		const FSKKBWingSwingParams High = SKKBMakeWingSwingParams(*Tuning);
		TestEqual(TEXT("50 Hz clamps to 10"), High.FrequencyHz, 10.f, 0.f);
		TestEqual(TEXT("zero damping clamps to 0.05"), High.DampingRatio, 0.05f, 0.f);

		Tuning->WingSwingFrequencyHz = 0.f;
		Tuning->WingSwingDampingRatio = 9.f;
		const FSKKBWingSwingParams Low = SKKBMakeWingSwingParams(*Tuning);
		TestEqual(TEXT("zero frequency clamps to 0.1, not 0"), Low.FrequencyHz, 0.1f, 0.f);
		TestEqual(TEXT("damping 9 clamps to 3"), Low.DampingRatio, 3.f, 0.f);
	});

	It("uses an edited wing number next step", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("WingEditHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("WingEditDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("WingEditWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("WingEditWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("WingEditDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion)
			|| !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		// A big up acceleration swings the wings well past the new limit.
		for (int32 StepIndex = 1; StepIndex <= 60; ++StepIndex)
		{
			const double TimeS = StepIndex / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
		}
		TestTrue(TEXT("the wings swing past the coming limit"), FMath::Abs(Motion->GetWingAngleDeg(true)) > 2.5f);

		Tuning->WingSwingMaxDeg = 2.f;
		for (int32 StepIndex = 0; StepIndex < 5; ++StepIndex)
		{
			const double TimeS = (61 + StepIndex) / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
			TestTrue(*FString::Printf(TEXT("step %d: the left wing is within the limit: %.4f"),
				StepIndex, Motion->GetWingAngleDeg(true)), FMath::Abs(Motion->GetWingAngleDeg(true)) <= 2.f + 1e-4f);
			TestTrue(*FString::Printf(TEXT("step %d: the right wing is within the limit: %.4f"),
				StepIndex, Motion->GetWingAngleDeg(false)), FMath::Abs(Motion->GetWingAngleDeg(false)) <= 2.f + 1e-4f);
		}
	});

	It("skips parts without meshes", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("EmptyHull"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, nullptr, nullptr, nullptr, nullptr, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		StepMotionTimes(Motion, 10);
		TestEqual(TEXT("every step ran"), Motion->GetStepCount(), static_cast<int64>(10));
		TestEqual(TEXT("no wing means no swing on the left"), Motion->GetWingAngleDeg(true), 0.f, 0.f);
		TestEqual(TEXT("no wing means no swing on the right"), Motion->GetWingAngleDeg(false), 0.f, 0.f);
	});

	It("exposes its telemetry", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("TelemetryHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("TelemetryDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("TelemetryWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("TelemetryWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("TelemetryDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		// The same reference positions through a stand-alone filter and the component: the readings must agree.
		FSKKBPointAccel Probe;
		double ProbeAccelUp = 0.0;
		for (int32 StepIndex = 1; StepIndex <= 10; ++StepIndex)
		{
			const double TimeS = StepIndex / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
			const FVector ProbeAccel = Probe.Step(WingReferencePoint(Ship, ESKKBShipPart::WingLeft), 1.f / 60.f);
			ProbeAccelUp = FVector::DotProduct(ProbeAccel,
				Ship->GetVisualRoot()->GetComponentTransform().GetUnitAxis(EAxis::Z));
		}

		TestEqual(TEXT("the step count"), Motion->GetStepCount(), static_cast<int64>(10));
		TestEqual(TEXT("the last frame's length"), Motion->GetLastStepDt(), 1.f / 60.f, 1e-6f);
		TestEqual(TEXT("the left acceleration matches the stand-alone filter"),
			Motion->GetWingAccelUpMs2(true), static_cast<float>(ProbeAccelUp), 1e-4f);
	});

	It("drops the measurement when the model transform changes", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("ResizeHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("ResizeDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("ResizeWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("ResizeWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("ResizeDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		// The ship's own component: ApplyShipTuning resets this one, not a test-added copy.
		USKKBShipModelMotionComponent* Motion = Ship->ModelMotion;
		if (!TestNotNull(TEXT("the ship's motion component"), Motion))
		{
			return;
		}

		// Constant 30 m/s^2 up for 0.5 s: the wings swing well past a degree.
		for (int32 StepIndex = 1; StepIndex <= 30; ++StepIndex)
		{
			const double TimeS = StepIndex / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
		}
		TestTrue(TEXT("the climb left a swing"), FMath::Abs(Motion->GetWingAngleDeg(true)) > 1.f);
		TestTrue(TEXT("the climb left a reading"), FMath::Abs(Motion->GetWingAccelUpMs2(true)) > 1.f);

		// Doubling the model radius moves both wing reference points in one frame. Read as a velocity it would be a
		// huge acceleration that pins the wings at their stop, so the measurement must restart instead.
		Tuning->ModelRadiusM *= 2.f;
		Tuning->NotifyEdited();
		TestTrue(TEXT("the edit applies"), Ship->RefreshTuningIfChanged());
		for (int32 StepIndex = 0; StepIndex < 2; ++StepIndex)
		{
			const double TimeS = (31 + StepIndex) / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
			TestEqual(*FString::Printf(TEXT("step %d: nothing is measured on the left"), StepIndex),
				Motion->GetWingAccelUpMs2(true), 0.f, 0.f);
			TestEqual(*FString::Printf(TEXT("step %d: nothing is measured on the right"), StepIndex),
				Motion->GetWingAccelUpMs2(false), 0.f, 0.f);
		}
		for (int32 StepIndex = 0; StepIndex < 30; ++StepIndex)
		{
			const double TimeS = (33 + StepIndex) / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
			TestTrue(*FString::Printf(TEXT("step %d: the left wing stays off the stop: %.4f"), StepIndex,
				Motion->GetWingAngleDeg(true)), FMath::Abs(Motion->GetWingAngleDeg(true)) < Tuning->WingSwingMaxDeg);
			TestTrue(*FString::Printf(TEXT("step %d: the right wing stays off the stop: %.4f"), StepIndex,
				Motion->GetWingAngleDeg(false)), FMath::Abs(Motion->GetWingAngleDeg(false)) < Tuning->WingSwingMaxDeg);
		}
		TestTrue(*FString::Printf(TEXT("the wings are still swinging: %.4f"), Motion->GetWingAngleDeg(true)),
			FMath::Abs(Motion->GetWingAngleDeg(true)) > 1.f);
	});

	It("drops the measurement when a wing mesh's bounds move", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("SwapHull"));
		UStaticMesh* WingLeft = CopyCube(TEXT("SwapWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("SwapWingRight"));
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the hull"), Hull))
		{
			return;
		}
		// A hull whose bounds contain the wings, so the wings' boxes do not set the union's edges: a smaller wing
		// whose bounds move stays inside the model's box, and the model transform stays the same.
		const FVector HullExtent(200.0);
		Hull->SetExtendedBounds(FBoxSphereBounds(FVector::ZeroVector, HullExtent, HullExtent.Size()));
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, nullptr, nullptr, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		// The ship's own component: ApplyShipTuning resets this one, not a test-added copy.
		USKKBShipModelMotionComponent* Motion = Ship->ModelMotion;
		if (!TestNotNull(TEXT("the ship's motion component"), Motion))
		{
			return;
		}

		// Constant 30 m/s^2 up for 0.5 s: the wings swing and both filters hold history.
		for (int32 StepIndex = 1; StepIndex <= 30; ++StepIndex)
		{
			const double TimeS = StepIndex / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
		}
		TestTrue(TEXT("the climb left a reading"), FMath::Abs(Motion->GetWingAccelUpMs2(false)) > 1.f);
		const FTransform ModelBefore = Ship->GetShipModel()->GetRelativeTransform();
		const FBox BoxBefore = Ship->GetModelBox();

		// A smaller mesh whose bounds centre is 50 cm up in its own frame, inside the hull's box: the union box and
		// with it the model transform stay the same, but the right wing's reference point jumps up half a metre of
		// mesh. Read as acceleration that is a hard slam that pins the wing at its stop, so the measurement must
		// restart.
		UStaticMesh* Moved = CopyCubeWithBounds(TEXT("SwapWingRightMoved"), FVector(0.0, 0.0, 50.0), 25.0);
		if (!TestNotNull(TEXT("the moved wing mesh"), Moved))
		{
			return;
		}
		Ship->ShipWingRightMesh = Moved;
		Ship->ApplyShipTuning();
		TestTrue(TEXT("the model transform stayed the same"),
			Ship->GetShipModel()->GetRelativeTransform().Equals(ModelBefore, 1e-3));
		TestTrue(*FString::Printf(TEXT("the model box stayed the same: %s vs %s"),
			*Ship->GetModelBox().ToString(), *BoxBefore.ToString()),
			Ship->GetModelBox().Min.Equals(BoxBefore.Min, 1e-3) && Ship->GetModelBox().Max.Equals(BoxBefore.Max, 1e-3));

		for (int32 StepIndex = 0; StepIndex < 2; ++StepIndex)
		{
			const double TimeS = (31 + StepIndex) / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
			TestEqual(*FString::Printf(TEXT("step %d: nothing is measured on the right"), StepIndex),
				Motion->GetWingAccelUpMs2(false), 0.f, 0.f);
		}
		for (int32 StepIndex = 0; StepIndex < 30; ++StepIndex)
		{
			const double TimeS = (33 + StepIndex) / 60.0;
			SetRootHeight(Ship, 0.5 * 3000.0 * TimeS * TimeS);
			Motion->StepMotion(1.f / 60.f);
			TestTrue(*FString::Printf(TEXT("step %d: the right wing stays off the stop: %.4f"), StepIndex,
				Motion->GetWingAngleDeg(false)), FMath::Abs(Motion->GetWingAngleDeg(false)) < Tuning->WingSwingMaxDeg);
		}
	});

	It("ignores a non-finite step", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("NaNHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("NaNDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("NaNWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("NaNWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("NaNDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		USKKBShipModelMotionComponent* Motion = AddMotion(Ship);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the motion component"), Motion))
		{
			return;
		}

		StepMotionTimes(Motion, 10);
		const int64 Steps = Motion->GetStepCount();
		const float LeftAngle = Motion->GetWingAngleDeg(true);
		const float DishYaw = Motion->GetDishYawDeg();
		const float LastStepDt = Motion->GetLastStepDt();

		// A NaN frame time must not reach the spring, the filter or the radar: the step does nothing at all.
		Motion->StepMotion(std::numeric_limits<float>::quiet_NaN());
		TestEqual(TEXT("a NaN step runs nothing"), Motion->GetStepCount(), Steps);
		TestEqual(TEXT("a NaN step keeps the angle"), Motion->GetWingAngleDeg(true), LeftAngle, 0.f);
		TestEqual(TEXT("a NaN step keeps the radar"), Motion->GetDishYawDeg(), DishYaw, 0.f);
		TestEqual(TEXT("a NaN step keeps the last step time"), Motion->GetLastStepDt(), LastStepDt, 0.f);

		// An infinite frame time passes "Dt > 0"; it used to advance the radar's time to infinity and leave its
		// angles NaN for good. It must do nothing at all, like a NaN.
		Motion->StepMotion(std::numeric_limits<float>::infinity());
		TestEqual(TEXT("an infinite step runs nothing"), Motion->GetStepCount(), Steps);
		TestEqual(TEXT("an infinite step keeps the angle"), Motion->GetWingAngleDeg(true), LeftAngle, 0.f);
		TestTrue(*FString::Printf(TEXT("an infinite step keeps the radar: %.3f / %.3f"),
			Motion->GetDishYawDeg(), Motion->GetDishPitchDeg()),
			FMath::IsFinite(Motion->GetDishYawDeg()) && FMath::IsFinite(Motion->GetDishPitchDeg())
				&& Motion->GetDishYawDeg() == DishYaw);
		TestEqual(TEXT("an infinite step keeps the last step time"), Motion->GetLastStepDt(), LastStepDt, 0.f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
