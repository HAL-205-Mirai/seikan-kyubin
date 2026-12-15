#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Kismet/KismetMathLibrary.h"
#include "SpinHandoverMotion.generated.h"

class UNiagaraSystem;

/** Which way the cargo moves between the ship and the planet's surface. */
UENUM(BlueprintType)
enum class ECargoTravel : uint8
{
	ToSurface,
	FromSurface
};

/**
 * A cargo handover: the ship model first winds up WindUpDeg away from the planet (with bWindUp), then spins forward to 360 degrees about
 * the axis that turns its up toward the planet (roll and pitch, never yaw). The cargo leaves or arrives on the forward
 * swing at the trigger angle: where the model's up faces the planet, less ReleaseLeadDeg, not before the wind-up's end.
 * Times are real seconds. The defaults have no effect: every tuned value belongs in the asset, and IsDataValid rejects one
 * left at them, except the Effect category, whose empty fields play nothing; a hull rim strength needs HullRimFadeS.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USpinHandoverMotion : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Whether the model winds up before the forward swing; switched off, the three wind-up values are kept but not used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spin")
	bool bWindUp = false;
	/** Degrees the model first turns the opposite way, away from the planet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spin", meta=(EditCondition="bWindUp", ClampMin="0", ClampMax="180"))
	float WindUpDeg = 0.f;
	/** Real seconds of the wind-up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spin", meta=(EditCondition="bWindUp", ClampMin="0"))
	float WindUpDurationS = 0.f;
	/** The curve of the wind-up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spin", meta=(EditCondition="bWindUp"))
	TEnumAsByte<EEasingFunc::Type> WindUpEaseFunc = EEasingFunc::Linear;
	/** Real seconds for the forward swing from the wound-up angle to 360 degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spin", meta=(ClampMin="0"))
	float SpinDurationS = 0.f;
	/** The curve of the forward swing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spin")
	TEnumAsByte<EEasingFunc::Type> SpinEaseFunc = EEasingFunc::Linear;
	/** Degrees before the cargo faces the planet at which it starts to move; 90 releases it when its motion points at the planet, like a throw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spin", meta=(ClampMin="0", ClampMax="180"))
	float ReleaseLeadDeg = 0.f;
	/** Whether the cargo leaves the ship for the surface or comes up from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo")
	ECargoTravel CargoTravel = ECargoTravel::ToSurface;
	/** Real seconds for the cargo to travel between the ship and the surface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo", meta=(ClampMin="0"))
	float CargoTravelDurationS = 0.f;
	/** The curve of the cargo's travel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo")
	TEnumAsByte<EEasingFunc::Type> CargoTravelEaseFunc = EEasingFunc::Linear;

	/** Plays around the ship from the start of the spin, turned to the spin's plane. Empty plays nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	TObjectPtr<UNiagaraSystem> SpinEffect;
	/** Plays where the cargo leaves: the surface (FromSurface) or the ship (ToSurface). Empty plays nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	TObjectPtr<UNiagaraSystem> CargoLeftEffect;
	/** Plays where the cargo lands: the ship (FromSurface) or the surface (ToSurface). Empty plays nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	TObjectPtr<UNiagaraSystem> CargoArrivedEffect;
	/** The least |ring plane normal . direction to the camera|: the ring turns toward the camera until it faces it this much. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", meta=(ClampMin="0", ClampMax="1"))
	float RingMinFacing = 0.f;
	/** The hull rim's strength when the cargo leaves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", meta=(ClampMin="0"))
	float HullRimOnCargoLeft = 0.f;
	/** The hull rim's strength when the cargo arrives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", meta=(ClampMin="0"))
	float HullRimOnCargoArrived = 0.f;
	/** Real seconds the hull rim takes to fade out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", meta=(ClampMin="0"))
	float HullRimFadeS = 0.f;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
