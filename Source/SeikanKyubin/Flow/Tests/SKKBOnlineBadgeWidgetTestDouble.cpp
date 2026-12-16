#include "Flow/Tests/SKKBOnlineBadgeWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"

void USKKBOnlineBadgeWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Img_Status = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Status"));
	Txt_Status = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Status"));
	Column->AddChild(Img_Status);
	Column->AddChild(Txt_Status);

	OnlineIcon = NewObject<UTexture2D>(this, TEXT("TestOnlineIcon"));
	OfflineIcon = NewObject<UTexture2D>(this, TEXT("TestOfflineIcon"));
	OnlineColorToken = TEXT("pop");
	OfflineColorToken = TEXT("ink");
}
