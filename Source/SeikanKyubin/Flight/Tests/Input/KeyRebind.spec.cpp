#include "Misc/AutomationTest.h"
#include "Flight/Input/KeyRebind.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace KeyRebindSpec
{
	struct FChange { const TCHAR* Mapping; FKey Key; };
}

BEGIN_DEFINE_SPEC(FKeyRebindSpec, "FCS.Flight.Input.KeyRebind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TMap<FName, FKey> Defaults;

	void ExpectCapture(const FKey& Key, EBindingDevice Device, ECaptureResult Expected)
	{
		TestTrue(*FString::Printf(TEXT("%s on a %s cell"), *Key.ToString(), Device == EBindingDevice::Gamepad ? TEXT("gamepad") : TEXT("keyboard/mouse")),
			KeyRebind::ClassifyCapture(Key, Device) == Expected);
	}

	void ExpectPlan(const TCHAR* What, const FRebindPlan& Plan, ERebindOutcome Outcome, const TArray<KeyRebindSpec::FChange>& Changes, const TCHAR* SwappedWith = TEXT("None"))
	{
		TestTrue(*FString::Printf(TEXT("%s outcome"), What), Plan.Outcome == Outcome);
		TestEqual(*FString::Printf(TEXT("%s swapped with"), What), Plan.SwappedWith.ToString(), FString(SwappedWith));
		if (!TestEqual(*FString::Printf(TEXT("%s change count"), What), Plan.Changes.Num(), Changes.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < Changes.Num(); ++Index)
		{
			TestEqual(*FString::Printf(TEXT("%s change %d mapping"), What, Index), Plan.Changes[Index].Key.ToString(), FString(Changes[Index].Mapping));
			TestEqual(*FString::Printf(TEXT("%s change %d key"), What, Index), Plan.Changes[Index].Value.ToString(), Changes[Index].Key.ToString());
		}
	}

END_DEFINE_SPEC(FKeyRebindSpec)

void FKeyRebindSpec::Define()
{
	BeforeEach([this]()
	{
		Defaults = BindingCatalog::DefaultKeys();
	});

	It("tells the devices apart", [this]()
	{
		TestTrue(TEXT("W"), KeyRebind::DeviceOf(EKeys::W) == EBindingDevice::KeyboardMouse);
		TestTrue(TEXT("RMB"), KeyRebind::DeviceOf(EKeys::RightMouseButton) == EBindingDevice::KeyboardMouse);
		TestTrue(TEXT("A"), KeyRebind::DeviceOf(EKeys::Gamepad_FaceButton_Bottom) == EBindingDevice::Gamepad);
		TestTrue(TEXT("RT"), KeyRebind::DeviceOf(EKeys::Gamepad_RightTriggerAxis) == EBindingDevice::Gamepad);
	});

	It("reserves the pause keys and the console key", [this]()
	{
		for (const FKey& Key : { EKeys::Escape, EKeys::P, EKeys::Tilde, EKeys::Gamepad_Special_Right })
		{
			TestTrue(*Key.ToString(), KeyRebind::IsReservedKey(Key));
		}
		for (const FKey& Key : { EKeys::W, EKeys::Gamepad_Special_Left, EKeys::Gamepad_FaceButton_Right })
		{
			TestFalse(*Key.ToString(), KeyRebind::IsReservedKey(Key));
		}
		TestTrue(TEXT("Esc cancels"), KeyRebind::IsCancelKey(EKeys::Escape));
		TestTrue(TEXT("P cancels"), KeyRebind::IsCancelKey(EKeys::P));
		TestTrue(TEXT("Menu cancels"), KeyRebind::IsCancelKey(EKeys::Gamepad_Special_Right));
		TestFalse(TEXT("console key only reserved"), KeyRebind::IsCancelKey(EKeys::Tilde));
		for (const FBindingEntry& Entry : BindingCatalog::Entries())
		{
			TestFalse(*FString::Printf(TEXT("%s default is not reserved"), *Entry.Name.ToString()), KeyRebind::IsReservedKey(Entry.DefaultKey));
		}
	});

	It("stores a pulled trigger as its analog axis", [this]()
	{
		TestEqual(TEXT("left"), KeyRebind::NormalizeCapturedKey(EKeys::Gamepad_LeftTrigger).ToString(), EKeys::Gamepad_LeftTriggerAxis.ToString());
		TestEqual(TEXT("right"), KeyRebind::NormalizeCapturedKey(EKeys::Gamepad_RightTrigger).ToString(), EKeys::Gamepad_RightTriggerAxis.ToString());
		TestEqual(TEXT("other keys"), KeyRebind::NormalizeCapturedKey(EKeys::W).ToString(), EKeys::W.ToString());
	});

	It("takes keyboard keys and mouse buttons on a keyboard/mouse cell", [this]()
	{
		const EBindingDevice KBM = EBindingDevice::KeyboardMouse;
		for (const FKey& Key : { EKeys::W, EKeys::F, EKeys::SpaceBar, EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::ThumbMouseButton })
		{
			ExpectCapture(Key, KBM, ECaptureResult::Accept);
		}
		for (const FKey& Key : { EKeys::MouseScrollUp, EKeys::MouseX, EKeys::Mouse2D, EKeys::MouseWheelAxis, EKeys::Gamepad_FaceButton_Bottom, EKeys::Invalid })
		{
			ExpectCapture(Key, KBM, ECaptureResult::Ignore);
		}
		ExpectCapture(EKeys::Escape, KBM, ECaptureResult::Cancel);
		ExpectCapture(EKeys::P, KBM, ECaptureResult::Cancel);
		ExpectCapture(EKeys::Gamepad_Special_Right, KBM, ECaptureResult::Cancel);
		ExpectCapture(EKeys::Tilde, KBM, ECaptureResult::Reserved);
	});

	It("takes buttons, triggers, the d-pad and stick clicks on a gamepad cell", [this]()
	{
		const EBindingDevice Pad = EBindingDevice::Gamepad;
		for (const FKey& Key : { EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_LeftShoulder,
				 EKeys::Gamepad_RightTrigger, EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTriggerAxis, EKeys::Gamepad_DPad_Up,
				 EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_Special_Left })
		{
			ExpectCapture(Key, Pad, ECaptureResult::Accept);
		}
		for (const FKey& Key : { EKeys::Gamepad_LeftStick_Up, EKeys::Gamepad_LeftX, EKeys::Gamepad_Left2D, EKeys::W, EKeys::LeftMouseButton })
		{
			ExpectCapture(Key, Pad, ECaptureResult::Ignore);
		}
		ExpectCapture(EKeys::Gamepad_Special_Right, Pad, ECaptureResult::Cancel);
		ExpectCapture(EKeys::Escape, Pad, ECaptureResult::Cancel);
	});

	It("assigns a free key", [this]()
	{
		ExpectPlan(TEXT("F"), KeyRebind::PlanRebind(TEXT("Jet_Afterburner_KBM"), EKeys::F, Defaults), ERebindOutcome::Assigned,
			{ { TEXT("Jet_Afterburner_KBM"), EKeys::F } });
	});

	It("swaps with the mapping of the same mode and device that had the key", [this]()
	{
		ExpectPlan(TEXT("E"), KeyRebind::PlanRebind(TEXT("Jet_Afterburner_KBM"), EKeys::E, Defaults), ERebindOutcome::Swapped,
			{ { TEXT("Jet_Afterburner_KBM"), EKeys::E }, { TEXT("Jet_YawRight_KBM"), EKeys::LeftAlt } }, TEXT("Jet_YawRight_KBM"));
		ExpectPlan(TEXT("Y"), KeyRebind::PlanRebind(TEXT("Jet_Afterburner_Pad"), EKeys::Gamepad_FaceButton_Top, Defaults), ERebindOutcome::Swapped,
			{ { TEXT("Jet_Afterburner_Pad"), EKeys::Gamepad_FaceButton_Top }, { TEXT("Jet_AutoLevel_Pad"), EKeys::Gamepad_FaceButton_Bottom } }, TEXT("Jet_AutoLevel_Pad"));
	});

	It("does not swap across modes", [this]()
	{
		// E is a Jet key only, so the Outer Wilds mappings take it without touching Jet; Q is bound to nothing.
		ExpectPlan(TEXT("E"), KeyRebind::PlanRebind(TEXT("OW_Up_KBM"), EKeys::E, Defaults), ERebindOutcome::Assigned, { { TEXT("OW_Up_KBM"), EKeys::E } });
		ExpectPlan(TEXT("Q"), KeyRebind::PlanRebind(TEXT("OW_AutoLevel_KBM"), EKeys::Q, Defaults), ERebindOutcome::Assigned, { { TEXT("OW_AutoLevel_KBM"), EKeys::Q } });
	});

	It("stores a pulled trigger as its axis and swaps the trigger pair", [this]()
	{
		ExpectPlan(TEXT("LT"), KeyRebind::PlanRebind(TEXT("Jet_ThrottleUp_Pad"), EKeys::Gamepad_LeftTrigger, Defaults), ERebindOutcome::Swapped,
			{ { TEXT("Jet_ThrottleUp_Pad"), EKeys::Gamepad_LeftTriggerAxis }, { TEXT("Jet_ThrottleDown_Pad"), EKeys::Gamepad_RightTriggerAxis } }, TEXT("Jet_ThrottleDown_Pad"));
	});

	It("leaves a mapping that already has the key alone", [this]()
	{
		ExpectPlan(TEXT("Left Alt"), KeyRebind::PlanRebind(TEXT("Jet_Afterburner_KBM"), EKeys::LeftAlt, Defaults), ERebindOutcome::Unchanged, {});
	});

	It("rejects keys the cell cannot take", [this]()
	{
		for (const FKey& Key : { EKeys::Gamepad_FaceButton_Bottom, EKeys::Escape, EKeys::Tilde, EKeys::MouseX })
		{
			ExpectPlan(*Key.ToString(), KeyRebind::PlanRebind(TEXT("Jet_Afterburner_KBM"), Key, Defaults), ERebindOutcome::Rejected, {});
		}
	});

	It("is unavailable for an unknown mapping or one without a current key", [this]()
	{
		ExpectPlan(TEXT("unknown"), KeyRebind::PlanRebind(TEXT("Nope"), EKeys::F, Defaults), ERebindOutcome::Unavailable, {});
		ExpectPlan(TEXT("no keys"), KeyRebind::PlanRebind(TEXT("Jet_Afterburner_KBM"), EKeys::F, {}), ERebindOutcome::Unavailable, {});
	});
}

#endif
