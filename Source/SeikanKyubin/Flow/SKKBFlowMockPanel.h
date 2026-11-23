#pragma once

#include "CoreMinimal.h"
#include "ViewFlowRevealPanel.h"
#include "SKKBFlowMockPanel.generated.h"

class UButton;

/** A wireframe flow panel: one button that goes to a view. */
UCLASS()
class SEIKANKYUBIN_API USKKBFlowMockPanel : public UViewFlowRevealPanel
{
	GENERATED_BODY()

public:
	/** The view the action button goes to. */
	UPROPERTY(EditDefaultsOnly, Category="Mock Panel")
	FName ActionView;

protected:
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UButton> ActionButton;

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual UWidget* GetFlowDefaultFocus() const override;

private:
	UFUNCTION()
	void HandleActionClicked();
};
