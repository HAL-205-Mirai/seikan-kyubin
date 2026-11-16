#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkyDirector.generated.h"

class AStellarSystemActor;
class UMaterialParameterCollection;

/** Which sky the editor viewport shows; play ignores it. */
UENUM(BlueprintType)
enum class ESkyEditorPreview : uint8
{
	CollectionDefaults UMETA(DisplayName="Collection defaults"),
	Slot0 UMETA(DisplayName="Slot 0 (Systems[0])"),
	Slot1 UMETA(DisplayName="Slot 1 (Systems[1])"),
	Slot2 UMETA(DisplayName="Slot 2 (Systems[2])"),
};

/** Blends the space sky between stellar systems: writes MPC_Sky's SkyWeight0..2 from the camera's distance to each system. Blends in play only. */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ASkyDirector : public AActor
{
	GENERATED_BODY()

public:
	ASkyDirector();

	/** The collection that MF_SpaceSky reads; needs the scalars SkyWeight0..2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sky") TObjectPtr<UMaterialParameterCollection> Collection;
	/** Systems in sky slot order: Systems[i] drives SkyWeight<i>. One to three; slots without a system get 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sky") TArray<TObjectPtr<AStellarSystemActor>> Systems;
	/** How far, in cm, the sky of a farther system reaches past the nearest one; 0 switches skies at the midpoint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky", meta=(ClampMin="0")) float TransitionLengthCm = 15000.f;
	/** Shows one slot's sky in the editor viewport, for tuning MPC_Sky. Writes the editor world's collection instance only; the asset and play are not affected. */
	UPROPERTY(EditAnywhere, Category="Sky|Editor") ESkyEditorPreview EditorPreviewSlot = ESkyEditorPreview::CollectionDefaults;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	bool HasValidSetup() const;
	void WriteWeights(const FVector& CameraLocation);
	void WriteEditorPreviewWeights();
};
