#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBResultCardWidget.generated.h"

class UImage;
class UTextBlock;

/** The time card of the result screen: stamps the current time into its texts and colours its images from the theme palette. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBResultCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The theme palette name of the barcode and the QR block. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card", meta=(GetOptions="GetThemeTokenOptions"))
	FName CodeColorToken = TEXT("ink");

	/** The theme palette name of the tear line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card", meta=(GetOptions="GetThemeTokenOptions"))
	FName TearLineColorToken = TEXT("line");

	/** Writes the local time into the date, time and slip number texts. */
	UFUNCTION(BlueprintCallable, Category="Card")
	void StampTime();

	void StampDateTime(const FDateTime& DateTime);

	/** Writes the score in the flight HUD's format into the score text. */
	void StampScore(double TotalScore);

	/** Writes the theme colours to the barcode, the QR block and the tear line. */
	void ApplyTheme();

protected:
	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_ScoreValue;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_DateValue;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_TimeValue;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_SlipValue;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_Barcode;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_Qr;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_TearLine;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION() void HandlePaletteChanged();
	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;
};
