#include "Flow/SKKBResultCardWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSubsystem.h"
#include "UI/Plate/SKKBPlateStyle.h"
#include "UI/Style/SKKBTextLibrary.h"

void USKKBResultCardWidget::StampTime()
{
	StampDateTime(FDateTime::Now());
}

void USKKBResultCardWidget::StampDateTime(const FDateTime& DateTime)
{
	if (Txt_DateValue)
	{
		Txt_DateValue->SetText(USKKBTextLibrary::FormatDateTime(DateTime, TEXT("%a %b %e ")).ToUpper());
	}
	if (Txt_TimeValue)
	{
		Txt_TimeValue->SetText(USKKBTextLibrary::FormatDateTime(DateTime, TEXT("%H:%M JST")));
	}
	if (Txt_SlipValue)
	{
		Txt_SlipValue->SetText(USKKBTextLibrary::FormatDateTime(DateTime, TEXT("No. %m%d-%H%M")));
	}
}

void USKKBResultCardWidget::StampScore(double TotalScore)
{
	if (Txt_ScoreValue)
	{
		Txt_ScoreValue->SetText(USKKBTextLibrary::FormatScore(TotalScore));
	}
}

void USKKBResultCardWidget::ApplyTheme()
{
	const FLinearColor CodeColor = UThemePaletteLibrary::GetThemeColor(this, CodeColorToken);
	if (Img_Barcode)
	{
		Img_Barcode->SetColorAndOpacity(CodeColor);
	}
	if (Img_Qr)
	{
		Img_Qr->SetColorAndOpacity(CodeColor);
	}
	if (Img_TearLine)
	{
		Img_TearLine->SetColorAndOpacity(UThemePaletteLibrary::GetThemeColor(this, TearLineColorToken));
	}
}

void USKKBResultCardWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	ApplyTheme();
}

void USKKBResultCardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.AddUniqueDynamic(this, &USKKBResultCardWidget::HandlePaletteChanged);
	}
}

void USKKBResultCardWidget::NativeDestruct()
{
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.RemoveDynamic(this, &USKKBResultCardWidget::HandlePaletteChanged);
	}
	Super::NativeDestruct();
}

void USKKBResultCardWidget::HandlePaletteChanged()
{
	ApplyTheme();
}

TArray<FName> USKKBResultCardWidget::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}
