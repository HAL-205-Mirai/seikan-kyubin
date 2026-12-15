#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UI/Hud/SKKBHudWaypointFrame.h"
#include "SKKBHudWaypointRanges.generated.h"

/** Ship-to-planet distance bands of the waypoint markers. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBHudWaypointRanges : public UDataAsset
{
	GENERATED_BODY()

public:
	FSKKBHudWaypointBands GetBands() const
	{
		return { CloseRangeM, MidRangeM, LongRangeM };
	}

	/** Close under CloseRangeM, Mid under MidRangeM, Long under LongRangeM, none beyond. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float CloseRangeM = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float MidRangeM = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float LongRangeM = 4000.f;
};
