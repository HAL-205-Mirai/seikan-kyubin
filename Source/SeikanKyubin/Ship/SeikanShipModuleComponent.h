#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SeikanShipModuleComponent.generated.h"

class UEnhancedInputComponent;
class UInputMappingContext;

/**
 * One mapping context a ship module adds to the ship it rides on. The flight plugin's context sits at 0, so a
 * module's context goes above it; the game's global context is also 1, and equal-priority order is unstable, so a
 * module must not take Esc or P, which IMC_Global owns.
 */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSeikanShipInputContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UInputMappingContext> Context;

	/** Above the flight plugin's 0; IMC_Global is also 1, so do not bind Esc or P here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Priority = 1;
};

/**
 * A gameplay module that rides on a Seikan ship: it brings its own mapping contexts and binds its actions on the
 * ship's enhanced input component, without the ship's Blueprint knowing it. Attach one to the ship at runtime
 * (NewObject + RegisterComponent); the ship registers it when it joins and unregisters it when it leaves,
 * including when it joins a ship that is already possessed. A module on any other actor only warns.
 */
UCLASS(Blueprintable, ClassGroup = (Ship), meta = (BlueprintSpawnableComponent))
class SEIKANKYUBIN_API USeikanShipModuleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The contexts this module adds to the ship, above the flight's context (priority 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Input")
	TArray<FSeikanShipInputContext> InputContexts;

	/** Binds this module's actions; the default does nothing, subclasses bind here. */
	UFUNCTION(BlueprintNativeEvent, Category = "Ship|Input")
	void BindShipInput(UEnhancedInputComponent* Input);

	/** The ship calls this when it binds input for its modules; the specs watch it through GetBindCount. */
	void BindForShip(UEnhancedInputComponent* Input);

#if WITH_DEV_AUTOMATION_TESTS
	/** How many times the ship has bound this module; the specs read it to catch a binding missed or doubled. */
	int32 GetBindCount() const { return BindCount; }
#endif

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;

private:
	/** Says once per component that it is not on a ship, so registering and unregistering log a single line. */
	void WarnNotAShip();

#if WITH_DEV_AUTOMATION_TESTS
	int32 BindCount = 0;
#endif
	bool bWarnedNotAShip = false;
};
