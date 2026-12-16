#include "Flow/Tests/SKKBResultWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Flow/Tests/SKKBResultCardWidgetTestDouble.h"
#include "Record/SKKBRecordSubsystem.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"

void USKKBResultWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	USKKBButtonWidgetTestDouble* Action = WidgetTree->ConstructWidget<USKKBButtonWidgetTestDouble>(USKKBButtonWidgetTestDouble::StaticClass(), TEXT("Btn_Action"));
	Action->Assemble();
	Action->RunInitialized();
	Btn_Action = Action;

	USKKBResultCardWidgetTestDouble* CardPart = WidgetTree->ConstructWidget<USKKBResultCardWidgetTestDouble>(USKKBResultCardWidgetTestDouble::StaticClass(), TEXT("Card"));
	CardPart->Assemble();
	Card = CardPart;

	HeaderContent = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeaderContent"));
	StickerContent = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StickerContent"));
	ActionContent = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ActionContent"));
	CardContent = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CardContent"));

	for (UWidget* Part : TArray<UWidget*>{ Btn_Action, Card, HeaderContent, StickerContent, ActionContent, CardContent })
	{
		Column->AddChild(Part);
	}
}

bool USKKBResultWidgetTestDouble::ActionClickIsBound() const
{
	return Btn_Action->OnClicked.Contains(const_cast<USKKBResultWidgetTestDouble*>(this), TEXT("HandleActionClicked"));
}

USKKBResultCardWidgetTestDouble* USKKBResultWidgetTestDouble::CardDouble() const
{
	return static_cast<USKKBResultCardWidgetTestDouble*>(Card.Get());
}

bool USKKBResultWidgetTestDouble::IsListeningTo(const USKKBRecordSubsystem* Subsystem) const
{
	return Subsystem != nullptr
		&& Subsystem->OnPlayRecorded.Contains(const_cast<USKKBResultWidgetTestDouble*>(this), TEXT("HandlePlayRecorded"));
}
