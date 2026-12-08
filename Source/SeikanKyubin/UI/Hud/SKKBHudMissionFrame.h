#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "SKKBHudMissionFrame.generated.h"

class UDeliveryOrder;
class UTexture2D;

/** The hint under the bar's right half, one format per objective; {0} is the target speed. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudMissionHintFormats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText MaxSpeed = FText::FromString(TEXT("{0}km/hに到達しよう！"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText AverageSpeed = FText::FromString(TEXT("平均{0}km/hで届けよう！"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText ShootingGate = FText::FromString(TEXT("ゲート射出で届けよう！"));
};

/** What the MISSION bar reads for one tick. */
struct SEIKANKYUBIN_API FSKKBHudMissionFrame
{
	/** The carried order is a special order: it has a cargo rule or an objective. */
	bool bVisible = false;

	TWeakObjectPtr<UTexture2D> CargoIcon;
	FLinearColor CargoColour = FLinearColor::White;

	/** The cargo rule's condition, 1 = kept. */
	float Condition01 = 1.f;
	bool bWarn = false;
	bool bFailed = false;

	/** The order has a cargo rule: only then the docked condition text shows. */
	bool bHasRule = false;
	FText ConditionText;

	EOrderObjective Objective = EOrderObjective::None;
	/** The special objective's progress, 0..1; the right half shows it. */
	float Rank01 = 0.f;
	bool bRankReached = false;
	/** The objective's target as the temporary delivery text prints it; 0 without a speed target. */
	int32 TargetSpeed = 0;

	bool HasRank() const { return Objective != EOrderObjective::None; }
};

namespace SKKBHudMission
{
	/** The bar's middle and the track's half length in the bar's own units (the textures' layout). */
	constexpr float Middle = 320.f;
	constexpr float HalfWidth = 312.f;
	/** The cargo marker's and the rank marker's radius; they keep their centres this far apart twice over. */
	constexpr float MarkerRadius = 20.f;

	/** The frame for the carried order; Carried null or without a rule and an objective gives a hidden frame. TimeWarnFraction is the share of the time limit left under which the bar warns. */
	SEIKANKYUBIN_API FSKKBHudMissionFrame Build(const UDeliveryOrder* Carried, float TimeWarnFraction);

	/** Rank Index (0-based) of Count ranks sits at this share of the right half; one rank sits at 1. */
	SEIKANKYUBIN_API float RankPosition01(int32 Index, int32 Count);

	/** The hint text of the objective with its format; empty for none. */
	SEIKANKYUBIN_API FText HintText(EOrderObjective Objective, const FSKKBHudMissionHintFormats& Formats, int32 TargetSpeed);

	/** Ranks reached out of Count: all when the objective is reached, otherwise by the progress. */
	SEIKANKYUBIN_API int32 ReachedRanks(float Rank01, bool bRankReached, int32 Count);

	struct SEIKANKYUBIN_API FMarkerCentres
	{
		/** Bar x of the cargo marker and of the rank marker. */
		float CargoX = Middle;
		float RankX = Middle;
	};

	/** The markers ride the fills' ends; with a rank side they keep 40 apart when the fills are short. */
	SEIKANKYUBIN_API FMarkerCentres MarkerCentres(float Condition01, float Rank01, bool bHasRank);
}
