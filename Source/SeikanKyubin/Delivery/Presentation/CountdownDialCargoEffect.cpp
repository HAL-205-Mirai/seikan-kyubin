#include "Delivery/Presentation/CountdownDialCargoEffect.h"

#include "Delivery/Orders/TimeLimitRule.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"

namespace
{
	constexpr float PulseFloor = 0.60f;
	constexpr float PulseDepth = 0.40f;
	constexpr float PeakLuminance = 0.64f;
	constexpr float FailedBreathPeriodS = 2.f;

	const FCountdownWarningBand* BandInForce(const TArray<FCountdownWarningBand>& Bands, int32 Digits)
	{
		const FCountdownWarningBand* Found = nullptr;
		for (const FCountdownWarningBand& Band : Bands)
		{
			if (Band.FromSeconds >= Digits && (!Found || Band.FromSeconds < Found->FromSeconds))
			{
				Found = &Band;
			}
		}
		return Found;
	}

	float PulsePower(const FCountdownWarningBand& Band, const CountdownDial::FInput& In)
	{
		const float Luminance = 0.2126f * Band.Colour.R + 0.7152f * Band.Colour.G + 0.0722f * Band.Colour.B;
		const float Peak = Luminance > KINDA_SMALL_NUMBER ? PeakLuminance / Luminance : 1.f;
		if (Band.PeriodSeconds <= 0.f)
		{
			return Peak;
		}
		const float Phase = (FMath::Min(Band.FromSeconds, In.LimitSeconds) - In.TimeLeftS) / Band.PeriodSeconds;
		return Peak * (PulseFloor + PulseDepth * FMath::Cos(UE_TWO_PI * Phase));
	}

	FLinearColor Scaled(const FLinearColor& Colour, float Power)
	{
		return FLinearColor(Colour.R * Power, Colour.G * Power, Colour.B * Power, 1.f);
	}
}

CountdownDial::FDisplay CountdownDial::Evaluate(const FInput& In, const UCountdownDialCargoEffect& Look)
{
	FDisplay Display;
	FLinearColor Colour = Look.RunningColour;
	float Power = 1.f;
	float Lamp = 1.f;

	if (In.bFailed)
	{
		const float Age = In.FailedForS;
		const float BreathPhase = FMath::Fmod(FMath::Max(0.f, Age - 0.5f), FailedBreathPeriodS);
		const float Breath = 0.5f - 0.5f * FMath::Cos(PI * BreathPhase);
		Display.Digits = 0;
		Display.Drain01 = FMath::SmoothStep(0.1f, 0.4f, Age);
		Display.Expired01 = 1.f;
		Colour = Look.FailedColour;
		Power = 1.f + 1.8f * (1.f - FMath::SmoothStep(0.f, 0.1f, Age)) + 1.05f * Breath;
		Lamp = 1.f - Display.Drain01 + 0.31f * Breath;
	}
	else if (In.bArming)
	{
		Display.Digits = FMath::CeilToInt(In.LimitSeconds);
		Colour = Look.ReadyColour;
	}
	else
	{
		Display.Digits = FMath::Max(0, FMath::CeilToInt(In.TimeLeftS));
		if (const FCountdownWarningBand* Band = BandInForce(Look.WarningBands, Display.Digits))
		{
			Colour = Band->Colour;
			Power = Lamp = PulsePower(*Band, In);
		}
	}

	Display.DialColour = Scaled(Colour, Power);
	Display.LightColour = Scaled(Colour, Lamp);
	Display.DigitLight = Display.Digits == 0 ? 0.86f : 1.3f;
	return Display;
}

void UCountdownDialCargoEffect::Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule)
{
	Super::Begin(InBody, InRule);
	FailedForS = 0.f;
	WrittenDigits = INDEX_NONE;
	ExpiredChild = nullptr;
	DialMaterial = MakeSlotMaterial(DialSlot);
	LightMaterial = MakeSlotMaterial(LightSlot);
	if (const UTimeLimitRule* TimeLimit = Cast<UTimeLimitRule>(Rule))
	{
		Show(*TimeLimit);
	}
}

void UCountdownDialCargoEffect::Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame)
{
	Super::Advance(DeltaS, Frame);
	const UTimeLimitRule* TimeLimit = Cast<UTimeLimitRule>(Rule);
	if (!TimeLimit)
	{
		return;
	}
	if (TimeLimit->HasFailed())
	{
		FailedForS += DeltaS;
		if (!IsValid(ExpiredChild))
		{
			ExpiredChild = AddNiagara(Expired, false);
			if (IsValid(ExpiredChild))
			{
				ExpiredChild->SetVariableLinearColor(CountdownDialFxParams::ExpiredColour, FailedColour);
				ExpiredChild->Activate(true);
			}
		}
	}
	Show(*TimeLimit);
}

void UCountdownDialCargoEffect::Show(const UTimeLimitRule& TimeLimit)
{
	Display = CountdownDial::Evaluate({ TimeLimit.IsArming(), TimeLimit.HasFailed(), TimeLimit.LimitSeconds, TimeLimit.GetTimeLeftS(), FailedForS }, *this);
	if (IsValid(DialMaterial))
	{
		if (Display.Digits != WrittenDigits)
		{
			WrittenDigits = Display.Digits;
			DialMaterial->SetScalarParameterValue(CountdownDialFxParams::Digits, Display.Digits);
		}
		DialMaterial->SetVectorParameterValue(CountdownDialFxParams::DialColour, Display.DialColour);
		DialMaterial->SetScalarParameterValue(CountdownDialFxParams::DigitLight, Display.DigitLight);
		DialMaterial->SetScalarParameterValue(CountdownDialFxParams::Drain01, Display.Drain01);
		DialMaterial->SetScalarParameterValue(CountdownDialFxParams::Expired01, Display.Expired01);
	}
	if (IsValid(LightMaterial))
	{
		LightMaterial->SetVectorParameterValue(CountdownDialFxParams::LightColour, Display.LightColour);
	}
}
