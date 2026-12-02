#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ViewFlowSubjectPreview.generated.h"

class UStaticMeshComponent;
class UViewFlowAsset;

/**
 * Stands in for the subject in the menu level: a mesh at the Flow's subject anchor, sized by its preview size.
 * It shows when the menu level is opened or played alone, and destroys itself when the level is streamed into a host level.
 */
UCLASS()
class VIEWFLOW_API AViewFlowSubjectPreview : public AActor
{
	GENERATED_BODY()

public:
	AViewFlowSubjectPreview();

	UPROPERTY(EditAnywhere, Category="Preview")
	TObjectPtr<UViewFlowAsset> Flow;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

#if WITH_EDITOR
	virtual void BeginDestroy() override;
#endif

private:
	UPROPERTY(VisibleAnywhere, Category="Preview")
	TObjectPtr<UStaticMeshComponent> Mesh;

#if WITH_EDITOR
	void RerunWhenFlowChanges(UObject* ChangedObject, FPropertyChangedEvent& Event);

	FDelegateHandle PropertyChangedHandle;
#endif
};
