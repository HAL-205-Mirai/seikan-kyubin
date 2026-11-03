#include "Flight/UI/KeyOverlayWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Ship/FlightShipQuery.h"
#include "Flight/UI/BindingDisplay.h"
#include "Flight/UI/FlightWidgets.h"

namespace
{
	const FLinearColor& TitleColor = FlightWidgets::AccentColor;
	const FLinearColor LabelColor(0.75f, 0.75f, 0.75f, 1.f);
	constexpr int32 TextSize = 13;
}

void UKeyOverlayWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// A full-screen frame holding the panel in its top-right corner; the whole widget is click-through.
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
	Frame->SetBrushColor(FLinearColor::Transparent);
	Frame->SetPadding(FMargin(16.f));
	Frame->SetHorizontalAlignment(HAlign_Right);
	Frame->SetVerticalAlignment(VAlign_Top);
	WidgetTree->RootWidget = Frame;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.45f));
	Panel->SetPadding(FMargin(12.f, 8.f));
	Frame->SetContent(Panel);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);
	Title = FlightWidgets::MakeText(WidgetTree, FString(), TextSize + 1, TitleColor);
	Column->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	Lines = WidgetTree->ConstructWidget<UGridPanel>(UGridPanel::StaticClass(), TEXT("Lines"));
	Column->AddChildToVerticalBox(Lines);
	RespawnRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RespawnRow"));
	RespawnText = FlightWidgets::MakeText(WidgetTree, FString(), TextSize, TitleColor);
	RespawnRow->AddChildToHorizontalBox(RespawnText)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	RespawnBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("RespawnBar"));
	RespawnBar->SetFillColorAndOpacity(TitleColor);
	UHorizontalBoxSlot* BarSlot = RespawnRow->AddChildToHorizontalBox(RespawnBar);
	BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	BarSlot->SetVerticalAlignment(VAlign_Center);
	Column->AddChildToVerticalBox(RespawnRow)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	RespawnRow->SetVisibility(ESlateVisibility::Collapsed);

	// The widget stays on (click-through) so it keeps ticking; only the panel is hidden, until the first refresh.
	SetVisibility(ESlateVisibility::HitTestInvisible);
	Panel->SetVisibility(ESlateVisibility::Collapsed);
}

void UKeyOverlayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Refresh();
}

bool UKeyOverlayWidget::IsShowing() const
{
	return IsInViewport() && Panel && Panel->GetVisibility() != ESlateVisibility::Collapsed && !ShownText.IsEmpty();
}

void UKeyOverlayWidget::Refresh()
{
	if (!Panel)
	{
		return; // before the tree is built
	}
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	const UFlightInputSettings* Settings = Player ? Player->GetSubsystem<UFlightInputSettings>() : nullptr;
	const IFlightShipQuery* Ship = Cast<IFlightShipQuery>(GetOwningPlayerPawn());
	// Hidden with no ship, on a ship without control modes (the plugin ship: the overlay lists the prototype's keys),
	// while the delivery HUD drives the screen, and when the overlay is switched off.
	if (!Settings || !Ship || !Ship->HasControlModes() || Ship->IsDeliveryHUDActive() || !Settings->IsKeyOverlayVisible())
	{
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		ShownText.Reset();
		return;
	}
	Panel->SetVisibility(ESlateVisibility::HitTestInvisible);

	const EShipControlMode Mode = Ship->GetControlMode();
	const EBindingDevice Device = Settings->GetActiveDevice();
	const EFlightLanguage Language = Settings->GetLanguage();
	const float RespawnProgress = Ship->GetRespawnProgress();
	RespawnRow->SetVisibility(RespawnProgress > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	RespawnBar->SetPercent(RespawnProgress);
	RespawnText->SetText(FText::FromString(FlightText::Get(EFlightText::Respawn, Language)));
	const TMap<FName, FKey> Keys = Settings->GetCurrentKeys();
	const FString Text = BindingDisplay::OverlayText(Mode, Device, Keys, Language);
	if (Text == ShownText)
	{
		return;
	}
	ShownText = Text;
	Title->SetText(FText::FromString(BindingDisplay::OverlayTitle(Mode, Device, Language)));
	Lines->ClearChildren();
	const TArray<TPair<FString, FString>> Rows = BindingDisplay::OverlayLines(Mode, Device, Keys, Language);
	for (int32 Row = 0; Row < Rows.Num(); ++Row)
	{
		Lines->AddChildToGrid(FlightWidgets::MakeText(WidgetTree, Rows[Row].Key, TextSize, LabelColor), Row, 0)->SetPadding(FMargin(0.f, 1.f, 18.f, 1.f));
		Lines->AddChildToGrid(FlightWidgets::MakeText(WidgetTree, Rows[Row].Value, TextSize), Row, 1)->SetPadding(FMargin(0.f, 1.f));
	}
}

