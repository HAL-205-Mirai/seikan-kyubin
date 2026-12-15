#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SlowMotionComponent.generated.h"

class ASKKBShipPawn;
class UDeliveryEventsComponent;
class USlowMotionPreset;
struct FDeliveryFact;

/**
 * Slows the whole world through its time dilation when the player's ship picks up, launches or delivers cargo whose
 * type has a slow motion preset for it; a delivery that landed through a gate plays none. A drop of the cargo or a reset of the
 * player's ship sets the time dilation back to 1 at once.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API USlowMotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USlowMotionComponent();

	void HandleFact(const FDeliveryFact& Fact);
	/** Starts Preset from the current time dilation; a running one is replaced. Null does nothing. */
	void Play(const USlowMotionPreset* Preset);
	/** Sets the time dilation back to 1 at once. */
	void Stop();
	/** Moves the envelope on by real seconds; TickComponent calls it with the undilated frame time. */
	void Advance(float RealDeltaS);
	bool IsPlaying() const { return CurrentPreset != nullptr; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleShipReset();

	void BindToPlayerShip();

	UPROPERTY(Transient)
	TObjectPtr<const USlowMotionPreset> CurrentPreset;

	float ElapsedRealS = 0.f;
	float StartScale = 1.f;

	TWeakObjectPtr<UDeliveryEventsComponent> Events;
	FDelegateHandle FactHandle;
	TWeakObjectPtr<ASKKBShipPawn> BoundShip;
};
