#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Flight/Game/SKKBGameMode.h"
#include "GameFramework/GameModeBase.h"
#include "InputMappingContext.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/World.h"
#include "FlightChaseArmComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Ship/SKKBShipAttachPoints.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipModelMotionComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipAssetsSpec, "SKKB.Ship.Assets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The temp tunings this test made; AfterEach discards them. */
	FSKKBShipTempTunings TempTunings;

	/** A USKKBShipTuning asset in /Temp, never the designers' asset (spec 4.8). */
	USKKBShipTuning* MakeTuning()
	{
		return TempTunings.Make(TEXT("AssetsTuning"));
	}

	/** Reads a UObject-typed property of the Blueprint's class default object; null when it is unset or the wrong type. */
	template <typename T>
	static T* DefaultObjectProperty(const UClass* Class, const FName Name)
	{
		const FObjectProperty* Property = FindFProperty<FObjectProperty>(Class, Name);
		return Property ? Cast<T>(Property->GetObjectPropertyValue_InContainer(Class->GetDefaultObject())) : nullptr;
	}

	static bool DefaultBoolProperty(const UClass* Class, const FName Name, bool& OutValue)
	{
		const FBoolProperty* Property = FindFProperty<FBoolProperty>(Class, Name);
		if (!Property)
		{
			return false;
		}
		OutValue = Property->GetPropertyValue_InContainer(Class->GetDefaultObject());
		return true;
	}

END_DEFINE_SPEC(FSKKBShipAssetsSpec)

