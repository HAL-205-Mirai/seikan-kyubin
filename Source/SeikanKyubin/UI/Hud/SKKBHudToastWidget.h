#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudToastQueue.h"
#include "SKKBHudToastWidget.generated.h"

class UImage;
class USKKBBox;
class USKKBRichText;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSKKBHudToastDismissed, const FSKKBHudToastMessage&, Message);

/** One toast card: the plate with an optional icon, one line of text and optional chevrons. Look and sizes are the WBP's. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudToastCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowMessage(const FSKKBHudToastMessage& Message);

	/** Collapsed at opacity 0. */
	void ApplyFrame(const FSKKBHudToastCardFrame& Frame);

protected:
	virtual void NativePreConstruct() override;

	/** The plate; its slant leans the whole row, and the icon is leaned back by the same angle. */
	UPROPERTY(BlueprintReadOnly, Category = "Toast", meta = (BindWidgetOptional))
	TObjectPtr<USKKBBox> Box;

	UPROPERTY(BlueprintReadOnly, Category = "Toast", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Image_Icon;

	UPROPERTY(BlueprintReadOnly, Category = "Toast", meta = (BindWidgetOptional))
	TObjectPtr<USKKBRichText> Text_Message;

	UPROPERTY(BlueprintReadOnly, Category = "Toast", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Image_Chevrons;

private:
	/** The WBP's icon tint, for a one-colour icon. */
	TOptional<FLinearColor> IconTint;
};

/**
 * The toast: a queue of one-line messages shown on two cards, so the old message fades out while the next one fades in.
 * Motion and timing are FSKKBHudToastQueue's. In the designer CardA shows its authored sample and CardB is hidden.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudToastWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** False when 10 messages already wait: the message is ignored. */
	UFUNCTION(BlueprintCallable, Category = "Toast")
	bool Push(const FSKKBHudToastMessage& Message);

	void DiscardInvalidOrderToasts(const UDeliveryOrder* Carried) { Queue.DiscardInvalidOrderToasts(Carried); }
	void SetBoundaryWarningActive(bool bActive, const FText& Text, UTexture2D* Icon);

	/** A message's card has ended its fade out. */
	UPROPERTY(BlueprintAssignable, Category = "Toast")
	FSKKBHudToastDismissed OnDismiss;

	/** How far below its place a card starts its fade in and ends its fade out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Toast")
	float SlideY = 40.f;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "Toast", meta = (BindWidget))
	TObjectPtr<USKKBHudToastCardWidget> CardA;

	UPROPERTY(BlueprintReadOnly, Category = "Toast", meta = (BindWidget))
	TObjectPtr<USKKBHudToastCardWidget> CardB;

private:
	USKKBHudToastCardWidget* CardAt(int32 CardIndex) const { return CardIndex == 0 ? CardA : CardB; }

	UPROPERTY(Transient)
	FSKKBHudToastQueue Queue;
};
