#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Components/RetainerBox.h"
#include "Engine/World.h"
#include "Flow/SKKBFlowMockPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBFlowMockPanelSpec, "SKKB.Flow.MockPanel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	USKKBFlowMockPanel* CreatePanel(const TCHAR* ClassPath)
	{
		UClass* PanelClass = LoadClass<USKKBFlowMockPanel>(nullptr, ClassPath);
		return PanelClass ? CreateWidget<USKKBFlowMockPanel>(World, PanelClass) : nullptr;
	}

END_DEFINE_SPEC(FSKKBFlowMockPanelSpec)

void FSKKBFlowMockPanelSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	Describe("SetFlowReveal", [this]()
	{
		It("fades the content inside the tilt box and keeps the panel opaque", [this]()
		{
			USKKBFlowMockPanel* Panel = CreatePanel(TEXT("/Game/Flow/UI/WBP_FlowMock_Main.WBP_FlowMock_Main_C"));
			if (!TestNotNull(TEXT("main panel"), Panel))
			{
				return;
			}
			const UWidget* TiltContent = Cast<URetainerBox>(Panel->GetWidgetFromName(TEXT("TiltBox")))->GetContent();
			Panel->SetFlowReveal(0.25f, false);
			TestEqual(TEXT("panel opacity"), Panel->GetRenderOpacity(), 1.f);
			TestEqual(TEXT("content opacity"), TiltContent->GetRenderOpacity(), 0.25f);
			TestTrue(TEXT("still not interactive"), Panel->GetVisibility() == ESlateVisibility::HitTestInvisible);
			Panel->SetFlowReveal(0.f, false);
			TestTrue(TEXT("collapsed at 0"), Panel->GetVisibility() == ESlateVisibility::Collapsed);
		});

		It("fades the whole panel when there is no tilt box", [this]()
		{
			USKKBFlowMockPanel* Panel = CreatePanel(TEXT("/Game/Flow/UI/WBP_FlowMock_Result.WBP_FlowMock_Result_C"));
			if (!TestNotNull(TEXT("result panel"), Panel))
			{
				return;
			}
			Panel->SetFlowReveal(0.5f, false);
			TestEqual(TEXT("panel opacity"), Panel->GetRenderOpacity(), 0.5f);
		});
	});
}

#endif
