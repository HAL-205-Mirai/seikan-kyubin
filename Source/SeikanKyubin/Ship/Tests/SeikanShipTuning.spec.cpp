#include "Misc/AutomationTest.h"

#include "Camera/CameraComponent.h"
#include "Misc/StringOutputDevice.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineDefines.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "Ship/SeikanShipAttachPoints.h"
#include "Ship/SeikanShipPawn.h"
#include "Ship/SeikanShipTuning.h"
#include "UObject/UnrealType.h"

#if WITH_EDITOR
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/Package.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipTuningSpec, "SeikanKyubin.Ship.Tuning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** Spawns a ship that runs its construction with Mesh as its body and Model as its visible model. */
	ASeikanShipPawn* SpawnShip(UStaticMesh* Mesh, UStaticMesh* Model, const float ModelRadiusM = 2.6f,
		const float CollisionRadiusM = 1.f)
	{
		if (!World)
		{
			return nullptr;
		}
		ASeikanShipPawn* Ship = World->SpawnActorDeferred<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(),
			FTransform::Identity);
		if (!Ship)
		{
			return nullptr;
		}
		// BodyMesh is protected in the plugin; its OnConstruction keeps a mesh already on the body when BodyMesh is
		// unset, so set the component's mesh the way a Blueprint's default would.
		Ship->GetBody()->SetStaticMesh(Mesh);
		Ship->ShipModelMesh = Model;
		Ship->ShipTuning->ModelRadiusM = ModelRadiusM;
		Ship->ShipTuning->CollisionRadiusM = CollisionRadiusM;
		Ship->FinishSpawning(FTransform::Identity);
		return Ship;
	}

	/** AFlightShipPawn::Tick is protected; AActor::Tick is public and virtual. */
	void TickShip(ASeikanShipPawn* Ship, float Dt)
	{
		if (Ship)
		{
			static_cast<AActor*>(Ship)->Tick(Dt);
		}
	}

	/** The mesh's first simple-collision sphere radius in cm, or -1 when it has none. */
	static float SphereRadiusCm(const UStaticMesh* Mesh)
	{
		const UBodySetup* BodySetup = Mesh ? Mesh->GetBodySetup() : nullptr;
		return BodySetup && BodySetup->AggGeom.SphereElems.Num() > 0
			? BodySetup->AggGeom.SphereElems[0].Radius
			: -1.f;
	}

	/** The constructor line seikan.Tune prints for one property of Container. */
	static FString FormatLine(const TCHAR* Path, const UStruct* Struct, const TCHAR* PropertyName, const void* Container)
	{
		const FProperty* Property = FindFProperty<FProperty>(Struct, FName(PropertyName));
		return Property ? SeikanShipTuningConsole::FormatLine(Path, *Property, Container) : FString(TEXT("<no property>"));
	}

END_DEFINE_SPEC(FSeikanShipTuningSpec)

void FSeikanShipTuningSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare game world, like the ship's other specs: no game mode and no player controller.
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("gives the ship the game's numbers and the plugin defaults everywhere else", [this]()
	{
		const USeikanShipTuning* Numbers = GetDefault<USeikanShipTuning>();
		if (!TestNotNull(TEXT("USeikanShipTuning defaults"), Numbers))
		{
			return;
		}

		// The prototype's speed (60 / 100 m/s), view (90 / 104 deg vertical at 16:9), model roll and camera.
		TestEqual(TEXT("TopSpeed"), Numbers->Control.TopSpeed, 60.f, 1e-4f);
		TestEqual(TEXT("AfterburnerMultiplier"), Numbers->Control.AfterburnerMultiplier, 100.f / 60.f, 1e-5f);
		TestEqual(TEXT("BaseFOV"), Numbers->Control.BaseFOV, 121.28f, 1e-4f);
		TestEqual(TEXT("AfterburnerFOVBonus"), Numbers->Control.AfterburnerFOVBonus, 11.27f, 1e-4f);
		TestEqual(TEXT("MaxVisualRoll"), Numbers->Control.MaxVisualRoll, 60.f, 1e-4f);
		// The prototype's chase camera at its distances (the team's choice of 2026-11-03, replacing decision 9's 5.5 / 1).
		TestTrue(TEXT("bChaseCamera"), Numbers->Control.bChaseCamera);
		TestEqual(TEXT("ArmLength"), Numbers->Control.ArmLength, 14.f, 1e-4f);
		TestEqual(TEXT("CameraHeight"), Numbers->Control.CameraHeight, 2.5f, 1e-4f);
		// The camera's inertia, which the prototype does not have.
		TestEqual(TEXT("CameraPositionDamping"), Numbers->Control.CameraPositionDamping, 0.6f, 1e-5f);
		TestEqual(TEXT("CameraLookLagSpeed"), Numbers->Control.CameraLookLagSpeed, 12.f, 1e-4f);
		TestEqual(TEXT("CameraLookDamping"), Numbers->Control.CameraLookDamping, 0.6f, 1e-5f);
		TestEqual(TEXT("CameraLookMaxOffsetDeg"), Numbers->Control.CameraLookMaxOffsetDeg, 8.f, 1e-4f);
		TestTrue(TEXT("bCameraLookLeads: the ship swings to the outside of a turn"), Numbers->Control.bCameraLookLeads);
		// The prototype's shake (game.ts camera.shakeAmplitude, burnShakeAmplitude).
		TestEqual(TEXT("CameraShakeAmplitude"), Numbers->Control.CameraShakeAmplitude, 0.03f, 1e-5f);
		TestEqual(TEXT("CameraBurnShakeAmplitude"), Numbers->Control.CameraBurnShakeAmplitude, 0.05f, 1e-5f);

		// The prototype's speed effects (game.ts trail, speedDust; speedDust.ts caps the flow at driftBoostSpeed x 1.5).
		TestEqual(TEXT("TrailMinSpeedMs"), Numbers->TrailMinSpeedMs, 20.f, 1e-4f);
		TestEqual(TEXT("TrailFullSpeedMs"), Numbers->TrailFullSpeedMs, 60.f, 1e-4f);
		TestEqual(TEXT("TrailFollowRate"), Numbers->TrailFollowRate, 10.f, 1e-4f);
		TestEqual(TEXT("TrailLifetimeS"), Numbers->TrailLifetimeS, 0.8f, 1e-5f);
		TestEqual(TEXT("TrailMaxLengthM"), Numbers->TrailMaxLengthM, 20.f, 1e-4f);
		TestEqual(TEXT("TrailJumpResetM"), Numbers->TrailJumpResetM, 40.f, 1e-4f);
		TestEqual(TEXT("TrailStartWidthM"), Numbers->TrailStartWidthM, 0.06f, 1e-5f);
		TestEqual(TEXT("TrailEndWidthM"), Numbers->TrailEndWidthM, 0.45f, 1e-5f);
		TestEqual(TEXT("TrailAlpha"), Numbers->TrailAlpha, 0.3f, 1e-5f);
		TestEqual(TEXT("DustMinSpeedMs"), Numbers->DustMinSpeedMs, 60.f, 1e-4f);
		TestEqual(TEXT("DustMaxFlowMs"), Numbers->DustMaxFlowMs, 180.f, 1e-4f);
		TestEqual(TEXT("DustFollowRate"), Numbers->DustFollowRate, 6.f, 1e-4f);
		TestEqual(TEXT("DustMaxPerSecond"), Numbers->DustMaxPerSecond, 1000.f, 1e-3f);
		TestEqual(TEXT("DustLifetimeS"), Numbers->DustLifetimeS, 0.6f, 1e-5f);
		TestEqual(TEXT("DustNearM"), Numbers->DustNearM, 4.f, 1e-4f);
		TestEqual(TEXT("DustFarM"), Numbers->DustFarM, 55.f, 1e-4f);
		TestEqual(TEXT("DustStreakS"), Numbers->DustStreakS, 0.045f, 1e-5f);
		TestEqual(TEXT("DustLineWidthM"), Numbers->DustLineWidthM, 0.15f, 1e-5f);
		TestEqual(TEXT("DustAlpha"), Numbers->DustAlpha, 0.5f, 1e-5f);
		TestEqual(TEXT("DustWhiteness"), Numbers->DustWhiteness, 1.f, 1e-5f);

		// The drift's prototype numbers: game.ts ship.driftMinSpeed 8, driftMaxSpeed 40, driftBoostAccel 180 and
		// driftBoostSpeed 120 — decision 2 of #3, design 15.1 item 2 (the game ship keeps the prototype's drift
		// values); every other drift parameter already matches the plugin's defaults.
		TestEqual(TEXT("DriftMinSpeed"), Numbers->Control.DriftMinSpeed, 8.f, 1e-4f);
		TestEqual(TEXT("DriftMaxSpeed"), Numbers->Control.DriftMaxSpeed, 40.f, 1e-4f);
		TestEqual(TEXT("DriftBoostAccel"), Numbers->Control.DriftBoostAccel, 180.f, 1e-4f);
		TestEqual(TEXT("DriftBoostSpeed"), Numbers->Control.DriftBoostSpeed, 120.f, 1e-4f);

		// The ship's size: the model's 2.6 m bounding sphere, the transport's -90 yaw and the 1 m collision.
		TestEqual(TEXT("ModelRadiusM"), Numbers->ModelRadiusM, 2.6f, 1e-4f);
		TestEqual(TEXT("ModelYawDeg"), Numbers->ModelYawDeg, -90.f, 1e-4f);
		TestEqual(TEXT("CollisionRadiusM"), Numbers->CollisionRadiusM, 1.f, 1e-4f);
		TestEqual(TEXT("GroundClearance is the collision radius"), Numbers->Body.GroundClearance,
			Numbers->CollisionRadiusM, 1e-4f);

		// Every field the game does not change is the plugin struct's default. Compared by reflection because the
		// structs' own defaults can change with the plugin: a value the constructor forgets shows up here.
		const FFlightBodyParams BodyDefaults;
		const TSet<FName> BodyOverrides = {
			GET_MEMBER_NAME_CHECKED(FFlightBodyParams, GroundClearance),
		};
		for (TFieldIterator<FProperty> Property(FFlightBodyParams::StaticStruct()); Property; ++Property)
		{
			if (BodyOverrides.Contains(Property->GetFName()))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("Body.%s is the plugin's default"), *Property->GetName()),
				Property->Identical_InContainer(&Numbers->Body, &BodyDefaults));
		}

		const FFlightControlParams ControlDefaults;
		const TSet<FName> ControlOverrides = {
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, TopSpeed),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, AfterburnerMultiplier),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, BaseFOV),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, AfterburnerFOVBonus),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, MaxVisualRoll),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, ArmLength),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraHeight),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, bChaseCamera),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraPositionDamping),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraLookLagSpeed),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraLookDamping),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraLookMaxOffsetDeg),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, bCameraLookLeads),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraShakeAmplitude),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraBurnShakeAmplitude),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftMinSpeed),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftMaxSpeed),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftBoostAccel),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftBoostSpeed),
		};
		for (TFieldIterator<FProperty> Property(FFlightControlParams::StaticStruct()); Property; ++Property)
		{
			if (ControlOverrides.Contains(Property->GetFName()))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("Control.%s is the plugin's default"), *Property->GetName()),
				Property->Identical_InContainer(&Numbers->Control, &ControlDefaults));
		}
	});

	It("gives a native ship its own ShipTuning as the tuning it flies", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr, nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestTrue(TEXT("Tuning is the ship's ShipTuning"), Ship->GetTuning() == Ship->ShipTuning);
		TestTrue(TEXT("ShipTuning's outer is the ship"), Ship->ShipTuning->GetOuter() == Ship);
		TestTrue(TEXT("the ship owns its tuning"), Ship->IsTuningOwnedByShip());
		TestTrue(TEXT("GetShipNumbers is the ship's ShipTuning"), Ship->GetShipNumbers() == Ship->ShipTuning);
	});

	It("gives a ship spawned with another ship as its template its own tuning", [this]()
	{
		// A spawn template copies its plain pointers into the new actor, as a Blueprint's archetype does.
		ASeikanShipPawn* Template = SpawnShip(nullptr, nullptr);
		if (!TestNotNull(TEXT("the template ship"), Template))
		{
			return;
		}
		FActorSpawnParameters Parameters;
		Parameters.Template = Template;
		ASeikanShipPawn* Ship = World->SpawnActor<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(),
			FTransform::Identity, Parameters);
		if (!TestNotNull(TEXT("the spawned ship"), Ship))
		{
			return;
		}
		TestTrue(TEXT("its ShipTuning is its own"), Ship->ShipTuning && Ship->ShipTuning->GetOuter() == Ship);
		TestTrue(TEXT("its Tuning is its ShipTuning"), Ship->GetTuning() == Ship->ShipTuning);
		TestTrue(TEXT("it owns its tuning"), Ship->IsTuningOwnedByShip());
		TestTrue(TEXT("it does not share the template's ShipTuning"), Ship->ShipTuning != Template->ShipTuning);
	});

	It("computes the model transform from the mesh bounds, the radius and the yaw", [this]()
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("cube mesh"), Cube))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShip(nullptr, Cube, 0.5f);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		// The model is scaled until its bounds sphere is ModelRadiusM (0.5 m here), turned by ModelYawDeg and moved
		// so the bounds' centre lands on the pivot.
		const FBoxSphereBounds Bounds = Cube->GetBounds();
		const double ExpectedScale = 50.0 / Bounds.SphereRadius; // 0.5 m, in cm
		const double DefaultYaw = GetDefault<USeikanShipTuning>()->ModelYawDeg;
		const FRotator ExpectedRotation(0.0, DefaultYaw, 0.0);
		const FVector ExpectedTranslation = -ExpectedRotation.RotateVector(Bounds.Origin * ExpectedScale);
		const FTransform Expected(ExpectedRotation, ExpectedTranslation, FVector(ExpectedScale));

		const FTransform Actual = Ship->ComputeModelTransform();
		const FVector Scale = Actual.GetScale3D();
		TestTrue(*FString::Printf(TEXT("uniform scale %s: %s"), *FString::SanitizeFloat(ExpectedScale), *Scale.ToString()),
			FMath::IsNearlyEqual(Scale.X, ExpectedScale, 1e-4) && FMath::IsNearlyEqual(Scale.Y, ExpectedScale, 1e-4)
				&& FMath::IsNearlyEqual(Scale.Z, ExpectedScale, 1e-4));
		TestEqual(TEXT("the yaw is ModelYawDeg"), Actual.Rotator().Yaw, FRotator::NormalizeAxis(DefaultYaw), 1e-4);
		TestTrue(*FString::Printf(TEXT("the translation centres the bounds origin: %s"), *Actual.GetTranslation().ToString()),
			Actual.GetTranslation().Equals(ExpectedTranslation, 1e-3));
		TestTrue(TEXT("ShipModel shows the transform"), Ship->GetShipModel()->GetRelativeTransform().Equals(Expected, 1e-3));

		const FBox ExpectedBox = Cube->GetBounds().GetBox().TransformBy(Expected);
		const FBox ModelBox = Ship->GetModelBox();
		TestTrue(*FString::Printf(TEXT("GetModelBox uses the transform: %s, expected %s"),
			*ModelBox.ToString(), *ExpectedBox.ToString()),
			ModelBox.IsValid && ModelBox.Min.Equals(ExpectedBox.Min, 1e-3) && ModelBox.Max.Equals(ExpectedBox.Max, 1e-3));
	});

	It("scales the body to the collision radius and leaves the model, attach points and camera alone", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("body mesh"), Sphere) || !TestNotNull(TEXT("model mesh"), Cube))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		// Fail loudly rather than guess the scale: the whole measurement rests on this sphere.
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}

		const float OneMetreM = RadiusCm / 100.f;
		ASeikanShipPawn* Twin = SpawnShip(Sphere, Cube, 2.6f, OneMetreM);
		ASeikanShipPawn* Scaled = SpawnShip(Sphere, Cube, 2.6f, 2.f * OneMetreM);
		if (!TestNotNull(TEXT("twin ship"), Twin) || !TestNotNull(TEXT("scaled ship"), Scaled))
		{
			return;
		}

		TestTrue(*FString::Printf(TEXT("the twin's body is unscaled: %s"), *Twin->GetBody()->GetComponentScale().ToString()),
			Twin->GetBody()->GetComponentScale().Equals(FVector::OneVector, 1e-4));
		TestTrue(*FString::Printf(TEXT("the scaled body: %s"), *Scaled->GetBody()->GetComponentScale().ToString()),
			Scaled->GetBody()->GetComponentScale().Equals(FVector(2.0, 2.0, 2.0), 1e-4));
		TestTrue(*FString::Printf(TEXT("the scaled visual root undoes it: %s"),
			*Scaled->GetVisualRoot()->GetComponentScale().ToString()),
			Scaled->GetVisualRoot()->GetComponentScale().Equals(FVector::OneVector, 1e-4));

		// The collision itself is twice as big, not only the component's scale: the physics body's scale and the
		// body's world-space collision bounds grow with it.
		const FBodyInstance* TwinBody = Twin->GetBody()->GetBodyInstance();
		const FBodyInstance* ScaledBody = Scaled->GetBody()->GetBodyInstance();
		if (TestNotNull(TEXT("the twin's body instance"), TwinBody)
			&& TestNotNull(TEXT("the scaled body instance"), ScaledBody))
		{
			TestTrue(*FString::Printf(TEXT("the twin's physics scale: %s"), *TwinBody->Scale3D.ToString()),
				TwinBody->Scale3D.Equals(FVector::OneVector, 1e-3));
			TestTrue(*FString::Printf(TEXT("the scaled physics scale: %s"), *ScaledBody->Scale3D.ToString()),
				ScaledBody->Scale3D.Equals(FVector(2.0, 2.0, 2.0), 1e-3));
		}
		TestEqual(TEXT("the scaled body's collision bounds"), Scaled->GetBody()->Bounds.SphereRadius,
			2.0 * RadiusCm, 0.5);
		TestTrue(TEXT("the model's world transform is the twin's"),
			Scaled->GetShipModel()->GetComponentTransform().Equals(Twin->GetShipModel()->GetComponentTransform(), 1e-3));

		for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
		{
			const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
			const FString Name = SeikanAttachPoints::GetPointName(Point).ToString();
			const USceneComponent* ScaledPoint = Scaled->GetAttachPoint(Point);
			const USceneComponent* TwinPoint = Twin->GetAttachPoint(Point);
			if (TestNotNull(*FString::Printf(TEXT("%s on the scaled ship"), *Name), ScaledPoint)
				&& TestNotNull(*FString::Printf(TEXT("%s on the twin"), *Name), TwinPoint))
			{
				TestTrue(*FString::Printf(TEXT("%s at the twin's world location: %s, expected %s"), *Name,
					*ScaledPoint->GetComponentLocation().ToString(), *TwinPoint->GetComponentLocation().ToString()),
					ScaledPoint->GetComponentLocation().Equals(TwinPoint->GetComponentLocation(), 1e-3));
				TestTrue(*FString::Printf(TEXT("%s stays at scale 1: %s"), *Name, *ScaledPoint->GetComponentScale().ToString()),
					ScaledPoint->GetComponentScale().Equals(FVector::OneVector, 1e-3));
			}
		}

		TestEqual(TEXT("GroundClearance follows the collision radius"), Scaled->ShipTuning->Body.GroundClearance,
			2.f * OneMetreM, 1e-4f);
		TestEqual(TEXT("the twin's GroundClearance"), Twin->ShipTuning->Body.GroundClearance, OneMetreM, 1e-4f);

		// The camera hangs on the body through the plugin's camera arm (the chase camera here), which computes in world
		// cm: tick each ship once to write the arm's values, then its arm, and compare where the camera ends up.
		for (ASeikanShipPawn* Ship : { Twin, Scaled })
		{
			TickShip(Ship, 1.0f / 120.0f);
			if (USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>())
			{
				Arm->TickComponent(1.0f / 120.0f, LEVELTICK_All, nullptr);
			}
		}
		const UCameraComponent* TwinCamera = Twin->FindComponentByClass<UCameraComponent>();
		const UCameraComponent* Camera = Scaled->FindComponentByClass<UCameraComponent>();
		if (TestNotNull(TEXT("the twin's camera"), TwinCamera) && TestNotNull(TEXT("the scaled ship's camera"), Camera))
		{
			TestTrue(*FString::Printf(TEXT("the camera is at the twin's world location: %s, expected %s"),
				*Camera->GetComponentLocation().ToString(), *TwinCamera->GetComponentLocation().ToString()),
				Camera->GetComponentLocation().Equals(TwinCamera->GetComponentLocation(), 1e-2));
			const FVector FromShip = Camera->GetComponentLocation() - Scaled->GetActorLocation();
			TestTrue(*FString::Printf(TEXT("14 m back and 2.5 m up, not scaled: %s"), *FromShip.ToString()),
				FromShip.Equals(FVector(-1400.0, 0.0, 250.0), 1e-2));
			TestTrue(TEXT("the chase camera looks at the ship"),
				(Camera->GetForwardVector() | (-FromShip).GetSafeNormal()) > 1.0 - 1e-6);
			TestTrue(*FString::Printf(TEXT("the camera's world scale is 1: %s"), *Camera->GetComponentScale().ToString()),
				Camera->GetComponentScale().Equals(FVector::OneVector, 1e-3));
		}
	});

	It("keeps the body's scale through ResetTo and TeleportTo", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (!TestNotNull(TEXT("body mesh"), Sphere))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShip(Sphere, nullptr, 2.6f, 2.f * RadiusCm / 100.f);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestTrue(TEXT("the body starts at scale 2"),
			Ship->GetBody()->GetComponentScale().Equals(FVector(2.0, 2.0, 2.0), 1e-4));

		Ship->ResetTo(FTransform(FRotator(0.0, 45.0, 0.0), FVector(1000.0, 2000.0, 3000.0)));
		TestTrue(TEXT("ResetTo keeps the body's scale"),
			Ship->GetBody()->GetComponentScale().Equals(FVector(2.0, 2.0, 2.0), 1e-4));

		Ship->TeleportTo(FTransform(FRotator(0.0, -30.0, 0.0), FVector(-500.0, 0.0, 200.0)));
		TestTrue(TEXT("TeleportTo keeps the body's scale"),
			Ship->GetBody()->GetComponentScale().Equals(FVector(2.0, 2.0, 2.0), 1e-4));
	});

	It("never scales the body by a non-positive collision radius", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (!TestNotNull(TEXT("body mesh"), Sphere))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}

		ASeikanShipPawn* Ship = SpawnShip(Sphere, nullptr, 2.6f, RadiusCm / 100.f);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestEqual(TEXT("the unit radius leaves the body at scale 1"), Ship->ComputeBodyScale(), 1.f, 1e-4f);
		Ship->ShipTuning->CollisionRadiusM = 2.f;
		TestEqual(TEXT("a positive radius scales the body"), Ship->ComputeBodyScale(), 200.f / RadiusCm, 1e-4f);

		// A bad value can only come from a hand-edited or corrupt tuning; seikan.Tune refuses it (ClampMin 0.01).
		Ship->ShipTuning->CollisionRadiusM = 0.f;
		TestEqual(TEXT("zero keeps the body unscaled"), Ship->ComputeBodyScale(), 1.f, 0.f);
		Ship->ApplyShipTuning();
		TestTrue(TEXT("the zero-radius body is unscaled"),
			Ship->GetBody()->GetComponentScale().Equals(FVector::OneVector, 1e-4));

		Ship->ShipTuning->CollisionRadiusM = -1.f;
		TestEqual(TEXT("a negative radius keeps the body unscaled"), Ship->ComputeBodyScale(), 1.f, 0.f);
		Ship->ApplyShipTuning();
		TestTrue(TEXT("the negative-radius body is unscaled"),
			Ship->GetBody()->GetComponentScale().Equals(FVector::OneVector, 1e-4));

		ASeikanShipPawn* NoBody = SpawnShip(nullptr, nullptr);
		if (TestNotNull(TEXT("a ship without a body mesh"), NoBody))
		{
			TestEqual(TEXT("no body mesh keeps the body unscaled"), NoBody->ComputeBodyScale(), 1.f, 0.f);
		}
	});

	It("has no leaf name in more than one place, so a leaf names one value", [this]()
	{
		// If this ever fails, seikan.Tune refuses that leaf and lists its full paths instead (SeikanShipTuneCommands.cpp,
		// FindTuningField); this spec then needs a case for that refusal. The leaves are read from the command's own
		// listing, so the check covers what the command can be called with, not an enumeration of its own. The device
		// must end each message with a line: FStringOutputDevice adds no terminators unless asked.
		struct FTerminatedOutputDevice : public FStringOutputDevice
		{
			FTerminatedOutputDevice()
			{
				bAutoEmitLineTerminator = true;
			}
		};
		ASeikanShipPawn* Ship = SpawnShip(nullptr, nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		FTerminatedOutputDevice Output;
		TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune"), Output, World));
		TSet<FString> Leaves;
		TArray<FString> Lines;
		Output.ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			FString Path;
			FString Value;
			if (!Line.Split(TEXT(" = "), &Path, &Value))
			{
				continue;
			}
			FString Leaf;
			if (!Path.Split(TEXT("."), nullptr, &Leaf, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
			{
				Leaf = Path; // The ship's own numbers print without a prefix.
			}
			TestFalse(*FString::Printf(TEXT("%s names one value only"), *Leaf), Leaves.Contains(Leaf));
			Leaves.Add(Leaf);
		}
		// The derived GroundClearance has no line of its own on the ship's own tuning; the parse still has to have
		// collected the values the first spec pins.
		TestTrue(*FString::Printf(TEXT("the listing names %d leaves"), Leaves.Num()),
			Leaves.Contains(TEXT("ModelRadiusM")) && Leaves.Contains(TEXT("ModelYawDeg"))
				&& Leaves.Contains(TEXT("CollisionRadiusM")) && Leaves.Contains(TEXT("TopSpeed")));
	});

	It("writes the constructor line seikan.Tune prints", [this]()
	{
		USeikanShipTuning* Numbers = NewObject<USeikanShipTuning>();
		if (!TestNotNull(TEXT("tuning"), Numbers))
		{
			return;
		}
		Numbers->Control.TopSpeed = 70.f;
		TestEqualSensitive(TEXT("a whole-number float"),
			FormatLine(TEXT("Control.TopSpeed"), FFlightControlParams::StaticStruct(), TEXT("TopSpeed"), &Numbers->Control),
			FString(TEXT("Control.TopSpeed = 70.f;")));

		Numbers->Control.AfterburnerMultiplier = 100.f / 60.f;
		Numbers->Control.BaseFOV = 121.28f;
		TestEqualSensitive(TEXT("six decimals at most"), FormatLine(TEXT("Control.AfterburnerMultiplier"),
			FFlightControlParams::StaticStruct(), TEXT("AfterburnerMultiplier"), &Numbers->Control),
			FString(TEXT("Control.AfterburnerMultiplier = 1.666667f;")));
		TestEqualSensitive(TEXT("a float with float noise"), FormatLine(TEXT("Control.BaseFOV"),
			FFlightControlParams::StaticStruct(), TEXT("BaseFOV"), &Numbers->Control),
			FString(TEXT("Control.BaseFOV = 121.28f;")));

		Numbers->CollisionRadiusM = 2.f;
		TestEqualSensitive(TEXT("the ship's own float"),
			FormatLine(TEXT("CollisionRadiusM"), USeikanShipTuning::StaticClass(), TEXT("CollisionRadiusM"), Numbers),
			FString(TEXT("CollisionRadiusM = 2.f;")));

		TestEqualSensitive(TEXT("a false bool"), FormatLine(TEXT("Control.bInvertPitch"),
			FFlightControlParams::StaticStruct(), TEXT("bInvertPitch"), &Numbers->Control),
			FString(TEXT("Control.bInvertPitch = false;")));
		Numbers->Control.bInvertPitch = true;
		TestEqualSensitive(TEXT("a true bool"), FormatLine(TEXT("Control.bInvertPitch"),
			FFlightControlParams::StaticStruct(), TEXT("bInvertPitch"), &Numbers->Control),
			FString(TEXT("Control.bInvertPitch = true;")));

		// Negative zero is written 0, so the line pastes back as the value it shows.
		Numbers->Control.CameraHeight = -0.0f;
		TestEqualSensitive(TEXT("negative zero"), FormatLine(TEXT("Control.CameraHeight"),
			FFlightControlParams::StaticStruct(), TEXT("CameraHeight"), &Numbers->Control),
			FString(TEXT("Control.CameraHeight = 0.f;")));

		// The tuning structs have no int, so a ship's int32 shows that ints print without a suffix. The plugin keeps
		// it protected, so set it through the property.
		ASeikanShipPawn* Ship = SpawnShip(nullptr, nullptr);
		FIntProperty* IntProperty = FindFProperty<FIntProperty>(AFlightShipPawn::StaticClass(), TEXT("InputMappingPriority"));
		if (TestNotNull(TEXT("ship spawned"), Ship) && TestNotNull(TEXT("an int32 property"), IntProperty))
		{
			IntProperty->SetPropertyValue_InContainer(Ship, -3);
			TestEqualSensitive(TEXT("an int"),
				SeikanShipTuningConsole::FormatLine(TEXT("InputMappingPriority"), *IntProperty, Ship),
				FString(TEXT("InputMappingPriority = -3;")));
		}
	});

#if !UE_BUILD_SHIPPING
	It("lists every value from seikan.Tune and changes nothing", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr, nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		// A listing writes nowhere only if the command cannot touch a value that was already set; give it one that
		// would show up if the listing applied its own output.
		Ship->ShipTuning->Control.TopSpeed = 61.f;
		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune"), Output, World));
		TestTrue(TEXT("names its own tuning"), Output.Contains(TEXT("its own ShipTuning")));
		// The expected lines are in the command's own format; SeikanShipTuning's first spec pins the values.
		const USeikanShipTuning* TuningDefaults = GetDefault<USeikanShipTuning>();
		const FString SpeedLine = FormatLine(TEXT("Control.TopSpeed"), FFlightControlParams::StaticStruct(), TEXT("TopSpeed"),
			&Ship->ShipTuning->Control);
		const FString RadiusLine = FormatLine(TEXT("ModelRadiusM"), USeikanShipTuning::StaticClass(), TEXT("ModelRadiusM"),
			TuningDefaults);
		const FString ArmLine = FormatLine(TEXT("Control.ArmLength"), FFlightControlParams::StaticStruct(), TEXT("ArmLength"),
			&TuningDefaults->Control);
		TestTrue(*FString::Printf(TEXT("lists the speed with its value (%s)"), *SpeedLine), Output.Contains(SpeedLine));
		TestTrue(*FString::Printf(TEXT("lists the model radius (%s)"), *RadiusLine), Output.Contains(RadiusLine));
		TestTrue(*FString::Printf(TEXT("lists the camera (%s)"), *ArmLine), Output.Contains(ArmLine));
		TestFalse(TEXT("does not list the derived GroundClearance"), Output.Contains(TEXT("Body.GroundClearance")));
		TestEqual(TEXT("TopSpeed still 61"), Ship->ShipTuning->Control.TopSpeed, 61.f, 1e-4f);
		TestTrue(TEXT("the list shows 61"), Output.Contains(TEXT("TopSpeed = 61.f")));

		// A teammate's plain tuning asset is what the ship flies, so Body/Control come from the asset and the size
		// from the class defaults; the header says both.
		UFlightControlTuning* Plain = NewObject<UFlightControlTuning>();
		FObjectProperty* TuningProperty = FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"));
		if (TestNotNull(TEXT("a plain tuning"), Plain) && TestNotNull(TEXT("the Tuning property"), TuningProperty))
		{
			Plain->Control.TopSpeed = 80.f;
			TuningProperty->SetObjectPropertyValue_InContainer(Ship, Plain);
			FStringOutputDevice PlainOutput;
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune"), PlainOutput, World);
			TestTrue(*FString::Printf(TEXT("names the asset: %s"), *PlainOutput),
				PlainOutput.Contains(Plain->GetPathName()));
			TestTrue(TEXT("lists the asset's speed"), PlainOutput.Contains(TEXT("Control.TopSpeed = 80.f;")));
			TestTrue(TEXT("says the size is the class defaults"),
				PlainOutput.Contains(TEXT("the USeikanShipTuning class defaults")));
			// An override authors its GroundClearance; it is not derived from the class-default collision radius.
			TestTrue(TEXT("lists the override's authored GroundClearance"),
				PlainOutput.Contains(TEXT("Body.GroundClearance = 0.f;")));
		}
	});

	It("refuses to tune outside a game world", [this]()
	{
		// A placed ship in the editor world owns its tuning; a change there could be saved against the level actor.
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), EditorWorld))
		{
			return;
		}
		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune TopSpeed 70"), Output, EditorWorld));
		TestTrue(*FString::Printf(TEXT("says PIE only: %s"), *Output), Output.Contains(TEXT("PIE or a game world only")));
		EditorWorld->DestroyWorld(false);
	});

	It("says Body.Friction and Body.Restitution take effect on the next spawn", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr, nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		FStringOutputDevice FrictionOutput;
		TestTrue(TEXT("the friction command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("seikan.Tune Body.Friction 0.2"), FrictionOutput, World));
		TestEqual(TEXT("the value is set"), Ship->ShipTuning->Body.Friction, 0.2f, 1e-4f);
		TestTrue(TEXT("prints the constructor line"), FrictionOutput.Contains(TEXT("Body.Friction = 0.2f;")));
		TestTrue(*FString::Printf(TEXT("says it waits for the next spawn: %s"), *FrictionOutput),
			FrictionOutput.Contains(TEXT("Body.Friction takes effect when the ship next spawns")));

		FStringOutputDevice RestitutionOutput;
		TestTrue(TEXT("the restitution command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("seikan.Tune Body.Restitution 0.5"), RestitutionOutput, World));
		TestTrue(*FString::Printf(TEXT("restitution says the same: %s"), *RestitutionOutput),
			RestitutionOutput.Contains(TEXT("Body.Restitution takes effect when the ship next spawns")));
	});

	It("sets a value on a native ship from seikan.Tune and prints its line", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr, nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune TopSpeed 70"), Output, World));
		TestEqual(TEXT("TopSpeed"), Ship->ShipTuning->Control.TopSpeed, 70.f, 1e-4f);
		TestTrue(TEXT("prints the constructor line"), Output.Contains(TEXT("Control.TopSpeed = 70.f;")));
	});

	It("rescales the body from seikan.Tune CollisionRadiusM", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("body mesh"), Sphere) || !TestNotNull(TEXT("model mesh"), Cube))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShip(Sphere, Cube, 2.6f, RadiusCm / 100.f);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const FTransform ModelBefore = Ship->GetShipModel()->GetComponentTransform();

		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune collisionradiusm 2"), *GLog, World));
		TestEqual(TEXT("CollisionRadiusM"), Ship->ShipTuning->CollisionRadiusM, 2.f, 1e-4f);
		TestTrue(*FString::Printf(TEXT("the body is scaled to a 2 m sphere: %s"),
			*Ship->GetBody()->GetComponentScale().ToString()),
			Ship->GetBody()->GetComponentScale().Equals(FVector(200.0 / RadiusCm), 1e-4));
		const FBodyInstance* BodyInstance = Ship->GetBody()->GetBodyInstance();
		if (TestNotNull(TEXT("the body instance"), BodyInstance))
		{
			TestTrue(*FString::Printf(TEXT("the physics body is scaled too: %s"), *BodyInstance->Scale3D.ToString()),
				BodyInstance->Scale3D.Equals(FVector(200.0 / RadiusCm), 1e-3));
		}
		TestEqual(TEXT("the body's collision bounds"), Ship->GetBody()->Bounds.SphereRadius, 200.0, 0.5);
		TestEqual(TEXT("GroundClearance is the new radius"), Ship->ShipTuning->Body.GroundClearance, 2.f, 1e-4f);
		TestTrue(TEXT("the model does not move"), Ship->GetShipModel()->GetComponentTransform().Equals(ModelBefore, 1e-3));
	});

	It("takes true/false/1/0 for a bool from seikan.Tune", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr, nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune bInvertPitch 1"), *GLog, World);
		TestTrue(TEXT("1 is true"), Ship->ShipTuning->Control.bInvertPitch);
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune control.BinvertPitch false"), *GLog, World);
		TestFalse(TEXT("false, by full path and ignoring case"), Ship->ShipTuning->Control.bInvertPitch);
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune bInvertPitch 1"), *GLog, World);
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune bInvertPitch 0"), *GLog, World);
		TestFalse(TEXT("0 is false"), Ship->ShipTuning->Control.bInvertPitch);
		// The refusal check needs the value to start true, or a parse of "false" would pass the same assertion.
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune bInvertPitch 1"), *GLog, World);
		FStringOutputDevice Output;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune bInvertPitch yes"), Output, World);
		TestTrue(TEXT("anything else is refused; the true stays"), Ship->ShipTuning->Control.bInvertPitch);
		TestTrue(TEXT("the refusal names the value"), Output.Contains(TEXT("'yes' is not true, false, 1 or 0")));
	});

	It("refuses numbers with trailing characters and takes whole scientific notation from seikan.Tune", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr, nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const float DefaultSpeed = GetDefault<USeikanShipTuning>()->Control.TopSpeed;

		// A number with trailing characters does not paste back as the value it applies (the "7" of "7O" is not
		// the "7O" the line would print), so the whole token is required.
		FStringOutputDevice SevenO;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune TopSpeed 7O"), SevenO, World));
		TestEqual(TEXT("TopSpeed unchanged"), Ship->ShipTuning->Control.TopSpeed, DefaultSpeed, 1e-6f);
		TestTrue(*FString::Printf(TEXT("names the value: %s"), *SevenO),
			SevenO.Contains(TEXT("'7O' is not a finite number")));

		FStringOutputDevice Dotted;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune TopSpeed 1.2.3"), Dotted, World));
		TestEqual(TEXT("TopSpeed still unchanged"), Ship->ShipTuning->Control.TopSpeed, DefaultSpeed, 1e-6f);
		TestTrue(*FString::Printf(TEXT("names the value: %s"), *Dotted),
			Dotted.Contains(TEXT("'1.2.3' is not a finite number")));

		// One exponent is a proper number: the value it prints is the value it sets.
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune TopSpeed 1e2"), *GLog, World));
		TestEqual(TEXT("1e2 sets 100"), Ship->ShipTuning->Control.TopSpeed, 100.f, 1e-4f);
	});

	It("changes nothing for an unknown name, a bad value, a wrong argument count or a derived value", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("body mesh"), Sphere) || !TestNotNull(TEXT("model mesh"), Cube))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShip(Sphere, Cube, 2.6f, RadiusCm / 100.f);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const float TopSpeed = Ship->ShipTuning->Control.TopSpeed;
		const float CollisionRadius = Ship->ShipTuning->CollisionRadiusM;
		const float GroundClearance = Ship->ShipTuning->Body.GroundClearance;
		const float MaxPitch = Ship->ShipTuning->Control.MaxPitch;
		const float AfterburnerMultiplier = Ship->ShipTuning->Control.AfterburnerMultiplier;
		const float BaseFOV = Ship->ShipTuning->Control.BaseFOV;
		const FVector BodyScale = Ship->GetBody()->GetComponentScale();
		const FTransform Model = Ship->GetShipModel()->GetComponentTransform();

		for (const TCHAR* Command : { TEXT("seikan.Tune Nope 1"), TEXT("seikan.Tune TopSpeed inf"),
			TEXT("seikan.Tune TopSpeed 1e999"), TEXT("seikan.Tune CollisionRadiusM nan"), TEXT("seikan.Tune TopSpeed"),
			TEXT("seikan.Tune TopSpeed 70 extra"), TEXT("seikan.Tune Body.GroundClearance 3"),
			TEXT("seikan.Tune GroundClearance 3"),
			// Outside the metadata's ClampMin/ClampMax.
			TEXT("seikan.Tune CollisionRadiusM 0.001"), TEXT("seikan.Tune ModelRadiusM 0"),
			TEXT("seikan.Tune MaxPitch 90"), TEXT("seikan.Tune AfterburnerMultiplier 0.5"),
			TEXT("seikan.Tune BaseFOV 200") })
		{
			TestTrue(*FString::Printf(TEXT("the command ran: %s"), Command),
				IConsoleManager::Get().ProcessUserConsoleInput(Command, *GLog, World));
			TestEqual(*FString::Printf(TEXT("TopSpeed unchanged after: %s"), Command),
				Ship->ShipTuning->Control.TopSpeed, TopSpeed, 1e-6f);
			TestEqual(*FString::Printf(TEXT("CollisionRadiusM unchanged after: %s"), Command),
				Ship->ShipTuning->CollisionRadiusM, CollisionRadius, 1e-6f);
			TestEqual(*FString::Printf(TEXT("GroundClearance unchanged after: %s"), Command),
				Ship->ShipTuning->Body.GroundClearance, GroundClearance, 1e-6f);
			TestEqual(*FString::Printf(TEXT("MaxPitch unchanged after: %s"), Command),
				Ship->ShipTuning->Control.MaxPitch, MaxPitch, 1e-6f);
			TestEqual(*FString::Printf(TEXT("AfterburnerMultiplier unchanged after: %s"), Command),
				Ship->ShipTuning->Control.AfterburnerMultiplier, AfterburnerMultiplier, 1e-6f);
			TestEqual(*FString::Printf(TEXT("BaseFOV unchanged after: %s"), Command),
				Ship->ShipTuning->Control.BaseFOV, BaseFOV, 1e-6f);
			TestTrue(*FString::Printf(TEXT("body scale unchanged after: %s"), Command),
				Ship->GetBody()->GetComponentScale().Equals(BodyScale, 1e-6));
			TestTrue(*FString::Printf(TEXT("the model unchanged after: %s"), Command),
				Ship->GetShipModel()->GetComponentTransform().Equals(Model, 1e-6));
		}

		// The refusals name the limit.
		FStringOutputDevice MinOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune CollisionRadiusM 0.001"), MinOutput, World);
		TestTrue(TEXT("names the minimum"), MinOutput.Contains(TEXT("0.01")));
		FStringOutputDevice MaxOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune MaxPitch 90"), MaxOutput, World);
		TestTrue(TEXT("names the maximum"), MaxOutput.Contains(TEXT("85")));
		// A value inside the limits is accepted.
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune MaxPitch 80"), *GLog, World);
		TestEqual(TEXT("an in-range value is set"), Ship->ShipTuning->Control.MaxPitch, 80.f, 1e-4f);
	});

	It("leaves a ship whose Tuning is another asset alone", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("body mesh"), Sphere) || !TestNotNull(TEXT("model mesh"), Cube))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShip(Sphere, Cube, 2.6f, RadiusCm / 100.f);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		// A stand-in for a teammate's tuning asset: a USeikanShipTuning the ship does not own. Tuning is protected
		// in the plugin, so point the ship at it through the property a Blueprint would save.
		USeikanShipTuning* External = NewObject<USeikanShipTuning>();
		FObjectProperty* TuningProperty = FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"));
		if (!TestNotNull(TEXT("the Tuning property"), TuningProperty)
			|| !TestNotNull(TEXT("the external tuning"), External))
		{
			return;
		}
		TuningProperty->SetObjectPropertyValue_InContainer(Ship, External);
		TestFalse(TEXT("the ship does not own the external tuning"), Ship->IsTuningOwnedByShip());
		TestTrue(TEXT("the ship numbers come from the external tuning"), Ship->GetShipNumbers() == External);
		TestTrue(TEXT("the ship's own ShipTuning is still there"), Ship->ShipTuning != External);

		const USeikanShipTuning* TuningDefaults = GetDefault<USeikanShipTuning>();
		FStringOutputDevice Output;
		IConsoleManager::Get().ProcessUserConsoleInput(
			*FString::Printf(TEXT("seikan.Tune TopSpeed %g"), TuningDefaults->Control.TopSpeed + 10.f), Output, World);
		TestTrue(*FString::Printf(TEXT("names the external tuning: %s"), *Output),
			Output.Contains(External->GetPathName()));
		TestEqual(TEXT("the external tuning keeps its TopSpeed"), External->Control.TopSpeed, TuningDefaults->Control.TopSpeed, 1e-4f);
		TestEqual(TEXT("the ship's own tuning keeps its TopSpeed"), Ship->ShipTuning->Control.TopSpeed,
			TuningDefaults->Control.TopSpeed, 1e-4f);

		IConsoleManager::Get().ProcessUserConsoleInput(
			*FString::Printf(TEXT("seikan.Tune collisionradiusm %g"), TuningDefaults->CollisionRadiusM * 2.f), *GLog, World);
		TestEqual(TEXT("the external tuning keeps its CollisionRadiusM"), External->CollisionRadiusM, TuningDefaults->CollisionRadiusM,
			1e-4f);
		TestTrue(TEXT("the body keeps its scale"), Ship->GetBody()->GetComponentScale().Equals(FVector::OneVector, 1e-4));

		// On an override GroundClearance is authored, not derived: the refusal must not claim otherwise.
		FStringOutputDevice GroundOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune Body.GroundClearance 3"), GroundOutput, World);
		TestTrue(*FString::Printf(TEXT("says the asset authors it: %s"), *GroundOutput),
			GroundOutput.Contains(TEXT("authored by the tuning asset")));
		TestFalse(TEXT("does not call it derived"), GroundOutput.Contains(TEXT("derived from")));
		TestEqual(TEXT("the asset keeps its GroundClearance"), External->Body.GroundClearance,
			TuningDefaults->Body.GroundClearance, 1e-4f);
	});

