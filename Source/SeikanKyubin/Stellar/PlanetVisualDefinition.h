#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PlanetVisualDefinition.generated.h"

class UMaterialInstance;
class UStaticMesh;

UCLASS(BlueprintType)
class SEIKANKYUBIN_API UPlanetVisualDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Visual") TSoftObjectPtr<UStaticMesh> PrimaryMesh;
	UPROPERTY(EditAnywhere, Category="Visual") TArray<TSoftObjectPtr<UMaterialInstance>> Materials;

	TOptional<FBoxSphereBounds> LoadMeshBounds() const;
};
