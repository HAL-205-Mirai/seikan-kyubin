#include "Ship/SeikanShipPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/UnrealType.h"
#include "World/SolarSystemActor.h"

namespace
{
	UEnhancedInputLocalPlayerSubsystem* GetInputSubsystemForController(const AController* Controller)
	{
		const APlayerController* PC = Cast<APlayerController>(Controller);
		return PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	}
}

#if ENABLE_DRAW_DEBUG
namespace SeikanShipConsole
{
	TAutoConsoleVariable<int32> CVarShowAttachPoints(
		TEXT("seikan.ShowAttachPoints"), 0,
		TEXT("1: draws every Seikan ship's attach points (axes and names) each frame."));
}
#endif

#if !UE_BUILD_SHIPPING
namespace SeikanShipConsole
{
	void NudgeAttachPoint(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		ESeikanAttachPoint Point = ESeikanAttachPoint::Count;
		FVector DeltaM = FVector::ZeroVector;
		const bool bParsed = Args.Num() == 4 && SeikanAttachPoints::FindPointByName(Args[0], Point)
			&& LexTryParseString(DeltaM.X, *Args[1]) && LexTryParseString(DeltaM.Y, *Args[2])
			&& LexTryParseString(DeltaM.Z, *Args[3])
			// Atod takes "inf" and overflows to it, and a row with inf or nan would not compile when pasted.
			&& FMath::IsFinite(DeltaM.X) && FMath::IsFinite(DeltaM.Y) && FMath::IsFinite(DeltaM.Z);
		if (!bParsed)
		{
			FString Names;
			for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
			{
				Names += (Names.IsEmpty() ? TEXT("") : TEXT(", "))
					+ SeikanAttachPoints::GetPointName(static_cast<ESeikanAttachPoint>(Index)).ToString();
			}
			Out.Logf(TEXT("Usage: seikan.NudgeAttachPoint <Point> <dX> <dY> <dZ> (metres: X forward, Y right, Z up). Points: %s"),
				*Names);
			return;
		}

		int32 Ships = 0;
		for (TActorIterator<ASeikanShipPawn> It(World); It; ++It)
		{
			if (It->NudgeAttachPoint(Point, DeltaM))
			{
				++Ships;
				Out.Logf(TEXT("%s %s: %s"), *It->GetName(), *SeikanAttachPoints::GetPointName(Point).ToString(),
					*It->DescribeAttachPointRow(Point));
			}
		}
		if (Ships == 0)
		{
			Out.Logf(TEXT("seikan.NudgeAttachPoint: no Seikan ship with %s in this world"),
				*SeikanAttachPoints::GetPointName(Point).ToString());
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice NudgeAttachPointCommand(
		TEXT("seikan.NudgeAttachPoint"),
		TEXT("seikan.NudgeAttachPoint <Point> <dX> <dY> <dZ>: moves an attach point of every Seikan ship by metres ")
		TEXT("(X forward, Y right, Z up) until play ends, and prints its table row to paste into SeikanShipAttachPoints.cpp."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&NudgeAttachPoint));

	namespace
	{
		/** Where a tunable value lives: on the tuning, or inside one of the two parameter structs. */
		enum class ETuningScope : uint8
		{
			Ship,
			Body,
			Control,
		};

		/** One value seikan.Tune can set: its full path, its leaf name and the property behind it. */
		struct FTuningField
		{
			FString Path;
			FString Leaf;
			FProperty* Property = nullptr;
			ETuningScope Scope = ETuningScope::Ship;
		};

		bool IsTunableType(const FProperty& Property)
		{
			return Property.IsA<FFloatProperty>() || Property.IsA<FDoubleProperty>()
				|| Property.IsA<FIntProperty>() || Property.IsA<FBoolProperty>();
		}

		/** The ship's own numbers first, then Body's, then Control's, each in declaration order. */
		const TArray<FTuningField>& GetTuningFields()
		{
			static const TArray<FTuningField> Fields = []()
			{
				TArray<FTuningField> Result;
				const auto AddStruct = [&Result](const UStruct* Struct, const TCHAR* Prefix, const ETuningScope Scope)
				{
					for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
					{
						FProperty* Property = *It;
						if (!IsTunableType(*Property))
						{
							continue;
						}
						FTuningField& Field = Result.AddDefaulted_GetRef();
						Field.Path = Prefix
							? FString::Printf(TEXT("%s.%s"), Prefix, *Property->GetName())
							: Property->GetName();
						Field.Leaf = Property->GetName();
						Field.Property = Property;
						Field.Scope = Scope;
					}
				};
				AddStruct(USeikanShipTuning::StaticClass(), nullptr, ETuningScope::Ship);
				AddStruct(FFlightBodyParams::StaticStruct(), TEXT("Body"), ETuningScope::Body);
				AddStruct(FFlightControlParams::StaticStruct(), TEXT("Control"), ETuningScope::Control);
				return Result;
			}();
			return Fields;
		}

		/** On a tuning the ship owns, GroundClearance is the collision radius, not a number of its own. */
		bool IsDerivedField(const FTuningField& Field)
		{
			return Field.Scope == ETuningScope::Body
				&& Field.Property->GetFName() == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, GroundClearance);
		}

		/** The plugin copies these two into its physical material once, in BeginPlay, so a live write only shows later. */
		bool AppliesOnNextSpawn(const FTuningField& Field)
		{
			return Field.Scope == ETuningScope::Body
				&& (Field.Property->GetFName() == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, Friction)
					|| Field.Property->GetFName() == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, Restitution));
		}

