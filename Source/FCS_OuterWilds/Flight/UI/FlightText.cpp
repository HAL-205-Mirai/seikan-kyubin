#include "Flight/UI/FlightText.h"

namespace
{
	struct FTextEntry
	{
		EFlightText Id;
		const TCHAR* English;
		const TCHAR* Japanese;
	};

	const FTextEntry TextTable[] = {
		{ EFlightText::Paused, TEXT("PAUSED"), TEXT("一時停止") },
		{ EFlightText::ControlMode, TEXT("Control mode"), TEXT("操作モード") },
		{ EFlightText::Language, TEXT("Language"), TEXT("言語") },
		{ EFlightText::KeyOverlay, TEXT("Key overlay"), TEXT("操作ガイド") },
		{ EFlightText::On, TEXT("ON"), TEXT("ON") },
		{ EFlightText::Off, TEXT("OFF"), TEXT("OFF") },
		{ EFlightText::ControlsHeader, TEXT("{0} controls"), TEXT("{0} のキー設定") },
		{ EFlightText::KeyboardMouse, TEXT("Keyboard/Mouse"), TEXT("キーボード/マウス") },
		{ EFlightText::Gamepad, TEXT("Gamepad"), TEXT("コントローラー") },
		{ EFlightText::PressKey, TEXT("Press a key…"), TEXT("キー/ボタンを押してください…") },
		{ EFlightText::CancelHint, TEXT("Esc / P / Menu to cancel"), TEXT("Esc / P / メニューでキャンセル") },
		{ EFlightText::Reserved, TEXT("{0} is reserved"), TEXT("{0} は割り当てできません") },
		{ EFlightText::Assigned, TEXT("\"{0}\" set to {1}"), TEXT("「{0}」を {1} に割り当てました") },
		{ EFlightText::Swapped, TEXT("\"{1}\" is now on {2}"), TEXT("「{1}」と割り当てを入れ替えました") },
		{ EFlightText::ResetMode, TEXT("Reset {0} to defaults"), TEXT("{0} を初期設定に戻す") },
		{ EFlightText::ResetDone, TEXT("{0} reset to defaults"), TEXT("{0} を初期設定に戻しました") },
		{ EFlightText::Resume, TEXT("RESUME"), TEXT("再開") },
		{ EFlightText::RebindUnavailable, TEXT("Key rebinding is unavailable"), TEXT("キー設定を変更できません") },
		{ EFlightText::InvertY, TEXT("Invert Y"), TEXT("Y軸反転") },
		{ EFlightText::FlightPitch, TEXT("Flight pitch"), TEXT("機体") },
		{ EFlightText::Respawn, TEXT("Respawn"), TEXT("リスポーン") },
		{ EFlightText::MouseSensitivity, TEXT("Mouse sensitivity"), TEXT("マウス感度") },
		{ EFlightText::Forward, TEXT("Forward"), TEXT("前進") },
		{ EFlightText::Back, TEXT("Back"), TEXT("後退") },
		{ EFlightText::Left, TEXT("Left"), TEXT("左移動") },
		{ EFlightText::Right, TEXT("Right"), TEXT("右移動") },
		{ EFlightText::Up, TEXT("Up"), TEXT("上昇") },
		{ EFlightText::Down, TEXT("Down"), TEXT("下降") },
		{ EFlightText::Look, TEXT("Look"), TEXT("視点") },
		{ EFlightText::AutoLevel, TEXT("Auto-level"), TEXT("自動水平") },
		{ EFlightText::Gravity, TEXT("Gravity"), TEXT("重力切替") },
		{ EFlightText::NoseDown, TEXT("Nose down"), TEXT("機首下げ") },
		{ EFlightText::NoseUp, TEXT("Nose up"), TEXT("機首上げ") },
		{ EFlightText::RollLeft, TEXT("Roll left"), TEXT("左ロール") },
		{ EFlightText::RollRight, TEXT("Roll right"), TEXT("右ロール") },
		{ EFlightText::YawLeft, TEXT("Yaw left"), TEXT("左ヨー") },
		{ EFlightText::YawRight, TEXT("Yaw right"), TEXT("右ヨー") },
		{ EFlightText::ThrottleUp, TEXT("Throttle up"), TEXT("加速") },
		{ EFlightText::ThrottleDown, TEXT("Throttle down"), TEXT("減速") },
		{ EFlightText::Afterburner, TEXT("Afterburner"), TEXT("アフターバーナー") },
		{ EFlightText::FreeLook, TEXT("Free look"), TEXT("フリールック") },
		{ EFlightText::RespawnHold, TEXT("Respawn (hold)"), TEXT("リスポーン（長押し）") },
		{ EFlightText::BrakeHold, TEXT("Brake (hold)"), TEXT("ブレーキ（長押し）") },
		{ EFlightText::TurnLeft, TEXT("Turn left"), TEXT("左旋回") },
		{ EFlightText::TurnRight, TEXT("Turn right"), TEXT("右旋回") },
		{ EFlightText::Aim, TEXT("Aim"), TEXT("機首操作") },
		{ EFlightText::Move, TEXT("Move"), TEXT("移動") },
		{ EFlightText::UpDown, TEXT("Up / down"), TEXT("上昇 / 下降") },
		{ EFlightText::NoseDownUp, TEXT("Nose down / up"), TEXT("機首下げ / 上げ") },
		{ EFlightText::RollLeftRight, TEXT("Roll left / right"), TEXT("左 / 右ロール") },
		{ EFlightText::YawLeftRight, TEXT("Yaw left / right"), TEXT("左 / 右ヨー") },
		{ EFlightText::ThrottleUpDown, TEXT("Throttle up / down"), TEXT("加速 / 減速") },
		{ EFlightText::PitchRoll, TEXT("Pitch / roll"), TEXT("ピッチ / ロール") },
		{ EFlightText::FreeLookHold, TEXT("Free look (hold)"), TEXT("フリールック（長押し）") },
		{ EFlightText::ForwardBack, TEXT("Forward / back"), TEXT("前進 / 後退") },
		{ EFlightText::TurnLeftRight, TEXT("Turn left / right"), TEXT("左 / 右旋回") },
		{ EFlightText::MoveTurn, TEXT("Move / turn"), TEXT("移動 / 旋回") },
		{ EFlightText::Pause, TEXT("Pause"), TEXT("一時停止") },
	};
	static_assert(UE_ARRAY_COUNT(TextTable) == static_cast<int32>(EFlightText::Count), "one TextTable entry per EFlightText");

