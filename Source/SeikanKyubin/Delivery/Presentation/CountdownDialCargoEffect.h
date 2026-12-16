#pragma once

#include "CoreMinimal.h"
#include "Delivery/Presentation/CarriedCargoEffect.h"
#include "CountdownDialCargoEffect.generated.h"

class UCountdownDialCargoEffect;
class UTimeLimitRule;

/** The material parameters the dial and lamp materials expose. A name the material lacks does nothing. */
namespace CountdownDialFxParams
{
	/** Dial scalar: the whole seconds left. */
	inline const FName Digits(TEXT("Digits"));
	/** Dial vector: the dial colour times its power. */
	inline const FName DialColour(TEXT("DialColour"));
	/** Dial scalar: brightness of the digits. */
	inline const FName DigitLight(TEXT("DigitLight"));
	/** Dial scalar in [0, 1]: how far the dial has powered down after the failure. */
	inline const FName Drain01(TEXT("Drain01"));
	/** Dial scalar: 1 once the time ran out. */
	inline const FName Expired01(TEXT("Expired01"));
	/** Lamp vector: the lamp colour times its power. */
	inline const FName LightColour(TEXT("LightColour"));
	/** Expired system, linear colour: the failed colour. */
	inline const FName ExpiredColour(TEXT("User.Colour"));
}

/** From FromSeconds left the dial and lamp take Colour and pulse once per PeriodSeconds. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FCountdownWarningBand
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0, Units = "s"))
	float FromSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (sRGB = "true"))
	FLinearColor Colour = FLinearColor::White;

	/** 0 gives a steady lamp. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0, Units = "s"))
	float PeriodSeconds = 1.f;
};

namespace CountdownDial
{
	struct FInput
	{
		bool bArming = false;
		bool bFailed = false;
		float LimitSeconds = 0.f;
		float TimeLeftS = 0.f;
		/** Seconds since the failure was first seen; 0 before. */
		float FailedForS = 0.f;
	};

	struct FDisplay
	{
		int32 Digits = 0;
		FLinearColor DialColour = FLinearColor::Black;
		FLinearColor LightColour = FLinearColor::Black;
		float DigitLight = 1.3f;
		float Drain01 = 0.f;
		float Expired01 = 0.f;
	};

	/** What the dial and lamp show: whole seconds, a colour and a power that follow the warning bands, then the power-down after the failure. */
	SEIKANKYUBIN_API FDisplay Evaluate(const FInput& In, const UCountdownDialCargoEffect& Look);
}

/** 特急便: a dial on the box shows the whole seconds left and a lamp beside it; both change colour and pulse as the time runs out, and power down after the failure. */
UCLASS(meta = (DisplayName = "Countdown Dial"))
class SEIKANKYUBIN_API UCountdownDialCargoEffect : public UCarriedCargoEffect
{
	GENERATED_BODY()

public:
	virtual void Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule) override;
	virtual void Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame) override;

	const CountdownDial::FDisplay& GetDisplay() const { return Display; }

	/** The body's material slot of the dial. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	FName DialSlot = TEXT("M_SC_E9_Countdown");

	/** The body's material slot of the lamp. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	FName LightSlot = TEXT("M_SC_E9_Light");

	/** While the countdown has not started. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (sRGB = "true"))
	FLinearColor ReadyColour = FLinearColor::FromSRGBColor(FColor(0x48, 0xF5, 0x8B));

	/** While counting, above every warning band. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (sRGB = "true"))
	FLinearColor RunningColour = FLinearColor::FromSRGBColor(FColor(0xFF, 0xD3, 0x29));

	/** After the time ran out. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (sRGB = "true"))
	FLinearColor FailedColour = FLinearColor::FromSRGBColor(FColor(0xFF, 0x23, 0x18));

	/** The band in force is the one with the smallest FromSeconds that is at least the shown digits; the order does not matter. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TArray<FCountdownWarningBand> WarningBands = {
		{ 15.f, FLinearColor::FromSRGBColor(FColor(0xFF, 0x88, 0x0E)), 2.f },
		{ 10.f, FLinearColor::FromSRGBColor(FColor(0xFF, 0x49, 0x12)), 1.f },
		{ 5.f, FLinearColor::FromSRGBColor(FColor(0xFF, 0x19, 0x10)), 0.5f },
	};

	/** Played once on the box when the time runs out. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UNiagaraSystem> Expired;

private:
	void Show(const UTimeLimitRule& TimeLimit);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DialMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LightMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> ExpiredChild;

	CountdownDial::FDisplay Display;
	float FailedForS = 0.f;
	int32 WrittenDigits = INDEX_NONE;
};
