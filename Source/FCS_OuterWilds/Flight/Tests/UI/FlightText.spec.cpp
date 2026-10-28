#include "Misc/AutomationTest.h"
#include "Flight/UI/FlightText.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightTextSpec, "FCS.Flight.UI.FlightText",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFlightTextSpec)

void FFlightTextSpec::Define()
{
	It("has a non-empty string for every id in both languages", [this]()
	{
		for (int32 Index = 0; Index < static_cast<int32>(EFlightText::Count); ++Index)
		{
			const EFlightText Id = static_cast<EFlightText>(Index);
			TestFalse(*FString::Printf(TEXT("English %d"), Index), FlightText::Get(Id, EFlightLanguage::English).IsEmpty());
			TestFalse(*FString::Printf(TEXT("Japanese %d"), Index), FlightText::Get(Id, EFlightLanguage::Japanese).IsEmpty());
		}
	});

	It("speaks English and Japanese", [this]()
	{
		TestEqual(TEXT("en paused"), FlightText::Get(EFlightText::Paused, EFlightLanguage::English), FString(TEXT("PAUSED")));
		TestEqual(TEXT("ja paused"), FlightText::Get(EFlightText::Paused, EFlightLanguage::Japanese), FString(TEXT("一時停止")));
		TestEqual(TEXT("en afterburner"), FlightText::Get(EFlightText::Afterburner, EFlightLanguage::English), FString(TEXT("Afterburner")));
		TestEqual(TEXT("ja afterburner"), FlightText::Get(EFlightText::Afterburner, EFlightLanguage::Japanese), FString(TEXT("アフターバーナー")));
		TestEqual(TEXT("ja yaw right"), FlightText::Get(EFlightText::YawRight, EFlightLanguage::Japanese), FString(TEXT("右ヨー")));
		TestEqual(TEXT("en overlay pitch"), FlightText::Get(EFlightText::NoseDownUp, EFlightLanguage::English), FString(TEXT("Nose down / up")));
		TestEqual(TEXT("en invert"), FlightText::Get(EFlightText::InvertY, EFlightLanguage::English), FString(TEXT("Invert Y")));
		TestEqual(TEXT("ja invert"), FlightText::Get(EFlightText::InvertY, EFlightLanguage::Japanese), FString(TEXT("Y軸反転")));
		TestEqual(TEXT("ja flight pitch"), FlightText::Get(EFlightText::FlightPitch, EFlightLanguage::Japanese), FString(TEXT("機体")));
		TestEqual(TEXT("en respawn hold"), FlightText::Get(EFlightText::RespawnHold, EFlightLanguage::English), FString(TEXT("Respawn (hold)")));
		TestEqual(TEXT("ja respawn"), FlightText::Get(EFlightText::Respawn, EFlightLanguage::Japanese), FString(TEXT("リスポーン")));
		TestEqual(TEXT("en brake hold"), FlightText::Get(EFlightText::BrakeHold, EFlightLanguage::English), FString(TEXT("Brake (hold)")));
		TestEqual(TEXT("ja brake hold"), FlightText::Get(EFlightText::BrakeHold, EFlightLanguage::Japanese), FString(TEXT("ブレーキ（長押し）")));
		TestEqual(TEXT("en mouse sensitivity"), FlightText::Get(EFlightText::MouseSensitivity, EFlightLanguage::English), FString(TEXT("Mouse sensitivity")));
		TestEqual(TEXT("ja mouse sensitivity"), FlightText::Get(EFlightText::MouseSensitivity, EFlightLanguage::Japanese), FString(TEXT("マウス感度")));
	});

	It("uses the usual Japanese game-menu wording", [this]()
	{
		const EFlightLanguage Ja = EFlightLanguage::Japanese;
		TestEqual(TEXT("key overlay"), FlightText::Get(EFlightText::KeyOverlay, Ja), FString(TEXT("操作ガイド")));
		TestEqual(TEXT("gamepad"), FlightText::Get(EFlightText::Gamepad, Ja), FString(TEXT("コントローラー")));
		TestEqual(TEXT("press"), FlightText::Get(EFlightText::PressKey, Ja), FString(TEXT("キー/ボタンを押してください…")));
		TestEqual(TEXT("cancel"), FlightText::Get(EFlightText::CancelHint, Ja), FString(TEXT("Esc / P / メニューでキャンセル")));
		TestEqual(TEXT("reserved"), FlightText::Format(EFlightText::Reserved, Ja, { TEXT("`") }), FString(TEXT("` は割り当てできません")));
		TestEqual(TEXT("assigned"), FlightText::Format(EFlightText::Assigned, Ja, { TEXT("加速"), TEXT("F") }), FString(TEXT("「加速」を F に割り当てました")));
		TestEqual(TEXT("throttle up"), FlightText::Get(EFlightText::ThrottleUp, Ja), FString(TEXT("加速")));
		TestEqual(TEXT("throttle down"), FlightText::Get(EFlightText::ThrottleDown, Ja), FString(TEXT("減速")));
		TestEqual(TEXT("turn left"), FlightText::Get(EFlightText::TurnLeft, Ja), FString(TEXT("左旋回")));
		TestEqual(TEXT("turn right"), FlightText::Get(EFlightText::TurnRight, Ja), FString(TEXT("右旋回")));
		TestEqual(TEXT("aim"), FlightText::Get(EFlightText::Aim, Ja), FString(TEXT("機首操作")));
		for (const EFlightText Id : { EFlightText::NoseDownUp, EFlightText::RollLeftRight, EFlightText::YawLeftRight, EFlightText::ThrottleUpDown,
				 EFlightText::ForwardBack, EFlightText::TurnLeftRight, EFlightText::MoveTurn })
		{
			// Japanese puts no spaces between words; only the " / " separators remain.
			TestFalse(*FString::Printf(TEXT("%d has no word spaces"), static_cast<int32>(Id)),
				FlightText::Get(Id, Ja).Replace(TEXT(" / "), TEXT("")).Contains(TEXT(" ")));
		}
	});

	It("fills its placeholders in order", [this]()
	{
		// Afterburner took E from Yaw right, which got Space in return.
		TestEqual(TEXT("en swapped"), FlightText::Format(EFlightText::Swapped, EFlightLanguage::English, { TEXT("E"), TEXT("Yaw right"), TEXT("Space") }),
			FString(TEXT("\"Yaw right\" is now on Space")));
		TestEqual(TEXT("ja swapped"), FlightText::Format(EFlightText::Swapped, EFlightLanguage::Japanese, { TEXT("E"), TEXT("右ヨー"), TEXT("スペース") }),
			FString(TEXT("「右ヨー」と割り当てを入れ替えました")));
		TestEqual(TEXT("en header"), FlightText::Format(EFlightText::ControlsHeader, EFlightLanguage::English, { TEXT("JET") }),
			FString(TEXT("JET controls")));
	});

	It("labels keys briefly in each language", [this]()
	{
		struct FCase { FKey Key; const TCHAR* English; const TCHAR* Japanese; };
		const FCase Cases[] = {
			{ EKeys::SpaceBar, TEXT("Space"), TEXT("スペース") },
			{ EKeys::LeftShift, TEXT("L-Shift"), TEXT("左Shift") },
			{ EKeys::LeftControl, TEXT("L-Ctrl"), TEXT("左Ctrl") },
			{ EKeys::RightMouseButton, TEXT("RMB"), TEXT("右クリック") },
			{ EKeys::Mouse2D, TEXT("Mouse"), TEXT("マウス") },
			{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A"), TEXT("A") },
			{ EKeys::Gamepad_RightTriggerAxis, TEXT("RT"), TEXT("RT") },
			{ EKeys::Gamepad_RightTrigger, TEXT("RT"), TEXT("RT") },
			{ EKeys::Gamepad_Special_Left, TEXT("View"), TEXT("ビュー") },
			{ EKeys::Gamepad_Special_Right, TEXT("Menu"), TEXT("メニュー") },
			{ EKeys::Gamepad_Left2D, TEXT("Left stick"), TEXT("左スティック") },
			{ EKeys::W, TEXT("W"), TEXT("W") },
			{ EKeys::F5, TEXT("F5"), TEXT("F5") },
			{ EKeys::Zero, TEXT("0"), TEXT("0") },
			{ EKeys::NumPadOne, TEXT("Num 1"), TEXT("テンキー1") },
			{ EKeys::Semicolon, TEXT(";"), TEXT(";") },
			{ EKeys::Up, TEXT("↑"), TEXT("↑") },
			{ EKeys::ScrollLock, TEXT("ScrollLock"), TEXT("ScrollLock") }, // not in the table: its own name
			{ EKeys::Invalid, TEXT("—"), TEXT("—") },
		};
		for (const FCase& Case : Cases)
		{
			TestEqual(*FString::Printf(TEXT("%s en"), *Case.Key.ToString()), FlightText::KeyLabel(Case.Key, EFlightLanguage::English), FString(Case.English));
			TestEqual(*FString::Printf(TEXT("%s ja"), *Case.Key.ToString()), FlightText::KeyLabel(Case.Key, EFlightLanguage::Japanese), FString(Case.Japanese));
		}
	});

	It("names the modes and the languages", [this]()
	{
		TestEqual(TEXT("jet"), FlightText::ModeName(EShipControlMode::Jet), FString(TEXT("JET")));
		TestEqual(TEXT("outer wilds"), FlightText::ModeName(EShipControlMode::OuterWilds), FString(TEXT("OUTER WILDS")));
		TestEqual(TEXT("drive"), FlightText::ModeName(EShipControlMode::Drive), FString(TEXT("DRIVE")));
		TestEqual(TEXT("english"), FlightText::LanguageName(EFlightLanguage::English), FString(TEXT("English")));
		TestEqual(TEXT("japanese"), FlightText::LanguageName(EFlightLanguage::Japanese), FString(TEXT("日本語")));
	});

	It("writes a multiplier with two decimals, three below 0.1", [this]()
	{
		TestEqual(TEXT("1x"), FlightText::Multiplier(1.f), FString(TEXT("1.00×")));
		TestEqual(TEXT("10x"), FlightText::Multiplier(10.f), FString(TEXT("10.00×")));
		TestEqual(TEXT("0.25x"), FlightText::Multiplier(0.25f), FString(TEXT("0.25×")));
		TestEqual(TEXT("0.1x"), FlightText::Multiplier(0.1f), FString(TEXT("0.10×")));
		TestEqual(TEXT("0.013x"), FlightText::Multiplier(0.013f), FString(TEXT("0.013×")));
		TestEqual(TEXT("0.01x"), FlightText::Multiplier(0.01f), FString(TEXT("0.010×")));
	});

	It("uses Japanese only for a Japanese system language", [this]()
	{
		for (const TCHAR* Culture : { TEXT("ja"), TEXT("ja-JP"), TEXT("JA-jp"), TEXT("ja_JP") })
		{
			TestTrue(Culture, FlightText::FromCulture(Culture) == EFlightLanguage::Japanese);
		}
		for (const TCHAR* Culture : { TEXT("en-US"), TEXT("zh-Hans"), TEXT("jam"), TEXT("") })
		{
			TestTrue(*FString::Printf(TEXT("'%s'"), Culture), FlightText::FromCulture(Culture) == EFlightLanguage::English);
		}
	});
}

#endif
