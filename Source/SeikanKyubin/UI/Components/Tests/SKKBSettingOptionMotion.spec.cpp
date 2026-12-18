#include "Misc/AutomationTest.h"

#include "UI/Components/SKKBSettingOptionMotion.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBSettingOptionMotionSpec, "SKKB.SettingRow.Motion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FSKKBSettingOptionMotion Motion;
END_DEFINE_SPEC(FSKKBSettingOptionMotionSpec)

void FSKKBSettingOptionMotionSpec::Define()
{
	BeforeEach([this]()
	{
		Motion = FSKKBSettingOptionMotion();
	});

	Describe("press", [this]()
	{
		It("starts at scale 1 and shrinks linearly to the press scale", [this]()
		{
			Motion.Press();
			TestEqual(TEXT("start"), Motion.GetScale(), 1.f);
			Motion.Advance(0.025f);
			TestEqual(TEXT("half way"), Motion.GetScale(), 0.97f, 0.0001f);
			Motion.Advance(0.025f);
			TestEqual(TEXT("end"), Motion.GetScale(), 0.94f, 0.0001f);
		});

		It("stays pressed at the press scale and reports no change", [this]()
		{
			Motion.Press();
			TestTrue(TEXT("pressed at the start"), Motion.IsPressed());
			Motion.Advance(0.05f);
			TestTrue(TEXT("pressed while held"), Motion.IsPressed());
			TestFalse(TEXT("advance after the end"), Motion.Advance(1.f));
			TestEqual(TEXT("scale"), Motion.GetScale(), 0.94f, 0.0001f);
		});

		It("jumps to the press scale when the duration is zero", [this]()
		{
			Motion.PressSeconds = 0.f;
			Motion.Press();
			TestEqual(TEXT("scale"), Motion.GetScale(), 0.94f, 0.0001f);
		});
	});

	Describe("release", [this]()
	{
		It("rebounds from the press scale over the rebound scale to 1", [this]()
		{
			Motion.Release();
			TestEqual(TEXT("start"), Motion.GetScale(), 0.94f, 0.0001f);
			float Peak = 0.f;
			while (Motion.Advance(0.01f))
			{
				Peak = FMath::Max(Peak, Motion.GetScale());
			}
			TestEqual(TEXT("peak"), Peak, 1.05f, 0.001f);
			TestEqual(TEXT("end"), Motion.GetScale(), 1.f, 0.0001f);
		});

		It("ends at once when the durations are zero", [this]()
		{
			Motion.ReboundSeconds = 0.f;
			Motion.SettleSeconds = 0.f;
			Motion.Release();
			Motion.Advance(0.f);
			TestEqual(TEXT("scale"), Motion.GetScale(), 1.f, 0.0001f);
		});
	});

	Describe("cancel", [this]()
	{
		It("returns to scale 1 at once", [this]()
		{
			Motion.Press();
			Motion.Advance(0.05f);
			Motion.Cancel();
			TestEqual(TEXT("scale"), Motion.GetScale(), 1.f);
			TestFalse(TEXT("pressed"), Motion.IsPressed());
			TestFalse(TEXT("advance"), Motion.Advance(0.1f));
		});
	});
}

#endif
