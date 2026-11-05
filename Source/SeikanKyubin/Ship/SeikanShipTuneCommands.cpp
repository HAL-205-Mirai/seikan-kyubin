#include "Ship/SeikanShipPawn.h"

#include "Cargo/CargoLaunchModule.h"
#include "Cargo/CargoRing.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CString.h"
#include "UObject/UnrealType.h"

#if !UE_BUILD_SHIPPING
namespace SeikanShipConsole
{
	namespace
	{
		/**
		 * Is the token one number and nothing else: an optional sign, digits with an optional fraction, and an
		 * optional exponent. LexTryParseString reads the leading number and ignores the rest ("7O" becomes 7, and
		 * the line it prints hides the "O"), so the tail characters are checked here instead.
		 */
		bool IsWholeNumberToken(const TCHAR* Text)
		{
			if (!Text)
			{
				return false;
			}
			const TCHAR* Cursor = Text;
			if (*Cursor == TEXT('+') || *Cursor == TEXT('-'))
			{
				++Cursor;
			}
			int32 Digits = 0;
			while (*Cursor >= TEXT('0') && *Cursor <= TEXT('9'))
			{
				++Cursor;
				++Digits;
			}
			if (*Cursor == TEXT('.'))
			{
				++Cursor;
				while (*Cursor >= TEXT('0') && *Cursor <= TEXT('9'))
				{
					++Cursor;
					++Digits;
				}
			}
			if (Digits == 0)
			{
				// "inf" and "nan" spell letters and are refused here, like their overflow to a non-finite value below.
				return false;
			}
			if (*Cursor == TEXT('e') || *Cursor == TEXT('E'))
			{
				++Cursor;
				if (*Cursor == TEXT('+') || *Cursor == TEXT('-'))
				{
					++Cursor;
				}
				int32 Exponent = 0;
				while (*Cursor >= TEXT('0') && *Cursor <= TEXT('9'))
				{
					++Cursor;
					++Exponent;
				}
				if (Exponent == 0)
				{
					return false; // "1.2e+" has an exponent sign but no digits
				}
			}
			return *Cursor == TEXT('\0');
		}

		/** Parses the whole token into a finite float; false with a trailing character or an overflow to inf. */
		bool ParseWholeTokenFloat(const TCHAR* Text, float& Out)
		{
			Out = 0.f;
			if (!IsWholeNumberToken(Text))
			{
				return false;
			}
			Out = static_cast<float>(FCString::Atod(Text));
			return FMath::IsFinite(Out);
		}

		/** Parses the whole token into a finite double; false with a trailing character or an overflow to inf. */
		bool ParseWholeTokenDouble(const TCHAR* Text, double& Out)
		{
			Out = 0.0;
			if (!IsWholeNumberToken(Text))
			{
				return false;
			}
			Out = FCString::Atod(Text);
			return FMath::IsFinite(Out);
		}

		/** Parses the whole token into an integer; base 10, so "0x10" is refused like a trailing character would be. */
		bool ParseWholeTokenInt(const TCHAR* Text, int32& Out)
		{
			Out = 0;
			if (!Text || !(*Text == TEXT('+') || *Text == TEXT('-') || (*Text >= TEXT('0') && *Text <= TEXT('9'))))
			{
				return false;
			}
			// The platform parser reads to the first character it cannot use and names it in End; a full read is
			// the whole-token check for the integer, whose grammar is the parser's own.
			TCHAR* End = nullptr;
			Out = FCString::Strtoi(Text, &End, 10);
			return End && *End == TEXT('\0');
		}
	}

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
				// Atod overflows to "inf" for 1e999, and "7O" would apply 7 while printing "TopSpeed = 7.f;": a
				// value that does not paste back is not a tuning value.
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
			// IsTuningOwnedByShip compares pointers, which cannot tell the ship's own subobject from a Blueprint
			// CDO's copy of it; the outer names the object's owner again.
			if (!Ship->IsTuningOwnedByShip() || !Ship->ShipTuning || Ship->ShipTuning->GetOuter() != Ship)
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
