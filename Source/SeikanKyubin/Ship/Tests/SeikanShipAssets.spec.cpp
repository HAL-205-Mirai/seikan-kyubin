#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Flight/Game/FCSGameMode.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/World.h"
#include "FlightChaseArmComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Ship/SeikanShipAttachPoints.h"
#include "Ship/SeikanShipPawn.h"
#include "Ship/SeikanShipTuning.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipAssetsSpec, "SeikanKyubin.Ship.Assets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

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

END_DEFINE_SPEC(FSeikanShipAssetsSpec)

void FSeikanShipAssetsSpec::Define()
{
	It("makes BP_SeikanShip a Seikan ship with the transport model, the collision sphere and the attach points", [this]()
	{
		UClass* ShipClass = LoadClass<ASeikanShipPawn>(nullptr, TEXT("/Game/Ship/BP_SeikanShip.BP_SeikanShip_C"));
		if (!TestNotNull(TEXT("BP_SeikanShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		const ASeikanShipPawn* ShipDefaults = GetDefault<ASeikanShipPawn>(ShipClass);
		const USeikanShipTuning* ClassDefaults = GetDefault<USeikanShipTuning>();
		if (!TestNotNull(TEXT("BP_SeikanShip defaults"), ShipDefaults)
			|| !TestNotNull(TEXT("USeikanShipTuning class defaults"), ClassDefaults))
		{
			return;
		}

		UStaticMesh* BodyMesh = DefaultObjectProperty<UStaticMesh>(ShipClass, TEXT("BodyMesh"));
		float CollisionSphereRadius = 0.f;
		if (TestNotNull(TEXT("body mesh (BodyMesh)"), BodyMesh))
		{
			TestEqual(TEXT("the collision sphere is the body"), BodyMesh->GetPathName(),
				FString(TEXT("/Game/Ship/SM_SeikanShipCollision.SM_SeikanShipCollision")));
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
				ClassDefaults->CollisionRadiusM * 100.f / CollisionSphereRadius, 1e-4f);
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
			TestEqual(TEXT("the transport model"), ModelMesh->GetPathName(),
				FString(TEXT("/Game/PolygonSciFiSpace/Meshes/Vehicles/SM_Ship_Transport_01.SM_Ship_Transport_01")));

			const FTransform ModelTransform = ShipDefaults->ComputeModelTransform();
			TestEqual(TEXT("model yaw turns the nose (+Y) to +X"), ModelTransform.Rotator().Yaw,
				static_cast<double>(ClassDefaults->ModelYawDeg), 0.5);

			const FVector Scale = ModelTransform.GetScale3D();
			TestTrue(*FString::Printf(TEXT("uniform scale %s"), *Scale.ToString()),
				Scale.X > 0.0 && FMath::IsNearlyEqual(Scale.X, Scale.Y, 1e-4) && FMath::IsNearlyEqual(Scale.X, Scale.Z, 1e-4));

			const FBoxSphereBounds ModelBounds = ModelMesh->GetBounds();
			// The model is sized by ModelRadiusM; the tuning spec pins the design value, this one follows the class default.
			TestEqual(TEXT("the model's bounding sphere is ModelRadiusM"), ModelBounds.SphereRadius * Scale.X,
				static_cast<double>(ClassDefaults->ModelRadiusM) * 100.0, 5.0);

			// The anchors follow the model, measured here from the mesh itself: the -90 yaw turns the mesh's Y half axis
			// into the nose and its X half width into the sides, and the setup centres the model on the ship.
			const FBox ModelBox = ShipDefaults->GetModelBox();
			const double NoseX = ModelBounds.BoxExtent.Y * Scale.X;
			const double HalfWidth = ModelBounds.BoxExtent.X * Scale.X;
			const FVector Nose = SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Nose, ModelBox);
			const FVector Right = SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Right, ModelBox);
			const FVector Left = SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Left, ModelBox);
			TestTrue(*FString::Printf(TEXT("nose anchor %s at the model's half length (%.1f cm)"), *Nose.ToString(), NoseX),
				Nose.Equals(FVector(NoseX, 0.0, 0.0), 0.5));
			TestTrue(*FString::Printf(TEXT("right anchor %s at the model's half width (%.1f cm)"), *Right.ToString(), HalfWidth),
				Right.Equals(FVector(0.0, HalfWidth, 0.0), 0.5));
			TestTrue(*FString::Printf(TEXT("left anchor %s mirrors the right"), *Left.ToString()),
				Left.Equals(FVector(0.0, -HalfWidth, 0.0), 0.5));

			// Every point the Blueprint would place: its anchor on this model (pinned above) plus its table offset, and
			// its mirror with Y negated.
			for (const FSeikanAttachPointSpec& Row : SeikanAttachPoints::GetTable())
			{
				const FVector Expected = SeikanAttachPoints::GetAnchorLocation(Row.Anchor, ModelBox) + Row.OffsetM * 100.0;
				const FVector Actual = ShipDefaults->ComputeAttachPointLocation(Row.Point);
				TestTrue(*FString::Printf(TEXT("%s at %s, expected %s"), *SeikanAttachPoints::GetPointName(Row.Point).ToString(),
					*Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 0.01));
				if (Row.Mirror != ESeikanAttachPoint::Count)
				{
					const FVector Mirror = ShipDefaults->ComputeAttachPointLocation(Row.Mirror);
					TestTrue(*FString::Printf(TEXT("%s mirrors it: %s"), *SeikanAttachPoints::GetPointName(Row.Mirror).ToString(),
						*Mirror.ToString()), Mirror.Equals(FVector(Expected.X, -Expected.Y, Expected.Z), 0.01));
				}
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

	It("gives BP_SeikanShip, and a ship spawned from it, a named component on its row's parent for every attach point", [this]()
	{
		UClass* ShipClass = LoadClass<ASeikanShipPawn>(nullptr, TEXT("/Game/Ship/BP_SeikanShip.BP_SeikanShip_C"));
		if (!TestNotNull(TEXT("BP_SeikanShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		const ASeikanShipPawn* ShipDefaults = GetDefault<ASeikanShipPawn>(ShipClass);
		const ASeikanShipPawn* Spawned = World->SpawnActor<ASeikanShipPawn>(ShipClass, FTransform::Identity);
		TestNotNull(TEXT("ship spawned from BP_SeikanShip"), Spawned);

		// A second instance with a larger collision radius proves the placement check below does not assume scale 1.
		// ShipTuning can be a Blueprint CDO's subobject (the regression the tuning tests watch for); writing it then
		// would pollute the CDO for the rest of the session, so write only on an owned subobject.
		ASeikanShipPawn* Scaled = World->SpawnActor<ASeikanShipPawn>(ShipClass, FTransform::Identity);
		if (TestNotNull(TEXT("a scaled BP_SeikanShip"), Scaled)
			&& TestTrue(TEXT("the scaled ship owns its tuning"), Scaled->ShipTuning && Scaled->ShipTuning->GetOuter() == Scaled))
		{
			Scaled->ShipTuning->CollisionRadiusM = 2.f * GetDefault<USeikanShipTuning>()->CollisionRadiusM;
			Scaled->ApplyShipTuning();
			TestTrue(*FString::Printf(TEXT("the variant's body is scaled: %s"), *Scaled->GetBody()->GetComponentScale().ToString()),
				Scaled->GetBody()->GetComponentScale().Equals(FVector(Scaled->ComputeBodyScale()), 1e-4));
			TestTrue(TEXT("the variant is not at scale 1"), Scaled->ComputeBodyScale() > 1.5f);
		}

		for (const ASeikanShipPawn* Ship : { ShipDefaults, Spawned, static_cast<const ASeikanShipPawn*>(Scaled) })
		{
			if (!Ship)
			{
				continue;
			}
			const TCHAR* Which = Ship == ShipDefaults ? TEXT("defaults")
				: Ship == Spawned ? TEXT("spawned") : TEXT("scaled");
			for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
			{
				const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
				const FString Name = SeikanAttachPoints::GetPointName(Point).ToString();
				const FSeikanAttachPointSpec* Row = SeikanAttachPoints::FindSpec(Point);
				const USceneComponent* Component = Ship->GetAttachPoint(Point);
				if (!TestNotNull(*FString::Printf(TEXT("%s: %s exists"), Which, *Name), Component) || !Row)
				{
					continue;
				}
				TestEqualSensitive(*FString::Printf(TEXT("%s: %s's component name"), Which, *Name), Component->GetName(), Name);
				const USceneComponent* Parent = Row->Parent == ESeikanAttachParent::Body ? Ship->GetBody() : Ship->GetVisualRoot();
				TestTrue(*FString::Printf(TEXT("%s: %s on its row's parent"), Which, *Name), Component->GetAttachParent() == Parent);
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
		}
		World->DestroyWorld(false);
	});

	It("ships a collision mesh centred on the origin with one 1 m collision sphere", [this]()
	{
		const UStaticMesh* Collision = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Ship/SM_SeikanShipCollision.SM_SeikanShipCollision"));
		if (!TestNotNull(TEXT("SM_SeikanShipCollision (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), Collision))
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

	It("gives BP_SeikanShip the chase arm, chasing after a tick", [this]()
	{
		UClass* ShipClass = LoadClass<ASeikanShipPawn>(nullptr, TEXT("/Game/Ship/BP_SeikanShip.BP_SeikanShip_C"));
		if (!TestNotNull(TEXT("BP_SeikanShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		ASeikanShipPawn* Ship = World->SpawnActor<ASeikanShipPawn>(ShipClass, FTransform::Identity);
		if (TestNotNull(TEXT("a BP_SeikanShip instance"), Ship))
		{
			// The Blueprint was saved when the arm was a plain USpringArmComponent; loading keeps the native subclass.
			USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>();
			UFlightChaseArmComponent* ChaseArm = Cast<UFlightChaseArmComponent>(Arm);
			if (TestNotNull(TEXT("the arm is a UFlightChaseArmComponent"), ChaseArm))
			{
				static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
				ChaseArm->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
				TestTrue(TEXT("the game ship chases"), ChaseArm->IsChasing());
			}
		}
		World->DestroyWorld(false);
	});

	It("makes BP_SeikanShip fly on its own built-in tuning", [this]()
	{
		UClass* ShipClass = LoadClass<ASeikanShipPawn>(nullptr, TEXT("/Game/Ship/BP_SeikanShip.BP_SeikanShip_C"));
		if (!TestNotNull(TEXT("BP_SeikanShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		const ASeikanShipPawn* ShipDefaults = GetDefault<ASeikanShipPawn>(ShipClass);
		const USeikanShipTuning* ClassDefaults = GetDefault<USeikanShipTuning>();
		if (!TestNotNull(TEXT("BP_SeikanShip defaults"), ShipDefaults)
			|| !TestNotNull(TEXT("USeikanShipTuning defaults"), ClassDefaults))
		{
			return;
		}

		// The loaded Blueprint CDO owns its tuning: its Tuning is its own ShipTuning default subobject, not the
		// C++ CDO's and not a deleted asset. IsTuningOwnedByShip also catches a compile-on-load that left it null.
		TestTrue(TEXT("the CDO owns its tuning"), ShipDefaults->IsTuningOwnedByShip());
		TestTrue(TEXT("the CDO's numbers are its ShipTuning"),
			ShipDefaults->GetShipNumbers() == ShipDefaults->ShipTuning.Get());
		if (TestNotNull(TEXT("the CDO's ShipTuning"), ShipDefaults->ShipTuning.Get()))
		{
			TestTrue(TEXT("ShipTuning's outer is the BP CDO"), ShipDefaults->ShipTuning->GetOuter() == ShipDefaults);
			// Every value is the C++ class default: the game's numbers live in USeikanShipTuning's constructor.
			for (TFieldIterator<FProperty> Property(USeikanShipTuning::StaticClass()); Property; ++Property)
			{
				TestTrue(*FString::Printf(TEXT("%s is the class default"), *Property->GetName()),
					Property->Identical_InContainer(ShipDefaults->ShipTuning.Get(), ClassDefaults));
			}
		}

		// A real instance gets its own ShipTuning, and seikan.Tune changes it, not the Blueprint's template.
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		ASeikanShipPawn* Ship = World->SpawnActor<ASeikanShipPawn>(ShipClass, FTransform::Identity);
		if (TestNotNull(TEXT("a BP_SeikanShip instance"), Ship))
		{
			TestTrue(TEXT("the instance's ShipTuning is its own"),
				Ship->ShipTuning && Ship->ShipTuning->GetOuter() == Ship);
			TestTrue(TEXT("the instance's numbers are its ShipTuning"),
				Ship->GetShipNumbers() == Ship->ShipTuning.Get());
			// Run Tune only when the instance really owns its own subobject: on the regression this test exists to
			// catch, IsTuningOwnedByShip can be true while ShipTuning is the Blueprint CDO's, and the write would
			// land in the CDO.
			const bool bRunsOnItsOwn = TestTrue(TEXT("the instance owns its tuning"), Ship->IsTuningOwnedByShip())
				&& Ship->ShipTuning && Ship->ShipTuning->GetOuter() == Ship;
			const bool bHasCdosTuning = TestNotNull(TEXT("the BP CDO's ShipTuning"), ShipDefaults->ShipTuning.Get());
			if (bRunsOnItsOwn && bHasCdosTuning)
			{
				// Derive the tuned value from the class default, so a constructor tune does not make this vacuous.
				const float DefaultTopSpeed = ClassDefaults->Control.TopSpeed;
				const float TunedTopSpeed = DefaultTopSpeed + 10.f;
				const FString Command = FString::Printf(TEXT("seikan.Tune TopSpeed %s"),
					*FString::SanitizeFloat(TunedTopSpeed));
				TestTrue(TEXT("seikan.Tune runs"), IConsoleManager::Get().ProcessUserConsoleInput(*Command, *GLog, World));
				TestEqual(TEXT("the instance changed"), Ship->ShipTuning->Control.TopSpeed, TunedTopSpeed, 1e-4f);
				TestEqual(TEXT("the BP CDO's ShipTuning did not"),
					ShipDefaults->ShipTuning->Control.TopSpeed, DefaultTopSpeed, 1e-4f);
			}
		}
		World->DestroyWorld(false);

		// The old tuning asset is retired: the ship's numbers live in C++ now.
		TestFalse(TEXT("DA_SeikanShipTuning is deleted"),
			FPackageName::DoesPackageExist(TEXT("/Game/Ship/DA_SeikanShipTuning")));
	});

	It("spawns BP_SeikanShip from the game mode, by Blueprint and by the C++ default", [this]()
	{
		UClass* ModeClass = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/Flight/BP_FCSGameMode.BP_FCSGameMode_C"));
		if (TestNotNull(TEXT("BP_FCSGameMode (run git lfs pull if missing)"), ModeClass))
		{
			const UClass* PawnClass = GetDefault<AGameModeBase>(ModeClass)->DefaultPawnClass.Get();
			if (TestNotNull(TEXT("BP_FCSGameMode's default pawn"), PawnClass))
			{
				TestTrue(*FString::Printf(TEXT("default pawn %s"), *PawnClass->GetPathName()),
					PawnClass->GetPathName().EndsWith(TEXT("BP_SeikanShip_C"))
					&& PawnClass->IsChildOf(ASeikanShipPawn::StaticClass()));
			}
		}

		TestTrue(TEXT("the native game mode spawns the Seikan ship"),
			GetDefault<AFCSGameMode>()->DefaultPawnClass == ASeikanShipPawn::StaticClass());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
