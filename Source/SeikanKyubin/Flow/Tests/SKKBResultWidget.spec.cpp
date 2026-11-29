#include "Misc/AutomationTest.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Flow/Tests/SKKBResultCardWidgetTestDouble.h"
#include "Flow/Tests/SKKBResultWidgetTestDouble.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBResultWidgetTest
{
	USKKBResultWidgetTestDouble* MakeResult()
	{
		USKKBResultWidgetTestDouble* Result = NewObject<USKKBResultWidgetTestDouble>(GetTransientPackage());
		Result->Assemble();
		return Result;
	}

	UTextBlock* TimeText(USKKBResultWidgetTestDouble& Result)
	{
		return static_cast<USKKBResultCardWidgetTestDouble*>(Result.Card.Get())->Txt_TimeValue;
	}
}

BEGIN_DEFINE_SPEC(FSKKBResultWidgetSpec, "SKKB.Result",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;
END_DEFINE_SPEC(FSKKBResultWidgetSpec)

void FSKKBResultWidgetSpec::Define()
{
	using namespace SKKBResultWidgetTest;

	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
		MotionGuard = MakeUnique<FSKKBMotionProfileTestGuard>();
	});

	AfterEach([this]()
	{
		MotionGuard.Reset();
		ProfileGuard.Reset();
	});

	It("focuses the hit button of the action by default", [this]()
	{
		USKKBResultWidgetTestDouble* Result = MakeResult();
		UWidget* Focus = IViewFlowRevealable::Execute_GetFlowDefaultFocus(Result);
		TestNotNull(TEXT("not none"), Focus);
		TestTrue(TEXT("the action's hit button"), Focus == Result->Btn_Action->GetHit());
	});

	It("sends the action to main by default", [this]()
	{
		USKKBResultWidgetTestDouble* Result = MakeResult();
		TestEqual(TEXT("action view"), Result->ActionView, FName(TEXT("main")));
	});

	It("binds the click of the action at construct", [this]()
	{
		USKKBResultWidgetTestDouble* Result = MakeResult();
		Result->RunConstruct();
		TestTrue(TEXT("bound"), Result->ActionClickIsBound());
	});

	Describe("reveal", [this]()
	{
		It("fades the header, the sticker, the action and the card together", [this]()
		{
			USKKBResultWidgetTestDouble* Result = MakeResult();
			const TArray<UWidget*> Contents = Result->RevealContents();
			TestEqual(TEXT("count"), Contents.Num(), 4);
			TestTrue(TEXT("header"), Contents.Contains(Result->HeaderContent));
			TestTrue(TEXT("sticker"), Contents.Contains(Result->StickerContent));
			TestTrue(TEXT("action"), Contents.Contains(Result->ActionContent));
			TestTrue(TEXT("card"), Contents.Contains(Result->CardContent));
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.5f, false);
			for (const UWidget* Content : Contents)
			{
				TestEqual(TEXT("opacity"), Content->GetRenderOpacity(), 0.875f, 1e-4f);
			}
		});

		It("stamps the card once when the reveal starts from 0", [this]()
		{
			USKKBResultWidgetTestDouble* Result = MakeResult();
			UTextBlock* Time = TimeText(*Result);
			Time->SetText(FText::FromString(TEXT("placeholder")));

			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.3f, false);
			TestTrue(TEXT("stamped at the start"), Time->GetText().ToString().EndsWith(TEXT(" JST")));

			Time->SetText(FText::FromString(TEXT("placeholder")));
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.6f, false);
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 1.f, false);
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.4f, false);
			TestEqual(TEXT("not stamped again"), Time->GetText().ToString(), FString(TEXT("placeholder")));
		});

		It("stamps again when the reveal returns to 0 and starts anew", [this]()
		{
			USKKBResultWidgetTestDouble* Result = MakeResult();
			UTextBlock* Time = TimeText(*Result);
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.5f, false);
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.f, false);
			Time->SetText(FText::FromString(TEXT("placeholder")));
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.2f, false);
			TestTrue(TEXT("stamped"), Time->GetText().ToString().EndsWith(TEXT(" JST")));
		});
	});
}

#endif
