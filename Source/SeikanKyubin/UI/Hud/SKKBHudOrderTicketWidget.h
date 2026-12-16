#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudOrderFrame.h"
#include "UI/Hud/SKKBHudOrderMotion.h"
#include "SKKBHudOrderTicketWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UOverlay;
class USizeBox;
class UTextBlock;
class UVerticalBox;
struct FSKKBSpeedMeterMotionParams;

/**
 * The ORDER ticket: compact with the empty content, full at a pickup, back to compact while the cargo is carried, full again
 * at the delivery with the sticker and the sum. The HUD calls ApplyFrame every tick; motion is FSKKBHudOrderMotion's.
 * The card is laid out by containers and grows with its content. In the designer the widget keeps the WBP's sample, the full ticket with a cargo.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudOrderTicketWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USKKBHudOrderTicketWidget(const FObjectInitializer& ObjectInitializer);

	void ApplyFrame(const FSKKBHudOrderFrame& Frame, float DeltaSeconds);

	/** A perfect delivery's sticker band and status segment flow as the speed meter's rainbow does. */
	void SetRainbowFrom(const FSKKBSpeedMeterMotionParams& SpeedMeterMotion);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order")
	FSKKBHudOrderTuning Tuning;

	/** The sticker's turn in degrees; the sum starts with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Sum")
	float StickerRotationDeg = -7.f;

	/** The centre of the sticker's outcome text, from the sticker's centre before its turn: the sum appears there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Sum")
	FVector2D DoneCentreInSticker = FVector2D(0.0, -2.0);

	/** Where the sum lands, from the card's bottom-left corner (up is negative): the SCORE value's centre (stage 120, 72) against the corner at (32, 1048). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Sum")
	FVector2D SumTarget = FVector2D(88.0, -976.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor TransportColour = FLinearColor::FromSRGBColor(FColor(0x4B, 0x7F, 0xBF));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor DeliveredColour = FLinearColor::FromSRGBColor(FColor(0x27, 0x9A, 0x72));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor EmptyColour = FLinearColor::FromSRGBColor(FColor(0x7D, 0x8F, 0xB3));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor CargoTextColour = FLinearColor::FromSRGBColor(FColor(0x16, 0x30, 0x6B));

	/** The palette colour of a warning, a failure or a penalty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour", meta = (GetOptions = "GetThemeTokenOptions"))
	FName AlertToken = TEXT("Warn");

	/** Outline of the calc line's ×scale in the alert colour, in CargoTextColour: the colour alone is too light on the sticker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour", meta = (ClampMin = "0"))
	int32 AlertTextOutline = 2;

	/** The dashes of the empty ticket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor EmptyTextColour = FLinearColor::FromSRGBColor(FColor(0x3F, 0x55, 0x8F));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText TransportStatusText = FText::FromString(TEXT("輸送中"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText DeliveredStatusText = FText::FromString(TEXT("納品完了"));

	/** The sticker's text; a normal delivery shows DeliveredStatusText. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText PerfectStickerText = FText::FromString(TEXT("パーフェクト納品"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText FailedStickerText = FText::FromString(TEXT("納品失敗"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText EmptyStatusText = FText::FromString(TEXT("未積載"));

	/** Shown as the destination while the order's rule cannot deliver yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText SealedDestinationText = NSLOCTEXT("SeikanKyubin", "OrderSealedDestination", "？？？");

protected:
	virtual void NativeConstruct() override;

	/** Holds the card, the sticker and the sum; the sum sits at its bottom-left corner, which is the card's. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UOverlay> Root;

	/** Clips the lower section: its height is Openness times the lower section's desired height. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<USizeBox> LowerClip;

	/** The perforation, barcode and the lower texts. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UVerticalBox> Lower;

	/** The triangle of the header's slant that takes the status colour. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UImage> Img_HeaderSlant;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UBorder> Border_Status;

	/** Under the slant and the status border, as one shape: a perfect delivery's rainbow. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UImage> Img_StatusRainbow;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UImage> Img_CargoIcon;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UImage> Img_CargoEmpty;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UImage> Img_Chevrons;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Status;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_CargoName;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Destination;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Condition;

	/** The receipt sticker, centred on the card; scaled and turned about its centre. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UOverlay> Sticker;

	/** The sticker's top band; its material draws the outcome's colour or the rainbow. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UImage> Img_StickerBand;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Done;

	/** The calc line, base points ×scale, at the card's bottom-left corner and moved by its render translation, as the sum. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UHorizontalBox> Calc;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_CalcBase;

	/** The scale's "×"; its render translation centres it on the digits. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_CalcTimes;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_CalcScale;

	/** The settlement sum, at the card's bottom-left corner and moved by its render translation. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Sum;

private:
	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;

	FSKKBHudOrderSumPath MakeSumPath() const;
	void StartPickup();
	void StartDelivery(const FSKKBHudOrderSettlement& DeliveredSettlement);
	void LatchStickerCentreWhileShown();
	void ApplyMotion(const FSKKBHudOrderMotionFrame& Motion);
	void ApplyContent(const FSKKBHudOrderMotionFrame& Motion);
	void ApplySticker(const FSKKBHudOrderMotionFrame& Motion);
	/** The colour of a delivery without a rainbow. */
	FLinearColor OutcomeColour() const;
	void ApplyOutcome();
	void ApplyCalc(const FSKKBHudOrderMotionFrame& Motion);
	void ApplySum(const FSKKBHudOrderMotionFrame& Motion);
	static void PlaceAtCorner(UWidget& Widget, const FVector2D& Centre, float Scale, float RotationDeg);
	void SetCargoIcon(UTexture2D* Icon);

	FSKKBHudOrderEvents Events;
	FSKKBHudOrderSettlement Settlement;
	FSlateColor StatusNormalColour;
	/** The calc line's ×scale as set in the designer. */
	FSlateColor CalcScaleNormalColour;
	FSlateFontInfo CalcScaleNormalFont;
	FSKKBHudOrderContent Content;
	/** A pickup during a delivery's sequence waits for its end; its content waits here. */
	FSKKBHudOrderContent WaitingContent;
	/** The waiting order's delivery when it came before the sequence ended; it plays right after the waiting pickup. */
	TOptional<FSKKBHudOrderSettlement> WaitingSettlement;
	bool bPickupWaiting = false;
	bool bHadOrder = false;
	double ClockS = 0.0;
	/** The sticker's centre from the card's bottom-left corner, as it was last laid out. */
	FVector2D StickerCentre = FVector2D::ZeroVector;
	TWeakObjectPtr<UTexture2D> ShownIcon;

	/** The ticket spec drives ApplyFrame and reads Events. */
	friend class FSKKBHudOrderTicketSpec;
};
