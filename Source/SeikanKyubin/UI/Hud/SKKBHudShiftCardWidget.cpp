#include "UI/Hud/SKKBHudShiftCardWidget.h"

#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "GameRound/SKKBGameRoundSettings.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSubsystem.h"
#include "UI/Plate/SKKBPlateStyle.h"

namespace
{
	constexpr float ScanWashOpacity = 0.1f;
	const FVector2D CentrePivot(0.5, 0.5);

	void SetText(UTextBlock* Target, const FText& Text)
	{
		if (Target)
		{
			Target->SetText(Text);
		}
	}

	void SetTint(UImage* Target, const FLinearColor& Colour)
	{
		if (Target)
		{
			Target->SetColorAndOpacity(Colour);
		}
	}

	void SetShown(UWidget* Target, bool bShown)
	{
		if (Target)
		{
			Target->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}

	void SetRenderOpacityOf(UWidget* Target, float Opacity)
	{
		if (Target)
		{
			Target->SetRenderOpacity(Opacity);
		}
	}

	void SetBorderBrush(UBorder* Target, const FLinearColor& Tint, const FLinearColor& Outline)
	{
		if (Target)
		{
			FSlateBrush Brush = Target->Background;
			Brush.TintColor = FSlateColor(Tint);
			Brush.OutlineSettings.Color = FSlateColor(Outline);
			Target->SetBrush(Brush);
		}
	}
}

void USKKBHudShiftCardWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	for (UWidget* Pivoted : { Hero.Get(), Card.Get(), Footer.Get(), static_cast<UWidget*>(Stamp.Get()), static_cast<UWidget*>(Stamp_Contact.Get()) })
	{
		if (Pivoted)
		{
			Pivoted->SetRenderTransformPivot(CentrePivot);
		}
	}
	for (UWidget* Turned : { static_cast<UWidget*>(Stamp.Get()), static_cast<UWidget*>(Stamp_Contact.Get()) })
	{
		if (Turned)
		{
			Turned->SetRenderTransformAngle(StampAngleDeg);
		}
	}
	SetShown(Guide, Kind == ESKKBHudShiftKind::Start);
	ApplyTexts();
	ApplyColours();
	if (IsDesignTime())
	{
		ApplyDesignSample();
	}
}

void USKKBHudShiftCardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.AddUniqueDynamic(this, &USKKBHudShiftCardWidget::HandlePaletteChanged);
	}
	if (!IsDesignTime())
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

void USKKBHudShiftCardWidget::NativeDestruct()
{
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.RemoveDynamic(this, &USKKBHudShiftCardWidget::HandlePaletteChanged);
	}
	Super::NativeDestruct();
}

void USKKBHudShiftCardWidget::HandlePaletteChanged()
{
	ApplyColours();
}

TArray<FName> USKKBHudShiftCardWidget::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}

void USKKBHudShiftCardWidget::Apply(TOptional<float> AgeS, float RoundDurationS)
{
	Age.Update(AgeS);
	const FSKKBHudShiftCardSample Sample = SKKBHudShiftCardMotion::Sample(AgeS, Motion);
	UpdateVisibility(Sample.bShown);
	if (!Sample.bShown)
	{
		return;
	}
	SetText(Txt_Duration, FText::FromString(SKKBHudShiftCardMotion::FormatDuration(RoundDurationS)));
	ApplyRootFrame(Hero, Sample.Hero);
	ApplyRootFrame(Card, Sample.Card);
	ApplyRootFrame(Footer, Sample.Footer);
	ApplyRootFrame(Guide, Sample.Footer);
	ApplyScan(Sample);
	ApplyStamp(Sample);
}

void USKKBHudShiftCardWidget::ApplyDesignSample()
{
	Apply(Motion.GetCompleteAtS(), GetDefault<USKKBGameRoundSettings>()->RoundDurationS);
}

void USKKBHudShiftCardWidget::UpdateVisibility(bool bShown)
{
	if (bShown && !bWasShown)
	{
		const FDateTime Now = FDateTime::Now();
		SetText(Txt_Date, FText::FromString(SKKBHudShiftCardMotion::FormatDate(Now)));
		SetText(Txt_Time, FText::FromString(SKKBHudShiftCardMotion::FormatTime(Now)));
	}
	bWasShown = bShown;
	SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void USKKBHudShiftCardWidget::ApplyRootFrame(UWidget* Root, const FSKKBHudShiftCardRootFrame& Frame)
{
	if (Root)
	{
		Root->SetRenderScale(FVector2D(Frame.Scale));
		Root->SetRenderOpacity(Frame.Opacity);
	}
}

void USKKBHudShiftCardWidget::ApplyScan(const FSKKBHudShiftCardSample& Sample)
{
	SetShown(Scan_Wash, Sample.bScanShown);
	SetShown(Scan_Line, Sample.bScanShown);
	if (Scan_Line)
	{
		Scan_Line->SetRenderTranslation(FVector2D(Sample.Scan01 * ScanTravel, 0.));
	}
}

void USKKBHudShiftCardWidget::ApplyStamp(const FSKKBHudShiftCardSample& Sample)
{
	SetShown(Mark_Waiting, !Sample.bStamped);
	SetShown(Stamp, Sample.bStamped);
	SetShown(Stamp_Contact, Sample.bStamped);
	for (UWidget* Landing : { static_cast<UWidget*>(Stamp.Get()), static_cast<UWidget*>(Stamp_Contact.Get()) })
	{
		if (Landing)
		{
			Landing->SetRenderScale(FVector2D(Sample.StampScale));
		}
	}
	SetRenderOpacityOf(Stamp_Contact, Sample.ContactOpacity);
	SetRenderOpacityOf(Txt_Status, Sample.StatusOpacity);
}

void USKKBHudShiftCardWidget::ApplyTexts()
{
	SetText(Txt_Kicker, Kicker);
	SetText(Txt_Title, Title);
	SetText(Txt_TitleInk, Title);
	SetText(Txt_CardTitle, CardTitle);
	SetText(Txt_ClockLabel, ClockLabel);
	SetText(Txt_ClockWord, ClockWord);
	SetText(Txt_DurationLabel, DurationLabel);
	SetText(Txt_Waiting, Waiting);
	SetText(Txt_Stamp, StampText);
	SetText(Txt_Status, Status);
	SetText(Txt_Footer, FooterText);
	SetText(Txt_FooterInk, FooterText);
}

void USKKBHudShiftCardWidget::ApplyColours()
{
	FLinearColor Accent = UThemePaletteLibrary::GetThemeColor(this, AccentToken);
	SetTint(Img_AccentBar, Accent);
	SetTint(Scan_Line, Accent);
	SetTint(Stamp_Contact, Accent);
	Accent.A = ScanWashOpacity;
	SetTint(Scan_Wash, Accent);

	const FLinearColor HeroBar = UThemePaletteLibrary::GetThemeColor(this, HeroBarToken);
	SetTint(Img_HeroBarsLeft, HeroBar);
	SetTint(Img_HeroBarsRight, HeroBar);

	const FLinearColor StampFill = UThemePaletteLibrary::GetThemeColor(this, StampFillToken);
	const FLinearColor StampLine = UThemePaletteLibrary::GetThemeColor(this, StampLineToken);
	SetBorderBrush(Stamp, StampFill, StampLine);
	SetTint(Img_StampInner, StampLine);
	SetTint(Img_StampCheck, StampLine);
	if (Txt_Stamp)
	{
		Txt_Stamp->SetColorAndOpacity(FSlateColor(StampLine));
	}
}
