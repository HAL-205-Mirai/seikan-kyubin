#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "ViewFlowMath.h"
#include "ViewFlowUISubsystem.generated.h"

class AViewFlowDirector;
class FViewFlowGamepadFocusProcessor;
class UUserWidget;
class UViewFlowStageWidget;

/** Owns the flow's stage and panels for one local player, and drives the panels from the director's frames. */
UCLASS()
class VIEWFLOW_API UViewFlowUISubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** Updates the panels after each frame the director applies, and removes the stage and panels when it ends play. */
	void AttachDirector(AViewFlowDirector& Director);

	/** Creates the stage on the first call. Null when it cannot be created. */
	UViewFlowStageWidget* GetOrCreateStage();

	/** The panel of the class, created in the layer of the stage on the first call. */
	UUserWidget* ShowPanel(TSubclassOf<UUserWidget> PanelClass, EViewFlowStageLayer Layer = EViewFlowStageLayer::Menu);

	UUserWidget* FindPanel(TSubclassOf<UUserWidget> PanelClass) const;

	UViewFlowStageWidget* GetStage() const { return Stage; }

	/** Restores the focus of the interactive panels when a gamepad key is pressed. Other keys do nothing. Returns true when a focus was restored, so the key is consumed. */
	bool HandleKeyDown(const FKey& Key);

	virtual void Deinitialize() override;

protected:
	/** Creates the stage from the project settings and adds it to the player's screen. */
	virtual UViewFlowStageWidget* CreateStage();

private:
	UFUNCTION()
	void HandleDirectorEndPlay(AActor* DirectorActor, EEndPlayReason::Type EndPlayReason);

	struct FPanelFrame;

	void UpdatePanels();
	/** Drives the panels, or the existing widgets, of the views; each class is driven once. */
	void DriveWidgets(const FPanelFrame& Frame, const AViewFlowDirector& Flowing, bool bExisting);
	void DriveFill(const FPanelFrame& Frame, const AViewFlowDirector& Flowing);
	/** Calls SetFlowIrisActive on the widget when its last call differs from whether the iris runs. */
	void NotifyIrisActive(UUserWidget& Widget);
	void UpdateLayers(const AViewFlowDirector& Flowing);
	UUserWidget* FindDrivenWidget(TSubclassOf<UUserWidget> WidgetClass, bool bExisting, const AViewFlowDirector& Flowing);
	void RemoveStageAndPanels();

	TWeakObjectPtr<AViewFlowDirector> Director;

	/** Sees key presses while the focus is outside the stage: a widget only gets key events when the focus is inside it. */
	TSharedPtr<FViewFlowGamepadFocusProcessor> GamepadFocusProcessor;

	UPROPERTY(Transient)
	TObjectPtr<UViewFlowStageWidget> Stage;

	/** The stage class did not load once; it is not retried every frame. */
	bool bStageClassMissing = false;

	UPROPERTY(Transient)
	TMap<TSubclassOf<UUserWidget>, TObjectPtr<UUserWidget>> Panels;

	TMap<TSubclassOf<UUserWidget>, TWeakObjectPtr<UUserWidget>> ExistingWidgets;

	/** Whether the cover of the last frame was between 0 and 1. */
	bool bIrisActive = false;

	/** The widgets that were last told the iris is active. */
	TSet<TWeakObjectPtr<UUserWidget>> IrisNotifiedWidgets;

	/** The widgets and targets the last frame filled, to set back to 0 when the transition completes. */
	TArray<TTuple<TWeakObjectPtr<UObject>, FName>> FilledTargets;
};
