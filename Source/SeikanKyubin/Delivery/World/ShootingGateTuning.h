#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "Kismet/KismetMathLibrary.h"
#include "ShootingGateTuning.generated.h"

/** Which way the ship model rolls about its nose after a crossing along the axis. */
UENUM(BlueprintType)
enum class EGateRollDirection : uint8
{
	Right,
	Left
};

/** The numbers of a shooting gate. The default has no effect: IsDataValid rejects an asset left at it. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UShootingGateTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The radius of the flat disc a ship must cross, in cm; the ring mesh is scaled to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate", meta=(ClampMin="0"))
	float OpeningRadiusCm = 0.f;

	/** The snap field's sphere round the gate's centre, in cm. Raising it feels like the gate reaching for ships farther away. 0 = no snap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snap", meta=(ClampMin="0"))
	float FieldRadiusCm = 0.f;

	/** The snap's strength, 0-1, over the depth from the field's edge (0) to the opening radius (1); an empty curve reads the depth itself. Raising the middle feels like a stronger grip farther out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snap")
	FRuntimeFloatCurve PullCurve;

	/** The snap's largest acceleration at full strength, in m/s^2. Raising it feels like a snappier, stiffer approach. 0 = no snap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snap", meta=(ClampMin="0"))
	float MaxPullAccelMs2 = 0.f;

	/** The cap of the sideways pull and the suction speed toward the disc, in m/s. Raising it feels like a stronger grip and a faster draw through the gate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snap", meta=(ClampMin="0"))
	float MaxPullSpeedMs = 0.f;

	/** The snap aims at the predicted offset from the axis divided by this time, in s. Raising it feels gentler and slower to centre; below 0.01 s reads as 0.01 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snap", meta=(ClampMin="0"))
	float CenteringTimeS = 0.f;

	/** How far ahead the snap looks at the ship's sideways speed, in s. Raising it feels like earlier braking and less overshoot past the axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snap", meta=(ClampMin="0"))
	float CenteringLeadS = 0.f;

	/** The push on the nose toward the gate direction, as a share of a full stick push (0-0.95). Raising it feels like the gate straightening the nose harder. 0 = no push. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snap", meta=(ClampMin="0", ClampMax="0.95"))
	float AlignAssist = 0.f;

	/** The nose's angle off the gate direction at which the push is full, in deg. Raising it feels like a gentler push over a wider error. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snap", meta=(ClampMin="0"))
	float AlignFullErrorDeg = 0.f;

	/** The speed added along the crossing direction on every crossing, in m/s. 0 = no boost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boost", meta=(ClampMin="0"))
	float BoostSpeedMs = 0.f;

	/** Full turns the ship model rolls about its nose after a crossing along the axis; the flight does not turn. 0 = no roll. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roll", meta=(ClampMin="0"))
	int32 RollLaps = 0;

	/** Game seconds of the roll; slow motion stretches it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roll", meta=(ClampMin="0"))
	float RollDurationS = 0.f;

	/** The curve of the roll's angle over its duration. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roll")
	TEnumAsByte<EEasingFunc::Type> RollEaseFunc = EEasingFunc::Linear;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roll")
	EGateRollDirection RollDirection = EGateRollDirection::Right;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
