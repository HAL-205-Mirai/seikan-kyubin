#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoColour.h"
#include "Components/SceneComponent.h"
#include "CargoReceiverComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCargoReceived, const FVector& /*HitDirection*/);

/** A target that accepts cargo of one colour. Any actor can carry one; a planet carries one. */
UCLASS(ClassGroup = (Cargo), meta = (BlueprintSpawnableComponent))
class SEIKANKYUBIN_API UCargoReceiverComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Cargo|Receiver") EPlanetColour Colour = EPlanetColour::None;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Cargo|Receiver") int32 SatisfactionTarget = 0;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Cargo|Receiver") int32 Satisfaction = 0;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Cargo|Receiver") int32 InFlight = 0;

	/** Cargo is received at this distance from the component's location. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Cargo|Receiver") float SurfaceRadiusCm = 0.f;

	/** Fires for every received cargo, also one beyond the target. */
	FOnCargoReceived OnCargoReceived;

	void Configure(EPlanetColour InColour, int32 InSatisfactionTarget, float InSurfaceRadiusCm);

	/** True while the colour is set and the received plus in-flight cargo is below the target. */
	bool AcceptsCargo() const;

	/** Counts one cargo as in flight; false when the receiver accepts no more. */
	bool TryReserve();

	/** A reserved cargo arrived: it counts as satisfaction up to the target. */
	void Receive(const FVector& HitDirection);

	/** A reserved cargo is gone without arriving. */
	void Release();

	/** Clears the satisfaction; cargo in flight stays. */
	void ResetSatisfaction();

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;
};
