#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "SKKBSpeedMeterViewModel.generated.h"

/** Display-ready values of the speed meter. The view binds to the fields and does no conversion. */
UCLASS()
class SEIKANKYUBIN_API USKKBSpeedMeterViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	/** Shows whole m/s, 0 to 999; broadcasts SpeedText only when the integer changes. */
	void SetSpeedMs(float InSpeedMs);
	void SetBoostEnergy01(float Energy01);
	void SetDrift01(float InDrift01);
	void SetBurning(bool bInBurning);
	/** The ship's top speed and boost cap: the ends of the dial's first two rounds. */
	void SetSpeedCaps(float InCruiseCapMs, float InBoostCapMs);

	float GetCruiseCapMs() const { return CruiseCapMs; }
	float GetBoostCapMs() const { return BoostCapMs; }

	FText GetSpeedText() const { return SpeedText; }
	float GetSpeedMs() const { return SpeedMs; }
	bool IsBurning() const { return bBurning; }
	float GetBoostEnergy01() const { return BoostEnergy01; }
	float GetDrift01() const { return Drift01; }

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	FText SpeedText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	float SpeedMs = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	float BoostEnergy01 = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	float Drift01 = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	bool bBurning = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	float CruiseCapMs = 60.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta=(AllowPrivateAccess="true"))
	float BoostCapMs = 100.f;

	int32 LastShownSpeed = INDEX_NONE;
};
