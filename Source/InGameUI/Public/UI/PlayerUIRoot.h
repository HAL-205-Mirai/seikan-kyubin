#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerUIRoot.generated.h"

class UCanvasPanel;

/** One per local player: a full-screen canvas that every in-game UI layer is stretched across. */
UCLASS()
class INGAMEUI_API UPlayerUIRoot : public UUserWidget
{
	GENERATED_BODY()

public:
	void AddLayer(UUserWidget* Widget, int32 ZOrder);

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Canvas;
};
