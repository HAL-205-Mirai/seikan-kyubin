#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ViewFlowMath.h"
#include "ViewFlowStageWidget.generated.h"

class UBorder;
class UImage;
class UMaterialInterface;
class UOverlay;
class URetainerBox;
class UScaleBox;
class USizeBox;

/**
 * The full-screen widget every flow panel is added to: a design-size stage that scales to fit the screen.
 * Panels sit in the menu layer (outside the iris) or the world layer (inside it); during the iris both layers
 * retain their rendering and the iris material masks them.
 */
UCLASS()
class VIEWFLOW_API UViewFlowStageWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UViewFlowStageWidget(const FObjectInitializer& ObjectInitializer);

	/** Creates the panel inside the layer and fills the layer with it. */
	UUserWidget* AddPanel(TSubclassOf<UUserWidget> PanelClass, EViewFlowStageLayer Layer = EViewFlowStageLayer::Menu);

	void RemovePanel(UUserWidget* Panel);

	/** Outlines the stage's design-size frame. Does nothing in a Shipping build. */
	void SetDebugOutline(bool bVisible);

	/** Draws the ring just outside the iris circle of CenterPx and RadiusPx, in viewport pixels, or hides it. */
	void SetIris(const FVector2D& CenterPx, float RadiusPx, bool bVisible);

	/** Turns the retained rendering of both layers on or off; the iris material only masks while it is on. */
	void SetIrisActive(bool bActive);

	void SetLayersShown(bool bMenuShown, bool bWorldShown);

	/** The material both layers draw their retained rendering with; its Side parameter is set per layer. */
	UPROPERTY(EditDefaultsOnly, Category = "Iris")
	TSoftObjectPtr<UMaterialInterface> IrisMaterial;

	/** The tint of the iris ring: the theme accent. */
	UPROPERTY(EditAnywhere, Category = "Iris Ring")
	FLinearColor IrisRingColor = FLinearColor(FColor(71, 231, 255));

protected:
	virtual bool Initialize() override;
	virtual void NativeOnInitialized() override;

private:
	/** Draws the layer's retained rendering through the iris material, outside the circle for Side 1 and inside for Side 0. */
	void SetUpIrisLayer(URetainerBox& Layer, float Side);

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<URetainerBox> MenuLayer;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UScaleBox> MenuStageScale;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<USizeBox> MenuStage;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UOverlay> MenuPanelSlot;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<URetainerBox> WorldLayer;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UScaleBox> WorldStageScale;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<USizeBox> WorldStage;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UOverlay> WorldPanelSlot;

	/** Sits on top of the layers, outside the scale box: it works in viewport pixels. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UImage> IrisRing;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UBorder> DebugOutline;
};
