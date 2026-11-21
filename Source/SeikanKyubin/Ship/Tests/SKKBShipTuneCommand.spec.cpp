#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuneTokens.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/SKKBShipTuningEdit.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

#if WITH_EDITOR
#include "Editor.h"
#include "Editor/Transactor.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipTuneCommandSpec, "SKKB.Ship.TuneCommand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** The temp assets this test made; AfterEach discards them. */
	FSKKBShipTempTunings TempTunings;

	/** A USKKBShipTuning asset in /Temp, never the designers' asset. */
	USKKBShipTuning* MakeTuning()
	{
		return TempTunings.Make(TEXT("TuneCommand"));
	}

	/**
	 * Spawns a ship that flies Tuning (null: the class-default fallback) with Mesh as its body and Model as its
	 * visible model.
	 */
	ASKKBShipPawn* SpawnShip(UFlightControlTuning* Tuning, UStaticMesh* Mesh = nullptr, UStaticMesh* Model = nullptr)
	{
		if (!World)
		{
			return nullptr;
		}
		ASKKBShipPawn* Ship = World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(),
			FTransform::Identity);
		if (!Ship)
		{
			return nullptr;
		}
		// BodyMesh is protected in the plugin; its OnConstruction keeps a mesh already on the body when BodyMesh is
		// unset, so set the component's mesh the way a Blueprint's default would.
		Ship->GetBody()->SetStaticMesh(Mesh);
		Ship->ShipModelMesh = Model;
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(FTransform::Identity);
		return Ship;
	}

	/** The mesh's first simple-collision sphere radius in cm, or -1 when it has none. */
	static float SphereRadiusCm(const UStaticMesh* Mesh)
	{
		const UBodySetup* BodySetup = Mesh ? Mesh->GetBodySetup() : nullptr;
		return BodySetup && BodySetup->AggGeom.SphereElems.Num() > 0
			? BodySetup->AggGeom.SphereElems[0].Radius
			: -1.f;
	}

	/** The line skkb.Tune prints for one property of Container. */
	static FString FormatLine(const TCHAR* Path, const UStruct* Struct, const TCHAR* PropertyName, const void* Container)
	{
		const FProperty* Property = FindFProperty<FProperty>(Struct, FName(PropertyName));
		return Property ? SKKBShipTuningConsole::FormatLine(Path, *Property, Container) : FString(TEXT("<no property>"));
	}

END_DEFINE_SPEC(FSKKBShipTuneCommandSpec)

void FSKKBShipTuneCommandSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare game world, like the ship's other specs: no game mode and no player controller.
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("has no leaf name in more than one place, so a leaf names one value", [this]()
	{
		// If this ever fails, skkb.Tune refuses that leaf and lists its full paths instead (SKKBShipTuneCommands.cpp,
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
		ASKKBShipPawn* Ship = SpawnShip(nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		FTerminatedOutputDevice Output;
		TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune"), Output, World));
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
		// The derived GroundClearance has no line of its own on a USKKBShipTuning; the parse still has to have
		// collected the values the first spec pins.
		TestTrue(*FString::Printf(TEXT("the listing names %d leaves"), Leaves.Num()),
			Leaves.Contains(TEXT("ModelRadiusM")) && Leaves.Contains(TEXT("ModelYawDeg"))
				&& Leaves.Contains(TEXT("CollisionRadiusM")) && Leaves.Contains(TEXT("TopSpeed")));
	});

	It("prints Path = value with no f suffix and no semicolon", [this]()
	{
		USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
		if (!TestNotNull(TEXT("tuning"), Numbers))
		{
			return;
		}
		Numbers->Control.TopSpeed = 70.f;
		TestEqualSensitive(TEXT("a whole-number float"),
			FormatLine(TEXT("Control.TopSpeed"), FFlightControlParams::StaticStruct(), TEXT("TopSpeed"), &Numbers->Control),
			FString(TEXT("Control.TopSpeed = 70")));

		Numbers->Control.AfterburnerMultiplier = 100.f / 60.f;
		Numbers->Control.BaseFOV = 121.28f;
		TestEqualSensitive(TEXT("six decimals at most"), FormatLine(TEXT("Control.AfterburnerMultiplier"),
			FFlightControlParams::StaticStruct(), TEXT("AfterburnerMultiplier"), &Numbers->Control),
			FString(TEXT("Control.AfterburnerMultiplier = 1.666667")));
		TestEqualSensitive(TEXT("a float with float noise"), FormatLine(TEXT("Control.BaseFOV"),
			FFlightControlParams::StaticStruct(), TEXT("BaseFOV"), &Numbers->Control),
			FString(TEXT("Control.BaseFOV = 121.28")));

		Numbers->CollisionRadiusM = 2.f;
		TestEqualSensitive(TEXT("the ship's own float"),
			FormatLine(TEXT("CollisionRadiusM"), USKKBShipTuning::StaticClass(), TEXT("CollisionRadiusM"), Numbers),
			FString(TEXT("CollisionRadiusM = 2")));

		TestEqualSensitive(TEXT("a false bool"), FormatLine(TEXT("Control.bInvertPitch"),
			FFlightControlParams::StaticStruct(), TEXT("bInvertPitch"), &Numbers->Control),
			FString(TEXT("Control.bInvertPitch = false")));
		Numbers->Control.bInvertPitch = true;
		TestEqualSensitive(TEXT("a true bool"), FormatLine(TEXT("Control.bInvertPitch"),
			FFlightControlParams::StaticStruct(), TEXT("bInvertPitch"), &Numbers->Control),
			FString(TEXT("Control.bInvertPitch = true")));

		// Negative zero is written 0, so the line reads back as the value it shows.
		Numbers->Control.CameraHeight = -0.0f;
		TestEqualSensitive(TEXT("negative zero"), FormatLine(TEXT("Control.CameraHeight"),
			FFlightControlParams::StaticStruct(), TEXT("CameraHeight"), &Numbers->Control),
			FString(TEXT("Control.CameraHeight = 0")));

		// The tuning structs have no int, so a ship's int32 shows that ints print without a suffix. The plugin keeps
		// it protected, so set it through the property.
		ASKKBShipPawn* Ship = SpawnShip(nullptr);
		FIntProperty* IntProperty = FindFProperty<FIntProperty>(AFlightShipPawn::StaticClass(), TEXT("InputMappingPriority"));
		if (TestNotNull(TEXT("ship spawned"), Ship) && TestNotNull(TEXT("an int32 property"), IntProperty))
		{
			IntProperty->SetPropertyValue_InContainer(Ship, -3);
			TestEqualSensitive(TEXT("an int"),
				SKKBShipTuningConsole::FormatLine(TEXT("InputMappingPriority"), *IntProperty, Ship),
				FString(TEXT("InputMappingPriority = -3")));
		}
	});

	It("refuses an integer token outside the int32 range", [this]()
	{
		// FCString::Strtoi narrows a saturating or wrapping platform parse, so a 20-digit token used to be accepted
		// as a whole number. No tunable field is an int today; the first future one must not accept a token that
		// cannot be the value the line prints.
		int32 Value = 12345;
		TestTrue(TEXT("the largest int32 is accepted"), SKKBShipConsole::ParseWholeTokenInt(TEXT("2147483647"), Value));
		TestEqual(TEXT("and read"), Value, MAX_int32);
		TestTrue(TEXT("the smallest int32 is accepted"), SKKBShipConsole::ParseWholeTokenInt(TEXT("-2147483648"), Value));
		TestEqual(TEXT("and read"), Value, MIN_int32);
		TestFalse(TEXT("one past the largest is refused"),
			SKKBShipConsole::ParseWholeTokenInt(TEXT("2147483648"), Value));
		TestFalse(TEXT("a 20-digit token is refused"),
			SKKBShipConsole::ParseWholeTokenInt(TEXT("99999999999999999999"), Value));
		TestFalse(TEXT("a fractional token is refused"),
			SKKBShipConsole::ParseWholeTokenInt(TEXT("1.5"), Value));
	});

#if !UE_BUILD_SHIPPING
	It("lists every value from skkb.Tune and changes nothing", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		// A listing writes nowhere only if the command cannot touch a value that was already set; give it one that
		// would show up if the listing applied its own output. The device terminates each line (a plain
		// FStringOutputDevice concatenates them), so the listing can be parsed below.
		struct FTerminatedOutputDevice : public FStringOutputDevice
		{
			FTerminatedOutputDevice()
			{
				bAutoEmitLineTerminator = true;
			}
		};
		Tuning->Control.TopSpeed = 61.f;
		FTerminatedOutputDevice Output;
		TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune"), Output, World));
		TestTrue(*FString::Printf(TEXT("names the asset (%s)"), *Tuning->GetPathName()),
			Output.Contains(Tuning->GetPathName()));
		TestTrue(*FString::Printf(TEXT("the header names the ship and its asset: %s"), *Output),
			Output.Contains(FString::Printf(TEXT("skkb.Tune: %s: flies %s"), *Ship->GetName(), *Tuning->GetPathName())));
		// The expected lines are in the command's own format; SKKBShipTuningDefaults.spec.cpp pins the values.
		const FString SpeedLine = FormatLine(TEXT("Control.TopSpeed"), FFlightControlParams::StaticStruct(), TEXT("TopSpeed"),
			&Tuning->Control);
		const FString RadiusLine = FormatLine(TEXT("ModelRadiusM"), USKKBShipTuning::StaticClass(), TEXT("ModelRadiusM"),
			Tuning);
		const FString ArmLine = FormatLine(TEXT("Control.ArmLength"), FFlightControlParams::StaticStruct(), TEXT("ArmLength"),
			&Tuning->Control);
		TestTrue(*FString::Printf(TEXT("lists the speed with its value (%s)"), *SpeedLine), Output.Contains(SpeedLine));
		TestTrue(*FString::Printf(TEXT("lists the model radius (%s)"), *RadiusLine), Output.Contains(RadiusLine));
		TestTrue(*FString::Printf(TEXT("lists the camera (%s)"), *ArmLine), Output.Contains(ArmLine));
		TestFalse(TEXT("does not list the derived GroundClearance"), Output.Contains(TEXT("Body.GroundClearance")));
		TestEqual(TEXT("TopSpeed still 61"), Tuning->Control.TopSpeed, 61.f, 1e-4f);
		TestTrue(TEXT("the list shows 61"), Output.Contains(TEXT("TopSpeed = 61")));

		// Every field the command knows must be listed: build the expected paths by reflection from the same structs
		// and tunable types, so a field dropped from the command's enumeration fails here too (not only in the
		// out-of-repo baseline comparison).
		TSet<FString> ExpectedPaths;
		const auto AddExpectedPaths = [&ExpectedPaths](const UStruct* Struct, const TCHAR* Prefix)
		{
			for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
			{
				FProperty* Property = *It;
				if (!Property->IsA<FFloatProperty>() && !Property->IsA<FDoubleProperty>()
					&& !Property->IsA<FIntProperty>() && !Property->IsA<FBoolProperty>())
				{
					continue;
				}
				const FString Path = Prefix
					? FString::Printf(TEXT("%s.%s"), Prefix, *Property->GetName())
					: Property->GetName();
				if (!Path.Equals(TEXT("Body.GroundClearance")))
				{
					ExpectedPaths.Add(Path);
				}
			}
		};
		AddExpectedPaths(USKKBShipTuning::StaticClass(), nullptr);
		AddExpectedPaths(FFlightBodyParams::StaticStruct(), TEXT("Body"));
		AddExpectedPaths(FFlightControlParams::StaticStruct(), TEXT("Control"));

		TSet<FString> ListedPaths;
		TArray<FString> ListingLines;
		Output.ParseIntoArrayLines(ListingLines);
		for (const FString& Line : ListingLines)
		{
			FString Path;
			if (Line.Split(TEXT(" = "), &Path, nullptr))
			{
				ListedPaths.Add(Path.TrimStartAndEnd());
			}
		}
		for (const FString& Path : ExpectedPaths)
		{
			TestTrue(*FString::Printf(TEXT("%s is listed"), *Path), ListedPaths.Contains(Path));
		}
		for (const FString& Path : ListedPaths)
		{
			TestTrue(*FString::Printf(TEXT("%s is a field the command can set"), *Path), ExpectedPaths.Contains(Path));
		}

		// A teammate's plain tuning asset is what the ship flies, so Body/Control come from the asset and the size
		// from the class defaults; the header says both. Its GroundClearance is authored, so it is listed.
		UFlightControlTuning* Plain = TempTunings.MakePlain(TEXT("TuneCommandPlain"));
		if (TestNotNull(TEXT("a plain tuning"), Plain))
		{
			Plain->Control.TopSpeed = 80.f;
			SetShipTuning(Ship, Plain);
			FStringOutputDevice PlainOutput;
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune"), PlainOutput, World);
			TestTrue(*FString::Printf(TEXT("names the asset: %s"), *PlainOutput),
				PlainOutput.Contains(Plain->GetPathName()));
			TestTrue(TEXT("lists the asset's speed"), PlainOutput.Contains(TEXT("Control.TopSpeed = 80")));
			TestTrue(TEXT("says the size is the class defaults"),
				PlainOutput.Contains(TEXT("the USKKBShipTuning class defaults")));
			TestTrue(TEXT("lists the plain tuning's authored GroundClearance"),
				PlainOutput.Contains(TEXT("Body.GroundClearance = 0")));
		}
	});

	It("refuses to tune outside a game world", [this]()
	{
		// An asset saved from a game world could be changed from anywhere; the command is a play-mode tool.
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), EditorWorld))
		{
			return;
		}
		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 70"), Output, EditorWorld));
		TestTrue(*FString::Printf(TEXT("says PIE only: %s"), *Output), Output.Contains(TEXT("PIE or a game world only")));
		EditorWorld->DestroyWorld(false);
	});

	It("says Body.Friction and Body.Restitution take effect on the next spawn", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		FStringOutputDevice FrictionOutput;
		TestTrue(TEXT("the friction command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.Tune Body.Friction 0.2"), FrictionOutput, World));
		TestEqual(TEXT("the value is set"), Tuning->Body.Friction, 0.2f, 1e-4f);
		TestTrue(TEXT("prints the line"), FrictionOutput.Contains(TEXT("Body.Friction = 0.2")));
		TestTrue(*FString::Printf(TEXT("says it waits for the next spawn: %s"), *FrictionOutput),
			FrictionOutput.Contains(TEXT("Body.Friction takes effect when the ship next spawns")));

		FStringOutputDevice RestitutionOutput;
		TestTrue(TEXT("the restitution command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.Tune Body.Restitution 0.5"), RestitutionOutput, World));
		TestTrue(*FString::Printf(TEXT("restitution says the same: %s"), *RestitutionOutput),
			RestitutionOutput.Contains(TEXT("Body.Restitution takes effect when the ship next spawns")));
	});

	It("sets a value in the ship's tuning asset from skkb.Tune and prints its line", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 70"), Output, World));
		TestEqual(TEXT("TopSpeed"), Tuning->Control.TopSpeed, 70.f, 1e-4f);
		TestTrue(*FString::Printf(TEXT("prints the asset, the line and the count: %s"), *Output),
			Output.Contains(FString::Printf(TEXT("%s: Control.TopSpeed = 70 (1 ship;"), *Tuning->GetPathName())));
		TestTrue(TEXT("says the asset is unsaved"), Output.Contains(TEXT("marked unsaved, save the asset to keep it")));
	});

	It("marks the asset unsaved when typed in PIE", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		UPackage* Package = Tuning->GetPackage();
		if (!TestNotNull(TEXT("the asset's package"), Package))
		{
			return;
		}
		Package->SetDirtyFlag(false);
		const uint32 Version = Tuning->GetEditVersion();

		// A command typed in the PIE console runs with GIsPlayInEditorWorld set, where MarkPackageDirty() does
		// nothing at all; the asset must still turn unsaved (spec 4.7).
		FStringOutputDevice Output;
		{
			TGuardValue<bool> InPIE(GIsPlayInEditorWorld, true);
			TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
				TEXT("skkb.Tune TopSpeed 70"), Output, World));
		}

		TestEqual(TEXT("TopSpeed"), Tuning->Control.TopSpeed, 70.f, 1e-4f);
		TestEqual(TEXT("one Tune is one edit"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version + 1));
		TestTrue(TEXT("the asset is unsaved"), Package->IsDirty());
		TestTrue(TEXT("says it is unsaved"), Output.Contains(TEXT("marked unsaved, save the asset to keep it")));
	});

