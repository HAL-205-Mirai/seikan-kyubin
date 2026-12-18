#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBResultCardWidget.h"
#include "SKKBResultCardWidgetTestDouble.generated.h"

class UTexture2D;

/** A result card with a widget tree built in C++: the four stamped texts and the three coloured images. */
UCLASS()
class USKKBResultCardWidgetTestDouble : public USKKBResultCardWidget
{
	GENERATED_BODY()

public:
	using USKKBResultCardWidget::Txt_DateValue;
	using USKKBResultCardWidget::Txt_TimeValue;
	using USKKBResultCardWidget::Txt_SlipValue;
	using USKKBResultCardWidget::Txt_ScoreValue;
	using USKKBResultCardWidget::CodeRow;
	using USKKBResultCardWidget::Txt_CodeValue;
	using USKKBResultCardWidget::Img_Barcode;
	using USKKBResultCardWidget::Img_Qr;
	using USKKBResultCardWidget::Img_TearLine;

	/**
	 * The size, the visibility and the other brush settings Assemble gives Img_Qr, as a designer would: none of them is
	 * what the card's own QR brush uses, so a test can tell the card replaced the brush and kept the size and visibility.
	 */
	static FVector2D QrDesignSize() { return FVector2D(123.0, 45.0); }
	static ESlateVisibility QrDesignVisibility() { return ESlateVisibility::HitTestInvisible; }

	void Assemble();
	void RunPreConstruct() { NativePreConstruct(); }
	void RunInitialized() { NativeOnInitialized(); }

	/** The texture in Img_Qr's brush; null without the image or for a brush without a texture. */
	UTexture2D* QrTexture() const;

	/** The pixels of QrTexture(), read back from its CPU copy; false without a texture or without data of the right size. */
	bool ReadQrPixels(TArray<FColor>& OutPixels) const;

	/** The pixels the QR texture of Url must hold, from the encoder and the pure pixel builder; false when Url does not encode. */
	static bool ExpectedQrPixels(const FString& Url, TArray<FColor>& OutPixels);
};
