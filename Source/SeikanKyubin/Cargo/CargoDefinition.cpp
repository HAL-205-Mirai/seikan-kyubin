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
	Target.SetRelativeScale3D(GetMeshScale(SizeScale));

	Target.EmptyOverrideMaterials();
	if (Material)
	{
		for (int32 Slot = 0; Slot < Target.GetNumMaterials(); ++Slot)
		{
			Target.SetMaterial(Slot, Material);
		}
	}
	ApplyColourTo(Target);

	// M_Cargo draws its edges from the mesh's own box. The material's object bounds are the whole component's, which
	// is every instance together on an instanced mesh, so the box is passed in: MeshBoundsMin at 5, MeshBoundsMax at 9.
	const FBox MeshBox = Mesh->GetBoundingBox();
	Target.SetCustomPrimitiveDataVector3(5, MeshBox.Min);
	Target.SetCustomPrimitiveDataVector3(9, MeshBox.Max);
}

FVector UCargoDefinition::GetMeshScale(const float SizeScale) const
{
	const double EdgeCm = DisplayEdgeCm * SizeScale;
	const double LongestSideCm = Mesh ? Mesh->GetBoundingBox().GetSize().GetMax() : 0.0;
	return FVector(LongestSideCm > UE_KINDA_SMALL_NUMBER ? EdgeCm / LongestSideCm : 1.0);
}

void UCargoDefinition::ApplyColourTo(UPrimitiveComponent& Target) const
{
	Target.SetCustomPrimitiveDataVector3(1, FVector(Colour.R, Colour.G, Colour.B));
}
