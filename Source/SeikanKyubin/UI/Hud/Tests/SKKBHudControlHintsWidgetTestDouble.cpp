#include "UI/Hud/Tests/SKKBHudControlHintsWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"

void USKKBHudControlHintsWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Rows"));
	WidgetTree->RootWidget = Rows;
}