#if WITH_EDITOR
	It("records one undo step, and undoing it restores the value and re-applies", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		UPackage* Package = Tuning->GetPackage();
		UTransactor* Trans = GEditor ? GEditor->Trans : nullptr;
		if (!TestNotNull(TEXT("the asset's package"), Package)
			|| !TestNotNull(TEXT("the editor transaction buffer"), Trans))
		{
			return;
		}
		Package->SetDirtyFlag(false);
		const float Before = Tuning->Control.TopSpeed;
		const uint32 Version = Tuning->GetEditVersion();

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 70"), Output, World));
		TestEqual(TEXT("the value is set"), Tuning->Control.TopSpeed, 70.f, 1e-4f);

		// A Tune is one undo step of its own, named like the command (F3).
		TestEqualSensitive(TEXT("the undo step is named skkb.Tune"),
			Trans->GetUndoContext().Title.ToString(), FString(TEXT("skkb.Tune")));

		TestTrue(TEXT("undo runs"), Trans->Undo());
		TestEqual(TEXT("the value is restored"), Tuning->Control.TopSpeed, Before, 1e-4f);
		// One bump for the Tune (CommitEdit) and one for the undo (PostEditUndo); the ships re-apply on the bump.
		TestEqual(TEXT("the undo counts one more edit"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version + 2));
		TestTrue(TEXT("the ship re-applies after the undo"), Ship->RefreshTuningIfChanged());
	});
