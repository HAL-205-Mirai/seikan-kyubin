#include "Flight/UI/PauseMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Ship/FlightShipQuery.h"
#include "Flight/UI/BindingDisplay.h"
#include "Flight/UI/FlightWidgets.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"

namespace
{
	const FLinearColor& ActiveColor = FlightWidgets::AccentColor;
	const FLinearColor IdleColor(0.2f, 0.2f, 0.2f, 1.f);
	const FLinearColor FixedKeyColor(0.55f, 0.55f, 0.55f, 1.f);
	constexpr int32 TitleTextSize = 36;
	constexpr int32 ButtonTextSize = 20;
	/** The settings' captions and the sensitivity value, and the key table's heading. */
	constexpr int32 CaptionTextSize = 18;
	constexpr int32 HintTextSize = 16;
	constexpr int32 RowTextSize = 15;
	/** One d-pad / arrow press on the sensitivity slider: a twentieth of a tenfold step, about 12%. */
	constexpr float SensitivitySliderStep = 1.f / 60.f;
	/** The key table's "Keyboard/Mouse" and "Gamepad" column headers. */
	constexpr int32 ColumnHeaderTextSize = 14;
	/**
	 * The key table scrolls beyond this height. It must hold the whole Jet table (14 rows, the longest), because
	 * d-pad and keyboard navigation cannot reach rows the scroll box clips (the rebind smoke checks it fits); the
	 * whole menu then stays well under the 1080 layout units the DPI scale gives any screen from 720p up.
	 */
	constexpr float MaxTableHeight = 600.f;
}

void UPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Full-screen dim with the menu centred on it.
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
	Backdrop->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Backdrop->SetHorizontalAlignment(HAlign_Center);
	Backdrop->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Backdrop;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Backdrop->SetContent(Column);
	const auto AddRow = [Column](UWidget* Widget, float Bottom)
	{
		UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Widget);
		RowSlot->SetHorizontalAlignment(HAlign_Center);
		RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, Bottom));
	};

	TitleText = MakeText(FString(), TitleTextSize);
	AddRow(TitleText, 20.f);

	// Settings: a caption and its buttons per row, in the order they are added.
	UGridPanel* SettingsGrid = WidgetTree->ConstructWidget<UGridPanel>(UGridPanel::StaticClass(), TEXT("Settings"));
	int32 SettingRows = 0;
	const auto AddSetting = [this, SettingsGrid, &SettingRows](UTextBlock* Caption, std::initializer_list<UWidget*> Buttons) -> UHorizontalBox*
	{
		const int32 Row = SettingRows++;
		SettingsGrid->AddChildToGrid(Caption, Row, 0)->SetPadding(FMargin(0.f, 4.f, 24.f, 4.f));
		UHorizontalBox* Box = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (UWidget* Button : Buttons)
		{
			Box->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		}
		SettingsGrid->AddChildToGrid(Box, Row, 1)->SetPadding(FMargin(0.f, 4.f));
		return Box;
	};
	ModeCaption = MakeText(FString(), CaptionTextSize);
	DriveButton = MakeButton(FlightText::ModeName(EShipControlMode::Drive));
	OuterWildsButton = MakeButton(FlightText::ModeName(EShipControlMode::OuterWilds));
	JetButton = MakeButton(FlightText::ModeName(EShipControlMode::Jet));
	ModeBox = AddSetting(ModeCaption, { DriveButton.Get(), OuterWildsButton.Get(), JetButton.Get() });
	LanguageCaption = MakeText(FString(), CaptionTextSize);
	EnglishButton = MakeButton(FlightText::LanguageName(EFlightLanguage::English));
	JapaneseButton = MakeButton(FlightText::LanguageName(EFlightLanguage::Japanese));
	AddSetting(LanguageCaption, { EnglishButton.Get(), JapaneseButton.Get() });
	// Slate searches down only within a button's own width, and the mode row is wider than every row below it (Down
	// from the last button would skip to the key table): each mode button goes down to the language button under it.
	DriveButton->SetNavigationRuleExplicit(EUINavigation::Down, EnglishButton);
	OuterWildsButton->SetNavigationRuleExplicit(EUINavigation::Down, JapaneseButton);
	JetButton->SetNavigationRuleExplicit(EUINavigation::Down, JapaneseButton);
	OverlayCaption = MakeText(FString(), CaptionTextSize);
	UTextBlock* OverlayLabel = nullptr;
	OverlayButton = MakeButton(FString(), &OverlayLabel);
	OverlayButtonText = OverlayLabel;
	OverlayBox = AddSetting(OverlayCaption, { OverlayButton.Get() });
	InvertCaption = MakeText(FString(), CaptionTextSize);
	UTextBlock* FlightPitchLabel = nullptr;
	FlightPitchButton = MakeButton(FString(), &FlightPitchLabel);
	FlightPitchText = FlightPitchLabel;
	UTextBlock* FreeLookLabel = nullptr;
	FreeLookButton = MakeButton(FString(), &FreeLookLabel);
	FreeLookText = FreeLookLabel;
	InvertBox = AddSetting(InvertCaption, { FlightPitchButton.Get(), FreeLookButton.Get() });
	SensitivityCaption = MakeText(FString(), CaptionTextSize);
	SensitivitySlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("MouseSensitivity"));
	// The slider runs over MouseSensitivityToSlider's 0..1, not over the multiplier itself.
	SensitivitySlider->SetMinValue(0.f);
	SensitivitySlider->SetMaxValue(1.f);
	SensitivitySlider->SetStepSize(SensitivitySliderStep);
	SensitivitySlider->SetValue(UFlightInputSettings::MouseSensitivityToSlider(1.f));
	USizeBox* SliderBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MouseSensitivityBox"));
	SliderBox->SetWidthOverride(220.f);
	SliderBox->SetContent(SensitivitySlider);
	SensitivityValue = MakeText(FString(), CaptionTextSize);
	SensitivityBox = AddSetting(SensitivityCaption, { SliderBox, SensitivityValue.Get() });
	GraphicsCaption = MakeText(FString(), CaptionTextSize);
	UTextBlock* GraphicsLabel = nullptr;
	GraphicsAutoButton = MakeButton(TEXT("Auto"), &GraphicsLabel);
	GraphicsAutoText = GraphicsLabel;
	GraphicsLowButton = MakeButton(TEXT("Low"), &GraphicsLabel);
	GraphicsLowText = GraphicsLabel;
	GraphicsMediumButton = MakeButton(TEXT("Medium"), &GraphicsLabel);
	GraphicsMediumText = GraphicsLabel;
	GraphicsHighButton = MakeButton(TEXT("High"), &GraphicsLabel);
	GraphicsHighText = GraphicsLabel;
	AddSetting(GraphicsCaption, { GraphicsAutoButton.Get(), GraphicsLowButton.Get(), GraphicsMediumButton.Get(), GraphicsHighButton.Get() });
	SensitivitySlider->SetNavigationRuleExplicit(EUINavigation::Down, GraphicsAutoButton);
	for (UButton* Button : { GraphicsAutoButton.Get(), GraphicsLowButton.Get(), GraphicsMediumButton.Get(), GraphicsHighButton.Get() })
	{
		Button->SetNavigationRuleExplicit(EUINavigation::Up, SensitivitySlider);
	}
	AddRow(SettingsGrid, 20.f);

	TableHeader = MakeText(FString(), CaptionTextSize);
	AddRow(TableHeader, 6.f);
	TableBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TableBox"));
	TableBox->SetMaxDesiredHeight(MaxTableHeight);
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("TableScroll"));
	TableBox->SetContent(Scroll);
	KeyTable = WidgetTree->ConstructWidget<UGridPanel>(UGridPanel::StaticClass(), TEXT("KeyTable"));
	Scroll->AddChild(KeyTable);
	AddRow(TableBox, 12.f);

	HintText = MakeText(FString(), HintTextSize, ActiveColor);
	AddRow(HintText, 12.f);

	UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Bottom"));
	UTextBlock* ResetLabel = nullptr;
	ResetButton = MakeButton(FString(), &ResetLabel);
	ResetText = ResetLabel;
	UTextBlock* ResumeLabel = nullptr;
	ResumeButton = MakeButton(FString(), &ResumeLabel);
	ResumeText = ResumeLabel;
	Bottom->AddChildToHorizontalBox(ResetButton)->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));
	Bottom->AddChildToHorizontalBox(ResumeButton);
	AddRow(Bottom, 0.f);

	OuterWildsButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleOuterWildsClicked);
	JetButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleJetClicked);
	DriveButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleDriveClicked);
	EnglishButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleEnglishClicked);
	JapaneseButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleJapaneseClicked);
	OverlayButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleOverlayClicked);
	FlightPitchButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleFlightPitchClicked);
	FreeLookButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleFreeLookClicked);
	SensitivitySlider->OnValueChanged.AddDynamic(this, &UPauseMenuWidget::HandleSensitivityChanged);
	SensitivitySlider->OnMouseCaptureEnd.AddDynamic(this, &UPauseMenuWidget::HandleSensitivityCommitted);
	SensitivitySlider->OnControllerCaptureEnd.AddDynamic(this, &UPauseMenuWidget::HandleSensitivityCommitted);
	GraphicsAutoButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleGraphicsAutoClicked);
	GraphicsLowButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleGraphicsLowClicked);
	GraphicsMediumButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleGraphicsMediumClicked);
	GraphicsHighButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleGraphicsHighClicked);
	ResetButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleResetClicked);
	ResumeButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
	Refresh();
}

