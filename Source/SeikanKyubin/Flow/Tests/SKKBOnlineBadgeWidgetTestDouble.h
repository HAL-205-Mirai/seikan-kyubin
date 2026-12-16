#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBOnlineBadgeWidget.h"
#include "SKKBOnlineBadgeWidgetTestDouble.generated.h"

/**
 * An online badge with a widget tree built in C++ (one icon, one text), distinct test icons and colour tokens, and
 * the two seams: the record subsystem the test owns, and whether this counts as an editor session.
 */
UCLASS()
class USKKBOnlineBadgeWidgetTestDouble : public USKKBOnlineBadgeWidget
{
	GENERATED_BODY()

public:
	using USKKBOnlineBadgeWidget::Img_Status;
	using USKKBOnlineBadgeWidget::Txt_Status;

	/** What FindRecordSubsystem returns; null for a game instance without one. */
	UPROPERTY()
	TObjectPtr<USKKBRecordSubsystem> RecordSubsystem;

	bool bEditorSession = true;

	/** Builds the tree and gives the badge its two test icons and the tokens pop (online) and ink (offline). */
	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	void RunDestruct() { NativeDestruct(); }
	void RunPaletteChanged() { HandlePaletteChanged(); }

protected:
	virtual USKKBRecordSubsystem* FindRecordSubsystem() const override { return RecordSubsystem; }
	virtual bool IsEditorSession() const override { return bEditorSession; }
};
