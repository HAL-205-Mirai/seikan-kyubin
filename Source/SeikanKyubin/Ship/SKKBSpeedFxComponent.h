#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ship/SKKBSpeedFx.h"
#include "SKKBSpeedFxComponent.generated.h"

class UCameraComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class USKKBShipTuning;

/** The user parameters the speed effects' Niagara systems expose. A name the asset lacks does nothing, so a spec checks them. */
namespace SKKBSpeedFxParams
{
	/** Both systems: a particle's life in s (float), its colour and alpha (linear colour). */
	inline const FName Lifetime(TEXT("User.Lifetime"));
	inline const FName Color(TEXT("User.Color"));

	/** NS_ShipTrail: SpawnCount is points per frame (int32); Width (cm) and the shares M_ShipTrail reads are floats. */
	inline const FName TrailSpawnCount(TEXT("User.SpawnCount"));
	inline const FName TrailWidth(TEXT("User.Width"));
	inline const FName TrailWidthShare(TEXT("User.WidthShare"));
	inline const FName TrailLifeShare(TEXT("User.LifeShare"));

	/** NS_SpeedDust: SpawnRate is lines a second (float), SpriteSize a 2D vector, BoxCenter/BoxSize/FlowDirection vectors, Near and Far floats. Lengths in cm. */
	inline const FName SpawnRate(TEXT("User.SpawnRate"));
	inline const FName DustSpriteSize(TEXT("User.SpriteSize"));
	inline const FName DustBoxCenter(TEXT("User.BoxCenter"));
	inline const FName DustBoxSize(TEXT("User.BoxSize"));
	inline const FName DustFlowDirection(TEXT("User.FlowDirection"));
	inline const FName DustNear(TEXT("User.Near"));
	inline const FName DustFar(TEXT("User.Far"));
}

/**
 * The ship's speed effects: a ribbon on each wing tip and the lines that stream past the camera. The rules are in
 * FSKKBSpeedFx and the numbers in USKKBShipTuning; this component measures the ship and the camera each frame and
 * hands the result to Niagara. It builds its Niagara components at BeginPlay, so a Blueprint of the ship needs no resave.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBSpeedFxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBSpeedFxComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** A wing tip's ribbon; null before BeginPlay, or without its asset or its attach point. */
	UNiagaraComponent* GetTrail(bool bLeft) const { return bLeft ? TrailLeft : TrailRight; }

	/** The speed lines, hung on the camera; null before BeginPlay, or without the asset or a camera. */
	UNiagaraComponent* GetDust() const { return Dust; }

	/** Hands one step to the Niagara components. ViewExtents are FSKKBSpeedFx::ViewExtents'. */
	void ApplyFrame(const FSKKBSpeedFxFrame& Frame, const USKKBShipTuning& Numbers, const FVector2D& ViewExtents);

private:
	UNiagaraComponent* MakeEffect(UNiagaraSystem* System, USceneComponent* Parent, FName Name);

	/** The wing tips' ribbon. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Speed Effects")
	TObjectPtr<UNiagaraSystem> TrailSystem;

	/** The lines that stream past the camera. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Speed Effects")
	TObjectPtr<UNiagaraSystem> DustSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> TrailLeft;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> TrailRight;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Dust;

	/** The ship's camera: the lines hang on it, and it places the box they start in. */
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	FSKKBSpeedFx Fx;

	/** The way the lines last lay: a ship that stops has no direction of its own, and the last lines are still fading. */
	FVector LastFlowDirection = FVector::ForwardVector;
};
