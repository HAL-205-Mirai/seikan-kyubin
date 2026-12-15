#pragma once

#include "CoreMinimal.h"
#include "Delivery/Presentation/CarriedCargoEffect.h"
#include "PlantGrowthCargoEffect.generated.h"

class UStaticMesh;

/** The user parameters the Leaves and Grow systems expose. A name the asset lacks does nothing. */
namespace PlantGrowthFxParams
{
	/** Float, cm: the plant's local half-width. On Grow, the larger of the old and the new stage. */
	inline const FName CrownHalfWidth(TEXT("User.CrownHalfWidth"));
	/** Float, cm: local Z of the plant's top. On Grow, the higher of the old and the new stage. */
	inline const FName CrownTop(TEXT("User.CrownTop"));
	/** Float, cm: local Z of the plant's bottom. On Grow, the lower of the old and the new stage. */
	inline const FName CrownBase(TEXT("User.CrownBase"));
	/** Grow only. Float: seconds since the growth started, -1 while no growth runs. */
	inline const FName GrowthSeconds(TEXT("User.GrowthSeconds"));
}

namespace PlantGrowth
{
	/** The stage after DeliveredCount of RequiredCount: the share rounded to the nearest stage, halves up, in [0, StageCount - 1]. */
	SEIKANKYUBIN_API int32 StageOf(int32 DeliveredCount, int32 RequiredCount, int32 StageCount);

	/** One change of the plant from one stage to another. */
	struct FGrowth
	{
		int32 FromStage = 0;
		int32 ToStage = 0;
		float ElapsedS = 0.f;
		bool bSwitched = false;
	};

	/** Advances the growth. True on the one step where the mesh must be switched; that step lands exactly on SwitchAtSeconds so the cloud covers it. */
	SEIKANKYUBIN_API bool Step(FGrowth& Growth, float DeltaS, float SwitchAtSeconds);
}

/** 種子便: a plant on the box grows one stage at a time as normal cargo is delivered; a growth cloud hides the mesh switch, and leaves drift from a stage on. */
UCLASS(meta = (DisplayName = "Plant Growth"))
class SEIKANKYUBIN_API UPlantGrowthCargoEffect : public UCarriedCargoEffect
{
	GENERATED_BODY()

public:
	virtual void Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule) override;
	virtual void Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame) override;

	int32 GetShownStage() const { return ShownStage; }
	bool IsGrowing() const { return Growth.IsSet(); }
	UStaticMeshComponent* GetPlant() const { return Plant; }

	/** The plant meshes from seedling to full grown, in order. Hard references: a switch never waits for a load. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TArray<TObjectPtr<UStaticMesh>> PlantStages;

	/** Ambient leaves, playing from LeavesFromStage except during a growth. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UNiagaraSystem> Leaves;

	/** The growth cloud and its leaf scatter. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UNiagaraSystem> Grow;

	/** Played once, with the growth that reaches the last stage. */
	UPROPERTY(EditAnywhere, Category = "Effect")
	TObjectPtr<UNiagaraSystem> FullGrown;

	/** The plant mesh is switched this long into a growth, under the cloud. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = 0, Units = "s"))
	float SwitchAtSeconds = 0.15f;

	/** A growth's length; ambient leaves resume after it. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = 0, Units = "s"))
	float GrowthSeconds = 0.5f;

	/** The first stage that shows ambient leaves. */
	UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = 0))
	int32 LeavesFromStage = 2;

private:
	int32 TargetStage() const;
	void StartGrowth(int32 ToStage);
	void ContinueGrowth(float DeltaS);
	void EndGrowth();
	void ShowAmbientLeaves();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Plant;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> LeavesChild;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> GrowChild;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FullGrownChild;

	int32 ShownStage = 0;
	TOptional<PlantGrowth::FGrowth> Growth;
};
