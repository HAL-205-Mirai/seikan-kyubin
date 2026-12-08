#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudOrderFrame.h"
#include "UI/Hud/SKKBHudOrderMotion.h"
#include "SKKBHudOrderTicketWidget.generated.h"

class UCanvasPanel;
class UImage;
class USizeBox;
class UTextBlock;

/**
 * The ORDER ticket: compact with the empty content, full at a pickup, back to compact while the cargo is carried, full again
 * at the delivery with the sticker and the sum. The HUD calls ApplyFrame every tick; motion is FSKKBHudOrderMotion's.
 * In the designer the widget keeps the WBP's sample, the full ticket with a cargo.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudOrderTicketWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USKKBHudOrderTicketWidget(const FObjectInitializer& ObjectInitializer);

	void ApplyFrame(const FSKKBHudOrderFrame& Frame, float DeltaSeconds);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order")
	FSKKBHudOrderTuning Tuning;

	/** The sticker's centre on the full ticket, in stage units from its top-left corner (orderB). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Sum")
	FVector2D StickerCentre = FVector2D(176.0, 118.0);

	/** The sticker's turn in degrees; the sum starts with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Sum")
	float StickerRotationDeg = -7.f;

	/** The centre of the sticker's 納品完了 text, from the sticker's centre before its turn: the sum appears there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Sum")
	FVector2D DoneCentreInSticker = FVector2D(0.0, -2.0);

	/** Where the sum lands, from the full ticket's top-left corner: the SCORE value's centre (stage 120, 72) minus the ticket's (32, 844). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Sum")
	FVector2D SumTarget = FVector2D(88.0, -772.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor TransportColour = FLinearColor::FromSRGBColor(FColor(0x4B, 0x7F, 0xBF));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor DeliveredColour = FLinearColor::FromSRGBColor(FColor(0x27, 0x9A, 0x72));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor EmptyColour = FLinearColor::FromSRGBColor(FColor(0x7D, 0x8F, 0xB3));

	/** The status segment's opacity, as the band's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StatusSegmentOpacity = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor CargoTextColour = FLinearColor::FromSRGBColor(FColor(0x16, 0x30, 0x6B));

	/** The dashes of the empty ticket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Colour")
	FLinearColor EmptyTextColour = FLinearColor::FromSRGBColor(FColor(0x3F, 0x55, 0x8F));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText TransportStatusText = FText::FromString(TEXT("輸送中"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText DeliveredStatusText = FText::FromString(TEXT("納品完了"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Text")
	FText EmptyStatusText = FText::FromString(TEXT("空荷"));

	/** The card's width including its shadow, for the clip of the lower section. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Size")
	float TicketWidth = 356.f;

	/** The card's shadow below its frame; the lower section is clipped above it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Size")
	float ShadowHeight = 4.f;

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<USizeBox> Root;

	/** The perforation, barcode and the lower texts: clipped at the card's bottom edge while the ticket shrinks. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UCanvasPanel> Lower;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UImage> Img_Frame;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UImage> Img_HeaderStatus;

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

	/** The receipt sticker: its origin is the sticker's centre; scaled and turned about it. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UCanvasPanel> Sticker;

	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Done;

	/** The settlement sum, centred on its slot position. */
	UPROPERTY(BlueprintReadOnly, Category = "Order", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Sum;

private:
	FSKKBHudOrderSumPath MakeSumPath() const;
	void ApplyMotion(const FSKKBHudOrderMotionFrame& Motion);
	void ApplyContent(const FSKKBHudOrderMotionFrame& Motion);
	void ApplySticker(const FSKKBHudOrderMotionFrame& Motion);
	void ApplySum(const FSKKBHudOrderMotionFrame& Motion);
	void SetCargoIcon(UTexture2D* Icon);

	FSKKBHudOrderEvents Events;
	FSKKBHudOrderContent Content;
	bool bHadOrder = false;
	bool bRuntimeReady = false;
	double ClockS = 0.0;
	TWeakObjectPtr<UTexture2D> ShownIcon;
};
