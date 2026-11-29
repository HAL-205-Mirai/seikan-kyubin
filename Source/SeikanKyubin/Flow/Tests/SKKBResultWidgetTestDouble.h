#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBResultWidget.h"
#include "SKKBResultWidgetTestDouble.generated.h"

/** A result view with a widget tree built in C++: the action button, the card and four content borders. */
UCLASS()
class USKKBResultWidgetTestDouble : public USKKBResultWidget
{
	GENERATED_BODY()

public:
	using USKKBResultWidget::Btn_Action;
	using USKKBResultWidget::Card;
	using USKKBResultWidget::HeaderContent;
	using USKKBResultWidget::StickerContent;
	using USKKBResultWidget::ActionContent;
	using USKKBResultWidget::CardContent;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	bool ActionClickIsBound() const;
	TArray<UWidget*> RevealContents() const { return GetRevealContents(); }
};
