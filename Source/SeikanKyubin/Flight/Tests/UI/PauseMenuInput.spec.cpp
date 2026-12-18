#include "Misc/AutomationTest.h"
#include "Flight/UI/PauseMenuInput.h"
#include "InputCoreTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPauseMenuInputSpec, "SKKB.Flight.UI.PauseMenuInput",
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

	It("swallows a confirm for 0.3 s after it opens, and every repeat", [this]()
	{
		PauseMenuInput::FOpenGuard Guard;
		TestFalse(TEXT("inactive before it opens"), Guard.IsActive(100.0));
		Guard.Start(100.0);
		TestTrue(TEXT("active at once"), Guard.SwallowsAccept(100.0, false));
		TestTrue(TEXT("active within 0.3 s"), Guard.SwallowsAccept(100.29, false));
		TestFalse(TEXT("over after 0.3 s"), Guard.SwallowsAccept(100.31, false));
		TestTrue(TEXT("a repeat is swallowed after it"), Guard.SwallowsAccept(105.0, true));
		Guard.Start(200.0);
		TestTrue(TEXT("opening again restarts it"), Guard.IsActive(200.1));
	});
}

#endif
