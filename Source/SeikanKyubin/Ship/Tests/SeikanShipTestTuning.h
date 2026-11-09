#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/Guid.h"
#include "Ship/SeikanShipPawn.h"
#include "Ship/SeikanShipTuning.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

/**
 * A USeikanShipTuning asset in /Temp for a test, named Name: /Temp/SeikanShipTests/<Name>. It is a real, public,
 * standalone asset whose values are the class defaults and whose package is clean; tests never write the designers'
 * DA_SeikanShipTuning (spec 4.8). Give it a unique name per test (a GUID), and release it with DiscardTempShipTuning.
 */
inline USeikanShipTuning* NewTempShipTuning(const TCHAR* Name)
{
	UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Temp/SeikanShipTests/%s"), Name));
	// RF_Transactional: a loaded asset carries it (RF_Load), and the editor's undo buffer records only transactional
	// objects, so a temp asset without it would not behave like the designers' asset.
	USeikanShipTuning* Tuning = NewObject<USeikanShipTuning>(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional);
	Package->SetDirtyFlag(false);
	return Tuning;
}

/**
 * Releases a temp tuning made by NewTempShipTuning: its asset flags stop keeping it alive and it is left for the
 * garbage collector.
 */
inline void DiscardTempShipTuning(USeikanShipTuning* Tuning)
{
	if (!Tuning)
	{
		return;
	}
	Tuning->ClearFlags(RF_Public | RF_Standalone);
	Tuning->MarkAsGarbage();
}

/**
 * A plain UFlightControlTuning (the plugin's own class) asset in /Temp, for the compatibility path. It has to be a
 * real asset: seikan.Tune writes only assets, and a transient object would not be one (spec 4.8).
 */
inline UFlightControlTuning* NewTempPlainShipTuning(const TCHAR* Name)
{
	UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Temp/SeikanShipTests/%s"), Name));
	UFlightControlTuning* Tuning = NewObject<UFlightControlTuning>(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional);
	Package->SetDirtyFlag(false);
	return Tuning;
}

/** Releases a temp plain tuning made by NewTempPlainShipTuning. */
inline void DiscardTempPlainShipTuning(UFlightControlTuning* Tuning)
{
	if (!Tuning)
	{
		return;
	}
	Tuning->ClearFlags(RF_Public | RF_Standalone);
	Tuning->MarkAsGarbage();
}

/** A unique temp asset name for a fixture: "<Prefix><counter>_<guid>", so a test can run again in one process. */
inline FString MakeTempShipTuningName(const TCHAR* Prefix, int32& Counter)
{
	return FString::Printf(TEXT("%s%d_%s"), Prefix, ++Counter, *FGuid::NewGuid().ToString(EGuidFormats::Digits));
}

/** Points the ship's Tuning (protected in the plugin) at Tuning, the way a Blueprint's saved property does. */
inline void SetShipTuning(ASeikanShipPawn* Ship, UFlightControlTuning* Tuning)
{
	FObjectProperty* TuningProperty = Ship
		? FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"))
		: nullptr;
	if (TuningProperty)
	{
		TuningProperty->SetObjectPropertyValue_InContainer(Ship, Tuning);
	}
}

/**
 * The temp tunings one spec fixture made: Make() creates a uniquely named asset in /Temp and keeps it. The fixture
 * calls DiscardAll() from its AfterEach, so each fixture still owns its cleanup explicitly.
 */
struct FSeikanShipTempTunings
{
	TArray<USeikanShipTuning*> Tunings;
	TArray<UFlightControlTuning*> PlainTunings;
	int32 Count = 0;

	/** A new temp asset, kept for DiscardAll(); null only when the allocation fails. */
	USeikanShipTuning* Make(const TCHAR* Prefix)
	{
		USeikanShipTuning* Tuning = NewTempShipTuning(*MakeTempShipTuningName(Prefix, Count));
		if (Tuning)
		{
			Tunings.Add(Tuning);
		}
		return Tuning;
	}

	/** A new temp plain plugin-tuning asset, kept for DiscardAll(); null only when the allocation fails. */
	UFlightControlTuning* MakePlain(const TCHAR* Prefix)
	{
		UFlightControlTuning* Tuning = NewTempPlainShipTuning(*MakeTempShipTuningName(Prefix, Count));
		if (Tuning)
		{
			PlainTunings.Add(Tuning);
		}
		return Tuning;
	}

	/** Releases every asset Make() or MakePlain() made. */
	void DiscardAll()
	{
		for (USeikanShipTuning* Tuning : Tunings)
		{
			DiscardTempShipTuning(Tuning);
		}
		Tunings.Reset();
		for (UFlightControlTuning* Tuning : PlainTunings)
		{
			DiscardTempPlainShipTuning(Tuning);
		}
		PlainTunings.Reset();
	}
};

#endif // WITH_DEV_AUTOMATION_TESTS
