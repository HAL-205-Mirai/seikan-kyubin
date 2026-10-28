#include "Misc/AutomationTest.h"
#include "Flight/UI/BindingDisplay.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BindingDisplaySpec
{
	struct FLine { const TCHAR* Label; const TCHAR* Keys; };
}

BEGIN_DEFINE_SPEC(FBindingDisplaySpec, "FCS.Flight.UI.BindingDisplay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TMap<FName, FKey> Defaults;

	void ExpectLines(const TCHAR* What, const TArray<TPair<FString, FString>>& Actual, const TArray<BindingDisplaySpec::FLine>& Expected)
	{
		if (!TestEqual(*FString::Printf(TEXT("%s line count"), What), Actual.Num(), Expected.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < Expected.Num(); ++Index)
		{
			TestEqual(*FString::Printf(TEXT("%s line %d label"), What, Index), Actual[Index].Key, FString(Expected[Index].Label));
			TestEqual(*FString::Printf(TEXT("%s line %d keys"), What, Index), Actual[Index].Value, FString(Expected[Index].Keys));
		}
	}

END_DEFINE_SPEC(FBindingDisplaySpec)

void FBindingDisplaySpec::Define()
{
	const EFlightLanguage En = EFlightLanguage::English;
	const EFlightLanguage Ja = EFlightLanguage::Japanese;
	const EShipControlMode Jet = EShipControlMode::Jet;
	const EShipControlMode OW = EShipControlMode::OuterWilds;
	const EBindingDevice KBM = EBindingDevice::KeyboardMouse;
	const EBindingDevice Pad = EBindingDevice::Gamepad;

	BeforeEach([this]()
	{
		Defaults = BindingCatalog::DefaultKeys();
	});

	It("shows a cell's current key, its default or its fixed key", [this, En, Ja]()
	{
		const FBindingCell Afterburner{ TEXT("Jet_Afterburner_KBM"), FKey() };
		TestEqual(TEXT("default"), BindingDisplay::CellText(Afterburner, {}, En), FString(TEXT("Space")));
		TMap<FName, FKey> Rebound = Defaults;
		Rebound.Add(TEXT("Jet_Afterburner_KBM"), EKeys::F);
		TestEqual(TEXT("rebound"), BindingDisplay::CellText(Afterburner, Rebound, En), FString(TEXT("F")));
		TestEqual(TEXT("japanese"), BindingDisplay::CellText(Afterburner, Defaults, Ja), FString(TEXT("スペース")));
		TestEqual(TEXT("fixed"), BindingDisplay::CellText(FBindingCell{ NAME_None, EKeys::Gamepad_Left2D }, Defaults, En), FString(TEXT("Left stick")));
		TestEqual(TEXT("empty"), BindingDisplay::CellText(FBindingCell(), Defaults, En), FString(TEXT("—")));
	});

	It("lists the Jet keyboard/mouse overlay", [this, En, Jet, KBM]()
	{
		ExpectLines(TEXT("Jet keyboard/mouse"), BindingDisplay::OverlayLines(Jet, KBM, Defaults, En), {
			{ TEXT("Nose down / up"), TEXT("W / S") },
			{ TEXT("Roll left / right"), TEXT("A / D") },
			{ TEXT("Yaw left / right"), TEXT("Q / E") },
			{ TEXT("Throttle up / down"), TEXT("L-Shift / L-Ctrl") },
			{ TEXT("Afterburner"), TEXT("Space") },
			{ TEXT("Auto-level"), TEXT("R") },
			{ TEXT("Free look (hold)"), TEXT("RMB") },
			{ TEXT("Gravity"), TEXT("G") },
			{ TEXT("Respawn (hold)"), TEXT("Backspace") },
			{ TEXT("Pause"), TEXT("Esc / P") },
		});
	});

	It("lists the Jet gamepad overlay", [this, En, Jet, Pad]()
	{
		ExpectLines(TEXT("Jet gamepad"), BindingDisplay::OverlayLines(Jet, Pad, Defaults, En), {
			{ TEXT("Pitch / roll"), TEXT("Left stick") },
			{ TEXT("Yaw left / right"), TEXT("LB / RB") },
			{ TEXT("Throttle up / down"), TEXT("RT / LT") },
			{ TEXT("Afterburner"), TEXT("A") },
			{ TEXT("Auto-level"), TEXT("Y") },
			{ TEXT("Free look"), TEXT("Right stick") },
			{ TEXT("Gravity"), TEXT("View") },
			{ TEXT("Respawn (hold)"), TEXT("D-pad ↓") },
			{ TEXT("Pause"), TEXT("Menu") },
		});
	});

	It("lists the Outer Wilds overlays", [this, En, OW, KBM, Pad]()
	{
		ExpectLines(TEXT("Outer Wilds keyboard/mouse"), BindingDisplay::OverlayLines(OW, KBM, Defaults, En), {
			{ TEXT("Move"), TEXT("W / S / A / D") },
			{ TEXT("Up / down"), TEXT("Space / L-Ctrl") },
			{ TEXT("Look"), TEXT("Mouse") },
			{ TEXT("Auto-level"), TEXT("R") },
			{ TEXT("Brake (hold)"), TEXT("F") },
			{ TEXT("Gravity"), TEXT("G") },
			{ TEXT("Respawn (hold)"), TEXT("Backspace") },
			{ TEXT("Pause"), TEXT("Esc / P") },
		});
		ExpectLines(TEXT("Outer Wilds gamepad"), BindingDisplay::OverlayLines(OW, Pad, Defaults, En), {
			{ TEXT("Move"), TEXT("Left stick") },
			{ TEXT("Up / down"), TEXT("RT / LT") },
			{ TEXT("Look"), TEXT("Right stick") },
			{ TEXT("Auto-level"), TEXT("Y") },
			{ TEXT("Brake (hold)"), TEXT("X") },
			{ TEXT("Gravity"), TEXT("View") },
			{ TEXT("Respawn (hold)"), TEXT("D-pad ↓") },
			{ TEXT("Pause"), TEXT("Menu") },
		});
	});

	It("lists the Drive overlays", [this, En]()
	{
		const EShipControlMode Drive = EShipControlMode::Drive;
		ExpectLines(TEXT("Drive keyboard/mouse"), BindingDisplay::OverlayLines(Drive, EBindingDevice::KeyboardMouse, Defaults, En), {
			{ TEXT("Forward / back"), TEXT("W / S") },
			{ TEXT("Turn left / right"), TEXT("A / D") },
			{ TEXT("Throttle up / down"), TEXT("L-Shift / L-Ctrl") },
			{ TEXT("Afterburner"), TEXT("Space") },
			{ TEXT("Aim"), TEXT("Mouse") },
			{ TEXT("Gravity"), TEXT("G") },
			{ TEXT("Respawn (hold)"), TEXT("Backspace") },
			{ TEXT("Pause"), TEXT("Esc / P") },
		});
		ExpectLines(TEXT("Drive gamepad"), BindingDisplay::OverlayLines(Drive, EBindingDevice::Gamepad, Defaults, En), {
			{ TEXT("Move / turn"), TEXT("Left stick") },
			{ TEXT("Aim"), TEXT("Right stick") },
			{ TEXT("Throttle up / down"), TEXT("RT / LT") },
			{ TEXT("Afterburner"), TEXT("A") },
			{ TEXT("Gravity"), TEXT("View") },
			{ TEXT("Respawn (hold)"), TEXT("D-pad ↓") },
			{ TEXT("Pause"), TEXT("Menu") },
		});
		TestEqual(TEXT("title"), BindingDisplay::OverlayTitle(Drive, EBindingDevice::KeyboardMouse, En), FString(TEXT("DRIVE · Keyboard/Mouse")));
	});

	It("speaks Japanese on the Drive overlay", [this, Ja]()
	{
		const TArray<TPair<FString, FString>> Lines = BindingDisplay::OverlayLines(EShipControlMode::Drive, EBindingDevice::KeyboardMouse, Defaults, Ja);
		if (TestTrue(TEXT("has lines"), Lines.Num() >= 5))
		{
			TestEqual(TEXT("forward / back"), Lines[0].Key, FString(TEXT("前進 / 後退")));
			TestEqual(TEXT("turn"), Lines[1].Key, FString(TEXT("左 / 右旋回")));
			TestEqual(TEXT("aim"), Lines[4].Key, FString(TEXT("機首操作")));
		}
		const TArray<TPair<FString, FString>> Pad = BindingDisplay::OverlayLines(EShipControlMode::Drive, EBindingDevice::Gamepad, Defaults, Ja);
		if (TestTrue(TEXT("pad has lines"), Pad.Num() > 0))
		{
			TestEqual(TEXT("move / turn"), Pad[0].Key, FString(TEXT("移動 / 旋回")));
		}
	});

	It("reflects a rebind on the overlay", [this, En, Jet, KBM]()
	{
		TMap<FName, FKey> Rebound = Defaults;
		Rebound.Add(TEXT("Jet_Afterburner_KBM"), EKeys::F);
		const TArray<TPair<FString, FString>> Lines = BindingDisplay::OverlayLines(Jet, KBM, Rebound, En);
		if (TestTrue(TEXT("has the afterburner line"), Lines.IsValidIndex(4)))
		{
			TestEqual(TEXT("afterburner keys"), Lines[4].Value, FString(TEXT("F")));
		}
	});

	It("speaks Japanese on the overlay", [this, Ja, Jet, KBM]()
	{
		const TArray<TPair<FString, FString>> Lines = BindingDisplay::OverlayLines(Jet, KBM, Defaults, Ja);
		if (TestEqual(TEXT("line count"), Lines.Num(), 10))
		{
			TestEqual(TEXT("pitch label"), Lines[0].Key, FString(TEXT("機首下げ / 上げ")));
			TestEqual(TEXT("afterburner label"), Lines[4].Key, FString(TEXT("アフターバーナー")));
			TestEqual(TEXT("afterburner key"), Lines[4].Value, FString(TEXT("スペース")));
			TestEqual(TEXT("respawn"), Lines[8].Key, FString(TEXT("リスポーン（長押し）")));
			TestEqual(TEXT("pause"), Lines[9].Key, FString(TEXT("一時停止")));
		}
		TestEqual(TEXT("title"), BindingDisplay::OverlayTitle(Jet, KBM, Ja), FString(TEXT("JET · キーボード/マウス")));
	});

	It("speaks Japanese on the gamepad overlay", [this, Ja, Jet, Pad]()
	{
		const TArray<TPair<FString, FString>> Lines = BindingDisplay::OverlayLines(Jet, Pad, Defaults, Ja);
		if (TestEqual(TEXT("line count"), Lines.Num(), 9))
		{
			TestEqual(TEXT("yaw label"), Lines[1].Key, FString(TEXT("左 / 右ヨー")));
			TestEqual(TEXT("throttle label"), Lines[2].Key, FString(TEXT("加速 / 減速")));
			TestEqual(TEXT("gravity key"), Lines[6].Value, FString(TEXT("ビュー")));
			TestEqual(TEXT("pause key"), Lines[8].Value, FString(TEXT("メニュー")));
		}
		TestEqual(TEXT("title"), BindingDisplay::OverlayTitle(Jet, Pad, Ja), FString(TEXT("JET · コントローラー")));
	});

	It("titles the overlay with the mode and the device", [this, En, Jet, OW, KBM, Pad]()
	{
		TestEqual(TEXT("jet"), BindingDisplay::OverlayTitle(Jet, KBM, En), FString(TEXT("JET · Keyboard/Mouse")));
		TestEqual(TEXT("outer wilds"), BindingDisplay::OverlayTitle(OW, Pad, En), FString(TEXT("OUTER WILDS · Gamepad")));
	});

	It("names a mapping's action for hints", [this, En, Ja]()
	{
		TestEqual(TEXT("english"), BindingDisplay::ActionLabel(TEXT("Jet_YawRight_KBM"), En), FString(TEXT("Yaw right")));
		TestEqual(TEXT("japanese"), BindingDisplay::ActionLabel(TEXT("Jet_YawRight_KBM"), Ja), FString(TEXT("右ヨー")));
		TestEqual(TEXT("unknown"), BindingDisplay::ActionLabel(TEXT("Nope"), En), FString(TEXT("Nope")));
	});

	It("joins the overlay into text", [this, En, Jet, KBM]()
	{
		const FString Text = BindingDisplay::OverlayText(Jet, KBM, Defaults, En);
		TestTrue(TEXT("title first"), Text.StartsWith(TEXT("JET · Keyboard/Mouse\n")));
		TestTrue(TEXT("afterburner line"), Text.Contains(TEXT("\nAfterburner  Space\n")));
		TestTrue(TEXT("pause last"), Text.EndsWith(TEXT("\nPause  Esc / P")));
	});
}

#endif
