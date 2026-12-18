#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudShiftCardMotion.h"
#include "SKKBHudShiftCardWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;

UENUM(BlueprintType)
enum class ESKKBHudShiftKind : uint8
{
	Start,
	End,
};

/**
 * The SHIFT card of the round's start and end: the hero title, the time card with the stamp and the footer line. The HUD calls
 * Apply every tick with the card's age; motion is SKKBHudShiftCardMotion's. In the designer the card shows its finished state.
 * Every BindWidgetOptional part may be missing; the Start texts are the defaults, an End instance overrides them.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudShiftCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Collapsed without an age or outside the motion's [0, total); the date and time are taken when the card shows. */
	void Apply(TOptional<float> AgeS, float RoundDurationS);

	/** True on the Apply in which the hero title starts its pop. */
	bool HasTitleJustStarted() const { return Age.HasTitleJustStarted(); }

	/** True on the Apply in which the hero title lands. */
	bool HasTitleJustLanded() const { return Age.HasTitleJustLanded(Motion); }
	bool HasCardJustLanded() const { return Age.HasCardJustLanded(Motion); }
	bool HasStampJustLanded() const { return Age.HasStampJustLanded(Motion); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card")
	ESKKBHudShiftKind Kind = ESKKBHudShiftKind::Start;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText Kicker = FText::FromString(TEXT("配達シフト"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText Title = FText::FromString(TEXT("業務開始"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText CardTitle = FText::FromString(TEXT("TIME CARD / タイムカード"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText ClockLabel = FText::FromString(TEXT("CLOCK IN"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText ClockWord = FText::FromString(TEXT("出勤"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText DurationLabel = FText::FromString(TEXT("制限時間"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText Waiting = FText::FromString(TEXT("打刻待ち"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText StampText = FText::FromString(TEXT("出勤済"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText Status = FText::FromString(TEXT("出勤打刻完了"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Texts")
	FText FooterText = FText::FromString(TEXT("通常貨物を届けると特殊貨物が出現！ 特殊配送で高得点を狙おう！"));

	/** The accent bar, the scan, the stamp's contact outline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Colour", meta = (GetOptions = "GetThemeTokenOptions"))
	FName AccentToken = TEXT("sel");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Colour", meta = (GetOptions = "GetThemeTokenOptions"))
	FName StampFillToken = TEXT("sel");

	/** The stamp's outline, its text and its check mark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Colour", meta = (GetOptions = "GetThemeTokenOptions"))
	FName StampLineToken = TEXT("line");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Colour", meta = (GetOptions = "GetThemeTokenOptions"))
	FName HeroBarToken = TEXT("sel");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Motion")
	FSKKBHudShiftCardTuning Motion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Motion")
	float StampAngleDeg = -8.f;

	/** How far the scan line moves across the mark, in layout units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card|Motion")
	float ScanTravel = 236.f;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Hero;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Card;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Footer;

	/** The controller guide's frame; only the Start card shows it. It follows the footer's frame. */
	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Guide;

	/** The empty mark's group; shown until the stamp lands. */
	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Mark_Waiting;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Scan_Wash;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Scan_Line;

	/** The stamp's rounded box: its brush tint is the fill and its outline is the line. */
	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Stamp;

	/** The stamp's outer outline that flashes on contact. */
	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Stamp_Contact;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Img_StampInner;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Img_HeroBarsLeft;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Img_HeroBarsRight;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Img_AccentBar;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Img_StampCheck;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Kicker;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Title;

	/** The title's ink copy. */
	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_TitleInk;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_CardTitle;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_ClockLabel;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_ClockWord;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_DurationLabel;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Duration;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Date;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Time;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Waiting;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Stamp;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Status;

	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Footer;

	/** The footer's ink copy. */
	UPROPERTY(BlueprintReadOnly, Category = "Shift Card", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_FooterInk;

private:
	UFUNCTION() void HandlePaletteChanged();
	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;

	void ApplyTexts();
	void ApplyColours();
	void ApplyDesignSample();
	void UpdateVisibility(bool bShown);
	void ApplyRootFrame(UWidget* Root, const FSKKBHudShiftCardRootFrame& Frame);
	void ApplyScan(const FSKKBHudShiftCardSample& Sample);
	void ApplyStamp(const FSKKBHudShiftCardSample& Sample);

	bool bWasShown = false;
	FSKKBHudShiftCardAge Age;
};
