#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Score/ScoreComboParams.h"
#include "SeikanScoreTuning.generated.h"

/**
 * The score and combo's numbers as an asset, so tuning them needs no rebuild: the component reads Score every step,
 * so an edit in the editor applies on the next step. The C++ defaults of FSeikanScoreParams are the fallback when the
 * asset fails to load; a tuning pass edits the asset, so the two may differ.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USeikanScoreTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Score")
	FSeikanScoreParams Score;
};
