#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/PointLightComponent.h"
#include "ShipBoostComponent.generated.h"

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class FCS_OUTERWILDS_API UShipBoostComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipBoostComponent();

	UFUNCTION(BlueprintCallable)
	void StartBoost();

	UFUNCTION(BlueprintCallable)
	void StopBoost();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boost")
	float NormalSpeed = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boost")
	float BoostSpeed = 3500.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Boost")
	bool bIsBoosting = false;

	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Warp")
	float CurrentTime = 1.5f;

	UPROPERTY(BlueprintReadOnly, Category = "Warp")
	float CurrentCharge = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Warp")
	bool bIsCharging = false;

	UFUNCTION(BlueprintCallable)
	void StartCharging();

	UFUNCTION(BlueprintCallable)
	float ReleaseWarp();


	

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(
		float DeltaTime,
		ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction
	) override;
};
