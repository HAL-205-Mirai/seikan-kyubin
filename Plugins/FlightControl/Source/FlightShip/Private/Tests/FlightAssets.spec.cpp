#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedActionKeyMapping.h"
#include "FlightControlTuning.h"
#include "FlightDebugHUD.h"
#include "FlightShipPawn.h"
#include "FlightShipTestWorld.h"
#include "FlightTestPlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightAssetsSpec, "FlightControl.Ship.FlightAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	const UInputMappingContext* Context = nullptr;
	UClass* ShipClass = nullptr;
	UClass* GameModeClass = nullptr;
	FFlightInputActions Actions;

	bool RequireAssets()
	{
		if (!Context || !ShipClass || !GameModeClass)
		{
			AddError(TEXT("the flight assets are missing from Plugins/FlightControl/Content; run git lfs pull"));
			return false;
		}
		return true;
	}

	const FEnhancedActionKeyMapping* Find(const UInputAction* Action, const FKey& Key) const
	{
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			if (Mapping.Action == Action && Mapping.Key == Key)
			{
				return &Mapping;
			}
		}
		return nullptr;
	}

	/** Runs a mapping's modifiers on a unit press, as Enhanced Input does. */
	FInputActionValue Press(const UInputAction* Action, const FKey& Key, const FInputActionValue& Unit)
	{
		const FEnhancedActionKeyMapping* Mapping = Find(Action, Key);
		if (!TestNotNull(*FString::Printf(TEXT("mapping for %s"), *Key.ToString()), Mapping))
		{
			return FInputActionValue();
		}
		FInputActionValue Value = Unit;
		for (const TObjectPtr<UInputModifier>& Modifier : Mapping->Modifiers)
		{
			Value = Modifier->ModifyRaw(nullptr, Value, 0.f);
		}
		return Value;
	}

	void ExpectAxis(const UInputAction* Action, const FKey& Key, float Expected)
	{
		TestEqual(*FString::Printf(TEXT("%s press"), *Key.ToString()), Press(Action, Key, FInputActionValue(1.f)).Get<float>(), Expected);
	}

END_DEFINE_SPEC(FFlightAssetsSpec)

