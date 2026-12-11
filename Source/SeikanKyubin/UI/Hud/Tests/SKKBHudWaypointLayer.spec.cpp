#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "UI/Hud/SKKBHudWaypointLayerWidget.h"
#include "UI/Hud/SKKBHudWaypointWidget.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudWaypointLayerSpec, "SKKB.Hud.WaypointLayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBHudWaypointLayerSpec)

void FSKKBHudWaypointLayerSpec::Define()
{
#if WITH_EDITOR
	It("creates each marker of WBP_HudWaypointLayer on its canvas, auto sized at the top-left anchor, and reuses it", [this]()
	{
		UClass* LayerClass = LoadClass<USKKBHudWaypointLayerWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_HudWaypointLayer.WBP_HudWaypointLayer_C"));
		if (!TestNotNull(TEXT("WBP_HudWaypointLayer class"), LayerClass))
		{
			return;
		}
		USKKBHudWaypointLayerWidget* Layer = CreateWidget<USKKBHudWaypointLayerWidget>(GEditor->GetEditorWorldContext().World(), LayerClass);
		const TSharedRef<SWidget> LayerSlate = Layer->TakeWidget();
		if (!TestNotNull(TEXT("marker class"), Layer->MarkerClass.Get()) || !TestNotNull(TEXT("marker canvas"), Layer->MarkerCanvas.Get()))
		{
			return;
		}
		const int32 ChildrenBefore = Layer->MarkerCanvas->GetChildrenCount();

		USKKBHudWaypointWidget* Third = Layer->MarkerWidgetAt(2);
		TestEqual(TEXT("pool"), Layer->MarkerPool.Num(), 3);
		TestEqual(TEXT("canvas children"), Layer->MarkerCanvas->GetChildrenCount(), ChildrenBefore + 3);
		for (int32 Index = 0; Index < Layer->MarkerPool.Num(); ++Index)
		{
			const USKKBHudWaypointWidget* Marker = Layer->MarkerPool[Index];
			const UCanvasPanelSlot* Slot = Marker ? Cast<UCanvasPanelSlot>(Marker->Slot) : nullptr;
			if (!TestNotNull(*FString::Printf(TEXT("canvas slot %d"), Index), Slot))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("auto size %d"), Index), Slot->GetAutoSize());
			TestTrue(*FString::Printf(TEXT("top-left anchor %d"), Index), Slot->GetAnchors().Minimum.IsZero() && Slot->GetAnchors().Maximum.IsZero());
			TestTrue(*FString::Printf(TEXT("top-left alignment %d"), Index), Slot->GetAlignment().IsZero());
		}

		TestTrue(TEXT("an index in the pool reuses its marker"), Layer->MarkerWidgetAt(2) == Third);
		TestEqual(TEXT("no marker added on reuse"), Layer->MarkerPool.Num(), 3);
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS
