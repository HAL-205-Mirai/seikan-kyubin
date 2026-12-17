#include "UI/Button/Tests/SKKBHeroButtonWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/VerticalBox.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Box/SKKBBox.h"

void USKKBHeroButtonWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Hit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Hit"));
	Img_FillRing = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_FillRing"));
	Img_Chevrons = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Chevrons"));
	Box = WidgetTree->ConstructWidget<USKKBBox>(USKKBBox::StaticClass(), TEXT("Box"));
	Box->Look.Underline.bEnabled = true;
	for (UWidget* Part : TArray<UWidget*>{ Hit, Img_FillRing, Img_Chevrons, Box })
	{
		Column->AddChild(Part);
	}

	UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Plate/M_UIRing.M_UIRing"));
	RingMaterial = UMaterialInstanceDynamic::Create(Parent, this);
	Img_FillRing->SetBrushFromMaterial(RingMaterial);
}
