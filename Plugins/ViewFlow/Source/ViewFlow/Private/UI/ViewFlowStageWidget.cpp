#include "UI/ViewFlowStageWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/RetainerBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ViewFlowLog.h"
#include "ViewFlowMath.h"
#include "ViewFlowSettings.h"

UViewFlowStageWidget::UViewFlowStageWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	IrisMaterial = FSoftObjectPath(TEXT("/ViewFlow/M_ViewFlowUIIris.M_ViewFlowUIIris"));
}

UUserWidget* UViewFlowStageWidget::AddPanel(const TSubclassOf<UUserWidget> PanelClass, const EViewFlowStageLayer Layer)
{
	UUserWidget* Panel = CreateWidget<UUserWidget>(this, PanelClass);
	UOverlay* LayerSlot = Layer == EViewFlowStageLayer::Menu ? MenuPanelSlot : WorldPanelSlot;
	UOverlaySlot* PanelSlot = LayerSlot->AddChildToOverlay(Panel);
	PanelSlot->SetHorizontalAlignment(HAlign_Fill);
	PanelSlot->SetVerticalAlignment(VAlign_Fill);
	return Panel;
}

void UViewFlowStageWidget::RemovePanel(UUserWidget* Panel)
{
	Panel->RemoveFromParent();
}

void UViewFlowStageWidget::SetIrisActive(const bool bActive)
{
	MenuLayer->SetRetainRendering(bActive);
	WorldLayer->SetRetainRendering(bActive);
}

void UViewFlowStageWidget::SetLayersShown(const bool bMenuShown, const bool bWorldShown)
{
	MenuLayer->SetVisibility(bMenuShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	WorldLayer->SetVisibility(bWorldShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UViewFlowStageWidget::SetIris(const FVector2D& CenterPx, const float RadiusPx, const bool bVisible)
{
	if (!IrisRing)
	{
		return;
	}
	const FBox2D Bounds = ViewFlowMath::IrisRingBounds(CenterPx, RadiusPx, UWidgetLayoutLibrary::GetViewportScale(this));
	// The ring keeps its brush size and is scaled by the render transform: an overlay slot clamps a larger child to its own size.
	const FVector2D BrushSize(IrisRing->GetBrush().GetImageSize());
	IrisRing->SetRenderTransformPivot(FVector2D::ZeroVector);
	IrisRing->SetRenderTransform(FWidgetTransform(Bounds.Min, Bounds.GetSize() / BrushSize, FVector2D::ZeroVector, 0.f));
	IrisRing->SetColorAndOpacity(IrisRingColor);
	IrisRing->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UViewFlowStageWidget::SetDebugOutline(const bool bVisible)
{
#if !UE_BUILD_SHIPPING
	if (DebugOutline)
	{
		DebugOutline->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
#endif
}

void UViewFlowStageWidget::SetUpIrisLayer(URetainerBox& Layer, const float Side)
{
	Layer.SetRetainRendering(false);
	UMaterialInterface* Base = IrisMaterial.LoadSynchronous();
	if (!Base)
	{
		UE_LOG(LogViewFlow, Error, TEXT("The iris material '%s' does not load."), *IrisMaterial.ToString());
		return;
	}
	// A dynamic instance is passed in because a retainer box makes a new one from a plain material on every property sync, which drops Side.
	UMaterialInstanceDynamic* Effect = UMaterialInstanceDynamic::Create(Base, this);
	Effect->SetScalarParameterValue(TEXT("Side"), Side);
	Layer.SetEffectMaterial(Effect);
}

void UViewFlowStageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	const FIntPoint DesignSize = GetDefault<UViewFlowSettings>()->DesignSize;
	MenuStage->SetWidthOverride(DesignSize.X);
	MenuStage->SetHeightOverride(DesignSize.Y);
	WorldStage->SetWidthOverride(DesignSize.X);
	WorldStage->SetHeightOverride(DesignSize.Y);
}

bool UViewFlowStageWidget::Initialize()
{
	// NativeOnInitialized does not run for a widget created without a player context, so the layers are set up here.
	const bool bFirstInitialization = Super::Initialize();
	if (bFirstInitialization)
	{
		SetUpIrisLayer(*MenuLayer, 1.f);
		SetUpIrisLayer(*WorldLayer, 0.f);
	}
	return bFirstInitialization;
}
