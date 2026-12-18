#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Ship/GateBubble/SKKBGateBubbleLook.h"
#include "CargoShotMotion.generated.h"

class UNiagaraSystem;

/**
 * How cargo a shooting gate launches flies to its planet. Times are game seconds.
 * The defaults have no effect (the cargo lands at once): every tuned value belongs in the asset, and IsDataValid
 * rejects a motion left at them.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UCargoShotMotion : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Flight speed in cm per game second; the flight takes distance / SpeedCmS, clamped to the durations below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float SpeedCmS = 0.f;
	/** The shortest flight, however near the planet is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float MinDurationS = 0.f;
	/** The longest flight, however far the planet is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float MaxDurationS = 0.f;
	/** How far the cargo keeps the ship's forward after launch, as a share of the flight distance; 0 leaves toward the planet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float LaunchStraightRatio = 0.f;
	/** How high the flight path arcs along world Z, as a share of the flight distance (the middle rises 3/8 of it); 0 adds no arc. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float CurveHeightRatio = 0.f;
	/** How sharply cargo taken from a ship speeds up from the ship's speed; 1 flies at a constant speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="1"))
	float LaunchEaseExponent = 1.f;
	/** How much faster than the ship, cm per game second, cargo taken from a ship leaves it; the gate's boost must not overtake it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float LaunchLeadSpeedCmS = 0.f;
	/** Share of the flight over which cargo taken from a ship turns from its rotation on the ship to the flight direction; 0 turns at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0", ClampMax="1"))
	float LaunchTurnShare = 0.f;

	/** Plays once on the ship, where the cargo was, when the cargo leaves it; null plays nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Launch")
	TObjectPtr<UNiagaraSystem> LaunchEffect;
	/** The launch's User.Color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Launch")
	FLinearColor LaunchColor = FLinearColor::White;
	/** The hull rim level on the crossing; it fades over 0.20 s real. 0 disables the rim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Launch", meta=(ClampMin="0"))
	float LaunchHullRim = 0.4f;
	/** The bubble that wraps the ship at the hand-over; both materials null draws nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Launch")
	FSKKBGateBubbleLook Bubble;

	/** Plays on the cargo for the whole flight; null plays nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trail")
	TObjectPtr<UNiagaraSystem> TrailEffect;
	/** The trail's User.Color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trail")
	FLinearColor TrailColor = FLinearColor::White;

	/** Plays on the target planet from launch until the cargo lands (delivered or not, or cancelled); null plays nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Capture")
	TObjectPtr<UNiagaraSystem> CaptureEffect;
	/** The capture's User.Color (the prototype's #ffbf33). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Capture")
	FLinearColor CaptureColor = FLinearColor(1.f, 0.520996f, 0.033105f, 1.f);
	/** Real seconds before arrival over which the shell closes onto the surface; 0 keeps it closed from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Capture", meta=(ClampMin="0", Units="s"))
	float CaptureClosingS = 0.2f;

	/** Plays once at the planet when the cargo lands; null plays nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Impact")
	TObjectPtr<UNiagaraSystem> ImpactEffect;
	/** The impact's User.Color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Impact")
	FLinearColor ImpactColor = FLinearColor::White;
	/** Radius the impact's shell grows to from the planet's surface, cm (its User.Radius); the same for every planet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Impact", meta=(ClampMin="0", Units="cm"))
	float ImpactRadiusCm = 0.f;

	/** clamp(DistanceCm / SpeedCmS, MinDurationS, MaxDurationS); a speed of 0 counts as instant. */
	float GetFlightDurationS(double DistanceCm) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
