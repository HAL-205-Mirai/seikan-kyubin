#include "Flight/UI/PauseMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/UI/FlightWidgets.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"

namespace
{
	const FLinearColor& ActiveColor = FlightWidgets::AccentColor;
	const FLinearColor IdleColor(0.2f, 0.2f, 0.2f, 1.f);
	/** The focused button's frame: white reads on the idle grey and on the accent fill alike. */
	const FLinearColor FocusFrameColor(1.f, 1.f, 1.f, 0.85f);
	constexpr int32 TitleTextSize = 36;
	constexpr int32 ButtonTextSize = 20;
	/** The settings' captions. */
	constexpr int32 CaptionTextSize = 18;
	/** The removed rebind hint line's text size; its empty line keeps the menu's shipped footprint. */
	constexpr int32 HintRowTextSize = 16;

	/** The frame MakeButton wraps Button in; it carries the focus marker. Null for a button MakeButton did not make. */
	UBorder* FrameOf(const UButton* Button)
	{
		return Button ? Cast<UBorder>(Button->GetParent()) : nullptr;
	}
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
	const auto AddSetting = [this, SettingsGrid, &SettingRows](UTextBlock* Caption, std::initializer_list<UButton*> Buttons) -> UHorizontalBox*
	{
		const int32 Row = SettingRows++;
		SettingsGrid->AddChildToGrid(Caption, Row, 0)->SetPadding(FMargin(0.f, 4.f, 24.f, 4.f));
		UHorizontalBox* Box = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (UButton* Button : Buttons)
		{
			// The panel holds the frame: adding the button instead would move it out of its frame.
			Box->AddChildToHorizontalBox(FrameOf(Button))->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		}
		SettingsGrid->AddChildToGrid(Box, Row, 1)->SetPadding(FMargin(0.f, 4.f));
		return Box;
	};
	LanguageCaption = MakeText(FString(), CaptionTextSize);
	EnglishButton = MakeButton(FlightText::LanguageName(EFlightLanguage::English));
	JapaneseButton = MakeButton(FlightText::LanguageName(EFlightLanguage::Japanese));
	AddSetting(LanguageCaption, { EnglishButton.Get(), JapaneseButton.Get() });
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
	AddRow(SettingsGrid, 20.f);

	// The rebind hint row is gone; an empty line of its size and padding keeps the menu's footprint, so the
	// remaining rows stay exactly where the game shipped them.
	AddRow(MakeText(FString(), HintRowTextSize), 12.f);

	UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Bottom"));
	UTextBlock* ResumeLabel = nullptr;
	ResumeButton = MakeButton(FString(), &ResumeLabel);
	ResumeText = ResumeLabel;
	Bottom->AddChildToHorizontalBox(FrameOf(ResumeButton));
	AddRow(Bottom, 0.f);

	EnglishButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleEnglishClicked);
	JapaneseButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleJapaneseClicked);
	GraphicsAutoButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleGraphicsAutoClicked);
	GraphicsLowButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleGraphicsLowClicked);
	GraphicsMediumButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleGraphicsMediumClicked);
	GraphicsHighButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleGraphicsHighClicked);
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
	// The frame is the focus marker: the label colour cannot carry it, because the accent already means "selected".
	UBorder* const Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetPadding(FMargin(2.f));
	Frame->SetBrushColor(FLinearColor::Transparent);
	Frame->SetContent(Button);
	return Button;
}

void UPauseMenuWidget::OnOpened()
{
	CloseKeys.Reset();
	SetFocusedButton(nullptr);
	Refresh();
}

void UPauseMenuWidget::SetFocusedButton(UButton* Button)
{
	if (UButton* const Previous = FocusedButton.Get())
	{
		if (UBorder* const Frame = FrameOf(Previous))
		{
			Frame->SetBrushColor(FLinearColor::Transparent);
		}
	}
	FocusedButton = Button;
	if (UBorder* const Frame = FrameOf(Button))
	{
		Frame->SetBrushColor(FocusFrameColor);
	}
}

void UPauseMenuWidget::NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent)
{
	Super::NativeOnFocusChanging(PreviousFocusPath, NewWidgetPath, InFocusEvent);

	// The menu stays in the focus path while its own buttons pass focus between themselves, so this is the only
	// hook that reports which button holds it: a plain UButton carries no focus event of its own.
	if (!WidgetTree)
	{
		return;
	}
	UButton* NewButton = nullptr;
	for (int32 Index = NewWidgetPath.Widgets.Num() - 1; Index >= 0 && !NewButton; --Index)
	{
		const TSharedRef<SWidget> SlateWidget = NewWidgetPath.Widgets[Index].Widget;
		WidgetTree->ForEachWidget([&NewButton, &SlateWidget](UWidget* Widget)
		{
			UButton* const Button = Cast<UButton>(Widget);
			if (Button && Button->GetCachedWidget() == SlateWidget)
			{
				NewButton = Button;
			}
		});
	}
	if (NewButton == FocusedButton.Get())
	{
		return;
	}
	SetFocusedButton(NewButton);
}

