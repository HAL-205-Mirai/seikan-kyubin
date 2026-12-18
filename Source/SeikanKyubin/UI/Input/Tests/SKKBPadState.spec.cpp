#include "Misc/AutomationTest.h"

#include "UI/Input/SKKBPadState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBPadStateSpec, "SKKB.PadState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FSKKBPadState State;
END_DEFINE_SPEC(FSKKBPadStateSpec)

void FSKKBPadStateSpec::Define()
{
	BeforeEach([this]() { State = FSKKBPadState(); });

	It("tracks the press and release of each pad key", [this]()
	{
		const TPair<FKey, ESKKBPadKey> Keys[] = {
			{ EKeys::Gamepad_LeftThumbstick, ESKKBPadKey::LS },
			{ EKeys::Gamepad_RightThumbstick, ESKKBPadKey::RS },
			{ EKeys::Gamepad_RightTrigger, ESKKBPadKey::RT },
			{ EKeys::Gamepad_FaceButton_Right, ESKKBPadKey::B },
			{ EKeys::Gamepad_FaceButton_Bottom, ESKKBPadKey::A },
			{ EKeys::Gamepad_LeftShoulder, ESKKBPadKey::LB },
			{ EKeys::Gamepad_RightShoulder, ESKKBPadKey::RB },
		};
		for (const TPair<FKey, ESKKBPadKey>& Entry : Keys)
		{
			State.ReportButton(Entry.Key, true);
			TestTrue(*FString::Printf(TEXT("%s held"), *Entry.Key.ToString()), State.IsActive(Entry.Value));
			State.ReportButton(Entry.Key, false);
			TestFalse(*FString::Printf(TEXT("%s released"), *Entry.Key.ToString()), State.IsActive(Entry.Value));
		}
	});

	It("ignores a key that is not one of the seven", [this]()
	{
		State.ReportButton(EKeys::Gamepad_FaceButton_Left, true);
		State.ReportButton(EKeys::SpaceBar, true);
		for (const ESKKBPadKey PadKey : { ESKKBPadKey::LS, ESKKBPadKey::RS, ESKKBPadKey::RT, ESKKBPadKey::B, ESKKBPadKey::A, ESKKBPadKey::LB, ESKKBPadKey::RB })
		{
			TestFalse(TEXT("inactive"), State.IsActive(PadKey));
		}
	});

	It("keeps a stick inside the dead zone inactive and zero", [this]()
	{
		State.ReportAxis(EKeys::Gamepad_LeftX, 0.1f);
		State.ReportAxis(EKeys::Gamepad_LeftY, 0.1f);
		TestFalse(TEXT("inactive"), State.IsActive(ESKKBPadKey::LS));
		TestTrue(TEXT("zero"), State.GetStick(ESKKBPadKey::LS).IsZero());
	});

	It("activates a stick outside the dead zone", [this]()
	{
		State.ReportAxis(EKeys::Gamepad_RightX, 0.5f);
		TestTrue(TEXT("RS active"), State.IsActive(ESKKBPadKey::RS));
		TestFalse(TEXT("LS inactive"), State.IsActive(ESKKBPadKey::LS));
		TestTrue(TEXT("right is positive"), State.GetStick(ESKKBPadKey::RS).X > 0.0);
	});

	It("reports down as positive Y", [this]()
	{
		State.ReportAxis(EKeys::Gamepad_LeftY, -1.f);
		TestTrue(TEXT("stick pulled down"), State.GetStick(ESKKBPadKey::LS).Y > 0.99);
		State.ReportAxis(EKeys::Gamepad_LeftY, 1.f);
		TestTrue(TEXT("stick pushed up"), State.GetStick(ESKKBPadKey::LS).Y < -0.99);
	});

	It("never returns a stick longer than 1", [this]()
	{
		State.ReportAxis(EKeys::Gamepad_LeftX, 1.f);
		State.ReportAxis(EKeys::Gamepad_LeftY, 1.f);
		TestTrue(TEXT("diagonal"), State.GetStick(ESKKBPadKey::LS).Size() <= 1.0 + KINDA_SMALL_NUMBER);
	});

	It("returns zero for a key that is not a stick", [this]()
	{
		State.ReportAxis(EKeys::Gamepad_LeftX, 1.f);
		TestTrue(TEXT("RT"), State.GetStick(ESKKBPadKey::RT).IsZero());
		TestTrue(TEXT("A"), State.GetStick(ESKKBPadKey::A).IsZero());
		TestTrue(TEXT("LB"), State.GetStick(ESKKBPadKey::LB).IsZero());
	});

	It("activates RT by its axis past the trigger dead zone", [this]()
	{
		State.ReportAxis(EKeys::Gamepad_RightTriggerAxis, 0.02f);
		TestFalse(TEXT("inside"), State.IsActive(ESKKBPadKey::RT));
		State.ReportAxis(EKeys::Gamepad_RightTriggerAxis, 0.5f);
		TestTrue(TEXT("pulled"), State.IsActive(ESKKBPadKey::RT));
		State.ReportAxis(EKeys::Gamepad_RightTriggerAxis, 0.f);
		TestFalse(TEXT("released"), State.IsActive(ESKKBPadKey::RT));
	});

	It("clears everything on Reset", [this]()
	{
		State.ReportButton(EKeys::Gamepad_FaceButton_Bottom, true);
		State.ReportAxis(EKeys::Gamepad_LeftX, 1.f);
		State.ReportAxis(EKeys::Gamepad_RightTriggerAxis, 1.f);
		State.Reset();
		for (const ESKKBPadKey PadKey : { ESKKBPadKey::LS, ESKKBPadKey::RS, ESKKBPadKey::RT, ESKKBPadKey::B, ESKKBPadKey::A, ESKKBPadKey::LB, ESKKBPadKey::RB })
		{
			TestFalse(TEXT("inactive"), State.IsActive(PadKey));
		}
		TestTrue(TEXT("stick zero"), State.GetStick(ESKKBPadKey::LS).IsZero());
	});
}

#endif
