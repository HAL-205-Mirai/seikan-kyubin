#pragma once

#include "CoreMinimal.h"
#include "SKKBHudToastQueue.generated.h"

class UTexture2D;
class UDeliveryOrder;

enum class ESKKBOrderToastKind : uint8
{
	None,
	Start,
	Hint,
	Ready
};

/** One toast: its one line of text, how long it shows and its optional parts. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudToastMessage
{
	GENERATED_BODY()

	/** One line; the card clips what does not fit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toast")
	FText Message;

	/** Time fully shown, without the fades. Raised to the minimum show time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toast", meta = (ClampMin = "0.0", Units = "s"))
	float ShowS = 3.f;

	/** No icon: the card hides its icon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toast")
	TObjectPtr<UTexture2D> Icon;

	/** The icon draws in its texture's colours (a coloured icon); false tints it with the card's icon colour (a one-colour icon). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toast")
	bool bIconOwnColours = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toast")
	bool bShowChevrons = true;

	/** Shown at once: goes to the front of the queue and the shown message starts its fade out now; other waiting messages keep their order. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toast")
	bool bShowNow = false;

	UPROPERTY(Transient)
	bool bPlaySound = true;

	TWeakObjectPtr<const UDeliveryOrder> SourceOrder;
	ESKKBOrderToastKind OrderKind = ESKKBOrderToastKind::None;
};

/** A message on one of the two cards. */
USTRUCT()
struct SEIKANKYUBIN_API FSKKBHudToastCard
{
	GENERATED_BODY()

	UPROPERTY()
	FSKKBHudToastMessage Message;

	/** Which of the two cards shows it: 0 or 1. */
	int32 Slot = 0;

	/** From the start of its fade in. */
	float AgeS = 0.f;

	/** The age at which its fade out started. */
	TOptional<float> ExitAtS;
};

/** What a card draws: opacity and its offset below its place. */
struct FSKKBHudToastCardFrame
{
	float Opacity = 0.f;
	float OffsetY = 0.f;
};

/** What one Advance started and ended. */
struct FSKKBHudToastEvents
{
	TArray<FSKKBHudToastCard> Started;
	TArray<FSKKBHudToastMessage> Dismissed;
};

/**
 * The toast queue and motion, without widgets. A message fades in, shows its ShowS (at least MinShowS), then fades out.
 * A waiting message cuts the shown one to MinShowS; the old one fades out while the next one fades in. The fades are
 * not part of the show time. At most MaxWaiting messages wait; a push to a full queue is ignored. A show now message
 * goes to the front and cuts the shown message at once, whatever its minimum time.
 */
USTRUCT()
struct SEIKANKYUBIN_API FSKKBHudToastQueue
{
	GENERATED_BODY()

	static constexpr float FadeS = 0.5f;
	static constexpr float MinShowS = 2.f;
	static constexpr int32 MaxWaiting = 10;

	/** False when the queue is full: the message is ignored. A show now message always enters; a full queue drops its newest waiting message. */
	bool Push(const FSKKBHudToastMessage& Message);

	void DiscardInvalidOrderToasts(const UDeliveryOrder* Carried);
	void SetBoundaryWarningActive(bool bActive) { bBoundaryWarningActive = bActive; }
	bool IsBoundaryWarningActive() const { return bBoundaryWarningActive; }

	FSKKBHudToastEvents Advance(float DeltaS);

	/** The card's opacity and offset; SlideY is the distance below its place at the start of the fade in and the end of the fade out. */
	static FSKKBHudToastCardFrame Sample(const FSKKBHudToastCard& Card, float SlideY);

	const TOptional<FSKKBHudToastCard>& GetCurrent() const { return Current; }
	const TOptional<FSKKBHudToastCard>& GetLeaving() const { return Leaving; }
	int32 NumWaiting() const { return Waiting.Num(); }

private:
	void StartNext();

	bool bBoundaryWarningActive = false;

	UPROPERTY()
	TArray<FSKKBHudToastMessage> Waiting;

	UPROPERTY()
	TOptional<FSKKBHudToastCard> Current;

	UPROPERTY()
	TOptional<FSKKBHudToastCard> Leaving;

	/** A show now message was pushed: the next Advance starts the shown message's fade out. */
	bool bCutShownMessage = false;
};
