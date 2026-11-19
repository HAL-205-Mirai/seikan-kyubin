#pragma once

#include "CoreMinimal.h"
#include "SeparatorFog/FogFlowMath.h"
#include "Subsystems/WorldSubsystem.h"
#include "SeparatorFogFlowSubsystem.generated.h"

class AActor;
class UTexture2D;
class UVolumeTexture;

/**
 * What every fog area of a world shares: the noise volume the clouds are shaped from, and the grid in which the ship
 * and flying cargo open the clouds. The grid follows the ship, so its cost does not grow with the areas in the level.
 */
UCLASS()
class SEIKANKYUBIN_API USeparatorFogFlowSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** R: value noise, G: Worley noise; tileable. Built on first use. */
	UVolumeTexture* GetNoiseTexture();
	/** RGB: push direction and share, A: clear; one tile per layer of the grid. Built on first use, at rest. */
	UTexture2D* GetFlowTexture();
	/** World position of the grid's lowest corner. */
	FVector GetFlowOrigin() const { return FVector(Grid.OriginCell) * FogFlowMath::CellCm; }

	/** False while the flow texture holds nothing: the areas then skip reading it. */
	bool IsFlowDisturbed() const { return !bTextureAtRest; }

	bool HasShip() const { return bHasShip; }
	FVector GetShipPosition() const { return ShipPosition; }
	FVector GetShipForward() const { return ShipForward; }

	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USeparatorFogFlowSubsystem, STATGROUP_Tickables); }

	/** For checks from the editor's Python console. */
	UFUNCTION(BlueprintCallable, Category="Fog Area") float GetClearAt(FVector World) const { return FogFlowMath::CellAt(Grid, World).Clear; }

private:
	void StepFlow(float DeltaSeconds);
	void StampBody(const AActor& Body, bool bIsShip, float DeltaSeconds, TMap<TWeakObjectPtr<const AActor>, FVector>& Positions);
	void UploadFlow();

	UPROPERTY(Transient) TObjectPtr<UVolumeTexture> NoiseTexture;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> FlowTexture;
	FogFlowMath::FGrid Grid = FogFlowMath::MakeGrid();
	TMap<TWeakObjectPtr<const AActor>, FVector> PreviousPositions;
	/** Of the area a body last opened. */
	float RegrowSeconds = 7.f;
	bool bTextureAtRest = true;
	bool bHasShip = false;
	FVector ShipPosition = FVector::ZeroVector;
	FVector ShipForward = FVector::ForwardVector;
};