#if WITH_EDITOR
	It("gives a Blueprint ship its own ShipTuning however its Tuning was saved", [this]()
	{
		// A transient Blueprint subclass, like BP_SeikanShip after Task 2's migration. The unique name lets the
		// test run again in the same editor process.
		const FName Name = MakeUniqueObjectName(GetTransientPackage(), UBlueprint::StaticClass(),
			TEXT("BP_SeikanShipTuningTest"));
		UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(ASeikanShipPawn::StaticClass(),
			GetTransientPackage(), Name, BPTYPE_Normal, UBlueprint::StaticClass(),
			UBlueprintGeneratedClass::StaticClass(), NAME_None);
		if (!TestNotNull(TEXT("the transient Blueprint"), Blueprint))
		{
			return;
		}
		UClass* ShipClass = Blueprint->GeneratedClass;
		UBlueprintGeneratedClass* const BPClass = Cast<UBlueprintGeneratedClass>(ShipClass);
		ASeikanShipPawn* CDO = BPClass ? Cast<ASeikanShipPawn>(BPClass->GetDefaultObject()) : nullptr;
		FObjectProperty* TuningProperty = FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"));
		if (!TestNotNull(TEXT("the generated class"), ShipClass) || !TestNotNull(TEXT("its type"), BPClass)
			|| !TestNotNull(TEXT("its CDO"), CDO) || !TestNotNull(TEXT("the Tuning property"), TuningProperty))
		{
			Blueprint->MarkAsGarbage();
			return;
		}

		// The Blueprint CDO is built from the C++ CDO; PostInitProperties has already put both pointers on its own
		// subobject rather than the parent's.
		TestTrue(TEXT("the CDO's ShipTuning is its own"), CDO->ShipTuning && CDO->ShipTuning->GetOuter() == CDO);
		TestTrue(TEXT("the CDO's Tuning is its ShipTuning"), CDO->GetTuning() == CDO->ShipTuning);
		TestTrue(TEXT("the CDO owns its tuning"), CDO->IsTuningOwnedByShip());

		// Task 2's write: Tuning is null on the Blueprint's CDO, so instances inherit null.
		TuningProperty->SetObjectPropertyValue_InContainer(CDO, nullptr);
		BPClass->UpdateCustomPropertyListForPostConstruction();

		// Both pointers now differ from the C++ CDO's, which is what puts them on the list each instance copies from
		// the Blueprint CDO after the native constructor ran.
		const ASeikanShipPawn* NativeDefaults = GetDefault<ASeikanShipPawn>();
		TestNull(TEXT("the CDO's Tuning is null before the instances"), CDO->GetTuning());
		TestTrue(TEXT("the CDO's ShipTuning differs from the C++ CDO's"),
			CDO->ShipTuning != NativeDefaults->ShipTuning);

		ASeikanShipPawn* First = World->SpawnActor<ASeikanShipPawn>(ShipClass, FTransform::Identity);
		if (!TestNotNull(TEXT("first instance"), First))
		{
			Blueprint->MarkAsGarbage();
			return;
		}
		TestTrue(TEXT("the instance's ShipTuning is its own"), First->ShipTuning && First->ShipTuning->GetOuter() == First);
		TestTrue(TEXT("the instance's Tuning is its ShipTuning"), First->GetTuning() == First->ShipTuning);
		TestTrue(TEXT("the instance owns its tuning"), First->IsTuningOwnedByShip());
		TestTrue(TEXT("the instance does not share the CDO's ShipTuning"), First->ShipTuning != CDO->ShipTuning);

		const float DefaultSpeed = GetDefault<USeikanShipTuning>()->Control.TopSpeed;
		const float TunedSpeed = DefaultSpeed + 10.f;
		TestTrue(TEXT("seikan.Tune runs"), IConsoleManager::Get().ProcessUserConsoleInput(
			*FString::Printf(TEXT("seikan.Tune TopSpeed %g"), TunedSpeed), *GLog, World));
		TestEqual(TEXT("the instance changed"), First->ShipTuning->Control.TopSpeed, TunedSpeed, 1e-4f);
		TestEqual(TEXT("the Blueprint CDO did not"), CDO->ShipTuning->Control.TopSpeed, DefaultSpeed, 1e-4f);

		// An instance spawned later starts from the Blueprint's numbers, not from the first instance's tune.
		ASeikanShipPawn* Second = World->SpawnActor<ASeikanShipPawn>(ShipClass, FTransform::Identity);
		if (TestNotNull(TEXT("second instance"), Second))
		{
			TestEqual(TEXT("the second instance keeps the default"), Second->ShipTuning->Control.TopSpeed, DefaultSpeed, 1e-4f);
			TestTrue(TEXT("the second instance owns its tuning"), Second->IsTuningOwnedByShip());
		}

		// The other way Task 2 could write it: the CDO's Tuning points at the CDO's own subobject. An instance
		// inherits that pointer and must still end up on its own subobject.
		TuningProperty->SetObjectPropertyValue_InContainer(CDO, CDO->ShipTuning);
		BPClass->UpdateCustomPropertyListForPostConstruction();
		ASeikanShipPawn* Third = World->SpawnActor<ASeikanShipPawn>(ShipClass, FTransform::Identity);
		if (TestNotNull(TEXT("third instance"), Third))
		{
			TestTrue(TEXT("the third instance's ShipTuning is its own"),
				Third->ShipTuning && Third->ShipTuning->GetOuter() == Third);
			TestTrue(TEXT("the third instance's Tuning is its ShipTuning"), Third->GetTuning() == Third->ShipTuning);
			TestTrue(TEXT("the third instance owns its tuning"), Third->IsTuningOwnedByShip());
		}

		Blueprint->MarkAsGarbage();
	});
#endif
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS
