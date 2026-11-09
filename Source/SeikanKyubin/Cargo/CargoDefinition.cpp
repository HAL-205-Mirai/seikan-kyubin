#include "Cargo/CargoDefinition.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UCargoDefinition::UCargoDefinition()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh = Cube.Object;
}

void UCargoDefinition::ApplyTo(UStaticMeshComponent& Target, const float SizeScale) const
{
	if (!Mesh)
	{
		return;
	}
	Target.SetStaticMesh(Mesh);

	const double EdgeCm = DisplayEdgeCm * SizeScale;
	const double LongestSideCm = Mesh->GetBoundingBox().GetSize().GetMax();
	Target.SetRelativeScale3D(FVector(LongestSideCm > UE_KINDA_SMALL_NUMBER ? EdgeCm / LongestSideCm : 1.0));

	Target.EmptyOverrideMaterials();
	if (Material)
	{
		for (int32 Slot = 0; Slot < Target.GetNumMaterials(); ++Slot)
		{
			Target.SetMaterial(Slot, Material);
		}
	}
}
