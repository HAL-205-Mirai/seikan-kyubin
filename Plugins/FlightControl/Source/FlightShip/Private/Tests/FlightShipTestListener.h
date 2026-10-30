#pragma once

#include "CoreMinimal.h"
#include "FlightShipEvents.h"
#include "FlightShipTestListener.generated.h"

/**
 * Binds to the ship's events and counts them, keeping the last parameters: the API spec's listener. One object per
 * test, since the counts are what the spec reads.
 */
UCLASS()
class UFlightShipTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnContact(const FFlightContactEvent& Contact)
	{
		++ContactCount;
		LastContact = Contact;
		EventOrder.Add(TEXT("contact"));
	}

	UFUNCTION()
	void OnReset()
	{
		++ResetCount;
		EventOrder.Add(TEXT("reset"));
	}

	UFUNCTION()
	void OnAfterburnerChanged(bool bLit)
	{
		++AfterburnerCount;
		AfterburnerStates.Add(bLit);
		EventOrder.Add(bLit ? TEXT("afterburner lit") : TEXT("afterburner out"));
	}

	/** Hits the ship's OnContact reported, and the last hit's parameters. */
	int32 ContactCount = 0;
	/** Reflected so the GC sees the actors it points at. */
	UPROPERTY()
	FFlightContactEvent LastContact;

	/** Times the ship's OnReset fired. */
	int32 ResetCount = 0;

	/** Times the afterburner changed, and each new state in order. */
	int32 AfterburnerCount = 0;
	TArray<bool> AfterburnerStates;

	/** The ship's events in the order they fired: "contact", "reset", "afterburner lit" or "afterburner out". */
	TArray<FString> EventOrder;
};