UTextBlock* UPauseMenuWidget::MakeText(const FString& Text, int32 Size, const FLinearColor& Color)
{
	return FlightWidgets::MakeText(WidgetTree, Text, Size, Color);
}

UButton* UPauseMenuWidget::MakeButton(const FString& Label, UTextBlock** OutLabel)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	UTextBlock* Text = MakeText(Label, ButtonTextSize);
	Button->SetContent(Text);
	if (OutLabel)
	{
		*OutLabel = Text;
	}
	return Button;
}

void UPauseMenuWidget::BuildTable(EShipControlMode Mode)
{
	Capture.Reset();
	KeyTable->ClearChildren();
	RowLabels.Reset();
	CellTexts.Reset();
	CellButtons.Reset();
	TableRows = BindingCatalog::MenuRows(Mode);
	TableMode = Mode;

	KeyboardMouseHeader = MakeText(FString(), ColumnHeaderTextSize, FixedKeyColor);
	GamepadHeader = MakeText(FString(), ColumnHeaderTextSize, FixedKeyColor);
	KeyTable->AddChildToGrid(KeyboardMouseHeader, 0, 1)->SetPadding(FMargin(12.f, 0.f, 16.f, 4.f));
	KeyTable->AddChildToGrid(GamepadHeader, 0, 2)->SetPadding(FMargin(12.f, 0.f, 0.f, 4.f));
	for (int32 Row = 0; Row < TableRows.Num(); ++Row)
	{
		const int32 GridRow = Row + 1;
		UTextBlock* Label = MakeText(FString(), RowTextSize);
		KeyTable->AddChildToGrid(Label, GridRow, 0)->SetPadding(FMargin(0.f, 2.f, 24.f, 2.f));
		RowLabels.Add(Label);
		const FBindingCell* Cells[] = { &TableRows[Row].KeyboardMouse, &TableRows[Row].Gamepad };
		for (int32 Column = 0; Column < 2; ++Column)
		{
			const FBindingCell& Cell = *Cells[Column];
			UTextBlock* Text = MakeText(FString(), RowTextSize, Cell.IsRebindable() ? FLinearColor::White : FixedKeyColor);
			UKeyCellButton* Button = nullptr;
			if (Cell.IsRebindable())
			{
				Button = WidgetTree->ConstructWidget<UKeyCellButton>(UKeyCellButton::StaticClass());
				Button->Mapping = Cell.Mapping;
				Button->Device = Column == 0 ? EBindingDevice::KeyboardMouse : EBindingDevice::Gamepad;
				Button->SetContent(Text);
				Button->OnClicked.AddDynamic(Button, &UKeyCellButton::HandleClicked);
				Button->OnCellClicked.BindUObject(this, &UPauseMenuWidget::BeginCapture);
				KeyTable->AddChildToGrid(Button, GridRow, Column + 1)->SetPadding(FMargin(0.f, 2.f, 16.f, 2.f));
			}
			else
			{
				// The same inset as a button's text, so fixed keys line up with rebindable ones.
				KeyTable->AddChildToGrid(Text, GridRow, Column + 1)->SetPadding(FMargin(12.f, 4.f, 16.f, 4.f));
			}
			CellTexts.Add(Text);
			CellButtons.Add(Button);
		}
	}
}

void UPauseMenuWidget::OnOpened()
{
	CloseKeys.Reset();
	Capture.Reset();
	Hint.Reset();
	Refresh();
}

