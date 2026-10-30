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

	void FKeyCapture::Begin(FName InMapping, EBindingDevice InDevice)
	{
		Mapping = InMapping;
		Device = InDevice;
		EndedBy = FKey();
	}

	FKeyCapture::FResult FKeyCapture::OnKeyDown(const FKey& Key, bool bRepeat)
	{
		FResult Result;
		if (!IsActive() || bRepeat)
		{
			return Result;
		}
		Result.Kind = KeyRebind::ClassifyCapture(Key, Device);
		if (Result.Kind == ECaptureResult::Accept || Result.Kind == ECaptureResult::Cancel)
		{
			Result.Mapping = Mapping;
			Result.Key = Result.Kind == ECaptureResult::Accept ? KeyRebind::NormalizeCapturedKey(Key) : FKey();
			EndedBy = Key;
			Mapping = NAME_None;
		}
		return Result;
	}

	bool FKeyCapture::OnKeyUp(const FKey& Key)
	{
		if (!EndedBy.IsValid() || Key != EndedBy)
		{
			return false;
		}
		EndedBy = FKey();
		return true;
	}

	bool FKeyCapture::IsHeldAfterCapture(const FKey& Key, bool bRepeat)
	{
		if (!EndedBy.IsValid() || Key != EndedBy)
		{
			return false;
		}
		if (!bRepeat)
		{
			EndedBy = FKey(); // pressed again: the earlier hold is over
		}
		return bRepeat;
	}

	void FKeyCapture::Reset()
	{
		Mapping = NAME_None;
		EndedBy = FKey();
	}
}
