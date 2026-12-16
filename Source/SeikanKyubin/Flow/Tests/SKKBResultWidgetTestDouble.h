#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBResultWidget.h"
#include "SKKBResultWidgetTestDouble.generated.h"

class USKKBRecordSubsystem;
class USKKBResultCardWidgetTestDouble;

/**
 * A result view with a widget tree built in C++: the action button, the card (a card double) and four content borders.
 * Its record subsystem is the one the test sets, never a game instance's.
 */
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

	/** What FindRecordSubsystem returns; null stands for a game instance without a record subsystem. */
	UPROPERTY()
	TObjectPtr<USKKBRecordSubsystem> RecordForTest;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	void RunDestruct() { NativeDestruct(); }
	bool ActionClickIsBound() const;
	TArray<UWidget*> RevealContents() const { return GetRevealContents(); }

	/** The card double of the tree. */
	USKKBResultCardWidgetTestDouble* CardDouble() const;

	/** Whether Subsystem's OnPlayRecorded still calls this widget. */
	bool IsListeningTo(const USKKBRecordSubsystem* Subsystem) const;

protected:
	virtual USKKBRecordSubsystem* FindRecordSubsystem() const override { return RecordForTest; }
};
