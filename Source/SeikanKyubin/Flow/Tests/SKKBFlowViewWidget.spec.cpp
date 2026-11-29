#include "Misc/AutomationTest.h"

#include "Flow/Tests/SKKBFlowViewWidgetTestDouble.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBFlowViewWidgetTest
{
	USKKBFlowViewWidgetTestDouble* MakeView()
	{
		USKKBFlowViewWidgetTestDouble* View = NewObject<USKKBFlowViewWidgetTestDouble>(GetTransientPackage());
		View->Assemble();
		return View;
	}

	void Reveal(USKKBFlowViewWidgetTestDouble& View, float Progress)
	{
		IViewFlowRevealable::Execute_SetFlowReveal(&View, Progress, false);
	}
}

BEGIN_DEFINE_SPEC(FSKKBFlowViewWidgetSpec, "SKKB.FlowView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBFlowViewWidgetSpec)

void FSKKBFlowViewWidgetSpec::Define()
{
	using namespace SKKBFlowViewWidgetTest;

	Describe("reveal", [this]()
	{
		It("shows the panel itself at once", [this]()
		{
			USKKBFlowViewWidgetTestDouble* View = MakeView();
			View->SetRenderOpacity(0.2f);
			Reveal(*View, 0.5f);
			TestEqual(TEXT("panel opacity"), View->GetRenderOpacity(), 1.f);
		});

		It("eases every content widget out while the progress rises", [this]()
		{
			USKKBFlowViewWidgetTestDouble* View = MakeView();
			Reveal(*View, 0.5f);
			for (UWidget* Content : View->Contents)
			{
				TestEqual(*Content->GetName(), Content->GetRenderOpacity(), 0.875f, 1e-4f);
			}
		});

		It("eases every content widget in while the progress falls from a full reveal", [this]()
		{
			USKKBFlowViewWidgetTestDouble* View = MakeView();
			Reveal(*View, 1.f);
			Reveal(*View, 0.5f);
			for (UWidget* Content : View->Contents)
			{
				TestEqual(*Content->GetName(), Content->GetRenderOpacity(), 0.125f, 1e-4f);
			}
		});

		It("continues from the shown opacity when the direction changes", [this]()
		{
			USKKBFlowViewWidgetTestDouble* View = MakeView();
			Reveal(*View, 0.5f);
			Reveal(*View, 0.4999f);
			TestEqual(TEXT("no jump on the turn"), View->Contents[0]->GetRenderOpacity(), 0.875f, 1e-3f);
			Reveal(*View, 0.25f);
			TestEqual(TEXT("eased in from the turn"), View->Contents[0]->GetRenderOpacity(), 0.109375f, 1e-3f);
			Reveal(*View, 0.25f);
			TestEqual(TEXT("same progress keeps the opacity"), View->Contents[0]->GetRenderOpacity(), 0.109375f, 1e-3f);
			Reveal(*View, 0.f);
			TestEqual(TEXT("hidden at zero"), View->Contents[0]->GetRenderOpacity(), 0.f);
		});

		It("eases out from the shown opacity when a hide is reversed, and reaches full at one", [this]()
		{
			USKKBFlowViewWidgetTestDouble* View = MakeView();
			Reveal(*View, 1.f);
			Reveal(*View, 0.5f);
			Reveal(*View, 0.75f);
			TestEqual(TEXT("eased out from the turn"), View->Contents[0]->GetRenderOpacity(), 0.890625f, 1e-4f);
			Reveal(*View, 1.f);
			TestEqual(TEXT("full"), View->Contents[0]->GetRenderOpacity(), 1.f);
		});

		It("skips a null content entry", [this]()
		{
			USKKBFlowViewWidgetTestDouble* View = MakeView();
			View->Contents.Insert(nullptr, 0);
			Reveal(*View, 0.5f);
			TestEqual(TEXT("next entry"), View->Contents[1]->GetRenderOpacity(), 0.875f, 1e-4f);
		});

		It("is safe without contents", [this]()
		{
			USKKBFlowViewWidgetTestDouble* View = MakeView();
			View->Contents.Reset();
			Reveal(*View, 0.5f);
			TestEqual(TEXT("panel opacity"), View->GetRenderOpacity(), 1.f);
		});
	});
}

#endif