		const void* GetFieldContainer(const USeikanShipTuning* Numbers, const ETuningScope Scope)
		{
			switch (Scope)
			{
			case ETuningScope::Body:
				return &Numbers->Body;
			case ETuningScope::Control:
				return &Numbers->Control;
			default:
				return Numbers;
			}
		}

		void* GetFieldContainer(USeikanShipTuning* Numbers, const ETuningScope Scope)
		{
			return const_cast<void*>(GetFieldContainer(const_cast<const USeikanShipTuning*>(Numbers), Scope));
		}

		/** The listing reads Body/Control from the tuning the ship flies, and the sizes from GetShipNumbers(). */
		const void* GetListingContainer(const ASeikanShipPawn& Ship, const ETuningScope Scope,
			const USeikanShipTuning* Numbers)
		{
			switch (Scope)
			{
			case ETuningScope::Body:
				return &Ship.GetBodyParams();
			case ETuningScope::Control:
				return &Ship.GetControlParams();
			default:
				return Numbers;
			}
		}

		/** A parsed value; only the member for the property's type is meaningful. */
		struct FTuningValue
		{
			float Float = 0.f;
			double Double = 0.0;
			int32 Int = 0;
			bool Bool = false;
		};

		bool ParseTuningValue(const FProperty& Property, const FString& Text, FTuningValue& Out, FString& OutError)
		{
			if (Property.IsA<FFloatProperty>())
			{
				// Atod reads "inf" and overflows to it; a value that does not paste back is not a tuning value.
				if (!LexTryParseString(Out.Float, *Text) || !FMath::IsFinite(Out.Float))
				{
					OutError = FString::Printf(TEXT("'%s' is not a finite number"), *Text);
					return false;
				}
				return true;
			}
			if (Property.IsA<FDoubleProperty>())
			{
				if (!LexTryParseString(Out.Double, *Text) || !FMath::IsFinite(Out.Double))
				{
					OutError = FString::Printf(TEXT("'%s' is not a finite number"), *Text);
					return false;
				}
				return true;
			}
			if (Property.IsA<FIntProperty>())
			{
				if (!LexTryParseString(Out.Int, *Text))
				{
					OutError = FString::Printf(TEXT("'%s' is not an integer"), *Text);
					return false;
				}
				return true;
			}
			if (Property.IsA<FBoolProperty>())
			{
				const FString Lower = Text.ToLower();
				if (Lower == TEXT("true") || Lower == TEXT("1"))
				{
					Out.Bool = true;
					return true;
				}
				if (Lower == TEXT("false") || Lower == TEXT("0"))
				{
					Out.Bool = false;
					return true;
				}
				OutError = FString::Printf(TEXT("'%s' is not true, false, 1 or 0"), *Text);
				return false;
			}
			OutError = FString::Printf(TEXT("%s is not a number or a bool"), *Property.GetName());
			return false;
		}

