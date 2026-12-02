#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SKKBMotionProfile.generated.h"

class USKKBMotionProfile;

UENUM(BlueprintType)
enum class ESKKBDurationToken : uint8
{
	Fast,
	Medium
};

UENUM(BlueprintType)
enum class ESKKBEasingToken : uint8
{
	Linear,
	Out
};

UENUM(BlueprintType)
enum class ESKKBEasingFunction : uint8
{
	Linear,
	/** 1 - (1 - t) ^ Exponent */
	EaseOut
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBMotionDurations
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Duration", meta=(ClampMin="0")) float Fast = 0.12f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Duration", meta=(ClampMin="0")) float Medium = 0.22f;

	float Get(ESKKBDurationToken Token) const;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBMotionEasing
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Easing") ESKKBEasingFunction Function = ESKKBEasingFunction::Linear;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Easing", meta=(ClampMin="1", EditCondition="Function == ESKKBEasingFunction::EaseOut", EditConditionHides))
	float Exponent = 3.f;

	/** The share of the way done (0 to 1) for a share of the time passed (0 to 1). */
	float Apply(float Share) const;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBMotionEasings
{
	GENERATED_BODY()

	FSKKBMotionEasings()
	{
		Out.Function = ESKKBEasingFunction::EaseOut;
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Easing") FSKKBMotionEasing Linear;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Easing") FSKKBMotionEasing Out;

	const FSKKBMotionEasing& Get(ESKKBEasingToken Token) const;
};

/** Time and curve only: a component names a duration token and an easing token from here. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBMotionProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Duration", meta=(ShowOnlyInnerProperties)) FSKKBMotionDurations Duration;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Easing", meta=(ShowOnlyInnerProperties)) FSKKBMotionEasings Easing;

	/** The profile of the project settings; without one, the defaults of this class. */
	static const USKKBMotionProfile& Get();
};

/** A duration token and an easing token of the motion profile, or a duration of its own. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBTransition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Transition") ESKKBDurationToken Duration = ESKKBDurationToken::Fast;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Transition") ESKKBEasingToken Easing = ESKKBEasingToken::Linear;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Transition", meta=(InlineEditConditionToggle)) bool bOverrideSeconds = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Transition", meta=(ClampMin="0", EditCondition="bOverrideSeconds")) float OverrideSeconds = 0.f;

	float GetSeconds(const USKKBMotionProfile& Profile) const;

	/** The eased alpha for a share of the transition's time (0 to 1). */
	float GetAlpha(const USKKBMotionProfile& Profile, float Share) const;
};
