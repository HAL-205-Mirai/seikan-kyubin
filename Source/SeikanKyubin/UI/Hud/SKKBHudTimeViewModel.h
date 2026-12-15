#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "SKKBHudTimeViewModel.generated.h"

/** The round time left for the TIME widget, as mm:ss. */
UCLASS()
class SEIKANKYUBIN_API USKKBHudTimeViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	/** Rounds up to whole seconds, clamps at 0; broadcasts TimeText only when the whole second changes. */
	void SetTimeLeftS(float InTimeLeftS);

	FText GetTimeText() const { return TimeText; }

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	FText TimeText;

	int32 LastShownSeconds = INDEX_NONE;
};