		/** Refuses a value outside the property's ClampMin/ClampMax metadata, naming the limit. */
		bool CheckTuningLimits(const FProperty& Property, const FString& Path, const FTuningValue& Value, FString& OutError)
		{
#if WITH_METADATA
			double Number = 0.0;
			if (Property.IsA<FFloatProperty>())
			{
				Number = Value.Float;
			}
			else if (Property.IsA<FDoubleProperty>())
			{
				Number = Value.Double;
			}
			else if (Property.IsA<FIntProperty>())
			{
				Number = Value.Int;
			}
			else
			{
				return true; // a bool has no limits
			}

			if (Property.HasMetaData(TEXT("ClampMin")))
			{
				const double Min = Property.GetFloatMetaData(TEXT("ClampMin"));
				if (Number < Min)
				{
					OutError = FString::Printf(TEXT("%s must be at least %s"), *Path,
						*Property.GetMetaData(TEXT("ClampMin")));
					return false;
				}
			}
			if (Property.HasMetaData(TEXT("ClampMax")))
			{
				const double Max = Property.GetFloatMetaData(TEXT("ClampMax"));
				if (Number > Max)
				{
					OutError = FString::Printf(TEXT("%s must be at most %s"), *Path,
						*Property.GetMetaData(TEXT("ClampMax")));
					return false;
				}
			}
			return true;
#else
			// ClampMin/ClampMax are editor-only metadata; a non-editor build cannot read them. seikan.Tune is a
			// PIE tool, so the editor build enforces the limits.
			(void)Property;
			(void)Path;
			(void)Value;
			(void)OutError;
			return true;
#endif
		}

