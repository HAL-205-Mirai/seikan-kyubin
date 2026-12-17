#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/RetainerBox.h"
#include "UI/Hud/SKKBHudWidget.h"
#include "ViewFlowAsset.h"
#include "ViewFlowInterfaces.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudFlowSpec, "SKKB.Hud.Flow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	USKKBHudWidget* Hud = nullptr;
END_DEFINE_SPEC(FSKKBHudFlowSpec)

void FSKKBHudFlowSpec::Define()
{
#if WITH_EDITOR
	BeforeEach([this]()
	{
		UClass* HudClass = LoadClass<USKKBHudWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_Hud.WBP_Hud_C"));
		Hud = HudClass ? CreateWidget<USKKBHudWidget>(GEditor->GetEditorWorldContext().World(), HudClass) : nullptr;
	});

	AfterEach([this]()
	{
		Hud = nullptr;
	});

	It("is the widget the flow shows in the gameplay view, and in no other view", [this]()
	{
		const UViewFlowAsset* Flow = LoadObject<UViewFlowAsset>(nullptr, TEXT("/Game/Flow/DA_SKKB_Flow.DA_SKKB_Flow"));
		if (!TestNotNull(TEXT("flow"), Flow) || !TestNotNull(TEXT("hud"), Hud))
		{
			return;
		}
		for (const FViewFlowView& View : Flow->Views)
		{
			const bool bShowsHud = View.ExistingWidget.LoadSynchronous() == Hud->GetClass();
			TestEqual(FString::Printf(TEXT("view '%s' shows the HUD"), *View.Id.ToString()), bShowsHud, View.Id == TEXT("gameplay"));
		}
	});

	It("collapses out of its view and shows without taking input in it", [this]()
	{
		if (!TestTrue(TEXT("the flow can drive the HUD"), Hud && Hud->Implements<UViewFlowRevealable>()))
		{
			return;
		}
		IViewFlowRevealable::Execute_SetFlowReveal(Hud, 0.f, false);
		TestEqual(TEXT("visibility out of the view"), Hud->GetVisibility(), ESlateVisibility::Collapsed);
		TestEqual(TEXT("opacity out of the view"), Hud->GetRenderOpacity(), 0.f);
		IViewFlowRevealable::Execute_SetFlowReveal(Hud, 1.f, true);
		TestEqual(TEXT("visibility in the view"), Hud->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("opacity in the view"), Hud->GetRenderOpacity(), 1.f);
	});

	It("draws through the iris only while the iris is over it", [this]()
	{
		URetainerBox* Iris = Hud ? Hud->WidgetTree->FindWidget<URetainerBox>(TEXT("IrisRetainer")) : nullptr;
		if (!TestNotNull(TEXT("iris retainer"), Iris) || !TestTrue(TEXT("the flow can drive the HUD"), Hud->Implements<UViewFlowRevealable>()))
		{
			return;
		}
		TestNotNull(TEXT("iris material"), Iris->GetEffectMaterialInterface());
		TestFalse(TEXT("retained before the iris"), Iris->IsRetainRendering());
		IViewFlowRevealable::Execute_SetFlowIrisActive(Hud, true);
		TestTrue(TEXT("retained under the iris"), Iris->IsRetainRendering());
		IViewFlowRevealable::Execute_SetFlowIrisActive(Hud, false);
		TestFalse(TEXT("retained after the iris"), Iris->IsRetainRendering());
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS
