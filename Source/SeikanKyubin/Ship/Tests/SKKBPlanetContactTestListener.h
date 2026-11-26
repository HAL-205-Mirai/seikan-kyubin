#pragma once

#include "CoreMinimal.h"
#include "FlightShipEvents.h"
#include "SKKBPlanetContactTestListener.generated.h"

/**
 * Binds to a ship's OnContact and records what arrives: the planet contact wiring spec's listener (and the PIE specs'
 * after it). Root it with AddToRoot for the test and unroot it afterwards.
 *
 * OnContactHook runs inside every HandleContact call, after the contact is recorded: it is how a test makes the ship
 * reset or teleport while the ship is still delivering a batch of contacts.
 */
UCLASS()
class USKKBPlanetContactTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void HandleContact(const FFlightContactEvent& Contact)
	{
		++ContactCount;
		LastContact = Contact;
		if (OnContactHook)
		{
			// A copy: the hook may clear or replace itself while it runs.
			const TFunction<void(const FFlightContactEvent&)> Hook = OnContactHook;
			Hook(Contact);
		}
	}

	int32 ContactCount = 0;
	FFlightContactEvent LastContact;

	/** Not a UPROPERTY: a plain callable, called from HandleContact. */
	TFunction<void(const FFlightContactEvent&)> OnContactHook;
};