		void ApplyTuningValue(void* Container, const FProperty& Property, const FTuningValue& Value)
		{
			if (const FFloatProperty* FloatProperty = CastField<FFloatProperty>(&Property))
			{
				FloatProperty->SetPropertyValue_InContainer(Container, Value.Float);
			}
			else if (const FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(&Property))
			{
				DoubleProperty->SetPropertyValue_InContainer(Container, Value.Double);
			}
			else if (const FIntProperty* IntProperty = CastField<FIntProperty>(&Property))
			{
				IntProperty->SetPropertyValue_InContainer(Container, Value.Int);
			}
			else if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(&Property))
			{
				BoolProperty->SetPropertyValue_InContainer(Container, Value.Bool);
			}
		}

		/** A full path, or a leaf name exactly one value has; ignoring case. Null with the reason in OutError. */
		const FTuningField* FindTuningField(const FString& Name, FString& OutError)
		{
			const TArray<FTuningField>& Fields = GetTuningFields();
			if (Name.Contains(TEXT(".")))
			{
				for (const FTuningField& Field : Fields)
				{
					if (Field.Path.Equals(Name, ESearchCase::IgnoreCase))
					{
						return &Field;
					}
				}
				OutError = FString::Printf(TEXT("no tuning value named '%s'"), *Name);
				return nullptr;
			}

			TArray<const FTuningField*> Matches;
			for (const FTuningField& Field : Fields)
			{
				if (Field.Leaf.Equals(Name, ESearchCase::IgnoreCase))
				{
					Matches.Add(&Field);
				}
			}
			if (Matches.Num() == 1)
			{
				return Matches[0];
			}
			if (Matches.IsEmpty())
			{
				OutError = FString::Printf(TEXT("no tuning value named '%s'"), *Name);
				return nullptr;
			}
			FString Paths;
			for (const FTuningField* Field : Matches)
			{
				Paths += (Paths.IsEmpty() ? TEXT("") : TEXT(", ")) + Field->Path;
			}
			OutError = FString::Printf(TEXT("'%s' is ambiguous; use one of %s"), *Name, *Paths);
			return nullptr;
		}
	}

	void Tune(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		// A placed ship in the editor world owns its tuning too; changing it there and saving the level would store
		// the value against the level actor, so the command is a play-mode tool only.
		if (!World || !World->IsGameWorld())
		{
			Out.Logf(TEXT("seikan.Tune: PIE or a game world only; start PIE to tune the ship"));
			return;
		}

		ASeikanShipPawn* FirstShip = nullptr;
		for (TActorIterator<ASeikanShipPawn> It(World); It; ++It)
		{
			FirstShip = *It;
			break;
		}
		if (!FirstShip)
		{
			Out.Logf(TEXT("seikan.Tune: no Seikan ship in this world"));
			return;
		}

		if (Args.Num() == 0)
		{
			// Body and Control are the tuning the ship actually flies; the sizes are GetShipNumbers' (its own
			// tuning, a USeikanShipTuning override, or the class defaults when the tuning is a plain asset).
			const USeikanShipTuning* Numbers = FirstShip->GetShipNumbers();
			const UFlightControlTuning* ActiveTuning = FirstShip->GetTuning();
			FString TuningName;
			if (!ActiveTuning)
			{
				TuningName = TEXT("no tuning asset (the plugin's code defaults)");
			}
			else if (ActiveTuning == FirstShip->ShipTuning.Get())
			{
				TuningName = TEXT("its own ShipTuning");
			}
			else
			{
				TuningName = ActiveTuning->GetPathName();
			}
			FString SizeName;
			if (Numbers == GetDefault<USeikanShipTuning>())
			{
				SizeName = TEXT("the USeikanShipTuning class defaults");
			}
			else if (Numbers == FirstShip->ShipTuning.Get())
			{
				SizeName = TEXT("its own ShipTuning");
			}
			else
			{
				SizeName = Numbers->GetPathName();
			}
			Out.Logf(TEXT("seikan.Tune: %s: Body/Control from %s; size from %s"), *FirstShip->GetName(),
				*TuningName, *SizeName);

			// Only the ship's own tuning derives GroundClearance; an override authors it, so list it there.
			const bool bOwnTuning = FirstShip->IsTuningOwnedByShip();
			for (const FTuningField& Field : GetTuningFields())
			{
				if (!bOwnTuning || !IsDerivedField(Field))
				{
					Out.Logf(TEXT("%s"), *SeikanShipTuningConsole::FormatLine(Field.Path, *Field.Property,
						GetListingContainer(*FirstShip, Field.Scope, Numbers)));
				}
			}
			return;
		}

		if (Args.Num() != 2)
		{
			Out.Logf(TEXT("Usage: seikan.Tune (lists every value), or seikan.Tune <Name> <Value>. A name is a full path ")
				TEXT("(Control.TopSpeed) or a leaf exactly one value has (TopSpeed), ignoring case; a bool takes ")
				TEXT("true/false/1/0. Body.GroundClearance follows CollisionRadiusM and cannot be set."));
			return;
		}

		FString Error;
		const FTuningField* Field = FindTuningField(Args[0], Error);
		if (!Field)
		{
			Out.Logf(TEXT("seikan.Tune: %s"), *Error);
			return;
		}
		if (IsDerivedField(*Field))
		{
			if (FirstShip->IsTuningOwnedByShip())
			{
				Out.Logf(TEXT("seikan.Tune: Body.GroundClearance is derived from CollisionRadiusM; set CollisionRadiusM instead"));
			}
			else
			{
				Out.Logf(TEXT("seikan.Tune: Body.GroundClearance is authored by the tuning asset this ship flies; ")
					TEXT("this command never writes an asset"));
			}
			return;
		}

		// Parse and check before changing a ship: a bad value must leave every ship as it was.
		FTuningValue Value;
		if (!ParseTuningValue(*Field->Property, Args[1], Value, Error)
			|| !CheckTuningLimits(*Field->Property, Field->Path, Value, Error))
		{
			Out.Logf(TEXT("seikan.Tune: %s"), *Error);
			return;
		}

		int32 Changed = 0;
		for (TActorIterator<ASeikanShipPawn> It(World); It; ++It)
		{
			ASeikanShipPawn* Ship = *It;
			if (!Ship->IsTuningOwnedByShip())
			{
				const UFlightControlTuning* Tuning = Ship->GetTuning();
				Out.Logf(TEXT("seikan.Tune: %s flies %s, not its own tuning; left unchanged"), *Ship->GetName(),
					Tuning ? *Tuning->GetPathName() : TEXT("the plugin defaults"));
				continue;
			}
			USeikanShipTuning* Numbers = Ship->ShipTuning;
			ApplyTuningValue(GetFieldContainer(Numbers, Field->Scope), *Field->Property, Value);
			Ship->ApplyShipTuning();
			if (Changed == 0)
			{
				Out.Logf(TEXT("%s"), *SeikanShipTuningConsole::FormatLine(Field->Path, *Field->Property,
					GetFieldContainer(Numbers, Field->Scope)));
			}
			++Changed;
		}
		if (Changed == 0)
		{
			Out.Logf(TEXT("seikan.Tune: no ship with its own tuning in this world; nothing changed"));
		}
		else if (AppliesOnNextSpawn(*Field))
		{
			// The plugin reads these two only in BeginPlay; say so instead of letting the live preview lie.
			Out.Logf(TEXT("%s takes effect when the ship next spawns (restart PIE)"), *Field->Path);
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice TuneCommand(
		TEXT("seikan.Tune"),
		TEXT("seikan.Tune [<Name> <Value>]: lists the game ship's numbers, or sets one on every Seikan ship that flies ")
		TEXT("its own tuning until play ends, and prints the line to paste into SeikanShipTuning.cpp."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&Tune));
}
#endif

ASeikanShipPawn::ASeikanShipPawn()
{
	ShipModel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipModel"));
	ShipModel->SetupAttachment(GetVisualRoot());
	// Visual only, like the plugin's VisualMesh: the body carries the collision and the mass.
	ShipModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShipModel->SetGenerateOverlapEvents(false);

	// The game's numbers live in the ship's own default subobject, so the plugin's Tuning has the prototype's values
	// without an asset. A Blueprint that points Tuning at another asset overrides them.
	ShipTuning = CreateDefaultSubobject<USeikanShipTuning>(TEXT("ShipTuning"));
	Tuning = ShipTuning;

	// One scene component per attach point, named after it, on its row's parent; GetAttachPoint finds it by that
	// name. Construction places them.
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
		const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point);
		if (!Spec)
		{
			continue; // SeikanKyubin.Ship.AttachPoints reports a point without a row
		}
		USceneComponent* Component = CreateDefaultSubobject<USceneComponent>(SeikanAttachPoints::GetPointName(Point));
		Component->SetupAttachment(Spec->Parent == ESeikanAttachParent::Body ? GetBody() : GetVisualRoot());
	}
}

