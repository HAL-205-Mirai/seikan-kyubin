#include "Flow/SKKBResultCardWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Record/SKKBQrCode.h"
#include "UI/Components/SKKBRankingBadgeWidget.h"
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

void USKKBResultCardWidget::StampRoundDuration(float DurationSeconds)
{
	if (RankingBadge)
	{
		RankingBadge->ShowDuration(DurationSeconds);
	}
}

void USKKBResultCardWidget::StampPlayRecord(const FSKKBPlayRecord& Record)
{
	const bool bPending = Record.Status == ESKKBPlayRecordStatus::Pending;
	const bool bConfirmed = Record.Status == ESKKBPlayRecordStatus::Online && !Record.PlayCode.IsEmpty();
	if (CodeRow)
	{
		CodeRow->SetVisibility(bPending || bConfirmed ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
	}
	if (Txt_CodeValue)
	{
		Txt_CodeValue->SetText(bConfirmed ? FText::FromString(Record.PlayCode) : (bPending ? PendingCodeText : FText::GetEmpty()));
	}
	ShowQr(bConfirmed ? Record.CardUrl : FString());
}

void USKKBResultCardWidget::StampPreview(const FString& PlayCode, const FString& CardUrl, bool bPending)
{
	FSKKBPlayRecord Record;
	Record.Status = bPending ? ESKKBPlayRecordStatus::Pending : ESKKBPlayRecordStatus::Online;
	Record.PlayCode = PlayCode;
	Record.CardUrl = CardUrl;
	StampPlayRecord(Record);
}

void USKKBResultCardWidget::CaptureQrDesign()
{
	if (bQrDesignCaptured || !Img_Qr)
	{
		return;
	}
	bQrDesignCaptured = true;
	QrDesignSize = FVector2D(Img_Qr->GetBrush().GetImageSize());
	QrDesignVisibility = Img_Qr->GetVisibility();
}

void USKKBResultCardWidget::ShowQr(const FString& Url)
{
	if (!Img_Qr)
	{
		return;
	}
	CaptureQrDesign();

	// The texture is not rooted. Nothing between here and SetBrush can run a garbage collection; once the brush holds it,
	// the brush's ResourceObject (a UPROPERTY of the image) keeps it alive.
	UTexture2D* Texture = SKKBQrCode::MakeTextureForText(Url);
	if (Texture == nullptr)
	{
		// Hidden keeps the layout. The old texture goes too, so a QR of the previous record can never show again.
		Img_Qr->SetVisibility(ESlateVisibility::Hidden);
		if (Img_Qr->GetBrush().GetResourceObject() != nullptr)
		{
			FSlateBrush Blank = Img_Qr->GetBrush();
			Blank.SetResourceObject(nullptr);
			Img_Qr->SetBrush(Blank);
		}
		return;
	}

	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.Tiling = ESlateBrushTileType::NoTile;
	Brush.Margin = FMargin(0.f);
	Brush.SetImageSize(QrDesignSize);
	Brush.SetResourceObject(Texture);
	Img_Qr->SetBrush(Brush);
	Img_Qr->SetVisibility(QrDesignVisibility);
}

void USKKBResultCardWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CaptureQrDesign();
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