void UPauseMenuWidget::Refresh()
{
	if (!EnglishButton)
	{
		return; // before the tree is built
	}
	const EFlightLanguage Language = CurrentLanguage();
	const bool bJapanese = Language == EFlightLanguage::Japanese;
	const auto Tr = [Language](EFlightText Id) { return FText::FromString(FlightText::Get(Id, Language)); };

	EnglishButton->SetBackgroundColor(Language == EFlightLanguage::English ? ActiveColor : IdleColor);
	JapaneseButton->SetBackgroundColor(Language == EFlightLanguage::Japanese ? ActiveColor : IdleColor);

	// Focus follows the active language: down leads to graphics, graphics lead down to resume and up back to the
	// language in play, and resume leads back up to graphics.
	UButton* const LanguageButton = bJapanese ? JapaneseButton.Get() : EnglishButton.Get();
	EnglishButton->SetNavigationRuleExplicit(EUINavigation::Down, GraphicsAutoButton);
	JapaneseButton->SetNavigationRuleExplicit(EUINavigation::Down, GraphicsAutoButton);
	for (UButton* Button : { GraphicsAutoButton.Get(), GraphicsLowButton.Get(), GraphicsMediumButton.Get(), GraphicsHighButton.Get() })
	{
		Button->SetNavigationRuleExplicit(EUINavigation::Up, LanguageButton);
		Button->SetNavigationRuleExplicit(EUINavigation::Down, ResumeButton);
	}
	ResumeButton->SetNavigationRuleExplicit(EUINavigation::Up, GraphicsAutoButton);

	TitleText->SetText(Tr(EFlightText::Paused));
	LanguageCaption->SetText(Tr(EFlightText::Language));
	const UFlightGraphicsSettings* Graphics = GetGraphicsSettings();
	const EFlightGraphicsPreset GraphicsPreset = Graphics ? Graphics->GetPreset() : EFlightGraphicsPreset::Auto;
	GraphicsCaption->SetText(FText::FromString(bJapanese ? TEXT("画質") : TEXT("Graphics quality")));
	GraphicsAutoText->SetText(FText::FromString(bJapanese ? TEXT("自動") : TEXT("Auto")));
	GraphicsLowText->SetText(FText::FromString(bJapanese ? TEXT("低") : TEXT("Low")));
	GraphicsMediumText->SetText(FText::FromString(bJapanese ? TEXT("中") : TEXT("Medium")));
	GraphicsHighText->SetText(FText::FromString(bJapanese ? TEXT("高") : TEXT("High")));
	GraphicsAutoButton->SetBackgroundColor(GraphicsPreset == EFlightGraphicsPreset::Auto ? ActiveColor : IdleColor);
	GraphicsLowButton->SetBackgroundColor(GraphicsPreset == EFlightGraphicsPreset::Low ? ActiveColor : IdleColor);
	GraphicsMediumButton->SetBackgroundColor(GraphicsPreset == EFlightGraphicsPreset::Medium ? ActiveColor : IdleColor);
	GraphicsHighButton->SetBackgroundColor(GraphicsPreset == EFlightGraphicsPreset::High ? ActiveColor : IdleColor);
	ResumeText->SetText(Tr(EFlightText::Resume));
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
	// The language row leads the menu (see Refresh's focus rules).
	return CurrentLanguage() == EFlightLanguage::Japanese ? JapaneseButton.Get() : EnglishButton.Get();
}

UFlightInputSettings* UPauseMenuWidget::GetSettings() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	return Player ? Player->GetSubsystem<UFlightInputSettings>() : nullptr;
}

UFlightGraphicsSettings* UPauseMenuWidget::GetGraphicsSettings() const
{
	const ASKKBPlayerController* PC = Cast<ASKKBPlayerController>(GetOwningPlayer());
	return PC ? PC->GetFlightGraphicsSettings() : nullptr;
}

EFlightLanguage UPauseMenuWidget::CurrentLanguage() const
{
	const UFlightInputSettings* Settings = GetSettings();
	return Settings ? Settings->GetLanguage() : EFlightLanguage::English;
}

void UPauseMenuWidget::Resume()
{
	if (ASKKBPlayerController* PC = Cast<ASKKBPlayerController>(GetOwningPlayer()))
	{
		PC->ClosePauseMenu();
	}
}

void UPauseMenuWidget::SelectLanguage(EFlightLanguage Language)
{
	if (UFlightInputSettings* Settings = GetSettings())
	{
		Settings->SetLanguage(Language);
	}
	Refresh();
}

void UPauseMenuWidget::SelectGraphicsPreset(EFlightGraphicsPreset Preset)
{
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

void UPauseMenuWidget::HandleEnglishClicked()
{
	SelectLanguage(EFlightLanguage::English);
}

void UPauseMenuWidget::HandleJapaneseClicked()
{
	SelectLanguage(EFlightLanguage::Japanese);
}

void UPauseMenuWidget::HandleResumeClicked()
{
	Resume();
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
