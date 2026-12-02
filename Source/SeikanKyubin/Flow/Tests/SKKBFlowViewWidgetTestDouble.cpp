#include "Flow/Tests/SKKBFlowViewWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"

void USKKBFlowViewWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	for (const TCHAR* Name : { TEXT("ContentA"), TEXT("ContentB") })
	{
		UBorder* Content = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		Column->AddChild(Content);
		Contents.Add(Content);
	}
}

TArray<UWidget*> USKKBFlowViewWidgetTestDouble::GetRevealContents() const
{
	TArray<UWidget*> Result;
	for (const TObjectPtr<UWidget>& Content : Contents)
	{
		Result.Add(Content);
	}
	return Result;
}