void UPauseMenuWidget::Refresh()
{
	if (!OuterWildsButton)
	{
		return; // before the tree is built
	}
	const EShipControlMode Mode = CurrentMode();
	const EFlightLanguage Language = CurrentLanguage();
	const UFlightInputSettings* Settings = GetSettings();
	const bool bOverlay = !Settings || Settings->IsKeyOverlayVisible();
	const bool bModes = ShowsControlModes();
	if (!TableMode.IsSet() || TableMode.GetValue() != Mode)
	{
		BuildTable(Mode);
	}
	const auto Tr = [Language](EFlightText Id) { return FText::FromString(FlightText::Get(Id, Language)); };
	const FString ModeName = FlightText::ModeName(Mode);

	OuterWildsButton->SetBackgroundColor(Mode == EShipControlMode::OuterWilds ? ActiveColor : IdleColor);
	JetButton->SetBackgroundColor(Mode == EShipControlMode::Jet ? ActiveColor : IdleColor);
	DriveButton->SetBackgroundColor(Mode == EShipControlMode::Drive ? ActiveColor : IdleColor);
	EnglishButton->SetBackgroundColor(Language == EFlightLanguage::English ? ActiveColor : IdleColor);
	JapaneseButton->SetBackgroundColor(Language == EFlightLanguage::Japanese ? ActiveColor : IdleColor);
	OverlayButton->SetBackgroundColor(bOverlay ? ActiveColor : IdleColor);
	// Invert Y shows the current mode's switch; only Jet has a free look to invert.
	FlightPitchButton->SetBackgroundColor(Settings && Settings->IsPitchInverted(Mode) ? ActiveColor : IdleColor);
	FreeLookButton->SetBackgroundColor(Settings && Settings->IsFreeLookInverted() ? ActiveColor : IdleColor);
	FreeLookButton->SetVisibility(Mode == EShipControlMode::Jet ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	// A ship without the control modes hides what only tunes them (it does not carry the prototype's settings either):
	// the mode, key overlay, invert and sensitivity rows, the key table with its header, and the reset button. Shown
	// again, each goes back to the visibility its class starts with (UMG's horizontal and size boxes are
	// SelfHitTestInvisible, text and buttons Visible), so the old ship's menu is exactly what it was before the plugin
	// ship; Visible for all of them would make the boxes hit-testable.
	for (UWidget* Widget : std::initializer_list<UWidget*>{ ModeCaption.Get(), ModeBox.Get(), OverlayCaption.Get(), OverlayBox.Get(),
		InvertCaption.Get(), InvertBox.Get(), SensitivityCaption.Get(), SensitivityBox.Get(), TableHeader.Get(), TableBox.Get(),
		ResetButton.Get() })
	{
		Widget->SetVisibility(bModes ? Widget->GetClass()->GetDefaultObject<UWidget>()->GetVisibility() : ESlateVisibility::Collapsed);
	}

	// Focus follows: without the mode rows the language row leads to graphics and graphics to resume, and graphics go
	// back up to the language in play; with them, the menu keeps the rules it was built with.
	if (bModes)
	{
		EnglishButton->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Escape);
		JapaneseButton->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Escape);
		for (UButton* Button : { GraphicsAutoButton.Get(), GraphicsLowButton.Get(), GraphicsMediumButton.Get(), GraphicsHighButton.Get() })
		{
			Button->SetNavigationRuleExplicit(EUINavigation::Up, SensitivitySlider);
			Button->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Escape);
		}
		ResumeButton->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Escape);
	}
	else
	{
		UButton* const LanguageButton = Language == EFlightLanguage::English ? EnglishButton.Get() : JapaneseButton.Get();
		EnglishButton->SetNavigationRuleExplicit(EUINavigation::Down, GraphicsAutoButton);
		JapaneseButton->SetNavigationRuleExplicit(EUINavigation::Down, GraphicsAutoButton);
		for (UButton* Button : { GraphicsAutoButton.Get(), GraphicsLowButton.Get(), GraphicsMediumButton.Get(), GraphicsHighButton.Get() })
		{
			Button->SetNavigationRuleExplicit(EUINavigation::Up, LanguageButton);
			Button->SetNavigationRuleExplicit(EUINavigation::Down, ResumeButton);
		}
		ResumeButton->SetNavigationRuleExplicit(EUINavigation::Up, GraphicsAutoButton);
	}

	TitleText->SetText(Tr(EFlightText::Paused));
	ModeCaption->SetText(Tr(EFlightText::ControlMode));
	LanguageCaption->SetText(Tr(EFlightText::Language));
	OverlayCaption->SetText(Tr(EFlightText::KeyOverlay));
	OverlayButtonText->SetText(Tr(bOverlay ? EFlightText::On : EFlightText::Off));
	InvertCaption->SetText(Tr(EFlightText::InvertY));
	const float Sensitivity = Settings ? Settings->GetMouseSensitivityScale() : 1.f;
	const float SliderPosition = UFlightInputSettings::MouseSensitivityToSlider(Sensitivity);
	if (!FMath::IsNearlyEqual(SensitivitySlider->GetValue(), SliderPosition, 1e-4f))
	{
		SensitivitySlider->SetValue(SliderPosition);
	}
	SensitivityCaption->SetText(Tr(EFlightText::MouseSensitivity));
	SensitivityValue->SetText(FText::FromString(FlightText::Multiplier(Sensitivity)));
	const UFlightGraphicsSettings* Graphics = GetGraphicsSettings();
	const EFlightGraphicsPreset GraphicsPreset = Graphics ? Graphics->GetPreset() : EFlightGraphicsPreset::Auto;
	const bool bJapanese = Language == EFlightLanguage::Japanese;
	GraphicsCaption->SetText(FText::FromString(bJapanese ? TEXT("画質") : TEXT("Graphics quality")));
	GraphicsAutoText->SetText(FText::FromString(bJapanese ? TEXT("自動") : TEXT("Auto")));
	GraphicsLowText->SetText(FText::FromString(bJapanese ? TEXT("低") : TEXT("Low")));
	GraphicsMediumText->SetText(FText::FromString(bJapanese ? TEXT("中") : TEXT("Medium")));
	GraphicsHighText->SetText(FText::FromString(bJapanese ? TEXT("高") : TEXT("High")));
	GraphicsAutoButton->SetBackgroundColor(GraphicsPreset == EFlightGraphicsPreset::Auto ? ActiveColor : IdleColor);
	GraphicsLowButton->SetBackgroundColor(GraphicsPreset == EFlightGraphicsPreset::Low ? ActiveColor : IdleColor);
	GraphicsMediumButton->SetBackgroundColor(GraphicsPreset == EFlightGraphicsPreset::Medium ? ActiveColor : IdleColor);
	GraphicsHighButton->SetBackgroundColor(GraphicsPreset == EFlightGraphicsPreset::High ? ActiveColor : IdleColor);
	FlightPitchText->SetText(Tr(EFlightText::FlightPitch));
	FreeLookText->SetText(Tr(EFlightText::FreeLook));
	TableHeader->SetText(FText::FromString(FlightText::Format(EFlightText::ControlsHeader, Language, { ModeName })));
	KeyboardMouseHeader->SetText(Tr(EFlightText::KeyboardMouse));
	GamepadHeader->SetText(Tr(EFlightText::Gamepad));

	const TMap<FName, FKey> Keys = Settings ? Settings->GetCurrentKeys() : BindingCatalog::DefaultKeys();
	for (int32 Row = 0; Row < TableRows.Num(); ++Row)
	{
		RowLabels[Row]->SetText(Tr(TableRows[Row].Label));
		const FBindingCell* Cells[] = { &TableRows[Row].KeyboardMouse, &TableRows[Row].Gamepad };
		for (int32 Column = 0; Column < 2; ++Column)
		{
			const int32 Index = 2 * Row + Column;
			const bool bCapturing = Capture.IsActive() && Cells[Column]->Mapping == Capture.GetMapping();
			CellTexts[Index]->SetText(bCapturing ? Tr(EFlightText::PressKey) : FText::FromString(BindingDisplay::CellText(*Cells[Column], Keys, Language)));
			if (UKeyCellButton* Button = CellButtons[Index])
			{
				Button->SetBackgroundColor(bCapturing ? ActiveColor : IdleColor);
			}
		}
	}

	FString HintLine = Hint;
	if (Capture.IsActive())
	{
		const FString Cancel = FlightText::Get(EFlightText::CancelHint, Language);
		HintLine = Hint.IsEmpty() ? Cancel : Hint + TEXT("   ") + Cancel;
	}
	HintText->SetText(FText::FromString(HintLine));
	ResetText->SetText(FText::FromString(FlightText::Format(EFlightText::ResetMode, Language, { ModeName })));
	ResumeText->SetText(Tr(EFlightText::Resume));
}

