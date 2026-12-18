#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "UI/Box/SKKBBoxLook.h"
#include "UI/Motion/SKKBMotionProfile.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Style/SKKBStyleProfile.h"
#include "SKKBButtonWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UViewFlowTiltBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSKKBButtonClicked);

/** Disabled wins; then pressed, then focused. */
SEIKANKYUBIN_API ESKKBUIState ResolveUIState(bool bDisabled, bool bFocused, bool bPressed);

/** The style of a hit-only button: it draws nothing and has no padding. */
SEIKANKYUBIN_API FButtonStyle MakeFlatButtonStyle();

/** The elevation token of each state. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBButtonElevations
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elevation") ESKKBElevation Default = ESKKBElevation::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elevation") ESKKBElevation Focus = ESKKBElevation::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elevation") ESKKBElevation Active = ESKKBElevation::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elevation") ESKKBElevation Disabled = ESKKBElevation::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elevation") ESKKBElevation DisabledFocus = ESKKBElevation::None;

	ESKKBElevation Get(ESKKBUIState State) const;
};

/**
 * The base of a button component. It owns the state (focus path, press, Disabled), tells it to every SKKB Box in its own widget tree,
 * fires On Clicked in every state and lifts itself inside the Tilt Box it sits in. Disabled is a UI state only: the button stays focusable.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBButtonWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button")
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button")
	FText IndexText;

	/** Without an icon the image keeps what the widget blueprint set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button")
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button", meta=(DisplayName="Disabled"))
	bool bDisabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elevation", meta=(ShowOnlyInnerProperties))
	FSKKBButtonElevations Elevation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion")
	FSKKBTransition ElevationTransition;

	/** The sound of a click on an enabled button that has a listener; a disabled or unbound button has its own sound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	ESKKBUISound ClickSound = ESKKBUISound::Confirm;

	/** The state every part shows in the designer; it has no effect in a running game. */
	UPROPERTY(EditAnywhere, Category="Preview")
	ESKKBUIState PreviewState = ESKKBUIState::Default;

	/** Fires in every state, Disabled too: the view guards the action. */
	UPROPERTY(BlueprintAssignable, Category="Button")
	FSKKBButtonClicked OnClicked;

	UFUNCTION(BlueprintCallable, Category="Button") void SetLabel(FText InLabel);
	UFUNCTION(BlueprintCallable, Category="Button") void SetIndexText(FText InIndexText);
	UFUNCTION(BlueprintCallable, Category="Button") void SetIcon(UTexture2D* InIcon);
	UFUNCTION(BlueprintCallable, Category="Button") void SetDisabled(bool bInDisabled);

	UFUNCTION(BlueprintPure, Category="Button") ESKKBUIState GetUIState() const;

	/** The focus and click target, for a view that sets a navigation rule or a default focus. */
	UFUNCTION(BlueprintPure, Category="Button") UButton* GetHit() const { return Hit; }

	/** Moves the shown elevation towards the target of the current state. */
	void AdvanceElevation(float DeltaSeconds);

	float GetShownElevation() const { return ShownElevation; }

	/** The nearest Tilt Box around this button, also through the user widgets that contain it. */
	UViewFlowTiltBox* FindTiltBox() const;

protected:
	/** The focus and click target. */
	UPROPERTY(BlueprintReadOnly, Category="Button", meta=(BindWidget))
	TObjectPtr<UButton> Hit;

	UPROPERTY(BlueprintReadOnly, Category="Button", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Label;

	UPROPERTY(BlueprintReadOnly, Category="Button", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Index;

	UPROPERTY(BlueprintReadOnly, Category="Button", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_Icon;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;

private:
	UFUNCTION() void HandleHitClicked();
	UFUNCTION() void HandleHitPressed();
	UFUNCTION() void HandleHitReleased();

	ESKKBUISound ResolveClickSound() const;
	void PushProps();
	void ShowState(bool bSnap);
	void StartElevationTowards(ESKKBUIState State, bool bSnap);
	void ApplyElevation();

	bool bFocused = false;
	bool bPressed = false;

	float ElevationFrom = 0.f;
	float ElevationTo = 0.f;
	float ShownElevation = 0.f;
	float ElevationElapsedSeconds = 0.f;
	float ElevationSeconds = 0.f;
	bool bElevationDone = true;
	bool bLiftApplied = false;
};
