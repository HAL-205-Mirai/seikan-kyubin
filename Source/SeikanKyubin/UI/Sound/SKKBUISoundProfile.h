#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Sound/SoundBase.h"
#include "SKKBUISoundProfile.generated.h"

UENUM(BlueprintType)
enum class ESKKBUISound : uint8
{
	FocusMove,
	Confirm,
	Start,
	Back,
	ClickDisabled,
	ClickInvalid,
	ViewTransition,
	RecordStamp,
	PageTransition,
	ScrollStep,
	ScrollBoundary,
	TabChange,
	ValueStep
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBUISounds
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> FocusMove;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> Confirm;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> Start;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> Back;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ClickDisabled;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ClickInvalid;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ViewTransition;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> RecordStamp;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> PageTransition;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ScrollStep;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ScrollBoundary;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> TabChange;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundBase> ValueStep;

	USoundBase* Get(ESKKBUISound Event) const;
	/** The event's sound, or null when it is empty or loops: every UI sound is a one-shot. */
	USoundBase* GetPlayable(ESKKBUISound Event) const;
};

/** The sound of each UI event. An empty slot plays nothing. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBUISoundProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ShowOnlyInnerProperties)) FSKKBUISounds Sounds;

	/** The profile of the project settings; without one, the defaults of this class (every slot empty). */
	static const USKKBUISoundProfile& Get();

#if WITH_EDITOR
	/** Names every slot that holds a looping sound. */
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

DECLARE_MULTICAST_DELEGATE_OneParam(FSKKBUISoundRequested, ESKKBUISound);

namespace SKKBUISound
{
	/** Fires for every request, also when the slot has no sound yet. */
	SEIKANKYUBIN_API FSKKBUISoundRequested& OnRequested();

	SEIKANKYUBIN_API void Play(const UObject* WorldContext, ESKKBUISound Event);
}
