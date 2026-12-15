#include "UI/Hud/Tests/SKKBSpeedMeterWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/SizeBox.h"
#include "UI/Style/SKKBText.h"

void USKKBSpeedMeterWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	const auto AddImage = [&](TObjectPtr<UImage>& Target, const TCHAR* Name)
	{
		Target = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
		Root->AddChild(Target);
	};
	const auto AddClip = [&](TObjectPtr<USizeBox>& Target, const TCHAR* Name)
	{
		Target = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), Name);
		Root->AddChild(Target);
	};
	const auto AddText = [&](TObjectPtr<USKKBText>& Target, const TCHAR* Name)
	{
		Target = WidgetTree->ConstructWidget<USKKBText>(USKKBText::StaticClass(), Name);
		Root->AddChild(Target);
	};

	AddImage(Img_Glow, TEXT("Img_Glow"));
	AddImage(Img_Shadow, TEXT("Img_Shadow"));
	AddImage(Img_BarTrack,TEXT("Img_BarTrack"));
	AddClip(Clip_BarFill, TEXT("Clip_BarFill"));
	AddImage(Img_BarFill, TEXT("Img_BarFill"));
	AddImage(Img_DriftTrack, TEXT("Img_DriftTrack"));
	AddClip(Clip_DriftFill, TEXT("Clip_DriftFill"));
	AddImage(Img_DriftFill, TEXT("Img_DriftFill"));
	AddImage(Img_BarFrame, TEXT("Img_BarFrame"));
	AddImage(Img_DialFrame, TEXT("Img_DialFrame"));
	AddImage(Img_DialRing, TEXT("Img_DialRing"));
	AddImage(Img_DialSpeed, TEXT("Img_DialSpeed"));
	AddImage(Img_DialFace, TEXT("Img_DialFace"));
	AddText(Txt_Speed, TEXT("Txt_Speed"));
	AddText(Txt_Unit, TEXT("Txt_Unit"));
}
