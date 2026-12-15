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
	FText MaxSpeed = FText::FromString(TEXT("{0} km/hに到達しよう！"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText AverageSpeed = FText::FromString(TEXT("平均{0} km/h以上で届けよう！"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText ShootingGate = FText::FromString(TEXT("ゲートをくぐって荷物を射出しよう！"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText Cleared = FText::FromString(TEXT("条件達成"));
};

/** The row icon beside the hint, one per objective; empty keeps the bar's own. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudMissionObjectiveIcons
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UTexture2D> MaxSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UTexture2D> AverageSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UTexture2D> ShootingGate;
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
	TWeakObjectPtr<UTexture2D> RuleIcon;

	EOrderObjective Objective = EOrderObjective::None;
	/** The special objective's progress, 0..1; the right half shows it. */
	float Rank01 = 0.f;
	/** Where the objective's target sits on the right half, 0..1; the last rank's tick and the reached state sit there. */
	float RankTarget01 = 1.f;
	bool bRankReached = false;
	/** The objective passed its success judgement; an objective judged at delivery is never cleared in flight. */
	bool bObjectiveCleared = false;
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

	/** The frame for the carried order; Carried null or without a rule and an objective gives a hidden frame. TimeWarnFraction is the share of the time limit left under which the bar warns.
	 *  An average speed objective reads on the speed meter's scale, MeterMaxSpeedMs; 0 reads it on the target's scale. */
	SEIKANKYUBIN_API FSKKBHudMissionFrame Build(const UDeliveryOrder* Carried, float TimeWarnFraction, float MeterMaxSpeedMs = 0.f);

	/** Bar x of rank Index (0-based) of Count ranks; the last rank sits at RankTarget01 of the right half. */
	SEIKANKYUBIN_API float RankX(int32 Index, int32 Count, float RankTarget01);

	/** The hint text of the objective with its format, or Cleared once cleared; empty for none. */
	SEIKANKYUBIN_API FText HintText(EOrderObjective Objective, const FSKKBHudMissionHintFormats& Formats, int32 TargetSpeed, bool bCleared);

	/** A cleared objective shows Cleared only after its hint showed MinHintSeconds, so a pickup that clears at once still shows the hint. */
	SEIKANKYUBIN_API bool IsClearedShown(bool bObjectiveCleared, float HintShownSeconds, float MinHintSeconds);

	/** The hint texts flash Count times, PeriodS each; the first half of a period shows the flash colour. */
	SEIKANKYUBIN_API bool IsHintFlashOn(float ElapsedS, int32 Count, float PeriodS);

	/** The objective's row icon; null for none. */
	SEIKANKYUBIN_API UTexture2D* ObjectiveIcon(EOrderObjective Objective, const FSKKBHudMissionObjectiveIcons& Icons);

	/** Ladder index (low to high) of the label at Rank (0 = nearest the middle) when ShownRanks show; the outermost rank is the ladder's last entry. */
	SEIKANKYUBIN_API int32 RankLabelIndex(int32 Rank, int32 ShownRanks, int32 LadderSize);

	/** Ranks reached out of Count: all when the objective is reached, otherwise the ticks the progress has passed. */
	SEIKANKYUBIN_API int32 ReachedRanks(float Rank01, float RankTarget01, bool bRankReached, int32 Count);

	struct SEIKANKYUBIN_API FMarkerCentres
	{
		/** Bar x of the cargo marker and of the rank marker. */
		float CargoX = Middle;
		float RankX = Middle;
	};

	/** The markers ride the fills' ends; with a rank side they keep 40 apart when the fills are short. */
	SEIKANKYUBIN_API FMarkerCentres MarkerCentres(float Condition01, float Rank01, bool bHasRank);
}
