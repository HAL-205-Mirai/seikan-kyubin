#include "Misc/AutomationTest.h"
#include "Flight/UI/PauseMenuInput.h"
#include "InputCoreTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPauseMenuInputSpec, "FCS.Flight.UI.PauseMenuInput",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FPauseMenuInputSpec)

void FPauseMenuInputSpec::Define()
{
	It("closes on Esc, P, gamepad Menu and gamepad B only", [this]()
	{
		TestTrue(TEXT("Esc"), PauseMenuInput::IsCloseKey(EKeys::Escape));
		TestTrue(TEXT("P"), PauseMenuInput::IsCloseKey(EKeys::P));
		TestTrue(TEXT("Menu"), PauseMenuInput::IsCloseKey(EKeys::Gamepad_Special_Right));
		TestTrue(TEXT("B"), PauseMenuInput::IsCloseKey(EKeys::Gamepad_FaceButton_Right));
		TestFalse(TEXT("A presses buttons"), PauseMenuInput::IsCloseKey(EKeys::Gamepad_FaceButton_Bottom));
		TestFalse(TEXT("W"), PauseMenuInput::IsCloseKey(EKeys::W));
		TestFalse(TEXT("Space"), PauseMenuInput::IsCloseKey(EKeys::SpaceBar));
	});

	It("closes on the release of a close key it saw pressed, ignoring repeats and the press that opened it", [this]()
	{
		PauseMenuInput::FCloseKeyLatch Latch;
		// The press that opened the menu reaches it only as repeats and a release: neither may close it.
		TestTrue(TEXT("opening repeat swallowed"), Latch.OnKeyDown(EKeys::P, true));
		TestFalse(TEXT("opening release ignored"), Latch.OnKeyUp(EKeys::P));
		// A fresh press closes on release, however long it is held.
		TestTrue(TEXT("press swallowed"), Latch.OnKeyDown(EKeys::Gamepad_Special_Right, false));
		TestTrue(TEXT("held repeat swallowed"), Latch.OnKeyDown(EKeys::Gamepad_Special_Right, true));
		TestFalse(TEXT("another key's release"), Latch.OnKeyUp(EKeys::Escape));
		TestTrue(TEXT("release closes"), Latch.OnKeyUp(EKeys::Gamepad_Special_Right));
		TestFalse(TEXT("only once"), Latch.OnKeyUp(EKeys::Gamepad_Special_Right));
		// Other keys pass through, and reopening forgets a press made before.
		TestFalse(TEXT("W passes"), Latch.OnKeyDown(EKeys::W, false));
		TestTrue(TEXT("B pressed"), Latch.OnKeyDown(EKeys::Gamepad_FaceButton_Right, false));
		Latch.Reset();
		TestFalse(TEXT("forgotten after reset"), Latch.OnKeyUp(EKeys::Gamepad_FaceButton_Right));
	});

	It("binds the next key of the cell's device and swallows its release", [this]()
	{
		PauseMenuInput::FKeyCapture Capture;
		Capture.Begin(TEXT("Jet_Afterburner_KBM"), EBindingDevice::KeyboardMouse);
		TestTrue(TEXT("active"), Capture.IsActive());
		TestTrue(TEXT("gamepad key ignored"), Capture.OnKeyDown(EKeys::Gamepad_FaceButton_Bottom, false).Kind == ECaptureResult::Ignore);
		TestTrue(TEXT("console key reserved"), Capture.OnKeyDown(EKeys::Tilde, false).Kind == ECaptureResult::Reserved);
		TestTrue(TEXT("repeat ignored"), Capture.OnKeyDown(EKeys::F, true).Kind == ECaptureResult::Ignore);
		TestTrue(TEXT("still waiting"), Capture.IsActive());
		const PauseMenuInput::FKeyCapture::FResult Result = Capture.OnKeyDown(EKeys::F, false);
		TestTrue(TEXT("accepted"), Result.Kind == ECaptureResult::Accept);
		TestEqual(TEXT("key"), Result.Key.ToString(), EKeys::F.ToString());
		TestEqual(TEXT("mapping"), Result.Mapping.ToString(), FString(TEXT("Jet_Afterburner_KBM")));
		TestFalse(TEXT("done"), Capture.IsActive());
		TestTrue(TEXT("its release swallowed"), Capture.OnKeyUp(EKeys::F));
		TestFalse(TEXT("only once"), Capture.OnKeyUp(EKeys::F));
	});

	It("cancels on a pause key and swallows its release, so the menu stays open", [this]()
	{
		PauseMenuInput::FKeyCapture Capture;
		Capture.Begin(TEXT("Jet_Afterburner_Pad"), EBindingDevice::Gamepad);
		TestTrue(TEXT("cancelled"), Capture.OnKeyDown(EKeys::Escape, false).Kind == ECaptureResult::Cancel);
		TestFalse(TEXT("done"), Capture.IsActive());
		TestTrue(TEXT("release swallowed"), Capture.OnKeyUp(EKeys::Escape));
	});

	It("binds gamepad B and stores a pulled trigger as its analog axis", [this]()
	{
		PauseMenuInput::FKeyCapture Capture;
		Capture.Begin(TEXT("Jet_Afterburner_Pad"), EBindingDevice::Gamepad);
		TestEqual(TEXT("B"), Capture.OnKeyDown(EKeys::Gamepad_FaceButton_Right, false).Key.ToString(), EKeys::Gamepad_FaceButton_Right.ToString());
		Capture.Begin(TEXT("Jet_ThrottleUp_Pad"), EBindingDevice::Gamepad);
		TestEqual(TEXT("trigger"), Capture.OnKeyDown(EKeys::Gamepad_LeftTrigger, false).Key.ToString(), EKeys::Gamepad_LeftTriggerAxis.ToString());
		TestTrue(TEXT("digital release swallowed"), Capture.OnKeyUp(EKeys::Gamepad_LeftTrigger));
	});

	It("swallows the repeats of the key that ended a capture while it is held", [this]()
	{
		PauseMenuInput::FKeyCapture Capture;
		Capture.Begin(TEXT("Jet_Afterburner_Pad"), EBindingDevice::Gamepad);
		TestTrue(TEXT("A bound"), Capture.OnKeyDown(EKeys::Gamepad_FaceButton_Bottom, false).Kind == ECaptureResult::Accept);
		TestTrue(TEXT("first repeat swallowed"), Capture.IsHeldAfterCapture(EKeys::Gamepad_FaceButton_Bottom, true));
		TestTrue(TEXT("later repeats swallowed"), Capture.IsHeldAfterCapture(EKeys::Gamepad_FaceButton_Bottom, true));
		TestFalse(TEXT("other keys pass"), Capture.IsHeldAfterCapture(EKeys::Gamepad_DPad_Down, true));
		TestFalse(TEXT("a fresh press passes"), Capture.IsHeldAfterCapture(EKeys::Gamepad_FaceButton_Bottom, false));
		TestFalse(TEXT("and ends the hold"), Capture.IsHeldAfterCapture(EKeys::Gamepad_FaceButton_Bottom, true));
		Capture.Begin(TEXT("Jet_Afterburner_KBM"), EBindingDevice::KeyboardMouse);
		Capture.OnKeyDown(EKeys::F, false);
		TestTrue(TEXT("released"), Capture.OnKeyUp(EKeys::F));
		TestFalse(TEXT("nothing held after the release"), Capture.IsHeldAfterCapture(EKeys::F, true));
	});

	It("ignores clicks for a moment after a capture ends on a mouse button", [this]()
	{
		PauseMenuInput::FClickGuard Guard;
		TestTrue(TEXT("clicks allowed at first"), Guard.Allows(10.0));
		Guard.Block(10.0);
		TestFalse(TEXT("the double-click's second press"), Guard.Allows(10.3));
		TestTrue(TEXT("after the double-click window"), Guard.Allows(10.0 + PauseMenuInput::FClickGuard::Seconds + 0.01));
	});

	It("does nothing while idle", [this]()
	{
		PauseMenuInput::FKeyCapture Capture;
		TestTrue(TEXT("idle press"), Capture.OnKeyDown(EKeys::W, false).Kind == ECaptureResult::Ignore);
		TestFalse(TEXT("idle release"), Capture.OnKeyUp(EKeys::W));
		Capture.Begin(TEXT("Jet_Afterburner_KBM"), EBindingDevice::KeyboardMouse);
		Capture.Reset();
		TestFalse(TEXT("reset"), Capture.IsActive());
	});
}

#endif