bool UPauseMenuWidget::ShowsControlModes() const
{
	const IFlightShipQuery* Ship = Cast<IFlightShipQuery>(GetOwningPlayerPawn());
	return Ship && Ship->HasControlModes();
}

FString UPauseMenuWidget::GetTableText() const
{
	if (!ShowsControlModes())
	{
		return FString(); // the key table is hidden with the mode rows on a ship without control modes
	}
	TArray<FString> Lines;
	for (int32 Row = 0; Row < RowLabels.Num(); ++Row)
	{
		Lines.Add(FString::Printf(TEXT("%s | %s | %s"), *RowLabels[Row]->GetText().ToString(),
			*CellTexts[2 * Row]->GetText().ToString(), *CellTexts[2 * Row + 1]->GetText().ToString()));
	}
	return FString::Join(Lines, TEXT("\n"));
}

bool UPauseMenuWidget::IsKeyTableClipped()
{
	if (!KeyTable)
	{
		return false;
	}
	KeyTable->ForceLayoutPrepass();
	return KeyTable->GetDesiredSize().Y > MaxTableHeight;
}

FString UPauseMenuWidget::GetFocusedLabel() const
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<const FSlateUser> User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
	const TSharedPtr<SWidget> Focused = User ? User->GetFocusedWidget() : nullptr;
	FString Label;
	if (Focused && WidgetTree)
	{
		WidgetTree->ForEachWidget([&Label, &Focused](UWidget* Widget)
		{
			const UButton* Button = Cast<UButton>(Widget);
			const UTextBlock* Text = Button ? Cast<UTextBlock>(Button->GetContent()) : nullptr;
			if (Text && Label.IsEmpty() && Button->GetCachedWidget() == Focused)
			{
				Label = Text->GetText().ToString();
			}
		});
	}
	return Label;
}