void FFlightAssetsSpec::Define()
{
	BeforeEach([this]()
	{
		World = FlightShipTest::CreateWorld();
		Context = LoadObject<UInputMappingContext>(nullptr, TEXT("/FlightControl/Input/IMC_Flight.IMC_Flight"));
		ShipClass = LoadClass<AFlightShipPawn>(nullptr, TEXT("/FlightControl/Ship/BP_FlightSampleShip.BP_FlightSampleShip_C"));
		GameModeClass = LoadClass<AGameModeBase>(nullptr, TEXT("/FlightControl/Game/BP_FlightTestGameMode.BP_FlightTestGameMode_C"));
		Actions = ShipClass ? GetDefault<AFlightShipPawn>(ShipClass)->GetInputActions() : FFlightInputActions();
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Context = nullptr;
		ShipClass = nullptr;
		GameModeClass = nullptr;
		Actions = FFlightInputActions();
	});

	It("maps the flight actions, under the Flight_ names, with no respawn, roll or shoulder keys", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		const TArray<FEnhancedActionKeyMapping>& Mappings = Context->GetMappings();
		TestEqual(TEXT("mapping count"), Mappings.Num(), 18);

		const TArray<FString> Names = {
			TEXT("Flight_Thrust_Pad"), TEXT("Flight_ThrustButton_Pad"), TEXT("Flight_Afterburner_Pad"),
			TEXT("Flight_Handbrake_Pad"), TEXT("Flight_AutoLevel_Pad"), TEXT("Flight_PitchUp_KBM"),
			TEXT("Flight_PitchDown_KBM"), TEXT("Flight_TurnRight_KBM"), TEXT("Flight_TurnLeft_KBM"),
			TEXT("Flight_Thrust_KBM"), TEXT("Flight_Afterburner_KBM"), TEXT("Flight_Handbrake_KBM"),
			TEXT("Flight_AutoLevel_KBM"), TEXT("Flight_FreeLook_KBM"),
		};
		TSet<FString> Named;
		const TSet<FKey> Forbidden = {
			EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Q, EKeys::E, EKeys::BackSpace,
			EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftTriggerAxis, EKeys::LeftControl,
		};
		for (const FEnhancedActionKeyMapping& Mapping : Mappings)
		{
			if (Mapping.IsPlayerMappable())
			{
				Named.Add(Mapping.GetMappingName().ToString());
			}
			TestFalse(*FString::Printf(TEXT("%s is a respawn, roll, shoulder or throttle-down key"), *Mapping.Key.ToString()),
				Forbidden.Contains(Mapping.Key));
		}
		TestEqual(TEXT("rebindable mappings"), Named.Num(), Names.Num());
		for (const FString& Name : Names)
		{
			TestTrue(*FString::Printf(TEXT("%s is mapped"), *Name), Named.Contains(Name));
		}
	});

	It("turns on the left stick's X and A/D, pitches on Y and W/S, thrusts on RT and Shift", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		ExpectAxis(Actions.Turn, EKeys::Gamepad_LeftX, 1.f);
		ExpectAxis(Actions.Turn, EKeys::D, 1.f);
		ExpectAxis(Actions.Turn, EKeys::A, -1.f);
		ExpectAxis(Actions.Pitch, EKeys::Gamepad_LeftY, -1.f);
		ExpectAxis(Actions.Pitch, EKeys::S, 1.f);
		ExpectAxis(Actions.Pitch, EKeys::W, -1.f);
		ExpectAxis(Actions.Throttle, EKeys::Gamepad_RightTriggerAxis, 1.f);
		ExpectAxis(Actions.Throttle, EKeys::LeftShift, 1.f);
		// The engine reports the right stick's Y as + down (the left stick's as + up).
		const FVector2D StickUp = Press(Actions.LookStick, EKeys::Gamepad_Right2D, FInputActionValue(FVector2D(0.3, -1.0))).Get<FVector2D>();
		TestTrue(*FString::Printf(TEXT("right stick up -> %s"), *StickUp.ToString()), StickUp.Equals(FVector2D(0.3, 1.0), 1e-6));
	});

	It("maps A to the thrust button and the afterburner with no triggers and no chord", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		if (TestNotNull(TEXT("thrust button action"), Actions.ThrustButton.Get()))
		{
			const FEnhancedActionKeyMapping* Button = Find(Actions.ThrustButton, EKeys::Gamepad_FaceButton_Bottom);
			if (TestNotNull(TEXT("A mapped to the thrust button"), Button))
			{
				TestEqual(TEXT("the thrust button has no triggers"), Button->Triggers.Num(), 0);
			}
		}
		const FEnhancedActionKeyMapping* Afterburner = Find(Actions.Afterburner, EKeys::Gamepad_FaceButton_Bottom);
		if (TestNotNull(TEXT("A mapped to the afterburner"), Afterburner))
		{
			TestEqual(TEXT("the afterburner's A has no triggers"), Afterburner->Triggers.Num(), 0);
		}
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			for (const TObjectPtr<UInputTrigger>& Trigger : Mapping.Triggers)
			{
				TestNull(*FString::Printf(TEXT("%s carries no chord trigger"), *Mapping.Key.ToString()),
					Cast<UInputTriggerChordAction>(Trigger.Get()));
			}
		}
	});

	It("maps C and pad B to the handbrake with no triggers", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		if (TestNotNull(TEXT("handbrake action (run the asset script)"), Actions.Handbrake.Get()))
		{
			TestEqualSensitive(TEXT("the handbrake action"), Actions.Handbrake->GetPathName(),
				FString(TEXT("/FlightControl/Input/IA_FlightHandbrake.IA_FlightHandbrake")));
			const FEnhancedActionKeyMapping* Pad = Find(Actions.Handbrake.Get(), EKeys::Gamepad_FaceButton_Right);
			if (TestNotNull(TEXT("pad B mapped to the handbrake"), Pad))
			{
				TestEqual(TEXT("the handbrake's pad B has no triggers"), Pad->Triggers.Num(), 0);
			}
			const FEnhancedActionKeyMapping* Key = Find(Actions.Handbrake.Get(), EKeys::C);
			if (TestNotNull(TEXT("C mapped to the handbrake"), Key))
			{
				TestEqual(TEXT("the handbrake's C has no triggers"), Key->Triggers.Num(), 0);
			}
		}
	});

	It("assigns every flight action to the sample ship", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		TestTrue(TEXT("the sample ship's input actions are complete"), Actions.IsComplete());
	});

	It("shows the sample ship's hull through the visual mesh, materials and shadow included", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		AFlightShipPawn* BlueprintShip = World ? World->SpawnActor<AFlightShipPawn>(ShipClass) : nullptr;
		if (!TestNotNull(TEXT("sample ship spawned"), BlueprintShip))
		{
			return;
		}
		UStaticMeshComponent* Body = Cast<UStaticMeshComponent>(BlueprintShip->GetRootComponent());
		UStaticMeshComponent* Visual = BlueprintShip->GetVisualMesh();
		if (!TestNotNull(TEXT("body"), Body) || !TestNotNull(TEXT("visual mesh"), Visual))
		{
			return;
		}
		UStaticMesh* BodyMesh = Body->GetStaticMesh();
		if (TestNotNull(TEXT("body has a static mesh"), BodyMesh))
		{
			TestEqual(TEXT("body mesh path"), BodyMesh->GetPathName(),
				FString(TEXT("/FlightControl/Ship/SM_FlightSampleHull.SM_FlightSampleHull")));
			TestTrue(TEXT("body materials"), Body->GetNumMaterials() > 0);

			// The nose (+X) is the long half: 218.75 cm against the tail's 156.25 cm, so the total length is 375 cm.
			const FBox Bounds = BodyMesh->GetBoundingBox();
			TestEqual(TEXT("hull nose (+X)"), Bounds.Max.X, 218.75, 0.5);
			TestEqual(TEXT("hull tail (-X)"), Bounds.Min.X, -156.25, 0.5);
			TestEqual(TEXT("hull half width (+Y)"), Bounds.Max.Y, 125.0, 0.5);
			TestEqual(TEXT("hull half width (-Y)"), Bounds.Min.Y, -125.0, 0.5);
			TestEqual(TEXT("hull half height (+Z)"), Bounds.Max.Z, 50.0, 0.5);
			TestEqual(TEXT("hull half height (-Z)"), Bounds.Min.Z, -50.0, 0.5);

			const UBodySetup* BodySetup = BodyMesh->GetBodySetup();
			if (TestNotNull(TEXT("body setup"), BodySetup))
			{
				TestEqual(TEXT("convex collision elements"), BodySetup->AggGeom.ConvexElems.Num(), 1);
				TestEqual(TEXT("simple collision elements"), BodySetup->AggGeom.GetElementCount(), 1);
				if (BodySetup->AggGeom.ConvexElems.Num() == 1)
				{
					TestEqual(TEXT("convex hull vertices"), BodySetup->AggGeom.ConvexElems[0].VertexData.Num(), 6);
				}
			}

			// StaticMeshOperations computes a triangle's normal as Cross(P2 - P0, P1 - P0); every face of the convex
			// hull must have it pointing away from the pivot, or the single-sided material culls it from outside.
#if WITH_EDITOR
			const FMeshDescription* Description = BodyMesh->GetMeshDescription(0);
			if (TestNotNull(TEXT("hull mesh description"), Description))
			{
				bool bAllOutward = true;
				for (const FTriangleID TriangleID : Description->Triangles().GetElementIDs())
				{
					const TArrayView<const FVertexID> VertexIDs = Description->GetTriangleVertices(TriangleID);
					const FVector3f P0 = Description->GetVertexPosition(VertexIDs[0]);
					const FVector3f P1 = Description->GetVertexPosition(VertexIDs[1]);
					const FVector3f P2 = Description->GetVertexPosition(VertexIDs[2]);
					const FVector3f Normal = FVector3f::CrossProduct(P2 - P0, P1 - P0);
					const FVector3f Centre = (P0 + P1 + P2) / 3.0f;
					if (FVector3f::DotProduct(Normal, Centre) <= 0.0f)
					{
						bAllOutward = false;
						break;
					}
				}
				TestTrue(TEXT("every hull face's normal points outward"), bAllOutward);
			}
#endif
		}
		TestTrue(TEXT("visual mesh shows the body's mesh"), Visual->GetStaticMesh() == BodyMesh);
		TestEqual(TEXT("material slots"), Visual->GetNumMaterials(), Body->GetNumMaterials());
		TestTrue(TEXT("materials"), Visual->GetNumMaterials() > 0);
		for (int32 Index = 0; Index < Body->GetNumMaterials(); ++Index)
		{
			TestTrue(*FString::Printf(TEXT("slot %d material"), Index), Visual->GetMaterial(Index) == Body->GetMaterial(Index));
		}
		TestTrue(TEXT("visual mesh casts shadows"), Visual->CastShadow);
		TestTrue(TEXT("visual mesh at the body"), Visual->GetRelativeTransform().Equals(FTransform::Identity, 1e-6));
		TestTrue(TEXT("body hidden in game"), Body->bHiddenInGame);
		TestFalse(TEXT("visual mesh shown"), Visual->bHiddenInGame);
		TestTrue(TEXT("the body is unscaled; the hull is sized in its mesh"),
			Body->GetRelativeScale3D().Equals(FVector::OneVector, 1e-4));

		const FObjectProperty* TuningProperty = FindFProperty<FObjectProperty>(ShipClass, TEXT("Tuning"));
		UFlightControlTuning* Tuning = TuningProperty
			? Cast<UFlightControlTuning>(TuningProperty->GetObjectPropertyValue_InContainer(BlueprintShip)) : nullptr;
		if (TestNotNull(TEXT("tuning asset (run git lfs pull if missing)"), Tuning))
		{
			TestEqual(TEXT("tuning"), Tuning->GetPathName(),
				FString(TEXT("/FlightControl/Tuning/DA_FlightControlTuning_Default.DA_FlightControlTuning_Default")));
			TestEqual(TEXT("ground clearance"), Tuning->Body.GroundClearance, 0.5f);
		}
	});

	It("ships the code defaults in the default tuning asset, with the sample's ground clearance", [this]()
	{
		const UFlightControlTuning* Tuning = LoadObject<UFlightControlTuning>(nullptr,
			TEXT("/FlightControl/Tuning/DA_FlightControlTuning_Default.DA_FlightControlTuning_Default"));
		if (!TestNotNull(TEXT("tuning asset (run git lfs pull if missing)"), Tuning))
		{
			return;
		}
		// The asset is binary, so a field changed in the editor leaves no diff: compare every field with the code
		// default by reflection. GroundClearance is the one value the sample sets itself.
		const FFlightBodyParams BodyDefaults;
		for (TFieldIterator<FProperty> Property(FFlightBodyParams::StaticStruct()); Property; ++Property)
		{
			if (Property->GetFName() == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, GroundClearance))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("Body.%s is the code default"), *Property->GetName()),
				Property->Identical_InContainer(&Tuning->Body, &BodyDefaults));
		}
		TestEqual(TEXT("the sample hull's ground clearance"), Tuning->Body.GroundClearance, 0.5f);

		const FFlightControlParams ControlDefaults;
		for (TFieldIterator<FProperty> Property(FFlightControlParams::StaticStruct()); Property; ++Property)
		{
			TestTrue(*FString::Printf(TEXT("Control.%s is the code default"), *Property->GetName()),
				Property->Identical_InContainer(&Tuning->Control, &ControlDefaults));
		}
	});

	It("spawns the sample ship from the test game mode", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		const AGameModeBase* Defaults = GetDefault<AGameModeBase>(GameModeClass);
		if (TestNotNull(TEXT("game mode defaults"), Defaults) && TestNotNull(TEXT("default pawn class"), Defaults->DefaultPawnClass.Get()))
		{
			TestTrue(TEXT("the sample ship"), Defaults->DefaultPawnClass.Get() == ShipClass);
			TestEqual(TEXT("default pawn"), Defaults->DefaultPawnClass->GetPathName(),
				FString(TEXT("/FlightControl/Ship/BP_FlightSampleShip.BP_FlightSampleShip_C")));
		}
		if (Defaults)
		{
			TestTrue(TEXT("the debug HUD"), Defaults->HUDClass == AFlightDebugHUD::StaticClass());
			TestTrue(TEXT("the test player controller"), Defaults->PlayerControllerClass == AFlightTestPlayerController::StaticClass());
		}
	});
}

#endif
