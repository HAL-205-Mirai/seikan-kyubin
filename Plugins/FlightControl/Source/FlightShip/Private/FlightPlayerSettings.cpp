#include "FlightPlayerSettings.h"

#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "UObject/WeakObjectPtr.h"

namespace
{
	/** Bounds of the mouse sensitivity multiplier (the tuning's value is 1). */
	constexpr float MinMouseSensitivityScale = 0.1f;
	constexpr float MaxMouseSensitivityScale = 10.f;
	/** Bounds of the left stick exponent multiplier (the tuning's value is 1). */
	constexpr float MinSteerExponentScale = 0.1f;
	constexpr float MaxSteerExponentScale = 10.f;
}

/**
 * Feeds Slate's key, axis and mouse events to the device tracking. One processor sees the player's input whatever the
 * game's input setup, and passes every event on untouched.
 */
class FFlightInputProcessor : public IInputProcessor
{
public:
	explicit FFlightInputProcessor(UFlightPlayerSettings& InSettings)
		: Settings(&InSettings)
	{
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
	}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		Report(InKeyEvent.GetKey(), 1.f);
		return false;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		Report(InKeyEvent.GetKey(), 1.f);
		return false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		Report(InAnalogInputEvent.GetKey(), InAnalogInputEvent.GetAnalogValue());
		return false;
	}

	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		// One event carries both deltas; the larger one decides, so a mostly vertical move still counts.
		const FVector2f Delta = MouseEvent.GetCursorDelta();
		Report(FMath::Abs(Delta.X) >= FMath::Abs(Delta.Y) ? EKeys::MouseX : EKeys::MouseY, FMath::Max(FMath::Abs(Delta.X), FMath::Abs(Delta.Y)));
		return false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		Report(MouseEvent.GetEffectingButton(), 1.f);
		return false;
	}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		Report(MouseEvent.GetEffectingButton(), 1.f);
		return false;
	}

private:
	void Report(const FKey& Key, float Amount)
	{
		if (UFlightPlayerSettings* SettingsObject = Settings.Get())
		{
			SettingsObject->ReportInput(Key, Amount);
		}
	}

	TWeakObjectPtr<UFlightPlayerSettings> Settings;
};

void UFlightPlayerSettings::SetInvertPitch(bool bInvert)
{
	bInvertPitch = bInvert;
}

void UFlightPlayerSettings::SetInvertFreeLook(bool bInvert)
{
	bInvertFreeLook = bInvert;
}

void UFlightPlayerSettings::SetMouseSensitivityScale(float Scale)
{
	MouseSensitivityScale = FMath::Clamp(Scale, MinMouseSensitivityScale, MaxMouseSensitivityScale);
}

void UFlightPlayerSettings::SetSteerExponentScale(float Scale)
{
	SteerExponentScale = FMath::Clamp(Scale, MinSteerExponentScale, MaxSteerExponentScale);
}

void UFlightPlayerSettings::ApplyTo(FFlightControlParams& C) const
{
	C.SteerExponentScale *= SteerExponentScale;
	C.bInvertPitch = C.bInvertPitch != bInvertPitch;
	C.bInvertFreeLookPitch = C.bInvertFreeLookPitch != bInvertFreeLook;
	C.FreeLookSensitivity *= MouseSensitivityScale;
}

void UFlightPlayerSettings::ReportInput(const FKey& Key, float Amount)
{
	ActiveDevice = FlightInputDevice::Update(ActiveDevice, Key, Amount);
}

void UFlightPlayerSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// Slate drives the tracking; a headless server has no Slate application and no device to track.
	if (!FSlateApplication::IsInitialized() || InputProcessor.IsValid())
	{
		return;
	}
	TSharedPtr<FFlightInputProcessor> Processor = MakeShared<FFlightInputProcessor>(*this);
	if (FSlateApplication::Get().RegisterInputPreProcessor(Processor))
	{
		InputProcessor = Processor;
	}
}

void UFlightPlayerSettings::Deinitialize()
{
	if (InputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}
	InputProcessor.Reset();
	Super::Deinitialize();
}
