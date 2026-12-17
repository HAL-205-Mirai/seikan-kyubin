#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBHudControlHintsWidget.generated.h"

class UPanelWidget;

/**
 * The gameplay control hints: five rows of a pad key and a caption, drawn through a retainer box that adds a soft shadow.
 * A retainer applies an inherited opacity twice, so the HUD's round fade goes on the retained rows through SetReveal.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudControlHintsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Sets the render opacity of the rows, the retained content. */
	void SetReveal(float Opacity);

protected:
	UPROPERTY(BlueprintReadOnly, Category="Control Hints", meta=(BindWidget))
	TObjectPtr<UPanelWidget> Rows;
};
