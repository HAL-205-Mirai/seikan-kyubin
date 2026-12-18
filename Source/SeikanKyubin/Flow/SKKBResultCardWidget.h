#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/SlateWrapperTypes.h"
#include "Record/SKKBRecordTypes.h"
#include "SKKBResultCardWidget.generated.h"

class UImage;
class USKKBRankingBadgeWidget;
class UTextBlock;

/**
 * The time card of the result screen: stamps the current time into its texts, shows the play code and its QR, and
 * colours its images from the theme palette.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBResultCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The theme palette name of the barcode and the QR block. Must stay dark against the card: the QR is scanned by this colour. */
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

	void StampRoundDuration(float DurationSeconds);

	/** Shown in the code text while the record is still being sent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	FText PendingCodeText = NSLOCTEXT("SKKBResultCard", "PendingCode", "SENDING\u2026");

	/**
	 * Shows the play code and a QR of its card URL for a record the server confirmed, and the pending text for one that is
	 * still being sent. Any other record hides the code row, which keeps its layout space: the card page of a play that did
	 * not reach the server does not exist yet.
	 */
	void StampPlayRecord(const FSKKBPlayRecord& Record);

	/** Editor and dev preview without the server: stamps a synthetic Online record, or a Pending one. */
	UFUNCTION(BlueprintCallable, Category="Card")
	void StampPreview(const FString& PlayCode, const FString& CardUrl, bool bPending);

	/** Writes the theme colours to the barcode, the QR block and the tear line. */
	void ApplyTheme();

protected:
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<USKKBRankingBadgeWidget> RankingBadge;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_ScoreValue;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_DateValue;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_TimeValue;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_SlipValue;

	/** The code label, the barcode, the code and the QR. */
	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UWidget> CodeRow;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_CodeValue;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_Barcode;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_Qr;

	UPROPERTY(BlueprintReadOnly, Category="Card", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_TearLine;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	/** Remembers the designer's QR size and visibility once, before this class changes either. */
	void CaptureQrDesign();

	/** Shows a QR of Url, or hides the image (and drops its texture) when Url is empty or does not encode. */
	void ShowQr(const FString& Url);

	UFUNCTION() void HandlePaletteChanged();
	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;

	bool bQrDesignCaptured = false;
	FVector2D QrDesignSize = FVector2D::ZeroVector;
	ESlateVisibility QrDesignVisibility = ESlateVisibility::SelfHitTestInvisible;
};