FString UPauseMenuWidget::NavigateFocus(EUINavigation Direction)
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<const FSlateUser> User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
	const FKey DPad = Direction == EUINavigation::Up ? EKeys::Gamepad_DPad_Up
		: Direction == EUINavigation::Down ? EKeys::Gamepad_DPad_Down
		: Direction == EUINavigation::Left ? EKeys::Gamepad_DPad_Left
		: Direction == EUINavigation::Right ? EKeys::Gamepad_DPad_Right
		: FKey();
	if (User && DPad.IsValid() && FSlateApplication::IsInitialized())
	{
		// A real press through Slate's input pipeline (FSlateApplication::NavigateFromWidget would skip the widgets'
		// own navigation rules): the focused button turns it into navigation, as with a gamepad.
		const FKeyEvent Event(DPad, FModifierKeysState(), User->GetUserIndex(), false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}
	return GetFocusedLabel();
}

UWidget* UPauseMenuWidget::GetInitialFocus() const
{
	if (!ShowsControlModes())
	{
		// The mode rows are hidden: the language row leads the menu instead (see Refresh's focus rules).
		return CurrentLanguage() == EFlightLanguage::Japanese ? JapaneseButton.Get() : EnglishButton.Get();
	}
	switch (CurrentMode())
	{
	case EShipControlMode::Jet:
		return JetButton.Get();
	case EShipControlMode::Drive:
		return DriveButton.Get();
	default:
		return OuterWildsButton.Get();
	}
}

EShipControlMode UPauseMenuWidget::CurrentMode() const
{
	const IFlightShipQuery* Ship = Cast<IFlightShipQuery>(GetOwningPlayerPawn());
	// The mode is only meaningful on a ship with control modes; a ship without them reads as the default.
	return Ship && Ship->HasControlModes() ? Ship->GetControlMode() : EShipControlMode::OuterWilds;
}

UFlightInputSettings* UPauseMenuWidget::GetSettings() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	return Player ? Player->GetSubsystem<UFlightInputSettings>() : nullptr;
}

UFlightGraphicsSettings* UPauseMenuWidget::GetGraphicsSettings() const
{
	const AFCSPlayerController* PC = Cast<AFCSPlayerController>(GetOwningPlayer());
	return PC ? PC->GetFlightGraphicsSettings() : nullptr;
}

EFlightLanguage UPauseMenuWidget::CurrentLanguage() const
{
	const UFlightInputSettings* Settings = GetSettings();
	return Settings ? Settings->GetLanguage() : EFlightLanguage::English;
}

bool UPauseMenuWidget::ClickAllowed() const
{
	return Clicks.Allows(FPlatformTime::Seconds());
}

void UPauseMenuWidget::Resume()
{
	if (AFCSPlayerController* PC = Cast<AFCSPlayerController>(GetOwningPlayer()))
	{
		PC->ClosePauseMenu();
	}
}