#endif

#if WITH_EDITORONLY_DATA
	It("does not mark the asset unsaved while transacting or for a cooked package", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		UPackage* Package = Tuning->GetPackage();
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the asset's package"), Package))
		{
			return;
		}
		Package->SetDirtyFlag(false);

		// MarkPackageDirty refuses during undo/redo replay (GIsTransacting); CommitEdit mirrors it (F12).
		{
			TGuardValue<bool> Transacting(GIsTransacting, true);
			FStringOutputDevice Output;
			TestTrue(TEXT("the command ran"),
				IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 70"), Output, World));
			TestTrue(*FString::Printf(TEXT("says the edit is memory-only: %s"), *Output),
				Output.Contains(TEXT("changed in memory only")));
		}
		TestEqual(TEXT("the value is still applied"), Tuning->Control.TopSpeed, 70.f, 1e-4f);
		TestFalse(TEXT("the package stays clean while transacting"), Package->IsDirty());

		// A cooked package cannot be modified nor marked dirty either.
		Package->bIsCookedForEditor = true;
		{
			FStringOutputDevice Output;
			TestTrue(TEXT("the command ran"),
				IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 71"), Output, World));
			TestTrue(*FString::Printf(TEXT("says the edit is memory-only: %s"), *Output),
				Output.Contains(TEXT("changed in memory only")));
		}
		TestFalse(TEXT("the package stays clean when cooked"), Package->IsDirty());
		Package->bIsCookedForEditor = false;
	});
#endif

	It("refuses a transient tuning, which is not an asset, and CommitEdit keeps its package clean", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		// A transient object is not an asset (IsAsset), so Tune refuses it before writing; the engine's dirtying path
		// would refuse it too.
		Tuning->SetFlags(RF_Transient);
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		UPackage* Package = Tuning->GetPackage();
		if (!TestNotNull(TEXT("the tuning's package"), Package))
		{
			return;
		}
		Package->SetDirtyFlag(false);
		const uint32 Version = Tuning->GetEditVersion();

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 70"), Output, World));
		TestTrue(*FString::Printf(TEXT("says it is not an asset: %s"), *Output),
			Output.Contains(TEXT("not an asset")));
		TestEqual(TEXT("TopSpeed unchanged"), Tuning->Control.TopSpeed,
			GetDefault<USKKBShipTuning>()->Control.TopSpeed, 1e-4f);
		TestEqual(TEXT("no edit was counted"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version));
		TestFalse(TEXT("the package stays clean"), Package->IsDirty());

		// CommitEdit itself still normalises and counts, but must not claim the package can be saved (F12).
		Tuning->Control.TopSpeed = 70.f;
		TestFalse(TEXT("CommitEdit reports it cannot be saved"), SKKBShipTuningEdit::CommitEdit(*Tuning));
		TestEqual(TEXT("one edit"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version + 1));
		TestFalse(TEXT("the package still stays clean"), Package->IsDirty());
	});

	It("refuses a tuning in a PIE package, which is not an asset, and CommitEdit keeps its package clean", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		UPackage* Package = Tuning->GetPackage();
		if (!TestNotNull(TEXT("the tuning's package"), Package))
		{
			return;
		}
		// A package created for PIE is not an asset (IsAsset) and cannot be saved, even with the object's flags clean.
		Package->SetPackageFlags(PKG_PlayInEditor);
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Package->SetDirtyFlag(false);
		const uint32 Version = Tuning->GetEditVersion();

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 70"), Output, World));
		TestTrue(*FString::Printf(TEXT("says it is not an asset: %s"), *Output),
			Output.Contains(TEXT("not an asset")));
		TestEqual(TEXT("TopSpeed unchanged"), Tuning->Control.TopSpeed,
			GetDefault<USKKBShipTuning>()->Control.TopSpeed, 1e-4f);
		TestFalse(TEXT("the package stays clean"), Package->IsDirty());

		Tuning->Control.TopSpeed = 70.f;
		TestFalse(TEXT("CommitEdit reports it cannot be saved"), SKKBShipTuningEdit::CommitEdit(*Tuning));
		TestEqual(TEXT("one edit"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version + 1));
		TestFalse(TEXT("the package still stays clean"), Package->IsDirty());
	});

	It("writes a shared asset once and says how many ships fly it", [this]()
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

		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* First = SpawnShip(Tuning, Sphere);
		ASKKBShipPawn* Second = SpawnShip(Tuning, Sphere);
		if (!TestNotNull(TEXT("the first ship"), First) || !TestNotNull(TEXT("the second ship"), Second))
		{
			return;
		}
		const uint32 Version = Tuning->GetEditVersion();

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune CollisionRadiusM 2"), Output, World));
		TestEqual(TEXT("the one asset has the value"), Tuning->CollisionRadiusM, 2.f, 1e-4f);
		TestEqual(TEXT("the shared asset was edited once"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version + 1));

		// The asset is written once, so its line appears once, with the count of the ships that fly it.
		int32 AssetLines = 0;
		TArray<FString> Lines;
		Output.ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			if (Line.Contains(FString::Printf(TEXT("%s: CollisionRadiusM = 2"), *Tuning->GetPathName())))
			{
				++AssetLines;
			}
		}
		TestEqual(TEXT("one line for the asset"), AssetLines, 1);
		TestTrue(*FString::Printf(TEXT("says two ships fly it: %s"), *Output), Output.Contains(TEXT("2 ships")));

		// Both ships re-applied the size from that one edit: a 2 m sphere on the engine sphere's radius.
		const FVector ExpectedScale(200.0 / RadiusCm);
		TestTrue(*FString::Printf(TEXT("the first ship re-applied: %s"), *First->GetBody()->GetComponentScale().ToString()),
			First->GetBody()->GetComponentScale().Equals(ExpectedScale, 1e-4));
		TestTrue(*FString::Printf(TEXT("the second ship re-applied: %s"), *Second->GetBody()->GetComponentScale().ToString()),
			Second->GetBody()->GetComponentScale().Equals(ExpectedScale, 1e-4));
	});

	It("rescales the body from skkb.Tune CollisionRadiusM", [this]()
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
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		Tuning->CollisionRadiusM = RadiusCm / 100.f;
		Tuning->NotifyEdited();
		ASKKBShipPawn* Ship = SpawnShip(Tuning, Sphere, Cube);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const FTransform ModelBefore = Ship->GetShipModel()->GetComponentTransform();

		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune collisionradiusm 2"), *GLog, World));
		TestEqual(TEXT("CollisionRadiusM"), Tuning->CollisionRadiusM, 2.f, 1e-4f);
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
		TestEqual(TEXT("GroundClearance is the new radius"), Tuning->Body.GroundClearance, 2.f, 1e-4f);
		TestTrue(TEXT("the model does not move"), Ship->GetShipModel()->GetComponentTransform().Equals(ModelBefore, 1e-3));
	});

	It("takes true/false/1/0 for a bool from skkb.Tune", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune bInvertPitch 1"), *GLog, World);
		TestTrue(TEXT("1 is true"), Tuning->Control.bInvertPitch);
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune control.BinvertPitch false"), *GLog, World);
		TestFalse(TEXT("false, by full path and ignoring case"), Tuning->Control.bInvertPitch);
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune bInvertPitch 1"), *GLog, World);
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune bInvertPitch 0"), *GLog, World);
		TestFalse(TEXT("0 is false"), Tuning->Control.bInvertPitch);
		// The refusal check needs the value to start true, or a parse of "false" would pass the same assertion.
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune bInvertPitch 1"), *GLog, World);
		FStringOutputDevice Output;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune bInvertPitch yes"), Output, World);
		TestTrue(TEXT("anything else is refused; the true stays"), Tuning->Control.bInvertPitch);
		TestTrue(TEXT("the refusal names the value"), Output.Contains(TEXT("'yes' is not true, false, 1 or 0")));
	});

	It("refuses numbers with trailing characters and takes whole scientific notation from skkb.Tune", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const float DefaultSpeed = Tuning->Control.TopSpeed;

		// A number with trailing characters does not read back as the value it applies (the "7" of "7O" is not the
		// "7O" the line would print), so the whole token is required.
		FStringOutputDevice SevenO;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 7O"), SevenO, World));
		TestEqual(TEXT("TopSpeed unchanged"), Tuning->Control.TopSpeed, DefaultSpeed, 1e-6f);
		TestTrue(*FString::Printf(TEXT("names the value: %s"), *SevenO),
			SevenO.Contains(TEXT("'7O' is not a finite number")));

		FStringOutputDevice Dotted;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 1.2.3"), Dotted, World));
		TestEqual(TEXT("TopSpeed still unchanged"), Tuning->Control.TopSpeed, DefaultSpeed, 1e-6f);
		TestTrue(*FString::Printf(TEXT("names the value: %s"), *Dotted),
			Dotted.Contains(TEXT("'1.2.3' is not a finite number")));

		// One exponent is a proper number: the value it prints is the value it sets.
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 1e2"), *GLog, World));
		TestEqual(TEXT("1e2 sets 100"), Tuning->Control.TopSpeed, 100.f, 1e-4f);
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
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		Tuning->CollisionRadiusM = RadiusCm / 100.f;
		Tuning->NotifyEdited();
		ASKKBShipPawn* Ship = SpawnShip(Tuning, Sphere, Cube);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const float TopSpeed = Tuning->Control.TopSpeed;
		const float CollisionRadius = Tuning->CollisionRadiusM;
		const float GroundClearance = Tuning->Body.GroundClearance;
		const float MaxPitch = Tuning->Control.MaxPitch;
		const float AfterburnerMultiplier = Tuning->Control.AfterburnerMultiplier;
		const float BaseFOV = Tuning->Control.BaseFOV;
		const float LookAhead = Tuning->Control.CameraLookAheadSec;
		const float GateFOV = Tuning->Control.FOVGate;
		const FVector BodyScale = Ship->GetBody()->GetComponentScale();
		const FTransform Model = Ship->GetShipModel()->GetComponentTransform();

		for (const TCHAR* Command : { TEXT("skkb.Tune Nope 1"), TEXT("skkb.Tune TopSpeed inf"),
			TEXT("skkb.Tune TopSpeed 1e999"), TEXT("skkb.Tune CollisionRadiusM nan"), TEXT("skkb.Tune TopSpeed"),
			TEXT("skkb.Tune TopSpeed 70 extra"), TEXT("skkb.Tune Body.GroundClearance 3"),
			TEXT("skkb.Tune GroundClearance 3"),
			// Outside the metadata's ClampMin/ClampMax.
			TEXT("skkb.Tune CollisionRadiusM 0.001"), TEXT("skkb.Tune ModelRadiusM 0"),
			TEXT("skkb.Tune MaxPitch 90"), TEXT("skkb.Tune AfterburnerMultiplier 0.5"),
			TEXT("skkb.Tune BaseFOV 200"), TEXT("skkb.Tune CameraLookAheadSec -1"),
			TEXT("skkb.Tune FOVGate 171") })
		{
			TestTrue(*FString::Printf(TEXT("the command ran: %s"), Command),
				IConsoleManager::Get().ProcessUserConsoleInput(Command, *GLog, World));
			TestEqual(*FString::Printf(TEXT("TopSpeed unchanged after: %s"), Command),
				Tuning->Control.TopSpeed, TopSpeed, 1e-6f);
			TestEqual(*FString::Printf(TEXT("CollisionRadiusM unchanged after: %s"), Command),
				Tuning->CollisionRadiusM, CollisionRadius, 1e-6f);
			TestEqual(*FString::Printf(TEXT("GroundClearance unchanged after: %s"), Command),
				Tuning->Body.GroundClearance, GroundClearance, 1e-6f);
			TestEqual(*FString::Printf(TEXT("MaxPitch unchanged after: %s"), Command),
				Tuning->Control.MaxPitch, MaxPitch, 1e-6f);
			TestEqual(*FString::Printf(TEXT("AfterburnerMultiplier unchanged after: %s"), Command),
				Tuning->Control.AfterburnerMultiplier, AfterburnerMultiplier, 1e-6f);
			TestEqual(*FString::Printf(TEXT("BaseFOV unchanged after: %s"), Command),
				Tuning->Control.BaseFOV, BaseFOV, 1e-6f);
			TestEqual(*FString::Printf(TEXT("CameraLookAheadSec unchanged after: %s"), Command),
				Tuning->Control.CameraLookAheadSec, LookAhead, 1e-6f);
			TestEqual(*FString::Printf(TEXT("FOVGate unchanged after: %s"), Command),
				Tuning->Control.FOVGate, GateFOV, 1e-6f);
			TestTrue(*FString::Printf(TEXT("body scale unchanged after: %s"), Command),
				Ship->GetBody()->GetComponentScale().Equals(BodyScale, 1e-6));
			TestTrue(*FString::Printf(TEXT("the model unchanged after: %s"), Command),
				Ship->GetShipModel()->GetComponentTransform().Equals(Model, 1e-6));
		}

		// The refusals name the limit.
		FStringOutputDevice MinOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune CollisionRadiusM 0.001"), MinOutput, World);
		TestTrue(TEXT("names the minimum"), MinOutput.Contains(TEXT("0.01")));
		FStringOutputDevice MaxOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune MaxPitch 90"), MaxOutput, World);
		TestTrue(TEXT("names the maximum"), MaxOutput.Contains(TEXT("85")));
		// A value inside the limits is accepted.
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune MaxPitch 80"), *GLog, World);
		TestEqual(TEXT("an in-range value is set"), Tuning->Control.MaxPitch, 80.f, 1e-4f);
	});

	It("refuses Body.GroundClearance and says it follows CollisionRadiusM", [this]()
	{
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const float Clearance = Tuning->Body.GroundClearance;

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune Body.GroundClearance 3"), Output, World));
		TestEqual(TEXT("the derived clearance is unchanged"), Tuning->Body.GroundClearance, Clearance, 0.f);
		TestTrue(*FString::Printf(TEXT("names the field: %s"), *Output),
			Output.Contains(TEXT("Body.GroundClearance")));
		TestTrue(*FString::Printf(TEXT("names CollisionRadiusM: %s"), *Output),
			Output.Contains(TEXT("CollisionRadiusM")));
	});

	It("explains Body.GroundClearance for every kind of tuning in the world", [this]()
	{
		// A mixed world: the first ship flies a plain plugin tuning, a later one a USKKBShipTuning asset. The
		// refusal must explain both reasons, not just the first ship's.
		UFlightControlTuning* Plain = TempTunings.MakePlain(TEXT("TuneCommandPlain"));
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("a plain tuning"), Plain) || !TestNotNull(TEXT("an SKKB tuning"), Tuning))
		{
			return;
		}
		AddExpectedMessagePlain(TEXT("not a USKKBShipTuning"), EAutomationExpectedMessageFlags::Contains, 1);
		ASKKBShipPawn* PlainShip = SpawnShip(Plain);
		ASKKBShipPawn* AssetShip = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("the plain-tuning ship"), PlainShip)
			|| !TestNotNull(TEXT("the asset-tuning ship"), AssetShip))
		{
			return;
		}

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune Body.GroundClearance 3"), Output, World));
		TestTrue(*FString::Printf(TEXT("names the plain tuning's reason: %s"), *Output),
			Output.Contains(TEXT("belongs to a plain tuning")));
		TestTrue(*FString::Printf(TEXT("names the derived reason: %s"), *Output),
			Output.Contains(TEXT("is derived from CollisionRadiusM")));
		TestEqual(TEXT("the asset's clearance still follows its radius"),
			Tuning->Body.GroundClearance, Tuning->CollisionRadiusM, 1e-6f);
	});

	It("leaves a ship on the class defaults alone", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip(nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const USKKBShipTuning* ClassDefaults = GetDefault<USKKBShipTuning>();
		if (!TestNotNull(TEXT("the class defaults"), ClassDefaults))
		{
			return;
		}
		const float DefaultSpeed = ClassDefaults->Control.TopSpeed;
		const float DefaultRadius = ClassDefaults->CollisionRadiusM;

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 70"), Output, World));
		TestTrue(*FString::Printf(TEXT("says it is left alone: %s"), *Output),
			Output.Contains(TEXT("flies the class defaults (no tuning asset); left unchanged")));
		TestEqual(TEXT("the class defaults keep their TopSpeed"), ClassDefaults->Control.TopSpeed, DefaultSpeed, 1e-6f);
		TestEqual(TEXT("the ship still flies the default speed"), Ship->GetControlParams().TopSpeed, DefaultSpeed, 1e-6f);

		// A ship number must not reach the class defaults either.
		FStringOutputDevice RadiusOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune CollisionRadiusM 2"), RadiusOutput, World);
		TestTrue(*FString::Printf(TEXT("says it is left alone: %s"), *RadiusOutput),
			RadiusOutput.Contains(TEXT("flies the class defaults (no tuning asset); left unchanged")));
		TestEqual(TEXT("the class defaults keep their CollisionRadiusM"), ClassDefaults->CollisionRadiusM, DefaultRadius, 1e-6f);
	});

	It("writes a plain tuning's Body and Control but not its ship numbers", [this]()
	{
		UFlightControlTuning* Plain = TempTunings.MakePlain(TEXT("TuneCommandPlain"));
		if (!TestNotNull(TEXT("a plain tuning"), Plain))
		{
			return;
		}
		AddExpectedMessagePlain(TEXT("not a USKKBShipTuning"), EAutomationExpectedMessageFlags::Contains, 1);
		ASKKBShipPawn* Ship = SpawnShip(Plain);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		// Body and Control are the plain tuning's own fields, so the command writes them.
		FStringOutputDevice SpeedOutput;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune TopSpeed 80"), SpeedOutput, World));
		TestEqual(TEXT("the plain tuning changed"), Plain->Control.TopSpeed, 80.f, 1e-4f);
		TestEqual(TEXT("the ship reads the plain tuning"), Ship->GetControlParams().TopSpeed, 80.f, 1e-4f);

		// The ship's own numbers only exist on a USKKBShipTuning asset.
		const float DefaultRadius = GetDefault<USKKBShipTuning>()->CollisionRadiusM;
		FStringOutputDevice SizeOutput;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune CollisionRadiusM 2"), SizeOutput, World));
		TestTrue(*FString::Printf(TEXT("names what is missing: %s"), *SizeOutput),
			SizeOutput.Contains(TEXT("is only on a USKKBShipTuning asset")));
		TestEqual(TEXT("the class defaults keep their CollisionRadiusM"),
			GetDefault<USKKBShipTuning>()->CollisionRadiusM, DefaultRadius, 1e-6f);
	});

	It("refuses size and effects fields on a plain plugin tuning", [this]()
	{
		UFlightControlTuning* Plain = TempTunings.MakePlain(TEXT("TuneCommandPlain"));
		if (!TestNotNull(TEXT("a plain tuning"), Plain))
		{
			return;
		}
		AddExpectedMessagePlain(TEXT("not a USKKBShipTuning"), EAutomationExpectedMessageFlags::Contains, 1);
		ASKKBShipPawn* Ship = SpawnShip(Plain);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const float DefaultRadius = GetDefault<USKKBShipTuning>()->CollisionRadiusM;

		// Every field that lives on the ship asset: the sizes now, the effects rows when they arrive. A plain plugin
		// tuning has none of them, so the command says so and writes nothing.
		int32 Fields = 0;
		for (TFieldIterator<FProperty> It(USKKBShipTuning::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			FProperty* Property = *It;
			FString Value;
			if (Property->IsA<FBoolProperty>())
			{
				Value = TEXT("true");
			}
			else if (Property->IsA<FFloatProperty>() || Property->IsA<FDoubleProperty>()
				|| Property->IsA<FIntProperty>())
			{
				Value = TEXT("2");
#if WITH_METADATA
				if (Property->HasMetaData(TEXT("ClampMin")))
				{
					Value = Property->GetMetaData(TEXT("ClampMin"));
				}
#endif
			}
			else
			{
				continue;
			}

			FStringOutputDevice Output;
			TestTrue(*FString::Printf(TEXT("the command ran for %s"), *Property->GetName()),
				IConsoleManager::Get().ProcessUserConsoleInput(
					*FString::Printf(TEXT("skkb.Tune %s %s"), *Property->GetName(), *Value), Output, World));
			TestTrue(*FString::Printf(TEXT("%s is refused: %s"), *Property->GetName(), *Output),
				Output.Contains(TEXT("is only on a USKKBShipTuning asset")));
			++Fields;
		}
		TestTrue(*FString::Printf(TEXT("the ship asset has size fields (%d)"), Fields), Fields > 0);

		// A per-asset refusal must not be followed by "no ship with a tuning asset": the ship does have an asset.
		FStringOutputDevice SummaryOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Tune ModelRadiusM 2"), SummaryOutput, World);
		TestTrue(*FString::Printf(TEXT("the last line says nothing was written: %s"), *SummaryOutput),
			SummaryOutput.Contains(TEXT("nothing was written")));
		TestFalse(TEXT("the last line does not claim no ship has a tuning asset"),
			SummaryOutput.Contains(TEXT("no ship with a tuning asset")));

		TestEqual(TEXT("the class defaults keep their CollisionRadiusM"),
			GetDefault<USKKBShipTuning>()->CollisionRadiusM, DefaultRadius, 1e-6f);
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS
