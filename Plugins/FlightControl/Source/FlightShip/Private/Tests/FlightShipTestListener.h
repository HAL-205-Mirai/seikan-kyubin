#pragma once

#include "CoreMinimal.h"
#include "FlightShipEvents.h"
#include "FlightShipPawn.h"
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
		ResetIf(bResetOnContact);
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
		ResetIf(bResetOnAfterburner);
	}

	UFUNCTION()
	void OnDriftChanged(bool bDrifting)
	{
		++DriftCount;
		DriftStates.Add(bDrifting);
		EventOrder.Add(bDrifting ? TEXT("drift on") : TEXT("drift off"));
		ResetIf(bResetOnDriftChanged);
	}

	UFUNCTION()
	void OnDriftBoost(int32 Level)
	{
		++BoostCount;
		LastBoostLevel = Level;
		EventOrder.Add(TEXT("boost"));
		ResetIf(bResetOnBoost);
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

	/** Times OnDriftChanged fired, and each new state in order. */
	int32 DriftCount = 0;
	TArray<bool> DriftStates;

	/** Times OnDriftBoost fired, and the last charge level it reported. */
	int32 BoostCount = 0;
	int32 LastBoostLevel = 0;

	/** The ship's events in the order they fired: "contact", "reset", "afterburner lit" or "afterburner out",
	 *  "drift on" or "drift off", or "boost". */
	TArray<FString> EventOrder;

	/** "Reset this ship from the handler of event X": the ship to reset, and the event that triggers it. The setting
	 *  disarms itself when it fires, so the handler resets exactly once however the events continue. */
	TWeakObjectPtr<AFlightShipPawn> ResetTarget;
	bool bResetOnAfterburner = false;
	bool bResetOnDriftChanged = false;
	bool bResetOnBoost = false;
	bool bResetOnContact = false;

private:
	void ResetIf(bool bReset)
	{
		if (bReset)
		{
			bResetOnAfterburner = false;
			bResetOnDriftChanged = false;
			bResetOnBoost = false;
			bResetOnContact = false;
			if (AFlightShipPawn* Target = ResetTarget.Get())
			{
				Target->ResetTo(Target->GetActorTransform());
			}
		}
	}
};
