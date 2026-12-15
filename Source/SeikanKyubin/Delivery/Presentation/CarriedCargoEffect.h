#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CarriedCargoEffect.generated.h"

class UCargoRule;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMeshComponent;

/** The user parameters the carried cargo's Niagara systems expose. A name the asset lacks does nothing. */
namespace CarriedCargoFxParams
{
	/** Float in [0, 1]: the ship's speed over the effect's FullSpeedCmS. */
	inline const FName Speed01(TEXT("User.Speed01"));
	/** Position, in cm: the ship's location. */
	inline const FName ShipLocation(TEXT("User.ShipLocation"));
	/** Vector: the ship's forward direction. */
	inline const FName ShipForward(TEXT("User.ShipForward"));
}

/** The ship's pose and speed in one frame, as the carried cargo's effects read them. */
struct FCarriedCargoEffectFrame
{
	FVector ShipLocation = FVector::ZeroVector;
	FVector ShipForward = FVector::ForwardVector;
	float ShipSpeedCmS = 0.f;
};

/**
 * What one carried item shows beyond its mesh. The cargo type holds a template; each carried item runs its own copy.
 * Begin builds the effect on the item's body mesh, Advance runs once per frame while carried, End stops it when the cargo
 * leaves the ship. Every missing piece is skipped; an effect never touches an order or its rule.
 */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class SEIKANKYUBIN_API UCarriedCargoEffect : public UObject
{
	GENERATED_BODY()

public:
	/** Keeps Body and Rule; a subclass adds its children and materials after calling this. Rule is null for cargo without one. */
	virtual void Begin(UStaticMeshComponent& Body, const UCargoRule* Rule);

	/** Writes Speed01 and the ship's pose to every Niagara child this effect added. */
	virtual void Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame);

	/** Deactivates the Niagara children so living particles finish; they are destroyed with the body. Safe to call twice. */
	virtual void End();

	/** The ship speed that gives Speed01 = 1. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = 1, Units = "CentimetersPerSecond"))
	float FullSpeedCmS = 12000.f;

protected:
	/**
	 * A Niagara child of the body, on the body's lighting channels; null without a system, a body or the body's owner.
	 * With bActivate false the caller writes its parameters, then activates.
	 */
	UNiagaraComponent* AddNiagara(UNiagaraSystem* System, bool bActivate = true);

	/** A dynamic material instance of the body's slot; null when the body has no slot of that name. */
	UMaterialInstanceDynamic* MakeSlotMaterial(FName SlotName);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(Transient)
	TObjectPtr<const UCargoRule> Rule;

private:
	void WriteFrame(UNiagaraComponent& Child, const FCarriedCargoEffectFrame& Frame) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> NiagaraChildren;

	/** Unset until the first Advance; a child added later starts from it. */
	TOptional<FCarriedCargoEffectFrame> LatestFrame;
};