void FSKKBShipAssetsSpec::Define()
{
	AfterEach([this]()
	{
		TempTunings.DiscardAll();
	});

	It("makes BP_SKKBShip an SKKB ship with the scout model, the collision sphere and the attach points", [this]()
	{
		UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		const ASKKBShipPawn* ShipDefaults = GetDefault<ASKKBShipPawn>(ShipClass);
		if (!TestNotNull(TEXT("BP_SKKBShip defaults"), ShipDefaults))
		{
			return;
		}
		// The Blueprint's numbers come from the asset it flies, so a value the designers change there does not need a
		// test edit: only the structural relations below are checked against them (spec 4.8).
		const USKKBShipTuning* ShipNumbers = ShipDefaults->GetShipNumbers();
		if (!TestNotNull(TEXT("the numbers BP_SKKBShip flies"), ShipNumbers))
		{
			return;
		}

		UStaticMesh* BodyMesh = DefaultObjectProperty<UStaticMesh>(ShipClass, TEXT("BodyMesh"));
		float CollisionSphereRadius = 0.f;
		if (TestNotNull(TEXT("body mesh (BodyMesh)"), BodyMesh))
		{
			TestEqual(TEXT("the collision sphere is the body"), BodyMesh->GetPathName(),
				FString(TEXT("/Game/Ship/SM_SKKBShipCollision.SM_SKKBShipCollision")));
			const UBodySetup* BodySetup = BodyMesh->GetBodySetup();
			if (BodySetup && BodySetup->AggGeom.SphereElems.Num() == 1)
			{
				CollisionSphereRadius = BodySetup->AggGeom.SphereElems[0].Radius;
			}
		}

		// Decision 11: the body is scaled until its collision sphere has CollisionRadiusM. On the CDO the Body
		// component has not been constructed with a mesh yet, so ComputeBodyScale measures the authored BodyMesh.
		if (TestNotNull(TEXT("the ship's body"), ShipDefaults->GetBody())
			&& TestTrue(TEXT("the collision mesh's sphere radius"), CollisionSphereRadius > 0.f))
		{
			TestEqual(TEXT("the collision radius implies the body's scale"), ShipDefaults->ComputeBodyScale(),
				ShipNumbers->CollisionRadiusM * 100.f / CollisionSphereRadius, 1e-4f);
		}

		// The model is its own mesh: VisualMesh stays empty and ShipModel shows the transport.
		bool bVisualCopiesBody = true;
		if (TestTrue(TEXT("bVisualCopiesBody property"), DefaultBoolProperty(ShipClass, TEXT("bVisualCopiesBody"), bVisualCopiesBody)))
		{
			TestFalse(TEXT("the model is the ship's own meshes, not a copy of the body"), bVisualCopiesBody);
		}

		UStaticMesh* ModelMesh = ShipDefaults->ShipModelMesh.Get();
		if (TestNotNull(TEXT("ship model mesh"), ModelMesh))
		{
			TestEqualSensitive(TEXT("the scout hull"), ModelMesh->GetPathName(),
				FString(TEXT("/Game/Ship/Scout/SM_SKKBScoutHull.SM_SKKBScoutHull")));

			// The four parts hang on the hull's sockets; the Blueprint sets the Task 1 meshes (design 4.1/4.3).
			const ESKKBShipPart Parts[] = { ESKKBShipPart::WingLeft, ESKKBShipPart::WingRight,
				ESKKBShipPart::DishBase, ESKKBShipPart::Dish };
			const TCHAR* PartPaths[] = {
				TEXT("/Game/Ship/Scout/SM_SKKBScoutWingLeft.SM_SKKBScoutWingLeft"),
				TEXT("/Game/Ship/Scout/SM_SKKBScoutWingRight.SM_SKKBScoutWingRight"),
				TEXT("/Game/Ship/Scout/SM_SKKBScoutDishBase.SM_SKKBScoutDishBase"),
				TEXT("/Game/Ship/Scout/SM_SKKBScoutDish.SM_SKKBScoutDish"),
			};
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Parts); ++Index)
			{
				const UStaticMesh* PartMesh = ShipDefaults->GetPartMesh(Parts[Index]);
				if (TestNotNull(*FString::Printf(TEXT("part %d's mesh"), Index), PartMesh))
				{
					TestEqualSensitive(*FString::Printf(TEXT("part %d's asset"), Index), PartMesh->GetPathName(),
						FString(PartPaths[Index]));
				}
			}

			// The whole model at rest, in the hull mesh's frame: every part with a mesh through its socket chain, the
			// union box and its bounding sphere (design 4.4; the sphere is codex's independent union, 945.88 cm).
			const FBoxSphereBounds ModelBounds = ShipDefaults->ComputeModelLocalBounds();
			const FBox WholeBox = ModelBounds.GetBox();
			TestTrue(*FString::Printf(TEXT("the whole model's box min %s, expected (-756.54, -496, 0)"), *WholeBox.Min.ToString()),
				WholeBox.Min.Equals(FVector(-756.54, -496.0, 0.0), 2.0));
			TestTrue(*FString::Printf(TEXT("the whole model's box max %s, expected (756.54, 542.96, 458.18)"), *WholeBox.Max.ToString()),
				WholeBox.Max.Equals(FVector(756.54, 542.96, 458.18), 2.0));
			TestEqual(TEXT("the whole model's bounding sphere"), ModelBounds.SphereRadius, 945.88, 2.0);

			// The scout's own motion and glow ride on every SKKB ship (Task 7).
			TestNotNull(TEXT("the class default's model motion"), ShipDefaults->ModelMotion.Get());
			TestNotNull(TEXT("the class default's glow"), ShipDefaults->Glow.Get());

			const FTransform ModelTransform = ShipDefaults->ComputeModelTransform();
			// The transform stores the rotation as a quaternion, so its rotator comes back wrapped: compare the shortest
			// angular difference, or a designer's equivalent angle (270 for -90) would fail the test (review R2).
			const double YawDelta = FMath::FindDeltaAngleDegrees(
				static_cast<double>(ModelTransform.Rotator().Yaw), static_cast<double>(ShipNumbers->ModelYawDeg));
			TestTrue(*FString::Printf(TEXT("the model turns by the tuning's yaw (shortest delta %.3f deg)"), YawDelta),
				FMath::Abs(YawDelta) <= 0.5);

			const FVector Scale = ModelTransform.GetScale3D();
			TestTrue(*FString::Printf(TEXT("uniform scale %s"), *Scale.ToString()),
				Scale.X > 0.0 && FMath::IsNearlyEqual(Scale.X, Scale.Y, 1e-4) && FMath::IsNearlyEqual(Scale.X, Scale.Z, 1e-4));

			// The model is sized by ModelRadiusM; the tuning spec pins the design value, this one follows the asset.
			TestEqual(TEXT("the model's bounding sphere is ModelRadiusM"), ModelBounds.SphereRadius * Scale.X,
				static_cast<double>(ShipNumbers->ModelRadiusM) * 100.0, 5.0);

			// The anchors follow the model's own half axes: the -90 yaw turns the mesh's Y half axis into the nose and
			// its X half width into the sides. That needs a known orientation and size, so this part flies a temp
			// asset with explicit values instead of assuming what the designers' asset holds (spec 4.8).
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			ASKKBShipPawn* GeometryShip = World
				? World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity)
				: nullptr;
			USKKBShipTuning* GeometryTuning = MakeTuning();
			if (TestNotNull(TEXT("test world"), World)
				&& TestNotNull(TEXT("a BP_SKKBShip for the geometry"), GeometryShip)
				&& TestNotNull(TEXT("a temp tuning with an explicit yaw and size"), GeometryTuning))
			{
				GeometryTuning->ModelYawDeg = -90.f;
				GeometryTuning->ModelRadiusM = 2.6f;
				GeometryTuning->NotifyEdited();
				SetShipTuning(GeometryShip, GeometryTuning);
				GeometryShip->ApplyShipTuning();

				const FBox ModelBox = GeometryShip->GetModelBox();
				const FVector GeometryScale = GeometryShip->ComputeModelTransform().GetScale3D();
				const double NoseX = ModelBounds.BoxExtent.Y * GeometryScale.X;
				const double HalfWidth = ModelBounds.BoxExtent.X * GeometryScale.X;
				const FVector Nose = SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Nose, ModelBox);
				const FVector Right = SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Right, ModelBox);
				const FVector Left = SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Left, ModelBox);
				TestTrue(*FString::Printf(TEXT("nose anchor %s at the model's half length (%.1f cm)"), *Nose.ToString(), NoseX),
					Nose.Equals(FVector(NoseX, 0.0, 0.0), 0.5));
				TestTrue(*FString::Printf(TEXT("right anchor %s at the model's half width (%.1f cm)"), *Right.ToString(), HalfWidth),
					Right.Equals(FVector(0.0, HalfWidth, 0.0), 0.5));
				TestTrue(*FString::Printf(TEXT("left anchor %s mirrors the right"), *Left.ToString()),
					Left.Equals(FVector(0.0, -HalfWidth, 0.0), 0.5));

				// Every point the Blueprint would place: its anchor on this model (pinned above) plus its table offset, and
				// its mirror with Y negated.
				for (const FSKKBAttachPointSpec& Row : SKKBAttachPoints::GetTable())
				{
					const FVector Expected = SKKBAttachPoints::GetAnchorLocation(Row.Anchor, ModelBox) + Row.OffsetM * 100.0;
					const FVector Actual = GeometryShip->ComputeAttachPointLocation(Row.Point);
					TestTrue(*FString::Printf(TEXT("%s at %s, expected %s"), *SKKBAttachPoints::GetPointName(Row.Point).ToString(),
						*Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 0.01));
					if (Row.Mirror != ESKKBAttachPoint::Count)
					{
						const FVector Mirror = GeometryShip->ComputeAttachPointLocation(Row.Mirror);
						TestTrue(*FString::Printf(TEXT("%s mirrors it: %s"), *SKKBAttachPoints::GetPointName(Row.Mirror).ToString(),
							*Mirror.ToString()), Mirror.Equals(FVector(Expected.X, -Expected.Y, Expected.Z), 0.01));
					}
				}

				// An equivalent angle must turn the model the same way: a designer may enter 270 instead of -90, and the
				// real-asset check above compares the shortest delta (review R2).
				GeometryTuning->ModelYawDeg = 270.f;
				GeometryTuning->NotifyEdited();
				GeometryShip->ApplyShipTuning();
				const double EquivalentYawDelta = FMath::FindDeltaAngleDegrees(
					static_cast<double>(GeometryShip->ComputeModelTransform().Rotator().Yaw), -90.0);
				TestTrue(*FString::Printf(TEXT("an equivalent yaw (270) turns the model like -90 (shortest delta %.3f deg)"),
					EquivalentYawDelta), FMath::Abs(EquivalentYawDelta) <= 0.5);
			}
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		// Without the ten actions and the context the ship ignores every input, and the plugin only logs a warning.
		const FFlightInputActions& Wiring = ShipDefaults->GetInputActions();
		TestTrue(TEXT("every flight action and the mapping context are assigned"), Wiring.IsComplete());
		if (TestNotNull(TEXT("the flight mapping context"), Wiring.Context.Get()))
		{
			TestEqual(TEXT("the plugin's mapping context"), Wiring.Context->GetPathName(),
				FString(TEXT("/FlightControl/Input/IMC_Flight.IMC_Flight")));
		}
		if (TestNotNull(TEXT("the handbrake action"), Wiring.Handbrake.Get()))
		{
			TestEqualSensitive(TEXT("the plugin's handbrake action"), Wiring.Handbrake->GetPathName(),
				FString(TEXT("/FlightControl/Input/IA_FlightHandbrake.IA_FlightHandbrake")));
		}
	});

	It("makes BP_SKKBShip fly DA_SKKBShipTuning", [this]()
	{
		// The designers' asset, read-only here (spec 4.8). A Blueprint saved before #28 keeps its built-in ShipTuning
		// subobject and points Tuning at it, so this is the guard that catches one (Review Focus 3).
		USKKBShipTuning* Tuning = LoadObject<USKKBShipTuning>(nullptr,
			TEXT("/Game/Ship/DA_SKKBShipTuning.DA_SKKBShipTuning"));
		if (!TestNotNull(TEXT("DA_SKKBShipTuning (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), Tuning))
		{
			return;
		}

		UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
		const ASKKBShipPawn* ShipDefaults = ShipClass ? GetDefault<ASKKBShipPawn>(ShipClass) : nullptr;
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass)
			|| !TestNotNull(TEXT("BP_SKKBShip defaults"), ShipDefaults))
		{
			return;
		}
		TestTrue(TEXT("the CDO's Tuning is DA_SKKBShipTuning"), ShipDefaults->GetTuning() == Tuning);

		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		ASKKBShipPawn* Ship = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		if (TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
		{
			TestTrue(TEXT("the spawned ship's Tuning is DA_SKKBShipTuning"), Ship->GetTuning() == Tuning);
		}
		World->DestroyWorld(false);

		TestTrue(TEXT("DA_SKKBShipTuning is an asset"), Tuning->IsAsset());
	});

	It("gives BP_SKKBShip, and a ship spawned from it, a named component on its row's parent for every attach point", [this]()
	{
		UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		const ASKKBShipPawn* ShipDefaults = GetDefault<ASKKBShipPawn>(ShipClass);
		const ASKKBShipPawn* Spawned = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		TestNotNull(TEXT("ship spawned from BP_SKKBShip"), Spawned);

		// A second instance with a larger collision radius proves the placement check below does not assume scale 1.
		// The Blueprint flies the designers' DA_SKKBShipTuning, which the test never writes: it gives the instance a
		// temp asset of its own (spec 4.8).
		ASKKBShipPawn* Scaled = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		USKKBShipTuning* ScaledTuning = MakeTuning();
		if (TestNotNull(TEXT("a scaled BP_SKKBShip"), Scaled)
			&& TestNotNull(TEXT("the scaled ship's tuning"), ScaledTuning))
		{
			ScaledTuning->CollisionRadiusM = 2.f * GetDefault<USKKBShipTuning>()->CollisionRadiusM;
			ScaledTuning->NotifyEdited();
			SetShipTuning(Scaled, ScaledTuning);
			Scaled->ApplyShipTuning();
			TestTrue(*FString::Printf(TEXT("the variant's body is scaled: %s"), *Scaled->GetBody()->GetComponentScale().ToString()),
				Scaled->GetBody()->GetComponentScale().Equals(FVector(Scaled->ComputeBodyScale()), 1e-4));
			TestTrue(TEXT("the variant is not at scale 1"), Scaled->ComputeBodyScale() > 1.5f);
		}

		for (const ASKKBShipPawn* Ship : { ShipDefaults, Spawned, static_cast<const ASKKBShipPawn*>(Scaled) })
		{
			if (!Ship)
			{
				continue;
			}
			const TCHAR* Which = Ship == ShipDefaults ? TEXT("defaults")
				: Ship == Spawned ? TEXT("spawned") : TEXT("scaled");
			for (int32 Index = 0; Index < static_cast<int32>(ESKKBAttachPoint::Count); ++Index)
			{
				const ESKKBAttachPoint Point = static_cast<ESKKBAttachPoint>(Index);
				const FString Name = SKKBAttachPoints::GetPointName(Point).ToString();
				const FSKKBAttachPointSpec* Row = SKKBAttachPoints::FindSpec(Point);
				const USceneComponent* Component = Ship->GetAttachPoint(Point);
				if (!TestNotNull(*FString::Printf(TEXT("%s: %s exists"), Which, *Name), Component) || !Row)
				{
					continue;
				}
				TestEqualSensitive(*FString::Printf(TEXT("%s: %s's component name"), Which, *Name), Component->GetName(), Name);
				// The row and the part meshes say where a point hangs: a wing point on its wing when that wing has a
				// mesh, else on the visual root; Body points on the body, the rest on the visual root. BP_SKKBShip now
				// sets both wings (Task 7), so an instance hangs its wing tips on the wings; the CDO runs no construction
				// and keeps the constructor's graph - every non-body point on the visual root - though
				// ResolveAttachParent still answers for an instance, as the Blueprint's meshes (not this run's
				// construction) decide it.
				const ESKKBAttachParent ParentKind = SKKBAttachPoints::GetParent(Point);
				const USceneComponent* InstanceParent = Ship->GetVisualRoot();
				if (ParentKind == ESKKBAttachParent::Body)
				{
					InstanceParent = Ship->GetBody();
				}
				else if (ParentKind == ESKKBAttachParent::WingLeft || ParentKind == ESKKBAttachParent::WingRight)
				{
					const ESKKBShipPart Wing = ParentKind == ESKKBAttachParent::WingLeft
						? ESKKBShipPart::WingLeft
						: ESKKBShipPart::WingRight;
					InstanceParent = Ship->GetPartMesh(Wing) ? Ship->GetPartComponent(Wing) : Ship->GetVisualRoot();
				}
				TestTrue(*FString::Printf(TEXT("%s: %s's resolved parent"), Which, *Name),
					Ship->ResolveAttachParent(Point) == InstanceParent);
				const USceneComponent* const ConstructorParent = ParentKind == ESKKBAttachParent::Body
					? Ship->GetBody()
					: Ship->GetVisualRoot();
				TestTrue(*FString::Printf(TEXT("%s: %s on %s"), Which, *Name,
					Ship == ShipDefaults ? TEXT("the constructor's parent") : TEXT("its resolved parent")),
					Component->GetAttachParent() == (Ship == ShipDefaults ? ConstructorParent : InstanceParent));
				if (Ship != ShipDefaults)
				{
					// The placed location is in the ship's unscaled frame. A body-parented component's relative
					// location is divided by the body's collision scale, so measure its world position instead.
					const FVector Unscaled = FTransform(Ship->GetActorQuat(), Ship->GetActorLocation())
						.InverseTransformPosition(Component->GetComponentLocation());
					TestTrue(*FString::Printf(TEXT("%s: %s placed"), Which, *Name),
						Unscaled.Equals(Ship->ComputeAttachPointLocation(Point), 0.01));
				}
			}

			// Both wings are present on BP_SKKBShip, so each wing tip follows its own wing's swing: this is the
			// Task 4 rule with nothing missing (the CDO above keeps the constructor's graph instead).
			if (Ship != ShipDefaults)
			{
				const USceneComponent* LeftTip = Ship->GetAttachPoint(ESKKBAttachPoint::WingTipLeft);
				const USceneComponent* RightTip = Ship->GetAttachPoint(ESKKBAttachPoint::WingTipRight);
				TestTrue(*FString::Printf(TEXT("%s: the left wing tip hangs on the left wing"), Which),
					LeftTip && LeftTip->GetAttachParent() == Ship->GetPartComponent(ESKKBShipPart::WingLeft));
				TestTrue(*FString::Printf(TEXT("%s: the right wing tip hangs on the right wing"), Which),
					RightTip && RightTip->GetAttachParent() == Ship->GetPartComponent(ESKKBShipPart::WingRight));
			}
		}
		World->DestroyWorld(false);
	});

	It("ships a collision mesh centred on the origin with one 1 m collision sphere", [this]()
	{
		const UStaticMesh* Collision = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Ship/SM_SKKBShipCollision.SM_SKKBShipCollision"));
		if (!TestNotNull(TEXT("SM_SKKBShipCollision (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), Collision))
		{
			return;
		}

		// The radius is measured around the box centre, so the centre must be the pivot too or GroundClearance lies.
		// The mesh is a fixed 1 m sphere: the ship reaches CollisionRadiusM by scaling its body (decision 11), so tuning
		// the radius never changes this asset.
		constexpr float ExpectedRadiusCm = 100.f;
		const FBoxSphereBounds Bounds = Collision->GetBounds();
		TestTrue(*FString::Printf(TEXT("the mesh's bounding sphere is centred on the pivot: %s"), *Bounds.Origin.ToString()),
			Bounds.Origin.IsNearlyZero(1.0));
		TestEqual(TEXT("the mesh's bounding sphere radius"), static_cast<float>(Bounds.SphereRadius), ExpectedRadiusCm, 1.f);
		const UBodySetup* BodySetup = Collision->GetBodySetup();
		if (!TestNotNull(TEXT("body setup"), BodySetup))
		{
			return;
		}
		TestEqual(TEXT("one simple collision sphere"), BodySetup->AggGeom.SphereElems.Num(), 1);
		TestEqual(TEXT("the sphere is the only simple collision"), BodySetup->AggGeom.GetElementCount(), 1);
		if (BodySetup->AggGeom.SphereElems.Num() == 1)
		{
			const FKSphereElem& Sphere = BodySetup->AggGeom.SphereElems[0];
			TestTrue(*FString::Printf(TEXT("the collision sphere is centred on the pivot: %s"), *Sphere.Center.ToString()),
				Sphere.Center.IsNearlyZero(1.0));
			TestEqual(TEXT("the sphere's radius"), Sphere.Radius, ExpectedRadiusCm, 1.f);
		}
	});

	It("gives BP_SKKBShip the chase arm, chasing exactly when the flown tuning asks", [this]()
	{
		UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		ASKKBShipPawn* Ship = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		if (TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
		{
			// The Blueprint was saved when the arm was a plain USpringArmComponent; loading keeps the native subclass.
			USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>();
			UFlightChaseArmComponent* ChaseArm = Cast<UFlightChaseArmComponent>(Arm);
			if (TestNotNull(TEXT("the arm is a UFlightChaseArmComponent"), ChaseArm))
			{
				// The real Blueprint flies the designers' asset; ChaseArm follows that asset's bChaseCamera, which
				// the README invites the designers to change, so the test never assumes a constant (spec 4.8).
				const USKKBShipTuning* FlownNumbers = Ship->GetShipNumbers();
				if (TestNotNull(TEXT("the numbers BP_SKKBShip flies"), FlownNumbers))
				{
					static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
					TestEqual(TEXT("the real BP chases exactly when its asset asks"),
						ChaseArm->IsChasing(), FlownNumbers->Control.bChaseCamera);
				}

				// Both modes on explicit temp assets, so a designer's edit cannot hide a broken chase wiring.
				for (const bool bChase : { true, false })
				{
					USKKBShipTuning* Tuning = MakeTuning();
					if (!TestNotNull(TEXT("a temp tuning for the chase mode"), Tuning))
					{
						break;
					}
					Tuning->Control.bChaseCamera = bChase;
					Tuning->NotifyEdited();
					SetShipTuning(Ship, Tuning);
					Ship->RefreshTuningIfChanged();
					static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
					TestEqual(*FString::Printf(TEXT("the ship chases when the asset says %s"),
						bChase ? TEXT("true") : TEXT("false")), ChaseArm->IsChasing(), bChase);
				}
			}
		}
		World->DestroyWorld(false);
	});

	It("spawns BP_SKKBShip from the game mode, by Blueprint and by the C++ default", [this]()
	{
		UClass* ModeClass = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/Flight/BP_SKKBGameMode.BP_SKKBGameMode_C"));
		if (TestNotNull(TEXT("BP_SKKBGameMode (run git lfs pull if missing)"), ModeClass))
		{
			const UClass* PawnClass = GetDefault<AGameModeBase>(ModeClass)->DefaultPawnClass.Get();
			if (TestNotNull(TEXT("BP_SKKBGameMode's default pawn"), PawnClass))
			{
				TestTrue(*FString::Printf(TEXT("default pawn %s"), *PawnClass->GetPathName()),
					PawnClass->GetPathName().EndsWith(TEXT("BP_SKKBShip_C"))
					&& PawnClass->IsChildOf(ASKKBShipPawn::StaticClass()));
			}
		}

		TestTrue(TEXT("the native game mode spawns the SKKB ship"),
			GetDefault<ASKKBGameMode>()->DefaultPawnClass == ASKKBShipPawn::StaticClass());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
