#pragma once

#include "CoreMinimal.h"
#include "Record/SKKBRecordTypes.h"
#include "SKKBRecordTestListener.generated.h"

/**
 * Records every OnPlayRecorded broadcast in order. One object per test, created with the game instance or the
 * subsystem as its outer so the engine keeps it alive. The listener follows Score/Tests/SKKBScoreTestListener.h.
 */
UCLASS()
class USKKBRecordTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void HandlePlayRecorded(const FSKKBPlayRecord& Record)
	{
		Records.Add(Record);
	}

	TArray<FSKKBPlayRecord> Records;
};
