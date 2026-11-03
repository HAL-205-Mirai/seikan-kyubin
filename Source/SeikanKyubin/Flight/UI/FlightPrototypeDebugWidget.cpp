#include "Flight/UI/FlightPrototypeDebugWidget.h"
#include "Flight/UI/FlightWidgets.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Flight/Ship/ShipPawn.h"
#include "Delivery/DeliveryPrototype.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SpinBox.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"

namespace {
    const float Low[8]={1,1,5,10,10,0,.2f,0};
    const float High[8]={200,300,300,360,1000,500,10,720};
    const float Defaults[8]={35,60,100,100,180,80,4.8f,180};
    ADeliveryPrototype* Director(const UObject* Context) { return Cast<ADeliveryPrototype>(UGameplayStatics::GetActorOfClass(Context,ADeliveryPrototype::StaticClass())); }
}
void UFlightPrototypeDebugWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();SetIsFocusable(true);
    auto* Canvas=WidgetTree->ConstructWidget<UCanvasPanel>();WidgetTree->RootWidget=Canvas;
    auto* Panel=WidgetTree->ConstructWidget<UBorder>();Panel->SetBrushColor(FLinearColor(.018f,.03f,.055f,.96f));Panel->SetPadding(FMargin(18));
    auto* PanelSlot=Canvas->AddChildToCanvas(Panel);PanelSlot->SetPosition(FVector2D(24,110));PanelSlot->SetSize(FVector2D(530,590));
    auto* Column=WidgetTree->ConstructWidget<UVerticalBox>();Panel->SetContent(Column);
    Column->AddChildToVerticalBox(FlightWidgets::MakeText(WidgetTree,TEXT("FLIGHT / CARGO LAB"),24,FlightWidgets::AccentColor));
    Column->AddChildToVerticalBox(FlightWidgets::MakeText(WidgetTree,TEXT("Live values | F2 / R3 close | session only"),16));
    const TCHAR* Labels[8]={TEXT("Pad acceleration (m/s2)"),TEXT("Pad release decel (m/s2)"),TEXT("Pad max speed (m/s)"),TEXT("Pad camera speed (deg/s)"),TEXT("Cargo speed (m/s)"),TEXT("Cargo acceleration (m/s2)"),TEXT("Cargo size (m)"),TEXT("Random spin limit (deg/s)")};
    for (int32 I=0;I<8;++I) {
        auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,6));
        auto* LabelBox=WidgetTree->ConstructWidget<USizeBox>();LabelBox->SetWidthOverride(325);LabelBox->SetContent(FlightWidgets::MakeText(WidgetTree,Labels[I],18));Row->AddChildToHorizontalBox(LabelBox);
        auto* Field=WidgetTree->ConstructWidget<USpinBox>(USpinBox::StaticClass(),FName(*FString::Printf(TEXT("TuneValue%d"),I)));
        FSlateFontInfo ValueFont=Field->GetFont();ValueFont.Size=18;Field->SetFont(ValueFont);Field->SetForegroundColor(FSlateColor(FLinearColor(.02f,.02f,.04f)));
        Field->SetMaxFractionalDigits(1);Field->SetMinFractionalDigits(0);Field->SetMinValue(Low[I]);Field->SetMaxValue(High[I]);Field->SetMinSliderValue(Low[I]);Field->SetMaxSliderValue(High[I]);Field->SetDelta(I==6 ? .1f : 1.0f);
        Field->SetValue(Defaults[I]);Fields.Add(Field);Row->AddChildToHorizontalBox(Field)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
    Fields[0]->OnValueChanged.AddDynamic(this,&UFlightPrototypeDebugWidget::Change0);
    Fields[1]->OnValueChanged.AddDynamic(this,&UFlightPrototypeDebugWidget::Change1);
    Fields[2]->OnValueChanged.AddDynamic(this,&UFlightPrototypeDebugWidget::Change2);
    Fields[3]->OnValueChanged.AddDynamic(this,&UFlightPrototypeDebugWidget::Change3);
    Fields[4]->OnValueChanged.AddDynamic(this,&UFlightPrototypeDebugWidget::Change4);
    Fields[5]->OnValueChanged.AddDynamic(this,&UFlightPrototypeDebugWidget::Change5);
    Fields[6]->OnValueChanged.AddDynamic(this,&UFlightPrototypeDebugWidget::Change6);
    Fields[7]->OnValueChanged.AddDynamic(this,&UFlightPrototypeDebugWidget::Change7);
    Status=FlightWidgets::MakeText(WidgetTree,TEXT(""),17);Column->AddChildToVerticalBox(Status);
    Column->AddChildToVerticalBox(FlightWidgets::MakeText(WidgetTree,TEXT("PAD: LX turn / RX-RY view / RT hold / A fire\nDPAD up constant, down accelerating\nKeyboard unchanged: V fire, 1/2 cargo type"),16));
    auto* Buttons=WidgetTree->ConstructWidget<UHorizontalBox>();Column->AddChildToVerticalBox(Buttons)->SetPadding(FMargin(0,12));
    auto* Reset=WidgetTree->ConstructWidget<UButton>();Reset->SetContent(FlightWidgets::MakeText(WidgetTree,TEXT("Reset defaults"),18));Buttons->AddChildToHorizontalBox(Reset)->SetPadding(FMargin(0,0,20,0));Reset->OnClicked.AddDynamic(this,&UFlightPrototypeDebugWidget::ResetDefaults);
    auto* Close=WidgetTree->ConstructWidget<UButton>();Close->SetContent(FlightWidgets::MakeText(WidgetTree,TEXT("Close / resume input"),18));Buttons->AddChildToHorizontalBox(Close);Close->OnClicked.AddDynamic(this,&UFlightPrototypeDebugWidget::ClosePanel);
}
float UFlightPrototypeDebugWidget::GetDebugValue(int32 I) const
{
    // The pad rows read the Gamepad* tuning, AShipPawn state the plugin ship does not have; they fall to the defaults.
    const auto* Ship=Cast<AShipPawn>(GetOwningPlayerPawn());const auto* D=Director(this);
    switch(I) {
        case 0:return Ship ? Ship->GamepadAccelerationMs : Defaults[I];case 1:return Ship ? Ship->GamepadDecelerationMs : Defaults[I];
        case 2:return Ship ? Ship->GamepadMaxSpeedMs : Defaults[I];case 3:return Ship ? Ship->GamepadViewSpeedDeg : Defaults[I];
        case 4:return D ? D->ForwardCargoSpeedMs : Defaults[I];case 5:return D ? D->ForwardCargoAccelerationMs : Defaults[I];
        case 6:return D ? D->ForwardCargoSizeM*FMath::Clamp(D->CargoVisualMultiplier,1.0f,8.0f) : Defaults[I];case 7:return D ? D->ForwardCargoSpinDeg : Defaults[I];default:return 0;
    }
}
void UFlightPrototypeDebugWidget::SetDebugValue(int32 I,float V)
{
    if (bRefreshing || I<0 || I>=8) return;V=FMath::Clamp(V,Low[I],High[I]);
    // The pad rows write the Gamepad* tuning on AShipPawn only; the plugin ship does not carry it and is left alone.
    auto* Ship=Cast<AShipPawn>(GetOwningPlayerPawn());auto* D=Director(this);
    if (Ship) switch(I) {case 0:Ship->GamepadAccelerationMs=V;break;case 1:Ship->GamepadDecelerationMs=V;break;case 2:Ship->GamepadMaxSpeedMs=V;break;case 3:Ship->GamepadViewSpeedDeg=V;break;}
    if (D) switch(I) {case 4:D->ForwardCargoSpeedMs=V;break;case 5:D->ForwardCargoAccelerationMs=V;break;case 6:D->ForwardCargoSizeM=V/FMath::Clamp(D->CargoVisualMultiplier,1.0f,8.0f);break;case 7:D->ForwardCargoSpinDeg=V;break;}
}
void UFlightPrototypeDebugWidget::RefreshValues() { bRefreshing=true;for(int32 I=0;I<Fields.Num();++I) Fields[I]->SetValue(GetDebugValue(I));bRefreshing=false; }
void UFlightPrototypeDebugWidget::ResetDefaults() { for(int32 I=0;I<8;++I) SetDebugValue(I,Defaults[I]);RefreshValues(); }
void UFlightPrototypeDebugWidget::ClosePanel() { if (auto* PC=Cast<AFCSPlayerController>(GetOwningPlayer())) PC->TogglePrototypeDebug(); }
void UFlightPrototypeDebugWidget::NativeTick(const FGeometry& Geometry,float Dt)
{
    // The panel prototypes the old ship (the Gamepad* rows above), so it reads the AShipPawn pawn only.
    Super::NativeTick(Geometry,Dt);const auto* Ship=Cast<AShipPawn>(GetOwningPlayerPawn());const auto* D=Director(this);
    if (Status) Status->SetText(FText::FromString(FString::Printf(TEXT("Speed %.1f m/s | Cargo: %s"),Ship ? Ship->GetVelocity().Size()/100 : 0,D && D->ForwardCargoMode ? TEXT("ACCELERATING") : TEXT("CONSTANT"))));
}
