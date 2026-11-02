#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Flight/Game/FCSGameMode.h"
#include "FlightControlTuning.h"
#include "GameFramework/GameModeBase.h"
#include "InputMappingContext.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/World.h"
#include "Ship/SeikanShipAttachPoints.h"
#include "Ship/SeikanShipPawn.h"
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
		if (!TestNotNull(TEXT("BP_SeikanShip (run the setup script)"), ShipClass))
		{
			return;
		}
		const ASeikanShipPawn* ShipDefaults = GetDefault<ASeikanShipPawn>(ShipClass);
		if (!TestNotNull(TEXT("BP_SeikanShip defaults"), ShipDefaults))
		{
			return;
		}

		UStaticMesh* BodyMesh = DefaultObjectProperty<UStaticMesh>(ShipClass, TEXT("BodyMesh"));
		if (TestNotNull(TEXT("body mesh (BodyMesh)"), BodyMesh))
		{
			TestEqual(TEXT("the collision sphere is the body"), BodyMesh->GetPathName(),
				FString(TEXT("/Game/Ship/SM_SeikanShipCollision.SM_SeikanShipCollision")));
		}

		// The 1 m collision is the mesh's radius times the Body component's scale, so the Body must stay unscaled.
		const UStaticMeshComponent* const BodyComponent = ShipDefaults->GetBody();
		if (TestNotNull(TEXT("the ship's body"), BodyComponent))
		{
			TestTrue(*FString::Printf(TEXT("the body is unscaled: %s"), *BodyComponent->GetRelativeScale3D().ToString()),
				BodyComponent->GetRelativeScale3D().Equals(FVector::OneVector, 1e-4));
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
			TestEqual(TEXT("model yaw turns the nose (+Y) to +X"), ModelTransform.Rotator().Yaw, -90.0, 0.5);

			const FVector Scale = ModelTransform.GetScale3D();
			TestTrue(*FString::Printf(TEXT("uniform scale %s"), *Scale.ToString()),
				Scale.X > 0.0 && FMath::IsNearlyEqual(Scale.X, Scale.Y, 1e-4) && FMath::IsNearlyEqual(Scale.X, Scale.Z, 1e-4));

			const FBoxSphereBounds ModelBounds = ModelMesh->GetBounds();
			// The model is enlarged to read like the old game's ship; the collision sphere it flies on stays 1 m.
			TestEqual(TEXT("the model's bounding sphere is 2.6 m"), ModelBounds.SphereRadius * Scale.X, 260.0, 5.0);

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

		const UFlightControlTuning* Tuning = DefaultObjectProperty<UFlightControlTuning>(ShipClass, TEXT("Tuning"));
		if (TestNotNull(TEXT("tuning (Tuning)"), Tuning))
		{
			TestEqual(TEXT("the ship's tuning asset"), Tuning->GetPathName(),
				FString(TEXT("/Game/Ship/DA_SeikanShipTuning.DA_SeikanShipTuning")));
		}

		// Without the nine actions and the context the ship ignores every input, and the plugin only logs a warning.
		const FFlightInputActions& Wiring = ShipDefaults->GetInputActions();
		TestTrue(TEXT("every flight action and the mapping context are assigned"), Wiring.IsComplete());
		if (TestNotNull(TEXT("the flight mapping context"), Wiring.Context.Get()))
		{
			TestEqual(TEXT("the plugin's mapping context"), Wiring.Context->GetPathName(),
				FString(TEXT("/FlightControl/Input/IMC_Flight.IMC_Flight")));
		}
	});

	It("gives BP_SeikanShip, and a ship spawned from it, a named component on its row's parent for every attach point", [this]()
	{
		UClass* ShipClass = LoadClass<ASeikanShipPawn>(nullptr, TEXT("/Game/Ship/BP_SeikanShip.BP_SeikanShip_C"));
		if (!TestNotNull(TEXT("BP_SeikanShip (run the setup script)"), ShipClass))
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

		for (const ASeikanShipPawn* Ship : { ShipDefaults, Spawned })
		{
			if (!Ship)
			{
				continue;
			}
			const TCHAR* Which = Ship == ShipDefaults ? TEXT("defaults") : TEXT("spawned");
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
				if (Ship == Spawned)
				{
					TestTrue(*FString::Printf(TEXT("spawned: %s placed"), *Name),
						Component->GetRelativeLocation().Equals(Ship->ComputeAttachPointLocation(Point), 0.01));
				}
			}
		}
		World->DestroyWorld(false);
	});

	It("ships a collision mesh centred on the origin with one 1 m collision sphere", [this]()
	{
		const UStaticMesh* Collision = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Ship/SM_SeikanShipCollision.SM_SeikanShipCollision"));
		if (!TestNotNull(TEXT("SM_SeikanShipCollision (run the setup script)"), Collision))
		{
			return;
		}

		// The radius is measured around the box centre, so the centre must be the pivot too or GroundClearance lies.
		const FBoxSphereBounds Bounds = Collision->GetBounds();
		TestTrue(*FString::Printf(TEXT("the mesh's bounding sphere is centred on the pivot: %s"), *Bounds.Origin.ToString()),
			Bounds.Origin.IsNearlyZero(1.0));
		TestEqual(TEXT("the mesh's bounding sphere radius"), Bounds.SphereRadius, 100.0, 1.0);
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
			TestEqual(TEXT("the sphere's radius"), Sphere.Radius, 100.f, 1.f);
		}
	});

	It("copies the plugin's default tuning and changes only the prototype's speed, view and size", [this]()
	{
		const UFlightControlTuning* Tuning = LoadObject<UFlightControlTuning>(nullptr,
			TEXT("/Game/Ship/DA_SeikanShipTuning.DA_SeikanShipTuning"));
		const UFlightControlTuning* PluginDefault = LoadObject<UFlightControlTuning>(nullptr,
			TEXT("/FlightControl/Tuning/DA_FlightControlTuning_Default.DA_FlightControlTuning_Default"));
		if (!TestNotNull(TEXT("DA_SeikanShipTuning (run the setup script)"), Tuning)
			|| !TestNotNull(TEXT("the plugin's default tuning (run git lfs pull if missing)"), PluginDefault))
		{
			return;
		}

		TestEqual(TEXT("TopSpeed"), Tuning->Control.TopSpeed, 60.f, 0.01f);
		TestEqual(TEXT("AfterburnerMultiplier"), Tuning->Control.AfterburnerMultiplier, 100.f / 60.f, 0.01f);
		TestEqual(TEXT("BaseFOV"), Tuning->Control.BaseFOV, 121.28f, 0.01f);
		TestEqual(TEXT("AfterburnerFOVBonus"), Tuning->Control.AfterburnerFOVBonus, 11.27f, 0.01f);
		TestEqual(TEXT("MaxVisualRoll"), Tuning->Control.MaxVisualRoll, 60.f, 0.01f);
		TestEqual(TEXT("ArmLength (brought closer for the larger model)"), Tuning->Control.ArmLength, 5.5f, 0.01f);
		TestEqual(TEXT("CameraHeight (brought closer for the larger model)"), Tuning->Control.CameraHeight, 1.f, 0.01f);
		TestEqual(TEXT("GroundClearance (the sphere's centre, 1 m above its bottom)"), Tuning->Body.GroundClearance, 1.f, 0.01f);

		// The mesh is centred on the pivot and turned by ComputeModelTransform(), so the tuning stays at the plugin's 0.
		TestEqual(TEXT("MeshYawOffsetDeg stays the plugin's"), Tuning->Body.MeshYawOffsetDeg, PluginDefault->Body.MeshYawOffsetDeg, 0.f);
		TestEqual(TEXT("MeshYawOffsetDeg is 0"), Tuning->Body.MeshYawOffsetDeg, 0.f, 1e-6f);

		// Every field the brief does not change is the plugin asset's, compared by reflection because the asset is
		// binary: a value changed in the editor leaves no diff.
		const TSet<FName> BodyOverrides = {
			GET_MEMBER_NAME_CHECKED(FFlightBodyParams, GroundClearance),
		};
		for (TFieldIterator<FProperty> Property(FFlightBodyParams::StaticStruct()); Property; ++Property)
		{
			if (BodyOverrides.Contains(Property->GetFName()))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("Body.%s is the plugin default"), *Property->GetName()),
				Property->Identical_InContainer(&Tuning->Body, &PluginDefault->Body));
		}

		const TSet<FName> ControlOverrides = {
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, TopSpeed),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, AfterburnerMultiplier),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, BaseFOV),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, AfterburnerFOVBonus),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, MaxVisualRoll),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, ArmLength),
			GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraHeight),
		};
		for (TFieldIterator<FProperty> Property(FFlightControlParams::StaticStruct()); Property; ++Property)
		{
			if (ControlOverrides.Contains(Property->GetFName()))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("Control.%s is the plugin default"), *Property->GetName()),
				Property->Identical_InContainer(&Tuning->Control, &PluginDefault->Control));
		}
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
					PawnClass->GetPathName().EndsWith(TEXT("BP_SeikanShip_C")));
			}
		}

		TestTrue(TEXT("the native game mode spawns the Seikan ship"),
			GetDefault<AFCSGameMode>()->DefaultPawnClass == ASeikanShipPawn::StaticClass());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