void ASeikanShipPawn::PostInitProperties()
{
	Super::PostInitProperties();
	// A Blueprint CDO and its instances copy plain object pointers from the archetype after the constructor ran,
	// so the pointers must be straightened again once the copy is done.
	NormalizeTuningReferences();
}

void ASeikanShipPawn::PostLoad()
{
	Super::PostLoad();
	// A level instance saved before this code existed may carry the archetype's tuning subobject in its saved
	// properties (the delta serialisation omits values equal to the archetype).
	NormalizeTuningReferences();
}

void ASeikanShipPawn::NormalizeTuningReferences()
{
	// Only instanced references are remapped from a template's subobject to the new object's own. ShipTuning and
	// Tuning are plain pointers, so they can point at another ship's ShipTuning (the C++ CDO's, the Blueprint
	// CDO's, or a ship used as a spawn template); the ship must fly its own. An asset Tuning (a teammate's
	// override) is a real choice and stays.
	USeikanShipTuning* Own = Cast<USeikanShipTuning>(GetDefaultSubobjectByName(TEXT("ShipTuning")));
	if (!Own)
	{
		return;
	}
	ShipTuning = Own;

	const bool bAnotherShipsTuning = Tuning && Tuning.Get() != Own
		&& Tuning->GetFName() == Own->GetFName()
		&& Tuning->HasAnyFlags(RF_DefaultSubObject)
		&& Tuning->GetOuter() != this
		&& Tuning->GetOuter()->IsA<ASeikanShipPawn>();
	if (!Tuning || bAnotherShipsTuning)
	{
		Tuning = Own;
	}
}

void ASeikanShipPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// The model, the collision scale and the attach points all come from the numbers, so a Blueprint only sets the
	// model mesh; its Tuning keeps the ship's own ShipTuning unless it points at another asset.
	ApplyShipTuning();
}

const USeikanShipTuning* ASeikanShipPawn::GetShipNumbers() const
{
	// A plain UFlightControlTuning (another team's tuning asset) has none of the size numbers; the game's defaults
	// are what the ship falls back to until the asset is migrated to a USeikanShipTuning.
	if (const USeikanShipTuning* Numbers = Cast<USeikanShipTuning>(Tuning))
	{
		return Numbers;
	}
	return GetDefault<USeikanShipTuning>();
}

bool ASeikanShipPawn::IsTuningOwnedByShip() const
{
	return ShipTuning && Tuning.Get() == ShipTuning.Get();
}

FTransform ASeikanShipPawn::ComputeModelTransform() const
{
	const USeikanShipTuning* Numbers = GetShipNumbers();
	if (!ShipModelMesh || !Numbers)
	{
		return FTransform::Identity;
	}

	const FBoxSphereBounds Bounds = ShipModelMesh->GetBounds();
	const double Scale = Bounds.SphereRadius > 0.0 && Numbers->ModelRadiusM > 0.f
		? static_cast<double>(Numbers->ModelRadiusM) * 100.0 / Bounds.SphereRadius // m to the bounds' cm
		: 1.0;
	const FRotator Rotation(0.f, Numbers->ModelYawDeg, 0.f);
	// Turn and scale the bounds' centre onto the pivot, as the setup script did, so the anchors measure the model
	// where it actually is.
	const FVector Translation = -Rotation.RotateVector(Bounds.Origin * Scale);
	return FTransform(Rotation, Translation, FVector(Scale));
}

float ASeikanShipPawn::ComputeBodyScale() const
{
	const USeikanShipTuning* Numbers = GetShipNumbers();
	const UStaticMesh* Mesh = Body ? Body->GetStaticMesh() : nullptr;
	if (!Mesh)
	{
		// A CDO has not run construction, so its Body component has no mesh yet; measure the authored body mesh.
		Mesh = BodyMesh.Get();
	}
	if (!Numbers || !Mesh)
	{
		return 1.f;
	}

	double Radius = 0.0;
	if (const UBodySetup* BodySetup = Mesh->GetBodySetup())
	{
		if (BodySetup->AggGeom.SphereElems.Num() > 0)
		{
			Radius = BodySetup->AggGeom.SphereElems[0].Radius;
		}
	}
	if (Radius <= 0.0)
	{
		// No simple sphere to measure: the whole mesh's bounds are the collision's size.
		Radius = Mesh->GetBounds().SphereRadius;
	}
	if (Radius <= 0.0 || Numbers->CollisionRadiusM <= 0.f)
	{
		return 1.f;
	}
	return static_cast<float>(static_cast<double>(Numbers->CollisionRadiusM) * 100.0 / Radius);
}

void ASeikanShipPawn::ApplyShipTuning()
{
	ShipModel->SetStaticMesh(ShipModelMesh);

	const float Scale = ComputeBodyScale();
	// The body is the physics root: scaling it scales the collision sphere. The visual root, the camera and the
	// body-parented attach points divide the scale back out, so only the collision grows. The plugin's spring arm
	// computes the camera in world centimetres (USpringArmComponent::UpdateDesiredArmLocation), so the arm length
	// and socket offset do not scale with the body; the camera's own relative scale keeps its world scale at 1.
	// The body is the root, so this scale is the actor's: a spawn or level scale is replaced.
	Body->SetRelativeScale3D(FVector(Scale));
	VisualRoot->SetRelativeScale3D(FVector(1.0 / Scale));
	Camera->SetRelativeScale3D(FVector(1.0 / Scale));
	ShipModel->SetRelativeTransform(ComputeModelTransform());

	if (IsTuningOwnedByShip())
	{
		// Derived, never authored: the collision sphere's centre is its radius above the hull's bottom.
		ShipTuning->Body.GroundClearance = ShipTuning->CollisionRadiusM;
	}

	ApplyAttachPoints();
}

void ASeikanShipPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	if (SeikanShipConsole::CVarShowAttachPoints.GetValueOnGameThread() != 0)
	{
		DrawAttachPoints();
	}
#endif
}

USceneComponent* ASeikanShipPawn::GetAttachPoint(const ESeikanAttachPoint Point) const
{
	if (Point >= ESeikanAttachPoint::Count)
	{
		return nullptr;
	}
	// A hash lookup by the point's name: the components are default subobjects, so the name is their identity in the
	// Blueprint's data and on every spawned ship.
	return Cast<USceneComponent>(
		const_cast<ASeikanShipPawn*>(this)->GetDefaultSubobjectByName(SeikanAttachPoints::GetPointName(Point)));
}

