#include "Ship/SeikanShipPawn.h"
#include "Ship/SeikanShipTuneTokens.h"
#include "Ship/SeikanShipTuningEdit.h"

#include "Cargo/CargoLaunchModule.h"
#include "Cargo/CargoRing.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UnrealType.h"

#if !UE_BUILD_SHIPPING
namespace SeikanShipConsole
{
	void NudgeAttachPoint(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		// A nudge lives on the ship until play ends and is never saved, but the write itself would land on a
		// placed ship's level data; the command is a play-mode tool, like Tune.
		if (!World || !World->IsGameWorld())
		{
			Out.Logf(TEXT("seikan.NudgeAttachPoint: PIE or a game world only; start PIE to move the point"));
			return;
		}
		ESeikanAttachPoint Point = ESeikanAttachPoint::Count;
		FVector DeltaM = FVector::ZeroVector;
		const bool bParsed = Args.Num() == 4 && SeikanAttachPoints::FindPointByName(Args[0], Point)
			&& ParseWholeTokenDouble(*Args[1], DeltaM.X) && ParseWholeTokenDouble(*Args[2], DeltaM.Y)
			&& ParseWholeTokenDouble(*Args[3], DeltaM.Z);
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

		/** On a USeikanShipTuning, GroundClearance is the collision radius, not a number of its own. */
		bool IsDerivedField(const FTuningField& Field)
		{
			return Field.Scope == ETuningScope::Body
				&& Field.Property->GetFName() == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, GroundClearance);
		}

		/** Where a value lives on the tuning that owns it; a Ship-scope field exists only on a USeikanShipTuning. */
		const void* GetFieldContainer(const UFlightControlTuning* Tuning, const ETuningScope Scope)
		{
			switch (Scope)
			{
			case ETuningScope::Body:
				return &Tuning->Body;
			case ETuningScope::Control:
				return &Tuning->Control;
			default:
				return Tuning;
			}
		}

		void* GetFieldContainer(UFlightControlTuning* Tuning, const ETuningScope Scope)
		{
			return const_cast<void*>(GetFieldContainer(const_cast<const UFlightControlTuning*>(Tuning), Scope));
		}