	struct FKeyEntry
	{
		FKey Key;
		const TCHAR* English;
		const TCHAR* Japanese;
	};

	/** Keys whose own name is not a good short label. Built on first use, once EKeys is initialised. */
	TConstArrayView<FKeyEntry> KeyTable()
	{
		static const FKeyEntry Table[] = {
			{ EKeys::SpaceBar, TEXT("Space"), TEXT("スペース") },
			{ EKeys::LeftShift, TEXT("L-Shift"), TEXT("左Shift") },
			{ EKeys::RightShift, TEXT("R-Shift"), TEXT("右Shift") },
			{ EKeys::LeftControl, TEXT("L-Ctrl"), TEXT("左Ctrl") },
			{ EKeys::RightControl, TEXT("R-Ctrl"), TEXT("右Ctrl") },
			{ EKeys::LeftAlt, TEXT("L-Alt"), TEXT("左Alt") },
			{ EKeys::RightAlt, TEXT("R-Alt"), TEXT("右Alt") },
			{ EKeys::BackSpace, TEXT("Backspace"), TEXT("Backspace") },
			{ EKeys::CapsLock, TEXT("Caps Lock"), TEXT("Caps Lock") },
			{ EKeys::Escape, TEXT("Esc"), TEXT("Esc") },
			{ EKeys::PageUp, TEXT("PgUp"), TEXT("PgUp") },
			{ EKeys::PageDown, TEXT("PgDn"), TEXT("PgDn") },
			{ EKeys::Up, TEXT("↑"), TEXT("↑") },
			{ EKeys::Down, TEXT("↓"), TEXT("↓") },
			{ EKeys::Left, TEXT("←"), TEXT("←") },
			{ EKeys::Right, TEXT("→"), TEXT("→") },
			{ EKeys::Zero, TEXT("0"), TEXT("0") },
			{ EKeys::One, TEXT("1"), TEXT("1") },
			{ EKeys::Two, TEXT("2"), TEXT("2") },
			{ EKeys::Three, TEXT("3"), TEXT("3") },
			{ EKeys::Four, TEXT("4"), TEXT("4") },
			{ EKeys::Five, TEXT("5"), TEXT("5") },
			{ EKeys::Six, TEXT("6"), TEXT("6") },
			{ EKeys::Seven, TEXT("7"), TEXT("7") },
			{ EKeys::Eight, TEXT("8"), TEXT("8") },
			{ EKeys::Nine, TEXT("9"), TEXT("9") },
			{ EKeys::NumPadZero, TEXT("Num 0"), TEXT("テンキー0") },
			{ EKeys::NumPadOne, TEXT("Num 1"), TEXT("テンキー1") },
			{ EKeys::NumPadTwo, TEXT("Num 2"), TEXT("テンキー2") },
			{ EKeys::NumPadThree, TEXT("Num 3"), TEXT("テンキー3") },
			{ EKeys::NumPadFour, TEXT("Num 4"), TEXT("テンキー4") },
			{ EKeys::NumPadFive, TEXT("Num 5"), TEXT("テンキー5") },
			{ EKeys::NumPadSix, TEXT("Num 6"), TEXT("テンキー6") },
			{ EKeys::NumPadSeven, TEXT("Num 7"), TEXT("テンキー7") },
			{ EKeys::NumPadEight, TEXT("Num 8"), TEXT("テンキー8") },
			{ EKeys::NumPadNine, TEXT("Num 9"), TEXT("テンキー9") },
			{ EKeys::Semicolon, TEXT(";"), TEXT(";") },
			{ EKeys::Equals, TEXT("="), TEXT("=") },
			{ EKeys::Comma, TEXT(","), TEXT(",") },
			{ EKeys::Hyphen, TEXT("-"), TEXT("-") },
			{ EKeys::Period, TEXT("."), TEXT(".") },
			{ EKeys::Slash, TEXT("/"), TEXT("/") },
			{ EKeys::Tilde, TEXT("`"), TEXT("`") },
			{ EKeys::LeftBracket, TEXT("["), TEXT("[") },
			{ EKeys::Backslash, TEXT("\\"), TEXT("\\") },
			{ EKeys::RightBracket, TEXT("]"), TEXT("]") },
			{ EKeys::Apostrophe, TEXT("'"), TEXT("'") },
			{ EKeys::LeftMouseButton, TEXT("LMB"), TEXT("左クリック") },
			{ EKeys::RightMouseButton, TEXT("RMB"), TEXT("右クリック") },
			{ EKeys::MiddleMouseButton, TEXT("MMB"), TEXT("ホイールクリック") },
			{ EKeys::ThumbMouseButton, TEXT("Mouse 4"), TEXT("マウス4") },
			{ EKeys::ThumbMouseButton2, TEXT("Mouse 5"), TEXT("マウス5") },
			{ EKeys::Mouse2D, TEXT("Mouse"), TEXT("マウス") },
			{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A"), TEXT("A") },
			{ EKeys::Gamepad_FaceButton_Right, TEXT("B"), TEXT("B") },
			{ EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("X") },
			{ EKeys::Gamepad_FaceButton_Top, TEXT("Y"), TEXT("Y") },
			{ EKeys::Gamepad_LeftShoulder, TEXT("LB"), TEXT("LB") },
			{ EKeys::Gamepad_RightShoulder, TEXT("RB"), TEXT("RB") },
			{ EKeys::Gamepad_LeftTriggerAxis, TEXT("LT"), TEXT("LT") },
			{ EKeys::Gamepad_LeftTrigger, TEXT("LT"), TEXT("LT") },
			{ EKeys::Gamepad_RightTriggerAxis, TEXT("RT"), TEXT("RT") },
			{ EKeys::Gamepad_RightTrigger, TEXT("RT"), TEXT("RT") },
			{ EKeys::Gamepad_Special_Left, TEXT("View"), TEXT("ビュー") },
			{ EKeys::Gamepad_Special_Right, TEXT("Menu"), TEXT("メニュー") },
			{ EKeys::Gamepad_LeftThumbstick, TEXT("LS"), TEXT("LS") },
			{ EKeys::Gamepad_RightThumbstick, TEXT("RS"), TEXT("RS") },
			{ EKeys::Gamepad_DPad_Up, TEXT("D-pad ↑"), TEXT("十字キー↑") },
			{ EKeys::Gamepad_DPad_Down, TEXT("D-pad ↓"), TEXT("十字キー↓") },
			{ EKeys::Gamepad_DPad_Left, TEXT("D-pad ←"), TEXT("十字キー←") },
			{ EKeys::Gamepad_DPad_Right, TEXT("D-pad →"), TEXT("十字キー→") },
			{ EKeys::Gamepad_Left2D, TEXT("Left stick"), TEXT("左スティック") },
			{ EKeys::Gamepad_LeftX, TEXT("Left stick"), TEXT("左スティック") },
			{ EKeys::Gamepad_LeftY, TEXT("Left stick"), TEXT("左スティック") },
			{ EKeys::Gamepad_Right2D, TEXT("Right stick"), TEXT("右スティック") },
			{ EKeys::Gamepad_RightX, TEXT("Right stick"), TEXT("右スティック") },
			{ EKeys::Gamepad_RightY, TEXT("Right stick"), TEXT("右スティック") },
		};
		return Table;
	}

	const TCHAR* Pick(EFlightLanguage Language, const TCHAR* English, const TCHAR* Japanese)
	{
		return Language == EFlightLanguage::Japanese ? Japanese : English;
	}
}

FString FlightText::Get(EFlightText Id, EFlightLanguage Language)
{
	for (const FTextEntry& Entry : TextTable)
	{
		if (Entry.Id == Id)
		{
			return Pick(Language, Entry.English, Entry.Japanese);
		}
	}
	return FString();
}

FString FlightText::Format(EFlightText Id, EFlightLanguage Language, const TArray<FString>& Args)
{
	FStringFormatOrderedArguments Ordered;
	for (const FString& Arg : Args)
	{
		Ordered.Add(FStringFormatArg(Arg));
	}
	return FString::Format(*Get(Id, Language), Ordered);
}

FString FlightText::KeyLabel(const FKey& Key, EFlightLanguage Language)
{
	if (!Key.IsValid())
	{
		return TEXT("—");
	}
	for (const FKeyEntry& Entry : KeyTable())
	{
		if (Entry.Key == Key)
		{
			return Pick(Language, Entry.English, Entry.Japanese);
		}
	}
	return Key.GetFName().ToString();
}

FString FlightText::ModeName(EShipControlMode Mode)
{
	switch (Mode)
	{
	case EShipControlMode::Jet:
		return TEXT("JET");
	case EShipControlMode::Drive:
		return TEXT("DRIVE");
	default:
		return TEXT("OUTER WILDS");
	}
}

FString FlightText::LanguageName(EFlightLanguage Language)
{
	return Language == EFlightLanguage::Japanese ? TEXT("日本語") : TEXT("English");
}

FString FlightText::Multiplier(float Value)
{
	// A third decimal below 0.1, so the low end of the sensitivity slider still reads as distinct values.
	return Value < 0.1f ? FString::Printf(TEXT("%.3f×"), Value) : FString::Printf(TEXT("%.2f×"), Value);
}

EFlightLanguage FlightText::FromCulture(const FString& CultureName)
{
	const bool bJapanese = CultureName.Equals(TEXT("ja"), ESearchCase::IgnoreCase)
		|| CultureName.StartsWith(TEXT("ja-"), ESearchCase::IgnoreCase)
		|| CultureName.StartsWith(TEXT("ja_"), ESearchCase::IgnoreCase);
	return bJapanese ? EFlightLanguage::Japanese : EFlightLanguage::English;
}
