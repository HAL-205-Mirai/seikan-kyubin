#include "UI/PlayerUIRoot.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"

void UPlayerUIRoot::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Without a root widget RebuildWidget falls back to a zero-size SSpacer, and a paint-only layer then never draws.
	Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Canvas;
	Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UPlayerUIRoot::AddLayer(UUserWidget* Widget, int32 ZOrder)
{
	if (!Canvas || !Widget)
	{
		UE_LOG(LogTemp, Warning, TEXT("PlayerUIRoot::AddLayer called without a canvas or a widget."));
		return;
	}

	// A paint-only layer has zero desired size, so it must be stretched rather than sized to content.
	UCanvasPanelSlot* LayerSlot = Canvas->AddChildToCanvas(Widget);
	if (!LayerSlot)
	{
		UE_LOG(LogTemp, Warning, TEXT("PlayerUIRoot::AddLayer could not add %s to the canvas."), *GetNameSafe(Widget));
		return;
	}
	LayerSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	LayerSlot->SetOffsets(FMargin(0.f));
	LayerSlot->SetAutoSize(false);
	LayerSlot->SetZOrder(ZOrder);
}
