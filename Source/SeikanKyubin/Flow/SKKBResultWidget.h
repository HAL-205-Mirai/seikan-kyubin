#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBFlowViewWidget.h"
#include "Record/SKKBRecordTypes.h"
#include "SKKBResultWidget.generated.h"

class USKKBButtonWidget;
class USKKBRecordSubsystem;
class USKKBResultCardWidget;

/**
 * The screen logic of the result: the action back out of the screen, and the card's time stamp and play record when the
 * reveal starts. A record that is still being sent is followed until it is final; the panel is reused next round, so the
 * listener never outlives the round it was bound for.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBResultWidget : public USKKBFlowViewWidget
{
	GENERATED_BODY()

public:
	/** The view that the action goes to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Result")
	FName ActionView = TEXT("main");

	virtual void SetFlowReveal_Implementation(float Progress, bool bInteractive) override;
	virtual UWidget* GetFlowDefaultFocus_Implementation() override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Action;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<USKKBResultCardWidget> Card;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<UWidget> HeaderContent;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<UWidget> StickerContent;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<UWidget> ActionContent;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<UWidget> CardContent;

	virtual TArray<UWidget*> GetRevealContents() const override;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** The record subsystem of the owning game instance; null without one. Tests override it. */
	virtual USKKBRecordSubsystem* FindRecordSubsystem() const;

	/** Stamps the finished record on the card and stops listening. */
	UFUNCTION()
	void HandlePlayRecorded(const FSKKBPlayRecord& Record);

	/** Goes to the action view. */
	UFUNCTION()
	void HandleActionClicked();

private:
	/** Stamps the subsystem's last record on the card, and follows it while it is Pending. */
	void ShowPlayRecord();

	/** Stamps the record that left Pending without a broadcast (cleared), and stops listening. */
	void RefreshPendingRecord();

	void UnbindPendingRecord();

	/** The subsystem whose OnPlayRecorded is bound to HandlePlayRecorded while bPendingRecordBound. */
	TWeakObjectPtr<USKKBRecordSubsystem> PendingRecordSubsystem;
	bool bPendingRecordBound = false;
	bool bStampPlayed = false;
	bool bStampReady = false;
	void StampRecord(const FSKKBPlayRecord& Record);
	void TryPlayStamp();
};
