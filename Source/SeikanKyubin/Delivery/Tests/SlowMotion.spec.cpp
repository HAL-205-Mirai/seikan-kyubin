#include "Misc/AutomationTest.h"

#include "Delivery/Presentation/SlowMotion.h"
#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Misc/DataValidation.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSlowMotionSpec, "SKKB.Delivery.SlowMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USlowMotionPreset* Preset = nullptr;

	USlowMotionPreset* MakePreset(float EaseInS, float HoldS, float EaseOutS) const
	{
		USlowMotionPreset* NewPreset = NewObject<USlowMotionPreset>(GetTransientPackage());
		NewPreset->TimeScale = 0.25f;
		NewPreset->EaseInS = EaseInS;
		NewPreset->HoldS = HoldS;
		NewPreset->EaseOutS = EaseOutS;
		NewPreset->EaseInFunc = EEasingFunc::Linear;
		NewPreset->EaseOutFunc = EEasingFunc::Linear;
		return NewPreset;
	}

END_DEFINE_SPEC(FSlowMotionSpec)

void FSlowMotionSpec::Define()
{
	BeforeEach([this]()
	{
		Preset = MakePreset(0.1f, 0.3f, 0.4f);
	});

	AfterEach([this]()
	{
		Preset = nullptr;
	});

	It("returns StartScale at the trigger", [this]()
	{
		TestEqual(TEXT("from 1"), SlowMotion::ScaleAt(*Preset, 0.f, 1.f), 1.f, KINDA_SMALL_NUMBER);
	});

	It("reaches TimeScale when the ease in ends", [this]()
	{
		TestEqual(TEXT("ease in end"), SlowMotion::ScaleAt(*Preset, 0.1f, 1.f), 0.25f, KINDA_SMALL_NUMBER);
	});

	It("holds TimeScale during the hold", [this]()
	{
		TestEqual(TEXT("hold start"), SlowMotion::ScaleAt(*Preset, 0.15f, 1.f), 0.25f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("hold middle"), SlowMotion::ScaleAt(*Preset, 0.25f, 1.f), 0.25f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("hold end"), SlowMotion::ScaleAt(*Preset, 0.39f, 1.f), 0.25f, KINDA_SMALL_NUMBER);
	});

	It("returns 1 when the ease out ends and after the total duration", [this]()
	{
		TestEqual(TEXT("ease out end"), SlowMotion::ScaleAt(*Preset, 0.8f, 1.f), 1.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("after"), SlowMotion::ScaleAt(*Preset, 5.f, 1.f), 1.f, KINDA_SMALL_NUMBER);
	});

	It("eases in from a StartScale other than 1", [this]()
	{
		TestEqual(TEXT("trigger"), SlowMotion::ScaleAt(*Preset, 0.f, 0.5f), 0.5f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("half way"), SlowMotion::ScaleAt(*Preset, 0.05f, 0.5f), 0.375f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("ease in end"), SlowMotion::ScaleAt(*Preset, 0.1f, 0.5f), 0.25f, KINDA_SMALL_NUMBER);
	});

	It("starts at TimeScale without an ease in", [this]()
	{
		const USlowMotionPreset* NoEaseIn = MakePreset(0.f, 0.3f, 0.4f);
		TestEqual(TEXT("trigger"), SlowMotion::ScaleAt(*NoEaseIn, 0.f, 1.f), 0.25f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("hold"), SlowMotion::ScaleAt(*NoEaseIn, 0.2f, 1.f), 0.25f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("end"), SlowMotion::ScaleAt(*NoEaseIn, 0.7f, 1.f), 1.f, KINDA_SMALL_NUMBER);
	});

	It("eases out right after the ease in without a hold", [this]()
	{
		const USlowMotionPreset* NoHold = MakePreset(0.1f, 0.f, 0.4f);
		TestEqual(TEXT("ease in end"), SlowMotion::ScaleAt(*NoHold, 0.1f, 1.f), 0.25f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("ease out half way"), SlowMotion::ScaleAt(*NoHold, 0.3f, 1.f), 0.625f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("end"), SlowMotion::ScaleAt(*NoHold, 0.5f, 1.f), 1.f, KINDA_SMALL_NUMBER);
	});

	It("returns 1 at the end of the hold without an ease out", [this]()
	{
		const USlowMotionPreset* NoEaseOut = MakePreset(0.1f, 0.3f, 0.f);
		TestEqual(TEXT("hold"), SlowMotion::ScaleAt(*NoEaseOut, 0.35f, 1.f), 0.25f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("end"), SlowMotion::ScaleAt(*NoEaseOut, 0.4f, 1.f), 1.f, KINDA_SMALL_NUMBER);
	});

	It("returns 1 when every phase is zero", [this]()
	{
		const USlowMotionPreset* Empty = MakePreset(0.f, 0.f, 0.f);
		TestEqual(TEXT("trigger"), SlowMotion::ScaleAt(*Empty, 0.f, 1.f), 1.f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("from a slower start"), SlowMotion::ScaleAt(*Empty, 0.f, 0.5f), 1.f, KINDA_SMALL_NUMBER);
	});

	It("falls during the ease in and rises during the ease out", [this]()
	{
		Preset->EaseInFunc = EEasingFunc::EaseOut;
		Preset->EaseOutFunc = EEasingFunc::EaseInOut;
		constexpr int32 Samples = 20;
		float Previous = SlowMotion::ScaleAt(*Preset, 0.f, 1.f);
		for (int32 Index = 1; Index <= Samples; ++Index)
		{
			const float Scale = SlowMotion::ScaleAt(*Preset, Preset->EaseInS * Index / Samples, 1.f);
			TestTrue(*FString::Printf(TEXT("ease in sample %d falls"), Index), Scale < Previous);
			Previous = Scale;
		}
		const float EaseOutStartS = Preset->EaseInS + Preset->HoldS;
		Previous = SlowMotion::ScaleAt(*Preset, EaseOutStartS, 1.f);
		for (int32 Index = 1; Index <= Samples; ++Index)
		{
			const float Scale = SlowMotion::ScaleAt(*Preset, EaseOutStartS + Preset->EaseOutS * Index / Samples, 1.f);
			TestTrue(*FString::Printf(TEXT("ease out sample %d rises"), Index), Scale > Previous);
			Previous = Scale;
		}
	});

	It("has no effect as a new preset", [this]()
	{
		const USlowMotionPreset* Neutral = NewObject<USlowMotionPreset>(GetTransientPackage());
		TestEqual(TEXT("total duration"), Neutral->GetTotalDurationS(), 0.f);
		for (const float ElapsedRealS : { 0.f, 0.05f, 0.25f, 0.6f, 5.f })
		{
			TestEqual(*FString::Printf(TEXT("scale at %.2f s"), ElapsedRealS),
				SlowMotion::ScaleAt(*Neutral, ElapsedRealS, 1.f), 1.f, KINDA_SMALL_NUMBER);
		}
	});

#if WITH_EDITOR
	It("is invalid data while it has no effect", [this]()
	{
		FDataValidationContext NewPresetContext;
		const USlowMotionPreset* Neutral = NewObject<USlowMotionPreset>(GetTransientPackage());
		TestTrue(TEXT("a new preset"), Neutral->IsDataValid(NewPresetContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("one error per cause"), static_cast<int32>(NewPresetContext.GetNumErrors()), 2);

		FDataValidationContext FullSpeedContext;
		Preset->TimeScale = 1.f;
		TestTrue(TEXT("TimeScale 1"), Preset->IsDataValid(FullSpeedContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("the TimeScale error"), static_cast<int32>(FullSpeedContext.GetNumErrors()), 1);

		FDataValidationContext NoDurationContext;
		TestTrue(TEXT("no duration"), MakePreset(0.f, 0.f, 0.f)->IsDataValid(NoDurationContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("the duration error"), static_cast<int32>(NoDurationContext.GetNumErrors()), 1);
	});

	It("is valid data with a slower TimeScale and a duration", [this]()
	{
		FDataValidationContext Context;
		TestTrue(TEXT("valid"), Preset->IsDataValid(Context) == EDataValidationResult::Valid);
		TestEqual(TEXT("no error"), static_cast<int32>(Context.GetNumErrors()), 0);
	});
#endif
}

#endif
