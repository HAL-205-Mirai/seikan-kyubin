#pragma once

#include "CoreMinimal.h"
#include "ShipControlMode.generated.h"

/**
 * Which control law the ship flies. The Outer Wilds mode came first, so its reflected names say Ship or nothing
 * instead.
 */
UENUM(BlueprintType)
enum class EShipControlMode : uint8
{
	/** Newtonian six-direction thrust (the original mode). */
	OuterWilds UMETA(DisplayName = "Outer Wilds"),
	/** FCS_Jet key layout with a Battlefield 6-style energy model. */
	Jet UMETA(DisplayName = "Jet"),
	/** Left stick drives and turns flat, right stick aims the nose, wings held level; the Jet energy model. */
	Drive UMETA(DisplayName = "Drive"),
};

/** True for the modes flown on the Jet energy model, throttle and chase camera (Jet and Drive). */
inline bool UsesJetEnergyModel(EShipControlMode Mode)
{
	return Mode != EShipControlMode::OuterWilds;
}