void UPauseMenuWidget::SelectMode(EShipControlMode Mode)
{
	if (IFlightShipQuery* Ship = Cast<IFlightShipQuery>(GetOwningPlayerPawn()))
	{
		Ship->SetControlMode(Mode);
	}
	Hint.Reset();
	Refresh();
}

void UPauseMenuWidget::SelectLanguage(EFlightLanguage Language)
{
	if (UFlightInputSettings* Settings = GetSettings())
	{
		Settings->SetLanguage(Language);
	}
	Hint.Reset();
	Refresh();
}

void UPauseMenuWidget::SelectGraphicsPreset(EFlightGraphicsPreset Preset)
{
	if (!ClickAllowed())
	{
		return;
	}
	if (UFlightGraphicsSettings* Graphics = GetGraphicsSettings())
	{
		Graphics->SetPreset(Preset);
	}
	Refresh();
}

void UPauseMenuWidget::HandleGraphicsAutoClicked()
{
	SelectGraphicsPreset(EFlightGraphicsPreset::Auto);
}

void UPauseMenuWidget::HandleGraphicsLowClicked()
{
	SelectGraphicsPreset(EFlightGraphicsPreset::Low);
}

void UPauseMenuWidget::HandleGraphicsMediumClicked()
{
	SelectGraphicsPreset(EFlightGraphicsPreset::Medium);
}

void UPauseMenuWidget::HandleGraphicsHighClicked()
{
	SelectGraphicsPreset(EFlightGraphicsPreset::High);
}

void UPauseMenuWidget::HandleOuterWildsClicked()
{
	if (ClickAllowed())
	{
		SelectMode(EShipControlMode::OuterWilds);
	}
}

void UPauseMenuWidget::HandleJetClicked()
{
	if (ClickAllowed())
	{
		SelectMode(EShipControlMode::Jet);
	}
}

void UPauseMenuWidget::HandleDriveClicked()
{
	if (ClickAllowed())
	{
		SelectMode(EShipControlMode::Drive);
	}
}

void UPauseMenuWidget::HandleEnglishClicked()
{
	if (ClickAllowed())
	{
		SelectLanguage(EFlightLanguage::English);
	}
}

void UPauseMenuWidget::HandleJapaneseClicked()
{
	if (ClickAllowed())
	{
		SelectLanguage(EFlightLanguage::Japanese);
	}
}

void UPauseMenuWidget::HandleOverlayClicked()
{
	if (!ClickAllowed())
	{
		return;
	}
	if (UFlightInputSettings* Settings = GetSettings())
	{
		Settings->SetKeyOverlayVisible(!Settings->IsKeyOverlayVisible());
	}
	Refresh();
}

void UPauseMenuWidget::HandleFlightPitchClicked()
{
	if (!ClickAllowed())
	{
		return;
	}
	if (UFlightInputSettings* Settings = GetSettings())
	{
		const EShipControlMode Mode = CurrentMode();
		Settings->SetPitchInverted(Mode, !Settings->IsPitchInverted(Mode));
	}
	Refresh();
}

void UPauseMenuWidget::HandleFreeLookClicked()
{
	if (!ClickAllowed())
	{
		return;
	}
	if (UFlightInputSettings* Settings = GetSettings())
	{
		Settings->SetFreeLookInverted(!Settings->IsFreeLookInverted());
	}
	Refresh();
}

void UPauseMenuWidget::HandleSensitivityChanged(float Value)
{
	if (UFlightInputSettings* Settings = GetSettings())
	{
		Settings->SetMouseSensitivityScale(UFlightInputSettings::MouseSensitivityFromSlider(Value), false); // applies at once; saved when the adjustment ends
		bSensitivityUnsaved = true;
	}
	Refresh();
}

void UPauseMenuWidget::HandleSensitivityCommitted()
{
	UFlightInputSettings* Settings = GetSettings();
	if (bSensitivityUnsaved && Settings)
	{
		Settings->SetMouseSensitivityScale(Settings->GetMouseSensitivityScale(), true);
	}
	bSensitivityUnsaved = false;
}

void UPauseMenuWidget::NativeDestruct()
{
	HandleSensitivityCommitted(); // the menu closed in the middle of an adjustment
	Super::NativeDestruct();
}

void UPauseMenuWidget::HandleResetClicked()
{
	if (!ClickAllowed())
	{
		return;
	}
	const EShipControlMode Mode = CurrentMode();
	if (UFlightInputSettings* Settings = GetSettings())
	{
		Settings->ResetMode(Mode);
	}
	Hint = FlightText::Format(EFlightText::ResetDone, CurrentLanguage(), { FlightText::ModeName(Mode) });
	Refresh();
}

