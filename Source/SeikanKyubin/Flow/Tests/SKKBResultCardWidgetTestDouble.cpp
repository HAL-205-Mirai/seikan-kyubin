#include "Flow/Tests/SKKBResultCardWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "Record/SKKBQrCode.h"
#include "Styling/SlateBrush.h"

void USKKBResultCardWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Txt_DateValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_DateValue"));
	Txt_TimeValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_TimeValue"));
	Txt_SlipValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_SlipValue"));
	Txt_ScoreValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_ScoreValue"));
	Txt_CodeValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_CodeValue"));
	Img_Barcode = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Barcode"));
	Img_Qr = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Qr"));
	Img_TearLine = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_TearLine"));
	UVerticalBox* Row = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CodeRow"));
	CodeRow = Row;
	FSlateBrush DesignBrush;
	DesignBrush.DrawAs = ESlateBrushDrawType::Box;
	DesignBrush.Tiling = ESlateBrushTileType::Both;
	DesignBrush.Margin = FMargin(0.25f);
	DesignBrush.SetImageSize(QrDesignSize());
	Img_Qr->SetBrush(DesignBrush);
	Img_Qr->SetVisibility(QrDesignVisibility());

	for (UWidget* Part : TArray<UWidget*>{ Txt_DateValue, Txt_TimeValue, Txt_SlipValue, Txt_ScoreValue, Row, Img_TearLine })
	{
		Column->AddChild(Part);
	}
	for (UWidget* Part : TArray<UWidget*>{ Txt_CodeValue, Img_Barcode, Img_Qr })
	{
		Row->AddChild(Part);
	}
}

UTexture2D* USKKBResultCardWidgetTestDouble::QrTexture() const
{
	return Img_Qr ? Cast<UTexture2D>(Img_Qr->GetBrush().GetResourceObject()) : nullptr;
}

bool USKKBResultCardWidgetTestDouble::ReadQrPixels(TArray<FColor>& OutPixels) const
{
	OutPixels.Reset();
	UTexture2D* Texture = QrTexture();
	FTexturePlatformData* PlatformData = Texture ? Texture->GetPlatformData() : nullptr;
	if (PlatformData == nullptr || PlatformData->Mips.IsEmpty())
	{
		return false;
	}
	FByteBulkData& Bulk = PlatformData->Mips[0].BulkData;
	const int64 PixelCount = int64(Texture->GetSizeX()) * int64(Texture->GetSizeY());
	if (Bulk.GetBulkDataSize() != PixelCount * int64(sizeof(FColor)))
	{
		return false;
	}
	const void* Data = Bulk.LockReadOnly();
	if (Data != nullptr)
	{
		OutPixels.SetNumUninitialized(int32(PixelCount));
		FMemory::Memcpy(OutPixels.GetData(), Data, PixelCount * int64(sizeof(FColor)));
	}
	Bulk.Unlock();
	return Data != nullptr;
}

bool USKKBResultCardWidgetTestDouble::ExpectedQrPixels(const FString& Url, TArray<FColor>& OutPixels)
{
	TArray<bool> Dark;
	int32 Size = 0;
	return SKKBQrCode::Encode(Url, Dark, Size) && SKKBQrCode::BuildPixels(Dark, Size, 4, OutPixels);
}
