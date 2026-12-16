#include "Flow/SKKBOnlineBadgeWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Record/SKKBRecordSubsystem.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSubsystem.h"
#include "UI/Plate/SKKBPlateStyle.h"

void USKKBOnlineBadgeWidget::ApplyState(ESKKBOnlineState State)
{
	ShownState = State;
	bHasShownState = true;

	if (State == ESKKBOnlineState::Disabled && IsEditorSession())
	{
		CaptureDesignerVisibility();
		bHiddenByBadge = true;
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	if (bHiddenByBadge)
	{
		bHiddenByBadge = false;
		SetVisibility(DesignerVisibility);
	}

	UTexture2D* BadgeIcon = State == ESKKBOnlineState::Online ? OnlineIcon.Get() : OfflineIcon.Get();
	const FText* BadgeText = &OfflineText;
	switch (State)
	{
	case ESKKBOnlineState::Online:
		BadgeText = &OnlineText;
		break;
	case ESKKBOnlineState::Unknown:
		BadgeText = &CheckingText;
		break;
	case ESKKBOnlineState::Disabled:
		BadgeText = &NoRecordText;
		break;
	case ESKKBOnlineState::Offline:
	case ESKKBOnlineState::Misconfigured:
		break;
	}

	// A state without an icon shows the brush the widget blueprint set, never the glyph of the state before it.
	if (Img_Status)
	{
		CaptureDesignerIcon();
		if (BadgeIcon)
		{
			Img_Status->SetBrushFromTexture(BadgeIcon);
		}
		else
		{
			Img_Status->SetBrush(DesignerIconBrush);
		}
	}
	if (Txt_Status)
	{
		Txt_Status->SetText(*BadgeText);
	}
	ApplyTheme();
}

USKKBRecordSubsystem* USKKBOnlineBadgeWidget::FindRecordSubsystem() const
{
	const UGameInstance* BadgeGameInstance = GetGameInstance();
	return BadgeGameInstance ? BadgeGameInstance->GetSubsystem<USKKBRecordSubsystem>() : nullptr;
}

void USKKBOnlineBadgeWidget::NativeConstruct()
{
	Super::NativeConstruct();
	CaptureDesignerVisibility();

	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.AddUniqueDynamic(this, &USKKBOnlineBadgeWidget::HandlePaletteChanged);
	}

	UnbindRecordSubsystem();
	USKKBRecordSubsystem* BadgeRecord = FindRecordSubsystem();
	if (!BadgeRecord || !BadgeRecord->IsEnabled())
	{
		ApplyState(ESKKBOnlineState::Disabled);
		return;
	}
	BadgeRecord->OnOnlineStateChanged.AddUniqueDynamic(this, &USKKBOnlineBadgeWidget::HandleOnlineStateChanged);
	BoundSubsystem = BadgeRecord;
	ApplyState(BadgeRecord->GetOnlineState());
}

void USKKBOnlineBadgeWidget::NativeDestruct()
{
	UnbindRecordSubsystem();
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.RemoveDynamic(this, &USKKBOnlineBadgeWidget::HandlePaletteChanged);
	}
	Super::NativeDestruct();
}

void USKKBOnlineBadgeWidget::HandleOnlineStateChanged(ESKKBOnlineState State)
{
	ApplyState(State);
}

void USKKBOnlineBadgeWidget::HandlePaletteChanged()
{
	if (bHasShownState)
	{
		ApplyTheme();
	}
}

TArray<FName> USKKBOnlineBadgeWidget::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}

void USKKBOnlineBadgeWidget::ApplyTheme()
{
	const FName BadgeToken = ShownState == ESKKBOnlineState::Online ? OnlineColorToken : OfflineColorToken;
	const FLinearColor BadgeColor = UThemePaletteLibrary::GetThemeColor(this, BadgeToken);
	if (Img_Status)
	{
		Img_Status->SetColorAndOpacity(BadgeColor);
	}
	if (Txt_Status)
	{
		Txt_Status->SetColorAndOpacity(FSlateColor(BadgeColor));
	}
}

void USKKBOnlineBadgeWidget::CaptureDesignerVisibility()
{
	// While the badge hides itself, the visibility it reads is its own, not the designer's.
	if (!bHiddenByBadge)
	{
		DesignerVisibility = GetVisibility();
	}
}

void USKKBOnlineBadgeWidget::CaptureDesignerIcon()
{
	// Once, before any state writes to the image: later reads would see a state's own icon.
	if (!bDesignerIconCaptured && Img_Status)
	{
		bDesignerIconCaptured = true;
		DesignerIconBrush = Img_Status->GetBrush();
	}
}

void USKKBOnlineBadgeWidget::UnbindRecordSubsystem()
{
	if (USKKBRecordSubsystem* BadgeRecord = BoundSubsystem.Get())
	{
		BadgeRecord->OnOnlineStateChanged.RemoveDynamic(this, &USKKBOnlineBadgeWidget::HandleOnlineStateChanged);
	}
	BoundSubsystem.Reset();
}