FTransform ASeikanShipPawn::GetAttachPointTransform(const ESeikanAttachPoint Point) const
{
	const USceneComponent* Component = GetAttachPoint(Point);
	return Component ? Component->GetComponentTransform() : FTransform::Identity;
}

FBox ASeikanShipPawn::GetModelBox() const
{
	return ShipModelMesh ? ShipModelMesh->GetBounds().GetBox().TransformBy(ComputeModelTransform()) : FBox(ForceInit);
}

FVector ASeikanShipPawn::ComputeAttachPointLocation(const ESeikanAttachPoint Point) const
{
	bool bMirrored = false;
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point, &bMirrored);
	if (!Spec)
	{
		return FVector::ZeroVector;
	}
	const FVector* Nudge = AttachPointNudgesM.Find(Spec->Point);
	const FVector OffsetM = Spec->OffsetM + (Nudge ? *Nudge : FVector::ZeroVector);
	// The table is in metres; the world is in centimetres.
	FVector Location = SeikanAttachPoints::GetAnchorLocation(Spec->Anchor, GetModelBox()) + OffsetM * 100.0;
	if (bMirrored)
	{
		Location.Y = -Location.Y;
	}
	return Location;
}

bool ASeikanShipPawn::NudgeAttachPoint(const ESeikanAttachPoint Point, const FVector& DeltaM)
{
	bool bMirrored = false;
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point, &bMirrored);
	if (!Spec || !GetAttachPoint(Point))
	{
		return false;
	}
	AttachPointNudgesM.FindOrAdd(Spec->Point) += bMirrored ? FVector(DeltaM.X, -DeltaM.Y, DeltaM.Z) : DeltaM;
	ApplyAttachPoints();
	return true;
}

FString ASeikanShipPawn::DescribeAttachPointRow(const ESeikanAttachPoint Point) const
{
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point);
	if (!Spec)
	{
		return FString();
	}
	const FVector* Nudge = AttachPointNudgesM.Find(Spec->Point);
	return SeikanAttachPoints::FormatRow(*Spec, Spec->OffsetM + (Nudge ? *Nudge : FVector::ZeroVector));
}

void ASeikanShipPawn::ApplyAttachPoints()
{
	const float Scale = ComputeBodyScale();
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
		USceneComponent* Component = GetAttachPoint(Point);
		if (!Component)
		{
			continue;
		}
		// ComputeAttachPointLocation measures the ship in its own cm. A point on the scaled body divides that scale
		// out again (so the point keeps its position and its scale of 1); one on the visual root sits there already.
		const bool bOnBody = Component->GetAttachParent() == GetBody();
		const FVector Location = ComputeAttachPointLocation(Point);
		Component->SetRelativeLocation(bOnBody ? Location / Scale : Location);
		Component->SetRelativeScale3D(bOnBody ? FVector(1.0 / Scale) : FVector::OneVector);
	}
}

void ASeikanShipPawn::DrawAttachPoints() const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		if (const USceneComponent* Component = GetAttachPoint(static_cast<ESeikanAttachPoint>(Index)))
		{
			const FVector Location = Component->GetComponentLocation();
			// Red X forward, green Y right, blue Z up, 40 cm long, over the model. Drawn for this frame only: the
			// viewport clears them after drawing, so a HighResShot (a second draw) misses them; Shot keeps them.
			// Drawn from Tick, before physics moves the body, so on a moving ship they trail by speed / frame rate.
			DrawDebugCoordinateSystem(World, Location, Component->GetComponentRotation(), 40.0f, false, -1.0f,
				SDPG_Foreground, 2.0f);
			// The name goes through the player's HUD. Duration 0 shows it for one frame; -1 would keep every frame's
			// copy forever (AHUD only expires text whose time is not -1).
			DrawDebugString(World, Location + FVector(0.0, 0.0, 15.0),
				SeikanAttachPoints::GetPointName(static_cast<ESeikanAttachPoint>(Index)).ToString(), nullptr,
				FColor::Yellow, 0.0f, true, 1.0f);
		}
	}
#endif
}

ASeikanShipPawn* ASeikanShipPawn::GetPlayerShip(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? Cast<ASeikanShipPawn>(PlayerController->GetPawn()) : nullptr;
}

