#pragma once

#include "CoreMinimal.h"
#include "Misc/EnumClassFlags.h"
#include "FlightShipEvents.generated.h"

class AActor;
class UPrimitiveComponent;

/** Which flight inputs a gameplay block silences. */
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EFlightInputMask : uint8
{
	None = 0 UMETA(Hidden),
	Pitch = 1 << 0,
	Turn = 1 << 1,
	Throttle = 1 << 2,
	Afterburner = 1 << 3,
	AutoLevel = 1 << 4,
	/** The free-look button, the mouse look and the right stick. */
	FreeLook = 1 << 5,
	/** The handbrake button. */
	Handbrake = 1 << 6,
};
ENUM_CLASS_FLAGS(EFlightInputMask);

/** One hit on the body, as the physics reported it. */
USTRUCT(BlueprintType)
struct FLIGHTSHIP_API FFlightContactEvent
{
	GENERATED_BODY()
	/** Approach speed along the contact normal, m/s (FlightContact::ImpactSpeedMs). */
	UPROPERTY(BlueprintReadOnly, Category = "Flight") float ImpactSpeedMs = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Flight") FVector ImpactPoint = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Flight") FVector ImpactNormal = FVector::ZeroVector;
	/** The hit's normal impulse, kg·cm/s, as UPrimitiveComponent::OnComponentHit gives it. */
	UPROPERTY(BlueprintReadOnly, Category = "Flight") FVector NormalImpulse = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Flight") TObjectPtr<AActor> OtherActor;
	UPROPERTY(BlueprintReadOnly, Category = "Flight") TObjectPtr<UPrimitiveComponent> OtherComponent;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFlightContactSignature, const FFlightContactEvent&, Contact);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFlightResetSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFlightAfterburnerSignature, bool, bLit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFlightDriftSignature, bool, bDrifting);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFlightDriftBoostSignature, float, Charge);

/** AFlightShipPawn::OnBeforeCommand: native only (no Blueprint binding), called with the Tick's delta time in seconds. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFlightBeforeCommandDelegate, float /*DeltaSeconds*/);
