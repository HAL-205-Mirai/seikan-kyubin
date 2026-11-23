#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "ViewFlowTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FViewFlowRevealPanelSpec, "ViewFlow.Panel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	UViewFlowTestPanel* Panel = nullptr;

END_DEFINE_SPEC(FViewFlowRevealPanelSpec)

void FViewFlowRevealPanelSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		Panel = CreateWidget<UViewFlowTestPanel>(World);
		TestNotNull(TEXT("panel"), Panel);
	});

	AfterEach([this]()
	{
		Panel = nullptr;
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	Describe("SetFlowReveal", [this]()
	{
		It("collapses the panel at progress 0", [this]()
		{
			Panel->SetFlowReveal(0.f, false);
			TestTrue(TEXT("visibility"), Panel->GetVisibility() == ESlateVisibility::Collapsed);
			TestEqual(TEXT("opacity"), Panel->GetRenderOpacity(), 0.f);
			TestFalse(TEXT("interactive"), Panel->IsFlowInteractive());
		});

		It("shows a fading panel without hit testing", [this]()
		{
			Panel->SetFlowReveal(0.5f, false);
			TestTrue(TEXT("visibility"), Panel->GetVisibility() == ESlateVisibility::HitTestInvisible);
			TestEqual(TEXT("opacity"), Panel->GetRenderOpacity(), 0.5f);
			TestEqual(TEXT("reveal"), Panel->GetFlowReveal(), 0.5f);
		});

		It("makes an interactive panel hit testable", [this]()
		{
			Panel->SetFlowReveal(1.f, true);
			TestTrue(TEXT("visibility"), Panel->GetVisibility() == ESlateVisibility::SelfHitTestInvisible);
			TestEqual(TEXT("opacity"), Panel->GetRenderOpacity(), 1.f);
			TestTrue(TEXT("interactive"), Panel->IsFlowInteractive());
		});
	});
}

#endif
