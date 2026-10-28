#include "Delivery/OrbitSession.h"
#include "Delivery/DeliveryPrototype.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanelSlot.h"
#include "Styling/CoreStyle.h"
void UOrbitMenuButton::Activate() { if (Director) Director->HandleSessionAction(Action); }
void UOrbitSessionMenu::AddAction(const FString& Label,int32 Action,bool Enabled) {
 auto* Button=WidgetTree->ConstructWidget<UOrbitMenuButton>();Button->Director=Director;Button->Action=Action;
 Button->SetIsEnabled(Enabled);Button->SetBackgroundColor(FLinearColor(.07f,.16f,.24f,.95f));
 Button->OnClicked.AddDynamic(Button,&UOrbitMenuButton::Activate);
 auto* Text=WidgetTree->ConstructWidget<UTextBlock>();Text->SetText(FText::FromString(Label));
 Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular",19));Text->SetColorAndOpacity(FSlateColor(FLinearColor(.8f,.95f,1)));
 auto* Content=Cast<UButtonSlot>(Button->AddChild(Text));Content->SetPadding(FMargin(20,12));auto* RowSlot=Rows->AddChildToVerticalBox(Button);RowSlot->SetPadding(FMargin(8,7));
 if (!First && Enabled) First=Button;
}
void UOrbitSessionMenu::Rebuild(int32 Page) {
 if (!WidgetTree || !Director) return;
 First=nullptr;
 auto* Canvas=Cast<UCanvasPanel>(WidgetTree->RootWidget);
 if (!Canvas) {Canvas=WidgetTree->ConstructWidget<UCanvasPanel>();WidgetTree->RootWidget=Canvas;}
 Canvas->ClearChildren();
 auto* Panel=WidgetTree->ConstructWidget<UBorder>();Panel->SetBrushColor(FLinearColor(.012f,.025f,.045f,.92f));Panel->SetPadding(FMargin(22));
 auto* Place=Canvas->AddChildToCanvas(Panel);Place->SetAnchors(FAnchors(.07f,.08f));Place->SetAutoSize(true);
 auto* Width=WidgetTree->ConstructWidget<USizeBox>();Width->SetWidthOverride(510);Panel->SetContent(Width);
 Rows=WidgetTree->ConstructWidget<UVerticalBox>();Width->SetContent(Rows);
 auto* Title=WidgetTree->ConstructWidget<UTextBlock>();Title->SetText(FText::FromString(TEXT("ORBIT / EXPRESS")));
 Title->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",32));Title->SetColorAndOpacity(FLinearColor(.35f,.9f,1));Rows->AddChildToVerticalBox(Title);
 Status=WidgetTree->ConstructWidget<UTextBlock>();Status->SetAutoWrapText(true);Status->SetFont(FCoreStyle::GetDefaultFontStyle("Regular",15));
 Status->SetText(FText::FromString(Page==1 ? TEXT("LOAD SAVE / 读取存档") : Page==2 ? TEXT("SAVE GAME / 保存存档") : TEXT("DELIVER. UPGRADE. EXPLORE.")));Rows->AddChildToVerticalBox(Status);
 if (Page==1 || Page==2) {
   for (int32 I=0;I<4;++I) {
     if (Page==2 && I==0) continue;
     AddAction(Director->GetSessionDescription(I),(Page==1 ? 100 : 200)+I,Page==2 || Director->HasSession(I));
   }
   AddAction(TEXT("BACK / 返回"),9);
 } else {
   AddAction(TEXT("CONTINUE / 继续游戏"),1,Director->bSessionStarted || Director->HasSession(0) || Director->HasSession(-1));
   AddAction(Director->bNewGameConfirm ? TEXT("CONFIRM NEW GAME / 再按一次重置自动存档") : TEXT("NEW GAME / 新游戏"),2);
   AddAction(TEXT("LOAD SAVE / 读取存档"),3);
   if (Director->bSessionStarted) AddAction(TEXT("SAVE GAME / 保存存档"),4);
   AddAction(TEXT("SETTINGS / 设置"),5);AddAction(TEXT("QUIT / 退出游戏"),6);
 }
 InvalidateLayoutAndVolatility();
 if (First) First->SetKeyboardFocus();
}