float ASeikanShipPawn::GetSystemRadiusM() const
{
	ASolarSystemActor* SolarSystem = CachedSolarSystem.Get();
	if (!IsValid(SolarSystem))
	{
		SolarSystem = nullptr;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ASolarSystemActor> It(World); It; ++It)
			{
				SolarSystem = *It;
				break;
			}
		}
		CachedSolarSystem = SolarSystem;
	}

	// The HUD reads metres, like the rest of the gameplay-facing values; the world is in centimetres.
	const FVector Centre = SolarSystem ? SolarSystem->GetActorLocation() : FVector::ZeroVector;
	return static_cast<float>(FVector::Dist(GetActorLocation(), Centre) / 100.0);
}

void ASeikanShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// The plugin binds the flight on this component first; the modules go on top, so their contexts can take
	// keys the flight does not use or take keys from it.
	BindModuleInput(Cast<UEnhancedInputComponent>(PlayerInputComponent));
}

void ASeikanShipPawn::NotifyControllerChanged()
{
	// APawn::NotifyControllerChanged ends by storing the new controller in PreviousController, so keep the old one
	// before Super updates it. Super also adds the plugin's flight context to the new controller.
	AController* const OldController = PreviousController;

	Super::NotifyControllerChanged();

	UEnhancedInputLocalPlayerSubsystem* const OldSubsystem = GetInputSubsystemForController(OldController);
	UEnhancedInputLocalPlayerSubsystem* const NewSubsystem = GetLocalPlayerInputSubsystem();
	for (const FSeikanShipInputContext& InputContext : GetModuleInputContexts())
	{
		if (!InputContext.Context)
		{
			continue;
		}
		if (OldSubsystem && OldSubsystem->HasMappingContext(InputContext.Context))
		{
			OldSubsystem->RemoveMappingContext(InputContext.Context);
		}
		if (NewSubsystem && !NewSubsystem->HasMappingContext(InputContext.Context))
		{
			NewSubsystem->AddMappingContext(InputContext.Context, InputContext.Priority);
		}
	}
}

void ASeikanShipPawn::RegisterModule(USeikanShipModuleComponent* Module)
{
	if (!Module || Modules.Contains(Module))
	{
		return;
	}
	Modules.Add(Module);

	// A module that joins a ship that is already possessed takes effect at once; on a later possession the input
	// component is bound in SetupPlayerInputComponent and the contexts are added in NotifyControllerChanged.
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Module->BindForShip(EnhancedInput);
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem())
	{
		for (const FSeikanShipInputContext& InputContext : Module->InputContexts)
		{
			if (InputContext.Context && !Subsystem->HasMappingContext(InputContext.Context))
			{
				Subsystem->AddMappingContext(InputContext.Context, InputContext.Priority);
			}
		}
	}
}

void ASeikanShipPawn::UnregisterModule(USeikanShipModuleComponent* Module)
{
	if (!Module)
	{
		return;
	}
	Modules.Remove(Module);

	// A module that leaves keeps no action bindings, so unregistering and registering again does not double them.
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EnhancedInput->ClearBindingsForObject(Module);
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem())
	{
		for (const FSeikanShipInputContext& InputContext : Module->InputContexts)
		{
			if (InputContext.Context && Subsystem->HasMappingContext(InputContext.Context))
			{
				Subsystem->RemoveMappingContext(InputContext.Context);
			}
		}
	}
}

void ASeikanShipPawn::BindModuleInput(UEnhancedInputComponent* Input)
{
	if (!Input)
	{
		return;
	}
	for (const TObjectPtr<USeikanShipModuleComponent>& Module : Modules)
	{
		if (Module)
		{
			Module->BindForShip(Input);
		}
	}
}

TArray<FSeikanShipInputContext> ASeikanShipPawn::GetModuleInputContexts() const
{
	TArray<FSeikanShipInputContext> Contexts;
	for (const TObjectPtr<USeikanShipModuleComponent>& Module : Modules)
	{
		if (Module)
		{
			Contexts.Append(Module->InputContexts);
		}
	}
	return Contexts;
}

bool ASeikanShipPawn::IsInputContextActive(const UInputMappingContext* Context) const
{
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem();
	return Context && Subsystem && Subsystem->HasMappingContext(Context);
}

UEnhancedInputLocalPlayerSubsystem* ASeikanShipPawn::GetLocalPlayerInputSubsystem() const
{
	return GetInputSubsystemForController(Controller);
}
