#include "Misc/AutomationTest.h"
#include "Flight/Input/InputDeviceTracker.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FInputDeviceTrackerSpec, "FCS.Flight.Input.InputDeviceTracker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	void Expect(EBindingDevice From, const FKey& Key, float Amount, EBindingDevice Expected)
	{
		TestTrue(*FString::Printf(TEXT("%s %.2f from %s"), *Key.ToString(), Amount, From == EBindingDevice::Gamepad ? TEXT("gamepad") : TEXT("keyboard/mouse")),
			InputDeviceTracker::Update(From, Key, Amount) == Expected);
	}

END_DEFINE_SPEC(FInputDeviceTrackerSpec)

void FInputDeviceTrackerSpec::Define()
{
	const EBindingDevice KBM = EBindingDevice::KeyboardMouse;
	const EBindingDevice Pad = EBindingDevice::Gamepad;

	It("switches to the gamepad on a button or a real stick push", [this, KBM, Pad]()
	{
		Expect(KBM, EKeys::Gamepad_FaceButton_Bottom, 1.f, Pad);
		Expect(KBM, EKeys::Gamepad_RightTrigger, 1.f, Pad);
		Expect(KBM, EKeys::Gamepad_LeftX, 0.1f, KBM);   // a resting stick's noise
		Expect(KBM, EKeys::Gamepad_LeftX, 0.3f, Pad);
		Expect(KBM, EKeys::Gamepad_LeftY, -0.3f, Pad);
		Expect(KBM, EKeys::Gamepad_RightTriggerAxis, 0.5f, Pad);
	});

	It("switches to keyboard/mouse on a key, a click or a real mouse move", [this, KBM, Pad]()
	{
		Expect(Pad, EKeys::W, 1.f, KBM);
		Expect(Pad, EKeys::LeftMouseButton, 1.f, KBM);
		Expect(Pad, EKeys::MouseX, 1.5f, Pad);          // a nudged desk
		Expect(Pad, EKeys::MouseY, -5.f, KBM);
		Expect(Pad, EKeys::MouseWheelAxis, 1.f, Pad);   // wheel ticks are below the threshold
	});

	It("ignores invalid, touch and gesture input", [this, Pad]()
	{
		Expect(Pad, EKeys::Invalid, 1.f, Pad);
		Expect(Pad, EKeys::TouchKeys[0], 1.f, Pad);
		Expect(Pad, EKeys::Gesture_Pinch, 1.f, Pad);
	});
}

#endif
