#include "Flight/UI/PauseMenuInput.h"

namespace PauseMenuInput
{
	bool IsCloseKey(const FKey& Key)
	{
		return Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_Special_Right || Key == EKeys::Gamepad_FaceButton_Right;
	}

	bool FCloseKeyLatch::OnKeyDown(const FKey& Key, bool bRepeat)
	{
		if (!IsCloseKey(Key))
		{
			return false;
		}
		if (!bRepeat)
		{
			Pressed = Key;
		}
		return true;
	}

	bool FCloseKeyLatch::OnKeyUp(const FKey& Key)
	{
		if (!Pressed.IsValid() || Key != Pressed)
		{
			return false;
		}
		Pressed = FKey();
		return true;
	}
}