		/** The plugin copies these two into its physical material once, in BeginPlay, so a live write only shows later. */
		bool AppliesOnNextSpawn(const FTuningField& Field)
		{
			return Field.Scope == ETuningScope::Body
				&& (Field.Property->GetFName() == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, Friction)
					|| Field.Property->GetFName() == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, Restitution));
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
				// Atod overflows to "inf" for 1e999, and "7O" would apply 7 while printing "Control.TopSpeed = 7":
				// a value that does not read back as the line it prints is not a tuning value.
				if (!ParseWholeTokenFloat(*Text, Out.Float))
				{
					OutError = FString::Printf(TEXT("'%s' is not a finite number"), *Text);
					return false;
				}
				return true;
			}
			if (Property.IsA<FDoubleProperty>())
			{
				if (!ParseWholeTokenDouble(*Text, Out.Double))
				{
					OutError = FString::Printf(TEXT("'%s' is not a finite number"), *Text);
					return false;
				}
				return true;
			}
			if (Property.IsA<FIntProperty>())
			{
				if (!ParseWholeTokenInt(*Text, Out.Int))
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
			// ClampMin/ClampMax are editor-only metadata; a packaged Development build runs seikan.Tune but cannot
			// read them, so only the editor enforces the limits.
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
		// A play-mode tool: it is for tuning with the game running, not for editing assets from the editor world.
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
			// Body and Control are the tuning the ship actually flies; the sizes are GetShipNumbers' (a
			// USeikanShipTuning asset, or the class defaults when the tuning is a plain asset).
			const USeikanShipTuning* Numbers = FirstShip->GetShipNumbers();
			const UFlightControlTuning* ActiveTuning = FirstShip->GetTuning();
			FString TuningName;
			if (FirstShip->IsFlyingClassDefaults())
			{
				TuningName = TEXT("the USeikanShipTuning class defaults");
			}
			else if (ActiveTuning)
			{
				TuningName = ActiveTuning->GetPathName();
			}
			else
			{
				TuningName = TEXT("no tuning asset");
			}
			Out.Logf(TEXT("seikan.Tune: %s: flies %s"), *FirstShip->GetName(), *TuningName);
			if (!FirstShip->IsFlyingClassDefaults() && Numbers == GetDefault<USeikanShipTuning>())
			{
				// A plain plugin tuning has none of the size rows: they still come from the class defaults.
				Out.Logf(TEXT("seikan.Tune: size values from the USeikanShipTuning class defaults"));
			}

			// A USeikanShipTuning derives GroundClearance from CollisionRadiusM; only a plain tuning authors it.
			const bool bDerivedClearance = ActiveTuning && ActiveTuning->IsA<USeikanShipTuning>();
			for (const FTuningField& Field : GetTuningFields())
			{
				if (!bDerivedClearance || !IsDerivedField(Field))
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
				TEXT("true/false/1/0. The value is written to the tuning asset like a details-panel edit. ")
				TEXT("Body.GroundClearance follows CollisionRadiusM and cannot be set."));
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
			// The explanation covers every kind of tuning the ships fly, not only the first ship's: a world can mix a
			// plain plugin tuning with USeikanShipTuning assets.
			bool bAnySeikanTuning = false;
			bool bAnyPlainTuning = false;
			for (TActorIterator<ASeikanShipPawn> It(World); It; ++It)
			{
				const UFlightControlTuning* Tuning = It->GetTuning();
				if (Tuning && Tuning->IsA<USeikanShipTuning>())
				{
					bAnySeikanTuning = true;
				}
				else if (Tuning)
				{
					bAnyPlainTuning = true;
				}
			}
			if (bAnySeikanTuning || !bAnyPlainTuning)
			{
				// Also the answer for a ship whose Tuning is not resolved yet: it will fly the class defaults, which
				// are a USeikanShipTuning and derive the clearance too.
				Out.Logf(TEXT("seikan.Tune: Body.GroundClearance is derived from CollisionRadiusM; set CollisionRadiusM instead"));
			}
			if (bAnyPlainTuning)
			{
				Out.Logf(TEXT("seikan.Tune: Body.GroundClearance belongs to a plain tuning; ")
					TEXT("only a USeikanShipTuning derives it from CollisionRadiusM"));
			}
			return;
		}

		// Parse and check before changing anything: a bad value must leave every asset and ship as it was.
		FTuningValue Value;
		if (!ParseTuningValue(*Field->Property, Args[1], Value, Error)
			|| !CheckTuningLimits(*Field->Property, Field->Path, Value, Error))
		{
			Out.Logf(TEXT("seikan.Tune: %s"), *Error);
			return;
		}

		// Every distinct asset the ships fly, each written once by pointer. A ship on the class defaults is never
		// written: the class defaults are shared by everything and must stay read-only. A tuning that is not an asset
		// (a pre-#28 Blueprint's orphan subobject) is never written either: its outer package is the Blueprint, which
		// must not be dirtied (the ship warns about that on load).
		bool bRefused = false;
		TMap<UFlightControlTuning*, int32> ShipsPerTuning;
		for (TActorIterator<ASeikanShipPawn> It(World); It; ++It)
		{
			ASeikanShipPawn* Ship = *It;
			UFlightControlTuning* Target = Ship->GetTuningForEdit();
			if (!Target)
			{
				if (const UFlightControlTuning* Tuning = Ship->GetTuning(); Tuning && !Ship->IsFlyingClassDefaults())
				{
					bRefused = true;
					Out.Logf(TEXT("seikan.Tune: %s flies %s, which is not an asset (a Blueprint saved before the tuning asset?); ")
						TEXT("left unchanged. Point it at DA_SeikanShipTuning; the load warning names it too."),
						*Ship->GetName(), *Tuning->GetPathName());
				}
				else
				{
					Out.Logf(TEXT("seikan.Tune: %s flies the class defaults (no tuning asset); left unchanged"),
						*Ship->GetName());
				}
				continue;
			}
			++ShipsPerTuning.FindOrAdd(Target);
		}

		int32 Changed = 0;
		for (const TPair<UFlightControlTuning*, int32>& Pair : ShipsPerTuning)
		{
			UFlightControlTuning* Target = Pair.Key;
			USeikanShipTuning* Numbers = Cast<USeikanShipTuning>(Target);
			if (Field->Scope == ETuningScope::Ship && !Numbers)
			{
				bRefused = true;
				Out.Logf(TEXT("seikan.Tune: %s is only on a USeikanShipTuning asset; %s is not one"),
					*Field->Path, *Target->GetPathName());
				continue;
			}
			void* Container = Field->Scope == ETuningScope::Ship
				? static_cast<void*>(Numbers)
				: GetFieldContainer(Target, Field->Scope);

			// A Tune is one undo step of its own, like a details-panel edit: the transaction records the asset (and
			// only the asset; never a PIE actor) before the value changes, so Ctrl+Z restores it and PostEditUndo
			// re-applies it. In a packaged build this does nothing.
			const bool bMarkedUnsaved = [&Target, &Container, &Field, &Value]()
			{
				const SeikanShipTuningEdit::FScopedTuneTransaction Transaction(*Target);
				ApplyTuningValue(Container, *Field->Property, Value);
				return SeikanShipTuningEdit::CommitEdit(*Target);
			}();
			Out.Logf(TEXT("%s: %s (%d %s; %s)"), *Target->GetPathName(),
				*SeikanShipTuningConsole::FormatLine(Field->Path, *Field->Property, Container),
				Pair.Value, Pair.Value == 1 ? TEXT("ship") : TEXT("ships"),
				bMarkedUnsaved ? TEXT("marked unsaved, save the asset to keep it") : TEXT("changed in memory only"));
			++Changed;
		}

		// Re-apply now, so the size fields change in this frame: an edited USeikanShipTuning bumped its version.
		for (TActorIterator<ASeikanShipPawn> It(World); It; ++It)
		{
			It->RefreshTuningIfChanged();
		}

		if (Changed == 0 && bRefused)
		{
			// A refusal above already said why; "no ship with a tuning asset" would contradict it.
			Out.Logf(TEXT("seikan.Tune: nothing was written"));
		}
		else if (Changed == 0)
		{
			Out.Logf(TEXT("seikan.Tune: no ship with a tuning asset in this world; nothing changed"));
		}
		else if (AppliesOnNextSpawn(*Field))
		{
			// The plugin reads these two only in BeginPlay; say so instead of letting the live preview lie.
			Out.Logf(TEXT("%s takes effect when the ship next spawns (restart PIE)"), *Field->Path);
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice TuneCommand(
		TEXT("seikan.Tune"),
		TEXT("seikan.Tune [<Name> <Value>]: lists the game ship's numbers, or sets one in each tuning asset the Seikan ")
		TEXT("ships fly, like a details-panel edit (each asset once; in the editor the asset turns unsaved). A ship on ")
		TEXT("the class defaults is left alone."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&Tune));

	void CargoAdd(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		int32 Count = 1;
		if (Args.Num() > 1 || (Args.Num() == 1 && !ParseWholeTokenInt(*Args[0], Count)))
		{
			Out.Logf(TEXT("Usage: seikan.CargoAdd [Count=1]"));
			return;
		}
		if (!World || !World->IsGameWorld())
		{
			Out.Logf(TEXT("seikan.CargoAdd: PIE or a game world only"));
			return;
		}
		for (TActorIterator<ACargoRing> It(World); It; ++It)
		{
			const int32 Added = It->AddCargo(Count);
			Out.Logf(TEXT("%s: added %d, holds %d of %d"), *It->GetName(), Added, It->GetHeldCount(), It->GetCapacity());
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice CargoAddCommand(
		TEXT("seikan.CargoAdd"),
		TEXT("seikan.CargoAdd [Count=1]: adds cargo to every cargo ring, never past its capacity."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&CargoAdd));

	void CargoRemoveAt(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		int32 Index = INDEX_NONE;
		if (Args.Num() != 1 || !ParseWholeTokenInt(*Args[0], Index))
		{
			Out.Logf(TEXT("Usage: seikan.CargoRemoveAt <Index>"));
			return;
		}
		if (!World || !World->IsGameWorld())
		{
			Out.Logf(TEXT("seikan.CargoRemoveAt: PIE or a game world only"));
			return;
		}
		for (TActorIterator<ACargoRing> It(World); It; ++It)
		{
			if (It->RemoveCargoAt(Index))
			{
				Out.Logf(TEXT("%s: removed %d, holds %d of %d"), *It->GetName(), Index, It->GetHeldCount(), It->GetCapacity());
			}
			else
			{
				Out.Logf(TEXT("%s: no cargo at %d (holds %d)"), *It->GetName(), Index, It->GetHeldCount());
			}
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice CargoRemoveAtCommand(
		TEXT("seikan.CargoRemoveAt"),
		TEXT("seikan.CargoRemoveAt <Index>: removes the cargo at Index from every cargo ring; the rest re-space."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&CargoRemoveAt));

	void CargoLaunch(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!Args.IsEmpty())
		{
			Out.Logf(TEXT("Usage: seikan.CargoLaunch"));
			return;
		}
		if (!World || !World->IsGameWorld())
		{
			Out.Logf(TEXT("seikan.CargoLaunch: PIE or a game world only"));
			return;
		}
		for (TActorIterator<ACargoRing> It(World); It; ++It)
		{
			const AActor* Ship = It->GetAttachParentActor();
			const UCargoLaunchModule* Module = Ship ? Ship->FindComponentByClass<UCargoLaunchModule>() : nullptr;
			if (!Module)
			{
				Out.Logf(TEXT("%s: no CargoLaunchModule on its ship, nothing queued"), *It->GetName());
				continue;
			}
			It->QueueLaunch(Module->GetAimPoint());
			Out.Logf(TEXT("%s: launch queued, holds %d"), *It->GetName(), It->GetHeldCount());
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice CargoLaunchCommand(
		TEXT("seikan.CargoLaunch"),
		TEXT("seikan.CargoLaunch: every cargo ring on a ship with a CargoLaunchModule launches one cargo at the module's aim point on its next step."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&CargoLaunch));
}
#endif