void UPauseMenuWidget::HandleResumeClicked()
{
	if (ClickAllowed())
	{
		Resume();
	}
}

void UPauseMenuWidget::BeginCapture(UKeyCellButton* Cell)
{
	if (!ClickAllowed())
	{
		return;
	}
	const UFlightInputSettings* Settings = GetSettings();
	if (!Cell || !Settings || !Settings->CanRebind())
	{
		Hint = FlightText::Get(EFlightText::RebindUnavailable, CurrentLanguage());
		Refresh();
		return;
	}
	Capture.Begin(Cell->Mapping, Cell->Device);
	Hint.Reset();
	Refresh();
}

void UPauseMenuWidget::FinishCapture(const PauseMenuInput::FKeyCapture::FResult& Result, const FKey& Pressed)
{
	const EFlightLanguage Language = CurrentLanguage();
	switch (Result.Kind)
	{
	case ECaptureResult::Accept:
	{
		UFlightInputSettings* Settings = GetSettings();
		FName SwappedWith;
		const ERebindOutcome Outcome = Settings ? Settings->Rebind(Result.Mapping, Result.Key, SwappedWith) : ERebindOutcome::Unavailable;
		const FString KeyText = FlightText::KeyLabel(Result.Key, Language);
		if (Outcome == ERebindOutcome::Swapped)
		{
			// Tell the player where the displaced action went: it took the rebound action's old key.
			const FString OtherKey = FlightText::KeyLabel(Settings->GetKey(SwappedWith), Language);
			Hint = FlightText::Format(EFlightText::Swapped, Language, { KeyText, BindingDisplay::ActionLabel(SwappedWith, Language), OtherKey });
		}
		else if (Outcome == ERebindOutcome::Assigned || Outcome == ERebindOutcome::Unchanged)
		{
			Hint = FlightText::Format(EFlightText::Assigned, Language, { BindingDisplay::ActionLabel(Result.Mapping, Language), KeyText });
		}
		else
		{
			Hint = FlightText::Get(EFlightText::RebindUnavailable, Language);
		}
		break;
	}
	case ECaptureResult::Reserved:
		Hint = FlightText::Format(EFlightText::Reserved, Language, { FlightText::KeyLabel(Pressed, Language) });
		break;
	case ECaptureResult::Cancel:
		Hint.Reset();
		break;
	case ECaptureResult::Ignore:
		return;
	}
	Refresh();
}

FReply UPauseMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!Capture.IsActive())
	{
		if (Capture.IsHeldAfterCapture(InKeyEvent.GetKey(), InKeyEvent.IsRepeat()))
		{
			return FReply::Handled(); // the key that just bound a cell is still held: its repeats must not press the cell again
		}
		return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
	}
	// Seen before any button: the key cannot also press a button, move focus or close the menu.
	FinishCapture(Capture.OnKeyDown(InKeyEvent.GetKey(), InKeyEvent.IsRepeat()), InKeyEvent.GetKey());
	return FReply::Handled();
}

FReply UPauseMenuWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!Capture.IsActive())
	{
		return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
	}
	FinishCapture(Capture.OnKeyDown(InMouseEvent.GetEffectingButton(), false), InMouseEvent.GetEffectingButton());
	if (!Capture.IsActive())
	{
		Clicks.Block(FPlatformTime::Seconds()); // a double-click's second press would reach the button under the cursor
	}
	return FReply::Handled();
}

FReply UPauseMenuWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	// A stick must not move focus off the cell that waits for a key.
	return Capture.IsActive() ? FReply::Handled() : Super::NativeOnAnalogValueChanged(InGeometry, InAnalogEvent);
}

FReply UPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Close keys act on release (see FCloseKeyLatch), so the key is up again when the game gets focus back.
	if (CloseKeys.OnKeyDown(InKeyEvent.GetKey(), InKeyEvent.IsRepeat()))
	{
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UPauseMenuWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (Capture.OnKeyUp(InKeyEvent.GetKey()))
	{
		return FReply::Handled(); // the release of the key that ended a capture
	}
	if (CloseKeys.OnKeyUp(InKeyEvent.GetKey()))
	{
		Resume();
		return FReply::Handled();
	}
	if (PauseMenuInput::IsCloseKey(InKeyEvent.GetKey()))
	{
		return FReply::Handled();
	}
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}
